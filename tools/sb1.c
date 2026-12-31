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
 * (0.1.147) Touch: iOS 4's side reads the finger and sends it here (TOUCH, a pipe). On the main thread the view under it is
 * found (hitTest:forEvent:) and gets mouseDown:, mouseDragged:, mouseUp:, as iOS 1's own window server would do. They carry
 * an event; ours is a made-up one, and the questions about it (GSEventGetLocationInWindow ...) are answered here.
 * (0.1.152) It crashed SpringBoard twice (the 0.1.150 report): a window that was going away got watched again by its own
 * goodbye (dealloc calls setContentView: and the like), then was used after it was gone; and iOS 1's UIApplication doesn't
 * know sharedApplication (the buttons asked it). Now: a window that goes stays out, each one's class is checked before it's
 * used, and the app is found another way. The drawing thread only works till the main thread has drawn.
 * (0.1.153) The screen off and on again (the power button, or by itself): SpringBoard asks its window server to make the
 * screen black (LKPurpleServerSetScreenBlanked) and waits for an answer; that server has no screen, so SpringBoard stood
 * still for good. iOS 3 did the same (0.1.130). Now the question comes here: iOS 4's side makes the screen black and lit
 * again. The light, and the phone's sleep, are iOS 4's side's too: SpringBoard's own changes of them aren't passed on.
 * (0.1.180) The slider could stay where it was: a finger that went up without a word (a lost one; or SpringBoard was busy
 * for more touches than the list holds) never let go of it. Now the next touch lets go first, and an "up" always gets into
 * the list. Touches from before SpringBoard's start aren't replayed. One stop in a touch doesn't turn touch off any more
 * (three do). And SpringBoard hears that somebody is there, so it doesn't turn the screen off under a finger.
 * (0.1.181) For the report: how long a touch takes iOS 1, what kinds of views are on the emergency screen, and it says
 * after 4 s that the main thread stands still (its notes were full by then before).
 * (0.1.182) What the 0.1.181 report showed. The freeze: iOS 1 asks for Bluetooth each time its screen comes on, ours is off,
 * and it tried for 10 s; now the answer (the same: none) comes at once. The number pad and Cancel: they look at an event's
 * kind, and ours said 3001 (a later iOS's); iOS 1's are 1 down, 6 moved, 2 up. A lock knob left at the right end goes back.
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
#define NOTES_MAX 60000 /* (0.1.181: it was 30000, full before iOS 1 stood still) */
#define STUCK DIR1 "thr0wback-stuck.txt" /* (0.1.153) here: the main thread stands still: ios3_boot writes down where */
#define TOUCH DIR1 "thr0wback-touch.fifo" /* (0.1.147) the finger and the buttons, from iOS 4's side (gpuprobe show) */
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
	int i, n = 0;
	char t = c == 'm' ? '1' : c == 'b' ? '2' : 0; /* (0.1.180: a touch or a button may stop it twice: it can be iOS 1's own stop) */
	for (i = 0; i < mkn; i++)
		if (mk[i] == c - 32 || (t && mk[i] == t && ++n > 2)) return 1;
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
		if (c >= 'a' && c <= 'z') note("SpringBoard stopped while the helper did \"%s\" last time: %s", c == 'h' ? "watch windows" : c == 'r' ? "layers' own drawing" : c == 'w' ? "our own drawing" : c == 'n' ? "names" : c == 't' ? "a drawing thread" : c == 'm' ? "touch" : c == 'b' ? "a button" : c == 'p' ? "a moving picture" : c == 'i' ? "somebody is there" : "?", c == 'm' || c == 'b' ? "3 times at most" : "not again"),
			c = c == 'm' ? '1' : c == 'b' ? '2' : (char)(c - 32);
		if ((c >= 'A' && c <= 'Z') || c == '+' || c == '1' || c == '2') mk[mkn++] = c;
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
static int is_var(const char *e, const char *name) {
	while (*name) if (*e++ != *name++) return 0;
	return 1;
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
	id_ (*data)(void *, const void *, long);
	unsigned long long (*stamp)(void);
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
static id_ wins[24], wcls[24], ctxs[24]; /* wcls: each window's class when it came (0.1.152) */
static id_ going[16]; /* (0.1.152) windows in their dealloc right now: it calls watched methods too. Empty again at the next timer */
static int nwins, nctxs, gone_on, ngoing, lost_; /* gone_on: we hear when a window goes */
static pthread_mutex_t wmx = PTHREAD_MUTEX_INITIALIZER, dmx = PTHREAD_MUTEX_INITIALIZER;

static int keep(id_ *v, int *n, id_ o) { /* 1: new */
	int i;
	for (i = 0; i < *n; i++)
		if (v[i] == o) return 0;
	if (*n >= 24) return 0;
	if (v == wins) wcls[*n] = isa(o);
	v[(*n)++] = o;
	return 1;
}
static void drop(id_ *v, int *n, id_ o) {
	int i, k;
	for (i = 0; i < *n; i++)
		if (v[i] == o) {
			for (k = i; k + 1 < *n; k++) {
				v[k] = v[k + 1];
				if (v == wins) wcls[k] = wcls[k + 1];
			}
			(*n)--;
			return;
		}
}
static int is_going(id_ o, int back) { /* back: a new one at the same place: no longer going */
	int i;
	for (i = 0; i < ngoing; i++)
		if (going[i] == o) {
			if (back) going[i] = going[--ngoing];
			return !back;
		}
	return 0;
}
/* the windows that are still windows, into w: how many. A place that holds something else now is forgotten */
static int windows(id_ *w) {
	int i, n = 0;
	pthread_mutex_lock(&wmx);
	for (i = 0; i < nwins;) {
		if (isa(wins[i]) == wcls[i]) { w[n++] = wins[i++]; continue; }
		if (lost_++ < 5) note("%d s: a window went without a word: forgotten", (int)secs());
		drop(wins, &nwins, wins[i]);
	}
	pthread_mutex_unlock(&wmx);
	return n;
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
		if (hooks[n].gone) {
			drop(wins, &nwins, self);
			if (!is_going(self, 0) && ngoing < 16) going[ngoing++] = self;
		} else if (!is_going(self, n < 2)) new_ = keep(wins, &nwins, self) && !gone_on; /* (0, 1: a new one starts) */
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
	static const char *const lw[] = {"ender", "isplay", "raw", "ontents", "ransform", "ublayers", "ontext", "idden", "pacity", "ackground", "resentation", "nimation", NULL};
	static const char *const vw[] = {"ouse", "itTest", "vent", "ayer", "raw", "isplay", "ender", "indow", NULL};
	static const char *const sw[] = {"vent", "utton", "indow", "ock", "ctivat", "isplay", "ouse", "ouch", "menuButton", NULL};
	static const char *const iw[] = {"dle", "dim", "Dim", "lank", "Lock", "leep", "userEvent", NULL};
	if (never('n')) return;
	doing('n');
	names_of("LKContext", NULL), names_of("LKLayer", lw), names_of("UIWindow", NULL), names_of("UIView", vw);
	names_of("UIApplication", sw), names_of("SBUIController", sw), names_of("SpringBoard", iw);
	done();
}

/* ---------- drawing ---------- */
static uint32_t pic[2][PW * PH], shown[PW * PH];
static id_ ctx[2];
static uint32_t info;
static int hot; /* a finger was there just now: things move */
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
	nw = windows(wins_);
	pthread_mutex_lock(&wmx);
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
	if (pics < 3 || by_thread) doing(by_thread ? 't' : w ? 'w' : 'r');
	F.save(g);
	F.fillrgb(g, 0, 0, 0, 1);
	F.fill(g, all);
	F.translate(g, 0, PH);
	F.scale(g, 1, -1);
	walked = w_img = w_draw = w_col = 0;
	for (i = 0; i < nroot; i++) {
		if (hot && !by_thread && !never('p') && meth(root[i], "presentationLayer")) { /* (0.1.147) the moving copy, while things move */
			static int n;
			id_ m;
			if (n < 3) doing('p');
			if ((m = ask(root[i], "presentationLayer"))) root[i] = m;
			if (n < 3) n++, done();
		}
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
	if (pics < 3 || by_thread) done();
	return lit(pic[w]);
}

/* ---------- the picture's file ---------- */
#ifndef HOST_TEST
static int k_seek(int fd, long at) { return (int)lseek(fd, (off_t)at, SEEK_SET) < 0 ? -1 : 0; }
#endif
static uint32_t hd[16]; /* the file's start; hd[7]: the screen is dark (0.1.153) */
static int pic_fd = -1;
static int publish(const uint32_t *p) { /* 1: changed and written */
	static int any;
	int fd = pic_fd;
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
	pic_fd = fd;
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
/* (0.1.153) the screen off or on */
static volatile int dark, blanks; /* blanks: how often SpringBoard said it itself */
static void tell_dark(void) { /* to iOS 4's side, when it changed (on the main thread, as publish) */
	uint32_t d = dark ? 1 : 0;
	if (pic_fd < 0 || hd[7] == d) return;
	hd[7] = d, hd[1] += 2;
	if (k_seek(pic_fd, 0) || k_write(pic_fd, hd, sizeof hd) != (int)sizeof hd) hd[7] = !d; /* (again at the next turn) */
}
static int t_blank(int on) { /* LKPurpleServerSetScreenBlanked, SpringBoard's */
	on = (on & 0xff) != 0;
	if (blanks++ < 20) note("%d s: SpringBoard wants the screen %s: iOS 4's side does it", (int)secs(), on ? "off" : "on");
	dark = on;
	return 0;
}
static int (*io_class)(uint32_t, char *), (*real_props)(uint32_t, id_), (*real_prop)(uint32_t, id_, id_);
static int ours(uint32_t e) { /* the screen's light and the phone's sleep: iOS 4's side has them */
	static int said;
	char c[128];
	int is;
	c[0] = 0;
	if (!io_class || io_class(e, c)) return 0;
	c[127] = 0;
	is = has(c, "Backlight") || streq(c, "IOPMrootDomain");
	if (said++ < 8) note("%d s: SpringBoard sets something in %s: %s", (int)secs(), c, is ? "not passed on" : "passed on");
	return is;
}
static int t_props(uint32_t e, id_ d) { return ours(e) ? 0 : real_props(e, d); }
static int t_prop(uint32_t e, id_ k, id_ v) { return ours(e) ? 0 : real_prop(e, k, v); }
static int t_sleepnow(uint32_t c) {
	static int said;
	(void)c;
	if (said++ < 5) note("%d s: SpringBoard says \"sleep now\": not passed on", (int)secs());
	return (int)0xe00002c2; /* (a bad argument) */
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
static int rounds, how, hots;
static double took, hot_s;
static void round1(int main_) {
	static int said_none, more;
	id_ pool = NULL, pc;
	int n0 = -1, n1 = -1, use, first, ways2;
	long t = secs();
	double a, b;
	if (pthread_mutex_trylock(&dmx)) return;
	rounds++, by_thread = !main_;
	if ((pc = F.cls("NSAutoreleasePool"))) pool = F.send(F.send(pc, S("alloc")), S("init"));
	roots();
	if (!nroot) {
		if (t >= 20 * (said_none + 1) && said_none < 8) said_none++, note("%d s: nothing to draw yet (windows %d, contexts %d)", (int)t, nwins, nctxs);
		goto end;
	}
	first = !pics || pics == 5 || pics == 20 || pics == 100;
	ways2 = usedway < 0 || pics < 4 || (!hot && !(pics % 25)); /* (now and then both are tried: the one that shows more) */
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
		goto end;
	}
	/* (0.1.152) once one is chosen, the other must show a quarter more: no jumping between two that are alike */
	if (ways2 && usedway >= 0 && pics >= 4 && use != usedway && (usedway ? n1 : n0) >= 0 && (use ? n1 : n0) < (usedway ? n1 : n0) + ((usedway ? n1 : n0) >> 2)) use = usedway;
	if (ways2) usedway = use;
	pics++;
	if (first || (ways2 && more++ < 6))
		note("  the layers' own way: %d dots lit; ours: %d (layers %d, pictures %d, views %d, colors %d); used: %s; %d ms", n0, n1, walked, w_img, w_draw, w_col, use ? "ours" : "theirs", (int)((b - a) * 1000));
	took = b - a;
	if (hot && hots++ < 400) hot_s += took;
	if (hots == 30 || hots == 300) note("%d s: while things move: %d ms a picture (%d)", (int)t, (int)(hot_s * 1000 / hots), hots), hots++;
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
	pthread_mutex_unlock(&dmx);
}
static unsigned t_sleep(unsigned n) { /* (liblockdown's) */
	static int c;
	if (++c == 1 || c == 100 || c == 1000) note("%d s: lockdown's wait of %d s made short (%d)", (int)secs(), (int)n, c);
	nap_us(c < 4000 ? 2000 : 5000); /* (0.1.152: it was 100 ms after a while: SpringBoard's main thread stood still 1 s a question) */
	return 0;
}
/* ---------- touch (0.1.147) ---------- */
typedef struct { float x, y; } pt_;
typedef struct { uint32_t sign; int kind; float x, y; uint32_t ms; } rec_; /* kind: 1 down, 2 moved, 3 up; 11 a button down, 13 up (x: which) */
#define T_SIGN 0x48435554u
static rec_ q[64];
static int qn, touches, keys;
static pthread_mutex_t qmx = PTHREAD_MUTEX_INITIALIZER;
static id_ fake;     /* our event */
static pt_ at_, down_; /* the finger now, in the window under it; where it went down */
static float moved_x, moved_y;
static id_ under, under_win;
static float win_x, win_y;

#define NGS 9
typedef struct { const char *name; void *ours, *real; } gs_;
static gs_ gs[NGS];
static pt_ t_loc(id_ e) { return e == fake ? at_ : ((pt_ (*)(id_))gs[0].real)(e); }
static pt_ t_in(id_ e) { return e == fake ? at_ : ((pt_ (*)(id_))gs[1].real)(e); }
static pt_ t_out(id_ e) { return e == fake ? at_ : ((pt_ (*)(id_))gs[2].real)(e); }
static int t_clicks(id_ e) { return e == fake ? 1 : ((int (*)(id_))gs[3].real)(e); }
static int t_chord(id_ e) { return e == fake ? 0 : ((int (*)(id_))gs[4].real)(e); }
static unsigned long long t_when(id_ e) { return e == fake ? F.stamp() : ((unsigned long long (*)(id_))gs[5].real)(e); }
static float t_dx(id_ e) { return e == fake ? moved_x : ((float (*)(id_))gs[6].real)(e); }
static float t_dy(id_ e) { return e == fake ? moved_y : ((float (*)(id_))gs[7].real)(e); }
static int ev_kind = 1; /* (0.1.182) our event's kind, as iOS 1 has them: 1 a finger down, 6 moved, 2 all up; 1000 .. the buttons */
static int kind_n; /* how often iOS 1 asked for it */
static int t_kind(id_ e) { return e == fake ? kind_n++, ev_kind : ((int (*)(id_))gs[8].real)(e); }
static gs_ gs[NGS] = {
    {"_GSEventGetLocationInWindow", (void *)t_loc, NULL}, {"_GSEventGetInnerMostPathPosition", (void *)t_in, NULL}, {"_GSEventGetOuterMostPathPosition", (void *)t_out, NULL},
    {"_GSEventGetClickCount", (void *)t_clicks, NULL}, {"_GSEventIsChordingHandEvent", (void *)t_chord, NULL}, {"_GSEventGetTimestamp", (void *)t_when, NULL},
    {"_GSEventGetDeltaX", (void *)t_dx, NULL}, {"_GSEventGetDeltaY", (void *)t_dy, NULL}, {"_GSEventGetType", (void *)t_kind, NULL},
};
/* what library i asks others for that starts with w, in the notes */
static void wants(uint32_t i, const char *w) {
	const struct mach_header *h = _dyld_get_image_header(i);
	const struct nlist *s;
	const char *str;
	char b[640], *p = b, *e = b + sizeof b - 60;
	uint32_t k;
	tab_t t;
	if (!tab_of(h, _dyld_get_image_vmaddr_slide(i), &t)) return;
	s = (const void *)(t.base + t.st->symoff), str = (const void *)(t.base + t.st->stroff);
	for (k = 0; k < t.st->nsyms && p < e; k++, s++) {
		uint32_t x = (uint32_t)s->n_un.n_strx;
		if ((s->n_type & N_STAB) || (s->n_type & N_TYPE) == N_SECT || x >= t.st->strsize || !is_var(str + x, w)) continue;
		p = put_s(p, e, " ", 1), p = put_s(p, e + 58, str + x + 1, 56);
	}
	*p = 0;
	if (p > b) note("asks for: %s:%s", _dyld_get_image_name(i), b);
}
/* the questions about an event come here, in every library there now (called again when there are more) */
static void gs_point(void) {
	static uint32_t did;
	uint32_t i, n = _dyld_image_count();
	int k, c = 0, d = 0;
	if (n == did) return;
	for (k = 0; k < NGS; k++)
		if (!gs[k].real) gs[k].real = find("GraphicsServices", gs[k].name);
	for (i = did; i < n; i++) {
		if (has(_dyld_get_image_name(i), "GraphicsServices")) continue;
		for (k = 0; k < NGS; k++)
			if (gs[k].real && (k != 5 || F.stamp)) c += point(i, gs[k].name, gs[k].ours, NULL);
		if (d < 4 && (has(_dyld_get_image_name(i), "UIKit.framework") || has(_dyld_get_image_name(i), "SpringBoard") || has(_dyld_get_image_name(i), "TelephonyUI"))) d++, wants(i, "_GSEvent");
	}
	note("touch: libraries %d to %d: %d questions about an event come here", (int)did, (int)n, c);
	for (k = 0; k < NGS && !did; k++)
		if (!gs[k].real) note("touch: iOS 1 has no %s", gs[k].name + 1);
	did = n;
}
/* (0.1.182) a button's own word ("Cancel was tapped") goes through here: counted, and in the notes */
static int acts;
static void *real_act;
static void t_act(id_ me, const char *s, const char *a, id_ to, id_ e) {
	if (acts++ < 12) note("  %s says %s to %s", cname(isa(me)), a ? a : "nothing", to ? cname(isa(to)) : "nobody");
	((void (*)(id_, const char *, const char *, id_, id_))real_act)(me, s, a, to, e);
}
static void hear_acts(void) {
	static int once;
	id_ c = F.cls("UIControl");
	method_ *m;
	if (once || !c) return;
	once++;
	m = F.imeth(c, S("sendAction:toTarget:forEvent:"));
	note("buttons: their words: %s", m ? "heard" : "no way to hear them");
	if (!m) return;
	real_act = m->imp;
	__sync_synchronize();
	m->imp = (void *)(uintptr_t)t_act;
	if (F.flush) F.flush(c);
}
/* a tapped button that says nothing by itself in half a second: its word is asked for, once */
static id_ quiet;
static int quiet_acts;
static double quiet_at;
static void tapped(id_ v) { /* v: under, before its mouseUp: */
	id_ c = F.cls("UIControl");
	float b[4];
	id_ l = layer_of(v), up;
	float x = at_.x, y = at_.y;
	int i;
	if (quiet || !real_act || !c || !kind(v, c) || !meth(v, "sendActionsForEvents:") || !yes(v, "hasOneOrMoreTargets", 0) || !yes(v, "isEnabled", 1)) return;
	for (i = 0, up = v; up && up != under_win && i < 30; i++, up = ask(up, "superview")) { /* the finger, in v's own places */
		float f[4];
		if (floats(layer_of(up), "frame", f, 4) != 4) return;
		x -= f[0], y -= f[1];
	}
	if (up != under_win || floats(l, "bounds", b, 4) != 4 || x < -10 || y < -10 || x >= b[2] + 10 || y >= b[3] + 10) return;
	quiet = F.send(v, S("retain")), quiet_acts = acts, quiet_at = F.now() + .5;
}
static void still_quiet(void) {
	id_ v = quiet, up;
	int i;
	if (!v || F.now() < quiet_at) return;
	quiet = NULL;
	if (acts == quiet_acts) {
		for (i = 0, up = v; up && !(C_window && kind(up, C_window)) && i < 30; i++) up = ask(up, "superview");
		if (up && i < 30) {
			static int said;
			if (said++ < 10) note("%d s: %s said nothing by itself: asked", (int)secs(), cname(isa(v)));
			(void)F.send(v, S("sendActionsForEvents:"), 64); /* (up, inside it) */
		}
	}
	(void)F.send(v, S("release"));
}
static void tell(id_ v, const char *what) { /* v, or the first view around it that knows the word */
	static int slow;
	int i;
	for (i = 0; v && i < 30; i++, v = ask(v, "superview"))
		if (meth(v, what)) {
			const char *c = cname(isa(v)); /* (before: the view may be gone after) */
			double a = F.now();
			(void)F.send(v, S(what), fake);
			a = F.now() - a;
			if (a >= .3 && slow++ < 40) note("  %s of %s took %d ms", what, c, (int)(a * 1000)); /* (0.1.181) */
			return;
		}
}
/* (0.1.181) the views in v, for the notes: which ones there are, and where */
static int vt_left;
static void views_in(id_ v, int deep) {
	float f[4] = {0, 0, 0, 0};
	id_ l = layer_of(v), su;
	int i, n;
	if (!l || deep > 9 || vt_left <= 0) return;
	vt_left--;
	(void)floats(l, "frame", f, 4);
	note("  %d %s at %d, %d, %dx%d%s", deep, cname(isa(v)), (int)f[0], (int)f[1], (int)f[2], (int)f[3], yes(l, "isHidden", 0) ? ", hidden" : "");
	su = ask(v, "subviews");
	for (n = su && meth(su, "count") ? (int)F.count(su) : 0, i = 0; i < n; i++) views_in(F.at(su, i), deep + 1);
}
/* a kind of view a finger is on for the first time: its words, its parents' (iOS 1's own ones), and what is in its window */
static void new_kind(id_ v, id_ win) {
	static const char *seen[10];
	static int ns, trees;
	id_ c = isa(v);
	int i, up;
	for (up = 0; c && up < 4; up++, c = ((id_ *)c)[1]) {
		const char *n = cname(c);
		if (!(n[0] == 'S' && n[1] == 'B') && !(n[0] == 'T' && n[1] == 'P')) break;
		for (i = 0; i < ns && !streq(seen[i], n); i++) ;
		if (i < ns) return;
		if (ns == 10) return;
		seen[ns++] = n;
		names_of(n, NULL);
	}
	if (up && win && trees++ < 3) note("  what's in this window:"), vt_left = 60, views_in(win, 0);
}
static id_ hit_own(id_ l, float x, float y, int deep) { /* the deepest view there, by the layers' places */
	float b[4], p[4] = {0, 0, 0, 0}, a[4] = {.5f, .5f, 0, 0};
	id_ su, de, h;
	int n;
	if (!l || deep > 40 || yes(l, "isHidden", 0) || floats(l, "bounds", b, 4) != 4) return NULL;
	if (!floats(l, "position", p, 4)) p[0] = b[2] / 2, p[1] = b[3] / 2;
	(void)floats(l, "anchorPoint", a, 4);
	x -= p[0] - a[0] * b[2] - b[0], y -= p[1] - a[1] * b[3] - b[1];
	if (x < b[0] || y < b[1] || x >= b[0] + b[2] || y >= b[1] + b[3]) return NULL;
	su = ask(l, "sublayers");
	for (n = su ? (int)F.count(su) : 0; n-- > 0;)
		if ((h = hit_own(F.at(su, n), x, y, deep + 1))) return h;
	de = ask(l, "delegate");
	return de && meth(de, "mouseDown:") ? de : NULL;
}
static void find_under(float x, float y) {
	id_ w[24], l, h;
	float lv[24], f[4];
	int i, j, n, k = 0;
	under = under_win = NULL;
	n = windows(w);
	for (i = 0; i < n; i++) { /* the highest first; of the same height, the newest */
		id_ o = w[i];
		float v = num(o, "windowLevel", 0);
		for (j = k; j > 0 && lv[j - 1] <= v; j--) w[j] = w[j - 1], lv[j] = lv[j - 1];
		w[j] = o, lv[j] = v, k++;
	}
	for (i = 0; i < n; i++) {
		method_ *m = meth(w[i], "hitTest:forEvent:");
		if (!(l = layer_of(w[i])) || yes(l, "isHidden", 0) || num(l, "opacity", 1) < .01f || floats(l, "frame", f, 4) != 4) continue;
		if (x < f[0] || y < f[1] || x >= f[0] + f[2] || y >= f[1] + f[3]) continue;
		at_.x = x - f[0], at_.y = y - f[1];
		h = NULL;
		if (m && m->types && m->types[0] == '@') h = ((id_ (*)(id_, const char *, pt_, id_))F.send)(w[i], S("hitTest:forEvent:"), at_, fake);
		if (!h || h == w[i]) {
			id_ h2 = hit_own(l, x, y, 0);
			if (h2) h = h2;
		} else { /* (0.1.182) a button or pad lies on it that didn't say it's there: that one */
			id_ c = F.cls("UIControl"), h2 = c && !kind(h, c) ? hit_own(l, x, y, 0) : NULL, u = h2;
			for (j = 0; u && u != h && j < 30; j++) u = ask(u, "superview");
			if (h2 && h2 != h && u == h && kind(h2, c) && yes(h2, "isEnabled", 1)) {
				static int said;
				if (said++ < 5) note("  %s didn't say it's there: taken", cname(isa(h2)));
				h = h2;
			}
		}
		if (!h || (h == w[i] && i + 1 < n)) continue; /* (an empty one on top) */
		under = h, under_win = w[i], win_x = f[0], win_y = f[1];
		return;
	}
}
static double off_at; /* (0.1.153) */
static id_ the_app(void) { /* (0.1.152) iOS 1's UIApplication doesn't know sharedApplication: UIKit's own UIApp, or up from a window */
	static id_ *g;
	static int looked;
	id_ ac = F.cls("UIApplication"), w[24], o;
	int i, k, n;
	if (!looked++) {
		g = find("UIKit.framework", "_UIApp");
		note("the app: UIKit's UIApp %s, sharedApplication %s", g ? "found" : "not found", meth(ac, "sharedApplication") ? "yes" : "no");
	}
	if (g && *g) return *g;
	if (meth(ac, "sharedApplication")) return F.send(ac, S("sharedApplication"));
	for (n = windows(w), i = 0; i < n; i++)
		for (o = w[i], k = 0; o && k < 20; k++, o = ask(o, "nextResponder"))
			if (ac && kind(o, ac)) return o;
	return NULL;
}
static void button(int which, int down) { /* the Home button; the power button (only a short press: never iOS 1's own power off) */
	static uint32_t t_down;
	id_ app;
	static const char *const nm[4] = {"menuButtonDown:", "menuButtonUp:", "lockButtonDown:", "lockButtonUp:"};
	int k = which == 0x40 ? 0 : which == 0x30 ? 2 : -1, was = dark, b0 = blanks;
	if (k < 0 || never('b')) return;
	if (!keys) doing('b');
	app = the_app();
	if (!keys) done();
	ev_kind = k == 2 ? 1010 : down ? 1000 : 1001;
	if (!app) {
		if (!keys++) note("%d s: a button: the app isn't found", (int)secs());
		return;
	}
	if (k == 2) {
		uint32_t now = (uint32_t)(long)((F.now() - 1e8 * (double)(long)(F.now() / 1e8)) * 10);
		if (down) { t_down = now; return; }
		if (now - t_down > 7) return;
		if (keys++ < 10) doing('b');
		if (meth(app, nm[2])) (void)F.send(app, S(nm[2]), fake);
		ev_kind = 1011;
		if (meth(app, nm[3])) (void)F.send(app, S(nm[3]), fake);
	} else {
		if (keys++ < 10) doing('b');
		if (meth(app, nm[down ? 0 : 1])) (void)F.send(app, S(nm[down ? 0 : 1]), fake);
	}
	ev_kind = 1;
	/* (0.1.153) a button always brings a dark screen back, whatever SpringBoard says. Lit, and SpringBoard never says
	 * anything about its screen: dark 3 s after the power button */
	if (was) dark = 0, off_at = 0;
	else if (k == 2 && blanks == b0) off_at = F.now() + 3;
	if (keys <= 10) {
		done();
		note("%d s: %s button %s: SpringBoard %s it", (int)secs(), k ? "the power" : "the Home", k ? "pressed" : down ? "down" : "up", meth(app, nm[k + (k ? 0 : !down)]) ? "knows" : "doesn't know");
	}
}
/* (0.1.152) what's on the screen some time after a finger went up, for the report */
static void after(void) {
	id_ w[24], l, su;
	int i, k, n = windows(w), m;
	note("%d s: after touch %d: %d windows, pictures %d, %d ms each", (int)secs(), touches, n, pics, (int)(took * 1000));
	for (i = 0; i < n; i++) {
		float f[4] = {0, 0, 0, 0};
		char b[260], *p = b, *e = b + sizeof b - 50;
		l = layer_of(w[i]), su = ask(w[i], "subviews");
		(void)floats(l, "frame", f, 4);
		for (m = su && meth(su, "count") ? (int)F.count(su) : 0, k = 0; k < m && k < 6 && p < e; k++) {
			id_ v = F.at(su, k), vl = layer_of(v);
			p = put_s(p, e, " ", 1), p = put_s(p, e + 48, cname(isa(v)), 40);
			if (yes(vl, "isHidden", 0)) p = put_s(p, e + 49, "(-)", 3);
		}
		*p = 0;
		note("  %s at %d, %d, %dx%d, height %d, %s%d%%:%s", cname(isa(w[i])), (int)f[0], (int)f[1], (int)f[2], (int)f[3], (int)num(w[i], "windowLevel", 0), yes(l, "isHidden", 0) ? "hidden, " : "", (int)(num(l, "opacity", 1) * 100), b);
	}
}
/* (0.1.180) the finger goes up: the view that had it hears it */
static void let_go(void) {
	id_ u = under;
	under = NULL;
	if (!u) return;
	ev_kind = 2;
	if (F.cls("UIControl")) tapped(u);
	tell(u, "mouseUp:");
	ev_kind = 1;
	(void)F.send(u, S("release"));
}
/* (0.1.182) Bluetooth: iOS 1's own is off here. [BluetoothManager sharedInstance] tried for 10 s each time SpringBoard asked (at
 * its start, and when the screen comes on), then gave nothing: now it gives nothing at once */
static id_ t_noblue(id_ me, const char *s) {
	static int n;
	(void)me, (void)s;
	if (n++ < 6) note("%d s: SpringBoard asks for Bluetooth: there's none, said at once", (int)secs());
	return NULL;
}
static int t_nap(unsigned us) { /* MobileBluetooth's waits, if the class above isn't there yet */
	static int n;
	(void)us;
	nap_us(++n < 2000 ? 2000 : 50000);
	return 0;
}
static void no_wait(void) {
	static int done_, naps;
	id_ c = done_ ? NULL : F.cls("BluetoothManager");
	method_ *m = c ? meth(c, "sharedInstance") : NULL;
	uint32_t i, n;
	if (done_) return;
	if (m && m->types && m->types[0] == '@') {
		done_ = 1;
		m->imp = (void *)(uintptr_t)t_noblue;
		__sync_synchronize();
		if (F.flush) F.flush(c), F.flush(isa(c));
		note("Bluetooth's wait: out");
		return;
	}
	for (i = 0, n = _dyld_image_count(); i < n && !naps; i++)
		if (has(_dyld_get_image_name(i), "MobileBluetooth")) naps = point(i, "_usleep", (void *)(uintptr_t)t_nap, NULL), note("Bluetooth's wait: %s", naps ? "short" : "not found");
}
/* the lock bar on the screen, its knob at the right end, and nobody touches it: iOS 1's own way puts it back. (After a real
 * slide the bar is gone in less than a second) */
static id_ lock_bar(id_ v, int deep) {
	id_ su, b;
	int i, n;
	if (!v || deep > 5 || yes(layer_of(v), "isHidden", 0)) return NULL;
	if (streq(cname(isa(v)), "TPBottomLockBar")) return v;
	su = ask(v, "subviews");
	for (n = su && meth(su, "count") ? (int)F.count(su) : 0, i = 0; i < n && i < 40; i++)
		if ((b = lock_bar(F.at(su, i), deep + 1))) return b;
	return NULL;
}
static void knob_back(double touched) {
	static double next;
	static int seen, times;
	double t = F.now();
	id_ w[24], b = NULL, su, k = NULL;
	float f[4];
	int i, n;
	if (t < next || times > 30) return;
	next = t + 1;
	if (under || dark || t < touched + 1.5) { seen = 0; return; }
	for (n = windows(w), i = 0; i < n && !b; i++)
		if (streq(cname(isa(w[i])), "SBAlertWindow") || !F.cls("SBAlertWindow")) b = lock_bar(w[i], 0);
	if (!b || floats(layer_of(b), "frame", f, 4) != 4 || f[0] < -2 || f[0] > 2) { seen = 0; return; }
	su = ask(b, "subviews");
	for (n = su && meth(su, "count") ? (int)F.count(su) : 0, i = 0; i < n && !k; i++)
		if (streq(cname(isa(F.at(su, i))), "TPLockKnobView")) k = F.at(su, i);
	if (!k || floats(layer_of(k), "frame", f, 4) != 4 || f[0] < 150) { seen = 0; return; }
	if (seen++ < 2 || !meth(b, "relock")) return;
	seen = 0;
	if (times++ < 8) note("%d s: the knob stands at the right (%d), nobody there: back", (int)secs(), (int)f[0]);
	(void)F.send(b, S("relock"));
}
/* (0.1.182) the clock stayed empty after the number screen: has it text (how many letters), and which words does iOS 1 know for it? */
static int letters(id_ v, const char *what) {
	id_ t = ask(v, what);
	return t && meth(t, "length") ? (int)(uintptr_t)F.send(t, S("length")) : 0;
}
static void lcds(id_ v, int deep) {
	id_ su, up;
	float f[4] = {0, 0, 0, 0};
	int i, n;
	if (!v || deep > 5) return;
	if (streq(cname(isa(v)), "TPLCDView")) {
		up = ask(v, "superview"), (void)floats(layer_of(v), "frame", f, 4);
		note("  the text field in %s at %d, %d: %d letters, below %d", up ? cname(isa(up)) : "nothing", (int)f[0], (int)f[1], letters(v, "text"), letters(v, "label"));
		return;
	}
	su = ask(v, "subviews");
	for (n = su && meth(su, "count") ? (int)F.count(su) : 0, i = 0; i < n && i < 40; i++) lcds(F.at(su, i), deep + 1);
}
static void clocks(int words) {
	static int once;
	id_ w[24];
	int i, n = windows(w);
	for (i = 0; i < n; i++)
		if (streq(cname(isa(w[i])), "SBAlertWindow")) lcds(w[i], 0);
	if (!words || once++) return;
	names_of("SBAwayView", NULL), names_of("SBAwayController", NULL), names_of("SBEmergencyCallAlert", NULL), names_of("TPBottomLockBar", NULL);
}
/* (0.1.180) SpringBoard turns the screen off when no finger came for a while, and ours don't come its own way: it's told,
 * once a second at most (only if it knows the word, with a yes or no after it) */
static void somebody(void) {
	static const char *const w = "resetIdleTimerAndUndim:";
	static double last;
	static int said;
	double n = F.now();
	id_ app;
	method_ *m;
	if (dark || never('i') || (last > 0 && n < last + 1)) return;
	last = n;
	if (said < 2) doing('i');
	app = the_app();
	m = app ? meth(app, w) : NULL;
	if (m && !(m->types && m->types[0] == 'v' && (has(m->types, ":4c8") || has(m->types, ":4B8")))) m = NULL;
	if (m) (void)F.send(app, S(w), 1);
	if (said < 2) done();
	if (!said++) note("%d s: the app is %s: it %s that somebody is there", (int)secs(), app ? cname(isa(app)) : "not found", m ? "hears" : "can't hear");
}
static int deliver(void) { /* on the main thread; how many */
	rec_ v[64];
	int i, n;
	pthread_mutex_lock(&qmx);
	for (n = qn, i = 0; i < n; i++) v[i] = q[i];
	qn = 0;
	pthread_mutex_unlock(&qmx);
	if (!n || !fake) return 0;
	gs_point();
	for (i = 0; i < n; i++) {
		float x = v[i].x * PW, y = v[i].y * PH;
		int first = touches < 12;
		if (v[i].kind > 10) { button((int)v[i].x, v[i].kind == 11); continue; }
		if (never('m')) continue;
		somebody();
		if (v[i].kind == 1) {
			if (under) { /* (0.1.180) its "up" never came */
				static int said;
				if (said++ < 5) note("%d s: touch %d never went up: let go now", (int)secs(), touches);
				if (first) doing('m');
				let_go();
				if (first) done();
			}
			touches++;
			if (first) doing('m');
			ev_kind = 1;
			find_under(x, y);
			moved_x = moved_y = 0, down_ = at_;
			if (under) (void)F.send(under, S("retain"));
			if (touches <= 40) {
				id_ u = under, u2 = u ? ask(u, "superview") : NULL, u3 = u2 ? ask(u2, "superview") : NULL;
				note("%d s: touch %d at %d, %d: %s in %s in %s, window %s", (int)secs(), touches, (int)x, (int)y, u ? cname(isa(u)) : "nothing", u2 ? cname(isa(u2)) : "-", u3 ? cname(isa(u3)) : "-", under_win ? cname(isa(under_win)) : "-");
				if (u) new_kind(u, under_win); /* (0.1.181) */
			}
			if (under && streq(cname(isa(under)), "TPPhonePad") && meth(under, "setPlaysSounds:")) (void)F.send(under, S("setPlaysSounds:"), 0); /* (0.1.182: iOS 1 has no sound here, and could wait for it) */
			if (under) tell(under, "mouseDown:");
		} else if (under) {
			if (first) doing('m');
			moved_x = x - win_x - at_.x, moved_y = y - win_y - at_.y;
			at_.x = x - win_x, at_.y = y - win_y;
			if (v[i].kind == 2) ev_kind = 6, tell(under, "mouseDragged:"), ev_kind = 1;
			else {
				let_go();
				if (touches <= 40) note("  up at %d, %d (moved %d, %d)", (int)x, (int)y, (int)(at_.x - down_.x), (int)(at_.y - down_.y));
			}
		}
		if (first) done();
	}
	return n;
}
static void *t_reader(void *x) { /* the pipe, on a thread of its own */
	int fd = k_open(TOUCH, O_RDONLY | O_NONBLOCK), n, got = 0, old = 0;
	rec_ v;
	(void)x;
	if (fd >= 0) { /* (0.1.180) what came before SpringBoard was there: not for it */
		while (old < 4000 && k_read(fd, &v, sizeof v) == (int)sizeof v) old++;
		k_close(fd);
		if (old) note("touch: %d old ones left out", old);
	}
	fd = k_open(TOUCH, O_RDONLY);
	if (fd < 0) { note("touch: can't open its pipe (%d)", fd); return NULL; }
	note("touch: iOS 4's side is there");
	while ((n = k_read(fd, &v, sizeof v)) == (int)sizeof v) {
		if (v.sign != T_SIGN || v.kind < 1 || v.kind > 13) continue;
		if (!got++) note("%d s: touch: the first one came (kind %d)", (int)secs(), v.kind);
		pthread_mutex_lock(&qmx);
		if (v.kind == 2 && qn && q[qn - 1].kind == 2) q[qn - 1] = v; /* (only the newest place) */
		else if (qn < 64) q[qn++] = v;
		else if (v.kind == 3 && q[63].kind < 3) q[63] = v; /* (0.1.180: full; but a finger that goes up is never lost) */
		pthread_mutex_unlock(&qmx);
	}
	note("touch: the pipe ended (%d)", n);
	return NULL;
}

static volatile int main_drew;
static void t_timer(void *t, void *x) {
	static int once;
	static double hot_to, last;
	double n = F.now(), wait;
	static double tell_at;
	static int told;
	(void)t, (void)x;
	pthread_mutex_lock(&wmx);
	ngoing = 0; /* (no dealloc is under way here) */
	pthread_mutex_unlock(&wmx);
	last_main = secs();
	if (!once++) note("%d s: SpringBoard's main thread is in its loop", (int)secs());
	if (deliver()) hot_to = F.now() + 1.5, tell_at = under ? 0 : hot_to + .5;
	if (tell_at > 0 && n > tell_at) {
		tell_at = 0;
		if (told++ < 12) after(), clocks(1);
		if (told < 5 && usedway >= 0) small(pic[usedway]);
	}
	if (off_at > 0 && n > off_at) {
		off_at = 0;
		if (!blanks) dark = 1, note("%d s: the screen off, by the helper (SpringBoard doesn't say it)", (int)secs());
	}
	{ /* (0.1.182) */
		static double touched, look;
		static int was = 1, looks;
		if (tell_at > n || hot_to > n) touched = n;
		still_quiet();
		knob_back(touched);
		if (was && !dark) look = n + 3;
		was = dark;
		if (look > 0 && n > look && !dark) { /* what the screen shows 3 s after it came on, for the report */
			look = 0;
			if (looks++ < 3 && usedway >= 0 && pics) {
				note("%d s: the screen is on for 3 s; an event's kind was asked %d times, buttons' words %d:", (int)secs(), kind_n, acts);
				clocks(0), after(), small(pic[usedway]);
			}
		}
	}
	tell_dark();
	if (dark) { last = 0; return; } /* (nothing to draw) */
	hot = n < hot_to;
	/* (0.1.147) while a finger is there or was just now: as often as it can, but SpringBoard gets its part of the time too */
	wait = hot ? took * .3 : .5 + took;
	if (n < last + wait) return;
	round1(1);
	if (pics) main_drew = 1;
	last = F.now();
}
static void *t_thread(void *x) {
	int said = 0, stuck = 0, fd;
	(void)x;
	for (;;) {
		long t;
		nap_us(1000000);
		t = secs();
		if (main_drew && t - last_main >= 4) { /* (0.1.153; 0.1.181: 4 s, it was 8) */
			if (stuck++) continue; /* (said once each time) */
			note("%d s: SpringBoard's main thread stands still (%d s now)", (int)t, (int)(t - last_main));
			if ((fd = k_open(STUCK, O_WRONLY | O_CREAT)) >= 0) k_close(fd);
			continue;
		}
		if (stuck) note("%d s: SpringBoard's main thread goes on", (int)t), stuck = 0;
		if (main_drew || t - last_main < 20 || never('t')) continue; /* (0.1.152: once the main thread has drawn, this one never does: two at once isn't safe) */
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
	N(mkthread, "libSystem", "_pthread_create"), N(data, cf, "_CFDataCreate"), N(stamp, "GraphicsServices", "_GSCurrentEventTimestamp");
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
	{ /* (0.1.153) */
		int a = 0, b = 0, d = 0;
		io_class = find("IOKit", "_IOObjectGetClass"), real_props = find("IOKit", "_IORegistryEntrySetCFProperties"), real_prop = find("IOKit", "_IORegistryEntrySetCFProperty");
		for (i = 0; i < n; i++) {
			const char *nm = _dyld_get_image_name(i);
			if (!has(nm, "LayerKit")) a += point(i, "_LKPurpleServerSetScreenBlanked", (void *)(uintptr_t)t_blank, NULL);
			if (has(nm, "IOKit")) continue;
			if (io_class && real_props) b += point(i, "_IORegistryEntrySetCFProperties", (void *)(uintptr_t)t_props, NULL);
			if (io_class && real_prop) b += point(i, "_IORegistryEntrySetCFProperty", (void *)(uintptr_t)t_prop, NULL);
			d += point(i, "_IOPMSleepSystem", (void *)(uintptr_t)t_sleepnow, NULL);
			if (has(nm, "SpringBoard") || has(nm, "GraphicsServices")) wants(i, "_IO"), wants(i, "_GSEventSet");
		}
		note("the screen off and on: %d calls come here, its light and sleep: %d, sleep now: %d", a, b, d);
	}
	ok = load_all();
	if (F.cls && F.imeth && F.sel) no_wait(); /* (0.1.182) */
	if (ok) hook_all();
	if (F.cls && F.imeth) names_all();
	if (!ok) return;
	last_main = secs() + 25; /* (it has its own start to do first) */
	if (F.timer && F.loop && F.add && F.modes) {
		id_ t = F.timer(NULL, F.now() + 3, .025, 0, 0, t_timer, NULL);
		if (t) F.add(F.loop(), t, *F.modes);
		note("the drawing timer: %s", t ? "set" : "can't");
	} else note("the drawing timer: no way to make one");
	if (F.data && F.mkthread && !never('m')) { /* (0.1.147) */
		static const char zero[512];
		fake = F.data(NULL, zero, sizeof zero);
		hear_acts();
		gs_point();
		k = fake ? F.mkthread(&th, NULL, t_reader, NULL) : -1;
		note("touch: %s", k ? "can't" : "ready");
	}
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
