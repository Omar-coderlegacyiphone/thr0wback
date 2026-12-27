/* gcc -Wall -Wextra -fsanitize=address,undefined test.c -o t && ./t */
#include "rewrite.h"
static int ok, bad;
static void R(const char *u, const char *want) {
	char o[400] = "";
	int r = tb_rewrite(u, TB_SERVER, o, sizeof o);
	if (want ? r && !strcmp(o, want) : !r) ok++; else bad++, printf("BAD %s -> %d %s\n", u, r, o);
	if (r) { char q[400]; if (tb_rewrite(o, TB_SERVER, q, sizeof q)) bad++, printf("BAD twice %s\n", q); else ok++; }
}
static void L(const char *u, int w) { if (tb_login(u) == w) ok++; else bad++, printf("BAD login %s %d\n", u, tb_login(u)); }
static void S(const char *i, const char *w) { char o[60]; int r = tb_server(i, o, sizeof o); if (w ? r && !strcmp(o, w) : !r) ok++; else bad++, printf("BAD server %s %s\n", i, o); }
int main(void) {
	R("http://gdata.youtube.com/feeds/api/standardfeeds/US/recently_featured?max-results=20", TB_SERVER "/feeds/api/standardfeeds/US/recently_featured?max-results=20");
	R("https://gdata.youtube.com/feeds/api/videos?q=cats%20&start-index=1", TB_SERVER "/feeds/api/videos?q=cats%20&start-index=1");
	R("HTTP://GData.YouTube.com:80/x", TB_SERVER "/x"); R("https://gdata.youtube.com:443/x", TB_SERVER "/x"); R("http://gdata.youtube.com", TB_SERVER);
	R("https://i.ytimg.com/vi/abc/default.jpg", "http://i.ytimg.com/vi/abc/default.jpg"); R("http://i.ytimg.com/vi/abc/default.jpg", NULL);
	R("https://tuberepair.uptimetrackers.com/getvideo/abc", TB_SERVER "/getvideo/abc"); R(TB_SERVER "/getvideo/abc", NULL);
	R("http://gdata.youtube.com.evil.com/x", NULL); R("http://gdata.youtube.com:8080/x", NULL); R("http://a.com/?u=http://gdata.youtube.com/", NULL); R("", NULL); R("gdata.youtube.com/x", NULL); R("file:///var/x", NULL);
	R("https://www.google.com/accounts/ClientLogin", NULL); /* a Google password: never to another server */
	R("https://www.google.com/youtube/accounts/applelogin1", NULL); R("https://www.google.com/search?q=a", NULL);
	{ char big[900]; memset(big, 'a', 899); big[899] = 0; memcpy(big, "http://gdata.youtube.com/", 25); R(big, NULL); memcpy(big, "https://i.ytimg.com/aaaaa", 25); R(big, NULL); }
	L("https://www.google.com/youtube/accounts/applelogin1", 1); L("https://www.google.com/youtube/accounts/applelogin2?x=1", 2); L("https://www.google.com/youtube/accounts/registerDevice", 3);
	L("https://www.google.com/youtube/accounts/applelogin12", 0); L("https://www.google.com/accounts/ClientLogin", 0); L("http://evil.com/youtube/accounts/applelogin1", 0);
	S("tuberepair.uptimetrackers.com", TB_SERVER); S(" http://192.168.1.5:4000/ ", "http://192.168.1.5:4000"); S("https://a.b/360/", "https://a.b/360"); S("", NULL); S("http://", NULL); S("a b", NULL);
	S("aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa", NULL);
	printf("ok %d bad %d\n", ok, bad); return bad;
}
