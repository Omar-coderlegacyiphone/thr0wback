/* sb.dylib for iOS 1 (0.1.146): makes a picture of iOS 1's home screen.
 *
 * iOS 1's SpringBoard runs (0.1.145), but its window server finds no screen: it knows only the first iPhone's graphics
 * chip. So this library, only in SpringBoard, draws SpringBoard's windows itself, with the main chip, into a picture of
 * its own (320x480) and writes that in a file. iOS 4's side (gpuprobe show, an iOS 4 program outside iOS 1's folder)
 * puts the file's picture on the real screen. So nothing here talks to a graphics chip or a screen.
 *
 * It is loaded before iOS 1's libSystem is ready, so its start only changes one pointer: SpringBoard's call of
 * UIApplicationMain comes here first. Then everything is ready and no window is made yet:
 *   - UIWindow's and LKContext's own methods are watched, to know the windows (ios2glue/hook1.s);
 *   - liblockdown's sleep() comes back almost at once: iOS 1's lockdownd can't run here, and SpringBoard's main thread
 *     slept most of the 3 minutes between its tries to reach it;
 *   - a timer on the main thread draws. If the main thread is stuck for long, a thread of ours draws.
 * Two ways to draw: the layers' own renderInContext:, and our own walk over the layers. The one that shows more is used.
 * Every function is looked up by name here, so nothing missing in iOS 1 can stop it from loading.
 */
#include <stdarg.h>
#include <stdint.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <fcntl.h>
#include <pthread.h>
#include <mach-o/loader.h>
#include <mach-o/nlist.h>
#include <mach-o/dyld.h>

#ifndef DIR1
#define DIR1 "/private/var/log/"
#endif
#define NOTES DIR1 "thr0wback-sb1.txt" /* ios3_boot makes it empty at each start, and shows it in the report */
#define PIC   DIR1 "thr0wback-pic.raw" /* the picture: ios3_boot makes it too */
#define MARK  DIR1 "thr0wback-screen.txt"
#define NOTES_MAX 30000
#define PW 320
#define PH 480

#ifndef HOST_TEST
int t0_sys(int n, const void *a, const void *b, const void *c, const void *d, const void *e); /* (ios2glue/sys1.s) */
#define P(x) ((const void *)(long)(x))
static int k_open(const char *p, int fl) { return t0_sys(5, p, P(fl), P(0666), 0, 0); }
static int k_write(int fd, const void *b, unsigned n) { return t0_sys(4, P(fd), b, P(n), 0, 0); }
static int k_read(int fd, void *b, unsigned n) { return t0_sys(3, P(fd), b, P(n), 0, 0); }
static void k_close(int fd) { (void)t0_sys(6, P(fd), 0, 0, 0, 0); }
static void k_fsync(int fd) { (void)t0_sys(95, P(fd), 0, 0, 0, 0); }
static void nap_us(long us) { /* (select: iOS 1's own sleeps ask the kernel the old way) */
	long tv[2] = {0, us};
	while (tv[1] >= 1000000) tv[1] -= 1000000, tv[0]++;
	(void)t0_sys(93, 0, 0, 0, 0, tv);
}
#endif

typedef void *id_;
typedef struct { float x, y, w, h; } rect_;

/* ---------- notes ---------- */
static long notes_n;
static time_t t0;
static char *put_s(char *p, char *e, const char *s, int max) {
	if (!s) s = "(null)";
	while (*s && p < e && max-- > 0) *p++ = *s++;
	return p;
}
/* %s %d %x %f (a whole number and one digit): no printf (what it needs may not be ready, or not be there) */
static void note(const char *f, ...) {
	static const unsigned long pw[] = {1000000000ul, 100000000ul, 10000000ul, 1000000ul, 100000ul, 10000ul, 1000ul, 100ul, 10ul, 1ul};
	char b[700], *p = b, *e = b + sizeof b - 2;
	va_list ap;
	int fd;
	if (notes_n > NOTES_MAX) return;
	va_start(ap, f);
	for (; *f && p < e; f++) {
		if (*f != '%') { *p++ = *f; continue; }
		f++;
		if (*f == 's') p = put_s(p, e, va_arg(ap, const char *), 500);
		else if (*f == 'x') {
			unsigned v = va_arg(ap, unsigned);
			int i, any = 0;
			for (i = 28; i >= 0 && p < e; i -= 4) {
				unsigned d = (v >> i) & 15;
				if (d || any || !i) *p++ = "0123456789abcdef"[d], any = 1;
			}
		} else if (*f == 'd' || *f == 'f') {
			long v;
			unsigned long u;
			int i, any = 0, tenth = -1;
			if (*f == 'f') {
				double x = va_arg(ap, double);
				v = x > 1e8 ? 100000000 : x < -1e8 ? -100000000 : (long)x;
				tenth = x > 1e8 || x < -1e8 ? 0 : (int)((x - (double)v) * 10);
				if (tenth < 0) tenth = -tenth;
			} else v = va_arg(ap, int);
			if (v < 0) *p++ = '-', u = 0ul - (unsigned long)v;
			else u = (unsigned long)v;
			for (i = 0; i < 10 && p < e; i++) {
				char d = '0';
				while (u >= pw[i]) u -= pw[i], d++;
				if (d != '0' || any || i == 9) *p++ = d, any = 1;
			}
			if (tenth > 0 && p + 2 < e) *p++ = '.', *p++ = (char)('0' + tenth);
		} else if (*f) *p++ = *f;
		else break;
	}
	va_end(ap);
	*p++ = '\n';
	if ((fd = k_open(NOTES, O_WRONLY | O_APPEND | O_CREAT)) < 0) return;
	(void)k_write(fd, b, (unsigned)(p - b));
	k_fsync(fd);
	k_close(fd);
	notes_n += p - b;
}
static long secs(void) { return t0 ? (long)(time(NULL) - t0) : 0; }

