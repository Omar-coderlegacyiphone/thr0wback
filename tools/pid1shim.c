/*
 * pid1.dylib (on iOS 3 as /usr/lib/thr0wback-pid1.dylib) -- lets iOS 3's launchd start iOS 3
 * while iOS 4's launchd stays process 1.
 *
 * The phone's jailbreak needs Apple's iOS 4 launchd to be process 1, so iOS 3's launchd runs as
 * an ordinary process (in a chroot on #5). It decides whether it is the system's launchd by
 * asking getpid() == 1. ios3_boot starts it with this library inserted (DYLD_INSERT_LIBRARIES),
 * and the library:
 *   - says 1 when that launchd asks getpid();
 *   - says 1 when a program it just started asks getppid() (until that program execs);
 *   - in the process lists that launchd reads (sysctl KERN_PROC), shows its children with parent 1,
 *     so it reaps them as process 1 would (it compares their parent with getpid());
 *   - removes DYLD_INSERT_LIBRARIES (and THR0WBACK_T0) from the environment, so no other iOS 3
 *     program gets them.
 * And so that we can see why a program fails (0.1.15). launchd starts a program by copying itself
 * (fork), and the copy becomes the program (posix_spawn with POSIX_SPAWN_SETEXEC). Its output goes
 * through a pipe back to launchd, which hands it to syslogd, and iOS 3's syslogd keeps messages
 * only in memory: 0.1.14 found nothing on #5. So in such a copy, just before it becomes the
 * program, the library
 *   - points the program's stdout and stderr at /private/var/log/thr0wback-out.txt (appending),
 *     after a line "== <s> s: <name>[<pid>] ==" (s: seconds since ios3_boot started, from
 *     THR0WBACK_T0), unless the program has files of its own for them (StandardOutPath ...) or
 *     its stdin is a socket (an inetd-style program talks over stdin and stdout);
 *   - and then adds CFLOG_FORCE_STDERR=1 to its environment: NSLog's messages ("Terminating app
 *     due to uncaught exception ...") go to stderr too, not only to syslogd;
 *   - for syslogd, adds -bsd_out 1: without it iOS 3's syslogd writes no files, whatever
 *     syslog.conf says.
 * 0.1.16: the file is open to every user (ios3_boot makes it so): 0.1.15 found that the programs that
 * run as mobile (SpringBoard ...) couldn't write to it. One line per program (posix_spawnp comes back
 * here through posix_spawn: 0.1.15 named most programs twice). And SpringBoard gets the SpringBoard
 * helper (/usr/lib/thr0wback-sb.dylib, if ios3_boot put it there: it does when it loads in iOS 3) and
 * THR0WBACK_T0: it notes what SpringBoard asks the phone for (0.1.15: SpringBoard stops on "No window
 * server display found").
 * 0.1.21: mediaserverd (sound, video) gets the helper too: it stopped on "unknown hw.model N90AP", and the helper
 * tells it it's on a 3GS. Never CommCenter (the modem), nor any other program.
 * Everything else is the real thing. Calls made from inside this library are not redirected by
 * dyld, so getpid(), posix_spawn() ... here are the real ones.
 */
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <fcntl.h>
#include <spawn.h>
#include <signal.h>
#include <sys/types.h>
#include <sys/stat.h>
#ifndef LINUX_TEST /* a test on a computer: shimtest.c */
#include <sys/sysctl.h>
#include <sys/event.h>
#include <errno.h>
#include <mach/mach.h>
#endif

#ifndef OUT_FILE
#define OUT_FILE "/private/var/log/thr0wback-out.txt"
#endif
#ifndef SB_LIB
#define SB_LIB "/usr/lib/thr0wback-sb.dylib"
#endif

extern char **environ;

/* (0.1.97) iOS 2's loader can't swap functions (its dyld has no __interpose): there this library has getpid() ... of
 * its own, and ios3_boot starts launchd with DYLD_FORCE_FLAT_NAMESPACE=1, so launchd's calls find them first (the
 * way before iOS 3). Then a call in here to getpid() would come back here: the real ones are r_getpid() ... */
#ifdef IOS2
#include <dlfcn.h>
#include <errno.h>
#include <sys/syscall.h>
#ifndef LIBSYSTEM
#define LIBSYSTEM "/usr/lib/libSystem.B.dylib"
#endif
static void *real(const char *name) {
	static void *h;
	if (!h) h = dlopen(LIBSYSTEM, RTLD_LAZY);
	return h ? dlsym(h, name) : NULL;
}
#ifdef IOS1
/* (0.1.141) iOS 1.0: older still. Its libSystem may have no posix_spawn (then its launchd starts programs with execv),
 * so the kernel is asked directly (ios2glue/sys1.s) */
int t0_sys(int n, const void *a, const void *b, const void *c, const void *d, const void *e);
static pid_t r_getpid(void) { return (pid_t)t0_sys(20, 0, 0, 0, 0, 0); }
static pid_t r_getppid(void) { return (pid_t)t0_sys(39, 0, 0, 0, 0, 0); }
static int r_kill(pid_t p, int sig) {
	int r = t0_sys(37, (void *)(long)p, (void *)(long)sig, (void *)1, 0, 0);
	if (r < 0) errno = -r;
	return r < 0 ? -1 : 0;
}
#else
static pid_t r_getpid(void) { return (pid_t)syscall(SYS_getpid); }
static pid_t r_getppid(void) { return (pid_t)syscall(SYS_getppid); }
#endif
#ifndef LINUX_TEST
static int r_sysctl(int *n, u_int l, void *o, size_t *ol, void *nw, size_t nl) {
	static int (*f)(int *, u_int, void *, size_t *, void *, size_t);
	if (!f) f = (int (*)(int *, u_int, void *, size_t *, void *, size_t))real("sysctl");
	if (!f) return errno = ENOSYS, -1;
	return f(n, l, o, ol, nw, nl);
}
#endif
#ifdef IOS1
/* the program at path in place of this one or as a child, as the attributes say. The kernel reads more of them than
 * iOS 1 has (its own 16 bytes are taken): the rest is 0. An error number, or 0 */
