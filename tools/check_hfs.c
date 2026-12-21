/*
 * check_hfs -- is the decrypted iOS 3 RootFS good?
 *
 * Decrypting the firmware's RootFS gives Apple's compressed disk image format (UDIF, normally
 * UDZO: zlib-compressed blocks), not a bare HFS+ volume, so the HFS+ signature only shows up
 * after unpacking. This tool:
 *   1. looks for the UDIF "koly" trailer in the last 512 bytes -- a wrong key or a damaged file
 *      leaves garbage there (a bare HFS+ volume is still accepted, as before);
 *   2. reads the block table from the image's XML plist and unpacks the start of the HFS
 *      partition to find the HFS+ volume header;
 *   3. unpacks every block (zlib checks each one) and compares each partition's CRC32 checksum
 *      stored in the image (CRC of the unpacked data, "ignore" blocks left out, as 7-Zip does).
 * It only reads the file.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <zlib.h>

#define VERSION      "0.1.1"
#define DEFAULT_PATH "/private/var/tmp/ios3prep/decrypted.dmg"
#define MAX_XML      (64u << 20)
#define MAX_BLOCK    (64u << 20)
#define MAX_PARTS    256

/* block types in a "mish" block table */
#define T_ZERO    0x00000000u
#define T_RAW     0x00000001u
#define T_IGNORE  0x00000002u
#define T_ADC     0x80000004u
#define T_ZLIB    0x80000005u
#define T_BZIP2   0x80000006u
#define T_LZFSE   0x80000007u
#define T_LZMA    0x80000008u
#define T_COMMENT 0x7FFFFFFEu
#define T_END     0xFFFFFFFFu

typedef struct {
	unsigned char *mish;      /* decoded block table */
	uint64_t data_offset;     /* added to each block's packed offset */
	uint32_t nblocks;
	uint32_t ck_type, ck_bits, ck_value;
	int hfs_named;            /* the plist names it Apple_HFS / Apple_HFSX */
} part_t;

static int fd = -1;
static uint64_t df_base;      /* koly DataForkOffset */
static unsigned char *inbuf, *outbuf;
static size_t incap, outcap;
static unsigned char zeros[65536];

static uint32_t be32(const unsigned char *p) {
	return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}
static uint64_t be64(const unsigned char *p) { return ((uint64_t)be32(p) << 32) | be32(p + 4); }
static unsigned long long mb(uint64_t bytes) { return (unsigned long long)((bytes + (1u << 19)) >> 20); }

static int read_at(void *buf, size_t len, uint64_t off) {
	unsigned char *p = buf;
	while (len > 0) {
		ssize_t n = pread(fd, p, len, (off_t)off);
		if (n <= 0) return -1;
		p += n;
		len -= (size_t)n;
		off += (uint64_t)n;
	}
	return 0;
}

static int grow(unsigned char **buf, size_t *cap, size_t need) {
	unsigned char *n;
	if (need <= *cap) return 0;
	if (!(n = realloc(*buf, need))) return -1;
	*buf = n;
	*cap = need;
	return 0;
}

static const char *find(const char *s, const char *end, const char *needle) {
	size_t n = strlen(needle);
	for (; s < end && (size_t)(end - s) >= n; s++)
		if (*s == *needle && memcmp(s, needle, n) == 0) return s;
	return NULL;
}

static unsigned char *b64decode(const char *s, const char *end, size_t *len) {
	unsigned char *out = malloc((size_t)(end - s) / 4 * 3 + 3);
	uint32_t acc = 0;
	int bits = 0;
	size_t n = 0;
	if (!out) return NULL;
	for (; s < end; s++) {
		int v;
		if (*s >= 'A' && *s <= 'Z') v = *s - 'A';
		else if (*s >= 'a' && *s <= 'z') v = *s - 'a' + 26;
		else if (*s >= '0' && *s <= '9') v = *s - '0' + 52;
		else if (*s == '+') v = 62;
		else if (*s == '/') v = 63;
		else continue;                   /* whitespace, '=' padding */
		acc = (acc << 6) | (uint32_t)v;
		bits += 6;
		if (bits >= 8) {
			bits -= 8;
			out[n++] = (unsigned char)(acc >> bits);
		}
	}
	*len = n;
	return out;
}

