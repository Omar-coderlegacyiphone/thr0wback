/* PodOS: our own little iPod-style system for Thr0wback (no Apple files, no kernel changes).
 * It lives in a folder of its own. "gpuprobe show" (iOS 4's side) puts its picture file on the screen and sends the finger
 * through a pipe, the same way as for iOS 1:  podos <picture file> <pipe>
 * -DDEMO: podos-demo <events> <frames>: plays "ms kind x y" lines and writes the frames (640x960 BGRA, 30 a second). */
#include <fcntl.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>
#define W 640
#define H 960
typedef struct { int at; short w; } glyph_t;
typedef struct { const unsigned char *px; const glyph_t *g; short h, first, n; } font_t;
#include "font.h"

static uint32_t fb[W * H], body[W * H];
static int cx0, cy0, cx1 = W, cy1 = H; /* what may be drawn on */

/* ---------- drawing ---------- */
static float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
static uint32_t mix(uint32_t a, uint32_t b, float t) {
	int k = (int)(clampf(t, 0, 1) * 256), i;
	uint32_t r = 0xff000000u;
	for (i = 0; i < 24; i += 8) r |= (uint32_t)(((int)(a >> i & 255) * (256 - k) + (int)(b >> i & 255) * k) >> 8) << i;
	return r;
}
static void dot(int x, int y, uint32_t c, float a) {
	if (x < cx0 || y < cy0 || x >= cx1 || y >= cy1 || a <= 0) return;
	fb[y * W + x] = a >= 1 ? c | 0xff000000u : mix(fb[y * W + x], c, a);
}
static void rect(int x, int y, int w, int h, uint32_t top, uint32_t bot) {
	int i, j;
	for (j = 0; j < h; j++) {
		uint32_t c = top == bot ? top : mix(top, bot, (float)j / (float)h);
		for (i = 0; i < w; i++) dot(x + i, y + j, c, 1);
	}
}
/* a box with round corners, its center, half its size, the corners' radius */
static float d_box(float x, float y, float hw, float hh, float r) {
	float a = fabsf(x) - hw + r, b = fabsf(y) - hh + r, m = a > 0 ? a : 0, n = b > 0 ? b : 0;
	return sqrtf(m * m + n * n) + (a > b ? (a < 0 ? a : 0) : (b < 0 ? b : 0)) - r;
}
static void rbox(float x, float y, float w, float h, float r, uint32_t top, uint32_t bot, float a) {
	int i, j;
	for (j = (int)y - 1; j <= (int)(y + h) + 1; j++)
		for (i = (int)x - 1; i <= (int)(x + w) + 1; i++)
			dot(i, j, mix(top, bot, ((float)j - y) / h), a * clampf(0.5f - d_box((float)i + 0.5f - x - w / 2, (float)j + 0.5f - y - h / 2, w / 2, h / 2, r), 0, 1));
}
static void disc(float x, float y, float r, uint32_t top, uint32_t bot, float a) { rbox(x - r, y - r, 2 * r, 2 * r, r, top, bot, a); }
static void tri(float x, float y, float s, int left, uint32_t c, float a) { /* a small play arrow */
	int i, j;
	for (j = (int)-s; j <= (int)s; j++)
		for (i = 0; i <= (int)(s * 1.7f) + 1; i++) {
			float e = (s - fabsf((float)j)) * 1.7f - (float)i;
			dot((int)x + (left ? -i : i), (int)y + j, c, a * clampf(e + 0.5f, 0, 1));
		}
}
static void line(float ax, float ay, float bx, float by, float r, uint32_t c, float a) {
	int i, j, x0 = (int)(fminf(ax, bx) - r) - 1, x1 = (int)(fmaxf(ax, bx) + r) + 1, y0 = (int)(fminf(ay, by) - r) - 1, y1 = (int)(fmaxf(ay, by) + r) + 1;
	float dx = bx - ax, dy = by - ay, l = dx * dx + dy * dy + 0.001f;
	for (j = y0; j <= y1; j++)
		for (i = x0; i <= x1; i++) {
			float px = (float)i + 0.5f - ax, py = (float)j + 0.5f - ay, t = clampf((px * dx + py * dy) / l, 0, 1);
			dot(i, j, c, a * clampf(0.5f + r - sqrtf((px - t * dx) * (px - t * dx) + (py - t * dy) * (py - t * dy)), 0, 1));
		}
}
static int text_w(const font_t *f, const char *s) {
	int w = 0;
	for (; *s; s++) if (*s >= f->first && *s < f->first + f->n) w += f->g[*s - f->first].w;
	return w;
}
static void text(const font_t *f, int x, int y, const char *s, uint32_t c, float a) {
	int i, j;
	for (; *s; s++) {
		const glyph_t *g;
		if (*s < f->first || *s >= f->first + f->n) continue;
		g = f->g + (*s - f->first);
		for (j = 0; j < f->h; j++)
			for (i = 0; i < g->w + 4; i++) {
				int v = f->px[g->at + j * (g->w + 4) + i];
				if (v) dot(x + i - 2, y + j, c, a * (float)v / 255);
			}
		x += g->w;
	}
}
static void text_mid(const font_t *f, int x, int y, const char *s, uint32_t c, float a) { text(f, x - text_w(f, s) / 2, y, s, c, a); }