static int k_spawn(pid_t *pid, const char *path, const void *at, char *const argv[], char *const envp[]) {
	static unsigned long a[64];
	struct { unsigned long asz; const void *a; unsigned long fsz; const void *f; unsigned long psz; const void *p; } d = {0, NULL, 0, NULL, 0, NULL};
	int r;
	memset(a, 0, sizeof a);
	if (at) memcpy(a, at, 16), d.asz = sizeof a, d.a = a;
	r = t0_sys(244, pid, path, &d, argv, envp);
	return r < 0 ? -r : 0;
}
#endif
typedef int (*spawn_f)(pid_t *, const char *, const posix_spawn_file_actions_t *, const posix_spawnattr_t *, char *const[], char *const[]);
static int r_posix_spawn(pid_t *pid, const char *path, const posix_spawn_file_actions_t *fa, const posix_spawnattr_t *at,
                         char *const argv[], char *const envp[]) {
	static spawn_f f;
#ifdef IOS1
	if (!fa) return k_spawn(pid, path, at ? *(void *const *)at : NULL, argv, envp);
#endif
	if (!f) f = (spawn_f)real("posix_spawn");
	if (!f) return ENOSYS;
	return f(pid, path, fa, at, argv, envp);
}
#ifdef IOS1
/* where the program called file is, into p: as execvp looks. NULL: nowhere */
static const char *find1(const char *file, char *p, size_t sz) {
	static const char *const dirs[] = {"/usr/bin/", "/bin/", "/usr/sbin/", "/sbin/", "/usr/libexec/", NULL};
	int i;
	if (strchr(file, '/')) return file;
	for (i = 0; dirs[i]; i++) {
		size_t d = strlen(dirs[i]), l = strlen(file);
		if (d + l + 1 > sz) break;
		memcpy(p, dirs[i], d), memcpy(p + d, file, l + 1);
		if (!access(p, X_OK)) return p;
	}
	return NULL;
}
#endif
static int r_posix_spawnp(pid_t *pid, const char *file, const posix_spawn_file_actions_t *fa, const posix_spawnattr_t *at,
                          char *const argv[], char *const envp[]) {
	static spawn_f f;
#ifdef IOS1
	char fp[600];
	const char *w = find1(file, fp, sizeof fp);
	if (!fa) return w ? k_spawn(pid, w, at ? *(void *const *)at : NULL, argv, envp) : ENOENT;
#endif
	if (!f) f = (spawn_f)real("posix_spawnp");
	if (!f) return ENOSYS;
	return f(pid, file, fa, at, argv, envp);
}
static int r_execve(const char *path, char *const argv[], char *const envp[]) {
#ifdef IOS1
	int r = t0_sys(59, path, argv, envp, 0, 0);
	if (r < 0) errno = -r;
	return r < 0 ? -1 : r;
#else
	return (int)syscall(SYS_execve, path, argv, envp);
#endif
}
#else
#define r_getpid getpid
#define r_getppid getppid
#define r_sysctl sysctl
#define r_posix_spawn posix_spawn
#define r_posix_spawnp posix_spawnp
#define r_execve execve
#endif

static pid_t me;  /* the real pid of the program this was loaded into */
static time_t t0; /* when ios3_boot started iOS 3, 0 if it didn't say */
#ifdef IOS1
/* (0.1.141) in launchctl: the programs it starts itself need ios3_boot's translator too (iOS 1's loader gets no memory
 * without it). There it is only that: launchctl's numbers are its real ones */
static int kid = 1; /* (0.1.143) only THR0WBACK_BOSS=1 (the real start) makes it process 1: 0.1.142's check of launchd ran
                     * all of iOS 1's start beside iOS 4 and the phone restarted */
#define KID_FILE "/Thr0wback/kid.txt" /* ios3_boot makes it when launchctl runs with the helper in it */
#else
#define kid 0
#endif

#ifdef IOS1
static void note1(const char *what, const char *name, int e);
#endif
static pid_t t_getpid(void) {
	pid_t p = r_getpid();
#ifdef IOS1
	static int said;
	if (p == me && !kid && !said) said = 1, note1("asked its number, told 1", NULL, 0);
#endif
	return p == me && !kid ? 1 : p;
}

static pid_t t_getppid(void) {
	pid_t p = r_getppid();
	return p == me && !kid && r_getpid() != me ? 1 : p;
}

#ifndef LINUX_TEST
static int t_sysctl(int *name, u_int namelen, void *oldp, size_t *oldlenp, void *newp, size_t newlen) {
	int r = r_sysctl(name, namelen, oldp, oldlenp, newp, newlen);
	if (r == 0 && !kid && namelen >= 3 && name[0] == CTL_KERN && name[1] == KERN_PROC && oldp && oldlenp && r_getpid() == me) {
		struct kinfo_proc *k = oldp;
		size_t left = *oldlenp;
		for (; left >= sizeof *k; left -= sizeof *k, k++)
			if (k->kp_eproc.e_ppid == me) k->kp_eproc.e_ppid = 1;
	}
	return r;
}
#endif

