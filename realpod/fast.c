/* The iPod's code on this phone's own chip. The iPhone 4's chip still knows the iPod's (older) language, so its code is copied, a
 * piece at a time, with small changes: its memory is somewhere else, and what asks for a part of the iPod, or what only a boss may
 * do, goes to the pretend chip (arm7.c) for that one step. Thumb code is written as ARM code. Our own code.
 *
 * While a piece runs: r0-r8 are the iPod's own, r9 r12 r14 are free, r10 = its memory's map, r11 = its state (arm7_t); its r9-r14
 * wait in the state. The flags are the iPod's flags. */
#include "fast.h"
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifndef __arm__
int fast_can(void) { return 0; }
int fast_on(int how, uint8_t *mem, uint32_t size) { (void)how, (void)mem, (void)size; return 0; }
void fast_off(void) {}
int fast_run(arm7_t *s, int steps) { return arm7_run(s, steps); }
int fast_where(uint32_t pc, uint32_t *key) { (void)pc, (void)key; return -1; }
void fast_say(char *o, int n) { snprintf(o, (size_t)n, "the pretend chip"); }
#else
#include <signal.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>
#ifndef MAP_ANON
#define MAP_ANON MAP_ANONYMOUS
#endif
#ifdef __APPLE__
extern void sys_icache_invalidate(void *, size_t);
#define FLUSH(p, n) sys_icache_invalidate(p, n)
#else
#define FLUSH(p, n) __builtin___clear_cache((char *)(p), (char *)(p) + (n))
#endif
#define CODE (4u << 20)
#define SLOTS 65536
#define BLOCKS 32768
#define TAB 4096
#define LONG 40 /* the iPod's steps in a piece, at most */
#define ROOM 12288 /* bytes a piece may need */
typedef struct { uint32_t *code, *out; uint32_t key; } slot_t;
typedef struct { uint32_t key; void *miss, *code; uint32_t none; } ent_t; /* (st_next loads miss, or one further: code) */
static struct {
	int how; uint8_t *mem, *mark, *ban; uint32_t size, *bits;
	uint32_t *code, *at, *end, *stubs; slot_t *slot; int slots; struct { uint8_t *a; uint32_t n, key; uint32_t *code; int next; } *blk; int blks, head[2][TAB];
	ent_t *tab[2]; arm7_t *cpu[2];
	uint64_t direct, asked; uint32_t made, flushes, banned; const char *why;
	uint32_t *enter;
} G;
enum { T0 = 12, T1 = 14, T2 = 9, S = 11, MAP = 10, AL = 14u };
#define OF(f) ((uint32_t)offsetof(arm7_t, f))

/* ---- writing code ---- */
static uint32_t *W;
static void e(uint32_t w) { *W++ = w; }
#define A(w) e(0xe0000000u | (w))
static void imm(int r, uint32_t v) { A(0x03000000u | (v >> 12 & 15) << 16 | (uint32_t)r << 12 | (v & 0xfff)); if (v >> 16) A(0x03400000u | v >> 28 << 16 | (uint32_t)r << 12 | (v >> 16 & 0xfff)); }
static void ld(int r, uint32_t of) { A(0x05900000u | S << 16 | (uint32_t)r << 12 | of); }
static void st(int r, uint32_t of) { A(0x05800000u | S << 16 | (uint32_t)r << 12 | of); }
static void to(uint32_t *from, uint32_t *at) { *from = (*from & 0xff000000u) | ((uint32_t)(at - from - 2) & 0xffffff); }
static uint32_t *jump(uint32_t cond) { e(cond << 28 | 0x0a000000u); return W - 1; }

static void write_on(uint32_t *a, uint32_t n) { if (G.how == 1) { uintptr_t p = (uintptr_t)a & ~4095u; (void)mprotect((void *)p, ((uintptr_t)a + n - p + 4095) & ~4095u, PROT_READ | PROT_WRITE); } }
static int write_off(uint32_t *a, uint32_t n) {
	int r = 0; if (G.how == 1) { uintptr_t p = (uintptr_t)a & ~4095u; r = mprotect((void *)p, ((uintptr_t)a + n - p + 4095) & ~4095u, PROT_READ | PROT_EXEC); }
	FLUSH(a, n); return r;
}

