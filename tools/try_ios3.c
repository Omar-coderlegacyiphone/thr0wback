/*
 * try_ios3 -- the cheap test of the big unknown: do iOS 3 programs run on this iOS 4 kernel?
 * Runs a few iOS 3 programs from /private/var/ios3 inside a chroot and reports what happens.
 * They only read: mount with no arguments lists the mounted disks, nvram -p prints the NVRAM
 * variables, fsck_hfs with no arguments prints its usage. Nothing outside /private/var/ios3 is
 * changed or left running.
 *
 * When one crashes, try_ios3 catches the crash itself (the system crash reporter crash-loops on
 * this phone): the child inherits a Mach exception port from us, so the kernel hands us the
 * crashed thread before the signal. We print what failed, where (image and nearest symbol, read
 * from the child's own memory), how far dyld got and whose shared cache is mapped.
 *
 * 0.1.4 found the cause of the crash at dyld's 5th instruction (sp = 0): the program never got a
 * stack because the kernel's exec failed half way. On this kernel every exec opens /dev/null
 * (exec_handle_sugid, relative to the chroot), and iOS 3's /dev is empty: a booted system has
 * devfs mounted there. exec then returns ENOENT (carry set) into the new image, at dyld's entry,
 * with no stack. Even iOS 4's own dyld crashed that way in the chroot.
 * 0.1.5 mounts devfs on iOS 3's /dev for the test (unmounted at the end, or at the next start
 * if interrupted), then runs the programs on iOS 3's own dyld. Only if that fails it also tries
 * them with the stack pointer set by us and with iOS 4's dyld.
 * The report is saved to /tmp/try_ios3.txt and shown a page at a time: try_ios3 runs the tests
 * and shows page 1, try_ios3 p2 shows page 2, and so on.
 * For testing: try_ios3 /some/root
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <stdint.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <time.h>
#include <unistd.h>
#include <dirent.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <poll.h>
#include <sys/utsname.h>
#include <sys/mount.h>
#include <mach/mach.h>
#include <mach-o/loader.h>
#include <mach-o/nlist.h>
#include <mach-o/dyld.h>

#define VERSION "0.1.5"

/* both are in iOS 4's libSystem; weak, so a missing one can't stop us from starting */
extern int proc_kmsgbuf(void *buffer, uint32_t buffersize) __attribute__((weak_import));
extern int csops(pid_t pid, unsigned int ops, void *useraddr, size_t usersize) __attribute__((weak_import));

#define REPORT "/tmp/try_ios3.txt"
#define PAGE 18                  /* report lines per screen */
#define HELLO "/.try_ios3_hello" /* a copy of this program inside iOS 3, removed at the end */
#define DYLD_ADDR 0x2fe00000u    /* where dyld sits on iOS 3 and 4.1 (no ASLR yet) */
#define SUBMAP_INFO_V0_COUNT 16  /* vm_region_submap_info_64 as the iOS 4 kernel knows it */
#define EXC_MASKS (EXC_MASK_BAD_ACCESS | EXC_MASK_BAD_INSTRUCTION | EXC_MASK_ARITHMETIC | \
                   EXC_MASK_BREAKPOINT | EXC_MASK_CRASH)
#define ENV0 "PATH=/usr/bin:/bin:/usr/sbin:/sbin" /* the first environment string we pass */

static const char *root = "/private/var/ios3";
static const char *cur_name = "";      /* the program being run, for "the program" in messages */
static int cur_argc = 1;               /* its argument count, to find its argument block */
static mach_port_t exc_port = MACH_PORT_NULL;
static uint32_t cache_base = 0x30000000u;
static unsigned char hdr3[64], hdr4[64]; /* first bytes of iOS 3's and iOS 4's shared caches */
static int have3, have4;
static char out[32768];                /* the running program's output (the tail, if longer) */
static char rep[65536];                /* the report */
static size_t rep_len;
static char memmap[2048];              /* the first crashed child's memory, if its stack wasn't found */
static size_t memmap_len;

static const char *const t_mount[] = {"/sbin/mount", NULL};
static const char *const t_nvram[] = {"/usr/sbin/nvram", "-p", NULL};
static const char *const t_fsck[] = {"/sbin/fsck_hfs", NULL};
static const char *const t_hello[] = {HELLO, "--hello", NULL};
static const char *const *const tests[] = {t_hello, t_mount, t_nvram, t_fsck};
#define NTESTS 4

typedef struct {
	int have;        /* an exception was described */
	int fixed;       /* we gave it a stack pointer and let it go on */
	int no_sp;       /* it faulted with sp = 0 */
	int sp_found;    /* ... and we found where its stack should be */
	char sig[200];   /* exception + where: equal strings mean the same crash */
	char text[2048]; /* ready-to-print lines */
	size_t len;
} crash_t;

enum { M_NORMAL = 0, M_FIXSP = 1, M_TRACE = 2 }; /* run modes, combinable */

static void vadd(char *buf, size_t cap, size_t *len, const char *fmt, va_list ap) {
	int n;
	if (*len >= cap - 1) return;
	n = vsnprintf(buf + *len, cap - *len, fmt, ap);
	if (n > 0) *len += (size_t)n;
	if (*len > cap - 1) *len = cap - 1;
}

static void add(crash_t *c, const char *fmt, ...) {
	va_list ap;
	va_start(ap, fmt);
	vadd(c->text, sizeof c->text, &c->len, fmt, ap);
	va_end(ap);
}

static void P(const char *fmt, ...) { /* to the report */
	va_list ap;
	va_start(ap, fmt);
	vadd(rep, sizeof rep, &rep_len, fmt, ap);
	va_end(ap);
}

static void M(const char *fmt, ...) { /* to the memory map */
	va_list ap;
	va_start(ap, fmt);
	vadd(memmap, sizeof memmap, &memmap_len, fmt, ap);
	va_end(ap);
}

/* ---------- reading the crashed child's memory ---------- */

static int rd(task_t t, uint32_t addr, void *buf, uint32_t len) {
	vm_size_t got = 0;
	if (!len) return 0;
	if (vm_read_overwrite(t, (vm_address_t)addr, (vm_size_t)len, (vm_address_t)(uintptr_t)buf, &got) != KERN_SUCCESS ||
	    got != len)
		return -1;
	return 0;
}

/* a C string, page by page, so an unmapped next page doesn't lose the start */
static void rd_str(task_t t, uint32_t addr, char *s, size_t sz) {
	size_t n = 0;
	while (n + 1 < sz) {
		uint32_t a = addr + (uint32_t)n;
		size_t want = sz - 1 - n, room = 4096 - (a & 4095), i;
		if (want > room) want = room;
		if (rd(t, a, s + n, (uint32_t)want)) break;
		for (i = 0; i < want; i++)
			if (!s[n + i]) return;
		n += want;
	}
	s[n] = 0;
}

static char *prot(int p, char *b) {
	b[0] = (p & VM_PROT_READ) ? 'r' : '-';
	b[1] = (p & VM_PROT_WRITE) ? 'w' : '-';
	b[2] = (p & VM_PROT_EXECUTE) ? 'x' : '-';
	b[3] = 0;
	return b;
}