/* ---------- the programs' output ---------- */

/* v in decimal at p. No division: armv7 has no divide instruction, and the helper for it may not be in iOS 3 */
static char *put_num(char *p, unsigned long v) {
	static const unsigned long pw[] = {1000000000ul, 100000000ul, 10000000ul, 1000000ul, 100000ul,
	                                   10000ul,      1000ul,      100ul,      10ul,      1ul};
	int i, any = 0;
	for (i = 0; i < 10; i++) {
		char d = '0';
		while (v >= pw[i]) v -= pw[i], d++;
		if (d != '0' || any || i == 9) *p++ = d, any = 1;
	}
	return p;
}

static const char *base(const char *path) {
	const char *b = path ? strrchr(path, '/') : NULL;
	return b ? b + 1 : path ? path : "?";
}

#if defined(IOS2) && !defined(IOS1) && !defined(LINUX_TEST) /* (0.1.157) iOS 2's too: when it's asked to restart the phone */
#define t0_sys(n, a, b, c, d, e) syscall(n, a, b, c, d, e)
#define NOTE2 1
static int kids; /* (0.1.158) */
#endif
#if defined(IOS1) || defined(NOTE2)
/* (0.1.141) a line in OUT_FILE from launchd or a copy of it. (0.1.143) all by the kernel's own calls (it's used before
 * libSystem is ready), and on the disk at once: the phone can restart right after */
static void note1(const char *what, const char *name, int e) {
	char b[300], *p = b;
	size_t l = strlen(what);
	int fd = t0_sys(5, OUT_FILE, (void *)(long)(O_WRONLY | O_APPEND | O_CREAT | O_NOCTTY), (void *)0666, 0, 0);
	if (fd < 0) return;
	memcpy(p, "-- helper: ", 11), p += 11;
	memcpy(p, what, l), p += l;
	if (name) {
		*p++ = ' ';
		if ((l = strlen(name)) > 150) l = 150;
		memcpy(p, name, l), p += l;
	}
	if (e) memcpy(p, ": number ", 9), p = put_num(p + 9, (unsigned long)e);
	*p++ = '\n';
	(void)t0_sys(4, (void *)(long)fd, b, (void *)(long)(p - b), 0, 0);
	(void)t0_sys(95, (void *)(long)fd, 0, 0, 0, 0);
	(void)t0_sys(6, (void *)(long)fd, 0, 0, 0, 0);
}
#endif
#ifdef IOS1
/* never started: the modem's programs, and the ones that erase */
static int never1(const char *path) {
	static const char *const no[] = {"CommCenter", "bbupdater", "obliteration", "reboot", "halt", "shutdown",
	                                 "BTServer", "crashreporterd", NULL}; /* (0.1.144) these two: they start others without the translator */
	const char *b = base(path);
	int i;
	for (i = 0; no[i]; i++)
		if (!strcmp(b, no[i])) {
			note1("never started here:", b, 0);
			return 1;
		}
	note1("starts", path, 0);
	return 0;
}
static void never(const char *path) {
	if (never1(path)) _exit(0);
}
#else
#define never(path) ((void)0)
#endif

/* in a copy of launchd about to become the program at path: its stdout and stderr go to OUT_FILE, after a
 * line that names it. Not when the program has files of its own for them, nor when its stdin is a socket.
 * 1 if they go there */
static int out_to_file(const char *path) {
	struct stat o, s;
	int fd, n, t, used = 0;
	if (fstat(0, &s) == 0 && S_ISSOCK(s.st_mode)) return 0;
	if ((fd = open(OUT_FILE, O_WRONLY | O_APPEND | O_CREAT | O_NOCTTY, 0666)) < 0) return 0;
	(void)fchmod(fd, 0666); /* if this made it: for the programs that run as mobile too */
	if (fd < 3) { /* 0, 1 or 2 wasn't open: keep the file above them */
		t = fcntl(fd, F_DUPFD, 3);
		close(fd);
		if ((fd = t) < 0) return 0;
	}
	if (fstat(fd, &o) == 0) {
		for (n = 1, t = 0; n <= 2; n++)
			if (fstat(n, &s) == 0 && s.st_dev == o.st_dev && s.st_ino == o.st_ino) t++;
		if (t == 2) { /* already there, line and all: posix_spawnp came back through posix_spawn */
			close(fd);
			return 1;
		}
		for (n = 1; n <= 2; n++) {
			if (fstat(n, &s) == 0 && S_ISREG(s.st_mode) && (s.st_dev != o.st_dev || s.st_ino != o.st_ino)) continue;
			if (dup2(fd, n) == n) used = 1;
		}
	}
	if (used) {
		char line[300], *p = line;
		const char *b = base(path);
		size_t l = strlen(b);
		memcpy(p, "\n== ", 4), p += 4;
		if (t0) {
			time_t now = time(NULL);
			p = put_num(p, now > t0 ? (unsigned long)(now - t0) : 0);
			memcpy(p, " s: ", 4), p += 4;
		}
		if (l > 200) l = 200;
		memcpy(p, b, l), p += l;
		*p++ = '[';
		p = put_num(p, (unsigned long)r_getpid());
		memcpy(p, "] ==\n", 5), p += 5;
		(void)write(fd, line, (size_t)(p - line));
#ifdef NOTE2
		if (t0 && time(NULL) - t0 < 120) (void)t0_sys(95, (void *)(long)fd, 0, 0, 0, 0); /* (0.1.157) on the disk: iOS 2.1's start restarted the phone */
#endif
	}
	close(fd);
	return used;
}