/* ---------- the body ---------- */
#define SX 26 /* the screen's glass */
#define SY 30
#define SW 588
#define SH 440
#define BAR 40
#define WX 320.0f /* the wheel */
#define WY 716.0f
#define WR 208.0f
#define WB 76.0f
typedef struct { const char *name; uint32_t top, bot, wheel, wheel2, mark, mid, mid2; } color_t;
static const color_t colors[] = {
	{"Silver", 0xe9ebee, 0xb4b8bf, 0xfdfdfe, 0xeceef1, 0x9aa0a8, 0xdfe2e6, 0xc6cad0},
	{"Black", 0x45474c, 0x17181a, 0x2b2c30, 0x1d1e21, 0xd6d8dc, 0x4a4c52, 0x2c2d31},
	{"Red & Black", 0x2a2b2e, 0x0b0b0c, 0xd2222e, 0xa9121d, 0xffffff, 0x2f3033, 0x131416},
	{"Blue", 0x7fb4ea, 0x2f6fb5, 0xf4f8fd, 0xdfe9f5, 0x5b87b8, 0x8dbcec, 0x5a92d2},
};
#define NCOLORS ((int)(sizeof colors / sizeof *colors))
static int color, pressed; /* pressed: 1 menu, 2 next, 3 back, 4 play, 5 the middle */
static void make_body(void) {
	const color_t *c = &colors[color];
	cx0 = cy0 = 0, cx1 = W, cy1 = H;
	rect(0, 0, W, H, c->top, c->bot);
	rbox(SX - 12, SY - 12, SW + 24, SH + 24, 20, 0x050506, 0x1b1c1f, 1);
	disc(WX, WY + 2, WR + 3, 0x000000, 0xffffff, 0.22f);
	disc(WX, WY, WR, c->wheel, c->wheel2, 1);
	disc(WX, WY, WB + 2, 0x000000, 0xffffff, 0.25f);
	disc(WX, WY, WB, pressed == 5 ? c->mid2 : c->mid, pressed == 5 ? c->mid : c->mid2, 1);
	text_mid(&F_menu, (int)WX, (int)(WY - 158), "MENU", c->mark, pressed == 1 ? 0.45f : 1);
	{
		float a = pressed == 2 ? 0.45f : 1, x = WX + 126;
		tri(x, WY, 10, 0, c->mark, a), tri(x + 16, WY, 10, 0, c->mark, a), rect((int)x + 34, (int)WY - 10, 4, 21, mix(c->wheel, c->mark, a), mix(c->wheel, c->mark, a));
		a = pressed == 3 ? 0.45f : 1, x = WX - 126;
		tri(x, WY, 10, 1, c->mark, a), tri(x - 16, WY, 10, 1, c->mark, a), rect((int)x - 37, (int)WY - 10, 4, 21, mix(c->wheel, c->mark, a), mix(c->wheel, c->mark, a));
		a = pressed == 4 ? 0.45f : 1;
		tri(WX - 20, WY + 142, 10, 0, c->mark, a);
		rect((int)WX + 6, (int)WY + 132, 5, 21, mix(c->wheel2, c->mark, a), mix(c->wheel2, c->mark, a)), rect((int)WX + 16, (int)WY + 132, 5, 21, mix(c->wheel2, c->mark, a), mix(c->wheel2, c->mark, a));
	}
	memcpy(body, fb, sizeof fb);
}

