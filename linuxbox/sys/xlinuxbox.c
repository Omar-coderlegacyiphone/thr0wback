/* Xlinuxbox: the X server's screen and finger part for linuxbox (a kdrive server, like Xephyr). The picture is /dev/fb0; which
 * columns changed goes to linuxbox's glass page; the finger and the keys come from /dev/ttyS1. See glass.h. Our own code. */
#include <dix-config.h>
#include "kdrive.h"
#include "damage.h"
#include "inputstr.h"
#include "glass.h"
#include <errno.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <termios.h>
#include <unistd.h>

static volatile CARD32 *glass; static CARD8 *pic; static int line = -1; static DamagePtr damage; static ScreenBlockHandlerProcPtr was_block;
static KdPointerInfo *finger; static KdKeyboardInfo *keys; static CARD32 topped = 1;
#define G(r) glass[(r) / 4]

static Bool card_init(KdCardInfo *card) {
	int f = open("/dev/mem", O_RDWR | O_SYNC | O_CLOEXEC);
	if (f < 0) return FALSE;
	glass = mmap(NULL, 4096, PROT_READ | PROT_WRITE, MAP_SHARED, f, GLASS_AT); close(f);
	if (glass == MAP_FAILED || G(G_SIGN) != GLASS_SIGN) { ErrorF("linuxbox's glass isn't there\n"); return FALSE; }
	if ((f = open("/dev/fb0", O_RDWR | O_CLOEXEC)) < 0) { ErrorF("/dev/fb0: %s\n", strerror(errno)); return FALSE; }
	pic = mmap(NULL, GW * GH * 4, PROT_READ | PROT_WRITE, MAP_SHARED, f, 0); close(f);
	return pic != MAP_FAILED;
}
static Bool scr_init(KdScreenInfo *s) {
	s->width = GW, s->height = GH, s->rate = 30, s->width_mm = GW * 254 / 960, s->height_mm = GH * 254 / 960; /* (told as 96 dots an inch) */
	s->fb.depth = 24, s->fb.bitsPerPixel = 32, s->fb.visuals = 1 << TrueColor, s->fb.redMask = 0xff0000, s->fb.greenMask = 0xff00, s->fb.blueMask = 0xff;
	s->fb.byteStride = GW * 4, s->fb.pixelStride = GW, s->fb.frameBuffer = pic;
	return TRUE;
}
static Bool init_screen(ScreenPtr p) { return TRUE; }
/* once each round, before it waits: which rows changed, and where the window is that gets the keys */
static void on_block(ScreenPtr p, void *timeout) {
	RegionPtr r; WindowPtr w; CARD32 t = 0;
	p->BlockHandler = was_block; (*p->BlockHandler) (p, timeout); was_block = p->BlockHandler, p->BlockHandler = on_block;
	if (!damage) return;
	r = DamageRegion(damage);
	if (RegionNotEmpty(r)) {
		BoxPtr b = RegionRects(r); int n = RegionNumRects(r), x0 = GW, x1 = 0;
		for (; n--; b++) x0 = min(x0, b->x1), x1 = max(x1, b->x2);
		if (x1 > x0) G(G_COLS) = (CARD32) max(x0, 0) << 16 | x1;
		DamageEmpty(damage);
	}
	w = inputInfo.keyboard && inputInfo.keyboard->focus ? inputInfo.keyboard->focus->win : NullWindow;
	if (w != NullWindow && w != PointerRootWin && w->parent) {
		while (w->parent->parent) w = w->parent;
		t = (CARD32) max(w->drawable.y, 0) << 16 | (CARD32) min(max(w->drawable.y + w->drawable.height, 0), GH);
	}
	if (t != topped) G(G_TOP) = topped = t;
}
static Bool finish(ScreenPtr p) { was_block = p->BlockHandler, p->BlockHandler = on_block; return TRUE; }
static Bool create_res(ScreenPtr p) {
	damage = DamageCreate(NULL, NULL, DamageReportNone, TRUE, p, p);
	DamageRegister(&(*p->GetScreenPixmap) (p)->drawable, damage);
	G(G_ON) = 1, G(G_COLS) = GW; topped = 1;
	return TRUE;
}
static void close_screen(ScreenPtr p) { if (damage) DamageDestroy(damage); damage = NULL; p->BlockHandler = was_block; }
static void scr_fini(KdScreenInfo *s) { G(G_ON) = 0; }
static void card_fini(KdCardInfo *c) { }
static KdCardFuncs funcs = { .cardinit = card_init, .scrinit = scr_init, .initScreen = init_screen, .finishInitScreen = finish, .createRes = create_res, .scrfini = scr_fini, .cardfini = card_fini, .closeScreen = close_screen };

