/*
 * sb.dylib (on iOS 3 as /usr/lib/thr0wback-sb.dylib) -- goes into iOS 3's SpringBoard, notes what it asks
 * the phone for, and gives it what the iPhone 4 has where iOS 3 asks for what only the 3GS has.
 *
 * 0.1.15 found why iOS 3's SpringBoard stops: "No window server display found" (in SBStartHIDSystem).
 * iOS 3's graphics code didn't find the iPhone 4's display, or couldn't use it. The pid1 helper puts this
 * library into SpringBoard only (DYLD_INSERT_LIBRARIES; it takes itself out of the environment, so the
 * programs SpringBoard starts don't get it). It writes to SpringBoard's stderr, which the pid1 helper
 * points at /var/log/thr0wback-out.txt, lines "SB <s>: ..." (s: seconds since ios3_boot started iOS 3),
 * each line once:
 *   - the parts of the phone that SpringBoard and its libraries look for in the kernel (IOKit classes,
 *     names, matching dictionaries), which they find, which they open, and each kind of call made to an
 *     opened one, with its result;
 *   - files they can't open or find, system services they can't reach, the hw. values they ask for.
 * And one thing to try: when they look for a display controller class that this kernel doesn't have
 * (...CLCD: the controller's class is named after the chip, and iOS 3 doesn't know the iPhone 4's), they
 * get the one this phone has, if it has one. Everything else is the real thing. Calls made from inside
 * this library are not redirected by dyld, so IOServiceMatching(), open() ... here are the real ones.
 *
 * 0.1.18: 0.1.16's helper made SpringBoard crash before it even started: dyld sends libSystem's own calls
 * here too, from the very start, and libSystem's start-up asks sysctl for the memory size while it sets up
 * malloc. The note about it went through snprintf, which needs malloc: not there yet, so a crash at address
 * 0. Now the helper only passes calls on, untouched, until its own start-up has run (after libSystem's), and
 * writes its notes without snprintf. And one more thing to try: iOS 3's graphics memory is looked for as the
 * class IOCoreSurfaceRoot; the iPhone 4's kernel (iOS 4) has it as IOSurfaceRoot (it still has the name
 * IOCoreSurfaceRoot), so when there's no IOCoreSurfaceRoot class it gets IOSurfaceRoot.
 * 0.1.19, backups in case iOS 3 doesn't ask for the screen by class name: the same swap when it asks by the name in
 * the kernel's list (IOServiceNameMatching, ...clcd), and when it makes the matching list by hand
 * (IOProviderClass, IONameMatch). Its big buffer isn't on the stack any more (some threads have little).
 * 0.1.20: 0.1.19 changed nothing: iOS 3's own libraries (all in the shared cache) didn't come through this
 * library's IOKit functions; only the plugins outside the cache did. So the converter now works one step lower, on
 * the messages IOKit sends to the kernel (mach_msg, ids 2800-2899): every IOKit function ends in one. In them it
 * changes the classes (IOProviderClass), names (IONameMatch), paths and "is it a ..." questions that ask for parts
 * this phone doesn't have into the parts it has, and tells iOS 3 the class name it asked for back (get-class).
 * Swapped: renamed classes (IOCoreSurfaceRoot), the display controller (...CLCD), and for parts that do no harm if
 * iOS 3 talks to the wrong one (display, graphics memory, video, camera, sensors, touch, buttons; not power,
 * battery, storage, the modem) the 3GS's chip (8920) for the iPhone 4's (8930), or the one class named the same
 * but for its chip codes. The graphics chip is the same in both phones. Two kernel calls changed between iOS 3 and
 * iOS 4 and are changed back: get-state's answer got longer; get-registry-entry-id moved from 2867 to 2871. Notes:
 * what is looked for and found, opened, called, and every kernel call that fails.
 * A test at the start says if IOKit's messages really come here: "converter: on (dyld|rebinding|patching)" or
 * "converter: OFF". dyld first; if they don't come, the pointers to mach_msg in every library are set by hand
 * (rebinding); if they still don't, mach_msg itself is made to jump here (patching).
 * 0.1.21: the pid1 helper puts this library into mediaserverd (sound, video) too; never into CommCenter (the
 * modem). Each line says which program wrote it: "SB" SpringBoard, "MS" mediaserverd, "H?" another. mediaserverd
 * only knows the phones of its time ("GetProductID(): unknown hw.model N90AP", so no speaker, no microphone): there
 * it's told it's on a 3GS (hw.model N88AP, hw.machine iPhone2,1; its libraries ask from the shared cache, so
 * sysctl's pointers are set by hand too). Every call to an opened part is noted with its sizes (numbers/bytes in,
 * numbers/bytes out; and what came back when that's not what was asked for) and the addresses it was called from
 * (outside this library and IOKit), which the report names: so what iOS 3 sends is known, to compare with what
 * iOS 4 sends for the same thing, before anything in a call is changed.
 * 0.1.22: 0.1.21 showed that SpringBoard never asks the kernel for a display at all: no find, no watch, no path
 * for one. Its graphics code (QuartzCore) only looks for the service PurpleFBServer (the iPhone simulator's
 * screen), then has no display. The guess: iOS 3 picks the display controller by the phone's model, and knows no
 * N90AP. So SpringBoard is told it's on a 3GS too, everywhere the model can be read: sysctl (hw.model,
 * hw.machine), uname(), and the phone's own properties in the kernel's list (IOPlatformExpertDevice: compatible,
 * model; N90AP and iPhone3,1 become N88AP and iPhone2,1, the same lengths, in the answer). Then iOS 3 should ask
 * for the 3GS's display controller (AppleM2CLCD), which the converter swaps for the iPhone 4's. And to see where
 * it gives up if it still does: the addresses a service that isn't there was looked for from (12 deep), and where
 * the model was asked from; the environment variables asked for (CA...: where from); every Objective-C exception's
 * reason, and for "No window server display found" what the window server (CAWindowServer) has: is it running,
 * how many displays. The end of an iterator's list (iterator-next: e00002c0) isn't an error and isn't noted.
 * 0.1.26: ios3_boot map showed how iOS 3's window server (QuartzCore's CAWindowServer) finds its screens:
 * -[CAWindowServer _detectDisplays] tries four ways in turn (AppleH1CLCD, AppleH1TVOut, AppleM2CLCD, AppleM2TVOut),
 * each looking for its part in the kernel first. 0.1.24's notes have no such look at all: it never ran. So the
 * helper now watches it (in SpringBoard only): what UIKit says (rendersLocally), when UIKit starts the window server,
 * who makes it, when it looks for screens and what it finds, each screen added (and if UIKit says SpringBoard doesn't
 * draw here, rendersLocally, it's told it does: on iOS 3 SpringBoard draws all). And when the window server runs with
 * no screen (after UIKit started it, or when SpringBoard starts), it has it look, its own way; if that finds one,
 * UIKit's start runs again, so the screen's size gets to GraphicsServices (0 width: the status bar's crash).
 * The converter swaps only the 3GS's display controller (AppleM2CLCD) for the iPhone 4's now, not AppleH1CLCD: that
 * one's window server (H1Display) is for the older graphics chip (MBX); the M2 one can use OpenGL, as the 3GS does.
 * Services that aren't there are noted with where from only the first 2 times each (the modem's came 60 times).
 * 0.1.27: 0.1.26 showed that the window server does look for its screens (QuartzCore's shared_server_init() has it
 * look, and the helper had it look twice more), but it never tried any of its four ways: no part was looked for in
 * the kernel at all. So the helper now reads QuartzCore's own names in memory (its symbol table, in the shared
 * cache), finds the screen finder's list (_detectDisplays' open_funcs) and watches each way in it: a note when it's
 * tried, and what it made. If the finder tries none, the helper tries the 3GS's screen way itself, once
 * (M2CLCDDisplay::open; the converter gives it the iPhone 4's AppleCLCD), and gives the window server what that
 * makes, as the finder would: its server (new_server), a CAWindowServerDisplay for it (_initWithCADisplayServer:),
 * added (addDisplay:), and the server takes the drawing that's there (attach_contexts). Where something the helper
 * needs isn't there, it notes the names of the methods there are. This all runs once, when SpringBoard starts.
 * And if SpringBoard gets stuck instead of crashing: 20, 60 and 150 s after it starts, the helper notes where its
 * main thread is (and its callers), and saves the file to the disk, in case the phone is restarted by force.
 * 0.1.28: 0.1.27 showed the screen finder trying all four ways, each making nothing, and not one IOKit call of iOS
 * 3's own libraries (QuartzCore and the others in the shared cache) ever came to the converter: only those of
 * SpringBoard itself and of the plug-ins outside the cache did. So in SpringBoard the IOKit functions that make and
 * use matching lists swap the class too now, even with the converter on (IOServiceMatching("AppleM2CLCD") makes a
 * list for AppleCLCD), and the pointers to them and to mach_msg in every library are set by hand to this library's
 * (a note says how many dyld had set already). The first time the finder tries each way, a short trace notes what
 * that thread does in it (each IOKit call, each message to the kernel and where it went, files, services, ...); if
 * the finder finds no screen, the helper looks for AppleM2CLCD itself the converter's way, traced too. The TV outs
 * are never swapped. The notes are saved to the disk (fsync) before the 3GS's way is tried and when a screen is
 * made, in case the phone stops there.
 * 0.1.29: 0.1.28 found the screen: the window server made it (AppleM2CLCD swapped for AppleCLCD), and SpringBoard ran
 * for minutes (its lock screen's light came on with the Home button). But nothing was drawn: iOS 3's graphics
 * driver opens the graphics chip's part (SGXDriver), its call 1 works, and its call 0 (create_shared) gets
 * e00002c7: iOS 4's kernel says "Mismatched client version found". So the window server has no OpenGL, and never
 * opens the screen. Now each message to the chip's part is noted word by word ("gpu ..."), with its answer, to
 * compare with what iOS 4's own driver sends (ios3_boot web runs it: gpuprobe). And a call's sizes are read
 * right: on iOS 3 and 4 a connect-method message's addresses and sizes are 32-bit (they were read as 64-bit, so
 * no call ever had its sizes noted).
 * 0.1.30: 0.1.29's notes showed the difference: iOS 3's driver sends create_shared one number, 2 (its version), and
 * iOS 4's own driver sends the same call, the same size, with 7, which the kernel takes. So the helper makes that
 * number 7: only there (a connection to SGXDriver opened with type 2, call 0, one number in and it is 2, nothing
 * else in or out). It notes that, and from then on saves the notes to the disk before each graphics call it notes,
 * in case the kernel stops on what iOS 3's driver sends next. Up to 120 graphics lines now (48 before). And a
 * connect-method message has the numbers-out count before the bytes-out count, and its answer the numbers out
 * before the bytes out (0.1.29 had both the other way round: in the notes only).
 * 0.1.31: 0.1.30's version worked: the kernel took create_shared, and the driver's next calls worked too, until it
 * made its drawing context: call 4 to the chip's part opened with type 0 (IMGSGXGLContext), one number in (0), 12
 * bytes out. iOS 4's kernel wants no numbers there but 80 bytes, and says "inputCount count mismatch" (e00002c2);
 * then the driver used the context it didn't get and SpringBoard crashed (in IMGSGX535GLDriver, at address 0). So
 * that call goes the iOS 4 way now: the 80 bytes iOS 4's own driver sends for an OpenGL ES 1 context (gpuprobe saw
 * them), the rest as iOS 3 sent it. The 12 bytes out come back the same way in both, to iOS 3 as they are.
 * 0.1.31.1: 0.1.31 sent those 80 bytes to the wrong part: iOS 4's own driver sends them to the shared part (the
 * connection opened with type 2 that create_shared was made on), not to the context (type 0), whose call 4 takes 8
 * bytes in iOS 4 (gpuprobe's names said so: "SGXDriver" is type 2, "SGXDriver.0" type 0). So the helper keeps the
 * connection create_shared was made on, and sends the call there. The answer goes to iOS 3's driver as before.
 * 0.1.32: the picture memory (IOSurfaceRoot; IOCoreSurfaceRoot in iOS 3, where the screen's pictures are kept) is
 * noted word by word too, like the graphics chip: iOS 3 gets to it once its drawing context works, and its messages
 * may differ from iOS 4's as the graphics driver's did (gpuprobe notes iOS 4's own now, to compare). It has 48 lines
 * of its own (the graphics chip keeps its 120), the first 2 of each call number.
 * 0.1.32, too: 0.1.31.1's notes showed iOS 3's driver gets past its drawing context now and SpringBoard runs (16
 * minutes, no crash), but CoreAnimation draws nothing: "unsupported graphics hardware; need two or more texture
 * units". iOS 3's graphics driver and iOS 4's kernel driver are of different generations: they share the chip's
 * memory differently (in its 80-byte call 4 iOS 3's driver gives the kernel buffers of its own; iOS 4's kernel makes
 * them itself and says where), more than a word here and there. So two more things:
 *   - the screen drawn with the main chip (scr_..., below): if nothing has opened the screen 25 s after SpringBoard
 *     started, the helper draws SpringBoard's windows itself with CoreGraphics, into the screen's own picture memory;
 *   - more notes on the graphics chip: each connection's type with its class ("SGXDriver.0" for type 0, as gpuprobe
 *     names them), 6 of call 4 (2 of the others), each map's place, size and first 16 words, what OpenGL ES tells
 *     CoreAnimation (glGetIntegerv, glGetString) and whether a drawing context was made and made current
 *     (EAGLContext). The screen's own calls (AppleCLCD) are noted word by word too, 40 lines of their own.
 * 0.1.33: 0.1.32's notes showed iOS 3's IOMobileFramebuffer finds the screen but gives no picture memory for it ("its
 * picture memory (layer 0's own): ok 0, none"; it never opened it). So the helper gets it the way iOS 4's own
 * IOMobileFramebuffer and IOSurface do (gpuprobe saw them): the screen's call 3 gives its picture memory's number, and
 * IOSurfaceRoot's call 6 maps it here. The helper draws its own picture, then copies it there at once. And it puts it
 * on the screen the way iOS 4 does (a swap): gpuprobe does one in iOS 4 at go, with the screen's calls in it held back
 * (iOS 4's screen doesn't change), and the helper sends those calls in iOS 3 (scr_swap4).
 * 0.1.34: 0.1.33's swap was ok, and the screen stayed black without even the glow of a lit black screen: its light
 * was off. After the swap the helper turns it on (scr_light: AppleARMBacklight's "brightness", to iOS 4's at go), and
 * looks at it again at pictures 5 to 40; it notes the power states of the screen's parts, and the properties iOS 3
 * sets (2828). It looks at its own picture: how much isn't black, its average color, whether it's in the screen's
 * memory after the copy; when it's all black (SpringBoard's windows drew nothing), it shows color bars instead. 0.1.35: color bars when it's
 * almost all black (under 10% isn't); the light set the way iOS 3's SpringBoard sets it (brightness, backlight-level
 * 255, FadePeriod 0, in one set); every set of the light by iOS 3 noted (40 more after the first 40 sets)
 * 0.1.36: iOS 3's sets that turn the light off (brightness 0) keep it on instead (lit_keep)
 */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <time.h>
#include <sys/time.h>
#include <sys/resource.h>
#include <pthread.h>
#include <signal.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/utsname.h>
#ifndef LINUX_TEST /* a test on a computer: sbtest.c */
#include <sys/sysctl.h>
#include <mach/mach.h>
#include <mach/mig.h>
#include <mach/mig_errors.h>
#include <mach-o/loader.h>
#include <mach-o/nlist.h>
#include <mach-o/dyld.h>
#include <dlfcn.h>
#include <libkern/OSCacheControl.h>
#endif
#ifdef __APPLE__
/* weak: if iOS 3's libSystem didn't have them, the helper still loads (and no callers are noted) */
extern void *pthread_get_stackaddr_np(pthread_t) __attribute__((weak_import));
extern size_t pthread_get_stacksize_np(pthread_t) __attribute__((weak_import));
#endif

/* ---------- the notes ---------- */

#define MAX_FILE  150 /* notes about files */
#define MAX_OTHER 500 /* about everything else */

static pthread_mutex_t lk = PTHREAD_MUTEX_INITIALIZER;
static uint32_t seen[2048]; /* hashes of the notes written, 0: a free place */
static int n_file, n_other;
static time_t t0; /* when ios3_boot started iOS 3 (THR0WBACK_T0), 0 if it didn't say */
static volatile int ready; /* the helper's start-up has run: libSystem (malloc ...) is ready too */
static char tag[4] = "SB"; /* who writes the notes: SB SpringBoard, MS mediaserverd, H? another program */

/* a small vsnprintf: %s %d %u %x, with l (long) too. The real one can need malloc. No division (armv7 has no
 * divide instruction, and iOS 3 may not have the helper function for it) */
static size_t fmt(char *out, size_t cap, const char *f, va_list ap) {
	static const uint32_t p10[10] = {1000000000u, 100000000u, 10000000u, 1000000u, 100000u, 10000u, 1000u, 100u, 10u, 1u};
	size_t n = 0;
	if (!cap) return 0;
	for (; *f && n + 1 < cap; f++) {
		const char *s;
		uint32_t v;
		int lng = 0, i, d, go = 0;
		if (*f != '%') {
			out[n++] = *f;
			continue;
		}
		if (f[1] == 'l') lng = 1, f++;
		if (!f[1]) break;
		switch (*++f) {
		case 's':
			for (s = va_arg(ap, const char *), s = s ? s : "(null)"; *s && n + 1 < cap; s++) /* one printable line */
				out[n++] = (unsigned char)*s >= 32 && (unsigned char)*s < 127 ? *s : '?';
			continue;
		case 'd': {
			long x = lng ? va_arg(ap, long) : (long)va_arg(ap, int);
			if (x < 0) {
				out[n++] = '-';
				v = (uint32_t)(-(x + 1)) + 1u;
			} else
				v = (uint32_t)x;
			break;
		}
		case 'u':
			v = lng ? (uint32_t)va_arg(ap, unsigned long) : va_arg(ap, unsigned);
			break;
		case 'x':
			v = lng ? (uint32_t)va_arg(ap, unsigned long) : va_arg(ap, unsigned);
			for (i = 28; i >= 0 && n + 1 < cap; i -= 4)
				if ((d = (int)(v >> i & 15)) || go || !i) out[n++] = "0123456789abcdef"[d], go = 1;
			continue;
		case '%':
			out[n++] = '%';
			continue;
		default:
			out[n++] = '?';
			continue;
		}
		for (i = 0; i < 10 && n + 1 < cap; i++) {
			for (d = 0; v >= p10[i]; d++) v -= p10[i];
			if (d || go || i == 9) out[n++] = (char)('0' + d), go = 1;
		}
	}
	out[n] = 0;
	return n;
}

static size_t fmt_(char *out, size_t cap, const char *f, ...) {
	va_list ap;
	size_t n;
	va_start(ap, f);
	n = fmt(out, cap, f, ap);
	va_end(ap);
	return n;
}

/* a line on stderr, once (a note that comes again, at any time, isn't written again); kind 1: about a file;
 * 2: always written (once), even when there have been many */
static void note(int kind, const char *how, ...) {
	char line[600];
	int e = errno, n, k, i, dup = 0;
	uint32_t h = 2166136261u;
	va_list ap;
	n = (int)fmt_(line, 40, "%s %ld: ", tag, t0 ? (long)(time(NULL) - t0) : 0L);
	k = n;
	va_start(ap, how);
	n += (int)fmt(line + n, sizeof line - (size_t)n - 1, how, ap);
	va_end(ap);
	for (i = k; i < n; i++) h = (h ^ (unsigned char)line[i]) * 16777619u;
	if (!h) h = 1;
	line[n++] = '\n';
	pthread_mutex_lock(&lk);
	for (i = (int)(h & 2047); seen[i]; i = (i + 1) & 2047) /* never full: at most about 950 of 2048 (650, and the always written) */
		if (seen[i] == h) {
			dup = 1;
			break;
		}
	if (!dup && (kind == 2 || (kind ? n_file < MAX_FILE : n_other < MAX_OTHER))) {
		seen[i] = h;
		if (kind == 1) n_file++;
		else if (!kind) n_other++;
		(void)write(2, line, (size_t)n);
	}
	pthread_mutex_unlock(&lk);
	errno = e;
}

/* a matching dictionary in a few words, from CF's description of it: its keys and values only, from the
 * contents = "..." and value = ... parts ("IOProviderClass=AppleCLCD") */
static void compact(const char *raw, char *out, size_t cap) {
	const char *p = raw;
	size_t l = 0, n;
	int k = 0;
	out[0] = 0;
	while (p && *p && l + 4 < cap) {
		const char *c = strstr(p, "contents = \""), *v = strstr(p, "value = "), *s, *e;
		if (c && (!v || c < v)) s = c + 12, e = strchr(s, '"');
		else if (v) s = v + 8, e = s + strcspn(s, ",}");
		else break;
		if (!e) break;
		if (k) out[l++] = (k & 1) ? '=' : ',';
		n = (size_t)(e - s);
		if (n > cap - l - 1) n = cap - l - 1;
		memcpy(out + l, s, n);
		out[l += n] = 0;
		k++;
		p = *e ? e + 1 : e;
	}
	if (!out[0]) { /* not CF's usual words: the start of it, on one line */
		for (p = raw; *p && l + 1 < cap && l < 120; p++)
			if (!(*p == ' ' || *p == '\n' || *p == '\t') || (l && out[l - 1] != ' ')) out[l++] = *p == '\n' || *p == '\t' ? ' ' : *p;
		out[l] = 0;
	}
}

/* a value from sysctl that is text */
static int printable(const char *b, size_t n) {
	size_t i;
	for (i = 0; i < n && i < 64; i++) {
		if (!b[i]) return i > 0;
		if (b[i] < 32 || b[i] > 126) return 0;
	}
	return 0;
}

#ifndef LINUX_TEST

/* a note, then the return addresses from[0..n) it was called from: " from 0x.. 0x..", which the report names */
static void note_from(const uint32_t *from, int n, const char *how, ...) {
	char t[560];
	size_t l;
	int i;
	va_list ap;
	va_start(ap, how);
	l = fmt(t, sizeof t, how, ap);
	va_end(ap);
	for (i = 0; i < n && l + 12 < sizeof t; i++) l += fmt_(t + l, sizeof t - l, i ? " 0x%x" : " from 0x%x", from[i]);
	note(0, "%s", t);
}

/* the iPhone 4's model names, and the 3GS's it's told instead where it is (the same lengths) */
#ifdef IOS2 /* (0.1.93) built for iOS 2.2.1 (ios2glue/build.sh): it knows the iPhone 3G, N82AP, iPhone1,2 */
static const char *const model_names[3][2] = {{"N90AP", "N82AP"}, {"iPhone3,1", "iPhone1,2"}, {"N81AP", "N82AP"}};
#else
static const char *const model_names[3][2] = {{"N90AP", "N88AP"}, {"iPhone3,1", "iPhone2,1"}, {"N81AP", "N88AP"}};
#endif
/* (N81AP: the iPod touch 4, the same chip and screen, never tried yet. Its other name, iPod4,1, is shorter than the 3GS's,
 * so it stays as it is in the kernel's own list; sysctl and uname tell the 3GS's) */

/* in p[0..n): the iPhone 4's names made the 3GS's (dry: only counted); how many */
static int fake_bytes(uint8_t *p, size_t n, int dry) {
	size_t i, k, l;
	int c = 0;
	for (k = 0; k < 3; k++)
		for (l = strlen(model_names[k][0]), i = 0; i + l <= n; i++)
			if (!memcmp(p + i, model_names[k][0], l)) {
				if (!dry) memcpy(p + i, model_names[k][1], l);
				c++;
			}
	return c;
}

/* base64 (the kernel's <data> in XML): a digit's value, -1 if it isn't one */
static int b64v(int c) {
	if (c >= 'A' && c <= 'Z') return c - 'A';
	if (c >= 'a' && c <= 'z') return c - 'a' + 26;
	if (c >= '0' && c <= '9') return c - '0' + 52;
	return c == '+' ? 62 : c == '/' ? 63 : -1;
}

/* t[0..n) (base64, = only at the end) into out: its length, -1 if it isn't that */
static long unb64(const char *t, size_t n, uint8_t *out, size_t cap) {
	size_t i, o = 0;
	uint32_t acc = 0;
	int bits = 0, pad = 0, v;
	for (i = 0; i < n; i++) {
		if (t[i] == '=') {
			pad++;
			continue;
		}
		if (pad || (v = b64v((unsigned char)t[i])) < 0) return -1;
		acc = acc << 6 | (uint32_t)v;
		if ((bits += 6) >= 8) {
			bits -= 8;
			if (o == cap) return -1;
			out[o++] = (uint8_t)(acc >> bits);
		}
	}
	return pad > 2 ? -1 : (long)o;
}

/* p[0..n) as base64 in out (4 for each 3, = at the end): its length */
static size_t b64(const uint8_t *p, size_t n, char *out) {
	static const char d[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
	size_t i, o = 0;
	uint32_t w;
	for (i = 0; i + 3 <= n; i += 3) {
		w = (uint32_t)p[i] << 16 | (uint32_t)p[i + 1] << 8 | p[i + 2];
		out[o++] = d[w >> 18], out[o++] = d[w >> 12 & 63], out[o++] = d[w >> 6 & 63], out[o++] = d[w & 63];
	}
	if (n - i == 1) {
		w = (uint32_t)p[i] << 16;
		out[o++] = d[w >> 18], out[o++] = d[w >> 12 & 63], out[o++] = '=', out[o++] = '=';
	} else if (n - i == 2) {
		w = (uint32_t)p[i] << 16 | (uint32_t)p[i + 1] << 8;
		out[o++] = d[w >> 18], out[o++] = d[w >> 12 & 63], out[o++] = d[w >> 6 & 63], out[o++] = '=';
	}
	return o;
}

/* the kernel's XML of the phone's own properties (x[0..n), in place) with the iPhone 4's names made the 3GS's in
 * each <data> (base64: the same length after; dry: only counted); how many */
static int fake_xml(char *x, size_t n, int dry) {
	static uint8_t raw[3072];
	static char enc[4100];
	static pthread_mutex_t xk = PTHREAD_MUTEX_INITIALIZER;
	char *p = x, *e = x + n, *s, *t;
	int c = 0, k;
	long l;
	pthread_mutex_lock(&xk);
	while (p < e) {
		for (s = p; s + 5 <= e && memcmp(s, "<data", 5); s++)
			;
		if (s + 5 > e || !(s = memchr(s, '>', (size_t)(e - s)))) break;
		p = ++s;
		if (s[-2] == '/') continue; /* <data/> */
		for (t = s; t + 7 <= e && memcmp(t, "</data>", 7); t++)
			;
		if (t + 7 > e) break;
		if ((size_t)(t - s) <= sizeof enc && (l = unb64(s, (size_t)(t - s), raw, sizeof raw)) > 0 &&
		    (k = fake_bytes(raw, (size_t)l, dry)) && b64(raw, (size_t)l, enc) == (size_t)(t - s)) {
			if (!dry) memcpy(s, enc, (size_t)(t - s));
			c += k;
		}
		p = t + 7;
	}
	pthread_mutex_unlock(&xk);
	return c;
}

typedef mach_port_t io_object_t;
typedef io_object_t io_service_t, io_iterator_t, io_connect_t, io_registry_entry_t;
typedef const struct __CFString *CFStringRef;
typedef struct __CFDictionary *CFMutableDictionaryRef;
typedef const struct __CFDictionary *CFDictionaryRef;
extern CFStringRef CFCopyDescription(const void *);
extern unsigned char CFStringGetCString(CFStringRef, char *, long, uint32_t);
extern void CFRelease(const void *);
extern CFMutableDictionaryRef IOServiceMatching(const char *);
extern CFMutableDictionaryRef IOServiceNameMatching(const char *);
extern io_service_t IOServiceGetMatchingService(mach_port_t, CFDictionaryRef);
extern kern_return_t IOServiceGetMatchingServices(mach_port_t, CFDictionaryRef, io_iterator_t *);
extern kern_return_t IOServiceAddMatchingNotification(void *, const char *, CFDictionaryRef, void *, void *, io_iterator_t *);
extern kern_return_t IOServiceOpen(io_service_t, task_port_t, uint32_t, io_connect_t *);
extern kern_return_t IOConnectCallMethod(mach_port_t, uint32_t, const uint64_t *, uint32_t, const void *, size_t, uint64_t *,
                                         uint32_t *, void *, size_t *);
extern kern_return_t IOConnectCallScalarMethod(mach_port_t, uint32_t, const uint64_t *, uint32_t, uint64_t *, uint32_t *);
extern kern_return_t IOConnectCallStructMethod(mach_port_t, uint32_t, const void *, size_t, void *, size_t *);
extern kern_return_t IOObjectGetClass(io_object_t, char *);
extern kern_return_t IOObjectRelease(io_object_t);
extern io_object_t IOIteratorNext(io_iterator_t);
extern void IOIteratorReset(io_iterator_t);
extern kern_return_t IORegistryCreateIterator(mach_port_t, const char *, uint32_t, io_iterator_t *);
extern io_registry_entry_t IORegistryEntryFromPath(mach_port_t, const char *);
extern kern_return_t bootstrap_look_up(mach_port_t, const char *, mach_port_t *);
extern kern_return_t IORegistryEntryGetName(io_object_t, char *);
extern const void *CFDictionaryGetValue(CFDictionaryRef, const void *);
extern CFMutableDictionaryRef CFDictionaryCreateMutableCopy(const void *, long, CFDictionaryRef);
extern void CFDictionarySetValue(CFMutableDictionaryRef, const void *, const void *);
extern CFStringRef CFStringCreateWithCString(const void *, const char *, uint32_t);
extern unsigned long CFGetTypeID(const void *);
extern unsigned long CFStringGetTypeID(void);
extern long CFArrayGetCount(const void *);
extern const void *CFArrayGetValueAtIndex(const void *, long);
extern void objc_exception_throw(void *) __attribute__((noreturn));
extern mach_msg_return_t mach_msg_trap(mach_msg_header_t *, mach_msg_option_t, mach_msg_size_t, mach_msg_size_t, mach_port_name_t,
                                       mach_msg_timeout_t, mach_port_name_t);

#define UTF8 0x08000100u

static volatile int mig_on;   /* the converter below gets IOKit's messages: the IOKit functions here just pass */
static volatile int testing;  /* the start-up's test is on: IOKit's messages pass untouched */
static volatile int mig_seen; /* an IOKit message came to the converter */

/* a trace (below) is on, on the thread tr_th; tr_quiet: that thread is in the helper (its own lookups aren't traced) */
static volatile int tr_on;
static pthread_t tr_th;
static int tr_quiet;

/* "busy": this thread is in the helper. The helper's own IOKit calls then pass, untouched and without notes */
static pthread_key_t busy_key;

static int busy(void) {
	return pthread_getspecific(busy_key) != NULL;
}

static int enter(void) {
	int b = busy();
	if (!b) {
		pthread_setspecific(busy_key, (const void *)1);
		if (tr_on && pthread_self() == tr_th) tr_quiet = 1;
	}
	return b;
}

static void leave(int b) {
	if (!b) {
		pthread_setspecific(busy_key, NULL);
		if (tr_on && pthread_self() == tr_th) tr_quiet = 0;
	}
}

/* ---------- a short trace (0.1.28): what one thread does while the screen finder tries a way ---------- */

/* each thing the thread traced does (an IOKit call, a message to the kernel and where it goes, a file, a service,
 * ...) in a few words, in order; the same one again is counted (" x3"). Written in notes of up to TR_PART letters,
 * "window server: trace <what> (1): ...", each as soon as it's full (if the program stops in the way, all but the
 * last part are there); at most TR_PARTS. One trace at a time, on one thread: no lock */
#define TR_PART  440
#define TR_PARTS 8
static const char *tr_what;
static char tr_buf[TR_PART + 100], tr_last[72];
static size_t tr_len;
static int tr_rep, tr_more, tr_part;

static int tracing(void) {
	return tr_on && pthread_self() == tr_th;
}

static void tr_put(void) {
	if (!tr_len) return;
	note(0, "window server: trace %s (%d): %s", tr_what ? tr_what : "?", ++tr_part, tr_buf);
	tr_len = 0, tr_buf[0] = 0;
}

static void tr_flush(void) {
	if (tr_rep > 1) tr_len += fmt_(tr_buf + tr_len, sizeof tr_buf - tr_len, " x%d", tr_rep);
	tr_rep = 0;
}

static void tr_ev(const char *how, ...) {
	char e[72];
	va_list ap;
	size_t n;
	if (!tracing() || tr_quiet) return;
	va_start(ap, how);
	n = fmt(e, sizeof e, how, ap);
	va_end(ap);
	if (tr_rep && !strcmp(e, tr_last)) {
		tr_rep++;
		return;
	}
	tr_flush();
	if (tr_len + n + 1 > TR_PART) tr_put();
	if (tr_part >= TR_PARTS) {
		tr_more++;
		return;
	}
	tr_len += fmt_(tr_buf + tr_len, sizeof tr_buf - tr_len, tr_len ? " %s" : "%s", e);
	memcpy(tr_last, e, sizeof tr_last);
	tr_rep = 1;
}

static void tr_begin(const char *what) {
	tr_len = 0, tr_rep = tr_more = tr_part = tr_quiet = 0;
	tr_buf[0] = tr_last[0] = 0;
	tr_what = what;
	tr_th = pthread_self();
	tr_on = 1;
	tr_ev("(busy %d, key %u, converter %s)", busy(), (unsigned)busy_key, mig_on ? "on" : "off");
}

static void tr_end(void) {
	if (!tracing()) return;
	tr_on = 0;
	tr_flush();
	if (tr_more) tr_len += fmt_(tr_buf + tr_len, sizeof tr_buf - tr_len, tr_len ? " (+%d more)" : "(+%d more)", tr_more);
	tr_put();
}

/* a message on its way to the kernel, on the thread traced: its number, and for IOKit's (2800-2899) where it goes */
static void tr_msg(const mach_msg_header_t *m, mach_msg_option_t o) {
	uint32_t id;
	if (!m || !(o & MACH_SEND_MSG)) {
		tr_ev("receive");
		return;
	}
	id = (uint32_t)m->msgh_id;
	if (id - 2800u >= 100u) tr_ev("msg%u", id);
	else tr_ev("msg%u>%s", id, !ready ? "not-ready" : busy() ? "busy" : testing ? "test" : "converter");
}

static pthread_mutex_t dk = PTHREAD_MUTEX_INITIALIZER; /* describe()'s buffer */

static void describe(const void *d, char *out, size_t cap) {
	static char raw[8192]; /* not on the stack: some threads have a small one */
	CFStringRef s;
	snprintf(out, cap, "?");
	if (!d || !(s = CFCopyDescription(d))) return;
	pthread_mutex_lock(&dk);
	if (CFStringGetCString(s, raw, (long)sizeof raw, UTF8)) compact(raw, out, cap);
	pthread_mutex_unlock(&dk);
	CFRelease(s);
	if (!out[0]) snprintf(out, cap, "?");
}

static void cls(io_object_t o, char *out) { /* out: 128 bytes */
	int b = enter();
	if (!o || IOObjectGetClass(o, out)) strcpy(out, o ? "?" : "none");
	leave(b);
}

/* a part of this class (or one made from it) is on this phone */
static int has_class(const char *name) {
	int b = enter();
	io_service_t s = IOServiceGetMatchingService(MACH_PORT_NULL, IOServiceMatching(name));
	if (s) IOObjectRelease(s);
	leave(b);
	return s != 0;
}

/* this phone's display controller: an IOMobileFramebuffer with CLCD in its class name (not the TV out) */
static int lcd_class(char *out) {
	io_iterator_t it = 0;
	io_object_t o;
	int found = 0, b = enter();
	if (!IOServiceGetMatchingServices(MACH_PORT_NULL, IOServiceMatching("IOMobileFramebuffer"), &it) && it) {
		while ((o = IOIteratorNext(it))) {
			char c[128];
			if (!found && !IOObjectGetClass(o, c) && strstr(c, "CLCD")) strcpy(out, c), found = 1;
			IOObjectRelease(o);
		}
		IOObjectRelease(it);
	}
	leave(b);
	return found;
}

static int has_name(const char *name) {
	int b = enter();
	io_service_t s = IOServiceGetMatchingService(MACH_PORT_NULL, IOServiceNameMatching(name));
	if (s) IOObjectRelease(s);
	leave(b);
	return s != 0;
}

/* the name of this phone's display controller in the kernel's list (out: 128 bytes) */
static int lcd_name(char *out) {
	char c[128];
	io_service_t s;
	int b = enter();
	out[0] = 0;
	if (lcd_class(c) && (s = IOServiceGetMatchingService(MACH_PORT_NULL, IOServiceMatching(c)))) {
		if (IORegistryEntryGetName(s, out)) out[0] = 0;
		IOObjectRelease(s);
	}
	leave(b);
	return out[0] != 0;
}

/* which class each opened connection is to */
static struct {
	io_connect_t c;
	char cls[64];
	uint32_t type; /* what it was opened with */
} conns[48];

static void remember(io_connect_t c, const char *k, uint32_t type) {
	int i;
	pthread_mutex_lock(&lk);
	for (i = 0; i < 48; i++)
		if (!conns[i].c || conns[i].c == c) {
			size_t l = strlen(k);
			if (l > sizeof conns[i].cls - 1) l = sizeof conns[i].cls - 1;
			conns[i].c = c;
			memcpy(conns[i].cls, k, l);
			conns[i].cls[l] = 0;
			conns[i].type = type;
			break;
		}
	pthread_mutex_unlock(&lk);
}

/* the type a connection was opened with (-1 if it wasn't seen) */
static long conn_type(mach_port_t c) {
	long t = -1;
	int i;
	pthread_mutex_lock(&lk);
	for (i = 0; i < 48 && conns[i].c; i++)
		if (conns[i].c == c) {
			t = (long)conns[i].type;
			break;
		}
	pthread_mutex_unlock(&lk);
	return t;
}

/* the class of the part a connection was opened to ("?" if it wasn't seen); k: 64 bytes */
static void conn_class(mach_port_t c, char *k) {
	int i;
	memcpy(k, "?", 2);
	pthread_mutex_lock(&lk);
	for (i = 0; i < 48 && conns[i].c; i++)
		if (conns[i].c == c) {
			memcpy(k, conns[i].cls, 64);
			break;
		}
	pthread_mutex_unlock(&lk);
}

/* what: call, map; sel: the call's number, the map's type */
static void called(const char *what, mach_port_t c, uint32_t sel, kern_return_t r) {
	char k[64];
	conn_class(c, k);
	if (r) note(0, "%s %s %u: error %x", what, k, sel, (unsigned)r);
	else note(0, "%s %s %u: ok", what, k, sel);
}

/* ---------- what this phone doesn't have, and what it has instead ---------- */

/* classes iOS 4's kernel has under another name */
static const char *const renamed[][2] = {{"IOCoreSurfaceRoot", "IOSurfaceRoot"}};

/* the parts that can be swapped for one like them by their name alone: no harm if iOS 3 talks to the wrong one.
 * Not power, battery, storage, the modem ... (and the graphics chip is the same in both phones) */
static const char *const safe[] = {"clcd",  "display", "framebuffer", "surface", "h264", "jpeg",       "scaler",
                                   "video", "camera",  "camin",       "accel",   "gyro", "compass",    "prox",
                                   "light", "button",  "vibrat",      "multitouch"};

/* s has w in it, in any case (w in small letters) */
static int ci_has(const char *s, const char *w) {
	size_t i, n = strlen(w);
	for (; *s; s++) {
		for (i = 0; i < n && s[i] && (s[i] | 32) == w[i]; i++)
			;
		if (i == n) return 1;
	}
	return 0;
}

static int safe_part(const char *c) {
	unsigned i;
	for (i = 0; i < sizeof safe / sizeof safe[0]; i++)
		if (ci_has(c, safe[i])) return 1;
	return 0;
}

/* the 3GS's chip in a name (8920, 8922) made the iPhone 4's (8930) in out; 0 if there's none in it */
static int chip_name(const char *s, char *out) {
	const char *p = strstr(s, "892");
	size_t l = strlen(s);
#ifdef IOS2
	if (!p) p = strstr(s, "8900"); /* (0.1.93) the 3G's chip */
	if (p && p[2] == '0') {
		if (l > 127) return 0;
		memcpy(out, s, l + 1);
		out[p - s + 2] = '3';
		return 1;
	}
#endif
	if (!p || (p[3] != '0' && p[3] != '2') || l > 127) return 0;
	memcpy(out, s, l + 1);
	out[p - s + 2] = '3';
	out[p - s + 3] = '0';
	return 1;
}

/* a class name without its chip codes: the digits, and a capital letter just before them (AppleM2CLCD and
 * AppleH1CLCD: AppleCLCD); out: 128 bytes */
static void stem(const char *s, char *out) {
	size_t n = 0;
	for (; *s && n < 127; s++) {
		if (*s >= '0' && *s <= '9') continue;
		if (*s >= 'A' && *s <= 'Z' && s[1] >= '0' && s[1] <= '9') continue;
		out[n++] = *s;
	}
	out[n] = 0;
}

/* the classes of everything in the kernel's list (NUL after each, an empty one at the end), made once */
static char *klist;

static void load_klist(void) {
	io_iterator_t it = 0;
	io_object_t o;
	size_t cap = 32768, l = 0;
	char *b;
	int k = enter();
	if (klist || IORegistryCreateIterator(MACH_PORT_NULL, "IOService", 1 /* recursively */, &it) || !it) {
		leave(k);
		return;
	}
	if ((b = malloc(cap))) {
		while ((o = IOIteratorNext(it))) {
			char c[128];
			if (!IOObjectGetClass(o, c)) {
				const char *p;
				size_t n = strlen(c);
				for (p = b; p < b + l && strcmp(p, c); p += strlen(p) + 1)
					;
				if (p == b + l && l + n + 2 < cap) memcpy(b + l, c, n + 1), l += n + 1;
			}
			IOObjectRelease(o);
		}
		b[l] = 0;
		pthread_mutex_lock(&lk);
		if (!klist) klist = b, b = NULL;
		pthread_mutex_unlock(&lk);
		free(b);
	}
	IOObjectRelease(it);
	leave(k);
}

/* the one class in the kernel's list named like a, but for its chip codes (out: 128 bytes) */
static int stem_class(const char *a, char *out) {
	char sa[128], sc[128];
	const char *c;
	int n = 0;
	load_klist();
	if (!klist) return 0;
	stem(a, sa);
	for (c = klist; *c; c += strlen(c) + 1) {
		stem(c, sc);
		if (!strcmp(sa, sc) && strcmp(a, c) && safe_part(c)) {
			if (n++) return 0; /* more than one: don't guess */
			strcpy(out, c);
		}
	}
	return n;
}

/* --- wlan start --- */
/* (0.1.131) Wi-Fi: iOS 3's configd looks for "AppleWireless80211"; iOS 4's kernel has the same driver family as
 * "AppleBCMWLAN" (2.55's report). The name in list (NUL after each, an empty one at the end) of the Wi-Fi chip's
 * driver itself, not one of its helpers (out: 128 bytes) */
static int wlan_pick(const char *list, char *out) {
	static const char *const not_it[] = {"client", "manager", "interface", "event", "firmware", "queue", "skywalk"};
	const char *c;
	int n = 0;
	unsigned i;
	for (c = list; c && *c; c += strlen(c) + 1) {
		if (!strcmp(c, "AppleBCMWLAN")) {
			strcpy(out, c);
			return 1;
		}
		if (!ci_has(c, "wlan") || strlen(c) > 63) continue;
		for (i = 0; i < sizeof not_it / sizeof not_it[0] && !ci_has(c, not_it[i]); i++)
			;
		if (i == sizeof not_it / sizeof not_it[0] && !n++) strcpy(out, c);
	}
	return n == 1; /* (more than one: don't guess) */
}
/* --- wlan end --- */
#if !IOS2
static int is_net(void) { return !strcmp(tag, "CD"); }
static int wlan_class(const char *a, char *out) {
	if (!is_net() || !ci_has(a, "80211")) return 0;
	load_klist();
	return wlan_pick(klist, out);
}
#endif

/* the class to give instead of one this phone doesn't have (out: 128 bytes); 0 if there's none */
static int find_alt(const char *a, char *out) {
	unsigned i;
#if !IOS2
	if (is_net()) return wlan_class(a, out); /* (0.1.131) configd: the Wi-Fi chip only, nothing else swapped */
#endif
	for (i = 0; i < sizeof renamed / sizeof renamed[0]; i++)
		if (!strcmp(a, renamed[i][0])) {
			if (!has_class(renamed[i][1])) return 0;
			strcpy(out, renamed[i][1]);
			return 1;
		}
	if (strstr(a, "TVOut")) return 0;                                           /* the TV outs: never (0.1.28) */
#ifdef IOS2
	if (strstr(a, "CLCD")) return (!strcmp(a, "AppleM2CLCD") || !strcmp(a, "AppleH1CLCD")) && lcd_class(out); /* (0.1.93: the 3G's is H1) */
#else
	if (strstr(a, "CLCD")) return !strcmp(a, "AppleM2CLCD") && lcd_class(out); /* not H1: its server is MBX only */
#endif
	if (!safe_part(a)) return 0;
	if (chip_name(a, out) && has_class(out)) return 1;
	return stem_class(a, out);
}

/* what was found out about each class (k 0) and name (k 1) asked for: st 1 it's here, 2 swapped for g, 3 neither */
static struct {
	char a[64], g[64];
	uint8_t k, st;
} sw[128];
static int n_sw;
static pthread_mutex_t ck = PTHREAD_MUTEX_INITIALIZER;

static int sw_get(int k, const char *a, char *g) {
	int i, st = 0;
	pthread_mutex_lock(&ck);
	for (i = 0; i < n_sw; i++)
		if (sw[i].k == k && !strcmp(sw[i].a, a)) {
			st = sw[i].st;
			if (st == 2) strcpy(g, sw[i].g);
			break;
		}
	pthread_mutex_unlock(&ck);
	return st;
}

static void sw_put(int k, const char *a, int st, const char *g) {
	pthread_mutex_lock(&ck);
	if (n_sw < 128 && strlen(a) < 64 && (st != 2 || strlen(g) < 64)) {
		strcpy(sw[n_sw].a, a);
		strcpy(sw[n_sw].g, st == 2 ? g : "");
		sw[n_sw].k = (uint8_t)k;
		sw[n_sw++].st = (uint8_t)st;
	}
	pthread_mutex_unlock(&ck);
}

/* the class iOS 3 asked for, for one it was given instead (out: 128 bytes) */
static int sw_back(const char *g, char *out) {
	int i, r = 0;
	pthread_mutex_lock(&ck);
	for (i = 0; i < n_sw; i++)
		if (!sw[i].k && sw[i].st == 2 && !strcmp(sw[i].g, g)) {
			strcpy(out, sw[i].a);
			r = 1;
			break;
		}
	pthread_mutex_unlock(&ck);
	return r;
}

/* a class this phone doesn't have: the one to give instead (g: 128 bytes); 0: it has it, or there's none */
static int class_swap(const char *a, char *g) {
	int st;
	if (!*a || strlen(a) > 63) return 0;
	if (!(st = sw_get(0, a, g))) {
		st = has_class(a) ? 1 : find_alt(a, g) ? 2 : 3;
		sw_put(0, a, st, g);
		if (st == 2) note(0, "class %s isn't on this phone: gave it %s", a, g);
		if (st == 3) note(0, "class %s isn't on this phone, nor one like it", a);
	}
	return st == 2;
}

/* the same for a name in the kernel's list (IONameMatch) */
static int name_swap(const char *a, char *g) {
	int st;
	if (!*a || strlen(a) > 63) return 0;
	if (!(st = sw_get(1, a, g))) {
		if (has_name(a)) st = 1;
#if !IOS2
		else if (is_net()) st = wlan_class(a, g) && has_name(g) ? 2 : 3; /* (0.1.131) */
#endif
		else if (ci_has(a, "clcd") && lcd_name(g)) st = 2;
		else if (safe_part(a) && chip_name(a, g) && has_name(g)) st = 2;
		else st = 3;
		sw_put(1, a, st, g);
		if (st == 2) note(0, "name %s isn't on this phone: gave it %s", a, g);
		if (st == 3) note(0, "name %s isn't on this phone, nor one like it", a);
	}
	return st == 2;
}

/* ---------- the converter: IOKit's messages to the kernel ---------- */

/* Every IOKit function ends in a message to the kernel (MIG, ids 2800-2899). 32-bit layouts: a header (24
 * bytes); a simple message then has NDR (8) and its values; a complex one has a count (4) and descriptors (12
 * each: a port, or memory out of line: address, size, then deallocate, copy, -, type) before the NDR. A string
 * is an offset word, a count word (with the NUL) and the text, padded to 4. An answer's id is the question's +
 * 100; a simple answer has its result (RetCode) at 32, an error answer is just that (36 bytes). */

#define W4(x) (((x) + 3u) & ~3u)

static uint32_t g32(const void *p) {
	uint32_t v;
	memcpy(&v, p, 4);
	return v;
}

static void s32(void *p, uint32_t v) {
	memcpy(p, &v, 4);
}

/* the string at o: its text, and where the next thing starts; 0 if it isn't a good one (max: its room) */
static uint32_t sget(const uint8_t *b, uint32_t sz, uint32_t o, uint32_t max, const char **s, uint32_t *cnt) {
	uint32_t c;
	if (o > sz || sz - o < 8) return 0;
	c = g32(b + o + 4);
	if (!c || c > max || sz - o - 8 < W4(c) || !memchr(b + o + 8, 0, c)) return 0;
	*s = (const char *)b + o + 8;
	*cnt = c;
	return o + 8 + W4(c);
}

/* s in place of the string at o, moving what comes after it; the message's new size, 0 if there's no room */
static uint32_t sput(uint8_t *b, uint32_t sz, uint32_t cap, uint32_t o, const char *s, uint32_t max) {
	uint32_t oc = g32(b + o + 4), nc = (uint32_t)strlen(s) + 1, ot = o + 8 + W4(oc), nt = o + 8 + W4(nc), n;
	if (nc > max || ot > sz) return 0;
	n = sz - ot + nt;
	if (n > cap) return 0;
	memmove(b + nt, b + ot, sz - ot);
	memset(b + o + 8, 0, W4(nc));
	memcpy(b + o + 8, s, nc);
	s32(b + o + 4, nc);
	return n;
}

static void cpy(char *out, size_t cap, const char *s) {
	size_t l = strlen(s);
	if (l > cap - 1) l = cap - 1;
	memcpy(out, s, l);
	out[l] = 0;
}

/* where w is in [s, e) */
static const char *find(const char *s, const char *e, const char *w) {
	size_t n = strlen(w);
	for (; s < e && (size_t)(e - s) >= n; s++)
		if (!memcmp(s, w, n)) return s;
	return NULL;
}

static int put(char *out, size_t cap, size_t *l, const char *s, size_t n) {
	if (*l + n + 1 > cap) return 0;
	memcpy(out + *l, s, n);
	*l += n;
	return 1;
}

/* the matching list (XML) with the classes (IOProviderClass) and names (IONameMatch) this phone doesn't have
 * swapped for ones it has: its new length (with the NUL), 0 if there's nothing to change, or no room */
static size_t conv_xml(const char *x, size_t n, char *out, size_t cap) {
	const char *p = x, *e = x + n, *z = memchr(x, 0, n);
	size_t l = 0;
	int key = 0, arr = 0, changed = 0; /* key: the value that comes is a class (1) or a name (2) */
	if (z) e = z;
	while (p < e) {
		const char *q = memchr(p, '<', (size_t)(e - p)), *gt;
		size_t k;
		if (!q) q = e;
		if (!put(out, cap, &l, p, (size_t)(q - p))) return 0;
		if (q == e) break;
		if (!(gt = memchr(q, '>', (size_t)(e - q)))) return 0;
		k = (size_t)(++gt - q); /* the tag, with its < and > */
		if (k == 5 && !memcmp(q, "<key>", 5)) {
			const char *ke = find(gt, e, "</key>");
			if (!ke) return 0;
			key = ke - gt == 15 && !memcmp(gt, "IOProviderClass", 15) ? 1 : ke - gt == 11 && !memcmp(gt, "IONameMatch", 11) ? 2 : 0;
			arr = 0;
			if (!put(out, cap, &l, q, (size_t)(ke + 6 - q))) return 0;
			p = ke + 6;
			continue;
		}
		if (!put(out, cap, &l, q, k)) return 0;
		p = gt;
		if (!key) continue;
		if (k >= 8 && !memcmp(q, "</array>", 8)) {
			key = arr = 0;
			continue;
		}
		if (k >= 7 && !memcmp(q, "<array", 6) && (q[6] == '>' || q[6] == ' ') && gt[-2] != '/') {
			arr = 1;
			continue;
		}
		if (k >= 8 && !memcmp(q, "<string", 7) && (q[7] == '>' || q[7] == ' ') && gt[-2] != '/') {
			const char *ve = find(gt, e, "</string>");
			char v[128], g[128];
			size_t vl;
			int s = 0;
			if (!ve) return 0;
			vl = (size_t)(ve - gt);
			if (vl && vl < sizeof v) {
				memcpy(v, gt, vl);
				v[vl] = 0;
				s = key == 1 ? class_swap(v, g) : name_swap(v, g);
			}
			if (!(s ? put(out, cap, &l, g, strlen(g)) : put(out, cap, &l, gt, vl))) return 0;
			changed |= s;
			p = ve;
			if (!arr) key = 0;
			continue;
		}
		if (!arr && q[1] != '/') key = 0; /* another kind of value */
	}
	if (!changed) return 0;
	out[l++] = 0;
	return l;
}

static void puts_(char *out, size_t cap, size_t *l, const char *s) {
	for (; *s && *l + 1 < cap; s++) out[(*l)++] = *s;
}

/* a matching list (XML) in a few words: IOProviderClass=AppleCLCD,IONameMatch=[clcd,lcd] */
static void xml_sum(const char *x, size_t n, char *out, size_t cap) {
	size_t i = 0, l = 0;
	int depth = 0, sep = 0; /* sep: a ',' goes before the next key or value */
	while (i < n && x[i] && l + 1 < cap) {
		const char *t = x + i, *gt, *nm;
		size_t nl;
		int close, empty;
		if (*t != '<') {
			if (*t != ' ' && *t != '\n' && *t != '\t' && *t != '\r') out[l++] = *t;
			i++;
			continue;
		}
		if (!(gt = memchr(t, '>', n - i))) break;
		nm = t + 1 + (close = t[1] == '/');
		for (nl = 0; nm + nl < gt && nm[nl] != ' ' && nm[nl] != '/'; nl++)
			;
		empty = gt[-1] == '/';
		if (nl == 4 && !memcmp(nm, "dict", 4)) {
			if (empty) {
				if (sep) puts_(out, cap, &l, ",");
				puts_(out, cap, &l, "{}");
				sep = 1;
			} else if (close) {
				if (--depth > 0) puts_(out, cap, &l, "}");
				sep = 1;
			} else {
				if (sep) puts_(out, cap, &l, ",");
				if (depth++ > 0) puts_(out, cap, &l, "{");
				sep = 0;
			}
		} else if (nl == 5 && !memcmp(nm, "array", 5)) {
			if (sep && !close) puts_(out, cap, &l, ",");
			puts_(out, cap, &l, empty ? "[]" : close ? "]" : "[");
			sep = close || empty;
		} else if (nl == 3 && !memcmp(nm, "key", 3)) {
			if (close) puts_(out, cap, &l, "=");
			else if (sep) puts_(out, cap, &l, ",");
			sep = 0;
		} else if (close)
			sep = 1;
		else {
			if (sep) puts_(out, cap, &l, ",");
			if (empty) puts_(out, cap, &l, nl == 4 && !memcmp(nm, "true", 4) ? "true" : nl == 5 && !memcmp(nm, "false", 5) ? "false" : "@");
			sep = empty;
		}
		i = (size_t)(gt - x) + 1;
	}
	out[l] = 0;
}

/* a path that isn't in the kernel's list with the classes in it swapped (out: 512 bytes); 0: it's there, or
 * the swaps don't find it either */
static int conv_path(const char *p, char *out) {
	io_object_t e;
	const char *t = p;
	size_t l = 0;
	int changed = 0, b = enter();
	if ((e = IORegistryEntryFromPath(MACH_PORT_NULL, p))) {
		IOObjectRelease(e);
		leave(b);
		return 0;
	}
	while (*t) {
		size_t n = strcspn(t, "/:@");
		char c[128], g[128];
		int s = 0;
		if (n && n < sizeof c && t[n] != ':' && *t >= 'A' && *t <= 'Z') { /* a class, not the plane */
			memcpy(c, t, n);
			c[n] = 0;
			s = class_swap(c, g);
		}
		if (!(s ? put(out, 512, &l, g, strlen(g)) : put(out, 512, &l, t, n))) break;
		changed |= s;
		t += n;
		if (*t && !put(out, 512, &l, t++, 1)) break;
	}
	out[l] = 0;
	if (*t || !changed || !(e = IORegistryEntryFromPath(MACH_PORT_NULL, out))) changed = 0;
	else IOObjectRelease(e);
	leave(b);
	return changed;
}

/* the kernel calls 2800-2871 */
static const char *const knames[] = {
    "get-class", "conforms-to", "iterator-next", "iterator-reset", "get-matching-services", "get-property",
    "create-iterator", "iterator-enter", "iterator-exit", "entry-from-path", "get-name", "get-properties",
    "get-property-bytes", "get-child-iterator", "get-parent-iterator", "service-open", "service-close",
    "connect-get-service", "set-notification-port", "map-memory", "add-client", "connect-set-properties",
    "method-sI-sO", "method-sI-SO", "method-sI-SI", "method-SI-SO", "get-path", "get-root-entry", "set-properties",
    "in-plane", "get-retain-count", "get-busy-state", "wait-quiet", "entry-create-iterator", "iterator-is-valid",
    "make-matching", "catalog-send-data", "catalog-terminate", "catalog-get-data", "catalog-get-gen-count",
    "catalog-module-loaded", "catalog-reset", "request-probe", "get-name-in-plane", "match-property-table",
    "async-sI-sO", "async-sI-SO", "async-sI-SI", "async-SI-SO", "add-notification", "add-interest-notification",
    "acknowledge-notification", "get-notification-semaphore", "unmap-memory", "get-location-in-plane",
    "get-property-recursively", "get-state", "get-matching-services-ool", "match-property-table-ool",
    "add-notification-ool", "get-superclass", "get-bundle-identifier", "service-open-extended",
    "map-memory-into-task", "unmap-memory-from-task", "connect-method", "connect-async-method",
    "set-notification-port-64", "add-notification-64", "add-interest-notification-64", "add-notification-ool-64",
    "get-registry-entry-id"};

static const char *kname(int id) {
	uint32_t i = (uint32_t)id - 2800u;
	return i < sizeof knames / sizeof knames[0] ? knames[i] : "?";
}

/* one IOKit message, while it's on its way */
typedef struct {
	int id;
	mach_port_t port;  /* what it's sent to */
	uint32_t a, b;     /* a: the type of an open or a map; b: a call's number */
	int sel, big, ool; /* b is set; get-state's longer answer; the list went out of line */
	void *mem;         /* a changed list given out of line: let go after */
	char type[64];     /* the kind of a watch */
	char what[300];    /* the list in a few words, a path, a property */
	int has_shape;     /* a call's sizes are known: */
	uint32_t shape[6]; /* numbers in, bytes in, bytes in out of line; numbers out, bytes out, out of line */
	int shape_err;     /* or why not (which check failed) */
	uint32_t ss;       /* the message's size */
	int gpu;           /* a call noted word by word: 1 to the graphics chip (0.1.29), 2 to the picture memory (0.1.32) */
	const char *fix;   /* what of iOS 3's call was made iOS 4's: "version" (0.1.30), "context" (0.1.31, to the shared part: 0.1.31.1) */
	uint32_t from[3];  /* where it was called from (return addresses outside this library and IOKit) */
	int nfrom;
} kcall;
#if IOS2
static unsigned vs_calls; /* (0.1.122) kernel calls number 9 (the screen's VSync signal on/off) */
#endif

/* ---------- 0.1.29: the graphics chip's messages, word by word ---------- */

/* iOS 4's kernel refuses iOS 3's graphics driver: its call 0 to SGXDriver (the driver's create_shared, from
 * libGFXShared's gfxCreateSharedState) gets e00002c7, "Mismatched client version found". To see what the driver
 * sends and what comes back, each message to the graphics chip's part (a connection opened to a class with SGX in
 * its name) is noted in full: its 32-bit words from the call's number on (at most 96), 16 to a line, and the
 * answer's the same way; the first 2 of each call number, at most 120 lines in all (48 before 0.1.30). ios3_boot web shows them next
 * to what iOS 4's own driver sends for the same (gpuprobe), so the two can be compared word by word. Only noted:
 * nothing in them is changed, but for create_shared's version (0.1.30, below) */
#define GPU_WORDS 96
/* lines left: the graphics chip's; the picture memory's, the screen's (0.1.32) */
static volatile int gpu_lines = 120, surf_lines = 48, scr_lines = 40;
/* how many of each call number were noted (64: the numbers above 63): [0] the graphics chip's drawing contexts (type
 * 0), [1] its other parts, [2] the picture memory's, [3] the screen's */
static uint8_t gpu_times[4][65];
static int scr_is_app; /* (declared again below) */
static volatile int fb_open, scr_self; /* (0.1.32) iOS 3 opened the screen (not the helper's drawing: scr_self while it does) */

/* 1 the graphics chip's part, 2 the picture memory's, 3 the screen's (its framebuffer, 0.1.32), 0 another (k: a class) */
static int part_kind(const char *k) {
	if (strstr(k, "SGX")) return 1;
	if (strstr(k, "IOSurface")) return 2;
	return strstr(k, "CLCD") || strstr(k, "Framebuffer") ? 3 : 0;
}
/* the lines left for g (part_kind's) */
static volatile int *gpu_left(int g) { return g == 2 ? &surf_lines : g == 3 ? &scr_lines : &gpu_lines; }

/* the class of a connection (k: 64 bytes); its part_kind if there are lines left for it, else 0 */
static int gpu_conn(mach_port_t c, char *k) {
	int g;
	if (gpu_lines <= 0 && surf_lines <= 0 && scr_lines <= 0) return 0;
	conn_class(c, k);
	g = part_kind(k);
	return g && *gpu_left(g) > 0 ? g : 0;
}

/* a connection's name in the notes (0.1.32), as gpuprobe has them: its class (k), and ".<type>" after it unless it
 * was opened with type 2 (the graphics chip's shared part) or its type wasn't seen: "SGXDriver", "SGXDriver.0" */
static void gpu_label(mach_port_t c, const char *k, char *out, size_t cap) {
	long t = conn_type(c);
	if (t == 2 || t < 0) fmt_(out, cap, "%s", k);
	else fmt_(out, cap, "%s.%ld", k, t);
}

/* x as 8 hex digits */
static void hex8(char *o, uint32_t x) {
	int i;
	for (i = 0; i < 8; i++) o[i] = "0123456789abcdef"[x >> (28 - 4 * i) & 15];
	o[8] = 0;
}

/* a message's words from 32 on (sz: its size in bytes): "gpu <what> <sz> bytes[ i/n]: 00000001 ..." */
static void gpu_words(const char *what, const uint8_t *b, uint32_t sz, volatile int *left) {
	char t[300], h[9];
	uint32_t w = sz > 32 ? (sz - 32) >> 2 : 0, i, j, parts;
	size_t l;
	if (w > GPU_WORDS) w = GPU_WORDS;
	parts = (w + 15) >> 4;
	if (!parts) parts = 1;
	for (i = 0; i < parts && *left > 0; i++) {
		(*left)--;
		l = fmt_(t, sizeof t, "gpu %s %u bytes", what, sz);
		if (parts > 1) l += fmt_(t + l, sizeof t - l, " %u/%u", i + 1, parts);
		l += fmt_(t + l, sizeof t - l, ":");
		for (j = i << 4; j < w && j < (i + 1) << 4; j++) {
			hex8(h, g32(b + 32 + 4 * j));
			l += fmt_(t + l, sizeof t - l, " %s", h);
		}
		note(2, "%s", t);
	}
}

/* vm_read_overwrite (from dlsym at the start: not one of the helper's imports): copies memory that may not be
 * there without a crash (a message's out-of-line address is whatever its sender wrote) */
typedef kern_return_t (*vm_read_ow_f)(vm_map_t, vm_address_t, vm_size_t, vm_address_t, vm_size_t *);
static vm_read_ow_f vm_read_f;

/* a map of the graphics chip's, the picture memory's or the screen's (0.1.32): where it is, its size, and the graphics
 * chip's own: its first 16 words (pictures: never their dots, they may still show iOS 4's screen) (b, sz: the answer;
 * 2819's address and size are 32-bit, 2863's 64-bit) */
/* (0.1.72) the graphics chip's memories mapped in this program (the newest 8): to see what the kernel wrote in them */
static struct { uint32_t at, n, type; } gmaps[8];
static int n_gmaps;

/* each one's words that aren't 0 (up to 40 each, in its first 16 KB), as "+offset=word" */
static void gmaps_note(const char *when) {
	int i, j, from = n_gmaps > 8 ? n_gmaps - 8 : 0;
	for (i = from; i < n_gmaps; i++) {
		uint32_t at = gmaps[i & 7].at, n = gmaps[i & 7].n, o, w, cnt = 0, lim = n < 0x4000 ? n : 0x4000;
		char t[700], h[9];
		size_t l = 0;
		for (o = 0; o + 4 <= lim && cnt < 40; o += 4) {
			vm_size_t got = 0;
			if (!vm_read_f || vm_read_f(mach_task_self(), (vm_address_t)(at + o), 4, (vm_address_t)(uintptr_t)&w, &got) || got != 4) break;
			if (!w) continue;
			hex8(h, w);
			l += fmt_(t + l, sizeof t - l, " +%x=%s", o, h);
			cnt++;
		}
		if (!l) fmt_(t, sizeof t, " all 0");
		j = (int)gmaps[i & 7].type;
		note(2, "gpu memory %d at %x (%x bytes), %s:%s (0.1.72)", j, at, n, when, t);
	}
}

static void map_note(const kcall *k, const uint8_t *b, uint32_t sz) {
	char gc[64], lb[80], t[300], h[9];
	uint32_t at, n, w[16];
	vm_size_t got = 0;
	size_t l;
	int g = gpu_conn(k->port, gc), i;
	if (!g) return;
	if (k->id == 2819 && sz >= 44) at = g32(b + 36), n = g32(b + 40);
	else if (k->id == 2863 && sz >= 52) at = g32(b + 36), n = g32(b + 44);
	else return;
	(*gpu_left(g))--;
	gpu_label(k->port, gc, lb, sizeof lb);
	l = fmt_(t, sizeof t, "gpu map %s, memory %u: at %x, %x bytes", lb, k->a, at, n);
	if (g == 1 && at && n) gmaps[(n_gmaps & 7)].at = at, gmaps[(n_gmaps & 7)].n = n, gmaps[(n_gmaps & 7)].type = k->a, n_gmaps++; /* (0.1.72) */
	if (g == 1 && at && n >= 64 && vm_read_f && vm_read_f(mach_task_self(), (vm_address_t)at, 64, (vm_address_t)(uintptr_t)w, &got) == KERN_SUCCESS &&
	    got == 64) {
		l += fmt_(t + l, sizeof t - l, "; its first words:");
		for (i = 0; i < 16; i++) {
			hex8(h, w[i]);
			l += fmt_(t + l, sizeof t - l, " %s", h);
		}
	}
	note(2, "%s", t);
}

/* an open's properties (its XML, out of line), kept for the note: their size and their start, on one line */
static void gpu_props(kcall *k, const char *p, uint32_t n) {
	char raw[200];
	vm_size_t got = 0;
	size_t l;
	uint32_t i;
	if (!p || !n) return;
	l = fmt_(k->what, sizeof k->what, "%u bytes", n);
	if (!vm_read_f || vm_read_f(mach_task_self(), (vm_address_t)(uintptr_t)p, n < sizeof raw ? n : sizeof raw,
	                            (vm_address_t)(uintptr_t)raw, &got) || !got || got > sizeof raw)
		return;
	l += fmt_(k->what + l, sizeof k->what - l, ": ");
	for (i = 0; i < got && l + 1 < sizeof k->what; i++) {
		char c = raw[i];
		if (c == '\n' || c == '\t' || c == '\r') c = ' ';
		if (c == ' ' && k->what[l - 1] == ' ') continue;
		if (c >= 32 && c < 127) k->what[l++] = c;
	}
	k->what[l] = 0;
}

/* a call's sizes, the old kinds (32-bit numbers in, then a count: numbers or bytes out, or bytes in) */
static void old_shape(kcall *k, const uint8_t *b, uint32_t ss) {
	uint32_t c;
	if (ss < 44) return;
	c = g32(b + 36);
	if (k->id == 2825) { /* bytes in, bytes out */
		if (c > 4096 || ss - 44 < W4(c)) return;
		k->shape[1] = c, k->shape[4] = g32(b + 40 + W4(c));
	} else {
		if (c > 16 || ss < 44 + 4 * c) return;
		k->shape[0] = c;
		if (k->id == 2822) k->shape[3] = g32(b + 40 + 4 * c);      /* numbers out */
		else if (k->id == 2823) k->shape[4] = g32(b + 40 + 4 * c); /* bytes out */
		else k->shape[1] = g32(b + 40 + 4 * c);                    /* 2824: bytes in */
	}
	k->has_shape = 1;
}

/* a call's sizes, the new kind (2865): 64-bit numbers in (a count, then 8 bytes each), bytes in (a count, then the
 * bytes, padded to 4), then out of line in (address, size), the counts out (numbers first, then bytes: 0.1.30), out
 * of line out (address, size). On iOS 3 and 4 the addresses and sizes are 32-bit (mach_vm_address_t is 64-bit only from iOS
 * 5 on): 0.1.21-0.1.28 read them as 64-bit, wanted 16 bytes more than there are, and never got a call's sizes */
static void new_shape(kcall *k, const uint8_t *b, uint32_t ss) {
	uint32_t c1, c2, o;
	if (ss < 44 || (c1 = g32(b + 36)) > 16 || ss < 44 + 8 * c1) {
		k->shape_err = 1;
		return;
	}
	o = 40 + 8 * c1;
	if ((c2 = g32(b + o)) > 4096 || ss - o - 4 < W4(c2) + 24) {
		k->shape_err = 2;
		return;
	}
	o += 4 + W4(c2);
	k->shape[0] = c1, k->shape[1] = c2, k->shape[2] = g32(b + o + 4);
	k->shape[3] = g32(b + o + 8), k->shape[4] = g32(b + o + 12), k->shape[5] = g32(b + o + 20);
	k->has_shape = 1;
}

/* a copy of the message to change, with room for it to grow and for the answer */
static uint8_t *copy_msg(const mach_msg_header_t *m, uint32_t ss, uint32_t rs, uint32_t *cap) {
	uint32_t c = ss + 1024;
	uint8_t *nb;
	if (c < rs) c = rs;
	if (!(nb = malloc(c))) return NULL;
	memcpy(nb, m, ss);
	*cap = c;
	return nb;
}

/* ---------- 0.1.30: create_shared's version ---------- */

/* iOS 3's graphics driver tells the kernel it's version 2 when it makes its shared state (create_shared: SGXDriver,
 * opened with type 2, call 0, one 64-bit number in, nothing else); iOS 4's kernel takes only what iOS 4's own driver
 * says, 7 (gpuprobe saw it), and says "Mismatched client version found" to anything else. The call is the same
 * size in both, so the number is made 7: a copy of the message to send instead, or NULL if it isn't that call */
#define GPU_V3 2u
#define GPU_V4 7u
static volatile int gpu_vtold; /* how many calls were changed (version, context): graphics notes are saved to disk from then */
static volatile mach_port_t gpu_shared; /* the connection the kernel took create_shared on (0.1.31.1): the shared part */
static volatile int gpu_noshared;       /* drawing contexts made with no shared part known (noted twice at most) */
static void save_log(void);

static uint8_t *gpu_version(const mach_msg_header_t *m, uint32_t ss, uint32_t rs, kcall *k) {
	const uint8_t *b = (const uint8_t *)m;
	char c[64];
	uint32_t cap;
	uint8_t *nb;
	if (k->id != 2865 || k->b != 0 || ss != 76 || !k->has_shape || k->shape[0] != 1 || k->shape[1] || k->shape[2] ||
	    k->shape[3] || k->shape[4] || k->shape[5] || g32(b + 40) != GPU_V3 || g32(b + 44))
		return NULL;
	conn_class(k->port, c);
	if (!strstr(c, "SGX") || conn_type(k->port) != 2 || !(nb = copy_msg(m, ss, rs, &cap))) return NULL;
	s32(nb + 40, GPU_V4);
	k->fix = "version";
	gpu_vtold++;
	note(2, "gpu version: iOS 3's driver says %u to %s's create_shared; told the kernel %u (iOS 4's)", GPU_V3, c, GPU_V4);
	save_log();
	return nb;
}

/* ---------- 0.1.31: the drawing context ---------- */

/* Then iOS 3's driver makes its drawing context: call 4 to the chip's part opened with type 0 (IMGSGXGLContext),
 * one 64-bit number in (0), nothing else in, 12 bytes out. iOS 4's own driver does it with call 4 to the shared
 * part (opened with type 2, where create_shared was made): no numbers, 80 bytes in, what it sends for an OpenGL ES 1
 * context (gpuprobe saw them: 6, 1, 0 x8, 0x4000, 0 x9), 12 bytes out. iOS 4's context takes 8 bytes in its call 4,
 * and says "inputCount count mismatch" to the rest. So the call is sent the iOS 4 way: a copy of the message to the
 * shared part, 148 bytes instead of 76 (numbers in 0, the 80 bytes, then the rest as iOS 3 sent it), or NULL if it
 * isn't that call or no shared part is known. The answer is the same in both (the 12 bytes out), so it goes to
 * iOS 3 as it is (to the same reply port: the message only goes to another part) */
static const uint32_t gpu_ctx4[20] = {6, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0x4000, 0, 0, 0, 0, 0, 0, 0, 0, 0};

static uint8_t *gpu_context(const mach_msg_header_t *m, uint32_t ss, uint32_t rs, uint32_t *nsz, kcall *k) {
	const uint8_t *b = (const uint8_t *)m;
	char c[64], sc[64];
	uint32_t cap, i;
	uint8_t *nb;
	mach_port_t sh = gpu_shared;
	if (k->id != 2865 || k->b != 4 || ss != 76 || !k->has_shape || k->shape[0] != 1 || k->shape[1] || k->shape[2] ||
	    k->shape[3] || k->shape[4] != 12 || k->shape[5] || g32(b + 40) || g32(b + 44))
		return NULL;
	conn_class(k->port, c);
	if (!strstr(c, "SGX") || conn_type(k->port) != 0) return NULL;
	conn_class(sh, sc);
	if (!sh || sh == k->port || !strstr(sc, "SGX") || conn_type(sh) != 2) {
		if (gpu_noshared++ < 2)
			note(2, "gpu context: iOS 3's driver makes its drawing context (%s type 0, call 4), but no shared part is known (create_shared, type 2): left alone", c);
		return NULL;
	}
	if (!(nb = copy_msg(m, ss, rs, &cap))) return NULL;
	if (cap < 148) { /* (copy_msg leaves 1024 bytes more) */
		free(nb);
		return NULL;
	}
	s32(nb + 36, 0);  /* no numbers in */
	s32(nb + 40, 80); /* 80 bytes in */
	for (i = 0; i < 20; i++) s32(nb + 44 + 4 * i, gpu_ctx4[i]);
	memcpy(nb + 124, b + 52, 24); /* out of line in (address, size), the counts out, out of line out: iOS 3's */
	((mach_msg_header_t *)nb)->msgh_size = *nsz = 148;
	((mach_msg_header_t *)nb)->msgh_remote_port = sh; /* to the shared part, as iOS 4's driver sends it */
	k->fix = "context";
	gpu_vtold++;
	note(2, "gpu context: iOS 3's driver makes its drawing context (%s type 0, call 4) with one number, 0; sent it to the shared part (%s type 2) with iOS 4's 80 bytes (OpenGL ES 1), as iOS 4's driver does", c, sc);
	save_log();
	return nb;
}

/* ---------- 0.1.69: the picture's memory (call 8) ---------- */

/* 0.1.68's test: iOS 3's driver makes a 16x16 picture's memory with call 8 to the chip's part: 28 bytes in (0, 16, 16,
 * 0, 0, 0, 1.0), 4 bytes out, and iOS 4's kernel says "bad argument" (e00002c2); glClear then stopped SpringBoard.
 * iOS 4's own driver (gpuprobe, 0.1.29, the same 16x16 picture) sends 156 bytes: the same 7 words (but its fourth is
 * 1), then 32 numbers: the picture's 4 corners (0,0) (0,1) (1,1) (1,0), each with 4 points a quarter dot around it
 * (1/64 for 16 dots: here 0.25/width and 0.25/height; gpuprobe also makes a 32x8 one now, to see if that's right).
 * So the call goes the iOS 4 way: iOS 3's 7 words as they are, then the 32 numbers; the answer (4 bytes, the
 * picture's number) is the same in both */
static int gpu_pic_n;
static volatile int gpu_testing; /* only while the helper's own test runs, for now (0.1.69) */

static uint8_t *gpu_picture(const mach_msg_header_t *m, uint32_t ss, uint32_t rs, uint32_t *nsz, kcall *k) {
	static const signed char corner[4][2] = {{0, 0}, {0, 1}, {1, 1}, {1, 0}}, around[4][2] = {{-1, -1}, {1, -1}, {-1, 1}, {1, 1}};
	const uint8_t *b = (const uint8_t *)m;
	char c[64];
	uint32_t cap, w, h, i, j, o;
	uint8_t *nb;
	float ax, ay;
	if (!gpu_testing || k->id != 2865 || k->b != 8 || ss != 96 || !k->has_shape || k->shape[0] || k->shape[1] != 28 || k->shape[2] ||
	    k->shape[3] || k->shape[4] != 4 || k->shape[5] || g32(b + 40) != 28)
		return NULL;
	conn_class(k->port, c);
	if (!strstr(c, "SGX")) return NULL;
	w = g32(b + 48), h = g32(b + 52);
	if (!w || !h || w > 4096 || h > 4096) return NULL;
	if (!(nb = copy_msg(m, ss, rs, &cap))) return NULL;
	if (cap < 224) {
		free(nb);
		return NULL;
	}
	ax = 0.25f / (float)w, ay = 0.25f / (float)h;
	s32(nb + 40, 156);           /* 156 bytes in */
	memcpy(nb + 44, b + 44, 28); /* iOS 3's 7 words */
	s32(nb + 56, 1);             /* (0.1.73) their fourth 1, as iOS 4's driver has it (0.1.72's gpuprobe: 1 for both sizes; iOS 3's: 0) */
	for (i = 0, o = 72; i < 4; i++)
		for (j = 0; j < 4; j++, o += 8) {
			float x = (float)corner[i][0] + (float)around[j][0] * ax, y = (float)corner[i][1] + (float)around[j][1] * ay;
			uint32_t xv, yv;
			memcpy(&xv, &x, 4), memcpy(&yv, &y, 4);
			s32(nb + o, xv), s32(nb + o + 4, yv);
		}
	memcpy(nb + 200, b + 72, 24); /* out of line in, the counts out, out of line out: iOS 3's */
	((mach_msg_header_t *)nb)->msgh_size = *nsz = 224;
	k->fix = "picture";
	if (gpu_pic_n++ < 6) {
		note(2, "gpu picture: iOS 3's driver makes a %ux%u picture's memory (%s, call 8) with 28 bytes (its fourth word %u); sent "
		     "iOS 4's way, 156 bytes with its corners and the fourth word 1 (0.1.73)", w, h, c, g32(b + 56));
		save_log();
	}
	return nb;
}

/* a list inside the message (a string at o) */
static uint8_t *conv_inline(const mach_msg_header_t *m, uint32_t ss, uint32_t rs, uint32_t o, const char *s, uint32_t c,
                            uint32_t *nsz, kcall *k) {
	char *x;
	size_t n;
	uint8_t *nb = NULL;
	uint32_t cap, sz;
	xml_sum(s, c, k->what, sizeof k->what);
	if (!strstr(s, "IOProviderClass") && !strstr(s, "IONameMatch")) return NULL;
	if (!(x = malloc(4096))) return NULL;
	if ((n = conv_xml(s, c, x, 4096)) > 512) note(0, "find %s: the list with the swaps is too long", k->what);
	else if (n && (nb = copy_msg(m, ss, rs, &cap)) && (sz = sput(nb, ss, cap, o, x, 512)))
		*nsz = ((mach_msg_header_t *)nb)->msgh_size = sz;
	else if (nb)
		free(nb), nb = NULL;
	free(x);
	return nb;
}

/* a list out of line (the first descriptor; its count word at cnt) */
static uint8_t *conv_ool(const mach_msg_header_t *m, uint32_t ss, uint32_t rs, uint32_t cnt, uint32_t *nsz, kcall *k) {
	const uint8_t *b = (const uint8_t *)m;
	const char *x = (const char *)(uintptr_t)g32(b + 28);
	uint32_t n = g32(b + 32), cap;
	uint8_t *nb;
	char *y;
	size_t l;
	k->ool = 1;
	if (b[39] != MACH_MSG_OOL_DESCRIPTOR || !x || !n || n != g32(b + cnt) || n > 262144) return NULL;
	xml_sum(x, n, k->what, sizeof k->what);
	if (b[36] /* the kernel would let it go */ || (!find(x, x + n, "IOProviderClass") && !find(x, x + n, "IONameMatch"))) return NULL;
	if (!(y = malloc(n + 1024))) return NULL;
	if (!(l = conv_xml(x, n, y, n + 1024)) || !(nb = copy_msg(m, ss, rs, &cap))) {
		free(y);
		return NULL;
	}
	s32(nb + 28, (uint32_t)(uintptr_t)y);
	s32(nb + 32, (uint32_t)l);
	s32(nb + cnt, (uint32_t)l);
	k->mem = y;
	*nsz = ss;
	return nb;
}

/* reads the message, and makes the copy to send instead (or NULL: it goes as it is) */
/* (0.1.36) the screen's light kept on. iOS 3's SpringBoard turns it on at its start and off (brightness 0) about 8
 * s later (its lock screen dims); then the light's power is off and nothing turns it on again (0.1.34's and 0.1.35's
 * sets said ok, it stayed 0). So a brightness-0 set of AppleARMBacklight is changed into the level iOS 3 set last
 * (100 if none), backlight-level 255 and FadePeriod 0, the way iOS 3 turns it on: the light stays on in iOS 3 */
static unsigned long lit_keep_v; /* the last level above 0 iOS 3 set */
#define DARK_LIT 20               /* (0.1.128) the light while the screen is dark: very low, never 0 (0 never came back) */
static volatile int dark;         /* (0.1.128) the power button turned the screen off */
/* (0.1.130) if SpringBoard gets stuck after a button (stw_stuck): how many buttons, how many ticks of its main thread */
static volatile unsigned btn_n, tick_n;
/* (0.1.129) iOS 3 set the light itself, on whatever thread: 1 off, 2 on again. The main thread does it (dark_asked) */
static volatile int dark_ask, ios_off;
static int lit_kept;              /* how many were kept on */

static unsigned long hex_num(const char *t, const char **end) {
	unsigned long v = 0;
	for (;; t++) {
		unsigned d = *t >= '0' && *t <= '9' ? (unsigned)(*t - '0') : *t >= 'a' && *t <= 'f' ? (unsigned)(*t - 'a' + 10) : *t >= 'A' && *t <= 'F' ? (unsigned)(*t - 'A' + 10) : 16u;
		if (d > 15 || v >> 24) break;
		v = v << 4 | d;
	}
	*end = t;
	return v;
}

/* the 2828 message m (its properties out of line, k->what their summary): a brightness-0 set of the light changed */
static uint8_t *lit_keep(const mach_msg_header_t *m, uint32_t ss, uint32_t rs, uint32_t *nsz, kcall *k) {
	const uint8_t *b = (const uint8_t *)m;
	const char *e;
	char c[128];
	unsigned long v, to;
	uint8_t *nb;
	char *x;
	uint32_t cap, n;
	if (!strcmp(k->what, "DisplayBrightnessFactor=0x0") || !strcmp(k->what, "DisplayBrightnessFactorPending=0x0")) {
		/* (0.1.40) iOS 3 telling the sensors and buttons the display is off: told it's on (0x1) instead */
		static int fac_kept;
		size_t kl = (size_t)(strchr(k->what, '=') - k->what);
		char key[40];
		if (b[36] || kl >= sizeof key) return NULL;
		memcpy(key, k->what, kl), key[kl] = 0;
		if (!(x = malloc(256))) return NULL;
		n = (uint32_t)fmt_(x, 256, "<dict><key>%s</key><integer size=\"32\">0x1</integer></dict>", key) + 1;
		if (n < 2 || n >= 256 || !(nb = copy_msg(m, ss, rs, &cap))) {
			free(x);
			return NULL;
		}
		s32(nb + 28, (uint32_t)(uintptr_t)x);
		s32(nb + 32, n);
		s32(nb + 48, n);
		*nsz = ss;
		free(k->mem);
		k->mem = x;
		if (fac_kept++ < 3) {
			cls(k->port, c);
			note(2, "screen: iOS 3 told %s the display is off (%s): told it's on instead (0.1.40)", c, k->what);
		}
		return nb;
	}
	if (strncmp(k->what, "brightness=0x", 13)) return NULL;
	cls(k->port, c);
	if (strcmp(c, "AppleARMBacklight")) return NULL;
	v = hex_num(k->what + 13, &e);
	if (e == k->what + 13 || (*e && *e != ',')) return NULL;
	if (v) {
		lit_keep_v = v;
		if (ios_off) ios_off = 0, dark_ask = 2; /* (0.1.129) */
		return NULL;
	}
	ios_off = 1, dark_ask = 1; /* (0.1.129) */
	to = dark ? DARK_LIT : lit_keep_v ? lit_keep_v : 100;
	if (b[36]) { /* (its memory let go by the send: left as it is) */
		note(2, "screen: iOS 3 turned its light off (%s): left as it is (its memory goes with it)", k->what);
		return NULL;
	}
	if (!(x = malloc(256))) return NULL;
	n = (uint32_t)fmt_(x, 256, "<dict><key>brightness</key><integer size=\"32\">0x%lx</integer><key>backlight-level</key><integer size=\"32\">0xff</integer><key>FadePeriod</key><integer size=\"32\">0x0</integer></dict>", to) + 1;
	if (n < 2 || n >= 256 || !(nb = copy_msg(m, ss, rs, &cap))) {
		free(x);
		return NULL;
	}
	s32(nb + 28, (uint32_t)(uintptr_t)x);
	s32(nb + 32, n);
	s32(nb + 48, n);
	*nsz = ss;
	free(k->mem);
	k->mem = x;
	if (lit_kept++ < 5) note(2, "screen: iOS 3 turned its light off (%s): kept on at %lu instead (0.1.36)", k->what, to);
	else if (lit_kept == 6) note(2, "screen: iOS 3 turned its light off again: kept on (not noted from now on)");
	save_log(); /* (0.1.129: the phone stopped after one) */
	return nb;
}

/* --- nosleep start --- */
/* (0.1.129) the phone must not sleep while the old iOS runs: 2.54's report has iOS 3 turning its light off, then the
 * phone stopped ("IOP watchdog panic"), most likely as it went to sleep. The kernel sleeps when nothing keeps it awake
 * and "System Idle Seconds" went by: SpringBoard sets that to 5 at its start. Three ways to stop it: that time made 30
 * days (idle_keep; not 0, so the kernel starts its timer again after a "no"), a "no" each time the kernel asks
 * (nosleep_th), and SpringBoard's own "sleep now" sent as a call the kernel hasn't (sleep_no) */
#define IDLE_LONG 2592000u
static uint8_t *idle_keep(const mach_msg_header_t *m, uint32_t ss, uint32_t rs, uint32_t *nsz, kcall *k) {
	const uint8_t *b = (const uint8_t *)m;
	const char *e;
	uint8_t *nb;
	uint32_t n, cap;
	char *x;
	if (strncmp(k->what, "SystemIdleSeconds=0x", 20)) return NULL;
	(void)hex_num(k->what + 20, &e);
	if (e == k->what + 20 || *e) return NULL; /* (only that, alone) */
	if (b[36] || !(x = malloc(256))) {
		note(2, "screen: sleep: %s left as it is (0.1.129)", k->what);
		return NULL;
	}
	n = (uint32_t)fmt_(x, 256, "<dict><key>System Idle Seconds</key><integer size=\"32\">0x%lx</integer></dict>", (unsigned long)IDLE_LONG) + 1;
	if (n < 2 || n >= 256 || !(nb = copy_msg(m, ss, rs, &cap))) {
		free(x);
		return NULL;
	}
	note(2, "screen: sleep: iOS 3 wanted the phone to sleep when idle (%s): made 30 days (0.1.129)", k->what);
	s32(nb + 28, (uint32_t)(uintptr_t)x);
	s32(nb + 32, n);
	s32(nb + 48, n);
	*nsz = ss;
	free(k->mem);
	k->mem = x;
	return nb;
}
/* call 2 to IOPMrootDomain is "sleep now": sent as call 64, which it hasn't (it says "bad argument") */
static uint8_t *sleep_no(const mach_msg_header_t *m, uint32_t ss, uint32_t rs, kcall *k) {
	static int said;
	char c[64];
	uint32_t cap;
	uint8_t *nb;
	if (k->b != 2) return NULL;
	conn_class(k->port, c);
	if (strcmp(c, "IOPMrootDomain") || !(nb = copy_msg(m, ss, rs, &cap))) return NULL;
	s32(nb + 32, 64);
	if (said++ < 5) note(2, "screen: sleep: iOS 3 said \"sleep now\" (%d): not sent (0.1.129)", said), save_log();
	return nb;
}
/* --- nosleep end --- */

static uint8_t *k_req(const mach_msg_header_t *m, uint32_t ss, uint32_t rs, uint32_t *nsz, uint32_t *rcv, kcall *k) {
	const uint8_t *b = (const uint8_t *)m;
	uint8_t *nb = NULL;
	int cx = (m->msgh_bits & MACH_MSGH_BITS_COMPLEX) != 0;
	uint32_t o, c, cap, n;
	const char *s;
	char g[512];
	switch (k->id) {
	case 2801: /* is it a ... */
	case 2860: /* the class above ... */
		if (cx || !sget(b, ss, 32, 128, &s, &c)) break;
		if (class_swap(s, g) && (nb = copy_msg(m, ss, rs, &cap))) {
			if ((n = sput(nb, ss, cap, 32, g, 128))) *nsz = ((mach_msg_header_t *)nb)->msgh_size = n;
			else free(nb), nb = NULL;
		}
		break;
	case 2804: /* find */
	case 2844: /* does it match */
		if (!cx && sget(b, ss, 32, 512, &s, &c)) nb = conv_inline(m, ss, rs, 32, s, c, nsz, k);
		break;
	case 2849: /* watch (a port for the news, then the kind, then the list) */
		if (cx && ss >= 48 && g32(b + 24) == 1 && (o = sget(b, ss, 48, 128, &s, &c))) {
			cpy(k->type, sizeof k->type, s);
			if (sget(b, ss, o, 512, &s, &c)) nb = conv_inline(m, ss, rs, o, s, c, nsz, k);
		}
		break;
	case 2857: /* find, a long list */
	case 2858: /* does it match, a long list */
		if (cx && ss >= 52 && g32(b + 24) == 1) nb = conv_ool(m, ss, rs, 48, nsz, k);
		break;
	case 2859: /* watch, a long list (the list, the port, then the kind and the list's count) */
		if (cx && ss >= 64 && g32(b + 24) == 2 && (o = sget(b, ss, 60, 128, &s, &c)) && ss - o >= 4) {
			cpy(k->type, sizeof k->type, s);
			nb = conv_ool(m, ss, rs, o, nsz, k);
		}
		break;
	case 2809: /* a path */
		if (cx || !sget(b, ss, 32, 512, &s, &c)) break;
		cpy(k->what, sizeof k->what, s);
		if (conv_path(s, g) && (nb = copy_msg(m, ss, rs, &cap))) {
			if ((n = sput(nb, ss, cap, 32, g, 512))) {
				*nsz = ((mach_msg_header_t *)nb)->msgh_size = n;
				note(0, "path %s isn't on this phone: gave it %s", k->what, g);
			} else
				free(nb), nb = NULL;
		}
		break;
	case 2805: /* a property */
	case 2812: /* a property's bytes */
		if (!cx && sget(b, ss, 32, 128, &s, &c)) cpy(k->what, sizeof k->what, s);
		break;
	case 2828: /* properties set (0.1.34: noted with what's in them; iOS 3 sets the screen's light this way) */
		if (cx && ss >= 52 && g32(b + 24) == 1 && b[39] == MACH_MSG_OOL_DESCRIPTOR && g32(b + 28) && (n = g32(b + 32)) && n <= 65536) {
			xml_sum((const char *)(uintptr_t)g32(b + 28), n, k->what, sizeof k->what);
			if (g32(b + 48) == n && !(nb = lit_keep(m, ss, rs, nsz, k))) nb = idle_keep(m, ss, rs, nsz, k); /* (0.1.36, 0.1.129) */
		}
		break;
	case 2855: /* a property, up or down the tree (a plane, then the name) */
		if (!cx && (o = sget(b, ss, 32, 128, &s, &c)) && sget(b, ss, o, 128, &s, &c)) cpy(k->what, sizeof k->what, s);
		break;
	case 2815: /* open (the old way) */
	case 2819: /* map */
	case 2863: /* map */
		if (cx && ss >= 52 && g32(b + 24) == 1) k->a = g32(b + 48);
		break;
	case 2862: /* open (the task's port, the properties out of line; then the type) */
		if (cx && ss >= 64 && g32(b + 24) == 2) {
			k->a = g32(b + 60);
			if (b[51] == MACH_MSG_OOL_DESCRIPTOR) gpu_props(k, (const char *)(uintptr_t)g32(b + 40), g32(b + 44));
		}
		break;
	case 2822: case 2823: case 2824: case 2825: case 2865: /* calls */
		if (cx || ss < 36) break;
		k->b = g32(b + 32), k->sel = 1;
		if (k->id == 2865) {
			new_shape(k, b, ss);
			if (!(nb = gpu_version(m, ss, rs, k))) nb = gpu_context(m, ss, rs, nsz, k);
			if (!nb) nb = gpu_picture(m, ss, rs, nsz, k); /* (0.1.69) */
		} else
			old_shape(k, b, ss);
		if (!nb && (nb = sleep_no(m, ss, rs, k))) *nsz = ss; /* (0.1.129) */
		break;
	case 2845: case 2846: case 2847: case 2848: case 2866: /* calls answered later (a port, the reference, the number) */
		if (cx && ss >= 52 && g32(b + 24) == 1 && (c = g32(b + 48)) <= 8) {
			o = 52 + c * (k->id == 2866 ? 8u : 4u);
			if (ss >= o + 4) k->b = g32(b + o), k->sel = 1;
		}
		break;
	case 2856: /* get-state: iOS 4's answer is longer than iOS 3's IOKit has room for */
		if (!cx && rs < 64 && (nb = copy_msg(m, ss, rs, &cap))) *rcv = 128, k->big = 1;
		break;
	case 2867: /* get-registry-entry-id: 2871 in iOS 4 (2867 is something else there) */
		if (!cx && ss == 24 && (nb = copy_msg(m, ss, rs, &cap))) ((mach_msg_header_t *)nb)->msgh_id = 2871;
		break;
	}
	return nb;
}

/* the smallest trailer after a message of size at, if it fits */
static void trailer(mach_msg_header_t *h, uint32_t at, uint32_t rs) {
	if (at + 8 <= rs) {
		s32((uint8_t *)h + at, 0);
		s32((uint8_t *)h + at + 4, 8);
	}
}

/* the answer, from the copy sent to where the caller wants it */
static void back(const uint8_t *nb, mach_msg_header_t *dst, uint32_t rs, const kcall *k) {
	const mach_msg_header_t *h = (const mach_msg_header_t *)nb;
	uint32_t n = h->msgh_size + 8;
	if (k->big && h->msgh_size == 56 && !(h->msgh_bits & MACH_MSGH_BITS_COMPLEX) && !g32(nb + 32) && rs >= 44) {
		memcpy(dst, nb, 44); /* the state only: no busy state and time */
		dst->msgh_size = 44;
		trailer(dst, 44, rs);
		note(0, "get-state: told it the iOS 3 way");
		return;
	}
	if (n > rs) n = rs;
	memcpy(dst, nb, n);
}

/* 1 the first time h is seen (to do slow things once) */
static int first_time(uint32_t h) {
	static uint32_t done[1024];
	static int n;
	int i, r = 0;
	if (!h) h = 1;
	pthread_mutex_lock(&lk);
	for (i = (int)(h & 1023); done[i] && done[i] != h; i = (i + 1) & 1023)
		;
	if (!done[i] && n < 900) done[i] = h, n++, r = 1;
	pthread_mutex_unlock(&lk);
	return r;
}

static uint32_t hash(const char *s, uint32_t h) {
	for (h = h * 16777619u ^ 2166136261u; *s; s++) h = (h ^ (unsigned char)*s) * 16777619u;
	return h;
}

/* what a find found: how many, and the first 3; then back to the start for the caller */
static void find_note(const kcall *k, io_iterator_t it) {
	char some[200] = "", c[128];
	io_object_t o;
	int n = 0;
	size_t l = 0;
	while (n < 64 && (o = IOIteratorNext(it))) {
		if (n < 3 && !IOObjectGetClass(o, c) && l + strlen(c) + 2 < sizeof some) {
			some[l] = l ? ',' : ' ';
			l++;
			strcpy(some + l, c);
			l += strlen(c);
		}
		n++;
		IOObjectRelease(o);
	}
	IOIteratorReset(it);
	note(0, "find %s%s: %d%s", k->what, k->ool ? " (long)" : "", n, some);
}

/* a call: its part, number, sizes (in numbers/bytes, out numbers/bytes, +out of line), result, what it got if
 * that isn't what it asked for, and where it was called from */
static void call_note(const kcall *k, const uint8_t *b, uint32_t sz, kern_return_t r) {
	char c[64], t[300];
	uint32_t gn = 0, gb = 0, n;
	size_t l;
	int i;
	conn_class(k->port, c);
	l = fmt_(t, sizeof t, "call %s %u", c, k->b);
	if (k->has_shape) {
		l += fmt_(t + l, sizeof t - l, " in %u/%u", k->shape[0], k->shape[1]);
		if (k->shape[2]) l += fmt_(t + l, sizeof t - l, "+%u", k->shape[2]);
		l += fmt_(t + l, sizeof t - l, " out %u/%u", k->shape[3], k->shape[4]);
		if (k->shape[5]) l += fmt_(t + l, sizeof t - l, "+%u", k->shape[5]);
	}
	else if (k->shape_err) l += fmt_(t + l, sizeof t - l, " (sizes? %d, %u bytes)", k->shape_err, k->ss);
	if (r) l += fmt_(t + l, sizeof t - l, ": error %x", (unsigned)r);
	else {
		l += fmt_(t + l, sizeof t - l, ": ok");
		if (k->has_shape && sz >= 40) { /* what the answer has (2865: the numbers out first, 8 bytes each, then the bytes) */
			int known = 1;
			n = g32(b + 36);
			if (k->id == 2865) {
				if (n <= 16 && sz >= 44 + 8 * n && g32(b + 40 + 8 * n) <= 4096) gn = n, gb = g32(b + 40 + 8 * n);
				else known = 0;
			} else if (k->id == 2822) gn = n;
			else if (k->id == 2823 || k->id == 2825) gb = n;
			if (known && k->id != 2824 && (gn != k->shape[3] || gb != k->shape[4]))
				l += fmt_(t + l, sizeof t - l, " got %u/%u", gn, gb);
		}
	}
	for (i = 0; i < k->nfrom; i++) l += fmt_(t + l, sizeof t - l, i ? " 0x%x" : " from 0x%x", k->from[i]);
	note(0, "%s", t);
}

static int callers(uint32_t *out, int max);
static int fake_model; /* SpringBoard and mediaserverd: they're told the 3GS's model, not the iPhone 4's */
static int set_notes;  /* (0.1.34) properties set, noted */
static int lit_notes;  /* (0.1.35) the light's sets after those: noted too, 40 more */

/* an answer with the phone's own properties (IOPlatformExpertDevice: compatible, model ...): the iPhone 4's names
 * in it made the 3GS's (fake_model), noted with where it was asked from. 1 if it was changed */
static int model_reply(const kcall *k, uint8_t *b, uint32_t sz, int cx) {
	char c[128];
	uint32_t f[8], cnt;
	uint8_t *x = NULL;
	int n, nf;
	if (k->id == 2812) { /* the bytes, in the answer */
		if (cx || sz < 40 || (cnt = g32(b + 36)) > sz - 40 || !fake_bytes(b + 40, cnt, 1)) return 0;
	} else { /* XML, out of line */
		if (!cx || sz < 52 || g32(b + 24) != 1 || b[39] != MACH_MSG_OOL_DESCRIPTOR || !(x = (uint8_t *)(uintptr_t)g32(b + 28)) ||
		    !(cnt = g32(b + 32)) || cnt > (1u << 20) || !fake_xml((char *)x, cnt, 1))
			return 0;
	}
	cls(k->port, c); /* (only when a name is in it: one more kernel call) */
	if (strcmp(c, "IOPlatformExpertDevice")) return 0;
	n = x ? fake_xml((char *)x, cnt, 0) : fake_bytes(b + 40, cnt, 0);
	if (!n) return 0;
	nf = callers(f, 8);
	if (k->id == 2811) note_from(f, nf, "properties of %s: told it the 3GS's model (%d)", c, n);
	else note_from(f, nf, "property %s of %s: told it the 3GS's model (%d)", k->what, c, n);
	return 1;
}

/* a name (get-name, get-name-in-plane): the phone's own entry (IOPlatformExpertDevice) is named after its model */
static void model_name(const kcall *k, uint8_t *b, uint32_t sz) {
	const char *s;
	char c[128];
	uint32_t n, f[4];
	int nf;
	if (!sget(b, sz, 36, 128, &s, &n) || !fake_bytes((uint8_t *)(uintptr_t)s, n, 1)) return;
	cls(k->port, c);
	if (strcmp(c, "IOPlatformExpertDevice") || !fake_bytes((uint8_t *)(uintptr_t)s, n, 0)) return;
	nf = callers(f, 4);
	note_from(f, nf, "name of %s: told it %s", c, s);
}

/* the answer: notes, and changed back where iOS 3 must see what it asked for */
static void k_rep(mach_msg_header_t *dst, uint32_t rs, mach_msg_return_t r, const kcall *k) {
	uint8_t *b = (uint8_t *)dst;
	uint32_t sz, rc = 0, res, n, f[4];
	int cx, nf, g;
	char c[128], a[128];
	const char *s;
	if (r != MACH_MSG_SUCCESS) {
		nf = callers(f, 4);
		note_from(f, nf, "kernel call %d %s: mach_msg error %x", k->id, kname(k->id), (unsigned)r);
		if (k->fix) note(2, "gpu %s: no answer (mach_msg error %x)", k->fix, (unsigned)r);
		return;
	}
	sz = dst->msgh_size;
	if (sz < 24 || sz > rs) return;
	cx = (dst->msgh_bits & MACH_MSGH_BITS_COMPLEX) != 0;
	if (k->id == 2867 && dst->msgh_id == 2971) dst->msgh_id = 2967;
	if (dst->msgh_id != k->id + 100) {
		note(0, "kernel call %d %s: answer %d", k->id, kname(k->id), (int)dst->msgh_id);
		return;
	}
	if (!cx && sz >= 36) rc = g32(b + 32);
	if ((k->id == 2810 || k->id == 2843) && fake_model && !rc && !cx) model_name(k, b, sz);
	res = rc; /* the result, where the answer has its own (complex answers) */
	if (cx && sz >= 52 && (k->id == 2857 || k->id == 2859 || k->id == 2862)) res = g32(b + 48);
	switch (k->id) {
	case 2800: /* get-class: the class iOS 3 asked for, for one it was given instead */
		if (!rc && !cx && sget(b, sz, 36, 128, &s, &n) && sw_back(s, a) && rs >= 8) {
			cpy(c, sizeof c, s);
			if ((n = sput(b, sz, rs - 8, 36, a, 128))) {
				dst->msgh_size = n;
				trailer(dst, n, rs);
				note(0, "class of %s: told it's %s", c, a);
			}
		}
		break;
	case 2804:
	case 2857:
		if (cx && !res && sz >= 40 && g32(b + 28)) find_note(k, g32(b + 28));
		else note(0, "find %s%s: error %x", k->what, k->ool ? " (long)" : "", (unsigned)res);
		break;
	case 2849:
	case 2859:
		if (res) note(0, "watch %s %s: error %x", k->type, k->what, (unsigned)res);
		else note(0, "watch %s %s", k->type, k->what);
		break;
	case 2809:
		if (cx && sz >= 40) {
			cls(g32(b + 28), c);
			note(0, "path %s: %s", k->what, c);
		} else
			note(0, "path %s: none (%x)", k->what, (unsigned)rc);
		break;
	case 2805:
	case 2811:
	case 2812:
	case 2855:
		if (fake_model && !rc && model_reply(k, b, sz, cx)) break;
		if (k->id != 2811 && first_time(hash(k->what, (uint32_t)k->id ^ k->port))) {
			cls(k->port, c);
			nf = callers(f, 3);
			if (rc) note_from(f, nf, "property %s of %s: none (%x)", k->what, c, (unsigned)rc);
			else note_from(f, nf, "property %s of %s", k->what, c);
		}
		break;
	case 2828: /* (0.1.34) properties set: the first 40 */
		if (!rc && !cx && sz >= 40) rc = g32(b + 36); /* (its own result) */
		cls(k->port, c);
		if (set_notes < 40 || (!strcmp(c, "AppleARMBacklight") && lit_notes < 40)) {
			if (set_notes < 40) set_notes++;
			else lit_notes++;
			nf = callers(f, 3);
			note_from(f, nf, "set properties of %s: %s: %s%x", c, k->what[0] ? k->what : "?", rc ? "error " : "ok ", (unsigned)rc);
		}
		break;
	case 2815:
	case 2862:
		cls(k->port, c);
		if (!res && cx && sz >= 40) remember(g32(b + 28), c, k->a);
		if (res) note(0, "open %s type %u: error %x", c, k->a, (unsigned)res);
		else note(0, "open %s type %u: ok", c, k->a);
#if IOS2
		/* (0.1.118) iOS 2's QuartzCore opens the screen too, but has nothing to draw with (no MBX, no SGX driver for it):
		 * the helper draws it all the same */
		g = part_kind(c);
#else
		/* (0.1.133: not in an app, whose window server is SpringBoard; nor opened with type 1: that's GSHeartbeat, the
		 * animations' clock, which only listens to the screen's refresh) */
		if ((g = part_kind(c)) == 3 && !res && !scr_self && !scr_is_app && k->a != 1) fb_open = 1; /* (0.1.32: then the helper doesn't draw it) */
#endif
		if (g && *gpu_left(g) > 0) { /* the graphics chip (0.1.29), the picture memory, the screen (0.1.32): what it was opened with */
			(*gpu_left(g))--;
			note(2, "gpu open %s type %u (%d): %s; properties: %s", c, k->a, k->id, res ? "error" : "ok",
			     k->id == 2862 && k->what[0] ? k->what : "none");
		}
		break;
	case 2819:
	case 2863:
		called("map", k->port, k->a, (kern_return_t)rc);
		if (!rc && !cx) map_note(k, b, sz);
		break;
	default:
		if (k->fix) {
			if (!rc && !strcmp(k->fix, "version")) gpu_shared = k->port; /* (0.1.31.1) the shared part: the context call goes there */
			note(2, "gpu %s: the kernel's answer: %s%x", k->fix, rc ? "error " : "ok ", (unsigned)rc);
			save_log();
		}
#if IOS2
		if (k->id == 2865 && k->b == 9) vs_calls++;
#endif
		if (k->sel) call_note(k, b, sz, (kern_return_t)rc);
		else if (rc && !(k->id == 2802 && rc == 0xe00002c0u)) { /* (iterator-next's no-more isn't an error) */
			nf = callers(f, 4);
			note_from(f, nf, "kernel call %d %s: error %x", k->id, kname(k->id), (unsigned)rc);
		}
	}
}

/* mach_msg as libSystem has it, but straight to the kernel: used once mach_msg itself jumps here */
static mach_msg_return_t own_msg(mach_msg_header_t *m, mach_msg_option_t o, mach_msg_size_t ss, mach_msg_size_t rs,
                                 mach_port_name_t rn, mach_msg_timeout_t to, mach_port_name_t nt) {
	const mach_msg_option_t lib = MACH_SEND_INTERRUPT | MACH_RCV_INTERRUPT; /* libSystem's own options */
	mach_msg_return_t r = mach_msg_trap(m, o & ~lib, ss, rs, rn, to, nt);
	if (r == MACH_MSG_SUCCESS) return r;
	if (!(o & MACH_SEND_INTERRUPT))
		while (r == MACH_SEND_INTERRUPTED) r = mach_msg_trap(m, o & ~lib, ss, rs, rn, to, nt);
	if (!(o & MACH_RCV_INTERRUPT))
		while (r == MACH_RCV_INTERRUPTED) r = mach_msg_trap(m, o & ~(lib | MACH_SEND_MSG), 0, rs, rn, to, nt);
	return r;
}

static mach_msg_return_t (*volatile real_msg)(mach_msg_header_t *, mach_msg_option_t, mach_msg_size_t, mach_msg_size_t,
                                              mach_port_name_t, mach_msg_timeout_t, mach_port_name_t) = mach_msg;

/* this library's code, and IOKit's: a call's callers are looked for outside them */
static uintptr_t self_lo, self_hi, iokit_lo, iokit_hi;

/* the code (__TEXT) of the image whose header is at h */
static void text_range(const struct mach_header *h, uintptr_t *lo, uintptr_t *hi) {
	const struct load_command *lc;
	uint32_t i;
	if (!h || h->magic != MH_MAGIC || h->ncmds > 400) return;
	for (i = 0, lc = (const struct load_command *)(h + 1); i < h->ncmds; i++, lc = (const void *)((const char *)lc + lc->cmdsize)) {
		if (lc->cmdsize < 8) return;
		if (lc->cmd == LC_SEGMENT && !strncmp(((const struct segment_command *)lc)->segname, "__TEXT", 16)) {
			*lo = (uintptr_t)h;
			*hi = (uintptr_t)h + ((const struct segment_command *)lc)->vmsize;
			return;
		}
	}
}

/* the return addresses up this thread's stack (frames: the caller's frame pointer, then the return address),
 * the first max outside this library and IOKit. Only inside the thread's stack */
static int callers(uint32_t *out, int max) {
	pthread_t me = pthread_self();
	uintptr_t top, size, f = (uintptr_t)__builtin_frame_address(0), ret, up;
	int n = 0, i;
#ifdef __APPLE__
	if (!pthread_get_stackaddr_np || !pthread_get_stacksize_np) return 0;
#endif
	top = (uintptr_t)pthread_get_stackaddr_np(me), size = (uintptr_t)pthread_get_stacksize_np(me);
	if (top < size) return 0;
	for (i = 0; i < 24 && n < max; i++) {
		if (f < top - size || f + 2 * sizeof(uintptr_t) > top || (f & 3)) break;
		up = ((const uintptr_t *)f)[0];
		ret = ((const uintptr_t *)f)[1];
		if (ret > 4096 && (ret < self_lo || ret >= self_hi) && (ret < iokit_lo || ret >= iokit_hi)) out[n++] = (uint32_t)ret;
		if (up <= f) break; /* the frames go up the stack */
		f = up;
	}
	return n;
}

/* (0.1.38) the last IOKit messages of this program (kept the way they went, before the kernel's answer is looked
 * at): when the light's power goes off, the ones of the seconds before are noted (kring_dump), to see what turned it
 * off. A race between threads can lose one; it only notes */
#define KRING 128
static struct {
	long t;
	int id, sel;
	mach_port_t port;
	uint32_t b;
	mach_msg_return_t r;
	char what[48];
	uint32_t from[3]; /* (0.1.39) who sent it */
	int nfrom;
} kring[KRING];
static unsigned kring_n;

static void kring_add(const kcall *k, mach_msg_return_t r) {
	unsigned i = kring_n++ % KRING;
	kring[i].t = (long)(time(NULL) - t0);
	kring[i].id = k->id, kring[i].sel = k->sel, kring[i].port = k->port, kring[i].b = k->b, kring[i].r = r;
	cpy(kring[i].what, sizeof kring[i].what, k->what);
	memcpy(kring[i].from, k->from, sizeof kring[i].from), kring[i].nfrom = k->nfrom;
}

/* (0.1.39) a return address as "library: function+0x.." (names only) */
static void addr_name(uint32_t a, char *out, size_t cap) {
	Dl_info d;
	const char *l, *s;
	memset(&d, 0, sizeof d);
	if (!dladdr((const void *)(uintptr_t)a, &d) || !d.dli_fname) {
		fmt_(out, cap, "0x%x", a);
		return;
	}
	l = strrchr(d.dli_fname, '/'), l = l ? l + 1 : d.dli_fname;
	s = d.dli_sname ? d.dli_sname : "?";
	fmt_(out, cap, "%s: %s+0x%lx", l, s, (unsigned long)(a - (uint32_t)(uintptr_t)(d.dli_saddr ? d.dli_saddr : d.dli_fbase)));
}

/* the ones from `from` (seconds, as notes have them) on, oldest first, with the class each went to */
static void kring_dump(long from) {
	unsigned n = kring_n, i = n > 60 ? n - 60 : 0, shown = 0; /* (the newest 60 at most) */
	char c[128];
	for (; i < n; i++) {
		unsigned j = i % KRING;
		if (kring[j].t < from) continue;
		conn_class(kring[j].port, c);
		if (!strcmp(c, "?")) cls(kring[j].port, c);
		if (kring[j].sel) {
			char f[3][96];
			int q;
			for (q = 0; q < 3; q++) strcpy(f[q], "-");
			for (q = 0; q < kring[j].nfrom && q < 3; q++) addr_name(kring[j].from[q], f[q], sizeof f[q]);
			note(2, "screen: IOKit at %ld: %d %s to %s, call %u: %x (from %s / %s / %s)", kring[j].t, kring[j].id, kname(kring[j].id), c, kring[j].b, (unsigned)kring[j].r, f[0], f[1], f[2]);
		}
		else note(2, "screen: IOKit at %ld: %d %s to %s%s%s: %x", kring[j].t, kring[j].id, kname(kring[j].id), c, kring[j].what[0] ? ": " : "", kring[j].what, (unsigned)kring[j].r);
		shown++;
	}
	if (!shown) note(2, "screen: IOKit: none of this program's from %ld on", from);
}

#if IOS2
/* (0.1.114) iOS 2: a program's mach_task_self() is the memory translator's port, not a task, so the kernel says "bad
 * argument" (e00002c2) to IOKit opens and maps that pass it (the touch screen's open failed so, and SpringBoard waited for
 * ever). The translator gives the program its real task port once; it goes in their place. */
#define VMX_SELF 0x7473
extern mach_port_t mach_reply_port(void);
static mach_port_t task_real;
static volatile int task_asked;
static mach_port_t real_task(void) {
	union {
		struct { mach_msg_header_t h; NDR_record_t ndr; } q;
		struct { mach_msg_header_t h; mach_msg_body_t b; mach_msg_port_descriptor_t p; uint8_t t[64]; } a;
	} u; /* (one buffer: the answer comes back where the question was) */
	mach_port_t rp;
	mach_msg_return_t r;
	if (task_asked) return task_real;
	task_asked = 1;
	if (!(rp = mach_reply_port())) return MACH_PORT_NULL;
	memset(&u, 0, sizeof u);
	u.q.h.msgh_bits = MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, MACH_MSG_TYPE_MAKE_SEND_ONCE);
	u.q.h.msgh_size = sizeof u.q;
	u.q.h.msgh_remote_port = mach_task_self();
	u.q.h.msgh_local_port = rp;
	u.q.h.msgh_id = VMX_SELF;
	u.q.ndr = NDR_record;
	r = real_msg(&u.q.h, MACH_SEND_MSG | MACH_RCV_MSG | MACH_SEND_TIMEOUT | MACH_RCV_TIMEOUT, sizeof u.q, sizeof u, rp, 3000, MACH_PORT_NULL);
	if (r == MACH_MSG_SUCCESS && (u.a.h.msgh_bits & MACH_MSGH_BITS_COMPLEX) && u.a.h.msgh_id == VMX_SELF + 100 && u.a.b.msgh_descriptor_count == 1 &&
	    u.a.p.type == MACH_MSG_PORT_DESCRIPTOR && u.a.p.name && u.a.p.name != mach_task_self()) {
		task_real = u.a.p.name;
		note(0, "own task port: the real one, from the translator (0.1.114)");
	} else {
		if (r == MACH_MSG_SUCCESS) mach_msg_destroy(&u.a.h);
		note(0, "own task port: none from the translator (%x) (0.1.114)", (unsigned)r);
	}
	(void)mach_port_mod_refs(mach_task_self(), rp, MACH_PORT_RIGHT_RECEIVE, -1);
	return task_real;
}

/* open, map, unmap: the task port first; if it's mach_task_self(), the real one in a copy */
static uint8_t *own_task(const mach_msg_header_t *m, uint32_t ss, uint32_t rs, uint32_t *nsz, const kcall *k) {
	static int told;
	const uint8_t *b = (const uint8_t *)m;
	uint8_t *nb;
	uint32_t cap;
	mach_port_t t;
	if (k->id != 2815 && k->id != 2819 && k->id != 2820 && k->id != 2862 && k->id != 2863 && k->id != 2864) return NULL;
	if (!(m->msgh_bits & MACH_MSGH_BITS_COMPLEX) || ss < 40 || !g32(b + 24) || b[39] != MACH_MSG_PORT_DESCRIPTOR ||
	    g32(b + 28) != mach_task_self())
		return NULL;
	if (!(t = real_task()) || !(nb = copy_msg(m, ss, rs, &cap))) return NULL;
	s32(nb + 28, t);
	nb[38] = MACH_MSG_TYPE_COPY_SEND;
	*nsz = ss;
	if (told < 6) told++, note(0, "kernel call %d %s: given the real task port (0.1.114)", k->id, kname(k->id));
	return nb;
}
#endif

/* an IOKit message on its way to the kernel; dst: where the answer goes */
static mach_msg_return_t kmsg(mach_msg_header_t *m, mach_msg_option_t o, mach_msg_size_t ss, mach_msg_size_t rs,
                              mach_port_name_t rn, mach_msg_timeout_t to, mach_port_name_t nt, mach_msg_header_t *dst,
                              mach_msg_size_t rl) {
	kcall k;
	uint8_t *nb;
	uint32_t nsz = ss, rcv = rs;
	mach_msg_return_t r;
	mach_port_t dest;
	int b = enter(), rv = (o & MACH_RCV_MSG) != 0;
	mig_seen = 1;
	if (testing || ss < 24) {
		r = dst == m ? real_msg(m, o, ss, rs, rn, to, nt) : mach_msg_overwrite(m, o, ss, rs, rn, to, nt, dst, rl);
		leave(b);
		return r;
	}
	memset(&k, 0, sizeof k);
	k.id = m->msgh_id;
	k.port = m->msgh_remote_port;
	k.ss = ss;
	nb = k_req(m, ss, rs, &nsz, &rcv, &k);
#if IOS2
	if (!nb) nb = own_task(m, ss, rs, &nsz, &k); /* (0.1.114) */
#endif
	dest = nb ? ((mach_msg_header_t *)nb)->msgh_remote_port : k.port; /* (a call the converter sent elsewhere: there) */
	if (k.sel) {
		char gc[64], lb[80], w[120];
		int g, row, ti;
		k.nfrom = callers(k.from, 3);
		g = gpu_conn(dest, gc), ti = k.b < 64 ? (int)k.b : 64;
		row = g == 1 ? conn_type(dest) != 0 : g; /* (0.1.32: the chip's drawing contexts, type 0, on their own) */
		if (g && gpu_times[row][ti] < (g == 1 && k.b == 4 ? 6 : 2)) { /* the message, before the answer takes its place */
			gpu_times[row][ti]++;
			k.gpu = g;
			gpu_label(dest, gc, lb, sizeof lb);
			fmt_(w, sizeof w, "call %s %u [%d]", lb, k.b, k.id);
			gpu_words(w, nb ? nb : (const uint8_t *)m, nb ? nsz : ss, gpu_left(g));
			if (gpu_vtold) save_log(); /* (0.1.30: on the disk before the kernel gets it) */
		}
	}
	if (nb) {
		r = real_msg((mach_msg_header_t *)nb, o, nsz, rv ? rcv : 0, rn, to, nt);
		if (rv && r == MACH_MSG_SUCCESS) back(nb, dst, rs, &k);
		free(nb);
	} else
		r = dst == m ? real_msg(m, o, ss, rs, rn, to, nt) : mach_msg_overwrite(m, o, ss, rs, rn, to, nt, dst, rl);
	if (k.gpu && rv) {
		char gc[64], lb[80], w[120];
		conn_class(dest, gc);
		gpu_label(dest, gc, lb, sizeof lb);
		fmt_(w, sizeof w, "answer %s %u", lb, k.b);
		if (r == MACH_MSG_SUCCESS && dst->msgh_size >= 24 && dst->msgh_size <= rs) gpu_words(w, (const uint8_t *)dst, dst->msgh_size, gpu_left(k.gpu));
		else note(2, "gpu %s: mach_msg error %x", w, (unsigned)r);
	}
	free(k.mem);
	kring_add(&k, r); /* (0.1.38) */
	if (rv) k_rep(dst, rs, r, &k);
	else if (r) note(0, "kernel call %d %s: mach_msg error %x", k.id, kname(k.id), (unsigned)r);
	leave(b);
	return r;
}

static mach_msg_return_t t_mach_msg(mach_msg_header_t *m, mach_msg_option_t o, mach_msg_size_t ss, mach_msg_size_t rs,
                                    mach_port_name_t rn, mach_msg_timeout_t to, mach_port_name_t nt) {
	if (tr_on && pthread_self() == tr_th) tr_msg(m, o);
	if (!ready || !(o & MACH_SEND_MSG) || !m || (uint32_t)m->msgh_id - 2800u >= 100u || busy())
		return real_msg(m, o, ss, rs, rn, to, nt);
	return kmsg(m, o, ss, rs, rn, to, nt, m, 0);
}

static mach_msg_return_t t_mach_msg_overwrite(mach_msg_header_t *m, mach_msg_option_t o, mach_msg_size_t ss, mach_msg_size_t rs,
                                              mach_port_name_t rn, mach_msg_timeout_t to, mach_port_name_t nt,
                                              mach_msg_header_t *rm, mach_msg_size_t rl) {
	if (tr_on && pthread_self() == tr_th) tr_msg(m, o);
	if (!ready || !(o & MACH_SEND_MSG) || !m || (uint32_t)m->msgh_id - 2800u >= 100u || busy())
		return mach_msg_overwrite(m, o, ss, rs, rn, to, nt, rm, rl);
	return kmsg(m, o, ss, rs, rn, to, nt, rm ? rm : m, rl);
}

/* ---------- making IOKit's messages come here ---------- */

static const struct mach_header *self_hdr; /* this library: its own calls stay as they are */
static volatile int n_rebound;

/* [off, off + n * size) is in the __LINKEDIT segment's part of the file */
static int in_le(const struct segment_command *le, uint32_t off, uint32_t n, uint32_t size) {
	return off >= le->fileoff && (uint64_t)off + (uint64_t)n * size <= (uint64_t)le->fileoff + le->filesize;
}

static void set_ptr(void **p, void *to) {
	uintptr_t pg = (uintptr_t)p & ~(uintptr_t)4095;
	if (*p == to) return;
	if (vm_protect(mach_task_self(), (vm_address_t)pg, 4096, FALSE, VM_PROT_READ | VM_PROT_WRITE | VM_PROT_COPY) == KERN_SUCCESS) {
		*p = to;
		n_rebound++;
	}
}

static int t_sysctl(int *mib, u_int n, void *old, size_t *oldlen, void *nw, size_t newlen);
static int t_sysctlbyname(const char *name, void *old, size_t *oldlen, void *nw, size_t newlen);
static int t_uname(struct utsname *u);
static void t_objc_exception_throw(void *x) __attribute__((noreturn));
static CFMutableDictionaryRef t_IOServiceMatching(const char *name);
static CFMutableDictionaryRef t_IOServiceNameMatching(const char *name);
static io_service_t t_IOServiceGetMatchingService(mach_port_t m, CFDictionaryRef d);
static kern_return_t t_IOServiceGetMatchingServices(mach_port_t m, CFDictionaryRef d, io_iterator_t *it);
static kern_return_t t_IOServiceAddMatchingNotification(void *port, const char *type, CFDictionaryRef d, void *cb, void *ref,
                                                        io_iterator_t *it);
static void t_glGetIntegerv(unsigned p, int *v);
static const char *t_glGetString(unsigned p);

/* the pointers set by hand (rebinding), each when it's on: mach_msg's (when dyld doesn't send IOKit's messages here;
 * in SpringBoard always, 0.1.28), sysctl's and uname's (where the model is told), objc_exception_throw's (the
 * reasons), and in SpringBoard the IOKit functions that make and use matching lists (0.1.28; never IOKit's own).
 * found: the pointers to it found in the other libraries; had: of them, the ones that were this library's already
 * (dyld's); qc_, io_: the same in QuartzCore and in IOKit */
#define RB(n, f) {n, sizeof n, (void *)f, 0, 0, 0, 0, 0, 0, 0}
#define NRB 13
#define RB_IOKIT 6 /* rb[6..10]: IOKit's functions; rb[11..12]: OpenGL ES's, what CoreAnimation asks it (0.1.32) */
static struct {
	const char *name;
	uint32_t len; /* with the NUL */
	void *to;
	volatile int on;
	int found, had, qc_found, qc_had, io_found, io_had;
} rb[NRB] = {RB("_mach_msg", t_mach_msg),
             RB("_mach_msg_overwrite", t_mach_msg_overwrite),
             RB("_sysctl", t_sysctl),
             RB("_sysctlbyname", t_sysctlbyname),
             RB("_uname", t_uname),
             RB("_objc_exception_throw", t_objc_exception_throw),
             RB("_IOServiceMatching", t_IOServiceMatching),
             RB("_IOServiceNameMatching", t_IOServiceNameMatching),
             RB("_IOServiceGetMatchingService", t_IOServiceGetMatchingService),
             RB("_IOServiceGetMatchingServices", t_IOServiceGetMatchingServices),
             RB("_IOServiceAddMatchingNotification", t_IOServiceAddMatchingNotification),
             RB("_glGetIntegerv", t_glGetIntegerv),
             RB("_glGetString", t_glGetString)};
static const struct mach_header *iokit_hdr, *qc_hdr; /* IOKit's image, QuartzCore's (NULL: not known) */
#if IOS2
/* (0.1.116) iOS 2 draws the screen with MBX2D, the iPhone 3G's graphics chip, which this phone doesn't have: its
 * start fails ("Failed to open connection to MBX"), CoreAnimation draws with it all the same and SpringBoard ends
 * with a bus error in mbx2DDisable (address 0x48: no context). Every library's pointers to MBX2D's functions go here
 * instead: they do nothing and say 0 (the helper draws the screen with the main chip) */
static volatile int mbx_on;
static int mbx_n;
static char mbx_names[320];
static size_t mbx_l;
static long mbx_nop(void) { return 0; }
/* (0.1.121) iOS 2's mach_task_self() is the translator's port, not a task: the kernel says no to task_name_for_pid,
 * task_for_pid and pid_for_task with it (SpringBoard: "Unable to obtain task name port", over and over, its phone app
 * started again and again, 13000 calls a second). Given the real task port instead */
static int tp_on, tp_n, tp_calls, tp_fixed;
static mach_port_t real_task(void);
typedef int (*tp_fn)(mach_port_t, int, mach_port_t *);
static int t_task_name_for_pid(mach_port_t t, int pid, mach_port_t *n) {
	static tp_fn f;
	mach_port_t r;
	if (!f) f = (tp_fn)dlsym(RTLD_DEFAULT, "task_name_for_pid");
	tp_calls++;
	if (t == mach_task_self() && (r = real_task())) t = r, tp_fixed++;
	return f ? f(t, pid, n) : 5;
}
static int t_task_for_pid(mach_port_t t, int pid, mach_port_t *n) {
	static tp_fn f;
	mach_port_t r;
	if (!f) f = (tp_fn)dlsym(RTLD_DEFAULT, "task_for_pid");
	tp_calls++;
	if (t == mach_task_self() && (r = real_task())) t = r, tp_fixed++;
	return f ? f(t, pid, n) : 5;
}
static int t_pid_for_task(mach_port_t t, int *pid) {
	static int (*f)(mach_port_t, int *);
	mach_port_t r;
	if (!f) f = (int (*)(mach_port_t, int *))dlsym(RTLD_DEFAULT, "pid_for_task");
	tp_calls++;
	if (t == mach_task_self() && (r = real_task())) t = r, tp_fixed++;
	return f ? f(t, pid) : 5;
}
#endif

/* in one library (or the program), its pointers to the functions in rb that are on made to point here (the
 * symbol pointers, found by name through the indirect symbol table) */
static void rebind_image(const struct mach_header *h, intptr_t slide) {
	const struct load_command *lc;
	const struct segment_command *le = NULL;
	const struct symtab_command *st = NULL;
	const struct dysymtab_command *ds = NULL;
	const struct nlist *sym;
	const uint32_t *ind;
	const char *str;
	uintptr_t base;
	uint32_t i, j, k, r;
	if (!h || h == self_hdr || h->magic != MH_MAGIC) return;
	for (i = 0, lc = (const struct load_command *)(h + 1); i < h->ncmds; i++, lc = (const void *)((const char *)lc + lc->cmdsize)) {
		if (lc->cmd == LC_SEGMENT && !strncmp(((const struct segment_command *)lc)->segname, "__LINKEDIT", 16)) le = (const void *)lc;
		else if (lc->cmd == LC_SYMTAB) st = (const void *)lc;
		else if (lc->cmd == LC_DYSYMTAB) ds = (const void *)lc;
	}
	if (!le || !st || !ds || !ds->nindirectsyms || !in_le(le, st->symoff, st->nsyms, sizeof *sym) ||
	    !in_le(le, st->stroff, st->strsize, 1) || !in_le(le, ds->indirectsymoff, ds->nindirectsyms, 4))
		return;
	base = (uintptr_t)slide + le->vmaddr - le->fileoff;
	sym = (const struct nlist *)(base + st->symoff);
	str = (const char *)(base + st->stroff);
	ind = (const uint32_t *)(base + ds->indirectsymoff);
	for (i = 0, lc = (const struct load_command *)(h + 1); i < h->ncmds; i++, lc = (const void *)((const char *)lc + lc->cmdsize)) {
		const struct segment_command *sg = (const void *)lc;
		const struct section *sc = (const void *)(sg + 1);
		if (lc->cmd != LC_SEGMENT) continue;
		for (j = 0; j < sg->nsects; j++, sc++) {
			uint32_t t = sc->flags & SECTION_TYPE;
			void **p = (void **)((uintptr_t)slide + sc->addr);
			if (t != S_LAZY_SYMBOL_POINTERS && t != S_NON_LAZY_SYMBOL_POINTERS && t != S_LAZY_DYLIB_SYMBOL_POINTERS) continue;
			for (k = 0; k < (sc->size >> 2) && sc->reserved1 + k < ds->nindirectsyms; k++) {
				uint32_t si = ind[sc->reserved1 + k], sx;
				if ((si & (INDIRECT_SYMBOL_LOCAL | INDIRECT_SYMBOL_ABS)) || si >= st->nsyms) continue;
				if ((sx = sym[si].n_un.n_strx) >= st->strsize || st->strsize - sx < 7 || str[sx] != '_' ||
				    (str[sx + 1] != 'm' && str[sx + 1] != 's' && str[sx + 1] != 'u' && str[sx + 1] != 'o' && str[sx + 1] != 'I' &&
				     str[sx + 1] != 't' && str[sx + 1] != 'p'))
					continue;
				for (r = 0; r < NRB; r++) /* the whole name, NUL too, inside the string table */
					if (rb[r].on && st->strsize - sx >= rb[r].len && !memcmp(str + sx, rb[r].name, rb[r].len) &&
					    (r < RB_IOKIT || h != iokit_hdr)) {
						int had = p[k] == rb[r].to;
						rb[r].found++, rb[r].had += had;
						if (h == qc_hdr) rb[r].qc_found++, rb[r].qc_had += had;
						if (h == iokit_hdr) rb[r].io_found++, rb[r].io_had += had;
						set_ptr(p + k, rb[r].to);
					}
#if IOS2
				if (tp_on) { /* (0.1.121) */
					void *w = NULL;
					if (st->strsize - sx >= 19 && !memcmp(str + sx, "_task_name_for_pid", 19)) w = (void *)t_task_name_for_pid;
					else if (st->strsize - sx >= 14 && !memcmp(str + sx, "_task_for_pid", 14)) w = (void *)t_task_for_pid;
					else if (st->strsize - sx >= 14 && !memcmp(str + sx, "_pid_for_task", 14)) w = (void *)t_pid_for_task;
					if (w && p[k] != w) tp_n++, set_ptr(p + k, w);
				}
				if (mbx_on && st->strsize - sx > 7 && !memcmp(str + sx, "_mbx2D", 6)) {
					if (p[k] != (void *)mbx_nop) {
						const char *q = str + sx + 1;
						size_t c = 0;
						mbx_n++;
						if (mbx_l + 34 < sizeof mbx_names) {
							mbx_names[mbx_l++] = ' ';
							while (q[c] && c < 30 && sx + 1 + c < st->strsize) mbx_names[mbx_l++] = q[c++];
							mbx_names[mbx_l] = 0;
						}
					}
					set_ptr(p + k, (void *)mbx_nop);
				}
#endif
			}
		}
	}
}

/* the pointers in rb that are on set now in every image loaded, and in those loaded later */
static void rebind_on(void) {
	static int registered;
	uint32_t i, n;
	for (i = 0; i < NRB; i++) rb[i].found = rb[i].had = rb[i].qc_found = rb[i].qc_had = rb[i].io_found = rb[i].io_had = 0;
	if (!registered) {
		registered = 1;
		_dyld_register_func_for_add_image(rebind_image); /* now for the images there, later for the new ones */
		return;
	}
	for (i = 0, n = _dyld_image_count(); i < n; i++) rebind_image(_dyld_get_image_header(i), _dyld_get_image_vmaddr_slide(i));
}

#if defined(__arm__)
/* mach_msg_trap from here: while mach_msg's page is being changed it can't run, nor anything else on it */
static __attribute__((noinline)) mach_msg_return_t raw_trap(mach_msg_header_t *m, mach_msg_option_t o, mach_msg_size_t ss,
                                                            mach_msg_size_t rs, mach_port_name_t rn, mach_msg_timeout_t to,
                                                            mach_port_name_t nt) {
	register uintptr_t r0 __asm__("r0") = (uintptr_t)m;
	register uintptr_t r1 __asm__("r1") = (uintptr_t)o;
	register uintptr_t r2 __asm__("r2") = ss;
	register uintptr_t r3 __asm__("r3") = rs;
	register uintptr_t r4 __asm__("r4") = rn;
	register uintptr_t r5 __asm__("r5") = to;
	register uintptr_t r6 __asm__("r6") = nt;
	register intptr_t r12 __asm__("r12") = -31; /* mach_msg_trap */
	__asm__ volatile("svc #0x80" : "+r"(r0), "+r"(r1), "+r"(r2), "+r"(r3), "+r"(r12) : "r"(r4), "r"(r5), "r"(r6) : "r8", "memory", "cc");
	return (mach_msg_return_t)r0;
}
#else
#define raw_trap mach_msg_trap
#endif

/* vm_protect (3803) made by hand, through raw_trap; nothing from libSystem (memcpy ...) */
static kern_return_t raw_protect(mach_port_t rp, uintptr_t a, uint32_t len, uint32_t prot) {
	union {
		struct {
			mach_msg_header_t h;
			uint32_t ndr[2], addr, size, max, prot;
		} in;
		uint32_t w[24];
	} u;
	mach_msg_return_t r;
	u.in.h.msgh_bits = MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, MACH_MSG_TYPE_MAKE_SEND_ONCE);
	u.in.h.msgh_size = 48;
	u.in.h.msgh_remote_port = mach_task_self();
	u.in.h.msgh_local_port = rp;
	u.w[4] = 0; /* msgh_reserved */
	u.in.h.msgh_id = 3803;
	u.in.ndr[0] = 0;
	u.in.ndr[1] = 1; /* NDR: little-endian integers */
	u.in.addr = (uint32_t)a;
	u.in.size = len;
	u.in.max = 0;
	u.in.prot = prot;
	r = raw_trap(&u.in.h, MACH_SEND_MSG | MACH_RCV_MSG, 48, (mach_msg_size_t)sizeof u, rp, 0, 0);
	if (r) return r;
	if (u.in.h.msgh_id != 3903 || u.in.h.msgh_size < 36) return MIG_REPLY_MISMATCH;
	return (kern_return_t)u.w[8];
}

static const char *patch_why;

/* fn (a function in the shared cache) made to jump to to */
static int patch(void *fn, void *to) {
	uintptr_t a = (uintptr_t)fn & ~(uintptr_t)1, pg = a & ~(uintptr_t)4095, len;
	uint8_t code[12];
	uint32_t n = 0, w = (uint32_t)(uintptr_t)to, i;
	mach_port_t rp;
	Dl_info d1, d2;
	volatile uint8_t *d = (volatile uint8_t *)a;
	if ((uintptr_t)fn & 1) { /* Thumb: (nop if it isn't on 4,) ldr.w pc, [pc, #0], the address */
		if (a & 2) code[n++] = 0x00, code[n++] = 0xbf;
		code[n++] = 0xdf, code[n++] = 0xf8, code[n++] = 0x00, code[n++] = 0xf0;
	} else /* ARM: ldr pc, [pc, #-4], the address */
		code[n++] = 0x04, code[n++] = 0xf0, code[n++] = 0x1f, code[n++] = 0xe5;
	for (i = 0; i < 4; i++) code[n++] = (uint8_t)(w >> (8 * i));
	len = (a + n - pg + 4095) & ~(uintptr_t)4095;
	if (!dladdr(fn, &d1) || ((uintptr_t)d1.dli_saddr & ~(uintptr_t)1) != a) return patch_why = "where it starts", 0;
	if (!dladdr((void *)(a + n - 1), &d2) || d2.dli_saddr != d1.dli_saddr) return patch_why = "it's too short", 0;
	if (!(rp = mig_get_reply_port())) return patch_why = "no reply port", 0;
	/* from here to the second raw_protect, nothing on that page can run (it can't be written and run at once) */
	if (raw_protect(rp, pg, (uint32_t)len, VM_PROT_READ | VM_PROT_WRITE | VM_PROT_COPY)) return patch_why = "can't write it", 0;
	for (i = 0; i < n; i++) d[i] = code[i];
	for (i = 0; i < 5 && raw_protect(rp, pg, (uint32_t)len, VM_PROT_READ | VM_PROT_EXECUTE); i++)
		;
	sys_icache_invalidate((void *)a, n);
	return 1;
}

/* an IOKit call made here: does its message come to the converter? */
static int test_msg(void) {
	io_service_t s;
	mig_seen = 0;
	testing = 1;
	s = IOServiceGetMatchingService(MACH_PORT_NULL, IOServiceMatching("IOResources"));
	testing = 0;
	if (s) IOObjectRelease(s);
	return mig_seen;
}

static void converter_start(void) {
	const char *how = "dyld";
	if (!test_msg()) {
		rb[0].on = rb[1].on = 1;
		rebind_on();
		how = "rebinding";
		if (!test_msg()) {
			note(0, "converter: IOKit's messages don't come here (tried dyld, then rebinding; pointers set by hand: %d), patching mach_msg", n_rebound);
			real_msg = own_msg; /* nothing here may call the mach_msg that jumps here */
			how = patch((void *)mach_msg, (void *)t_mach_msg) && test_msg() ? "patching" : NULL;
		}
	}
	if (how) {
		mig_on = 1;
		note(0, "converter: on (%s; pointers set by hand: %d)", how, n_rebound);
	} else
		note(0, "converter: OFF (%s); IOKit seen only from outside the shared cache", patch_why ? patch_why : "patched, but nothing came");
}

/* ---------- the IOKit functions (when the converter is off), files, services, sysctl ---------- */

/* a matching list made by hand, for a class (IOProviderClass) or name (IONameMatch) this phone doesn't have: a
 * copy that asks for the one it has. The caller gave d to IOKit, which uses it up: so d is let go here and the
 * copy goes in its place */
static CFDictionaryRef fix_dict(CFDictionaryRef d) {
	static const char *const keys[2] = {"IOProviderClass", "IONameMatch"};
	CFMutableDictionaryRef m = NULL;
	int k;
	for (k = 0; d && k < 2; k++) {
		char c[128], alt[128];
		const void *v;
		CFStringRef nv, key = CFStringCreateWithCString(NULL, keys[k], UTF8);
		if (!key) continue;
		v = CFDictionaryGetValue(m ? (CFDictionaryRef)m : d, key);
		if (v && CFGetTypeID(v) == CFStringGetTypeID() && CFStringGetCString((CFStringRef)v, c, (long)sizeof c, UTF8) &&
		    (k ? name_swap(c, alt) : class_swap(c, alt)) && (nv = CFStringCreateWithCString(NULL, alt, UTF8))) {
			if (!m) m = CFDictionaryCreateMutableCopy(NULL, 0, d);
			if (m) CFDictionarySetValue(m, key, nv);
			CFRelease(nv);
		}
		CFRelease(key);
	}
	if (!m) return d;
	CFRelease(d);
	return m;
}

/* 0.1.28: in SpringBoard these swap even when the converter is on (iOS 3's own libraries' IOKit calls never came to
 * the converter in 0.1.27). Then they note nothing themselves (the converter does), but in a trace */
static int fn_swap;

static CFMutableDictionaryRef t_IOServiceMatching(const char *name) {
	char alt[128];
	if (!ready || !name || (mig_on && !fn_swap)) return IOServiceMatching(name);
	if (class_swap(name, alt)) {
		tr_ev("match %s>%s", name, alt);
		return IOServiceMatching(alt);
	}
	tr_ev("match %s", name);
	if (!mig_on) note(0, "class %s", name);
	return IOServiceMatching(name);
}

static CFMutableDictionaryRef t_IOServiceNameMatching(const char *name) {
	char alt[128];
	if (!ready || !name || (mig_on && !fn_swap)) return IOServiceNameMatching(name);
	if (name_swap(name, alt)) {
		tr_ev("name %s>%s", name, alt);
		return IOServiceNameMatching(alt);
	}
	tr_ev("name %s", name);
	if (!mig_on) note(0, "name %s", name);
	return IOServiceNameMatching(name);
}

static io_service_t t_IOServiceGetMatchingService(mach_port_t m, CFDictionaryRef d) {
	char what[300], c[128];
	io_service_t s;
	if (!ready || (mig_on && !fn_swap)) return IOServiceGetMatchingService(m, d);
	d = fix_dict(d);
	if (mig_on) {
		tr_ev("find1");
		s = IOServiceGetMatchingService(m, d);
		if (tracing()) {
			cls(s, c);
			tr_ev("=%s", c);
		}
		return s;
	}
	describe(d, what, sizeof what); /* before: the call uses up d */
	s = IOServiceGetMatchingService(m, d);
	cls(s, c);
	note(0, "find %s: %s", what, c);
	return s;
}

static kern_return_t t_IOServiceGetMatchingServices(mach_port_t m, CFDictionaryRef d, io_iterator_t *it) {
	char what[300], some[200] = "";
	kern_return_t r;
	int n = 0, b;
	size_t l = 0;
	if (!ready || (mig_on && !fn_swap)) return IOServiceGetMatchingServices(m, d, it);
	d = fix_dict(d);
	if (mig_on) {
		tr_ev("find");
		r = IOServiceGetMatchingServices(m, d, it);
		tr_ev("=%x", (unsigned)r);
		return r;
	}
	describe(d, what, sizeof what);
	r = IOServiceGetMatchingServices(m, d, it);
	b = enter();
	if (!r && it && *it) { /* how many, the first 3; then back to the start for the caller */
		io_object_t o;
		while ((o = IOIteratorNext(*it))) {
			char c[128];
			if (n < 3 && !IOObjectGetClass(o, c) && l + strlen(c) + 3 < sizeof some)
				l += (size_t)snprintf(some + l, sizeof some - l, "%s%s", l ? "," : " ", c);
			n++;
			IOObjectRelease(o);
		}
		IOIteratorReset(*it);
	}
	leave(b);
	if (r) note(0, "list %s: error %x", what, (unsigned)r);
	else note(0, "list %s: %d%s", what, n, some);
	return r;
}

static kern_return_t t_IOServiceAddMatchingNotification(void *port, const char *type, CFDictionaryRef d, void *cb, void *ref,
                                                        io_iterator_t *it) {
	char what[300];
	kern_return_t r;
	if (!ready || (mig_on && !fn_swap)) return IOServiceAddMatchingNotification(port, type, d, cb, ref, it);
	d = fix_dict(d);
	if (mig_on) {
		tr_ev("watch %s", type ? type : "?");
		return IOServiceAddMatchingNotification(port, type, d, cb, ref, it);
	}
	describe(d, what, sizeof what);
	r = IOServiceAddMatchingNotification(port, type, d, cb, ref, it);
	if (r) note(0, "watch %s %s: error %x", type ? type : "?", what, (unsigned)r);
	else note(0, "watch %s %s", type ? type : "?", what);
	return r;
}

static kern_return_t t_IOServiceOpen(io_service_t s, task_port_t t, uint32_t type, io_connect_t *c) {
	char k[128];
	kern_return_t r;
	if (!ready || mig_on) {
		r = IOServiceOpen(s, t, type, c);
		tr_ev("open%u=%x", type, (unsigned)r);
		return r;
	}
	cls(s, k);
	r = IOServiceOpen(s, t, type, c);
	if (!r && c) remember(*c, k, type);
	if (r) note(0, "open %s type %u: error %x", k, type, (unsigned)r);
	else note(0, "open %s type %u: ok", k, type);
	return r;
}

static kern_return_t t_IOConnectCallMethod(mach_port_t c, uint32_t sel, const uint64_t *in, uint32_t inc, const void *is, size_t isc,
                                           uint64_t *out, uint32_t *outc, void *os, size_t *osc) {
	kern_return_t r = IOConnectCallMethod(c, sel, in, inc, is, isc, out, outc, os, osc);
	tr_ev("call%u=%x", sel, (unsigned)r);
	if (!ready || mig_on) return r;
	called("call", c, sel, r);
	return r;
}

static kern_return_t t_IOConnectCallScalarMethod(mach_port_t c, uint32_t sel, const uint64_t *in, uint32_t inc, uint64_t *out,
                                                 uint32_t *outc) {
	kern_return_t r = IOConnectCallScalarMethod(c, sel, in, inc, out, outc);
	tr_ev("call%u=%x", sel, (unsigned)r);
	if (!ready || mig_on) return r;
	called("call", c, sel, r);
	return r;
}

static kern_return_t t_IOConnectCallStructMethod(mach_port_t c, uint32_t sel, const void *is, size_t isc, void *os, size_t *osc) {
	kern_return_t r = IOConnectCallStructMethod(c, sel, is, isc, os, osc);
	tr_ev("call%u=%x", sel, (unsigned)r);
	if (!ready || mig_on) return r;
	called("call", c, sel, r);
	return r;
}

/* a service that isn't there: where it was looked for from, 12 deep (PurpleFBServer: who wants the simulator's
 * screen, and why) */
static kern_return_t t_bootstrap_look_up(mach_port_t bp, const char *name, mach_port_t *sp) {
	if (!ready) return bootstrap_look_up(bp, name, sp);
	kern_return_t r = bootstrap_look_up(bp, name, sp);
	tr_ev("service %s=%d", name ? name : "?", r);
	if (r) {
		static uint32_t hs[32], ns[32]; /* each service's hash, and how many times it was noted with callers */
		uint32_t f[12], h = 2166136261u;
		const char *c;
		int nf = 0, i, e = errno;
		for (c = name ? name : "?"; *c; c++) h = (h ^ (unsigned char)*c) * 16777619u;
		pthread_mutex_lock(&lk);
		for (i = 0; i < 32 && hs[i] && hs[i] != h; i++)
			;
		if (i < 32 && !hs[i]) hs[i] = h;
		if (i < 32 && ns[i] < 2) ns[i]++, nf = -1;
		pthread_mutex_unlock(&lk);
		if (nf) nf = callers(f, 12);
		note_from(f, nf, "service %s: not there (%d)", name ? name : "?", r);
		errno = e;
	}
	return r;
}

/* iOS 3's SpringBoard and mediaserverd know only the phones of their time (mediaserverd: "GetProductID(): unknown
 * hw.model N90AP"): they're told they're on a 3GS. The model told, for name; NULL: the real one */
static const char *fake_of(const char *name) {
	if (!fake_model || !name) return NULL;
	if (!strcmp(name, "hw.model")) return model_names[0][1];
	if (!strcmp(name, "hw.machine")) return model_names[1][1];
	return NULL;
}

/* a value given as the kernel would: its size if there's no room for it (old NULL), else the value */
static int give(const char *name, const char *v, void *old, size_t *oldlen) {
	size_t n = strlen(v) + 1;
	if (old) {
		uint32_t f[8];
		int nf;
		if (*oldlen < n) {
			*oldlen = n;
			errno = ENOMEM;
			return -1;
		}
		memcpy(old, v, n);
		nf = callers(f, 8);
		note_from(f, nf, "sysctl %s: told it %s", name, v);
	}
	*oldlen = n;
	return 0;
}

/* uname(): its machine is hw.machine (libSystem asks sysctl itself, which isn't seen here) */
static int t_uname(struct utsname *u) {
	uint32_t f[8];
	int r = uname(u), nf;
	tr_ev("uname");
	if (!ready || r || !u || busy()) return r;
	nf = callers(f, 8);
	if (fake_model && (!strcmp(u->machine, model_names[1][0]) || !strcmp(u->machine, "iPod4,1"))) {
		memcpy(u->machine, model_names[1][1], strlen(model_names[1][1]) + 1);
		note_from(f, nf, "uname: told it %s", u->machine);
	} else
		note_from(f, nf, "uname: %s", u->machine);
	return r;
}

/* the environment variables the graphics and screen code asks for (CA.., GS.., SB.., UI.., IO..; not their values),
 * and where from */
static volatile int hooks_done; /* the window server's methods are watched (or not there, or not SpringBoard) */
static void ws_hooks_on(void);

static char *t_getenv(const char *name) {
	static const char pre[] = "CAGSSBUIIO";
	char *v = getenv(name);
	int i;
	tr_ev("env %s", name ? name : "?");
	if (ready && !hooks_done && !busy()) ws_hooks_on();
	if (ready && name && name[0] && !busy())
		for (i = 0; pre[i]; i += 2)
			if (name[0] == pre[i] && name[1] == pre[i + 1]) {
				uint32_t f[4];
				int nf = callers(f, 4);
				note_from(f, nf, "env %s: %s", name, v ? "set" : "not set");
				break;
			}
	return v;
}

/* Objective-C, looked up when the helper starts (NULL if it isn't there) */
static void *(*oc_class)(const char *), *(*oc_sel)(const char *), *(*oc_send)(void *, void *), *(*oc_classof)(void *);
static void *(*oc_cmethod)(void *, void *), *(*oc_imethod)(void *, void *);
static const char *(*oc_cname)(void *);       /* object_getClassName (0.1.42) */
static float (*oc_send_f)(void *, void *);      /* objc_msgSend, for a float back (0.1.32) */
static void (*oc_stret)(void *, void *, void *); /* objc_msgSend_stret: a struct back, where its first argument says */

/* o answers m (its class has the method): asked before sending it, so nothing here throws */
static int answers(void *o, const char *m) {
	void *c = o ? oc_classof(o) : NULL;
	return c && oc_imethod(c, oc_sel(m)) != NULL;
}

/* an NSString's text in out ("" if there's none or no room) */
static void text_of(const void *s, char *out, size_t cap) {
	out[0] = 0;
	if (s && !CFStringGetCString((CFStringRef)s, out, (long)cap, UTF8)) out[0] = 0;
}

/* an exception on its way: its reason; and if it's that no display was found, what iOS 3's window server has */
static void exc_note(void *x) {
	static char r[1024];
	static pthread_mutex_t ek = PTHREAD_MUTEX_INITIALIZER;
	void *ws, *srv, *ds, *d;
	long n, i;
	int win;
	if (!oc_class || !oc_sel || !oc_send || !oc_classof || !oc_cmethod || !oc_imethod || !answers(x, "reason")) return;
	pthread_mutex_lock(&ek);
	text_of(oc_send(x, oc_sel("reason")), r, sizeof r);
	r[200] = 0;
	note(0, "exception: %s", r[0] ? r : "(no reason)");
	win = strstr(r, "window server") != NULL;
	pthread_mutex_unlock(&ek);
	if (!win) return;
	if (!(ws = oc_class("CAWindowServer"))) {
		note(0, "window server: iOS 3 has no CAWindowServer");
		return;
	}
	if (!oc_cmethod(ws, oc_sel("serverIfRunning"))) {
		note(0, "window server: can't ask (no serverIfRunning)");
		return;
	}
	if (!(srv = oc_send(ws, oc_sel("serverIfRunning")))) {
		note(0, "window server: not running");
		return;
	}
	if (!answers(srv, "displays")) {
		note(0, "window server: running (can't ask for its displays)");
		return;
	}
	ds = oc_send(srv, oc_sel("displays"));
	n = ds ? CFArrayGetCount(ds) : 0;
	note(0, "window server: running, displays: %d", (int)n);
	for (i = 0; i < n && i < 4; i++) {
		char nm[128];
		nm[0] = 0;
		if ((d = (void *)CFArrayGetValueAtIndex(ds, i)) && answers(d, "name")) text_of(oc_send(d, oc_sel("name")), nm, sizeof nm);
		note(0, "window server display %d: %s", (int)i, nm[0] ? nm : "?");
	}
}

/* ---------- the window server's screens (0.1.26): watched, and looked for if it has none ---------- */

static void *(*oc_getimp)(void *), *(*oc_setimp)(void *, void *); /* method_getImplementation, method_setImplementation */

enum { H_RENDERS, H_START, H_SERVER, H_DETECT, H_ADD, H_LAUNCH, H_EAGL_INIT, H_EAGL_CUR, H_DBOUNDS, H_SBOUNDS, H_SFRAME, H_DIMF, H_DIMF1, H_DIMS, H_ALOCK, H_IDLE, H_BLACK, H_SBDIM, H_TOFF, H_BLANK, H_LKDN, H_LKUP, H_LKHELD, H_HOMEDN, H_HOMEUP, H_UNDIM, H_ANIM, H_DIRTY0, H_DIRTY_LAST = H_DIRTY0 + 17, N_HOOKS };
static signed char h_renders(void *self, void *cmd);
static void h_start(void *self, void *cmd);
static void *h_server(void *self, void *cmd);
static void h_detect(void *self, void *cmd);
static void h_add(void *self, void *cmd, void *d);
static void h_launch(void *self, void *cmd, void *app);
static void *h_eagl_init(void *self, void *cmd, unsigned api, void *props);
static signed char h_eagl_cur(void *self, void *cmd, void *ctx);
static void h_dbounds(void *r, void *self, void *cmd);
static void h_sbounds(void *r, void *self, void *cmd);
static void h_sframe(void *r, void *self, void *cmd);
static void h_nodim(void *self, void *cmd, void *a);
static void h_dimscreen(void *self, void *cmd, int yes);
static void h_blank(void *self, void *cmd, int yes);
static void *h_button(void *self, void *cmd, void *a);
static void h_anim(void *self, void *cmd, void *anim, void *key);
#define DW uint32_t
static void h_dirty(void *self, void *cmd, DW, DW, DW, DW, DW, DW, DW, DW, DW, DW, DW, DW, DW, DW, DW, DW, DW, DW);

/* each method watched: its class, its name, 1 a class method (2: else an instance one), the helper's, the real one */
static struct {
	const char *cls, *sel;
	int meta;
	void *imp, *orig;
	int st; /* 0 not yet, 1 watched, 2 not there */
} hk[N_HOOKS] = {
    {"UIApplication", "rendersLocally", 2, (void *)h_renders, NULL, 0},
    {"UIApplication", "_startWindowServerIfNecessary", 1, (void *)h_start, NULL, 0},
    {"CAWindowServer", "server", 1, (void *)h_server, NULL, 0},
    {"CAWindowServer", "_detectDisplays", 0, (void *)h_detect, NULL, 0},
    {"CAWindowServer", "addDisplay:", 0, (void *)h_add, NULL, 0},
    {"SpringBoard", "applicationDidFinishLaunching:", 0, (void *)h_launch, NULL, 0},
    {"EAGLContext", "initWithAPI:properties:", 0, (void *)h_eagl_init, NULL, 0}, /* (0.1.32) */
    {"EAGLContext", "setCurrentContext:", 1, (void *)h_eagl_cur, NULL, 0},
    /* (0.1.46) the screen's size in points: a 3GS's (320x480), not the iPhone 4's dots (640x960) */
    {"CAWindowServerDisplay", "bounds", 0, (void *)h_dbounds, NULL, 0},
    {"UIScreen", "bounds", 0, (void *)h_sbounds, NULL, 0},
    {"UIScreen", "applicationFrame", 0, (void *)h_sframe, NULL, 0},
    /* (0.1.47) iOS 3's lock screen turns the screen off about 8 s after it shows (its dim timer), and the iPhone 4's
     * light then goes off with it: the helper skips that dimming (a press still works as before) */
    {"SBAwayController", "dimTimerFired", 0, (void *)h_nodim, NULL, 0},
    {"SBAwayController", "dimTimerFired:", 0, (void *)h_nodim, NULL, 0},
    {"SBAwayController", "dimScreen:", 0, (void *)h_dimscreen, NULL, 0},
    {"SpringBoard", "autoLock", 0, (void *)h_nodim, NULL, 0},
    /* (0.1.48) and SpringBoard's own idle dimming (an iPhone that isn't activated dims to black instead of locking) */
    {"SpringBoard", "didIdle", 0, (void *)h_nodim, NULL, 0},
    {"SpringBoard", "dimToBlack", 0, (void *)h_nodim, NULL, 0},
    {"SpringBoard", "dim", 0, (void *)h_nodim, NULL, 0},
    {"SpringBoard", "turnOffBacklightAfterDelay", 0, (void *)h_nodim, NULL, 0},
    /* (0.1.130) iOS 3's window server isn't asked to blank its screen: it never answers (h_blank) */
    {"CAWindowServerDisplay", "setBlanked:", 0, (void *)h_blank, NULL, 0},
    /* (0.1.128) the power button: the screen goes dark, and comes back at the next press (dark_on) */
    {"SpringBoard", "lockButtonDown:", 0, (void *)h_button, NULL, 0},
    {"SpringBoard", "lockButtonUp:", 0, (void *)h_button, NULL, 0},
    {"SpringBoard", "lockButtonWasHeld", 0, (void *)h_button, NULL, 0},
    {"SpringBoard", "menuButtonDown:", 0, (void *)h_button, NULL, 0},
    {"SpringBoard", "menuButtonUp:", 0, (void *)h_button, NULL, 0},
    {"SBAwayController", "undimScreen", 0, (void *)h_button, NULL, 0},
    /* (0.1.76) an animation starts (an app opening or closing, a page sliding): the helper draws what's on its way */
    {"CALayer", "addAnimation:forKey:", 0, (void *)h_anim, NULL, 0},
    /* (0.1.56) what changes the picture: the helper draws a new one only after one of them (or a second went by) */
    {"CALayer", "setNeedsDisplay", 0, (void *)h_dirty, NULL, 0},
    {"CALayer", "setNeedsDisplayInRect:", 0, (void *)h_dirty, NULL, 0},
    {"CALayer", "setContents:", 0, (void *)h_dirty, NULL, 0},
    {"CALayer", "setPosition:", 0, (void *)h_dirty, NULL, 0},
    {"CALayer", "setBounds:", 0, (void *)h_dirty, NULL, 0},
    {"CALayer", "setFrame:", 0, (void *)h_dirty, NULL, 0},
    {"CALayer", "setOpacity:", 0, (void *)h_dirty, NULL, 0},
    {"CALayer", "setHidden:", 0, (void *)h_dirty, NULL, 0},
    {"CALayer", "setTransform:", 0, (void *)h_dirty, NULL, 0},
    {"CALayer", "setAffineTransform:", 0, (void *)h_dirty, NULL, 0},
    {"CALayer", "addSublayer:", 0, (void *)h_dirty, NULL, 0},
    {"CALayer", "insertSublayer:atIndex:", 0, (void *)h_dirty, NULL, 0},
    {"CALayer", "removeFromSuperlayer", 0, (void *)h_dirty, NULL, 0},
    {"CALayer", "setBackgroundColor:", 0, (void *)h_dirty, NULL, 0},
    {"CALayer", "setAnchorPoint:", 0, (void *)h_dirty, NULL, 0},
    {"CALayer", "setSublayers:", 0, (void *)h_dirty, NULL, 0},
    {"CALayer", "setContentsRect:", 0, (void *)h_dirty, NULL, 0},
    {"CALayer", "setMasksToBounds:", 0, (void *)h_dirty, NULL, 0},
};
static int looks;   /* times the helper had the window server look for its screens */
static int resized; /* UIKit's start ran with a screen the helper's look found (GraphicsServices has its size) */

/* the screens of the window server ws (its displays): -1 if it has no way to tell */
static long screens_of(void *ws) {
	void *ds;
	if (!ws || !answers(ws, "displays")) return -1;
	ds = oc_send(ws, oc_sel("displays"));
	return ds ? (long)CFArrayGetCount(ds) : 0;
}

/* iOS 3's window server, if it runs (NULL if not, or no way to ask) */
static void *ws_running(void) {
	void *c = oc_class ? oc_class("CAWindowServer") : NULL;
	if (!c || !oc_cmethod(c, oc_sel("serverIfRunning"))) return NULL;
	return oc_send(c, oc_sel("serverIfRunning"));
}

/* if the window server runs with no screen: it looks for them, its own way (when: for the note); its screens then */
static long ws_look(const char *when) {
	void *ws = ws_running();
	long n;
	if (!ws) {
		note(0, "window server: not running %s", when);
		return -1;
	}
	if ((n = screens_of(ws)) != 0 || looks >= 2) return n;
	looks++;
	if (!answers(ws, "_detectDisplays")) {
		note(0, "window server: no screens %s, and no way to have it look", when);
		return 0;
	}
	note(0, "window server: no screens %s: the helper has it look for them", when);
	oc_send(ws, oc_sel("_detectDisplays"));
	n = screens_of(ws);
	note(0, "window server: %ld screens after the helper had it look", n);
	return n;
}

/* SpringBoard is where iOS 3 draws everything (its window server's): there UIKit must say yes */
static signed char h_renders(void *self, void *cmd) {
	signed char r = ((signed char (*)(void *, void *))hk[H_RENDERS].orig)(self, cmd);
	note(0, "window server: UIKit renders here (rendersLocally): %s", r ? "yes" : "no: told yes (SpringBoard draws)");
	return 1;
}

static void h_start(void *self, void *cmd) {
	void (*orig)(void *, void *) = (void (*)(void *, void *))hk[H_START].orig;
	void *ws;
	long n;
	note(0, "window server: UIKit starts it (_startWindowServerIfNecessary)");
	orig(self, cmd);
	ws = ws_running();
	n = ws ? screens_of(ws) : -1;
	note(0, "window server: after UIKit's start: %s, screens: %ld", ws ? "running" : "not running", n);
	if (n > 0 && looks) resized = 1;
	if (n == 0 && ws_look("after UIKit's start") > 0) {
		orig(self, cmd); /* again: now with a screen, UIKit tells GraphicsServices its size */
		resized = 1;
		note(0, "window server: UIKit's start again, screens: %ld", screens_of(ws_running()));
	}
}

static void *h_server(void *self, void *cmd) {
	static volatile int first = 1;
	uint32_t f[8];
	int nf = 0, was = first;
	void *r;
	first = 0;
	if (was) nf = callers(f, 8);
	r = ((void *(*)(void *, void *))hk[H_SERVER].orig)(self, cmd);
	if (was) note_from(f, nf, "window server: made (+server), screens: %ld", screens_of(r));
	return r;
}

/* ---------- 0.1.27: the screen finder's list, watched; and the 3GS's screen opened by the helper ---------- */

/* QuartzCore's symbol table, in memory (the shared cache's): its own names, to find its screen finder's list
 * (-[CAWindowServer _detectDisplays]'s open_funcs) and the functions in it */
static struct {
	uintptr_t slide, tlo, thi, dlo, dhi; /* its code (__TEXT) and data (__DATA) */
	const struct nlist *sym;
	uint32_t nsym, nstr;
	const char *str;
	int st; /* 0 not read yet, 1 read, -1 can't be */
} qc;

static int qc_open(void) {
	const struct mach_header *h;
	const struct load_command *lc;
	const struct segment_command *tx = NULL, *dt = NULL, *le = NULL;
	const struct symtab_command *st = NULL;
	Dl_info di;
	void *c;
	uintptr_t base;
	uint32_t i;
	if (qc.st) return qc.st > 0;
	qc.st = -1;
	if (!oc_class || !(c = oc_class("CAWindowServer")) || !dladdr(c, &di) || !(h = (const struct mach_header *)di.dli_fbase) ||
	    h->magic != MH_MAGIC || h->ncmds > 400)
		return 0;
	for (i = 0, lc = (const struct load_command *)(h + 1); i < h->ncmds; i++, lc = (const void *)((const char *)lc + lc->cmdsize)) {
		if (lc->cmdsize < 8) return 0;
		if (lc->cmd == LC_SEGMENT) {
			const struct segment_command *sg = (const void *)lc;
			if (!strncmp(sg->segname, "__TEXT", 16)) tx = sg;
			else if (!strncmp(sg->segname, "__DATA", 16)) dt = sg;
			else if (!strncmp(sg->segname, "__LINKEDIT", 16)) le = sg;
		} else if (lc->cmd == LC_SYMTAB)
			st = (const void *)lc;
	}
	if (!tx || !dt || !le || !st || !in_le(le, st->symoff, st->nsyms, sizeof *qc.sym) || !in_le(le, st->stroff, st->strsize, 1))
		return 0;
	qc.slide = (uintptr_t)h - tx->vmaddr;
	base = qc.slide + le->vmaddr - le->fileoff;
	qc.tlo = (uintptr_t)h, qc.thi = qc.tlo + tx->vmsize;
	qc.dlo = qc.slide + dt->vmaddr, qc.dhi = qc.dlo + dt->vmsize;
	qc.sym = (const struct nlist *)(base + st->symoff), qc.nsym = st->nsyms;
	qc.str = (const char *)(base + st->stroff), qc.nstr = st->strsize;
	qc.st = 1;
	return 1;
}

static int qc_code(uintptr_t a) { return (a & ~(uintptr_t)1) >= qc.tlo && (a & ~(uintptr_t)1) < qc.thi; }
static int qc_data(uintptr_t a) { return a >= qc.dlo && a < qc.dhi; }

/* symbol i, if it's one of QuartzCore's own (its code or data): where it is (with the Thumb bit for Thumb code) */
static int qc_at(uint32_t i, uintptr_t *at) {
	const struct nlist *s = &qc.sym[i];
	uintptr_t a;
	if ((s->n_type & N_STAB) || (s->n_type & N_TYPE) != N_SECT || s->n_un.n_strx >= qc.nstr) return 0;
	a = qc.slide + s->n_value;
	if (!qc_code(a) && !qc_data(a)) return 0;
	*at = a | (qc_code(a) && (s->n_desc & 0x0008) ? 1 : 0); /* N_ARM_THUMB_DEF */
	return 1;
}

/* its name, as in the table; NULL if it doesn't end inside the table */
static const char *qc_nm(uint32_t i) {
	uint32_t x = qc.sym[i].n_un.n_strx, k;
	for (k = x; k < qc.nstr && qc.str[k]; k++)
		;
	return k < qc.nstr ? qc.str + x : NULL;
}

/* a C++ name, read: "__ZN2CA12WindowServer13M2CLCDDisplay4openEv" is "CA::WindowServer::M2CLCDDisplay::open",
 * "__ZTVN2CA12WindowServer9M2DisplayE" "vtable for CA::WindowServer::M2Display"; other names as they are */
static void qc_read(const char *s, char *out, size_t cap) {
	const char *p = s;
	size_t l = 0;
	int parts = 0;
	out[0] = 0;
	if (p[0] == '_' && p[1] == '_' && p[2] == 'Z') {
		p += 3;
		if (p[0] == 'T' && p[1] == 'V') p += 2, l = fmt_(out, cap, "vtable for ");
		if (*p == 'N') p += p[1] == 'K' ? 2 : 1;
		while (*p >= '1' && *p <= '9') {
			uint32_t n = 0, k;
			while (*p >= '0' && *p <= '9' && n < 1000) n = n * 10 + (uint32_t)(*p++ - '0');
			for (k = 0; k < n && p[k]; k++)
				;
			if (k < n || l + n + 3 >= cap) break;
			if (parts++) out[l++] = ':', out[l++] = ':';
			memcpy(out + l, p, n);
			out[l += n] = 0;
			p += n;
		}
		if (parts) return;
	}
	fmt_(out, cap, "%s", s[0] == '_' && s[1] ? s + 1 : s);
}

/* where the name (as in the table) is, or one that ends with it (end); 0 if it isn't there */
static uintptr_t qc_named(const char *name, int end) {
	size_t n = strlen(name), l;
	uintptr_t a;
	uint32_t i;
	const char *s;
	for (i = 0; i < qc.nsym; i++)
		if (qc_at(i, &a) && (s = qc_nm(i)) && (l = strlen(s)) >= n && !memcmp(s + (end ? l - n : 0), name, n) && (end || l == n))
			return a;
	return 0;
}

/* QuartzCore's function read as name (C++, "CA::WindowServer::Server::attach_contexts"); 0 if it isn't there */
static uintptr_t qc_func(const char *name) {
	char t[200];
	uintptr_t a;
	uint32_t i;
	const char *s, *last = NULL, *q;
	for (q = name; *q; q++) /* the last part of the name */
		if (*q == ':') last = q;
	for (i = 0; i < qc.nsym; i++)
		if (qc_at(i, &a) && qc_code(a) && (s = qc_nm(i)) && s[0] == '_' && s[1] == '_' && s[2] == 'Z' && (!last || strstr(s, last + 1))) {
			qc_read(s, t, sizeof t);
			if (!strcmp(t, name)) return a;
		}
	return 0;
}

/* the name a is in (exact: only one that starts right at a), read; 0 if none */
static int qc_name_at(uintptr_t a, int exact, char *out, size_t cap) {
	uintptr_t best = 0, b;
	uint32_t i, bi = 0;
	int found = 0;
	const char *s;
	a &= ~(uintptr_t)1;
	for (i = 0; i < qc.nsym; i++)
		if (qc_at(i, &b) && (b &= ~(uintptr_t)1) <= a && (!found || b >= best)) best = b, bi = i, found = 1;
	if (!found || (exact && best != a) || !(s = qc_nm(bi))) return 0;
	qc_read(s, out, cap);
	return 1;
}

/* "CA::WindowServer::M2Display" as "M2Display" */
static const char *qc_short(const char *n) {
	return !strncmp(n, "CA::WindowServer::", 18) ? n + 18 : n;
}

static int ends(const char *s, const char *e) {
	size_t a = strlen(s), b = strlen(e);
	return a >= b && !strcmp(s + a - b, e);
}

/* what QuartzCore's C++ object o is (its class, from its vtable's name): "M2CLCDDisplay" */
static const char *qc_kind(const void *o, char *out, size_t cap) {
	char t[200];
	uintptr_t v = o ? *(const uintptr_t *)o : 0;
	if (o && (qc_code(v) || qc_data(v)) && qc_name_at(v, 0, t, sizeof t) && !strncmp(t, "vtable for ", 11))
		fmt_(out, cap, "%s", qc_short(t + 11));
	else
		fmt_(out, cap, "something unknown (0x%x)", (unsigned)(uintptr_t)o);
	return out;
}

/* the names of class cn's methods, in notes (to know what it can do, when what the helper needs isn't there) */
static void methods_note(const char *cn, const char *const *only) {
	static void *(*copy_list)(void *, unsigned *), *(*m_name)(void *);
	static const char *(*s_name)(void *);
	char t[460];
	void *c, **ml;
	unsigned n, i;
	size_t l;
	int pass, part;
	if (!copy_list) {
		copy_list = (void *(*)(void *, unsigned *))dlsym(RTLD_DEFAULT, "class_copyMethodList");
		m_name = (void *(*)(void *))dlsym(RTLD_DEFAULT, "method_getName");
		s_name = (const char *(*)(void *))dlsym(RTLD_DEFAULT, "sel_getName");
	}
	if (!copy_list || !m_name || !s_name || !oc_class || !(c = oc_class(cn))) return;
	for (pass = 0; pass < 2; pass++) {
		n = 0;
		if (!(ml = (void **)copy_list(pass ? oc_classof(c) : c, &n))) continue;
		for (i = 0, l = 0, part = 1; i <= n; i++) {
			const char *s = i < n ? s_name(m_name(ml[i])) : NULL;
			if (s && only) { /* (0.1.47) only names with one of these in them */
				int k, hit = 0;
				for (k = 0; only[k]; k++) hit |= strstr(s, only[k]) != NULL;
				if (!hit) continue;
			}
			if (l && (!s || l + strlen(s) + 2 >= sizeof t - 8)) {
				if (only) note(2, "screen: %s's %s (%d): %s", cn, pass ? "class methods" : "methods", part++, t);
				else note(0, "window server: %s's %s (%d): %s", cn, pass ? "class methods" : "methods", part++, t);
				l = 0;
			}
			if (s) l += fmt_(t + l, sizeof t - l, "%s%s", l ? " " : "", s);
		}
		free(ml);
	}
}

/* the screen finder's ways (each makes a screen if its part is in the phone), as they were, and watched */
#define N_OF 8
static void **of_list;        /* the list, in QuartzCore's data */
static void *of_real[N_OF];   /* its ways (functions) */
static char of_what[N_OF][40]; /* their names: "M2CLCDDisplay" (-> ::open) */
static int n_of, of_watched;
static volatile int of_calls; /* times the screen finder tried one */
static int of_traced[N_OF];   /* times each way was traced (0.1.28: its first try only) */
static void save_log(void);

static void *of_try(int i, int helper) {
	char k[160];
	uint32_t f[6];
	int nf = callers(f, 6), tr = !of_traced[i]++;
	void *r;
	if (!helper) of_calls++;
	note_from(f, nf, "window server: %s tries %s", helper ? "the helper" : "the screen finder", of_what[i]);
	if (!strcmp(of_what[i], "M2CLCDDisplay")) save_log(); /* (in case the phone stops in it) */
	if (tr) tr_begin(of_what[i]);
	r = ((void *(*)(void))of_real[i])();
	if (tr) tr_end();
	note(0, "window server: %s: %s", of_what[i], r ? qc_kind(r, k, sizeof k) : "none (not there, or it failed)");
	if (r) save_log();
	return r;
}

static void *of_w0(void) { return of_try(0, 0); }
static void *of_w1(void) { return of_try(1, 0); }
static void *of_w2(void) { return of_try(2, 0); }
static void *of_w3(void) { return of_try(3, 0); }
static void *of_w4(void) { return of_try(4, 0); }
static void *of_w5(void) { return of_try(5, 0); }
static void *of_w6(void) { return of_try(6, 0); }
static void *of_w7(void) { return of_try(7, 0); }
static void *(*const of_w[N_OF])(void) = {of_w0, of_w1, of_w2, of_w3, of_w4, of_w5, of_w6, of_w7};

/* finds the list (once) and puts a watch on each of its ways: a note when it's tried, and what it made */
static void finder_watch(void) {
	static int done;
	char nm[200], list[240];
	size_t l = 0, nl;
	uintptr_t a, p;
	int i;
	if (done) return;
	done = 1;
	if (!qc_open()) {
		note(0, "window server: QuartzCore's names can't be read here");
		return;
	}
	if (!(a = qc_named("_detectDisplays]E10open_funcs", 1)) || (a & 3)) {
		note(0, "window server: the screen finder's list isn't there");
		return;
	}
	of_list = (void **)a;
	for (i = 0; i < N_OF; i++) {
		p = (uintptr_t)of_list[i];
		if (!qc_code(p) || !qc_name_at(p, 1, nm, sizeof nm) || (nl = strlen(nm)) < 7 || strcmp(nm + nl - 6, "::open")) break;
		nm[nl - 6] = 0;
		fmt_(of_what[i], sizeof of_what[i], "%s", qc_short(nm));
		of_real[i] = (void *)p;
		l += fmt_(list + l, sizeof list - l, "%s%s", i ? ", " : "", of_what[i]);
	}
	if (!(n_of = i)) {
		note(0, "window server: the screen finder's list has none of its ways");
		return;
	}
	if (qc_data(a) && qc_data(a + 4u * (unsigned)n_of - 1)) {
		for (i = 0; i < n_of; i++) set_ptr(&of_list[i], (void *)of_w[i]);
		for (of_watched = 1, i = 0; i < n_of; i++)
			if (of_list[i] != (void *)of_w[i]) of_watched = 0;
	}
	note(0, "window server: the screen finder's ways: %s (%s)", list, of_watched ? "watched" : "can't watch them");
}

/* a screen (r: what the 3GS's way made) given to the window server ws, as the screen finder would: its server
 * (new_server), a CAWindowServerDisplay for that, added; then the server takes the drawing that's there already */
static void screen_add(void *ws, void *r) {
	void *(*send3)(void *, void *, void *) = (void *(*)(void *, void *, void *))oc_send;
	char k[160], nm[200];
	void *s = NULL, *c, *wd;
	const uintptr_t *vt;
	uintptr_t ac;
	int i;
	qc_kind(r, k, sizeof k);
	if (ends(k, "Server"))
		s = r;
	else if (!ends(k, "Display")) {
		note(0, "window server: the helper's screen is %s: not used", k);
		return;
	} else {
		for (vt = *(const uintptr_t *const *)r, i = 0; i < 48 && !s; i++)
			if (qc_code(vt[i]) && qc_name_at(vt[i], 1, nm, sizeof nm) && ends(nm, "::new_server")) {
				s = ((void *(*)(void *))vt[i])(r);
				note(0, "window server: its server (%s): %s", qc_short(nm), s ? qc_kind(s, k, sizeof k) : "none");
				if (!s) return;
			}
		if (!s) {
			note(0, "window server: %s has no new_server", k);
			return;
		}
	}
	if (!(c = oc_class("CAWindowServerDisplay")) || !oc_imethod(c, oc_sel("_initWithCADisplayServer:"))) {
		note(0, "window server: no CAWindowServerDisplay _initWithCADisplayServer: to make the screen with");
		methods_note("CAWindowServerDisplay", NULL);
		return;
	}
	if (!(wd = send3(oc_send(c, oc_sel("alloc")), oc_sel("_initWithCADisplayServer:"), s))) {
		note(0, "window server: CAWindowServerDisplay made nothing from it");
		return;
	}
	send3(ws, oc_sel("addDisplay:"), wd);
	oc_send(wd, oc_sel("release"));
	if ((ac = qc_func("CA::WindowServer::Server::attach_contexts"))) ((void (*)(void *))ac)(s);
	note(0, "window server: screens after the helper made one: %ld%s", screens_of(ws), ac ? "" : " (no attach_contexts)");
	save_log();
}

/* the screen finder tried none of its ways (or that can't be seen): the helper tries the 3GS's screen, once */
static void helper_open(void *ws) {
	static int done;
	void *r;
	int i;
	if (done || !n_of) return;
	done = 1;
	for (i = 0; i < n_of && strcmp(of_what[i], "M2CLCDDisplay"); i++)
		;
	if (i == n_of) {
		note(0, "window server: the screen finder has no 3GS screen way (M2CLCDDisplay)");
		return;
	}
	if ((r = of_try(i, 1))) screen_add(ws, r);
}

/* the finder found no screen: the helper looks for the 3GS's display controller itself, as the finder's way does but
 * with its own calls (which dyld doesn't send to the helper's functions: only the converter can swap it), traced */
static void self_test(void) {
	static int done;
	char c[128];
	io_service_t s;
	if (done++) return;
	tr_begin("the helper's own find of AppleM2CLCD");
	s = IOServiceGetMatchingService(MACH_PORT_NULL, IOServiceMatching("AppleM2CLCD"));
	tr_end();
	cls(s, c);
	note(0, "window server: the helper's own find of AppleM2CLCD (the converter's way): %s", c);
	if (s) IOObjectRelease(s);
}

static void h_detect(void *self, void *cmd) {
	uint32_t f[8];
	int nf = callers(f, 8), was;
	long n;
	finder_watch();
	was = of_calls;
	note_from(f, nf, "window server: looks for screens (_detectDisplays), has %ld", screens_of(self));
	((void (*)(void *, void *))hk[H_DETECT].orig)(self, cmd);
	n = screens_of(self);
	note(0, "window server: looked, screens: %ld%s", n, of_watched && of_calls == was ? " (it tried none of its ways)" : "");
	if (n == 0 && (!of_watched || of_calls == was)) {
		static int once;
		if (of_watched && !once++) methods_note("CAWindowServer", NULL);
		helper_open(self);
	}
	if (n == 0 && screens_of(self) == 0) self_test();
}

static void h_add(void *self, void *cmd, void *d) {
	char nm[128];
	uint32_t f[8];
	int nf = callers(f, 8);
	nm[0] = 0;
	if (d && answers(d, "name")) text_of(oc_send(d, oc_sel("name")), nm, sizeof nm);
	note_from(f, nf, "window server: a screen added: %s", nm[0] ? nm : "?");
	((void (*)(void *, void *, void *))hk[H_ADD].orig)(self, cmd, d);
}

static void h_launch(void *self, void *cmd, void *app) {
	void *ui = oc_class("UIApplication");
	long n;
	if (!ws_running()) { /* UIKit didn't start it: start it here, as UIKit would */
		if (ui && oc_cmethod(ui, oc_sel("_startWindowServerIfNecessary"))) oc_send(ui, oc_sel("_startWindowServerIfNecessary"));
		if (!ws_running() && oc_class("CAWindowServer") && oc_cmethod(oc_class("CAWindowServer"), oc_sel("server"))) {
			note(0, "window server: still not running when SpringBoard starts: the helper starts it");
			oc_send(oc_class("CAWindowServer"), oc_sel("server"));
		}
	}
	n = ws_look("when SpringBoard starts");
	note(0, "window server: SpringBoard starts, screens: %ld", n);
	if (n > 0 && looks && !resized && ui && oc_cmethod(ui, oc_sel("_startWindowServerIfNecessary")))
		oc_send(ui, oc_sel("_startWindowServerIfNecessary")); /* the screen's size to GraphicsServices */
	((void (*)(void *, void *, void *))hk[H_LAUNCH].orig)(self, cmd, app);
}

/* watches the methods above (SpringBoard only); again later for the ones whose class isn't there yet */
static void ws_hooks_on(void) {
	static pthread_mutex_t hl = PTHREAD_MUTEX_INITIALIZER;
	static int tries;
	int i, on = 0, gone = 0, left = 0, b;
	if (hooks_done) return;
	if (strcmp(tag, "SB") || !fake_model) { /* SpringBoard only */
		hooks_done = 1;
		return;
	}
	if (!oc_class || !oc_sel || !oc_send || !oc_classof || !oc_cmethod || !oc_imethod || !oc_getimp || !oc_setimp) {
		hooks_done = 1;
		note(0, "window server: can't watch it (no Objective-C)");
		return;
	}
	b = enter(); /* (a getenv from in here doesn't come back here) */
	pthread_mutex_lock(&hl);
	for (i = 0; i < N_HOOKS && !hooks_done; i++) {
		void *c, *m = NULL, *sel;
		if (hk[i].st) {
			if (hk[i].st == 1) on++;
			else gone++;
			continue;
		}
		if (!(c = oc_class(hk[i].cls))) {
			left++;
			continue;
		}
		sel = oc_sel(hk[i].sel);
		if (hk[i].meta) m = oc_cmethod(c, sel);
		if (!m && hk[i].meta != 1) m = oc_imethod(c, sel);
		if (!m || !(hk[i].orig = oc_getimp(m))) {
			hk[i].st = 2, gone++;
			note(0, "window server: can't watch %s %s (not there)", hk[i].cls, hk[i].sel);
			continue;
		}
		(void)oc_setimp(m, hk[i].imp);
		hk[i].st = 1, on++;
	}
	if (!hooks_done && (!left || ++tries >= 200)) {
		hooks_done = 1;
		note(0, "window server: watched: %d of %d ways (%d not there)%s", on, N_HOOKS, gone, left ? " (some classes never came)" : "");
		{ /* (0.1.47) */
			static const char *const words[] = {"Dim", "dim", "Idle", "idle", "Lock", "lock", "acklight", NULL};
			note(2, "screen: the lock screen's dimming skipped at: %s%s%s%s%s%s%s%s(0.1.47, 0.1.48)", hk[H_DIMF].st == 1 ? "dimTimerFired " : "",
			     hk[H_DIMF1].st == 1 ? "dimTimerFired: " : "", hk[H_DIMS].st == 1 ? "dimScreen: " : "", hk[H_ALOCK].st == 1 ? "autoLock " : "",
			     hk[H_IDLE].st == 1 ? "didIdle " : "", hk[H_BLACK].st == 1 ? "dimToBlack " : "", hk[H_SBDIM].st == 1 ? "dim " : "",
			     hk[H_TOFF].st == 1 ? "turnOffBacklightAfterDelay " : "");
			methods_note("SBAwayController", words);
			methods_note("SpringBoard", words);
		}
	}
	pthread_mutex_unlock(&hl);
	leave(b);
}

/* ---------- 0.1.32: what OpenGL ES tells CoreAnimation, and its drawing contexts ---------- */

static volatile int gl_lines = 16; /* notes left */
static void (*gl_geti)(unsigned, int *);
static const char *(*gl_gets)(unsigned);

static const char *gl_name(unsigned p) {
	switch (p) {
	case 0x84E2: return "GL_MAX_TEXTURE_UNITS";
	case 0x0D33: return "GL_MAX_TEXTURE_SIZE";
	case 0x8872: return "GL_MAX_TEXTURE_IMAGE_UNITS";
	case 0x84E8: return "GL_MAX_RENDERBUFFER_SIZE";
	case 0x0D3A: return "GL_MAX_VIEWPORT_DIMS";
	case 0x1F00: return "GL_VENDOR";
	case 0x1F01: return "GL_RENDERER";
	case 0x1F02: return "GL_VERSION";
	case 0x1F03: return "GL_EXTENSIONS";
	default: return NULL;
	}
}

/* a drawing context is current on this thread (EAGLContext's currentContext): 1 yes, 0 no, -1 can't ask */
static int gl_cur(void) {
	void *c = oc_class && oc_sel && oc_send && oc_cmethod ? oc_class("EAGLContext") : NULL;
	if (!c || !oc_cmethod(c, oc_sel("currentContext"))) return -1;
	return oc_send(c, oc_sel("currentContext")) != NULL;
}

/* CoreAnimation asks OpenGL ES its limits (two texture units at least, or it draws nothing): what it's told */
static void t_glGetIntegerv(unsigned p, int *v) {
	const char *n;
	int c, b;
	if (!gl_geti) gl_geti = (void (*)(unsigned, int *))dlsym(RTLD_DEFAULT, "glGetIntegerv");
	if (!gl_geti) return;
	gl_geti(p, v);
	if (gl_lines <= 0 || !v || !ready || busy()) return;
	gl_lines--;
	b = enter();
	n = gl_name(p), c = gl_cur();
	if (n) note(2, "gpu gl: glGetIntegerv(%s): %d%s", n, *v, c ? "" : " (no drawing context is current)");
	else note(2, "gpu gl: glGetIntegerv(%x): %d%s", p, *v, c ? "" : " (no drawing context is current)");
	leave(b);
}

static const char *t_glGetString(unsigned p) {
	const char *r, *n;
	char t[161];
	int b;
	if (!gl_gets) gl_gets = (const char *(*)(unsigned))dlsym(RTLD_DEFAULT, "glGetString");
	if (!gl_gets) return NULL;
	r = gl_gets(p);
	if (gl_lines <= 0 || !ready || busy()) return r;
	gl_lines--;
	b = enter();
	n = gl_name(p);
	cpy(t, sizeof t, r ? r : "none");
	if (n) note(2, "gpu gl: glGetString(%s): %s%s", n, t, !r && !gl_cur() ? " (no drawing context is current)" : "");
	else note(2, "gpu gl: glGetString(%x): %s", p, t);
	leave(b);
	return r;
}

/* a drawing context made (CoreAnimation's, for the screen): or nil */
static void *h_eagl_init(void *self, void *cmd, unsigned api, void *props) {
	static volatile int n;
	void *r = ((void *(*)(void *, void *, unsigned, void *))hk[H_EAGL_INIT].orig)(self, cmd, api, props);
	if (n < 6) {
		n++;
		note(2, "gpu gl: EAGLContext initWithAPI:%u properties: (%d): %s", api, n, r ? "made" : "nil (no drawing context)");
	}
	return r;
}

static signed char h_eagl_cur(void *self, void *cmd, void *ctx) {
	static volatile int n;
	signed char r = ((signed char (*)(void *, void *, void *))hk[H_EAGL_CUR].orig)(self, cmd, ctx);
	if (n < 6) {
		n++;
		note(2, "gpu gl: EAGLContext setCurrentContext: (%d, %s): %s", n, ctx ? "a context" : "none", r ? "yes" : "no");
	}
	return r;
}

/* (0.1.66) CoreAnimation said "need two or more texture units" and drew nothing, but what iOS 3's OpenGL ES told it
 * was never seen (iOS 4's says 8). So SpringBoard asks iOS 3's own OpenGL ES once, as CoreAnimation would: a drawing
 * context of each kind (OpenGL ES 1 and 2), made current on this thread, its limits and names, then let go. Only asked:
 * nothing is changed. If SpringBoard stops while it asks, the mark says "gpuask" and the next start doesn't ask */
static int gpu_noask;
static void scr_mark_set(const char *t);

/* (0.1.68) the real test: does the chip draw for iOS 3? With the helper's OpenGL ES 2 context current (0.1.69: 2, as
 * gpuprobe's test under iOS 4, so their calls can be compared word by word; 0.1.68's was 1), a 16x16
 * picture of its own (not the screen), cleared to one color by the chip, then its first dot read back. The right color
 * back means the chip did the work; if SpringBoard stops here, the mark says "gpuask" and the next start doesn't ask */
/* (0.1.74) off: in 0.1.68-0.1.73 iOS 3's driver always stopped SpringBoard in glClear, even with the picture's call
 * (call 8) sent exactly as iOS 4's own; iOS 3's driver and iOS 4's kernel don't share the chip's memory the same way */
static int gpu_draw_on = 0;
static void gpu_draw2(unsigned (*gerr)(void)) {
	void (*gen_fb)(int, unsigned *) = (void (*)(int, unsigned *))dlsym(RTLD_DEFAULT, "glGenFramebuffers");
	void (*gen_rb)(int, unsigned *) = (void (*)(int, unsigned *))dlsym(RTLD_DEFAULT, "glGenRenderbuffers");
	void (*bind_fb)(unsigned, unsigned) = (void (*)(unsigned, unsigned))dlsym(RTLD_DEFAULT, "glBindFramebuffer");
	void (*bind_rb)(unsigned, unsigned) = (void (*)(unsigned, unsigned))dlsym(RTLD_DEFAULT, "glBindRenderbuffer");
	void (*storage)(unsigned, unsigned, int, int) = (void (*)(unsigned, unsigned, int, int))dlsym(RTLD_DEFAULT, "glRenderbufferStorage");
	void (*attach)(unsigned, unsigned, unsigned, unsigned) =
		(void (*)(unsigned, unsigned, unsigned, unsigned))dlsym(RTLD_DEFAULT, "glFramebufferRenderbuffer");
	unsigned (*status)(unsigned) = (unsigned (*)(unsigned))dlsym(RTLD_DEFAULT, "glCheckFramebufferStatus");
	void (*del_fb)(int, const unsigned *) = (void (*)(int, const unsigned *))dlsym(RTLD_DEFAULT, "glDeleteFramebuffers");
	void (*del_rb)(int, const unsigned *) = (void (*)(int, const unsigned *))dlsym(RTLD_DEFAULT, "glDeleteRenderbuffers");
	void (*color)(float, float, float, float) = (void (*)(float, float, float, float))dlsym(RTLD_DEFAULT, "glClearColor");
	void (*clear)(unsigned) = (void (*)(unsigned))dlsym(RTLD_DEFAULT, "glClear");
	void (*readp)(int, int, int, int, unsigned, unsigned, void *) =
		(void (*)(int, int, int, int, unsigned, unsigned, void *))dlsym(RTLD_DEFAULT, "glReadPixels");
	unsigned fb = 0, rb = 0, st, e0, e1;
	unsigned char px[4] = {1, 2, 3, 4};
	if (!gen_fb || !gen_rb || !bind_fb || !bind_rb || !storage || !attach || !status || !del_fb || !del_rb || !color || !clear || !readp) {
		note(2, "gpu draw: the helper's drawing test: a part of OpenGL ES isn't there (0.1.69)");
		return;
	}
	gpu_testing = 1;
	gen_fb(1, &fb), bind_fb(0x8d40u, fb);                   /* GL_FRAMEBUFFER */
	gen_rb(1, &rb), bind_rb(0x8d41u, rb);                   /* GL_RENDERBUFFER_OES */
	storage(0x8d41u, 0x8058u, 16, 16);                      /* GL_RGBA8 */
	attach(0x8d40u, 0x8ce0u, 0x8d41u, rb);                  /* GL_COLOR_ATTACHMENT0_OES */
	st = status(0x8d40u);
	e0 = gerr();
	note(2, "gpu draw: the helper's own 16x16 picture (OpenGL ES 2): %s (%x, error %x); now the chip clears it and the helper reads it (0.1.69)",
	     st == 0x8cd5u ? "ready" : "not ready", st, e0);
	gmaps_note("after the picture was made"); /* (0.1.72: compare with gpuprobe's under iOS 4) */
	if (st == 0x8cd5u) {
		save_log(); /* (if the chip never answers, this much is kept) */
		color(0.25f, 0.5f, 0.75f, 1.0f);
		clear(0x4000u);                                     /* GL_COLOR_BUFFER_BIT */
		readp(0, 0, 1, 1, 0x1908u, 0x1401u, px);            /* GL_RGBA, GL_UNSIGNED_BYTE */
		e1 = gerr();
		note(2, "gpu draw: the chip's answer: %u %u %u %u (error %x); wanted about 64 128 191 255: %s (0.1.69)",
		     px[0], px[1], px[2], px[3], e1,
		     px[0] >= 60 && px[0] <= 68 && px[1] >= 124 && px[1] <= 132 && px[2] >= 187 && px[2] <= 195 && px[3] == 255 ?
		     "THE CHIP DREW IT" : "not drawn");
	}
	bind_fb(0x8d40u, 0), bind_rb(0x8d41u, 0);
	del_fb(1, &fb), del_rb(1, &rb);
	gpu_testing = 0;
}

static void gpu_ask3(void) {
	static int done;
	void (*geti)(unsigned, int *) = (void (*)(unsigned, int *))dlsym(RTLD_DEFAULT, "glGetIntegerv");
	const char *(*gets)(unsigned) = (const char *(*)(unsigned))dlsym(RTLD_DEFAULT, "glGetString");
	unsigned (*gerr)(void) = (unsigned (*)(void))dlsym(RTLD_DEFAULT, "glGetError");
	void *ec, *old, *c;
	unsigned api;
	if (done++ || gpu_noask || !oc_class) return;
	ec = oc_class("EAGLContext");
	if (!geti || !gets || !gerr || !ec || !oc_cmethod(ec, oc_sel("setCurrentContext:")) || !oc_cmethod(ec, oc_sel("currentContext"))) {
		note(2, "gpu gl: the helper asks iOS 3's OpenGL ES: it isn't there (0.1.66)");
		return;
	}
	scr_mark_set("gpuask");
	old = oc_send(ec, oc_sel("currentContext"));
	{ /* (0.1.67) what OpenGL ES says with the thread's own context (none, here): what CoreAnimation got, if it had none */
		int tu = -1;
		unsigned e;
		geti(0x84e2u, &tu);
		e = gerr();
		note(2, "gpu gl: asked with %s current: texture units %d (error %x) (0.1.67)", old ? "a context" : "no context", tu, e);
	}
	{ /* (0.1.68) its ways to be made current, in the gpu notes (0.1.67's were left out of all in 1) */
		static const char *const w[] = {"urrent", "hare", "ender", "rawable", "resent", "API", "nit", NULL};
		methods_note("EAGLContext", w), methods_note("EAGLSharegroup", w);
	}
	for (api = 1; api <= 2; api++) {
		char r[3][100];
		int tu = -1, ts = -1, rb = -1, k;
		unsigned e0, e1;
		signed char ok;
		c = oc_send(ec, oc_sel("alloc"));
		c = c ? ((void *(*)(void *, void *, unsigned long))oc_send)(c, oc_sel("initWithAPI:"), api) : NULL;
		if (!c) {
			note(2, "gpu gl: the helper asks iOS 3's OpenGL ES %u: no drawing context made (0.1.66)", api);
			continue;
		}
		ok = ((signed char (*)(void *, void *, void *))oc_send)(ec, oc_sel("setCurrentContext:"), c);
		e0 = gerr();
		geti(api == 1 ? 0x84e2u : 0x8872u, &tu); /* GL_MAX_TEXTURE_UNITS (1), GL_MAX_TEXTURE_IMAGE_UNITS (2) */
		geti(0x0d33u, &ts);                       /* GL_MAX_TEXTURE_SIZE */
		geti(0x84e8u, &rb);                       /* GL_MAX_RENDERBUFFER_SIZE */
		e1 = gerr();
		for (k = 0; k < 3; k++) {
			const char *t = gets(0x1f00u + (unsigned)k); /* GL_VENDOR, GL_RENDERER, GL_VERSION */
			cpy(r[k], sizeof r[k], t ? t : "none");
		}
		note(2, "gpu gl: iOS 3's OpenGL ES %u, asked by the helper: made current %s (error %x); texture units %d, texture size %d, "
		     "renderbuffer size %d (error %x); %s / %s / %s (0.1.66)", api, ok ? "yes" : "no", e0, tu, ts, rb, e1, r[0], r[1], r[2]);
		if (api == 2 && ok && gpu_draw_on) gpu_draw2(gerr); /* (0.1.69: 2) (0.1.74: off, see gpu_draw_on) */
		(void)((signed char (*)(void *, void *, void *))oc_send)(ec, oc_sel("setCurrentContext:"), old);
		oc_send(c, oc_sel("release"));
	}
	scr_mark_set("ok");
}

/* ---------- 0.1.32: the screen, drawn with the main chip ---------- */

/* iOS 3's own way to draw the screen (CoreAnimation, through its graphics chip driver) draws nothing on the iPhone 4
 * yet. So if nothing has opened the screen (its framebuffer: AppleCLCD) SCR_WAIT s after SpringBoard started, the
 * helper draws SpringBoard's windows itself, with the main chip: CoreGraphics draws each window's layers
 * (renderInContext:, the way a screenshot is made) straight into the screen's picture memory (layer 0's own, which
 * IOMobileFramebuffer gives), 2x (iOS 3 draws 320x480 points; the iPhone 4's screen has 640x960 dots), the lowest
 * window first. At most 4 pictures a second, and never more than a third of the time. Only SpringBoard's own windows
 * (the lock screen, the home screen): the apps draw in programs of their own. Each step is noted ("screen: ..."), and
 * the screen's calls and its picture memory's word by word. If SpringBoard stops while the helper draws, the mark
 * (scr_mark) says so and the next start doesn't draw (ios3_boot go takes it away). If iOS 3's own way opens the screen
 * after all, the helper stops drawing. */
#define SCR_WAIT 6    /* s after SpringBoard started (0.1.41: was 25; the light goes off at about 26) */
#define SCR_TICK 0.1 /* s between the timer's looks (0.1.50: was 0.25) */
static const char *scr_mark = "/private/var/log/thr0wback-screen.txt"; /* "drawing ...": SpringBoard may have stopped then */

typedef struct {
	float x, y, w, h;
} scr_rect; /* CGRect (CGFloat is a float on these phones) */

/* (0.1.46) iOS 3 laid itself out for a screen 640 points wide (the iPhone 4's dots), so it all looked tiny: where it
 * asks the screen's size, a size over 480 wide is halved (the 3GS's 320x480 points); the helper draws it 2x */
static void half_rect(scr_rect *r, const char *what, int i) {
	static int said[3];
	scr_rect o = *r;
	if (r->w < 480.0f || r->w > 4096.0f || r->h < 300.0f || r->h > 4096.0f) return;
	r->x *= 0.5f, r->y *= 0.5f, r->w *= 0.5f, r->h *= 0.5f;
	if (said[i]++ < 2)
		note(2, "screen: iOS 3 asked its size (%s): %d,%d %dx%d: told %d,%d %dx%d, a 3GS's (0.1.46)", what, (int)o.x, (int)o.y,
		     (int)o.w, (int)o.h, (int)r->x, (int)r->y, (int)r->w, (int)r->h);
}
static void h_dbounds(void *r, void *self, void *cmd) {
	((void (*)(void *, void *, void *))hk[H_DBOUNDS].orig)(r, self, cmd);
	half_rect((scr_rect *)r, "the window server's screen", 0);
}
static void h_sbounds(void *r, void *self, void *cmd) {
	((void (*)(void *, void *, void *))hk[H_SBOUNDS].orig)(r, self, cmd);
	half_rect((scr_rect *)r, "UIScreen bounds", 1);
}
static void h_sframe(void *r, void *self, void *cmd) {
	((void (*)(void *, void *, void *))hk[H_SFRAME].orig)(r, self, cmd);
	half_rect((scr_rect *)r, "UIScreen applicationFrame", 2);
}

/* (0.1.56) a layer changed: a new picture is needed (not while the helper draws: its own drawing changes some). Then
 * the real one, with the words it was given (all of them: none of these takes more than 18, a 3D turn's 16 at most) */
static volatile sig_atomic_t scr_in; /* (declared again below) */
static unsigned scr_sames; /* (0.1.75) how many */
static int scr_same; /* (0.1.75) the last picture was the same as the one before it (nothing on the screen moved) */
static volatile int scr_dirty = 1;
static unsigned dirty_n;
static unsigned dirty_by[N_HOOKS]; /* (0.1.75) which change, how many times */
static void *hk_sel[N_HOOKS];
static void h_dirty(void *self, void *cmd, DW a0, DW a1, DW a2, DW a3, DW a4, DW a5, DW a6, DW a7, DW a8, DW a9, DW a10, DW a11,
                    DW a12, DW a13, DW a14, DW a15, DW a16, DW a17) {
	int i;
	if (!scr_in) scr_dirty = 1, dirty_n++;
	for (i = H_DIRTY0; i <= H_DIRTY_LAST; i++) {
		if (!hk_sel[i]) hk_sel[i] = oc_sel(hk[i].sel);
		if (hk_sel[i] == cmd && hk[i].orig) {
			if (!scr_in) dirty_by[i]++;
			((void (*)(void *, void *, DW, DW, DW, DW, DW, DW, DW, DW, DW, DW, DW, DW, DW, DW, DW, DW, DW, DW))hk[i].orig)(
			    self, cmd, a0, a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12, a13, a14, a15, a16, a17);
			return;
		}
	}
}

/* (0.1.47) the lock screen's dimming, skipped */
static void h_nodim(void *self, void *cmd, void *a) {
	static int said;
	static const char *(*s_name)(void *);
	(void)self, (void)a;
	if (!s_name) s_name = (const char *(*)(void *))dlsym(RTLD_DEFAULT, "sel_getName");
	if (said++ < 8) note(2, "screen: iOS 3 wanted to dim the screen (%s): skipped, the screen stays on (0.1.47)", s_name ? s_name(cmd) : "?");
}
static void h_dimscreen(void *self, void *cmd, int yes) {
	static int said;
	if (yes & 0xff) {
		if (said++ < 4) note(2, "screen: iOS 3 wanted to dim the screen (dimScreen: YES): skipped, the screen stays on (0.1.47)");
		return;
	}
	((void (*)(void *, void *, int))hk[H_DIMS].orig)(self, cmd, yes);
}
/* --- blank start --- */
/* (0.1.130) why the power button froze the screen: 2.55's report has SpringBoard's main thread in lockButtonUp: ->
 * dimScreen: -> setBacklightFactor: -> -[CAWindowServerDisplay setBlanked:] -> CA::WindowServer::Server::set_blanked,
 * waiting for iOS 3's window server to say its screen is blank. It never does: the helper draws the screen, not that
 * server. So a "blank" isn't passed on, and neither is the "not blank" after it: for the server nothing changed */
static int blank_held; /* a "blank" was kept from it */
static void h_blank(void *self, void *cmd, int yes) {
	static int said;
	yes = (yes & 0xff) != 0;
	if (yes || blank_held) {
		blank_held = yes;
		if (said++ < 20) note(2, "screen: iOS 3 wanted its window server's screen %s: not passed on, it never answers (%d) (0.1.130)", yes ? "blank" : "back", said), save_log();
		return;
	}
	((void (*)(void *, void *, int))hk[H_BLANK].orig)(self, cmd, 0);
}
/* --- blank end --- */

static struct {
	/* IOMobileFramebuffer's, CoreSurface's, CoreGraphics' (dlsym: none is one of the helper's imports) */
	int (*main_display)(void **), (*default_surface)(void *, int, void **), (*display_size)(void *, float *);
	int (*swap_begin)(void *, int *), (*swap_layer)(void *, int, void *, scr_rect, scr_rect, int), (*swap_end)(void *);
	int (*lock)(void *, unsigned), (*unlock)(void *);
	void *(*base)(void *);
	unsigned (*width)(void *), (*height)(void *), (*row)(void *), (*format)(void *);
	void *(*rgb)(void), *(*bitmap)(void *, size_t, size_t, size_t, size_t, void *, uint32_t);
	void (*rgb_release)(void *), (*ctx_release)(void *), (*save)(void *), (*restore)(void *);
	void (*translate)(void *, float, float), (*scale)(void *, float, float), (*color)(void *, float, float, float, float);
	void (*fill)(void *, scr_rect);
	double (*now)(void); /* CoreFoundation's (scr_arm) */
	int (*sync)(int);
	int loaded;
	void *fb, *surf, *ctx, *at; /* the screen, its picture memory, CoreGraphics' drawing place in it, the memory's address */
	unsigned w, h, bpr;
	uint32_t info; /* CoreGraphics' bitmap info for its format */
	int state; /* 0 not started, 1 drawing, -1 not drawing (noted why) */
	int frames, fails, shown, mark_err;
	double next, total; /* when the next picture may be, the time they all took */
	/* (0.1.33) the iOS 4 way: the screen's connection (opened with type 0) and the picture memory's (IOSurfaceRoot),
	 * the screen's picture memory's number; the helper's own picture (copied to the screen's at once), its size */
	io_connect_t fbc, src;
	uint32_t sid;
	int way4, lk_ok, noswap;
	/* (0.1.34) the screen's light: left alone (SpringBoard stopped while the helper set it); what it was set to; how
	 * many times; pictures that were all black (color bars shown instead) */
	int nolight, lit_sets, blacks, unblack;
	long lit_to;
	void *off;
	size_t size;
} scr;
static volatile sig_atomic_t scr_in; /* drawing now */

/* (0.1.76) iOS 3's animations (an app zooming open or closed, icons flying, a switch sliding) only move the picture on
 * the way, its "presentation" copy: the layers themselves already have where they end up, and the helper drew those, so
 * an app just appeared with no animation. Until each animation is over (its length, at most 2 s), the helper draws
 * the moving copy, a picture as soon as it can */
static int scr_is_app; /* (declared again below) */
static double anim_until, anim_start;
static unsigned anim_n, anim_pics;
static int scr_noanim; /* SpringBoard stopped while the helper drew an animation's moving copy (this start): it doesn't */
static int sp_off; /* (0.1.83) SpringBoard stopped while the helper saved the home screen's pages (this start): no swipe trick */
static int scr_animating(void) { return anim_until > 0 && !scr_noanim && !scr_is_app && scr.now && scr.now() < anim_until; }
static void h_anim(void *self, void *cmd, void *anim, void *key) {
	double d = 0.25;
	if (anim && answers(anim, "duration")) d = ((double (*)(void *, void *))oc_send)(anim, oc_sel("duration"));
	if (!(d > 0.0)) d = 0.25; /* (CoreAnimation's own default) */
	if (d > 2.0) d = 2.0;
	if (scr.now) {
		double t = scr.now();
		if (t >= anim_until) anim_start = t;
		if (t + d + 0.15 > anim_until) anim_until = t + d + 0.15;
	}
	anim_n++;
	scr_dirty = 1;
	if (hk[H_ANIM].orig) ((void (*)(void *, void *, void *, void *))hk[H_ANIM].orig)(self, cmd, anim, key);
}

static volatile sig_atomic_t sw_in; /* (0.1.51) the swap thread in a swap now */
static pthread_mutex_t swk = PTHREAD_MUTEX_INITIALIZER; /* (0.1.53) a copy and a swap never at the same time */
/* (0.1.53) a picture took 600-900 ms at 640x960: drawn at half size (320x480, as a 3GS), each dot made 2x2 after */
static int app_blacks; /* (0.1.65) black pictures in a row (an app that's opening or closing) */
static struct { void *buf, *ctx, *prev; unsigned w, h, bpr; } hf; /* (0.1.54: prev, the one before: the same, nothing done) */
/* (0.1.77) the rows of the half-size picture that changed since the one before (y0 to y1, both in): only they are made
 * big and copied to the screen. All of it when there's no picture before */
static unsigned hf_y0, hf_y1;
static int hf_full = 1; /* the helper's own big picture isn't the last one made big (color bars, a black one): all of it next time */
static unsigned long band_rows, band_all; /* how many rows were made big and copied, of how many there were */
static const char *volatile scr_stage = "drawing"; /* (0.1.33) what it does then, for the mark: "drawing", "swap" */

#define SCRF(f, i, n, must) \
	if (!(scr.f = (__typeof__(scr.f))dlsym(l[i], n)) && (must)) { \
		note(2, "screen: iOS 3 has no %s", n); \
		return 0; \
	}

/* the functions; 0 (noted) if one that's needed isn't there */
static int scr_load(void) {
	static const char *const libs[3] = {"/System/Library/PrivateFrameworks/IOMobileFramebuffer.framework/IOMobileFramebuffer",
	                                    "/System/Library/PrivateFrameworks/CoreSurface.framework/CoreSurface",
	                                    "/System/Library/Frameworks/CoreGraphics.framework/CoreGraphics"};
	void *l[3];
	int i;
	if (scr.loaded) return 1;
	for (i = 0; i < 3; i++)
		if (!(l[i] = dlopen(libs[i], RTLD_LAZY))) {
			note(2, "screen: can't load %s", strrchr(libs[i], '/') + 1);
			return 0;
		}
	SCRF(main_display, 0, "IOMobileFramebufferGetMainDisplay", 0); /* (0.1.119) not in iOS 2: only iOS 3's way needs it */
	SCRF(default_surface, 0, "IOMobileFramebufferGetLayerDefaultSurface", 1);
	SCRF(display_size, 0, "IOMobileFramebufferGetDisplaySize", 0);
	SCRF(swap_begin, 0, "IOMobileFramebufferSwapBegin", 0);
	SCRF(swap_layer, 0, "IOMobileFramebufferSwapSetLayer", 0);
	SCRF(swap_end, 0, "IOMobileFramebufferSwapEnd", 0);
	SCRF(lock, 1, "CoreSurfaceBufferLock", 1);
	SCRF(unlock, 1, "CoreSurfaceBufferUnlock", 1);
	SCRF(base, 1, "CoreSurfaceBufferGetBaseAddress", 1);
	SCRF(width, 1, "CoreSurfaceBufferGetWidth", 1);
	SCRF(height, 1, "CoreSurfaceBufferGetHeight", 1);
	SCRF(row, 1, "CoreSurfaceBufferGetBytesPerRow", 1);
	SCRF(format, 1, "CoreSurfaceBufferGetPixelFormatType", 0);
	SCRF(rgb, 2, "CGColorSpaceCreateDeviceRGB", 1);
	SCRF(rgb_release, 2, "CGColorSpaceRelease", 0);
	SCRF(bitmap, 2, "CGBitmapContextCreate", 1);
	SCRF(ctx_release, 2, "CGContextRelease", 0);
	SCRF(save, 2, "CGContextSaveGState", 1);
	SCRF(restore, 2, "CGContextRestoreGState", 1);
	SCRF(translate, 2, "CGContextTranslateCTM", 1);
	SCRF(scale, 2, "CGContextScaleCTM", 1);
	SCRF(color, 2, "CGContextSetRGBFillColor", 1);
	SCRF(fill, 2, "CGContextFillRect", 1);
	scr.loaded = 1;
	return 1;
}

/* the mark: what the helper does now (t: "drawing", "swap", "ok"), with " noswap" after it when it doesn't swap in
 * this start of iOS 3 (0.1.33) */
static void scr_mark_set(const char *t) {
	char b[40];
	int fd = open(scr_mark, O_WRONLY | O_CREAT | O_TRUNC, 0644); /* (go makes it, as anyone may write it: SpringBoard runs as
	                                                              * mobile, and can't make a file in /private/var/log) */
	if (fd < 0) {
		if (!scr.mark_err++)
			note(2, "screen: its mark can't be written (error %d): if SpringBoard stops while the helper draws, its next start draws again", errno);
		return;
	}
	fmt_(b, sizeof b, "%s%s%s%s%s\n", t, scr.noswap ? " noswap" : "", scr.nolight ? " nolight" : "", gpu_noask ? " noask" : "", sp_off ? " noswipe" : "");
	(void)write(fd, b, strlen(b));
	if (scr.sync) (void)scr.sync(fd);
	close(fd);
}

/* a crash while the helper draws: the mark says so (the next start doesn't draw); then the signal goes where it went
 * before (the fault comes again, there) */
static const int scr_sigs[6] = {SIGSEGV, SIGBUS, SIGILL, SIGABRT, SIGFPE, SIGTRAP};
static struct sigaction scr_was[6];
static int scr_sigs_on; /* (once: what was there before is kept) */
static void scr_sig(int s) {
	char b[64];
	const char *p;
	size_t n = 0;
	int i, fd;
	if ((scr_in || sw_in) && (fd = open(scr_mark, O_WRONLY | O_CREAT | O_TRUNC, 0644)) >= 0) { /* "<stage> (it stopped)[ noswap][ nolight]" */
		for (p = sw_in ? "swap" : scr_stage; *p && n < 16; p++) b[n++] = *p;
		for (p = " (it stopped)"; *p; p++) b[n++] = *p;
		if (scr.noswap)
			for (p = " noswap"; *p; p++) b[n++] = *p;
		if (scr.nolight)
			for (p = " nolight"; *p; p++) b[n++] = *p;
		if (sp_off)
			for (p = " noswipe"; *p; p++) b[n++] = *p;
		b[n++] = '\n';
		(void)write(fd, b, n);
		close(fd);
	}
	for (i = 0; i < 6; i++)
		if (scr_sigs[i] == s) (void)sigaction(s, &scr_was[i], NULL);
}

static void scr_sig_on(void) {
	struct sigaction a;
	int i;
	if (scr_sigs_on++) return;
	memset(&a, 0, sizeof a);
	a.sa_handler = scr_sig;
	sigemptyset(&a.sa_mask);
	for (i = 0; i < 6; i++) (void)sigaction(scr_sigs[i], &a, &scr_was[i]);
}

/* CoreGraphics' drawing place in the picture memory at b (premultiplied alpha first, scr.info's order) */
static void *scr_place(void *b) {
	void *cs = scr.rgb(), *c = cs ? scr.bitmap(b, scr.w, scr.h, 8, scr.bpr, cs, scr.info) : NULL;
	if (cs && scr.rgb_release) scr.rgb_release(cs);
	return c;
}

/* the mark at a start (0.1.33: before it, in scr_tick): 1 if SpringBoard stopped while the helper drew, last time
 * (then it doesn't draw: the next go empties the mark). If it stopped while the helper put its picture on the screen
 * (the swap), or an earlier SpringBoard in this start of iOS 3 did ("noswap"), the helper draws but doesn't swap */
static int scr_before(void) {
	char m[64];
	int fd, n;
	if ((fd = open(scr_mark, O_RDONLY)) < 0) return 0;
	n = (int)read(fd, m, sizeof m - 1);
	close(fd);
	m[n > 0 ? n : 0] = 0;
	if (!strncmp(m, "drawing", 7)) {
		note(2, "screen: SpringBoard stopped while the helper drew it, last time: no drawing now (the next start of iOS 3 tries again)");
		return 1;
	}
	if (strstr(m, "swap")) {
		scr.noswap = 1;
		note(2, "screen: SpringBoard stopped while the helper put its picture on the screen (the swap), in this start of iOS 3: it draws, but doesn't swap again");
	}
	if (strstr(m, "gpuask") || strstr(m, "noask")) { /* (0.1.66) */
		gpu_noask = 1;
		if (strstr(m, "gpuask")) note(2, "gpu gl: SpringBoard stopped while the helper asked iOS 3's OpenGL ES, in this start of iOS 3: it doesn't ask again");
	}
	if (strstr(m, "anim")) { /* (0.1.76) */
		scr_noanim = 1;
		note(2, "screen: SpringBoard stopped while the helper drew an animation, in this start of iOS 3: it draws without animations");
	}
	if (strstr(m, "swipe")) { /* (0.1.83) */
		sp_off = 1;
		if (strstr(m, "swipe (")) note(2, "screen: swipe: SpringBoard stopped while the helper saved the home screen's pages, in this start of iOS 3: no swipe trick (0.1.83)");
	}
	if (strstr(m, "light")) { /* (0.1.34) */
		scr.nolight = 1;
		note(2, "screen: SpringBoard stopped while the helper set the screen's light, in this start of iOS 3: it leaves the light alone");
	}
	return 0;
}

/* ---------- 0.1.33: the screen's picture memory the iOS 4 way ---------- */

/* iOS 3's IOMobileFramebuffer finds the screen but gives no picture memory for it (0.1.32), so the helper asks the
 * kernel the way iOS 4's own IOMobileFramebuffer and IOSurface do (gpuprobe saw them): the screen (opened with type 0)
 * gives its picture memory's number (call 3: nothing in, one number out); the picture memory's part (IOSurfaceRoot,
 * opened with type 0) says what that is and maps it here (call 6: the number in, 1212 bytes out: [0] its address here,
 * [1] its number, [2] its size, [3] its width, [4] height, [5] bytes a row, [7] format). The helper draws its own
 * picture (memory of its own: the screen never shows a half-drawn one), then copies it there at once, locked (call 2:
 * its number, 0, 0 in; 1212 bytes out) and unlocked (call 3: the same in; 4 bytes out), as IOSurface does */
#define SCR_DESC 1212 /* the picture memory's description: call 6's answer, call 2's */

static kern_return_t scr_lock4(uint32_t sel) {
	uint32_t in[3], out[SCR_DESC / 4];
	size_t n = sel == 2 ? sizeof out : 4;
	in[0] = scr.sid, in[1] = in[2] = 0;
	return IOConnectCallStructMethod(scr.src, sel, in, sizeof in, out, &n);
}

/* what the iOS 4 way opened and made, let go (it didn't work) */
static void scr_close4(void) {
	if (scr.src) IOObjectRelease(scr.src);
	if (scr.fbc) IOObjectRelease(scr.fbc);
	scr.src = scr.fbc = 0;
	free(scr.off);
	scr.off = NULL;
	scr.way4 = 0;
}

/* 1 if the helper can draw there (svc: the screen; noted why not) */
static int scr_ios4(io_service_t svc) {
	uint64_t id = 0;
	uint32_t one = 1, d[SCR_DESC / 4], probe = 0;
	size_t n = sizeof d;
	vm_size_t got = 0;
	io_service_t rs;
	kern_return_t r;
	scr_self = 1;
	r = IOServiceOpen(svc, mach_task_self(), 0, &scr.fbc);
	scr_self = 0;
	if (r) {
		scr.fbc = 0;
		note(2, "screen: the iOS 4 way: can't open it (error %x)", (unsigned)r);
		return 0;
	}
	r = IOConnectCallMethod(scr.fbc, 3, NULL, 0, NULL, 0, &id, &one, NULL, NULL);
	note(2, "screen: the iOS 4 way: its picture memory's number (call 3): %s%x, %u", r ? "error " : "ok ", (unsigned)r,
	     r || one != 1 ? 0u : (unsigned)id);
	if (r || one != 1 || !id || id >> 32) return 0;
	scr.sid = (uint32_t)id;
	if (!(rs = IOServiceGetMatchingService(MACH_PORT_NULL, IOServiceMatching("IOSurfaceRoot")))) {
		note(2, "screen: the iOS 4 way: no IOSurfaceRoot");
		return 0;
	}
	r = IOServiceOpen(rs, mach_task_self(), 0, &scr.src);
	IOObjectRelease(rs);
	if (r) {
		scr.src = 0;
		note(2, "screen: the iOS 4 way: can't open IOSurfaceRoot (error %x)", (unsigned)r);
		return 0;
	}
	memset(d, 0, sizeof d);
	r = IOConnectCallMethod(scr.src, 6, &id, 1, NULL, 0, NULL, NULL, d, &n);
	if (r || n < 32) {
		note(2, "screen: the iOS 4 way: picture memory %u (call 6): %s%x, %u bytes", scr.sid, r ? "error " : "ok ", (unsigned)r, (unsigned)n);
		return 0;
	}
	note(2, "screen: the iOS 4 way: picture memory %u: %ux%u dots, %u bytes a row, format %x, %u bytes, at %x", d[1], d[3], d[4], d[5],
	     d[7], d[2], d[0]);
	if (d[1] != scr.sid || d[3] < 320 || d[4] < 480 || d[3] > 4096 || d[4] > 4096 || d[5] / 4 < d[3] || (uint64_t)d[5] * d[4] > d[2] ||
	    !d[0]) {
		note(2, "screen: the iOS 4 way: not what the helper draws (its number, 4 bytes a dot, 320x480 at least, its memory here)");
		return 0;
	}
	/* its memory is here: its first and last 4 bytes can be read (vm_read_overwrite: an address that isn't there is an
	 * error, not a crash; what they hold isn't kept) */
	if (vm_read_f && (vm_read_f(mach_task_self(), (vm_address_t)d[0], 4, (vm_address_t)(uintptr_t)&probe, &got) ||
	                  vm_read_f(mach_task_self(), (vm_address_t)(d[0] + d[5] * d[4] - 4), 4, (vm_address_t)(uintptr_t)&probe, &got))) {
		note(2, "screen: the iOS 4 way: its memory isn't here");
		return 0;
	}
	scr.w = d[3], scr.h = d[4], scr.bpr = d[5], scr.size = (size_t)d[5] * d[4];
	scr.info = d[7] == 0x41524742 ? 0x4002 : 0x2002; /* (as iOS 3's way, below) */
	scr.at = (void *)(uintptr_t)d[0];
	if (!(scr.off = calloc(1, scr.size))) {
		note(2, "screen: the iOS 4 way: no memory for the helper's own picture (%u bytes)", (unsigned)scr.size);
		return 0;
	}
	scr.way4 = 1;
	if (!(scr.ctx = scr_place(scr.off))) {
		note(2, "screen: CoreGraphics made no drawing place");
		return 0;
	}
	scr.lk_ok = 1;
	note(2, "screen: the iOS 4 way: the helper draws there");
#ifndef SW_TEST_NOHALF /* (the converter's test draws at full size) */
{ /* (0.1.63: on again: a quarter of the drawing, made big straight into the screen; 0.1.56 had it off) */
	if (scr.w >= 640 && scr.h >= 960 && !(scr.w & 1) && !(scr.h & 1)) {
		void *cs = scr.rgb();
		hf.w = scr.w / 2, hf.h = scr.h / 2, hf.bpr = hf.w * 4;
		if ((hf.buf = calloc(1, (size_t)hf.bpr * hf.h)) && cs) hf.ctx = scr.bitmap(hf.buf, hf.w, hf.h, 8, hf.bpr, cs, scr.info);
		if (cs && scr.rgb_release) scr.rgb_release(cs);
		if (!hf.ctx) free(hf.buf), hf.buf = NULL;
		else hf.prev = calloc(1, (size_t)hf.bpr * hf.h);
		note(2, "screen: drawn at half size (%ux%u), then made 2x2: %s (0.1.53)", hf.w, hf.h, hf.ctx ? "yes" : "no place for it");
	}
	}
#endif
	return 1;
}

/* the helper's picture to the screen's picture memory, at once (locked the iOS 4 way while it's copied, if it can be) */
static void scr_copy4_at(size_t from, size_t n);
static void scr_copy4(void) { scr_copy4_at(0, scr.size); }
/* (0.1.77) n bytes from from (the rows that changed) */
static void scr_copy4_at(size_t from, size_t n) {
	kern_return_t r;
	pthread_mutex_lock(&swk);
	if (scr.lk_ok && (r = scr_lock4(2))) {
		scr.lk_ok = 0;
		note(2, "screen: the iOS 4 way: lock: error %x: copied without it from now on", (unsigned)r);
	}
	/* (0.1.134) not held while the bytes are copied (it held the swap thread up that long): an app's copies and the swaps
	 * go at the same time too */
	pthread_mutex_unlock(&swk);
	if (from < scr.size && n > scr.size - from) n = scr.size - from;
	if (from < scr.size) memcpy((uint8_t *)scr.at + from, (const uint8_t *)scr.off + from, n);
	pthread_mutex_lock(&swk);
	if (scr.lk_ok && (r = scr_lock4(3))) {
		scr.lk_ok = 0;
		note(2, "screen: the iOS 4 way: unlock: error %x: copied without locking from now on", (unsigned)r);
	}
	pthread_mutex_unlock(&swk);
}

/* (0.1.55) two dots' colors half and half (each of the 4 bytes) */
static inline uint32_t mix2(uint32_t p, uint32_t q) { return (p & q) + (((p ^ q) & 0xfefefefeu) >> 1); }
/* the half-size picture to the helper's own, twice as big (0.1.53: each dot 2x2; 0.1.55: the new dots between two
 * mixed from them, so the edges are smooth, not blocky) */
static void scr_up_rows(void *to, unsigned y0, unsigned y1);
/* (0.1.77) rows y0 to y1 only (both in) */
static void scr_up_rows_c(void *to, unsigned y0, unsigned y1);
/* (0.1.79) the same with the chip's NEON part: 4 dots at once (mix2 is NEON's halving add, byte by byte: vhadd).
 * Checked against the plain one on the first picture (scr_up_check): if they differ, the plain one from then on */
static int up_neon = 1;
#if defined(__ARM_NEON__) || defined(__ARM_NEON)
#include <arm_neon.h>
/* --- up2x neon start --- */
static void up2x_neon_rows(const void *src, unsigned w, unsigned h, unsigned sbpr, void *to, unsigned dbpr, unsigned y0, unsigned y1) {
	unsigned x, y;
	if (!h || w < 2) return;
	if (y1 >= h) y1 = h - 1;
	for (y = y0; y <= y1; y++) {
		const uint32_t *a = (const uint32_t *)((const uint8_t *)src + (size_t)y * sbpr);
		const uint32_t *b = y + 1 < h ? (const uint32_t *)((const uint8_t *)a + sbpr) : a;
		uint32_t *d = (uint32_t *)((uint8_t *)to + (size_t)(2 * y) * dbpr);
		uint32_t *e = (uint32_t *)((uint8_t *)d + dbpr);
		uint32x4_t a0 = vld1q_u32(a), b0 = vld1q_u32(b);
		for (x = 0; x + 8 <= w; x += 4) { /* (the next 4 are there: the dots to the right come from them) */
			uint32x4_t an = vld1q_u32(a + x + 4), bn = vld1q_u32(b + x + 4);
			uint8x16_t ra = vreinterpretq_u8_u32(a0), rb = vreinterpretq_u8_u32(b0);
			uint8x16_t a1 = vreinterpretq_u8_u32(vextq_u32(a0, an, 1)), b1 = vreinterpretq_u8_u32(vextq_u32(b0, bn, 1));
			uint8x16_t r0 = vhaddq_u8(ra, a1), v = vhaddq_u8(ra, rb), q = vhaddq_u8(r0, vhaddq_u8(rb, b1));
			uint32x4x2_t top, bot;
			top.val[0] = a0, top.val[1] = vreinterpretq_u32_u8(r0);
			bot.val[0] = vreinterpretq_u32_u8(v), bot.val[1] = vreinterpretq_u32_u8(q);
			vst2q_u32(d + 2 * x, top); /* a r0 a r0 ...: each dot, then the one mixed with its right */
			vst2q_u32(e + 2 * x, bot);
			a0 = an, b0 = bn;
		}
		for (; x < w; x++) { /* the last few (the right edge: no dot to its right, itself) */
			unsigned x1 = x + 1 < w ? x + 1 : x;
			uint32_t p = a[x], pr = a[x1], qd = b[x], qr = b[x1];
			uint32_t r0 = (p & pr) + (((p ^ pr) & 0xfefefefeu) >> 1), v = (p & qd) + (((p ^ qd) & 0xfefefefeu) >> 1);
			uint32_t m = (qd & qr) + (((qd ^ qr) & 0xfefefefeu) >> 1);
			d[2 * x] = p, d[2 * x + 1] = r0;
			e[2 * x] = v, e[2 * x + 1] = (r0 & m) + (((r0 ^ m) & 0xfefefefeu) >> 1);
		}
	}
}
/* --- up2x neon end --- */
#define HAVE_UP_NEON 1
#endif
static void scr_up_rows(void *to, unsigned y0, unsigned y1) {
#ifdef HAVE_UP_NEON
	if (up_neon && hf.w >= 8) {
		up2x_neon_rows(hf.buf, hf.w, hf.h, hf.bpr, to, scr.bpr, y0, y1);
		return;
	}
#endif
	scr_up_rows_c(to, y0, y1);
}
/* (0.1.79) on the first picture made big: both ways into the helper's picture, compared (and timed); the NEON one only
 * if it's exactly the same */
static void scr_up_check(void) {
	static int done;
	double t0, t1, t2;
	if (done++ || !hf.h || !scr.off) return;
#ifdef HAVE_UP_NEON
	{
		size_t n = (size_t)scr.bpr * 2 * hf.h;
		uint8_t *c = (uint8_t *)calloc(1, n);
		if (!c) return;
		t0 = scr.now();
		scr_up_rows_c(c, 0, hf.h - 1);
		t1 = scr.now();
		up2x_neon_rows(hf.buf, hf.w, hf.h, hf.bpr, scr.off, scr.bpr, 0, hf.h - 1);
		t2 = scr.now();
		up_neon = hf.w >= 8 && !memcmp(c, scr.off, n);
		free(c);
		note(2, "screen: making it big: the plain way %d ms, with NEON %d ms: %s (0.1.79)", (int)((t1 - t0) * 1000), (int)((t2 - t1) * 1000),
		     up_neon ? "the same, NEON from now on" : "NOT the same: the plain way stays");
	}
#else
	t0 = t1 = t2 = 0;
	(void)t0, (void)t1, (void)t2;
	up_neon = 0;
#endif
}
static void scr_up_rows_c(void *to, unsigned y0, unsigned y1) {
	unsigned x, y;
	if (!hf.h) return;
	if (y1 >= hf.h) y1 = hf.h - 1;
	for (y = y0; y <= y1; y++) {
		const uint32_t *a = (const uint32_t *)((const uint8_t *)hf.buf + (size_t)y * hf.bpr);
		const uint32_t *b = y + 1 < hf.h ? (const uint32_t *)((const uint8_t *)a + hf.bpr) : a;
		uint32_t *d = (uint32_t *)((uint8_t *)to + (size_t)(2 * y) * scr.bpr);
		uint32_t *e = (uint32_t *)((uint8_t *)d + scr.bpr);
		for (x = 0; x < hf.w; x++) {
			unsigned x1 = x + 1 < hf.w ? x + 1 : x;
			uint32_t r0 = mix2(a[x], a[x1]), v = mix2(a[x], b[x]);
			d[2 * x] = a[x], d[2 * x + 1] = r0;
			e[2 * x] = v, e[2 * x + 1] = mix2(r0, mix2(b[x], b[x1]));
		}
	}
}

/* (0.1.34) */
/* the helper's own picture (iOS 3's, never iOS 4's), the iOS 4 way's: 1 if it's all black (under 1% isn't: a dot in
 * 64, each 8th of each 8th row; black: no color over 24 of 255). With n, noted at picture n: how much of it isn't
 * black, its average color */
/* a / b without the chip's divide routine (0.1.34: the helper's new code needs nothing 0.1.33's didn't) */
static unsigned long div_u(unsigned long a, unsigned long b) {
	unsigned long q = 0, bit = 1;
	if (!b) return 0;
	while (b < a && !(b >> (sizeof b * 8 - 1))) b <<= 1, bit <<= 1;
	for (; bit; b >>= 1, bit >>= 1)
		if (a >= b) a -= b, q |= bit;
	return q;
}

static int scr_look_at(int n, const void *at, unsigned w, unsigned h, unsigned bpr, unsigned step, unsigned bar) {
	const uint8_t *p = (const uint8_t *)at;
	unsigned x, y, all = 0, lit_n = 0, low = 0;
	unsigned long sr = 0, sg = 0, sb = 0;
	int argb = scr.info == 0x4002; /* A R G B in memory; else B G R A */
	if (!scr.way4 || !p || !w || !h) return 0;
	for (y = 0; y < h; y += step)
		for (x = 0; x < w; x += step) {
			const uint8_t *d = p + (size_t)y * bpr + (size_t)x * 4;
			unsigned r = argb ? d[1] : d[2], g = argb ? d[2] : d[1], bl = argb ? d[3] : d[0], m = r > g ? r : g;
			if (bl > m) m = bl;
			all++, sr += r, sg += g, sb += bl;
			if (m > 24) lit_n++;
			if (m > 24 && y >= bar) low++; /* (0.1.45) under the status bar */
		}
	if (n)
		note(2, "screen: the helper's picture %d: %u%% isn't black; its average color: red %lu, green %lu, blue %lu (of 255)", n,
		     (unsigned)div_u(lit_n * 100ul, all), div_u(sr, all), div_u(sg, all), div_u(sb, all));
	if (n) note(2, "screen: the helper's picture %d under the status bar: %u of %u spots aren't black (0.1.45)", n, low, all);
	return low * 200 < all; /* (0.1.45: almost all black under the status bar, under 0.5%: iOS 3's home screen is black
	                         * behind its icons, so a real one can be under 10% in all; 0.1.35: under 10%) */
}
static int scr_look(int n) { return scr_look_at(n, scr.off, scr.w, scr.h, scr.bpr, 8, 48); }

/* after the copy (picture n): whether the helper's picture is in the screen's memory (64 of its 4-byte words, spread
 * over it, the same there). How many there are is all that's noted */
static void scr_back(int n) {
	const uint32_t *s = (const uint32_t *)scr.at, *o = (const uint32_t *)scr.off;
	size_t step = scr.size / 4 / 64, j;
	unsigned i, same = 0;
	if (!scr.way4 || !s || !o || !step) return;
	for (i = 0; i < 64; i++) {
		j = i * step + step / 2;
		if (s[j] == o[j]) same++;
	}
	note(2, "screen: the helper's picture %d in the screen's memory after the copy: %u of 64 spots the same", n, same);
}

/* a picture that's all black (SpringBoard's windows drew nothing): color bars instead, in the helper's own picture (8
 * upright bars: white, yellow, light blue, green, pink, red, blue, gray), so it can be told that the screen shows the
 * helper's picture. Only while SpringBoard's is all black */
static void scr_bars(void) {
	static const uint32_t bars[8] = {0xffffff, 0xffff00, 0x00ffff, 0x00ff00, 0xff00ff, 0xff0000, 0x0000ff, 0x808080}; /* R G B */
	uint8_t *p = (uint8_t *)scr.off, *d;
	unsigned x, y, k;
	int argb = scr.info == 0x4002;
	if (!scr.way4 || !p) return;
	for (y = 0; y < scr.h; y++)
		for (x = 0, k = 0, d = p + (size_t)y * scr.bpr; x < scr.w; x++, d += 4) {
			uint32_t c;
			while (k < 7 && (k + 1) * scr.w <= x * 8) k++; /* (the bar: x * 8 / w, counted) */
			c = bars[k];
			uint8_t r = (uint8_t)(c >> 16), g = (uint8_t)(c >> 8), b = (uint8_t)c;
			if (argb) d[0] = 0xff, d[1] = r, d[2] = g, d[3] = b;
			else d[0] = b, d[1] = g, d[2] = r, d[3] = 0xff;
		}
}

/* the screen and its picture memory: 1 if the helper can draw it (0.1.33: the iOS 4 way first; the mark is looked at
 * before, in scr_tick) */
static int scr_start(void) {
	char c[128];
	float sz[2] = {0, 0};
	void *b;
	unsigned f = 0;
	io_service_t svc = 0;
	int r, bb;
	if (fb_open) {
		note(2, "screen: iOS 3's own way has it open: the helper doesn't draw it");
		return 0;
	}
	if (!oc_class || !oc_sel || !oc_send || !oc_send_f || !oc_classof || !oc_imethod || !oc_cmethod || !oc_class("UIApplication")) {
		note(2, "screen: no Objective-C or no UIKit here: the helper can't draw the windows");
		return 0;
	}
	if (!scr_load()) return 0;
	note(2, "screen: nothing has opened it %d s after SpringBoard started: the helper draws SpringBoard's windows itself, with the main chip", SCR_WAIT);
	bb = enter(); /* (finding it: the helper's own, as it is) */
	if (lcd_class(c)) svc = IOServiceGetMatchingService(MACH_PORT_NULL, IOServiceMatching(c));
	leave(bb);
	if (!svc) note(2, "screen: the iOS 4 way: it isn't there (no IOMobileFramebuffer with CLCD in its class)");
	else {
		r = scr_ios4(svc);
		IOObjectRelease(svc);
		if (r) return 1;
	}
	scr_close4();
	note(2, "screen: then iOS 3's way (0.1.32's)");
	if (!scr.main_display) {
		note(2, "screen: no IOMobileFramebufferGetMainDisplay here (iOS 2): no other way (0.1.119)");
		return 0;
	}
	scr_self = 1;
	r = scr.main_display(&scr.fb);
	scr_self = 0;
	note(2, "screen: IOMobileFramebufferGetMainDisplay: %s%x", r ? "error " : "ok ", (unsigned)r);
	if (r || !scr.fb) return 0;
	if (scr.display_size) {
		r = scr.display_size(scr.fb, sz);
		note(2, "screen: its size: %s%x, %ux%u", r ? "error " : "ok ", (unsigned)r, (unsigned)sz[0], (unsigned)sz[1]);
	}
	r = scr.default_surface(scr.fb, 0, &scr.surf);
	note(2, "screen: its picture memory (layer 0's own): %s%x%s", r ? "error " : "ok ", (unsigned)r, !r && !scr.surf ? ", none" : "");
	if (r || !scr.surf) return 0;
	scr.w = scr.width(scr.surf);
	scr.h = scr.height(scr.surf);
	scr.bpr = scr.row(scr.surf);
	if (scr.format) f = scr.format(scr.surf);
	note(2, "screen: %ux%u dots, %u bytes a row, format %x", scr.w, scr.h, scr.bpr, f);
	if (scr.w < 320 || scr.h < 480 || scr.w > 4096 || scr.h > 4096 || scr.bpr / 4 < scr.w) {
		note(2, "screen: not what the helper draws (4 bytes a dot, 320x480 at least)");
		return 0;
	}
	scr.info = f == 0x41524742 ? 0x4002 : 0x2002; /* 'ARGB': A R G B in memory (32-bit big); else as 'BGRA' (32-bit little) */
	r = scr.lock(scr.surf, 3);
	b = r ? NULL : scr.base(scr.surf);
	note(2, "screen: lock: %s%x, %s", r ? "error " : "ok ", (unsigned)r, b ? "its memory is here" : "no memory");
	if (r) return 0;
	if (b) scr.ctx = scr_place(b);
	scr.unlock(scr.surf);
	if (!scr.ctx) {
		note(2, "screen: CoreGraphics made no drawing place in it");
		return 0;
	}
	scr.at = b;
	return 1;
}

/* one picture: SpringBoard's windows that aren't hidden, the lowest level first, each where it is. How many windows
 * (-1: no picture) */
/* (0.1.42) what a window drawn is: its class, place, layer and first views (pictures 1 and 20) */
static const char *cn(void *o) {
	const char *c = o && oc_cname ? oc_cname(o) : NULL;
	return c ? c : "?";
}

static void scr_win_note(int pic, int i, void *w, void *ly, scr_rect f, float lv) {
	char v[160];
	size_t l = 0;
	void *subs = answers(w, "subviews") ? oc_send(w, oc_sel("subviews")) : NULL, *sl, *ct;
	long n = subs ? CFArrayGetCount(subs) : 0, q, ns;
	v[0] = 0;
	for (q = 0; q < n && q < 4 && l < sizeof v - 40; q++) {
		void *sv = (void *)CFArrayGetValueAtIndex(subs, q);
		int hid = sv && answers(sv, "isHidden") && ((signed char (*)(void *, void *))oc_send)(sv, oc_sel("isHidden"));
		l += (size_t)fmt_(v + l, sizeof v - l, "%s%s%s", q ? ", " : "", cn(sv), hid ? " (hidden)" : "");
	}
	sl = answers(ly, "sublayers") ? oc_send(ly, oc_sel("sublayers")) : NULL;
	ns = sl ? CFArrayGetCount(sl) : 0;
	ct = answers(ly, "contents") ? oc_send(ly, oc_sel("contents")) : NULL;
	note(2, "screen: picture %d, window %d: %s, level %d, at %d,%d size %dx%d, alpha %d%%, layer %s (%ld sublayers, contents %s); %ld views: %s",
	     pic, i, cn(w), (int)lv, (int)f.x, (int)f.y, (int)f.w, (int)f.h,
	     answers(w, "alpha") ? (int)(oc_send_f(w, oc_sel("alpha")) * 100) : -1, cn(ly), ns, ct ? cn(ct) : "none", n, v);
}

/* (0.1.43) a window's views, down to 6 deep, 60 notes at most in all: what's in them */
static int tree_notes;
static int dump_next, dumped; /* (0.1.48) the windows noted again, the first time a picture goes black after one that wasn't */
static void scr_tree(void *v, int d) {
	void *subs, *ly, *ct;
	scr_rect f = {0, 0, 0, 0}, bo = {0, 0, 0, 0};
	long n, q;
	int hid;
	char pad[16];
	if (!v || tree_notes >= 90 || d > 6) return;
	tree_notes++;
	subs = answers(v, "subviews") ? oc_send(v, oc_sel("subviews")) : NULL;
	n = subs ? CFArrayGetCount(subs) : 0;
	ly = answers(v, "layer") ? oc_send(v, oc_sel("layer")) : NULL;
	ct = ly && answers(ly, "contents") ? oc_send(ly, oc_sel("contents")) : NULL;
	hid = answers(v, "isHidden") && ((signed char (*)(void *, void *))oc_send)(v, oc_sel("isHidden"));
	if (oc_stret && answers(v, "frame")) oc_stret(&f, v, oc_sel("frame"));
	if (oc_stret && answers(v, "bounds")) oc_stret(&bo, v, oc_sel("bounds")); /* (0.1.44) a scroll view's place */
	memset(pad, '.', sizeof pad), pad[d < 15 ? d : 15] = 0;
	note(2, "screen: view %s%s%s, at %d,%d (shows from %d,%d) size %dx%d, alpha %d%%, contents %s, %ld views", pad, cn(v), hid ? " (hidden)" : "",
	     (int)f.x, (int)f.y, (int)bo.x, (int)bo.y, (int)f.w, (int)f.h, answers(v, "alpha") ? (int)(oc_send_f(v, oc_sel("alpha")) * 100) : -1, ct ? cn(ct) : "none", n);
	for (q = 0; q < n; q++) scr_tree((void *)CFArrayGetValueAtIndex(subs, q), d + 1);
}

/* ---------- 0.1.83: the swipe trick ---------- */

/* Swiping the home screen only slides its pages (SBIconScrollView: the search page, then one SBIconList a page). So the
 * helper keeps two half-size pictures, made while the screen is still: the rest of the screen (the pages hidden a
 * moment), and one long picture of all the pages side by side (see-through where there's nothing). While the pages
 * slide, a picture is the first with the second laid over it where the pages are, slid as far as they are: no drawing
 * by CoreGraphics. Each time the screen is still again, the two are checked against the real picture first (and made
 * again if they don't match), so a picture made this way is never one that's wrong */
typedef struct {
	float x, y;
} sp_pt; /* CGPoint, CGSize */
static struct {
	void *sv;                       /* the pages' scroll view (retained) */
	uint8_t *bg, *strip, *tmp;      /* the rest of the screen, the pages, a picture to check */
	unsigned sw, sh, sbpr, pages;   /* the long picture's size; how many pages */
	size_t ssize;
	float sx0, sy0, s;              /* where the long picture starts (the scroll view's points); dots a point */
	scr_rect r;                     /* the scroll view on the screen when the pictures were made (points) */
	sp_pt cs;                       /* its contentSize then */
	int have_bg, have_strip, ok, tries, was, real, nofind, said_bad, saves;
	double still, look;
	unsigned pics, checks, goods;
	double ptime;                   /* (the pictures made this way: how long they took, all) */
} sp;

static void sp_iq(void *ctx) { /* (as scr_frame: the quick way to make pictures bigger) */
	static void (*iq)(void *, int);
	static int looked;
	if (!looked++) iq = (void (*)(void *, int))dlsym(RTLD_DEFAULT, "CGContextSetInterpolationQuality");
	if (iq) iq(ctx, 2);
}

static float sp_scale(unsigned dw) { /* (as scr_frame: iOS 3's screen in points, to dots) */
	void *ms = oc_class("UIScreen");
	scr_rect bb = {0, 0, 0, 0};
	ms = ms && answers(ms, "mainScreen") ? oc_send(ms, oc_sel("mainScreen")) : NULL;
	if (ms && oc_stret && answers(ms, "bounds")) oc_stret(&bb, ms, oc_sel("bounds"));
	return bb.w >= 160.0f && bb.w <= 2048.0f ? (float)dw / bb.w : (float)dw / 320.0f;
}

static int sp_bool(void *o, const char *m) { return answers(o, m) && ((signed char (*)(void *, void *))oc_send)(o, oc_sel(m)) != 0; }

static int sp_pages_in(void *v) {
	void *subs = answers(v, "subviews") ? oc_send(v, oc_sel("subviews")) : NULL;
	long n = subs ? CFArrayGetCount(subs) : 0, q;
	int p = 0;
	for (q = 0; q < n; q++)
		if (strstr(cn((void *)CFArrayGetValueAtIndex(subs, q)), "IconList")) p++;
	return p;
}

static void *sp_find(void *v, int d) {
	void *subs, *r;
	long n, q;
	if (!v || d > 8) return NULL;
#if IOS2
	if (strstr(cn(v), "Scroll") && sp_pages_in(v) > 0) return v; /* (0.1.123) iOS 2's is a UIScroller, with fewer methods */
#endif
	if (answers(v, "contentOffset") && answers(v, "isDragging") && answers(v, "isDecelerating") && answers(v, "contentSize") &&
	    sp_pages_in(v) > 0)
		return v;
	subs = answers(v, "subviews") ? oc_send(v, oc_sel("subviews")) : NULL;
	n = subs ? CFArrayGetCount(subs) : 0;
	for (q = 0; q < n; q++)
		if ((r = sp_find((void *)CFArrayGetValueAtIndex(subs, q), d + 1))) return r;
	return NULL;
}

/* the scroll view (found again if it's gone from its window); NULL if there's none */
static void *sp_view(void) {
	void *app, *wins, *w, *v;
	long n, i;
	if (sp.sv) {
		w = answers(sp.sv, "window") ? oc_send(sp.sv, oc_sel("window")) : NULL;
		if (w) return sp.sv;
		oc_send(sp.sv, oc_sel("release"));
		sp.sv = NULL, sp.have_bg = sp.have_strip = sp.ok = 0;
	}
	if (scr.now() < sp.look) return NULL;
	sp.look = scr.now() + 2.0;
	app = oc_send(oc_class("UIApplication"), oc_sel("sharedApplication"));
	wins = app && answers(app, "windows") ? oc_send(app, oc_sel("windows")) : NULL;
	n = wins ? CFArrayGetCount(wins) : 0;
	for (i = 0, v = NULL; i < n && !v; i++) v = sp_find((void *)CFArrayGetValueAtIndex(wins, i), 0);
	if (!v) {
		if (!sp.nofind++) note(2, "screen: swipe: the home screen's pages weren't found (looked again every 2 s) (0.1.83)");
		return NULL;
	}
	sp.sv = oc_send(v, oc_sel("retain"));
	sp.pages = (unsigned)sp_pages_in(v);
	note(2, "screen: swipe: the home screen's pages: %s, %u pages (0.1.83)", cn(v), sp.pages);
	return sp.sv;
}

/* where the scroll view is on the screen (points), its offset and content size; 0 if it can't be said */
static int sp_where(void *v, scr_rect *r, sp_pt *off, sp_pt *cs) {
	void (*conv)(scr_rect *, void *, void *, scr_rect, void *) = (void (*)(scr_rect *, void *, void *, scr_rect, void *))oc_stret;
	scr_rect b = {0, 0, 0, 0}, wf = {0, 0, 0, 0};
	void *w = answers(v, "window") ? oc_send(v, oc_sel("window")) : NULL;
	if (!w || !oc_stret || !answers(v, "bounds") || !answers(v, "convertRect:toView:")) return 0;
	oc_stret(&b, v, oc_sel("bounds"));
#if IOS2
	off->x = b.x, off->y = b.y; /* (0.1.123) what its layer shows from: always right, whatever the class calls it */
	cs->x = cs->y = 0;
	if (answers(v, "contentSize")) oc_stret(cs, v, oc_sel("contentSize"));
#else
	oc_stret(off, v, oc_sel("contentOffset"));
	oc_stret(cs, v, oc_sel("contentSize"));
#endif
	conv(r, v, oc_sel("convertRect:toView:"), b, NULL); /* (its bounds in its window) */
	if (answers(w, "frame")) oc_stret(&wf, w, oc_sel("frame"));
	r->x += wf.x, r->y += wf.y;
	return r->w > 0 && r->h > 0 && sp_bool(v, "isHidden") == 0;
}

static int sp_same_rect(scr_rect a, scr_rect b) {
	float d = (a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y) + (a.w - b.w) * (a.w - b.w) + (a.h - b.h) * (a.h - b.h);
	return d < 0.01f;
}

static int sp_round(float f) { return f >= 0 ? (int)(f + 0.5f) : -(int)(0.5f - f); }

/* the picture made from the two: to (half size), the pages slid to off */
static void sp_compose(uint8_t *to, sp_pt off) {
	unsigned bpr = hf.bpr, ai = scr.info == 0x4002 ? 0 : 3; /* (the alpha byte) */
	int c0 = sp_round(sp.r.x * sp.s), c1 = sp_round((sp.r.x + sp.r.w) * sp.s), r0 = sp_round(sp.r.y * sp.s), r1 = sp_round((sp.r.y + sp.r.h) * sp.s);
	int dx = sp_round((off.x - sp.sx0 - sp.r.x) * sp.s), dy = sp_round((off.y - sp.sy0 - sp.r.y) * sp.s), y, c;
	memcpy(to, sp.bg, (size_t)bpr * hf.h);
	if (c0 < 0) c0 = 0;
	if (r0 < 0) r0 = 0;
	if (c1 > (int)hf.w) c1 = (int)hf.w;
	if (r1 > (int)hf.h) r1 = (int)hf.h;
	if (c0 < -dx) c0 = -dx; /* (only where the long picture is) */
	if (c1 > (int)sp.sw - dx) c1 = (int)sp.sw - dx;
	for (y = r0; y < r1 && c0 < c1; y++) {
		int sy = y + dy;
		const uint8_t *p;
		uint8_t *d;
		if (sy < 0 || sy >= (int)sp.sh) continue;
		p = sp.strip + (size_t)sy * sp.sbpr + (size_t)(c0 + dx) * 4;
		d = to + (size_t)y * bpr + (size_t)c0 * 4;
		for (c = c0; c < c1; c++, p += 4, d += 4) {
			unsigned a = p[ai], na, b, t;
			if (!a) continue;
			if (a == 255) {
				*(uint32_t *)d = *(const uint32_t *)p;
				continue;
			}
			na = 255 - a;
			for (b = 0; b < 4; b++) { /* (premultiplied: what's under shows through as much as the page doesn't cover it) */
				t = d[b] * na + 128;
				t = p[b] + ((t + (t >> 8)) >> 8);
				d[b] = (uint8_t)(t > 255 ? 255 : t);
			}
		}
	}
}

/* the rest of the screen: SpringBoard's windows with the pages hidden a moment (the model layers: it's still) */
static int sp_save_bg(void *v) {
	void *app = oc_send(oc_class("UIApplication"), oc_sel("sharedApplication")), *wins, *win[16];
	float lv[16], s = sp.s;
	long n, i;
	int k = 0, j;
	scr_rect all = {0, 0, (float)hf.w, (float)hf.h};
	if (!sp.bg && !(sp.bg = calloc(1, (size_t)hf.bpr * hf.h))) return 0;
	wins = app && answers(app, "windows") ? oc_send(app, oc_sel("windows")) : NULL;
	n = wins ? CFArrayGetCount(wins) : 0;
	for (i = 0; i < n && k < 16; i++) { /* (as scr_frame: the lowest level first) */
		void *w = (void *)CFArrayGetValueAtIndex(wins, i);
		float l;
		if (!w || !answers(w, "layer") || sp_bool(w, "isHidden")) continue;
		l = answers(w, "windowLevel") ? oc_send_f(w, oc_sel("windowLevel")) : 0.0f;
		for (j = k; j > 0 && lv[j - 1] > l; j--) win[j] = win[j - 1], lv[j] = lv[j - 1];
		win[j] = w, lv[j] = l, k++;
	}
	if (!answers(v, "setHidden:")) return 0;
	((void (*)(void *, void *, signed char))oc_send)(v, oc_sel("setHidden:"), 1);
	scr.save(hf.ctx);
	sp_iq(hf.ctx);
	scr.color(hf.ctx, 0, 0, 0, 1);
	scr.fill(hf.ctx, all);
	scr.translate(hf.ctx, 0, (float)hf.h);
	scr.scale(hf.ctx, s, -s);
	for (j = 0; j < k; j++) {
		scr_rect f = {0, 0, 0, 0};
		void *ly = oc_send(win[j], oc_sel("layer"));
		if (!ly || !answers(ly, "renderInContext:")) continue;
		if (oc_stret && answers(win[j], "frame")) oc_stret(&f, win[j], oc_sel("frame"));
		scr.save(hf.ctx);
		scr.translate(hf.ctx, f.x, f.y);
		((void (*)(void *, void *, void *))oc_send)(ly, oc_sel("renderInContext:"), hf.ctx);
		scr.restore(hf.ctx);
	}
	scr.restore(hf.ctx);
	((void (*)(void *, void *, signed char))oc_send)(v, oc_sel("setHidden:"), 0);
	memcpy(sp.bg, hf.buf, (size_t)hf.bpr * hf.h);
	memcpy(hf.buf, hf.prev, (size_t)hf.bpr * hf.h); /* (hf.buf was the last picture, as hf.prev is) */
	return 1;
}

/* the pages side by side, at half size, see-through where there's nothing */
static int sp_save_strip(void *v, sp_pt cs) {
	void *subs = answers(v, "subviews") ? oc_send(v, oc_sel("subviews")) : NULL, *ctx, *rgb;
	long n = subs ? CFArrayGetCount(subs) : 0, q;
	scr_rect b = {0, 0, 0, 0};
	float x0 = 0, y0 = 0, x1 = cs.x, y1 = cs.y, s = sp.s;
	unsigned w, h;
	size_t need;
	if (oc_stret && answers(v, "bounds")) oc_stret(&b, v, oc_sel("bounds"));
	if (y1 < b.h) y1 = b.h;
	if (x1 < b.w) x1 = b.w;
	for (q = 0; q < n; q++) { /* (all that's in it: the search page is at 0, the pages after it) */
		void *c = (void *)CFArrayGetValueAtIndex(subs, q);
		scr_rect f = {0, 0, 0, 0};
		if (!c || sp_bool(c, "isHidden") || !oc_stret || !answers(c, "frame")) continue;
		oc_stret(&f, c, oc_sel("frame"));
		if (f.w <= 0 || f.h <= 0) continue;
		if (f.x < x0) x0 = f.x;
		if (f.y < y0) y0 = f.y;
		if (f.x + f.w > x1) x1 = f.x + f.w;
		if (f.y + f.h > y1) y1 = f.y + f.h;
	}
	w = (unsigned)sp_round((x1 - x0) * s), h = (unsigned)sp_round((y1 - y0) * s);
	if (!w || !h || w > 40 * hf.w || h > 2 * hf.h || (size_t)w * h * 4 > (size_t)24 << 20) {
		if (!sp.said_bad++) note(2, "screen: swipe: the pages are too big to keep (%ux%u dots): no swipe trick (0.1.83)", w, h);
		return 0;
	}
	need = (size_t)w * h * 4;
	if (need != sp.ssize) {
		free(sp.strip);
		sp.ssize = 0;
		if (!(sp.strip = malloc(need))) return 0;
		sp.ssize = need;
	}
	memset(sp.strip, 0, need);
	if (!(rgb = scr.rgb())) return 0;
	ctx = scr.bitmap(sp.strip, w, h, 8, (size_t)w * 4, rgb, scr.info);
	if (scr.rgb_release) scr.rgb_release(rgb);
	if (!ctx) return 0;
	sp_iq(ctx);
	scr.translate(ctx, 0, (float)h);
	scr.scale(ctx, s, -s);
	scr.translate(ctx, -x0, -y0);
	for (q = 0; q < n; q++) {
		void *c = (void *)CFArrayGetValueAtIndex(subs, q), *ly;
		scr_rect f = {0, 0, 0, 0};
		if (!c || sp_bool(c, "isHidden") || !answers(c, "layer") || !answers(c, "frame")) continue;
		if (answers(c, "alpha") && oc_send_f(c, oc_sel("alpha")) < 0.01f) continue;
		oc_stret(&f, c, oc_sel("frame"));
		if (!strcmp(cn(c), "UIImageView") && (f.w <= 10 || f.h <= 10)) continue; /* (a scroll bar) */
		ly = oc_send(c, oc_sel("layer"));
		if (!ly || !answers(ly, "renderInContext:")) continue;
		scr.save(ctx);
		scr.translate(ctx, f.x, f.y);
		((void (*)(void *, void *, void *))oc_send)(ly, oc_sel("renderInContext:"), ctx);
		scr.restore(ctx);
	}
	if (scr.ctx_release) scr.ctx_release(ctx);
	sp.sw = w, sp.sh = h, sp.sbpr = w * 4, sp.sx0 = x0, sp.sy0 = y0, sp.cs = cs;
	sp.pages = (unsigned)sp_pages_in(v);
	return 1;
}

/* how many dots of a and b differ by more than a little (rounding) */
static unsigned long sp_diff(const uint8_t *a, const uint8_t *b, size_t n) {
	unsigned long bad = 0;
	size_t i;
	for (i = 0; i < n; i += 4) {
		int d0 = a[i] - b[i], d1 = a[i + 1] - b[i + 1], d2 = a[i + 2] - b[i + 2], d3 = a[i + 3] - b[i + 3];
		if (d0 > 6 || d0 < -6 || d1 > 6 || d1 < -6 || d2 > 6 || d2 < -6 || d3 > 6 || d3 < -6) bad++;
	}
	return bad;
}

/* a real picture changed something: the two are checked again when it's still */
static void sp_changed(double t) { sp.ok = 0, sp.tries = 0, sp.still = t; }

/* the screen is still (the last picture, a real one, is on it): one step towards the two pictures being right */
static void sp_idle(double t) {
	void *v;
	scr_rect r;
	sp_pt off, cs;
	double t0;
	size_t hs = (size_t)hf.bpr * hf.h;
	if (sp_off || sp.ok || sp.tries >= 3 || !hf.ctx || !hf.prev || hf_full || !sp.real || scr_is_app || scr_animating()) return;
	if (t - sp.still < 0.6 || !scr.now) return;
	if (!(v = sp_view())) return;
	if (!sp_where(v, &r, &off, &cs) || sp_bool(v, "isDragging") || sp_bool(v, "isDecelerating")) return;
	if (!sp.tmp && !(sp.tmp = malloc(hs))) return;
	scr_stage = "swipe", scr_in = 1;
	scr_mark_set("swipe"); /* (if SpringBoard stops in this, its next start doesn't do it) */
	t0 = scr.now();
	sp.s = sp_scale(hf.w);
	if (!sp.have_bg || !sp_same_rect(r, sp.r)) {
		sp.have_bg = sp_save_bg(v), sp.r = r, sp.have_strip = sp.have_strip && sp.have_bg;
		if (sp.saves < 3) note(2, "screen: swipe: the rest of the screen saved in %d ms (0.1.83)", (int)((scr.now() - t0) * 1000));
	} else if (!sp.have_strip || cs.x != sp.cs.x || cs.y != sp.cs.y) {
		sp.have_strip = sp_save_strip(v, cs);
		if (sp.saves++ < 3 || sp.saves == 10 || sp.saves == 100)
			note(2, "screen: swipe: the pages saved (%u pages, %ux%u dots, %u KB) in %d ms, %d times (0.1.83)", sp.pages, sp.sw, sp.sh,
			     (unsigned)(sp.ssize >> 10), (int)((scr.now() - t0) * 1000), sp.saves);
		if (!sp.have_strip) sp.tries = 3;
	} else { /* both there: do they make the real picture? */
		unsigned long bad;
		sp_compose(sp.tmp, off);
		bad = sp_diff(sp.tmp, hf.prev, hs);
		sp.checks++;
		if (bad * 500 <= (unsigned long)hf.w * hf.h) { /* (0.2% of the dots at most) */
			sp.ok = 1, sp.goods++;
			if (sp.goods == 1 || sp.goods == 10 || sp.goods == 100)
				note(2, "screen: swipe: the saved pictures match the screen (%lu dots differ): used when the pages slide, %u checks, %u good (0.1.83)", bad, sp.checks, sp.goods);
		} else {
			if (++sp.tries == 1) sp.have_bg = 0; /* (the rest of the screen changed, as the clock: it again first) */
			else if (sp.tries == 2) sp.have_strip = 0;
			else if (sp.said_bad++ < 3)
				note(2, "screen: swipe: the saved pictures don't match the screen (%lu dots differ): not used until it changes (0.1.83)", bad);
		}
	}
	scr_mark_set("ok");
	scr_in = 0, scr_stage = "drawing";
}

/* (in scr_frame) 1 if the pages slide and hf.buf now has the picture, made from the two */
static int sp_picture(void) {
	scr_rect r;
	sp_pt off, cs;
	int slide;
	sp.was = 0;
	if (sp_off || !sp.ok || !sp.sv || !sp.have_bg || !sp.have_strip || !sp_where(sp.sv, &r, &off, &cs)) return 0;
	slide = sp_bool(sp.sv, "isDragging") || sp_bool(sp.sv, "isDecelerating");
#if IOS2
	{ /* (0.1.123) the pages moved in the last quarter of a second: sliding, whatever its methods say */
		static sp_pt was;
		static double moved;
		double t = scr.now();
		if (off.x != was.x || off.y != was.y) moved = t, was = off;
		slide = t - moved < 0.25;
	}
#endif
	if (!slide || !sp_same_rect(r, sp.r) || cs.x != sp.cs.x || cs.y != sp.cs.y) return 0;
	sp_compose((uint8_t *)hf.buf, off);
#if IOS2
	scr_dirty = 1; /* (looked at again soon: a real picture when they've stopped) */
#endif
	return sp.was = 1;
}

static int scr_frame(void) {
	void *app, *wins, *win[16], *b;
	float lv[16], s = (float)scr.w / 320.0f;
	scr_rect all;
	long n, i;
	int k = 0, j, r;
	if (!scr.way4) { /* iOS 3's way: its picture memory, locked while the helper draws there (0.1.33: the iOS 4 way draws
	                  * its own, then copies it: scr_copy4) */
		r = scr.lock(scr.surf, 3);
		if (r || !(b = scr.base(scr.surf))) {
			if (!r) scr.unlock(scr.surf);
			if (++scr.fails <= 2) note(2, "screen: lock: %s%x (%d)", r ? "error " : "no memory ", (unsigned)r, scr.fails);
			if (scr.fails >= 8) {
				scr.state = -1;
				note(2, "screen: it can't be locked: the helper stops drawing");
			}
			return -1;
		}
	}
	if (!scr.way4 && b != scr.at) { /* its memory moved: a new drawing place */
		void *c = scr_place(b);
		if (!c) {
			scr.unlock(scr.surf);
			scr.state = -1;
			note(2, "screen: its memory moved, and CoreGraphics made no drawing place there: the helper stops drawing");
			return -1;
		}
		void *old = scr.ctx;
		scr.ctx = c, scr.at = b;
		if (scr.ctx_release) scr.ctx_release(old); /* (the new one in place first) */
		note(2, "screen: its memory moved: a new drawing place");
	}
	app = oc_send(oc_class("UIApplication"), oc_sel("sharedApplication"));
	wins = app && answers(app, "windows") ? oc_send(app, oc_sel("windows")) : NULL;
	n = wins ? CFArrayGetCount(wins) : 0;
	for (i = 0; i < n && k < 16; i++) {
		void *w = (void *)CFArrayGetValueAtIndex(wins, i);
		float l;
		if (!w || !answers(w, "layer")) continue;
		if (answers(w, "isHidden") && ((signed char (*)(void *, void *))oc_send)(w, oc_sel("isHidden"))) continue;
		l = answers(w, "windowLevel") ? oc_send_f(w, oc_sel("windowLevel")) : 0.0f;
		for (j = k; j > 0 && lv[j - 1] > l; j--) win[j] = win[j - 1], lv[j] = lv[j - 1];
		win[j] = w, lv[j] = l, k++;
	}
	all.x = all.y = 0, all.w = (float)scr.w, all.h = (float)scr.h;
	scr_in = 1;
	void *full = scr.ctx;
	unsigned dw, dh;
	int half = scr.way4 && hf.ctx, pass, skip = 0, pres = scr_animating(), pmark = pres && anim_pics < 3;
	int swiped = half && !pres && !scr_is_app && sp_picture(); /* (0.1.83) the pages slide: made from the saved pictures */
	scr_same = 0;
	if (pres && !anim_pics++) note(2, "screen: an animation: the helper draws it on its way, %d ms long (0.1.76)", (int)((anim_until - anim_start) * 1000));
	if (pmark) scr_mark_set("anim"); /* (the first ones: if SpringBoard stops in one, its next start draws none) */
	double t0 = scr.way4 ? scr.now() : 0, t1 = 0;
	for (pass = 0; pass < 2; pass++) {
	dw = scr.w, dh = scr.h, s = (float)dw / 320.0f;
	if (swiped) goto sp_made; /* (pass 0: hf.buf has it) */
	if (half && !pass) scr.ctx = hf.ctx, dw = hf.w, dh = hf.h, s = (float)dw / 320.0f;
	else scr.ctx = full;
	scr.save(scr.ctx);
	{ /* (0.1.56) iOS 3's pictures are a 3GS's size, drawn twice as big: the quick way to make them bigger (not the
	   * slowest, best one) */
		static void (*iq)(void *, int);
		static int looked;
		if (!looked++) iq = (void (*)(void *, int))dlsym(RTLD_DEFAULT, "CGContextSetInterpolationQuality");
		if (iq) iq(scr.ctx, 2);
	}
	scr.color(scr.ctx, 0, 0, 0, 1);
	scr.fill(scr.ctx, all);
	{ /* (0.1.44) iOS 3's own idea of the screen's size in points (it thinks 640 wide here, not 320): drawn to fit */
		void *ms = oc_class("UIScreen");
		scr_rect bb = {0, 0, 0, 0};
		ms = ms && answers(ms, "mainScreen") ? oc_send(ms, oc_sel("mainScreen")) : NULL;
		if (ms && oc_stret && answers(ms, "bounds")) oc_stret(&bb, ms, oc_sel("bounds"));
		if (bb.w >= 160.0f && bb.w <= 2048.0f) s = (float)dw / bb.w;
		if (scr.frames == 0 && !pass) note(2, "screen: iOS 3's screen in points: %dx%d; drawn %d%% size (0.1.44)", (int)bb.w, (int)bb.h, (int)(s * 100));
	}
	scr.translate(scr.ctx, 0, (float)dh); /* UIKit's way up: y down from the top, in points */
	scr.scale(scr.ctx, s, -s);
	for (j = 0; j < k; j++) {
		scr_rect f = {0, 0, 0, 0};
		void *ly = oc_send(win[j], oc_sel("layer"));
		if (pres && ly && answers(ly, "presentationLayer")) { /* (0.1.76) the moving copy, while an animation runs */
			void *pl = oc_send(ly, oc_sel("presentationLayer"));
			if (pl) ly = pl;
		}
		if (!ly || !answers(ly, "renderInContext:")) continue;
		if (oc_stret && answers(win[j], "frame")) oc_stret(&f, win[j], oc_sel("frame"));
		scr.save(scr.ctx);
		scr.translate(scr.ctx, f.x, f.y);
		((void (*)(void *, void *, void *))oc_send)(ly, oc_sel("renderInContext:"), scr.ctx);
		scr.restore(scr.ctx);
		if (!pass && (scr.frames == 0 || scr.frames == 19 || dump_next)) scr_win_note(scr.frames + 1, j, win[j], ly, f, lv[j]);
		if (!pass && (scr.frames == 0 || dump_next) && lv[j] < 1050) scr_tree(win[j], 0); /* (0.1.43; 0.1.48: again when it went black) */
	}
	scr.restore(scr.ctx);
	scr.ctx = full;
sp_made:
	if (!half) break;
	if (!pass) {
		size_t hs = (size_t)hf.bpr * hf.h;
		int same = hf.prev && !memcmp(hf.prev, hf.buf, hs);
		hf_y0 = 0, hf_y1 = hf.h ? hf.h - 1 : 0;
		if (hf.prev && !same && !hf_full) { /* (0.1.77) the first and last rows that changed */
			const uint8_t *p = (const uint8_t *)hf.prev, *q = (const uint8_t *)hf.buf;
			while (hf_y0 < hf_y1 && !memcmp(p + (size_t)hf_y0 * hf.bpr, q + (size_t)hf_y0 * hf.bpr, hf.bpr)) hf_y0++;
			while (hf_y1 > hf_y0 && !memcmp(p + (size_t)hf_y1 * hf.bpr, q + (size_t)hf_y1 * hf.bpr, hf.bpr)) hf_y1--;
			memcpy((uint8_t *)hf.prev + (size_t)hf_y0 * hf.bpr, q + (size_t)hf_y0 * hf.bpr, (size_t)(hf_y1 - hf_y0 + 1) * hf.bpr);
		} else if (hf.prev && !same)
			memcpy(hf.prev, hf.buf, hs);
		if (!same) break; /* moving: the fast one, made twice as big (below) */
		/* (0.1.55) still: nothing to do (0.1.54 drew it sharp then, at full size: slow, and the dots showed anyway) */
		skip = 1, scr_same = 1;
		break;
	}
	}
	if (dump_next) dump_next = 0;
	if (pmark) scr_mark_set("ok");
	if (half) { /* (0.1.83) */
		sp.real = !swiped;
		if (!swiped && !scr_same) sp_changed(scr.now());
	}
	if (scr.way4) { /* (0.1.34) looked at first (pictures 1, 20, 100 noted); color bars if it's all black */
		int f = scr.frames + 1, big = half;
		if (skip) goto done;
		hf_full = 1; /* (0.1.77: until this one is made big below) */
		t1 = scr.now();
		if (half ? scr_look_at(f == 1 || f == 20 || f == 100 ? f : 0, hf.buf, hf.w, hf.h, hf.bpr, 4, 24)
		         : scr_look(f == 1 || f == 20 || f == 100 ? f : 0)) {
			big = 0;
			if (!scr.blacks && scr.frames > 0 && !dumped) dumped = 1, dump_next = 1, tree_notes = 30; /* (0.1.48) what's there then */
			if (scr.blacks++) ;
			else if (scr_is_app || scr.shown)
				note(2, "screen: the helper's picture %d is almost all black (the windows drew next to nothing): the last picture stays (0.1.65)", f);
			else
				note(2, "screen: the helper's picture %d is almost all black (SpringBoard's windows drew next to nothing): color bars instead, while it is", f);
			app_blacks++;
			if (scr_is_app || scr.shown) goto done; /* (0.1.65) opening or closing an app: the last picture stays on, no color bars */
			scr_bars();
		} else {
			app_blacks = 0;
			if (scr.blacks > 0 && !scr.unblack) {
				scr.unblack = 1;
				note(2, "screen: the helper's picture %d isn't almost all black (after %d that were): SpringBoard's own from now on", f, scr.blacks);
			}
		}
		if (big) { /* (0.1.64: made big in the helper's own picture, then copied at once: 0.1.63's straight into the
		            * screen showed it being drawn, line by line) (0.1.77: only the rows that changed, and the one above them:
		            * its lower half is mixed with the first changed row) */
			unsigned u0 = hf_y0 ? hf_y0 - 1 : 0;
			scr_up_check(); /* (0.1.79: the first time) */
			scr_up_rows(scr.off, u0, hf_y1);
			scr_copy4_at((size_t)(2 * u0) * scr.bpr, (size_t)(2 * (hf_y1 - u0 + 1)) * scr.bpr);
			band_rows += hf_y1 - u0 + 1, band_all += hf.h, hf_full = 0;
			if (f == 20 || f == 200 || f == 2000)
				note(2, "screen: only what changed: %lu%% of the rows made big and copied, pictures 1 to %d (0.1.77)",
				     band_all ? (unsigned long)div_u(band_rows * 100ul, band_all) : 0ul, f);
		} else
			scr_copy4();
		{ /* (0.1.79) how long each part takes, on average: drawing (CoreGraphics), then making it big and copying */
			static double sd, sb;
			static unsigned nn;
			double t2 = scr.now();
			sd += t1 - t0, sb += t2 - t1, nn++;
			if (nn == 50 || nn == 500 || nn == 5000)
				note(2, "screen: how long a picture takes: drawing %d ms, making it big and copying %d ms, on average (%u pictures; NEON %s) (0.1.79)",
				     (int)(sd * 1000 / nn), (int)(sb * 1000 / nn), nn, up_neon ? "on" : "off");
			if (t2 - t0 > 0.8) { /* (a long one: SpringBoard's main thread was held up that long) */
				static int said;
				if (said++ < 5) note(2, "screen: a slow picture: %d ms (picture %d) (0.1.79)", (int)((t2 - t0) * 1000), f);
			}
		}
		if (f == 1 && !big) scr_back(f);
		if (f == 1 || f == 3 || f == 20 || f == 100)
			note(2, "screen: picture %d: drawn in %d ms, %s in %d ms (0.1.63)", f, (int)((t1 - t0) * 1000),
			     big ? "made big and copied to the screen" : "copied to the screen", (int)((scr.now() - t1) * 1000));
	}
done:
	scr_in = 0;
	if (!scr.way4) scr.unlock(scr.surf);
	return k;
}

/* ---------- 0.1.33: iOS 4's swap ---------- */

/* iOS 4's way to put a picture on the screen: a swap (SwapBegin, SwapSetLayer, SwapEnd in iOS 4's IOMobileFramebuffer).
 * gpuprobe did one in iOS 4 at go (the screen's own picture memory on layer 0, all of it) with the screen's calls in it
 * held back: none got to the kernel (iOS 4's screen didn't change), each got a made-up answer, its numbers out 0x7e57 +
 * 0x100 * m + i, its bytes out's words 0x7e57 + 0x100 * m + 0x40 + j (m: which held-back call). It wrote them to
 * scr_swapf, one a line: "swapmsg <when> <id> <the message's words from the call's number on>" (when: 0 the screen's
 * calls before the swap, which went to the kernel then; 1 SwapBegin's, 2 SwapSetLayer's, 3 SwapEnd's). The helper
 * sends them again in that order on its own connection to the screen, with each made-up answer's marks in the later
 * calls made the real answer's (the swap's number). The kernel is the same one that was there at go */
static const char *scr_swapf = "/private/var/log/thr0wback-swap.txt";
#define SW_WORDS 1100 /* a call's words at most: its number, 16 numbers in, 4096 bytes in, the rest */
#define SW_FILE  (1 << 17)

/* 1 if all the calls went */
static int sw_quiet, sw_fails, sw_first_ok, sw_again; /* (0.1.49) the swaps after the first: their notes only when one goes wrong */
static volatile int sw_pre; /* (0.1.124, iOS 3 too: 0.1.125) the screen's open and its questions went: once, as iOS 4 does, not
                             * with each swap. Again after a swap that didn't go, and when this program is back in front */
#define SW_NONE_LEFT 0xe00002d8u /* (0.1.134) SwapBegin when the kernel has no swap left to give (kIOReturnNotReady) */
static unsigned sw_err;         /* the last swap's error (0: it went) */
static int scr_swap4(void) {
	static uint32_t w[SW_WORDS], ob_buf[1024];
	static const char *const when_s[4] = {"before it", "SwapBegin's", "SwapSetLayer's", "SwapEnd's"};
	uint32_t mk[64], real[64], nm = 0, held = 0, nw = 0, c1, c2, ib, t, on, ob, i, j, fixed;
	uint64_t sc[16], so[16];
	char *buf, *p, *e, *nl;
	int fd, n, calls = 0, when, id, bad = 0;
	kern_return_t r;
	static char *kept, *work; /* (0.1.52) the file read once, kept: a copy of it to work on each swap */
	static int kept_n;
	sw_err = 0;
	if (!sw_quiet) sw_pre = 0;
	if (!sw_quiet && kept) free(kept), free(work), kept = work = NULL; /* (a start's first swap: read again) */
	if (!kept) {
		if ((fd = open(scr_swapf, O_RDONLY)) < 0) {
			note(2, "screen: iOS 4's swap: none recorded (gpuprobe does it at go): not swapped");
			return 0;
		}
		buf = malloc(SW_FILE);
		n = buf ? (int)read(fd, buf, SW_FILE - 1) : -1;
		close(fd);
		if (n <= 0 || (buf[n] = 0, !strstr(buf, "\nswapmsg 1 ") && strncmp(buf, "swapmsg 1 ", 10)) || !(work = malloc((size_t)n + 1))) {
			free(buf);
			note(2, "screen: iOS 4's swap: none recorded (no SwapBegin in it): not swapped");
			return 0;
		}
		kept = buf, kept_n = n;
	}
	memcpy(work, kept, (size_t)kept_n + 1);
	buf = work;
	for (p = buf; p && *p && !bad; p = nl ? nl + 1 : NULL) {
		nl = strchr(p, '\n');
		if (nl) *nl = 0;
		if (strncmp(p, "swapmsg ", 8)) continue;
		when = (int)strtol(p + 8, &e, 10);
		id = (int)strtol(e, &e, 10);
		if (!when && sw_pre) continue;
		for (nw = 0; nw < SW_WORDS; nw++) {
			char *e2;
			unsigned long v = strtoul(e, &e2, 16);
			if (e2 == e) break;
			w[nw] = (uint32_t)v, e = e2;
		}
		/* its shape: the call's number, the numbers in (a count, 8 bytes each), the bytes in (a count, the bytes padded to
		 * 4), out of line in (address, size), the counts out (numbers, bytes), out of line out (address, size) */
		if (when < 0 || when > 3 || id != 2865 || nw < 3 || (c1 = w[1]) > 16 || nw < 3 + 2 * c1 || (c2 = w[2 + 2 * c1]) > 4096 ||
		    nw != (t = 3 + 2 * c1 + (c2 + 3) / 4) + 6 || w[t] || w[t + 1] || (on = w[t + 2]) > 16 || (ob = w[t + 3]) > 4096 ||
		    w[t + 4] || w[t + 5]) {
			if (!when) { /* one before the swap (the screen's open and its questions): left out, the swap tried without it */
				note(2, "screen: iOS 4's swap: a call before it the helper can't send (message %d, %u words): left out", id, nw);
				continue;
			}
			note(2, "screen: iOS 4's swap: a call the helper can't send (%s, message %d, %u words): not swapped",
			     when > 0 && when <= 3 ? when_s[when] : "?", id, nw);
			bad = 1;
			break;
		}
		ib = 3 + 2 * c1;
		for (fixed = 0, i = 2; i < t; i++) /* the marks: the real answers' (not the bytes' count) */
			for (j = 0; i != ib - 1 && j < nm; j++)
				if (w[i] == mk[j]) {
					w[i] = real[j], fixed++;
					break;
				}
		for (i = 0; i < c1; i++) sc[i] = (uint64_t)w[2 + 2 * i] | (uint64_t)w[3 + 2 * i] << 32;
		{
			uint32_t on2 = on;
			size_t ob2 = ob;
			r = IOConnectCallMethod(scr.fbc, w[0], sc, c1, &w[ib], c2, so, &on2, ob_buf, &ob2);
			calls++;
			if (r) sw_err = (unsigned)r;
			if (r && when == 1 && sw_err == SW_NONE_LEFT && sw_quiet) return sw_pre = 1, 0; /* (0.1.134) none left: tried again very soon; the
			                                                                     * screen's open and its questions aren't sent again */
			if (!sw_quiet || r) note(2, "screen: iOS 4's swap: %s call %u: %s%x%s", when_s[when], w[0], r ? "error " : "ok ", (unsigned)r,
			     fixed ? " (with the answers before it)" : "");
			if (r) {
				bad = 1;
				break;
			}
			if (when) { /* a held-back one: its real answer for its marks */
				for (i = 0; i < on2 && i < 16 && nm < 64; i++) mk[nm] = 0x7e57 + 0x100 * held + i, real[nm++] = (uint32_t)so[i];
				for (j = 0; j < ob2 / 4 && j < 64 && nm < 64; j++) mk[nm] = 0x7e57 + 0x100 * held + 0x40 + j, real[nm++] = ob_buf[j];
				held++;
			}
		}
	}
	sw_pre = !bad; /* (one that didn't go: all of them again next time) */
	if (bad) return 0;
	if (!sw_quiet) note(2, "screen: iOS 4's swap: done (%d calls): the screen shows the helper's picture, if it went as it does in iOS 4", calls);
	return 1;
}

/* (0.1.51) 0.1.50's swaps every tenth of a second kept the picture on about 1 s, then it faded to black for about
 * 0.7 s: while the helper drew the next picture (on the main thread) nothing swapped. The screen keeps a picture only
 * while it's swapped: the swaps on a thread of their own, every SW_EVERY microseconds, the drawing or not */
#if IOS2
#define SW_EVERY 17000 /* (0.1.124) under the screen's 60 a second: at 78 the kernel had no swap left to give ("IOMFB
                          fCommandPool->getCommand(false) returned NULL", over and over) */
#else
#define SW_EVERY 16000 /* (0.1.52: 50 ms blinked: 8 ms; 0.1.125: that was 76 to 105 a second in the reports, more than the
                          screen's 60, as in iOS 2: 16 ms and the swap itself is about 50) */
#endif
static volatile int sw_th_on;
static int (*sw_usleep)(unsigned);
#if IOS2
/* (0.1.123) iOS 2's usleep comes back at once here (0.1.121's report: 1083 swaps a second with 250 ms between them, 68%
 * of the main chip): the swap thread never slept. A wait for a message that never comes, with a time limit, does wait
 * (the run loops wait that way) */
static mach_port_t nap_port;
static int nap_us(unsigned us) {
	struct { mach_msg_header_t h; uint8_t t[64]; } m;
	unsigned ms = (us + 999) / 1000;
	return real_msg(&m.h, MACH_RCV_MSG | MACH_RCV_TIMEOUT, 0, sizeof m, nap_port, ms ? ms : 1, MACH_PORT_NULL) == MACH_RCV_TIMED_OUT ? 0 : -1;
}
/* how long three 20 ms sleeps take, all (ms) */
static int nap_ms3(int (*f)(unsigned)) {
	double t = scr.now();
	int i;
	for (i = 0; i < 3; i++) f(20000);
	return (int)((scr.now() - t) * 1000);
}
static int nap_pick(void) { /* 1: sw_usleep really sleeps */
	int u = nap_ms3(sw_usleep), m = -1;
	if ((nap_port = mach_reply_port())) m = nap_ms3(nap_us);
	note(2, "screen: iOS 2: three sleeps of 20 ms: usleep %d ms, waiting for a message %d ms (0.1.123)", u, m);
	if (m >= 45) sw_usleep = nap_us;
	else if (u < 45) return 0;
	return 1;
}
#endif
/* (0.1.57) the helper is in each app too now, not only SpringBoard. (0.1.58) SpringBoard alone decides who draws
 * and writes it to one small file: 0 = SpringBoard (home or lock), a pid = that app, -1 = some app is in front but
 * its pid isn't known. Each app draws only when the file names it (or -1 and the app is the active one). This stops
 * a left-over app from drawing black over the home screen (0.1.57's flashing) */
static const char *scr_front = "/private/var/log/thr0wback-front.txt";
/* scr_is_app: in a normal app (not SpringBoard, not mediaserverd), declared above */
static int (*sc_kill)(int, int);  /* (kept for later; signal 0 only asks if a pid is alive) */
static volatile int scr_front_ok = 1; /* this process may draw now (set each tick, read by the swap thread) */
static int apps_on = 1;           /* (0.1.60) on again, but light: apps stay idle until SpringBoard names them the front app */
static int fr_said = -2;          /* the last front value SpringBoard noted (so it notes only on a change) */
static volatile int app_note_on = -1; /* (0.1.61) this app's own active/inactive news (-1 none heard yet) */
static void app_cb_on(void *c, void *o, const void *n, const void *ob, const void *u) { (void)c, (void)o, (void)n, (void)ob, (void)u; app_note_on = 1; }
static void app_cb_off(void *c, void *o, const void *n, const void *ob, const void *u) { (void)c, (void)o, (void)n, (void)ob, (void)u; app_note_on = 0; }
static void app_listen(void) { /* (0.1.61) iOS 3 has no applicationState: hear the app's become-active news instead */
	static const char *const on[] = {"UIApplicationDidBecomeActiveNotification", "UIApplicationResumedNotification", NULL};
	static const char *const off[] = {"UIApplicationWillResignActiveNotification", "UIApplicationSuspendedNotification",
	                                  "UIApplicationWillTerminateNotification", NULL};
	void *(*lc)(void) = (void *(*)(void))dlsym(RTLD_DEFAULT, "CFNotificationCenterGetLocalCenter");
	void (*add)(void *, const void *, void *, const void *, const void *, long) =
	    (void (*)(void *, const void *, void *, const void *, const void *, long))dlsym(RTLD_DEFAULT, "CFNotificationCenterAddObserver");
	void *c;
	int i;
	if (!lc || !add || !(c = lc())) return;
	for (i = 0; on[i]; i++) add(c, (const void *)&app_cb_on, (void *)app_cb_on, CFStringCreateWithCString(NULL, on[i], UTF8), NULL, 4);
	for (i = 0; off[i]; i++) add(c, (const void *)&app_cb_off, (void *)app_cb_off, CFStringCreateWithCString(NULL, off[i], UTF8), NULL, 4);
}
static int app_way = -1; /* how this app knows it's active: 0 applicationState, 1 isSuspended, 2 the news */
static int app_active_now(void) { /* this app is the one in front */
	void *app;
	if (!oc_class) return 0;
	app = oc_send(oc_class("UIApplication"), oc_sel("sharedApplication"));
	if (!app) return 0;
	if (answers(app, "applicationState")) { /* (iOS 4: UIApplicationStateActive is 0) */
		app_way = 0;
		return (long)oc_send(app, oc_sel("applicationState")) == 0;
	}
	if (answers(app, "isSuspended") && app_note_on != 0) { /* (0.1.61, iOS 3) */
		app_way = 1;
		return !((signed char (*)(void *, void *))oc_send)(app, oc_sel("isSuspended"));
	}
	app_way = 2;
	return app_note_on == 1;
}
/* (0.1.61) the app in front says so itself, in a second file, each tick: SpringBoard checks it's alive and names it */
static const char *scr_claim = "/private/var/log/thr0wback-app.txt";
static int front_read_at(const char *f, int *val, long fresh);
static int front_sw; /* (0.1.127) in an app: 1 while SpringBoard's swap thread swaps for it */
#define CLAIM_FRESH 1500 /* ms (0.1.127: was 500: an app busy that long lost the screen for a moment, a flash) */
/* SpringBoard only: who is in front. 0 the home or lock screen (SpringBoard draws), a pid the app in front, -1 an app
 * in front whose pid isn't known */
static int sb_locked(void) {
	void *awc = oc_class ? oc_class("SBAwayController") : NULL, *inst;
	if (!awc || !oc_cmethod(awc, oc_sel("sharedAwayController"))) return 0;
	inst = oc_send(awc, oc_sel("sharedAwayController"));
	return inst && answers(inst, "isLocked") && ((signed char (*)(void *, void *))oc_send)(inst, oc_sel("isLocked"));
}
static int sb_front_state(void) {
	static const char *const holder[][2] = {{"SBUIController", "sharedInstance"}, {"SBApplicationController", "sharedInstance"},
	                                        {"SBApplicationController", "sharedInstanceIfExists"}, {NULL, NULL}};
	static const char *const fsel[] = {"frontmostApplication", "activeApplication", "_accessibilityFrontMostApplication", NULL};
	static int said_way;
	void *c, *inst, *app = NULL;
	int i, j, way = 0, v;
	if (!oc_class) return 0;
	if (sb_locked()) return 0; /* locked: SpringBoard draws, never an app */
	for (i = 0; holder[i][0] && !app; i++) {
		c = oc_class(holder[i][0]);
		if (!c || !oc_cmethod(c, oc_sel(holder[i][1]))) continue;
		inst = oc_send(c, oc_sel(holder[i][1]));
		if (!inst) continue;
		for (j = 0; fsel[j] && !app; j++)
			if (answers(inst, fsel[j])) way = 1 + i * 4 + j, app = oc_send(inst, oc_sel(fsel[j]));
	}
	if (!way && (c = oc_class("UIApplication")) && (inst = oc_send(c, oc_sel("sharedApplication")))) /* (0.1.61) SpringBoard itself */
		for (j = 0; fsel[j] && !way; j++)
			if (answers(inst, fsel[j])) way = 20 + j, app = oc_send(inst, oc_sel(fsel[j]));
	if (!said_way++) {
		static const char *const words[] = {"ront", "ctiv", "uspend", "Stack", "unning", "pid", NULL};
		if (way) note(2, "screen: who's in front: SpringBoard asks way %d (0.1.61)", way);
		else note(2, "screen: who's in front: SpringBoard has no way to ask; the app in front says so itself (0.1.61)");
		methods_note("SBUIController", words), methods_note("SBApplicationController", words);
		methods_note("SBApplication", words), methods_note("SBDisplayStack", words), methods_note("SpringBoard", words);
	}
	if (!way && front_read_at(scr_claim, &v, CLAIM_FRESH) && v > 0 && sc_kill && !sc_kill(v, 0)) return v; /* (0.1.61) */
	if (!app) return 0;
	if (answers(app, "pid")) {
		long pid = (long)oc_send(app, oc_sel("pid"));
		if (pid > 0) return (int)pid;
	}
	return -1;
}
static int front_ms(void) { /* (0.1.58) wall-clock ms (gettimeofday): the same for every program, and in the test
                              * it's the real clock, so it doesn't move the test's made-up time.
                              * (0.1.126) 32 bits: it goes round, and is below 0 for 24.9 days of every 49.7 (from
                              * 2026-12-16 17:56 UTC): only ever compare two of them with ms_from, never with 0 */
	static int (*gtod)(struct timeval *, void *);
	struct timeval tv;
	static int looked;
	if (!looked++) gtod = (int (*)(struct timeval *, void *))dlsym(RTLD_DEFAULT, "gettimeofday");
	if (!gtod || gtod(&tv, NULL)) return 0;
	return (int)((unsigned)tv.tv_sec * 1000u + (unsigned)div_u((unsigned long)tv.tv_usec, 1000)); /* (no signed divide: it'd add an import) */
}
static int ms_from(int then, int now) { return (int)((unsigned)now - (unsigned)then); } /* (0.1.126) right when it goes round too */
static void front_write_to(const char *f, int v) {
	char b[64];
	int fd, n;
	int ms = front_ms();
	n = (int)fmt_(b, sizeof b, "%d %d %d\n", v, ms, !scr_is_app && sw_th_on && sw_fails < 3);
	if ((fd = open(f, O_WRONLY | O_CREAT | O_TRUNC, 0644)) >= 0) {
		(void)write(fd, b, (size_t)n);
		close(fd);
	} else { /* (0.1.62) once per file */
		static int said[2];
		int k = f == scr_front ? 0 : 1;
		if (!said[k]++) note(2, "screen: who's in front: can't write %s (0.1.62)", f);
	}
}
static void front_write_val(int v) { front_write_to(scr_front, v); }
static int front_read_at(const char *f, int *val, long fresh) { /* 1 and the value if it's fresh (written in the last fresh ms) */
	char b[64], *e;
	int fd, n, ms;
	long ago;
	if ((fd = open(f, O_RDONLY)) < 0) return 0;
	n = (int)read(fd, b, sizeof b - 1);
	close(fd);
	if (n <= 0) return 0;
	b[n] = 0;
	*val = (int)strtol(b, &e, 10);
	ms = (int)strtol(e, &e, 10);
	ago = ms_from(ms, front_ms());
	if (ago > fresh || ago < -fresh) return 0;
	if (f == scr_front) front_sw = strtol(e, &e, 10) == 1;
	return 1;
}
static int front_read(int *val) { return front_read_at(scr_front, val, 1000); }
/* 1 if this process should draw and swap now */
static int scr_should_draw(void) {
	int v, st;
	if (scr_is_app) {
		static int said = -2;
		static int quiet, quiet_at; /* (0.1.126) was a time to wait for, 0 at first: below 0 the clock never got there, and no app
		                             * was ever in front (Settings and Calculator: only their loading pictures) */
		int act = app_active_now();
		if (app_blacks >= 3) { /* (0.1.65) it draws only black (opening or closing): SpringBoard's turn for a second */
			if (!quiet_at) note(2, "screen: this app's pictures are black: SpringBoard draws for a second (0.1.65)");
			app_blacks = 0, quiet = 1, quiet_at = front_ms();
		}
		if (quiet && (unsigned)ms_from(quiet_at, front_ms()) >= 1000) quiet = 0;
		{
			static int mine;
			if (act && !quiet) front_write_to(scr_claim, (int)getpid()), mine = 1; /* (0.1.61) "I'm in front" */
			else if (mine) { /* (0.1.127) "not any more", once, and only if no other app has said it's in front since */
				mine = 0;
				if (front_read_at(scr_claim, &v, CLAIM_FRESH) && v == (int)getpid()) front_write_to(scr_claim, 0);
			}
		}
		if (act != said) said = act, note(2, "screen: this app (%d) is %s (way %d) (0.1.61)", (int)getpid(), act ? "active" : "not active", app_way);
		{ /* (0.1.84) the camera app (MobileSlideShow) kept running after you left it, and the phone lagged: 6 s after it
		   * stops being the active app, it quits, as iOS 3's apps do when you leave them (if it's still there 3 s
		   * after that, it's stopped for good) */
			static int cam = -1, was_act;
			static int off_since, term_at;
			if (cam < 0) cam = getprogname() && !strcmp(getprogname(), "MobileSlideShow");
			if (cam && sc_kill) {
				int now = front_ms();
				if (act) was_act = 1, off_since = 0, term_at = 0;
				else if (was_act && !off_since) off_since = now;
				else if (was_act && !term_at && ms_from(off_since, now) >= 6000) {
					note(2, "screen: the camera app wasn't in front for 6 s: it quits, as iOS 3's apps do when you leave them (0.1.84)");
					save_log();
					term_at = now;
					(void)sc_kill((int)getpid(), SIGTERM);
				} else if (term_at && ms_from(term_at, now) >= 3000) {
					note(2, "screen: the camera app didn't quit: stopped (0.1.84)");
					save_log();
					(void)sc_kill((int)getpid(), SIGKILL);
				}
			}
		}
		if (!front_read(&v)) return 0;    /* SpringBoard isn't saying: don't draw (stay idle) */
		return v == (int)getpid() && act; /* (0.1.60) only when SpringBoard names me and I'm the active app: two programs never fight */
	}
	if (dark) { /* (0.1.128) the screen is off: SpringBoard has it (black), no app draws */
		front_write_val(0);
		return 1;
	}
	st = sb_front_state(); /* SpringBoard: the one that writes the file */
	{ /* (0.1.76) an app opening: SpringBoard keeps the screen while its zoom runs (up to 1.5 s after the app came to
	   * the front), then the app draws */
		static int last_st;
		static double since;
		if (anim_until > 0 && !scr_noanim) {
			double t = scr.now();
			if (st != last_st) last_st = st, since = t;
			if (st != 0 && t < anim_until && t - since < 1.5) {
				static int said;
				if (!said++) note(2, "screen: an app opens: SpringBoard draws its animation first (0.1.76)");
				front_write_val(0);
				return 1;
			}
		}
	}
	front_write_val(st);
	if (st != fr_said) {
		fr_said = st;
		if (st == 0) note(2, "screen: in front now: the home or lock screen (SpringBoard draws) (0.1.58)");
		else if (st > 0) note(2, "screen: in front now: an app, pid %d (it draws) (0.1.58)", st);
		else note(2, "screen: in front now: an app (its pid isn't known; it draws if it's the active one) (0.1.58)");
	}
	return st == 0;
}
static mach_port_t sw_port; /* (0.1.75) the swap thread, for how much of the chip it uses */
/* (0.1.134) the screen blinked black for one of its 60 pictures a second whenever the main chip was busy (a video of it,
 * frame by frame: 77 times in 60 s, on the lock screen, the home screen and in apps). The swap thread asked to go first
 * with a fixed priority and the kernel said no (0.1.55), so it waited its turn behind the drawing. Now it asks the way
 * iOS's own sound threads do: a little time, on time (THREAD_TIME_CONSTRAINT_POLICY, any program may), and it wakes by
 * the clock, one swap every SW_PERIOD however long the swap took */
#ifndef SW_PERIOD
#define SW_PERIOD 18000 /* 55 a second: under the screen's 60 (over it the kernel has no swap left). ios3_boot 0.1.162's
                         * sb-fast.dylib: the released sb.dylib with 16000 here (tools/fast.py), a test */
#endif
#define SW_RETRY  3000
static struct {
	uint64_t (*now)(void);
	int (*until)(uint64_t);
	uint32_t numer, denom; /* the clock's: ticks * numer / denom = ns */
	int rt;                /* 1: the kernel said yes */
} swc;
static unsigned sw_n, sw_late, sw_none; /* swaps, how many came over 34 ms after the one before, no swap left */
static double sw_worst;                 /* the longest wait between two, s */
static uint32_t sw_ticks(unsigned us) { return (uint32_t)div_u((unsigned long)us * 1000ul / 8ul * swc.denom, swc.numer) * 8u; }
#if !IOS2
static void sw_realtime(void) {
	int (*tb)(uint32_t *) = (int (*)(uint32_t *))dlsym(RTLD_DEFAULT, "mach_timebase_info");
	kern_return_t (*pol)(mach_port_t, unsigned, int *, unsigned) =
	    (kern_return_t(*)(mach_port_t, unsigned, int *, unsigned))dlsym(RTLD_DEFAULT, "thread_policy_set");
	uint32_t f[2] = {0, 0};
	int v[4], i, ms;
	kern_return_t r = -1;
	double t;
	swc.now = (uint64_t(*)(void))dlsym(RTLD_DEFAULT, "mach_absolute_time");
	swc.until = (int (*)(uint64_t))dlsym(RTLD_DEFAULT, "mach_wait_until");
	if (tb) tb(f);
	swc.numer = f[0], swc.denom = f[1];
	if (!swc.now || !swc.until || !swc.numer || !swc.denom || swc.numer > 1000 || swc.denom > 1000) {
		swc.until = NULL;
		note(2, "screen: the swap thread: no clock to wake by: as before (0.1.134)");
		return;
	}
	t = scr.now(); /* does it really wait? */
	for (i = 0; i < 3; i++) swc.until(swc.now() + sw_ticks(20000));
	ms = (int)((scr.now() - t) * 1000);
	if (ms < 45 || ms > 400) {
		swc.until = NULL;
		note(2, "screen: the swap thread: three waits of 20 ms took %d ms: as before (0.1.134)", ms);
		return;
	}
	if (pol && sw_port) {
		v[0] = (int)sw_ticks(SW_PERIOD), v[1] = (int)sw_ticks(3000), v[2] = (int)sw_ticks(8000), v[3] = 1;
		r = pol(sw_port, 2, v, 4); /* THREAD_TIME_CONSTRAINT_POLICY: every, for, done within, may be stopped */
	}
	swc.rt = !r;
	note(2, "screen: the swap thread on time: %s (%x), three waits of 20 ms: %d ms (0.1.134)", r ? "no" : "yes", (unsigned)r, ms);
}
#endif
static void *sw_loop(void *x) {
	int n = 0, bad = 0;
	double t0 = 0;
	(void)x;
	{
		mach_port_t (*me)(void) = (mach_port_t(*)(void))dlsym(RTLD_DEFAULT, "mach_thread_self");
		if (me) sw_port = me();
	}
	{ /* (0.1.55) its picture missed now and then (a short flicker) while the main thread drew: this one first */
		int (*setp)(pthread_t, int, const struct sched_param *) =
		    (int (*)(pthread_t, int, const struct sched_param *))dlsym(RTLD_DEFAULT, "pthread_setschedparam");
		int (*maxp)(int) = (int (*)(int))dlsym(RTLD_DEFAULT, "sched_get_priority_max");
		struct sched_param sp;
		int r = -1;
		memset(&sp, 0, sizeof sp);
#if IOS2
		setp = NULL; /* (0.1.120) not first on iOS 2: SpringBoard's main thread must get its turn */
		if (!nap_pick()) { /* (never a thread that doesn't sleep: the main thread swaps between pictures then) */
			note(2, "screen: iOS 2: no sleep works: no swap thread (0.1.123)");
			sw_th_on = 0;
			return NULL;
		}
#endif
		if (setp && maxp && (sp.sched_priority = maxp(SCHED_RR)) > 0) r = setp(pthread_self(), SCHED_RR, &sp);
		if (r && setp && maxp && (sp.sched_priority = maxp(SCHED_OTHER)) > 0) r = setp(pthread_self(), SCHED_OTHER, &sp);
		note(2, "screen: the swap thread first: %s (priority %d) (0.1.55)", r ? "no" : "yes", sp.sched_priority);
	}
#if !IOS2
	sw_realtime();
#endif
	for (;;) {
		static int none;    /* no swap left, in a row */
		static double last; /* the last one that went */
		static uint64_t at;
		int ok;
		if (dark || !swc.until) sw_usleep(none ? SW_RETRY : dark ? 100000 : SW_EVERY), at = 0; /* (0.1.128: the screen is off: 10 a second do, for the battery) */
		else { /* (0.1.134) */
			uint64_t n2 = swc.now(), every = sw_ticks(none ? SW_RETRY : SW_PERIOD);
			at = !at || none || at + every < n2 ? n2 + (at && !none ? 0 : every) : at + every; /* (late: now, and on from here) */
			if (at > n2) swc.until(at);
		}
		if (scr.state < 0 || fb_open || scr.noswap || sw_fails >= 3) break;
		/* (0.1.57: waited here while another program was in front. 0.1.127: no: the screen fades to black when nothing swaps,
		 * and an app swaps only between its pictures, on its main thread. The swap is of the same screen memory, whoever
		 * drew in it: this thread swaps for the app too, and tells it so (front_write_to's third number)) */
		pthread_mutex_lock(&swk);
		sw_in = 1;
		ok = scr_swap4();
		sw_in = 0;
		pthread_mutex_unlock(&swk);
		if (!ok && sw_err == SW_NONE_LEFT && ++none < 200) { /* (0.1.134) not a failure: again in 3 ms */
			if (!sw_none++) note(2, "screen: the kernel had no swap left to give: again in 3 ms (0.1.134)");
			continue;
		}
		none = 0;
		if (ok) {
			double t = scr.now(), g = last > 0 && !dark ? t - last : 0;
			last = dark ? 0 : t, sw_n++;
			if (g > 0.034) sw_late++;
			if (g > sw_worst) sw_worst = g;
		}
		if (!ok) {
			sw_fails++;
			if (++bad <= 5) note(2, "screen: the swap thread's swap didn't go (%d in a row) (0.1.51)", sw_fails);
		} else {
			sw_fails = 0;
			if (++n == 1) t0 = scr.now();
			if (n == 10 || n == 1000 || n == 10000) note(2, "screen: swapped on its own thread: %d times (0.1.51)", n);
			if (n == 501) note(2, "screen: 500 swaps took %d ms: %d a second (0.1.52)", (int)((scr.now() - t0) * 1000),
			                   (int)(500 / (scr.now() - t0 + 0.0001)));
		}
	}
	note(2, "screen: the swap thread stopped after %d swaps (0.1.51)", n);
	sw_th_on = 0;
	return NULL;
}
static void sw_start(void) {
	int (*mk)(pthread_t *, const pthread_attr_t *, void *(*)(void *), void *) =
	    (int (*)(pthread_t *, const pthread_attr_t *, void *(*)(void *), void *))dlsym(RTLD_DEFAULT, "pthread_create");
	pthread_t t;
	sw_usleep = (int (*)(unsigned))dlsym(RTLD_DEFAULT, "usleep");
#ifdef SW_TEST_NOTHREAD
	mk = NULL;
#endif
	sw_th_on = 1;
	if (!mk || !sw_usleep || mk(&t, NULL, sw_loop, NULL)) {
		sw_th_on = 0;
		note(2, "screen: no swap thread: swaps between pictures on the main thread (0.1.51)");
		return;
	}
	note(2, "screen: swaps on their own thread now, every %d ms, while the helper draws too (0.1.51)", SW_EVERY / 1000);
}

/* after the first picture: put it on the screen (layer 0), the iOS 4 way (scr_swap4) or iOS 3's (0.1.32). 0.1.33: the
 * mark says "swap" while it does it: if SpringBoard stops in it, its next starts in this start of iOS 3 don't swap */
static void scr_show(void) {
	scr_rect all;
	int t = 0, r1 = -1, r2 = -1, r3 = -1;
	if (scr.noswap) {
		note(2, "screen: not swapped (SpringBoard stopped in a swap before, in this start of iOS 3)");
		return;
	}
	if (!scr.way4 && (!scr.swap_begin || !scr.swap_layer || !scr.swap_end)) {
		note(2, "screen: no swap functions: shown as it is");
		return;
	}
	save_log(); /* (the notes so far: on the disk before it) */
	scr_mark_set("swap");
	scr_stage = "swap";
	scr_in = 1; /* (a crash in it: the mark too) */
	sw_quiet = 0, sw_fails = 0, sw_first_ok = 0; /* (0.1.49: the first swap noted in full) */
	if (scr.way4) {
		if ((sw_first_ok = scr_swap4())) { sw_quiet = 1; if (!scr_is_app) sw_start(); } /* (0.1.60) apps don't run the fast swap thread */
	} else {
		all.x = all.y = 0, all.w = (float)scr.w, all.h = (float)scr.h;
		if (!(r1 = scr.swap_begin(scr.fb, &t))) r2 = scr.swap_layer(scr.fb, 0, scr.surf, all, all, 0), r3 = scr.swap_end(scr.fb);
	}
	scr_in = 0;
	scr_stage = "drawing";
	if (!scr.way4) note(2, "screen: shown (swap begin %x, layer 0 %x, end %x)", (unsigned)r1, (unsigned)r2, (unsigned)r3);
}

/* ---------- 0.1.34: the screen's light, and the helper's picture looked at ---------- */

/* 0.1.33's picture went to the screen (the swap was ok), and the screen stayed black without even the faint glow of a
 * lit black screen: its light (the backlight, AppleARMBacklight) was off. In a real start iBoot's Apple logo turns it on
 * and it stays on: iOS 3's SpringBoard reads it at its start (IODisplayParameters: brightness: min, max, value) and
 * turns it on when the Home button wakes the phone (0.1.32's faint light), not at its start. After the swap the helper
 * reads it and sets it once (the "brightness" property, as IOKit's display functions set it): to iOS 4's at go (gpuprobe
 * wrote it in scr_swapf) if that isn't low (an eighth), else to what it is if that isn't low (a quarter), else to three
 * quarters; then reads it again. At pictures 5, 10, 20 and 40 it reads it again and sets it again if it's under a
 * quarter (twice at most: SpringBoard turns it off when it locks the phone). It notes the power states of the screen's
 * parts (IOPowerManagement). The mark says "light" while it sets it: if SpringBoard stops in it, its next starts in
 * this start of iOS 3 leave the light alone ("nolight"). The properties set by iOS 3 are noted too (k_rep: 2828) */
static struct {
	const void *(*get)(io_registry_entry_t, CFStringRef, const void *, uint32_t); /* IOKit's, CoreFoundation's (dlsym) */
	kern_return_t (*set)(io_registry_entry_t, CFStringRef, const void *);
	const void *(*num)(const void *, long, const void *);
	unsigned char (*val)(const void *, long, void *);
	unsigned long (*num_t)(void), (*dict_t)(void);
	kern_return_t (*sets)(io_registry_entry_t, const void *); /* (0.1.35) IORegistryEntrySetCFProperties */
	void *(*mdict)(const void *, long, const void *, const void *); /* CFDictionaryCreateMutable */
	const void *kcb, *vcb; /* kCFTypeDictionaryKeyCallBacks, ...ValueCallBacks */
	int three; /* the last set: 1 the iOS 3 way (3 together), 0 brightness alone */
	int loaded;
} lit;

#define LIT_SINT32 3 /* CFNumber's kinds */
#define LIT_SINT64 4

static int lit_load(void) {
	if (!lit.loaded) {
		lit.loaded = 1;
		lit.get = (const void *(*)(io_registry_entry_t, CFStringRef, const void *, uint32_t))dlsym(RTLD_DEFAULT, "IORegistryEntryCreateCFProperty");
		lit.set = (kern_return_t(*)(io_registry_entry_t, CFStringRef, const void *))dlsym(RTLD_DEFAULT, "IORegistryEntrySetCFProperty");
		lit.num = (const void *(*)(const void *, long, const void *))dlsym(RTLD_DEFAULT, "CFNumberCreate");
		lit.val = (unsigned char (*)(const void *, long, void *))dlsym(RTLD_DEFAULT, "CFNumberGetValue");
		lit.num_t = (unsigned long (*)(void))dlsym(RTLD_DEFAULT, "CFNumberGetTypeID");
		lit.dict_t = (unsigned long (*)(void))dlsym(RTLD_DEFAULT, "CFDictionaryGetTypeID");
		lit.sets = (kern_return_t(*)(io_registry_entry_t, const void *))dlsym(RTLD_DEFAULT, "IORegistryEntrySetCFProperties");
		lit.mdict = (void *(*)(const void *, long, const void *, const void *))dlsym(RTLD_DEFAULT, "CFDictionaryCreateMutable");
		lit.kcb = dlsym(RTLD_DEFAULT, "kCFTypeDictionaryKeyCallBacks");
		lit.vcb = dlsym(RTLD_DEFAULT, "kCFTypeDictionaryValueCallBacks");
	}
	return lit.get && lit.val && lit.num_t && lit.dict_t;
}

/* e's property k, if it's a dictionary (NULL: not; let go by the caller) */
static const void *lit_dict(io_registry_entry_t e, const char *k) {
	CFStringRef s = CFStringCreateWithCString(NULL, k, UTF8);
	const void *p = s ? lit.get(e, s, NULL, 0) : NULL;
	if (s) CFRelease(s);
	if (p && CFGetTypeID(p) != lit.dict_t()) {
		CFRelease(p);
		p = NULL;
	}
	return p;
}

/* d's value under k (not kept) */
static const void *lit_in(const void *d, const char *k) {
	CFStringRef s = CFStringCreateWithCString(NULL, k, UTF8);
	const void *v = s ? CFDictionaryGetValue((CFDictionaryRef)d, s) : NULL;
	if (s) CFRelease(s);
	return v;
}

/* the whole number in d under k: 1 if it's there */
static int lit_num(const void *d, const char *k, long *v) {
	const void *n = lit_in(d, k);
	int64_t x = 0;
	if (!n || CFGetTypeID(n) != lit.num_t() || !lit.val(n, LIT_SINT64, &x) || x < -2147483647 || x > 2147483647) return 0;
	*v = (long)x;
	return 1;
}

/* what p is, in a few words on one line (when it isn't as expected) */
static void lit_desc(const void *p, char *out, size_t cap) {
	CFStringRef d = CFCopyDescription(p);
	char t[2048];
	size_t i, l = 0;
	int sp = 0;
	out[0] = 0;
	if (!d) return;
	if (!CFStringGetCString(d, t, sizeof t, UTF8)) strcpy(t, "(too long)");
	CFRelease(d);
	for (i = 0; t[i] && l + 2 < cap; i++) {
		if (t[i] == ' ' || t[i] == '\n' || t[i] == '\t' || t[i] == '\r') {
			sp = 1;
			continue;
		}
		if (sp && l) out[l++] = ' ';
		sp = 0;
		out[l++] = t[i];
	}
	out[l] = 0;
}

/* AppleARMBacklight's brightness: 1 if read; else what its IODisplayParameters are in why */
static int lit_read(io_service_t e, long *mn, long *mx, long *v, char *why, size_t cap) {
	const void *p = lit_dict(e, "IODisplayParameters"), *b;
	int ok;
	why[0] = 0;
	if (!p) {
		fmt_(why, cap, "it has no IODisplayParameters");
		return 0;
	}
	b = lit_in(p, "brightness");
	ok = b && CFGetTypeID(b) == lit.dict_t() && lit_num(b, "min", mn) && lit_num(b, "max", mx) && lit_num(b, "value", v);
	if (!ok) lit_desc(p, why, cap);
	CFRelease(p);
	return ok;
}

/* iOS 4's at go: gpuprobe's line in scr_swapf, "backlight: AppleARMBacklight brightness <value> (min <min>, max <max>)":
 * 1 if it's there */
static int lit_go(long *mn, long *mx, long *v) {
	static const char key[] = "backlight: AppleARMBacklight brightness ";
	char *buf = malloc(SW_FILE), *p, *e;
	int fd, n, ok = 0;
	if (!buf) return 0;
	if ((fd = open(scr_swapf, O_RDONLY)) >= 0) {
		n = (int)read(fd, buf, SW_FILE - 1);
		close(fd);
		buf[n > 0 ? n : 0] = 0;
		for (p = buf; (p = strstr(p, key)) && p > buf && p[-1] != '\n'; p++)
			;
		if (p) {
			p += sizeof key - 1;
			*v = strtol(p, &e, 10);
			if (e != p && !strncmp(e, " (min ", 6)) {
				*mn = strtol(p = e + 6, &e, 10);
				if (e != p && !strncmp(e, ", max ", 6)) {
					*mx = strtol(p = e + 6, &e, 10);
					ok = e != p && *e == ')' && *mx > *mn && *v >= *mn && *v <= *mx;
				}
			}
		}
	}
	free(buf);
	return ok;
}

/* the power states of the screen's parts: the screen, its panel, its light (IOPowerManagement: CurrentPowerState of
 * MaxPowerState) */
static void lit_power(const char *when) {
	char c[128], o[320];
	const char *parts[3];
	size_t l = 0;
	long cur, max;
	int i, b = enter();
	if (!lcd_class(c)) strcpy(c, "AppleCLCD");
	parts[0] = c, parts[1] = "ApplePinotLCD", parts[2] = "AppleARMBacklight";
	for (i = 0; i < 3; i++) {
		io_service_t s = IOServiceGetMatchingService(MACH_PORT_NULL, IOServiceMatching(parts[i]));
		const void *p = s ? lit_dict(s, "IOPowerManagement") : NULL;
		l += fmt_(o + l, sizeof o - l, "%s%s ", i ? ", " : "", parts[i]);
		if (!s) l += fmt_(o + l, sizeof o - l, "isn't there");
		else if (!p || !lit_num(p, "CurrentPowerState", &cur)) l += fmt_(o + l, sizeof o - l, "?");
		else if (lit_num(p, "MaxPowerState", &max)) l += fmt_(o + l, sizeof o - l, "%ld of %ld", cur, max);
		else l += fmt_(o + l, sizeof o - l, "%ld", cur);
		if (p) CFRelease(p);
		if (s) IOObjectRelease(s);
	}
	leave(b);
	note(2, "screen: power (%s): %s", when, o);
}

/* the light set to v; its result. 0.1.35: the way iOS 3's SpringBoard turns it on, in one set: brightness v,
 * backlight-level 255, FadePeriod 0 (0.1.34 set brightness alone; the light stayed off). Without what that needs:
 * brightness alone, as before */
static kern_return_t lit_set(io_service_t e, long v) {
	static const char *const ks[3] = {"brightness", "backlight-level", "FadePeriod"};
	int32_t vs[3];
	CFStringRef k[3] = {NULL, NULL, NULL};
	const void *n[3] = {NULL, NULL, NULL};
	void *d = NULL;
	kern_return_t r = (kern_return_t)0xe00002bd; /* (no memory) */
	int j, all = 1;
	vs[0] = (int32_t)v, vs[1] = 255, vs[2] = 0;
	for (j = 0; j < 3; j++) {
		k[j] = CFStringCreateWithCString(NULL, ks[j], UTF8);
		n[j] = lit.num(NULL, LIT_SINT32, &vs[j]);
		if (!k[j] || !n[j]) all = 0;
	}
	if (all && lit.sets && lit.mdict && lit.kcb && lit.vcb && (d = lit.mdict(NULL, 0, lit.kcb, lit.vcb))) {
		for (j = 0; j < 3; j++) CFDictionarySetValue((CFMutableDictionaryRef)d, k[j], n[j]);
		r = lit.sets(e, d);
		lit.three = 1;
		CFRelease(d);
	} else if (k[0] && n[0])
		r = lit.set(e, k[0], n[0]), lit.three = 0;
	for (j = 0; j < 3; j++) {
		if (n[j]) CFRelease(n[j]);
		if (k[j]) CFRelease(k[j]);
	}
	return r;
}

/* the light set to scr.lit_to, and read again (busy): noted with what's before it (t) */
static void lit_to(io_service_t e, const char *t) {
	long m2 = 0, x2 = 0, v2 = 0;
	char w2[240];
	int b = enter(), got;
	kern_return_t r = lit_set(e, scr.lit_to);
	got = lit_read(e, &m2, &x2, &v2, w2, sizeof w2);
	leave(b);
	scr.lit_sets++;
	const char *how = lit.three ? " (iOS 3's way: backlight-level 255, FadePeriod 0 too)" : " (brightness alone)";
	if (got) note(2, "screen: its light %s set to %ld%s: %s%x; now %ld", t, scr.lit_to, how, r ? "error " : "ok ", (unsigned)r, v2);
	else note(2, "screen: its light %s set to %ld%s: %s%x; now not read (%s)", t, scr.lit_to, how, r ? "error " : "ok ", (unsigned)r, w2);
}

/* n 0: after the swap (read, set, read again). n > 0: at that picture (read; set again if it's low) */
/* a quarter of the light's range (mx > mn), without the chip's divide routine */
static long lit_q(long mn, long mx) {
	return (long)(((unsigned long)mx - (unsigned long)mn) >> 2);
}

static void lit_do(int n) {
	static const char *const how_s[3] = {"(iOS 4's at go)", "(what it was)", "(three quarters)"};
	io_service_t e;
	long mn = 0, mx = 0, v = 0, gm = 0, gx = 0, gv = 0, q;
	char why[240], t[80];
	int got, go4, b = enter();
	e = IOServiceGetMatchingService(MACH_PORT_NULL, IOServiceMatching("AppleARMBacklight"));
	got = e ? lit_read(e, &mn, &mx, &v, why, sizeof why) : 0;
	leave(b);
	if (!e) {
		if (!n) note(2, "screen: its light: no AppleARMBacklight: left alone");
		return;
	}
	if (n) { /* at a picture */
		if (!got) note(2, "screen: its light at picture %d: not read (%s)", n, why);
		else if (mx > mn && v < mn + lit_q(mn, mx) && v < scr.lit_to && scr.lit_sets < 3 && lit.set && lit.num) { /* (low, and under
			 * what the helper set: its own level, iOS 4's at go, can be under a quarter) */
			fmt_(t, sizeof t, "at picture %d: %ld, low (min %ld, max %ld): again", n, v, mn, mx);
			lit_to(e, t);
		} else
			note(2, "screen: its light at picture %d: %ld (min %ld, max %ld)", n, v, mn, mx);
		if (n == 20) lit_power("picture 20");
		IOObjectRelease(e);
		return;
	}
	go4 = lit_go(&gm, &gx, &gv);
	if (got) note(2, "screen: its light (AppleARMBacklight): %ld (min %ld, max %ld)%s", v, mn, mx, mx > mn && v < mn + lit_q(mn, mx) ? ": low" : "");
	else note(2, "screen: its light (AppleARMBacklight): not read (%s)", why);
	if (go4) note(2, "screen: its light in iOS 4 at go: %ld (min %ld, max %ld)", gv, gm, gx);
	else note(2, "screen: its light in iOS 4 at go: not recorded");
	lit_power("after the swap");
	if (!got && go4) mn = gm, mx = gx; /* (its range: iOS 4's) */
	if ((!got && !go4) || mx <= mn) note(2, "screen: its light: not set (how far it goes isn't known)");
	else if (!lit.set || !lit.num) note(2, "screen: its light: not set (iOS 3 has no IORegistryEntrySetCFProperty)");
	else {
		q = lit_q(mn, mx);
		if (go4 && gv > mn + (q >> 1) && gv <= mx) scr.lit_to = gv, b = 0;
		else if (got && v >= mn + q && v <= mx) scr.lit_to = v, b = 1;
		else scr.lit_to = mx - q, b = 2;
		save_log(); /* (the notes so far: on the disk before it) */
		lit_to(e, how_s[b]);
	}
	IOObjectRelease(e);
}

/* the light (lit_do), with the mark saying "light" while the helper's at it */
static void scr_light(int n) {
	if (scr.nolight || !lit_load()) {
		if (!n) note(2, scr.nolight ? "screen: its light: left alone (SpringBoard stopped while the helper set it, in this start of iOS 3)"
		                            : "screen: its light: iOS 3 has no IORegistryEntryCreateCFProperty: left alone");
		return;
	}
	scr_mark_set("light");
	scr_stage = "light";
	scr_in = 1;
	lit_do(n);
	scr_in = 0;
	scr_stage = "drawing";
	scr_mark_set("ok");
	if (!n) save_log();
}

/* --- dark start --- */
/* (0.1.128) the power button. iOS 3 turns the light off then (its power too, and nothing turned it on again: lit_keep,
 * h_nodim), so the helper kept it on, and the last picture stayed there: it looked frozen. Now the helper turns the
 * screen off itself: a black picture, and the light very low (never 0). The next press of the power or Home button, or
 * iOS 3 waking the screen itself (undimScreen: an alarm), or the phone unlocked: the light as it was, and a new picture */
static int dark_at;        /* front_ms() then */
static long dark_was;      /* the light before it (0: not changed) */
static int dark_locked;    /* the phone was locked while it's dark */
static double dark_drew;
static int lk_woke, lk_held, home_on, home_at, home_ups;

static void dark_paint(void) {
	volatile uint32_t *q = (volatile uint32_t *)scr.off; /* (volatile: else it's memset_pattern16, which iOS 2 hasn't) */
	size_t i, n = scr.size / 4;
	for (i = 0; i < n; i++) q[i] = 0xff000000u;
	hf_full = 1; /* (the next picture: all of it) */
	scr_copy4();
}
/* the light to v (0: only read): what it was, or -1 */
static long dark_light(long v) {
	long mn = 0, mx = 0, was = 0;
	char why[240];
	io_service_t e;
	int b, ok = 0;
	if (scr.nolight || !lit_load() || !lit.set || !lit.num) return -1;
	b = enter();
	if ((e = IOServiceGetMatchingService(MACH_PORT_NULL, IOServiceMatching("AppleARMBacklight")))) {
		ok = lit_read(e, &mn, &mx, &was, why, sizeof why);
		if (ok && v > 0 && v != was) ok = !lit_set(e, v);
		IOObjectRelease(e);
	}
	leave(b);
	return ok ? was : -1;
}
static void dark_on(const char *why) {
	static int said;
	long v;
	if (dark || scr_is_app) return;
	if (scr.state != 1 || !scr.way4 || !scr.off || !scr.shown) {
		if (said++ < 20) note(2, "screen: can't go dark (%s): drawing %d, the iOS 4 way %d, pictures shown %d (%d) (0.1.129)", why, scr.state, scr.way4, scr.shown, said);
		return;
	}
	dark = 1, dark_at = front_ms(), dark_locked = 0, dark_was = 0, dark_drew = scr.now();
	dark_paint();
	v = dark_light(0);
	if (v > DARK_LIT && dark_light(DARK_LIT) >= 0) dark_was = v;
	if (said++ < 20) note(2, "screen: the screen goes dark (%s): its light %ld, now %ld (%d) (0.1.128)", why, v, dark_was ? (long)DARK_LIT : v, said), save_log();
}
static void dark_off(const char *why) {
	static int said;
	long r = 0;
	if (!dark) return;
	dark = 0, dark_ask = 0, ios_off = 0;
	if (dark_was) r = dark_light(dark_was);
	scr_dirty = 1, sw_pre = 0, scr.next = 0;
	if (hf.prev) memset(hf.prev, 0x5a, (size_t)hf.bpr * hf.h);
	if (said++ < 20) note(2, "screen: the screen is back (%s): its light %ld%s, dark for %d ms (%d) (0.1.128)", why, dark_was, r < 0 ? " (NOT set)" : "", ms_from(dark_at, front_ms()), said), save_log();
}
/* (0.1.129) iOS 3 turned its light off or on itself (lit_keep): the screen follows, whichever button it was */
static void dark_asked(void) {
	int q = dark_ask;
	if (!q) return;
	dark_ask = 0;
	if (q == 1) dark_on("iOS 3 turned its light off");
	else dark_off("iOS 3 turned its light on");
}
/* 1 while it's dark: nothing else is drawn */
static int dark_tick(double t) {
	if (!dark) return 0;
	if (sb_locked()) dark_locked = 1;
	else if (dark_locked) { /* (a slide in the dark) */
		dark_off("unlocked");
		return 0;
	}
	/* (an app may finish a picture it was drawing: black again for a while, then every 2 s) */
	if ((unsigned)ms_from(dark_at, front_ms()) < 1500 || t - dark_drew >= 2.0) dark_paint(), dark_drew = t;
	return 1;
}
/* what a button does to the screen. before: iOS 3's own part hasn't run yet */
static void dark_button(int h, int before) {
	static int said, last;
	if (scr_is_app) return;
	btn_n++;
	if (before && said < 60 && (h != H_UNDIM || dark)) { /* (0.1.129) each press, on the disk at once */
		int now = front_ms();
		said++;
		note(2, "screen: button %d: %s, %d ms after the one before%s (0.1.129)", said, hk[h].sel, said > 1 ? ms_from(last, now) : 0, dark ? ", the screen is dark" : "");
		last = now;
		save_log();
	}
	if (before) {
		if (h == H_LKDN) lk_held = 0, lk_woke = dark, dark_off("the power button");
		else if (h == H_LKHELD) lk_held = 1; /* (the slider to turn it off) */
		else if (h == H_HOMEDN) home_on = 1, home_at = front_ms(), lk_woke = 1, dark_off("the Home button"); /* (with the power button: a screenshot) */
		else if (h == H_HOMEUP) home_on = 0, home_ups = 1;
		else if (h == H_UNDIM && dark && (unsigned)ms_from(dark_at, front_ms()) >= 1000) dark_off("iOS 3 woke it");
	} else if (h == H_LKUP) {
		/* (0.1.129: Home is still held only if iOS 3 says when it's let go at all, and it went down just before) */
		int home = home_on && home_ups && (unsigned)ms_from(home_at, front_ms()) < 2000;
		if (!lk_woke && !lk_held && !home) dark_on("the power button");
		else if (said < 60) note(2, "screen: button %d: the screen stays on:%s%s%s (0.1.129)", said, lk_woke ? " it was dark, or Home was pressed too" : "", lk_held ? " held long" : "", home ? " Home is held" : ""), save_log();
		lk_woke = 1; /* (until the next press) */
	}
}
/* --- dark end --- */
static void *h_button(void *self, void *cmd, void *a) {
	int i, h = -1;
	void *r = NULL;
	for (i = H_LKDN; i <= H_UNDIM; i++)
		if (oc_sel(hk[i].sel) == cmd) h = i;
	if (h < 0) return NULL;
	dark_button(h, 1);
	if (hk[h].orig) r = ((void *(*)(void *, void *, void *))hk[h].orig)(self, cmd, a);
	dark_button(h, 0);
	return r;
}

/* (0.1.75) how hard the main chip works: every 30 s while the helper draws (the first 4 times, then every 5 minutes),
 * the share of the time this program used it, and the swap thread's share of that. Both from the kernel's own counts */
static double th_secs(mach_port_t t) {
	static kern_return_t (*ti)(thread_act_t, thread_flavor_t, thread_info_t, mach_msg_type_number_t *);
	struct thread_basic_info bi;
	mach_msg_type_number_t c = THREAD_BASIC_INFO_COUNT;
	if (!ti) ti = (kern_return_t (*)(thread_act_t, thread_flavor_t, thread_info_t, mach_msg_type_number_t *))dlsym(RTLD_DEFAULT, "thread_info");
	if (!ti || !t || ti(t, THREAD_BASIC_INFO, (thread_info_t)&bi, &c)) return -1;
	return bi.user_time.seconds + bi.system_time.seconds + (bi.user_time.microseconds + bi.system_time.microseconds) * 1e-6;
}
static double ru_secs(void) {
	static int (*ru)(int, struct rusage *);
	struct rusage u;
	if (!ru) ru = (int (*)(int, struct rusage *))dlsym(RTLD_DEFAULT, "getrusage");
	if (!ru || ru(RUSAGE_SELF, &u)) return -1;
	return u.ru_utime.tv_sec + u.ru_stime.tv_sec + (u.ru_utime.tv_usec + u.ru_stime.tv_usec) * 1e-6;
}
static void cpu_meter(double now) {
	static double t0, c0, s0;
	static int said;
	double c = ru_secs(), sw = th_secs(sw_port);
	if (c < 0) return;
	if (!t0) {
		t0 = now, c0 = c, s0 = sw;
		return;
	}
	if (now - t0 < (said < 4 ? 30.0 : 300.0)) return;
	said++;
	note(2, "screen: the main chip: SpringBoard used %d%% of it in the last %d s, the swap thread %d%% (%u pictures, %u the same as before) (0.1.75)",
	     (int)(100.0 * (c - c0) / (now - t0)), (int)(now - t0), sw >= 0 && s0 >= 0 ? (int)(100.0 * (sw - s0) / (now - t0)) : -1,
	     (unsigned)scr.frames, scr_sames);
	note(2, "screen: swaps so far: %u, late (over 34 ms): %u, the longest wait %d ms, none left: %u, on time: %s (0.1.134)", sw_n, sw_late,
	     (int)(sw_worst * 1000), sw_none, swc.rt ? "yes" : "no");
	sw_worst = 0;
	if (said == 1 || said == 4) { /* which changes keep it drawing (the 4 most) */
		char l[300];
		int k, i, n = 0;
		unsigned taken[N_HOOKS];
		memset(taken, 0, sizeof taken);
		l[0] = 0;
		for (k = 0; k < 4; k++) {
			int b = -1;
			for (i = H_DIRTY0; i <= H_DIRTY_LAST; i++)
				if (!taken[i] && dirty_by[i] && (b < 0 || dirty_by[i] > dirty_by[b])) b = i;
			if (b < 0) break;
			taken[b] = 1;
			n += snprintf(l + n, sizeof l - (size_t)n, "%s%s %u", n ? ", " : "", hk[b].sel, dirty_by[b]);
			if (n >= (int)sizeof l) break;
		}
		note(2, "screen: what changed most: %s (of %u changes) (0.1.75)", l[0] ? l : "nothing", dirty_n);
#if IOS2
		note(2, "task ports for other programs: %d calls, %d given the real task port (0.1.121)", tp_calls, tp_fixed);
		note(2, "screen: VSync on/off calls so far: %u (0.1.122)", vs_calls);
#endif
	}
	t0 = now, c0 = c, s0 = sw;
}

/* --- nosleep thread start --- */
/* (0.1.129) the kernel asks every program that wants to know before it sleeps when idle: this one always says no. Its own
 * thread: the kernel takes no answer in 30 s as a yes, and SpringBoard's main thread can be busy */
static struct {
	unsigned (*reg)(void *, void **, void (*)(void *, unsigned, uint32_t, void *), unsigned *);
	int (*yes)(unsigned, long), (*no)(unsigned, long);
	void *(*src)(void *), *(*loop)(void);
	void (*add)(void *, void *, const void *), (*run)(void);
	const void *const *common;
	unsigned root;
} ns;
static void nosleep_cb(void *x, unsigned sv, uint32_t type, void *arg) {
	static int said;
	int r = 0;
	const char *w = "";
	(void)x, (void)sv;
	if (type == 0xe0000270u) r = ns.no(ns.root, (long)arg), w = "the kernel asks if the phone may sleep: no";
	else if (type == 0xe0000280u) r = ns.yes(ns.root, (long)arg), w = "the phone GOES TO SLEEP (nobody could say no)"; /* (no answer: 30 s of waiting) */
	else if (type == 0xe0000290u) w = "the phone stays awake";
	else if (type == 0xe0000300u) w = "the phone woke up";
	else return;
	if (said < 30) note(2, "screen: sleep: %s (%d, %x) (0.1.129)", w, ++said, (unsigned)r), save_log();
}
static void *nosleep_th(void *x) {
	void *port = NULL;
	unsigned it = 0;
	(void)x;
	ns.root = ns.reg(NULL, &port, nosleep_cb, &it);
	note(2, "screen: sleep: the helper %s (0.1.129)", ns.root && port ? "says no when the kernel asks" : "can't listen for the kernel's question");
	if (!ns.root || !port) return NULL;
	ns.add(ns.loop(), ns.src(port), *ns.common);
	ns.run();
	note(2, "screen: sleep: the helper stopped listening (0.1.129)");
	return NULL;
}
static void nosleep_start(void) {
	int (*mk)(pthread_t *, const pthread_attr_t *, void *(*)(void *), void *) =
	    (int (*)(pthread_t *, const pthread_attr_t *, void *(*)(void *), void *))dlsym(RTLD_DEFAULT, "pthread_create");
	pthread_t t;
	ns.reg = (unsigned (*)(void *, void **, void (*)(void *, unsigned, uint32_t, void *), unsigned *))dlsym(RTLD_DEFAULT, "IORegisterForSystemPower");
	ns.yes = (int (*)(unsigned, long))dlsym(RTLD_DEFAULT, "IOAllowPowerChange");
	ns.no = (int (*)(unsigned, long))dlsym(RTLD_DEFAULT, "IOCancelPowerChange");
	ns.src = (void *(*)(void *))dlsym(RTLD_DEFAULT, "IONotificationPortGetRunLoopSource");
	ns.loop = (void *(*)(void))dlsym(RTLD_DEFAULT, "CFRunLoopGetCurrent");
	ns.add = (void (*)(void *, void *, const void *))dlsym(RTLD_DEFAULT, "CFRunLoopAddSource");
	ns.run = (void (*)(void))dlsym(RTLD_DEFAULT, "CFRunLoopRun");
	ns.common = (const void *const *)dlsym(RTLD_DEFAULT, "kCFRunLoopCommonModes");
	if (!mk || !ns.reg || !ns.yes || !ns.no || !ns.src || !ns.loop || !ns.add || !ns.run || !ns.common || mk(&t, NULL, nosleep_th, NULL))
		note(2, "screen: sleep: the helper can't say no to the kernel (not all of it is there) (0.1.129)");
}
/* --- nosleep thread end --- */

/* the run loop's timer (SpringBoard's main thread): the first time the start, then a picture when it's time */
static void scr_tick(void *timer, void *info) {
	double a, d;
	int k, marked, ok;
	(void)timer, (void)info;
	tick_n++;
	if (!scr_is_app) { /* (0.1.129) */
		static int once;
		if (!once++) nosleep_start();
	}
	if (scr.state < 0) return;
	if (!scr_is_app && dark_ask) dark_asked(); /* (0.1.129) */
	if (apps_on) { /* (0.1.60) whoever's in front draws; the rest stay idle (an app doesn't even open the screen until it's named) */
		int was = scr_front_ok;
		scr_front_ok = scr_should_draw();
		if (!scr_front_ok) return;
		if (!was) { /* (0.1.61) back in front: draw again at once (an app's picture is there) */
			scr_dirty = 1, sw_pre = 0;
			if (hf.prev) memset(hf.prev, 0x5a, (size_t)hf.bpr * hf.h); /* (0.1.63: and not "the same as before") */
		}
	}
	if (!scr.state) { /* 0.1.33: the mark first; then "drawing" while it starts too (if SpringBoard stops in iOS 3's
	                   * functions or the iOS 4 way, its next start doesn't draw) */
		if (scr_before()) {
			scr.state = -1;
			save_log();
			return;
		}
		if (!scr_is_app) gpu_ask3(), save_log(); /* (0.1.66) */
		scr_mark_set("drawing");
		scr_sig_on();
		scr_in = 1;
		ok = scr_start();
		scr_in = 0;
		if (!ok) {
			scr.state = -1;
			scr_mark_set("ok");
			note(2, "screen: the helper doesn't draw it");
			save_log();
			return;
		}
		scr.state = 1;
	}
	if (fb_open) {
		scr.state = -1;
		note(2, "screen: iOS 3's own way opened it: the helper stops drawing (after %d pictures)", scr.frames);
		save_log();
		return;
	}
	a = scr.now();
	if (!scr_is_app && dark_tick(a)) return; /* (0.1.128) */
	if (!scr_is_app) cpu_meter(a);
	if (a < scr.next) {
		/* (0.1.50) each swap showed the picture for a quarter of a second only, then black: between pictures, the
		 * same one swapped again, every tenth of a second */
		if (scr.way4 && scr.shown && !sw_th_on && !front_sw && !scr.noswap && sw_first_ok && sw_fails < 3) {
			int ok;
			sw_quiet = 1, scr_stage = "swap", scr_in = 1;
			ok = scr_swap4();
			scr_in = 0, scr_stage = "drawing";
			if (!ok) sw_fails++, note(2, "screen: a swap again didn't go (%d) (0.1.50)", sw_fails);
			else if (++sw_again == 10 || sw_again == 100 || sw_again == 1000) note(2, "screen: swapped again between pictures: %d times (0.1.50)", sw_again);
		}
		return;
	}
	{ /* (0.1.56) nothing changed since the last picture (and it's under a second old): none drawn */
		static double last;
		static unsigned skips, draws;
		if (scr.frames >= 3 && !scr_dirty && a - last < 1.0 && hk[H_DIRTY0].st == 1 && !(anim_until > a)) {
			if (++skips == 50 || skips == 500 || skips == 5000)
				note(2, "screen: nothing changed: %u times no new picture, %u drawn, %u changes (0.1.56)", skips, draws, dirty_n);
			if (scr.way4 && !scr_is_app) sp_idle(a); /* (0.1.83) */
			return;
		}
		scr_dirty = 0, last = a, draws++;
	}
	if ((marked = scr.frames < 3)) scr_mark_set("drawing"); /* (the first 3 pictures: if SpringBoard stops in one) */
	k = scr_frame();
	d = scr.now() - a;
	if (k >= 0) {
		scr.frames++, scr.total += d;
		scr.next = a + 1.2 * d; /* (0.1.53: twice the time it took, was 3x; 0.1.56: 1.5x, as it's only when something changed;
		                         * 0.1.123 in iOS 2, 0.1.125 in iOS 3: 1.2x) */
		if (sp.was) { /* (0.1.83) a picture from the saved ones: quick, and SpringBoard has little to do while the pages slide */
			scr.next = a + 1.15 * d;
			sp.pics++, sp.ptime += d;
			if (sp.pics == 30 || sp.pics == 300 || sp.pics == 3000) {
				unsigned on = (unsigned)scr.frames - sp.pics; /* (scr.frames and scr.total have this one already) */
				note(2, "screen: swipe: %u pictures made from the saved ones, %d ms each on average; the usual way: %d ms each (0.1.83)", sp.pics,
				     (int)(sp.ptime * 1000 / sp.pics), on ? (int)((scr.total - sp.ptime) * 1000 / on) : -1);
			}
		}
		{ /* (0.1.75) the same picture again and again (nothing moved, though iOS 3 said something changed): wait longer
		   * each time, up to a quarter of a second, to save the battery; anything new: back to the quickest at once */
			static int run;
			static const double waits[4] = {0.0, 0.06, 0.12, 0.25};
			if (scr_same && !(anim_until > a)) {
				scr_sames++;
				if (run < 3) run++;
				if (a + waits[run] > scr.next) scr.next = a + waits[run];
			} else
				run = 0;
		}
		if (scr_same && scr.way4 && !scr_is_app) sp_idle(scr.now()); /* (0.1.83) */
		{ /* (0.1.79) the timer looked every 0.1 s only: 10 pictures a second at most, however quick they were. Now the
		   * next look is when the next picture may be drawn (still half the time it took after it, for SpringBoard) */
			static void (*next_at)(void *, double);
			static int looked;
			if (!looked++) next_at = (void (*)(void *, double))dlsym(RTLD_DEFAULT, "CFRunLoopTimerSetNextFireDate");
			if (timer && next_at && scr.next < scr.now() + SCR_TICK) next_at(timer, scr.next > scr.now() + 0.008 ? scr.next : scr.now() + 0.008);
		}
		if (scr.frames <= 3 || scr.frames == 20 || scr.frames == 100 || scr.frames == 1000)
			note(2, "screen: picture %d: %d windows, %d ms (%d ms each on average)", scr.frames, k, (int)(d * 1000),
			     (int)(scr.total * 1000 / scr.frames));
		if (!scr.shown++) {
			scr_show();
			scr_light(0); /* (0.1.34) */
		} else {
			if (scr.frames == 5 || scr.frames == 10 || scr.frames == 20 || scr.frames == 40) scr_light(scr.frames);
			/* (0.1.49) the screen showed the first picture for about 2 s only, then black (with its light on), while
			 * the helper's later pictures were in its memory: each picture swapped too, as iOS 4 does */
			if (scr.way4 && !sw_th_on && !front_sw && !scr.noswap && sw_first_ok && sw_fails < 3) {
				int ok;
				sw_quiet = 1;
				scr_mark_set("swap"), scr_stage = "swap", scr_in = 1;
				ok = scr_swap4();
				scr_in = 0, scr_stage = "drawing";
				scr_mark_set("ok");
				if (!ok) sw_fails++, note(2, "screen: picture %d's swap didn't go (%d) (0.1.49)", scr.frames, sw_fails);
				else if (scr.frames == 2 || scr.frames == 20) note(2, "screen: picture %d swapped too (0.1.49)", scr.frames);
			}
		}
	}
	if (marked) {
		scr_mark_set("ok");
		save_log();
	}
}

/* in SpringBoard, at the start: the timer, on the main thread's run loop (it runs once UIKit starts) */
static void scr_arm(void) {
	void *(*mk)(void *, double, double, unsigned long, long, void (*)(void *, void *), void *) =
	    (void *(*)(void *, double, double, unsigned long, long, void (*)(void *, void *), void *))dlsym(RTLD_DEFAULT, "CFRunLoopTimerCreate");
	void *(*main_loop)(void) = (void *(*)(void))dlsym(RTLD_DEFAULT, "CFRunLoopGetMain");
	void (*add)(void *, void *, const void *) = (void (*)(void *, void *, const void *))dlsym(RTLD_DEFAULT, "CFRunLoopAddTimer");
	const void *const *common = (const void *const *)dlsym(RTLD_DEFAULT, "kCFRunLoopCommonModes");
	void *t;
	scr.now = (double (*)(void))dlsym(RTLD_DEFAULT, "CFAbsoluteTimeGetCurrent");
	scr.sync = (int (*)(int))dlsym(RTLD_DEFAULT, "fsync");
	if (!mk || !main_loop || !add || !common || !scr.now) {
		note(2, "screen: the helper can't wait to draw it (no run loop timer)");
		return;
	}
	if ((t = mk(NULL, scr.now() + SCR_WAIT, SCR_TICK, 0, 0, scr_tick, NULL))) add(main_loop(), t, *common);
	else note(2, "screen: the helper can't wait to draw it (no timer)");
}

static void t_objc_exception_throw(void *x) {
	if (tracing()) { /* (the trace's end: the exception goes past it) */
		tr_ev("exception");
		tr_end();
	}
	if (ready && x && !busy()) {
		int b = enter();
		exc_note(x);
		leave(b);
	}
	objc_exception_throw(x);
}

static int t_sysctlbyname(const char *name, void *old, size_t *oldlen, void *nw, size_t newlen) {
	const char *v;
	if (!ready) return sysctlbyname(name, old, oldlen, nw, newlen);
	tr_ev("sysctl %s", name ? name : "?");
	if (!nw && oldlen && (v = fake_of(name))) return give(name, v, old, oldlen);
	int r = sysctlbyname(name, old, oldlen, nw, newlen), e = errno;
	if (name && !strncmp(name, "hw.", 3)) {
		if (!r && old && oldlen && printable(old, *oldlen)) note(0, "sysctl %s: %s", name, (const char *)old);
		else note(0, "sysctl %s", name);
	}
	errno = e;
	return r;
}

static int t_sysctl(int *mib, u_int n, void *old, size_t *oldlen, void *nw, size_t newlen) {
	const char *v;
	if (!ready) return sysctl(mib, n, old, oldlen, nw, newlen);
	if (mib && n >= 2) tr_ev("sysctl %d.%d", mib[0], mib[1]);
	if (mib && n == 2 && mib[0] == CTL_HW && !nw && oldlen &&
	    (v = fake_of(mib[1] == HW_MODEL ? "hw.model" : mib[1] == HW_MACHINE ? "hw.machine" : NULL)))
		return give(mib[1] == HW_MODEL ? "hw.model" : "hw.machine", v, old, oldlen);
	int r = sysctl(mib, n, old, oldlen, nw, newlen), e = errno;
	if (mib && n >= 2 && mib[0] == CTL_HW) {
		if (!r && old && oldlen && printable(old, *oldlen)) note(0, "sysctl hw %d: %s", mib[1], (const char *)old);
		else note(0, "sysctl hw %d", mib[1]);
	}
	errno = e;
	return r;
}

static void file_note(const char *what, const char *path, int e) {
	if (path) note(1, "%s %s: %s", what, path, strerror(e));
}

/* the end of a path, for a trace: its last 32 letters */
static const char *tail(const char *p) {
	size_t n = p ? strlen(p) : 0;
	return !p ? "?" : n > 32 ? p + n - 32 : p;
}

static int t_open(const char *path, int flags, ...) {
	int mode = 0, r, e;
	if (flags & O_CREAT) {
		va_list ap;
		va_start(ap, flags);
		mode = va_arg(ap, int);
		va_end(ap);
	}
	if (!ready) return open(path, flags, mode);
	r = open(path, flags, mode);
	e = errno;
	tr_ev("open %s=%d", tail(path), r < 0 ? e : 0);
	if (r < 0) file_note("open", path, e);
	errno = e;
	return r;
}

static int t_stat(const char *path, struct stat *st) {
	if (!ready) return stat(path, st);
	int r = stat(path, st), e = errno;
	tr_ev("stat %s=%d", tail(path), r ? e : 0);
	if (r) file_note("stat", path, e);
	errno = e;
	return r;
}

static int t_lstat(const char *path, struct stat *st) {
	if (!ready) return lstat(path, st);
	int r = lstat(path, st), e = errno;
	tr_ev("lstat %s=%d", tail(path), r ? e : 0);
	if (r) file_note("lstat", path, e);
	errno = e;
	return r;
}

static int t_access(const char *path, int m) {
	if (!ready) return access(path, m);
	int r = access(path, m), e = errno;
	tr_ev("access %s=%d", tail(path), r ? e : 0);
	if (r) file_note("access", path, e);
	errno = e;
	return r;
}

/* ---------- if SpringBoard gets stuck (0.1.27) ---------- */

/* where SpringBoard's main thread is, a few times after it starts: if it gets stuck instead of crashing, the
 * report shows where. The helper's own thread sleeps, reads the main thread's registers (thread_get_state) and its
 * callers up its stack (from its frame pointer, r7; only between where its stack is used now, sp, and its top),
 * notes them, then saves the file to the disk (fsync): if the phone is restarted by force, they're there. All it
 * uses is looked up by name when SpringBoard starts: if something isn't there, there's no watch */
typedef kern_return_t (*stw_state_f)(mach_port_t, int, natural_t *, mach_msg_type_number_t *);
static struct {
	mach_port_t th; /* the main thread */
	pthread_t pt;
	stw_state_f state;
	unsigned (*nap)(unsigned);
	int (*sync)(int);
	mach_port_t me;                                                     /* (0.1.112) the watcher's own thread */
	kern_return_t (*threads)(mach_port_t, mach_port_t **, mach_msg_type_number_t *); /* (0.1.112) task_threads */
	mach_port_t *task;                                                  /* (0.1.112) mach_task_self_ */
} stw;

/* the notes saved to the disk now (0.1.28: before the 3GS's screen way is tried, and when a screen is made) */
static void save_log(void) {
	static int (*sync_f)(int);
	if (!sync_f) sync_f = stw.sync ? stw.sync : (int (*)(int))dlsym(RTLD_DEFAULT, "fsync");
	if (sync_f) (void)sync_f(2);
}

#define STW_ARM_STATE 1 /* ARM_THREAD_STATE: r0-r12, sp, lr, pc, cpsr */
#define STW_ARM_COUNT 17

/* the main thread's pc and lr, then the return addresses up its stack: the first max not in the helper, how many
 * (-1: its state can't be read); *mine: how many were in the helper */
static int stw_frames_of(mach_port_t th, uintptr_t top0, uint32_t *out, int max, int *mine) {
	natural_t st[STW_ARM_COUNT];
	mach_msg_type_number_t cnt = STW_ARM_COUNT;
	uintptr_t top, sp, f, up = 0, a;
	int n = 0, i, walk;
	*mine = 0;
	if (stw.state(th, STW_ARM_STATE, st, &cnt) != KERN_SUCCESS || cnt < STW_ARM_COUNT) return -1;
	sp = st[13], f = st[7];
	top = top0 ? top0 : sp + 65536; /* (0.1.112) another thread: no more than 64 KB up its stack */
	walk = top > 4096 && sp < top;
	for (i = -2; i < 32 && n < max; i++) {
		if (i == -2) a = st[15] | (st[16] & 0x20 ? 1 : 0); /* pc (in Thumb code with the low bit, as the others) */
		else if (i == -1) a = st[14];                      /* lr */
		else {
			if (!walk || f < sp || f > top - 2 * sizeof(uintptr_t) || (f & 3)) break;
			up = ((const volatile uintptr_t *)f)[0], a = ((const volatile uintptr_t *)f)[1];
		}
		if (a >= self_lo && a < self_hi) (*mine)++;
		else if (a > 4096 && (!n || out[n - 1] != (uint32_t)a)) out[n++] = (uint32_t)a;
		if (i >= 0) {
			if (up <= f) break; /* the frames go up the stack */
			f = up;
		}
	}
	return n;
}

static int stw_frames(uint32_t *out, int max, int *mine) {
	return stw_frames_of(stw.th, (uintptr_t)pthread_get_stackaddr_np(stw.pt), out, max, mine);
}

#if IOS2
/* (0.1.112) iOS 2's SpringBoard waits in IOHIDEventSystemOpen for a thread of its own: where all its other threads are */
static void stw_others(unsigned at) {
	mach_port_t *ths = NULL;
	mach_msg_type_number_t nt = 0, i;
	uint32_t f[8];
	char t[400];
	size_t l;
	int n, mine, j;
	if (!stw.threads || !stw.task || stw.threads(*stw.task, &ths, &nt) != KERN_SUCCESS || !ths) {
		note(2, "where SpringBoard's other threads are: they can't be listed");
		return;
	}
	note(2, "SpringBoard's threads, %u s after it started: %u", at, (unsigned)nt);
	for (i = 0; i < nt && i < 16; i++) {
		if (ths[i] == stw.th || ths[i] == stw.me) continue;
		if ((n = stw_frames_of(ths[i], 0, f, 8, &mine)) < 0) {
			note(2, "where SpringBoard's thread %u is: it can't be read", (unsigned)i);
			continue;
		}
		l = fmt_(t, sizeof t, "where SpringBoard's thread %u is, %u s after it started%s", (unsigned)i, at, mine ? " (the helper is in it too)" : "");
		for (j = 0; j < n && l + 12 < sizeof t; j++) l += fmt_(t + l, sizeof t - l, j ? " 0x%x" : " from 0x%x", f[j]);
		note(2, "%s", t);
	}
}
#endif

/* --- stuck start --- */
/* (0.1.130) each second: 1 when SpringBoard's main thread did nothing for 4 s after a button (once each time, 5 at most) */
static int stw_stuck(void) {
	static unsigned was;
	static int still, said;
	if (!btn_n || scr.state != 1 || tick_n != was) {
		was = tick_n, still = 0;
		return 0;
	}
	return ++still == 4 && said++ < 5;
}
/* --- stuck end --- */

static void *stw_run(void *arg) {
	static const unsigned at[3] = {20, 60, 150};
	uint32_t f[12], was[12];
	char t[400];
	size_t l;
	unsigned sec = 0;
	int k, n, nw = -1, mine, j, stuck;
	(void)arg;
	{
		mach_port_t (*me)(void) = (mach_port_t(*)(void))dlsym(RTLD_DEFAULT, "mach_thread_self");
		if (me) stw.me = me();
	}
	for (k = 0;;) { /* (0.1.130: every second, to the end: if it gets stuck after a button too) */
		(void)stw.nap(1);
		sec++;
		stuck = stw_stuck();
		if (!stuck && (k >= 3 || sec < at[k])) continue;
		if ((n = stw_frames(f, 12, &mine)) < 0) {
			note(2, "where SpringBoard's main thread is: it can't be read");
			break;
		}
		l = fmt_(t, sizeof t, "where SpringBoard's main thread is, %u s after it started%s%s%s", sec, stuck ? ", stuck after a button (0.1.130)" : "",
		         n == nw && !memcmp(f, was, (size_t)n * sizeof *f) ? " (the same place)" : "", mine ? " (the helper is in it too)" : "");
		for (j = 0; j < n && l + 12 < sizeof t; j++) l += fmt_(t + l, sizeof t - l, j ? " 0x%x" : " from 0x%x", f[j]);
		note(2, "%s", t);
		memcpy(was, f, (size_t)n * sizeof *f), nw = n;
#if IOS2
		stw_others(sec); /* (0.1.113: every time, so the HID thread shows at 60 s and 150 s too) */
#endif
		if (stw.sync) (void)stw.sync(2);
		if (k < 3 && sec >= at[k]) k++;
	}
	return NULL;
}

/* (0.1.37) the light, watched: 0.1.36 kept it at 154, and still its power state was 0 after the first swap (35 s).
 * Every 2 s for the first 60 s of SpringBoard: its level and its power state, noted when they change; its whole
 * IOPowerManagement the first time and when its power state first reads 0 (read only) */
static void *lit_watch(void *a) {
	long v = -1, cur = -1, was_v = -2, was_cur = -2, mn, mx;
	char why[240], pm[600];
	int i, b, dumped0 = 0, dumped = 0;
	(void)a;
	for (i = 0; i < 30; i++) {
		io_service_t e;
		const void *p = NULL;
		b = enter();
		e = IOServiceGetMatchingService(MACH_PORT_NULL, IOServiceMatching("AppleARMBacklight"));
		v = cur = -1, pm[0] = 0;
		if (e) {
			if (!lit_read(e, &mn, &mx, &v, why, sizeof why)) v = -1;
			if ((p = lit_dict(e, "IOPowerManagement")) && !lit_num(p, "CurrentPowerState", &cur)) cur = -1;
			if (p && (!dumped || (cur == 0 && !dumped0))) lit_desc(p, pm, sizeof pm);
			if (p) CFRelease(p);
			IOObjectRelease(e);
		}
		leave(b);
		if (!e) {
			note(2, "screen: light watch: no AppleARMBacklight");
			return NULL;
		}
		if (v != was_v || cur != was_cur) note(2, "screen: light watch: its level %ld, its power state %ld", v, cur);
		if (cur == 0 && was_cur > 0) { /* (0.1.38) its power just went off: this program's IOKit messages before it */
			note(2, "screen: light watch: its power went off; SpringBoard's IOKit messages of the 8 s before:");
			kring_dump((long)(time(NULL) - t0) - 8);
		}
		if (pm[0]) {
			note(2, "screen: light watch: its power management: %s", pm);
			dumped = 1;
			if (cur == 0) dumped0 = 1;
		}
		was_v = v, was_cur = cur;
		stw.nap(2);
	}
	return NULL;
}

static void stw_on(void) {
	int (*mk)(pthread_t *, const pthread_attr_t *, void *(*)(void *), void *) =
	    (int (*)(pthread_t *, const pthread_attr_t *, void *(*)(void *), void *))dlsym(RTLD_DEFAULT, "pthread_create");
	mach_port_t (*me)(void) = (mach_port_t(*)(void))dlsym(RTLD_DEFAULT, "mach_thread_self");
	pthread_t t;
	stw.state = (stw_state_f)dlsym(RTLD_DEFAULT, "thread_get_state");
	stw.nap = (unsigned (*)(unsigned))dlsym(RTLD_DEFAULT, "sleep");
	stw.sync = (int (*)(int))dlsym(RTLD_DEFAULT, "fsync");
	stw.threads = (kern_return_t (*)(mach_port_t, mach_port_t **, mach_msg_type_number_t *))dlsym(RTLD_DEFAULT, "task_threads");
	stw.task = (mach_port_t *)dlsym(RTLD_DEFAULT, "mach_task_self_");
#ifdef __APPLE__
	if (!pthread_get_stackaddr_np) return;
#endif
	if (!mk || !me || !stw.state || !stw.nap) return;
	stw.pt = pthread_self(), stw.th = me();
	if (mk(&t, NULL, stw_run, NULL)) note(0, "where SpringBoard's main thread is: can't watch it (no thread)");
	if (lit_load() && mk(&t, NULL, lit_watch, NULL)) note(0, "screen: light watch: no thread"); /* (0.1.37) */
}

/* SpringBoard (0.1.28): the pointers to mach_msg and to IOKit's matching functions set by hand in every library, so
 * that iOS 3's own libraries' IOKit calls come here too, and the IOKit functions swap. How many weren't this
 * library's yet, in two notes */
#if !IOS2
/* (0.1.133) in an app: Safari, Settings and Clock got stuck in GSHeartbeatCreate (GraphicsServices), the clock behind
 * UIKit's own animations. It looks for the screen (AppleH1TVOut, AppleM2TVOut, AppleH1CLCD, AppleM2CLCD); this phone's
 * is AppleCLCD, so it waited for one to come until SpringBoard ended the app. dyld doesn't send the calls of the
 * libraries in the shared cache here (0.1.28), and only SpringBoard's pointers were set by hand. So here too, but
 * GraphicsServices' own only: its look for the screen, nothing else in the app */
static void hb_rebind(void) {
	Dl_info di;
	void *f = dlsym(RTLD_DEFAULT, "GSHeartbeatCreate");
	uint32_t i, n;
	if (!f) f = dlsym(RTLD_DEFAULT, "GSEventRunModal");
	if (!f || !dladdr(f, &di) || !di.dli_fbase) {
		note(2, "heartbeat: no GraphicsServices in this program (0.1.133)");
		return;
	}
	rb[RB_IOKIT].on = rb[RB_IOKIT + 2].on = rb[RB_IOKIT + 4].on = 1; /* IOServiceMatching, ...GetMatchingService, ...AddMatchingNotification */
	for (i = 0, n = _dyld_image_count(); i < n; i++)
		if ((const void *)_dyld_get_image_header(i) == di.dli_fbase) {
			rebind_image(_dyld_get_image_header(i), _dyld_get_image_vmaddr_slide(i));
			break;
		}
	rb[RB_IOKIT].on = rb[RB_IOKIT + 2].on = rb[RB_IOKIT + 4].on = 0;
	note(2, "heartbeat: GraphicsServices' look for the screen comes here now: %d, %d, %d (0.1.133)", rb[RB_IOKIT].found, rb[RB_IOKIT + 2].found, rb[RB_IOKIT + 4].found);
}
#endif

static void sb_rebind(void) {
	char t[400];
	size_t l = 0;
	int i, k;
	fn_swap = 1;
	rb[0].on = rb[1].on = 1;
	for (i = RB_IOKIT; i < NRB; i++) rb[i].on = 1;
#if IOS2
	mbx_on = 1; /* (0.1.116) */
	tp_on = 1;  /* (0.1.121) */
#endif
	rebind_on();
#if IOS2
	note(0, "MBX2D (the 3G's graphics chip, not on this phone): its calls made to do nothing: %d pointers:%s (0.1.116)", mbx_n, mbx_names);
	/* (0.1.117) QuartzCore's own MBX drawing crashed on the empty surfaces: tell it not to use MBX2D */
	setenv("CA_ENABLE_MBX2D", "0", 1);
	note(0, "MBX2D: QuartzCore told not to use it (CA_ENABLE_MBX2D=0) (0.1.117)");
	/* (0.1.122) its window server has nothing to draw with, but tried on every screen refresh: SpringBoard at 70%
	 * of the main chip. The helper draws the windows itself, so QuartzCore is told not to */
	setenv("CA_DISABLE_RENDER", "1", 1);
	note(0, "screen: QuartzCore told not to draw (CA_DISABLE_RENDER=1): the helper does (0.1.122)");
	note(0, "screen: iOS 2 can't draw it: the helper draws SpringBoard's windows itself, even with QuartzCore's screen open (0.1.118)");
	note(0, "screen: iOS 2: the swap thread really sleeps now, 1.2x between pictures, the swipe trick for iOS 2's pages (0.1.123); under 60 swaps a second, 2 calls each, not 5 (0.1.124)");
	note(0, "task ports for other programs (task_name_for_pid, task_for_pid, pid_for_task): given the real one: %d pointers (0.1.121)", tp_n);
#endif
	for (k = 0; k < 2; k++, l = 0) {
		for (i = k ? RB_IOKIT : 0; i < (k ? NRB : 2); i++) {
			l += fmt_(t + l, sizeof t - l, "%s%s %d/%d", l ? ", " : "", rb[i].name + 1, rb[i].found - rb[i].had, rb[i].found);
			if (rb[i].qc_found || rb[i].io_found)
				l += fmt_(t + l, sizeof t - l, " (QuartzCore %d/%d, IOKit %d/%d)", rb[i].qc_found - rb[i].qc_had, rb[i].qc_found,
				          rb[i].io_found - rb[i].io_had, rb[i].io_found);
		}
		note(0, "pointers set by hand / found in the other libraries (the rest were dyld's already): %s", t);
	}
}

#if IOS2
/* (0.1.115) iOS 2's SpringBoard ends with a bus error a second after it starts, and iOS 2 keeps no crash logs: where
 * it was (pc, lr, the frames up its stack, the address it touched), straight to the log, then the signal goes on
 * (the fault comes again, and the program ends as before) */
static const int cr_sigs[5] = {SIGSEGV, SIGBUS, SIGILL, SIGFPE, SIGABRT};
static void cr_sig(int s, siginfo_t *si, void *ucv) {
	ucontext_t *uc = (ucontext_t *)ucv;
	char b[400];
	size_t l;
	uintptr_t pc = 0, lr = 0, sp = 0, f = 0, up, a;
	int i;
	for (i = 0; i < 5; i++) (void)signal(cr_sigs[i], SIG_DFL);
	if (uc && uc->uc_mcontext) {
		pc = uc->uc_mcontext->__ss.__pc | (uc->uc_mcontext->__ss.__cpsr & 0x20 ? 1 : 0);
		lr = uc->uc_mcontext->__ss.__lr, sp = uc->uc_mcontext->__ss.__sp, f = uc->uc_mcontext->__ss.__r[7];
	}
	l = fmt_(b, sizeof b, "%s %ld: CRASH: signal %d (code %d, address 0x%x) (0.1.115) from 0x%x 0x%x", tag, t0 ? (long)(time(NULL) - t0) : 0L, s,
	         si ? si->si_code : 0, si ? (unsigned)(uintptr_t)si->si_addr : 0u, (unsigned)pc, (unsigned)lr);
	for (i = 0; i < 12 && sp > 4096 && f >= sp && f < sp + 262144 && !(f & 3) && l + 12 < sizeof b; i++) {
		up = ((const volatile uintptr_t *)f)[0], a = ((const volatile uintptr_t *)f)[1];
		if (a > 4096) l += fmt_(b + l, sizeof b - l, " 0x%x", (unsigned)a);
		if (up <= f) break;
		f = up;
	}
	if (l < sizeof b) b[l++] = '\n';
	(void)write(2, b, l);
	save_log();
}
static void cr_on(void) {
	struct sigaction a;
	int i;
	memset(&a, 0, sizeof a);
	a.sa_sigaction = cr_sig;
	a.sa_flags = SA_SIGINFO;
	sigemptyset(&a.sa_mask);
	for (i = 0; i < 5; i++) (void)sigaction(cr_sigs[i], &a, NULL);
}
#endif


#if !IOS2
/* ---------- iOS 3's configd: Wi-Fi and the internet (0.1.131) ---------- */

/* iOS 4 joined the network, and its kernel keeps the link up: in iOS 3 en0 has its address and router (2.55's
 * report). Two things are missing: iOS 3 doesn't find the Wi-Fi chip (no list, no bars: wlan_pick), and maybe no
 * server that turns names into numbers (DNS). This part gives it the second, only if iOS 3 has none. */
#define NET_TRY "/private/var/log/thr0wback-net.try" /* there: this is in configd, less than 40 s so far (pid1shim.c) */
#define NET_DNS "/private/var/log/thr0wback-dns.txt" /* iOS 4's servers, one a line (ios3_boot go) */

/* --- net start --- */
/* an IPv4 address in s (up to a space or the line's end), in out (16 bytes) */
static int net_ip(const char *s, char *out) {
	int k, n = 0;
	for (k = 0; k < 4; k++) {
		int v = 0, d = 0;
		while (s[n] >= '0' && s[n] <= '9' && d < 3) v = v * 10 + (s[n] - '0'), n++, d++;
		if (!d || v > 255 || (k < 3 && s[n++] != '.')) return 0;
	}
	if (s[n] && s[n] != '\n' && s[n] != '\r' && s[n] != ' ') return 0;
	memcpy(out, s, (size_t)n);
	out[n] = 0;
	return strcmp(out, "0.0.0.0") && strncmp(out, "127.", 4);
}
/* the servers to give (at most 3): iOS 4's while it's the network iOS 4 was on (first: its router), else the router */
static int net_pick(const char *file, const char *first, const char *router, char out[3][16]) {
	int n = 0;
	const char *p = strcmp(first, router) ? NULL : file;
	while (p && *p && n < 3) {
		if (net_ip(p, out[n])) n++;
		p = strchr(p, '\n');
		if (p) p++;
	}
	if (!n && net_ip(router, out[0])) n = 1;
	return n;
}
/* give them now? has: iOS 3 has some; ours: this gave them, for the router was */
static int net_need(int has, int ours, const char *was, const char *router) {
	if (!router[0]) return 0;
	return !has || (ours && strcmp(was, router));
}
/* --- net end --- */

typedef const void *(*sc_new_f)(const void *, CFStringRef, void *, void *);
typedef const void *(*sc_get_f)(const void *, CFStringRef);
typedef unsigned char (*sc_set_f)(const void *, CFStringRef, const void *);
static struct {
	unsigned (*nap)(unsigned);
	int (*del)(const char *);
	sc_new_f mk;
	sc_get_f get;
	sc_set_f set;
	const void *(*arr)(const void *, const void **, long, const void *);
	const void *(*dict)(const void *, const void **, const void **, long, const void *, const void *);
	const void *cb_arr, *cb_key, *cb_val;
	char file[256];
} net;

/* the text of k in the dictionary d; for a list, how many it has (s: its first) */
static int net_get(const void *d, const char *k, char *s, size_t cap) {
	CFStringRef key;
	const void *v;
	int n = 0;
	s[0] = 0;
	if (!d || !(key = CFStringCreateWithCString(NULL, k, UTF8))) return 0;
	if ((v = CFDictionaryGetValue((CFDictionaryRef)d, key))) {
		if (CFGetTypeID(v) == CFStringGetTypeID()) n = CFStringGetCString((CFStringRef)v, s, (long)cap, UTF8) != 0;
		else n = (int)CFArrayGetCount(v);
	}
	CFRelease(key);
	return n;
}
static const void *net_value(const void *st, const char *name) {
	CFStringRef k = CFStringCreateWithCString(NULL, name, UTF8);
	const void *v = k ? net.get(st, k) : NULL;
	if (k) CFRelease(k);
	return v;
}
static int net_give(const void *st, const char *svc, char ip[3][16], int n) {
	const void *a[3], *arr, *d = NULL;
	CFStringRef k, key;
	char name[160];
	int i, m = 0, ok = 0;
	snprintf(name, sizeof name, "State:/Network/Service/%s/DNS", svc);
	for (i = 0; i < n; i++)
		if ((a[m] = CFStringCreateWithCString(NULL, ip[i], UTF8))) m++;
	arr = m ? net.arr(NULL, a, m, net.cb_arr) : NULL;
	k = CFStringCreateWithCString(NULL, "ServerAddresses", UTF8);
	key = CFStringCreateWithCString(NULL, name, UTF8);
	if (arr && k && key) {
		const void *ks[1], *vs[1];
		ks[0] = k, vs[0] = arr;
		if ((d = net.dict(NULL, ks, vs, 1, net.cb_key, net.cb_val))) ok = net.set(st, key, d) != 0;
	}
	if (d) CFRelease(d);
	if (key) CFRelease(key);
	if (k) CFRelease(k);
	if (arr) CFRelease(arr);
	for (i = 0; i < m; i++) CFRelease(a[i]);
	return ok;
}
static void *net_run(void *arg) {
	static char first[64], was[64], ours[80];
	const void *st = NULL;
	int t = 0, gave = 0, step = 3, before = -1;
	(void)arg;
	for (;;) {
		char router[64], svc[80], x[64], ip[3][16];
		const void *g, *d;
		int has, n;
		(void)net.nap((unsigned)step);
		t += step;
		if (t >= 40 && net.del) (void)net.del(NET_TRY), net.del = NULL; /* it runs well with this in it */
		if (t > 60) step = 10;
		if (!st) {
			CFStringRef me = CFStringCreateWithCString(NULL, "thr0wback", UTF8);
			if (me) st = net.mk(NULL, me, NULL, NULL), CFRelease(me);
			if (!st) continue;
		}
		g = net_value(st, "State:/Network/Global/IPv4");
		(void)net_get(g, "Router", router, sizeof router);
		(void)net_get(g, "PrimaryService", svc, sizeof svc);
		if (g) CFRelease(g);
		if (!g || !svc[0]) {
			if (before) before = 0, note(2, "wifi: iOS 3 has no network now (0.1.131)");
			continue;
		}
		if (!first[0]) cpy(first, sizeof first, router);
		d = net_value(st, "State:/Network/Global/DNS");
		has = net_get(d, "ServerAddresses", x, sizeof x) > 0;
		if (d) CFRelease(d);
		if (before != 1 + has) {
			before = 1 + has;
			note(2, "wifi: iOS 3 has a network, %s (0.1.131)", !has ? "but no DNS server" : gave ? "and a DNS server (given)" : "and its own DNS server");
		}
		if (gave < 20 && net_need(has, !strcmp(ours, svc), was, router) && (n = net_pick(net.file, first, router, ip))) {
			int ok = net_give(st, svc, ip, n);
			gave++;
			cpy(was, sizeof was, router), cpy(ours, sizeof ours, svc);
			note(2, "wifi: gave iOS 3 %d DNS server%s (%s): %s (0.1.131)", n, n == 1 ? "" : "s", strcmp(first, router) || !net.file[0] ? "the router" : "iOS 4's", ok ? "ok" : "it said no");
		}
	}
	return NULL;
}
static void net_on(void) {
	int (*mk)(pthread_t *, const pthread_attr_t *, void *(*)(void *), void *) =
	    (int (*)(pthread_t *, const pthread_attr_t *, void *(*)(void *), void *))dlsym(RTLD_DEFAULT, "pthread_create");
	pthread_t t;
	int fd = open(NET_TRY, O_WRONLY | O_CREAT, 0644);
	ssize_t l;
	if (fd >= 0) close(fd);
	if ((fd = open(NET_DNS, O_RDONLY)) >= 0) {
		if ((l = read(fd, net.file, sizeof net.file - 1)) > 0) net.file[l] = 0;
		close(fd);
	}
	net.nap = (unsigned (*)(unsigned))dlsym(RTLD_DEFAULT, "sleep");
	net.del = (int (*)(const char *))dlsym(RTLD_DEFAULT, "unlink");
	net.mk = (sc_new_f)dlsym(RTLD_DEFAULT, "SCDynamicStoreCreate");
	net.get = (sc_get_f)dlsym(RTLD_DEFAULT, "SCDynamicStoreCopyValue");
	net.set = (sc_set_f)dlsym(RTLD_DEFAULT, "SCDynamicStoreSetValue");
	net.arr = (const void *(*)(const void *, const void **, long, const void *))dlsym(RTLD_DEFAULT, "CFArrayCreate");
	net.dict = (const void *(*)(const void *, const void **, const void **, long, const void *, const void *))dlsym(RTLD_DEFAULT, "CFDictionaryCreate");
	net.cb_arr = dlsym(RTLD_DEFAULT, "kCFTypeArrayCallBacks");
	net.cb_key = dlsym(RTLD_DEFAULT, "kCFTypeDictionaryKeyCallBacks");
	net.cb_val = dlsym(RTLD_DEFAULT, "kCFTypeDictionaryValueCallBacks");
	if (!mk || !net.nap || !net.mk || !net.get || !net.set || !net.arr || !net.dict || !net.cb_arr || !net.cb_key || !net.cb_val)
		note(2, "wifi: can't look after the DNS (a function isn't there) (0.1.131)");
	else if (mk(&t, NULL, net_run, NULL)) note(2, "wifi: can't look after the DNS (no thread) (0.1.131)");
}

/* configd's talk with the Wi-Fi driver, each kind once: the number of what it asks and the answer. Never what's
 * in it (network names, addresses, keys) */
extern int ioctl(int, unsigned long, ...);
static int t_ioctl(int fd, unsigned long req, ...) {
	va_list ap;
	void *arg;
	int r, e;
	va_start(ap, req);
	arg = va_arg(ap, void *);
	va_end(ap);
	r = ioctl(fd, req, arg);
	if (!ready || (!is_net() && !scr_is_app) || ((req & 0xffff) != 0x69c8 && (req & 0xffff) != 0x69c9) || !arg) return r;
	e = errno;
	note(0, "wifi: %s %u (%u bytes): %s", (req & 0xffff) == 0x69c8 ? "set" : "get", (unsigned)g32((char *)arg + 16),
	     (unsigned)g32((char *)arg + 24), r < 0 ? strerror(e) : "ok");
	errno = e;
	return r;
}
#endif

__attribute__((constructor)) static void start(void) {
	const char *t = getenv("THR0WBACK_T0");
	int inserted = t != NULL; /* put into SpringBoard by the pid1 helper (not just opened by a test) */
	Dl_info di;
	void *q;
	if (t) t0 = (time_t)atol(t);
	unsetenv("THR0WBACK_T0");
	unsetenv("DYLD_INSERT_LIBRARIES");
	if (pthread_key_create(&busy_key, NULL)) return; /* without it, everything passes untouched */
	if (dladdr((const void *)start, &di)) self_hdr = (const struct mach_header *)di.dli_fbase;
	text_range(self_hdr, &self_lo, &self_hi);
	if (dladdr((const void *)IOServiceOpen, &di)) {
		iokit_hdr = (const struct mach_header *)di.dli_fbase;
		text_range(iokit_hdr, &iokit_lo, &iokit_hi);
	}
	if ((q = dlsym(RTLD_DEFAULT, "CACurrentMediaTime")) && dladdr(q, &di)) qc_hdr = (const struct mach_header *)di.dli_fbase;
	if (getprogname() && !strcmp(getprogname(), "mediaserverd")) memcpy(tag, "MS", 3), fake_model = inserted;
	else if (getprogname() && !strcmp(getprogname(), "SpringBoard")) fake_model = inserted;
#if !IOS2
	else if (inserted && getprogname() && !strcmp(getprogname(), "configd")) memcpy(tag, "CD", 3); /* (0.1.131) */
#endif
	else memcpy(tag, "H?", 3), scr_is_app = inserted && apps_on; /* (0.1.57) a normal app; (0.1.60) light, and no model trick */
	sc_kill = (int (*)(int, int))dlsym(RTLD_DEFAULT, "kill");
	vm_read_f = (vm_read_ow_f)dlsym(RTLD_DEFAULT, "vm_read_overwrite");
	oc_class = (void *(*)(const char *))dlsym(RTLD_DEFAULT, "objc_getClass");
	oc_sel = (void *(*)(const char *))dlsym(RTLD_DEFAULT, "sel_registerName");
	oc_send = (void *(*)(void *, void *))dlsym(RTLD_DEFAULT, "objc_msgSend");
	oc_classof = (void *(*)(void *))dlsym(RTLD_DEFAULT, "object_getClass");
	oc_cmethod = (void *(*)(void *, void *))dlsym(RTLD_DEFAULT, "class_getClassMethod");
	oc_imethod = (void *(*)(void *, void *))dlsym(RTLD_DEFAULT, "class_getInstanceMethod");
	oc_getimp = (void *(*)(void *))dlsym(RTLD_DEFAULT, "method_getImplementation");
	oc_setimp = (void *(*)(void *, void *))dlsym(RTLD_DEFAULT, "method_setImplementation");
	oc_send_f = (float (*)(void *, void *))dlsym(RTLD_DEFAULT, "objc_msgSend");
	oc_cname = (const char *(*)(void *))dlsym(RTLD_DEFAULT, "object_getClassName");
	oc_stret = (void (*)(void *, void *, void *))dlsym(RTLD_DEFAULT, "objc_msgSend_stret");
	ready = 1;
	note(0, "the helper (0.1.84) is in %s[%d]%s", getprogname(), (int)getpid(), fake_model ? ": told it's on a 3GS" : "");
#if IOS2
	if (!strcmp(tag, "SB")) cr_on(); /* (0.1.115) */
#else
	if (!strcmp(tag, "SB")) note(0, "screen: iOS 3: about 50 swaps a second, 2 calls each, not 5; 1.2x between pictures (0.1.125)");
#endif
#if !IOS2
	if (is_net()) { /* (0.1.131) configd: no screen, no converter, no model trick */
		net_on();
		return;
	}
#endif
	if (scr_is_app) { /* (0.1.60) light app: no hooks, no converter, no model trick, no backlight, no fast swap thread — it
	                   * just draws its own screen when SpringBoard names it the front app, and sits idle the rest of the
	                   * time, so apps stay fast and don't crash (0.1.57 put the whole engine in every app: too heavy) */
		scr.nolight = 1;
		note(0, "it's light here: it draws only when it's the front app (0.1.60), whatever the date (0.1.126); SpringBoard's swap thread swaps for it (0.1.127)");
#if !IOS2
		hb_rebind(); /* (0.1.133) */
#endif
		app_listen(); scr_arm();
		return;
	}
	ws_hooks_on();
	if (fake_model) { /* sysctl's and uname's pointers too: the libraries in the cache may not come through dyld */
		rb[2].on = rb[3].on = rb[4].on = rb[5].on = 1;
		rebind_on();
	}
	if (inserted) converter_start();
	if (inserted && fake_model && !strcmp(tag, "SB")) sb_rebind();
	if (inserted && !strcmp(tag, "SB") && getprogname() && !strcmp(getprogname(), "SpringBoard")) stw_on(), scr_arm();
}

typedef struct {
	const void *replacement, *replacee;
} interpose_t;

__attribute__((used, section("__DATA,__interpose"))) static const interpose_t interposers[] = {
    {(const void *)t_mach_msg, (const void *)mach_msg},
    {(const void *)t_mach_msg_overwrite, (const void *)mach_msg_overwrite},
    {(const void *)t_IOServiceMatching, (const void *)IOServiceMatching},
    {(const void *)t_IOServiceNameMatching, (const void *)IOServiceNameMatching},
    {(const void *)t_IOServiceGetMatchingService, (const void *)IOServiceGetMatchingService},
    {(const void *)t_IOServiceGetMatchingServices, (const void *)IOServiceGetMatchingServices},
    {(const void *)t_IOServiceAddMatchingNotification, (const void *)IOServiceAddMatchingNotification},
    {(const void *)t_IOServiceOpen, (const void *)IOServiceOpen},
    {(const void *)t_IOConnectCallMethod, (const void *)IOConnectCallMethod},
    {(const void *)t_IOConnectCallScalarMethod, (const void *)IOConnectCallScalarMethod},
    {(const void *)t_IOConnectCallStructMethod, (const void *)IOConnectCallStructMethod},
    {(const void *)t_bootstrap_look_up, (const void *)bootstrap_look_up},
    {(const void *)t_sysctlbyname, (const void *)sysctlbyname},
    {(const void *)t_sysctl, (const void *)sysctl},
    {(const void *)t_uname, (const void *)uname},
    {(const void *)t_getenv, (const void *)getenv},
    {(const void *)t_objc_exception_throw, (const void *)objc_exception_throw},
    {(const void *)t_open, (const void *)open},
    {(const void *)t_stat, (const void *)stat},
    {(const void *)t_lstat, (const void *)lstat},
    {(const void *)t_access, (const void *)access},
#if !IOS2
    {(const void *)t_ioctl, (const void *)ioctl}, /* (0.1.131) */
#endif
};
#endif
