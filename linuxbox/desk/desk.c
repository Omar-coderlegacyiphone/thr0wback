/* The desktop's own programs, all in one: shell (the bar, the dock, all the programs), terminal, files, notes, paint, calc, blocks,
 * mines, system, eyes. Plain Xlib and aa.h's letters; our own code. Which one: the name it's started with. */
#include "aa.h"
#include "../glass.h"
#include "../term.h"
#include <X11/Xatom.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <pty.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/utsname.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#undef W
#undef H
enum { PAGE = 0xfafafa, SHEET = 0xffffff, INK = 0x2e2e2e, DIM = 0x77767b, LINE = 0xdcdcdc, BTN = 0xe8e8e8, DOWN = 0xcfcfcf, ORANGE = 0xe95420, WHITE = 0xffffff, NIGHT = 0x1d1d1d, NIGHT2 = 0x3a3a3a };
static Display *d; static Window w; static GC g; static Pixmap p; static int WW, HH; static Atom del; static aa_t *text, *bold, *small, *big, *mono, *icons; static int gone;
static long ms(void) { struct timeval t; gettimeofday(&t, NULL); return (long)(t.tv_sec % 1000000) * 1000 + t.tv_usec / 1000; }
static void fill(int x, int y, int ww, int h, unsigned long c) { XSetForeground(d, g, c); XFillRectangle(d, p, g, x, y, (unsigned)ww, (unsigned)h); }
static void box(int x, int y, int ww, int h, unsigned long c) { XRectangle r[5]; int i; static const int in[2] = {2, 1}; for (i = 0; i < 2; i++) r[i].x = (short)(x + in[i]), r[i].y = (short)(y + i), r[i].width = (unsigned short)(ww - 2 * in[i]), r[i].height = 1, r[i + 2] = r[i], r[i + 2].y = (short)(y + h - 1 - i); r[4].x = (short)x, r[4].y = (short)(y + 2), r[4].width = (unsigned short)ww, r[4].height = (unsigned short)(h - 4); XSetForeground(d, g, c); XFillRectangles(d, p, g, r, 5); }
static int wide(aa_t *f, const char *s) { return aa_width(f, s, (int)strlen(s)); }
static void words(aa_t *f, int x, int y, const char *s, unsigned long c) { aa_text(d, p, f, x, y + f->up, s, (int)strlen(s), c, NULL); }
static void mid(aa_t *f, int x, int y, int ww, int h, const char *s, unsigned long c) { words(f, x + (ww - wide(f, s)) / 2, y + (h - f->up - f->down) / 2, s, c); }
static void sign(int k, int x, int y, int ww, int h, unsigned long c) { char s[2] = {(char)k, 0}; mid(icons, x, y, ww, h, s, c); }
static void button(int x, int y, int ww, int h, const char *s, int on) { box(x, y, ww, h, LINE), box(x + 1, y + 1, ww - 2, h - 2, on ? DOWN : BTN); mid(text, x, y, ww, h, s, INK); }
static void flip(int x, int y, int ww, int h) { XCopyArea(d, p, w, g, x, y, (unsigned)ww, (unsigned)h, x, y); }
static void all(void) { flip(0, 0, WW, HH); }
static int bye(Display *x) { (void)x; _exit(0); }
static int never(Display *x, XErrorEvent *e) { (void)x, (void)e; return 0; } /* (a window that's gone already) */
static void start(void) {
	if (!(d = XOpenDisplay(NULL))) { fprintf(stderr, "there's no desktop here: type startx\n"); exit(1); }
	XSetIOErrorHandler(bye); XSetErrorHandler(never); del = XInternAtom(d, "WM_DELETE_WINDOW", False);
	text = aa_open(d, "text"), bold = aa_open(d, "bold"), small = aa_open(d, "small"), big = aa_open(d, "big"), icons = aa_open(d, "icons"), mono = aa_open(d, "mono");
	if (!text || !bold || !small || !big || !icons || !mono) { fprintf(stderr, "the desktop's letters aren't there\n"); exit(1); }
	g = XCreateGC(d, DefaultRootWindow(d), 0, NULL); XSetGraphicsExposures(d, g, False);
}
static Pixmap blank(int ww, int h) { return XCreatePixmap(d, DefaultRootWindow(d), (unsigned)ww, (unsigned)h, (unsigned)DefaultDepth(d, 0)); }
static void window(const char *name, const char *title, int ww, int h, int x, int y, int grows) {
	XSizeHints s; XClassHint c; XWMHints m; char n[32];
	start(); WW = ww, HH = h; w = XCreateSimpleWindow(d, DefaultRootWindow(d), x, y, (unsigned)ww, (unsigned)h, 0, 0, PAGE);
	memset(&s, 0, sizeof s); s.flags = USPosition | PMinSize | (grows ? 0 : PMaxSize), s.x = x, s.y = y, s.min_width = grows ? 160 : ww, s.min_height = grows ? 90 : h, s.max_width = ww, s.max_height = h; XSetWMNormalHints(d, w, &s);
	snprintf(n, sizeof n, "%s", name); c.res_name = c.res_class = n; XSetClassHint(d, w, &c); XStoreName(d, w, title); m.flags = InputHint, m.input = True; XSetWMHints(d, w, &m); XSetWMProtocols(d, w, &del, 1);
	XSelectInput(d, w, ExposureMask | ButtonPressMask | ButtonReleaseMask | Button1MotionMask | KeyPressMask | StructureNotifyMask); p = blank(ww, h);
}
/* the next thing that happens, or 0 after so many milliseconds (-1: it waits; fd: or till there's something to read there, that's 2). It copies the picture back by itself */
static int next2(XEvent *e, int wait, int fd) {
	long end = ms() + wait;
	for (;;) {
		if (!XPending(d)) {
			struct pollfd f[2]; int left = wait < 0 ? -1 : (int)(end - ms()), r; if (wait >= 0 && left <= 0) return 0;
			f[0].fd = ConnectionNumber(d), f[1].fd = fd, f[0].events = f[1].events = POLLIN, f[0].revents = f[1].revents = 0; r = poll(f, fd < 0 ? 1 : 2, left);
			if (r <= 0) { if (wait >= 0) return 0; continue; }
			if (fd >= 0 && f[1].revents) return 2;
			if (!XPending(d)) continue;
		}
		XNextEvent(d, e);
		if (e->type == Expose) { flip(e->xexpose.x, e->xexpose.y, e->xexpose.width, e->xexpose.height); continue; }
		if (e->type == MappingNotify) { XRefreshKeyboardMapping(&e->xmapping); continue; }
		if (e->type == ConfigureNotify) { if (e->xconfigure.width == WW && e->xconfigure.height == HH) continue; while (XCheckTypedWindowEvent(d, w, ConfigureNotify, e)) ; WW = e->xconfigure.width, HH = e->xconfigure.height; XFreePixmap(d, p); p = blank(WW, HH); return 1; }
		if (e->type == ClientMessage) { if ((Atom)e->xclient.data.l[0] == del) gone = 1; return 1; }
		if (e->type == MotionNotify) while (XCheckTypedWindowEvent(d, w, MotionNotify, e)) ; /* (only the newest) */
		if (e->type == MapNotify || e->type == UnmapNotify || e->type == ReparentNotify) continue;
		return 1;
	}
}
static int next(XEvent *e, int wait) { return next2(e, wait, -1); }
static int typed(XEvent *e, KeySym *k) { char b[8]; int n = XLookupString(&e->xkey, b, sizeof b, k, NULL); return n == 1 ? (unsigned char)b[0] : 0; }
static void run(const char *cmd) { if (!fork()) { setsid(); close(ConnectionNumber(d)); signal(SIGCHLD, SIG_DFL); execl("/bin/sh", "sh", "-c", cmd, (char *)NULL); _exit(127); } }
/* a picture that was made beforehand (pictures.py): "PIC1", width, height (2 bytes each), 4 bytes a dot */
static Pixmap picture(const char *name, int *ww, int *h) {
	char n[200]; unsigned char b[8]; FILE *f; char *m; XImage *im; Pixmap x = 0; int y;
	snprintf(n, sizeof n, "/desk/share/%s.pic", name); if (!(f = fopen(n, "rb"))) return 0;
	if (fread(b, 1, 8, f) == 8 && !memcmp(b, "PIC1", 4)) {
		*ww = b[4] | b[5] << 8, *h = b[6] | b[7] << 8; m = malloc((size_t)(*ww * 4 * 32)); x = blank(*ww, *h);
		im = XCreateImage(d, DefaultVisual(d, 0), 24, ZPixmap, 0, m, (unsigned)*ww, 32, 32, *ww * 4); im->byte_order = LSBFirst;
		for (y = 0; y < *h; y += 32) { int k = *h - y < 32 ? *h - y : 32; if (fread(m, (size_t)(*ww * 4), (size_t)k, f) != (size_t)k) break; XPutImage(d, x, g, im, 0, 0, 0, y, (unsigned)*ww, (unsigned)k); }
		XDestroyImage(im);
	}
	fclose(f); return x;
}

