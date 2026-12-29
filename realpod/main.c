/* realpod: an iPod's own software in a folder, on iOS 4's kernel:
 *   realpod make <folder>                                 its disk, from <folder>/software.bin
 *   realpod run <folder> <picture file> <pipe> <log>      till it's stopped ("gpuprobe show" puts the picture on the screen)
 *   realpod try <folder> <seconds>                        without a screen: how fast, how far (on the real chip, then the pretend one)
 *   realpod direct                                        can its kind of code run straight on this chip? */
#include "ipod.h"
#include "disk.h"
#include "direct.h"
#include "fast.h"
#include <errno.h>
#include <fcntl.h>
#include <math.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#include "../podos/body.h"
#define REALPOD_VERSION "0.4"
#define LX (SX + (SW - 3 * POD_W) / 2) /* its dots, three times as big, in the middle of the glass */
#define LY (SY + (SH - 3 * POD_H) / 2)
static const uint32_t shades[4] = {0xff161c20, 0xff5a686a, 0xff94a4a2, 0xffc6d6d0};
static ipod_t *pod;
static volatile sig_atomic_t quit;
static void on_term(int s) { (void)s; quit = 1; }
static uint64_t real_us(void) { static struct timeval a; struct timeval n; gettimeofday(&n, NULL); if (!a.tv_sec) a = n; return (uint64_t)(n.tv_sec - a.tv_sec) * 1000000u + (uint64_t)n.tv_usec - (uint64_t)a.tv_usec; }

/* ---------- the log: what the report shows ---------- */
static const char *log_file; static char lg[24000]; static int lgn;
static void say(const char *f, ...) __attribute__((format(printf, 1, 2)));
#include <stdarg.h>
static void say(const char *f, ...) { va_list v; int n; va_start(v, f); n = vsnprintf(lg + lgn, sizeof lg - (size_t)lgn, f, v); va_end(v); if (n > 0) lgn = lgn + n < (int)sizeof lg ? lgn + n : (int)sizeof lg - 1; }
static void log_save(void) {
	int fd; if (!log_file) { fputs(lg, stdout); lgn = 0; lg[0] = 0; return; }
	if ((fd = open(log_file, O_WRONLY | O_CREAT | O_TRUNC, 0644)) >= 0) { if (write(fd, lg, (size_t)lgn) == lgn) (void)fsync(fd); close(fd); }
}
static void state(uint64_t us) {
	static uint64_t was_us, was_n; uint64_t n = pod->cpu[0].count + pod->cpu[1].count, d = us - was_us; int i, dark = 0; uint8_t px[POD_W * POD_H];
	ipod_screen(pod, px); for (i = 0; i < POD_W * POD_H; i++) dark += px[i] < 2;
	say("%u s: iPod time %u ms; %u million steps (%u.%u a second); disk %u read, %u written; screen %u words, %d dark dots; lcd r1 %x r7 %x\n", (unsigned)(us / 1000000), (unsigned)(pod->t / 1000), (unsigned)(n / 1000000),
	    (unsigned)(d ? (n - was_n) / d : 0), (unsigned)(d ? (n - was_n) * 10 / d % 10 : 0), (unsigned)pod->ide.reads, (unsigned)pod->ide.wrote, (unsigned)pod->lcd.writes, dark, pod->lcd.r[1], pod->lcd.r[7]);
	for (i = 0; i < 2; i++) say("  chip %d: at %x (from %x), status %x, asleep %x, irqs on %x %x\n", i, pod->cpu[i].r[15], pod->cpu[i].r[14], arm7_cpsr(&pod->cpu[i]), pod->ctl[i], pod->on[i][0], pod->on[i][1]);
	{ char q[300]; fast_say(q, sizeof q); say("  %s\n", q); }
	was_us = us, was_n = n;
}
static void unknown(void) {
	int i;
	for (i = 0; i < pod->notes; i++) say("  not known: %s %x (%x) from %x chip %d, %d times\n", pod->note[i].wr ? "write" : "read", pod->note[i].at, pod->note[i].v, pod->note[i].pc, pod->note[i].cpu, pod->note[i].n);
	if (pod->said) say("  it said: %.*s\n", pod->said, pod->say);
}

