/* linuxbox: a real Linux on the iPhone's glass, in a pretend computer, on iOS 4's kernel:
 *   linuxbox run <folder> <system> <picture file> <pipe> <log> [desk]   till it's off, or Home is held ("gpuprobe show" puts the picture on the screen);
 *                                                                desk: it starts with the desktop (else with text; "startx" and "Text screen" change it)
 *   linuxbox make <folder> <system>                              its disk (home.img), if it isn't there
 *   linuxbox try <folder> <system> <seconds>                     without a screen: does it start, how fast
 * <system>: the folder with Image, initrd.gz, linuxbox.dtb, home.pack and desktop.img. <folder>: where home.img (your files) is. */
#include "cpu.h"
#include "gui.h"
#include "term.h"
#include "../realpod/snd.h"
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/select.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>
#define LINUXBOX_VERSION "0.2"
#define TICK_HOLD 3000000u /* Home held this long: back to iOS 4 */

static cpu_t cpu; static volatile sig_atomic_t quit; static int disk = -1, desk = -1, look; static char logs[24000]; static size_t logn; static const char *log_file;
static void on_term(int s) { (void)s; quit = 1; }
static uint64_t now(void) { /* microseconds; never back, also when the phone's clock is set */
	static int64_t was, add; static int on; struct timeval n; int64_t t;
	gettimeofday(&n, NULL); t = (int64_t)n.tv_sec * 1000000 + n.tv_usec;
	if (!on) on = 1, add = -t;
	else if (t < was || t - was > 3600000000ll) add += was - t;
	was = t; return (uint64_t)(t + add);
}
static void say(const char *f, ...) {
	va_list v; int n; char b[400];
	va_start(v, f); n = vsnprintf(b, sizeof b, f, v); va_end(v);
	if (n > (int)sizeof b - 1) n = sizeof b - 1;
	if (n > 0 && logn + (size_t)n < sizeof logs) memcpy(logs + logn, b, (size_t)n), logn += (size_t)n;
	if (!log_file) fputs(b, stdout), fflush(stdout);
}
static void log_save(void) { int f; if (log_file && (f = open(log_file, O_WRONLY | O_CREAT | O_TRUNC, 0644)) >= 0) { if (write(f, logs, logn) < 0) errno = 0; close(f); } }

