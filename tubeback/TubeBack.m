/* TubeBack 1.0: iOS 4's own YouTube app asks Google servers that are gone. This sends those questions to a TubeRepair
 * server, which still speaks the old language. Our own code; the server is kevinf100's work (thank you!).
 * Never sent to that server: a Google password (ClientLogin isn't touched) or the app's phone check (answered here). */
#import <UIKit/UIKit.h>
#import <objc/runtime.h>
#include <pthread.h>
#include "rewrite.h"

/* (found by name: which library has these two changed between iOS versions) */
#define BYNAME(c) ((id)objc_getClass(#c))
#define PREFS @"/var/mobile/Library/Preferences/com.thr0wback.tubeback.plist"
#define LOGF "/var/mobile/Library/Logs/TubeBack.txt"

static char server[200] = TB_SERVER;
static pthread_mutex_t lk = PTHREAD_MUTEX_INITIALIZER;

/* a short log: only where a question went, never what was searched (nothing after a "?") */
static void note(const char *w, const char *u) {
	static int n;
	FILE *f;
	pthread_mutex_lock(&lk);
	if (n < 300 && (f = fopen(LOGF, n ? "a" : "w"))) {
		n++;
		fprintf(f, "%s %.*s\n", w, (int)strcspn(u, "?"), u);
		fclose(f);
	}
	pthread_mutex_unlock(&lk);
}
static NSString *fixed(NSString *s) {
	char out[4096];
	const char *u;
	if (![s isKindOfClass:[NSString class]] || !(u = [s UTF8String]) || !tb_rewrite(u, server, out, sizeof out)) return s;
	if (!tb_at(u, "i.ytimg.com")) note("asks", out);
	NSString *r = [NSString stringWithUTF8String:out];
	return r ? r : s;
}

/* ---- the addresses: every way the app can make one ---- */
typedef id (*one_t)(id, SEL, id);
typedef id (*two_t)(id, SEL, id, id);
static one_t o_url, o_init;
static two_t o_url2, o_init2;
static id n_url(id c, SEL s, id str) { return o_url(c, s, fixed(str)); }
static id n_url2(id c, SEL s, id str, id base) { return o_url2(c, s, fixed(str), base); }
static id n_init(id c, SEL s, id str) { return o_init(c, s, fixed(str)); }
static id n_init2(id c, SEL s, id str, id base) { return o_init2(c, s, fixed(str), base); }

static NSURL *fixed_url(NSURL *u) {
	if (![u isKindOfClass:[NSURL class]]) return u;
	NSString *a = [u absoluteString], *b = fixed(a);
	if (a == b) return u;
	NSURL *r = [NSURL URLWithString:b];
	return r ? r : u;
}
typedef id (*req_t)(id, SEL, id, NSURLRequestCachePolicy, NSTimeInterval);
static req_t o_req, o_mreq;
static void (*o_set)(id, SEL, id);
static id n_req(id c, SEL s, id u, NSURLRequestCachePolicy p, NSTimeInterval t) { return o_req(c, s, fixed_url(u), p, t); }
static id n_mreq(id c, SEL s, id u, NSURLRequestCachePolicy p, NSTimeInterval t) { return o_mreq(c, s, fixed_url(u), p, t); }
static void n_set(id c, SEL s, id u) { o_set(c, s, fixed_url(u)); }

/* ---- the app's phone check, answered here ---- */
@interface NSHTTPURLResponse (TubeBackOld)
- (id)initWithURL:(NSURL *)u statusCode:(NSInteger)c headerFields:(NSDictionary *)h requestTime:(double)t;
@end
@interface TubeBackAnswer : NSHTTPURLResponse /* (if this iOS doesn't know the call above) */
@end
@implementation TubeBackAnswer
- (NSInteger)statusCode { return 200; }
@end
@interface TubeBackLogin : NSURLProtocol
@end
@implementation TubeBackLogin
+ (BOOL)canInitWithRequest:(NSURLRequest *)r {
	const char *u = [[[r URL] absoluteString] UTF8String];
	return u && tb_login(u);
}
+ (NSURLRequest *)canonicalRequestForRequest:(NSURLRequest *)r { return r; }
- (void)startLoading {
	static const char *const say[] = { "", "r2=tubeback\nhmackr2=tubeback\n", "Auth=tubeback\n", "DeviceId=tubeback\nDeviceKey=tubeback\n" };
	NSURL *u = [[self request] URL];
	int k = tb_login([[u absoluteString] UTF8String]);
	NSData *d = [BYNAME(NSData) dataWithBytes:say[k] length:strlen(say[k])];
	id a = [NSHTTPURLResponse alloc];
	if ([a respondsToSelector:@selector(initWithURL:statusCode:headerFields:requestTime:)])
		a = [a initWithURL:u statusCode:200 headerFields:[BYNAME(NSDictionary) dictionaryWithObject:@"text/plain" forKey:@"Content-Type"] requestTime:0];
	else [a release], a = [[TubeBackAnswer alloc] initWithURL:u MIMEType:@"text/plain" expectedContentLength:[d length] textEncodingName:@"utf-8"];
	note("phone check, answered here", k == 1 ? "1" : k == 2 ? "2" : "3");
	[[self client] URLProtocol:self didReceiveResponse:a cacheStoragePolicy:NSURLCacheStorageNotAllowed];
	[[self client] URLProtocol:self didLoadData:d];
	[[self client] URLProtocolDidFinishLoading:self];
	[a release];
}
- (void)stopLoading {}
@end
/* (if iOS hands the app a plain response for that answer: it still has a status) */
static NSInteger r_status(id c, SEL s) { (void)c; (void)s; return 200; }
static id r_headers(id c, SEL s) { (void)c; (void)s; return [BYNAME(NSDictionary) dictionary]; }

