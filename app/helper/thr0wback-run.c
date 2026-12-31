/*
 * thr0wback-run -- the Thr0wback app's way to start ios3_boot as root (in the app, setuid root).
 *
 * The app runs as mobile and ios3_boot needs root: this saves typing su, the password and the command. It runs
 * only /usr/bin/ios3_boot, and only with one of the commands the app has buttons for (go, web, map, prep). Nothing
 * else comes from whoever started it: a clean environment (THR0WBACK_UPDATED=1: no update from here, Cydia does
 * that), no other open files, root's folder. ios3_boot still asks before it changes anything (the app answers yes
 * only after the slide, or after you tapped yes in the app).
 *
 * 1.13: and the old Thr0wback tool (/usr/bin/thr0wback, its menu), but only its three parts that just look and
 * change nothing: info, disk and log (the app's tool-info, tool-disk, tool-log). Never its test, fetch, list or
 * boot. Only if its file is root's and nobody else can change it (it runs as root).
 * 2.17: and go2, prep2 (starting iOS 2). 2.14: and install2, erase2, status2 and make2 (iOS 2 in its own space, asked in the app).
 * 1.17: and make (iOS 3's space, asked in the app). 1.16: and ios3_boot's install, erase and status (the Install iOS 3 screen and Delete iOS 3: both asked in the app).
 *
 * 1.15: and ios3_boot space (the wheel's numbers: how big the disk and iOS 3's part are; it only reads them).
 */
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#ifndef IOS3_BOOT
#define IOS3_BOOT "/usr/bin/ios3_boot"
#define GPUPROBE "/usr/libexec/thr0wback/gpuprobe" /* 3.0.3: the buzzer and the speaker */
#endif
#ifndef OLD_TOOL
#define OLD_TOOL "/usr/bin/thr0wback"
#endif
#ifndef HOME_DIR
#define HOME_DIR "/var/root"
#endif
#ifndef OLD_TOOL_OWNER
#define OLD_TOOL_OWNER 0 /* root */
#endif

/* 2.79: ipa-<0 to 99>-<3, 2, b or r>: imports file n of the list ipas made */
static int ipa_word(const char *c) {
	int n = 0;
	if (strncmp(c, "ipa-", 4)) return 0;
	for (c += 4; *c >= '0' && *c <= '9' && n < 3; c++) n++;
	return n > 0 && n < 3 && c[0] == '-' && c[1] && strchr("32br", c[1]) && !c[2];
}

/* 2.82: install-<version>: 3 to 5 digits and dots, 1 to 3 first (ios3_boot has the list and says no to others) */
static int ver_word(const char *c) {
	size_t n;
	if (strncmp(c, "install-", 8)) return 0;
	n = strlen(c += 8);
	return n >= 3 && n <= 5 && c[0] >= '1' && c[0] <= '3' && strspn(c, "0123456789.") == n;
}