/* ---- shell: the bar on top, the dock on the left, and all the programs ---- */
typedef struct { const char *name, *go, *win; int types; } prog_t; /* win: its window's name; types: the keyboard comes with it */
static const prog_t P[10] = {{"Files", "files", "files", 0}, {"Terminal", "terminal", "terminal", 1}, {"Notes", "notes", "notes", 1}, {"Paint", "paint", "paint", 0}, {"Calculator", "calc", "calc", 0}, {"Blocks", "blocks", "blocks", 0}, {"System", "system", "system", 0},
	{"Mines", "mines", "mines", 0}, {"Snake", "terminal -n snake Snake snake", "snake", 1}, {"Eyes", "eyes", "eyes", 0}}; /* (the first 7 are in the dock; the same order as pictures.py's) */
enum { DOCKW = 44, STEP = 36, INDOCK = 7 };
static volatile unsigned *glass; static Atom a_list, a_active, a_state;
static unsigned long prop(Window x, Atom a, Atom type, Window *out, unsigned long max) { Atom t; int f; unsigned long n = 0, left, i; unsigned char *v = NULL; if (XGetWindowProperty(d, x, a, 0, (long)max, False, type, &t, &f, &n, &left, &v) || !v) return 0; if (f != 32) n = 0; for (i = 0; i < n && i < max; i++) out[i] = ((unsigned long *)(void *)v)[i]; XFree(v); return i; }
static int which(Window x) { XClassHint c = {NULL, NULL}; int i, r = -1; if (x && XGetClassHint(d, x, &c) && c.res_name) for (i = 0; i < 10; i++) if (!strcmp(c.res_name, P[i].win)) r = i; if (c.res_name) XFree(c.res_name); if (c.res_class) XFree(c.res_class); return r; }
static Window strip(int x, int y, int ww, int h, const char *type, int left, int top) {
	XSetWindowAttributes a; Window v; Atom t = XInternAtom(d, type, False); long s[12] = {0}; XWMHints m; XSizeHints z; XClassHint c = {(char *)"shell", (char *)"shell"};
	a.event_mask = ExposureMask | ButtonPressMask | ButtonReleaseMask, a.background_pixmap = None, a.override_redirect = !type[0];
	v = XCreateWindow(d, DefaultRootWindow(d), x, y, (unsigned)ww, (unsigned)h, 0, CopyFromParent, InputOutput, CopyFromParent, CWEventMask | CWBackPixmap | CWOverrideRedirect, &a); if (!type[0]) return v;
	XChangeProperty(d, v, XInternAtom(d, "_NET_WM_WINDOW_TYPE", False), XA_ATOM, 32, PropModeReplace, (unsigned char *)&t, 1);
	s[0] = left, s[2] = top, s[5] = left ? 319 : 0, s[9] = top ? 479 : 0; if (left || top) XChangeProperty(d, v, XInternAtom(d, "_NET_WM_STRUT_PARTIAL", False), XA_CARDINAL, 32, PropModeReplace, (unsigned char *)s, 12), XChangeProperty(d, v, XInternAtom(d, "_NET_WM_STRUT", False), XA_CARDINAL, 32, PropModeReplace, (unsigned char *)s, 4);
	m.flags = InputHint, m.input = False; XSetWMHints(d, v, &m); z.flags = USPosition | USSize, z.x = x, z.y = y, z.width = ww, z.height = h; XSetWMNormalHints(d, v, &z); XSetClassHint(d, v, &c); XStoreName(d, v, "shell");
	XMapWindow(d, v); return v;
}
static void put(Window to, Pixmap from, int sx, int sy, int ww, int h, int x, int y) { XCopyArea(d, from, to, g, sx, sy, (unsigned)ww, (unsigned)h, x, y); }
static int shell(void) {
	static const char *const what[3] = {"Text screen", "Restart", "Turn off"}, *const act[3] = {"jwm -exit", "reboot", "poweroff"};
	Window root, desk, bar, dock, grid, menu, wins[64], act_ = 0; Pixmap pd, pk, pg, pb, pm; XEvent e; int i, k, ww, h, grid_on = 0, menued = 0, shown[10] = {0}, live = -1, last = -1, keys = 0, kept = 0, up = 0, mouse = 1, minute = -1, dirty = 3, fd; long until[10] = {0};
	start(); root = DefaultRootWindow(d); signal(SIGCHLD, SIG_IGN);
	if ((fd = open("/dev/mem", O_RDWR | O_SYNC)) >= 0) { void *v = mmap(NULL, 4096, PROT_READ | PROT_WRITE, MAP_SHARED, fd, GLASS_AT); if (v != MAP_FAILED) glass = v; close(fd); }
	pd = picture("desk", &ww, &h), pk = picture("dock", &ww, &h), pg = picture("grid", &ww, &h); if (!pd || !pk || !pg) { fprintf(stderr, "the desktop's pictures aren't there\n"); return 1; }
	desk = strip(0, 0, GW, GH, "_NET_WM_WINDOW_TYPE_DESKTOP", 0, 0), bar = strip(0, 0, GW, GBAR, "_NET_WM_WINDOW_TYPE_DOCK", 0, GBAR), dock = strip(0, GBAR, DOCKW, GH - GBAR, "_NET_WM_WINDOW_TYPE_DOCK", DOCKW, 0);
	grid = strip(DOCKW, GBAR, GW - DOCKW, GH - GBAR, "", 0, 0), menu = strip(GW - 134, GBAR + 2, 130, 100, "", 0, 0); pb = blank(GW, GBAR), pm = blank(130, 100);
	a_list = XInternAtom(d, "_NET_CLIENT_LIST", False), a_active = XInternAtom(d, "_NET_ACTIVE_WINDOW", False), a_state = XInternAtom(d, "WM_STATE", False); XSelectInput(d, root, PropertyChangeMask);
	if (!access("/tmp/.welcome", F_OK)) unlink("/tmp/.welcome"), run("notes /home/welcome.txt");
	for (;;) {
		time_t t = time(NULL); struct tm *m = localtime(&t); long wait, now = ms();
		if (glass && (keys != (int)glass[G_KEYS / 4] || mouse != (int)glass[G_MOUSE / 4])) keys = (int)glass[G_KEYS / 4], mouse = (int)glass[G_MOUSE / 4], dirty |= 1;
		if (grid_on != up && glass) { if (grid_on) { if ((kept = keys)) glass[G_KEYS / 4] = 0; } else if (kept) glass[G_KEYS / 4] = 1; up = grid_on; continue; } /* (the keyboard isn't over the programs) */
		if (m->tm_min != minute) minute = m->tm_min, dirty |= 1;
		for (i = 0; i < 10; i++) if (until[i] && (until[i] < now || shown[i])) until[i] = 0, dirty |= 2;
		if (dirty & 1) {
			char s[40]; strftime(s, sizeof s, "%a %d %b  %H:%M", m); p = pb; fill(0, 0, GW, GBAR, NIGHT);
			if (grid_on) box(3, 2, 62, 20, NIGHT2);
			mid(bold, 3, 0, 62, GBAR, "Programs", WHITE); mid(bold, 60, 0, 360, GBAR, s, WHITE);
			sign(mouse ? 'm' : 'h', 372, 0, 34, GBAR, WHITE); if (keys) box(407, 2, 34, 20, NIGHT2); sign('k', 407, 0, 34, GBAR, WHITE); if (menued) box(443, 2, 34, 20, NIGHT2); sign('p', 443, 0, 34, GBAR, WHITE);
			put(bar, pb, 0, 0, GW, GBAR, 0, 0);
		}
		if (dirty & 2) {
			for (i = 0; i <= INDOCK; i++) { int on = i < INDOCK ? (i == live || until[i]) : grid_on; put(dock, pk, on ? DOCKW : 0, 2 + i * STEP, DOCKW, STEP, 0, 2 + i * STEP); if (i < INDOCK && shown[i]) { XSetForeground(d, g, ORANGE); XFillRectangle(d, dock, g, 1, 2 + i * STEP + 15, 3, 6); } }
		}
		dirty = 0; wait = (60 - m->tm_sec) * 1000l + 20; for (i = 0; i < 10; i++) if (until[i] && until[i] - now + 5 < wait) wait = until[i] - now + 5;
		if (!XPending(d)) { struct pollfd f; f.fd = ConnectionNumber(d), f.events = POLLIN; if (poll(&f, 1, (int)wait) <= 0) continue; if (!XPending(d)) continue; }
		XNextEvent(d, &e);
		if (e.type == Expose) {
			XExposeEvent *x = &e.xexpose;
			if (x->window == desk) put(desk, pd, x->x, x->y, x->width, x->height, x->x, x->y); else if (x->window == grid) put(grid, pg, x->x, x->y, x->width, x->height, x->x, x->y);
			else if (x->window == menu) put(menu, pm, x->x, x->y, x->width, x->height, x->x, x->y); else if (!x->count) { if (x->window == bar) dirty |= 1; else { put(dock, pk, 0, 0, DOCKW, GH - GBAR, 0, 0); dirty |= 2; } }
		} else if (e.type == PropertyNotify && (e.xproperty.atom == a_list || e.xproperty.atom == a_active)) {
			unsigned long n = prop(root, a_list, XA_WINDOW, wins, 64); Window x = 0; memset(shown, 0, sizeof shown); for (k = 0; k < (int)n; k++) if ((i = which(wins[k])) >= 0) shown[i] = 1;
			if (prop(root, a_active, XA_WINDOW, &x, 1) != 1) x = 0;
			act_ = x, live = which(x), dirty |= 2;
			if (live >= 0 && live != last && glass) glass[G_KEYS / 4] = (unsigned)P[live].types; /* (the keyboard comes with a window to type in) */
			if (x) last = live;
			if (!n && glass && last >= 0) glass[G_KEYS / 4] = 0, last = -1;
		} else if (e.type == ButtonPress) {
			int x = e.xbutton.x, y = e.xbutton.y, go = -1, had = menued; Window v = e.xbutton.window;
			if (menued) { XUngrabPointer(d, CurrentTime); XUnmapWindow(d, menu); menued = 0, dirty |= 1; if (v == menu && x >= 0 && x < 130 && y >= 5 && y < 95) { run(act[(y - 5) / 30]); continue; } if (v == menu) continue; }
			if (v == bar) {
				if (x < 70) grid_on = !grid_on; else if (x >= 442) { if (!had) { p = pm; fill(0, 0, 130, 100, 0xbdbdbd), fill(1, 1, 128, 98, SHEET); for (i = 0; i < 3; i++) { words(text, 14, 12 + i * 30, what[i], INK); if (i) fill(8, 5 + i * 30, 114, 1, LINE); } XMapRaised(d, menu); put(menu, pm, 0, 0, 130, 100, 0, 0); XGrabPointer(d, menu, False, ButtonPressMask, GrabModeAsync, GrabModeAsync, None, None, CurrentTime); menued = 1; dirty |= 1; } continue; }
				else if (x >= 406 && glass) { glass[G_KEYS / 4] = 2; continue; } else if (x >= 370 && glass) { glass[G_MOUSE / 4] = 2; continue; } else continue;
				dirty |= 3; if (grid_on) XMapRaised(d, grid); else XUnmapWindow(d, grid);
			} else if (v == dock) { i = (y - 2) / STEP; if (i < 0 || i > INDOCK) continue; if (i == INDOCK) { grid_on = !grid_on, dirty |= 3; if (grid_on) XMapRaised(d, grid); else XUnmapWindow(d, grid); continue; } go = i; }
			else if (v == grid) { int c = (x - 18) / 80, r = (y - 40) / 110; if (x >= 18 && c < 5 && y >= 40 && r < 2) go = r * 5 + c; else { grid_on = 0, dirty |= 3; XUnmapWindow(d, grid); } }
			else if (v == desk) { if (x >= 404 && y >= 236) go = 0; }
			if (go >= 0) { /* it's there already: that window (or away with it); else start it */
				unsigned long n = prop(root, a_list, XA_WINDOW, wins, 64); Window it = 0; for (k = 0; k < (int)n; k++) if (which(wins[k]) == go) { it = wins[k]; if (it == act_) break; }
				if (grid_on) grid_on = 0, dirty |= 3, XUnmapWindow(d, grid);
				if (it != act_ || !it) kept = 0;
				if (!it || e.xbutton.button == 3) { run(P[go].go), until[go] = ms() + 4000, shown[go] = 0, dirty |= 2; }
				else if (it == act_ && v == dock) XIconifyWindow(d, it, 0);
				else { XClientMessageEvent c; memset(&c, 0, sizeof c); c.type = ClientMessage, c.window = it, c.message_type = a_active, c.format = 32, c.data.l[0] = 2; XSendEvent(d, root, False, SubstructureRedirectMask | SubstructureNotifyMask, (XEvent *)&c); }
			}
		}
	}
}