static int has_var(char *const envp[], const char *name) { /* name: with its = */
	size_t l = strlen(name);
	int n;
	for (n = 0; envp[n]; n++)
		if (!strncmp(envp[n], name, l)) return 1;
	return 0;
}

/* the programs that get the helper: SpringBoard (the screen) and mediaserverd (sound, video). Never CommCenter
 * (the modem), nor anything else */
static int gets_helper(const char *path) {
	const char *b = base(path);
	if (!strcmp(b, "CommCenter")) return 0; /* never the modem */
#ifdef IOS1
	return !strcmp(b, "SpringBoard"); /* (0.1.146) its drawing helper (sb1.c), nothing else's */
#endif
	if (!strcmp(b, "SpringBoard") || !strcmp(b, "mediaserverd")) return 1;
#ifndef IOS2
	/* (0.1.131) configd: Wi-Fi. Not again in this start if it stopped in its first 40 s with the helper in it */
	if (!strcmp(b, "configd")) return access("/private/var/log/thr0wback-net.try", F_OK) != 0;
#endif
	return strstr(path, ".app/") != NULL; /* (0.1.60) GUI apps too, but the helper is light in them: it only draws when in front */
}

/* the environment, and in buf (cap entries): CFLOG_FORCE_STDERR=1 if out (NSLog to stderr too); for
 * SpringBoard and mediaserverd the helper and THR0WBACK_T0 (each only if it isn't there yet; THR0WBACK_T0 even if
 * the time isn't known: it tells the helper it was put there by us) */
static char *const *env_for(const char *path, char *const envp[], char **buf, int cap, int out) {
	static char t0s[40];
	char *add[5];
	int n, k, na = 0;
	if (!envp) return envp;
	if (out && !has_var(envp, "CFLOG_FORCE_STDERR=")) add[na++] = (char *)"CFLOG_FORCE_STDERR=1";
	if (gets_helper(path) && access(SB_LIB, R_OK) == 0 && !has_var(envp, "DYLD_INSERT_LIBRARIES=")) {
		add[na++] = (char *)"DYLD_INSERT_LIBRARIES=" SB_LIB;
		if (!has_var(envp, "THR0WBACK_T0=")) {
			memcpy(t0s, "THR0WBACK_T0=", 13);
			*put_num(t0s + 13, (unsigned long)t0) = 0;
			add[na++] = t0s;
		}
	}
#ifdef IOS1
	if (!strcmp(base(path), "launchctl") && !access(KID_FILE, F_OK) && !has_var(envp, "DYLD_INSERT_LIBRARIES=")) {
		add[na++] = (char *)"DYLD_INSERT_LIBRARIES=/usr/lib/thr0wback-pid1.dylib";
		add[na++] = (char *)"DYLD_FORCE_FLAT_NAMESPACE=1";
		add[na++] = (char *)"THR0WBACK_KID=1";
		memcpy(t0s, "THR0WBACK_T0=", 13);
		*put_num(t0s + 13, (unsigned long)t0) = 0;
		add[na++] = t0s;
	}
#endif
	if (!na) return envp;
	for (n = 0; envp[n]; n++)
		;
	if (n + na + 1 > cap) return envp;
	memcpy(buf, envp, (size_t)n * sizeof *buf);
	for (k = 0; k < na; k++) buf[n + k] = add[k];
	buf[n + na] = NULL;
	return buf;
}

/* syslogd's arguments and -bsd_out 1, in buf (cap entries); any other program's as they are */
static char *const *args_for(const char *path, char *const argv[], char **buf, int cap) {
	int n;
	if (!argv || strcmp(base(path), "syslogd")) return argv;
	for (n = 0; argv[n]; n++)
		if (!strcmp(argv[n], "-bsd_out")) return argv;
	if (n + 3 > cap) return argv;
	memcpy(buf, argv, (size_t)n * sizeof *buf);
	buf[n] = (char *)"-bsd_out", buf[n + 1] = (char *)"1", buf[n + 2] = NULL;
	return buf;
}

/* a copy of launchd (made with fork), not launchd itself: what it starts is a program of iOS 3 */
static int in_copy(void) { return r_getpid() != me; }

/* (0.1.103) iOS 2: its programs ask for memory with messages iOS 4's kernel no longer knows; ios3_boot answers them
 * for a program whose task port it has made its own. The copy of launchd starts the program stopped and tells
 * ios3_boot its number first; ios3_boot takes it, then lets it go. Without ios3_boot (or if it says nothing) the
 * program starts as before */
