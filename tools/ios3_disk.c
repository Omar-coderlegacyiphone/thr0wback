/*
 * ios3_disk -- makes room on the disk for iOS 3, one careful step at a time.
 *
 *   ios3_disk        a read-only report on how the disk is laid out and whether step 1 can be
 *                    done. It changes nothing: disks are opened for reading only (a reader's
 *                    close never makes the system re-read the partition table, only a writer's).
 *                    Saved to /tmp/ios3_disk.txt and shown a page at a time: ios3_disk p2, p3...
 *   ios3_disk make   step 1: 1 GB from the end of iOS 4's Data partition becomes a new partition,
 *                    #5, for iOS 3. It runs the same checks first, shows what it will do and only
 *                    starts after you type yes:
 *                     1. saves the partition table as it is, to undo with later;
 *                     2. shrinks the /private/var filesystem by 1 GB (the system's own resize,
 *                        made for mounted volumes), only if its last 1 GB is already empty, so no
 *                        file is moved: moving files on this encrypted volume is a risk we don't
 *                        take;
 *                     3. writes the main partition table: Data ends 1 GB earlier and #5 takes that
 *                        space. #1, #3, #4, the backup copy and the protective MBR stay exactly as
 *                        they are.
 *                    Run again after an interruption, it goes on where it stopped.
 *   ios3_disk install step 2: puts iOS 3 onto #5. Asks for yes first, then:
 *                     1. makes #5 an empty HFS volume (case-sensitive, journaled, named "iOS 3");
 *                     2. copies the unpacked iOS 3 folder onto it: every folder, file, symlink and
 *                        hard link, with owner, mode and dates;
 *                     3. sets iOS 3's fstab to use #5 as its root (the old one is kept as
 *                        fstab.orig);
 *                     4. mounts it again and checks every file, byte by byte, against the folder.
 *                    iOS 4's partitions and the folder are only read. Run again, it starts over.
 *
 *   ios3_disk out    (0.1.12) iOS 3 from #5 to a folder, /private/var/ios3 (as iOS 2 and 1 are). Asks for yes, then:
 *                     1. copies everything on #5 to /private/var/ios3.new (owner, mode, dates, links);
 *                     2. checks every file, byte by byte;
 *                     3. the copy's fstab names no disk (the old one is kept as fstab.orig, if there's none yet);
 *                     4. only then the folder gets its name.
 *                    #5 is only read and stays as it is, a spare. The partition table isn't touched.
 *
 * What 0.1.6 found on the phone: var's disk (disk0s2s1, under Apple's EffacingMediaFilter) is all
 * of Data, from its first sector; the filesystem just leaves Data's last sector unused (all 0).
 * So cutting Data's end only needs the filesystem shrunk first. The backup partition table lists
 * other slots than the main one; only the main one is read by the kernel, so it is left alone.
 * Partition IDs and volume IDs are never printed.
 * For testing on a computer: build with -DTEST, then
 *   ios3_disk <disk image> <work dir> <var's start in Data, sectors> [make | pN]
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <stdint.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <dirent.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/ioctl.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <zlib.h>
#include <time.h>
#ifndef TEST
#include <sys/param.h>
#include <sys/mount.h>
#include <sys/sysctl.h>
#include <dlfcn.h>
#include <mach/mach.h>
extern int fsctl(const char *, unsigned long, void *, unsigned int);
#endif

#define VERSION   "0.1.12"
/* (0.1.11) one source, two tools: ios3_disk (iOS 3 on #5, 1 GB, cut from Data's end) and, built with -DIOS2,
 * ios2_disk (iOS 2 on #6, 2 GB, cut from Data's end again, right before #5: it needs iOS 3's #5 there already) */
#ifdef IOS2
#define TOOL      "ios2_disk"
#define OSNAME    "iOS 2"
#define OSDIR     "ios2"
#define SLOT      6
#define SLOT_S    "6"
#define OS_MB     2048u
#define UNTOUCHED "#1 #3 #4 #5 and the backup"
#else
#define TOOL      "ios3_disk"
#define OSNAME    "iOS 3"
#define OSDIR     "ios3"
#define SLOT      5
#define SLOT_S    "5"
#define OS_MB     1024u
#define UNTOUCHED "#1 #3 #4 and the backup"
#endif
#define REPORT    "/tmp/" TOOL ".txt"
#define PAGE      18           /* report lines per screen */
#define MARGIN_MB 256u         /* empty space wanted at the end of var on top of that */
#define SMALL     (1u << 20)   /* less unused space than this after var's filesystem: "it fills Data" */
#define MAXSECT   65536u       /* biggest sector size we accept */
#define MAXENT    (256u << 10) /* biggest partition entry table we read */
#define VAR       "/private/var"
#define RESIZE    0x80086802u  /* fsctl: resize a mounted HFS volume to this many bytes (uint64) */

#ifndef DKIOCGETBLOCKSIZE
#define DKIOCGETBLOCKSIZE  _IOR('d', 24, uint32_t)
#endif
#ifndef DKIOCGETBLOCKCOUNT
#define DKIOCGETBLOCKCOUNT _IOR('d', 25, uint64_t)
#endif
/* "where this disk starts on the disk below it". Only in the kernel's headers, but the disk
 * driver answers it for anyone (IOMediaBSDClient dkioctl). */
#define DKIOCGETBASE_          _IOR('d', 73, uint64_t)
#define DKIOCSYNCHRONIZECACHE_ _IO('d', 22)
#ifndef O_SHLOCK
#define O_SHLOCK 0
#endif

static const char *os_dir = "/private/var/" OSDIR;
static const char *saved[2] = {"/thr0wback-gpt-before-" OSDIR ".bin", "/private/var/root/thr0wback-gpt-before-" OSDIR ".bin"};
static const char *mnt = "/private/var/mnt/" OSDIR;           /* where step 2 mounts #5 (#6) */
#ifdef IOS2
static const char *step2_file = "/private/var/root/thr0wback-step2-ios2.txt"; /* step 2's record */
#else
static const char *step2_file = "/private/var/root/thr0wback-step2.txt"; /* step 2's record */
#endif
static const char *const newfs_at[] = {"/sbin/newfs_hfs", "/usr/sbin/newfs_hfs", NULL};
static const char *const mount_at[] = {"/sbin/mount_hfs", "/usr/sbin/mount_hfs", NULL};
#define VOLNAME   OSNAME
#define NEW_FSTAB "/dev/disk0s" SLOT_S " / hfs rw 0 1\n"

/* ---------- report ---------- */

static char rep[24576], sum[2048];
static size_t rep_len, sum_len;
static int bad; /* a !! line: not ready */

static void vadd(char *buf, size_t cap, size_t *len, const char *fmt, va_list ap) {
	int n;
	if (*len >= cap - 1) return;
	n = vsnprintf(buf + *len, cap - *len, fmt, ap);
	if (n > 0) *len += (size_t)n;
	if (*len > cap - 1) *len = cap - 1;
}

static void P(const char *fmt, ...) { /* to the report */
	va_list ap;
	va_start(ap, fmt);
	vadd(rep, sizeof rep, &rep_len, fmt, ap);
	va_end(ap);
}

static void S(const char *mark, const char *fmt, ...) { /* a summary line: "ok", "!!" or "??" */
	va_list ap;
	char line[160];
	va_start(ap, fmt);
	vsnprintf(line, sizeof line, fmt, ap);
	va_end(ap);
	if (!strcmp(mark, "!!")) bad = 1;
	if (sum_len < sizeof sum - 1) {
		int n = snprintf(sum + sum_len, sizeof sum - sum_len, " %s %s\n", mark, line);
		if (n > 0) sum_len += (size_t)n;
		if (sum_len > sizeof sum - 1) sum_len = sizeof sum - 1;
	}
}

/* ---------- numbers ---------- */

static uint16_t be16(const unsigned char *p) { return (uint16_t)((p[0] << 8) | p[1]); }
static uint32_t be32(const unsigned char *p) {
	return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}
static uint16_t le16(const unsigned char *p) { return (uint16_t)(p[0] | (p[1] << 8)); }
static uint32_t le32(const unsigned char *p) {
	return ((uint32_t)p[3] << 24) | ((uint32_t)p[2] << 16) | ((uint32_t)p[1] << 8) | p[0];
}
static uint64_t le64(const unsigned char *p) { return ((uint64_t)le32(p + 4) << 32) | le32(p); }
static void put_le32(unsigned char *p, uint32_t v) {
	p[0] = (unsigned char)v, p[1] = (unsigned char)(v >> 8), p[2] = (unsigned char)(v >> 16), p[3] = (unsigned char)(v >> 24);
}
static void put_le64(unsigned char *p, uint64_t v) {
	put_le32(p, (uint32_t)v);
	put_le32(p + 4, (uint32_t)(v >> 32));
}
static unsigned long long mb(uint64_t b) { return (unsigned long long)((b + (1u << 19)) >> 20); }
static unsigned long long U(uint64_t v) { return (unsigned long long)v; }

/* log2 of a power of two, or -1 (no division: iOS 4's armv7 has no divide instruction) */
static int lg2(uint64_t v) {
	int s = 0;
	if (v == 0 || (v & (v - 1))) return -1;
	while (!(v & 1)) {
		v >>= 1;
		s++;
	}
	return s;
}

static int all_zero(const unsigned char *p, size_t n) {
	while (n--)
		if (*p++) return 0;
	return 1;
}

static long find(const unsigned char *h, size_t hl, const char *n) {
	size_t nl = strlen(n), i;
	for (i = 0; i + nl <= hl; i++)
		if (h[i] == (unsigned char)n[0] && !memcmp(h + i, n, nl)) return (long)i;
	return -1;
}

/* ---------- disks ---------- */

typedef struct {
	const char *name; /* "disk0s2s1" */
	int fd, err;
	uint32_t bs;      /* sector size */
	uint64_t n;       /* sectors */
	uint64_t base;    /* bytes from the start of the disk below it */
	int have_n, have_base;
	uint64_t toff;    /* TEST: where it is in the image */
} disk_t;

static disk_t d0 = {.name = "disk0", .fd = -1}, d1 = {.name = "disk0s1", .fd = -1},
              d2 = {.name = "disk0s2", .fd = -1}, dv = {.name = "disk0s2s1", .fd = -1},
              dT = {.name = "disk0s" SLOT_S "", .fd = -1};

static uint64_t bytes_of(const disk_t *d) { return d->n << lg2(d->bs); }

static int dread(const disk_t *d, uint64_t off, void *buf, size_t len) {
	unsigned char *p = buf;
	if (d->fd < 0) return -1;
	off += d->toff;
	while (len > 0) {
		ssize_t r = pread(d->fd, p, len, (off_t)off);
		if (r <= 0) return -1;
		p += r;
		len -= (size_t)r;
		off += (uint64_t)r;
	}
	return 0;
}

static void *buf_new(size_t n) { /* page aligned, for the raw disks */
	void *p = valloc(n ? n : 1);
	if (p) memset(p, 0, n);
	return p;
}

/* reads bytes [off, off+len) of a disk, any alignment */
static int vread(const disk_t *d, uint64_t off, unsigned char *out, size_t len) {
	uint64_t a = off & ~(uint64_t)(d->bs - 1), end = (off + len + d->bs - 1) & ~(uint64_t)(d->bs - 1);
	unsigned char *t = buf_new((size_t)(end - a));
	int r = -1;
	if (t && !dread(d, a, t, (size_t)(end - a))) {
		memcpy(out, t + (off - a), len);
		r = 0;
	}
	free(t);
	return r;
}

/* partitions found in the main GPT */
typedef struct {
	int slot;
	uint64_t first, last, attr;
	unsigned char type[16];
	char name[37];
} part_t;
static part_t parts[32];
static int nparts;

static const part_t *slot(int n) {
	int i;
	for (i = 0; i < nparts; i++)
		if (parts[i].slot == n) return &parts[i];
	return NULL;
}

#ifdef TEST
static const char *test_img;
static uint64_t test_base; /* sectors */

static void dopen(disk_t *d) {
	struct stat st;
	const part_t *p = NULL;
	d->bs = 8192;
	d->have_n = d->have_base = 1;
	if (d != &d0 && d != &dv && !(p = slot(d == &d1 ? 1 : d == &d2 ? 2 : SLOT))) {
		d->err = ENOENT;
		return;
	}
	if ((d->fd = open(test_img, O_RDONLY)) < 0) {
		d->err = errno;
		return;
	}
	if (d == &d0) {
		fstat(d->fd, &st);
		d->n = (uint64_t)st.st_size >> 13;
	} else if (p) {
		d->toff = d->base = p->first << 13;
		d->n = p->last - p->first + 1;
	} else {
		d->toff = d2.toff + (test_base << 13);
		d->base = test_base << 13;
		d->n = d2.n - test_base;
	}
}
#else
static void dopen(disk_t *d) {
	char path[64];
	snprintf(path, sizeof path, "/dev/r%s", d->name);
	if ((d->fd = open(path, O_RDONLY)) < 0) {
		d->err = errno;
		return;
	}
	if (ioctl(d->fd, DKIOCGETBLOCKSIZE, &d->bs) != 0) d->bs = 0;
	d->have_n = ioctl(d->fd, DKIOCGETBLOCKCOUNT, &d->n) == 0;
	d->have_base = ioctl(d->fd, DKIOCGETBASE_, &d->base) == 0;
	if (lg2(d->bs) < 9 || d->bs > MAXSECT) { /* unusable sector size */
		close(d->fd);
		d->fd = -1;
		d->err = EINVAL;
	}
}
#endif