/* ---- terminal: term.c's screen, with smooth letters ---- */
static int pty_ = -1; static void answer(int c) { char b = (char)c; if (write(pty_, &b, 1) < 0) return; }
static unsigned long shade(int c, int back) { static const unsigned long t[16] = {0x300a24, 0xef4040, 0x6cc644, 0xd9b010, 0x729fcf, 0xb58fd0, 0x34c2c2, 0xeeeeec, 0x8a7f88, 0xff6b6b, 0x8ae234, 0xfce94f, 0x8fb8ff, 0xd7a8e0, 0x5ff0f0, 0xffffff}; return c < 16 ? (c == 0 && !back ? 0x1c1c1c : t[c]) : term_color(c) & 0xffffff; }
static int terminal(int argc, char **argv) {
	enum { CW = 6, CH = 13, EDGE = 2 }; const char *name = "terminal", *title = "Terminal"; int i = 1, pid, y, over = 0, from = -1, was = 0, cy = -1, back = 0; struct winsize z; XEvent e; KeySym k; char b[4096]; long drawn = 0; static char *const sh[] = {(char *)"-sh", NULL};
	if (argc > 3 && !strcmp(argv[1], "-n")) name = argv[2], title = argv[3], i = 4;
	window(name, title, 70 * CW + 2 * EDGE, 10 * CH + 2 * EDGE, DOCKW + 2, GBAR, 1); XSetWindowBackground(d, w, 0x300a24); term_new(answer); term_size((HH - 2 * EDGE) / CH, (WW - 2 * EDGE) / CW);
	memset(&z, 0, sizeof z); z.ws_row = (unsigned short)term_rows, z.ws_col = (unsigned short)term_cols;
	if ((pid = forkpty(&pty_, NULL, NULL, &z)) < 0) return 1;
	if (!pid) { char r[12]; setenv("TERM", "linux", 1), setenv("HOME", "/home", 1); snprintf(r, sizeof r, "%d", z.ws_row), setenv("ROWS", r, 1); snprintf(r, sizeof r, "%d", z.ws_col), setenv("COLS", r, 1); if (chdir("/home")) i += 0; if (i < argc) execvp(argv[i], argv + i); else execv("/bin/sh", sh); _exit(127); }
	fcntl(pty_, F_SETFL, O_NONBLOCK); XMapWindow(d, w); fill(0, 0, WW, HH, 0x300a24);
	for (;;) {
		int r, x, cx, full = 0;
		if ((!back && ms() - drawn >= 30) || !XPending(d)) { /* what changed */
			uint16_t gl[COLSMAX]; uint8_t fg[COLSMAX], bg[COLSMAX]; int y0 = 999, y1 = 0, on = term_cursor(&cx, &x), ny = on ? x : -1; (void)full;
			for (y = 0; y < term_rows; y++) {
				if (!term_row(y, gl, fg, bg) && y != ny && y != cy) continue;
				if (y < y0) y0 = y;
				y1 = y + 1;
				for (x = 0; x < term_cols;) { int s = x; while (x < term_cols && bg[x] == bg[s]) x++; fill(EDGE + s * CW, EDGE + y * CH, (x - s) * CW, CH, shade(bg[s], 1)); }
				if (y == ny) { fill(EDGE + cx * CW, EDGE + y * CH, CW, CH, over ? 0x8a7f88 : 0xffffff); fg[cx] = 0; }
				for (x = 0; x < term_cols;) { int s = x, n; unsigned short o[COLSMAX]; if (!gl[x]) { x++; continue; } while (x < term_cols && fg[x] == fg[s]) x++; for (n = s; n < x; n++) o[n - s] = (unsigned short)(gl[n] + 32); while (n > s && !gl[n - 1]) n--; aa_text16(d, p, mono, EDGE + s * CW, EDGE + y * CH + mono->up, o, n - s, y == ny && s == cx ? 0x300a24 : shade(fg[s], 0)); }
			}
			cy = ny; if (y1) flip(0, EDGE + y0 * CH, WW, (y1 - y0) * CH); drawn = ms(); if (!back) all();
			back = 1;
		}
		r = next2(&e, back ? -1 : 30, over ? -1 : pty_); if (gone) { kill(pid, SIGHUP); return 0; }
		if (r == 2) { ssize_t n = read(pty_, b, sizeof b); if (n > 0) { for (i = 0; i < n; i++) term_out((uint8_t)b[i]); if (back) back = ms() - drawn < 30 ? 0 : -1; if (back < 0) back = 0; } else if (n < 0 && (errno == EAGAIN || errno == EINTR)) continue; else { waitpid(pid, NULL, 0); if (!strcmp(name, "terminal") && argc < 2) return 0; term_text("\r\n(the end: press a key)"); over = 1, back = 0; } continue; }
		if (!r) { back = 0; drawn = 0; continue; }
		if (e.type == ConfigureNotify) { term_size((HH - 2 * EDGE) / CH, (WW - 2 * EDGE) / CW); fill(0, 0, WW, HH, 0x300a24); z.ws_row = (unsigned short)term_rows, z.ws_col = (unsigned short)term_cols; ioctl(pty_, TIOCSWINSZ, &z); term_all(); back = 0, drawn = 0; }
		else if (e.type == KeyPress) {
			int c = typed(&e, &k); static const char ar[4] = {'D', 'A', 'C', 'B'}; char s[4] = {27, 0, 0, 0}; if (over) return 0;
			if (term_look(-9999) > 0) back = 0;
			if (k >= XK_Left && k <= XK_Down) s[1] = term_apps() ? 'O' : '[', s[2] = ar[k - XK_Left]; else if (k == XK_BackSpace) s[0] = 127; else if (c || k == XK_space) s[0] = (char)c; else continue;
			if (write(pty_, s, strlen(s)) < 0) continue;
		} else if (e.type == ButtonPress && e.xbutton.button == 1) from = e.xbutton.y, was = 0;
		else if (e.type == MotionNotify && from >= 0) { int n = (e.xmotion.y - from) / CH; if (n != was) term_look(n - was), was = n, back = 0, drawn = 0; }
		else if (e.type == ButtonRelease) from = -1;
	}
}