/* ---------- the finger: the wheel, and its five buttons ---------- */
static struct { int down, turned, key, sent; float last, all, pos; uint64_t at, up; } fg;
static void keys(int k, int touch) { fg.sent = k; ipod_keys(pod, k, touch, (int)fg.pos); }
static void finger(int kind, float x, float y, uint64_t us) {
	float dx = x * W - WX, dy = y * H - WY, r = sqrtf(dx * dx + dy * dy), a = atan2f(dx, -dy);
	if (kind == 1) {
		if (r > WR + 24) return;
		fg.down = 1, fg.turned = 0, fg.all = 0, fg.last = a, fg.at = us, fg.up = 0;
		fg.key = r < WB ? POD_ACTION : fabsf(a) < 0.6f ? POD_MENU : fabsf(a) > 2.54f ? POD_PLAY : fabsf(a - 1.571f) < 0.5f ? POD_RIGHT : fabsf(a + 1.571f) < 0.5f ? POD_LEFT : 0;
		if (fg.key == POD_ACTION) keys(POD_ACTION, 0);
		else { fg.pos = (a < 0 ? a + 6.2832f : a) * 96 / 6.2832f; if (fg.pos >= 96) fg.pos -= 96; keys(0, 1); }
	} else if (kind == 2 && fg.down && fg.key != POD_ACTION && r > WB * 0.55f) {
		float d = a - fg.last; if (d > 3.1416f) d -= 6.2832f; if (d < -3.1416f) d += 6.2832f;
		fg.all += fabsf(d); fg.last = a;
		if (!fg.turned && fg.all < 0.14f) return;
		if (!fg.turned) { fg.turned = 1; if (fg.sent) return; }
		fg.pos += d * 96 / 6.2832f; if (fg.pos >= 96) fg.pos -= 96; if (fg.pos < 0) fg.pos += 96;
		keys(0, 1);
	} else if (kind == 3 && fg.down) {
		fg.down = 0;
		if (fg.key == POD_ACTION || fg.sent) { if (us - fg.at < 60000) fg.up = us + 60000; else keys(0, 0); } /* a very short tap: long enough for it to see */
		else if (!fg.turned && fg.key) keys(fg.key, 1), fg.up = us + 90000;
		else keys(0, 0);
	}
}
static void finger_time(uint64_t us) {
	if (fg.up && us >= fg.up) fg.up = 0, keys(0, 0);
	if (fg.down && !fg.turned && fg.key && !fg.sent && us - fg.at > 450000) keys(fg.key, 1); /* held: its button is held too */
}

/* ---------- the picture ---------- */
static uint32_t hd[16] = {0x53314254u, 0, W, H, W * 4, 0x2000};
static uint8_t last_px[POD_W * POD_H]; static int have_px;
static void dots(int y0, int y1) {
	int x, y; const uint8_t *p = last_px + y0 * POD_W;
	for (y = y0; y < y1; y++) {
		uint32_t *a = fb + (LY + 3 * y) * W + LX;
		for (x = 0; x < POD_W; x++) { uint32_t c = shades[*p++]; a[3 * x] = a[3 * x + 1] = a[3 * x + 2] = c; }
		memcpy(a + W, a, 3 * POD_W * 4); memcpy(a + 2 * W, a, 3 * POD_W * 4);
	}
}
static int put(int fd, int y0, int y1) { /* rows y0 to y1: an odd number while it's written; words 8 and 9: the only rows that changed since the last number */
	size_t n = (size_t)(y1 - y0) * W * 4;
	hd[1] |= 1, hd[8] = (uint32_t)y0, hd[9] = (uint32_t)y1;
	if (pwrite(fd, hd, 64, 0) != 64 || pwrite(fd, fb + y0 * W, n, 64 + (off_t)y0 * W * 4) != (ssize_t)n) return 1;
	hd[1]++; return pwrite(fd, hd, 64, 0) != 64;
}
static int show(int fd) { /* 0: fine */
	uint8_t px[POD_W * POD_H]; int a = 0, b = POD_H;
	ipod_screen(pod, px);
	if (have_px) {
		while (a < b && !memcmp(px + a * POD_W, last_px + a * POD_W, POD_W)) a++;
		while (b > a && !memcmp(px + (b - 1) * POD_W, last_px + (b - 1) * POD_W, POD_W)) b--;
		if (a == b) return 0;
	}
	memcpy(last_px, px, sizeof px); dots(a, b);
	if (!have_px) { have_px = 1; return put(fd, 0, H); }
	return put(fd, LY + 3 * a, LY + 3 * b);
}
static void words(int fd, const char *a, const char *b) {
	rect(LX, LY, 3 * POD_W, 3 * POD_H, shades[3], shades[3]);
	text_mid(&F_menu, SX + SW / 2, LY + 130, a, shades[0], 1); text_mid(&F_small, SX + SW / 2, LY + 190, b, shades[0], 1);
	(void)put(fd, 0, H); have_px = 0;
}