/* what is mapped at addr: "r-x/r-x 30000000-34000000", or "nothing mapped"; *start = region start */
static void region(task_t t, uint32_t addr, char *s, size_t sz, uint32_t *start) {
	natural_t depth = 0;
	int i;
	if (start) *start = 0;
	for (i = 0; i < 4; i++) {
		vm_address_t a = addr;
		vm_size_t size = 0;
		vm_region_submap_info_data_64_t info;
		mach_msg_type_number_t cnt = SUBMAP_INFO_V0_COUNT;
		char p1[4], p2[4];
		memset(&info, 0, sizeof info);
		if (vm_region_recurse_64(t, &a, &size, &depth, (vm_region_recurse_info_t)&info, &cnt) != KERN_SUCCESS ||
		    a > addr) {
			snprintf(s, sz, "nothing mapped");
			return;
		}
		if (info.is_submap) {
			depth++;
			continue;
		}
		if (start) *start = (uint32_t)a;
		snprintf(s, sz, "%s/%s %08x-%08x", prot(info.protection, p1), prot(info.max_protection, p2), (uint32_t)a,
		         (uint32_t)(a + size));
		return;
	}
	snprintf(s, sz, "?");
}

typedef struct {
	uint32_t hdr, hi, slide, symtab, nsyms, strtab, strsize, filetype;
} img_t;

/* a Mach-O image in the child: its __TEXT range and symbol table */
static int img_parse(task_t t, uint32_t hdr, img_t *im) {
	struct mach_header mh;
	unsigned char *lc;
	uint32_t i, off, text_vm = 0, text_size = 0, le_vm = 0, le_off = 0, symoff = 0, nsyms = 0, stroff = 0, strsize = 0;
	int have_text = 0, have_le = 0;
	memset(im, 0, sizeof *im);
	if (rd(t, hdr, &mh, sizeof mh) || mh.magic != MH_MAGIC || mh.sizeofcmds < 8 || mh.sizeofcmds > 65536) return -1;
	if (!(lc = malloc(mh.sizeofcmds))) return -1;
	if (rd(t, hdr + (uint32_t)sizeof mh, lc, mh.sizeofcmds)) {
		free(lc);
		return -1;
	}
	for (i = 0, off = 0; i < mh.ncmds && off + 8 <= mh.sizeofcmds; i++) {
		struct load_command c;
		memcpy(&c, lc + off, sizeof c);
		if (c.cmdsize < 8 || c.cmdsize > mh.sizeofcmds - off) break;
		if (c.cmd == LC_SEGMENT && c.cmdsize >= sizeof(struct segment_command)) {
			struct segment_command sg;
			memcpy(&sg, lc + off, sizeof sg);
			if (!strncmp(sg.segname, "__TEXT", 16)) {
				text_vm = sg.vmaddr;
				text_size = sg.vmsize;
				have_text = 1;
			} else if (!strncmp(sg.segname, "__LINKEDIT", 16)) {
				le_vm = sg.vmaddr;
				le_off = sg.fileoff;
				have_le = 1;
			}
		} else if (c.cmd == LC_SYMTAB && c.cmdsize >= sizeof(struct symtab_command)) {
			struct symtab_command st;
			memcpy(&st, lc + off, sizeof st);
			symoff = st.symoff;
			nsyms = st.nsyms;
			stroff = st.stroff;
			strsize = st.strsize;
		}
		off += c.cmdsize;
	}
	free(lc);
	if (!have_text) return -1;
	im->hdr = hdr;
	im->filetype = mh.filetype;
	im->slide = hdr - text_vm;
	im->hi = hdr + text_size;
	if (have_le && nsyms && nsyms < 400000) {
		/* in the shared cache these are offsets into the cache file, which this also handles */
		uint32_t base = le_vm + im->slide - le_off;
		im->symtab = base + symoff;
		im->nsyms = nsyms;
		im->strtab = base + stroff;
		im->strsize = strsize;
	}
	return 0;
}

/* the nearest symbol at or below addr */
static int img_sym(task_t t, const img_t *im, uint32_t addr, char *name, size_t namesz, uint32_t *off) {
	enum { CHUNK = 2048 };
	struct nlist *nl;
	uint32_t want = addr - im->slide, best = 0, best_strx = 0, i, k, n;
	int found = 0;
	if (!im->nsyms || !(nl = malloc(CHUNK * sizeof *nl))) return -1;
	for (i = 0; i < im->nsyms; i += n) {
		n = im->nsyms - i;
		if (n > CHUNK) n = CHUNK;
		if (rd(t, im->symtab + i * (uint32_t)sizeof *nl, nl, n * (uint32_t)sizeof *nl)) break;
		for (k = 0; k < n; k++) {
			if ((nl[k].n_type & N_STAB) || (nl[k].n_type & N_TYPE) != N_SECT) continue;
			if (nl[k].n_value <= want && (!found || nl[k].n_value >= best)) {
				best = nl[k].n_value;
				best_strx = nl[k].n_un.n_strx;
				found = 1;
			}
		}
	}
	free(nl);
	if (!found || best_strx >= im->strsize) return -1;
	rd_str(t, im->strtab + best_strx, name, namesz);
	if (!name[0]) return -1;
	*off = want - best;
	return 0;
}

/* the address of a symbol by name (used to find dyld's image list) */
static uint32_t img_find(task_t t, const img_t *im, const char *want) {
	struct nlist *nl;
	char *str;
	uint32_t i, v = 0;
	if (!im->nsyms || im->nsyms > 100000 || im->strsize > (1u << 20)) return 0;
	nl = malloc(im->nsyms * sizeof *nl);
	str = malloc(im->strsize + 1);
	if (nl && str && !rd(t, im->symtab, nl, im->nsyms * (uint32_t)sizeof *nl) && !rd(t, im->strtab, str, im->strsize)) {
		str[im->strsize] = 0;
		for (i = 0; i < im->nsyms; i++)
			if (nl[i].n_un.n_strx < im->strsize && (nl[i].n_type & N_TYPE) == N_SECT &&
			    !strcmp(str + nl[i].n_un.n_strx, want)) {
				v = nl[i].n_value + im->slide;
				break;
			}
	}
	free(nl);
	free(str);
	return v;
}

/* the shared cache image whose code contains addr, from the cache header in the child's memory */
static int cache_image(task_t t, uint32_t addr, img_t *im, char *path, size_t psz) {
	unsigned char h[0x28], *tab;
	uint32_t moff, mcnt, ioff, icnt, i, m0addr, m0size, m0file, best = 0, best_path = 0;
	uint64_t m0[3]; /* first mapping (the code): address, size, file offset */
	if (rd(t, cache_base, h, sizeof h) || memcmp(h, "dyld_v1", 7)) return -1;
	memcpy(&moff, h + 0x10, 4);
	memcpy(&mcnt, h + 0x14, 4);
	memcpy(&ioff, h + 0x18, 4);
	memcpy(&icnt, h + 0x1c, 4);
	if (!mcnt || mcnt > 16 || !icnt || icnt > 8192 || rd(t, cache_base + moff, m0, sizeof m0)) return -1;
	m0addr = (uint32_t)m0[0];
	m0size = (uint32_t)m0[1];
	m0file = (uint32_t)m0[2];
	if (addr < m0addr || addr - m0addr >= m0size) return -1;
	if (!(tab = malloc(icnt * 32))) return -1;
	if (rd(t, cache_base + ioff, tab, icnt * 32)) {
		free(tab);
		return -1;
	}
	for (i = 0; i < icnt; i++) { /* entries: address, mtime, inode (8 bytes each), path offset, pad */
		uint32_t a, p;
		memcpy(&a, tab + i * 32, 4);
		memcpy(&p, tab + i * 32 + 24, 4);
		if (a <= addr && a >= best) {
			best = a;
			best_path = p;
		}
	}
	free(tab);
	if (!best || img_parse(t, best, im) || addr >= im->hi) return -1;
	rd_str(t, m0addr + best_path - m0file, path, psz);
	return 0;
}