/* ---- files ---- */
typedef struct { char name[60]; int dir; long size; } file_t;
static int by_name(const void *a, const void *b) { const file_t *x = a, *y = b; return x->dir != y->dir ? y->dir - x->dir : strcasecmp(x->name, y->name); }
static int ends(const char *s, const char *e) { size_t a = strlen(s), b = strlen(e); return a >= b && !strcmp(s + a - b, e); }
static int files(const char *at0) {
	enum { ROW = 26, TOP = 30 }; static file_t l[600]; char at[400], q[1000]; int n = 0, top = 0, i, again = 1, from = -1, moved = 0, was = 0, ask = -1, rows, iw, ih; XEvent e; Pixmap ic[4];
	snprintf(at, sizeof at, "%s", at0 ? at0 : "/home"); window("files", "Files", 340, 220, 90, 40, 1); signal(SIGCHLD, SIG_IGN);
	ic[0] = picture("f-folder", &iw, &ih), ic[1] = picture("f-text", &iw, &ih), ic[2] = picture("f-picture", &iw, &ih), ic[3] = picture("f-program", &iw, &ih);
	for (;;) {
		rows = HH - TOP;
		if (again) {
			DIR *r = opendir(at); struct dirent *k; struct stat st; n = 0, top = 0, ask = -1, again = 0;
			while (r && (k = readdir(r)) && n < 600) { if (k->d_name[0] == '.' || !strcmp(k->d_name, "lost+found") || strlen(k->d_name) > 59) continue; snprintf(q, sizeof q, "%s/%s", at, k->d_name); strcpy(l[n].name, k->d_name); if (stat(q, &st)) st.st_mode = 0, st.st_size = 0; l[n].dir = S_ISDIR(st.st_mode) ? 1 : 0, l[n++].size = (long)st.st_size; }
			if (r) closedir(r);
			qsort(l, (size_t)n, sizeof *l, by_name);
		}
		if (top > n * ROW - rows) top = n * ROW - rows;
		if (top < 0) top = 0;
		fill(0, TOP, WW, rows, SHEET);
		for (i = top / ROW; i < n && i * ROW - top < rows; i++) {
			int y = TOP + i * ROW - top, k = l[i].dir ? 0 : ends(l[i].name, ".ppm") ? 2 : ends(l[i].name, ".lua") || !strncmp(at, "/bin", 4) || !strncmp(at, "/sbin", 5) ? 3 : 1; char s[40];
			if (i == ask) { fill(0, y, WW, ROW, 0xc7162b); mid(bold, 0, y, WW, ROW, "Click here to delete it", WHITE); continue; }
			if (ic[k]) XCopyArea(d, ic[k], p, g, 0, 0, (unsigned)iw, (unsigned)ih, 9, y + (ROW - ih) / 2);
			words(text, 40, y + 5, l[i].name, INK); if (!l[i].dir) { if (l[i].size < 10000) snprintf(s, sizeof s, "%ld bytes", l[i].size); else snprintf(s, sizeof s, "%ld KB", l[i].size / 1024); words(small, WW - 10 - wide(small, s), y + 6, s, DIM); }
			fill(40, y + ROW - 1, WW - 40, 1, 0xf0f0f0);
		}
		if (!n) mid(text, 0, TOP, WW, rows, "This folder is empty", DIM);
		fill(0, 0, WW, TOP, PAGE), fill(0, TOP - 1, WW, 1, LINE); button(6, 4, 30, 22, "", 0), sign('<', 6, 4, 30, 22, strcmp(at, "/") ? INK : 0xb0b0b0); button(40, 4, 30, 22, "", 0), sign('~', 40, 4, 30, 22, INK); words(bold, 80, 7, at, INK); words(small, WW - 8 - wide(small, "right click: delete"), 8, "right click: delete", DIM);
		XMapWindow(d, w); all();
		next(&e, -1); if (gone) return 0;
		if (e.type == ButtonPress) {
			i = e.xbutton.y < TOP ? -1 : (e.xbutton.y - TOP + top) / ROW; moved = 0, from = e.xbutton.y, was = top; if (i >= n) i = -1;
			if (e.xbutton.y < TOP) { from = -1; if (e.xbutton.x < 38) { char *z = strrchr(at, '/'); if (z == at) at[1] = 0; else if (z) *z = 0; again = 1; } else if (e.xbutton.x < 72) strcpy(at, "/home"), again = 1; }
			else if (e.xbutton.button == 3) { ask = i >= 0 && !l[i].dir && access(at, W_OK) == 0 ? i : -1; from = -1; }
			else if (e.xbutton.button == 1 && ask >= 0) { if (i == ask) { snprintf(q, sizeof q, "%s/%s", at, l[i].name); unlink(q), sync(); again = 1; } ask = -1, from = -1; }
			else if (e.xbutton.button == 4 || e.xbutton.button == 5) top += e.xbutton.button == 4 ? -ROW : ROW, from = -1;
		} else if (e.type == MotionNotify && from >= 0) { if (abs(e.xmotion.y - from) > 5) moved = 1; if (moved) top = was + from - e.xmotion.y; }
		else if (e.type == ButtonRelease && e.xbutton.button == 1 && from >= 0) {
			from = -1; i = (e.xbutton.y - TOP + top) / ROW; if (moved || e.xbutton.y < TOP || i >= n || i < 0) continue;
			if (l[i].dir) { if (strlen(at) + strlen(l[i].name) + 2 < sizeof at) { if (strcmp(at, "/")) strcat(at, "/"); strcat(at, l[i].name); again = 1; } continue; }
			snprintf(q, sizeof q, "%s/%s", strcmp(at, "/") ? at : "", l[i].name); if (strchr(q, '\'')) continue;
			{ char c[1200]; if (ends(q, ".lua")) snprintf(c, sizeof c, "terminal -n terminal '%.40s' lua '%s'", l[i].name, q); else if (ends(q, ".ppm")) snprintf(c, sizeof c, "paint '%s'", q); else snprintf(c, sizeof c, "notes '%s'", q); run(c); }
		}
	}
}

