// tlsroots: adds Mozilla's certificate list to the phone's trusted certificates (iOS 4 to 9), and takes it out again.
//   tlsroots add      every certificate the phone doesn't have yet goes in the user trust store, the place profiles use
//   tlsroots remove   takes out only the ones "add" put in
// iOS 4's own code can't check elliptic-curve certificates. TLSFix does that itself, with the certificates it finds in the
// profiles folder, so the list goes there as well.
#include <CoreFoundation/CoreFoundation.h>
#include <Security/Security.h>
#include <dlfcn.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define LIST "/usr/libexec/tlsroots/roots.plist"
#define ADDED "/usr/libexec/tlsroots/added.plist"
#define PROFILES "/var/mobile/Library/ConfigurationProfiles"
#define COPY PROFILES "/MozillaRoots.plist"

typedef struct __SecTrustStore *TrustStore;
static TrustStore (*store_for)(uint32_t);
static Boolean (*store_has)(TrustStore, SecCertificateRef);
static OSStatus (*store_set)(TrustStore, SecCertificateRef, CFTypeRef);
static OSStatus (*store_del)(TrustStore, SecCertificateRef);

static CFDataRef read_file(const char *path) {
	FILE *f = fopen(path, "rb");
	CFMutableDataRef d;
	UInt8 b[4096];
	size_t n;
	if (!f) return NULL;
	d = CFDataCreateMutable(NULL, 0);
	while ((n = fread(b, 1, sizeof b, f)) > 0) CFDataAppendBytes(d, b, (CFIndex)n);
	if (ferror(f)) { CFRelease(d); d = NULL; }
	fclose(f);
	return d;
}

// written next to it first, so a full disk never leaves half a file
static int write_file(const char *path, CFDataRef d) {
	char tmp[256];
	FILE *f;
	size_t n = (size_t)CFDataGetLength(d);
	int ok;
	snprintf(tmp, sizeof tmp, "%s.new", path);
	if (!(f = fopen(tmp, "wb"))) return -1;
	ok = fwrite(CFDataGetBytePtr(d), 1, n, f) == n;
	if (fclose(f)) ok = 0;
	if (ok && !chmod(tmp, 0644) && !rename(tmp, path)) return 0;
	unlink(tmp);
	return -1;
}

static CFPropertyListRef read_plist(const char *path, CFTypeID type) {
	CFDataRef d = read_file(path);
	CFPropertyListRef p;
	if (!d) return NULL;
	p = CFPropertyListCreateFromXMLData(NULL, d, kCFPropertyListImmutable, NULL);
	CFRelease(d);
	if (p && CFGetTypeID(p) != type) { CFRelease(p); p = NULL; }
	return p;
}

static TrustStore open_store(void) {
	void *h = dlopen("/System/Library/Frameworks/Security.framework/Security", RTLD_LAZY);
	if (!h) return NULL;
	store_for = (TrustStore (*)(uint32_t))dlsym(h, "SecTrustStoreForDomain");
	store_has = (Boolean (*)(TrustStore, SecCertificateRef))dlsym(h, "SecTrustStoreContains");
	store_set = (OSStatus (*)(TrustStore, SecCertificateRef, CFTypeRef))dlsym(h, "SecTrustStoreSetTrustSettings");
	store_del = (OSStatus (*)(TrustStore, SecCertificateRef))dlsym(h, "SecTrustStoreRemoveCertificate");
	return store_for && store_has && store_set && store_del ? store_for(2 /* the user's */) : NULL;
}

static int copy_for_tlsfix(void) {
	CFDataRef d = read_file(LIST);
	int r;
	if (!d) return -1;
	if (mkdir(PROFILES, 0755) == 0) chown(PROFILES, 501, 501);
	r = write_file(COPY, d);
	if (!r) chown(COPY, 501, 501);
	CFRelease(d);
	return r;
}

static int add(void) {
	CFDictionaryRef list = read_plist(LIST, CFDictionaryGetTypeID());
	CFArrayRef all = list ? CFDictionaryGetValue(list, CFSTR("PayloadContent")) : NULL, before;
	CFMutableArrayRef mine;
	TrustStore ts = open_store();
	int fresh = 0, had = 0, refused = 0, curve = 0, unseen = 0;
	OSStatus last = 0;
	CFIndex i;
	CFDataRef x;

	if (!all || CFGetTypeID(all) != CFArrayGetTypeID()) { puts("TLS Roots: the certificate list can't be read."); return 1; }
	before = read_plist(ADDED, CFArrayGetTypeID());
	mine = before ? CFArrayCreateMutableCopy(NULL, 0, before) : CFArrayCreateMutable(NULL, 0, &kCFTypeArrayCallBacks);
	for (i = 0; ts && i < CFArrayGetCount(all); i++) {
		CFDictionaryRef one = CFArrayGetValueAtIndex(all, i);
		CFDataRef der = CFDictionaryGetValue(one, CFSTR("PayloadContent"));
		SecCertificateRef c;
		OSStatus r;
		// before iOS 5 the phone's own check can't use these: they are only for TLSFix
		if (CFDictionaryContainsKey(one, CFSTR("EllipticCurve")) && kCFCoreFoundationVersionNumber < 675.0) { curve++; continue; }
		if (!(c = SecCertificateCreateWithData(NULL, der))) { refused++; continue; }
		if (store_has(ts, c)) had++;
		else if ((r = store_set(ts, c, NULL))) { refused++; last = r; }
		else { fresh++; CFArrayAppendValue(mine, der); if (!store_has(ts, c)) unseen++; }
		CFRelease(c);
	}
	x = CFPropertyListCreateXMLData(NULL, mine);
	if (!x || write_file(ADDED, x)) puts("TLS Roots: couldn't save what was added.");
	if (!ts) puts("TLS Roots: this iOS didn't open its list of trusted certificates.");
	else printf("TLS Roots: %d added, %d already there, %d refused (%d)\n", fresh, had, refused, (int)last);
	if (unseen) printf("TLS Roots: %d of them don't show up after adding\n", unseen);
	if (curve) printf("TLS Roots: %d newer ones are only for TLSFix\n", curve);
	if (copy_for_tlsfix()) printf("TLS Roots: no copy for TLSFix: %s\n", strerror(errno));
	else puts("TLS Roots: copy for TLSFix is in place");
	return !ts || !(fresh + had);
}

static int del(void) {
	CFArrayRef mine = read_plist(ADDED, CFArrayGetTypeID());
	TrustStore ts = mine ? open_store() : NULL;
	int gone = 0, left = 0;
	CFIndex i;
	for (i = 0; ts && i < CFArrayGetCount(mine); i++) {
		SecCertificateRef c = SecCertificateCreateWithData(NULL, CFArrayGetValueAtIndex(mine, i));
		if (!c) continue;
		store_del(ts, c);
		if (store_has(ts, c)) left++;
		else gone++;
		CFRelease(c);
	}
	unlink(COPY);
	if (ts && !left) unlink(ADDED);
	printf("TLS Roots: %d taken out, %d left\n", gone, left);
	return left != 0;
}

int main(int argc, char **argv) {
	setvbuf(stdout, NULL, _IOLBF, 0);
	if (argc == 2 && !strcmp(argv[1], "add")) return add();
	if (argc == 2 && !strcmp(argv[1], "remove")) return del();
	puts("tlsroots add | remove");
	return 2;
}