/* names the place addr is in: "libSystem.B.dylib _malloc+0x12", "dyld __dyld_start+0x40" */
static void place(task_t t, uint32_t addr, char *s, size_t sz) {
	img_t im;
	char name[96], file[160], r[64];
	const char *base;
	uint32_t off = 0, start = 0;
	if (addr < 0x1000) {
		snprintf(s, sz, "(null pointer)");
		return;
	}
	if (cache_image(t, addr, &im, file, sizeof file) == 0) {
		base = strrchr(file, '/') ? strrchr(file, '/') + 1 : file;
	} else {
		region(t, addr, r, sizeof r, &start);
		if (!start || img_parse(t, start, &im) || addr >= im.hi) {
			snprintf(s, sz, "(%s)", r);
			return;
		}
		base = im.filetype == MH_DYLINKER ? "dyld" : im.filetype == MH_EXECUTE ? cur_name : "a library";
	}
	if (img_sym(t, &im, addr, name, sizeof name, &off) == 0)
		snprintf(s, sz, "%s %s+0x%x", base, name, off);
	else
		snprintf(s, sz, "%s +0x%x", base, addr - im.hdr);
}

/* "dyld-132.1: 3 images (last libSystem.B.dylib), libSystem not started" */
static void dyld_state(task_t t, crash_t *cr) {
	struct task_dyld_info di;
	mach_msg_type_number_t n = TASK_DYLD_INFO_COUNT;
	uint32_t aii = 0, h[6], p = 0;
	char path[160], ver[40];
	const char *base;
	memset(&di, 0, sizeof di);
	if (task_info(t, TASK_DYLD_INFO, (task_info_t)&di, &n) == KERN_SUCCESS) aii = (uint32_t)di.all_image_info_addr;
	if (!aii) {
		img_t d;
		if (img_parse(t, DYLD_ADDR, &d) == 0 && d.filetype == MH_DYLINKER) aii = img_find(t, &d, "_dyld_all_image_infos");
	}
	if (!aii || rd(t, aii, h, sizeof h)) {
		add(cr, "    dyld: no image list");
		return;
	}
	/* version, count, array, notifier, 2 bools (detached, libSystem initialized), dyld address */
	path[0] = ver[0] = 0;
	if (h[1] && h[1] < 10000 && h[2]) {
		uint32_t e[3]; /* load address, path, mtime */
		if (!rd(t, h[2] + (h[1] - 1) * 12, e, sizeof e)) rd_str(t, e[1], path, sizeof path);
	}
	if (h[0] >= 5 && !rd(t, aii + 28, &p, 4) && p) {
		char *v, *e;
		rd_str(t, p, ver, sizeof ver);
		if ((v = strstr(ver, "PROJECT:")) != NULL) memmove(ver, v + 8, strlen(v + 8) + 1);
		if ((e = strchr(ver, '\n')) != NULL) *e = 0;
	}
	base = strrchr(path, '/') ? strrchr(path, '/') + 1 : path;
	add(cr, "    %s: %u images%s%s%s, libSystem %s", ver[0] ? ver : "dyld", h[1], path[0] ? " (last " : "", base,
	    path[0] ? ")" : "", h[0] < 2 ? "?" : ((unsigned char *)h)[17] ? "started" : "not started");
	if (h[0] >= 5 && !rd(t, aii + 32, &p, 4) && p) { /* dyld's own error message */
		char msg[120];
		rd_str(t, p, msg, sizeof msg);
		if (msg[0]) add(cr, "\n    dyld error: %s", msg);
	}
}

static const char *which_cache(task_t t) {
	unsigned char h[64];
	if (rd(t, cache_base, h, sizeof h)) return "none";
	if (have3 && !memcmp(h, hdr3, sizeof h)) return "iOS 3's";
	if (have4 && !memcmp(h, hdr4, sizeof h)) return "iOS 4's";
	return "unknown";
}

/* the region at or above *lo, top level (submaps not entered); 0 if there is one */
static int next_region(task_t t, uint32_t *lo, uint32_t *hi, vm_region_submap_info_data_64_t *info) {
	vm_address_t a = *lo;
	vm_size_t size = 0;
	natural_t depth = 0;
	mach_msg_type_number_t cnt = SUBMAP_INFO_V0_COUNT;
	memset(info, 0, sizeof *info);
	if (vm_region_recurse_64(t, &a, &size, &depth, (vm_region_recurse_info_t)info, &cnt) != KERN_SUCCESS) return -1;
	*lo = (uint32_t)a;
	*hi = (uint32_t)(a + size);
	if (*hi <= *lo) *hi = 0xffffffffu; /* the last region, ending at 4 GB */
	return 0;
}

/*
 * In a writable region [lo,hi): the argument block exec builds at the top of the stack. Above it
 * are the strings; at the stack pointer dyld gets are: mach header, argc, argv[], NULL, envp[]...
 * We find our first environment string, then the envp[0] pointer to it, and count back.
 */
static int args_in(task_t t, uint32_t lo, uint32_t hi, uint32_t *sp_out, int *mh_ok) {
	static unsigned char buf[16384];
	uint32_t start = hi - lo > (uint32_t)sizeof buf ? hi - (uint32_t)sizeof buf : lo, len = hi - start, i, s = 0;
	uint32_t el = (uint32_t)sizeof ENV0; /* with its NUL */
	if (len < el + 64 || rd(t, start, buf, len)) return -1;
	for (i = len - el + 1; i-- > 0;)
		if (!memcmp(buf + i, ENV0, el) && (i == 0 || buf[i - 1] == 0)) {
			s = start + i;
			break;
		}
	if (!s) return -1;
	for (i = (s - start) & ~3u; i >= 4; i -= 4) {
		uint32_t w, sp, argc_w, mh, magic = 0;
		memcpy(&w, buf + i - 4, 4);
		if (w != s) continue;
		/* envp[0] is at start+i-4; below it: NULL, argv[argc], argc, mach header */
		sp = start + i - 4 - 12 - 4 * (uint32_t)cur_argc;
		if (sp < start || sp > start + i) return -1;
		memcpy(&argc_w, buf + (sp - start) + 4, 4);
		memcpy(&mh, buf + (sp - start), 4);
		if (argc_w != (uint32_t)cur_argc) return -1;
		*mh_ok = mh >= 0x1000 && !rd(t, mh, &magic, 4) && magic == MH_MAGIC;
		*sp_out = sp;
		return 0;
	}
	return -1;
}

static int find_args(task_t t, uint32_t *sp, uint32_t *lo_out, uint32_t *hi_out, int *mh_ok) {
	uint32_t lo = 0x1000, hi = 0;
	int n;
	vm_region_submap_info_data_64_t info;
	for (n = 0; n < 96; n++, lo = hi) {
		if (next_region(t, &lo, &hi, &info)) break;
		if (info.is_submap ||
		    (info.protection & (VM_PROT_READ | VM_PROT_WRITE)) != (VM_PROT_READ | VM_PROT_WRITE))
			continue;
		if (args_in(t, lo, hi, sp, mh_ok) == 0) {
			*lo_out = lo;
			*hi_out = hi;
			return 0;
		}
		if (hi == 0xffffffffu) break;
	}
	return -1;
}

