/* linuxbox's desktop on the glass, on its side like a PC's screen. The finger is a mouse, like on a laptop: it moves the arrow; a tap
 * is a click, held is the right button, a tap and then a slide drags. Or (the bar's button) it's where it touches: a tap clicks there,
 * a slide drags, held is the right button. With the keyboard there, the bar on top stays and the rest slides up. Our own code. */
#include "gui.h"
#include "glass.h"
#include "term.h"
#include <string.h>
#define HOLD 500000u /* held this long: the right button */
#define AGAIN 250000u /* a tap, and the finger back this soon: it drags (so a tap lets go of the button only after this) */
#define SEEN ((W - SH) / 2) /* the rows left above the keyboard */
static cpu_t *c; static void (*tick)(void);
static struct { int on, keys, mouse, off, bar, top, end, all, st, late, x0, y0, px, py, btn, moved; float x, y; uint64_t t0, tap; } g; /* st: 0 no finger, 1 down, 2 it drags, 3 the right button, 4 it moves the arrow, 5 back after a tap. late: a tap that hasn't let go yet */
void gui_new(cpu_t *cpu, void (*t)(void)) { memset(&g, 0, sizeof g); c = cpu, tick = t, g.mouse = 1, g.x = GW / 2, g.y = GH / 2; }
int gui_on(void) { return g.on; }
int gui_keys(void) { return g.on && g.keys; }
static int lim(int v, int a, int b) { return v < a ? a : v > b ? b : v; }
static void slide(void) { /* where the part under the bar starts */
	int o = g.off, y = (int)g.y;
	if (g.st == 4 && g.keys) { /* the arrow stays on the glass */
		if (y < GBAR) o = 0; else if (y < GBAR + o) o = y - GBAR; else if (y >= SEEN + o - 6) o = y + 7 - SEEN;
	} else if (g.st) return; /* (not under a finger) */
	else if (!g.keys || g.bar) o = 0;
	else if (g.end) { if (g.top < GBAR + o) o = g.top - GBAR; if (g.end > SEEN + o) o = g.end - SEEN; }
	o = lim(o, 0, GH - SEEN);
	if (o != g.off) g.off = o, g.all = 1;
}
static void send(void) { /* the arrow, where it is */
	uint8_t r[6]; int x = (int)g.x, y = (int)g.y; r[0] = 'P', r[1] = (uint8_t)g.btn, r[2] = (uint8_t)x, r[3] = (uint8_t)(x >> 8), r[4] = (uint8_t)y, r[5] = (uint8_t)(y >> 8);
	g.moved = 0; (void)cpu_rec(c, r);
}
static void soon(void) { if (cpu_recs_left(c) < 4) send(); else g.moved = 1; } /* (not faster than Linux takes them) */
static void press(int b) { if (g.moved) send(); g.btn = b, send(); }
int gui_turn(void) {
	int was = g.on;
	if (c->glass.click) c->glass.click = 0, tick();
	g.on = c->glass.on;
	if (g.on != was) { g.x = GW / 2, g.y = GH / 2, g.mouse = c->glass.mouse, g.keys = g.off = g.bar = g.st = g.late = g.btn = g.moved = 0, g.top = g.end = 0, g.all = g.on; return g.on; }
	if (!g.on) return -1;
	if (g.mouse != c->glass.mouse) { g.mouse = c->glass.mouse, g.st = g.late = 0; if (g.btn) press(0); }
	if (g.top != c->glass.top || g.end != c->glass.end) { g.top = c->glass.top, g.end = c->glass.end; if (g.end) g.bar = 0; }
	if (g.keys != c->glass.keys) { g.keys = c->glass.keys, g.all = 1, g.bar = 0; slide(); return 1; }
	if (g.st != 4) slide();
	return -1;
}
void gui_key(int k) { uint8_t r[6] = {'K', 0, 0, 0, 0, 0}; r[1] = (uint8_t)k; (void)cpu_rec(c, r); }
static void to(int sx, int sy) { int y = sy / 2; g.x = (float)lim(sx / 2, 0, GW - 1), g.y = (float)lim(y >= GBAR ? y + g.off : y, 0, GH - 1); }
/* sx, sy: on its side, 960x640 */
void gui_touch(int kind, int sx, int sy, uint64_t us) {
	int far;
	if (kind == 1) {
		g.x0 = g.px = sx, g.y0 = g.py = sy, g.t0 = us;
		if (g.mouse) { if (g.late && us - g.tap < AGAIN) g.st = 5; else { if (g.late) press(0); g.st = 1; } g.late = 0; }
		else g.st = 1, g.btn = 0, to(sx, sy), send(), g.bar = g.y < GBAR;
		return;
	}
	if (!g.st) return;
	far = (sx - g.x0) * (sx - g.x0) + (sy - g.y0) * (sy - g.y0) > (g.mouse ? 64 : 144); /* (a finger is never still) */
	if (kind == 2) {
		if (g.mouse) {
			float dx = (float)(sx - g.px), dy = (float)(sy - g.py), v = (dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy), k = v < 8 ? .55f : v < 40 ? .55f + (v - 8) * .022f : 1.25f; /* (a fast finger goes further) */
			if (g.st == 1 || g.st == 5) { if (!far) return; g.st = g.st == 5 ? 2 : 4; }
			g.px = sx, g.py = sy, g.x += dx * k, g.y += dy * k;
			if (g.x < 0) g.x = 0;
			if (g.x > GW - 1) g.x = GW - 1;
			if (g.y < 0) g.y = 0;
			if (g.y > GH - 1) g.y = GH - 1;
			soon(); if (g.st == 4) slide();
		} else {
			if (g.st == 1) { if (!far) return; g.st = 2, press(1); }
			to(sx, sy), soon();
		}
	} else if (kind == 3) {
		if (g.st == 1 || g.st == 5) { if (g.st == 5) press(0); press(1); if (g.mouse) g.late = 1, g.tap = us; else press(0); g.bar = g.y < GBAR; }
		else if (g.st != 4) press(0);
		else if (g.moved) send();
		if (g.st == 4) g.bar = 0;
		g.st = 0;
	}
}
void gui_time(uint64_t us) {
	if (g.late && us - g.tap >= AGAIN) g.late = 0, press(0);
	if (g.st == 1 && us - g.t0 > HOLD) g.st = 3, tick(), press(4);
	if (g.moved && cpu_recs_left(c) < 4) send();
}
/* the glass's rows are the desktop's columns: the top of the desktop is the glass's right side */
int gui_draw(int *y0, int *y1) {
	int a = c->glass.x0, b = c->glass.x1, h = g.keys ? SEEN : GH, x, y, ka, kb, r = 0;
	if (g.all) a = 0, b = GW;
	if (a < b) {
		const uint32_t *pic = (const uint32_t *)(const void *)(c->ram + PIC_AT);
		c->glass.x0 = 9999, c->glass.x1 = 0, g.all = 0;
		for (x = a; x < b; x++) {
			uint32_t *o = fb + x * 2 * W + W; const uint32_t *p = pic + x;
			for (y = 0; y < GBAR; y++, p += GW) o -= 2, o[0] = o[1] = *p | 0xff000000u;
			for (p += g.off * GW; y < h; y++, p += GW) o -= 2, o[0] = o[1] = *p | 0xff000000u;
			o = fb + x * 2 * W + W - 2 * h; memcpy(o + W, o, (size_t)h * 8);
		}
		*y0 = a * 2, *y1 = b * 2, r = 1;
	}
	if (g.keys && kbd_draw(&ka, &kb)) {
		for (x = 0; x < SW; x++) { uint32_t *o = fb + x * W + SH; const uint32_t *p = kbd_side + x; for (y = 0; y < SH; y++, p += SW) *--o = *p; }
		*y0 = 0, *y1 = H, r = 1;
	}
	return r;
}
