/*
 * decrypt_rootfs -- decrypts an Apple "encrcdsa" v2-header encrypted disk
 * image (the format used for RootFS "User" disk images in iPhone OS 2.x/3.x
 * restore IPSWs), given the already-unwrapped AES+HMAC key as published by
 * community firmware-key pages (e.g. TheAppleWiki / TheiPhoneWiki).
 *
 * This is a focused reimplementation of the well-known "vfdecrypt" tool's
 * -k (key) code path only -- no passphrase/PBKDF2/3DES-unwrap support,
 * since the published key for RootFS images is already the final AES key
 * + HMAC key concatenated as 72 hex characters (32 for the AES-128 key,
 * 40 for the HMAC-SHA1 key), exactly what vfdecrypt's own -k flag expects.
 *
 * Built against CommonCrypto (native on iOS since iPhoneOS 2.0) instead of
 * OpenSSL, so it builds and runs directly on-device with no extra crypto
 * library needed.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <CommonCrypto/CommonCryptor.h>
#include <CommonCrypto/CommonHMAC.h>

#define MD_LENGTH         20
#define CIPHER_KEY_LENGTH 16
#define CIPHER_BLOCKSIZE  16

typedef struct {
	unsigned char sig[8];
	uint32_t version;
	uint32_t enc_iv_size;
	uint32_t unk1, unk2, unk3, unk4, unk5;
	unsigned char uuid[16];
	uint32_t blocksize;
	uint64_t datasize;
	uint64_t dataoffset;
	uint8_t filler1[0x260];
	uint32_t kdf_algorithm;
	uint32_t kdf_prng_algorithm;
	uint32_t kdf_iteration_count;
	uint32_t kdf_salt_len;
	uint8_t  kdf_salt[32];
	uint32_t blob_enc_iv_size;
	uint8_t  blob_enc_iv[32];
	uint32_t blob_enc_key_bits;
	uint32_t blob_enc_algorithm;
	uint32_t blob_enc_padding;
	uint32_t blob_enc_mode;
	uint32_t encrypted_keyblob_size;
	uint8_t  encrypted_keyblob[0x30];
} cencrypted_v2_pwheader;

static uint8_t hmacsha1_key[20];
static uint8_t aes_key[16];

static void convert_hex(const char *str, uint8_t *bytes, int maxlen) {
	int wpos;
	for (wpos = 0; wpos < maxlen; wpos++) {
		unsigned int byte = 0;
		sscanf(str + wpos * 2, "%02x", &byte);
		bytes[wpos] = (uint8_t)byte;
	}
}

static void compute_iv(uint32_t chunk_no, uint8_t *iv) {
	uint8_t mdResult[MD_LENGTH];
	uint32_t be_chunk_no = __builtin_bswap32(chunk_no);
	CCHmac(kCCHmacAlgSHA1, hmacsha1_key, sizeof(hmacsha1_key), &be_chunk_no, sizeof(be_chunk_no), mdResult);
	memcpy(iv, mdResult, CIPHER_BLOCKSIZE);
}

static int decrypt_chunk(const uint8_t *ctext, uint8_t *ptext, uint32_t chunk_no, size_t len) {
	uint8_t iv[CIPHER_BLOCKSIZE];
	size_t moved = 0;
	compute_iv(chunk_no, iv);
	CCCryptorStatus st = CCCrypt(kCCDecrypt, kCCAlgorithmAES128, 0 /* raw CBC, no padding -- fixed-size blocks */,
	                              aes_key, CIPHER_KEY_LENGTH, iv,
	                              ctext, len, ptext, len, &moved);
	return (st == kCCSuccess) ? 0 : -1;
}

int main(int argc, char *argv[]) {
	if (argc != 4) {
		fprintf(stderr, "usage: %s <in.dmg> <out.dmg> <72-hex-char key>\n", argv[0]);
		fprintf(stderr, "  key = 32 hex chars AES-128 key + 40 hex chars HMAC-SHA1 key, concatenated\n");
		return 1;
	}
	const char *inFile = argv[1];
	const char *outFile = argv[2];
	const char *key = argv[3];

	if (strlen(key) != 72) {
		fprintf(stderr, "[-] key must be exactly 72 hex characters, got %zu\n", strlen(key));
		return 1;
	}
	convert_hex(key, aes_key, CIPHER_KEY_LENGTH);
	convert_hex(key + 32, hmacsha1_key, sizeof(hmacsha1_key));

	FILE *in = fopen(inFile, "rb");
	if (!in) {
		fprintf(stderr, "[-] can't open %s\n", inFile);
		return 1;
	}
	FILE *out = fopen(outFile, "wb");
	if (!out) {
		fprintf(stderr, "[-] can't open %s for writing\n", outFile);
		fclose(in);
		return 1;
	}

	char sig[8];
	if (fread(sig, 8, 1, in) != 1 || strncmp(sig, "encrcdsa", 8) != 0) {
		fprintf(stderr, "[-] not a recognized v2 \"encrcdsa\" image\n");
		fclose(in); fclose(out);
		return 1;
	}

	cencrypted_v2_pwheader header;
	fseek(in, 0L, SEEK_SET);
	if (fread(&header, sizeof(header), 1, in) != 1) {
		fprintf(stderr, "[-] couldn't read header\n");
		fclose(in); fclose(out);
		return 1;
	}

	uint32_t blocksize = __builtin_bswap32(header.blocksize);
	uint64_t datasize = __builtin_bswap64(header.datasize);
	uint64_t dataoffset = __builtin_bswap64(header.dataoffset);

	fprintf(stderr, "[i] blocksize=%u datasize=%llu dataoffset=%llu\n",
	        blocksize, (unsigned long long)datasize, (unsigned long long)dataoffset);

	if (blocksize == 0 || blocksize > 1024 * 1024) {
		fprintf(stderr, "[-] implausible blocksize -- wrong key or wrong file?\n");
		fclose(in); fclose(out);
		return 1;
	}

	uint8_t *inbuf = malloc(blocksize);
	uint8_t *outbuf = malloc(blocksize);
	if (!inbuf || !outbuf) {
		fprintf(stderr, "[-] out of memory\n");
		return 1;
	}

	fseek(in, (long)dataoffset, SEEK_SET);

	uint32_t chunk_no = 0;
	uint64_t written = 0;
	while (fread(inbuf, blocksize, 1, in) == 1) {
		if (decrypt_chunk(inbuf, outbuf, chunk_no, blocksize) != 0) {
			fprintf(stderr, "[-] decrypt failed at chunk %u\n", chunk_no);
			fclose(in); fclose(out);
			return 1;
		}
		chunk_no++;

		uint64_t remaining = datasize - written;
		if (remaining < blocksize) {
			fwrite(outbuf, (size_t)remaining, 1, out);
			written = datasize;
			break;
		}
		fwrite(outbuf, blocksize, 1, out);
		written += blocksize;

		if (chunk_no % 2560 == 0) {
			fprintf(stderr, "[i] %llu / %llu bytes\n", (unsigned long long)written, (unsigned long long)datasize);
		}
	}

	fclose(in);
	fclose(out);
	fprintf(stderr, "[+] done: %u chunks, %llu bytes written\n", chunk_no, (unsigned long long)written);
	return 0;
}