static void build_memmap(task_t t) {
	uint32_t lo = 0, hi = 0;
	int n;
	vm_region_submap_info_data_64_t info;
	char p1[4], p2[4];
	for (n = 0; n < 16; n++, lo = hi) {
		if (next_region(t, &lo, &hi, &info)) break;
		M("    %08x-%08x %s/%s%s\n", lo, hi, prot(info.protection, p1), prot(info.max_protection, p2),
		  info.is_submap ? " shared" : info.user_tag == VM_MEMORY_STACK ? " stack" : "");
		if (hi == 0xffffffffu) break;
	}
}

static void explain(crash_t *cr, task_t task, thread_t thread, int exc, int c0, int c1, pid_t pid) {
	arm_thread_state_t st;
	mach_msg_type_number_t n = ARM_THREAD_STATE_COUNT;
	char where[200];
	uint32_t a = (uint32_t)c1, f = 0;
	if (exc == EXC_BAD_ACCESS) {
		const char *what = c0 == KERN_INVALID_ADDRESS        ? "nothing mapped at"
		                   : c0 == KERN_PROTECTION_FAILURE ? "access not allowed at"
		                   : c0 == KERN_CODESIGN_ERROR     ? "code signature refused at"
		                   : c0 == 0x101                   ? "misaligned access at"
		                                                   : NULL;
		if (what) add(cr, "    %s %08x\n", what, a);
		else add(cr, "    bad access (code %d) at %08x\n", c0, a);
	} else if (exc == EXC_BAD_INSTRUCTION) {
		add(cr, "    illegal instruction (%x %x)\n", c0, c1);
	} else if (exc == EXC_BREAKPOINT) {
		add(cr, "    trap (%x %x)\n", c0, c1);
	} else {
		add(cr, "    exception %d (%x %x)\n", exc, c0, c1);
	}
	snprintf(cr->sig, sizeof cr->sig, "%d/%d", exc, c0);
	memset(&st, 0, sizeof st);
	if (thread_get_state(thread, ARM_THREAD_STATE, (thread_state_t)&st, &n) == KERN_SUCCESS) {
		uint32_t fp = st.__r[7], lr = st.__lr & ~1u, i, any = 0;
		place(task, st.__pc, where, sizeof where);
		add(cr, "    pc %08x %s\n", st.__pc, where);
		snprintf(cr->sig, sizeof cr->sig, "%d/%d %s", exc, c0, where);
		place(task, lr, where, sizeof where);
		add(cr, "    lr %08x %s\n", st.__lr, where);
		for (i = 0; i < 3 && fp; i++) { /* the frame chain: r7 points at (saved r7, saved lr) */
			uint32_t fr[2];
			if (rd(task, fp, fr, sizeof fr) || !fr[1]) break;
			if (i || (fr[1] & ~1u) != lr) {
				place(task, fr[1] & ~1u, where, sizeof where);
				add(cr, "    <- %08x %s\n", fr[1], where);
			}
			if (fr[0] <= fp) break;
			fp = fr[0];
		}
		add(cr, "    sp %08x cpsr %08x r0 %08x\n", st.__sp, st.__cpsr, st.__r[0]);
		for (i = 1; i < 13; i++) any |= st.__r[i];
		if (!any) {
			add(cr, "    r1-r12 all 0\n");
		} else {
			add(cr, "    r1-6 %x %x %x %x %x %x\n", st.__r[1], st.__r[2], st.__r[3], st.__r[4], st.__r[5], st.__r[6]);
			add(cr, "    r7-12 %x %x %x %x %x %x\n", st.__r[7], st.__r[8], st.__r[9], st.__r[10], st.__r[11],
			    st.__r[12]);
		}
		if (st.__sp < 0x1000 && (st.__cpsr & 0x20000000u))
			add(cr, "    = exec failed half way (error return)\n");
		if (st.__sp < 0x1000) { /* no stack pointer: where did exec put the arguments? */
			uint32_t sp = 0, lo = 0, hi = 0;
			int mh_ok = 0;
			cr->no_sp = 1;
			if (find_args(task, &sp, &lo, &hi, &mh_ok) == 0) {
				cr->sp_found = mh_ok;
				add(cr, "    args on stack %08x-%08x\n", lo, hi);
				add(cr, "    sp should be %08x%s\n", sp, mh_ok ? " (mach header ok)" : " (no mach header)");
			} else {
				add(cr, "    no argument block on any stack\n");
				if (!memmap_len) build_memmap(task);
			}
		}
	} else {
		add(cr, "    (registers unreadable)\n");
	}
	if (exc == EXC_BAD_ACCESS) {
		region(task, a, where, sizeof where, NULL);
		add(cr, "    at %08x: %s\n", a, where);
	}
	dyld_state(task, cr);
	add(cr, "\n    cache: %s", which_cache(task));
	if (csops && csops(pid, 0, &f, sizeof f) == 0) add(cr, ", cs flags %x", f);
	add(cr, "\n");
}

/* gives a thread that faulted for lack of a stack pointer the one exec meant it to have */
static int fix_sp(task_t task, thread_t thread) {
	arm_thread_state_t st;
	mach_msg_type_number_t n = ARM_THREAD_STATE_COUNT;
	uint32_t sp = 0, lo = 0, hi = 0;
	int mh_ok = 0;
	memset(&st, 0, sizeof st);
	if (thread_get_state(thread, ARM_THREAD_STATE, (thread_state_t)&st, &n) != KERN_SUCCESS || st.__sp >= 0x1000)
		return 0;
	if (find_args(task, &sp, &lo, &hi, &mh_ok) != 0 || !mh_ok) return 0;
	st.__sp = sp;
	return thread_set_state(thread, ARM_THREAD_STATE, (thread_state_t)&st, ARM_THREAD_STATE_COUNT) == KERN_SUCCESS;
}

/* ---------- catching exceptions ---------- */

typedef struct {
	mach_msg_header_t head;
	mach_msg_body_t body;
	mach_msg_port_descriptor_t thread;
	mach_msg_port_descriptor_t task;
	NDR_record_t ndr;
	exception_type_t exception;
	mach_msg_type_number_t code_count;
	integer_t code[2];
	char trailer[128];
} exc_req_t;

typedef struct {
	mach_msg_header_t head;
	NDR_record_t ndr;
	kern_return_t ret;
} exc_rep_t;