/* ---- the finger and the keys ---- */
static void key(int c, int ctrl) { /* a letter, as the keys that make it on a US keyboard */
	static const char *const row[4] = { "`1234567890-=", "qwertyuiop[]\\", "asdfghjkl;'", "zxcvbnm,./" }, *const up[4] = { "~!@#$%^&*()_+", "QWERTYUIOP{}|", "ASDFGHJKL:\"", "ZXCVBNM<>?" };
	static const CARD8 arrow[4] = { 111, 116, 114, 113 }; int k = 0, shift = 0, i; const char *q;
	if (c >= GK_UP && c <= GK_LEFT) k = arrow[c - GK_UP];
	else if (c == 13 || c == 10) k = 36; else if (c == 127 || c == 8) k = 22; else if (c == 9) k = 23; else if (c == 27) k = 9; else if (c == ' ') k = 65;
	else {
		if (c > 0 && c < 27) c += 96, ctrl = 1;
		for (i = 0; i < 4 && !k; i++) {
			if (c && (q = strchr(row[i], c))) k = (int) (q - row[i]); else if (c && (q = strchr(up[i], c))) k = (int) (q - up[i]), shift = 1; else continue;
			k = i == 0 ? (k ? 9 + k : 49) : i == 1 ? (k == 12 ? 51 : 24 + k) : i == 2 ? 38 + k : 52 + k;
		}
	}
	if (!k) return;
	if (ctrl) KdEnqueueKeyboardEvent(keys, 37, FALSE);
	if (shift) KdEnqueueKeyboardEvent(keys, 50, FALSE);
	KdEnqueueKeyboardEvent(keys, k, FALSE), KdEnqueueKeyboardEvent(keys, k, TRUE);
	if (shift) KdEnqueueKeyboardEvent(keys, 50, TRUE);
	if (ctrl) KdEnqueueKeyboardEvent(keys, 37, TRUE);
}
static void on_line(int fd, int ready, void *data) {
	static CARD8 b[6]; static int n; CARD8 in[120]; ssize_t g; int i;
	while ((g = read(fd, in, sizeof in)) > 0) for (i = 0; i < g; i++) {
		if (!n && in[i] != 'P' && in[i] != 'K') continue;
		b[n++] = in[i];
		if (n < 6) continue;
		n = 0;
		if (b[0] == 'P' && finger) KdEnqueuePointerEvent(finger, KD_POINTER_DESKTOP | (b[1] & 31), b[2] | b[3] << 8, b[4] | b[5] << 8, 0);
		else if (b[0] == 'K' && keys) key(b[1], b[2] & 1);
	}
}
static Status f_init(KdPointerInfo *p) { p->nAxes = 3, p->nButtons = 5, p->transformCoordinates = FALSE, p->emulateMiddleButton = FALSE; free(p->name); p->name = strdup("The glass"); finger = p; return Success; }
static Status f_enable(KdPointerInfo *p) {
	struct termios t;
	if (line < 0) {
		if ((line = open("/dev/ttyS1", O_RDWR | O_NOCTTY | O_NONBLOCK | O_CLOEXEC)) < 0) { ErrorF("/dev/ttyS1: %s\n", strerror(errno)); return BadAlloc; }
		tcgetattr(line, &t), cfmakeraw(&t), t.c_cflag |= CLOCAL | CREAD, tcsetattr(line, TCSANOW, &t);
	}
	SetNotifyFd(line, on_line, X_NOTIFY_READ, NULL);
	return Success;
}
static void f_disable(KdPointerInfo *p) { if (line >= 0) RemoveNotifyFd(line); }
static void f_fini(KdPointerInfo *p) { finger = NULL; }
static KdPointerDriver finger_driver = { "glass", f_init, f_enable, f_disable, f_fini, NULL };
static Status k_init(KdKeyboardInfo *k) { k->minScanCode = 8, k->maxScanCode = 255; free(k->name); k->name = strdup("The keyboard on the glass"); keys = k; return Success; }
static Status k_enable(KdKeyboardInfo *k) { return Success; }
static void k_leds(KdKeyboardInfo *k, int l) { }
static void k_bell(KdKeyboardInfo *k, int v, int f, int d) { if (glass) G(G_CLICK) = 1; }
static void k_disable(KdKeyboardInfo *k) { }
static void k_fini(KdKeyboardInfo *k) { keys = NULL; }
static KdKeyboardDriver key_driver = { "glass", k_init, k_enable, k_leds, k_bell, k_disable, k_fini, NULL };

/* ---- what every X server has ---- */
void InitCard(char *name) { KdCardInfoAdd(&funcs, 0); }
void InitOutput(ScreenInfo *s, int argc, char **argv) { KdInitOutput(s, argc, argv); }
void InitInput(int argc, char **argv) {
	KdKeyboardInfo *k = KdNewKeyboard(); KdPointerInfo *p = KdNewPointer();
	KdAddKeyboardDriver(&key_driver), KdAddPointerDriver(&finger_driver);
	k->driver = &key_driver, KdAddKeyboard(k), p->driver = &finger_driver, KdAddPointer(p);
	KdInitInput();
}
void CloseInput(void) { KdCloseInput(); }
void ddxUseMsg(void) { KdUseMsg(); }
int ddxProcessArgument(int argc, char **argv, int i) { return KdProcessArgument(argc, argv, i); }
void OsVendorInit(void) { if (serverGeneration == 1 && !KdCardInfoLast()) { InitCard(0); KdScreenInfoAdd(KdCardInfoLast()); } }
#ifdef DDXBEFORERESET
void ddxBeforeReset(void) { }
#endif
#if INPUTTHREAD
void ddxInputThreadInit(void) { }
#endif
int main(int argc, char **argv, char **envp) { return dix_main(argc, argv, envp); }