/* ---------- the pages ---------- */
enum { P_MAIN, P_MUSIC, P_EXTRAS, P_SETTINGS, P_COLORS, P_BRICK, P_CLOCK, P_STOPW, P_ABOUT, P_LEAVE, P_COUNT };
typedef struct { const char *t; int to; } item_t;
static const item_t i_main[] = {{"Music", P_MUSIC}, {"Extras", P_EXTRAS}, {"Settings", P_SETTINGS}, {"Clock", P_CLOCK}, {"Back to iOS 4", P_LEAVE}};
static const item_t i_extras[] = {{"Brick", P_BRICK}, {"Stopwatch", P_STOPW}, {"Clock", P_CLOCK}};
static const item_t i_settings[] = {{"Color", P_COLORS}, {"Clock: 12 hours", -1}, {"About", P_ABOUT}};
static const item_t i_colors[] = {{"Silver", -2}, {"Black", -2}, {"Red & Black", -2}, {"Blue", -2}};
static const item_t i_leave[] = {{"Stay here", -3}, {"Restart to iOS 4", -4}};
static const struct { const char *title; const item_t *it; int n; } pages[P_COUNT] = {
	{"PodOS", i_main, 5}, {"Music", NULL, 0}, {"Extras", i_extras, 3}, {"Settings", i_settings, 3}, {"Color", i_colors, 4},
	{"Brick", NULL, 0}, {"Clock", NULL, 0}, {"Stopwatch", NULL, 0}, {"About", NULL, 0}, {"Back to iOS 4", i_leave, 2},
};
static int stack[8], sel[8], depth, h24, leave;
static int from, from_sel, slide_dir; /* the page that slides out */
static long now_ms, slide_at = -1000;
static int wall_h, wall_m, wall_s;
static long sw_at, sw_sum;
static int sw_on, dirty = 1;
#define SLIDE 260
static void go(int page, int dir) {
	from = stack[depth], from_sel = sel[depth], slide_dir = dir, slide_at = now_ms;
	if (dir > 0 && depth < 7) stack[++depth] = page, sel[depth] = page == P_COLORS ? color : 0;
	else if (dir < 0 && depth) depth--;
	else slide_at = now_ms - SLIDE;
}