static void dclose(disk_t *d) {
	if (d->fd >= 0) close(d->fd);
	d->fd = -1;
}

/* ---------- HFS volume headers ---------- */

typedef struct {
	int ok;
	char sig[3];
	uint16_t ver;
	uint32_t attr, bsz, total, freeb, next;
	unsigned char alloc[80]; /* the allocation file's fork */
} vh_t;

static int vh_parse(const unsigned char *p, vh_t *v) {
	memset(v, 0, sizeof *v);
	if (p[0] != 'H' || (p[1] != '+' && p[1] != 'X')) return 0;
	v->sig[0] = 'H', v->sig[1] = (char)p[1];
	v->ver = be16(p + 2);
	v->attr = be32(p + 4);
	v->bsz = be32(p + 40);
	v->total = be32(p + 44);
	v->freeb = be32(p + 48);
	v->next = be32(p + 52);
	memcpy(v->alloc, p + 112, 80);
	v->ok = lg2(v->bsz) >= 9 && v->total > 0;
	return v->ok;
}

static uint64_t vh_bytes(const vh_t *v) { return (uint64_t)v->total << lg2(v->bsz); }

static void vh_line(const char *label, const vh_t *v) {
	int sh = lg2(v->bsz);
	P("%s: %s v%u%s, %u-B blocks\n", label, v->sig, v->ver, (v->attr & 0x2000) ? " journaled" : "", v->bsz);
	P(" %llu MB (%u blocks), %llu MB free\n", mb(vh_bytes(v)), v->total, mb((uint64_t)v->freeb << sh));
}

/*
 * Empty allocation blocks at the end of the volume, before its last block (which holds the backup
 * header), read from the volume's allocation bitmap. -1 if it can't be read.
 */
static int64_t free_tail(const disk_t *d, const vh_t *v) {
	uint32_t ext_s[8], ext_n[8], k;
	uint64_t have = 0, need = (((uint64_t)v->total + 7) >> 3), fb_last = (uint64_t)-1;
	int sh = lg2(v->bsz);
	int64_t b = (int64_t)v->total - 2;
	unsigned char *blk = buf_new(v->bsz);
	int64_t res = -1;
	for (k = 0; k < 8; k++) {
		ext_s[k] = be32(v->alloc + 16 + 8 * k);
		ext_n[k] = be32(v->alloc + 20 + 8 * k);
		have += ext_n[k];
	}
	if (!blk || sh < 0 || (have << sh) < need) goto out;
	while (b >= 0) {
		uint64_t byte = (uint64_t)b >> 3, fb = byte >> sh, vb = 0, start = 0, lo;
		for (k = 0; k < 8; k++) {
			if (fb < start + ext_n[k]) {
				vb = ext_s[k] + (fb - start);
				break;
			}
			start += ext_n[k];
		}
		if (k == 8) goto out;
		if (fb != fb_last && vread(d, vb << sh, blk, v->bsz)) goto out;
		fb_last = fb;
		lo = (fb << sh) << 3; /* first volume block this bitmap block covers */
		for (; b >= 0 && (uint64_t)b >= lo; b--) {
			uint64_t i = ((uint64_t)b >> 3) - (fb << sh);
			if (blk[i] & (0x80 >> (b & 7))) {
				res = (int64_t)v->total - 2 - b;
				goto out;
			}
		}
	}
	res = (int64_t)v->total - 1;
out:
	free(blk);
	return res;
}

/* ---------- 1. the partition table ---------- */

typedef struct {
	int sig, hdr_crc, ent_crc; /* found / checksums good */
	uint64_t my, alt, first, last, ent_lba;
	uint32_t count, esz, hsz;
	unsigned char *ents;
	size_t ents_len;           /* count * esz */
} gpt_t;
static gpt_t g1, g2;

static void gpt_free(gpt_t *g) {
	free(g->ents);
	memset(g, 0, sizeof *g);
}

static void gpt_read(gpt_t *g, uint64_t lba) {
	uint32_t bs = d0.bs, crc;
	unsigned char *h = buf_new(bs);
	size_t rounded;
	gpt_free(g);
	if (!h || dread(&d0, lba << lg2(bs), h, bs) || memcmp(h, "EFI PART", 8)) goto out;
	g->sig = 1;
	g->hsz = le32(h + 12);
	if (g->hsz >= 92 && g->hsz <= bs) {
		crc = le32(h + 16);
		memset(h + 16, 0, 4);
		g->hdr_crc = crc32(0, h, g->hsz) == crc;
	}
	g->my = le64(h + 24);
	g->alt = le64(h + 32);
	g->first = le64(h + 40);
	g->last = le64(h + 48);
	g->ent_lba = le64(h + 72);
	g->count = le32(h + 80);
	g->esz = le32(h + 84);
	crc = le32(h + 88);
	if (g->esz < 128 || g->esz > 4096 || (g->esz & 7) || g->count == 0 || g->count > 4096) goto out;
	g->ents_len = (size_t)g->count * g->esz;
	if (g->ents_len > MAXENT) goto out;
	rounded = (g->ents_len + bs - 1) & ~(size_t)(bs - 1);
	if (!(g->ents = buf_new(rounded)) || dread(&d0, g->ent_lba << lg2(bs), g->ents, rounded)) {
		free(g->ents);
		g->ents = NULL;
		goto out;
	}
	g->ent_crc = crc32(0, g->ents, (uInt)g->ents_len) == crc;
out:
	free(h);
}

static const unsigned char T_HFS[16] = {0x00, 0x53, 0x46, 0x48, 0x00, 0x00, 0xAA, 0x11,
                                        0xAA, 0x11, 0x00, 0x30, 0x65, 0x43, 0xEC, 0xAC};

static const char *type_name(const unsigned char *t) {
	if (!memcmp(t, T_HFS, 16)) return "HFS";
	if (t[1] == 'F' && t[2] == 'M' && t[3] == 'E') return "EMF"; /* the type spells EMF */
	return "?";
}

static void guid_str(const unsigned char *g, char *s, size_t sz) {
	snprintf(s, sz, "%08X-%04X-%04X-%02X%02X-%02X%02X%02X%02X%02X%02X", le32(g), le16(g + 4),
	         le16(g + 6), g[8], g[9], g[10], g[11], g[12], g[13], g[14], g[15]);
}

static void ent_parse(const unsigned char *e, int slotno, part_t *p) {
	uint32_t k;
	memset(p, 0, sizeof *p);
	p->slot = slotno;
	memcpy(p->type, e, 16);
	p->first = le64(e + 32);
	p->last = le64(e + 40);
	p->attr = le64(e + 48);
	for (k = 0; k < 36; k++) {
		uint16_t c = le16(e + 56 + 2 * k);
		if (!c) break;
		p->name[k] = (c >= 32 && c < 127) ? (char)c : '?';
	}
	p->name[k] = 0;
}

static void part_row(const part_t *p) {
	uint64_t n = p->last >= p->first ? p->last - p->first + 1 : 0;
	P("%2d %-7llu %-7llu %6llu %-4s %.12s\n", p->slot, U(p->first), U(p->last), mb(n << lg2(d0.bs)),
	  type_name(p->type), p->name[0] ? p->name : "-");
}

static int gpt_ok, backup_same, slotT_free;
static const part_t *p1, *p2, *p3, *pT, *pb; /* pT: ours (#5, #6); pb: Data's region ends right before it (#3; #5) */

static void check_gpt(void) {
	unsigned char *mbr;
	int i, j;
	uint32_t k;
	uint64_t used = 0;
	char gs[40];

	P("-- 1. partition table (GPT) --\n");
	P("disk: %llu x %u B = %llu MB\n", U(d0.n), d0.bs, mb(bytes_of(&d0)));
	if ((mbr = buf_new(d0.bs)) && !dread(&d0, 0, mbr, d0.bs)) {
		const unsigned char *r = mbr + 446;
		if (mbr[510] == 0x55 && mbr[511] == 0xAA)
			P("MBR: %02X%s, %u..%u\n", r[4], r[4] == 0xEE ? " (protective)" : "", le32(r + 8),
			  le32(r + 8) + le32(r + 12) - 1);
		else
			P("MBR: none\n");
	}
	free(mbr);

	gpt_read(&g1, 1);
	if (!g1.sig) {
		P("no GPT at sector 1\n");
		return;
	}
	if (g1.alt > 1 && g1.alt < d0.n) gpt_read(&g2, g1.alt);
	P("main LBA 1: header %s, slots %s\n", g1.hdr_crc ? "ok" : "BAD", g1.ent_crc ? "ok" : "BAD");
	if (g2.sig)
		P("backup LBA %llu: header %s, slots %s\n", U(g1.alt), g2.hdr_crc ? "ok" : "BAD",
		  g2.ent_crc ? "ok" : "BAD");
	else
		P("backup LBA %llu: NOT FOUND\n", U(g1.alt));
	P("slots: %u x %u B at LBA %llu", g1.count, g1.esz, U(g1.ent_lba));
	if (g2.sig) P(" + %llu", U(g2.ent_lba));
	P("\n");
	gpt_ok = g1.hdr_crc && g1.ent_crc && g1.my == 1 && g1.ents && g1.alt == d0.n - 1;
	if (!gpt_ok) return;
	backup_same = g2.sig && g2.ents && g2.ents_len == g1.ents_len && !memcmp(g1.ents, g2.ents, g1.ents_len);

	for (k = 0; k < g1.count && nparts < (int)(sizeof parts / sizeof parts[0]); k++) {
		const unsigned char *e = g1.ents + (size_t)k * g1.esz;
		if (!all_zero(e, 16)) ent_parse(e, (int)k + 1, &parts[nparts++]);
	}
	p1 = slot(1), p2 = slot(2), p3 = slot(3), pT = slot(SLOT);
#ifdef IOS2
	pb = slot(5); /* iOS 3's: iOS 2's #6 goes right before it */
	if (pb && (memcmp(pb->type, T_HFS, 16) || strcmp(pb->name, "iOS 3"))) pb = NULL;
#else
	pb = p3;
#endif
	slotT_free = g1.count >= SLOT && all_zero(g1.ents + (SLOT - 1) * (size_t)g1.esz, g1.esz);

	P(" # first   last       MB type name\n");
	for (i = 0; i < nparts; i++) {
		const part_t *p = &parts[i];
		part_row(p);
		used += p->last >= p->first ? p->last - p->first + 1 : 0;
		if (p->attr) P("   attributes %08X%08X\n", (unsigned)(p->attr >> 32), (unsigned)p->attr);
		for (j = 0; j < i; j++)
			if (p->first <= parts[j].last && parts[j].first <= p->last) P("   OVERLAPS #%d!\n", parts[j].slot);
	}
	for (i = 0; i < nparts; i++) { /* each type once */
		for (j = 0; j < i; j++)
			if (!memcmp(parts[j].type, parts[i].type, 16)) break;
		if (j < i) continue;
		guid_str(parts[i].type, gs, sizeof gs);
		P(" %s %s\n", type_name(parts[i].type), gs);
	}
	P("usable %llu..%llu, not in a slot: %llu\n", U(g1.first), U(g1.last),
	  U(g1.last >= g1.first ? g1.last - g1.first + 1 - used : 0));
	if (g2.sig && g2.ents && !backup_same) {
		P("backup copy, slots that differ:\n");
		for (k = 0; k < g1.count && k < g2.count; k++) {
			const unsigned char *a = g1.ents + (size_t)k * g1.esz, *b = g2.ents + (size_t)k * g2.esz;
			part_t q;
			if (!memcmp(a, b, g1.esz < g2.esz ? g1.esz : g2.esz)) continue;
			if (!memcmp(a, b, 16) && !memcmp(a + 32, b + 32, 96)) {
				P("%2u same, but its ID differs\n", k + 1);
				continue;
			}
			if (all_zero(b, 16)) {
				P("%2u (empty)\n", k + 1);
				continue;
			}
			ent_parse(b, (int)k + 1, &q);
			part_row(&q);
		}
	}
}

/* ---------- 2. the kernel's view ---------- */