/* ---- a step of the iPod, understood ---- */
enum { K_OP, K_B, K_LR, K_ASK };
typedef struct { int kind, steps; uint32_t op, pcv, to, lr, at; uint32_t need, kill, live; } step_t;
enum { FC = 1, FV = 2, FNZ = 4, FALL = 7 };
static uint32_t cond_need(uint32_t c) { static const uint8_t n[16] = {4, 4, 1, 1, 4, 4, 2, 2, 5, 5, 6, 6, 6, 6, 0, 0}; return n[c]; }
static uint32_t thumb(uint32_t op, uint32_t *pcv) { /* the same step in ARM; 0: none */
	uint32_t d = op & 7, m = op >> 3 & 7, k = op >> 8 & 7, i8 = op & 255, x = op >> 6 & 31;
	switch (op >> 11) {
	case 0: case 1: case 2: return 0xe1b00000u | d << 12 | x << 7 | (op >> 11) << 5 | m;
	case 3: return (op >> 9 & 1 ? 0xe0500000u : 0xe0900000u) | (op >> 10 & 1) << 25 | m << 16 | d << 12 | (op >> 6 & 7);
	case 4: return 0xe3b00000u | k << 12 | i8; case 5: return 0xe3500000u | k << 16 | i8;
	case 6: return 0xe2900000u | k << 16 | k << 12 | i8; case 7: return 0xe2500000u | k << 16 | k << 12 | i8;
	case 8:
		if (op >> 10 & 1) {
			uint32_t a = (op & 7) | (op >> 4 & 8), b = op >> 3 & 15;
			switch (op >> 8 & 3) { case 0: return 0xe0800000u | a << 16 | a << 12 | b; case 1: return 0xe1500000u | a << 16 | b; case 2: return 0xe1a00000u | a << 12 | b; default: return 0xe12fff10u | b; }
		}
		switch (op >> 6 & 15) {
		case 0: return 0xe0100000u | d << 16 | d << 12 | m; case 1: return 0xe0300000u | d << 16 | d << 12 | m;
		case 2: return 0xe1b00010u | d << 12 | m << 8 | d; case 3: return 0xe1b00030u | d << 12 | m << 8 | d; case 4: return 0xe1b00050u | d << 12 | m << 8 | d;
		case 5: return 0xe0b00000u | d << 16 | d << 12 | m; case 6: return 0xe0d00000u | d << 16 | d << 12 | m; case 7: return 0xe1b00070u | d << 12 | m << 8 | d;
		case 8: return 0xe1100000u | d << 16 | m; case 9: return 0xe2700000u | m << 16 | d << 12; case 10: return 0xe1500000u | d << 16 | m; case 11: return 0xe1700000u | d << 16 | m;
		case 12: return 0xe1900000u | d << 16 | d << 12 | m; case 13: return 0xe0100090u | d << 16 | m << 8 | d; case 14: return 0xe1d00000u | d << 16 | d << 12 | m; default: return 0xe1f00000u | d << 12 | m;
		}
	case 9: *pcv &= ~3u; return 0xe59f0000u | k << 12 | i8 << 2;
	case 10: case 11: { static const uint32_t o[8] = {0xe7800000, 0xe18000b0, 0xe7c00000, 0xe19000d0, 0xe7900000, 0xe19000b0, 0xe7d00000, 0xe19000f0}; return o[op >> 9 & 7] | m << 16 | d << 12 | (op >> 6 & 7); }
	case 12: return 0xe5800000u | m << 16 | d << 12 | x << 2; case 13: return 0xe5900000u | m << 16 | d << 12 | x << 2;
	case 14: return 0xe5c00000u | m << 16 | d << 12 | x; case 15: return 0xe5d00000u | m << 16 | d << 12 | x;
	case 16: return 0xe1c000b0u | m << 16 | d << 12 | (x << 1 & 0xf0) << 4 | (x << 1 & 15); case 17: return 0xe1d000b0u | m << 16 | d << 12 | (x << 1 & 0xf0) << 4 | (x << 1 & 15);
	case 18: return 0xe58d0000u | k << 12 | i8 << 2; case 19: return 0xe59d0000u | k << 12 | i8 << 2;
	case 20: *pcv &= ~3u; return 0xe28f0f00u | k << 12 | i8; case 21: return 0xe28d0f00u | k << 12 | i8;
	case 22: case 23:
		if ((op & 0xff00) == 0xb000) return (op & 128 ? 0xe24ddf00u : 0xe28ddf00u) | (op & 127);
		if ((op & 0xfe00) == 0xb400) return 0xe92d0000u | i8 | (op & 256) << 6;
		if ((op & 0xfe00) == 0xbc00) return 0xe8bd0000u | i8 | (op & 256) << 7;
		return 0;
	case 24: return 0xe8a00000u | k << 16 | i8; case 25: return 0xe8b00000u | k << 16 | i8;
	}
	return 0;
}
static int understand(const uint8_t *q, uint32_t left, uint32_t pc, int t, step_t *o) { /* how many bytes */
	uint32_t op; memset(o, 0, sizeof *o); o->at = pc, o->steps = 1, o->kind = K_OP;
	if (t) {
		uint16_t h, g; memcpy(&h, q, 2); op = h; o->pcv = pc + 4;
		if (op >> 11 == 26 || op >> 11 == 27) { uint32_t c = op >> 8 & 15; if (c >= 14) { o->kind = K_ASK; return 2; } o->kind = K_B, o->op = c << 28, o->to = (pc + 4 + (uint32_t)((int32_t)(int8_t)(op & 255) * 2)) | 1; return 2; }
		if (op >> 11 == 28) { o->kind = K_B, o->op = AL << 28, o->to = (pc + 4 + (uint32_t)((int32_t)(op << 21) >> 20)) | 1; return 2; }
		if (op >> 11 == 30) {
			uint32_t v = pc + 4 + (uint32_t)((int32_t)(op << 21) >> 9);
			if (left >= 4 && (memcpy(&g, q + 2, 2), g >> 11 == 31)) { o->kind = K_B, o->steps = 2, o->op = AL << 28, o->to = (v + (g & 0x7ffu) * 2) | 1, o->lr = (pc + 4) | 1; return 4; }
			o->kind = K_LR, o->op = AL << 28, o->lr = v; return 2;
		}
		if (!(o->op = thumb(op, &o->pcv))) o->kind = K_ASK;
		return 2;
	}
	memcpy(&op, q, 4); o->op = op, o->pcv = pc + 8;
	if ((op >> 25 & 7) == 5) { o->kind = K_B, o->to = (pc + 8 + (uint32_t)((int32_t)(op << 8) >> 6)) & ~3u; if (op >> 24 & 1) o->lr = pc + 4; }
	return 4;
}
/* what a K_OP is, and whether this way knows it */
enum { C_DP, C_MUL, C_BX, C_MEM, C_LDM, C_NO };
static int sort(step_t *o, int t) {
	uint32_t op = o->op, rn = op >> 16 & 15, rd = op >> 12 & 15, rs = op >> 8 & 15, rm = op & 15, g = op >> 25 & 7;
	if (g == 0 && (op & 0x90) == 0x90) {
		if (!(op & 0x60)) {
			if ((op & 0x0fc00000) == 0) { if (rn == 15 || rs == 15 || rm == 15 || (op >> 21 & 1 && rd == 15) || ((rs > 8) + (rm > 8) + ((op >> 21 & 1) && rd > 8)) > 3) return C_NO; if (op >> 20 & 1) o->kill = FNZ; return C_MUL; }
			if ((op & 0x0f800000) == 0x00800000) { if (rn == 15 || rs == 15 || rm == 15 || rd == 15 || rn == rd || ((rs > 8) + (rm > 8) + (rn > 8) + (rd > 8)) > 3) return C_NO; if (op >> 20 & 1) o->kill = FNZ; return C_MUL; }
			return C_NO;
		}
		if (!(op >> 20 & 1) && (op & 0x60) != 0x20) return C_NO;
		if (rd == 15 || (!(op >> 22 & 1) && rm == 15) || (rn == 15 && (!(op >> 24 & 1) || op >> 21 & 1))) return C_NO;
		return C_MEM;
	}
	if (g < 2) {
		uint32_t k = op >> 21 & 15, fl = op >> 20 & 1;
		if (!fl && (k & 12) == 8) return (op & 0x0ffffff0) == 0x012fff10 ? C_BX : C_NO;
		if (fl && rd == 15) return C_NO;
		if (g == 0 && (op >> 4 & 1) && (rn == 15 || rm == 15 || rs == 15 || rd == 15)) return C_NO;
		if (k == 5 || k == 6 || k == 7 || (g == 0 && (op & 0xff0) == 0x60)) o->need |= FC;
		if (fl) {
			int logic = k < 2 || k == 8 || k == 9 || k >= 12;
			if (!logic) o->kill = FALL; else { o->kill = FNZ; if ((g == 1 && rs) || (g == 0 && !(op >> 4 & 1) && (op & 0xfe0))) o->kill |= FC; }
		}
		return C_DP;
	}
	if (g == 2 || g == 3) {
		if (g == 3 && ((op >> 4 & 1) || rm == 15 || (op & 0xfe0) == 0x60)) return C_NO;
		if (rn == 15 && (!(op >> 24 & 1) || op >> 21 & 1)) return C_NO;
		if (rd == 15 && (op >> 20 & 1) && (op >> 22 & 1)) return C_NO;
		return C_MEM;
	}
	if (g == 4) {
		uint32_t l = op & 0xffff; int wb = op >> 21 & 1;
		if (!l || (op >> 22 & 1) || rn == 15) return C_NO;
		if (!(op >> 20 & 1) && ((l >> 15) || (wb && (l >> rn & 1)))) return C_NO;
		(void)t; return C_LDM;
	}
	return C_NO;
}

