/* smooth letters, made ready beforehand (pictures.py), for the desktop's programs and its window bars */
#ifndef AA_H
#define AA_H
#include <X11/Xlib.h>
#include <X11/extensions/Xrender.h>
typedef struct { int up, down; GlyphSet set; short adv[512]; } aa_t;
aa_t *aa_open(Display *d, const char *name);                  /* /desk/share/<name>.aa; NULL: not there */
int aa_width(const aa_t *f, const char *s, int n);
void aa_text(Display *d, Drawable to, const aa_t *f, int x, int base, const char *s, int n, unsigned long rgb, const XRectangle *in);
void aa_text16(Display *d, Drawable to, const aa_t *f, int x, int base, const unsigned short *s, int n, unsigned long rgb);
#endif
