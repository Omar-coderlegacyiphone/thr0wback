/* See look.h. The software lives at the start of its memory; its functions are found by the calls to them. */
#include "look.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define BYTES ((POD_RAM + POD_IRAM) / 32)
static char *out; static int outn, outs;
static void P(const char *f, ...) __attribute__((format(printf, 1, 2)));
static void P(const char *f, ...) { va_list v; int n; if (outn > outs - 300) return; va_start(v, f); n = vsnprintf(out + outn, (size_t)(outs - outn), f, v); va_end(v); if (n > 0) outn += n; }
static uint32_t W(ipod_t *p, uint32_t a) { uint32_t v; memcpy(&v, p->ram + (a & (POD_RAM - 1) & ~3u), 4); return v; }
int look_on(ipod_t *p) {
	int c; if (!p->seen && !(p->seen = calloc(1, BYTES))) return 0;
	for (c = 0; c < 2; c++) p->cpu[c].seen_mem = p->ram, p->cpu[c].seen_n = BYTES * 8, p->cpu[c].seen = p->seen;
	look_clear(p); return 1;
}
void look_clear(ipod_t *p) { memset(p->seen, 0, BYTES); p->cpu[0].flush = p->cpu[1].flush = 1; }
int look_did(ipod_t *p, uint32_t a) { uint32_t o = (a & (POD_RAM - 1)) >> 2; return p->seen[o >> 3] >> (o & 7) & 1; }