/* ---- a piece ---- */
static struct { uint32_t *at; int live; uint32_t key; int done; } sd[LONG * 6]; static int sds;
static int cur_n, cur_live; static uint32_t cur_key;
static void side(uint32_t cond) { sd[sds].at = jump(cond), sd[sds].live = cur_live, sd[sds].key = cur_key, sd[sds++].done = cur_n; }
static int src(uint32_t g, int t, uint32_t pcv) { if (g <= 8) return (int)g; if (g == 15) imm(t, pcv); else ld(t, g * 4); return t; }
static void put(uint32_t g, int h) { if (g <= 8) { if ((int)g != h) A(0x01a00000u | g << 12 | (uint32_t)h); } else st(h, g * 4); }
static void leave(int n) { ld(T2, OF(left)); A(0x02400000u | T2 << 16 | T2 << 12 | (uint32_t)n); st(T2, OF(left)); } /* (n steps were done) */
static void leave_to(uint32_t key, int n) { /* a place that's known */
	slot_t *q = &G.slot[G.slots++]; q->code = G.enter, q->out = G.enter, q->key = key; /* (enter: set by the stubs: "ask which") */
	leave(n); imm(T0, (uint32_t)(uintptr_t)q); A(0x01a00000u | T2 << 12 | 31u << 7 | 1u << 5 | T2); A(0x07900000u | T0 << 16 | 15u << 12 | 2u << 7 | T2);
}
static void leave_at(int n) { leave(n); ld(15, OF(next)); } /* T0: where */
static int fits(uint32_t v, uint32_t *f) { uint32_t r; for (r = 0; r < 32; r += 2) { uint32_t x = r ? v << r | v >> (32 - r) : v; if (x < 256) { *f = (r / 2) << 8 | x; return 1; } } return 0; }
static void add_imm(int d, int n, uint32_t v, int up) { uint32_t f; if (fits(v, &f)) A((up ? 0x02800000u : 0x02400000u) | (uint32_t)n << 16 | (uint32_t)d << 12 | f); else { imm(T1, v); A((up ? 0x00800000u : 0x00400000u) | (uint32_t)n << 16 | (uint32_t)d << 12 | T1); } }

