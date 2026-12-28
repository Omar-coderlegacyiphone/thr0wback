// Shared: an app for iOS 3 (in Thr0wback): shows what's in the shared folder, /var/mobile/Media/Shared. The same folder is in
// iOS 4: Thr0wback (ios3_boot 0.1.160) keeps the two the same. Texts, pictures, web pages, PDFs and sounds open in it.
// Only what iOS 3.0 has. No list of names from other apps' classes: everything is looked up when it runs (build.sh).
#import <UIKit/UIKit.h>
#import <AVFoundation/AVFoundation.h>

#define ROOT @"/var/mobile/Media/Shared"

enum { K_TEXT, K_WEB, K_SOUND, K_IPA, K_OTHER };

static int kindOf(NSString *path) {
	NSString *e = [[path pathExtension] lowercaseString];
	if ([[NSArray arrayWithObjects:@"txt", @"text", @"md", @"log", @"csv", @"xml", @"plist", @"json", @"ini", @"conf", @"cfg", @"sh", @"py", @"js",
	      @"css", @"c", @"h", @"m", @"cpp", @"", nil] containsObject:e]) return K_TEXT;
	if ([[NSArray arrayWithObjects:@"png", @"jpg", @"jpeg", @"gif", @"bmp", @"tif", @"tiff", @"htm", @"html", @"pdf", @"doc", @"xls", @"ppt", @"rtf",
	      nil] containsObject:e]) return K_WEB;
	if ([[NSArray arrayWithObjects:@"mp3", @"m4a", @"wav", @"aif", @"aiff", @"caf", @"aac", nil] containsObject:e]) return K_SOUND;
	return [e isEqualToString:@"ipa"] ? K_IPA : K_OTHER;
}
static NSString *sizeOf(unsigned long long n) {
	if (n < 1024) return [NSString stringWithFormat:@"%d bytes", (int)n];
	if (n < 1048576) return [NSString stringWithFormat:@"%d KB", (int)(n / 1024)];
	return [NSString stringWithFormat:@"%d.%d MB", (int)(n / 1048576), (int)(n % 1048576 * 10 / 1048576)];
}

// ---------- one file ----------
@interface T0File : UIViewController {
	NSString *path;
	AVAudioPlayer *player;
	UIButton *button;
}
- (id)initWithPath:(NSString *)p;
@end

@implementation T0File
- (id)initWithPath:(NSString *)p {
	if ((self = [super initWithNibName:nil bundle:nil])) {
		path = [p copy];
		self.title = [p lastPathComponent];
	}
	return self;
}
- (void)say:(NSString *)t {
	CGRect r = CGRectInset(self.view.bounds, 20, 20);
	UILabel *l = [[UILabel alloc] initWithFrame:CGRectMake(r.origin.x, r.origin.y, r.size.width, 160)];
	l.numberOfLines = 0;
	l.textAlignment = 1; // (the middle)
	l.backgroundColor = [UIColor clearColor];
	l.text = t;
	[self.view addSubview:l];
	[l release];
}
- (void)showText {
	NSData *d = [NSData dataWithContentsOfFile:path];
	NSString *t = nil;
	UITextView *v;
	BOOL cut = NO;
	if ([d length] > 200000) d = [d subdataWithRange:NSMakeRange(0, 200000)], cut = YES;
	if (!d) { [self say:@"This file can't be read."]; return; }
	if ([d length] > 1 && (((const unsigned char *)[d bytes])[0] ^ ((const unsigned char *)[d bytes])[1]) == 1 && ((const unsigned char *)[d bytes])[0] >= 0xfe)
		t = [[NSString alloc] initWithData:d encoding:NSUnicodeStringEncoding];
	if (!t) t = [[NSString alloc] initWithData:d encoding:NSUTF8StringEncoding];
	if (!t) t = [[NSString alloc] initWithData:d encoding:NSISOLatin1StringEncoding];
	v = [[UITextView alloc] initWithFrame:self.view.bounds];
	v.autoresizingMask = UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight;
	v.editable = NO;
	v.font = [UIFont systemFontOfSize:16];
	v.text = cut ? [t stringByAppendingString:@"\n\n(Only the first part: the file is long.)"] : t;
	[self.view addSubview:v];
	[v release];
	[t release];
}
- (void)showWeb {
	UIWebView *w = [[UIWebView alloc] initWithFrame:self.view.bounds];
	w.autoresizingMask = UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight;
	w.scalesPageToFit = YES;
	[w loadRequest:[NSURLRequest requestWithURL:[NSURL fileURLWithPath:path]]];
	[self.view addSubview:w];
	[w release];
}
- (void)playOrStop {
	if ([player isPlaying]) [player pause];
	else [player play];
	[button setTitle:[player isPlaying] ? @"Pause" : @"Play" forState:UIControlStateNormal];
}
- (void)showSound {
	player = [[AVAudioPlayer alloc] initWithContentsOfURL:[NSURL fileURLWithPath:path] error:NULL];
	if (!player) { [self say:@"This sound can't be played."]; return; }
	[self say:[path lastPathComponent]];
	button = [[UIButton buttonWithType:UIButtonTypeRoundedRect] retain];
	button.frame = CGRectMake(80, 200, self.view.bounds.size.width - 160, 44);
	[button setTitle:@"Play" forState:UIControlStateNormal];
	[button addTarget:self action:@selector(playOrStop) forControlEvents:UIControlEventTouchUpInside];
	[self.view addSubview:button];
}
- (void)viewDidLoad {
	[super viewDidLoad];
	self.view.backgroundColor = [UIColor whiteColor];
	switch (kindOf(path)) {
	case K_TEXT: [self showText]; break;
	case K_WEB: [self showWeb]; break;
	case K_SOUND: [self showSound]; break;
	case K_IPA: [self say:@"This is an app. To put it in iOS 3, go back to iOS 4 and use Import IPA in Thr0wback."]; break;
	default: [self say:@"Shared can't open this kind of file. It's still here, and in iOS 4."];
	}
}
- (void)viewWillDisappear:(BOOL)a {
	[super viewWillDisappear:a];
	[player stop];
}
- (void)dealloc {
	[player stop];
	[player release];
	[button release];
	[path release];
	[super dealloc];
}
@end