#if defined(IOS2) && !defined(LINUX_TEST)
#define VMX_ADOPT 0x7469
#ifndef POSIX_SPAWN_START_SUSPENDED
#define POSIX_SPAWN_START_SUSPENDED 0x0080
#endif
#ifndef POSIX_SPAWN_SETEXEC
#define POSIX_SPAWN_SETEXEC 0x0040
#endif
static int vmx_ask_for(int pid) {
	mach_port_array_t ports = NULL;
	mach_msg_type_number_t n = 0;
	struct { mach_msg_header_t h; NDR_record_t ndr; int pid; } m;
	if (mach_ports_lookup(mach_task_self(), &ports, &n) || n < 1 || !ports[0]) return -1;
	memset(&m, 0, sizeof m);
	m.h.msgh_bits = MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, 0);
	m.h.msgh_size = sizeof m;
	m.h.msgh_remote_port = ports[0];
	m.h.msgh_id = VMX_ADOPT;
	m.ndr = NDR_record;
	m.pid = pid;
	return mach_msg(&m.h, MACH_SEND_MSG | MACH_SEND_TIMEOUT, sizeof m, 0, MACH_PORT_NULL, 1000, MACH_PORT_NULL) ? -1 : 0;
}
static int vmx_ask(void) { return vmx_ask_for(r_getpid()); }
/* the copy's start in place (SETEXEC): stopped, after telling ios3_boot */
static void vmx_stopped(const posix_spawnattr_t *at) {
	short fl = 0;
#ifdef IOS1
	short *f = at ? *(short *const *)at : NULL; /* (the flags come first in it) */
	if (f && (*f & POSIX_SPAWN_SETEXEC) && !vmx_ask()) *f = (short)(*f | POSIX_SPAWN_START_SUSPENDED);
	(void)fl;
	return;
#endif
	if (!at || posix_spawnattr_getflags(at, &fl) || !(fl & POSIX_SPAWN_SETEXEC)) return;
	if (!vmx_ask()) (void)posix_spawnattr_setflags((posix_spawnattr_t *)at, (short)(fl | POSIX_SPAWN_START_SUSPENDED));
}
static int vmx_execve(const char *path, char *const argv[], char *const envp[]) {
#ifdef IOS1
	short b[32];
	memset(b, 0, sizeof b);
	if (vmx_ask()) return note1("ios3_boot doesn't answer for", path, 0), -1;
	b[0] = POSIX_SPAWN_SETEXEC | POSIX_SPAWN_START_SUSPENDED;
	b[0] = (short)k_spawn(NULL, path, b, argv, envp);
	note1("can't start", path, b[0]);
	return -1;
#else
	posix_spawnattr_t a;
	if (posix_spawnattr_init(&a)) return -1;
	if (posix_spawnattr_setflags(&a, POSIX_SPAWN_SETEXEC) || vmx_ask() ||
	    posix_spawnattr_setflags(&a, POSIX_SPAWN_SETEXEC | POSIX_SPAWN_START_SUSPENDED))
		return -1;
	return r_posix_spawn(NULL, path, NULL, &a, argv, envp); /* (back only if it failed) */
#endif
}
#else
#define vmx_stopped(at) ((void)0)
#endif

static int t_posix_spawn(pid_t *pid, const char *path, const posix_spawn_file_actions_t *fa, const posix_spawnattr_t *at,
                         char *const argv[], char *const envp[]) {
	char *ab[64], *eb[512];
	if (in_copy()) {
		never(path);
		envp = env_for(path, envp, eb, 512, !fa && out_to_file(path));
		argv = args_for(path, argv, ab, 64);
		vmx_stopped(at); /* (0.1.103) */
	}
#ifdef IOS1
	else if (!fa) { /* (0.1.141) a child made in one step: stopped too, then ios3_boot gets its number */
		short b[32];
		pid_t c = 0;
		int e;
		if (never1(path)) return EPERM;
		memset(b, 0, sizeof b);
		if (at && *(void *const *)at) memcpy(b, *(void *const *)at, 16);
		if (!(b[0] & POSIX_SPAWN_SETEXEC)) {
			b[0] = (short)(b[0] | POSIX_SPAWN_START_SUSPENDED);
			if ((e = k_spawn(&c, path, b, argv, envp))) return e;
			if (pid) *pid = c;
			if (vmx_ask_for(c)) (void)r_kill(c, SIGCONT);
			return 0;
		}
	}
#endif
	return r_posix_spawn(pid, path, fa, at, argv, envp);
}

static int t_posix_spawnp(pid_t *pid, const char *file, const posix_spawn_file_actions_t *fa, const posix_spawnattr_t *at,
                          char *const argv[], char *const envp[]) {
	char *ab[64], *eb[512];
	if (in_copy()) {
		never(file);
		envp = env_for(file, envp, eb, 512, !fa && out_to_file(file));
		argv = args_for(file, argv, ab, 64);
		vmx_stopped(at); /* (0.1.103) */
	}
#ifdef IOS1
	else if (!fa) {
		char fp[600];
		const char *w = find1(file, fp, sizeof fp);
		return w ? t_posix_spawn(pid, w, fa, at, argv, envp) : ENOENT;
	}
#endif
	return r_posix_spawnp(pid, file, fa, at, argv, envp);
}

static int t_execve(const char *path, char *const argv[], char *const envp[]) {
	char *ab[64], *eb[512];
	if (in_copy()) {
		never(path);
		envp = env_for(path, envp, eb, 512, out_to_file(path));
		argv = args_for(path, argv, ab, 64);
#if defined(IOS2) && !defined(LINUX_TEST)
		(void)vmx_execve(path, argv, envp); /* (0.1.103) */
#endif
	}
	return r_execve(path, argv, envp);
}


/* ---------- 0.1.85: what keeps iOS 3's launchd busy ---------- */

