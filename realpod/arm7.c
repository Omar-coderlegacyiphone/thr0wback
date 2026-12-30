#include "arm7.h"
#include <string.h>
enum { USR = 16, FIQ = 17, IRQ = 18, SVC = 19, ABT = 23, UND = 27, SYS = 31 };
#define likely(x) __builtin_expect(!!(x), 1)
#define unlikely(x) __builtin_expect(!!(x), 0)
static int bank_of(uint32_t m) { return m == FIQ ? 1 : m == IRQ ? 2 : m == SVC ? 3 : m == ABT ? 4 : m == UND ? 5 : 0; }
uint32_t arm7_cpsr(const arm7_t *s) { return (s->n & 0x80000000u) | (uint32_t)!s->z << 30 | s->c << 29 | s->v << 28 | s->i << 7 | s->f << 6 | s->t << 5 | s->mode; }
static void set_mode(arm7_t *s, uint32_t m) {
	int a = bank_of(s->mode), b = bank_of(m);
	if (a != b) {
		s->bank[a][0] = s->r[13], s->bank[a][1] = s->r[14];
		s->r[13] = s->bank[b][0], s->r[14] = s->bank[b][1];
		if (a == 1) memcpy(s->fiq, s->r + 8, 20), memcpy(s->r + 8, s->usr, 20);
		if (b == 1) memcpy(s->usr, s->r + 8, 20), memcpy(s->r + 8, s->fiq, 20);
	}
	s->mode = m;
}
static void set_flags(arm7_t *s, uint32_t v) { s->n = v, s->z = !(v >> 30 & 1), s->c = v >> 29 & 1, s->v = v >> 28 & 1; }
static void set_cpsr(arm7_t *s, uint32_t v) { set_flags(s, v), s->i = v >> 7 & 1, s->f = v >> 6 & 1, s->t = v >> 5 & 1, set_mode(s, (v & 31) | 16); }
static void enter(arm7_t *s, uint32_t m, uint32_t at, uint32_t back) { /* an interrupt, a call to the system... */
	uint32_t was = arm7_cpsr(s);
	set_mode(s, m), s->spsr[bank_of(m)] = was, s->r[14] = back, s->r[15] = s->vec ? s->vec[at / 4] : at, s->t = 0, s->i = 1;
	if (m == FIQ) s->f = 1;
}
void arm7_reset(arm7_t *s) {
	memset(s->r, 0, sizeof s->r), memset(s->bank, 0, sizeof s->bank), memset(s->spsr, 0, sizeof s->spsr);
	s->n = s->c = s->v = s->t = s->halt = s->irq = s->firq = 0, s->z = 1, s->i = s->f = 1, s->mode = SVC, s->count = 0, s->bad = 0;
}
void arm7_map(arm7_t *s, uint32_t at, uint32_t size, uint8_t *mem, int w) {
	uint32_t k;
	for (k = 0; k < size >> PG; k++) s->rd[(at >> PG) + k] = mem ? mem + ((size_t)k << PG) : 0, s->wr[(at >> PG) + k] = mem && w ? mem + ((size_t)k << PG) : 0;
}
#define TOUCH(q, n) do { if (unlikely(s->mark != 0) && s->mark[(uintptr_t)(q) >> 8]) s->touch(s, (q), (n)); } while (0)
#define OFF(a) ((a) & ((1u << PG) - 1))
static inline uint32_t rd32(arm7_t *s, uint32_t a) { uint8_t *p = s->rd[a >> PG]; uint32_t v; a &= ~3u; if (likely(p)) { memcpy(&v, p + OFF(a), 4); return v; } return s->in(s, a, 4); }
static inline uint32_t rd32r(arm7_t *s, uint32_t a) { uint32_t v = rd32(s, a), k = (a & 3) * 8; return k ? v >> k | v << (32 - k) : v; } /* (not on a 4: turned round) */
static inline uint32_t rd16(arm7_t *s, uint32_t a) { uint8_t *p = s->rd[a >> PG]; uint16_t v; a &= ~1u; if (likely(p)) { memcpy(&v, p + OFF(a), 2); return v; } return s->in(s, a, 2) & 0xffff; }
static inline uint32_t rd8(arm7_t *s, uint32_t a) { uint8_t *p = s->rd[a >> PG]; if (likely(p)) return p[OFF(a)]; return s->in(s, a, 1) & 0xff; }
static inline void wr32(arm7_t *s, uint32_t a, uint32_t v) { uint8_t *p = s->wr[a >> PG]; a &= ~3u; if (likely(p)) { memcpy(p + OFF(a), &v, 4); TOUCH(p + OFF(a), 4); } else s->out(s, a, v, 4); }
static inline void wr16(arm7_t *s, uint32_t a, uint32_t v) { uint8_t *p = s->wr[a >> PG]; uint16_t h = (uint16_t)v; a &= ~1u; if (likely(p)) { memcpy(p + OFF(a), &h, 2); TOUCH(p + OFF(a), 2); } else s->out(s, a, h, 2); }
static inline void wr8(arm7_t *s, uint32_t a, uint32_t v) { uint8_t *p = s->wr[a >> PG]; if (likely(p)) { p[OFF(a)] = (uint8_t)v; TOUCH(p + OFF(a), 1); } else s->out(s, a, v & 0xff, 1); }