static uint8_t *starts; /* a bit for each word that's called */
static uint32_t len;
static int is_call(uint32_t w) { return w >> 28 != 15 && (w >> 24 & 15) == 11; }
static uint32_t goes(uint32_t a, uint32_t w) { return a + 8 + (uint32_t)((int32_t)(w << 8) >> 6); }
static void functions(ipod_t *p) {
	uint32_t a, t; len = p->soft & ~3u; free(starts); if (!(starts = calloc(1, len / 32 + 1))) { len = 0; return; }
	for (a = 0; a < len; a += 4) { uint32_t w = W(p, a); if (is_call(w) && (t = goes(a, w)) < len) starts[t >> 5] |= (uint8_t)(1u << (t >> 2 & 7));
		t = w & ~0x10000000u; if (t && t < len && !(t & 3) && ((W(p, t) & 0xffff4000) == 0xe92d4000 || W(p, t) == 0xe52de004)) starts[t >> 5] |= (uint8_t)(1u << (t >> 2 & 7)); /* (its address is written down somewhere) */ }
}
static uint32_t next(uint32_t a, uint32_t most) { uint32_t z = a + 4; while (z < a + most && z < len && !(starts[z >> 5] >> (z >> 2 & 7) & 1)) z += 4; return z; } /* the next function, or not that far */
static uint32_t top(ipod_t *p, uint32_t a) { /* the function it's in */
	uint32_t b = a & ~3u, i, w, push = 0;
	for (i = 0; i < 3000 && b < len; i++, b -= 4) {
		if (starts[b >> 5] >> (b >> 2 & 7) & 1) return push && push - b > 40 ? push : b;
		w = W(p, b); if (!push && (((w & 0xffff4000) == 0xe92d4000) || w == 0xe52de004)) push = b;
		if (push && push - b > 40) return push;
		if (b < 4) break;
	}
	return push ? push : a;
}
uint32_t look_top(ipod_t *p, uint32_t a) { return top(p, a & ~0x10000000u); }
static void code(ipod_t *p, uint32_t a, uint32_t z) { /* its steps; "." before one that was never done */
	uint32_t i; for (i = 0; a < z; a += 4, i++) { if (i % 12 == 0) P("\n   %x:", (unsigned)a); P(" %s%x", look_did(p, a) ? "" : ".", (unsigned)W(p, a)); }
}
static int flip(ipod_t *p, uint32_t f, uint32_t x, uint32_t goal, look_flip_t *o, int deep) { /* the step in f that keeps it from x */
	uint32_t a, w, run = x, t, end;
	if (look_did(p, x)) { w = W(p, x); if (w >> 28 == 14 || w >> 28 == 15) return 0; *o = (look_flip_t){x, w, (w & 0x0fffffff) | 0xe0000000, goal}; return 1; } /* (a call that's only made if ...) */
	while (run > f && !look_did(p, run - 4)) { w = W(p, run - 4); if (w >> 24 == 0xea || (w & 0xffff8000) == 0xe8bd8000 || w == 0xe12fff1e) break; run -= 4; }
	if (run > f && look_did(p, run - 4)) { a = run - 4, w = W(p, a); if ((w >> 24 & 15) == 10 && w >> 28 < 14) { *o = (look_flip_t){a, w, 0xe1a00000, goal}; return 1; } } /* it always jumps over it */
	for (end = x + 4; end < x + 4000 && end < len; end += 4) if (starts[end >> 5] >> (end >> 2 & 7) & 1) break; /* (the function's end) */
	for (a = f; a < end; a += 4) { w = W(p, a); if (look_did(p, a) && (w >> 24 & 15) == 10 && w >> 28 < 14 && (t = goes(a, w)) >= run && t <= x) { *o = (look_flip_t){a, w, (w & 0x0fffffff) | 0xe0000000, goal}; return 1; } } /* it never jumps to it */
	for (a = f; a < end && deep; a += 4) { w = W(p, a); if (!look_did(p, a) && (w >> 24 & 15) == 10 && w >> 28 < 15 && (a < run || a > x) && (t = goes(a, w)) >= run && t <= x && flip(p, f, a, goal, o, deep - 1)) return 1; } /* what would jump there isn't done either */
	return 0;
}
#define MANY 70
int look_wheel(ipod_t *p, char *o, int n, look_flip_t *fl, int *fs, uint32_t *never, int *nevers) {
	struct { uint32_t f, from; int deep; } q[MANY]; int qs = 0, i, k, sites = 0; uint32_t a, b, w;
	out = o, outn = 0, outs = n, *fs = *nevers = 0; functions(p); if (!len) return 0;
	P("who talks to the wheel (its software: %x long; \".\": never done):", (unsigned)len);
	for (a = 0; a < len; a += 4) { /* 0x7000c0xx, 0x7000c1xx in its constants; or put together */
		w = W(p, a);
		if ((w & 0x0fe00fff) == 0x02800cc1 || (w & 0x0fe00fff) == 0x03800cc1) b = a;
		else { if ((w & ~0x1ffu) != 0x7000c000 || (w & 0x1ff && w < 0x7000c100)) continue; b = 0; }
		for (k = b ? 0 : 1023; k >= 0; k--) {
			uint32_t c = b ? b : a - 4 * (uint32_t)k, v; if (c > a) continue;
			if (!b) { v = W(p, c); if ((v & 0x0f7f0000) != 0x051f0000 || (v >> 23 & 1 ? c + 8 + (v & 0xfff) : c + 8 - (v & 0xfff)) != a) continue; }
			{ uint32_t f = top(p, c); if (sites++ < 60) P("%s %s%x (in %s%x: %x)", sites % 5 == 1 ? "\n " : ";", look_did(p, c) ? "" : ".", (unsigned)c, look_did(p, f) ? "" : ".", (unsigned)f, (unsigned)(b ? 0x7000c100 : w));
			  for (i = 0; i < qs && q[i].f != f; i++) ;
			  if (i == qs && qs < MANY) q[qs].f = f, q[qs].from = 0, q[qs++].deep = 0; }
		}
	}
	P("\n%d places", sites);
	for (i = 0; i < qs; i++) { /* and who calls that */
		int did = look_did(p, q[i].f), calls = 0; uint32_t f = q[i].f, z;
		P("\n%*s%s%x%s", q[i].deep + 1, "", did ? "" : ".", (unsigned)f, did ? " was done" : " never done");
		if (!did && q[i].deep < 2 && *nevers < LOOK_FLIPS) never[(*nevers)++] = f;
		if (q[i].from) P(" (it calls %x)", (unsigned)q[i].from);
		if (!q[i].deep) { z = next(f, 480); code(p, f, z); }
		if (did && q[i].deep) continue; /* (from here on it's known: it runs) */
		for (a = 0; a < len; a += 4) {
			w = W(p, a);
			if ((w >> 25 & 7) == 5 && w >> 28 != 15 && goes(a, w) == f) {
				uint32_t g = top(p, a); int x = look_did(p, a), gd = look_did(p, g); if (g == f || calls++ > 7) continue;
				P("\n%*s called at %s%x in %s%x", q[i].deep + 1, "", x ? "" : ".", (unsigned)a, gd ? "" : ".", (unsigned)g);
				if (gd && !did) { code(p, a - g > 256 ? a - 256 : g, a + 16); if (*fs < LOOK_FLIPS && flip(p, g, a, f, &fl[*fs], 3)) { P("\n   KEPT FROM IT at %x: %x", (unsigned)fl[*fs].at, (unsigned)fl[*fs].was); ++*fs; } }
				for (k = 0; k < qs && q[k].f != g; k++) ;
				if (k == qs && qs < MANY && q[i].deep < 6) q[qs].f = g, q[qs].from = f, q[qs++].deep = q[i].deep + 1;
			} else if (w == f || w == (f | 0x10000000)) { if (calls++ < 8) P("\n%*s its address is at %x (%x %x . %x %x)", q[i].deep + 1, "", (unsigned)a, (unsigned)W(p, a - 8), (unsigned)W(p, a - 4), (unsigned)W(p, a + 4), (unsigned)W(p, a + 8)); }
		}
		if (q[i].deep < 3) for (a = (len + 65535) & ~65535u; a < POD_RAM; a += 4) if (W(p, a) == f) { if (calls++ < 8) P("\n%*s its address is at %x, written later (%x %x . %x %x)", q[i].deep + 1, "", (unsigned)a, (unsigned)W(p, a - 8), (unsigned)W(p, a - 4), (unsigned)W(p, a + 4), (unsigned)W(p, a + 8)); }
		if (!calls) P("\n%*s nobody calls it by name", q[i].deep + 1, "");
	}
	P("\n"); return outn;
}
int look_new(ipod_t *p, const uint8_t *before, uint32_t handler, char *o, int n) {
	uint32_t a, was = ~0u, f, z; int k = 0; out = o, outn = 0, outs = n; if (!starts) functions(p);
	P("what the wheel makes it do (functions, and how far in):");
	for (a = 0; a < len && k < 90; a += 4) { uint32_t b = a >> 2; if (!look_did(p, a) || before[b >> 3] >> (b & 7) & 1) { was = ~0u; continue; } if (was == ~0u) { f = top(p, a); P("%s %x+%x", k++ % 10 ? "" : "\n ", (unsigned)f, (unsigned)(a - f)); } was = a; }
	handler &= ~0x10000000u; if (handler) { f = top(p, handler); z = next(handler, f + 900 - handler); P("\n its handler, %x (\".\": not done now)", (unsigned)f); code(p, f, z); }
	P("\n"); return outn;
}
int look_calls(ipod_t *p, char *o, int n) {
	int i, k; uint32_t shown[24]; int ns = 0, j; out = o, outn = 0, outs = n; if (!starts) functions(p);
	P("it asked for a restart %d times:", p->resets);
	for (i = 0; i < p->resets && i < 8; i++) {
		pod_rst_t *q = &p->rst[i]; P("\n %d: @%u us, chip %d at %x, %x; r0-r3 %x %x %x %x; calls:", i + 1, (unsigned)q->us, q->cpu, (unsigned)q->pc, (unsigned)q->v, (unsigned)q->r[0], (unsigned)q->r[1], (unsigned)q->r[2], (unsigned)q->r[3]);
		for (k = 0; k < q->n; k++) P(" %x", (unsigned)q->back[k]);
		for (k = -1; k < 5 && k < q->n; k++) {
			uint32_t at = (k < 0 ? q->pc : q->back[k] - 4) & ~0x10000000u, f; if (at >= len) continue;
			for (j = 0; j < ns && shown[j] != at; j++) ;
			if (j < ns || ns == 24) continue;
			shown[ns++] = at;
			f = top(p, at); P("\n  in %x:", (unsigned)f); code(p, at - f > 176 ? at - 176 : f, at + 20);
		}
	}
	P("\n"); return outn;
}
