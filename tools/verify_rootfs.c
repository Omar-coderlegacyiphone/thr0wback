#include <stdio.h>
#include <string.h>
#include <CommonCrypto/CommonDigest.h>

int main(int argc, char *argv[]) {
	const char *path = (argc > 1) ? argv[1] : "/private/var/tmp/ios3prep/018-6483-022.dmg";
	const char *expected = "69a0f4ad471e463b56fd760b4fae6f241360730a6c6d5a719850f4d6baa6781d";

	FILE *f = fopen(path, "rb");
	if (!f) {
		printf("[-] can't open %s\n", path);
		return 1;
	}

	CC_SHA256_CTX ctx;
	CC_SHA256_Init(&ctx);
	unsigned char buf[65536];
	size_t n;
	while ((n = fread(buf, 1, sizeof(buf), f)) > 0) {
		CC_SHA256_Update(&ctx, buf, (CC_LONG)n);
	}
	fclose(f);

	unsigned char digest[CC_SHA256_DIGEST_LENGTH];
	CC_SHA256_Final(digest, &ctx);

	char hex[CC_SHA256_DIGEST_LENGTH * 2 + 1];
	for (int i = 0; i < CC_SHA256_DIGEST_LENGTH; i++) sprintf(hex + i * 2, "%02x", digest[i]);

	printf("%s\n", hex);
	if (strcmp(hex, expected) == 0) {
		printf("YES -- matches, file arrived byte-perfect.\n");
	} else {
		printf("NO -- does not match, the file got corrupted somewhere in transfer.\n");
	}
	return 0;
}