/* ---- notes: a page to write on; it saves by itself ---- */
#define NMAX 60000
static int notes(const char *name) {
	enum { TOP = 24, LH = 14, CW = 6 }; static char t[NMAX + 1], q[300]; static int at[NMAX + 2]; int n = 0, cur = 0, top = 0, dirty = 0, i, y, hi, rows, cols, lines, cl, from = -1, was = 0, moved = 0, ro, follow = 1; FILE *f; XEvent e; KeySym k;
	if (!name) name = "/home/notes.txt";
	snprintf(q, sizeof q, "%s - Notes", strrchr(name, '/') ? strrchr(name, '/') + 1 : name); hi = !strncmp(q, "welcome.txt", 11); window(hi ? "welcome" : "notes", q, 370, hi ? 240 : 130, 70, GBAR, 1); /* (the first page: without the keyboard) */
	if ((f = fopen(name, "rb"))) { n = (int)fread(t, 1, NMAX, f); if (fgetc(f) != EOF) n = -1; fclose(f); }
	for (i = 0; i < n; i++) if (!t[i]) { n = -1; break; }
	ro = n < 0 || (access(name, F_OK) == 0 && access(name, W_OK)); if (n < 0) n = sprintf(t, "This isn't text, or it's too long.");
	for (;;) {
		rows = (HH - TOP - 4) / LH, cols = (WW - 12) / CW; if (rows < 1) rows = 1;
		/* where each line starts (a long one goes on below, at a space if there's one) */
		for (lines = 0, i = 0;;) { int s = i, sp = -1; at[lines++] = i; while (i < n && t[i] != '\n' && i - s < cols) { if (t[i] == ' ') sp = i; i++; } if (i >= n) break; if (t[i] == '\n') i++; else if (sp > s && t[i] != ' ') i = sp + 1; }
		at[lines] = n + 1;
		for (cl = 0; cl + 1 < lines && at[cl + 1] <= cur; cl++) ;
		if (follow) { if (cl < top) top = cl; if (cl >= top + rows) top = cl - rows + 1; }
		if (top > lines - 1) top = lines - 1;
		if (top < 0) top = 0;
		fill(0, TOP, WW, HH - TOP, SHEET);
		for (y = 0; y < rows && top + y < lines; y++) { int a = at[top + y], b = at[top + y + 1] - 1, j; char s[100]; if (b > n) b = n; if (top + y + 1 < lines && t[b] != '\n') b++; for (j = 0; a < b && j < 99; a++) if (t[a] != '\n') s[j++] = t[a] == '\t' || (unsigned char)t[a] > 126 ? ' ' : t[a]; aa_text(d, p, mono, 6, TOP + 3 + y * LH + mono->up, s, j, INK, NULL); }
		if (cl >= top && cl < top + rows && !ro) fill(6 + (cur - at[cl]) * CW, TOP + 2 + (cl - top) * LH, 2, LH, ORANGE);
		fill(0, 0, WW, TOP, PAGE), fill(0, TOP - 1, WW, 1, LINE); words(small, 8, 5, ro ? "only to read" : dirty ? "..." : "saved", dirty ? ORANGE : DIM); { char s[60]; snprintf(s, sizeof s, "line %d, %d letters", cl + 1, n); words(small, WW - 8 - wide(small, s), 5, s, DIM); }
		XMapWindow(d, w); all(); follow = 0;
		if (!next(&e, dirty ? 1200 : -1) || gone) {
			if (dirty) { if ((f = fopen(name, "wb"))) fwrite(t, 1, (size_t)n, f), fclose(f), sync(); dirty = 0; }
			if (gone) return 0;
			continue;
		}
		if (e.type == ButtonPress && e.xbutton.button == 1) from = e.xbutton.y, was = top, moved = 0;
		else if (e.type == MotionNotify && from >= 0) { if (abs(e.xmotion.y - from) > 7) moved = 1; if (moved) top = was + (from - e.xmotion.y) / LH; }
		else if (e.type == ButtonRelease && from >= 0) { from = -1; if (!moved && e.xbutton.y > TOP) { int l = top + (e.xbutton.y - TOP - 2) / LH, x = (e.xbutton.x - 6 + CW / 2) / CW, m; if (l >= lines) cur = n; else { m = at[l + 1] - 1 - at[l]; cur = at[l] + (x < 0 ? 0 : x > m ? m : x); if (cur > n) cur = n; } follow = 1; } }
		else if (e.type == KeyPress) {
			int c = typed(&e, &k); follow = 1;
			if (k == XK_Left) { if (cur) cur--; } else if (k == XK_Right) { if (cur < n) cur++; }
			else if (k == XK_Up || k == XK_Down) { int x = cur - at[cl], l = cl + (k == XK_Up ? -1 : 1), m; if (l < 0) cur = 0; else if (l >= lines) cur = n; else { m = at[l + 1] - 1 - at[l]; cur = at[l] + (x > m ? m : x); if (cur > n) cur = n; } }
			else if (ro) ;
			else if (k == XK_BackSpace) { if (cur) memmove(t + cur - 1, t + cur, (size_t)(n - cur)), cur--, n--, dirty = 1; }
			else if (k == XK_Return || k == XK_Tab || (c >= 32 && c < 127)) { if (n < NMAX) memmove(t + cur + 1, t + cur, (size_t)(n - cur)), t[cur++] = k == XK_Return ? '\n' : k == XK_Tab ? '\t' : (char)c, n++, dirty = 1; }
		}
	}
}