/* what we are about to do, on the disk: if SpringBoard stops in it, its next start doesn't do it again. One letter a
 * thing; the last start's unfinished one is made a capital: never again in this start of iOS 1 */
static char mk[64];
static int mkn;
static void mark_save(void) {
	int fd = k_open(MARK, O_WRONLY | O_CREAT | O_TRUNC);
	if (fd < 0) return;
	(void)k_write(fd, mk, (unsigned)mkn);
	k_fsync(fd);
	k_close(fd);
}
static int never(char c) {
	int i;
	for (i = 0; i < mkn; i++)
		if (mk[i] == c - 32) return 1;
	return 0;
}
static void mark_load(void) {
	int fd = k_open(MARK, O_RDONLY), i, n = 0;
	if (fd < 0) return;
	n = k_read(fd, mk, sizeof mk - 8);
	k_close(fd);
	if (n < 0) n = 0;
	for (i = mkn = 0; i < n; i++) {
		char c = mk[i];
		if (c >= 'a' && c <= 'z') note("SpringBoard stopped while the helper did \"%s\" last time: not again", c == 'h' ? "watch windows" : c == 'r' ? "layers' own drawing" : c == 'w' ? "our own drawing" : c == 'n' ? "names" : c == 't' ? "a drawing thread" : "?"), c = (char)(c - 32);
		if (c >= 'A' && c <= 'Z') mk[mkn++] = c;
		else if (c == '+') mk[mkn++] = c;
	}
	mk[mkn++] = '+'; /* (one more start) */
	mark_save();
}
static void doing(char c) { if (mkn < (int)sizeof mk) mk[mkn++] = c, mark_save(); }
static void done(void) { if (mkn && mk[mkn - 1] >= 'a') mkn--, mark_save(); }

/* ---------- names in the loaded libraries ---------- */
static int streq(const char *a, const char *b) {
	while (*a && *a == *b) a++, b++;
	return *a == *b;
}
static int has(const char *s, const char *w) {
	const char *a, *b;
	if (!s) return 0;
	for (; *s; s++) {
		for (a = s, b = w; *b && *a == *b; a++, b++) ;
		if (!*b) return 1;
	}
	return 0;
}
typedef struct {
	const struct symtab_command *st;
	const struct dysymtab_command *ds;
	uintptr_t base; /* file offset 0 of __LINKEDIT's part, here */
} tab_t;
static int tab_of(const struct mach_header *h, intptr_t sl, tab_t *t) {
	const struct load_command *lc = (const void *)(h + 1);
	const struct segment_command *le = NULL;
	uint32_t i;
	t->st = NULL, t->ds = NULL;
	if (!h || h->magic != MH_MAGIC) return 0;
	for (i = 0; i < h->ncmds; i++, lc = (const void *)((const char *)lc + lc->cmdsize)) {
		if (lc->cmd == LC_SEGMENT && streq(((const struct segment_command *)lc)->segname, "__LINKEDIT")) le = (const void *)lc;
		else if (lc->cmd == LC_SYMTAB) t->st = (const void *)lc;
		else if (lc->cmd == LC_DYSYMTAB) t->ds = (const void *)lc;
	}
	if (!le || !t->st || t->st->symoff < le->fileoff || t->st->stroff < le->fileoff ||
	    t->st->stroff + t->st->strsize > le->fileoff + le->filesize) return 0;
	t->base = (uintptr_t)sl + le->vmaddr - le->fileoff;
	return 1;
}
/* what name (with its _) is in the library whose path has lib in it; NULL: nothing */
static void *find(const char *lib, const char *name) {
	uint32_t i, n = _dyld_image_count(), k;
	for (i = 0; i < n; i++) {
		const struct mach_header *h = _dyld_get_image_header(i);
		intptr_t sl = _dyld_get_image_vmaddr_slide(i);
		const struct nlist *s;
		const char *str;
		tab_t t;
		if (!has(_dyld_get_image_name(i), lib) || !tab_of(h, sl, &t)) continue;
		s = (const void *)(t.base + t.st->symoff), str = (const void *)(t.base + t.st->stroff);
		for (k = 0; k < t.st->nsyms; k++, s++) {
			uint32_t x = (uint32_t)s->n_un.n_strx;
			if ((s->n_type & N_STAB) || !(s->n_type & N_EXT) || (s->n_type & N_TYPE) != N_SECT || x >= t.st->strsize) continue;
			if (str[x] != '_' || str[x + 1] != name[1] || !streq(str + x, name)) continue;
			return (void *)(uintptr_t)(s->n_value + (uintptr_t)sl + ((s->n_desc & N_ARM_THUMB_DEF) ? 1u : 0u));
		}
	}
	return NULL;
}
/* the calls of name in library number i go to to; was: where they went. How many */
static int point(uint32_t i, const char *name, void *to, void **was) {
	const struct mach_header *h = _dyld_get_image_header(i);
	intptr_t sl = _dyld_get_image_vmaddr_slide(i);
	const struct load_command *lc;
	const struct nlist *sym;
	const uint32_t *ind;
	const char *str;
	uint32_t c, j, k;
	int n = 0;
	tab_t t;
	if (!tab_of(h, sl, &t) || !t.ds || !t.ds->nindirectsyms) return 0;
	sym = (const void *)(t.base + t.st->symoff), str = (const void *)(t.base + t.st->stroff);
	ind = (const void *)(t.base + t.ds->indirectsymoff);
	for (c = 0, lc = (const void *)(h + 1); c < h->ncmds; c++, lc = (const void *)((const char *)lc + lc->cmdsize)) {
		const struct segment_command *sg = (const void *)lc;
		const struct section *sc = (const void *)(sg + 1);
		if (lc->cmd != LC_SEGMENT) continue;
		for (j = 0; j < sg->nsects; j++, sc++) {
			uint32_t ty = sc->flags & SECTION_TYPE;
			void **p = (void **)((uintptr_t)sl + sc->addr);
			if (ty != S_LAZY_SYMBOL_POINTERS && ty != S_NON_LAZY_SYMBOL_POINTERS) continue;
			for (k = 0; k < (sc->size >> 2) && sc->reserved1 + k < t.ds->nindirectsyms; k++) {
				uint32_t si = ind[sc->reserved1 + k], x;
				if ((si & (INDIRECT_SYMBOL_LOCAL | INDIRECT_SYMBOL_ABS)) || si >= t.st->nsyms) continue;
				if ((x = (uint32_t)sym[si].n_un.n_strx) >= t.st->strsize || !streq(str + x, name) || p[k] == to) continue;
				if (was && !*was) *was = p[k];
				p[k] = to, n++;
			}
		}
	}
	return n;
}