#ifndef TEST
typedef mach_port_t io_obj;
static void iokit_chain(const char *bsd) {
	void *h = dlopen("/System/Library/Frameworks/IOKit.framework/IOKit", RTLD_LAZY);
	void *(*match)(mach_port_t, uint32_t, const char *);
	io_obj (*get)(mach_port_t, void *);
	kern_return_t (*parent)(io_obj, const char *, io_obj *);
	kern_return_t (*cls)(io_obj, char *);
	kern_return_t (*rel)(io_obj);
	io_obj o, up;
	char name[128], line[64];
	int depth = 0;
	size_t len = 0;
	if (!h) {
		P("IOKit: can't load\n");
		return;
	}
	*(void **)&match = dlsym(h, "IOBSDNameMatching");
	*(void **)&get = dlsym(h, "IOServiceGetMatchingService");
	*(void **)&parent = dlsym(h, "IORegistryEntryGetParentEntry");
	*(void **)&cls = dlsym(h, "IOObjectGetClass");
	*(void **)&rel = dlsym(h, "IOObjectRelease");
	if (!match || !get || !parent || !cls || !rel) {
		P("IOKit: functions missing\n");
		return;
	}
	o = get(MACH_PORT_NULL, match(MACH_PORT_NULL, 0, bsd));
	P("%s's drivers, upwards:\n", bsd);
	line[0] = 0;
	while (o && depth < 9) {
		if (cls(o, name) == KERN_SUCCESS) {
			if (len && len + strlen(name) + 3 > 44) {
				P(" %s\n", line);
				len = 0;
			}
			len += (size_t)snprintf(line + len, sizeof line - len, "%s%s", len ? " < " : "", name);
		}
		if (parent(o, "IOService", &up) != KERN_SUCCESS) up = 0;
		rel(o);
		o = up;
		depth++;
	}
	if (len) P(" %s\n", line);
	if (!depth) P(" (not found)\n");
}
#endif

static void kline(const disk_t *d, const disk_t *below) {
	if (d->fd < 0) {
		P("%-9s can't open: %s\n", d->name, strerror(d->err));
		return;
	}
	P("%-9s %8llu", d->name, d->have_n ? U(d->n) : 0ULL);
	if (!below) P(" x %u B\n", d->bs);
	else if (!d->have_base) P(", start not given\n");
	else if (below->bs && !(d->base & (below->bs - 1))) P(", at %llu of %s\n", U(d->base >> lg2(below->bs)), below->name);
	else P(", at byte %llu of %s\n", U(d->base), below->name);
}

static int matches(const disk_t *d, const part_t *p) {
	return p && d->fd >= 0 && d->have_n && d->have_base && bytes_of(d) == (p->last - p->first + 1) << lg2(d0.bs) &&
	       d->base == p->first << lg2(d0.bs);
}

static void check_kernel(void) {
	P("-- 2. what the kernel says (sectors) --\n");
	kline(&d0, NULL);
	kline(&d1, &d0);
	kline(&d2, &d0);
	kline(&dv, &d2);
	if (pT) kline(&dT, &d0);
	if (p1) P("disk0s1 matches the GPT: %s\n", matches(&d1, p1) ? "yes" : "NO");
	if (p2) P("disk0s2 matches the GPT: %s\n", matches(&d2, p2) ? "yes" : "NO");
	if (pT && dT.fd >= 0) P("disk0s" SLOT_S " matches the GPT: %s\n", matches(&dT, pT) ? "yes" : "NO");
#ifndef TEST
	iokit_chain("disk0s2s1");
#endif
}

/* ---------- 3. the end of Data ---------- */

static vh_t vvar;
static uint64_t fs_bytes, data_bytes, gap; /* var's filesystem, Data, Data left after the filesystem */
static int layout_ok;

/* what a raw sector holds, without showing its bytes (after step 1 it can hold old file data) */
static void look(const char *label, const unsigned char *s, uint32_t bs) {
	static const char *const magic[] = {"EMF", "LwVM", "EFI PART", "H+", "HX"};
	uint32_t i, zero = 0;
	int k, lines = 0;
	for (i = 0; i < bs; i++)
		if (!s[i]) zero++;
	if (zero == bs) {
		P("%s: empty (all 0)\n", label);
		return;
	}
	P("%s: %u/%u bytes 0\n", label, zero, bs);
	for (k = 0; k < (int)(sizeof magic / sizeof magic[0]) && lines < 2; k++) {
		long at = find(s, bs, magic[k]);
		if (at >= 0 && (k < 3 || at == 1024)) {
			P(" \"%s\" at byte %ld\n", magic[k], at);
			lines++;
		}
	}
}

#ifdef TEST
static uint64_t mounted_size(void) { return 0; }
#else
/* var's size as the mounted filesystem has it: the header on the disk can lag behind for a while */
static uint64_t mounted_size(void) {
	struct statfs s;
	return statfs(VAR, &s) == 0 ? (uint64_t)s.f_blocks * (uint64_t)s.f_bsize : 0;
}
#endif

static void check_layout(void) {
	unsigned char h[512], *a = NULL, *b = NULL;
	uint32_t bs = d2.bs;
	uint64_t m;
	P("-- 3. the end of Data --\n");
	if (d2.fd < 0 || dv.fd < 0 || !d2.have_n || !dv.have_n || !dv.have_base || dv.bs != bs) {
		P("can't compare Data and var's disk\n");
		return;
	}
	data_bytes = bytes_of(&d2);
	P("var's disk: Data from byte %llu,\n %s\n", U(dv.base),
	  dv.base + bytes_of(&dv) == data_bytes ? "to Data's end" : "NOT to Data's end");
	if (vread(&dv, 1024, h, 512) || !vh_parse(h, &vvar)) {
		P("var: no HFS header on its disk\n");
		return;
	}
	fs_bytes = vh_bytes(&vvar);
	if ((m = mounted_size()) != 0 && m != fs_bytes) {
		P("var: %llu MB mounted, header says %llu\n (the disk catches up soon)\n", mb(m), mb(fs_bytes));
		fs_bytes = m;
	}
	if (dv.base + fs_bytes > data_bytes) {
		P("var's filesystem is BIGGER than Data\n");
		return;
	}
	gap = data_bytes - dv.base - fs_bytes;
	P("its filesystem ends %llu sector(s)\n before Data's end\n", U(gap >> lg2(bs)));
	if (!(a = buf_new(bs)) || !(b = buf_new(bs))) goto out;
	if (!dread(&d2, data_bytes - bs, a, bs)) look("Data's last sector (raw)", a, bs);
	if (!dread(&d2, 0, a, bs) && !dread(&dv, 0, b, bs))
		P("var's sectors %s raw Data's%s\n", memcmp(a, b, bs) ? "!=" : "=", memcmp(a, b, bs) ? " (encrypted)" : "");
	layout_ok = dv.base + bytes_of(&dv) <= data_bytes && (vvar.attr & 0x2000);
out:
	free(a);
	free(b);
}

/* ---------- 4. the volumes ---------- */

static int64_t var_tail = -1; /* blocks */
static uint64_t os_need;    /* bytes the iOS 3 folder needs on an 8 KB-block volume */
static int os_found, os_launchd;

static uint64_t seen_tab[16384];
static int seen(uint64_t ino) { /* hard links: count each file once */
	uint32_t m = sizeof seen_tab / sizeof seen_tab[0] - 1, h = (uint32_t)(ino * 2654435761u) & m, n = 0;
	while (seen_tab[h] && n++ <= m) {
		if (seen_tab[h] == ino + 1) return 1;
		h = (h + 1) & m;
	}
	if (n <= m) seen_tab[h] = ino + 1;
	return 0;
}

typedef struct {
	uint64_t files, links, dirs, other, blocks, errs, bytes;
} scan_t;
static scan_t os_scan;

static void scan_dir(const char *path, dev_t dev, scan_t *s, int depth) {
	DIR *d = opendir(path);
	struct dirent *e;
	struct stat st;
	char sub[1024];
	if (!d) {
		s->errs++;
		return;
	}
	while ((e = readdir(d)) != NULL) {
		if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
		if ((size_t)snprintf(sub, sizeof sub, "%s/%s", path, e->d_name) >= sizeof sub || lstat(sub, &st)) {
			s->errs++;
			continue;
		}
		if (st.st_dev != dev) continue; /* something mounted here */
		if (S_ISDIR(st.st_mode)) {
			s->dirs++;
			if (depth < 64) scan_dir(sub, dev, s, depth + 1);
		} else if (S_ISREG(st.st_mode)) {
			if (st.st_nlink > 1 && seen((uint64_t)st.st_ino)) continue;
			s->files++;
			s->bytes += (uint64_t)st.st_size;
			s->blocks += ((uint64_t)st.st_size + 8191) >> 13;
		} else if (S_ISLNK(st.st_mode)) {
			s->links++;
			s->blocks++; /* HFS keeps a link's target in a block of its own */
		} else
			s->other++;
	}
	closedir(d);
}

static void check_os(void) {
	struct stat st;
	scan_t s;
	char path[1024], line[160];
	FILE *f;
	int n = 0;
	P(OSNAME " folder %s:\n", os_dir);
	if (stat(os_dir, &st) != 0 || !S_ISDIR(st.st_mode)) {
		P(" not there\n");
		return;
	}
	memset(&s, 0, sizeof s);
	scan_dir(os_dir, st.st_dev, &s, 0);
	/* files + catalog (about 1 KB per entry) + journal and the rest */
	os_need = (s.blocks << 13) + ((s.files + s.links + s.dirs + s.other) << 10) + (32u << 20);
	os_found = 1;
	os_scan = s;
	P(" %llu files, %llu links, %llu folders\n", U(s.files), U(s.links), U(s.dirs));
	P(" needs about %llu MB%s\n", mb(os_need), s.errs ? " (some unreadable)" : "");
	snprintf(path, sizeof path, "%s/sbin/launchd", os_dir);
	if (lstat(path, &st) == 0 && S_ISREG(st.st_mode)) os_launchd = 1;
	else P(" no /sbin/launchd!\n");
	snprintf(path, sizeof path, "%s/private/etc/fstab", os_dir);
	if ((f = fopen(path, "r")) != NULL) {
		while (fgets(line, sizeof line, f) && n < 4) {
			line[strcspn(line, "\r\n")] = 0;
			if (!line[0]) continue;
			P(" fstab: %.36s\n", line);
			n++;
		}
		fclose(f);
	} else
		P(" no /etc/fstab\n");
}

static void check_volumes(void) {
	unsigned char h[512];
	vh_t v;
	P("-- 4. volumes --\n");
	if (d1.fd >= 0 && !vread(&d1, 1024, h, 512) && vh_parse(h, &v)) vh_line("/", &v);
	else P("/: no HFS header on disk0s1\n");
	if (vvar.ok) {
		vh_line("var", &vvar);
		P(" backup header at its end: %s\n",
		  !vread(&dv, fs_bytes - 1024, h, 512) && h[0] == 'H' && (h[1] == '+' || h[1] == 'X') ? "yes" : "NO");
		var_tail = free_tail(&dv, &vvar);
		if (var_tail >= 0) P(" empty at its end: %llu MB\n", mb((uint64_t)var_tail << lg2(vvar.bsz)));
		else P(" empty at its end: can't tell\n");
		P(" new data goes to: %llu MB from its start\n", mb((uint64_t)vvar.next << lg2(vvar.bsz)));
	} else
		P("var: no HFS header on disk0s2s1\n");
#ifndef TEST
	{
		struct statfs s;
		if (statfs(VAR, &s) == 0) P(" df: %llu of %llu MB free\n", mb((uint64_t)s.f_bavail * s.f_bsize), mb((uint64_t)s.f_blocks * s.f_bsize));
	}
#endif
	check_os();
}

/* ---------- 5. boot settings ---------- */

static void check_nvram(void) {
#ifndef TEST
	static const char *const vars[] = {"auto-boot", "boot-partition", "boot-path", "boot-command", "boot-args"};
	unsigned i;
	P("-- 5. boot settings (NVRAM) --\n");
	if (access("/usr/sbin/nvram", X_OK) != 0) {
		P(" /usr/sbin/nvram not found\n");
		return;
	}
	for (i = 0; i < sizeof vars / sizeof vars[0]; i++) {
		char cmd[96], line[256], *v;
		FILE *f;
		snprintf(cmd, sizeof cmd, "/usr/sbin/nvram %s 2>/dev/null", vars[i]);
		if ((f = popen(cmd, "r")) != NULL && fgets(line, sizeof line, f)) {
			line[strcspn(line, "\r\n")] = 0;
			v = strchr(line, '\t');
			P(" %s = %.30s\n", vars[i], v ? v + 1 : line);
		} else
			P(" %s: not set\n", vars[i]);
		if (f) pclose(f);
	}
#endif
}