/* waits up to wait_ms for one exception message; describes the first one, answers all */
static void catch_one(crash_t *cr, pid_t pid, int wait_ms, int mode) {
	exc_req_t m;
	exc_rep_t r;
	kern_return_t answer = KERN_FAILURE; /* not handled: the kernel goes on and sends the usual signal */
	memset(&m, 0, sizeof m);
	if (mach_msg(&m.head, MACH_RCV_MSG | MACH_RCV_TIMEOUT, 0, (mach_msg_size_t)sizeof m, exc_port,
	             (mach_msg_timeout_t)wait_ms, MACH_PORT_NULL) != MACH_MSG_SUCCESS)
		return;
	if (m.head.msgh_id == 2401 && (m.head.msgh_bits & MACH_MSGH_BITS_COMPLEX) && m.body.msgh_descriptor_count == 2) {
		if (m.exception == EXC_CRASH) { /* sent when it dies; nothing left to look at */
			answer = KERN_SUCCESS;
		} else if ((mode & M_FIXSP) && !cr->fixed && m.exception == EXC_BAD_ACCESS && fix_sp(m.task.name, m.thread.name)) {
			cr->fixed = 1;
			answer = KERN_SUCCESS; /* it runs on from the same instruction, now with a stack */
		} else if (!cr->have) {
			cr->have = 1;
			explain(cr, m.task.name, m.thread.name, m.exception, m.code_count > 0 ? m.code[0] : 0,
			        m.code_count > 1 ? m.code[1] : 0, pid);
		}
		mach_port_deallocate(mach_task_self(), m.thread.name);
		mach_port_deallocate(mach_task_self(), m.task.name);
	}
	if (m.head.msgh_remote_port == MACH_PORT_NULL) return;
	memset(&r, 0, sizeof r);
	r.head.msgh_bits = MACH_MSGH_BITS(MACH_MSGH_BITS_REMOTE(m.head.msgh_bits), 0);
	r.head.msgh_size = (mach_msg_size_t)sizeof r;
	r.head.msgh_remote_port = m.head.msgh_remote_port;
	r.head.msgh_local_port = MACH_PORT_NULL;
	r.head.msgh_id = m.head.msgh_id + 100;
	r.ndr = NDR_record;
	r.ret = answer;
	mach_msg(&r.head, MACH_SEND_MSG | MACH_SEND_TIMEOUT, (mach_msg_size_t)sizeof r, 0, MACH_PORT_NULL, 1000,
	         MACH_PORT_NULL);
}

/* ---------- running a program ---------- */

static void say(const char *s) { (void)!write(1, s, strlen(s)); }

/* Runs argv, inside the chroot if chroot_dir is set. Returns 0 and fills status, or -1 if it couldn't start. */
static int run(const char *const argv[], const char *chroot_dir, int mode, int *status, int *timed_out, crash_t *cr) {
	exception_mask_t masks[EXC_TYPES_COUNT];
	mach_port_t ports[EXC_TYPES_COUNT];
	exception_behavior_t behaviors[EXC_TYPES_COUNT];
	thread_state_flavor_t flavors[EXC_TYPES_COUNT];
	mach_msg_type_number_t nsaved = EXC_TYPES_COUNT, i;
	int p[2], devnull, catching = 0, k;
	pid_t pid;
	size_t n = 0;
	time_t t0;
	*timed_out = 0;
	*status = 0;
	out[0] = 0;
	memset(cr, 0, sizeof *cr);
	for (cur_argc = 0; argv[cur_argc]; cur_argc++) {
	}
	if (pipe(p)) return -1;
	devnull = open("/dev/null", O_RDONLY);
	/* the child inherits our exception ports across fork and exec: point them at our port for the fork */
	if (exc_port != MACH_PORT_NULL &&
	    task_get_exception_ports(mach_task_self(), EXC_MASKS, masks, &nsaved, ports, behaviors, flavors) == KERN_SUCCESS &&
	    task_set_exception_ports(mach_task_self(), EXC_MASKS, exc_port, EXCEPTION_DEFAULT, ARM_THREAD_STATE) == KERN_SUCCESS)
		catching = 1;
	pid = fork();
	if (pid == 0) {
		char *env[8];
		int e = 0;
		env[e++] = ENV0; /* first: the stack fix looks for it */
		env[e++] = "HOME=/var/root";
		if (mode & M_TRACE) {
			env[e++] = "DYLD_PRINT_SEGMENTS=1";
			env[e++] = "DYLD_PRINT_LIBRARIES=1";
			env[e++] = "DYLD_PRINT_INITIALIZERS=1";
			env[e++] = "DYLD_PRINT_APIS=1";
		}
		env[e] = NULL;
		if (devnull >= 0) dup2(devnull, 0);
		dup2(p[1], 1);
		dup2(p[1], 2);
		close(p[0]);
		close(p[1]);
		if (chroot_dir && (chroot(chroot_dir) || chdir("/"))) {
			say("try_ios3: chroot failed: ");
			say(strerror(errno));
			say("\n");
			_exit(126);
		}
		execve(argv[0], (char *const *)argv, env);
		say("try_ios3: can't start it: ");
		say(strerror(errno));
		say("\n");
		_exit(127);
	}
	if (catching) /* back to our own handlers; only the child keeps ours */
		for (i = 0; i < nsaved; i++) {
			task_set_exception_ports(mach_task_self(), masks[i], ports[i], behaviors[i], flavors[i]);
			if (MACH_PORT_VALID(ports[i])) mach_port_deallocate(mach_task_self(), ports[i]);
		}
	if (devnull >= 0) close(devnull);
	close(p[1]);
	if (pid < 0) {
		close(p[0]);
		return -1;
	}
	t0 = time(NULL);
	for (;;) {
		/* poll, not select: the new SDK's FD_SET needs a function iOS 4 doesn't have */
		struct pollfd pf;
		int r;
		pf.fd = p[0];
		pf.events = POLLIN;
		pf.revents = 0;
		r = poll(&pf, 1, catching ? 50 : 1000);
		if (r > 0) {
			char buf[512];
			ssize_t m = read(p[0], buf, sizeof buf);
			if (m <= 0) break;
			if (n + (size_t)m > sizeof out - 1) { /* keep the tail */
				size_t drop = n + (size_t)m - (sizeof out - 1);
				memmove(out, out + drop, n - drop);
				n -= drop;
			}
			memcpy(out + n, buf, (size_t)m);
			n += (size_t)m;
			out[n] = 0;
		} else if (r < 0 && errno != EINTR) {
			break;
		}
		if (catching) catch_one(cr, pid, 50, mode);
		if (time(NULL) - t0 > 15) {
			kill(pid, SIGKILL);
			*timed_out = 1;
			break;
		}
	}
	close(p[0]);
	/* collect the exit status, still answering exceptions so the child can't hang waiting for us */
	for (k = 0;; k++) {
		pid_t w = waitpid(pid, status, WNOHANG);
		if (w == pid || (w < 0 && errno != EINTR)) break;
		if (catching) catch_one(cr, pid, 100, mode);
		else usleep(100000);
		if (k == 50) kill(pid, SIGKILL);
		if (k > 300) break;
	}
	return 0;
}

static const char *signame(int s) {
	switch (s) {
	case SIGILL: return "SIGILL, illegal instruction";
	case SIGTRAP: return "SIGTRAP";
	case SIGABRT: return "SIGABRT, aborted";
	case SIGBUS: return "SIGBUS, bus error";
	case SIGSEGV: return "SIGSEGV, bad memory access";
	case SIGKILL: return "SIGKILL, killed";
	case SIGSYS: return "SIGSYS, unknown system call";
	default: return "signal";
	}
}

