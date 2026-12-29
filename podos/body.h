/* PodOS and realpod: the drawing and the iPod around the screen (each program that includes it has its own) */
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
