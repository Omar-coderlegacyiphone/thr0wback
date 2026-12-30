/* realpod: an iPod's own software in a folder, on iOS 4's kernel:
 *   realpod make <folder>                                 its disk, from <folder>/software.bin
 *   realpod run <folder> <picture file> <pipe> <log>      till it's stopped ("gpuprobe show" puts the picture on the screen)
 *   realpod try <folder> <seconds>                        without a screen: how fast, how far (on the real chip, then the pretend one)
 *   realpod direct                                        can its kind of code run straight on this chip? */
#include "ipod.h"
#include "disk.h"
#include "direct.h"
#include "fast.h"
#include "look.h"
#include "snd.h"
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
#define REALPOD_VERSION "0.8"
#define LX (SX + (SW - 3 * POD_W) / 2) /* its dots, three times as big, in the middle of the glass */
#define LY (SY + (SH - 3 * POD_H) / 2)
static const uint32_t shades[4] = {0xff161c20, 0xff5a686a, 0xff94a4a2, 0xffc6d6d0};
static ipod_t *pod;
static int vib = 1; /* (0.8) the buzz: 0 off, 1 the buttons, 2 the wheel (a swipe), 3 both */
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
	{ char q[200]; snd_say(q, sizeof q); say("  its speaker: asked %u times; on the iPhone: %s; buzz way %d (0.8)\n", (unsigned)pod->clicks, q, vib); }
	was_us = us, was_n = n;
}
static void unknown(void) {
	int i;
	for (i = 0; i < pod->notes; i++) say("  not known: %s %x (%x) from %x chip %d, %d times\n", pod->note[i].wr ? "write" : "read", pod->note[i].at, pod->note[i].v, pod->note[i].pc, pod->note[i].cpu, pod->note[i].n);
	if (pod->said) say("  it said: %.*s\n", pod->said, pod->say);
}