/* up to max lines of s (the first ones, or the last ones), indented */
static void show(const char *s, int max, int last, const char *indent) {
	const char *p = s + strlen(s);
	int lines = 0;
	if (last) { /* step back over max lines */
		while (p > s && p[-1] == '\n') p--;
		while (p > s && lines < max) {
			p--;
			if (*p == '\n') lines++;
		}
		if (*p == '\n') p++;
		s = p;
		lines = 0;
	}
	while (*s && lines < max) {
		const char *nl = strchr(s, '\n');
		size_t len = nl ? (size_t)(nl - s) : strlen(s);
		if (len > 60) len = 60;
		P("%s%.*s\n", indent, (int)len, s);
		lines++;
		s = nl ? nl + 1 : s + strlen(s);
	}
}

/* the status of one run, without the newline; returns 1 if it ran */
static int report(const char *label, int ok_needs_hello, int status, int timed_out) {
	if (timed_out) {
		P("%s: still running after 15 s, stopped", label);
	} else if (WIFEXITED(status) && WEXITSTATUS(status) < 126 && !strstr(out, "dyld:") &&
	           (!ok_needs_hello || strstr(out, "hello from inside"))) {
		P("%s: RAN (exit %d)", label, WEXITSTATUS(status));
		return 1;
	} else if (WIFEXITED(status)) {
		P("%s: FAILED (exit %d)", label, WEXITSTATUS(status));
	} else if (WIFSIGNALED(status)) {
		P("%s: CRASHED (%s)", label, signame(WTERMSIG(status)));
	}
	return 0;
}

static void plist_value(const char *plist, const char *key, char *val, size_t sz) {
	const char *p = strstr(plist, key), *s, *e;
	val[0] = 0;
	if (!p || !(s = strstr(p, "<string>")) || !(e = strstr(s, "</string>")) || e - s - 8 >= (long)sz) return;
	memcpy(val, s + 8, (size_t)(e - s - 8));
	val[e - s - 8] = 0;
}

/* reads a shared cache's first bytes; base gets its first mapping's address */
static int read_cache_header(const char *path, unsigned char *h, uint32_t *base) {
	unsigned char b[0x200];
	uint32_t moff;
	int fd = open(path, O_RDONLY);
	ssize_t got;
	if (fd < 0) return 0;
	got = read(fd, b, sizeof b);
	close(fd);
	if (got < 0x40 || memcmp(b, "dyld_v1", 7)) return 0;
	memcpy(h, b, 64);
	memcpy(&moff, b + 0x10, 4);
	if (base && moff + 8 <= (uint32_t)got) memcpy(base, b + moff, 4);
	return 1;
}

static int copy_file(const char *src, const char *dst, mode_t mode) {
	char buf[16384];
	int in, o, ok = 1;
	ssize_t m;
	if ((in = open(src, O_RDONLY)) < 0) return -1;
	unlink(dst);
	if ((o = open(dst, O_WRONLY | O_CREAT | O_EXCL, mode)) < 0) {
		close(in);
		return -1;
	}
	while ((m = read(in, buf, sizeof buf)) > 0)
		if (write(o, buf, (size_t)m) != m) ok = 0;
	if (m < 0) ok = 0;
	if (fchmod(o, mode)) ok = 0;
	close(in);
	if (close(o)) ok = 0;
	if (!ok) unlink(dst);
	return ok ? 0 : -1;
}

/* the kernel log: everything (newest last), or NULL */
static char *klog(size_t *len) {
	enum { SZ = 256 * 1024 };
	char *b;
	int n;
	*len = 0;
	if (!proc_kmsgbuf || !(b = malloc(SZ + 1))) return NULL;
	n = proc_kmsgbuf(b, SZ);
	if (n <= 1) {
		free(b);
		return NULL;
	}
	b[n] = 0;
	*len = strlen(b);
	return b;
}

/* kernel log lines that appeared since before, the relevant ones */
static void klog_new(const char *before, size_t blen) {
	static const char *const keys[] = {"CODE SIGN", "cs_", "shared_region", "AMFI", "dyld", "andbox", "mount",
	                                   "nvram", "fsck", "try_ios3", "denied", "kill", "exec", "signature"};
	size_t alen, len, start = 0, i, k;
	char *now = klog(&len), *s;
	int shown = 0, other = 0;
	if (!now) {
		P("Kernel log: not readable\n");
		return;
	}
	if (before && blen > 1) { /* find where the old log ended: its last 160 bytes before the final newline */
		const char *end = before + blen;
		const char *anchor;
		int found = 0;
		if (end[-1] == '\n') end--;
		alen = (size_t)(end - before) < 160 ? (size_t)(end - before) : 160;
		anchor = end - alen;
		for (i = len >= alen ? len - alen + 1 : 0; i-- > 0;)
			if (!memcmp(now + i, anchor, alen)) {
				start = i + alen;
				found = 1;
				break;
			}
		if (!found) start = 0; /* the old end scrolled away: everything is new */
	}
	P("Kernel log, new lines:\n");
	for (s = now + start; *s;) {
		char *nl = strchr(s, '\n');
		size_t l = nl ? (size_t)(nl - s) : strlen(s);
		int hit = 0;
		for (k = 0; k < sizeof keys / sizeof keys[0] && !hit; k++) {
			size_t kl = strlen(keys[k]);
			for (i = 0; i + kl <= l && !hit; i++)
				if (!memcmp(s + i, keys[k], kl)) hit = 1;
		}
		if (l && hit && shown < 6) {
			P("    %.*s\n", (int)(l > 60 ? 60 : l), s);
			shown++;
		} else if (l) {
			other++;
		}
		s = nl ? nl + 1 : s + l;
	}
	if (!shown && !other) P("    (none)\n");
	else if (other) P("    (+%d other lines)\n", other);
	free(now);
}