/* The blkx array of the plist: one <dict> per partition, its <data> is a base64 "mish" table. */
static int parse_table(const char *x, size_t xlen, part_t *parts) {
	const char *end = x + xlen, *p = find(x, end, "<key>blkx</key>"), *aend;
	int n = 0;
	if (!p || !(aend = find(p, end, "</array>"))) return 0;
	while (n < MAX_PARTS) {
		const char *d = find(p, aend, "<dict>"), *dend, *ds, *de;
		unsigned char *m;
		size_t len;
		if (!d || !(dend = find(d, aend, "</dict>"))) break;
		p = dend + 7;
		if (!(ds = find(d, dend, "<data>")) || !(de = find(ds, dend, "</data>"))) continue;
		if (!(m = b64decode(ds + 6, de, &len))) continue;
		if (len < 0xCC || memcmp(m, "mish", 4) != 0 || (uint64_t)be32(m + 0xC8) * 40 + 0xCC > len) {
			free(m);
			continue;
		}
		parts[n].mish = m;
		parts[n].data_offset = be64(m + 0x18);
		parts[n].ck_type = be32(m + 0x40);
		parts[n].ck_bits = be32(m + 0x44);
		parts[n].ck_value = be32(m + 0x48);
		parts[n].nblocks = be32(m + 0xC8);
		parts[n].hfs_named = find(d, dend, "Apple_HFS") != NULL;
		n++;
	}
	return n;
}

static const unsigned char *blk(const part_t *pt, uint32_t i) { return pt->mish + 0xCC + 40u * i; }

/* Unpacks block i into outbuf. 0 ok, -1 can't read, -2 bad data, -3 can't test this type, -4 no memory. */
static int unpack(const part_t *pt, uint32_t i, size_t *olen) {
	const unsigned char *b = blk(pt, i);
	uint32_t type = be32(b);
	uint64_t count = be64(b + 16), clen = be64(b + 32);
	uint64_t off = df_base + pt->data_offset + be64(b + 24);
	z_stream z;
	uLong got;
	int r;
	if (type != T_RAW && type != T_ZLIB) return -3;
	if (count > MAX_BLOCK / 512 || clen > MAX_BLOCK) return -3;
	*olen = (size_t)count * 512;
	if (grow(&outbuf, &outcap, *olen + 1)) return -4;
	if (type == T_RAW) {
		if (clen != *olen) return -2;
		return read_at(outbuf, *olen, off) ? -1 : 0;
	}
	if (grow(&inbuf, &incap, (size_t)clen + 1)) return -4;
	if (read_at(inbuf, (size_t)clen, off)) return -1;
	memset(&z, 0, sizeof z);
	if (inflateInit(&z) != Z_OK) return -4;
	z.next_in = inbuf;
	z.avail_in = (uInt)clen;
	z.next_out = outbuf;
	z.avail_out = (uInt)*olen;
	r = inflate(&z, Z_FINISH);
	got = z.total_out;
	inflateEnd(&z);
	return (r == Z_STREAM_END && got == *olen) ? 0 : -2;
}

static int is_hfs(const unsigned char *vh) {
	return vh[0] == 'H' && vh[2] == 0 && ((vh[1] == '+' && vh[3] == 4) || (vh[1] == 'X' && vh[3] == 5));
}

static void print_volume(const unsigned char *vh) {
	uint64_t bs = be32(vh + 40), total = be32(vh + 44), freeb = be32(vh + 48);
	printf("    size %llu MB, %llu MB used\n", mb(total * bs), mb(freeb <= total ? (total - freeb) * bs : 0));
}