// ---------- a folder ----------
@interface T0List : UITableViewController {
	NSString *path;
	NSMutableArray *names;
}
- (id)initWithPath:(NSString *)p;
@end

@implementation T0List
- (id)initWithPath:(NSString *)p {
	if ((self = [super initWithStyle:UITableViewStylePlain])) {
		path = [p copy];
		names = [[NSMutableArray alloc] init];
		self.title = [p isEqualToString:ROOT] ? @"Shared" : [p lastPathComponent];
	}
	return self;
}
- (void)look {
	NSArray *a = [[[NSFileManager defaultManager] contentsOfDirectoryAtPath:path error:NULL] sortedArrayUsingSelector:@selector(caseInsensitiveCompare:)];
	NSUInteger i;
	[names removeAllObjects];
	for (i = 0; i < [a count]; i++)
		if (![[a objectAtIndex:i] hasPrefix:@"."]) [names addObject:[a objectAtIndex:i]];
	[self.tableView reloadData];
}
- (void)viewDidLoad {
	[super viewDidLoad];
	self.navigationItem.rightBarButtonItem = [[[UIBarButtonItem alloc] initWithBarButtonSystemItem:UIBarButtonSystemItemRefresh target:self
	                                                                                        action:@selector(look)] autorelease];
}
- (void)viewWillAppear:(BOOL)a {
	[super viewWillAppear:a];
	[self look];
}
- (NSInteger)tableView:(UITableView *)t numberOfRowsInSection:(NSInteger)s {
	(void)t, (void)s;
	return [names count] ? (NSInteger)[names count] : 1;
}
- (UITableViewCell *)tableView:(UITableView *)t cellForRowAtIndexPath:(NSIndexPath *)p {
	UITableViewCell *c = [t dequeueReusableCellWithIdentifier:@"f"];
	if (!c) c = [[[UITableViewCell alloc] initWithStyle:UITableViewCellStyleSubtitle reuseIdentifier:@"f"] autorelease];
	if (![names count]) {
		c.textLabel.text = @"Nothing here yet";
		c.detailTextLabel.text = @"In iOS 4, put files in Media/Shared";
		c.accessoryType = UITableViewCellAccessoryNone;
	} else {
		NSString *n = [names objectAtIndex:(NSUInteger)p.row];
		NSDictionary *d = [[NSFileManager defaultManager] attributesOfItemAtPath:[path stringByAppendingPathComponent:n] error:NULL];
		c.textLabel.text = n;
		c.detailTextLabel.text = [[d fileType] isEqualToString:NSFileTypeDirectory] ? @"Folder" : sizeOf([d fileSize]);
		c.accessoryType = UITableViewCellAccessoryDisclosureIndicator;
	}
	return c;
}
- (void)tableView:(UITableView *)t didSelectRowAtIndexPath:(NSIndexPath *)p {
	NSString *f;
	BOOL dir = NO;
	UIViewController *v;
	[t deselectRowAtIndexPath:p animated:NO];
	if ((NSUInteger)p.row >= [names count]) return;
	f = [path stringByAppendingPathComponent:[names objectAtIndex:(NSUInteger)p.row]];
	if (![[NSFileManager defaultManager] fileExistsAtPath:f isDirectory:&dir]) { [self look]; return; }
	v = dir ? (UIViewController *)[[T0List alloc] initWithPath:f] : (UIViewController *)[[T0File alloc] initWithPath:f];
	[self.navigationController pushViewController:v animated:YES];
	[v release];
}
- (void)dealloc {
	[names release];
	[path release];
	[super dealloc];
}
@end

// ---------- the app ----------
@interface T0App : NSObject <UIApplicationDelegate> {
	UIWindow *win;
	UINavigationController *nav;
}
@end

@implementation T0App
- (void)applicationDidFinishLaunching:(UIApplication *)a {
	T0List *l = [[T0List alloc] initWithPath:ROOT];
	(void)a;
	win = [[UIWindow alloc] initWithFrame:[[UIScreen mainScreen] bounds]];
	nav = [[UINavigationController alloc] initWithRootViewController:l];
	[l release];
	[win addSubview:nav.view];
	[win makeKeyAndVisible];
}
- (void)dealloc {
	[nav release];
	[win release];
	[super dealloc];
}
@end

int main(int argc, char **argv) {
	NSAutoreleasePool *p = [[NSAutoreleasePool alloc] init];
	int r = UIApplicationMain(argc, argv, nil, @"T0App");
	[p release];
	return r;
}
