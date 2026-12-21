#include "t0run.h"
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <spawn.h>
#include <stdio.h>
#include <string.h>
#include <sys/select.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

extern char **environ;

/* an fd in a select() set, without FD_SET: the new SDK's FD_SET needs a function iOS 4 doesn't have */
static void fd_on(int fd, fd_set *set) { ((unsigned char *)set)[fd >> 3] |= (unsigned char)(1u << (fd & 7)); }

/* writes what fits now, never waits (a program that doesn't read its input can't stop the app) */
static void put(int fd, const char *s) {
	size_t n = strlen(s);
	while (n) {
		ssize_t w = write(fd, s, n);
		if (w < 0 && errno == EINTR) continue;
		if (w <= 0) return;
		s += w, n -= (size_t)w;
	}
}

int t0_run(const char *path, const char *arg, const char *input, volatile int *stop, t0_line_f line, void *ctx) {
	int in[2] = {-1, -1}, out[2] = {-1, -1}, st = 0, r, stopped = 0;
	char *argv[3], buf[4096], l[1024], msg[300];
	size_t ll = 0;
	ssize_t n, i;
	pid_t pid;
	posix_spawn_file_actions_t fa;
	signal(SIGPIPE, SIG_IGN); /* its input closed: an error from write, not the end of the app */
	if (pipe(in) || pipe(out)) {
		snprintf(msg, sizeof msg, "Can't start it: %s", strerror(errno));
		line(ctx, msg);
		if (in[0] >= 0) close(in[0]), close(in[1]);
		return -1;
	}
	fcntl(in[1], F_SETFD, FD_CLOEXEC), fcntl(out[0], F_SETFD, FD_CLOEXEC); /* the app's ends: not for it */
	fcntl(in[1], F_SETFL, fcntl(in[1], F_GETFL) | O_NONBLOCK);
	posix_spawn_file_actions_init(&fa);
	posix_spawn_file_actions_adddup2(&fa, in[0], 0);
	posix_spawn_file_actions_adddup2(&fa, out[1], 1);
	posix_spawn_file_actions_adddup2(&fa, out[1], 2);
	posix_spawn_file_actions_addclose(&fa, in[0]);
	posix_spawn_file_actions_addclose(&fa, out[1]);
	argv[0] = (char *)path, argv[1] = (char *)arg, argv[2] = NULL;
	r = posix_spawn(&pid, path, &fa, NULL, argv, environ);
	posix_spawn_file_actions_destroy(&fa);
	close(in[0]), close(out[1]);
	if (r) {
		snprintf(msg, sizeof msg, "Can't start it: %s", strerror(r));
		line(ctx, msg);
		close(in[1]), close(out[0]);
		return -1;
	}
	if (input && *input) put(in[1], input);
	for (;;) {
		fd_set rd;
		struct timeval tv = {0, 250000};
		if (stop && *stop && !stopped) put(in[1], "\n"), stopped = 1;
		memset(&rd, 0, sizeof rd);
		fd_on(out[0], &rd);
		r = select(out[0] + 1, &rd, NULL, NULL, &tv);
		if (r < 0 && errno == EINTR) continue;
		if (r < 0) break;
		if (!r) continue;
		n = read(out[0], buf, sizeof buf);
		if (n < 0 && errno == EINTR) continue;
		if (n <= 0) break; /* everything that could write to it has ended (or closed it) */
		for (i = 0; i < n; i++) {
			char c = buf[i];
			if (c == '\r') continue;
			if (c == '\n' || ll == sizeof l - 1) {
				l[ll] = 0, ll = 0;
				line(ctx, l);
				if (c == '\n') continue;
			}
			l[ll++] = c;
		}
	}
	if (ll) l[ll] = 0, line(ctx, l);
	close(out[0]), close(in[1]);
	while (waitpid(pid, &st, 0) < 0)
		if (errno != EINTR) return -1;
	return WIFEXITED(st) ? WEXITSTATUS(st) : WIFSIGNALED(st) ? 128 + WTERMSIG(st) : -1;
}

size_t t0_js_quote(const char *s, char *out, size_t cap) {
	static const char hex[] = "0123456789abcdef";
	size_t n = 0;
	if (cap < 3) {
		if (cap) out[0] = 0;
		return 0;
	}
	out[n++] = '\'';
	for (; *s; s++) {
		unsigned char c = (unsigned char)*s;
		char e[7];
		size_t k = 0;
		if (c >= 0x80) e[k++] = '?';
		else if (c == '\\' || c == '\'' || c == '"') e[k++] = '\\', e[k++] = (char)c;
		else if (c < 0x20 || c == 0x7f) e[k++] = '\\', e[k++] = 'u', e[k++] = '0', e[k++] = '0', e[k++] = hex[c >> 4], e[k++] = hex[c & 15];
		else e[k++] = (char)c;
		if (n + k + 2 > cap) break; /* room for the closing quote and the end */
		memcpy(out + n, e, k);
		n += k;
	}
	out[n++] = '\'';
	out[n] = 0;
	return n;
}