/* ---------- Brick ---------- */
#define BC 10
#define BRW 5
static const uint32_t brick_c[BRW] = {0xd9434e, 0xf0883a, 0xf2c23c, 0x4fae5b, 0x3f87d6};
static struct { unsigned char on[BRW][BC]; float x, y, vx, vy, pad; int left, score, balls, state; long at; } br; /* state 0: waits, 1: runs, 2: over */
static void brick_new(int all) {
	if (all) memset(br.on, 1, sizeof br.on), br.left = BRW * BC, br.score = 0, br.balls = 3, br.pad = SW / 2;
	br.state = 0, br.x = br.pad, br.y = SH - 40, br.vx = 0.24f, br.vy = -0.4f, br.at = now_ms;
}
static void brick_step(float dt) {
	float bw = (float)SW / BC, top = BAR + 26, bh = 24;
	int c, r;
	if (br.state != 1) { if (!br.state) br.x = br.pad; return; }
	br.x += br.vx * dt, br.y += br.vy * dt;
	if (br.x < 9) br.x = 9, br.vx = fabsf(br.vx);
	if (br.x > SW - 9) br.x = SW - 9, br.vx = -fabsf(br.vx);
	if (br.y < BAR + 9) br.y = BAR + 9, br.vy = fabsf(br.vy);
	if (br.vy > 0 && br.y > SH - 33 && br.y < SH - 14 && fabsf(br.x - br.pad) < 62) br.vy = -fabsf(br.vy), br.vx = clampf((br.x - br.pad) / 62 * 0.42f, -0.42f, 0.42f), br.y = SH - 33;
	if (br.y > SH + 12) {
		if (--br.balls <= 0) br.state = 2;
		else brick_new(0);
		return;
	}
	if (br.y < top || br.y >= top + bh * BRW) return;
	r = (int)((br.y - top) / bh), c = (int)(br.x / bw);
	if (r < 0 || r >= BRW || c < 0 || c >= BC || !br.on[r][c]) return;
	br.on[r][c] = 0, br.vy = -br.vy, br.score += 10 * (BRW - r);
	if (!--br.left) br.state = 2;
}