/* 0.1.84 found launchd using 70-87% of the main chip all the time iOS 3 ran (most of it in the kernel: the crash logs
 * say "100% CPU", most of it system time), so the phone lagged. Its loop waits in kevent() for things to happen
 * and answers Mach messages. In launchd itself (not its copies), this counts its kevent calls (how many came back with
 * nothing, how many failed and why) and the events they gave (which kind, for what: the 12 most seen), and its
 * mach_msg calls; every 15 s it writes a line to LOOP_FILE (40 lines at most), which ios3_boot puts in the report */
#ifndef LOOP_FILE
#define LOOP_FILE "/private/var/log/thr0wback-launchd.txt"
#endif
#if !defined(LINUX_TEST) && !defined(IOS2) /* (iOS 2: not counted) */
static struct {
	unsigned long calls, zero, errs, evs, other, mm, mm_errs;
	int lasterr, mm_last, lines;
	time_t at;
	struct { short filter; unsigned short flags; unsigned long ident, n; } top[12];
	int ntop;
} lp;

static char *put_str(char *p, const char *s) {
	size_t l = strlen(s);
	memcpy(p, s, l);
	return p + l;
}
static char *put_hex(char *p, unsigned long v) {
	int i, any = 0;
	*p++ = '0', *p++ = 'x';
	for (i = 28; i >= 0; i -= 4) {
		int d = (int)((v >> i) & 15);
		if (d || any || !i) *p++ = (char)(d < 10 ? '0' + d : 'a' + d - 10), any = 1;
	}
	return p;
}

static void loop_write(time_t now) {
	char line[1200], *p = line;
	int i, fd;
	if (r_getpid() != me || lp.lines >= 40) return;
	lp.lines++;
	if (t0) p = put_num(p, now > t0 ? (unsigned long)(now - t0) : 0), p = put_str(p, " s: ");
	p = put_str(p, "kevent "), p = put_num(p, lp.calls), p = put_str(p, " calls (");
	p = put_num(p, lp.zero), p = put_str(p, " with nothing, "), p = put_num(p, lp.errs), p = put_str(p, " failed");
	if (lp.errs) p = put_str(p, ", last error "), p = put_num(p, (unsigned long)lp.lasterr);
	p = put_str(p, "), "), p = put_num(p, lp.evs), p = put_str(p, " events");
	for (i = 0; i < lp.ntop && p < line + sizeof line - 120; i++) {
		p = put_str(p, i ? ", " : ": ");
		p = put_str(p, "kind "), *p++ = lp.top[i].filter < 0 ? '-' : '+';
		p = put_num(p, (unsigned long)(lp.top[i].filter < 0 ? -lp.top[i].filter : lp.top[i].filter));
		p = put_str(p, " for "), p = put_num(p, lp.top[i].ident);
		if (lp.top[i].flags & EV_EOF) p = put_str(p, " (ended)");
		if (lp.top[i].flags & EV_ERROR) p = put_str(p, " (error)");
		p = put_str(p, " x"), p = put_num(p, lp.top[i].n);
	}
	if (lp.other) p = put_str(p, ", others x"), p = put_num(p, lp.other);
	p = put_str(p, "; mach_msg "), p = put_num(p, lp.mm), p = put_str(p, " calls, ");
	p = put_num(p, lp.mm_errs), p = put_str(p, " failed");
	if (lp.mm_errs) p = put_str(p, ", last "), p = put_hex(p, (unsigned long)lp.mm_last);
	*p++ = '\n';
	if ((fd = open(LOOP_FILE, O_WRONLY | O_APPEND | O_CREAT | O_NOCTTY, 0644)) >= 0) {
		(void)write(fd, line, (size_t)(p - line));
		close(fd);
	}
	memset(&lp.calls, 0, (size_t)((char *)&lp.lasterr - (char *)&lp.calls));
	lp.ntop = 0, lp.lasterr = 0, lp.mm_last = 0;
}

static void loop_check(void) {
	time_t now;
	if (((lp.calls + lp.mm) & 63) != 0) return;
	now = time(NULL);
	if (!lp.at) lp.at = now;
	if (now - lp.at >= 15) {
		loop_write(now);
		lp.at = now;
	}
}

static int t_kevent(int kq, const struct kevent *ch, int nch, struct kevent *ev, int nev, const struct timespec *to) {
	int r = kevent(kq, ch, nch, ev, nev, to), e = errno, i, j;
	lp.calls++;
	if (r < 0) lp.errs++, lp.lasterr = e;
	else if (r == 0) lp.zero++;
	else
		for (i = 0; i < r && i < nev; i++) {
			unsigned short fl = ev[i].flags & (EV_EOF | EV_ERROR);
			lp.evs++;
			for (j = 0; j < lp.ntop; j++)
				if (lp.top[j].filter == ev[i].filter && lp.top[j].ident == (unsigned long)ev[i].ident && lp.top[j].flags == fl) break;
			if (j < lp.ntop) lp.top[j].n++;
			else if (lp.ntop < 12) {
				lp.top[j].filter = ev[i].filter, lp.top[j].ident = (unsigned long)ev[i].ident, lp.top[j].flags = fl, lp.top[j].n = 1;
				lp.ntop++;
			} else
				lp.other++;
		}
	loop_check();
	errno = e;
	return r;
}

static mach_msg_return_t t_mach_msg(mach_msg_header_t *m, mach_msg_option_t o, mach_msg_size_t ss, mach_msg_size_t rs,
                                    mach_port_name_t rn, mach_msg_timeout_t to, mach_port_name_t nt) {
	mach_msg_return_t r = mach_msg(m, o, ss, rs, rn, to, nt);
	lp.mm++;
	if (r != MACH_MSG_SUCCESS) lp.mm_errs++, lp.mm_last = (int)r;
	loop_check();
	return r;
}
#endif

