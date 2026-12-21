/*
 * Sanity-checks this device's CCCrypt(AES-128-CBC) against standard,
 * publicly published NIST SP 800-38A test vectors. Nothing here touches
 * the real firmware or its key at all -- this only tests whether the
 * CommonCrypto call itself behaves the way the code assumes, including
 * whether CBC chaining across multiple blocks in a single call works
 * (the real usage decrypts 4096 bytes == 256 blocks in one call, but the
 * first version of this test only ever checked a single isolated block).
 */
#include <stdio.h>
#include <string.h>
#include <CommonCrypto/CommonCryptor.h>

static void hex2bin(const char *hex, unsigned char *out, int n) {
	for (int i = 0; i < n; i++) {
		unsigned int b = 0;
		sscanf(hex + i * 2, "%02x", &b);
		out[i] = (unsigned char)b;
	}
}
static void print_hex(const char *label, const unsigned char *d, int n) {
	printf("%s: ", label);
	for (int i = 0; i < n; i++) printf("%02x", d[i]);
	printf("\n");
}

int main(void) {
	unsigned char key[16], iv[16];
	hex2bin("2b7e151628aed2a6abf7158809cf4f3c", key, 16);
	hex2bin("000102030405060708090a0b0c0d0e0f", iv, 16);

	/* NIST SP 800-38A, AES-128-CBC, all four blocks */
	unsigned char ctext[64], expected_ptext[64], ptext[64];
	hex2bin("7649abac8119b246cee98e9b12e9197d"
	        "5086cb9b507219ee95db113a917678b2"
	        "73bed6b8e3c1743b7116e69e22229516"
	        "3ff1caa1681fac09120eca307586e1a7", ctext, 64);
	hex2bin("6bc1bee22e409f96e93d7e117393172a"
	        "ae2d8a571e03ac9c9eb76fac45af8e51"
	        "30c81c46a35ce411e5fbc1191a0a52ef"
	        "f69f2445df4f9b17ad2b417be66c3710", expected_ptext, 64);

	print_hex("key", key, 16);
	print_hex("iv", iv, 16);

	size_t moved = 0;
	CCCryptorStatus st = CCCrypt(kCCDecrypt, kCCAlgorithmAES128, 0,
	                              key, 16, iv, ctext, 64, ptext, 64, &moved);
	printf("CCCrypt status=%d moved=%zu (one call, all 4 blocks)\n", st, moved);

	int all_ok = 1;
	for (int b = 0; b < 4; b++) {
		int ok = memcmp(ptext + b * 16, expected_ptext + b * 16, 16) == 0;
		printf("block %d: %s\n", b, ok ? "OK" : "WRONG");
		if (!ok) {
			print_hex("  expected", expected_ptext + b * 16, 16);
			print_hex("  actual  ", ptext + b * 16, 16);
			all_ok = 0;
		}
	}

	if (all_ok) {
		printf("MATCH -- all 4 blocks correct, CBC chaining works in one call.\n");
	} else {
		printf("MISMATCH -- see which block(s) failed above.\n");
	}
	return 0;
}