/* ---------- a page's picture: x is where it slides ---------- */
static void icon(int page, int row, int x, int y) { /* the right half */
	uint32_t k = 0xffffff;
	float cx = (float)x, cy = (float)y;
	int to = pages[page].it ? pages[page].it[row].to : 0;
	if (page == P_COLORS) {
		const color_t *c = &colors[row];
		rbox(cx - 62, cy - 104, 124, 208, 16, c->top, c->bot, 1), rbox(cx - 50, cy - 92, 100, 76, 5, 0x101113, 0x2a2c30, 1);
		disc(cx, cy + 46, 44, c->wheel, c->wheel2, 1), disc(cx, cy + 46, 16, c->mid, c->mid2, 1);
	} else if (to == P_MUSIC) {
		line(cx - 34, cy + 52, cx - 34, cy - 58, 6, k, 1), line(cx + 46, cy + 34, cx + 46, cy - 76, 6, k, 1);
		line(cx - 34, cy - 56, cx + 46, cy - 74, 12, k, 1), disc(cx - 54, cy + 54, 25, k, 0xe6ecf5, 1), disc(cx + 26, cy + 36, 25, k, 0xe6ecf5, 1);
	} else if (to == P_BRICK || to == P_EXTRAS) {
		int i, j;
		for (j = 0; j < 3; j++) for (i = 0; i < 4; i++) rbox(cx - 96 + (float)i * 49, cy - 84 + (float)j * 27, 45, 23, 4, mix(brick_c[j * 2], k, 0.15f), brick_c[j * 2], 1);
		disc(cx + 18, cy + 34, 11, k, 0xdfe6ef, 1), rbox(cx - 42, cy + 74, 84, 14, 7, k, 0xd4dbe5, 1);
	} else if (to == P_CLOCK || to == P_STOPW) {
		float h = ((float)(wall_h % 12) + (float)wall_m / 60) / 12 * 6.2832f, m = (float)wall_m / 60 * 6.2832f;
		int i;
		if (to == P_STOPW) rbox(cx - 13, cy - 112, 26, 26, 5, k, 0xd4dbe5, 1);
		disc(cx, cy, 88, k, 0xdde4ed, 1), disc(cx, cy, 76, 0x2c3a4d, 0x1b2532, 1);
		for (i = 0; i < 12; i++) disc(cx + sinf((float)i * 0.5236f) * 64, cy - cosf((float)i * 0.5236f) * 64, i % 3 ? 2.5f : 4.5f, k, k, 1);
		if (to == P_STOPW) h = 0, m = 1.05f;
		line(cx, cy, cx + sinf(h) * 38, cy - cosf(h) * 38, 5, k, 1), line(cx, cy, cx + sinf(m) * 56, cy - cosf(m) * 56, 3.5f, k, 1), disc(cx, cy, 8, 0xd9434e, 0xd9434e, 1);
	} else if (to == P_LEAVE || to == -4) {
		int i;
		for (i = 0; i < 40; i++) { float a = 0.7f + (float)i * 0.125f, b = a + 0.125f; line(cx + sinf(a) * 58, cy - cosf(a) * 58, cx + sinf(b) * 58, cy - cosf(b) * 58, 8, k, 1); }
		line(cx + sinf(0.7f) * 58, cy - cosf(0.7f) * 58, cx + 6, cy - 52, 8, k, 1), line(cx + sinf(0.7f) * 58, cy - cosf(0.7f) * 58, cx + 50, cy - 82, 8, k, 1);
	} else { /* sliders: settings */
		int i;
		static const int at[3] = {38, -30, 14};
		for (i = 0; i < 3; i++) rbox(cx - 80, cy - 62 + (float)i * 56, 160, 12, 6, 0xc9d3e0, k, 0.8f), disc(cx + (float)at[i], cy - 56 + (float)i * 56, 19, k, 0xd4dbe5, 1);
	}
}
static void page_draw(int page, int row, int x, int live) {
	char b[64];
	int i, y0 = SY + BAR, mid = x + SW / 2;
	if (pages[page].it) {
		int n = pages[page].n, half = SW / 2;
		rect(x, y0, half, SH - BAR, 0xffffff, 0xffffff);
		rect(x + half, y0, SW - half, SH - BAR, 0x6d8db5, 0x263a57);
		icon(page, row, x + half + (SW - half) / 2, y0 + (SH - BAR) / 2);
		for (i = 0; i < n; i++) {
			const char *t = pages[page].it[i].t;
			int y = y0 + i * 50, on = i == row;
			if (pages[page].it[i].to == -1) t = h24 ? "Clock: 24 hours" : "Clock: 12 hours";
			if (on) rect(x, y, half, 50, 0x5fb0ee, 0x1f6fc4);
			text(&F_menu, x + 14, y + 10, t, on ? 0xffffff : 0x111214, 1);
			if (page == P_COLORS ? i == color : pages[page].it[i].to >= 0) {
				if (page == P_COLORS) line(x + half - 34, y + 26, x + half - 27, y + 33, 2, on ? 0xffffff : 0x1f6fc4, 1), line(x + half - 27, y + 33, x + half - 15, y + 17, 2, on ? 0xffffff : 0x1f6fc4, 1);
				else line(x + half - 24, y + 17, x + half - 16, y + 25, 1.8f, on ? 0xffffff : 0x8a9099, 1), line(x + half - 16, y + 25, x + half - 24, y + 33, 1.8f, on ? 0xffffff : 0x8a9099, 1);
			}
		}
		return;
	}
	rect(x, y0, SW, SH - BAR, 0xffffff, page == P_BRICK ? 0xffffff : 0xdfe6ef);
	if (page == P_MUSIC) {
		text_mid(&F_menu, mid, y0 + 130, "No songs yet", 0x111214, 1);
		text_mid(&F_small, mid, y0 + 176, "Music comes in the next part.", 0x555b64, 1);
	} else if (page == P_ABOUT) {
		static const char *const l[4][2] = {{"Name", "PodOS"}, {"Version", "0.1"}, {"Lives in", "a folder"}, {"Kernel", "iOS 4's own"}};
		for (i = 0; i < 4; i++) text(&F_menu, x + 40, y0 + 40 + i * 58, l[i][0], 0x111214, 1), text(&F_menu, x + SW - 40 - text_w(&F_menu, l[i][1]), y0 + 40 + i * 58, l[i][1], 0x1f6fc4, 1);
		text_mid(&F_small, mid, y0 + 310, "Made for Thr0wback. No Apple files inside.", 0x555b64, 1);
	} else if (page == P_CLOCK) {
		int h = h24 ? wall_h : wall_h % 12 ? wall_h % 12 : 12;
		snprintf(b, sizeof b, h24 ? "%02d:%02d:%02d" : "%d:%02d:%02d", h, wall_m, wall_s);
		text_mid(&F_big, mid, y0 + 130, b, 0x1c2a3c, 1);
		if (!h24) text_mid(&F_menu, mid, y0 + 236, wall_h < 12 ? "AM" : "PM", 0x1f6fc4, 1);
	} else if (page == P_STOPW) {
		long t = sw_sum + (sw_on ? now_ms - sw_at : 0), s = t / 1000;
		snprintf(b, sizeof b, "%02d:%02d:%02d", (int)(s / 60 % 60), (int)(s % 60), (int)(t % 1000 / 10));
		text_mid(&F_big, mid, y0 + 120, b, 0x1c2a3c, 1);
		text_mid(&F_small, mid, y0 + 244, sw_on ? "Middle button: stop" : t ? "Middle: go on    Play: back to 0" : "Middle button: start", 0x555b64, 1);
	} else if (page == P_BRICK) {
		float bw = (float)SW / BC;
		int r, c;
		if (!live && !br.left && !br.score) return;
		for (r = 0; r < BRW; r++) for (c = 0; c < BC; c++) if (br.on[r][c])
			rbox((float)x + (float)c * bw + 2, (float)(SY + BAR + 26 + r * 24) + 2, bw - 4, 20, 4, mix(brick_c[r], 0xffffff, 0.22f), brick_c[r], 1);
		rbox((float)x + br.pad - 54, (float)SY + SH - 24, 108, 13, 6, 0x4b5563, 0x1f2937, 1);
		if (br.state != 2) disc((float)x + br.x, (float)SY + br.y, 8.5f, 0x374151, 0x111827, 1);
		if (br.state != 1) {
			text_mid(&F_menu, mid, y0 + 196, !br.state ? "Press the middle button" : br.left ? "Game over" : "You won!", 0x111214, 1);
			if (br.state == 2) text_mid(&F_small, mid, y0 + 236, "Middle button: again", 0x555b64, 1);
		}
	}
}
static void draw(void) {
	float t = clampf((float)(now_ms - slide_at) / SLIDE, 0, 1);
	int p = stack[depth], x, i;
	char b[24];
	const char *title = pages[p].title;
	memcpy(fb, body, sizeof fb);
	cx0 = SX, cx1 = SX + SW, cy0 = SY, cy1 = SY + SH;
	t = 1 - (1 - t) * (1 - t) * (1 - t);
	x = SX + (int)((1 - t) * (float)(slide_dir * SW));
	if (t < 1) page_draw(from, from_sel, x - slide_dir * SW, 0);
	page_draw(p, sel[depth], x, 1);
	rect(SX, SY, SW, BAR, 0xf6f8fa, 0xc3cbd6), rect(SX, SY + BAR - 1, SW, 1, 0x8d97a5, 0x8d97a5);
	if (p == P_BRICK) {
		snprintf(b, sizeof b, "%d", br.score), text(&F_menu, SX + 14, SY + 4, b, 0x1c2a3c, 1);
		for (i = 0; i < br.balls; i++) disc((float)(SX + SW - 24 - i * 24), SY + 20, 8, 0x374151, 0x111827, 1);
	} else {
		int h = h24 ? wall_h : wall_h % 12 ? wall_h % 12 : 12;
		snprintf(b, sizeof b, "%d:%02d", h, wall_m), text(&F_small, SX + SW - 14 - text_w(&F_small, b), SY + 8, b, 0x1c2a3c, 1);
	}
	text_mid(&F_menu, SX + SW / 2, SY + 4, title, 0x1c2a3c, 1);
	cx0 = cy0 = 0, cx1 = W, cy1 = H;
}