/* ---------- Objective-C and drawing, by name ---------- */
typedef struct method_ { const char *sel, *types; void *imp; } method_; /* (the same in the old and the new kind) */
static struct {
	id_ (*cls)(const char *);
	const char *(*sel)(const char *);
	id_ (*send)(id_, const char *, ...);
	void (*stret)(void *, id_, const char *, ...);
	method_ *(*imeth)(id_, const char *);
	void *(*mlist)(id_, void **);
	void (*flush)(id_);
	id_ (*ivar)(id_, const char *, void **);
	const char *(*clsname)(id_);
	id_ (*bitmap)(void *, size_t, size_t, size_t, size_t, id_, uint32_t);
	id_ (*rgb)(void);
	void (*save)(id_), (*restore)(id_), (*translate)(id_, float, float), (*scale)(id_, float, float), (*concat)(id_, float, float, float, float, float, float);
	void (*fillrgb)(id_, float, float, float, float), (*fill)(id_, rect_), (*clip)(id_, rect_), (*fillcg)(id_, id_), (*alpha)(id_, float), (*image)(id_, rect_, id_);
	unsigned long (*imgtype)(void), (*coltype)(void), (*type)(id_);
	long (*count)(id_);
	id_ (*at)(id_, long);
	id_ (*timer)(void *, double, double, unsigned long, long, void (*)(void *, void *), void *), (*loop)(void);
	void (*add)(id_, id_, id_);
	id_ *modes;
	double (*now)(void);
	int (*mkthread)(pthread_t *, void *, void *(*)(void *), void *);
} F;
static id_ C_window, C_layer;

#define S(n) F.sel(n)
static const char *cname(id_ c) { /* a class's name (iOS 1's kind: the third word) */
	if (c && F.clsname) return F.clsname(c);
	return c ? ((const char *const *)c)[2] : "?";
}
static id_ isa(id_ o) { return o ? *(id_ *)o : NULL; }
static int kind(id_ o, id_ c) {
	id_ k = isa(o);
	int i;
	for (i = 0; k && i < 40; i++, k = ((id_ *)k)[1])
		if (k == c) return 1;
	return 0;
}
static method_ *meth(id_ o, const char *s) { return o ? F.imeth(isa(o), S(s)) : NULL; }
static id_ ask(id_ o, const char *s) { return meth(o, s) ? F.send(o, S(s)) : NULL; }
static int yes(id_ o, const char *s, int no) { return meth(o, s) ? (int)(signed char)(uintptr_t)F.send(o, S(s)) : no; }
static float num(id_ o, const char *s, float no) {
	method_ *m = meth(o, s);
	union { id_ i; float f; } u;
	if (!m || !m->types || m->types[0] != 'f') return no;
	u.i = F.send(o, S(s)); /* (this phone's old way: a float comes back as a word) */
	return u.f;
}
/* a method that gives some floats (a place, a size, a rectangle ...): how many it says it gives, 0: it can't */
static int floats(id_ o, const char *s, float *f, int max) {
	method_ *m = meth(o, s);
	const char *t;
	float v[20];
	int n = 0, i;
	if (!m || !(t = m->types) || *t != '{') return 0;
	for (i = 0; *t; t++) {
		if (*t == '{' || *t == '(') { while (t[1] && *t != '=' && *t != '}') t++; if (*t == '=') i++; else return 0; }
		else if (*t == 'f') n++;
		else if (*t == '}') { if (!--i) break; }
		else return 0;
	}
	if (!n || n > 20) return 0;
	memset(v, 0, sizeof v);
	F.stret(v, o, S(s));
	for (i = 0; i < n && i < max; i++) f[i] = v[i];
	return n;
}

