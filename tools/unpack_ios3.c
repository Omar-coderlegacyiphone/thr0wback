/*
 * unpack_ios3 -- puts the iOS 3 RootFS into a folder for the chroot test. Nothing permanent:
 * no partition is touched, and deleting /private/var/ios3 and rootfs.img undoes it.
 *   1/2  decrypted.dmg (UDZO) -> rootfs.img, the bare HFSX volume; kept only if it matches the
 *        image's own CRC32
 *   2/2  rootfs.img -> /private/var/ios3: every folder, file, symlink and hard link, with owner,
 *        mode and dates; HFS+ compressed files are unpacked too
 * A rerun skips a step that already finished. For testing: unpack_ios3 <dmg> <img> <outdir>
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <dirent.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/time.h>
#ifdef __APPLE__
#include <sys/mount.h>
#else
#include <sys/vfs.h>
#endif
#include <zlib.h>

#define VERSION   "0.1.2"
#define WORK      "/private/var/tmp/ios3prep"
#define MAX_XML   (64u << 20)
#define MAX_BLOCK (64u << 20)
#define MAX_PARTS 256
#define MAX_MEM   (128u << 20)        /* biggest compressed file unpacked in memory */

#define T_ZERO    0x00000000u
#define T_RAW     0x00000001u
#define T_IGNORE  0x00000002u
#define T_ZLIB    0x80000005u
#define T_COMMENT 0x7FFFFFFEu
#define T_END     0xFFFFFFFFu

static unsigned char zeros[65536];
static unsigned char *inbuf, *outbuf;
static size_t incap, outcap;

static uint16_t be16(const unsigned char *p) { return (uint16_t)((p[0] << 8) | p[1]); }
static uint32_t be32(const unsigned char *p) {
	return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}
static uint64_t be64(const unsigned char *p) { return ((uint64_t)be32(p) << 32) | be32(p + 4); }
static uint32_t le32(const unsigned char *p) {
	return ((uint32_t)p[3] << 24) | ((uint32_t)p[2] << 16) | ((uint32_t)p[1] << 8) | p[0];
}
static uint64_t le64(const unsigned char *p) { return ((uint64_t)le32(p + 4) << 32) | le32(p); }
static unsigned long long mb(uint64_t b) { return (unsigned long long)((b + (1u << 19)) >> 20); }