static char soft[1100], dsk[1100]; static int how, way = WAY_GOON; /* fast_can's; WAY_... */
static const char *start(int *disk) { /* a whole iPod, switched on */
	struct stat st; const char *bad; int f = open(soft, O_RDONLY);
	if (f < 0) return "its software isn't in the folder";
	if (*disk < 0 && (*disk = open(dsk, O_RDWR)) < 0) { close(f); return "its disk isn't in the folder"; }
	if (fstat(*disk, &st) || !(pod = ipod_new(*disk, (uint32_t)(st.st_size / 512)))) { close(f); return "no memory for it"; }
	pod->epoch = (uint64_t)time(NULL); pod->tick = 2; /* the pretend chip: 20 steps a microsecond, the phone can't do more */
	pod->way = way; if (way & WAY_TIME) pod->slice = 200;
	if (how && fast_on(how, pod->ram, POD_ALL)) pod->slice = 80, pod->tick = 1, pod->quick = 5;
	bad = ipod_load(pod, f); close(f);
	return bad;
}
/* ---------- it stops or restarts: which way helps, and what did it do? ---------- */
static void trace_save(const char *file) {
	static char o[60000]; pod_trace_t *t = pod->trace; int n = 0, i, c, fd; uint32_t k, v;
#define P(...) do { if (n < (int)sizeof o - 400) n += snprintf(o + n, 400, __VA_ARGS__); } while (0)
	P("realpod %s, way %d; %s; iPod time %u us, restarts %d\nnote at 40017f00:", REALPOD_VERSION, pod->way, pod->stop ? pod->why : "still running", (unsigned)pod->t, pod->resets);
	for (i = 0; i < 24; i++) P(" %x", pod->iram[0x17f00 + i]);
	for (c = 0; c < 2; c++) { P("\nchip %d%s, status %x:", c, c == pod->cur ? " (asked last)" : "", (unsigned)arm7_cpsr(&pod->cpu[c])); for (i = 0; i < 16; i++) P(" %x", (unsigned)pod->cpu[c].r[i]); }
	P("\npower chip:"); for (i = 0; i < 0x3d; i++) P(" %x", pod->i2c.r[i]);
	P("\ntexts it handed around (from):\n"); for (i = 0; i < t->ss; i++) P(" %x %s\n", (unsigned)t->s[i].pc, t->s[i].s);
	P("its last jumps (chip:from>to, how often):");
	for (k = t->js > 200 ? t->js - 200 : 0, i = 0; k < t->js; k++, i++) { pod_jump_t *q = &t->j[k % POD_JUMPS]; P("%s%d:%x>%x", i % 6 ? " " : "\n", q->cpu, (unsigned)q->from, (unsigned)q->to); if (q->n > 1) P("*%u", (unsigned)q->n); }
	for (c = 0; c < 2; c++) {
		arm7_t *s = &pod->cpu[c]; uint32_t at[2]; at[0] = s->r[15], at[1] = s->r[14] & ~1u;
		P("\nchip %d's stack:", c); for (i = 0; i < 48 && ipod_peek(pod, c, s->r[13] + 4u * (uint32_t)i, &v); i++) P(" %x", (unsigned)v);
		for (i = 0; i < 2; i++) { int j; P("\n around %x:", (unsigned)at[i]); for (j = -20; j < 12; j++) if (ipod_peek(pod, c, (at[i] & ~3u) + 4u * (uint32_t)j, &v)) P(" %x", (unsigned)v); }
	}
	P("\nwhat it asked its parts (r/w chip:pc place=first..last*times @us), %d:", t->ios);
	for (i = 0; i < t->ios; i++) { pod_io_t *q = &t->io[i]; P("%s%c%d:%x %x=%x", i % 3 ? "  " : "\n", q->wr ? 'w' : 'r', q->cpu, (unsigned)q->pc, (unsigned)q->at, (unsigned)q->v); if (q->last != q->v) P("..%x", (unsigned)q->last); if (q->n > 1) P("*%u", (unsigned)q->n); P("@%u", (unsigned)q->us); }
	P("\n");
#undef P
	if ((fd = open(file, O_WRONLY | O_CREAT | O_TRUNC, 0644)) >= 0) { if (write(fd, o, (size_t)n) == n) (void)fsync(fd); close(fd); }
}
/* ---------- the wheel: does it listen? ---------- */
static const int LINES[] = {0, 36, 37, 55, 63, 2, 24, -1}; /* its own interrupt (40), others it has on, and last: its own, switched on by us */
static int wl, wl_asked, wl_ok; static uint32_t wl_told; static uint64_t wl_us; static char way_f[1100];
static void wheel_say(void) {
	uint32_t i, n = pod->wlogs;
	say("the wheel: %u changes, rang %u times, %s; line %d; irqs on %x %x; it asked it %u things (w/r chip:pc place=what*times @us):", (unsigned)pod->wheel.told, (unsigned)pod->wheel.rings, !pod->wheel.told ? "not touched" : pod->wheel.heard == pod->wheel.told ? "HEARD" : pod->wheel.heard ? "heard, not all" : "not heard", LINES[wl], (unsigned)pod->on[0][0], (unsigned)pod->on[0][1], (unsigned)n);
	for (i = 0; i < n; i++) {
		pod_wlog_t *q; if (i == 50 && n > 90) i = n - 40, say("\n  ...");
		q = &pod->wlog[i < 50 ? i : 50 + (i - 50) % 40];
		say("%s%c%d:%x %x=%x", i % 4 ? "  " : "\n  ", q->wr ? 'w' : 'r', q->cpu, (unsigned)q->pc, (unsigned)q->at, (unsigned)q->v); if (q->n > 1) say("*%u", (unsigned)q->n); say("@%u", (unsigned)q->us);
	}
	say("\n");
}
static int ring(int i) { if (LINES[i] < 0) { pod->on[0][0] |= 1u << 30, pod->on[0][1] |= 1u << 8; return ipod_ring(pod, 0); } return ipod_ring(pod, LINES[i]); }
static void way_save(void) { int fd; char b[24]; int n = snprintf(b, sizeof b, "%d %d\n", way, wl); if ((fd = open(way_f, O_WRONLY | O_CREAT | O_TRUNC, 0644)) >= 0) { (void)!write(fd, b, (size_t)n); close(fd); } }
static void wheel_time(uint64_t us) { /* the finger moved and it never looked: on to the next line */
	int i;
	if (pod->wheel.heard != wl_told) { wl_told = pod->wheel.heard, wl_us = 0; if (!wl_ok) { wl_ok = 1; say("%u s: the wheel is heard (line %d)\n", (unsigned)(us / 1000000), LINES[wl]); if (wl) way_save(); } return; }
	if (wl_ok || pod->wheel.told == pod->wheel.heard) return;
	if (!wl_us) { wl_us = us, wl_asked = (int)pod->wheel.told; return; }
	if (us - wl_us < 400000 || (int)pod->wheel.told - wl_asked < 4) return;
	for (i = 0; i < (int)(sizeof LINES / sizeof *LINES); i++) { wl = (wl + 1) % (int)(sizeof LINES / sizeof *LINES); if (ring(wl) || !wl) break; }
	wl_us = us, wl_asked = (int)pod->wheel.told; say("%u s: the wheel wasn't heard: now line %d\n", (unsigned)(us / 1000000), LINES[wl]);
}
static void rest_until(uint64_t us) { uint64_t n = real_us() - us; if (pod->t > n + 1000) usleep((useconds_t)(pod->t - n > 20000 ? 20000 : pod->t - n)); } /* (not faster than a real one: it would fall asleep) */
static void rest_for(uint32_t us) { uint64_t a = real_us(), t = pod->t + us; while (pod->t < t && !pod->stop && real_us() - a < us * 3ull) ipod_run(pod, 1000); }
static int turn(void) { /* turns the wheel a little: 2: the picture (under its title) changed, 1: only heard, 0: nothing */
	static uint8_t a[POD_W * POD_H], b[POD_W * POD_H]; int i, d = 0; uint32_t h = pod->wheel.heard;
	ipod_screen(pod, a);
	for (i = 0; i < 24 && !pod->stop; i++) ipod_keys(pod, 0, 1, 10 + 2 * i), rest_for(20000);
	ipod_keys(pod, 0, 0, 58), rest_for(150000); ipod_screen(pod, b);
	for (i = 24 * POD_W; i < POD_W * POD_H; i++) d += a[i] != b[i];
	return d > 60 ? 2 : pod->wheel.heard != h;
}
static void hunt(const char *dir) { /* a few kinds of wheel: a start to its first menu for each, then a turn; the best one is written down for the next start */
	static const struct { int w; const char *n; } W5[] = {{0, "as it is"}, {WAY_LATCH, "ready goes off"}, {WAY_PLAIN, "a normal answer"}, {WAY_FIRST, "it speaks first"}, {WAY_LATCH | WAY_FIRST, "ready goes off, speaks first"}};
	int i, k, got, disk = -1, best = WAY_GOON, line = 0, top = 0; uint64_t us, was, seen; const char *bad;
	for (i = 0; i < (int)(sizeof W5 / sizeof *W5) && top < 2; i++) {
		way = WAY_GOON | W5[i].w, wl = 0, got = 0; us = seen = real_us(), was = 0;
		if ((bad = start(&disk))) { say("ways: %s\n", bad); return; }
		while (!pod->stop && real_us() - us < 11000000) { /* until its picture is still for 1.5 s (its battery moves: a few words are fine) */
			ipod_run(pod, 1000), rest_until(us); if (pod->lcd.writes > was + 400) was = pod->lcd.writes, seen = real_us();
			if (was && real_us() - seen > 1500000) break;
		}
		say("way %d, wheel: %s: iPod time %u ms, screen %u words%s%s", way, W5[i].n, (unsigned)(pod->t / 1000), (unsigned)pod->lcd.writes, pod->stop ? "; stopped: " : "", pod->stop ? pod->why : "");
		for (k = 0; k < (int)(sizeof LINES / sizeof *LINES) && !pod->stop && got < 2; k++) {
			int g; if (!ring(k) && k) continue; /* (it doesn't listen there) */
			if ((g = turn())) say("; line %d: %s", LINES[k], g > 1 ? "THE MENU MOVED" : "heard"); else say("; line %d: nothing", LINES[k]);
			if (g > got) got = g, wl = k;
		}
		say("\n"); if (got > top) top = got, best = way, line = wl;
		if (!i || got) wheel_say();
		log_save(); fflush(stdout); fast_off(); ipod_free(pod), pod = NULL;
	}
	if (!top) { /* it never looked: what it did ask */
		way = WAY_GOON; if (!(bad = start(&disk)) && (pod->trace = calloc(1, sizeof *pod->trace))) {
			char f[1100]; us = real_us(); while (real_us() - us < 11000000 && !pod->stop) ipod_run(pod, 500), rest_until(us);
			snprintf(f, sizeof f, "%s/trace.txt", dir), trace_save(f); say("its steps: written down (%u jumps, %d places)\n", (unsigned)pod->trace->js, pod->trace->ios);
			free(pod->trace), pod->trace = NULL; fast_off(); ipod_free(pod), pod = NULL;
		}
	}
	way = best, wl = line; say("the best way: %d, line %d%s\n", way, LINES[wl], top > 1 ? ", the wheel works" : top ? ", the wheel is heard" : ", the wheel isn't heard yet"); way_save();
}
/* ---------- a crash: where, then the pretend chip does it ---------- */
#if defined __arm__ && defined __APPLE__
#include <sys/ucontext.h>
#define REG(u) ((uint32_t *)&((ucontext_t *)(u))->uc_mcontext->__ss)
#elif defined __arm__
#include <ucontext.h>
#define REG(u) ((uint32_t *)&((ucontext_t *)(u))->uc_mcontext.arm_r0)
#endif
static void on_crash(int sig, siginfo_t *si, void *u) {
	int i;
#ifdef __arm__
	uint32_t key = 0; int k;
#else
	(void)u;
#endif
	signal(sig, SIG_DFL);
	say("CRASH: signal %d (code %d), address %x\n", sig, si->si_code, (unsigned)(uintptr_t)si->si_addr);
#ifdef __arm__
	{ const uint32_t *r = REG(u); say("  r0-r15:"); for (i = 0; i < 16; i++) say(" %x", (unsigned)r[i]); k = fast_where(r[15], &key); if (k >= 0) { say("\n  in the piece of %x, at +%x:", (unsigned)key, (unsigned)k); for (i = -4; i < 3; i++) say(" %x", (unsigned)((const uint32_t *)(uintptr_t)r[15])[i]); } say("\n"); }
#endif
	if (pod) for (i = 0; i < 2; i++) say("  chip %d: at %x\n", i, (unsigned)pod->cpu[i].r[15]);
	log_save(); fflush(stdout); _exit(99);
}
static int work(char **argv) {
	typedef struct { uint32_t sign; int kind; float x, y; uint32_t ms; } rec_t; /* (gpuprobe.c's trec_t) */
	const char *bad; int pic = -1, in = -1, disk = -1, starts = 1, k = 0; uint64_t us, base, home = 0, next = 0; static const int when[] = {2, 5, 10, 20, 40, 60, 90, 120, 180, 300, 600, 1200, 3600};
	int run = !strcmp(argv[1], "run"), test = !run;
	{ static const int sg[] = {SIGSEGV, SIGBUS, SIGILL, SIGFPE, SIGTRAP, SIGABRT, SIGSYS}; struct sigaction sa; int i; memset(&sa, 0, sizeof sa); sa.sa_sigaction = on_crash, sa.sa_flags = SA_SIGINFO; for (i = 0; i < 7; i++) (void)sigaction(sg[i], &sa, NULL); }
	signal(SIGTERM, on_term), signal(SIGPIPE, SIG_IGN);
	if (run) {
		log_file = argv[5]; pic = open(argv[3], O_RDWR | O_CREAT, 0644), in = open(argv[4], O_RDWR | O_NONBLOCK);
		color = 0; make_body(); rect(SX, SY, SW, SH, shades[3], shades[3]); memcpy(body, fb, sizeof fb);
	}
	say("realpod %s, %s: the iPod's own software, in its folder (way %d)\n", REALPOD_VERSION, how ? "on the real chip" : "on the pretend chip", way);
	if (run && (pic < 0 || in < 0)) { say("can't open the %s: %s\n", pic < 0 ? "picture" : "pipe", strerror(errno)); log_save(); return 1; }
	if (run) { uint32_t o[16]; if (pread(pic, o, 64, 0) == 64 && o[0] == hd[0]) hd[1] = o[1]; (void)put(pic, 0, H); } /* (its number goes on: gpuprobe sees a new one) */
	if ((bad = start(&disk))) { say("can't start: %s\n", bad); log_save(); if (run) words(pic, "The iPod can't start", bad), sleep(8); return 1; }
	say("switched on\n"); if (wl) (void)ring(wl); log_save();
	(void)real_us(); base = real_us();
	while (!quit) {
		rec_t v; int turns;
		us = real_us();
		while (in >= 0 && read(in, &v, sizeof v) == (ssize_t)sizeof v) {
			if (v.sign != 0x48435554u) continue;
			if (v.kind >= 1 && v.kind <= 3 && v.x >= 0 && v.x <= 1 && v.y >= 0 && v.y <= 1) finger(v.kind, v.x, v.y, us);
			else if (v.kind == 11 && v.x == 0x40) home = us; /* the Home button: held for 3 s it goes back to iOS 4 */
			else if (v.kind == 13 && v.x == 0x40) home = 0;
		}
		finger_time(us), wheel_time(us);
		if (home && us - home > 3000000) { say("Home held: back to iOS 4\n"); break; }
		if (us - base > pod->t + 200000) base = us - pod->t; /* too slow: the iPod's time goes slower, it isn't rushed after */
		for (turns = 0; turns < 16 && !pod->stop && pod->t < us - base + 1000; turns++) { ipod_run(pod, 1000); if (real_us() - us > 15000) break; }
		if (pod->t > us - base) usleep((useconds_t)(pod->t - (us - base) > 15000 ? 15000 : pod->t - (us - base)));
		if (run && us >= next && !pod->stop) { next = us + 33000; if (show(pic)) { say("can't write its picture: %s\n", strerror(errno)); break; } }
		if (k < (int)(sizeof when / sizeof *when) && us >= (uint64_t)when[k] * 1000000u) { state(us); if (k == 3 || k == 5) unknown(); if (k == 3 || k == 5) wheel_say(); log_save(); k++; }
		if (test && us >= (uint64_t)atoi(argv[3]) * 1000000u) break;
		if (!pod->stop) continue;
		say("%u s: it stopped: %s\n", (unsigned)(us / 1000000), pod->why); state(us), unknown(), log_save();
		if (pod->reset && ++starts <= 4) { pod_kept_t kept; ipod_keep(pod, &kept), fast_off(), ipod_free(pod), pod = NULL; if ((bad = start(&disk))) break; ipod_again(pod, &kept); memset(&fg, 0, sizeof fg); say("switched on again (%d)\n", starts); base = us; continue; }
		if (run) words(pic, "The iPod stopped", "Back to iOS 4 in a moment..."), sleep(8);
		break;
	}
	us = real_us(); if (pod) say("the end:\n"), state(us), unknown(), wheel_say();
	log_save();
	if (disk >= 0) (void)fsync(disk), close(disk);
	return 0;
}
static pid_t kid;
static void on_term2(int s) { (void)s; quit = 1; if (kid > 0) (void)kill(kid, SIGTERM); }
int main(int argc, char **argv) {
	int run = argc > 5 && !strcmp(argv[1], "run"), test = argc > 3 && !strcmp(argv[1], "try"), st = 0, k; const char *bad;
	if (argc == 2 && !strcmp(argv[1], "direct")) return pod_direct(), 0;
	if (argc < 3 || (!run && !test && strcmp(argv[1], "make"))) return printf("realpod make <folder> | run <folder> <picture> <pipe> <log> | try <folder> <seconds> | direct\n"), 2;
	snprintf(soft, sizeof soft, "%s/software.bin", argv[2]), snprintf(dsk, sizeof dsk, "%s/disk.img", argv[2]), snprintf(way_f, sizeof way_f, "%s/way.txt", argv[2]);
	if (!run && !test) { if ((bad = pod_disk(soft, dsk))) return printf("FAILED: %s (%s)\n", bad, strerror(errno)), 1; printf("its disk: made\n"); return 0; }
	how = fast_can();
	say("may memory be code here? %s\n", how == 2 ? "yes, and written any time" : how ? "yes, after it's written" : "no: the pretend chip does it");
	if (test) { /* in a program of its own too */
		fflush(stdout); if (!(kid = fork())) { (void)alarm(120); hunt(argv[2]); log_save(); fflush(stdout); _exit(0); }
		while (kid > 0 && waitpid(kid, &st, 0) < 0 && errno == EINTR) ;
		if (WIFSIGNALED(st)) say("the ways: STOPPED by signal %d\n", WTERMSIG(st));
	}
	{ char b[24] = ""; int fd, l = 0; if ((fd = open(way_f, O_RDONLY)) >= 0) { if (read(fd, b, 23) > 0) { way = 2; if (sscanf(b, "%d %d", &way, &l) < 2) l = 0; } way = (way & 127) | WAY_GOON, wl = l >= 0 && l < (int)(sizeof LINES / sizeof *LINES) ? l : 0; close(fd); } }
	signal(SIGTERM, on_term2);
	for (;;) { /* on the real chip first. It crashed (or: a test): then on the pretend one */
		fflush(stdout);
		if ((kid = fork()) < 0) return work(argv);
		if (!kid) { if (test) (void)alarm((unsigned)atoi(argv[3]) + 12); /* (stuck: stopped) */ st = work(argv); fflush(stdout); _exit(st); }
		while (waitpid(kid, &st, 0) < 0 && errno == EINTR) ;
		kid = -1; lgn = 0, lg[0] = 0;
		if (run && (k = open(argv[5], O_RDONLY)) >= 0) { ssize_t n = read(k, lg, sizeof lg / 2); lgn = n > 0 ? (int)n : 0, lg[lgn] = 0; close(k); }
		if (WIFSIGNALED(st)) say("STOPPED by signal %d\n", WTERMSIG(st));
		if (!how || quit || (run && !WIFSIGNALED(st) && WEXITSTATUS(st) != 99)) { if (WIFSIGNALED(st)) { log_file = run ? argv[5] : NULL; log_save(); } break; }
		how = 0; say("\nnow the pretend chip:\n");
	}
	return WIFEXITED(st) ? WEXITSTATUS(st) : 1;
}