static inline uint32_t adc(arm7_t *s, uint32_t a, uint32_t b, uint32_t c, int fl) { /* a + b + c; a - b is a + ~b + 1 */
	uint64_t w = (uint64_t)a + b + c;
	uint32_t v = (uint32_t)w;
	if (fl) s->n = s->z = v, s->c = (uint32_t)(w >> 32), s->v = (~(a ^ b) & (a ^ v)) >> 31;
	return v;
}
static inline uint32_t shift(uint32_t v, int how, uint32_t k, uint32_t *c) { /* k is 1 or more */
	switch (how) {
	case 0: if (k < 32) { *c = v >> (32 - k) & 1; return v << k; } *c = k == 32 ? v & 1 : 0; return 0;
	case 1: if (k < 32) { *c = v >> (k - 1) & 1; return v >> k; } *c = k == 32 ? v >> 31 : 0; return 0;
	case 2: if (k < 32) { *c = v >> (k - 1) & 1; return (uint32_t)((int32_t)v >> k); } *c = v >> 31; return (uint32_t)((int32_t)v >> 31);
	default: k &= 31; if (k) v = v >> k | v << (32 - k); *c = v >> 31; return v;
	}
}
static inline int cond(const arm7_t *s, uint32_t k) {
	switch (k) {
	case 0: return !s->z; case 1: return !!s->z; case 2: return (int)s->c; case 3: return !s->c;
	case 4: return (int)(s->n >> 31); case 5: return !(s->n >> 31); case 6: return (int)s->v; case 7: return !s->v;
	case 8: return s->c && s->z; case 9: return !s->c || !s->z; case 10: return (s->n >> 31) == s->v; case 11: return (s->n >> 31) != s->v;
	case 12: return s->z && (s->n >> 31) == s->v; case 13: return !s->z || (s->n >> 31) != s->v; case 14: return 1;
	}
	return 0;
}
static uint32_t ldm(arm7_t *s, uint32_t a, uint32_t list, int user) { /* returns r15's new value, or 1 */
	uint32_t pc = 1, k, m = s->mode;
	if (user) set_mode(s, USR);
	for (k = 0; k < 15; k++) if (list >> k & 1) s->r[k] = rd32(s, a), a += 4;
	if (list >> 15) pc = rd32(s, a) & ~1u;
	if (user) set_mode(s, m);
	return pc;
}
static void stm(arm7_t *s, uint32_t a, uint32_t list, int user, uint32_t pc) {
	uint32_t k, m = s->mode;
	if (user) set_mode(s, USR);
	for (k = 0; k < 15; k++) if (list >> k & 1) wr32(s, a, s->r[k]), a += 4;
	if (list >> 15) wr32(s, a, pc);
	if (user) set_mode(s, m);
}
static void undefined(arm7_t *s, uint32_t op, uint32_t at, uint32_t next) {
	if (!s->bad) s->bad = "undefined instruction", s->bad_pc = at, s->bad_op = op;
	enter(s, UND, 4, next);
}