/* ---- paint ---- */
static void ppm_out(const char *name, int ww, int h) {
	XImage *im = XGetImage(d, p, 0, 0, (unsigned)ww, (unsigned)h, AllPlanes, ZPixmap); FILE *f = im ? fopen(name, "wb") : NULL; int x, y; unsigned char l[1024 * 3];
	if (f) { fprintf(f, "P6\n%d %d\n255\n", ww, h); for (y = 0; y < h; y++) { const unsigned char *s = (unsigned char *)im->data + y * im->bytes_per_line; for (x = 0; x < ww; x++) l[x * 3] = s[x * 4 + 2], l[x * 3 + 1] = s[x * 4 + 1], l[x * 3 + 2] = s[x * 4]; fwrite(l, 3, (size_t)ww, f); } fclose(f); sync(); }
	if (im) XDestroyImage(im);
}
static void ppm_in(const char *name, int ww, int h) {
	FILE *f = fopen(name, "rb"); int a, b, m, x, y; unsigned char l[2048 * 3]; char *t; XImage *im;
	if (!f) return;
	if (fscanf(f, "P6 %d %d %d", &a, &b, &m) == 3 && fgetc(f) != EOF && a > 0 && a <= 2048 && b > 0 && (t = calloc((size_t)(ww * h), 4))) {
		for (y = 0; y < h; y++) { unsigned char *o = (unsigned char *)t + y * ww * 4; int in = y < b && fread(l, 3, (size_t)a, f) == (size_t)a; for (x = 0; x < ww; x++) if (in && x < a) o[x * 4] = l[x * 3 + 2], o[x * 4 + 1] = l[x * 3 + 1], o[x * 4 + 2] = l[x * 3]; else o[x * 4] = o[x * 4 + 1] = o[x * 4 + 2] = 255; }
		im = XCreateImage(d, DefaultVisual(d, 0), 24, ZPixmap, 0, t, (unsigned)ww, (unsigned)h, 32, ww * 4); im->byte_order = LSBFirst; XPutImage(d, p, g, im, 0, 0, 0, 0, (unsigned)ww, (unsigned)h); XDestroyImage(im);
	}
	fclose(f);
}
static int paint(const char *name) {
	enum { CWD = 330 }; static const unsigned long c[18] = {0x000000, 0x5e5c64, 0xffffff, 0xc01c28, 0xe95420, 0xf6d32d, 0x26a269, 0x8ae234, 0x2ec4b6, 0x1a5fb4, 0x62a0ea, 0x77216f, 0xc061cb, 0xff7bc0, 0x865e3c, 0xcdab8f, 0xffd8b0, 0xdeddda};
	static const int thick[3] = {2, 6, 16}; XEvent e; int i, now = 0, size = 1, x0 = 0, y0 = 0, on = 0, dirty = 0, bar;
	if (!name) name = "/home/paint.ppm";
	window("paint", "Paint", CWD + 90, 262, 48, GBAR, 0); fill(0, 0, CWD, HH, WHITE); ppm_in(name, CWD, HH);
	for (bar = 1;;) {
		if (bar) {
			fill(CWD, 0, WW - CWD, HH, PAGE), fill(CWD, 0, 1, HH, LINE);
			for (i = 0; i < 18; i++) { int x = CWD + 7 + i % 3 * 26, y = 6 + i / 3 * 26; if (i == now) box(x - 1, y - 1, 26, 26, ORANGE); box(x + 1, y + 1, 22, 22, 0xb0b0b0), box(x + 2, y + 2, 20, 20, c[i]); }
			for (i = 0; i < 3; i++) { int t = thick[i]; box(CWD + 7 + i * 26, 168, 24, 26, i == size ? DOWN : BTN); XSetForeground(d, g, INK); XFillArc(d, p, g, CWD + 19 + i * 26 - t / 2, 181 - t / 2, (unsigned)t, (unsigned)t, 0, 360 * 64); }
			button(CWD + 7, 200, 76, 26, "Clear", 0); mid(small, CWD, 232, 90, 24, "saves by itself", DIM); if (bar == 1) XMapWindow(d, w); flip(CWD, 0, WW - CWD, HH); bar = 0;
		}
		if (!next(&e, dirty && !on ? 1500 : -1)) { ppm_out(name, CWD, HH), dirty = 0; continue; }
		if (gone) { if (dirty) ppm_out(name, CWD, HH); return 0; }
		if (e.type == ButtonPress && e.xbutton.x >= CWD) {
			int x = e.xbutton.x - CWD - 7, y = e.xbutton.y; if (x < 0 || x >= 78) continue;
			if (y >= 6 && y < 162) now = (y - 6) / 26 * 3 + x / 26, bar = 2; else if (y >= 166 && y < 196) size = x / 26, bar = 2; else if (y >= 200 && y < 228) fill(0, 0, CWD, HH, WHITE), flip(0, 0, CWD, HH), dirty = 1;
		} else if ((e.type == ButtonPress && e.xbutton.button == 1) || (e.type == MotionNotify && on)) {
			int x = e.type == ButtonPress ? e.xbutton.x : e.xmotion.x, y = e.type == ButtonPress ? e.xbutton.y : e.xmotion.y, t = thick[size], a, b; XRectangle r = {0, 0, CWD, 262};
			if (e.type == ButtonPress) x0 = x, y0 = y, on = 1;
			XSetClipRectangles(d, g, 0, 0, &r, 1, Unsorted); XSetForeground(d, g, c[now]); XSetLineAttributes(d, g, (unsigned)t, LineSolid, CapRound, JoinRound);
			if (x == x0 && y == y0) XFillArc(d, p, g, x - t / 2, y - t / 2, (unsigned)t, (unsigned)t, 0, 360 * 64); else XDrawLine(d, p, g, x0, y0, x, y);
			a = (x < x0 ? x : x0) - t, b = (y < y0 ? y : y0) - t; flip(a, b, abs(x - x0) + 2 * t, abs(y - y0) + 2 * t); XSetClipMask(d, g, None); x0 = x, y0 = y, dirty = 1;
		} else if (e.type == ButtonRelease) on = 0;
	}
}

/* ---- calc ---- */
static int calc(void) {
	static const char *const k[20] = {"C", "<", "%", "/", "7", "8", "9", "*", "4", "5", "6", "-", "1", "2", "3", "+", "+-", "0", ".", "="}; char s[40] = "0", l[60] = ""; double a = 0; int op = 0, fresh = 1, i, press = -1, wait = -1; XEvent e; KeySym q;
	window("calc", "Calculator", 200, 246, 160, 34, 0);
	for (;;) {
		int c = 0, up = 0;
		fill(0, 0, WW, HH, PAGE), fill(0, 0, WW, 52, SHEET), fill(0, 52, WW, 1, LINE); words(small, WW - 8 - wide(small, l), 5, l, DIM); words(big, WW - 8 - wide(big, s), 22, s, INK);
		for (i = 0; i < 20; i++) { int x = 6 + i % 4 * 48, y = 58 + i / 4 * 37; box(x, y, 44, 33, i == press ? DOWN : i == 19 ? ORANGE : i % 4 == 3 || i < 3 ? 0xdcdcdc : BTN); if (k[i][0] == '<') sign('<', x, y, 44, 33, INK); else mid(bold, x, y, 44, 33, k[i], i == 19 ? WHITE : INK); }
		XMapWindow(d, w); all();
		if (!next(&e, wait)) { press = wait = -1; continue; }
		if (gone) return 0;
		if (e.type == ButtonPress && e.xbutton.y >= 58 && e.xbutton.x >= 6) { i = (e.xbutton.y - 58) / 37 * 4 + (e.xbutton.x - 6) / 48; if (i >= 0 && i < 20 && e.xbutton.x < 198) press = i, wait = 120, c = k[i][1] ? 'n' : k[i][0]; }
		else if (e.type == KeyPress) { c = typed(&e, &q); if (q == XK_Return) c = '='; if (q == XK_BackSpace) c = '<'; if (q == XK_Escape) c = 'C'; }
		if (!c) continue;
		if (isdigit(c) || c == '.') { if (fresh) strcpy(s, c == '.' ? "0" : ""), fresh = 0; if (c == '.' && strchr(s, '.')) continue; if (strlen(s) < 12) { if (!strcmp(s, "0") && c != '.') s[0] = 0; s[strlen(s) + 1] = 0, s[strlen(s)] = (char)c; } continue; }
		if (c == 'C' || c == 'c') { strcpy(s, "0"), l[0] = 0, a = 0, op = 0, fresh = 1; continue; }
		if (c == '<') { if (!fresh && strlen(s) > 1) s[strlen(s) - 1] = 0; else strcpy(s, "0"), fresh = 1; continue; }
		if (c == 'n') { if (s[0] == '-') memmove(s, s + 1, strlen(s)); else if (strcmp(s, "0") && strlen(s) < 38) memmove(s + 1, s, strlen(s) + 1), s[0] = '-'; continue; }
		if (c == '%') { snprintf(s, sizeof s, "%.10g", atof(s) / 100); fresh = 1; continue; }
		if (!strchr("+-*/=", c)) continue;
		{ double b = atof(s); char was[40]; strcpy(was, s); if (op && !fresh) { if (op == '/' && b == 0) { strcpy(s, "not by zero"), l[0] = 0, op = 0, a = 0, fresh = 1; continue; } a = op == '+' ? a + b : op == '-' ? a - b : op == '*' ? a * b : a / b; up = 1; } else if (!op || c == '=') a = b; snprintf(s, sizeof s, "%.10g", a);
		if (c == '=') { if (up) { char m[60]; snprintf(m, sizeof m, "%.20s %.30s =", l, was); strcpy(l, m); } op = 0; } else op = c, snprintf(l, sizeof l, "%s %c", s, c); fresh = 1; }
	}
}