/* what the kernel itself was started with: its boot-args, and how it chose its root disk */
static void check_kernel_boot(void) {
#ifndef TEST
	char ba[256];
	size_t len = sizeof ba - 1;
	void *h = dlopen("/System/Library/Frameworks/IOKit.framework/IOKit", RTLD_LAZY);
	mach_port_t (*from_path)(mach_port_t, const char *) = NULL;
	kern_return_t (*getprop)(mach_port_t, const char *, char *, uint32_t *) = NULL;
	kern_return_t (*rel)(mach_port_t) = NULL;
	static char rm[4096];
	uint32_t size = sizeof rm - 1;
	mach_port_t o = 0;
	const char *k;
	memset(ba, 0, sizeof ba);
	if (sysctlbyname("kern.bootargs", ba, &len, NULL, 0) != 0) P(" kernel's boot-args: can't read\n");
	else if (!ba[0]) P(" kernel got boot-args: none\n");
	else {
		size_t i, n = strlen(ba);
		for (i = 0; i < n; i++)
			if (ba[i] < 32 || ba[i] > 126) ba[i] = '?';
		P(" kernel got boot-args:\n");
		for (i = 0; i < n && i < 120; i += 40) P("  %.40s\n", ba + i);
	}
	if (h) {
		*(void **)&from_path = dlsym(h, "IORegistryEntryFromPath");
		*(void **)&getprop = dlsym(h, "IORegistryEntryGetProperty");
		*(void **)&rel = dlsym(h, "IOObjectRelease");
	}
	if (!from_path || !getprop || !rel || !(o = from_path(MACH_PORT_NULL, "IODeviceTree:/chosen"))) {
		P(" root-matching: can't read\n");
		return;
	}
	memset(rm, 0, sizeof rm);
	if (getprop(o, "root-matching", rm, &size) != KERN_SUCCESS) P(" root-matching: not set\n");
	else if ((k = strstr(rm, "Partition ID")) && (k = strstr(k, "<integer")) && (k = strchr(k, '>')))
		P(" root-matching: Partition ID %ld\n", strtol(k + 1, NULL, 10));
	else {
		uint32_t i;
		for (i = 0; rm[i]; i++)
			if (rm[i] < 32 || rm[i] > 126) rm[i] = '.';
		P(" root-matching: %.28s\n", rm);
	}
	rel(o);
#endif
}

/* ---------- 6. mounts ---------- */

static void check_mounts(void) {
#ifndef TEST
	struct statfs *m;
	int n = getfsstat(NULL, 0, MNT_NOWAIT), i;
	P("-- 6. mounted --\n");
	if (n <= 0 || !(m = calloc((size_t)n, sizeof *m))) {
		P("can't list\n");
		return;
	}
	n = getfsstat(m, n * (int)sizeof *m, MNT_NOWAIT);
	for (i = 0; i < n; i++) {
		const char *from = m[i].f_mntfromname;
		if (!strncmp(from, "/dev/", 5)) from += 5;
		P(" %s on %s (%s%s)\n", from, m[i].f_mntonname, m[i].f_fstypename, (m[i].f_flags & MNT_RDONLY) ? ", ro" : "");
	}
	free(m);
#endif
}

/* ---------- 7. the plan and where we are ---------- */

enum { ST_OTHER, ST_TODO, ST_HALF, ST_DONE };
static int state, kernel_new; /* kernel_new: the kernel already uses the new table */
static uint64_t nT, region_last, new_last, fs_target; /* sectors, sectors, sectors, bytes */
static uint64_t need_tail;                            /* bytes */

static void plan(void) {
	int sh = lg2(d0.bs);
	uint64_t ios3 = (uint64_t)OS_MB << 20, new_data, end, dlast, ddata;
	need_tail = ((uint64_t)(OS_MB + MARGIN_MB) << 20);
	nT = ios3 >> sh;
	P("-- 7. step 1 (" TOOL " make) --\n");
	state = ST_OTHER;
#ifdef IOS2
	if (gpt_ok && layout_ok && !pb) {
		P("no plan: iOS 3's #5 isn't there\n (iOS 2's #6 goes right before it)\n");
		return;
	}
#endif
	if (!gpt_ok || !p2 || !pb || strcmp(type_name(p2->type), "EMF") || p2->last >= pb->first ||
	    pb->first <= p2->first + nT + nT || !layout_ok) {
		P("no plan: the layout isn't as expected\n");
		return;
	}
	region_last = pb->first - 1; /* Data, and later Data + #5, end right before #3 (iOS 2: Data + #6, before #5) */
	new_last = region_last - nT;
	new_data = (new_last - p2->first + 1) << sh; /* Data's size after step 1, bytes */
	end = dv.base + fs_bytes;                     /* where var's filesystem ends in Data */
	dlast = new_last, ddata = new_data;           /* where Data ends once step 1 is done */
#ifndef IOS2
	{ /* (0.1.11) iOS 2's #6, 2 GB, may sit between Data and #5 (ios2_disk make): Data ends before it */
		const part_t *p6 = slot(6);
		if (p6 && !memcmp(p6->type, T_HFS, 16) && !strcmp(p6->name, "iOS 2") && p6->last == new_last && p6->first > p2->first + 1)
			dlast = p6->first - 1, ddata = (dlast - p2->first + 1) << sh;
	}
#endif
	if (!pT && p2->last == region_last && matches(&d2, p2)) {
		if (gap < SMALL && end - ios3 <= new_data) state = ST_TODO, fs_target = fs_bytes - ios3;
		else if (end <= new_data && new_data - end < SMALL) state = ST_HALF, fs_target = fs_bytes;
	} else if (pT && p2->last == dlast && pT->first == new_last + 1 && pT->last == region_last &&
	           !memcmp(pT->type, T_HFS, 16) && end <= ddata && ddata - end < SMALL) {
		state = ST_DONE, fs_target = fs_bytes;
		kernel_new = matches(&d2, p2) && matches(&dT, pT);
	}
	if (state == ST_OTHER) {
		P("no plan: Data, #" SLOT_S " and var don't fit\n any known stage of step 1\n");
		return;
	}
	if (state == ST_DONE) {
		P("step 1 is DONE: #" SLOT_S " %llu..%llu\n", U(new_last + 1), U(region_last));
		P("next: step 2, " OSNAME " onto #" SLOT_S "\n");
		return;
	}
	if ((fs_target & 8191) || lg2(vvar.bsz) < 0 || (fs_target & (vvar.bsz - 1))) {
		P("no plan: var's new size is uneven\n");
		state = ST_OTHER;
		return;
	}
	P(OSNAME " gets %llu sectors = %u MB\n", U(nT), OS_MB);
	P("var: %llu -> %llu MB%s\n", mb(fs_bytes + (state == ST_HALF ? ios3 : 0)), mb(fs_target),
	  state == ST_HALF ? " (done)" : "");
	P(" = %llu bytes\n", U(fs_target));
	P("Data: %llu..%llu -> ..%llu\n", U(p2->first), U(p2->last), U(new_last));
	P("new #" SLOT_S " (" OSNAME "): %llu..%llu\n", U(new_last + 1), U(region_last));
	P(UNTOUCHED ": not touched\n");
}

/* ---------- 8. step 2 ---------- */

enum { S2_NA, S2_TODO, S2_DONE };
static int s2, sT_mounted, sT_ours; /* sT_ours: it is mounted where step 2 mounts it */
static const char *newfs_tool, *mount_tool;

static const char *find_tool(const char *const *at) {
#ifdef TEST
	return at[0];
#else
	for (; *at; at++)
		if (access(*at, X_OK) == 0) return *at;
	return NULL;
#endif
}

/* where /dev/<name> is mounted, if it is */
static int mounted_on(const char *dev, char *on, size_t sz) {
#ifdef TEST
	(void)dev, (void)on, (void)sz;
	return 0;
#else
	struct statfs *m;
	int n = getfsstat(NULL, 0, MNT_NOWAIT), i, found = 0;
	if (n <= 0 || !(m = calloc((size_t)n, sizeof *m))) return 0;
	n = getfsstat(m, n * (int)sizeof *m, MNT_NOWAIT);
	for (i = 0; i < n && !found; i++)
		if (!strcmp(m[i].f_mntfromname, dev)) {
			snprintf(on, sz, "%s", m[i].f_mntonname);
			found = 1;
		}
	free(m);
	return found;
#endif
}

/* step 2's record: the volume it filled (by its creation date) and what it copied */
typedef struct {
	unsigned long created;
	unsigned long long files, bytes;
} rec_t;

static int rec_read(rec_t *r) {
	FILE *f = fopen(step2_file, "r");
	int n = 0;
	if (f) {
		n = fscanf(f, "created %lx files %llu bytes %llu", &r->created, &r->files, &r->bytes);
		fclose(f);
	}
	return n == 3;
}

static void check_step2(void) {
	unsigned char h[512];
	char on[1024];
	vh_t v;
	rec_t r;
	P("-- 8. step 2 (" TOOL " install) --\n");
	s2 = S2_NA;
	newfs_tool = find_tool(newfs_at);
	mount_tool = find_tool(mount_at);
	if (state != ST_DONE || !kernel_new || dT.fd < 0) {
		P("first step 1 and a restart\n");
		return;
	}
	s2 = S2_TODO;
	if ((sT_mounted = mounted_on("/dev/disk0s" SLOT_S "", on, sizeof on)) != 0) {
		sT_ours = !strcmp(on, mnt);
		P("disk0s" SLOT_S " is mounted on\n %.40s\n", on);
	}
	if (!vread(&dT, 1024, h, 512) && vh_parse(h, &v)) {
		vh_line("disk0s" SLOT_S "", &v);
		if (rec_read(&r) && r.created == (unsigned long)be32(h + 16)) {
			s2 = S2_DONE;
			P(" " OSNAME " copied and checked:\n %llu files, %llu MB\n", r.files, mb(r.bytes));
		} else
			P(" (not a finished step 2)\n");
	} else
		P("disk0s" SLOT_S ": empty, no filesystem yet\n");
	P("newfs_hfs: %s\nmount_hfs: %s\n", newfs_tool ? newfs_tool : "NOT FOUND", mount_tool ? mount_tool : "NOT FOUND");
}

static void summarize(void) {
	sum_len = 0;
	sum[0] = 0;
	bad = 0;
	if (d0.fd < 0) {
		S("!!", "can't open the disk: %s", strerror(d0.err));
		return;
	}
	if (!gpt_ok) S("!!", "main partition table: missing or bad");
	else S("ok", "main partition table good");
	if (gpt_ok && !backup_same) S("??", "backup copy differs (kernel uses main)");
	if (!layout_ok) S("!!", "var's disk/filesystem: unexpected");
	if (state == ST_OTHER) {
#ifdef IOS2
		if (gpt_ok && layout_ok && !pb) S("!!", "iOS 3's #5 isn't there: make it first");
		else
#endif
		if (gpt_ok && layout_ok) S("!!", "Data/#" SLOT_S "/var: not a known stage of step 1");
		return;
	}
	if (state == ST_DONE) {
		S("ok", "#" SLOT_S " (" OSNAME "): %llu MB, right after Data", mb((region_last - new_last) << lg2(d0.bs)));
		S("ok", "var's filesystem fits in the new Data");
		if (kernel_new) S("ok", "kernel sees the new Data and disk0s" SLOT_S "");
		else S("!!", "kernel has the old layout: restart");
		if (s2 == S2_DONE) {
			S("ok", "step 2: " OSNAME " is on #" SLOT_S ", checked");
			return; /* the folder isn't needed any more */
		}
		if (sT_mounted && !sT_ours) S("!!", "disk0s" SLOT_S " is mounted (see page 5)");
		if (s2 == S2_TODO && !newfs_tool) S("!!", "newfs_hfs not found");
		if (s2 == S2_TODO && !mount_tool) S("!!", "mount_hfs not found");
	} else {
		S("ok", "slot " SLOT_S " is free");
		if (state == ST_HALF) S("ok", "var already %u MB smaller", OS_MB);
		else if (var_tail < 0) S("!!", "end of var: can't read its free space");
		else S(((uint64_t)var_tail << lg2(vvar.bsz)) >= need_tail ? "ok" : "!!", "end of var empty: %llu MB (need %u)",
		       mb((uint64_t)var_tail << lg2(vvar.bsz)), OS_MB + MARGIN_MB);
	}
	if (!os_found && state != ST_DONE) S("--", OSNAME " folder: not there yet (step 2 needs it)"); /* (0.1.10: step 1 first, from the app) */
	else if (!os_found) S("!!", OSNAME " folder not found");
	else if (!os_launchd) S("!!", OSNAME " folder: no /sbin/launchd");
	else S(os_need <= ((uint64_t)OS_MB << 20) - (64u << 20) ? "ok" : "!!", OSNAME " folder: needs %llu of %u MB",
	       mb(os_need), OS_MB);
}

static const char *result(void) {
	if (state == ST_DONE && bad) return "step 1 done, but see !!";
	if (state == ST_DONE && s2 == S2_DONE) return "step 2 is DONE (" OSNAME " is on #" SLOT_S ")";
	if (state == ST_DONE && s2 == S2_TODO) return "READY for step 2 (" TOOL " install)";
	if (state == ST_DONE) return "step 1 is DONE";
	if (bad) return "NOT READY for step 1 (see !!)";
	if (state == ST_HALF) return "step 1 half done: run " TOOL " make";
	return "READY for step 1 (" TOOL " make)";
}

static void gather(void) {
#ifndef TEST
	sync(); /* so what's on the disk is current */
#endif
	dopen(&d0);
	if (d0.fd < 0) {
		P("can't open disk0: %s\n", strerror(d0.err));
		summarize();
		return;
	}
	check_gpt();
	dopen(&d1);
	dopen(&d2);
	dopen(&dv);
	if (pT) dopen(&dT);
	check_kernel();
	check_layout();
	check_volumes();
	check_nvram();
	check_kernel_boot();
	check_mounts();
	plan();
	check_step2();
	summarize();
}