/* ---------- the finger: the wheel, and its five buttons ---------- */
static struct { int down, turned, key, sent; float last, all, pos, tick; uint64_t at, up; } fg;
#define BUZZ_MS 30 /* (3.0.6's 60 felt too long on a phone) */
static void keys(int k, int touch) { fg.sent = k; ipod_keys(pod, k, touch, (int)fg.pos); }
static void finger(int kind, float x, float y, uint64_t us) {
	float dx = x * W - WX, dy = y * H - WY, r = sqrtf(dx * dx + dy * dy), a = atan2f(dx, -dy);
	if (kind == 1) {
		if (r > WR + 24) return;
		fg.down = 1, fg.turned = 0, fg.all = 0, fg.last = a, fg.at = us, fg.up = 0;
		fg.key = r < WB ? POD_ACTION : fabsf(a) < 0.6f ? POD_MENU : fabsf(a) > 2.54f ? POD_PLAY : fabsf(a - 1.571f) < 0.5f ? POD_RIGHT : fabsf(a + 1.571f) < 0.5f ? POD_LEFT : 0;
		if (fg.key == POD_ACTION) { keys(POD_ACTION, 0); if (vib & 1) snd_buzz(us, SND_PRESS); } /* (0.8: a short buzz, like a real button) */
		else { fg.pos = (a < 0 ? a + 6.2832f : a) * 96 / 6.2832f; if (fg.pos >= 96) fg.pos -= 96; keys(0, 1); }
	} else if (kind == 2 && fg.down && fg.key != POD_ACTION && r > WB * 0.55f) {
		float d = a - fg.last; if (d > 3.1416f) d -= 6.2832f; if (d < -3.1416f) d += 6.2832f;
		fg.all += fabsf(d); fg.last = a;
		if (!fg.turned && fg.all < 0.14f) return;
		if (!fg.turned) { fg.turned = 1; if (fg.sent) return; }
		fg.pos += d * 96 / 6.2832f; if (fg.pos >= 96) fg.pos -= 96; if (fg.pos < 0) fg.pos += 96;
		fg.tick += fabsf(d) * 96 / 6.2832f; if (fg.tick >= 4) { fg.tick = 0; if (vib & 2) snd_buzz(us, SND_WHEEL); } /* (0.8) a swipe: a tick of a buzz, every 4 of its 96 steps */
		keys(0, 1);
	} else if (kind == 3 && fg.down) {
		fg.down = 0;
		if ((vib & 1) && fg.key && (fg.key == POD_ACTION || fg.sent || !fg.turned)) snd_buzz(us, SND_LETGO); /* let go: a short buzz (none if it was a quick tap: one buzz) */
		if (fg.key == POD_ACTION || fg.sent) { if (us - fg.at < 60000) fg.up = us + 60000; else keys(0, 0); } /* a very short tap: long enough for it to see */
		else if (!fg.turned && fg.key) keys(fg.key, 1), fg.up = us + 90000;
		else keys(0, 0);
	}
}
static void finger_time(uint64_t us) {
	if (fg.up && us >= fg.up) fg.up = 0, keys(0, 0);
	if (fg.down && !fg.turned && fg.key && !fg.sent && us - fg.at > 450000) { keys(fg.key, 1); if (vib & 1) snd_buzz(us, SND_PRESS); } /* held: its button is held too (and a buzz) */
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

static char soft[1100], dsk[1100]; static int how, way = WAY_GOON; static uint32_t flip_at, flip_to, call_at; /* fast_can's; WAY_...; one step changed */
/* Software 3.1.1 only starts its wheel if a value isn't 0, and here it's 0 (seen on a phone, 3.0.1). KNOWN is the jump that skips it: a "beq". Another kind of software: that isn't there, nothing is changed. */
#define KNOWN 0x159af4u
#define KNOWN_LEN 1048576u /* (that software is longer than this) */
#define NOP 0xe1a00000u
static uint32_t known(void) { /* KNOWN, or 0: this software has no such jump there */
	uint8_t b[40], w[4]; uint32_t d, at, len, k = 0; int f = open(soft, O_RDONLY);
#define L(p) ((uint32_t)(p)[0] | (uint32_t)(p)[1] << 8 | (uint32_t)(p)[2] << 16 | (uint32_t)(p)[3] << 24)
	if (f < 0) return 0;
	if (pread(f, b, 8, 0x100) == 8 && (d = L(b + 4) + 0x200, pread(f, b, 40, (off_t)d) == 40) && !memcmp(b + 4, "soso", 4)) {
		at = L(b + 12) + 0x200, len = L(b + 16);
		if (len > KNOWN_LEN && len > KNOWN + 4 && pread(f, w, 4, (off_t)at + KNOWN) == 4 && (w[3] == 0x0a || (L(w) == NOP))) k = KNOWN;
	}
#undef L
	close(f); return k;
}
static const char *start(int *disk) { /* a whole iPod, switched on */
	struct stat st; const char *bad; int f = open(soft, O_RDONLY);
	if (f < 0) return "its software isn't in the folder";
	if (*disk < 0 && (*disk = open(dsk, O_RDWR)) < 0) { close(f); return "its disk isn't in the folder"; }
	if (fstat(*disk, &st) || !(pod = ipod_new(*disk, (uint32_t)(st.st_size / 512)))) { close(f); return "no memory for it"; }
	pod->epoch = (uint64_t)time(NULL); pod->tick = 2; /* the pretend chip: 20 steps a microsecond, the phone can't do more */
	pod->way = way, pod->flip = flip_at, pod->flip_to = flip_to; if (way & WAY_TIME) pod->slice = 200;
	if (how && fast_on(how, pod->ram, POD_ALL)) pod->slice = 80, pod->tick = 1, pod->quick = 5;
	bad = ipod_load(pod, f); close(f);
	return bad;
}
/* ---------- it stops or restarts: which way helps, and what did it do? ---------- */
static char tx[59000]; static int txn; /* trace.txt */
static void tx_save(const char *dir) { char f[1100]; int fd; snprintf(f, sizeof f, "%s/trace.txt", dir); if ((fd = open(f, O_WRONLY | O_CREAT | O_TRUNC, 0644)) >= 0) { if (write(fd, tx, (size_t)txn) == txn) (void)fsync(fd); close(fd); } }
static void trace_text(void) {
	char *o = tx; pod_trace_t *t = pod->trace; int n = txn, i, c; uint32_t k, v;
#define P(...) do { if (n < 30000 - 400) n += snprintf(o + n, 400, __VA_ARGS__); } while (0)
	P("realpod %s, way %d; %s; iPod time %u us, restarts %d\nnote at 40017f00:", REALPOD_VERSION, pod->way, pod->stop ? pod->why : "still running", (unsigned)pod->t, pod->resets);
	for (i = 0; i < 24; i++) P(" %x", pod->iram[0x17f00 + i]);
	for (c = 0; c < 2; c++) { P("\nchip %d%s, status %x:", c, c == pod->cur ? " (asked last)" : "", (unsigned)arm7_cpsr(&pod->cpu[c])); for (i = 0; i < 16; i++) P(" %x", (unsigned)pod->cpu[c].r[i]); }
	P("\npower chip:"); for (i = 0; i < 0x3d; i++) P(" %x", pod->i2c.r[i]);
	P("\ntexts it handed around (from):\n"); for (i = 0; i < t->ss; i++) P(" %x %s\n", (unsigned)t->s[i].pc, t->s[i].s);
	P("its last jumps (chip:from>to, how often):");
	for (k = t->js > 120 ? t->js - 120 : 0, i = 0; k < t->js; k++, i++) { pod_jump_t *q = &t->j[k % POD_JUMPS]; P("%s%d:%x>%x", i % 6 ? " " : "\n", q->cpu, (unsigned)q->from, (unsigned)q->to); if (q->n > 1) P("*%u", (unsigned)q->n); }
	for (c = 0; c < 2; c++) {
		arm7_t *s = &pod->cpu[c]; uint32_t at[2]; at[0] = s->r[15], at[1] = s->r[14] & ~1u;
		P("\nchip %d's stack:", c); for (i = 0; i < 48 && ipod_peek(pod, c, s->r[13] + 4u * (uint32_t)i, &v); i++) P(" %x", (unsigned)v);
		for (i = 0; i < 2; i++) { int j; P("\n around %x:", (unsigned)at[i]); for (j = -20; j < 12; j++) if (ipod_peek(pod, c, (at[i] & ~3u) + 4u * (uint32_t)j, &v)) P(" %x", (unsigned)v); }
	}
	P("\nwhat it asked its parts (r/w chip:pc place=first..last*times @us), %d:", t->ios);
	for (i = 0; i < t->ios; i++) { pod_io_t *q = &t->io[i]; P("%s%c%d:%x %x=%x", i % 3 ? "  " : "\n", q->wr ? 'w' : 'r', q->cpu, (unsigned)q->pc, (unsigned)q->at, (unsigned)q->v); if (q->last != q->v) P("..%x", (unsigned)q->last); if (q->n > 1) P("*%u", (unsigned)q->n); P("@%u", (unsigned)q->us); }
	P("\n");
#undef P
	txn = n;
}
/* ---------- the wheel: does it listen? ---------- */
static const int LINES[] = {0, 36, 37, 55, 63, 2, 24, -1}; /* its own interrupt (40), others it has on, and last: its own, switched on by us */
static int wl, wl_asked, wl_ok; static uint32_t wl_told; static uint64_t wl_us; static char way_f[1100];
static void wheel_say(uint32_t most) {
	uint32_t i, n = pod->wlogs;
	say("the wheel: %u changes, rang %u times, %s; line %d; irqs on %x %x; it asked it %u things (w/r chip:pc place=what*times @us):", (unsigned)pod->wheel.told, (unsigned)pod->wheel.rings, !pod->wheel.told ? "not touched" : pod->wheel.heard == pod->wheel.told ? "HEARD" : pod->wheel.heard ? "heard, not all" : "not heard", LINES[wl], (unsigned)pod->on[0][0], (unsigned)pod->on[0][1], (unsigned)n);
	for (i = 0; i < n && i < most; i++) {
		pod_wlog_t *q; if (i == 50 && n > 90) i = n - 40, say("\n  ...");
		q = &pod->wlog[i < 50 ? i : 50 + (i - 50) % 40];
		say("%s%c%d:%x %x=%x", i % 4 ? "  " : "\n  ", q->wr ? 'w' : 'r', q->cpu, (unsigned)q->pc, (unsigned)q->at, (unsigned)q->v); if (q->n > 1) say("*%u", (unsigned)q->n); say("@%u", (unsigned)q->us);
	}
	say("\n");
}
static int ring(int i) { if (LINES[i] < 0) { pod->on[0][0] |= 1u << 30, pod->on[0][1] |= 1u << 8; return ipod_ring(pod, 0); } return ipod_ring(pod, LINES[i]); }
static void way_save(void) { int fd; char b[60]; int n = snprintf(b, sizeof b, "%d %d %x %x %x\n", way, wl, (unsigned)flip_at, (unsigned)flip_to, (unsigned)call_at); if ((fd = open(way_f, O_WRONLY | O_CREAT | O_TRUNC, 0644)) >= 0) { (void)!write(fd, b, (size_t)n); close(fd); } }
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
static int to_menu(void) { /* until its picture is still for 1.5 s (its battery moves: a few words are fine), 11 s at most */
	uint64_t us = real_us(), was = 0, seen = us;
	while (!pod->stop && real_us() - us < 11000000) { ipod_run(pod, 1000), rest_until(us); if (pod->lcd.writes > was + 400) was = pod->lcd.writes, seen = real_us(); if (was && real_us() - seen > 1500000) break; }
	return !pod->stop;
}
#define FORCED ((int)(sizeof LINES / sizeof *LINES) - 1)
static int best_way, best_line, top; static uint32_t best_at, best_to, best_call;
static int tried(int line, int g) { if (g > top) top = g, best_way = way, best_line = line, best_at = flip_at, best_to = flip_to, best_call = call_at; say("; line %d: %s", LINES[line], g > 1 ? "THE MENU MOVED" : g ? "heard" : "nothing"); return g; }
static int turns(void) { int g; (void)ring(0); g = tried(0, turn()); if (g < 2 && !pod->stop) { (void)ring(FORCED); g = tried(FORCED, turn()); } return g; }
static int doit(void) { int k, r = 0; for (k = 0; k < 400 && !r && !pod->stop; k++) if (!(r = ipod_call(pod, call_at))) ipod_run(pod, 200); return r; } /* (when its chip sleeps) */
static void done(void) { fast_off(); ipod_free(pod), pod = NULL; }
static uint32_t own(void) { uint32_t i, n = 0; for (i = 0; i < pod->wlogs && i < 50; i++) n += pod->wlog[i].wr && pod->wlog[i].at >> 8 == 0x7000c1; return n; } /* what it told the wheel by itself */
static void hunt(const char *dir) { /* why does it ask for a restart, who should switch the wheel on, and does the menu move if that's done? The best way is written down for the next start */
	static uint8_t idle[(POD_RAM + POD_IRAM) / 32]; static look_flip_t fl[LOOK_FLIPS]; static uint32_t never[LOOK_FLIPS]; uint32_t hf = 0; int i, k, n = 0, nv = 0, disk = -1; uint64_t t0 = real_us(), us; const char *bad;
	best_way = WAY_GOON, best_line = top = 0, best_at = best_to = best_call = flip_at = flip_to = call_at = 0, txn = 0;
	if ((flip_at = known())) for (i = 0; i < 2 && top < 2; i++) { /* 0. the step that worked on a phone: without a charger, then with one */
		way = WAY_GOON | (i ? WAY_CABLE : 0), flip_to = NOP; if ((bad = start(&disk))) { say("ways: %s\n", bad); return; }
		(void)to_menu(); say("the known step, %s: iPod time %u ms, screen %u words, restarts %d, it told the wheel %u things by itself%s%s", i ? "with a charger" : "no charger", (unsigned)(pod->t / 1000), (unsigned)pod->lcd.writes, pod->resets, (unsigned)own(), pod->stop ? "; stopped: " : "", pod->stop ? pod->why : "");
		if (!pod->stop) { (void)ring(0); (void)tried(0, turn()); }
		say("\n"); for (k = 0; k < pod->resets && k < 8; k++) say("%s%x at %u ms", k ? ", " : "  it asked for a restart from ", (unsigned)pod->rst[k].pc, (unsigned)(pod->rst[k].us / 1000)); if (k) say("\n");
		if (top < 2) wheel_say(24);
		done(), log_save(), fflush(stdout);
	}
	if (top > 1) goto out;
	flip_at = flip_to = 0;
	way = 0; if ((bad = start(&disk))) { say("ways: %s\n", bad); return; } /* 1. till it asks for a restart: each step */
	if ((pod->trace = calloc(1, sizeof *pod->trace))) { pod->quick = 0; us = real_us(); while (!pod->stop && pod->t < 1500000 && real_us() - us < 8000000) ipod_run(pod, 500); trace_text(); say("its first steps: written down (%s, iPod time %u ms)\n", pod->stop ? pod->why : "no restart", (unsigned)(pod->t / 1000)); free(pod->trace), pod->trace = NULL; }
	done(), tx_save(dir), log_save(), fflush(stdout);
	way = WAY_GOON, wl = 0; if ((bad = start(&disk))) return; /* 2. its menu, and what was done till then */
	i = look_on(pod); (void)to_menu();
	say("way %d: iPod time %u ms, screen %u words, restarts %d%s%s", way, (unsigned)(pod->t / 1000), (unsigned)pod->lcd.writes, pod->resets, pod->stop ? "; stopped: " : "", pod->stop ? pod->why : "");
	if (i) { txn += look_calls(pod, tx + txn, 7000), tx_save(dir), txn += look_wheel(pod, tx + txn, (int)sizeof tx - txn - 7000, fl, &n, never, &nv), tx_save(dir); }
	if (i && !pod->stop) {
		look_clear(pod), rest_for(600000), memcpy(idle, pod->seen, sizeof idle); if (tried(0, turn()) < 2) {
			uint32_t k, h = 0; look_clear(pod), (void)ring(FORCED), (void)tried(FORCED, turn());
			for (k = 0; k < pod->wlogs && k < 50; k++) if (!pod->wlog[k].wr && pod->wlog[k].at == 0x7000c140) h = pod->wlog[k].pc;
			if (h) hf = look_top(pod, h);
			txn += look_new(pod, idle, h, tx + txn, (int)sizeof tx - txn - 100), tx_save(dir);
			(void)ring(0), k = pod->wlogs, ipod_hold(pod, 1), rest_for(400000), ipod_hold(pod, 0), rest_for(400000); say("; hold on, then off (it asked the wheel %u things)", (unsigned)(pod->wlogs - k)); (void)turns();
		}
	}
	say("\n"), wheel_say(24), done(), log_save(), fflush(stdout);
	for (i = -1; i < n && top < 2 && real_us() - t0 < 115000000; i++) { /* 3. another note about the model; then each step that keeps it from the wheel, the other way */
		way = WAY_GOON | (i < 0 ? WAY_LESS : 0), flip_at = i < 0 ? 0 : fl[i].at, flip_to = i < 0 ? 0 : fl[i].to; if ((bad = start(&disk))) break;
		(void)to_menu(); if (i < 0) say("way %d, a shorter note", way); else say("%x: %x, not %x (to get to %x)", (unsigned)fl[i].at, (unsigned)fl[i].to, (unsigned)fl[i].was, (unsigned)fl[i].goal);
		say(": iPod time %u ms, screen %u words, restarts %d, it told the wheel %u things by itself%s%s", (unsigned)(pod->t / 1000), (unsigned)pod->lcd.writes, pod->resets, (unsigned)own(), pod->stop ? "; stopped: " : "", pod->stop ? pod->why : "");
		if (!pod->stop) (void)turns();
		say("\n"); if (own() || top > 1) wheel_say(24);
		done(), log_save(), fflush(stdout);
	}
	for (i = 0; i < nv && top < 2 && real_us() - t0 < 125000000; i++) { /* 4. what was never done: done now, from outside */
		if (never[i] == hf) continue; /* (the one it does when the wheel rings) */
		way = WAY_GOON, flip_at = flip_to = 0, call_at = never[i]; if ((bad = start(&disk))) break;
		(void)to_menu(); say("%x done from outside: %d", (unsigned)call_at, doit()); say(", it told the wheel %u things", (unsigned)own());
		if (!pod->stop) (void)turns(); else say("; stopped: %s", pod->why);
		say("\n"); if (own() || top > 1) wheel_say(24);
		done(), log_save(), fflush(stdout);
	}
out:
	call_at = best_call, way = best_way, wl = best_line, flip_at = best_at, flip_to = best_to; say("the best way: %d, line %d, step %x, call %x%s\n", way, LINES[wl], (unsigned)flip_at, (unsigned)call_at, top > 1 ? ", the wheel works" : top ? ", the wheel is heard" : ", the wheel isn't heard yet"); way_save();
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
	int run = !strcmp(argv[1], "run"), test = !run, called = 0, menu = 0, woke; uint64_t leave = 0; /* (0.8) */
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
	say("switched on\n"); if (wl) (void)ring(wl);
	if (run) { const char *q = snd_start(argv[2], BUZZ_MS); say("buzz and click: %s\n", q ? q : "ready"); }
	log_save();
	(void)real_us(); base = real_us();
	while (!quit) {
		rec_t v; int turns;
		us = real_us();
		while (in >= 0 && read(in, &v, sizeof v) == (ssize_t)sizeof v) {
			if (v.sign != 0x48435554u) continue;
			if (leave) continue; /* (0.8) it's turning off: its Play button is held */
			if (v.kind >= 1 && v.kind <= 3 && v.x >= 0 && v.x <= 1 && v.y >= 0 && v.y <= 1) finger(v.kind, v.x, v.y, us);
			else if (v.kind == 11 && v.x == 0x40) home = us; /* the Home button: held for 3 s it goes back to iOS 4 */
			else if (v.kind == 13 && v.x == 0x40) home = 0;
		}
		if (call_at && !called && pod->t > 3000000) { static uint64_t was, seen; if (pod->lcd.writes > was + 400) was = pod->lcd.writes, seen = us; if (was && us - seen > 1000000) { called = 1; say("%u s: %x done from outside: %d\n", (unsigned)(us / 1000000), (unsigned)call_at, doit()); if (wl) (void)ring(wl); } }
		finger_time(us), wheel_time(us);
		{ static uint64_t heard; if (pod->clicks < heard) heard = pod->clicks; if (pod->clicks != heard) heard = pod->clicks, snd_click(us); } /* (0.8) its little speaker */
		if (home && us - home > 3000000 && !leave && pod->lcd.writes > 2000 && !pod->stop) { /* (0.8) like a real one: Play held till it's off, so it saves its settings (the language...) */
			say("Home held: the iPod turns off first (Play held), then back to iOS 4\n"); log_save();
			memset(&fg, 0, sizeof fg); keys(POD_PLAY, 1); leave = us + 8000000; home = 0;
		}
		if (leave && us > leave) { say("%u s: it didn't turn off: back to iOS 4 all the same\n", (unsigned)(us / 1000000)); break; }
		if (home && us - home > 3000000) { say("Home held: back to iOS 4\n"); break; }
		if (us - base > pod->t + 200000) base = us - pod->t; /* too slow: the iPod's time goes slower, it isn't rushed after */
		for (turns = 0; turns < 16 && !pod->stop && pod->t < us - base + 1000; turns++) { ipod_run(pod, 1000); if (real_us() - us > 15000) break; }
		if (pod->t > us - base) usleep((useconds_t)(pod->t - (us - base) > 15000 ? 15000 : pod->t - (us - base)));
		if (run && us >= next && !pod->stop) { next = us + 33000; if (show(pic)) { say("can't write its picture: %s\n", strerror(errno)); break; } }
		if (k < (int)(sizeof when / sizeof *when) && us >= (uint64_t)when[k] * 1000000u) { state(us); if (k == 3 || k == 5) unknown(); if (k == 3 || k == 5) wheel_say(100); log_save(); k++; }
		if (test && us >= (uint64_t)atoi(argv[3]) * 1000000u) break;
		if (run && !pod->stop && !(way & WAY_CABLE) && !menu && us - base > 14000000) { if (pod->lcd.writes > 2000) menu = 1; else say("%u s: no picture yet\n", (unsigned)(us / 1000000)), pod->stop = pod->reset = 1, way |= WAY_CABLE, snprintf(pod->why, sizeof pod->why, "again, with a charger"); }
		if (!pod->stop) continue;
		say("%u s: it stopped: %s\n", (unsigned)(us / 1000000), pod->why); state(us), unknown(), log_save();
		if (leave) { say("it's off (its disk: %u written): back to iOS 4\n", (unsigned)pod->ide.wrote); break; } /* (0.8) */
		if (run && pod->off) { /* like a real one: dark, till a finger comes */
			rect(LX, LY, 3 * POD_W, 3 * POD_H, shades[3], shades[3]); (void)put(pic, 0, H); have_px = 0;
			for (woke = home = 0; !quit && !woke; usleep(20000)) { while (read(in, &v, sizeof v) == (ssize_t)sizeof v) { if (v.sign != 0x48435554u) continue; if (v.kind == 1) woke = 1; else if (v.kind == 11 && v.x == 0x40) home = real_us(); else if (v.kind == 13 && v.x == 0x40) home = 0; } if (home && real_us() - home > 3000000) break; }
			if (!woke) { say("Home held: back to iOS 4\n"); break; }
			while (read(in, &v, sizeof v) == (ssize_t)sizeof v) ;
			pod->reset = 1, starts--; say("a finger: on again\n");
		}
		if (pod->reset && ++starts <= 4) { pod_kept_t kept; ipod_keep(pod, &kept), fast_off(), ipod_free(pod), pod = NULL; if ((bad = start(&disk))) break; ipod_again(pod, &kept); memset(&fg, 0, sizeof fg); say("switched on again (%d)\n", starts); if (wl) (void)ring(wl); called = 0, base = real_us(); continue; }
		if (run) words(pic, "The iPod stopped", "Back to iOS 4 in a moment..."), sleep(8);
		break;
	}
	snd_end();
	us = real_us(); if (pod) say("the end:\n"), state(us), unknown(), wheel_say(100);
	log_save();
	if (disk >= 0) (void)fsync(disk), close(disk);
	return 0;
}
static pid_t kid;
static void on_term2(int s) { (void)s; quit = 1; if (kid > 0) (void)kill(kid, SIGTERM); }
int main(int argc, char **argv) {
	int run = argc > 5 && !strcmp(argv[1], "run"), test = argc > 3 && !strcmp(argv[1], "try"), st = 0, k; const char *bad;
	if (argc == 2 && !strcmp(argv[1], "direct")) return pod_direct(), 0;
	if (argc < 3 || (!run && !test && strcmp(argv[1], "make"))) return printf("realpod make <folder> | run <folder> <picture> <pipe> <log> [buzz 0-3] | try <folder> <seconds> | direct\n"), 2;
	snprintf(soft, sizeof soft, "%s/software.bin", argv[2]), snprintf(dsk, sizeof dsk, "%s/disk.img", argv[2]), snprintf(way_f, sizeof way_f, "%s/way.txt", argv[2]);
	if (run && argc > 6 && argv[6][0] >= '0' && argv[6][0] <= '3' && !argv[6][1]) vib = argv[6][0] - '0'; /* (0.8) the buzz way, from Settings */
	if (!run && !test) { if ((bad = pod_disk(soft, dsk))) return printf("FAILED: %s (%s)\n", bad, strerror(errno)), 1; printf("its disk: made\n"); return 0; }
	how = fast_can();
	say("may memory be code here? %s\n", how == 2 ? "yes, and written any time" : how ? "yes, after it's written" : "no: the pretend chip does it");
	if (test) { /* in a program of its own too */
		fflush(stdout); if (!(kid = fork())) { (void)alarm(150); hunt(argv[2]); log_save(); fflush(stdout); _exit(0); }
		while (kid > 0 && waitpid(kid, &st, 0) < 0 && errno == EINTR) ;
		if (WIFSIGNALED(st)) say("the ways: STOPPED by signal %d\n", WTERMSIG(st));
	}
	{ char b[60] = ""; int fd, l = 0; unsigned fa = 0, ft = 0, ca = 0; if ((fd = open(way_f, O_RDONLY)) >= 0) { if (read(fd, b, 59) > 0) { way = 2; if (sscanf(b, "%d %d %x %x %x", &way, &l, &fa, &ft, &ca) < 2) l = 0; } call_at = ca, flip_at = fa, flip_to = ft; way = (way & POD_WAYS) | WAY_GOON, wl = l >= 0 && l < (int)(sizeof LINES / sizeof *LINES) ? l : 0; close(fd); } }
	if (!flip_at && !call_at && (flip_at = known())) flip_to = NOP; /* (no test needed) */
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