static void do_arm(arm7_t *s, uint32_t op) { /* r[15] is this one + 4 */
	uint32_t *r = s->r, pc8 = r[15] + 4, rn = op >> 16 & 15, rd = op >> 12 & 15, rm = op & 15;
#define R(k, more) ((k) == 15 ? pc8 + (more) : r[k])
	switch (op >> 25 & 7) {
	case 0:
		if ((op & 0x90) == 0x90) {
			if (!(op & 0x60)) {
				if ((op & 0x0fc00000) == 0) { /* mul, mla */
					uint32_t v = r[rm] * r[op >> 8 & 15] + (op >> 21 & 1 ? r[rd] : 0);
					r[rn] = v;
					if (op >> 20 & 1) s->n = s->z = v;
				} else if ((op & 0x0f800000) == 0x00800000) {
					uint64_t v = op >> 22 & 1 ? (uint64_t)((int64_t)(int32_t)r[rm] * (int32_t)r[op >> 8 & 15]) : (uint64_t)r[rm] * r[op >> 8 & 15];
					if (op >> 21 & 1) v += (uint64_t)r[rn] << 32 | r[rd];
					r[rd] = (uint32_t)v, r[rn] = (uint32_t)(v >> 32);
					if (op >> 20 & 1) s->n = (uint32_t)(v >> 32), s->z = v != 0;
				} else if ((op & 0x0fb00f00) == 0x01000000) { /* swp */
					uint32_t a = R(rn, 0), v = r[rm];
					if (op >> 22 & 1) { uint32_t o = rd8(s, a); wr8(s, a, v), r[rd] = o; }
					else { uint32_t o = rd32r(s, a); wr32(s, a, v), r[rd] = o; }
				} else undefined(s, op, r[15] - 4, r[15]);
				return;
			}
			{ /* half words, signed bytes */
				uint32_t o = op >> 22 & 1 ? (op >> 4 & 0xf0) | rm : r[rm], b = R(rn, 0), a = op >> 23 & 1 ? b + o : b - o, at = op >> 24 & 1 ? a : b, v;
				if (op >> 20 & 1) {
					v = (op >> 5 & 3) == 1 ? rd16(s, at) : (op >> 5 & 3) == 2 ? (uint32_t)(int32_t)(int8_t)rd8(s, at) : (uint32_t)(int32_t)(int16_t)rd16(s, at);
					if (!(op >> 24 & 1) || (op >> 21 & 1)) r[rn] = a;
					r[rd] = v;
				} else {
					if ((op >> 5 & 3) != 1) { undefined(s, op, r[15] - 4, r[15]); return; }
					wr16(s, at, R(rd, 4));
					if (!(op >> 24 & 1) || (op >> 21 & 1)) r[rn] = a;
				}
			}
			return;
		}
		/* fall through */
	case 1: {
		uint32_t a, b, c = s->c, v = 0, k = op >> 21 & 15, fl = op >> 20 & 1, more = 0;
		if (!fl && (k & 12) == 8) { /* mrs, msr, bx */
			if ((op & 0x0ffffff0) == 0x012fff10) { uint32_t to = R(rm, 0); s->t = to & 1, r[15] = to & ~(to & 1 ? 1u : 3u); return; }
			if ((op & 0x0fbf0fff) == 0x010f0000) { r[rd] = op >> 22 & 1 ? s->spsr[bank_of(s->mode)] : arm7_cpsr(s); return; }
			if ((op & 0x0db0f000) == 0x0120f000) {
				uint32_t x = op >> 25 & 1 ? ((op & 255) >> (op >> 7 & 30) | ((op >> 7 & 30) ? (op & 255) << (32 - (op >> 7 & 30)) : 0)) : r[rm], m = 0;
				if (op >> 19 & 1) m |= 0xff000000u;
				if ((op >> 16 & 1) && s->mode != USR) m |= 0xff;
				if (op >> 22 & 1) { uint32_t *p = &s->spsr[bank_of(s->mode)]; *p = (*p & ~m) | (x & m); }
				else set_cpsr(s, (arm7_cpsr(s) & ~(m & ~0x20u)) | (x & m & ~0x20u));
				return;
			}
			undefined(s, op, r[15] - 4, r[15]);
			return;
		}
		if (op >> 25 & 1) { uint32_t q = op >> 7 & 30; b = op & 255; if (q) b = b >> q | b << (32 - q), c = b >> 31; }
		else if (op >> 4 & 1) { uint32_t q = r[op >> 8 & 15] & 255; more = 4, b = R(rm, 4); if (q) b = shift(b, op >> 5 & 3, q, &c); }
		else {
			uint32_t q = op >> 7 & 31;
			b = R(rm, 0);
			if (q) b = shift(b, op >> 5 & 3, q, &c);
			else if (op & 0x60) { if ((op & 0x60) == 0x60) { uint32_t o = b; b = b >> 1 | s->c << 31, c = o & 1; } else b = shift(b, op >> 5 & 3, 32, &c); }
		}
		a = R(rn, more);
		if (unlikely(rd == 15 && fl)) fl = 2;
#define LOGIC(x) do { v = (x); if (fl == 1) s->n = s->z = v, s->c = c; } while (0)
		switch (k) {
		case 0: LOGIC(a & b); break; case 1: LOGIC(a ^ b); break;
		case 2: v = adc(s, a, ~b, 1, fl == 1); break; case 3: v = adc(s, b, ~a, 1, fl == 1); break;
		case 4: v = adc(s, a, b, 0, fl == 1); break; case 5: v = adc(s, a, b, s->c, fl == 1); break;
		case 6: v = adc(s, a, ~b, s->c, fl == 1); break; case 7: v = adc(s, b, ~a, s->c, fl == 1); break;
		case 8: v = a & b, s->n = s->z = v, s->c = c; return; case 9: v = a ^ b, s->n = s->z = v, s->c = c; return;
		case 10: (void)adc(s, a, ~b, 1, 1); return; case 11: (void)adc(s, a, b, 0, 1); return;
		case 12: LOGIC(a | b); break; case 13: LOGIC(b); break; case 14: LOGIC(a & ~b); break; case 15: LOGIC(~b); break;
		}
		if (unlikely(rd == 15)) { if (fl) set_cpsr(s, s->spsr[bank_of(s->mode)]); r[15] = v & ~(s->t ? 1u : 3u); return; }
		r[rd] = v;
		return;
	}
	case 2: case 3: {
		uint32_t o, b = R(rn, 0), a, at, v, dummy;
		if (op >> 25 & 1) {
			uint32_t q = op >> 7 & 31;
			if (op >> 4 & 1) { undefined(s, op, r[15] - 4, r[15]); return; }
			o = r[rm];
			if (q) o = shift(o, op >> 5 & 3, q, &dummy);
			else if (op & 0x60) o = (op & 0x60) == 0x60 ? o >> 1 | s->c << 31 : shift(o, op >> 5 & 3, 32, &dummy);
		} else o = op & 0xfff;
		a = op >> 23 & 1 ? b + o : b - o, at = op >> 24 & 1 ? a : b;
		if (op >> 20 & 1) {
			v = op >> 22 & 1 ? rd8(s, at) : rd32r(s, at);
			if (!(op >> 24 & 1) || (op >> 21 & 1)) r[rn] = a;
			if (unlikely(rd == 15)) r[15] = v & ~3u; else r[rd] = v;
		} else {
			v = R(rd, 4);
			if (op >> 22 & 1) wr8(s, at, v); else wr32(s, at, v);
			if (!(op >> 24 & 1) || (op >> 21 & 1)) r[rn] = a;
		}
		return;
	}
	case 4: {
		uint32_t list = op & 0xffff, b = r[rn], n = (uint32_t)__builtin_popcount(list) * 4, lo, end, user = op >> 22 & 1;
		if (op >> 23 & 1) lo = b + (op >> 24 & 1) * 4, end = b + n; else lo = b - n + (op >> 24 & 1 ? 0 : 4), end = b - n;
		if (op >> 20 & 1) {
			uint32_t pc;
			if (op >> 21 & 1) r[rn] = end;
			pc = ldm(s, lo, list, user && !(list >> 15));
			if (pc != 1) { if (user) set_cpsr(s, s->spsr[bank_of(s->mode)]); r[15] = pc & ~(s->t ? 1u : 3u); }
		} else {
			if ((op >> 21 & 1) && (list & ((1u << rn) - 1))) { /* (its own register, not the first: the new value) */
				if (list >> rn & 1) { r[rn] = end, stm(s, lo, list, (int)user, pc8 + 4); return; }
			}
			stm(s, lo, list, (int)user, pc8 + 4);
			if (op >> 21 & 1) r[rn] = end;
		}
		return;
	}
	case 5:
		if (op >> 24 & 1) r[14] = r[15];
		r[15] = pc8 + (uint32_t)((int32_t)(op << 8) >> 6);
		return;
	case 7:
		if (op >> 24 & 1) { enter(s, SVC, 8, r[15]); return; }
		/* fall through */
	default: undefined(s, op, r[15] - 4, r[15]);
	}
}

