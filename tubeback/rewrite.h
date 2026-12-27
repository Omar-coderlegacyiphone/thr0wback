/* TubeBack: where the old YouTube app's addresses go now. Plain C, so it can be tested on a computer (test.c). */
#include <stdio.h>
#include <string.h>
#include <strings.h>

#define TB_SERVER "http://tuberepair.uptimetrackers.com" /* kevinf100's free TubeRepair server */

/* the text after "http(s)://<host>" (and :80, :443), or NULL if u is at another host */
static const char *tb_at(const char *u, const char *host) {
	size_t n = strlen(host);
	if (!strncasecmp(u, "http://", 7)) u += 7;
	else if (!strncasecmp(u, "https://", 8)) u += 8;
	else return NULL;
	if (strncasecmp(u, host, n)) return NULL;
	u += n;
	if (!strncmp(u, ":80", 3) && (!u[3] || u[3] == '/')) u += 3;
	else if (!strncmp(u, ":443", 4) && (!u[4] || u[4] == '/')) u += 4;
	return !*u || *u == '/' || *u == '?' ? u : NULL;
}
/* the old app's "is this a real phone" check: answered on the phone, never sent anywhere. 1, 2 or 3 (0: not one) */
static int tb_login(const char *u) {
	const char *p = tb_at(u, "www.google.com");
	size_t n;
	if (!p || strncmp(p, "/youtube/accounts/", 18)) return 0;
	p += 18;
	n = strcspn(p, "/?#");
	if (n == 11 && !strncmp(p, "applelogin1", n)) return 1;
	if (n == 11 && !strncmp(p, "applelogin2", n)) return 2;
	if (n == 14 && !strncmp(p, "registerDevice", n)) return 3;
	return 0;
}
/* a server typed in Settings: spaces and the last "/" off, "http://" in front. 0: not usable */
static int tb_server(const char *in, char *out, size_t sz) {
	size_t n;
	const char *h;
	while (*in == ' ') in++;
	h = !strncasecmp(in, "http://", 7) || !strncasecmp(in, "https://", 8) ? "" : "http://";
	if ((size_t)snprintf(out, sz, "%s%s", h, in) >= sz) return 0;
	for (n = strlen(out); n && (out[n - 1] == '/' || out[n - 1] == ' '); ) out[--n] = 0;
	h = strstr(out, "://");
	return h && h[3] && !strpbrk(out, " \t\r\n\"<>?#");
}
/* 1: out is the new address; 0: u stays as it is */
static int tb_rewrite(const char *u, const char *server, char *out, size_t sz) {
	const char *p;
	if ((p = tb_at(u, "gdata.youtube.com"))) return (size_t)snprintf(out, sz, "%s%s", server, p) < sz;
	if (strncasecmp(u, "https://", 8)) return 0;
	/* iOS 4 is too old for many of today's https servers: small pictures, and the server's own links, without the s */
	if ((p = tb_at(u, "i.ytimg.com")) || (p = tb_at(u, "img.youtube.com")))
		return (size_t)snprintf(out, sz, "http://%.*s", (int)(sz > 9 ? sz - 9 : 0), u + 8) < sz && strlen(u) - 1 < sz;
	if (!strncmp(server, "http://", 7) && (p = tb_at(u, server + 7))) return (size_t)snprintf(out, sz, "%s%s", server, p) < sz;
	return 0;
}