static void keep(void) { if (cur_live) { A(0x010f0000u | T2 << 12); st(T2, OF(fl)); } }
static void back(void) { if (cur_live) { ld(T2, OF(fl)); A(0x0128f000u | T2); } }
static void where(int wr, int size) { /* T0: the iPod's address -> T1: that piece of its memory here; or to the side */
	A(0x01a00000u | T1 << 12 | 16u << 7 | 1u << 5 | T0); if (wr) A(0x02800000u | T1 << 16 | T1 << 12 | 0x801u);
	A(0x07900000u | MAP << 16 | T1 << 12 | 2u << 7 | T1);
	A(0x03500000u | T1 << 16 | 1);
	if (size > 1) { e(0x23100000u | T0 << 16 | (uint32_t)(size - 1)); side(1); } else side(3);
}
static void do_mem(step_t *o, int t) {
	uint32_t op = o->op, rn = op >> 16 & 15, rd = op >> 12 & 15, rm = op & 15, half = (op >> 25 & 7) == 0, load = op >> 20 & 1, up = op >> 23 & 1, pre = op >> 24 & 1, wb = !pre || (op >> 21 & 1);
	uint32_t ri = half ? !(op >> 22 & 1) : op >> 25 & 1, off = half ? ((op >> 4 & 0xf0) | rm) : (op & 0xfff), sh = half ? 0 : (op & 0xfe0);
	int size = half ? ((op & 0x60) == 0x40 ? 1 : 2) : (op >> 22 & 1 ? 1 : 4), hb = src(rn, T0, o->pcv), hm, h;
	if (!pre) { if (hb != T0) A(0x01a00000u | T0 << 12 | (uint32_t)hb); }
	else if (ri) { hm = src(rm, T1, 0); A((up ? 0x00800000u : 0x00400000u) | (uint32_t)hb << 16 | T0 << 12 | sh | (uint32_t)hm); }
	else if (off || hb != T0) add_imm(T0, hb, off, (int)up);
	keep(); where(!load, size);
	A(0x06ff0070u | T0 << 12 | T0); /* uxth */
	if (!load) { A(0x00800000u | T1 << 16 | T0 << 12 | T0); ld(T1, OF(mark)); A(0x07d00000u | T1 << 16 | T1 << 12 | 8u << 7 | 1u << 5 | T0); A(0x03500000u | T1 << 16); side(1); }
	back();
	if (load) {
		h = wb || rd > 8 ? T2 : (int)rd;
		if (half) A(0x01900000u | T1 << 16 | (uint32_t)h << 12 | (op & 0xf0) | T0); else A((size == 1 ? 0x07d00000u : 0x07900000u) | T1 << 16 | (uint32_t)h << 12 | T0);
	} else {
		h = src(rd, T1, o->pcv + (t ? 0 : 4));
		if (half) A(0x01c000b0u | T0 << 16 | (uint32_t)h << 12); else A((size == 1 ? 0x05c00000u : 0x05800000u) | T0 << 16 | (uint32_t)h << 12);
	}
	if (wb) {
		int d = rn <= 8 ? (int)rn : T0; hb = src(rn, T0, 0);
		if (ri) { hm = src(rm, T1, 0); A((up ? 0x00800000u : 0x00400000u) | (uint32_t)hb << 16 | (uint32_t)d << 12 | sh | (uint32_t)hm); } else if (off) add_imm(d, hb, off, (int)up);
		if (rn > 8) st(T0, rn * 4);
	}
	if (load && h == T2) { if (rd == 15) { A(0x01a00000u | T0 << 12 | T2); A(0x03c00000u | T0 << 16 | T0 << 12 | 3); leave_at(cur_n + 1); } else put(rd, T2); }
}
static void do_ldm(step_t *o, int t) {
	uint32_t op = o->op, rn = op >> 16 & 15, l = op & 0xffff, load = op >> 20 & 1, up = op >> 23 & 1, pre = op >> 24 & 1, n = (uint32_t)__builtin_popcount(l) * 4, k, low = l & 0x1ff; int hb = src(rn, T0, 0);
	if (up) A(0x02800000u | (uint32_t)hb << 16 | T0 << 12 | (pre ? 4 : 0)); else A(0x02400000u | (uint32_t)hb << 16 | T0 << 12 | (pre ? n : n - 4));
	keep(); where(!load, 4);
	if (n > 4) { A(0x02800000u | T0 << 16 | T2 << 12 | (n - 4)); A(0x00200000u | T2 << 16 | T2 << 12 | T0); A(0x01b00000u | T2 << 12 | 16u << 7 | 1u << 5 | T2); side(1); }
	A(0x06ff0070u | T0 << 12 | T0); A(0x00800000u | T1 << 16 | T0 << 12 | T0);
	if (!load) {
		ld(T1, OF(mark)); A(0x07d00000u | T1 << 16 | T2 << 12 | 8u << 7 | 1u << 5 | T0); A(0x03500000u | T2 << 16); side(1);
		if (n > 4) { A(0x02800000u | T0 << 16 | T2 << 12 | (n - 4)); A(0x07d00000u | T1 << 16 | T2 << 12 | 8u << 7 | 1u << 5 | T2); A(0x03500000u | T2 << 16); side(1); }
	}
	back();
	if (low) A((load ? 0x08b00000u : 0x08a00000u) | T0 << 16 | low);
	for (k = 9; k < 15; k++) if (l >> k & 1) { if (load) A(0x04900000u | T0 << 16 | T2 << 12 | 4), st(T2, k * 4); else ld(T2, k * 4), A(0x04800000u | T0 << 16 | T2 << 12 | 4); }
	if (l >> 15) A(0x05900000u | T0 << 16 | T1 << 12);
	if ((op >> 21 & 1) && !(l >> rn & 1)) { int d = rn <= 8 ? (int)rn : T2; if (rn > 8) ld(T2, rn * 4); A((up ? 0x02800000u : 0x02400000u) | (uint32_t)d << 16 | (uint32_t)d << 12 | n); if (rn > 8) st(T2, rn * 4); }
	if (l >> 15) { A(0x03c00000u | T1 << 16 | T0 << 12 | (t ? 1 : 3)); if (t) A(0x03800000u | T0 << 16 | T0 << 12 | 1); leave_at(cur_n + 1); }
}
static void do_dp(step_t *o, int t, uint32_t cond) {
	uint32_t op = o->op, rn = op >> 16 & 15, rd = op >> 12 & 15, rs = op >> 8 & 15, rm = op & 15, k = op >> 21 & 15, w = op & 0x03f00000u; int g = op >> 25 & 1, reg = !g && (op >> 4 & 1), h, d = rd <= 8 ? (int)rd : T0;
	if (k != 13 && k != 15) h = src(rn, T0, o->pcv), w |= (uint32_t)h << 16;
	if (g) w |= op & 0xfff;
	else { h = src(rm, T1, o->pcv), w |= (op & 0xff0) | (uint32_t)h; if (reg) h = src(rs, T2, 0), w = (w & ~0xf00u) | (uint32_t)h << 8; }
	if ((k & 12) == 8) { e(cond << 28 | w); return; }
	e(cond << 28 | w | (uint32_t)d << 12);
	if (rd == 15) { if (t) A(0x03800000u | T0 << 16 | T0 << 12 | 1); else A(0x03c00000u | T0 << 16 | T0 << 12 | 3); leave_at(cur_n + 1); }
	else if (rd > 8) st(T0, rd * 4);
}
static void do_mul(step_t *o) {
	uint32_t op = o->op, r0 = op >> 16 & 15, r1 = op >> 12 & 15, rs = op >> 8 & 15, rm = op & 15; int lg = op >> 23 & 1, acc = op >> 21 & 1, fr[3] = {T0, T1, T2}, f = 0, h[16], i; uint32_t w;
	for (i = 0; i < 16; i++) h[i] = i <= 8 ? i : -1;
#define USE(g, load) do { if (h[g] < 0) { h[g] = fr[f++]; if (load) ld(h[g], (g) * 4); } } while (0)
	USE(rm, 1); USE(rs, 1);
	if (lg) { USE(r1, acc); USE(r0, acc); w = (op & 0x00f000f0u) | (uint32_t)h[r0] << 16 | (uint32_t)h[r1] << 12; }
	else { if (acc) USE(r1, 1); w = op & 0x003000f0u; if (acc) w |= (uint32_t)h[r1] << 12; if (h[r0] < 0) h[r0] = f < 3 ? fr[f] : T0; w |= (uint32_t)h[r0] << 16; }
	A(w | (uint32_t)h[rs] << 8 | (uint32_t)h[rm]);
	if (r0 > 8) st(h[r0], r0 * 4);
	if (lg && r1 > 8) st(h[r1], r1 * 4);
}
static int plain(const step_t *o) { /* only r0-r8 and nothing more to do: its own condition can stay */
	uint32_t op = o->op, k = op >> 21 & 15; int g = op >> 25 & 1;
	return ((k & 12) == 8 || (op >> 12 & 15) <= 8) && (k == 13 || k == 15 || (op >> 16 & 15) <= 8) && (g || ((op & 15) <= 8 && (!(op >> 4 & 1) || (op >> 8 & 15) <= 8)));
}

