/* linuxbox's keyboard on the glass. A key counts where the finger leaves it (a finger that lands wrong can slide). Our own look.
 * With the desktop it lies on its side: 960 wide, drawn into kbd_side, and gui.c turns it. */
#include "term.h"
#include "font.h"
#include <string.h>
enum { K_SHIFT = 1000, K_CTRL, K_NUM, K_SYM, K_ABC, K_UP, K_DOWN, K_RIGHT, K_LEFT, K_BSP, K_RET, K_ESC, K_TAB };
typedef struct { int k; int w; const char *s; } key_t_; /* w: in 64ths of the glass */
static const key_t_ top[] = {{K_ESC, 9, "esc"}, {K_TAB, 9, "tab"}, {K_CTRL, 10, "ctrl"}, {'/', 7, 0}, {'-', 7, 0}, {K_LEFT, 5, 0}, {K_UP, 6, 0}, {K_DOWN, 6, 0}, {K_RIGHT, 5, 0}, {0, 0, 0}};
static const char *const rowsof[3][3] = {{"qwertyuiop", "asdfghjkl", "zxcvbnm"}, {"1234567890", "-/:;()$&@\"", ".,?!'*="}, {"[]{}#%^*+=", "_\\|~<>`$&@", ".,?!'/-"}};
static struct { int page, shift, ctrl, now, was, rep; uint64_t at, tap; int dirty; void (*key)(int); void (*tick)(void); int on, sy, raw; } b;
uint32_t kbd_side[SW * SH]; static uint32_t *to = fb; static int KH = 78, wide = W, ky = KY; /* where it draws, how high a key is, how wide it all is, where it starts */
/* the keys on the glass now */
static struct { int k, x, y, w, h; const char *s; } ks[48]; static int nk;
static void add(int k, int x, int y, int w, const char *s) { ks[nk].k = k, ks[nk].x = x * wide / W, ks[nk].y = y, ks[nk].w = (x + w) * wide / W - x * wide / W, ks[nk].h = KH, ks[nk].s = s, nk++; }
static void lay(void) {
	int i, x = 0, n, y = ky + (b.raw ? 3 : 8); const char *s;
	nk = 0;
	for (i = 0; top[i].w; i++) add(top[i].k, x, y, top[i].w * 10, top[i].s), x += top[i].w * 10;
	y += KH + 1;
	for (s = rowsof[b.page][0], i = 0; s[i]; i++) add(s[i], i * 64, y, 64, 0);
	y += KH + 1; n = (int)strlen(rowsof[b.page][1]);
	for (s = rowsof[b.page][1], i = 0; s[i]; i++) add(s[i], (640 - n * 64) / 2 + i * 64, y, 64, 0);
	y += KH + 1;
	if (!b.page) add(K_SHIFT, 0, y, 92, "shift"); else add(b.page == 1 ? K_SYM : K_NUM, 0, y, 92, b.page == 1 ? "#+=" : "123");
	for (s = rowsof[b.page][2], i = 0; s[i]; i++) add(s[i], 96 + i * 64, y, 64, 0);
	add(K_BSP, 548, y, 92, "del");
	y += KH + 1;
	add(b.page ? K_ABC : K_NUM, 0, y, 110, b.page ? "ABC" : "123"), add(',', 110, y, 64, 0), add(' ', 174, y, 242, "space"), add('.', 416, y, 64, 0), add(K_RET, 480, y, 160, "return");
}
static void turn(int p);
void kbd_raw(int on) { b.raw = on, b.on = 0, b.now = -1, b.shift = b.ctrl = 0; to = on ? kbd_side : fb, KH = on ? 54 : 78, wide = on ? SW : W, ky = on ? 0 : KY; turn(0); }
void kbd_all(void) { b.dirty = 1; }
static void turn(int p) { b.page = p; lay(); b.dirty = 1; }
void kbd_new(void (*key)(int), void (*tick)(void)) { memset(&b, 0, sizeof b); b.key = key, b.tick = tick, b.now = -1; turn(0); }
static int which(int x, int y) {
	int i; if (y < ky) return -1;
	for (i = 0; i < nk; i++) if (x >= ks[i].x && x < ks[i].x + ks[i].w && y >= ks[i].y - 1 && y < ks[i].y + KH) return i;
	/* beside a short row: its nearest key */
	for (i = 0; i < nk; i++) if (y >= ks[i].y - 1 && y < ks[i].y + KH && ((x < ks[i].x && (!i || ks[i - 1].y != ks[i].y)) || (x >= ks[i].x + ks[i].w && (i == nk - 1 || ks[i + 1].y != ks[i].y)))) return i;
	return -1;
}
static void seq(const char *s) { while (*s) b.key((uint8_t)*s++); }
static void press(int k) { /* what it types */
	static const char *const a[4] = {"A", "B", "C", "D"};
	if (k >= K_UP && k <= K_LEFT && b.raw) { b.key(128 + k - K_UP); return; }
	if (k >= K_UP && k <= K_LEFT) { seq(term_apps() ? "\033O" : "\033["); seq(a[k - K_UP]); return; }
	if (k == K_BSP) { b.key(127); return; }
	if (k == K_RET) b.key(13); else if (k == K_ESC) b.key(27); else if (k == K_TAB) b.key(9);
	else if (k < 256) {
		int c = k;
		if (b.shift && c >= 'a' && c <= 'z') c -= 32;
		if (b.ctrl && c >= '@' && c < 127) c &= 31;
		b.key(c);
		if (b.page && c == ' ') turn(0); /* like the iPhone's */
	}
	if (b.shift == 1) b.shift = 0, b.dirty = 1;
	if (b.ctrl) b.ctrl = 0, b.dirty = 1;
}
static int repeats(int k) { return k == K_BSP || (k >= K_UP && k <= K_LEFT); }
void kbd_touch(int kind, int x, int y, uint64_t us) {
	int i;
	if (kind == 1) {
		b.on = 1, b.sy = -1; i = which(x, y);
		if (i < 0) { b.sy = y; return; } /* on the text: a swipe looks back */
		b.tick(); b.now = i, b.at = us, b.rep = 0, b.dirty = 1;
		switch (ks[i].k) { /* these work at once */
		case K_SHIFT: b.shift = b.shift == 2 ? 0 : b.shift && us - b.tap < 400000 ? 2 : b.shift ? 0 : 1; b.tap = us; break;
		case K_CTRL: b.ctrl = !b.ctrl; break;
		case K_NUM: turn(1); break;
		case K_SYM: turn(2); break;
		case K_ABC: turn(0); break;
		default: if (repeats(ks[i].k)) b.rep = 2, press(ks[i].k); /* (the arrows and del: at once, then again and again) */
			return;
		}
		b.now = -1, b.rep = 1;
	} else if (kind == 2 && b.on) {
		if (b.sy >= 0) { while (y - b.sy >= 24) term_look(1), b.sy += 24; while (b.sy - y >= 24) term_look(-1), b.sy -= 24; return; }
		if (b.rep || b.now < 0) return;
		i = which(x, y); if (i >= 0 && ((ks[i].k >= K_SHIFT && ks[i].k <= K_ABC) || repeats(ks[i].k))) i = -1;
		if (i >= 0 && i != b.now) b.now = i, b.at = us, b.dirty = 1;
	} else if (kind == 3 && b.on) {
		b.on = 0; i = b.now; b.now = -1;
		if (i >= 0) { b.dirty = 1; if (!b.rep) press(ks[i].k); }
	}
}
void kbd_time(uint64_t us) {
	if (!b.on || b.now < 0 || !repeats(ks[b.now].k) || us - b.at < (b.rep == 1 ? 70000u : 450000u)) return;
	b.rep = 1, b.at = us; press(ks[b.now].k);
}
int kbd_where(const char *n, int *x, int *y) {
	int i, k = n[1] ? 0 : n[0];
	for (i = 0; i < nk; i++) if (k ? ks[i].k == k || (k == 'U' && ks[i].k == K_UP) || (k == 'D' && ks[i].k == K_DOWN) || (k == 'L' && ks[i].k == K_LEFT) || (k == 'R' && ks[i].k == K_RIGHT) : ks[i].s && !strcmp(ks[i].s, n)) { *x = ks[i].x + ks[i].w / 2, *y = ks[i].y + KH / 2; return 1; }
	return 0;
}
/* ---- how it looks ---- */
static void box(int x, int y, int w, int h, uint32_t c) {
	static const int cut[6] = {5, 3, 2, 1, 1, 0}; int i, j;
	for (j = 0; j < h; j++) { int e = j < 6 ? cut[j] : h - 1 - j < 6 ? cut[h - 1 - j] : 0; uint32_t *o = to + (y + j) * wide; for (i = x + e; i < x + w - e; i++) o[i] = c; }
}
static void letter(int g, int x, int y, uint32_t c) { int r, i; for (r = 0; r < 32; r++) for (i = 0; i < 16; i++) if (big_row[g][r] >> (15 - i) & 1) to[(y + r) * wide + x + i] = c; }
static void small(int g, int x, int y, uint32_t c) { int r, i; for (r = 0; r < 24; r++) for (i = 0; i < 12; i++) if (font_row[g][r] >> (11 - i) & 1) to[(y + r) * wide + x + i] = c; }
int kbd_draw(int *y0, int *y1) {
	int i, x, y;
	if (!b.dirty) return 0;
	b.dirty = 0;
	for (y = ky; y < (b.raw ? SH : H); y++) for (x = 0; x < wide; x++) to[y * wide + x] = y < ky + 2 ? 0xff2a3138 : 0xff1a1f25;
	for (i = 0; i < nk; i++) {
		int k = ks[i].k, on = i == b.now || (k == K_SHIFT && b.shift) || (k == K_CTRL && b.ctrl), kx = ks[i].x + 4, ky = ks[i].y + 4, w = ks[i].w - 8, h = KH - 8, n, j;
		uint32_t c = on ? 0xff4f8fe8 : k >= 1000 ? 0xff2b333b : 0xff3d4750, f = 0xffffffff;
		if (k == K_SHIFT && b.shift == 2) c = 0xff7ee787, f = 0xff101418;
		box(kx, ky + 2, w, h, 0xff0b0e11), box(kx, ky, w, h, c);
		if (ks[i].s) { n = (int)strlen(ks[i].s); for (j = 0; j < n; j++) small(ks[i].s[j] - 32, kx + (w - n * 12) / 2 + j * 12, ky + (h - 24) / 2, f); }
		else {
			int g = k == K_LEFT ? 95 : k == K_UP ? 96 : k == K_RIGHT ? 97 : k == K_DOWN ? 98 : (b.shift && k >= 'a' && k <= 'z' ? k - 32 : k) - 32;
			letter(g, kx + (w - 16) / 2, ky + (h - 32) / 2, f);
		}
	}
	*y0 = ky, *y1 = b.raw ? SH : H;
	return 1;
}