/* ---------- the windows ---------- */
void h1_rec(id_ self, int n, id_ a);
extern void **h1_tab(void) __attribute__((visibility("hidden"))); /* where the real ones are kept (12) */
#define W(n) extern void h1_way##n(void) __attribute__((visibility("hidden")));
W(0) W(1) W(2) W(3) W(4) W(5) W(6) W(7) W(8) W(9) W(10) W(11)
static void (*const ways[12])(void) = {h1_way0, h1_way1, h1_way2, h1_way3, h1_way4, h1_way5, h1_way6, h1_way7, h1_way8, h1_way9, h1_way10, h1_way11};
static id_ wins[24], ctxs[24];
static int nwins, nctxs, gone_on; /* gone_on: we hear when a window goes */
static pthread_mutex_t wmx = PTHREAD_MUTEX_INITIALIZER, dmx = PTHREAD_MUTEX_INITIALIZER;

static int keep(id_ *v, int *n, id_ o) { /* 1: new */
	int i;
	for (i = 0; i < *n; i++)
		if (v[i] == o) return 0;
	if (*n >= 24) return 0;
	v[(*n)++] = o;
	return 1;
}
static void drop(id_ *v, int *n, id_ o) {
	int i, k;
	for (i = 0; i < *n; i++)
		if (v[i] == o) {
			for (k = i; k + 1 < *n; k++) v[k] = v[k + 1];
			(*n)--;
			return;
		}
}
static struct { const char *cls, *sel; int gone; } hooks[12] = {
    {"UIWindow", "initWithContentRect:", 0}, {"UIWindow", "initWithFrame:", 0}, {"UIWindow", "orderFront:", 0}, {"UIWindow", "makeKey:", 0},
    {"UIWindow", "setContentView:", 0}, {"UIWindow", "makeKeyAndOrderFront:", 0}, {"UIWindow", "_setHidden:", 0}, {"UIWindow", "dealloc", 1},
    {"LKContext", "setLayer:", 0}, {"LKContext", "setLayer", 0}, {"CAContext", "setLayer:", 0}, {"UIWindow", "setHidden:", 0},
};
/* a watched method was called: self is a new object or an old one (its first word is its class either way) */
__attribute__((visibility("hidden"))) void h1_rec(id_ self, int n, id_ a) {
	int new_ = 0;
	(void)a;
	if (!self || n < 0 || n > 11) return;
	if (hooks[n].cls[0] == 'U') {
		if (!C_window || !kind(self, C_window)) return;
		pthread_mutex_lock(&wmx);
		if (hooks[n].gone) drop(wins, &nwins, self);
		else new_ = keep(wins, &nwins, self) && !gone_on;
		pthread_mutex_unlock(&wmx);
	} else {
		pthread_mutex_lock(&wmx);
		new_ = keep(ctxs, &nctxs, self);
		pthread_mutex_unlock(&wmx);
	}
	if (new_) (void)F.send(self, S("retain")); /* (it stays: we aren't told when it goes) */
}
static void hook_all(void) {
	char b[500], *p = b, *e = b + sizeof b - 1;
	method_ *had[12];
	id_ any = F.cls("NSObject");
	int i, k, n = 0;
	if (never('h')) return;
	doing('h');
	for (i = 0; i < 12; i++) {
		id_ c = F.cls(hooks[i].cls);
		method_ *m = c ? F.imeth(c, S(hooks[i].sel)) : NULL;
		had[i] = m;
		for (k = 0; k < i && m; k++)
			if (had[k] == m) m = NULL; /* (the same one, from the class above) */
		if (m && any && F.imeth(any, S(hooks[i].sel)) == m) m = NULL; /* (every object's: never) */
		if (!m) continue;
		if (hooks[i].gone) gone_on = 1;
		h1_tab()[i] = m->imp;
		__sync_synchronize();
		m->imp = (void *)(uintptr_t)ways[i];
		if (F.flush) F.flush(c);
		p = put_s(p, e, " ", 1), p = put_s(p, e, hooks[i].cls, 20), p = put_s(p, e, " ", 1), p = put_s(p, e, hooks[i].sel, 30), p = put_s(p, e, ",", 1), n++;
	}
	*p = 0;
	done();
	note("watched: %d:%s", n, b);
}

/* ---------- names, for the next version ---------- */
static void names_of(const char *cls, const char *const *want) {
	id_ c = F.cls(cls);
	void *it = NULL;
	struct { void *old; int n; method_ m[1]; } *l;
	char b[640], *p = b, *e = b + sizeof b - 60;
	int n = 0, lines = 0, i, k;
	if (!c || !F.mlist) { note("names: %s: %s", cls, c ? "can't list" : "not there"); return; }
	while ((l = F.mlist(c, &it)) && lines < 4)
		for (i = 0; i < l->n && lines < 4; i++) {
			const char *s = l->m[i].sel;
			if (want) {
				for (k = 0; want[k] && !has(s, want[k]); k++) ;
				if (!want[k]) continue;
			}
			p = put_s(p, e, " ", 1), p = put_s(p, e + 58, s, 56), n++;
			if (p >= e) *p = 0, note("names: %s:%s", cls, b), p = b, lines++;
		}
	*p = 0;
	if (p > b) note("names: %s:%s", cls, b);
	if (cname(c)) note("names: %s: %d said, its parent %s", cls, n, ((id_ *)c)[1] ? cname(((id_ *)c)[1]) : "none");
}
static void names_all(void) {
	static const char *const lw[] = {"ender", "isplay", "raw", "ontents", "ransform", "ublayers", "ontext", "idden", "pacity", "ackground", NULL};
	static const char *const vw[] = {"ayer", "raw", "isplay", "ender", "indow", NULL};
	static const char *const sw[] = {"indow", "ock", "ctivat", "isplay", "ouse", "ouch", "menuButton", NULL};
	if (never('n')) return;
	doing('n');
	names_of("LKContext", NULL), names_of("LKLayer", lw), names_of("UIWindow", NULL), names_of("UIView", vw);
	names_of("UIApplication", sw), names_of("SBUIController", sw);
	done();
}