/* ---- its disk: home.pack holds only the parts that aren't empty: "HOME", its size (MB), then <where (4), 1024 bytes> ... ---- */
static uint32_t l32(const uint8_t *p) { return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static const char *make_disk(const char *to, const char *pack) {
	uint8_t b[1028]; static uint8_t z[65536]; char tmp[1200]; const char *bad = NULL; uint32_t mb, k; int f = open(pack, O_RDONLY), o; ssize_t n;
	if (f < 0 || read(f, b, 8) != 8 || memcmp(b, "HOME", 4) || !(mb = l32(b + 4)) || mb > 256) { if (f >= 0) close(f); return "its empty disk isn't in the app"; }
	snprintf(tmp, sizeof tmp, "%s.new", to);
	if ((o = open(tmp, O_RDWR | O_CREAT | O_TRUNC, 0600)) < 0) { close(f); return "can't make its disk"; }
	for (k = 0; k < mb * 16 && !bad; k++) if (write(o, z, sizeof z) != (ssize_t)sizeof z) bad = "no room for its disk";
	while (!bad && (n = read(f, b, 1028)) > 0) if (n != 1028 || l32(b) >= mb * 1024 || pwrite(o, b + 4, 1024, (off_t)l32(b) * 1024) != 1024) bad = "can't write its disk";
	if (!bad && fsync(o)) bad = "can't save its disk";
	close(f); if (close(o) && !bad) bad = "can't save its disk";
	if (!bad && rename(tmp, to)) bad = "can't save its disk";
	if (bad) unlink(tmp);
	return bad;
}

/* ---- on and off ---- */
static uint64_t said; static int quiet; /* how much it said; 1: the text isn't shown (try) */
static char tail[256];
static void out(uint8_t b) { said++; memmove(tail, tail + 1, sizeof tail - 2), tail[sizeof tail - 2] = b ? (char)b : ' '; if (!quiet) term_out(b); }
static void line(int c) { cpu_key(&cpu, c); } /* to the text */
static void key(int c) { if (gui_on()) gui_key(c); else line(c); }
static void tick(void) { snd_click(now()); }
static const char *start(const char *folder, const char *sys) {
	char a[4][1100]; struct stat st, st2; const char *bad; struct timeval tv; uint8_t *p; uint32_t i; int r;
	snprintf(a[0], 1100, "%s/Image", sys), snprintf(a[1], 1100, "%s/initrd.gz", sys), snprintf(a[2], 1100, "%s/linuxbox.dtb", sys), snprintf(a[3], 1100, "%s/home.img", folder);
	if (disk < 0) disk = open(a[3], O_RDWR);
	if (disk < 0 || fstat(disk, &st)) return "its disk isn't there";
	snprintf(a[3], 1100, "%s/desktop.img", sys);
	if (desk < 0) desk = open(a[3], O_RDONLY);
	if (desk < 0 || fstat(desk, &st2)) st2.st_size = 0;
	if (cpu_new(&cpu, now, out, disk, (uint64_t)st.st_size, desk, (uint64_t)st2.st_size)) return "not enough memory";
	gui_new(&cpu, tick);
	if ((bad = cpu_load(&cpu, a[0], a[1], a[2]))) return bad;
	now(), gettimeofday(&tv, NULL); cpu.epoch_us = (int64_t)tv.tv_sec * 1000000 + tv.tv_usec - (int64_t)now();
	/* three things only known now: the time zone, text or the desktop, and some real chance (32 bytes) */
	p = cpu.ram + 0x3f00000;
	for (i = 0; i < 8000; i++) if (!memcmp(p + i, "TZ=UTC+00:00", 12)) {
		time_t t = tv.tv_sec; struct tm *m = localtime(&t); long o = m ? m->tm_gmtoff : 0, h; char z[16];
		o = -o; h = (o < 0 ? -o : o) / 60; if (h < 24 * 60) { snprintf(z, sizeof z, "TZ=LOC%c%02ld:%02ld", o < 0 ? '-' : '+', h / 60, h % 60); if (strlen(z) == 12) memcpy(p + i, z, 12); }
		break;
	}
	for (i = 0; look && i < 8000; i++) if (!memcmp(p + i, "look=text", 9)) { memcpy(p + i, "look=desk", 9); break; }
	for (i = 0; i < 8000; i += 4) if (!memcmp(p + i, "SEEDSEEDSEEDSEEDSEEDSEEDSEEDSEED", 32)) { if ((r = open("/dev/urandom", O_RDONLY)) >= 0) { if (read(r, p + i, 32) < 0) errno = 0; close(r); } break; }
	return NULL;
}
static void state(uint64_t us) {
	static uint64_t j, w; uint64_t d = us - w;
	say("%u s: %u million jumps (%u thousand a second), it said %u bytes; disk %u read, %u written; at %x\n", (unsigned)(us / 1000000), (unsigned)(cpu.jumps / 1000000), (unsigned)(d ? (cpu.jumps - j) * 1000 / d : 0), (unsigned)said, cpu.blk[0].reads + cpu.blk[1].reads, cpu.blk[0].writes, cpu.pc);
	j = cpu.jumps, w = us;
}

/* ---- the picture (gpuprobe reads it: an odd number while it's written; words 8 and 9: the rows that changed) ---- */
static uint32_t hd[16] = {0x53314254u, 0, W, H, W * 4, 0x2000};
static int put(int fd, int y0, int y1) {
	size_t n = (size_t)(y1 - y0) * W * 4;
	hd[1] |= 1, hd[8] = (uint32_t)y0, hd[9] = (uint32_t)y1;
	if (pwrite(fd, hd, 64, 0) != 64 || pwrite(fd, fb + y0 * W, n, 64 + (off_t)y0 * W * 4) != (ssize_t)n) return 1;
	hd[1]++; return pwrite(fd, hd, 64, 0) != 64;
}
static int show(int fd) {
	static int was; int a, b, c, d, t, k = 0, g = gui_turn();
	if (g >= 0) { if (g != was) kbd_raw(g); was = g, kbd_all(); if (!g) { for (a = 0; a < W * H; a++) fb[a] = 0xff101418; if (put(fd, 0, H)) return 1; term_all(); } }
	if (gui_on()) t = gui_draw(&a, &b);
	else t = term_draw(&a, &b), k = kbd_draw(&c, &d);
	return (t && put(fd, a, b)) || (k && put(fd, c, d));
}
static void touch(int kind, int x, int y, uint64_t us) { /* the keyboard, or the desktop: where the finger came down */
	static int on; int sx = y, sy = W - 1 - x; /* (the desktop lies on its side) */
	if (!gui_on()) { if (kind == 1 || !on) kbd_touch(kind, x, y, us); if (kind == 1) on = 0; return; }
	if (kind == 1) on = !(gui_keys() && sy >= W - SH);
	if (on) gui_touch(kind, sx, sy, us); else if (gui_keys()) kbd_touch(kind, sx, sy - (W - SH), us);
}

static int run(char **argv) {
	typedef struct { uint32_t sign; int kind; float x, y; uint32_t ms; } rec_t; /* (gpuprobe.c's trec_t) */
	static const int when[] = {2, 5, 10, 20, 40, 60, 120, 300, 600, 1200, 3600};
	int pic, in, i, k = 0, leave = 0, starts = 1, desked = 0; uint64_t us, home = 0, drawn = 0, t_leave = 0, quiet_at = 0, first = 0, wrote = 0; const char *bad;
	log_file = argv[6]; signal(SIGTERM, on_term), signal(SIGPIPE, SIG_IGN);
	look = argv[7] && !strcmp(argv[7], "desk");
	pic = open(argv[4], O_RDWR | O_CREAT, 0644), in = open(argv[5], O_RDWR | O_NONBLOCK);
	say("linuxbox %s\n", LINUXBOX_VERSION);
	if (pic < 0 || in < 0) { say("can't open the %s: %s\n", pic < 0 ? "picture" : "pipe", strerror(errno)); log_save(); return 1; }
	for (i = 0; i < W * H; i++) fb[i] = 0xff101418;
	term_new(key), kbd_new(key, tick); term_text("\033[1;37mStarting Linux...\033[0m\n");
	{ uint32_t o[16]; if (pread(pic, o, 64, 0) == 64 && o[0] == hd[0]) hd[1] = o[1]; }
	{ int a, b; term_draw(&a, &b), kbd_draw(&a, &b); if (put(pic, 0, H)) say("can't write its picture: %s\n", strerror(errno)); }
	{ const char *q = snd_start(argv[2], 30); say("its key click: %s\n", q ? q : "ready"); }
	if ((bad = start(argv[2], argv[3]))) { char m[300]; snprintf(m, sizeof m, "Linux can't start:\n%s\n", bad); say("%s", m); log_save(); term_text(m); (void)show(pic); sleep(8); return 1; }
	log_save();
	while (!quit) {
		rec_t v; uint64_t t;
		us = now();
		while (read(in, &v, sizeof v) == (ssize_t)sizeof v) {
			if (v.sign != 0x48435554u) continue;
			if (v.kind >= 1 && v.kind <= 3 && v.x >= 0 && v.x <= 1 && v.y >= 0 && v.y <= 1) { if (!leave) touch(v.kind, (int)(v.x * (W - 1)), (int)(v.y * (H - 1)), us); }
			else if (v.kind == 11 && v.x == 0x40) home = us;
			else if (v.kind == 13 && v.x == 0x40) home = 0;
		}
		kbd_time(us); if (gui_on()) gui_time(us);
		/* Home held: Linux saves its files (its own keys for that: a break, then s; a break, then u), then back */
		if (home && us - home > TICK_HOLD && !leave) leave = 1, t_leave = us, home = 0, say("%u s: Home held: it saves, then back to iOS 4\n", (unsigned)(us / 1000000)), line(-1), line('s'), wrote = cpu.blk[0].writes, quiet_at = us;
		if (leave) {
			if (cpu.blk[0].writes != wrote) wrote = cpu.blk[0].writes, quiet_at = us;
			if (leave == 1 && us - quiet_at > 400000) leave = 2, quiet_at = us, line(-1), line('u');
			else if (leave == 2 && us - quiet_at > 500000) break;
			if (us - t_leave > 6000000) { say("(it took too long to save)\n"); break; }
		}
		do { cpu_run(&cpu, 3000); t = now(); } while (!cpu.wfi && !cpu.off && t - us < 10000);
		if (!first && said) first = t, say("%u ms: the first words\n", (unsigned)(t / 1000));
		if (!desked && gui_on()) desked = 1, say("%u ms: the desktop\n", (unsigned)(t / 1000));
		if (cpu.off == 1) { state(t); say("switched off\n"); break; }
		if (cpu.off) { say("%u s: it starts again\n", (unsigned)(t / 1000000)); cpu_free(&cpu); if (++starts > 20 || (bad = start(argv[2], argv[3]))) break; term_new(key); continue; }
		if (t - drawn >= 33000 || (cpu.wfi && t - drawn >= 12000)) { drawn = t; if (show(pic)) { say("can't write its picture: %s\n", strerror(errno)); break; } }
		if (k < (int)(sizeof when / sizeof *when) && t >= (uint64_t)when[k] * 1000000u) state(t), log_save(), k++;
		if (cpu.wfi) { /* it waits: so do we, till its timer or a finger */
			uint64_t w = cpu.due == ~0ull ? 20000 : cpu.due > t ? cpu.due - t : 0; struct timeval tv = {0, 0}; fd_set f;
			if (w > 20000) w = 20000;
			FD_ZERO(&f); FD_SET(in, &f); tv.tv_usec = (int)w;
			if (w) (void)select(in + 1, &f, NULL, NULL, &tv);
		}
	}
	snd_end(); state(now());
	{ char q[200]; snd_say(q, sizeof q); say("its keys: %s\nthe end: %s\n", q, cpu.off == 1 ? "it switched itself off" : quit ? "stopped" : "back to iOS 4"); }
	term_text("\r\n\033[0m\033[1;37mSaved. Back to iOS 4...\033[0m"); (void)show(pic);
	if (disk >= 0) (void)fsync(disk), close(disk);
	log_save(); usleep(900000);
	return 0;
}

/* one that can't start gives no words; its speed: how many jumps a second while it's busy */
static int try(char **argv) {
	const char *bad; uint64_t end = (uint64_t)atoi(argv[4]) * 1000000u, us = 0, busy = 0, t; int typed = 0, ok = 0;
	quiet = 1; memset(tail, ' ', sizeof tail - 1);
	if ((bad = start(argv[2], argv[3]))) return printf("FAILED: %s\n", bad), 1;
	printf("linuxbox %s: starting Linux\n", LINUXBOX_VERSION), fflush(stdout);
	while ((us = now()) < end && !cpu.off) {
		cpu_run(&cpu, 3000); t = now(); if (cpu.wfi) usleep(2000); else busy += t - us;
		if (!typed && strstr(tail, "\033[0m # ")) { const char *q = "echo sum $((6*7)); uname -sr; sync; poweroff -f\n"; printf("%u ms: its prompt\n", (unsigned)(us / 1000)); typed = 1; while (*q) line(*q++); }
		if (typed && !ok && strstr(tail, "sum 42")) ok = 1, printf("%u ms: it works: 6 times 7 is 42\n", (unsigned)(us / 1000));
	}
	printf("%u million jumps, %u thousand a second; %s\n%s\n", (unsigned)(cpu.jumps / 1000000), (unsigned)(busy ? cpu.jumps * 1000 / busy : 0), cpu.off == 1 ? "switched off" : "still on", ok && cpu.off == 1 ? "LINUX WORKS" : "FAILED: Linux didn't start");
	if (!ok) printf("its last words: %s\n", tail);
	close(disk);
	return !ok;
}

int main(int argc, char **argv) {
	char d[1100], p[1100]; const char *bad;
	if ((argc == 7 || argc == 8) && !strcmp(argv[1], "run")) return run(argv);
	if (argc == 5 && !strcmp(argv[1], "try")) return try(argv);
	if (argc != 4 || strcmp(argv[1], "make")) return printf("linuxbox run <folder> <system> <picture> <pipe> <log> [desk] | make <folder> <system> | try <folder> <system> <seconds>\n"), 2;
	snprintf(d, sizeof d, "%s/home.img", argv[2]), snprintf(p, sizeof p, "%s/home.pack", argv[3]);
	if (!access(d, F_OK)) return printf("its disk: already there\n"), 0;
	if ((bad = make_disk(d, p))) return printf("FAILED: %s (%s)\n", bad, strerror(errno)), 1;
	return printf("its disk: made\n"), 0;
}