static int read_at(int fd, void *buf, size_t len, uint64_t off) {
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

static int write_at(int fd, const void *buf, size_t len, uint64_t off) {
	const unsigned char *p = buf;
	while (len > 0) {
		ssize_t n = pwrite(fd, p, len, (off_t)off);
		if (n <= 0) return -1;
		p += n;
		len -= (size_t)n;
		off += (uint64_t)n;
	}
	return 0;
}

static int write_all(int fd, const void *buf, size_t len) {
	const unsigned char *p = buf;
	while (len > 0) {
		ssize_t n = write(fd, p, len);
		if (n <= 0) return -1;
		p += n;
		len -= (size_t)n;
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

static int inflate_to(const unsigned char *src, size_t slen, unsigned char *dst, size_t dlen) {
	z_stream z;
	uLong got;
	int r;
	memset(&z, 0, sizeof z);
	if (inflateInit(&z) != Z_OK) return -1;
	z.next_in = (unsigned char *)src;
	z.avail_in = (uInt)slen;
	z.next_out = dst;
	z.avail_out = (uInt)dlen;
	r = inflate(&z, Z_FINISH);
	got = z.total_out;
	inflateEnd(&z);
	return (r == Z_STREAM_END && got == dlen) ? 0 : -1;
}

static int step = 0;
static void progress(uint64_t done, uint64_t total) {
	/* no division: iOS 4's armv7 has no divide instruction */
	while (total > 0 && step < 10 && done * 10 >= total * (uint64_t)(step + 1)) {
		step++;
		printf(step == 1 ? "%d" : " %d", step * 10);
	}
}
static void progress_end(void) {
	printf(step ? "%%\n" : "\n");
	step = 0;
}

/* ------------------------------------------------------------------ 1/2: dmg -> img */

typedef struct {
	unsigned char *mish;
	uint64_t data_offset;
	uint32_t nblocks;
	uint32_t ck_type, ck_bits, ck_value;
	int hfs_named;
} part_t;

static int dmg = -1;
static uint64_t df_base;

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
		else continue;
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

static int unpack(const part_t *pt, uint32_t i, size_t *olen) {
	const unsigned char *b = blk(pt, i);
	uint32_t type = be32(b);
	uint64_t count = be64(b + 16), clen = be64(b + 32);
	uint64_t off = df_base + pt->data_offset + be64(b + 24);
	if (type != T_RAW && type != T_ZLIB) return -3;
	if (count > MAX_BLOCK / 512 || clen > MAX_BLOCK) return -3;
	*olen = (size_t)count * 512;
	if (grow(&outbuf, &outcap, *olen + 1)) return -4;
	if (type == T_RAW) {
		if (clen != *olen) return -2;
		return read_at(dmg, outbuf, *olen, off) ? -1 : 0;
	}
	if (grow(&inbuf, &incap, (size_t)clen + 1)) return -4;
	if (read_at(dmg, inbuf, (size_t)clen, off)) return -1;
	return inflate_to(inbuf, (size_t)clen, outbuf, *olen) ? -2 : 0;
}

static int is_hfs(const unsigned char *vh) {
	return vh[0] == 'H' && vh[2] == 0 && ((vh[1] == '+' && vh[3] == 4) || (vh[1] == 'X' && vh[3] == 5));
}

static int find_hfs(const part_t *pt) {
	uint32_t i;
	for (i = 0; i < pt->nblocks; i++) {
		const unsigned char *b = blk(pt, i);
		uint64_t sec = be64(b + 8), count = be64(b + 16);
		size_t olen;
		if (be32(b) == T_END) break;
		if (be32(b) == T_COMMENT || !(sec <= 2 && 2 < sec + count)) continue;
		if (unpack(pt, i, &olen) != 0) return 0;
		return is_hfs(outbuf + (2 - sec) * 512);
	}
	return 0;
}

static int dmg_to_img(const char *dmg_path, const char *img_path) {
	static part_t parts[MAX_PARTS];
	char part_path[1024];
	unsigned char k[512];
	struct stat st;
	uint64_t fsize, xml_off, xml_len, psize, total = 0, done = 0;
	part_t *pt = NULL;
	char *xml;
	int nparts = 0, i, pass, out, has_ignore = 0;
	uint32_t j;
	uLong ca = crc32(0L, Z_NULL, 0), cb = ca;

	snprintf(part_path, sizeof part_path, "%s.part", img_path);
	dmg = open(dmg_path, O_RDONLY);
	if (dmg < 0 || fstat(dmg, &st) != 0) {
		printf("[-] can't open %s\n", dmg_path);
		return -1;
	}
	fsize = (uint64_t)st.st_size;
	if (fsize < 1024 || read_at(dmg, k, 512, fsize - 512) || memcmp(k, "koly", 4) || be32(k + 4) != 4) {
		printf("[-] %s is not a decrypted disk image\n", dmg_path);
		return -1;
	}
	df_base = be64(k + 0x18);
	xml_off = be64(k + 0xD8);
	xml_len = be64(k + 0xE0);
	if (xml_len >= 5 && xml_len <= MAX_XML && xml_off <= fsize - 512 && xml_len <= fsize - 512 - xml_off &&
	    (xml = malloc((size_t)xml_len + 1)) != NULL && read_at(dmg, xml, (size_t)xml_len, xml_off) == 0) {
		xml[xml_len] = 0;
		if (memcmp(xml, "<?xml", 5) == 0) nparts = parse_table(xml, (size_t)xml_len, parts);
	}
	for (pass = 0; pass < 2 && !pt; pass++)
		for (i = 0; i < nparts && !pt; i++)
			if (parts[i].hfs_named == !pass && find_hfs(&parts[i])) pt = &parts[i];
	if (!pt) {
		printf("[-] no HFS+ volume in the disk image (run check_hfs)\n");
		return -1;
	}
	psize = be64(pt->mish + 0x10) * 512;
	for (j = 0; j < pt->nblocks && be32(blk(pt, j)) != T_END; j++) {
		uint32_t t = be32(blk(pt, j));
		if (t == T_IGNORE) has_ignore = 1;
		if (t == T_RAW || t == T_ZLIB) total += be64(blk(pt, j) + 32);
	}
	out = open(part_path, O_WRONLY | O_CREAT | O_TRUNC, 0644);
	if (out < 0) {
		printf("[-] can't create %s: %s\n", part_path, strerror(errno));
		return -1;
	}
	for (j = 0; j < pt->nblocks; j++) {
		const unsigned char *b = blk(pt, j);
		uint32_t t = be32(b);
		uint64_t sec = be64(b + 8), cnt = be64(b + 16);
		size_t olen;
		if (t == T_END) break;
		if (t == T_COMMENT) continue;
		if (sec + cnt > psize / 512) {
			printf("[-] block table points past the volume\n");
			goto fail;
		}
		if (t == T_ZERO || t == T_IGNORE) {
			uint64_t left = cnt * 512, off = sec * 512;
			while (left > 0) {
				uInt n = left > sizeof zeros ? (uInt)sizeof zeros : (uInt)left;
				if (write_at(out, zeros, n, off)) goto wfail;
				if (t == T_ZERO) ca = crc32(ca, zeros, n);
				if (has_ignore) cb = crc32(cb, zeros, n);
				off += n;
				left -= n;
			}
			continue;
		}
		if (unpack(pt, j, &olen) != 0) {
			printf("\n[-] damaged block at sector %llu -- run check_hfs\n", (unsigned long long)sec);
			goto fail;
		}
		if (write_at(out, outbuf, olen, sec * 512)) goto wfail;
		ca = crc32(ca, outbuf, (uInt)olen);
		if (has_ignore) cb = crc32(cb, outbuf, (uInt)olen);
		done += be64(b + 32);
		progress(done, total);
	}
	progress_end();
	if (ftruncate(out, (off_t)psize) || fsync(out)) goto wfail;
	close(out);
	if (!has_ignore) cb = ca;
	if (pt->ck_type == 2 && pt->ck_bits == 32 && pt->ck_value != (uint32_t)ca && pt->ck_value != (uint32_t)cb) {
		printf("[-] checksum of the unpacked volume is wrong\n");
		unlink(part_path);
		return -1;
	}
	if (rename(part_path, img_path)) {
		printf("[-] can't rename %s: %s\n", part_path, strerror(errno));
		return -1;
	}
	close(dmg);
	printf("[+] rootfs.img: %llu MB, checksum OK\n", mb(psize));
	return 0;
wfail:
	printf("\n[-] can't write %s: %s\n", part_path, strerror(errno));
fail:
	close(out);
	unlink(part_path);
	return -1;
}

/* ------------------------------------------------------------------ 2/2: img -> files */

typedef struct { uint32_t start, count; } ext_t;
typedef struct { uint64_t size; uint32_t nb; int n; ext_t *e; } fork_t;
typedef struct { uint32_t id; uint8_t type; uint32_t start; const unsigned char *rec; } xrec_t;
typedef struct { unsigned char *d; uint64_t size; uint32_t ns, total, first; } bt_t;
typedef struct { uint32_t id; const unsigned char *rec; unsigned len; } att_t;

typedef struct ent {
	uint32_t id, parent, uid, gid, special, ftype, creator, mtime, atime, inum;
	uint16_t mode;
	uint8_t oflags;
	char kind;                 /* 'd' folder, 'f' file */
	char priv;                 /* 1: hard-link inode folder, 2: directory-link folder */
	char state;                /* folders: 0 new, 1 resolving, 2 done */
	char *name, *path;         /* path relative to the output folder; NULL = not extracted */
	unsigned char dfork[80], rfork[80];
} ent_t;

static int img = -1;
static uint32_t bsz, vblocks;
static xrec_t *xr;
static size_t nxr, capxr;
static att_t *att;
static size_t natt, capatt;
static ent_t *ents;
static size_t nents, capents;
static ent_t **byid;
static unsigned long n_dirs, n_files, n_links, n_hard, n_comp, n_skip, n_err;
static uint64_t bytes_total, bytes_done;

static char errs[5][300];

static void err(const char *path, const char *what) {
	if (n_err < 5) snprintf(errs[n_err], sizeof errs[0], "[-] /%s: %s", path, what);
	n_err++;
}

static int add_extents(fork_t *f, const unsigned char *rec, uint32_t *have) {
	int i;
	for (i = 0; i < 8; i++) {
		uint32_t s = be32(rec + 8 * i), c = be32(rec + 8 * i + 4);
		ext_t *e;
		if (c == 0) break;
		if ((uint64_t)s + c > vblocks) return -1;
		if (!(e = realloc(f->e, (size_t)(f->n + 1) * sizeof *e))) return -1;
		f->e = e;
		f->e[f->n].start = s;
		f->e[f->n].count = c;
		f->n++;
		*have += c;
	}
	return 0;
}

static int xcmp(uint32_t id, uint8_t type, uint32_t start, const xrec_t *r) {
	if (id != r->id) return id < r->id ? -1 : 1;
	if (type != r->type) return type < r->type ? -1 : 1;
	if (start != r->start) return start < r->start ? -1 : 1;
	return 0;
}

static const xrec_t *xfind(uint32_t id, uint8_t type, uint32_t start) {
	size_t lo = 0, hi = nxr;
	while (lo < hi) {
		size_t mid = lo + (hi - lo) / 2;
		int c = xcmp(id, type, start, &xr[mid]);
		if (c == 0) return &xr[mid];
		if (c < 0) hi = mid;
		else lo = mid + 1;
	}
	return NULL;
}

static int fork_load(const unsigned char *fd80, uint32_t id, uint8_t type, fork_t *f) {
	uint32_t have = 0;
	f->size = be64(fd80);
	f->nb = be32(fd80 + 12);
	f->n = 0;
	f->e = NULL;
	if (add_extents(f, fd80 + 16, &have)) return -1;
	while (have < f->nb) {
		const xrec_t *r = xfind(id, type, have);
		uint32_t before = have;
		if (!r || add_extents(f, r->rec, &have) || have == before) return -1;
	}
	return ((uint64_t)have * bsz < f->size) ? -1 : 0;
}

static unsigned char *fork_read(const fork_t *f, uint64_t cap) {
	unsigned char *buf, *p;
	uint64_t left = f->size;
	int i;
	if (f->size > cap || !(buf = malloc((size_t)f->size + 1))) return NULL;
	p = buf;
	for (i = 0; i < f->n && left > 0; i++) {
		uint64_t len = (uint64_t)f->e[i].count * bsz;
		if (len > left) len = left;
		if (read_at(img, p, (size_t)len, (uint64_t)f->e[i].start * bsz)) {
			free(buf);
			return NULL;
		}
		p += len;
		left -= len;
	}
	return buf;
}

static int fork_copy(const fork_t *f, int out) {
	uint64_t left = f->size;
	int i;
	if (grow(&inbuf, &incap, 1u << 20)) return -1;
	for (i = 0; i < f->n && left > 0; i++) {
		uint64_t off = (uint64_t)f->e[i].start * bsz, len = (uint64_t)f->e[i].count * bsz;
		if (len > left) len = left;
		left -= len;
		while (len > 0) {
			size_t n = len > (1u << 20) ? (1u << 20) : (size_t)len;
			if (read_at(img, inbuf, n, off) || write_all(out, inbuf, n)) return -1;
			off += n;
			len -= n;
		}
	}
	return left ? -1 : 0;
}

static int bt_load(const unsigned char *fd80, uint32_t id, bt_t *t) {
	fork_t f;
	memset(t, 0, sizeof *t);
	if (be64(fd80) == 0) return 1;
	if (fork_load(fd80, id, 0, &f) || !(t->d = fork_read(&f, 1u << 30))) return -1;
	free(f.e);
	t->size = f.size;
	if (t->size < 512 || t->d[8] != 1) return -1;
	t->ns = be16(t->d + 14 + 0x12);
	t->total = be32(t->d + 14 + 0x16);
	t->first = be32(t->d + 14 + 0x0A);
	if (t->ns < 512 || t->ns > 32768 || (t->ns & (t->ns - 1)) || (uint64_t)t->total * t->ns > t->size) return -1;
	return 0;
}

typedef int (*leaf_cb)(const unsigned char *key, unsigned klen, const unsigned char *d, unsigned dlen);

static int bt_walk(const bt_t *t, leaf_cb cb) {
	uint32_t node = t->first, seen = 0;
	while (node) {
		const unsigned char *n;
		unsigned nrec, i;
		if (node >= t->total || ++seen > t->total) return -1;
		n = t->d + (size_t)node * t->ns;
		if (n[8] != 0xFF) return -1;
		nrec = be16(n + 10);
		if (14 + 2u * (nrec + 1) > t->ns) return -1;
		for (i = 0; i < nrec; i++) {
			unsigned off = be16(n + t->ns - 2 * (i + 1)), end = be16(n + t->ns - 2 * (i + 2)), klen;
			if (off < 14 || end > t->ns - 2 * (nrec + 1) || off + 2 > end) return -1;
			klen = be16(n + off);
			if (off + 2 + klen > end) return -1;
			if (cb(n + off + 2, klen, n + off + 2 + klen, end - off - 2 - klen)) return -1;
		}
		node = be32(n);
	}
	return 0;
}

static int ext_cb(const unsigned char *key, unsigned klen, const unsigned char *d, unsigned dlen) {
	xrec_t *r;
	if (klen < 10 || dlen < 64) return -1;
	if (nxr == capxr) {
		capxr = capxr ? capxr * 2 : 256;
		if (!(r = realloc(xr, capxr * sizeof *r))) return -1;
		xr = r;
	}
	r = &xr[nxr++];
	r->type = key[0];
	r->id = be32(key + 2);
	r->start = be32(key + 6);
	r->rec = d;
	return 0;
}

static int name_is(const unsigned char *u, unsigned n, const char *ascii) {
	unsigned i;
	if (strlen(ascii) != n) return 0;
	for (i = 0; i < n; i++)
		if (be16(u + 2 * i) != (unsigned char)ascii[i]) return 0;
	return 1;
}

static int att_cb(const unsigned char *key, unsigned klen, const unsigned char *d, unsigned dlen) {
	unsigned nl;
	att_t *a;
	if (klen < 12) return -1;
	nl = be16(key + 10);
	if (12 + 2 * nl > klen) return -1;
	if (be32(key + 6) != 0 || !name_is(key + 12, nl, "com.apple.decmpfs")) return 0;
	if (natt == capatt) {
		capatt = capatt ? capatt * 2 : 64;
		if (!(a = realloc(att, capatt * sizeof *a))) return -1;
		att = a;
	}
	att[natt].id = be32(key + 2);
	att[natt].rec = d;
	att[natt].len = dlen;
	natt++;
	return 0;
}

static char *utf8name(const unsigned char *u, unsigned n) {
	char *s = malloc((size_t)n * 3 + 1);
	size_t k = 0;
	unsigned i;
	if (!s) return NULL;
	for (i = 0; i < n; i++) {
		uint32_t c = be16(u + 2 * i);
		if (c >= 0xD800 && c < 0xDC00 && i + 1 < n && be16(u + 2 * i + 2) >= 0xDC00 && be16(u + 2 * i + 2) < 0xE000) {
			c = 0x10000 + ((c - 0xD800) << 10) + (be16(u + 2 * i + 2) - 0xDC00u);
			i++;
		}
		if (c == '/') c = ':';           /* HFS keeps '/' in names; the POSIX side sees ':' */
		if (c == 0) c = '_';
		if (c < 0x80) {
			s[k++] = (char)c;
		} else if (c < 0x800) {
			s[k++] = (char)(0xC0 | (c >> 6));
			s[k++] = (char)(0x80 | (c & 0x3F));
		} else if (c < 0x10000) {
			s[k++] = (char)(0xE0 | (c >> 12));
			s[k++] = (char)(0x80 | ((c >> 6) & 0x3F));
			s[k++] = (char)(0x80 | (c & 0x3F));
		} else {
			s[k++] = (char)(0xF0 | (c >> 18));
			s[k++] = (char)(0x80 | ((c >> 12) & 0x3F));
			s[k++] = (char)(0x80 | ((c >> 6) & 0x3F));
			s[k++] = (char)(0x80 | (c & 0x3F));
		}
	}
	s[k] = 0;
	return s;
}

static int cat_cb(const unsigned char *key, unsigned klen, const unsigned char *d, unsigned dlen) {
	int type;
	unsigned nl;
	ent_t *e;
	if (klen < 6 || dlen < 2) return -1;
	type = (int16_t)be16(d);
	if (type != 1 && type != 2) return 0;                 /* thread records */
	nl = be16(key + 4);
	if (6 + 2 * nl > klen || (type == 1 && dlen < 88) || (type == 2 && dlen < 248)) return -1;
	if (nents == capents) {
		capents = capents ? capents * 2 : 4096;
		if (!(e = realloc(ents, capents * sizeof *e))) return -1;
		ents = e;
	}
	e = &ents[nents++];
	memset(e, 0, sizeof *e);
	e->kind = type == 1 ? 'd' : 'f';
	e->parent = be32(key);
	e->id = be32(d + 8);
	e->mtime = be32(d + 0x10);
	e->atime = be32(d + 0x18);
	e->uid = be32(d + 0x20);
	e->gid = be32(d + 0x24);
	e->oflags = d[0x29];
	e->mode = be16(d + 0x2A);
	e->special = be32(d + 0x2C);
	if (type == 2) {
		e->ftype = be32(d + 0x30);
		e->creator = be32(d + 0x34);
		memcpy(e->dfork, d + 0x58, 80);
		memcpy(e->rfork, d + 0xA8, 80);
	}
	if (e->parent == 2 && type == 1 && nl == 21 && be32(key + 6) == 0 && be32(key + 10) == 0 &&
	    name_is(key + 14, 17, "HFS+ Private Data"))
		e->priv = 1;
	if (e->parent == 2 && type == 1 && name_is(key + 6, nl, ".HFS+ Private Directory Data\r")) e->priv = 2;
	return (e->name = utf8name(key + 6, nl)) ? 0 : -1;
}

static int idcmp(const void *a, const void *b) {
	uint32_t x = (*(ent_t * const *)a)->id, y = (*(ent_t * const *)b)->id;
	return x < y ? -1 : x > y;
}

static ent_t *by_id(uint32_t id) {
	size_t lo = 0, hi = nents;
	while (lo < hi) {
		size_t mid = lo + (hi - lo) / 2;
		if (byid[mid]->id == id) return byid[mid];
		if (byid[mid]->id < id) lo = mid + 1;
		else hi = mid;
	}
	return NULL;
}

static char *join(const char *dir, const char *name) {
	size_t a = strlen(dir), b = strlen(name);
	char *p = malloc(a + b + 2);
	if (!p) return NULL;
	if (a) {
		memcpy(p, dir, a);
		p[a++] = '/';
	}
	memcpy(p + a, name, b + 1);
	return p;
}

static const char *folder_path(ent_t *f, int depth) {
	ent_t *par;
	const char *pp;
	if (f->state == 2) return f->path;
	if (f->state == 1 || depth > 1000) return NULL;
	f->state = 1;
	if (f->id == 2) {
		f->path = join("", "");
	} else if (!f->priv && (par = by_id(f->parent)) != NULL && par->kind == 'd' &&
	           (pp = folder_path(par, depth + 1)) != NULL) {
		f->path = join(pp, f->name);
	}
	f->state = 2;
	return f->path;
}

static int depth_of(const char *p) {
	int d = 1;
	for (; *p; p++)
		if (*p == '/') d++;
	return d;
}

static int dir_asc(const void *a, const void *b) {
	int x = depth_of((*(ent_t * const *)a)->path), y = depth_of((*(ent_t * const *)b)->path);
	return x - y;
}

static void set_times(const char *path, const ent_t *e) {
	struct timeval tv[2];
	tv[0].tv_sec = e->atime > 2082844800u ? (time_t)(e->atime - 2082844800u) : 0;
	tv[1].tv_sec = e->mtime > 2082844800u ? (time_t)(e->mtime - 2082844800u) : 0;
	tv[0].tv_usec = tv[1].tv_usec = 0;
	utimes(path, tv);
}

static const att_t *find_att(uint32_t id) {
	size_t i;
	for (i = 0; i < natt; i++)
		if (att[i].id == id) return &att[i];
	return NULL;
}

/* HFS+ compression: com.apple.decmpfs holds a 16-byte header ("fpmc", type, size); type 3 keeps
   the zlib data in the attribute, type 4 in the resource fork as 64 KB blocks. */
static unsigned char *decmpfs(const ent_t *e, uint64_t *len, const char **why) {
	const att_t *a = find_att(e->id);
	const unsigned char *h;
	unsigned hl;
	unsigned char *out = NULL, *rf = NULL;
	uint64_t usize;
	uint32_t type;
	*why = "compressed, but its header is missing or damaged";
	if (!a || a->len < 16 || be32(a->rec) != 0x10) return NULL;
	hl = be32(a->rec + 12);
	h = a->rec + 16;
	if (16 + hl > a->len || hl < 16 || memcmp(h, "fpmc", 4) != 0) return NULL;
	type = le32(h + 4);
	usize = le64(h + 8);
	if (usize > MAX_MEM) {
		*why = "compressed file too big to unpack";
		return NULL;
	}
	if (!(out = malloc((size_t)usize + 1))) return NULL;
	*len = usize;
	*why = "damaged compressed data";
	if (type == 3) {
		if (usize == 0) goto ok;
		if (hl > 16 && h[16] == 0xFF) {
			if (hl - 17 != usize) goto bad;
			memcpy(out, h + 17, (size_t)usize);
			goto ok;
		}
		if (hl <= 16 || inflate_to(h + 16, hl - 16, out, (size_t)usize)) goto bad;
		goto ok;
	}
	if (type == 4) {
		fork_t f;
		uint32_t base, dlen, nb, i;
		uint64_t pos = 0;
		if (fork_load(e->rfork, e->id, 0xFF, &f) || !(rf = fork_read(&f, MAX_MEM))) goto bad;
		free(f.e);
		if (f.size < 0x108 || (base = be32(rf)) > f.size - 8) goto bad;
		dlen = be32(rf + base);
		nb = le32(rf + base + 4);
		if ((uint64_t)base + 4 + dlen > f.size || 4 + (uint64_t)nb * 8 > dlen) goto bad;
		for (i = 0; i < nb; i++) {
			uint32_t off = le32(rf + base + 8 + 8 * i), sz = le32(rf + base + 12 + 8 * i);
			const unsigned char *b = rf + base + 4 + off;
			uint64_t want = usize - pos > 65536 ? 65536 : usize - pos;
			if ((uint64_t)off + sz > dlen || sz == 0 || pos >= usize) goto bad;
			if (b[0] == 0xFF) {
				if (sz - 1 != want) goto bad;
				memcpy(out + pos, b + 1, (size_t)want);
			} else if (inflate_to(b, sz, out + pos, (size_t)want)) {
				goto bad;
			}
			pos += want;
		}
		if (pos != usize) goto bad;
		goto ok;
	}
	*why = "uses a compression type this tool doesn't know";
bad:
	free(rf);
	free(out);
	return NULL;
ok:
	free(rf);
	*why = NULL;
	return out;
}

static int is_hardlink(const ent_t *e) { return e->ftype == 0x686C6E6B && e->creator == 0x6866732B; }

/* Writes the content of src (a regular file, or a hard link's inode) to path, with src's
   owner, mode and dates. */
static void write_file(const char *path, const ent_t *src) {
	int out;
	const char *why = NULL;
	fork_t f;
	out = open(path, O_WRONLY | O_CREAT | O_EXCL, 0600);
	if (out < 0) {
		err(path, strerror(errno));
		return;
	}
	if (src->oflags & 0x20) {                             /* UF_COMPRESSED */
		uint64_t len = 0;
		unsigned char *data = decmpfs(src, &len, &why);
		if (data) {
			if (write_all(out, data, (size_t)len)) why = strerror(errno);
			free(data);
			n_comp++;
		}
		bytes_done += be64(src->rfork);
	} else {
		if (fork_load(src->dfork, src->id, 0, &f)) why = "its extents are damaged";
		else if (fork_copy(&f, out)) why = "can't copy its data";
		free(f.e);
		bytes_done += be64(src->dfork);
	}
	if (fchown(out, src->uid, src->gid) || fchmod(out, src->mode & 07777 ? src->mode & 07777 : 0644)) {
		if (!why) why = strerror(errno);
	}
	close(out);
	set_times(path, src);
	if (why) err(path, why);
	progress(bytes_done, bytes_total);
}

/* Deletes a leftover .part folder from an interrupted run. Never follows symlinks. */
static int rm_tree(const char *path) {
	struct stat st;
	DIR *d;
	struct dirent *de;
	if (lstat(path, &st) != 0) return errno == ENOENT ? 0 : -1;
	if (!S_ISDIR(st.st_mode)) return unlink(path);
	if (!(d = opendir(path))) return -1;
	while ((de = readdir(d)) != NULL) {
		char sub[2048];
		if (!strcmp(de->d_name, ".") || !strcmp(de->d_name, "..")) continue;
		if (snprintf(sub, sizeof sub, "%s/%s", path, de->d_name) >= (int)sizeof sub || rm_tree(sub)) {
			closedir(d);
			return -1;
		}
	}
	closedir(d);
	return rmdir(path);
}

static int img_to_files(const char *img_path, const char *out_dir) {
	char part_dir[1024];
	unsigned char vh[512];
	bt_t ext, cat, attr;
	ent_t **dirs, *priv1 = NULL;
	ent_t **inodes;
	size_t i, nd = 0, ninodes = 0;
	int r;

	snprintf(part_dir, sizeof part_dir, "%s.part", out_dir);
	img = open(img_path, O_RDONLY);
	if (img < 0 || read_at(img, vh, 512, 1024) || !is_hfs(vh)) {
		printf("[-] %s is not an HFS+ volume\n", img_path);
		return -1;
	}
	bsz = be32(vh + 40);
	vblocks = be32(vh + 44);
	if (bsz < 512 || (bsz & (bsz - 1))) {
		printf("[-] bad block size\n");
		return -1;
	}
	if (bt_load(vh + 0xC0, 3, &ext) < 0 || (ext.d && bt_walk(&ext, ext_cb))) {
		printf("[-] extents file damaged\n");
		return -1;
	}
	if (bt_load(vh + 0x110, 4, &cat) != 0 || bt_walk(&cat, cat_cb)) {
		printf("[-] catalog damaged\n");
		return -1;
	}
	r = bt_load(vh + 0x160, 8, &attr);
	if (r < 0 || (r == 0 && bt_walk(&attr, att_cb))) {
		printf("[-] attributes file damaged\n");
		return -1;
	}
	if (!(byid = malloc((nents + 1) * sizeof *byid)) || !(dirs = malloc((nents + 1) * sizeof *dirs)) ||
	    !(inodes = malloc((nents + 1) * sizeof *inodes))) {
		printf("[-] out of memory\n");
		return -1;
	}
	for (i = 0; i < nents; i++) byid[i] = &ents[i];
	qsort(byid, nents, sizeof *byid, idcmp);
	for (i = 0; i < nents; i++)
		if (ents[i].kind == 'd' && ents[i].priv == 1) priv1 = &ents[i];
	for (i = 0; i < nents; i++) {
		ent_t *e = &ents[i];
		if (e->kind == 'd' && folder_path(e, 0)) dirs[nd++] = e;
		if (e->kind == 'f' && priv1 && e->parent == priv1->id && strncmp(e->name, "iNode", 5) == 0) {
			e->inum = (uint32_t)strtoul(e->name + 5, NULL, 10);
			inodes[ninodes++] = e;
		}
		if (e->kind == 'f' && ((e->mode & 0170000) == 0100000 || (e->mode & 0170000) == 0))
			bytes_total += be64((e->oflags & 0x20) ? e->rfork : e->dfork);
	}

	if (rm_tree(part_dir) != 0) {
		printf("[-] can't clear %s: %s\n", part_dir, strerror(errno));
		return -1;
	}
	if (mkdir(part_dir, 0700) || chdir(part_dir)) {
		printf("[-] can't create %s: %s\n", part_dir, strerror(errno));
		return -1;
	}
	qsort(dirs, nd, sizeof *dirs, dir_asc);
	for (i = 0; i < nd; i++) {
		if (dirs[i]->id == 2) continue;
		if (mkdir(dirs[i]->path, 0700)) err(dirs[i]->path, strerror(errno));
		else n_dirs++;
	}
	for (i = 0; i < nents; i++) {
		ent_t *e = &ents[i], *par;
		const char *dir;
		char *path;
		uint16_t fmt = e->mode & 0170000;
		if (e->kind != 'f' || !(par = by_id(e->parent)) || par->kind != 'd' || !(dir = par->path)) continue;
		if (par->id == 2 && (!strcmp(e->name, ".journal") || !strcmp(e->name, ".journal_info_block"))) continue;
		if (!(path = join(dir, e->name))) continue;
		if (is_hardlink(e)) {
			ent_t *ino = NULL;
			size_t k;
			for (k = 0; k < ninodes && !ino; k++)
				if (inodes[k]->inum == e->special) ino = inodes[k];
			if (!ino) {
				err(path, "hard link without its data");
			} else if (ino->path) {
				if (link(ino->path, path)) err(path, strerror(errno));
				else n_hard++;
			} else {
				write_file(path, ino);
				ino->path = path;
				n_hard++;
				continue;
			}
		} else if (e->ftype == 0x66647270 && e->creator == 0x4D414353) {   /* 'fdrp' 'MACS' */
			n_skip++;                                                      /* directory hard link */
		} else if (fmt == 0120000) {
			const char *why = NULL;
			unsigned char *data = NULL;
			uint64_t len = 0;
			fork_t f;
			if (e->oflags & 0x20) {
				data = decmpfs(e, &len, &why);
			} else if (fork_load(e->dfork, e->id, 0, &f) == 0) {
				len = f.size;
				if (!(data = fork_read(&f, 1024))) why = "damaged symlink";
				free(f.e);
			} else {
				why = "damaged symlink";
			}
			if (data && (len == 0 || len > 1024)) why = "damaged symlink";
			if (data && !why) {
				data[len] = 0;                          /* both readers leave room for this */
				if (symlink((char *)data, path)) why = strerror(errno);
				else if (lchown(path, e->uid, e->gid)) why = strerror(errno);
				else n_links++;
			}
			free(data);
			if (why) err(path, why);
		} else if (fmt == 0100000 || fmt == 0) {
			write_file(path, e);
			n_files++;
		} else {
			n_skip++;                                       /* device, fifo, socket */
		}
		free(path);
	}
	progress(bytes_total, bytes_total);
	progress_end();
	for (i = nd; i-- > 0;) {                                /* deepest folders first */
		ent_t *d = dirs[i];
		const char *p = d->id == 2 ? "." : d->path;
		if (chown(p, d->uid, d->gid) || chmod(p, d->mode & 07777 ? d->mode & 07777 : 0755))
			err(d->path, strerror(errno));
		set_times(p, d);
	}
	if (chdir("/") || rename(part_dir, out_dir)) {
		printf("[-] can't rename %s: %s\n", part_dir, strerror(errno));
		return -1;
	}
	for (i = 0; i < n_err && i < 5; i++) printf("%s\n", errs[i]);
	printf("[+] %lu folders, %lu files, %lu symlinks, %lu hard links\n", n_dirs, n_files, n_links, n_hard);
	if (n_comp) printf("[+] %lu were HFS+ compressed, unpacked\n", n_comp);
	if (n_skip) printf("[i] %lu device/special files skipped\n", n_skip);
	if (n_err) printf("[-] %lu problems%s\n", n_err, n_err > 5 ? " (first 5 above)" : " (above)");
	return n_err ? 1 : 0;
}

static uint64_t free_space(const char *dir) {
	struct statfs s;
	if (statfs(dir, &s) != 0) return UINT64_MAX;
	return (uint64_t)s.f_bavail * (uint64_t)s.f_bsize;
}

int main(int argc, char *argv[]) {
	const char *dmg_path = WORK "/decrypted.dmg", *img_path = WORK "/rootfs.img", *out_dir = "/private/var/ios3";
	struct stat st;
	int r;

	setvbuf(stdout, NULL, _IONBF, 0);
	printf("unpack_ios3 " VERSION "\n");
	if (argc == 4) {
		dmg_path = argv[1];
		img_path = argv[2];
		out_dir = argv[3];
	} else if (argc != 1) {
		printf("usage: unpack_ios3   (or: unpack_ios3 <dmg> <img> <outdir>)\n");
		return 1;
	}
	if (geteuid() != 0) {
		printf("[-] needs root: type su first\n");
		return 1;
	}
	if (stat(out_dir, &st) == 0) {
		printf("[+] already unpacked in %s\n", out_dir);
		printf("RESULT: DONE -- now run try_ios3\n");
		return 0;
	}
	if (stat(img_path, &st) == 0) {
		printf("1/2 rootfs.img is already there\n");
	} else {
		if (free_space(WORK) < (1200ull << 20)) {
			printf("[-] not enough free space: need about 1.2 GB\n");
			return 1;
		}
		printf("1/2 unpacking the disk image\n");
		if (dmg_to_img(dmg_path, img_path) != 0) {
			printf("RESULT: FAILED in step 1\n");
			return 1;
		}
	}
	printf("2/2 copying out the files\n");
	r = img_to_files(img_path, out_dir);
	if (r < 0) {
		printf("RESULT: FAILED in step 2\n");
		return 1;
	}
	printf(r ? "RESULT: DONE, with problems -- send me this\n" : "RESULT: DONE -- iOS 3 is in %s\n", out_dir);
	return r;
}