/* ---------- drawing ---------- */
static uint32_t pic[2][PW * PH], shown[PW * PH];
static id_ ctx[2];
static uint32_t info;
static int by_thread; /* the thread of ours draws, not the main one */
static int walked, tree, w_img, w_draw, w_col, pics, usedway = -1;

static void walk(id_ g, id_ l, float al, int deep) {
	float b[4] = {0, 0, 0, 0}, p[4] = {0, 0, 0, 0}, a[4] = {.5f, .5f, 0, 0}, t[16], cr[4] = {0, 0, 1, 1}, op;
	id_ co, su, de, bg;
	int n, i;
	rect_ r;
	const char *what = "";
	if (!l || deep > 40 || walked++ > 2500 || yes(l, "isHidden", 0)) return;
	if ((op = num(l, "opacity", 1)) < .01f) return;
	al *= op;
	if (floats(l, "bounds", b, 4) != 4) return;
	if (!floats(l, "position", p, 4)) p[0] = b[2] / 2, p[1] = b[3] / 2;
	(void)floats(l, "anchorPoint", a, 4);
	F.save(g);
	F.translate(g, p[0], p[1]);
	n = floats(l, "affineTransform", t, 16);
	if (!n) n = floats(l, "transform", t, 16);
	if (n == 6 && (t[0] != 1 || t[1] != 0 || t[2] != 0 || t[3] != 1 || t[4] != 0 || t[5] != 0)) F.concat(g, t[0], t[1], t[2], t[3], t[4], t[5]);
	if (n == 16 && (t[0] != 1 || t[1] != 0 || t[4] != 0 || t[5] != 1 || t[12] != 0 || t[13] != 0)) F.concat(g, t[0], t[1], t[4], t[5], t[12], t[13]);
	F.translate(g, -a[0] * b[2] - b[0], -a[1] * b[3] - b[1]);
	r.x = b[0], r.y = b[1], r.w = b[2], r.h = b[3];
	if (yes(l, "masksToBounds", 0)) F.clip(g, r);
	F.alpha(g, al);
	bg = ask(l, "backgroundColor");
	if (bg && F.type(bg) == F.coltype()) F.fillcg(g, bg), F.fill(g, r), w_col++, what = " color";
	co = ask(l, "contents"), de = ask(l, "delegate");
	if (co && has(cname(isa(co)), "CFType") && F.type(co) == F.imgtype()) {
		F.save(g);
		F.clip(g, r);
		if (floats(l, "contentsRect", cr, 4) == 4 && cr[2] > 0 && cr[3] > 0) r.w = b[2] / cr[2], r.h = b[3] / cr[3], r.x = b[0] - cr[0] * r.w, r.y = b[1] - cr[1] * r.h;
		F.translate(g, r.x, r.y + r.h); /* (a picture's way up) */
		F.scale(g, 1, -1);
		r.x = r.y = 0;
		F.image(g, r, co);
		F.restore(g);
		w_img++, what = " picture";
	} else if (b[2] >= 1 && b[3] >= 1 && b[2] < 2000 && b[3] < 4000) {
		id_ who = de && meth(de, "drawLayer:inContext:") ? de : NULL;
		F.save(g);
		F.clip(g, r);
		if (who) (void)F.send(who, S("drawLayer:inContext:"), l, g), w_draw++, what = " view";
		else if (meth(l, "drawInContext:")) (void)F.send(l, S("drawInContext:"), g), w_draw++, what = " own";
		F.restore(g);
	}
	if (tree > 0) {
		tree--;
		note("  %d %s%s%s at %f %f, %fx%f%s%s%s", deep, cname(isa(l)), de ? " of " : "", de ? cname(isa(de)) : "", (double)p[0], (double)p[1], (double)b[2], (double)b[3], what, co ? ", has " : "", co ? cname(isa(co)) : "");
	}
	su = ask(l, "sublayers");
	for (n = su ? (int)F.count(su) : 0, i = 0; i < n && i < 400; i++) walk(g, F.at(su, i), al, deep + 1);
	F.restore(g);
}
static id_ layer_of(id_ w) {
	id_ l = ask(w, "layer");
	void *v = NULL;
	if (!l) l = ask(w, "_layer");
	if (!l && F.ivar && F.ivar(w, "_layer", &v)) l = v;
	return l;
}
static id_ root[24];
static int nroot;
static void roots(void) { /* the windows' layers, the lowest first; without any, the contexts' */
	float lv[24];
	id_ wins_[24], ctxs_[24];
	int i, j, nw, nc;
	pthread_mutex_lock(&wmx);
	for (nw = nwins, i = 0; i < nw; i++) wins_[i] = wins[i];
	for (nc = nctxs, i = 0; i < nc; i++) ctxs_[i] = ctxs[i];
	pthread_mutex_unlock(&wmx);
	nroot = 0;
	for (i = 0; i < nw; i++) {
		id_ l = layer_of(wins_[i]);
		float v = num(wins_[i], "windowLevel", 0);
		if (!l) continue;
		for (j = nroot; j > 0 && lv[j - 1] > v; j--) root[j] = root[j - 1], lv[j] = lv[j - 1];
		root[j] = l, lv[j] = v, nroot++;
	}
	if (!nroot)
		for (i = 0; i < nc; i++) {
			id_ l = ask(ctxs_[i], "layer");
			if (l) root[nroot++] = l;
		}
}
static int lit(const uint32_t *p) { /* how many dots aren't almost black */
	int i, n = 0;
	for (i = 0; i < PW * PH; i++)
		if (p[i] & 0x00f0f0f0u) n++;
	return n;
}
/* the picture with way w (0: the layers' own, 1: ours); how many of its dots are lit */
static int draw(int w) {
	rect_ all = {0, 0, PW, PH};
	id_ g = ctx[w];
	int i;
	if (never(w ? 'w' : 'r')) return -1;
	if (!w && !F.imeth(C_layer, S("renderInContext:"))) return -1;
	if (pics < 40 || by_thread) doing(by_thread ? 't' : w ? 'w' : 'r');
	F.save(g);
	F.fillrgb(g, 0, 0, 0, 1);
	F.fill(g, all);
	F.translate(g, 0, PH);
	F.scale(g, 1, -1);
	walked = w_img = w_draw = w_col = 0;
	for (i = 0; i < nroot; i++) {
		if (w) walk(g, root[i], 1, 0);
		else {
			float f[4] = {0, 0, 0, 0};
			F.save(g);
			if (floats(root[i], "frame", f, 4) == 4) F.translate(g, f[0], f[1]);
			(void)F.send(root[i], S("renderInContext:"), g);
			F.restore(g);
		}
	}
	F.restore(g);
	if (pics < 40 || by_thread) done();
	return lit(pic[w]);
}

