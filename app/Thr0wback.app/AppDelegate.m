#import "AppDelegate.h"
#include "t0run.h"
#include <stdlib.h>
#include <string.h>
#include <dlfcn.h>

/* 1.12: the page asks for ios3_boot's commands with thr0wback: addresses (thr0wback://run?c=go, thr0wback://stop);
 * the app runs them through its helper (thr0wback-run, as root) on another thread and gives the page each line
 * they print (t0.line) and how they ended (t0.done). Only go, web, map and prep; one at a time. 1.13: and the old
 * Thr0wback tool's three parts that only look (tool-info, tool-disk, tool-log). 1.15: and space (ios3_boot space:
 * the wheel's numbers, read only). 1.16: install, erase and status (the Install iOS 3 screen, Delete iOS 3). 1.17: make (iOS 3's space) */

static volatile int t0_stop; /* Stop or Done: ios3_boot web and map stop on a Return */
static int t0_busy;          /* a command is running (main thread only) */

/* a line it printed, to the page, in order (on the main thread) */
static void t0_line(void *ctx, const char *s) {
    static char q[3200];
    AppDelegate *d = (AppDelegate *)ctx;
    NSString *js;
    t0_js_quote(s, q, sizeof q);
    js = [[NSString alloc] initWithFormat:@"window.t0&&t0.line(%s)", q];
    dispatch_async(dispatch_get_main_queue(), ^{
        [d.web stringByEvaluatingJavaScriptFromString:js];
    });
    [js release];
}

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

@implementation AppDelegate

- (BOOL)application:(UIApplication *)application didFinishLaunchingWithOptions:(NSDictionary *)launchOptions {
    self.window = [[UIWindow alloc] initWithFrame:[[UIScreen mainScreen] bounds]];
    self.window.backgroundColor = [UIColor blackColor];

    UIWebView *webView = [[UIWebView alloc] initWithFrame:self.window.bounds];
    webView.autoresizingMask = UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight;
    webView.scalesPageToFit = NO;
    webView.opaque = YES;
    webView.backgroundColor = [UIColor blackColor];
    webView.delegate = self;
    self.web = webView;
    // UIWebView.scrollView is iOS 5+; on iOS 4 the scroller is only reachable as a subview.
    for (UIView *subview in webView.subviews) {
        if ([subview isKindOfClass:[UIScrollView class]]) {
            ((UIScrollView *)subview).scrollEnabled = NO;
            ((UIScrollView *)subview).bounces = NO;
        }
    }

    NSString *path = [[NSBundle mainBundle] pathForResource:@"setup" ofType:@"html"];
    NSURL *url = [NSURL fileURLWithPath:path];
    [webView loadRequest:[NSURLRequest requestWithURL:url]];

    [self.window addSubview:webView];
    [self.window makeKeyAndVisible];
    return YES;
}

- (void)run:(const char *)cmd {
    NSString *helper = [[[NSBundle mainBundle] bundlePath] stringByAppendingPathComponent:@"thr0wback-run"];
    char *h = strdup([helper fileSystemRepresentation]), *c = strdup(cmd);
    const char *in = (!strcmp(cmd, "go") || !strcmp(cmd, "prep") || !strcmp(cmd, "install") || !strcmp(cmd, "erase") ||
                          !strcmp(cmd, "make") || !strcmp(cmd, "move") || !strcmp(cmd, "install2") || !strcmp(cmd, "erase2") || !strcmp(cmd, "make2") ||
                          !strcmp(cmd, "go2") || !strcmp(cmd, "go1") || !strcmp(cmd, "prep2") || !strcmp(cmd, "install1") || !strcmp(cmd, "erase1") || !strcmp(cmd, "installp") || !strcmp(cmd, "erasep") || !strcmp(cmd, "gop") || !strcmp(cmd, "installx") || !strcmp(cmd, "erasex") || !strcmp(cmd, "gox") || !strcmp(cmd, "goxd") || ver_word(cmd))
                         ? "yes\n" : NULL; /* asked in the page first (install: its button) */
    if (!h || !c) {
        free(h), free(c);
        return;
    }
    t0_busy = 1, t0_stop = 0;
    [UIApplication sharedApplication].idleTimerDisabled = YES; /* the report is served while the screen is on */
    dispatch_async(dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^{
        NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
        int code = t0_run(h, c, in, &t0_stop, t0_line, self);
        free(h), free(c);
        dispatch_async(dispatch_get_main_queue(), ^{
            t0_busy = 0;
            [UIApplication sharedApplication].idleTimerDisabled = NO;
            [self.web stringByEvaluatingJavaScriptFromString:[NSString stringWithFormat:@"window.t0&&t0.done(%d)", code]];
        });
        [pool drain];
    });
}