static void close_all(void) {
	dclose(&d0), dclose(&d1), dclose(&d2), dclose(&dv), dclose(&dT);
}

/* ---------- step 1 ---------- */

static int file_put(const char *path, const unsigned char *b, size_t n) {
	unsigned char *c = malloc(n);
	int fd = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0600), ok = 0;
	if (fd >= 0 && write(fd, b, n) == (ssize_t)n && fsync(fd) == 0) ok = 1;
	if (fd >= 0) close(fd);
	if (ok && c && (fd = open(path, O_RDONLY)) >= 0) {
		ok = read(fd, c, n) == (ssize_t)n && !memcmp(b, c, n);
		close(fd);
	} else
		ok = 0;
	free(c);
	return ok;
}

#ifdef TEST
/* stands in for the system's resize: rewrites the fake volume's headers */
static int fs_resize(uint64_t bytes) {
	unsigned char h[512], z[512];
	int fd = open(test_img, O_RDWR), r = -1;
	uint64_t vo = d2.toff + dv.base, nb = bytes >> lg2(vvar.bsz);
	memset(z, 0, sizeof z);
	if (fd >= 0 && pread(fd, h, 512, (off_t)(vo + 1024)) == 512) {
		h[44] = (unsigned char)(nb >> 24), h[45] = (unsigned char)(nb >> 16), h[46] = (unsigned char)(nb >> 8), h[47] = (unsigned char)nb;
		if (pwrite(fd, h, 512, (off_t)(vo + 1024)) == 512 && pwrite(fd, z, 512, (off_t)(vo + fs_bytes - 1024)) == 512 &&
		    pwrite(fd, h, 512, (off_t)(vo + bytes - 1024)) == 512)
			r = 0;
	}
	if (fd >= 0) close(fd);
	return r;
}
static uint64_t fs_size_now(void) {
	unsigned char h[512];
	vh_t v;
	return !vread(&dv, 1024, h, 512) && vh_parse(h, &v) ? vh_bytes(&v) : 0;
}
#else
static int fs_resize(uint64_t bytes) { return fsctl(VAR, RESIZE, &bytes, 0); }
static uint64_t fs_size_now(void) { return mounted_size(); }
#endif

static int random_bytes(unsigned char *b, size_t n) {
	int fd = open("/dev/urandom", O_RDONLY), ok;
	ok = fd >= 0 && read(fd, b, n) == (ssize_t)n;
	if (fd >= 0) close(fd);
	return ok;
}

/* the new main table (header sector + slot sectors, as on the disk), made from the current one */
static unsigned char *new_table(const unsigned char *old, size_t n) {
	uint32_t bs = d0.bs, esz = g1.esz;
	unsigned char *t = buf_new(n), *e, *e5;
	static const char name[] = OSNAME;
	size_t k;
	if (!t) return NULL;
	memcpy(t, old, n);
	e = t + bs, e5 = e + (SLOT - 1) * (size_t)esz;
	put_le64(e + esz + 40, new_last); /* slot 2, Data: ends 1 GB earlier */
	memcpy(e5, T_HFS, 16);            /* slot 5 (6): Apple HFS, like #1 */
	if (!random_bytes(e5 + 16, 16)) {
		free(t);
		return NULL;
	}
	e5[16 + 7] = (unsigned char)((e5[16 + 7] & 0x0F) | 0x40); /* a version 4 (random) ID */
	e5[16 + 8] = (unsigned char)((e5[16 + 8] & 0x3F) | 0x80);
	put_le64(e5 + 32, new_last + 1);
	put_le64(e5 + 40, region_last);
	for (k = 0; name[k]; k++) e5[56 + 2 * k] = (unsigned char)name[k];
	put_le32(t + 88, (uint32_t)crc32(0, e, (uInt)g1.ents_len));
	put_le32(t + 16, 0);
	put_le32(t + 16, (uint32_t)crc32(0, t, g1.hsz));
	return t;
}

/* checks the new table on its own, byte by byte against the old one */
static int table_ok(const unsigned char *old, const unsigned char *t, size_t n) {
	uint32_t bs = d0.bs, esz = g1.esz, crc;
	size_t i, s2 = bs + esz + 40, s5 = bs + (SLOT - 1) * (size_t)esz;
	unsigned char h[512];
	const unsigned char *e = t + bs, *e5 = e + (SLOT - 1) * (size_t)esz;
	uint32_t k;
	for (i = 0; i < n; i++) {
		if (old[i] == t[i]) continue;
		if ((i >= 16 && i < 20) || (i >= 88 && i < 92) || (i >= s2 && i < s2 + 8) || (i >= s5 && i < s5 + esz)) continue;
		return 0; /* a byte changed that shouldn't */
	}
	if (g1.hsz > sizeof h) return 0;
	memcpy(h, t, g1.hsz);
	crc = le32(h + 16);
	memset(h + 16, 0, 4);
	if (crc32(0, h, g1.hsz) != crc || crc32(0, e, (uInt)g1.ents_len) != le32(t + 88)) return 0;
	if (le64(e + esz + 32) != p2->first || le64(e + esz + 40) != new_last || memcmp(e5, T_HFS, 16) ||
	    le64(e5 + 32) != new_last + 1 || le64(e5 + 40) != region_last || le64(e5 + 48) != 0)
		return 0;
	for (k = 0; k < g1.count; k++) { /* #5 overlaps no other slot, and stays inside the usable area */
		const unsigned char *x = e + (size_t)k * esz;
		if (k == SLOT - 1 || all_zero(x, 16)) continue;
		if (le64(x + 32) <= region_last && new_last + 1 <= le64(x + 40)) return 0;
	}
	return region_last <= g1.last && new_last + 1 >= g1.first;
}

static int ask_yes(void) {
	char line[64];
	printf("Type yes and press return to start: ");
	if (!fgets(line, sizeof line, stdin)) return 0;
	line[strcspn(line, "\r\n")] = 0;
	return (line[0] == 'y' || line[0] == 'Y') && (line[1] == 'e' || line[1] == 'E') &&
	       (line[2] == 's' || line[2] == 'S') && !line[3];
}

#define STEP(s) (what = (s), errno = 0)

static int make(void) {
	uint32_t bs;
	size_t tlen = 0;
	unsigned char *old = NULL, *nt = NULL, *chk = NULL;
	int fd = -1, two, table = 0; /* table: 0 untouched, 1 being written, 2 new and read back */
	const char *what = "";

	printf("" TOOL " %s make (step 1: %u MB for " OSNAME ")\n", VERSION, OS_MB);
	gather();
	bs = d0.bs; /* known once the disk is open */
	if (state == ST_DONE) {
		printf("Step 1 is already done.\n%s", sum);
		if (!kernel_new) printf("Restart the phone, then run " TOOL ".\n");
		return 0;
	}
	if (bad || (state != ST_TODO && state != ST_HALF)) {
		printf("NOT STARTED, because:\n%sRun " TOOL " and send me its pages.\n", sum);
		return 1;
	}
	printf("Checks: ok. It will:\n");
	printf("1. save the partition table to\n   %s\n", saved[0]);
	if (state == ST_TODO)
		printf("2. shrink /private/var: %llu -> %llu MB\n   (its last %llu MB is empty: no file moves)\n",
		       mb(fs_bytes), mb(fs_target), mb((uint64_t)var_tail << lg2(vvar.bsz)));
	else
		printf("2. /private/var: already %llu MB\n", mb(fs_bytes));
	printf("3. partition table (main copy):\n   Data %llu..%llu -> ..%llu\n", U(p2->first), U(p2->last), U(new_last));
	printf("   new #" SLOT_S " %llu..%llu = %u MB\n   " UNTOUCHED ": untouched\n", U(new_last + 1), U(region_last), OS_MB);
	if (!ask_yes()) {
		printf("Nothing done.\n");
		return 1;
	}

	/* 1. save the table as it is now (still the original one: it is changed last) and make the new one */
	STEP("1 (saving the partition table)");
	tlen = bs + ((g1.ents_len + bs - 1) & ~(size_t)(bs - 1));
	if (g1.ent_lba != 2 || !(old = buf_new(tlen)) || dread(&d0, (uint64_t)bs, old, tlen) || memcmp(old + bs, g1.ents, g1.ents_len))
		goto fail;
	if (!file_put(saved[0], old, tlen)) goto fail;
	two = file_put(saved[1], old, tlen);
	printf("1. saved (%llu KB%s), read back ok\n", U(tlen >> 10), two ? ", 2 copies" : "");
	STEP("1 (making the new partition table)");
	if (!(nt = new_table(old, tlen)) || !table_ok(old, nt, tlen) || !(chk = buf_new(tlen))) goto fail;

	/* 2. shrink the filesystem, only if its end is still empty */
	if (state == ST_TODO) {
		unsigned char h[512];
		vh_t v;
		int64_t tail;
		STEP("2 (checking the end of var again)");
		sync();
		sleep(1);
		if (vread(&dv, 1024, h, 512) || !vh_parse(h, &v) || vh_bytes(&v) != fs_bytes) goto fail;
		tail = free_tail(&dv, &v);
		if (tail < 0 || ((uint64_t)tail << lg2(v.bsz)) < need_tail) {
			printf("2. the end of var isn't empty enough\n   now (%lld MB). Nothing was changed.\n",
			       tail < 0 ? -1LL : (long long)mb((uint64_t)tail << lg2(v.bsz)));
			goto out;
		}
		STEP("2 (shrinking /private/var)");
		printf("2. shrinking /private/var...");
		if (fs_resize(fs_target) != 0) {
			printf("\n");
			goto fail;
		}
		STEP("2 (checking var's new size)");
		if (fs_size_now() != fs_target) {
			printf("\n");
			goto fail;
		}
		printf(" done: %llu MB\n", mb(fs_target));
	} else
		printf("2. /private/var was already shrunk\n");
#ifdef TEST
	if (getenv("TEST_STOP")) {
		printf("(test: stopping before the table)\n");
		goto out;
	}
#endif

	/* 3. the partition table: one write, read back */
	STEP("3 (opening the disk for writing)");
	sync();
#ifdef TEST
	fd = open(getenv("TEST_NOWRITE") ? "/nonexistent/x" : test_img, O_RDWR);
#else
	fd = open("/dev/rdisk0", O_RDWR | O_SHLOCK); /* shared: the system's own users of the disk stay */
#endif
	if (fd < 0) goto fail;
	STEP("3 (writing the partition table)");
	printf("3. writing the partition table...");
	table = 1;
	if (pwrite(fd, nt, tlen, (off_t)bs) != (ssize_t)tlen) {
		printf("\n");
		goto fail;
	}
#ifdef TEST
	fsync(fd);
#else
	(void)ioctl(fd, DKIOCSYNCHRONIZECACHE_);
#endif
	STEP("3 (reading the partition table back)");
	if (pread(fd, chk, tlen, (off_t)bs) != (ssize_t)tlen) {
		printf("\n");
		goto fail;
	}
#ifdef TEST
	if (getenv("TEST_BADREAD")) chk[100] ^= 1;
#endif
	if (memcmp(chk, nt, tlen)) {
		printf("\n");
		goto fail;
	}
	table = 2;
	close(fd);
	fd = -1;
	printf(" done, read back ok\n");
	printf("STEP 1 DONE. Now restart the phone:\nhold power, slide to power off, turn it\non. Then run " TOOL " and send me\npage 1.\n");
	free(old), free(nt), free(chk);
	return 0;
fail:
	printf("FAILED at step %s: %s\n", what, errno ? strerror(errno) : "unexpected data");
	if (table == 1 && fd >= 0) { /* put the old table back */
		if (pwrite(fd, old, tlen, (off_t)bs) == (ssize_t)tlen && pread(fd, chk, tlen, (off_t)bs) == (ssize_t)tlen &&
		    !memcmp(chk, old, tlen)) {
			printf("Put the old partition table back: ok.\n");
			table = 0;
		} else
			printf("Putting the old partition table back\nfailed too.\n");
	}
	if (table == 1) printf("The partition table may be half written.\nDON'T restart. Send me a photo of this.\n");
	else printf("The partition table is %s: restarting\nis safe. Send me a photo of this.\n", table ? "the new one" : "unchanged");
out:
	if (fd >= 0) close(fd);
	free(old), free(nt), free(chk);
	return 1;
}

/* ---------- step 2 ---------- */

typedef struct {
	uint64_t files, links, dirs, hard, other, skipped, bytes;
} count_t;
static count_t cc;               /* what was copied or checked */
static uint64_t c_total, c_mark; /* bytes expected, next progress line */
static unsigned char cbuf[1u << 18], cbuf2[1u << 18];
static char c_err[1200];

/* files with more than one name: the source inode, the first copy's path and inode */
typedef struct {
	uint64_t ino, dst_ino;
	char *dst;
} hl_t;
static hl_t *hls;
static size_t hl_n, hl_cap;

static hl_t *hl_get(uint64_t ino) {
	size_t i;
	for (i = 0; i < hl_n; i++)
		if (hls[i].ino == ino) return &hls[i];
	return NULL;
}