/* ---- is the server there? Only says something if it isn't ---- */
@interface TubeBackCheck : NSObject
@end
@implementation TubeBackCheck
+ (void)started:(NSNotification *)n { (void)n; [self performSelector:@selector(later) withObject:nil afterDelay:3]; }
+ (void)later { [self performSelectorInBackground:@selector(ask) withObject:nil]; }
+ (void)ask {
	NSAutoreleasePool *p = [NSAutoreleasePool new];
	NSURLResponse *r = nil;
	NSError *e = nil;
	NSURL *u = [NSURL URLWithString:[NSString stringWithFormat:@"%s/", server]];
	NSString *why = nil;
	if (!u) why = @"The server's address isn't right.";
	else {
		[NSURLConnection sendSynchronousRequest:[NSURLRequest requestWithURL:u cachePolicy:NSURLRequestReloadIgnoringLocalCacheData timeoutInterval:25] returningResponse:&r error:&e];
		NSInteger c = [r isKindOfClass:[NSHTTPURLResponse class]] ? [(NSHTTPURLResponse *)r statusCode] : 0;
		if (!r) {
			if ([e code] != NSURLErrorNotConnectedToInternet) why = [NSString stringWithFormat:@"%@ (%ld)", [e localizedDescription], (long)[e code]];
			note("server check: no answer:", [[NSString stringWithFormat:@"%ld", (long)[e code]] UTF8String]);
		} else {
			if (c >= 500) why = [NSString stringWithFormat:@"It answered with error %ld.", (long)c];
			note("server check: answered", [[NSString stringWithFormat:@"%ld", (long)c] UTF8String]);
		}
	}
	if (why) [self performSelectorOnMainThread:@selector(tell:) withObject:why waitUntilDone:NO];
	[p drain];
}
+ (void)tell:(NSString *)why {
	UIAlertView *a = [[UIAlertView alloc] initWithTitle:@"TubeBack" message:[NSString stringWithFormat:@"The video server didn't work:\n%s\n\n%@", server, why] delegate:nil cancelButtonTitle:@"OK" otherButtonTitles:nil];
	[a show];
	[a release];
}
@end

static void hook(Class c, SEL s, void *new, void *old) {
	Method m = class_getInstanceMethod(c, s);
	if (m) *(IMP *)old = method_setImplementation(m, (IMP)new);
	else note("not here:", sel_getName(s));
}
__attribute__((constructor)) static void start(void) {
	NSAutoreleasePool *p = [NSAutoreleasePool new];
	NSString *id_ = [[NSBundle mainBundle] bundleIdentifier];
	if ([id_ isEqualToString:@"com.apple.youtube"]) {
		id s = [[BYNAME(NSDictionary) dictionaryWithContentsOfFile:PREFS] objectForKey:@"server"];
		char t[sizeof server];
		if ([s isKindOfClass:[NSString class]] && [s length] && tb_server([s UTF8String], t, sizeof t)) strcpy(server, t);
		note("TubeBack 1.0, server:", server);
		Class u = [NSURL class], uc = object_getClass(u), q = [NSURLRequest class], mq = [NSMutableURLRequest class], r = [NSURLResponse class];
		SEL rs = @selector(initWithURL:cachePolicy:timeoutInterval:);
		Method a = class_getInstanceMethod(q, rs), b = class_getInstanceMethod(mq, rs);
		hook(uc, @selector(URLWithString:), n_url, &o_url);
		hook(uc, @selector(URLWithString:relativeToURL:), n_url2, &o_url2);
		hook(u, @selector(initWithString:), n_init, &o_init);
		hook(u, @selector(initWithString:relativeToURL:), n_init2, &o_init2);
		hook(q, rs, n_req, &o_req);
		if (a != b) hook(mq, rs, n_mreq, &o_mreq);
		hook(mq, @selector(setURL:), n_set, &o_set);
		class_addMethod(r, @selector(statusCode), (IMP)r_status, "i@:");
		class_addMethod(r, @selector(allHeaderFields), (IMP)r_headers, "@@:");
		[NSURLProtocol registerClass:[TubeBackLogin class]];
		[[NSNotificationCenter defaultCenter] addObserver:[TubeBackCheck class] selector:@selector(started:) name:UIApplicationDidFinishLaunchingNotification object:nil];
	}
	[p drain];
}