#ifdef IOS1
/* (0.1.143) iOS 1 runs this before its libSystem is ready (the program's own start does that, after): getenv() may see
 * nothing yet. So the environment is the one the loader gives, changed in place, with no call to libSystem's */
static int is_var(const char *e, const char *name) {
	while (*name) if (*e++ != *name++) return 0;
	return 1;
}
__attribute__((constructor)) static void start(int argc, char **argv, char **envp) {
	int boss = 0, kd = 0, seen = 0;
	char **o;
	me = r_getpid();
	if (argc > 0 && argc < 4096 && argv && envp == argv + argc + 1) {
		for (o = envp; *envp; envp++) {
			const char *e = *envp;
			if (is_var(e, "DYLD_INSERT_LIBRARIES=")) seen = 1;
			else if (is_var(e, "DYLD_FORCE_FLAT_NAMESPACE=")) ;
			else if (is_var(e, "THR0WBACK_T0=")) {
				for (e += 13, t0 = 0; *e >= '0' && *e <= '9'; e++) t0 = t0 * 10 + (*e - '0');
			} else if (is_var(e, "THR0WBACK_BOSS=1")) boss = 1;
			else if (is_var(e, "THR0WBACK_KID=")) kd = 1;
			else *o++ = *envp;
		}
		*o = NULL;
	}
	kid = !(boss && !kd);
	note1(!seen ? "in, but the loader gave it no settings" : kid ? "in, with its real number" : "in, as process 1", NULL, (int)me);
}
#else
__attribute__((constructor)) static void start(void) {
	const char *t = getenv("THR0WBACK_T0");
	me = r_getpid();
	if (t) t0 = (time_t)atol(t);
#ifdef NOTE2
	kids = getenv("THR0WBACK_COPIES") != NULL;
	unsetenv("THR0WBACK_COPIES");
#endif
	unsetenv("DYLD_INSERT_LIBRARIES");
	unsetenv("DYLD_FORCE_FLAT_NAMESPACE"); /* (0.1.97, iOS 2) only launchd itself */
	unsetenv("THR0WBACK_T0");
}
#endif

#ifdef IOS2
/* (0.1.97) iOS 2: launchd's own calls land here (flat namespace, see above) */
pid_t getpid(void) { return t_getpid(); }
pid_t getppid(void) { return t_getppid(); }
#ifndef LINUX_TEST
int sysctl(int *name, u_int namelen, void *oldp, size_t *oldlenp, void *newp, size_t newlen) {
	return t_sysctl(name, namelen, oldp, oldlenp, newp, newlen);
}
#endif
int posix_spawn(pid_t *pid, const char *path, const posix_spawn_file_actions_t *fa, const posix_spawnattr_t *at,
                char *const argv[], char *const envp[]) {
	return t_posix_spawn(pid, path, fa, at, argv, envp);
}
int posix_spawnp(pid_t *pid, const char *file, const posix_spawn_file_actions_t *fa, const posix_spawnattr_t *at,
                 char *const argv[], char *const envp[]) {
	return t_posix_spawnp(pid, file, fa, at, argv, envp);
}
int execve(const char *path, char *const argv[], char *const envp[]) { return t_execve(path, argv, envp); }
#ifdef NOTE2
/* (0.1.158) 2.1's launchd copies itself, and the copy uses the loader before it starts its program. The loader asks for
 * memory the old way, and nobody answered: ios3_boot only knew the copy when it was about to start the program. It got no
 * memory and crashed. So a copy says hello first thing, and gets a task port ios3_boot answers. The loader has the task
 * port's number in a place of its own: the new port takes over the old one's number, so everything in the copy has it.
 * 0: done; else where it stopped */