static hl_t *hl_put(uint64_t ino, const char *dst) {
	if (hl_n == hl_cap) {
		size_t cap = hl_cap ? hl_cap * 2 : 256;
		hl_t *n = realloc(hls, cap * sizeof *n);
		if (!n) return NULL;
		hls = n, hl_cap = cap;
	}
	hls[hl_n].ino = ino;
	hls[hl_n].dst_ino = 0;
	if (!(hls[hl_n].dst = strdup(dst))) return NULL;
	return &hls[hl_n++];
}

static void hl_clear(void) {
	while (hl_n) free(hls[--hl_n].dst);
}

static int cfail(const char *what, const char *rel) {
	int e = errno;
	snprintf(c_err, sizeof c_err, "%s %s%s%s", what, rel[0] ? rel : "/", e ? ": " : "", e ? strerror(e) : "");
	return -1;
}

static void progress(void) {
	while (c_total && cc.bytes >= c_mark) {
		printf("   %llu/%llu MB\n", mb(c_mark), mb(c_total));
		c_mark += 128u << 20;
	}
}

static void set_times(const char *p, const struct stat *st) {
	struct timeval tv[2];
	tv[0].tv_sec = st->st_atime, tv[0].tv_usec = 0;
	tv[1].tv_sec = st->st_mtime, tv[1].tv_usec = 0;
	(void)utimes(p, tv);
}

static int write_all(int fd, const unsigned char *b, size_t n) {
	while (n > 0) {
		ssize_t w = write(fd, b, n);
		if (w <= 0) return -1;
		b += w, n -= (size_t)w;
	}
	return 0;
}

static ssize_t read_full(int fd, unsigned char *b, size_t n) {
	size_t got = 0;
	while (got < n) {
		ssize_t r = read(fd, b + got, n - got);
		if (r < 0) return -1;
		if (r == 0) break;
		got += (size_t)r;
	}
	return (ssize_t)got;
}

/* <root><rel> */
static int at(char *out, size_t sz, const char *root, const char *rel) {
	if ((size_t)snprintf(out, sz, "%s%s", root, rel) < sz) return 0;
	errno = ENAMETOOLONG;
	return -1;
}

static int copy_file(const char *s, const char *d, const struct stat *st, const char *rel) {
	int in = open(s, O_RDONLY), out;
	ssize_t n;
	if (in < 0) return cfail("can't read", rel);
	if ((out = open(d, O_WRONLY | O_CREAT | O_EXCL, 0600)) < 0) {
		cfail("can't make", rel);
		close(in);
		return -1;
	}
	while ((n = read(in, cbuf, sizeof cbuf)) > 0) {
		if (write_all(out, cbuf, (size_t)n)) break;
		cc.bytes += (uint64_t)n;
		progress();
	}
	if (n != 0) cfail(n < 0 ? "can't read" : "can't write", rel);
	else if (fchown(out, st->st_uid, st->st_gid) || fchmod(out, st->st_mode & 07777)) cfail("can't set owner/mode of", rel);
	close(in);
	if (close(out) && n == 0) {
		cfail("can't write", rel);
		n = -1;
	}
	if (n != 0 || c_err[0]) return -1;
	set_times(d, st);
	return 0;
}

/* names at the top of a volume that its filesystem or the system's daemons make and own: not
 * copied (the new volume has its own) and not checked */
static int sys_name(const char *rel) {
	static const char *const n[] = {"/.fseventsd", "/.Trashes", "/.Spotlight-V100", "/.journal", "/.journal_info_block",
	                                "/.HFS+ Private Directory Data\r", NULL};
	int i;
	for (i = 0; n[i]; i++)
		if (!strcmp(rel, n[i])) return 1;
	return 0;
}

/* copies the folder <ios3_dir><rel> to <mnt><rel>; <mnt><rel> exists already */
static int copy_dir(const char *rel, dev_t dev, int depth) {
	char s[1024], d[1024], r2[1024], t[1024];
	DIR *dir;
	struct dirent *e;
	struct stat st;
	int r = -1;
	if (at(s, sizeof s, os_dir, rel)) return cfail("path too long:", rel);
	if (!(dir = opendir(s))) return cfail("can't read", rel);
	while ((e = readdir(dir)) != NULL) {
		if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
		errno = 0;
		if ((size_t)snprintf(r2, sizeof r2, "%s/%s", rel, e->d_name) >= sizeof r2 || at(s, sizeof s, os_dir, r2) ||
		    at(d, sizeof d, mnt, r2)) {
			errno = ENAMETOOLONG;
			cfail("path too long:", rel);
			goto out;
		}
		if (sys_name(r2)) {
			cc.skipped++;
			continue;
		}
		if (lstat(s, &st)) {
			cfail("can't read", r2);
			goto out;
		}
		if (S_ISDIR(st.st_mode)) {
			if (st.st_dev != dev) { /* something is mounted there (a test's /dev): an empty folder */
				if (mkdir(d, 0755)) {
					cfail("can't make", r2);
					goto out;
				}
				cc.dirs++;
				continue;
			}
			if (depth >= 64) {
				errno = ELOOP;
				cfail("too deep:", r2);
				goto out;
			}
			if (mkdir(d, 0700)) {
				cfail("can't make", r2);
				goto out;
			}
			if (copy_dir(r2, dev, depth + 1)) goto out;
			if (lchown(d, st.st_uid, st.st_gid) || chmod(d, st.st_mode & 07777)) {
				cfail("can't set owner/mode of", r2);
				goto out;
			}
			set_times(d, &st);
			cc.dirs++;
		} else if (S_ISREG(st.st_mode)) {
			if (st.st_nlink > 1) {
				hl_t *h = hl_get((uint64_t)st.st_ino);
				if (h) {
					if (link(h->dst, d)) {
						cfail("can't link", r2);
						goto out;
					}
					cc.hard++;
					continue;
				}
				if (!hl_put((uint64_t)st.st_ino, d)) {
					errno = ENOMEM;
					cfail("out of memory at", r2);
					goto out;
				}
			}
			if (copy_file(s, d, &st, r2)) goto out;
			cc.files++;
		} else if (S_ISLNK(st.st_mode)) {
			ssize_t n = readlink(s, t, sizeof t - 1);
			if (n < 0) {
				cfail("can't read", r2);
				goto out;
			}
			t[n] = 0;
			if (symlink(t, d) || lchown(d, st.st_uid, st.st_gid)) {
				cfail("can't make", r2);
				goto out;
			}
			cc.links++;
		} else if (S_ISFIFO(st.st_mode) || S_ISCHR(st.st_mode) || S_ISBLK(st.st_mode)) {
			if ((S_ISFIFO(st.st_mode) ? mkfifo(d, 0600) : mknod(d, st.st_mode, st.st_rdev)) || lchown(d, st.st_uid, st.st_gid) ||
			    chmod(d, st.st_mode & 07777)) {
				cfail("can't make", r2);
				goto out;
			}
			cc.other++;
		} else
			cc.skipped++; /* a socket: made by whoever uses it */
	}
	r = 0;
out:
	closedir(dir);
	return r;
}

static int plain_fstab; /* (0.1.12) out: the check comes before fstab is changed: a file like the others */
static int is_fstab(const char *rel) { return !plain_fstab && !strcmp(rel, "/private/etc/fstab"); }

/* iOS 3's fstab: root is #5 (rw), no separate var; the old one is kept as fstab.orig */
static int write_fstab(void) {
	char p[1024], o[1024];
	struct stat st;
	int fd;
	errno = 0;
	if (at(p, sizeof p, mnt, "/private/etc/fstab") || at(o, sizeof o, mnt, "/private/etc/fstab.orig")) return cfail("path too long:", "fstab");
	if (lstat(p, &st) || !S_ISREG(st.st_mode)) return cfail("no file", "/private/etc/fstab");
	if (rename(p, o)) return cfail("can't rename", "/private/etc/fstab");
	if ((fd = open(p, O_WRONLY | O_CREAT | O_EXCL, 0644)) < 0) return cfail("can't make", "/private/etc/fstab");
	if (write_all(fd, (const unsigned char *)NEW_FSTAB, strlen(NEW_FSTAB)) || fchown(fd, st.st_uid, st.st_gid) ||
	    fchmod(fd, st.st_mode & 07777)) {
		close(fd);
		return cfail("can't write", "/private/etc/fstab");
	}
	return close(fd) ? cfail("can't write", "/private/etc/fstab") : 0;
}

/* the same bytes in two files (want: what the second must hold, if not a file) */
static int same_bytes(const char *a, const char *b, const char *rel) {
	int fa = open(a, O_RDONLY), fb = open(b, O_RDONLY), r = -1;
	ssize_t na, nb;
	errno = 0;
	if (fa < 0 || fb < 0) {
		cfail("can't read", rel);
		goto out;
	}
	for (;;) {
		na = read_full(fa, cbuf, sizeof cbuf);
		nb = read_full(fb, cbuf2, sizeof cbuf2);
		if (na < 0 || nb < 0) {
			cfail("can't read", rel);
			goto out;
		}
		if (na != nb || memcmp(cbuf, cbuf2, (size_t)na)) {
			errno = 0;
			cfail("DIFFERENT:", rel);
			goto out;
		}
		if (na == 0) break;
		cc.bytes += (uint64_t)na;
		progress();
	}
	r = 0;
out:
	if (fa >= 0) close(fa);
	if (fb >= 0) close(fb);
	return r;
}

/* checks <mnt><rel> against <ios3_dir><rel>: kinds, modes, owners, sizes, links and every byte */
static int verify_dir(const char *rel, dev_t dev, int depth) {
	char s[1024], d[1024], r2[1024], t1[1024], t2[1024];
	DIR *dir;
	struct dirent *e;
	struct stat a, b;
	int r = -1;
	if (at(s, sizeof s, os_dir, rel)) return cfail("path too long:", rel);
	if (!(dir = opendir(s))) return cfail("can't read", rel);
	while ((e = readdir(dir)) != NULL) {
		if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
		errno = 0;
		if ((size_t)snprintf(r2, sizeof r2, "%s/%s", rel, e->d_name) >= sizeof r2 || at(s, sizeof s, os_dir, r2) ||
		    at(d, sizeof d, mnt, r2)) {
			errno = ENAMETOOLONG;
			cfail("path too long:", rel);
			goto out;
		}
		if (sys_name(r2)) {
			cc.skipped++;
			continue;
		}
		if (lstat(s, &a)) {
			cfail("can't read", r2);
			goto out;
		}
		if (S_ISSOCK(a.st_mode)) { /* not copied */
			cc.skipped++;
			continue;
		}
		if (lstat(d, &b)) {
			cfail("MISSING:", r2);
			goto out;
		}
		errno = 0;
		if (S_ISDIR(a.st_mode) && a.st_dev != dev) {
			if (!S_ISDIR(b.st_mode)) {
				cfail("NOT A FOLDER:", r2);
				goto out;
			}
			cc.dirs++;
			continue;
		}
		if ((a.st_mode & S_IFMT) != (b.st_mode & S_IFMT)) {
			cfail("KIND DIFFERS:", r2);
			goto out;
		}
		if ((!S_ISLNK(a.st_mode) && (a.st_mode & 07777) != (b.st_mode & 07777)) || a.st_uid != b.st_uid || a.st_gid != b.st_gid) {
			cfail("OWNER/MODE DIFFERS:", r2);
			goto out;
		}
		if (S_ISDIR(a.st_mode)) {
			if (depth >= 64) {
				errno = ELOOP;
				cfail("too deep:", r2);
				goto out;
			}
			if (verify_dir(r2, dev, depth + 1)) goto out;
			cc.dirs++;
		} else if (S_ISREG(a.st_mode)) {
			if (is_fstab(r2)) { /* must hold the new text; the old one is checked as fstab.orig */
				int fd = open(d, O_RDONLY);
				ssize_t n = fd >= 0 ? read_full(fd, cbuf2, sizeof cbuf2) : -1;
				if (fd >= 0) close(fd);
				if (n != (ssize_t)strlen(NEW_FSTAB) || memcmp(cbuf2, NEW_FSTAB, (size_t)n)) {
					errno = 0;
					cfail("DIFFERENT:", r2);
					goto out;
				}
				if (at(d, sizeof d, mnt, "/private/etc/fstab.orig") || same_bytes(s, d, "/private/etc/fstab.orig")) goto out;
				cc.files++;
				continue;
			}
			if (a.st_nlink > 1) {
				hl_t *h = hl_get((uint64_t)a.st_ino);
				if (h) {
					if (h->dst_ino != (uint64_t)b.st_ino) {
						cfail("HARD LINK DIFFERS:", r2);
						goto out;
					}
					cc.hard++;
					continue;
				}
				if (!(h = hl_put((uint64_t)a.st_ino, ""))) {
					errno = ENOMEM;
					cfail("out of memory at", r2);
					goto out;
				}
				h->dst_ino = (uint64_t)b.st_ino;
			}
			if (a.st_size != b.st_size) {
				cfail("SIZE DIFFERS:", r2);
				goto out;
			}
			if (same_bytes(s, d, r2)) goto out;
			cc.files++;
		} else if (S_ISLNK(a.st_mode)) {
			ssize_t n1 = readlink(s, t1, sizeof t1 - 1), n2 = readlink(d, t2, sizeof t2 - 1);
			if (n1 < 0 || n2 != n1 || memcmp(t1, t2, (size_t)n1)) {
				cfail("SYMLINK DIFFERS:", r2);
				goto out;
			}
			cc.links++;
		} else {
			if ((S_ISCHR(a.st_mode) || S_ISBLK(a.st_mode)) && a.st_rdev != b.st_rdev) {
				cfail("DEVICE DIFFERS:", r2);
				goto out;
			}
			cc.other++;
		}
	}
	r = 0;
out:
	closedir(dir);
	return r;
}