/* ---------- the finger ---------- */
static struct { int down, mid, turned; float last, sum, all; long at; } fg;
static void turn(int d) { /* one step of the wheel */
	int p = stack[depth];
	if (p == P_BRICK) { br.pad = clampf(br.pad + (float)d * 13, 54, SW - 54); return; }
	if (pages[p].it) sel[depth] = (int)clampf((float)(sel[depth] + d), 0, (float)(pages[p].n - 1));
}
static void press(int k) {
	int p = stack[depth];
	if (k == 1) { if (depth) { if (p == P_BRICK && br.state == 1) br.state = 0, brick_new(0); go(0, -1); } return; }
	if (p == P_STOPW && k == 4 && !sw_on) { sw_sum = 0; return; }
	if (k != 5) return;
	if (p == P_STOPW) { if (sw_on) sw_sum += now_ms - sw_at, sw_on = 0; else sw_at = now_ms, sw_on = 1; return; }
	if (p == P_BRICK) { if (br.state == 2) brick_new(1); else br.state = 1; return; }
	if (pages[p].it) {
		int to = pages[p].it[sel[depth]].to;
		if (to == P_BRICK) brick_new(1);
		if (to >= 0) go(to, 1);
		else if (to == -1) h24 = !h24;
		else if (to == -2) color = sel[depth], make_body();
		else if (to == -3) go(0, -1);
		else if (to == -4) leave = 1;
	}
}
static void finger(int kind, float x, float y) { /* 1 down, 2 moved, 3 up; x, y: 0 to 1 */
	float dx = x * W - WX, dy = y * H - WY, r = sqrtf(dx * dx + dy * dy), a = atan2f(dx, -dy); /* (0: up, then to the right) */
	int step = stack[depth] == P_BRICK ? 1 : 0;
	dirty = 1;
	if (kind == 1) {
		memset(&fg, 0, sizeof fg);
		if (r > WR + 24) return;
		fg.down = 1, fg.at = now_ms, fg.mid = r < WB, fg.last = a;
		pressed = fg.mid ? 5 : fabsf(a) < 0.6f ? 1 : fabsf(a) > 2.54f ? 4 : fabsf(a - 1.571f) < 0.5f ? 2 : fabsf(a + 1.571f) < 0.5f ? 3 : 0;
		make_body();
	} else if (kind == 2 && fg.down && !fg.mid) {
		float d = a - fg.last, each = step ? 0.1f : 0.42f;
		if (r < WB * 0.55f) return; /* (too near the middle: the turn can't be read) */
		if (d > 3.1416f) d -= 6.2832f;
		if (d < -3.1416f) d += 6.2832f;
		fg.last = a, fg.all += fabsf(d), fg.sum += d;
		if (!fg.turned && fg.all < 0.14f) return;
		if (!fg.turned) { fg.turned = 1; if (pressed) pressed = 0, make_body(); }
		while (fg.sum >= each) fg.sum -= each, turn(1);
		while (fg.sum <= -each) fg.sum += each, turn(-1);
	} else if (kind == 3) {
		int k = pressed;
		if (!fg.down) return;
		fg.down = 0;
		if (pressed) pressed = 0, make_body();
		if (k && !fg.turned && now_ms - fg.at < 1500) press(k);
	}
}
static int tick(float dt) { /* 1: something changed */
	static int was_s = -1;
	int p = stack[depth], r = dirty || now_ms - slide_at < SLIDE + 60;
	dirty = 0;
	if (p == P_BRICK) {
		float l;
		int was = br.state;
		for (l = dt > 100 ? 100 : dt; l > 0; l -= 8) brick_step(l < 8 ? l : 8);
		r |= br.state == 1 || was != br.state;
	}
	if (wall_s != was_s) r |= p == P_CLOCK || !wall_s || was_s < 0, was_s = wall_s;
	return r || (p == P_STOPW && sw_on);
}