/* shows page n of the saved report */
static int show_page(int page) {
	static char buf[65536];
	int fd = open(REPORT, O_RDONLY), line = 0, first = (page - 1) * PAGE;
	ssize_t got;
	const char *s;
	if (fd < 0) {
		printf("No report yet: run try_ios3 first\n");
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
	if (line > first + PAGE) printf("-- more: try_ios3 p%d --\n", page + 1);
	else printf("-- end of report --\n");
	return 0;
}

static void list_programs(void) {
	static const char *const dirs[] = {"/bin", "/sbin", "/usr/bin", "/usr/sbin"};
	unsigned i;
	for (i = 0; i < sizeof dirs / sizeof dirs[0]; i++) {
		char path[1024];
		DIR *d;
		struct dirent *de;
		int shown = 0;
		snprintf(path, sizeof path, "%s%s", root, dirs[i]);
		if (!(d = opendir(path))) continue;
		P("    %s:", dirs[i]);
		while ((de = readdir(d)) != NULL && shown < 8) {
			if (de->d_name[0] == '.') continue;
			P(" %s", de->d_name);
			shown++;
		}
		P("\n");
		closedir(d);
	}
}

/* ---------- the files we put into iOS 3 for a while ---------- */

static char hello_copy[1024];  /* our copy inside iOS 3 */
static char dyld3[1024];       /* <root>/usr/lib/dyld */
static char dyld3_saved[1024]; /* iOS 3's dyld while iOS 4's is in its place */

static char devdir[1024];      /* <root>/dev */
static int dev_mounted, dev_err;

/*
 * exec inside the chroot needs /dev/null there (this kernel opens it on every exec), and a booted
 * system has devfs on /dev: so we mount one for the test. One left from an interrupted run is
 * recognised (something is mounted on <root>/dev) and unmounted at the end.
 */
static void dev_up(void) {
	struct stat a, b;
	snprintf(devdir, sizeof devdir, "%s/dev", root);
	if (stat(root, &a) != 0) return;
	if (stat(devdir, &b) != 0 && (mkdir(devdir, 0755) != 0 || stat(devdir, &b) != 0)) {
		dev_err = errno;
		return;
	}
	if (a.st_dev != b.st_dev) {
		dev_mounted = 2;
		return;
	}
	if (mount("devfs", devdir, 0, NULL) == 0) dev_mounted = 1;
	else dev_err = errno;
}

static void dev_down(void) {
	if (dev_mounted && (unmount(devdir, 0) == 0 || unmount(devdir, MNT_FORCE) == 0)) dev_mounted = 0;
}

/* puts iOS 3's dyld back if it was moved aside (also after an interrupted run) */
static void dyld_back(void) {
	if (access(dyld3_saved, F_OK) == 0) rename(dyld3_saved, dyld3);
}

static void on_signal(int s) {
	dyld_back();
	dev_down();
	if (hello_copy[0]) unlink(hello_copy);
	signal(s, SIG_DFL);
	raise(s);
}

/* copies this program into iOS 3, so it can run on iOS 3's dyld and libraries */
static int make_hello(void) {
	char self[1024];
	uint32_t sz = sizeof self;
	char dst[1024];
	if (_NSGetExecutablePath(self, &sz) != 0) return -1;
	snprintf(dst, sizeof dst, "%s%s", root, HELLO);
	if (copy_file(self, dst, 0755) != 0) return -1;
	snprintf(hello_copy, sizeof hello_copy, "%s", dst);
	return 0;
}

/* ---------- the tests ---------- */

enum { R_SKIP, R_RAN, R_FAIL };
static int fix_tried; /* a run with the stack pointer set by us was made */

typedef struct {
	int normal, fixed, dyld4; /* R_SKIP / R_RAN / R_FAIL with iOS 3's dyld, with sp set, with iOS 4's dyld */
	char sig[200];
} result_t;

static const char *test_name(unsigned i) { return i == 0 ? "hello" : strrchr(tests[i][0], '/') + 1; }

/* a successful run's output, a few lines; for nvram only how many (its values stay off the screen) */
static void show_out(unsigned i, int max) {
	const char *s;
	int n = 0;
	if (tests[i] != t_nvram) {
		show(out, max, 0, "    ");
		return;
	}
	for (s = out; *s; s++)
		if (*s == '\n') n++;
	if (n) P("    (%d lines printed)\n", n);
	else show(out, max, 0, "    ");
}

/* prints a run's crash, or "same as [n]" if an earlier one crashed the same way */
static void crash_text(const crash_t *cr, result_t *res, unsigned i, int base) {
	unsigned j;
	if (!cr->have) {
		P("\n");
		show(out, 3, 0, "    ");
		return;
	}
	for (j = 0; j < i; j++)
		if (res[j].sig[0] && !strcmp(res[j].sig, cr->sig)) break;
	if (j < i) {
		P(", same as [%u]\n", base + j);
		show(out, 1, 0, "    ");
	} else {
		P("\n");
		show(out, 2, 0, "    ");
		P("%s", cr->text);
	}
	snprintf(res[i].sig, sizeof res[i].sig, "%s", cr->sig);
}

/* one test on whatever dyld is in iOS 3 now; for iOS 3's own dyld also once with the stack set */
static void one_test(unsigned i, int base, int own_dyld, result_t *res, int *trace_me) {
	const char *const *t = tests[i];
	char path[1024], label[96];
	struct stat st;
	crash_t cr;
	int status, timed_out, *slot = own_dyld ? &res[i].normal : &res[i].dyld4;
	*slot = R_SKIP;
	res[i].sig[0] = 0;
	if (i == 0 && !hello_copy[0]) {
		P("[%d] hello: couldn't copy myself, skipped\n", base);
		return;
	}
	snprintf(path, sizeof path, "%s%s", root, t[0]);
	if (stat(path, &st) != 0) {
		P("[%d] %s: not in this iOS 3, skipped\n", base + (int)i, test_name(i));
		return;
	}
	cur_name = test_name(i);
	snprintf(label, sizeof label, "[%d] %s", base + (int)i, i == 0 ? "hello (ours)" : cur_name);
	if (run(t, root, M_NORMAL, &status, &timed_out, &cr) != 0) {
		P("%s: couldn't start: %s\n", label, strerror(errno));
		return;
	}
	if (report(label, i == 0, status, timed_out)) {
		P("\n");
		show_out(i, 2);
		*slot = R_RAN;
		if (own_dyld) res[i].fixed = R_RAN;
		return;
	}
	*slot = R_FAIL;
	crash_text(&cr, res, i, base);
	if (!own_dyld) {
		if (*trace_me <= 0) *trace_me = (int)i;
		return;
	}
	res[i].fixed = R_FAIL;
	if (!cr.no_sp || !cr.sp_found) return;
	/* again, giving dyld the stack pointer when it faults for lack of one */
	fix_tried = 1;
	if (run(t, root, M_FIXSP, &status, &timed_out, &cr) != 0) return;
	if (!cr.fixed) {
		P("  sp set by us: couldn't set it\n");
		return;
	}
	if (report("  sp set by us", i == 0, status, timed_out)) {
		P("\n");
		show_out(i, 2);
		res[i].fixed = R_RAN;
		return;
	}
	if (cr.have) {
		P("\n");
		show(out, 2, 0, "    ");
		P("%s", cr.text);
	} else {
		P("\n");
		show(out, 3, 0, "    ");
	}
	if (*trace_me <= 0) *trace_me = (int)i;
}

/* dyld's own account of how far it got: the last lines of its trace */
static void trace(unsigned i, int mode, const char *what) {
	crash_t cr;
	int status, timed_out;
	cur_name = test_name(i);
	P("dyld trace, %s, %s:\n", cur_name, what);
	if (run(tests[i], root, mode | M_TRACE, &status, &timed_out, &cr) != 0) {
		P("    couldn't start it\n");
		return;
	}
	if (out[0]) show(out, 6, 1, "    ");
	else P("    (nothing printed)\n");
}

/* how many of the real iOS 3 programs ran: which = 0 own dyld, 1 with sp set, 2 iOS 4's dyld */
static int count(const result_t *res, int which) {
	unsigned i;
	int n = 0;
	for (i = 1; i < NTESTS; i++)
		if ((which == 0 ? res[i].normal : which == 1 ? res[i].fixed : res[i].dyld4) == R_RAN) n++;
	return n;
}

static const char *hello_word(int r) { return r == R_RAN ? "ran" : r == R_FAIL ? "failed" : "skipped"; }

/* the verdict and the summary, for the top of the report */
static void verdict(const result_t *res, int tried, int swap_ok) {
	int ran = count(res, 0), fixed = count(res, 1), ran4 = count(res, 2);
	P("try_ios3 " VERSION "\n");
	if (tried == 0) P("RESULT: UNSURE -- no test programs found\n");
	else if (ran > 0) P("RESULT: YES -- iOS 3 runs on this kernel\n");
	else if (fixed > 0 && ran4 > 0) P("RESULT: CLOSE -- iOS 3 runs with a stack fix or iOS 4's dyld\n");
	else if (fixed > 0) P("RESULT: CLOSE -- iOS 3 runs once dyld gets a stack\n");
	else if (ran4 > 0) P("RESULT: CLOSE -- iOS 3 runs with iOS 4's dyld\n");
	else P("RESULT: NO -- still crashing\n");
	if (tried > 0) {
		P("iOS 3's dyld: %d of %d ran (hello %s)\n", ran, tried, hello_word(res[0].normal));
		if (ran < tried && fix_tried) P(" with sp set by us: %d of %d (hello %s)\n", fixed, tried, hello_word(res[0].fixed));
		if (swap_ok) P("iOS 4's dyld: %d of %d ran (hello %s)\n", ran4, tried, hello_word(res[0].dyld4));
	}
}

int main(int argc, char *argv[]) {
	char path[1024], ver[64], build[64];
	static char body[sizeof rep];
	struct stat st;
	struct utsname u;
	result_t res[NTESTS];
	unsigned i;
	int tried = 0, trace3 = -1, trace4 = -1, swap_ok = 0, fd;
	char *klog0;
	size_t klog0_len = 0;

	if (argc >= 2 && !strcmp(argv[1], "--hello")) { /* we are the copy running inside iOS 3 */
		char *m = malloc(100);
		printf("hello from inside iOS 3 (pid %d)\n", (int)getpid());
		free(m);
		return 0;
	}
	if (argc >= 2 && argv[1][0] == 'p' && argv[1][1] >= '1' && argv[1][1] <= '9') return show_page(atoi(argv[1] + 1));
	setvbuf(stdout, NULL, _IONBF, 0);
	printf("try_ios3 " VERSION "\n");
	if (argc >= 2 && argv[1][0] == '/') root = argv[1];
	if (geteuid() != 0) {
		printf("[-] needs root: type su first\n");
		return 1;
	}
	snprintf(dyld3, sizeof dyld3, "%s/usr/lib/dyld", root);
	snprintf(dyld3_saved, sizeof dyld3_saved, "%s/usr/lib/dyld.ios3", root);
	if (access(dyld3_saved, F_OK) == 0) { /* an earlier run was interrupted: iOS 3's dyld goes back first */
		dyld_back();
		printf("[+] put iOS 3's dyld back from an earlier run\n");
	}
	if (stat(dyld3, &st) != 0) {
		printf("[-] iOS 3 isn't unpacked yet: run unpack_ios3 first\n");
		return 1;
	}
	signal(SIGINT, on_signal);
	signal(SIGTERM, on_signal);
	signal(SIGHUP, on_signal);
	memset(res, 0, sizeof res);
	dev_up();

	if (uname(&u) == 0) {
		const char *x = strstr(u.version, "xnu-");
		P("Kernel: %.40s\n", x ? x : u.release);
	}
	snprintf(path, sizeof path, "%s/System/Library/CoreServices/SystemVersion.plist", root);
	{
		FILE *f = fopen(path, "r");
		size_t len = f ? fread(out, 1, sizeof out - 1, f) : 0;
		out[len] = 0;
		if (f) fclose(f);
		plist_value(out, "<key>ProductVersion</key>", ver, sizeof ver);
		plist_value(out, "<key>ProductBuildVersion</key>", build, sizeof build);
		P("iOS 3 here: %s (%s)\n", ver[0] ? ver : "?", build[0] ? build : "?");
	}
	if (dev_mounted == 1) P("/dev: devfs mounted for the test\n");
	else if (dev_mounted == 2) P("/dev: devfs already mounted\n");
	else P("/dev: couldn't mount devfs: %s\n", strerror(dev_err));
	snprintf(path, sizeof path, "%s/System/Library/Caches/com.apple.dyld/dyld_shared_cache_armv7", root);
	if (stat(path, &st) != 0)
		snprintf(path, sizeof path, "%s/System/Library/Caches/com.apple.dyld/dyld_shared_cache_armv6", root);
	have3 = read_cache_header(path, hdr3, &cache_base);
	have4 = read_cache_header("/System/Library/Caches/com.apple.dyld/dyld_shared_cache_armv7", hdr4, NULL);
	if (!have3) P("[!] no dyld shared cache in iOS 3\n");
	if (mach_port_allocate(mach_task_self(), MACH_PORT_RIGHT_RECEIVE, &exc_port) != KERN_SUCCESS ||
	    mach_port_insert_right(mach_task_self(), exc_port, exc_port, MACH_MSG_TYPE_MAKE_SEND) != KERN_SUCCESS) {
		exc_port = MACH_PORT_NULL;
		P("[!] can't catch crashes, only signals\n");
	}
	klog0 = klog(&klog0_len);
	if (make_hello() != 0) hello_copy[0] = 0;

	/* 1-4: on iOS 3's own dyld */
	printf("testing: ");
	P("\nOn iOS 3's own dyld:\n");
	for (i = 0; i < NTESTS; i++) {
		printf("%u ", i + 1);
		one_test(i, 1, 1, res, &trace3);
		if (i > 0 && res[i].normal != R_SKIP) tried++;
	}
	if (trace3 >= 0) { /* the stack fix got it going, then something else failed */
		printf("t ");
		trace((unsigned)trace3, M_FIXSP, "sp set by us");
	}

	/* 5-8: the same, with iOS 4's dyld copied into iOS 3, if a real iOS 3 program failed */
	if (count(res, 0) < tried) {
		P("\nWith iOS 4's dyld in iOS 3:\n");
		if (rename(dyld3, dyld3_saved) != 0) {
			P("    couldn't move iOS 3's dyld aside: %s\n", strerror(errno));
		} else {
			if (copy_file("/usr/lib/dyld", dyld3, 0755) != 0) {
				P("    couldn't copy iOS 4's dyld: %s\n", strerror(errno));
			} else {
				swap_ok = 1;
				for (i = 0; i < NTESTS; i++) {
					printf("%u ", i + 5);
					one_test(i, 5, 0, res, &trace4);
				}
				if (trace4 >= 0) {
					printf("t ");
					trace((unsigned)trace4, M_NORMAL, "iOS 4's dyld");
				}
			}
			dyld_back(); /* iOS 3's dyld back in place */
		}
	}
	if (stat(dyld3, &st) != 0 || access(dyld3_saved, F_OK) == 0) P("[!] iOS 3's dyld is not back in place!\n");
	printf("\n");

	if (memmap_len) P("\nMemory at the first crash:\n%s", memmap);
	P("\n");
	klog_new(klog0, klog0_len);
	free(klog0);
	if (hello_copy[0]) unlink(hello_copy);
	dev_down();
	if (dev_mounted) P("[!] devfs still mounted on %s\n", devdir);
	if (tried == 0) {
		P("[-] none of the test programs exist. Programs here:\n");
		list_programs();
	}

	/* the verdict goes on top */
	memcpy(body, rep, rep_len + 1);
	rep_len = 0;
	rep[0] = 0;
	verdict(res, tried, swap_ok);
	P("%s", body);
	if (rep_len >= sizeof rep - 1) P("\n[report cut short]\n");

	unlink(REPORT);
	fd = open(REPORT, O_WRONLY | O_CREAT | O_EXCL, 0644);
	if (fd < 0 || write(fd, rep, rep_len) != (ssize_t)rep_len) {
		printf("[!] couldn't save %s, here is all of it:\n%s", REPORT, rep);
		if (fd >= 0) close(fd);
		return 1;
	}
	close(fd);
	show_page(1);
	return count(res, 0) + count(res, 1) + count(res, 2) > 0 ? 0 : 1;
}