#ifdef TEST
/* stand-ins for newfs_hfs, mount_hfs and unmount: a fake header in the image, a plain folder */
static int do_newfs(void) {
	unsigned char h[512];
	char cmd[1200];
	int fd = open(test_img, O_RDWR), r = -1;
	uint64_t n = pT->last - pT->first + 1;
	uint32_t t = (uint32_t)time(NULL);
	if (getenv("TEST_NEWFS_FAIL")) return 1;
	memset(h, 0, sizeof h);
	h[0] = 'H', h[1] = 'X', h[3] = 5, h[6] = 0x20;
	h[16] = (unsigned char)(t >> 24), h[17] = (unsigned char)(t >> 16), h[18] = (unsigned char)(t >> 8), h[19] = (unsigned char)t;
	h[42] = 0x20;                                                        /* 8192-byte blocks */
	h[44] = (unsigned char)(n >> 24), h[45] = (unsigned char)(n >> 16), h[46] = (unsigned char)(n >> 8), h[47] = (unsigned char)n;
	h[50] = 0x10;                                                        /* some free blocks */
	if (fd >= 0 && pwrite(fd, h, 512, (off_t)((pT->first << 13) + 1024)) == 512) r = 0;
	if (fd >= 0) close(fd);
	snprintf(cmd, sizeof cmd, "rm -rf '%s'", mnt);
	if (system(cmd) != 0) r = -1;
	return r;
}
static int do_mount(void) { /* also makes what fseventsd and HFS make on a new volume */
	char p[1100];
	int fd;
	if (getenv("TEST_MOUNT_FAIL") || (mkdir(mnt, 0755) && errno != EEXIST)) return 1;
	snprintf(p, sizeof p, "%s/.fseventsd", mnt);
	(void)mkdir(p, 0700);
	snprintf(p, sizeof p, "%s/.fseventsd/fseventsd-uuid", mnt);
	if ((fd = open(p, O_WRONLY | O_CREAT, 0600)) >= 0) close(fd);
	snprintf(p, sizeof p, "%s/.journal", mnt);
	if ((fd = open(p, O_WRONLY | O_CREAT, 0600)) >= 0) close(fd);
	return 0;
}
/* after the copy, once: TEST_FLIP=<path in #5> changes its first byte, TEST_CHMOD=<path> its mode,
 * TEST_RM=<path> removes it */
static int do_unmount(void) {
	static int done;
	const char *c;
	char p[1024];
	unsigned char x;
	int fd;
	if (!done && (c = getenv("TEST_FLIP")) && at(p, sizeof p, mnt, c) == 0 && (fd = open(p, O_RDWR)) >= 0) {
		if (pread(fd, &x, 1, 0) == 1) {
			x ^= 1;
			if (pwrite(fd, &x, 1, 0) != 1) x = 0;
		}
		close(fd);
	}
	if (!done && (c = getenv("TEST_CHMOD")) && at(p, sizeof p, mnt, c) == 0) (void)chmod(p, 0600);
	if (!done && (c = getenv("TEST_RM")) && at(p, sizeof p, mnt, c) == 0) (void)unlink(p);
	if (!done && (c = getenv("TEST_SPLIT")) && at(p, sizeof p, mnt, c) == 0) { /* same bytes, own inode */
		char cmd[4200];
		snprintf(cmd, sizeof cmd, "cp -p '%s' '%s.t' && mv '%s.t' '%s'", p, p, p, p);
		if (system(cmd) != 0) done = 0;
	}
	done = 1;
	return getenv("TEST_UNMOUNT_FAIL") ? -1 : 0;
}
static int mount_is_5(void) { return !getenv("TEST_NOT5"); }
static uint64_t vol_free(void) { return getenv("TEST_FULL") ? 1u << 20 : (uint64_t)1 << 40; }
#else
static int run(const char *const argv[]) {
	int st;
	pid_t pid = fork();
	if (pid < 0) return -1;
	if (pid == 0) {
		execv(argv[0], (char *const *)argv);
		_exit(127);
	}
	while (waitpid(pid, &st, 0) < 0)
		if (errno != EINTR) return -1;
	return WIFEXITED(st) ? WEXITSTATUS(st) : 128;
}
static int do_newfs(void) {
	/* as Apple's restore makes the System and Data volumes on these 8 KB-sector disks */
	const char *argv[] = {newfs_tool, "-s", "-v", VOLNAME, "-J", "-b", "8192", "-n", "a=8192,c=8192,e=8192", "/dev/rdisk0s" SLOT_S "", NULL};
	return run(argv);
}
static int do_mount(void) {
	const char *argv[] = {mount_tool, "/dev/disk0s" SLOT_S "", mnt, NULL};
	(void)mkdir("/private/var/mnt", 0755);
	if (mkdir(mnt, 0755) && errno != EEXIST) return -1;
	return run(argv);
}
static int do_unmount(void) { return unmount(mnt, 0); }
static int mount_is_5(void) {
	struct statfs f;
	return statfs(mnt, &f) == 0 && !strcmp(f.f_mntfromname, "/dev/disk0s" SLOT_S "") && !strcmp(f.f_fstypename, "hfs");
}
static uint64_t vol_free(void) {
	struct statfs f;
	return statfs(mnt, &f) == 0 ? (uint64_t)f.f_bavail * (uint64_t)f.f_bsize : 0;
}
#endif

static int install(void) {
	struct stat st, st2;
	unsigned char h[512];
	char on[1024], line[128];
	const char *what = "", *tool = "";
	int mounted = 0, fd, n;
	rec_t rec;

	printf("" TOOL " %s install (step 2: " OSNAME " onto #" SLOT_S ")\n", VERSION);
	gather();
	if (state == ST_DONE && s2 == S2_DONE) {
		printf("Step 2 is already done.\n%s", sum);
		return 0;
	}
	if (bad || state != ST_DONE || s2 != S2_TODO || !os_found || !os_launchd || !pT || strcmp(pT->name, VOLNAME)) {
		printf("NOT STARTED:\n%s", sum);
		if (!bad) printf(" !! %s\n", state != ST_DONE ? "step 1 isn't done" : s2 != S2_TODO ? "restart the phone first" : "#" SLOT_S " isn't named \"" VOLNAME "\"");
		printf("Nothing done. Run " TOOL " and\nsend me its pages.\n");
		return 1;
	}
	printf("Checks: ok. It will:\n");
	printf("1. erase #" SLOT_S " (%u MB) and make it an\n   HFS volume named \"%s\"\n", OS_MB, VOLNAME);
	printf("2. copy %s onto it:\n   %llu files, %llu MB\n", os_dir, U(os_scan.files), mb(os_scan.bytes));
	printf("3. set " OSNAME "'s fstab to start from #" SLOT_S "\n4. check every file against the folder\n");
	printf("iOS 4 and the folder are only read.\n");
	if (!ask_yes()) {
		printf("Nothing done.\n");
		return 1;
	}
	close_all(); /* nothing of ours keeps #5 open */

	c_err[0] = 0;
	STEP("1 (unmounting #" SLOT_S ")");
	if (sT_mounted && sT_ours && do_unmount()) goto fail;
	STEP("1 (formatting #" SLOT_S ")");
	printf("1. formatting #" SLOT_S "...\n");
	tool = "newfs_hfs";
	if ((n = do_newfs()) != 0) goto tool_fail;
	STEP("1 (mounting #" SLOT_S ")");
	tool = "mount_hfs";
	if ((n = do_mount()) != 0) goto tool_fail;
	mounted = 1;
	if (!mount_is_5()) {
		mounted = 0; /* something else is there: never copy into it */
		snprintf(c_err, sizeof c_err, "%s is not #" SLOT_S "", mnt);
		goto fail;
	}
	if (vol_free() < os_need) {
		STEP("1 (room on #" SLOT_S ")");
		snprintf(c_err, sizeof c_err, "only %llu MB free, need %llu", mb(vol_free()), mb(os_need));
		goto fail;
	}
	printf("   done\n");

	STEP("2 (copying)");
	printf("2. copying...\n");
	memset(&cc, 0, sizeof cc);
	c_err[0] = 0;
	c_total = os_scan.bytes, c_mark = 128u << 20;
	hl_clear();
	if (lstat(os_dir, &st) || copy_dir("", st.st_dev, 0)) goto fail;
	if (lchown(mnt, st.st_uid, st.st_gid) || chmod(mnt, st.st_mode & 07777)) {
		cfail("can't set owner/mode of", "/");
		goto fail;
	}
	set_times(mnt, &st);
	printf("   done: %llu files, %llu MB\n", U(cc.files), mb(cc.bytes));
	if (cc.skipped) printf("   left out: %llu sockets/system files\n", U(cc.skipped));

	STEP("3 (" OSNAME "'s fstab)");
	if (write_fstab()) goto fail;
	if (at(on, sizeof on, os_dir, "/private/etc") == 0 && lstat(on, &st2) == 0 && at(on, sizeof on, mnt, "/private/etc") == 0)
		set_times(on, &st2); /* as it was before the fstab change */
	printf("3. fstab: /dev/disk0s" SLOT_S " / hfs rw\n");

	STEP("4 (mounting #" SLOT_S " again)");
	sync();
	if (do_unmount()) goto fail;
	mounted = 0;
	tool = "mount_hfs";
	if ((n = do_mount()) != 0) goto tool_fail;
	mounted = 1;
	if (!mount_is_5()) {
		mounted = 0;
		snprintf(c_err, sizeof c_err, "%s is not #" SLOT_S "", mnt);
		goto fail;
	}
	STEP("4 (checking)");
	printf("4. checking every file...\n");
	memset(&cc, 0, sizeof cc);
	c_err[0] = 0;
	c_mark = 128u << 20;
	hl_clear();
	if (verify_dir("", st.st_dev, 0)) goto fail;
	printf("   done: all %llu files the same\n", U(cc.files));
	rec.files = cc.files;
	rec.bytes = cc.bytes;

	STEP("4 (unmounting #" SLOT_S ")");
	if (do_unmount()) goto fail;
	mounted = 0;
	STEP("4 (saving the record)");
	dopen(&dT);
	if (dT.fd < 0 || vread(&dT, 1024, h, 512)) goto fail;
	rec.created = (unsigned long)be32(h + 16);
	n = snprintf(line, sizeof line, "created %08lx files %llu bytes %llu\n", rec.created, rec.files, rec.bytes);
	if ((fd = open(step2_file, O_WRONLY | O_CREAT | O_TRUNC, 0644)) < 0) goto fail;
	if (write(fd, line, (size_t)n) != n || fsync(fd)) {
		close(fd);
		goto fail;
	}
	if (close(fd)) goto fail;
	hl_clear();
	printf("STEP 2 DONE: " OSNAME " is on #" SLOT_S ".\nRun " TOOL " and send me page 1.\n");
	return 0;
tool_fail:
	if (n > 0) snprintf(c_err, sizeof c_err, "%s: exit %d", tool, n);
fail:
	printf("FAILED at step %s", what);
	if (c_err[0]) printf(":\n %s\n", c_err);
	else printf(": %s\n", errno ? strerror(errno) : "unexpected");
	if (mounted && do_unmount()) printf("(#" SLOT_S " is still mounted on %s)\n", mnt);
	if (mounted_on("/dev/disk0s" SLOT_S "", on, sizeof on)) printf("(#" SLOT_S " is mounted on %s)\n", on);
	printf("iOS 4 wasn't changed: restarting is safe.\nSend me a photo of this.\n");
	hl_clear();
	return 1;
}

/* (0.1.78) delete iOS 3: #5 made an empty HFS volume again (named "iOS 3", as step 1 left it), the partition kept (its
 * space stays for an iOS on it later). Step 2's record goes first, so a half-erased #5 never counts as iOS 3. iOS 4's
 * partitions aren't touched. Then ios3_disk install puts iOS 3 on it again */
