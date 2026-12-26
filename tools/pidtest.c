/*
 * pidtest (on iOS 3 as /usr/libexec/thr0wback-pidtest) -- ios3_boot runs it in iOS 3 (chroot on
 * #5, iOS 3's own dyld and libraries) with pid1.dylib inserted, the same way it starts iOS 3's
 * launchd. It checks the library does all it should and prints
 *   pid 1 ppid 1 list 1 env 1 out 1
 * when it does (a 0 for each part that doesn't). Exit status 0 only if all five work (0.1.23: the first four).
 * out (0.1.15): a program started the way launchd starts one (a copy made with fork becomes it,
 * with posix_spawn and POSIX_SPAWN_SETEXEC; here this test again, as "pidtest say") has its output
 * in /private/var/log/thr0wback-out.txt, after the line that names it, and CFLOG_FORCE_STDERR=1.
 * Then (0.1.16) one more line: can iOS 3's dyld load the SpringBoard helper (sb.dylib, with the libraries
 * it needs)? "sb ok", "sb no: <why>", or "sb none" if it isn't on #5. ios3_boot uses it only if ok.
 * 0.1.23: out looks only at what the test program added to the file. 0.1.22 read the file's last 64 KB as
 * text, and the phone's last crash had left zero bytes in it, which hid the rest ("out 0"). When out is 0,
 * one more line says why: "out: <why>". out is only about seeing the programs' output, so the exit status
 * is 0 when pid, ppid, list and env work, and ios3_boot then starts iOS 3 even if out is 0 (it says so).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <spawn.h>
#include <dlfcn.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <sys/sysctl.h>
#include <sys/syscall.h>

#define ME       "/usr/libexec/thr0wback-pidtest"
#define OUT_FILE "/private/var/log/thr0wback-out.txt"
#define SB_LIB   "/usr/lib/thr0wback-sb.dylib"

extern char **environ;

static char out_why[240]; /* when out is 0: why */

/* 1 if the string w is in the n bytes at h (zero bytes and all) */
static int has(const char *h, size_t n, const char *w) {
	size_t l = strlen(w), i;
	for (i = 0; i + l <= n; i++)
		if (h[i] == w[0] && !memcmp(h + i, w, l)) return 1;
	return 0;
}

/* the end of the n bytes at h on one line, for out_why: line breaks as |, anything else unprintable as . */
static void shown(char *out, size_t cap, const char *h, size_t n) {
	size_t i = n > cap - 1 ? n - (cap - 1) : 0, o = 0;
	for (; i < n; i++) out[o++] = h[i] == '\n' ? '|' : h[i] >= 32 && h[i] < 127 ? h[i] : '.';
	out[o] = 0;
}

static int out_test(void) {
	static char buf[65536];
	char want[120], got[100];
	int fd, st;
	pid_t c;
	ssize_t n;
	off_t from = -1; /* the file's size before the test program: what it adds comes after */
	struct stat sb;
	if (stat(OUT_FILE, &sb) == 0) from = sb.st_size;
	if ((c = fork()) == 0) {
		char *argv[] = {ME, "say", NULL};
#ifdef IOS1
		static short af[64]; /* (0.1.141: iOS 1 may have no posix_spawnattr_...; the helper's posix_spawn starts it) */
		posix_spawnattr_t a = (posix_spawnattr_t)af;
#else
		posix_spawnattr_t a;
#endif
		int nul = open("/dev/null", O_RDONLY); /* stdin as launchd gives it (a socket would be left alone) */
		if (nul > 0) dup2(nul, 0), close(nul);
#ifdef IOS1
		af[0] = POSIX_SPAWN_SETEXEC;
#else
		if (posix_spawnattr_init(&a) == 0 && posix_spawnattr_setflags(&a, POSIX_SPAWN_SETEXEC) == 0)
#endif
			posix_spawn(NULL, ME, NULL, &a, argv, environ);
		_exit(4);
	}
	if (c < 0) return snprintf(out_why, sizeof out_why, "fork failed"), 0;
	if (waitpid(c, &st, 0) != c) return snprintf(out_why, sizeof out_why, "the test program got lost"), 0;
	if (WIFSIGNALED(st)) return snprintf(out_why, sizeof out_why, "the test program crashed (signal %d)", WTERMSIG(st)), 0;
	if (!WIFEXITED(st) || WEXITSTATUS(st) == 4) return snprintf(out_why, sizeof out_why, "the test program didn't start"), 0;
	if (WEXITSTATUS(st)) return snprintf(out_why, sizeof out_why, "the test program stopped with %d", WEXITSTATUS(st)), 0;
	if ((fd = open(OUT_FILE, O_RDONLY)) < 0) return snprintf(out_why, sizeof out_why, "no output file"), 0;
	if (fstat(fd, &sb)) sb.st_size = 0;
	if (from < 0 || sb.st_size < from) from = 0; /* new, or made smaller: all of it */
	if (sb.st_size - from > (off_t)sizeof buf) from = sb.st_size - (off_t)sizeof buf;
	n = sb.st_size > from ? pread(fd, buf, sizeof buf, from) : 0;
	close(fd);
	if (n <= 0) return snprintf(out_why, sizeof out_why, "nothing was added to the output file (is #5 full?)"), 0;
	snprintf(want, sizeof want, "thr0wback-pidtest[%d] ==\nsaid %d cf 1\n", (int)c, (int)c);
	if (has(buf, (size_t)n, want)) return 1;
	shown(got, sizeof got, buf, (size_t)n);
	snprintf(out_why, sizeof out_why, "the output file got \"%s\"", got);
	return 0;
}