/* ---- blocks: falling blocks; the arrows or the buttons ---- */
static int blocks(void) {
	enum { C = 14, BW = 10, BH = 18, RX = 154 }; static const unsigned char sh[7][4] = {{0, 1, 2, 3}, {1, 2, 4, 5}, {0, 1, 5, 6}, {0, 4, 5, 6}, {2, 4, 5, 6}, {1, 4, 5, 6}, {1, 2, 5, 6}}; /* (4 wide) */
	static const unsigned long col[8] = {0x2c2c34, 0x2ec4b6, 0x57d06c, 0xe0455a, 0x5a8dee, 0xe95420, 0xb06be0, 0xf6d32d}; static const int bt[4] = {'l', 'r', 't', 'd'};
	int b[BH][BW], kind = 0, rot = 0, px = 3, py = 0, then, score = 0, best = 0, lines = 0, over = 0, i, x, y, press = -1; long due; XEvent e; FILE *f; char s[40]; KeySym k;
#define CELL(K, R, I, X, Y) do { int q_ = sh[K][I], cx_ = q_ & 3, cy_ = q_ >> 2, r_, m_ = (K) == 0 ? 3 : 2, t_; if ((K) != 6) for (r_ = 0; r_ < (R); r_++) t_ = cx_, cx_ = m_ - cy_, cy_ = t_; X = cx_, Y = cy_; } while (0)
	if ((f = fopen("/home/.blocks", "r"))) { if (fscanf(f, "%d", &best) != 1) best = 0; fclose(f); }
	srand((unsigned)time(NULL) ^ (unsigned)getpid()); memset(b, 0, sizeof b); kind = rand() % 7, then = rand() % 7; window("blocks", "Blocks", 288, 260, 110, 28, 0); due = ms() + 700;
	for (;;) {
		int act = 0, go = 0, hit = 0;
		fill(0, 0, WW, HH, PAGE); fill(4, 4, C * BW + 1, C * BH + 1, col[0]);
		for (y = 0; y < BH; y++) for (x = 0; x < BW; x++) if (b[y][x]) fill(5 + x * C, 5 + y * C, C - 1, C - 1, col[b[y][x]]);
		if (!over) for (i = 0; i < 4; i++) { CELL(kind, rot, i, x, y); if (py + y >= 0) fill(5 + (px + x) * C, 5 + (py + y) * C, C - 1, C - 1, col[kind + 1]); }
		words(small, RX, 8, "next", DIM); for (i = 0; i < 4; i++) { CELL(then, 0, i, x, y); fill(RX + x * C, 26 + y * C, C - 1, C - 1, col[then + 1]); }
		words(small, RX + 72, 8, "score", DIM); snprintf(s, sizeof s, "%d", score); words(bold, RX + 72, 22, s, INK); words(small, RX + 72, 44, "lines", DIM); snprintf(s, sizeof s, "%d", lines); words(bold, RX + 72, 58, s, INK); words(small, RX + 72, 80, "best", DIM); snprintf(s, sizeof s, "%d", best); words(bold, RX + 72, 94, s, INK);
		if (over) { box(14, 96, 121, 60, SHEET); mid(bold, 14, 102, 121, 24, "The end", INK); mid(text, 14, 126, 121, 22, "click: again", DIM); }
		for (i = 0; i < 4; i++) { button(RX + i % 2 * 65, 120 + i / 2 * 68, 62, 64, "", i == press); sign(bt[i], RX + i % 2 * 65, 120 + i / 2 * 68, 62, 64, INK); }
		XMapWindow(d, w); all();
		if (over) { if (next(&e, -1) && gone) return 0; if (e.type == ButtonPress || e.type == KeyPress) memset(b, 0, sizeof b), over = score = lines = 0, rot = 0, px = 3, py = 0, due = ms() + 700; continue; }
		if (!next(&e, due > ms() ? (int)(due - ms()) : 0)) act = 3, go = 1; else if (gone) return 0;
		else if (e.type == ButtonPress && e.xbutton.y >= 120 && e.xbutton.x >= RX) { press = (e.xbutton.y >= 188) * 2 + (e.xbutton.x >= RX + 64); act = press == 0 ? 1 : press == 1 ? 2 : press == 2 ? 4 : 5; }
		else if (e.type == ButtonRelease) press = -1;
		else if (e.type == KeyPress) { typed(&e, &k); act = k == XK_Left ? 1 : k == XK_Right ? 2 : k == XK_Up ? 4 : k == XK_Down ? 3 : k == XK_space ? 5 : 0; }
		if (!act) continue;
		do {
			int nx = px + (act == 2) - (act == 1), ny = py + (act == 3 || act == 5), nr = act == 4 ? (rot + 1) & 3 : rot, a;
			for (a = 0, hit = 0; a < 3; a++) { /* (a turn at the wall: a step to the side) */
				int sx = nx + (a == 1) - (a == 2); hit = 0; for (i = 0; i < 4; i++) { CELL(kind, nr, i, x, y); if (sx + x < 0 || sx + x >= BW || ny + y >= BH || (ny + y >= 0 && b[ny + y][sx + x])) hit = 1; }
				if (!hit) { nx = sx; break; }
				if (act != 4) break;
			}
			if (!hit) px = nx, py = ny, rot = nr;
		} while (act == 5 && !hit);
		if (hit && (act == 3 || act == 5)) {
			int full = 0; static const int pts[5] = {0, 10, 30, 60, 100};
			for (i = 0; i < 4; i++) { CELL(kind, rot, i, x, y); if (py + y >= 0) b[py + y][px + x] = kind + 1; }
			for (y = BH - 1; y >= 0; y--) { for (x = 0; x < BW && b[y][x]; x++) ; if (x == BW) { memmove(b[1], b[0], (size_t)y * sizeof b[0]); memset(b[0], 0, sizeof b[0]); full++, y++; } }
			score += pts[full] + 1, lines += full; if (full) XBell(d, 0);
			kind = then, then = rand() % 7, rot = 0, px = 3, py = 0, go = 1; for (i = 0; i < 4; i++) { CELL(kind, 0, i, x, y); if (b[y][px + x]) over = 1; }
			if (over && score > best) { best = score; if ((f = fopen("/home/.blocks", "w"))) fprintf(f, "%d\n", best), fclose(f), sync(); }
		}
		if (go) { int v = 700 - lines * 14; due = ms() + (v < 130 ? 130 : v); }
	}
}

/* ---- mines ---- */
static int mines(void) {
	enum { C = 26, MW = 14, MH = 8, N = 16, TOP = 34 }; static const unsigned long num[9] = {0, 0x1a5fb4, 0x26a269, 0xc01c28, 0x613583, 0xa51d2d, 0x2ec4b6, INK, DIM};
	int m[MH][MW], o[MH][MW], i, x, y, set = 0, flags = 0, left = MW * MH - N, end = 0, flagging = 0, secs = 0; long t0 = 0; XEvent e; char s[20];
	memset(m, 0, sizeof m), memset(o, 0, sizeof o); srand((unsigned)time(NULL) ^ (unsigned)getpid()); window("mines", "Mines", MW * C + 1, TOP + MH * C + 1, 76, 34, 0);
	for (;;) {
		fill(0, 0, WW, HH, 0xb8b8b8), fill(0, 0, WW, TOP, PAGE); snprintf(s, sizeof s, "%d mines", N - flags); words(bold, 8, 9, s, INK); if (set && !end) secs = (int)((ms() - t0) / 1000); snprintf(s, sizeof s, "%d s", secs); words(text, 90, 9, s, DIM);
		button(WW - 174, 4, 84, 26, flagging ? "flags" : "dig", flagging), button(WW - 86, 4, 80, 26, "New", 0); if (end) mid(bold, 126, 0, 70, TOP, end == 1 ? "You won!" : "Boom!", end == 1 ? 0x26a269 : 0xc01c28);
		for (y = 0; y < MH; y++) for (x = 0; x < MW; x++) {
			int X = 1 + x * C, Y = TOP + 1 + y * C, near = 0, a, b; if (o[y][x] != 1 && !(end == 2 && m[y][x])) { fill(X, Y, C - 1, C - 1, 0xdadada), fill(X, Y, C - 1, 1, WHITE), fill(X, Y, 1, C - 1, WHITE); if (o[y][x] == 2) sign('f', X, Y, C - 1, C - 1, ORANGE); continue; }
			fill(X, Y, C - 1, C - 1, m[y][x] ? 0xf4b8b8 : WHITE); if (m[y][x]) { sign('*', X, Y, C - 1, C - 1, INK); continue; }
			for (b = -1; b < 2; b++) for (a = -1; a < 2; a++) if (y + b >= 0 && y + b < MH && x + a >= 0 && x + a < MW) near += m[y + b][x + a];
			if (near) { snprintf(s, sizeof s, "%d", near); mid(bold, X, Y, C - 1, C - 1, s, num[near]); }
		}
		XMapWindow(d, w); all();
		if (!next(&e, set && !end ? 1000 : -1)) continue;
		if (gone) return 0;
		if (e.type != ButtonPress || e.xbutton.button > 3) continue;
		if (e.xbutton.y < TOP) { if (e.xbutton.x >= WW - 88) memset(m, 0, sizeof m), memset(o, 0, sizeof o), set = flags = end = secs = 0, left = MW * MH - N; else if (e.xbutton.x >= WW - 176) flagging = !flagging; continue; }
		x = (e.xbutton.x - 1) / C, y = (e.xbutton.y - TOP - 1) / C; if (end || x < 0 || x >= MW || y >= MH) continue;
		if (e.xbutton.button == 3 || flagging) { if (o[y][x] != 1) o[y][x] = o[y][x] ? 0 : 2, flags += o[y][x] ? 1 : -1; continue; }
		if (o[y][x]) continue;
		if (!set) { for (i = 0; i < N;) { int a = rand() % MW, b = rand() % MH; if (m[b][a] || (abs(a - x) < 2 && abs(b - y) < 2)) continue; m[b][a] = 1, i++; } set = 1, t0 = ms(); }
		if (m[y][x]) { end = 2; XBell(d, 0); continue; }
		{ int q[MW * MH][2], n = 0, h = 0; o[y][x] = 1, left--, q[n][0] = x, q[n++][1] = y; while (h < n) { int near = 0, a, b, u = q[h][0], v = q[h++][1]; for (b = -1; b < 2; b++) for (a = -1; a < 2; a++) if (v + b >= 0 && v + b < MH && u + a >= 0 && u + a < MW) near += m[v + b][u + a]; if (!near) for (b = -1; b < 2; b++) for (a = -1; a < 2; a++) if (v + b >= 0 && v + b < MH && u + a >= 0 && u + a < MW && !o[v + b][u + a]) o[v + b][u + a] = 1, left--, q[n][0] = u + a, q[n++][1] = v + b; } }
		if (!left) end = 1;
	}
}