/* ---------- the picture's file ---------- */
#ifndef HOST_TEST
static int k_seek(int fd, long at) { return (int)lseek(fd, (off_t)at, SEEK_SET) < 0 ? -1 : 0; }
#endif
static int publish(const uint32_t *p) { /* 1: changed and written */
	static uint32_t hd[16];
	static int fd = -1, any;
	int y0 = 0, y1 = PH - 1;
	size_t row = PW * 4, n;
	const char *b;
	if (any) {
		while (y0 < PH && !memcmp(p + y0 * PW, shown + y0 * PW, row)) y0++;
		if (y0 == PH) return 0;
		while (y1 > y0 && !memcmp(p + y1 * PW, shown + y1 * PW, row)) y1--;
	}
	if (fd < 0 && (fd = k_open(PIC, O_RDWR | O_CREAT)) < 0) {
		static int said;
		if (!said++) note("the picture's file: can't open it (%d)", fd);
		return 0;
	}
	hd[0] = 0x53314254, hd[2] = PW, hd[3] = PH, hd[4] = PW * 4, hd[5] = info;
	hd[1]++; /* (odd: being written) */
	if (k_seek(fd, 0) || k_write(fd, hd, sizeof hd) != (int)sizeof hd) return 0;
	memcpy(shown + y0 * PW, p + y0 * PW, (size_t)(y1 - y0 + 1) * row);
	if (k_seek(fd, (long)(sizeof hd + (size_t)y0 * row))) return 0;
	for (b = (const char *)(shown + y0 * PW), n = (size_t)(y1 - y0 + 1) * row; n;) {
		int r = k_write(fd, b, (unsigned)n);
		if (r <= 0) return 0;
		b += r, n -= (size_t)r;
	}
	hd[1]++, hd[6] = (uint32_t)++any;
	if (k_seek(fd, 0) || k_write(fd, hd, sizeof hd) != (int)sizeof hd) return 0;
	return 1;
}
static void small(const uint32_t *p) { /* the picture, very small, in the notes: 40 x 24 */
	char b[41];
	int x, y, i, j;
	for (y = 0; y < 24; y++) {
		for (x = 0; x < 40; x++) {
			unsigned s = 0;
			for (j = 0; j < 4; j++)
				for (i = 0; i < 2; i++) {
					uint32_t v = p[(y * 20 + j * 5) * PW + x * 8 + i * 4];
					s += (v & 255) + (v >> 8 & 255) + (v >> 16 & 255);
				}
			b[x] = " .:-=+*#%@"[s * 10 / 6121];
		}
		b[40] = 0;
		note("  |%s|", b);
	}
}