static void sb_test(void) {
	const char *e;
	if (access(SB_LIB, F_OK)) {
		printf("sb none\n");
		return;
	}
	if (dlopen(SB_LIB, RTLD_NOW)) {
		printf("sb ok\n");
		return;
	}
	e = dlerror();
	printf("sb no: %.300s\n", e ? e : "?");
}

#ifdef IOS2
/* (0.1.98) iOS 2 keeps each thread's pointer in r9. "pidtest r9": r9 when main starts, after the first calls
 * (which go through iOS 2's loader to be bound, unless DYLD_BIND_AT_LAUNCH), and whether a Mach memory call and
 * malloc work. Written with write() only, nothing that allocates */
#include <mach/mach.h>
#include <pthread.h>
static unsigned long get_r9(void) {
	unsigned long v;
	__asm__ volatile("mov %0, r9" : "=r"(v));
	return v;
}
static char *hx(char *p, const char *k, unsigned long v) {
	int i;
	while (*k) *p++ = *k++;
	*p++ = '0', *p++ = 'x';
	for (i = 28; i >= 0; i -= 4) *p++ = "0123456789abcdef"[(v >> i) & 15];
	*p++ = ' ';
	return p;
}
static int r9_test(void) {
	char b[300], *p = b;
	unsigned long a = get_r9(), self, c, e, f;
	vm_address_t addr = 0;
	kern_return_t kr;
	void *m;
	self = (unsigned long)pthread_self(); /* the first call into libSystem */
	c = get_r9();
	(void)getppid(); /* another */
	e = get_r9();
	kr = vm_allocate(mach_task_self(), &addr, 4096, VM_FLAGS_ANYWHERE);
	f = get_r9();
	m = malloc(100);
	p = hx(p, "r9 start=", a), p = hx(p, "self=", self), p = hx(p, "after=", c), p = hx(p, "after2=", e);
	p = hx(p, "vm=", (unsigned long)kr), p = hx(p, "after3=", f);
	p = hx(p, "malloc=", (unsigned long)(m != NULL));
	*p++ = '\n';
	(void)write(1, b, (size_t)(p - b));
	return 0;
}
#endif

#ifdef IOS1 /* (0.1.143) how far it gets */
#define STEP(w) (void)write(1, w "\n", sizeof w)
#else
#define STEP(w) ((void)0)
#endif

int main(int argc, char **argv) {
	int ok_pid, ok_ppid = 0, ok_list = 0, ok_env, ok_out, st, p[2];
	pid_t real = (pid_t)syscall(SYS_getpid), c = -1;
	struct kinfo_proc kp;
	size_t len = sizeof kp;
#ifdef IOS1
	if (!environ) environ = argv + argc + 1; /* (0.1.143) iOS 1's programs set it themselves too */
	{ /* (0.1.141) in place of iOS 1's programs that check, mount or erase disks (the disks here are iOS 4's) */
		const char *b = strrchr(argv[0], '/');
		b = b ? b + 1 : argv[0];
		if (!strncmp(b, "fsck", 4) || !strncmp(b, "newfs", 5) || !strncmp(b, "mount", 5) || !strcmp(b, "reboot") || !strcmp(b, "halt") || !strcmp(b, "shutdown")) {
			(void)write(1, "(not done here: ", 16), (void)write(1, b, strlen(b)), (void)write(1, ")\n", 2);
			return 0;
		}
	}
	{ /* (0.1.141) iOS 1's programs do this first themselves (their crt1.o): without it no Mach call works */
		int (*mi)(void);
		if (argc == 1) STEP("step 1");
		mi = (int (*)(void))dlsym(RTLD_DEFAULT, "mach_init");
		if (argc == 1) STEP("step 2");
		if (mi) (void)mi();
		else printf("no mach_init\n");
		if (argc == 1) STEP("step 3");
	}
#endif
#ifdef IOS2
	if (argc == 2 && !strcmp(argv[1], "r9")) return r9_test();
#endif
	if (argc == 2 && !strcmp(argv[1], "say")) { /* started by out_test: its output should be in the file */
		const char *cf = getenv("CFLOG_FORCE_STDERR");
		printf("said %d cf %d\n", (int)getpid(), cf && !strcmp(cf, "1"));
		return 0;
	}
	ok_pid = getpid() == 1 && real != 1;
	STEP("step 4");
	ok_env = getenv("DYLD_INSERT_LIBRARIES") == NULL;
	STEP("step 5");
	if (pipe(p) == 0) {
		if ((c = fork()) == 0) {
			char b;
			close(p[1]);
			(void)read(p[0], &b, 1); /* wait until the parent has looked at us */
			_exit(getppid() == 1 ? 0 : 3);
		}
		close(p[0]);
		STEP("step 6");
		if (c > 0) {
			int mib[4] = {CTL_KERN, KERN_PROC, KERN_PROC_PID, c};
			if (sysctl(mib, 4, &kp, &len, NULL, 0) == 0 && len == sizeof kp) ok_list = kp.kp_eproc.e_ppid == 1;
		}
		close(p[1]);
		if (c > 0 && waitpid(c, &st, 0) == c) ok_ppid = WIFEXITED(st) && WEXITSTATUS(st) == 0;
	}
	STEP("step 7");
	fflush(stdout);
	ok_out = out_test();
	STEP("step 8");
	printf("pid %d ppid %d list %d env %d out %d\n", ok_pid, ok_ppid, ok_list, ok_env, ok_out);
	if (!ok_out) printf("out: %s\n", out_why);
	fflush(stdout);
	sb_test(); /* last: it loads the libraries it needs into this test */
	fflush(stdout);
	return ok_pid && ok_ppid && ok_list && ok_env ? 0 : 1; /* out: only the output (0.1.23) */
}