static void flush(void) {
	int i; uint32_t k;
	for (i = 0; i < G.blks; i++) for (k = (uint32_t)(G.blk[i].a - G.mem) >> 2; k <= ((uint32_t)(G.blk[i].a - G.mem) + G.blk[i].n - 1) >> 2; k++) G.bits[k >> 5] = 0, G.mark[k >> 6] = 0;
	G.blks = G.slots = 0, G.at = G.stubs, G.flushes++;
	memset(G.head, 255, sizeof G.head);
	for (i = 0; i < 2; i++) { memset(G.tab[i], 0, TAB * sizeof(ent_t)); for (k = 0; k < TAB; k++) G.tab[i][k].key = 2, G.tab[i][k].miss = G.enter, G.tab[i][k].code = G.enter; } /* (2: never a place) */
}
static void touch(arm7_t *s, uint8_t *a, uint32_t n) {
	uint32_t k = (uint32_t)(a - G.mem) >> 2, z = ((uint32_t)(a - G.mem) + n - 1) >> 2; (void)s;
	for (; k <= z; k++) if (G.bits[k >> 5] >> (k & 31) & 1) { if (G.ban[k >> 6] < 200 && ++G.ban[k >> 6] == 200) G.banned++; flush(); return; }
}
static uint32_t *make(arm7_t *s, uint32_t key) { /* the piece that starts there, or NULL: ask the pretend chip */
	static step_t v[LONG]; uint32_t pc = key & ~1u, t = key & 1, room = 65536 - (pc & 65535), used = 0; int n = 0, i, c, done = 0, over = 0; uint32_t *start, live; uint8_t *q = s->rd[pc >> PG]; ent_t *x;
	if (!q) return NULL;
	q += pc & 65535;
	if (q < G.mem || q >= G.mem + G.size) return NULL;
	if (G.at + ROOM / 4 > G.end || G.slots + 2 * LONG > SLOTS || G.blks >= BLOCKS) flush();
	while (n < LONG && !over && used + (t ? 2 : 4) <= room) {
		if (G.ban[(uint32_t)(q + used - G.mem) >> 8] >= 200) break; /* (that code changes all the time) */
		used += (uint32_t)understand(q + used, room - used, pc + used, (int)t, &v[n]);
		c = v[n].kind == K_OP && v[n].op >> 28 != 15 ? sort(&v[n], (int)t) : C_NO;
		if (v[n].kind == K_OP && v[n].op >> 28 == 15) v[n].kind = K_LR, v[n].op = AL << 28; /* never: nothing */
		else if (v[n].kind == K_OP && c == C_NO) v[n].kind = K_ASK;
		if (v[n].kind == K_ASK) over = 1;
		else if (v[n].op >> 28 == AL && (v[n].kind == K_B || (v[n].kind == K_OP && (c == C_BX || ((c == C_DP && (v[n].op >> 21 & 12) != 8) && (v[n].op >> 12 & 15) == 15) || (c == C_MEM && (v[n].op >> 20 & 1) && (v[n].op >> 12 & 15) == 15) || (c == C_LDM && (v[n].op >> 20 & 1) && (v[n].op >> 15 & 1)))))) over = 1;
		else if (s->seen && (v[n].kind == K_B || c == C_BX || v[n].op >> 28 != AL)) over = 1; /* (look.c: only what is really done) */
		v[n].to = v[n].kind == K_OP ? (uint32_t)c : v[n].to; n++;
	}
	if (!n) return NULL;
	/* which flags are still needed after each step, from the end */
	live = FALL;
	for (i = n - 1; i >= 0; i--) {
		uint32_t cd = v[i].op >> 28; int lv = v[i].kind == K_B || v[i].kind == K_ASK || (v[i].kind == K_OP && (v[i].to == C_BX || (v[i].to == C_DP && (v[i].op >> 12 & 15) == 15) || (v[i].to == C_MEM && (v[i].op >> 12 & 15) == 15) || (v[i].to == C_LDM && (v[i].op >> 15 & 1))));
		v[i].live = lv ? FALL : live;
		if (lv) live = FALL; else { if (cd == AL) live &= ~v[i].kill; live |= v[i].need | cond_need(cd); }
	}
	start = W = G.at; write_on(start, ROOM); sds = 0;
	for (i = 0; i < n; i++) {
		step_t *o = &v[i]; uint32_t cd = o->op >> 28, *skip = NULL;
		cur_n = done, cur_live = (int)o->live, cur_key = o->at | t;
		if (o->kind == K_ASK) { imm(T0, cur_key); imm(T2, (uint32_t)done); ld(15, OF(side)); break; }
		if (o->kind == K_OP && o->to == C_DP && cd != AL && plain(o)) { do_dp(o, (int)t, cd); done += o->steps; continue; }
		if (cd != AL) skip = jump(cd ^ 1);
		if (o->kind == K_LR) { if (o->lr) imm(T0, o->lr), st(T0, 56); }
		else if (o->kind == K_B) { if (o->lr) imm(T0, o->lr), st(T0, 56); leave_to(o->to, done + o->steps); }
		else switch (o->to) {
		case C_DP: do_dp(o, (int)t, AL); break; case C_MUL: do_mul(o); break; case C_MEM: do_mem(o, (int)t); break; case C_LDM: do_ldm(o, (int)t); break;
		case C_BX: { int h = src(o->op & 15, T0, o->pcv); if (h != T0) A(0x01a00000u | T0 << 12 | (uint32_t)h); leave_at(done + 1); break; }
		}
		if (skip) to(skip, W);
		done += o->steps;
	}
	if (!over) leave_to((pc + used) | t, done);
	else if (v[n - 1].op >> 28 != AL && v[n - 1].kind != K_ASK) leave_to((pc + used) | t, done);
	for (i = 0; i < sds; i++) {
		to(sd[i].at, W); if (sd[i].live) ld(T2, OF(fl)), A(0x0128f000u | T2);
		imm(T0, sd[i].key); imm(T2, (uint32_t)sd[i].done); ld(15, OF(side));
	}
	if ((uint32_t)(W - start) * 4 > ROOM) G.why = "a piece too long";
	if (write_off(start, (uint32_t)(W - start) * 4)) { /* (only what was written: the phone stops at a page that never was, 2.99) */ G.why = "iOS 4 didn't let a piece be code"; return NULL; }
	G.at = W; G.made++;
	i = G.head[s->who][key >> 2 & (TAB - 1)]; G.blk[G.blks].a = q, G.blk[G.blks].n = used, G.blk[G.blks].key = key, G.blk[G.blks].code = start, G.blk[G.blks].next = i, G.head[s->who][key >> 2 & (TAB - 1)] = G.blks++;
	{ uint32_t k = (uint32_t)(q - G.mem) >> 2, z = ((uint32_t)(q - G.mem) + used - 1) >> 2; for (; k <= z; k++) G.bits[k >> 5] |= 1u << (k & 31), G.mark[k >> 6] = 1; }
	if (s->seen) { uint32_t k = (uint32_t)(q - s->seen_mem) >> 2, z = ((uint32_t)(q - s->seen_mem) + used - 1) >> 2; for (; k <= z && k < s->seen_n; k++) s->seen[k >> 3] |= (uint8_t)(1u << (k & 7)); }
	x = &G.tab[s->who][key >> 1 & (TAB - 1)]; x->key = key, x->code = start;
	return start;
}
static uint32_t *find(arm7_t *s, uint32_t key) {
	ent_t *x = &G.tab[s->who][key >> 1 & (TAB - 1)]; int i;
	if (x->key == key) return x->code;
	for (i = G.head[s->who][key >> 2 & (TAB - 1)]; i >= 0; i = G.blk[i].next) if (G.blk[i].key == key) { x->key = key; return x->code = G.blk[i].code; }
	return make(s, key);
}