/* ---------- one round ---------- */
static volatile long last_main;
static int rounds, how, slow;
static void round1(int main_) {
	static int said_none, more;
	static long next;
	id_ pool = NULL, pc;
	int n0 = -1, n1 = -1, use, first, ways2;
	long t = secs();
	double a, b;
	if (pthread_mutex_trylock(&dmx)) return;
	rounds++, by_thread = !main_;
	if (t < next) goto out;
	if ((pc = F.cls("NSAutoreleasePool"))) pool = F.send(F.send(pc, S("alloc")), S("init"));
	roots();
	if (!nroot) {
		if (t >= 20 * (said_none + 1) && said_none < 8) said_none++, note("%d s: nothing to draw yet (windows %d, contexts %d)", (int)t, nwins, nctxs);
		goto end;
	}
	first = !pics || pics == 5 || pics == 20 || pics == 100;
	ways2 = usedway < 0 || !(pics % 10); /* (now and then both are tried: the one that shows more) */
	a = F.now();
	if (first) note("%d s: picture %d, on %s: windows %d, contexts %d, layers to draw %d", (int)t, pics + 1, main_ ? "the main thread" : "a thread of ours", nwins, nctxs, nroot);
	if (ways2 || usedway == 0) n0 = draw(0);
	if (ways2 || usedway == 1) {
		tree = first ? 70 : 0;
		n1 = draw(1);
		tree = 0;
	}
	b = F.now();
	use = n0 > 0 && n0 >= n1 ? 0 : 1;
	if (use == 1 && n1 < 0) use = 0;
	if ((use ? n1 : n0) < 0) {
		if (!how++) note("no way to draw is left");
		next = t + 5;
		goto end;
	}
	if (ways2) usedway = use;
	pics++;
	if (first || (ways2 && more++ < 6))
		note("  the layers' own way: %d dots lit; ours: %d (layers %d, pictures %d, views %d, colors %d); used: %s; %d ms", n0, n1, walked, w_img, w_draw, w_col, use ? "ours" : "theirs", (int)((b - a) * 1000));
	if (b - a > .7) slow++, next = t + 2; /* (SpringBoard needs its main thread too) */
	{ /* (a black one only after a real one: until then the screen shows iOS 4's side's three dots) */
		static int real_, dark;
		if ((use ? n1 : n0) >= 150) real_ = 1;
		if (!real_) {
			if (!dark++) note("  picture %d is black: not shown", pics);
			goto end;
		}
	}
	if (publish(pic[use]) && (first || pics < 4)) note("  picture %d written for the screen", pics);
	if (first) small(pic[use]);
end:
	if (pool) (void)F.send(pool, S("release"));
out:
	pthread_mutex_unlock(&dmx);
}
static unsigned t_sleep(unsigned n) { /* (liblockdown's) */
	static int c;
	if (++c == 1 || c == 100 || c == 1000) note("%d s: lockdown's wait of %d s made short (%d)", (int)secs(), (int)n, c);
	nap_us(c < 2000 ? 2000 : 100000);
	return 0;
}
static void t_timer(void *t, void *x) {
	static int once;
	(void)t, (void)x;
	last_main = secs();
	if (!once++) note("%d s: SpringBoard's main thread is in its loop", (int)secs());
	round1(1);
}
static void *t_thread(void *x) {
	int said = 0;
	(void)x;
	for (;;) {
		long t;
		nap_us(1000000);
		t = secs();
		if (t - last_main < 20 || never('t')) continue;
		if (!said++) note("%d s: SpringBoard's main thread is busy: a thread of ours draws", (int)t);
		if (said > 40) nap_us(4000000);
		round1(0);
	}
	return NULL;
}