static int erase(void) {
	char on[1024];
	const char *what = "", *tool = "";
	int n;
	printf("" TOOL " %s erase (" OSNAME " off #" SLOT_S ")\n", VERSION);
	gather();
	if (bad || state != ST_DONE || s2 == S2_NA || !pT || strcmp(pT->name, VOLNAME) || !newfs_tool || (sT_mounted && !sT_ours)) {
		printf("NOT STARTED:\n%s", sum);
		if (!bad) printf(" !! %s\n", state != ST_DONE || s2 == S2_NA ? "there's no #" SLOT_S " for " OSNAME "" : !pT || strcmp(pT->name, VOLNAME) ? "#" SLOT_S " isn't named \"" VOLNAME "\"" :
		                              !newfs_tool ? "newfs_hfs not found" : "#" SLOT_S " is in use (mounted)");
		printf("Nothing done.\n");
		return 1;
	}
	printf("It will erase #" SLOT_S " (%u MB): " OSNAME " and\neverything on it. #" SLOT_S " stays, empty,\nfor " OSNAME " again (or another iOS).\niOS 4 isn't touched.\n", OS_MB);
	if (!ask_yes()) {
		printf("Nothing done.\n");
		return 1;
	}
	close_all();
	c_err[0] = 0;
	STEP("1 (forgetting " OSNAME ")");
	if (unlink(step2_file) && errno != ENOENT) goto fail;
	STEP("2 (unmounting #" SLOT_S ")");
	if (sT_mounted && sT_ours && do_unmount()) goto fail;
	STEP("3 (erasing #" SLOT_S ")");
	printf("erasing #" SLOT_S "...\n");
	tool = "newfs_hfs";
	if ((n = do_newfs()) != 0) goto tool_fail;
	sync();
	printf("ERASED: #" SLOT_S " is empty. " OSNAME " can be\ninstalled again.\n");
	return 0;
tool_fail:
	if (n > 0) snprintf(c_err, sizeof c_err, "%s: exit %d", tool, n);
fail:
	printf("FAILED at step %s", what);
	if (c_err[0]) printf(":\n %s\n", c_err);
	else printf(": %s\n", errno ? strerror(errno) : "unexpected");
	if (mounted_on("/dev/disk0s" SLOT_S "", on, sizeof on)) printf("(#" SLOT_S " is mounted on %s)\n", on);
	printf("iOS 4 wasn't changed: restarting is safe.\n");
	return 1;
}

/* ---------- (0.1.12) out: from #5 to a folder ---------- */

#define FOLDER_FSTAB "# " OSNAME " runs in a folder of iOS 4's storage: it has no disks of its own\n"
#define OUT_SPARE_MB 300u /* left free on iOS 4's storage */
#ifdef TEST
static uint64_t out_used(void) { return 40ull << 20; }
static uint64_t out_free(void) { return getenv("TEST_FULL") ? 60ull << 20 : 4096ull << 20; }
#else
static uint64_t out_used(void) {
	struct statfs f;
	return statfs(mnt, &f) == 0 ? ((uint64_t)f.f_blocks - (uint64_t)f.f_bfree) * (uint64_t)f.f_bsize : 0;
}
static uint64_t out_free(void) {
	struct statfs f;
	return statfs(VAR, &f) == 0 ? (uint64_t)f.f_bavail * (uint64_t)f.f_bsize : 0;
}
#endif

/* the copy's list of disks: none (iOS 4's have the same names as an iOS 3 phone's own) */
static int folder_fstab(const char *root) {
	char p[1024], o[1024];
	struct stat st, so;
	int fd;
	errno = 0;
	if (at(p, sizeof p, root, "/private/etc/fstab") || at(o, sizeof o, root, "/private/etc/fstab.orig")) return cfail("path too long:", "fstab");
	if (lstat(p, &st) || !S_ISREG(st.st_mode)) return cfail("no file", "/private/etc/fstab");
	if (lstat(o, &so) ? rename(p, o) : unlink(p)) return cfail("can't change", "/private/etc/fstab");
	if ((fd = open(p, O_WRONLY | O_CREAT | O_EXCL, 0644)) < 0) return cfail("can't make", "/private/etc/fstab");
	if (write_all(fd, (const unsigned char *)FOLDER_FSTAB, strlen(FOLDER_FSTAB)) || fchown(fd, st.st_uid, st.st_gid) ||
	    fchmod(fd, st.st_mode & 07777) || fsync(fd)) {
		close(fd);
		return cfail("can't write", "/private/etc/fstab");
	}
	return close(fd) ? cfail("can't write", "/private/etc/fstab") : 0;
}

static int out_cmd(void) {
	static char nw[1024];
	const char *vol = mnt, *fold = os_dir, *what = "", *tool = "";
	struct stat st, sx;
	uint64_t used, fr;
	int mounted = 0, n = 0;
	printf("" TOOL " %s out (" OSNAME " from #" SLOT_S " to a folder)\n", VERSION);
	gather();
	if (bad || state != ST_DONE || s2 != S2_DONE || !pT || strcmp(pT->name, VOLNAME) || (sT_mounted && !sT_ours)) {
		printf("NOT STARTED: " OSNAME " isn't on #" SLOT_S "%s.\nNothing done.\n", sT_mounted && !sT_ours ? ", or something else uses it" : "");
		return 1;
	}
	if ((size_t)snprintf(nw, sizeof nw, "%s.new", fold) >= sizeof nw) return 1;
	if (!lstat(fold, &sx) || !lstat(nw, &sx)) {
		printf("NOT STARTED: %s is there\nalready. Nothing done.\n", lstat(fold, &sx) ? nw : fold);
		return 1;
	}
	close_all();
	c_err[0] = 0;
	STEP("1 (mounting #" SLOT_S ")");
	tool = "mount_hfs";
	if (!sT_mounted) {
		if ((n = do_mount()) != 0) goto tool_fail;
		mounted = 1;
	}
	if (!mount_is_5()) {
		mounted = 0;
		snprintf(c_err, sizeof c_err, "%s is not #" SLOT_S "", mnt);
		goto fail;
	}
	used = out_used(), fr = out_free();
	if (!used || fr < used + ((uint64_t)OUT_SPARE_MB << 20)) {
		printf("NOT STARTED: not enough free space.\nIt needs %llu MB, there are %llu MB.\nNothing done.\n", mb(used) + OUT_SPARE_MB, mb(fr));
		if (mounted) (void)do_unmount();
		return 1;
	}
	printf("It copies " OSNAME " (%llu MB) from #" SLOT_S " to\n%s and checks every file.\n#" SLOT_S " stays as it is, a spare. iOS 4\nisn't changed.\n", mb(used), fold);
	if (!ask_yes()) {
		printf("Nothing done.\n");
		if (mounted) (void)do_unmount();
		return 1;
	}
	STEP("2 (copying)");
	printf("2. copying...\n");
	if (lstat(vol, &st) || mkdir(nw, 0700)) goto fail;
	os_dir = vol, mnt = nw; /* (the copy and the check: from here to there) */
	memset(&cc, 0, sizeof cc);
	c_total = used, c_mark = 128u << 20;
	hl_clear();
	n = copy_dir("", st.st_dev, 0);
	if (!n && (lchown(nw, st.st_uid, st.st_gid) || chmod(nw, st.st_mode & 07777))) n = cfail("can't set owner/mode of", "/");
	if (!n) {
		printf("   done: %llu files, %llu MB\n", U(cc.files), mb(cc.bytes));
		sync();
		STEP("4 (checking)");
		printf("4. checking every file...\n");
		memset(&cc, 0, sizeof cc);
		c_mark = 128u << 20;
		hl_clear();
		plain_fstab = 1;
#ifdef TEST
		if (getenv("TEST_OUT_FLIP")) {
			char p[1024];
			FILE *f = at(p, sizeof p, nw, getenv("TEST_OUT_FLIP")) ? NULL : fopen(p, "r+b");
			if (f) fputc('X', f), fclose(f);
		}
#endif
		n = verify_dir("", st.st_dev, 0);
	}
	os_dir = fold, mnt = vol;
	if (n) goto fail;
	printf("   done: all %llu files the same\n", U(cc.files));
	STEP("5 (its list of disks)");
	if (folder_fstab(nw)) goto fail;
	STEP("6 (unmounting #" SLOT_S ")");
	if (mounted && do_unmount()) goto fail;
	mounted = 0;
	sync();
	STEP("7 (the folder's name)");
	if (rename(nw, fold)) goto fail;
	sync();
	hl_clear();
	printf("COPIED: " OSNAME " is in %s.\n", fold);
	return 0;
tool_fail:
	if (n > 0) snprintf(c_err, sizeof c_err, "%s: exit %d", tool, n);
fail:
	printf("FAILED at step %s", what);
	if (c_err[0]) printf(":\n %s\n", c_err);
	else printf(": %s\n", errno ? strerror(errno) : "unexpected");
	if (mounted && do_unmount()) printf("(#" SLOT_S " is still mounted on %s)\n", mnt);
	printf(OSNAME " on #" SLOT_S " is as it was.\n");
	hl_clear();
	return 1;
}

/* ---------- pages ---------- */

static int show_page(int page) {
	static char buf[32768];
	int fd = open(REPORT, O_RDONLY), line = 0, first = (page - 1) * PAGE;
	ssize_t got;
	const char *s;
	if (fd < 0) {
		printf("No report yet: run " TOOL " first\n");
		return 1;
	}
	got = read(fd, buf, sizeof buf - 1);
	close(fd);
	buf[got > 0 ? got : 0] = 0;
	for (s = buf; *s;) {
		const char *nl = strchr(s, '\n');
		size_t l = nl ? (size_t)(nl - s) : strlen(s);
		if (line >= first && line < first + PAGE) printf("%.*s\n", (int)l, s);
		line++;
		s = nl ? nl + 1 : s + l;
	}
	if (line > first + PAGE) printf("-- more: " TOOL " p%d --\n", page + 1);
	else printf("-- end of report --\n");
	return 0;
}

int main(int argc, char **argv) {
	char head[160];
	int fd, n, do_make = 0, do_install = 0, do_erase = 0, do_out = 0, r;
	setvbuf(stdout, NULL, _IONBF, 0);
#ifdef TEST
	{
		static char s0[1024], s1[1024], dir[1024], m[1024], rec[1024];
		if (argc == 2 && argv[1][0] == 'p' && atoi(argv[1] + 1) > 0) return show_page(atoi(argv[1] + 1));
		if (argc != 4 && !(argc == 5 && (!strcmp(argv[4], "make") || !strcmp(argv[4], "install") || !strcmp(argv[4], "erase") || !strcmp(argv[4], "out")))) {
			printf("Usage: " TOOL " <disk image> <work dir> <var's start in Data, sectors> [make | install | erase | out]\n");
			return 1;
		}
		test_img = argv[1];
		test_base = strtoull(argv[3], NULL, 10);
		snprintf(dir, sizeof dir, "%s/" OSDIR, argv[2]);
		snprintf(s0, sizeof s0, "%s/gpt-before-" OSDIR ".bin", argv[2]);
		snprintf(s1, sizeof s1, "%s/gpt-before-" OSDIR "-2.bin", argv[2]);
		snprintf(m, sizeof m, "%s/mnt-" OSDIR, argv[2]);
		snprintf(rec, sizeof rec, "%s/step2-" OSDIR ".txt", argv[2]);
		os_dir = dir, saved[0] = s0, saved[1] = s1, mnt = m, step2_file = rec;
		do_make = argc == 5 && !strcmp(argv[4], "make");
		do_install = argc == 5 && !strcmp(argv[4], "install");
		do_erase = argc == 5 && !strcmp(argv[4], "erase");
		do_out = argc == 5 && !strcmp(argv[4], "out");
	}
#else
	if (argc == 2 && argv[1][0] == 'p' && atoi(argv[1] + 1) > 0) return show_page(atoi(argv[1] + 1));
	if (argc == 2 && !strcmp(argv[1], "make")) do_make = 1;
	else if (argc == 2 && !strcmp(argv[1], "install")) do_install = 1;
	else if (argc == 2 && !strcmp(argv[1], "erase")) do_erase = 1;
	else if (argc == 2 && !strcmp(argv[1], "out")) do_out = 1;
	else if (argc > 1) {
		printf("Usage: " TOOL " (a report; " TOOL " p2, p3 ... for the next pages)\n"
		       "       " TOOL " make (step 1, asks first)\n"
		       "       " TOOL " install (step 2, asks first)\n"
		       "       " TOOL " erase (" OSNAME " off #" SLOT_S ", #" SLOT_S " kept; asks first)\n"
		       "       " TOOL " out (" OSNAME " copied from #" SLOT_S " to a folder; asks first)\n");
		return 1;
	}
	if (geteuid() != 0) {
		printf("Run it as root: type su, then " TOOL "\n");
		return 1;
	}
#endif
	if (do_make || do_install || do_erase || do_out) {
		r = do_make ? make() : do_install ? install() : do_out ? out_cmd() : erase();
		close_all();
		return r;
	}
	printf("" TOOL " %s: reading the disk (only reading)...\n", VERSION);
	gather();
	close_all();
	n = snprintf(head, sizeof head, "" TOOL " %s (read only, changed nothing)\nRESULT: %s\n", VERSION, result());
	unlink(REPORT);
	if ((fd = open(REPORT, O_WRONLY | O_CREAT | O_TRUNC, 0644)) < 0 || write(fd, head, (size_t)n) != n ||
	    write(fd, sum, sum_len) != (ssize_t)sum_len || write(fd, rep, rep_len) != (ssize_t)rep_len) {
		printf("can't save %s: %s\n%s%s%s", REPORT, strerror(errno), head, sum, rep);
		if (fd >= 0) close(fd);
		return 1;
	}
	close(fd);
	return show_page(1);
}
