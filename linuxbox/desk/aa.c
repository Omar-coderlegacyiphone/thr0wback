/* smooth letters: aa.h. The file: "AA01", up, down, how many (2 bytes each), then for each letter: its code (2), width, height,
 * left, top (above the line), how far to the next, 0, and its dots (a byte each: how much of the letter is there) */
#include "aa.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
aa_t *aa_open(Display *d, const char *name) {
	char n[200]; unsigned char h[10], g[8], *b; FILE *f; aa_t *a; int k, count, y; XRenderPictFormat *a8;
	snprintf(n, sizeof n, "/desk/share/%s.aa", name); if (!(f = fopen(n, "rb"))) return NULL;
	if (fread(h, 1, 10, f) != 10 || memcmp(h, "AA01", 4) || !(a8 = XRenderFindStandardFormat(d, PictStandardA8)) || !(a = calloc(1, sizeof *a))) { fclose(f); return NULL; }
	a->up = h[4] | h[5] << 8, a->down = h[6] | h[7] << 8, count = h[8] | h[9] << 8; a->set = XRenderCreateGlyphSet(d, a8);
	for (k = 0; k < count && fread(g, 1, 8, f) == 8; k++) {
		XGlyphInfo i; Glyph id = (Glyph)(g[0] | g[1] << 8); int w = g[2], hh = g[3], st = (w + 3) & ~3;
		memset(&i, 0, sizeof i); i.width = (unsigned short)w, i.height = (unsigned short)hh, i.x = (short)-(signed char)g[4], i.y = (signed char)g[5], i.xOff = (short)g[6]; if (id < 512) a->adv[id] = g[6];
		b = calloc(1, (size_t)(st * hh + 4)); if (!b) break;
		for (y = 0; y < hh; y++) if (fread(b + y * st, 1, (size_t)w, f) != (size_t)w) break;
		XRenderAddGlyphs(d, a->set, &id, &i, 1, (char *)b, st * hh); free(b);
	}
	fclose(f); return a;
}
int aa_width(const aa_t *f, const char *s, int n) { int w = 0; while (n-- > 0) w += f->adv[(unsigned char)*s++]; return w; }
static Picture on(Display *d, Drawable to) { XRenderPictureAttributes a; a.graphics_exposures = False; return XRenderCreatePicture(d, to, XRenderFindVisualFormat(d, DefaultVisual(d, 0)), CPGraphicsExposure, &a); }
static Picture ink(Display *d, unsigned long rgb) { /* (the last few colors are kept) */
	static struct { unsigned long rgb; Picture p; } k[16]; static int at; XRenderColor c; int i;
	for (i = 0; i < 16; i++) if (k[i].p && k[i].rgb == rgb) return k[i].p;
	at = (at + 1) & 15; if (k[at].p) XRenderFreePicture(d, k[at].p);
	c.red = (unsigned short)((rgb >> 16 & 255) * 257), c.green = (unsigned short)((rgb >> 8 & 255) * 257), c.blue = (unsigned short)((rgb & 255) * 257), c.alpha = 0xffff;
	k[at].rgb = rgb; return k[at].p = XRenderCreateSolidFill(d, &c);
}
void aa_text(Display *d, Drawable to, const aa_t *f, int x, int base, const char *s, int n, unsigned long rgb, const XRectangle *in) {
	Picture p; if (n <= 0) return;
	p = on(d, to); if (in) XRenderSetPictureClipRectangles(d, p, 0, 0, in, 1);
	XRenderCompositeString8(d, PictOpOver, ink(d, rgb), p, NULL, f->set, 0, 0, x, base, s, n); XRenderFreePicture(d, p);
}
void aa_text16(Display *d, Drawable to, const aa_t *f, int x, int base, const unsigned short *s, int n, unsigned long rgb) {
	Picture p; if (n <= 0) return;
	p = on(d, to); XRenderCompositeString16(d, PictOpOver, ink(d, rgb), p, NULL, f->set, 0, 0, x, base, s, n); XRenderFreePicture(d, p);
}