/* ---- system: how busy it is ---- */
static int sysmon(void) {
	enum { N = 100 }; int h[N], i, n = 0; long was = 0, idle0 = 0, busy = 0; XEvent e; struct utsname u; char s[160], l[200];
	memset(h, 0, sizeof h); uname(&u); window("system", "System", 320, 220, 90, 44, 0);
	for (;;) {
		long a = 0, v[8] = {0}, mt = 0, mf = 0; double up = 0; FILE *f = fopen("/proc/stat", "r"); int np = 0; DIR *r; struct dirent *k;
		if (f) { if (fscanf(f, "cpu %ld %ld %ld %ld %ld %ld %ld %ld", v, v + 1, v + 2, v + 3, v + 4, v + 5, v + 6, v + 7) > 3) for (i = 0; i < 8; i++) a += v[i]; fclose(f); }
		if (was && a > was) { busy = 100 - (v[3] + v[4] - idle0) * 100 / (a - was); if (busy < 0) busy = 0; memmove(h, h + 1, sizeof h - sizeof *h); h[N - 1] = (int)busy; if (n < N) n++; } was = a, idle0 = v[3] + v[4];
		if ((f = fopen("/proc/meminfo", "r"))) { while (fgets(l, sizeof l, f)) { sscanf(l, "MemTotal: %ld", &mt); sscanf(l, "MemAvailable: %ld", &mf); } fclose(f); }
		if ((f = fopen("/proc/uptime", "r"))) { if (fscanf(f, "%lf", &up) != 1) up = 0; fclose(f); }
		if ((r = opendir("/proc"))) { while ((k = readdir(r))) if (isdigit((unsigned char)k->d_name[0])) np++; closedir(r); }
		fill(0, 0, WW, HH, PAGE); snprintf(s, sizeof s, "%s %.30s", u.sysname, u.release); words(bold, 10, 8, s, INK); snprintf(s, sizeof s, "chip: %s, a pretend one. On for %d:%02d. %d programs.", u.machine, (int)up / 60, (int)up % 60, np); words(small, 10, 28, s, DIM);
		words(text, 10, 48, "How busy", INK); snprintf(s, sizeof s, "%ld%%", busy); words(bold, WW - 10 - wide(bold, s), 48, s, ORANGE); fill(10, 67, 300, 82, LINE), fill(11, 68, 298, 80, SHEET); for (i = N - n; i < N; i++) { int y = h[i] * 79 / 100; if (i * 3 + 14 < 310) fill(11 + i * 3, 147 - y, 3, y + 1, 0xf3a68c), fill(11 + i * 3, 147 - y, 3, 2, ORANGE); }
		words(text, 10, 158, "Memory", INK); snprintf(s, sizeof s, "%ld of %ld MB", (mt - mf) / 1024, mt / 1024); words(bold, WW - 10 - wide(bold, s), 158, s, 0x1a5fb4); box(10, 180, 300, 16, LINE); if (mt) box(10, 180, 6 + (int)((mt - mf) * 294 / mt), 16, 0x3584e4);
		XMapWindow(d, w); all();
		{ long end = ms() + 1000; while (end > ms()) { if (next(&e, (int)(end - ms())) && gone) return 0; } }
	}
}

/* ---- eyes: they look at the arrow (an old idea: X.Org's xeyes) ---- */
static int isqrt(long v) { int r = 0; while ((long)(r + 1) * (r + 1) <= v) r++; return r; }
static int eyes(void) {
	int i, k, was[4] = {-9999, 0, 0, 0}, now[4], sz = 1; XEvent e;
	window("eyes", "Eyes", 200, 120, 150, 110, 1);
	for (;;) {
		Window a, b; int rx, ry, x, y; unsigned m; int ew = WW / 2, r = ew < HH ? ew / 6 : HH / 6;
		if (!XQueryPointer(d, w, &a, &b, &rx, &ry, &x, &y, &m)) x = y = 0;
		for (i = 0; i < 2; i++) { int cx = ew / 2 + i * ew, cy = HH / 2, ax = ew / 2 - ew / 9 - r, ay = HH / 2 - HH / 9 - r, vx = x - cx, vy = y - cy; long q; if (ax < 1) ax = 1; if (ay < 1) ay = 1;
			q = isqrt((long)vx * vx * 4096 / ((long)ax * ax) + (long)vy * vy * 4096 / ((long)ay * ay)); if (q > 64) vx = (int)(vx * 64 / q), vy = (int)(vy * 64 / q); now[i * 2] = cx + vx, now[i * 2 + 1] = cy + vy; }
		if (sz || memcmp(was, now, sizeof now)) {
			fill(0, 0, WW, HH, PAGE); for (k = 0; k < 2; k++) for (i = 0; i < 2; i++) { int t = k ? ew / 14 : 0; XSetForeground(d, g, k ? SHEET : INK); XFillArc(d, p, g, i * ew + 3 + t, 3 + t, (unsigned)(ew - 6 - 2 * t), (unsigned)(HH - 6 - 2 * t), 0, 360 * 64); }
			XSetForeground(d, g, INK); for (i = 0; i < 2; i++) XFillArc(d, p, g, now[i * 2] - r, now[i * 2 + 1] - r, (unsigned)(2 * r), (unsigned)(2 * r), 0, 360 * 64);
			if (sz) XMapWindow(d, w);
			all(); memcpy(was, now, sizeof now), sz = 0;
		}
		if (next(&e, 80)) { if (gone) return 0; if (e.type == ConfigureNotify) sz = 1; }
	}
}

int main(int argc, char **argv) {
	const char *n = strrchr(argv[0], '/'), *a = argc > 1 ? argv[1] : NULL; n = n ? n + 1 : argv[0];
	if (!strcmp(n, "desk") && argc > 1) n = argv[1], argc--, argv++, a = argc > 1 ? argv[1] : NULL;
	return !strcmp(n, "shell") ? shell() : !strcmp(n, "terminal") ? terminal(argc, argv) : !strcmp(n, "files") ? files(a) : !strcmp(n, "notes") ? notes(a) : !strcmp(n, "paint") ? paint(a) : !strcmp(n, "calc") ? calc() : !strcmp(n, "blocks") ? blocks() : !strcmp(n, "mines") ? mines() : !strcmp(n, "system") ? sysmon() : !strcmp(n, "eyes") ? eyes()
		: (fprintf(stderr, "desk: shell terminal files notes paint calc blocks mines system eyes\n"), 2);
}