int main(int argc, char **argv) {
	static const struct {
		const char *name, *prog, *arg;
	} cmds[] = {{"go", IOS3_BOOT, "go"},           {"web", IOS3_BOOT, "web"},           {"map", IOS3_BOOT, "map"},
	            {"prep", IOS3_BOOT, "prep"},       {"tool-info", OLD_TOOL, "info"},     {"tool-disk", OLD_TOOL, "disk"},
	            {"tool-log", OLD_TOOL, "log"},     {"space", IOS3_BOOT, "space"},     {"install", IOS3_BOOT, "install"},
	            {"erase", IOS3_BOOT, "erase"},     {"status", IOS3_BOOT, "status"},   {"make", IOS3_BOOT, "make"},   {"move", IOS3_BOOT, "move"}, /* 2.75 */
	            {"delay0", IOS3_BOOT, "delay0"},   {"delay3", IOS3_BOOT, "delay3"},   {"delay5", IOS3_BOOT, "delay5"}, {"delay10", IOS3_BOOT, "delay10"}, /* 2.78 */
	            {"calm0", IOS3_BOOT, "calm0"},     {"calm1", IOS3_BOOT, "calm1"}, /* 2.90 */
	            {"fast0", IOS3_BOOT, "fast0"},     {"fast1", IOS3_BOOT, "fast1"}, /* 2.91 */
	            {"vib0", IOS3_BOOT, "vib0"},       {"vib1", IOS3_BOOT, "vib1"},   {"vib2", IOS3_BOOT, "vib2"}, {"vib3", IOS3_BOOT, "vib3"}, /* 3.0.7 */
	            {"install2", IOS3_BOOT, "install2"}, {"erase2", IOS3_BOOT, "erase2"}, {"status2", IOS3_BOOT, "status2"}, {"make2", IOS3_BOOT, "make2"},
	            {"go2", IOS3_BOOT, "go2"},         {"prep2", IOS3_BOOT, "prep2"},
	            {"install1", IOS3_BOOT, "install1"}, {"erase1", IOS3_BOOT, "erase1"}, {"status1", IOS3_BOOT, "status1"}, {"go1", IOS3_BOOT, "go1"}, /* 2.61: iOS 1.0, a test; 2.67: go1 */
	            {"installp", IOS3_BOOT, "installp"}, {"erasep", IOS3_BOOT, "erasep"}, {"statusp", IOS3_BOOT, "statusp"}, {"gop", IOS3_BOOT, "gop"}, /* 2.98: the iPod */
	            {"installx", IOS3_BOOT, "installx"}, {"erasex", IOS3_BOOT, "erasex"}, {"statusx", IOS3_BOOT, "statusx"}, {"gox", IOS3_BOOT, "gox"}, {"goxd", IOS3_BOOT, "goxd"}, /* 3.0.8: Linux; 3.0.9: goxd: its desktop */
	            {"buzz", GPUPROBE, "buzz"}, /* 3.0.3: a test of the buzzer and the speaker */
	            {"ipas", IOS3_BOOT, "ipas"}, {"ipa-", IOS3_BOOT, NULL}, {"install-", IOS3_BOOT, NULL}, /* 2.79 (ipa-: ipa_word looks at all of it) */
	            {NULL, NULL, NULL}};
	static char *const env[] = {"PATH=/usr/bin:/bin:/usr/sbin:/sbin", "HOME=" HOME_DIR, "USER=root", "LOGNAME=root",
	                            "SHELL=/bin/sh", "THR0WBACK_UPDATED=1", "THR0WBACK_APP=1", NULL};
	char *args[3];
	struct stat st;
	int i, fd, max, old;
	setvbuf(stdout, NULL, _IONBF, 0);
	if (argc != 2) {
		printf("thr0wback-run: one command: go, web, map, prep, space, install, erase, status, make, move, delay0, delay3, delay5, delay10, calm0, calm1, fast0, fast1, vib0, vib1, vib2, vib3, ipas, ipa-<number>-<3, 2, b or r>, install-<version>, install2, erase2, status2, make2, go2, prep2, install1, erase1, status1, go1, installp, erasep, statusp, gop, installx, erasex, statusx, gox, goxd, buzz, tool-info, tool-disk or "
		       "tool-log\n");
		return 2;
	}
	for (i = 0; cmds[i].name && (cmds[i].arg ? strcmp(argv[1], cmds[i].name) != 0 : !(cmds[i].name[1] == 'p' ? ipa_word(argv[1]) : ver_word(argv[1]))); i++)
		;
	if (!cmds[i].name) {
		printf("thr0wback-run: not a command it runs\n");
		return 2;
	}
	old = !strcmp(cmds[i].prog, OLD_TOOL);
	max = getdtablesize();
	if (max < 0 || max > 4096) max = 4096;
	for (fd = 3; fd < max; fd++) (void)close(fd); /* nothing of the app's goes to a program running as root */
#ifndef TEST
	if (setgid(0) || setuid(0) || geteuid() != 0 || getuid() != 0) {
		printf("The app's helper can't run as root.\nReinstall Thr0wback in Cydia.\n");
		return 126;
	}
#endif
	umask(022);
	if (chdir(HOME_DIR) && chdir("/")) {
		printf("thr0wback-run: no folder to run in\n");
		return 126;
	}
	if (access(cmds[i].prog, X_OK)) {
		if (old) printf("The old Thr0wback tool isn't on this phone.\n");
		else if (!strcmp(cmds[i].prog, GPUPROBE)) printf("The buzz test isn't installed.\nIn Cydia, reinstall Thr0wback.\n"); /* 3.0.3 */
		else printf("ios3_boot isn't installed.\nIn Cydia, reinstall Thr0wback.\n");
		return 127;
	}
	if (old && (stat(cmds[i].prog, &st) || !S_ISREG(st.st_mode) || st.st_uid != OLD_TOOL_OWNER || (st.st_mode & (S_IWGRP | S_IWOTH)))) {
		printf("The old Thr0wback tool's file isn't root's only, so it isn't run as root.\nReinstall it in Cydia.\n");
		return 126;
	}
	signal(SIGPIPE, SIG_IGN); /* if the app is closed, it goes on (what it prints just isn't read) */
	args[0] = (char *)cmds[i].prog, args[1] = cmds[i].arg ? (char *)cmds[i].arg : argv[1], args[2] = NULL;
	execve(cmds[i].prog, args, env);
	if (old) printf("Can't start the old Thr0wback tool: %s\n", strerror(errno));
	else printf("Can't start ios3_boot: %s\n", strerror(errno));
	return 127;
}