/* An HFS+ volume header sits in sector 2 of its partition. */
static int find_hfs(const part_t *pt, unsigned char *vh) {
	uint32_t i;
	for (i = 0; i < pt->nblocks; i++) {
		const unsigned char *b = blk(pt, i);
		uint64_t sec = be64(b + 8), count = be64(b + 16);
		size_t olen;
		if (be32(b) == T_END) break;
		if (be32(b) == T_COMMENT || !(sec <= 2 && 2 < sec + count)) continue;
		if (unpack(pt, i, &olen) != 0) return 0;
		memcpy(vh, outbuf + (2 - sec) * 512, 512);
		return is_hfs(vh);
	}
	return 0;
}

int main(int argc, char *argv[]) {
	static part_t parts[MAX_PARTS];
	const char *path = (argc > 1) ? argv[1] : DEFAULT_PATH;
	const char *name = strrchr(path, '/') ? strrchr(path, '/') + 1 : path;
	unsigned char k[512], vh[512];
	struct stat st;
	uint64_t fsize, xml_off, xml_len, total = 0, done = 0, first_bad = 0;
	unsigned long ok = 0, bad = 0, untested = 0, nzlib = 0, nbzip = 0, nlzfse = 0, nlzma = 0, nadc = 0;
	int nparts = 0, found = 0, pass, i, step = 0, ck_n = 0, ck_bad = 0, nomem = 0;
	char *xml = NULL;

	setvbuf(stdout, NULL, _IONBF, 0);
	printf("check_hfs " VERSION "\n");
	fd = open(path, O_RDONLY);
	if (fd < 0 || fstat(fd, &st) != 0) {
		printf("[-] can't open %s\n", path);
		return 1;
	}
	fsize = (uint64_t)st.st_size;
	printf("File: %s, %llu MB\n", name, mb(fsize));

	/* 1. the disk image trailer */
	if (fsize < 1024 || read_at(k, 512, fsize - 512) != 0 || memcmp(k, "koly", 4) != 0 ||
	    be32(k + 4) != 4 || be32(k + 8) != 512) {
		if (fsize >= 1536 && read_at(vh, 512, 1024) == 0 && is_hfs(vh)) {
			printf("[+] Bare HFS%s volume (not compressed)\n", vh[1] == 'X' ? "X" : "+");
			print_volume(vh);
			printf("RESULT: YES -- real HFS+ volume.\n");
			return 0;
		}
		printf("[-] No Apple disk image marker at the end\n");
		printf("RESULT: NO -- wrong key or damaged file.\n");
		return 1;
	}
	printf("[+] Apple disk image (koly) found\n");
	df_base = be64(k + 0x18);
	xml_off = be64(k + 0xD8);
	xml_len = be64(k + 0xE0);

	/* 2. the block table, and the HFS+ volume header inside */
	if (xml_len >= 5 && xml_len <= MAX_XML && xml_off <= fsize - 512 && xml_len <= fsize - 512 - xml_off &&
	    (xml = malloc((size_t)xml_len + 1)) != NULL && read_at(xml, (size_t)xml_len, xml_off) == 0) {
		xml[xml_len] = 0;
		if (memcmp(xml, "<?xml", 5) == 0) nparts = parse_table(xml, (size_t)xml_len, parts);
	}
	if (nparts == 0) {
		printf("[-] Block table missing or damaged\n");
		printf("RESULT: NO -- damaged file.\n");
		return 1;
	}
	for (pass = 0; pass < 2 && !found; pass++)
		for (i = 0; i < nparts && !found; i++)
			if (parts[i].hfs_named == !pass) found = find_hfs(&parts[i], vh);
	if (!found) {
		printf("[-] No HFS+ volume inside\n");
		printf("RESULT: NO -- damaged, or not a RootFS.\n");
		return 1;
	}
	printf("[+] HFS%s volume inside\n", vh[1] == 'X' ? "X" : "+");
	print_volume(vh);

	for (i = 0; i < nparts; i++) {
		uint32_t j;
		for (j = 0; j < parts[i].nblocks; j++) {
			const unsigned char *b = blk(&parts[i], j);
			uint32_t t = be32(b);
			if (t == T_END) break;
			if (t == T_ZERO || t == T_IGNORE || t == T_COMMENT) continue;
			total += be64(b + 32);
			if (t == T_ZLIB) nzlib++;
			else if (t == T_BZIP2) nbzip++;
			else if (t == T_LZFSE) nlzfse++;
			else if (t == T_LZMA) nlzma++;
			else if (t == T_ADC) nadc++;
		}
	}
	printf("[+] Format: %s\n", nzlib ? "UDZO (zlib)" : nbzip ? "UDBZ (bzip2)" : nlzfse ? "ULFO (lzfse)" :
	       nlzma ? "ULMO (lzma)" : nadc ? "UDCO (ADC)" : "UDRO (uncompressed)");

	/* 3. unpack every block, and compare the checksums the image carries */
	printf("Unpacking every block (about a minute)\n");
	for (i = 0; i < nparts; i++) {
		part_t *pt = &parts[i];
		uLong ca = crc32(0L, Z_NULL, 0), cb = ca;   /* ca skips "ignore" blocks, cb counts them as zeros */
		int complete = 1, has_ignore = 0;
		uint32_t j;
		for (j = 0; j < pt->nblocks && be32(blk(pt, j)) != T_END; j++)
			if (be32(blk(pt, j)) == T_IGNORE) has_ignore = 1;
		for (j = 0; j < pt->nblocks; j++) {
			const unsigned char *b = blk(pt, j);
			uint32_t t = be32(b);
			uint64_t clen = be64(b + 32), off = df_base + pt->data_offset + be64(b + 24);
			size_t olen = 0;
			int r;
			if (t == T_END) break;
			if (t == T_COMMENT) continue;
			if (t == T_ZERO || t == T_IGNORE) {
				uint64_t left = be64(b + 16) * 512;
				while (left > 0) {
					uInt n = left > sizeof zeros ? (uInt)sizeof zeros : (uInt)left;
					if (t == T_ZERO) ca = crc32(ca, zeros, n);
					if (has_ignore) cb = crc32(cb, zeros, n);
					left -= n;
				}
				continue;
			}
			r = unpack(pt, j, &olen);
			if (r == 0) {
				ok++;
				ca = crc32(ca, outbuf, (uInt)olen);
				if (has_ignore) cb = crc32(cb, outbuf, (uInt)olen);
			} else {
				complete = 0;
				if (r == -3 || r == -4) {
					untested++;
					if (r == -4) nomem = 1;
				} else if (bad++ == 0) {
					first_bad = off;
				}
			}
			done += clen;
			/* no division: iOS 4's armv7 has no divide instruction */
			while (total > 0 && step < 10 && done * 10 >= total * (uint64_t)(step + 1)) {
				step++;
				printf(step == 1 ? "%d" : " %d", step * 10);
			}
		}
		if (!has_ignore) cb = ca;
		if (complete && pt->ck_type == 2 && pt->ck_bits == 32) {
			ck_n++;
			if (pt->ck_value != (uint32_t)ca && pt->ck_value != (uint32_t)cb) ck_bad++;
		}
	}
	printf(step ? "%%\n" : "\n");
	printf("[%c] %lu blocks OK, %lu bad\n", bad ? '-' : '+', ok, bad);
	if (bad) printf("    first bad one at byte %llu\n", (unsigned long long)first_bad);
	if (untested) printf("[!] %lu blocks not tested%s\n", untested, nomem ? " (out of memory)" : "");
	if (bad) {
		printf("RESULT: NO -- the file is damaged.\n");
		return 1;
	}
	if (ck_n == 0) printf("[i] No checksums in the image\n");
	else if (ck_bad == 0) printf("[+] Checksums match (%d of %d)\n", ck_n, ck_n);
	else printf("[!] %d of %d checksums differ\n", ck_bad, ck_n);
	if (ck_bad) {
		printf("RESULT: UNSURE -- blocks unpack fine, but a checksum differs.\n");
		return 2;
	}
	if (untested) {
		printf("RESULT: YES, but only partly tested.\n");
		return 0;
	}
	printf("RESULT: YES -- the decrypted RootFS is good.\n");
	return 0;
}