static void do_thumb(arm7_t *s, uint32_t op) { /* r[15] is this one + 2 */
	uint32_t *r = s->r, pc4 = r[15] + 2, d = op & 7, m = op >> 3 & 7, c = s->c;
	switch (op >> 11) {
	case 0: case 1: case 2: {
		uint32_t q = op >> 6 & 31, v = r[m], how = op >> 11;
		if (q || how) v = shift(v, (int)how, q ? q : 32, &c);
		r[d] = s->n = s->z = v, s->c = c;
		return;
	}
	case 3: { uint32_t b = op >> 10 & 1 ? op >> 6 & 7 : r[op >> 6 & 7]; r[d] = op >> 9 & 1 ? adc(s, r[m], ~b, 1, 1) : adc(s, r[m], b, 0, 1); return; }
	case 4: r[op >> 8 & 7] = s->n = s->z = op & 255; return;
	case 5: (void)adc(s, r[op >> 8 & 7], ~(op & 255), 1, 1); return;
	case 6: r[op >> 8 & 7] = adc(s, r[op >> 8 & 7], op & 255, 0, 1); return;
	case 7: r[op >> 8 & 7] = adc(s, r[op >> 8 & 7], ~(op & 255), 1, 1); return;
	case 8:
		if (op >> 10 & 1) {
			uint32_t a = (op & 7) | (op >> 4 & 8), b = op >> 3 & 15, v = b == 15 ? pc4 : r[b];
			switch (op >> 8 & 3) {
			case 0: v += a == 15 ? pc4 : r[a]; if (a == 15) r[15] = v & ~1u; else r[a] = v; return;
			case 1: (void)adc(s, a == 15 ? pc4 : r[a], ~v, 1, 1); return;
			case 2: if (a == 15) r[15] = v & ~1u; else r[a] = v; return;
			default: s->t = v & 1, r[15] = v & ~(v & 1 ? 1u : 3u); return;
			}
		} else {
			uint32_t a = r[d], b = r[m], v, q = b & 255;
			switch (op >> 6 & 15) {
			case 0: v = a & b; break; case 1: v = a ^ b; break;
			case 2: v = q ? shift(a, 0, q, &c) : a, s->c = c; break; case 3: v = q ? shift(a, 1, q, &c) : a, s->c = c; break;
			case 4: v = q ? shift(a, 2, q, &c) : a, s->c = c; break; case 7: v = q ? shift(a, 3, q, &c) : a, s->c = c; break;
			case 5: r[d] = adc(s, a, b, s->c, 1); return; case 6: r[d] = adc(s, a, ~b, s->c, 1); return;
			case 8: s->n = s->z = a & b; return; case 9: r[d] = adc(s, 0, ~b, 1, 1); return;
			case 10: (void)adc(s, a, ~b, 1, 1); return; case 11: (void)adc(s, a, b, 0, 1); return;
			case 12: v = a | b; break; case 13: v = a * b; break; case 14: v = a & ~b; break; default: v = ~b; break;
			}
			r[d] = s->n = s->z = v;
			return;
		}
	case 9: r[op >> 8 & 7] = rd32(s, (pc4 & ~3u) + (op & 255) * 4); return;
	case 10: case 11: {
		uint32_t a = r[m] + r[op >> 6 & 7];
		switch (op >> 9 & 7) {
		case 0: wr32(s, a, r[d]); return; case 1: wr16(s, a, r[d]); return; case 2: wr8(s, a, r[d]); return;
		case 3: r[d] = (uint32_t)(int32_t)(int8_t)rd8(s, a); return; case 4: r[d] = rd32r(s, a); return;
		case 5: r[d] = rd16(s, a); return; case 6: r[d] = rd8(s, a); return; default: r[d] = (uint32_t)(int32_t)(int16_t)rd16(s, a); return;
		}
	}
	case 12: wr32(s, r[m] + (op >> 4 & 124), r[d]); return; case 13: r[d] = rd32r(s, r[m] + (op >> 4 & 124)); return;
	case 14: wr8(s, r[m] + (op >> 6 & 31), r[d]); return; case 15: r[d] = rd8(s, r[m] + (op >> 6 & 31)); return;
	case 16: wr16(s, r[m] + (op >> 5 & 62), r[d]); return; case 17: r[d] = rd16(s, r[m] + (op >> 5 & 62)); return;
	case 18: wr32(s, r[13] + (op & 255) * 4, r[op >> 8 & 7]); return; case 19: r[op >> 8 & 7] = rd32r(s, r[13] + (op & 255) * 4); return;
	case 20: r[op >> 8 & 7] = (pc4 & ~3u) + (op & 255) * 4; return; case 21: r[op >> 8 & 7] = r[13] + (op & 255) * 4; return;
	case 22: case 23:
		if ((op & 0xff00) == 0xb000) { r[13] += op & 128 ? 0u - (op & 127) * 4 : (op & 127) * 4; return; }
		if ((op & 0xfe00) == 0xb400) { uint32_t l = (op & 255) | (op & 256) << 6; r[13] -= (uint32_t)__builtin_popcount(l) * 4; stm(s, r[13], l, 0, 0); return; }
		if ((op & 0xfe00) == 0xbc00) { uint32_t l = (op & 255) | (op & 256) << 7, a = r[13], pc; r[13] += (uint32_t)__builtin_popcount(l) * 4; pc = ldm(s, a, l, 0); if (pc != 1) r[15] = pc; return; }
		break;
	case 24: { uint32_t b = op >> 8 & 7, a = r[b], l = op & 255; stm(s, a, l, 0, 0), r[b] = a + (uint32_t)__builtin_popcount(l) * 4; return; }
	case 25: { uint32_t b = op >> 8 & 7, a = r[b], l = op & 255; r[b] = a + (uint32_t)__builtin_popcount(l) * 4; (void)ldm(s, a, l, 0); return; }
	case 26: case 27:
		if ((op >> 8 & 15) == 15) { enter(s, SVC, 8, r[15]); return; }
		if ((op >> 8 & 15) == 14) break;
		if (cond(s, op >> 8 & 15)) r[15] = pc4 + (uint32_t)((int32_t)(int8_t)(op & 255) * 2);
		return;
	case 28: r[15] = pc4 + (uint32_t)((int32_t)(op << 21) >> 20); return;
	case 30: r[14] = pc4 + (uint32_t)((int32_t)(op << 21) >> 9); return;
	case 31: { uint32_t to = r[14] + (op & 0x7ff) * 2; r[14] = r[15] | 1, r[15] = to & ~1u; return; }
	}
	undefined(s, op, r[15] - 2, r[15]);
}

int arm7_run(arm7_t *s, int steps) {
	int k = 0;
	while (k < steps) {
		if (unlikely(s->firq && !s->f)) s->halt = 0, enter(s, FIQ, 0x1c, s->r[15] + 4);
		else if (unlikely(s->irq && !s->i)) s->halt = 0, enter(s, IRQ, 0x18, s->r[15] + 4);
		if (unlikely(s->halt)) break;
		k++;
		if (unlikely(s->seen != NULL)) { uint8_t *q = s->rd[s->r[15] >> PG]; uint32_t o = q ? (uint32_t)(q + (s->r[15] & 65535) - s->seen_mem) >> 2 : 0; if (q && o < s->seen_n) s->seen[o >> 3] |= (uint8_t)(1u << (o & 7)); }
		if (s->t) { uint32_t op = rd16(s, s->r[15]); s->r[15] += 2; do_thumb(s, op); }
		else { uint32_t op = rd32(s, s->r[15]); s->r[15] += 4; if (likely(op >> 28 == 14) || cond(s, op >> 28)) do_arm(s, op); }
	}
	s->count += (uint64_t)k;
	return k;
}