#define VMX_HELLO 0x7468
typedef kern_return_t (*rename_f)(ipc_space_t, mach_port_name_t, mach_port_name_t);
/* (kids: only iOS 2 before 2.2.1; 2.2.1's copies don't need it) */
static int copy_hello(rename_f ren, void (*again)(void)) {
	mach_port_array_t ports = NULL;
	mach_msg_type_number_t n = 0;
	mach_port_t rp = MACH_PORT_NULL, ours, x = MACH_PORT_NULL, was = mach_task_self();
	mach_port_type_t ty;
	int i;
	struct { mach_msg_header_t h; mach_msg_body_t b; mach_msg_port_descriptor_t p; } q;
	struct { mach_msg_header_t h; mach_msg_body_t b; mach_msg_port_descriptor_t p; mach_msg_trailer_t t; } a;
	if (mach_ports_lookup(was, &ports, &n) || n < 1 || !ports[0]) return 1;
	if (mach_port_allocate(was, MACH_PORT_RIGHT_RECEIVE, &rp)) return 2;
	memset(&q, 0, sizeof q), memset(&a, 0, sizeof a);
	q.h.msgh_bits = MACH_MSGH_BITS(MACH_MSG_TYPE_COPY_SEND, MACH_MSG_TYPE_MAKE_SEND_ONCE) | MACH_MSGH_BITS_COMPLEX;
	q.h.msgh_size = sizeof q, q.h.msgh_remote_port = ports[0], q.h.msgh_local_port = rp, q.h.msgh_id = VMX_HELLO;
	q.b.msgh_descriptor_count = 1;
	q.p.name = was, q.p.disposition = MACH_MSG_TYPE_COPY_SEND, q.p.type = MACH_MSG_PORT_DESCRIPTOR;
	i = mach_msg(&q.h, MACH_SEND_MSG | MACH_RCV_MSG | MACH_SEND_TIMEOUT | MACH_RCV_TIMEOUT, sizeof q, sizeof a, rp, 3000, MACH_PORT_NULL);
	(void)mach_port_mod_refs(was, rp, MACH_PORT_RIGHT_RECEIVE, -1);
	if (i) return 3;
	if (a.h.msgh_id != VMX_HELLO + 100 || !(a.h.msgh_bits & MACH_MSGH_BITS_COMPLEX) || a.b.msgh_descriptor_count != 1 || !(ours = a.p.name)) return 4;
	if (task_set_special_port(was, TASK_KERNEL_PORT, ours)) return 5;
	if (task_get_special_port(was, TASK_KERNEL_PORT, &x) || x != ours) return 6;
	(void)mach_port_deallocate(ours, x);
	/* (from here on the calls go to the new port: ours) */
	for (i = 0; i < 200 && !mach_port_type(ours, was, &ty) && (ty & MACH_PORT_TYPE_SEND); i++)
		if (mach_port_deallocate(ours, was)) break;
	if (ren && !ren(ours, ours, was)) return 0; /* (mach_task_self() is the new port now, here and in the loader) */
	mach_task_self_ = ours;
	if (again) again();
	return again ? 0 : 7;
}
pid_t fork(void) {
	static pid_t (*f)(void);
	static rename_f ren;
	static void (*again)(void);
	static int said;
	pid_t p;
	int e;
	if (!f) { /* (all looked up here, before the copy: the loader works here) */
		f = (pid_t (*)(void))real("fork");
		ren = (rename_f)real("mach_port_rename");
		again = (void (*)(void))real("_dyld_fork_child");
	}
	if (!f) return errno = ENOSYS, -1;
	p = f();
	if (p > 0) said = 1;
	if (p == 0 && kids) {
		if ((e = copy_hello(ren, again))) note1("a copy's hello to ios3_boot stopped at", NULL, e);
		else if (!said) note1("launchd's first copy is known to ios3_boot", NULL, 0);
	}
	return p;
}
/* (0.1.157) iOS 2's launchd too (2.1's start restarted the phone, 2.2.1's doesn't): when it crashes it writes everything to
 * the disk, waits 3 s and restarts the phone; and when it stops itself, the signal goes to its own number, 1: here that's
 * iOS 4's launchd. Neither gets out of here in the first 90 s. After that a restart is the user's (power off) */
int reboot(int how) {
	static int asked;
	if (t0 && time(NULL) - t0 >= 90) return (int)syscall(SYS_reboot, how);
	note1("asked to restart the phone (not done)", NULL, how);
	if (!asked && !in_copy()) asked = 1, __builtin_trap(); /* (ios3_boot sees who asked) */
	_exit(99);
}
int kill(pid_t p, int sig) {
	if (p == 1) note1("a signal to itself", NULL, sig), p = me;
	if (p == -1) {
		note1("a signal to every program (not sent)", NULL, sig);
		return 0;
	}
	return (int)syscall(SYS_kill, p, sig, 1);
}
#endif
#ifdef IOS1
/* (0.1.142) iOS 1's launchd thinks it's process 1, and process 1 restarts the phone when it can't go on, and signals every
 * program there is when it stops. Here that would be iOS 4's phone and iOS 4's programs: never. The first time it stops right
 * there, so ios3_boot sees who asked */
int reboot(int how) {
	static int asked;
	note1("asked to restart the phone (not done)", NULL, how);
	if (!asked) asked = 1, __builtin_trap();
	_exit(99);
}
int kill(pid_t p, int sig) {
	if (p == 0 || (p == 1 && !kid)) p = me; /* (itself) */
	if (p == 1 || p == -1) {
		note1(p == 1 ? "a signal to process 1 (not sent)" : "a signal to every program (not sent)", NULL, sig);
		return 0;
	}
	return r_kill(p, sig);
}
int killpg(pid_t g, int sig) {
	if (g <= 1) return kill(g == 1 ? 1 : 0, sig);
	return r_kill(-g, sig);
}
/* (0.1.141) libSystem's own execv and execvp would go past execve() above */
extern char ***_NSGetEnviron(void);
int execv(const char *path, char *const argv[]) { return t_execve(path, argv, *_NSGetEnviron()); }
int execvp(const char *file, char *const argv[]) {
	char p[600];
	const char *w = find1(file, p, sizeof p);
	if (w) return t_execve(w, argv, *_NSGetEnviron());
	errno = ENOENT;
	return -1;
}
#endif
#elif !defined(LINUX_TEST)
typedef struct {
	const void *replacement, *replacee;
} interpose_t;

__attribute__((used, section("__DATA,__interpose"))) static const interpose_t interposers[] = {
	{(const void *)t_getpid, (const void *)getpid},
	{(const void *)t_getppid, (const void *)getppid},
	{(const void *)t_sysctl, (const void *)sysctl},
	{(const void *)t_posix_spawn, (const void *)posix_spawn},
	{(const void *)t_posix_spawnp, (const void *)posix_spawnp},
	{(const void *)t_execve, (const void *)execve},
	{(const void *)t_kevent, (const void *)kevent},     /* (0.1.85) */
	{(const void *)t_mach_msg, (const void *)mach_msg}, /* (0.1.85) */
};
#endif