#ifdef DEMO
int main(int argc, char **argv) {
	FILE *e = argc > 2 ? fopen(argv[1], "r") : NULL, *o = argc > 2 ? fopen(argv[2], "wb") : NULL;
	long t = 0, end = 0;
	int kind = 0, have, f, bot = 0;
	float x = 0, y = 0, fx = 0, fy = 0, an = 0;
	if (!e || !o) return 1;
	make_body();
	have = fscanf(e, "%ld %d %f %f", &t, &kind, &x, &y) == 4;
	for (f = 0; !leave; f++) {
		now_ms = f * 100L / 3, wall_h = 9, wall_m = 41, wall_s = (int)(now_ms / 1000 % 60);
		for (; have && t <= now_ms; have = fscanf(e, "%ld %d %f %f", &t, &kind, &x, &y) == 4) {
			if (kind == 9) { end = 1; break; } /* the end */
			if (kind == 8) { bot = x > 0, an = 1; continue; } /* (from here the finger turns the wheel after the ball) */
			finger(kind, x, y), fx = x, fy = y;
		}
		if (end) break;
		if (bot && stack[depth] == P_BRICK) {
			float d = br.x + br.vx * 50 - br.pad + sinf((float)now_ms / 700) * 40;
			int k;
			for (k = 0; k < 4 && fabsf(d) > 13; k++) an += d > 0 ? 0.1f : -0.1f, d += d > 0 ? -13 : 13, fx = (WX + sinf(an) * 142) / W, fy = (WY - cosf(an) * 142) / H, finger(fg.down ? 2 : 1, fx, fy);
		} else if (bot) bot = 0;
		(void)tick(33.3f), draw();
		if (fg.down) disc(fx * W, fy * H, 34, 0x2f8fff, 0x2f8fff, 0.38f); /* (the finger, for the film) */
		if (fwrite(fb, sizeof fb, 1, o) != 1) return 1;
	}
	printf("frames %d, page %d row %d, score %d, balls %d, leave %d, color %d\n", f, stack[depth], sel[depth], br.score, br.balls, leave, color);
	return fclose(o) || fclose(e);
}
#else
typedef struct { uint32_t sign; int kind; float x, y; uint32_t ms; } rec_t; /* (gpuprobe.c's trec_t) */
static int put(int fd, uint32_t *hd) { /* the picture, gpuprobe show's way: an odd number while it's being written */
	hd[1] |= 1;
	if (pwrite(fd, hd, 64, 0) != 64 || pwrite(fd, fb, sizeof fb, 64) != (ssize_t)sizeof fb) return 1;
	hd[1]++;
	return pwrite(fd, hd, 64, 0) != 64;
}
int main(int argc, char **argv) {
	uint32_t hd[16] = {0x53314254u, 0, W, H, W * 4, 0x2000};
	int pic, in;
	long last = 0;
	struct timeval a, n;
	if (argc < 3) return printf("podos <picture file> <pipe>\n"), 1;
	pic = open(argv[1], O_WRONLY | O_CREAT, 0644), in = open(argv[2], O_RDWR | O_NONBLOCK);
	if (pic < 0 || in < 0) return printf("PodOS: can't open %s\n", pic < 0 ? argv[1] : argv[2]), 1;
	gettimeofday(&a, NULL);
	make_body();
	while (!leave) {
		rec_t v;
		time_t t = time(NULL);
		struct tm *m = localtime(&t);
		gettimeofday(&n, NULL);
		now_ms = (long)(n.tv_sec - a.tv_sec) * 1000 + (long)(n.tv_usec - a.tv_usec) / 1000;
		if (m) wall_h = m->tm_hour, wall_m = m->tm_min, wall_s = m->tm_sec;
		while (read(in, &v, sizeof v) == (ssize_t)sizeof v)
			if (v.sign == 0x48435554u && v.kind >= 1 && v.kind <= 3 && v.x >= 0 && v.x <= 1 && v.y >= 0 && v.y <= 1) finger(v.kind, v.x, v.y);
		if (tick((float)(now_ms - last))) {
			draw();
			if (put(pic, hd)) return printf("PodOS: can't write its picture\n"), 1;
		}
		last = now_ms;
		usleep(12000);
	}
	printf("PodOS: back to iOS 4\n");
	return 0;
}
#endif
