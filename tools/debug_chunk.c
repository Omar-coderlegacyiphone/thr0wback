#include <stdio.h>
#include <string.h>
#include <CommonCrypto/CommonCryptor.h>
#include <CommonCrypto/CommonHMAC.h>

static void convert_hex(const char *str, unsigned char *bytes, int maxlen) {
	int wpos;
	for (wpos = 0; wpos < maxlen; wpos++) {
		unsigned int byte = 0;
		sscanf(str + wpos * 2, "%02x", &byte);
		bytes[wpos] = (unsigned char)byte;
	}
}

static void print_hex(const char *label, const unsigned char *data, int len) {
	printf("%s: ", label);
	for (int i = 0; i < len; i++) printf("%02x", data[i]);
	printf("\n");
}

static void do_chunk(FILE *f, long offset, uint32_t chunk_no,
                      const unsigned char *aes_key, const unsigned char *hmac_key) {
	printf("--- chunk %u (file offset %ld) ---\n", chunk_no, offset);
	fseek(f, offset, SEEK_SET);
	unsigned char ctext[4096];
	size_t got = fread(ctext, 1, 4096, f);
	printf("read %zu bytes\n", got);
	print_hex("ciphertext[0:16]", ctext, 16);

	uint32_t be_chunk_no = __builtin_bswap32(chunk_no);
	print_hex("be_chunk_no bytes", (unsigned char *)&be_chunk_no, 4);

	unsigned char mac[20];
	CCHmac(kCCHmacAlgSHA1, hmac_key, 20, &be_chunk_no, 4, mac);
	print_hex("hmac full (20)", mac, 20);
	print_hex("iv (first 16)", mac, 16);

	unsigned char ptext[4096];
	size_t moved = 0;
	CCCryptorStatus st = CCCrypt(kCCDecrypt, kCCAlgorithmAES128, 0,
	                              aes_key, 16, mac, ctext, 4096, ptext, 4096, &moved);
	printf("CCCrypt status=%d moved=%zu\n", st, moved);
	print_hex("plaintext[0:16]", ptext, 16);
	if (offset == 122880) {
		/* offset 1024 within this chunk is where the HFS+ signature should be */
		print_hex("plaintext[1016:1032] (sig is at 1024)", ptext + 1016, 16);
	}
	printf("\n");
}

int main(int argc, char *argv[]) {
	const char *path = (argc > 1) ? argv[1] : "/private/var/tmp/ios3prep/018-6483-022.dmg";
	const char *key = (argc > 2) ? argv[2] : "9b3fd35bad7d5307d85ce4b38b8e56bd680ef5a72a8f3b615f8d4f16c14bdcf3c3b24c6c";

	if (strlen(key) != 72) {
		fprintf(stderr, "[-] key must be 72 hex chars, got %zu\n", strlen(key));
		return 1;
	}
	unsigned char aes_key[16], hmac_key[20];
	convert_hex(key, aes_key, 16);
	convert_hex(key + 32, hmac_key, 20);
	print_hex("aes_key", aes_key, 16);
	print_hex("hmac_key", hmac_key, 20);
	printf("\n");

	FILE *f = fopen(path, "rb");
	if (!f) { fprintf(stderr, "[-] can't open %s\n", path); return 1; }

	/* dataoffset=122880 is chunk 0 (that's where the HFS+ sig should land);
	   also check chunk 1 right after it, to exercise a non-zero chunk_no */
	do_chunk(f, 122880, 0, aes_key, hmac_key);
	do_chunk(f, 122880 + 4096, 1, aes_key, hmac_key);

	fclose(f);
	return 0;
}