static void (*go_in)(arm7_t *, uint8_t **);
static uint32_t *st_next, *st_side;
static void stubs(void) {
	uint32_t *save, *j;
	W = G.code; write_on(W, 4096);
	/* in: r0 the state, r1 the map */
	go_in = (void (*)(arm7_t *, uint8_t **))(uintptr_t)W;
	A(0x092d4ff0u); A(0x024dd004u); A(0x01a0b000u); A(0x01a0a001u); ld(T0, OF(apsr)); A(0x0128f000u | T0); A(0x089b01ffu); ld(15, OF(go));
	/* a known place, but which piece? T0: its slot (or, from next, 0: the place is in key) */
	G.enter = W; st(T0, OF(slot));
	save = W; A(0x088b01ffu); A(0x010f0000u | T0 << 12); st(T0, OF(apsr)); A(0x028dd004u); A(0x08bd8ff0u);
	/* a place in T0 */
	st_next = W; st(T0, OF(key)); A(0x07e00050u | 11u << 16 | T1 << 12 | 1u << 7 | T0); ld(T2, OF(tab)); A(0x00800000u | T2 << 16 | T1 << 12 | 4u << 7 | T1);
	A(0x05900000u | T1 << 16 | T2 << 12); A(0x00200000u | T2 << 16 | T2 << 12 | T0); A(0x016f0f10u | T2 << 12 | T2); A(0x01a00000u | T2 << 12 | 5u << 7 | 1u << 5 | T2);
	ld(T0, OF(left)); A(0x01c00000u | T2 << 16 | T2 << 12 | 31u << 7 | 1u << 5 | T0); A(0x00800000u | T1 << 16 | T1 << 12 | 2u << 7 | T2); imm(T0, 0); A(0x05900000u | T1 << 16 | 15u << 12 | 4);
	/* one step for the pretend chip: T0 where, T2 how many were done */
	st_side = W; st(T0, OF(key)); st(T2, OF(done)); imm(T0, 1); st(T0, OF(slot)); j = jump(AL); to(j, save);
	(void)write_off(G.code, (uint32_t)(W - G.code) * 4);
	G.stubs = G.code + 1024; G.end = G.code + CODE / 4;
}
static int child_ok(int how) { /* tried in a program of its own: iOS 4 may stop it */
	int st = 0; pid_t c = fork(); if (c < 0) return 0;
	if (!c) {
		uint32_t *p = mmap(NULL, 8192, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0); int i; signal(SIGSEGV, SIG_DFL), signal(SIGBUS, SIG_DFL), signal(SIGILL, SIG_DFL); alarm(5);
		if (p == MAP_FAILED) _exit(1);
		if (how == 2 && mprotect(p, 8192, 7)) _exit(1);
		for (i = 0; i < 3; i++) {
			if (how == 1 && mprotect(p, 4096, PROT_READ | PROT_WRITE)) _exit(1);
			p[0] = 0xe3a00000u | (uint32_t)(i + 3), p[1] = 0xe12fff1e;
			if (how == 1 && mprotect(p, 4096, PROT_READ | PROT_EXEC)) _exit(1);
			FLUSH(p, 8); if (((int (*)(void))(uintptr_t)p)() != i + 3) _exit(1);
		}
		_exit(77);
	}
	while (waitpid(c, &st, 0) < 0) ;
	return WIFEXITED(st) && WEXITSTATUS(st) == 77;
}
int fast_can(void) { fflush(stdout); return child_ok(2) ? 2 : child_ok(1) ? 1 : 0; }
void fast_off(void) {
	int i; for (i = 0; i < 2; i++) { if (G.cpu[i]) G.cpu[i]->mark = NULL; free(G.tab[i]); }
	if (G.code) (void)munmap(G.code, CODE);
	if (G.mark) free(G.mark);
	free(G.ban), free(G.bits), free(G.slot), free(G.blk); memset(&G, 0, sizeof G);
}
int fast_on(int how, uint8_t *mem, uint32_t size) {
	void *p; fast_off(); if (!how) return 0;
	p = mmap(NULL, CODE, how == 2 ? 7 : PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
	if (p == MAP_FAILED) { p = mmap(NULL, CODE, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0); if (p == MAP_FAILED || (how == 2 && mprotect(p, CODE, 7))) return 0; }
	memset(p, 0, CODE); /* (every page is there now) */
	G.code = p, G.how = how, G.mem = mem, G.size = size;
	G.mark = calloc(1, size / 256 + 2), G.ban = calloc(1, size / 256 + 2), G.bits = calloc(1, size / 32 + 8), G.slot = malloc(SLOTS * sizeof(slot_t)), G.blk = malloc(BLOCKS * sizeof *G.blk), G.tab[0] = malloc(TAB * sizeof(ent_t)), G.tab[1] = malloc(TAB * sizeof(ent_t));
	if (!G.mark || !G.ban || !G.bits || !G.slot || !G.blk || !G.tab[0] || !G.tab[1] || ((uintptr_t)mem & 255)) { fast_off(); return 0; }
	stubs(); flush(); G.flushes = 0; return 1;
}
int fast_run(arm7_t *s, int steps) {
	int k = 0;
	if (!G.how) return arm7_run(s, steps);
	s->brk = 0;
	if (!s->mark) { G.cpu[s->who] = s, s->mark = G.mark - ((uintptr_t)G.mem >> 8), s->touch = touch, s->tab = G.tab[s->who], s->next = st_next, s->side = st_side; }
	while (k < steps && !s->bad && !s->brk) {
		uint32_t *p, key; slot_t *q;
		if (s->flush) s->flush = 0, flush();
		if ((s->firq && !s->f) || (s->irq && !s->i) || s->halt) { int r = arm7_run(s, 1); k += r; if (!r) break; continue; }
		key = s->r[15] | s->t;
		if (G.why || !(p = find(s, key))) { k += arm7_run(s, 1); G.asked++; continue; }
		s->left = steps - k, s->go = p, s->apsr = arm7_cpsr(s) & 0xf0000000u;
		for (;;) {
			go_in(s, s->rd);
			q = s->slot;
			if ((uintptr_t)q < 2) break;
			if (s->left < 0) break; /* (enough for now) */
			{ uint32_t f = G.flushes, kk = q->key; if (!(p = find(s, kk))) break; if (f == G.flushes) q->code = p; s->go = p; }
		}
		s->n = s->apsr, s->z = !(s->apsr >> 30 & 1), s->c = s->apsr >> 29 & 1, s->v = s->apsr >> 28 & 1;
		{ int d = steps - k - s->left; if (q == (slot_t *)1) d += (int)s->done; k += d, s->count += (uint64_t)d, G.direct += (uint64_t)d; }
		key = (uintptr_t)q < 2 ? s->key : q->key; s->t = key & 1, s->r[15] = key & ~(key & 1 ? 1u : 3u);
		if (q == (slot_t *)1) { if (k >= steps && s->done) continue; k += arm7_run(s, 1); G.asked++; }
	}
	return k;
}
int fast_where(uint32_t pc, uint32_t *key) { /* a crash there: in which piece, how far */
	int i, b = -1; if (!G.how || pc < (uint32_t)(uintptr_t)G.code || pc >= (uint32_t)(uintptr_t)G.code + CODE) return -1;
	for (i = 0; i < G.blks; i++) if ((uint32_t)(uintptr_t)G.blk[i].code <= pc && (b < 0 || G.blk[i].code > G.blk[b].code)) b = i;
	*key = b < 0 ? 0 : G.blk[b].key; return b < 0 ? (int)(pc - (uint32_t)(uintptr_t)G.code) : (int)(pc - (uint32_t)(uintptr_t)G.blk[b].code);
}
void fast_say(char *o, int n) {
	if (!G.how) { snprintf(o, (size_t)n, "the pretend chip"); return; }
	snprintf(o, (size_t)n, "the real chip (%s): %u million steps on it, %u million asked; %u pieces, %u times all new, %u kept out%s%s", G.how == 2 ? "written any time" : "written, then run", (unsigned)(G.direct >> 20), (unsigned)(G.asked >> 20), G.made, G.flushes, G.banned, G.why ? "; stopped: " : "", G.why ? G.why : "");
}
#endif
