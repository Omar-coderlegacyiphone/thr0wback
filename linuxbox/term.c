/* linuxbox's text screen: enough of a "linux" terminal for a shell, vi, top and games. Our own code. */
#include "term.h"
#include "font.h"
#include <string.h>
#define BACK 256 /* lines kept to look back */
#ifdef TERM_DESK
int term_rows = 10, term_cols = 70;
#else
uint32_t fb[W * H];
#endif
typedef struct { uint16_t g; uint8_t fg, bg; } cell_t;
static struct {
	cell_t scr[2][ROWSMAX][COLSMAX], old[BACK][COLSMAX];
	int alt, x, y, wrap, top, bot, sx[2], sy[2], sfg[2], sbg[2], sattr[2];
	int fg, bg, attr; /* attr: 1 bold, 2 the other way round */
	int st, n, p[16], q, line[2], cs; uint32_t u; int un;
	int hide, apps, nowrap, look, oldn, oldat, ins;
	uint8_t dirty[ROWSMAX]; int cy_was;
	void (*say)(int);
} t;
static const uint32_t pal[16] = {0xff101418, 0xffe0524c, 0xff5cc25a, 0xffd9a63c, 0xff4f8fe8, 0xffc46bd8, 0xff3fbcc4, 0xffd4d8dc, 0xff6b747c, 0xffff7b72, 0xff7ee787, 0xfff2cc60, 0xff79b8ff, 0xffe49bf5, 0xff66dbe0, 0xffffffff};
static cell_t (*S(void))[COLSMAX] { return t.scr[t.alt]; }
static uint32_t color(int c) {
	static const uint8_t v[6] = {0, 95, 135, 175, 215, 255}; int g;
	if (c < 16) return pal[c];
	if (c < 232) { c -= 16; g = 0; while (c >= 36) c -= 36, g++; { int g2 = 0; while (c >= 6) c -= 6, g2++; return 0xff000000u | (uint32_t)v[g] << 16 | (uint32_t)v[g2] << 8 | v[c]; } }
	g = 8 + 10 * (c - 232); return 0xff000000u | (uint32_t)g * 0x10101u;
}
static int glyph(uint32_t c) {
	int a = 0, b = FONT_N - 1;
	if (c >= 32 && c < 127) return (int)c - 32;
	while (a <= b) { int m = (a + b) >> 1; if (font_code[m] == c) return m; if (font_code[m] < c) a = m + 1; else b = m - 1; }
	return c == 0xa0 ? 0 : '?' - 32;
}
static void mark(int a, int b) { for (; a <= b; a++) t.dirty[a] = 1; }
static cell_t blank(void) { cell_t c; c.g = 0, c.fg = 7, c.bg = (uint8_t)t.bg; return c; }
static void wipe(int y, int a, int b) { cell_t c = blank(); for (; a < b; a++) S()[y][a] = c; t.dirty[y] = 1; }
static void up(int top, int bot, int n) { /* the text goes up */
	int y; if (n > bot - top + 1) n = bot - top + 1;
	if (!t.alt && !top) for (y = 0; y < n; y++) { memcpy(t.old[t.oldat], S()[y], sizeof t.old[0]); t.oldat = (t.oldat + 1) % BACK; if (t.oldn < BACK) t.oldn++; }
	memmove(S()[top], S()[top + n], (size_t)(bot - top + 1 - n) * sizeof S()[0]);
	for (y = bot - n + 1; y <= bot; y++) wipe(y, 0, COLS);
	mark(top, bot);
}
static void down(int top, int bot, int n) {
	int y; if (n > bot - top + 1) n = bot - top + 1;
	memmove(S()[top + n], S()[top], (size_t)(bot - top + 1 - n) * sizeof S()[0]);
	for (y = top; y < top + n; y++) wipe(y, 0, COLS);
	mark(top, bot);
}
static void feed(void) { if (t.y == t.bot) up(t.top, t.bot, 1); else if (t.y < ROWS - 1) t.y++; t.wrap = 0; }
static void go(int x, int y) { t.x = x < 0 ? 0 : x >= COLS ? COLS - 1 : x, t.y = y < 0 ? 0 : y >= ROWS ? ROWS - 1 : y, t.wrap = 0; }
static void put(uint32_t c) {
	static const uint16_t box[32] = {0x25c6, 0x2592, 0x2409, 0x240c, 0x240d, 0x240a, 0xb0, 0xb1, 0x2424, 0x240b, 0x2518, 0x2510, 0x250c, 0x2514, 0x253c, 0x23ba, 0x23bb, 0x2500, 0x23bc, 0x23bd, 0x251c, 0x2524, 0x2534, 0x252c, 0x2502, 0x2264, 0x2265, 0x3c0, 0x2260, 0xa3, 0xb7, 0x20};
	cell_t *k; int f = t.fg, b = t.bg;
	if (t.line[t.cs] && c >= 0x60 && c < 0x7f) c = box[c - 0x60];
	if (t.wrap) { t.x = 0; feed(); }
	if (t.attr & 1 && f < 8) f += 8;
	if (t.attr & 2) { int s = f; f = b, b = s; }
	k = &S()[t.y][t.x];
	if (t.ins) memmove(k + 1, k, (size_t)(COLS - 1 - t.x) * sizeof *k);
	k->g = (uint16_t)glyph(c), k->fg = (uint8_t)f, k->bg = (uint8_t)b; t.dirty[t.y] = 1;
	if (t.x == COLS - 1) t.wrap = !t.nowrap; else t.x++;
}
static void keep(int in) {
	int a = t.alt;
	if (in) t.sx[a] = t.x, t.sy[a] = t.y, t.sfg[a] = t.fg, t.sbg[a] = t.bg, t.sattr[a] = t.attr;
	else go(t.sx[a], t.sy[a]), t.fg = t.sfg[a], t.bg = t.sbg[a], t.attr = t.sattr[a];
}
static void other(int on) { int y; if (on == t.alt) return; if (on) keep(1); t.alt = on; if (on) for (y = 0; y < ROWS; y++) wipe(y, 0, COLS); else keep(0); t.top = 0, t.bot = ROWS - 1; mark(0, ROWS - 1); }
static void fresh(void) { int y; t.alt = 0, t.fg = 7, t.bg = 0, t.attr = 0, t.top = 0, t.bot = ROWS - 1, t.hide = t.apps = t.nowrap = t.ins = 0, t.line[0] = t.line[1] = t.cs = 0; for (y = 0; y < ROWS; y++) wipe(y, 0, COLS); go(0, 0); keep(1); }
void term_new(void (*say)(int)) { memset(&t, 0, sizeof t); t.say = say; fresh(); }
static void says(const char *s) { while (*s) t.say((uint8_t)*s++); }
static void number(int n) { char b[8]; int i = 0; do { int q = 0; while (n >= 10) n -= 10, q++; b[i++] = (char)('0' + n); n = q; } while (n); while (i) t.say(b[--i]); }
static void colors(void) {
	int i;
	for (i = 0; i <= t.n; i++) {
		int v = t.p[i];
		if (!v) t.fg = 7, t.bg = 0, t.attr = 0;
		else if (v == 1) t.attr |= 1; else if (v == 7) t.attr |= 2; else if (v == 22) t.attr &= ~1; else if (v == 27) t.attr &= ~2;
		else if (v >= 30 && v < 38) t.fg = v - 30; else if (v == 39) t.fg = 7;
		else if (v >= 40 && v < 48) t.bg = v - 40; else if (v == 49) t.bg = 0;
		else if (v >= 90 && v < 98) t.fg = v - 82; else if (v >= 100 && v < 108) t.bg = v - 92;
		else if (v == 38 || v == 48) {
			int c = -1;
			if (i + 2 <= t.n && t.p[i + 1] == 5) c = t.p[i + 2] & 255, i += 2;
			else if (i + 4 <= t.n && t.p[i + 1] == 2) i += 4;
			if (c >= 0) { if (v == 38) t.fg = c; else t.bg = c; }
		}
	}
}
static void csi(int c) {
	int a = t.p[0], n = a ? a : 1, i;
	cell_t *l = S()[t.y];
	if (n > 999) n = 999;
	if (t.q == '?') {
		if (c != 'h' && c != 'l') return;
		for (i = 0; i <= t.n; i++) switch (t.p[i]) {
			case 1: t.apps = c == 'h'; break;
			case 7: t.nowrap = c == 'l'; break;
			case 25: t.hide = c == 'l'; t.dirty[t.y] = 1; break;
			case 47: case 1047: case 1049: other(c == 'h'); break;
		}
		return;
	}
	if (t.q) return;
	if (strchr("JKLMP@X", c)) t.wrap = 0; /* (like Linux's own) */
	switch (c) {
	case 'A': i = t.y - n; go(t.x, t.y >= t.top && i < t.top ? t.top : i); break;
	case 'B': case 'e': i = t.y + n; go(t.x, t.y <= t.bot && i > t.bot ? t.bot : i); break;
	case 'C': case 'a': go(t.x + n, t.y); break;
	case 'D': go(t.x - n, t.y); break;
	case 'E': go(0, t.y + n); break;
	case 'F': go(0, t.y - n); break;
	case 'G': case '`': go(n - 1, t.y); break;
	case 'd': go(t.x, n - 1); break;
	case 'H': case 'f': go((t.n && t.p[1] ? t.p[1] : 1) - 1, n - 1); break;
	case 'J':
		if (a == 0) { wipe(t.y, t.x, COLS); for (i = t.y + 1; i < ROWS; i++) wipe(i, 0, COLS); }
		else if (a == 1) { for (i = 0; i < t.y; i++) wipe(i, 0, COLS); wipe(t.y, 0, t.x + 1); }
		else for (i = 0; i < ROWS; i++) wipe(i, 0, COLS);
		break;
	case 'K': wipe(t.y, a ? 0 : t.x, a == 1 ? t.x + 1 : COLS); break;
	case 'L': if (t.y >= t.top && t.y <= t.bot) down(t.y, t.bot, n); break;
	case 'M': if (t.y >= t.top && t.y <= t.bot) { i = t.oldn; { int at = t.oldat; up(t.y, t.bot, n); if (!t.y) t.oldn = i, t.oldat = at; } } break;
	case 'P': if (n > COLS - t.x) n = COLS - t.x; memmove(l + t.x, l + t.x + n, (size_t)(COLS - t.x - n) * sizeof *l); wipe(t.y, COLS - n, COLS); break;
	case '@': if (n > COLS - t.x) n = COLS - t.x; memmove(l + t.x + n, l + t.x, (size_t)(COLS - t.x - n) * sizeof *l); wipe(t.y, t.x, t.x + n); break;
	case 'X': wipe(t.y, t.x, t.x + n > COLS ? COLS : t.x + n); break;
	case 'S': up(t.top, t.bot, n); break;
	case 'T': down(t.top, t.bot, n); break;
	case 'm': colors(); break;
	case 'h': case 'l': if (a == 4) t.ins = c == 'h'; break;
	case 'r': { int b = t.n && t.p[1] ? t.p[1] : ROWS; if (b > ROWS) b = ROWS; if (n < b) t.top = n - 1, t.bot = b - 1, go(0, 0); break; }
	case 's': keep(1); break;
	case 'u': keep(0); break;
	case 'n': if (a == 6) says("\033["), number(t.y + 1), t.say(';'), number(t.x + 1), t.say('R'); else if (a == 5) says("\033[0n"); break;
	case 'c': says("\033[?6c"); break;
	}
}
void term_out(uint8_t b) {
	if (t.dirty[t.y] == 0) t.dirty[t.y] = 1; /* (the cursor moves) */
	if (t.look) t.look = 0, mark(0, ROWS - 1);
	if (t.st == 4) { if (b == 7) t.st = 0; else if (b == 27) t.st = 5; return; } /* a title: not shown */
	if (t.st == 5) { t.st = 0; return; }
	switch (b) {
	case 0: case 127: return;
	case 7: return;
	case 8: if (t.x) t.x--, t.wrap = 0; return;
	case 9: go((t.x | 7) + 1, t.y); return;
	case 10: case 11: case 12: feed(); return;
	case 13: t.x = 0, t.wrap = 0; return;
	case 14: t.cs = 1; return;
	case 15: t.cs = 0; return;
	case 24: case 26: t.st = 0; return;
	case 27: t.st = 1, t.un = 0; return;
	}
	if (b < 32) return;
	switch (t.st) {
	case 0:
		if (b < 128) { t.un = 0; put(b); }
		else if (b >= 0xc0) t.un = b >= 0xf0 ? 3 : b >= 0xe0 ? 2 : 1, t.u = b & (0x3fu >> t.un);
		else if (t.un) { t.u = t.u << 6 | (b & 63); if (!--t.un) put(t.u); }
		return;
	case 1:
		t.st = 0;
		switch (b) {
		case '[': t.st = 2, t.n = 0, t.q = 0, memset(t.p, 0, sizeof t.p); break;
		case ']': case 'P': case '_': case '^': t.st = 4; break;
		case '(': t.st = 6; break;
		case ')': t.st = 7; break;
		case '#': case '%': t.st = 8; break;
		case '7': keep(1); break;
		case '8': keep(0); break;
		case 'D': feed(); break;
		case 'E': t.x = 0; feed(); break;
		case 'M': if (t.y == t.top) down(t.top, t.bot, 1); else go(t.x, t.y - 1); break;
		case 'c': fresh(); break;
		}
		return;
	case 2:
		if (b >= '0' && b <= '9') { if (t.p[t.n] < 9999) t.p[t.n] = t.p[t.n] * 10 + b - '0'; }
		else if (b == ';' || b == ':') { if (t.n < 15) t.n++; }
		else if (b >= '<' && b <= '?') t.q = b;
		else if (b < 48) t.q = t.q ? t.q : b;
		else { t.st = 0; csi(b); }
		return;
	case 6: case 7: t.line[t.st - 6] = b == '0'; t.st = 0; return;
	default: t.st = 0; return;
	}
}
void term_text(const char *s) { for (; *s; s++) { if (*s == '\n') term_out(13); term_out((uint8_t)*s); } }
int term_apps(void) { return t.apps; }
int term_look(int n) { int w = t.look; if (t.alt) return 0; t.look += n; if (t.look > t.oldn) t.look = t.oldn; if (t.look < 0) t.look = 0; if (w != t.look) mark(0, ROWS - 1); return t.look; }
static const cell_t *row_of(int y) { if (y < t.look) return t.old[(t.oldat - t.look + y + 2 * BACK) % BACK]; return S()[y - t.look]; }
char *term_line(int y, char *o) { const cell_t *l = row_of(y); int x, n = 0; for (x = 0; x < COLS; x++) { int c = font_code[l[x].g]; o[x] = c < 127 ? (char)c : '~'; if (c != 32) n = x + 1; } o[n] = 0; return o; }
void term_all(void) { mark(0, ROWS - 1); }
#ifdef TERM_DESK
void term_size(int rows, int cols) {
	int k, y; if (rows > ROWSMAX) rows = ROWSMAX; if (cols > COLSMAX) cols = COLSMAX; if (rows < 2) rows = 2; if (cols < 8) cols = 8;
	if (!t.alt && t.y >= rows) up(0, ROWS - 1, t.y - rows + 1), t.y = rows - 1;
	for (k = 0; k < 2; k++) for (y = 0; y < ROWSMAX; y++) { int x; for (x = y < ROWS ? COLS : 0; x < COLSMAX; x++) t.scr[k][y][x].g = 0, t.scr[k][y][x].fg = 7, t.scr[k][y][x].bg = 0; }
	term_rows = rows, term_cols = cols, t.top = 0, t.bot = rows - 1, t.look = 0; go(t.x, t.y); mark(0, rows - 1);
}
int term_row(int y, uint16_t *g, uint8_t *fg, uint8_t *bg) { const cell_t *l = row_of(y); int x, was = t.dirty[y]; for (x = 0; x < COLS; x++) g[x] = l[x].g, fg[x] = l[x].fg, bg[x] = l[x].bg; t.dirty[y] = 0; return was; }
int term_cursor(int *x, int *y) { *x = t.x, *y = t.y; return !t.look && !t.hide; }
uint32_t term_color(int c) { return color(c); }
#else
int term_draw(int *y0, int *y1) {
	int y, x, r, any = 0;
	if (t.cy_was != t.y) { if (t.cy_was >= 0 && t.cy_was < ROWS) t.dirty[t.cy_was] = 1; t.dirty[t.y] = 1, t.cy_was = t.y; }
	for (y = 0; y < ROWS; y++) {
		const cell_t *l = row_of(y);
		if (!t.dirty[y]) continue;
		t.dirty[y] = 0;
		for (x = 0; x < COLS; x++) {
			uint32_t f = color(l[x].fg), b = color(l[x].bg), *o = fb + (TY + y * 24) * W + TX + x * 12; const uint16_t *g = font_row[l[x].g];
			if (!t.look && !t.hide && y == t.y && x == t.x) { uint32_t s = f; f = b, b = l[x].bg ? s : 0xff7ee787; }
			for (r = 0; r < 24; r++, o += W) {
				uint32_t v = g[r];
				if (!v) { o[0] = o[1] = o[2] = o[3] = o[4] = o[5] = o[6] = o[7] = o[8] = o[9] = o[10] = o[11] = b; continue; }
				o[0] = v & 2048 ? f : b, o[1] = v & 1024 ? f : b, o[2] = v & 512 ? f : b, o[3] = v & 256 ? f : b, o[4] = v & 128 ? f : b, o[5] = v & 64 ? f : b;
				o[6] = v & 32 ? f : b, o[7] = v & 16 ? f : b, o[8] = v & 8 ? f : b, o[9] = v & 4 ? f : b, o[10] = v & 2 ? f : b, o[11] = v & 1 ? f : b;
			}
		}
		if (!any) *y0 = TY + y * 24;
		any = 1, *y1 = TY + (y + 1) * 24;
	}
	return any;
}
#endif