- (BOOL)webView:(UIWebView *)webView shouldStartLoadWithRequest:(NSURLRequest *)request navigationType:(UIWebViewNavigationType)type {
    static const char *const cmds[] = {"go",        "web",       "map",      "prep",    "space", "tool-info",
                                       "tool-disk", "tool-log",  "install",  "erase",   "status", "make", "move", "delay0", "delay3", "delay5", "delay10", "calm0", "calm1", "fast0", "fast1", "vib0", "vib1", "vib2", "vib3", "ipas", "install2", "erase2", "status2", "make2", "go2", "prep2",
                                       "install1", "erase1", "status1", "go1", "installp", "erasep", "statusp", "gop", "installx", "erasex", "statusx", "gox", "goxd", "buzz", NULL}; /* 3.0.9: goxd: Linux with its desktop; 3.0.8: x: Linux; 3.0.3: buzz; 2.61: iOS 1.0, a test; 2.67: go1; 2.98: the iPod */
    NSURL *u = [request URL];
    NSString *scheme = [[u scheme] lowercaseString];
    const char *what, *q;
    int i;
    if (![scheme isEqualToString:@"thr0wback"]) return [scheme isEqualToString:@"file"] || [scheme isEqualToString:@"about"];
    what = [[u host] UTF8String], q = [[u query] UTF8String];
    if (what && !strcmp(what, "stop")) t0_stop = 1;
    else if (what && !strcmp(what, "tock")) { /* 3.0.5: the buzz test: iOS 4's keyboard click, 3 times, played by the app itself (on the screen) */
        static uint32_t sid;
        static int tried;
        void *at = dlopen("/System/Library/Frameworks/AudioToolbox.framework/AudioToolbox", RTLD_NOW);
        int32_t (*mk)(CFURLRef, uint32_t *) = at ? (int32_t (*)(CFURLRef, uint32_t *))dlsym(at, "AudioServicesCreateSystemSoundID") : NULL;
        void (*play)(uint32_t) = at ? (void (*)(uint32_t))dlsym(at, "AudioServicesPlaySystemSound") : NULL;
        if (!tried && mk) {
            CFURLRef u = (CFURLRef)[NSURL fileURLWithPath:@"/System/Library/Audio/UISounds/Tock.caf"];
            tried = 1;
            if (mk(u, &sid)) sid = 0;
        }
        if (sid && play) {
            int k;
            for (k = 0; k < 3; k++) dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)k * 400000000LL), dispatch_get_main_queue(), ^{ play(sid); });
        }
    }
    else if (what && !strcmp(what, "bar") && q && (!strcmp(q, "on=1") || !strcmp(q, "on=0"))) { /* 2.89: iOS's own bar, over the page's top 20 (the OG style) */
        [[UIApplication sharedApplication] setStatusBarStyle:UIStatusBarStyleBlackOpaque animated:NO];
        [[UIApplication sharedApplication] setStatusBarHidden:q[3] == '0' withAnimation:UIStatusBarAnimationFade];
        webView.frame = self.window.bounds; /* (stays under it) */
    }
    else if (what && !strcmp(what, "run") && q && !strncmp(q, "c=", 2) && !t0_busy) {
        for (i = 0; cmds[i] && strcmp(q + 2, cmds[i]); i++)
            ;
        if (cmds[i]) [self run:cmds[i]];
        else if (ipa_word(q + 2) || ver_word(q + 2)) [self run:q + 2]; /* (run: copies it) */
    }
    return NO;
}

@end