/* ---------- the start ---------- */
#define N(f, lib, name) (*(void **)&F.f = find(lib, name))
static int load_all(void) {
	static const char *const cg = "CoreGraphics", *const cf = "CoreFoundation", *const oc = "libobjc";
	static const uint32_t ways3[] = {0x2002, 0x2006, 2, 6, 1}; /* blue first; or as it can */
	const char *miss = NULL;
	id_ cs;
	int i, k;
	N(cls, oc, "_objc_getClass"), N(sel, oc, "_sel_registerName"), N(send, oc, "_objc_msgSend"), N(stret, oc, "_objc_msgSend_stret");
	N(imeth, oc, "_class_getInstanceMethod"), N(mlist, oc, "_class_nextMethodList"), N(flush, oc, "__objc_flush_caches"), N(ivar, oc, "_object_getInstanceVariable"), N(clsname, oc, "_class_getName");
	N(bitmap, cg, "_CGBitmapContextCreate"), N(rgb, cg, "_CGColorSpaceCreateDeviceRGB"), N(save, cg, "_CGContextSaveGState"), N(restore, cg, "_CGContextRestoreGState");
	N(translate, cg, "_CGContextTranslateCTM"), N(scale, cg, "_CGContextScaleCTM"), N(concat, cg, "_CGContextConcatCTM");
	N(fillrgb, cg, "_CGContextSetRGBFillColor"), N(fill, cg, "_CGContextFillRect"), N(clip, cg, "_CGContextClipToRect"), N(fillcg, cg, "_CGContextSetFillColorWithColor");
	N(alpha, cg, "_CGContextSetAlpha"), N(image, cg, "_CGContextDrawImage"), N(imgtype, cg, "_CGImageGetTypeID"), N(coltype, cg, "_CGColorGetTypeID");
	N(type, cf, "_CFGetTypeID"), N(count, cf, "_CFArrayGetCount"), N(at, cf, "_CFArrayGetValueAtIndex"), N(timer, cf, "_CFRunLoopTimerCreate");
	N(loop, cf, "_CFRunLoopGetCurrent"), N(add, cf, "_CFRunLoopAddTimer"), N(modes, cf, "_kCFRunLoopCommonModes"), N(now, cf, "_CFAbsoluteTimeGetCurrent");
	N(mkthread, "libSystem", "_pthread_create");
#define M(f) if (!F.f) miss = #f
	M(cls); M(sel); M(send); M(stret); M(imeth); M(bitmap); M(rgb); M(save); M(restore); M(translate); M(scale); M(concat); M(fillrgb); M(fill); M(clip);
	M(fillcg); M(alpha); M(image); M(imgtype); M(coltype); M(type); M(count); M(at); M(now);
#undef M
	if (miss) { note("can't draw: iOS 1 has no %s", miss); return 0; }
	C_window = F.cls("UIWindow"), C_layer = F.cls("LKLayer");
	if (!C_layer) C_layer = F.cls("CALayer");
	note("classes: UIWindow %s, LKLayer %s (parent %s), LKContext %s; the layers' own drawing (renderInContext:): %s", C_window ? "yes" : "no", C_layer ? cname(C_layer) : "no",
	     C_layer ? cname(((id_ *)C_layer)[1]) : "-", F.cls("LKContext") ? "yes" : "no", C_layer && F.imeth(C_layer, S("renderInContext:")) ? "yes" : "no");
	if (!C_layer) return 0;
	if (!(cs = F.rgb())) { note("can't draw: no color space"); return 0; }
	for (i = 0; i < 5 && !ctx[1]; i++)
		for (k = 0; k < 2; k++) ctx[k] = F.bitmap(pic[k], PW, PH, 8, PW * 4, cs, info = ways3[i]);
	note("its own picture: %dx%d, kind %x: %s", PW, PH, info, ctx[0] && ctx[1] ? "ok" : "CoreGraphics can't");
	return ctx[0] && ctx[1];
}
static void begin(const char *from) {
	static int once;
	uint32_t i, n;
	int c = 0, k, ok;
	pthread_t th;
	if (once++) return;
	mark_load();
	for (k = 0, i = 0; i < (uint32_t)mkn; i++) k += mk[i] == '+';
	note("== %d s: the helper starts in SpringBoard (%s), its start number %d ==", (int)secs(), from, k);
	if (k > 7) { note("too many starts: it stays out"); return; }
	for (i = 0, n = _dyld_image_count(); i < n; i++)
		if (has(_dyld_get_image_name(i), "liblockdown")) c += point(i, "_sleep", (void *)(uintptr_t)t_sleep, NULL);
	note("libraries %d; lockdown's waits made short: %s", (int)n, c ? "yes" : "not found");
	ok = load_all();
	if (ok) hook_all();
	if (F.cls && F.imeth) names_all();
	if (!ok) return;
	last_main = secs() + 25; /* (it has its own start to do first) */
	if (F.timer && F.loop && F.add && F.modes) {
		id_ t = F.timer(NULL, F.now() + 3, .3, 0, 0, t_timer, NULL);
		if (t) F.add(F.loop(), t, *F.modes);
		note("the drawing timer: %s", t ? "set" : "can't");
	} else note("the drawing timer: no way to make one");
	if (F.mkthread) k = F.mkthread(&th, NULL, t_thread, NULL), note("the second way (a thread): %s", k ? "can't" : "ready");
}
static void *real_main, *real_server;
static int t_main(int argc, char **argv, id_ a, id_ b) {
	begin("UIApplicationMain");
	return ((int (*)(int, char **, id_, id_))real_main)(argc, argv, a, b);
}
static id_ t_server(id_ a, id_ b, id_ c, id_ d) {
	begin("LKPurpleServerStart");
	return ((id_ (*)(id_, id_, id_, id_))real_server)(a, b, c, d);
}
static int is_var(const char *e, const char *name) {
	while (*name) if (*e++ != *name++) return 0;
	return 1;
}
__attribute__((constructor)) static void start(int argc, char **argv, char **envp) {
	const char *me, *q;
	char **o;
	int n1 = 0, n2 = 0, ours = 0;
	uint32_t i, n;
	if (argc < 1 || argc > 4096 || !argv || envp != argv + argc + 1 || !argv[0]) return;
	for (o = envp; *envp; envp++) {
		const char *e = *envp;
		if (is_var(e, "DYLD_INSERT_LIBRARIES=")) ;
		else if (is_var(e, "THR0WBACK_T0=")) {
			for (ours = 1, e += 13, t0 = 0; *e >= '0' && *e <= '9'; e++) t0 = t0 * 10 + (*e - '0');
		} else *o++ = *envp;
	}
	*o = NULL;
	for (me = q = argv[0]; *q; q++)
		if (*q == '/') me = q + 1;
	if (!ours || !streq(me, "SpringBoard")) return; /* (a test: only loaded) */
	/* where the calls went before may be the loader's "find it at the first call": it needs to know which pointer it
	 * was, so the real ones are looked up here */
	real_main = find("UIKit.framework", "_UIApplicationMain");
	real_server = find("LayerKit.framework", "_LKPurpleServerStart");
	for (i = 0, n = _dyld_image_count(); i < n; i++) {
		if (real_main && (_dyld_get_image_header(i)->filetype == MH_EXECUTE)) n1 += point(i, "_UIApplicationMain", (void *)(uintptr_t)t_main, NULL);
		if (real_server && has(_dyld_get_image_name(i), "UIKit.framework")) n2 += point(i, "_LKPurpleServerStart", (void *)(uintptr_t)t_server, NULL);
	}
	note("in SpringBoard: libraries %d; UIApplicationMain %s, its calls %d; LKPurpleServerStart %s, its calls %d", (int)n, real_main ? "found" : "NOT found", n1, real_server ? "found" : "NOT found", n2);
}
