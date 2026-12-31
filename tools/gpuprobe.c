/*
 * gpuprobe (0.1.29) -- on iOS 4 only (ios3_boot web runs it, as root). It starts iOS 4's own OpenGL ES once, the
 * way any app does (a context, made current, its names read; then a 16x16 picture of its own, cleared once: nothing
 * is shown on the screen), and writes down each message its graphics driver sends the graphics chip's part in the
 * kernel (SGXDriver), word by word, with the answers.
 *
 * Why: iOS 4's kernel refuses iOS 3's graphics driver (its call 0 to SGXDriver gets e00002c7, "Mismatched client
 * version found"), so iOS 3 draws nothing. The SpringBoard helper writes what iOS 3's driver sends in the same lines
 * ("gpu call SGXDriver 0 [2865] N bytes: ..."), so the two can be compared word by word.
 *
 * It only looks: every message goes to the kernel as it is, and every answer comes back as it is. How it sees them:
 * the pointers to mach_msg in every library (IOKit's too) are set to this program's, and in the libraries loaded
 * later (the graphics driver's bundle), as the helper does in iOS 3. Each line on stdout:
 *   gpu open <class> type <t> (2862): ok|error <x>; properties: <size and start> | none
 *   gpu call <class> <n> [<id>] <size> bytes[ i/k]: <the message's 32-bit words from the call's number on>
 *   gpu answer <class> <n> <size> bytes[ i/k]: <the answer's words from its result on>
 *   gpu map <class>, memory <t>: ok, at <address>, <size> bytes | error <x>
 * (<class>: the class of the part the connection was opened to; .<t> after it when the connection's type isn't 2).
 * The first 2 of each call number on each connection, at most 96 words each, at most 140 lines in all.
 * 0.1.32: then the picture memory (IOSurface: the kernel's IOSurfaceRoot; iOS 3's IOSurface asks for it as
 * IOCoreSurfaceRoot): iOS 4's own IOSurface framework makes a 16x16 one, finds it by its number, locks and unlocks
 * it and lets it go, and its messages are written the same way, after "-- the picture memory (IOSurface) --". And a
 * connection opened before this program looked (in a library's start) is named by its own class when it's first used.
 * 0.1.32 (2): OpenGL ES's limits, as iOS 3's CoreAnimation asks them ("gpu gl: glGetIntegerv(...)": it wants two texture
 * units at least); and the screen, after "-- the screen (IOMobileFramebuffer)": iOS 4's own IOMobileFramebuffer finds
 * it and its picture memory (layer 0's own) as the helper does in iOS 3 when it draws the screen with the main chip,
 * and their messages are written the same way. Its size and format only: its memory isn't locked or read (it holds
 * what iOS 4's screen shows now). A map's size: from the right place in 2863's answer (it was its address's top half).
 * 0.1.33: then iOS 4's own swap (how anything puts a picture on iOS 4's screen: SwapBegin, SwapSetLayer with the
 * screen's own picture memory on layer 0, SwapEnd), with the screen's calls in it held back: none gets to the kernel
 * (iOS 4's screen doesn't change), each gets a made-up answer (made_up). "gpuprobe swap" (ios3_boot go runs it) does
 * only the screen and the swap, and writes the screen's calls for the helper, one a line: "swapmsg <when> <id> <the
 * message's words from the call's number on>" (when: 0 before the swap, those went to the kernel; 1 SwapBegin's, 2
 * SwapSetLayer's, 3 SwapEnd's, held back). In iOS 3 the helper sends them, to put its own picture on the screen.
 * 0.1.34: then, read only, the screen's light (AppleARMBacklight's IODisplayParameters: brightness) and the power states
 * of the screen's parts (IOPowerManagement), after "-- the screen's light": "backlight: AppleARMBacklight brightness
 * <value> (min <min>, max <max>)", "power: AppleCLCD <now> of <most>, ...". At go they go in the swap's file: in iOS 3
 * the helper turns the light on to iOS 4's (0.1.33's screen stayed black: its light was off).
 * 0.1.35: "gpuprobe gputest" (ios3_boot go's watcher runs it once iOS 3's home screen is up): can an iOS 4 program use
 * the graphics chip while iOS 3 runs, and how fast? In pictures of its own only (nothing on the screen); lines "gt ...".
 * 0.1.37: then, straight into picture memory: a CAEAGLLayer of its own (never shown) given to the context, the picture
 * memories (IOSurface) that are new after it, and whether the chip's colors appear in them; "gpuprobe gputest drawable":
 * what the context asks of a drawable (an object of its own that only writes down each message).
 * 0.1.38: 0.1.37's layer got memory (640x960) but no picture memory was new: then it's shown (presentRenderbuffer:,
 * 3 times, red, green, red), and after each: the picture memories new since, and what the layer's contents are.
 * 0.1.36: a color read back may be 1 off (0.5 is 7f or 80: both right; 0.1.35 said "wrong" for 7f and stopped there).
 */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <unistd.h>
#include <dlfcn.h>
#include <pthread.h>
#include <sys/time.h>
#include <mach/mach.h>
#include <mach-o/loader.h>
#include <mach-o/nlist.h>
#include <mach-o/dyld.h>

#define VERSION   "0.1.180"
#define MAX_LINES 240 /* (0.1.72: 140 before; the 32x8 picture and the memories too) */
#define WORDS     96

static int lines; /* written */

/* (0.1.72) the graphics chip's memories mapped here (the newest 8), to see what the kernel wrote in them */
static struct { uint32_t at, n, type; } gmaps[8];
static int n_gmaps;
static void out(const char *f, ...);
static void gmaps_out(const char *when) {
	int i, from = n_gmaps > 8 ? n_gmaps - 8 : 0;
	for (i = from; i < n_gmaps; i++) {
		uint32_t at = gmaps[i & 7].at, n = gmaps[i & 7].n, o, w, cnt = 0, lim = n < 0x4000 ? n : 0x4000;
		char t[700];
		size_t l = 0;
		for (o = 0; o + 4 <= lim && cnt < 40; o += 4) {
			memcpy(&w, (const void *)(uintptr_t)(at + o), 4);
			if (!w) continue;
			l += (size_t)snprintf(t + l, sizeof t - l, " +%x=%08x", o, w);
			if (l >= sizeof t) l = sizeof t - 1;
			cnt++;
		}
		if (!l) snprintf(t, sizeof t, " all 0");
		out("gpu memory %u at %x (%x bytes), %s:%s (0.1.72)", gmaps[i & 7].type, at, n, when, t);
	}
}

static void out(const char *f, ...) {
	char b[1200];
	va_list ap;
	int n;
	va_start(ap, f);
	n = vsnprintf(b, sizeof b - 1, f, ap);
	va_end(ap);
	if (n < 0) return;
	if (n > (int)sizeof b - 2) n = (int)sizeof b - 2;
	b[n++] = '\n';
	(void)write(1, b, (size_t)n);
}

static uint32_t g32(const void *p) {
	uint32_t v;
	memcpy(&v, p, 4);
	return v;
}

static void p32(void *p, uint32_t v) { memcpy(p, &v, 4); }

/* ---------- the connections: which part each was opened to ---------- */

static struct {
	mach_port_t c;
	char label[72];
	uint8_t times[65]; /* how many of each call number were written (64: the numbers above 63) */
} conns[64];
static int nconns;

/* type: what it was opened with (~0u: not seen, opened before this program looked: the label is the class as it is) */
static void remember(mach_port_t c, const char *cls, uint32_t type) {
	int i;
	for (i = 0; i < nconns && conns[i].c != c; i++)
		;
	if (i == nconns) {
		if (nconns == 64) return;
		nconns++;
	}
	memset(&conns[i], 0, sizeof conns[i]);
	conns[i].c = c;
	if (type == 2 || type == ~0u) snprintf(conns[i].label, sizeof conns[i].label, "%s", cls);
	else snprintf(conns[i].label, sizeof conns[i].label, "%s.%u", cls, type);
}

static int conn_of(mach_port_t c) {
	int i;
	for (i = 0; i < nconns; i++)
		if (conns[i].c == c) return i;
	return -1;
}

/* ---------- the lines ---------- */

/* a message's words from 32 on (sz: its size): 16 to a line */
static void words(const char *what, const uint8_t *b, uint32_t sz) {
	char t[400];
	uint32_t w = sz > 32 ? (sz - 32) >> 2 : 0, i, j, parts;
	size_t l;
	if (w > WORDS) w = WORDS;
	parts = (w + 15) >> 4;
	if (!parts) parts = 1;
	for (i = 0; i < parts && lines < MAX_LINES; i++, lines++) {
		l = (size_t)snprintf(t, sizeof t, "gpu %s %u bytes", what, sz);
		if (parts > 1) l += (size_t)snprintf(t + l, sizeof t - l, " %u/%u", i + 1, parts);
		l += (size_t)snprintf(t + l, sizeof t - l, ":");
		for (j = i << 4; j < w && j < (i + 1) << 4 && l + 10 < sizeof t; j++) l += (size_t)snprintf(t + l, sizeof t - l, " %08x", g32(b + 32 + 4 * j));
		out("%s", t);
	}
}

/* an open's properties (XML, out of line): their size and start, on one line (copied with vm_read_overwrite: an
 * address that isn't there is an error, not a crash) */
static void props(const uint8_t *b, uint32_t ss, char *o, size_t cap) {
	char raw[200];
	vm_size_t got = 0;
	uint32_t a, n, i;
	size_t l;
	snprintf(o, cap, "none");
	if (ss < 52 || b[51] != MACH_MSG_OOL_DESCRIPTOR || !(a = g32(b + 40)) || !(n = g32(b + 44))) return;
	l = (size_t)snprintf(o, cap, "%u bytes", n);
	if (vm_read_overwrite(mach_task_self(), (vm_address_t)a, n < sizeof raw ? n : sizeof raw, (vm_address_t)(uintptr_t)raw, &got) ||
	    !got || got > sizeof raw)
		return;
	l += (size_t)snprintf(o + l, cap - l, ": ");
	for (i = 0; i < got && l + 1 < cap; i++) {
		char c = raw[i];
		if (c == '\n' || c == '\t' || c == '\r') c = ' ';
		if (c == ' ' && o[l - 1] == ' ') continue;
		if (c >= 32 && c < 127) o[l++] = c;
	}
	o[l] = 0;
}

/* ---------- 0.1.33: the swap's calls, held back ---------- */

static int swap_mode; /* gpuprobe swap: the screen's calls written for the helper (swapmsg), nothing else word by word */
static int hold;      /* 1-3: in SwapBegin, SwapSetLayer, SwapEnd: the screen's calls are held back */
static int nheld;     /* how many were */
static const char *const hold_s[4] = {"before the swap", "SwapBegin", "SwapSetLayer", "SwapEnd"};

/* one of the screen's calls for the helper: "swapmsg <when> <id> <its 32-bit words from 32 on>" */
static void swapmsg(int when, int id, const uint8_t *b, uint32_t ss) {
	static char t[32 + 9 * 1100];
	uint32_t w = ss > 32 ? (ss - 32) >> 2 : 0, j;
	size_t l;
	if (w > 1100) w = 1100;
	l = (size_t)snprintf(t, sizeof t, "swapmsg %d %d", when, id);
	for (j = 0; j < w; j++) l += (size_t)snprintf(t + l, sizeof t - l, " %08x", g32(b + 32 + 4 * j));
	t[l++] = '\n';
	(void)write(1, t, l);
}

/* a held-back call's made-up answer, in dst (rs: its room): ok, as many numbers and bytes out as the call asked for,
 * marked so the helper can find them in the calls after it: the numbers 0x7e57 + 0x100 * m + i, the bytes' words (the
 * first 64) 0x7e57 + 0x100 * m + 0x40 + j (m: which held-back call). at: where the call's number is (2865: 32; 2866:
 * after its port and references). The answer's shape as iOS 4's kernel makes it: the result, the numbers out (a
 * count, 8 bytes each), the bytes out (a count, the bytes padded to 4), the out of line size; then the trailer */
static mach_msg_return_t made_up(const uint8_t *b, uint32_t ss, uint32_t at, int id, mach_msg_header_t *dst, uint32_t rs, uint32_t m) {
	static uint8_t a[4500];
	mach_msg_header_t *h = (mach_msg_header_t *)a;
	uint32_t c1, c2, o, on, ob, i, sz, ndr = id == 2866 ? 40 : 24;
	if (ss < at + 12 || (c1 = g32(b + at + 4)) > 16 || ss < at + 12 + 8 * c1 || (c2 = g32(b + at + 8 + 8 * c1)) > 4096)
		return MACH_SEND_INVALID_DATA;
	o = at + 12 + 8 * c1 + ((c2 + 3) & ~3u);
	if (ss < o + 24 || (on = g32(b + o + 8)) > 16 || (ob = g32(b + o + 12)) > 4096) return MACH_SEND_INVALID_DATA;
	sz = 40 + 8 * on + 4 + ((ob + 3) & ~3u) + 4;
	if (rs < sz + 8 || sz + 8 > sizeof a) return MACH_RCV_TOO_LARGE;
	memset(a, 0, sz + 8);
	h->msgh_bits = MACH_MSGH_BITS(0, MACH_MSG_TYPE_MOVE_SEND_ONCE);
	h->msgh_size = sz;
	h->msgh_remote_port = MACH_PORT_NULL;
	h->msgh_local_port = ((const mach_msg_header_t *)b)->msgh_local_port;
	h->msgh_id = id + 100;
	memcpy(a + 24, b + ndr, 8); /* NDR, as the call's; the result (32): 0 */
	p32(a + 36, on);
	for (i = 0; i < on; i++) p32(a + 40 + 8 * i, 0x7e57 + 0x100 * m + i);
	p32(a + 40 + 8 * on, ob);
	for (i = 0; i < ob / 4 && i < 64; i++) p32(a + 44 + 8 * on + 4 * i, 0x7e57 + 0x100 * m + 0x40 + i);
	p32(a + sz + 4, 8); /* the trailer: kind 0, 8 bytes */
	memcpy(dst, a, sz + 8);
	return MACH_MSG_SUCCESS;
}

/* ---------- mach_msg, seen ---------- */

static kern_return_t (*get_class)(mach_port_t, char *); /* IOKit's IOObjectGetClass */
static pthread_mutex_t mx;
static int depth; /* inside: the messages this program sends itself (get-class) go as they are */

static mach_msg_return_t pass(mach_msg_header_t *m, mach_msg_option_t o, mach_msg_size_t ss, mach_msg_size_t rs, mach_port_name_t rn,
                              mach_msg_timeout_t to, mach_port_name_t nt, mach_msg_header_t *rm, mach_msg_size_t rl, int ow) {
	return ow ? mach_msg_overwrite(m, o, ss, rs, rn, to, nt, rm, rl) : mach_msg(m, o, ss, rs, rn, to, nt);
}

static mach_msg_return_t seen(mach_msg_header_t *m, mach_msg_option_t o, mach_msg_size_t ss, mach_msg_size_t rs, mach_port_name_t rn,
                              mach_msg_timeout_t to, mach_port_name_t nt, mach_msg_header_t *rm, mach_msg_size_t rl, int ow) {
	const uint8_t *b = (const uint8_t *)m;
	mach_msg_header_t *dst = ow && rm ? rm : m;
	int id, cx, k = -1, dump = 0, rv = (o & MACH_RCV_MSG) != 0, call = 0;
	uint32_t sel = 0, type = 0, c;
	mach_port_t port;
	char what[120], pr[260] = "none";
	mach_msg_return_t r;
	if (!(o & MACH_SEND_MSG) || !m || (uint32_t)m->msgh_id - 2800u >= 100u || ss < 24) return pass(m, o, ss, rs, rn, to, nt, rm, rl, ow);
	pthread_mutex_lock(&mx);
	if (depth || (lines >= MAX_LINES && !hold && !swap_mode)) { /* (0.1.33: the swap's calls are held back always) */
		r = pass(m, o, ss, rs, rn, to, nt, rm, rl, ow);
		pthread_mutex_unlock(&mx);
		return r;
	}
	depth++;
	id = m->msgh_id, port = m->msgh_remote_port, cx = (m->msgh_bits & MACH_MSGH_BITS_COMPLEX) != 0;
	if (id == 2862 && cx && ss >= 64 && g32(b + 24) == 2) type = g32(b + 60), props(b, ss, pr, sizeof pr);
	else if (id == 2863 && cx && ss >= 52 && g32(b + 24) == 1) type = g32(b + 48);
	else if ((id == 2865 || (id >= 2822 && id <= 2825)) && !cx && ss >= 36) sel = g32(b + 32), k = conn_of(port), call = 1;
	else if (id == 2866 && cx && ss >= 56 && g32(b + 24) == 1 && (c = g32(b + 48)) <= 8 && ss >= 56 + 8 * c)
		sel = g32(b + 52 + 8 * c), k = conn_of(port), call = 1;
	if (call && k < 0 && get_class) { /* opened before this program looked (0.1.32): its own class, asked once */
		char uc[128];
		if (get_class(port, uc)) snprintf(uc, sizeof uc, "?");
		remember(port, uc, ~0u);
		k = conn_of(port);
	}
	if (call && (hold || swap_mode) && (k < 0 || strstr(conns[k].label, "CLCD") || strstr(conns[k].label, "Framebuffer"))) {
		/* (0.1.33) the screen's: the swap's (in the swap, a call it can't tell the part of is held back too) */
		if (swap_mode && k >= 0) swapmsg(hold, id, b, ss);
		if (hold) { /* held back: a made-up answer, nothing to the kernel */
			uint32_t at = id == 2866 ? 52 + 8 * g32(b + 48) : 32;
			if (!swap_mode) {
				snprintf(what, sizeof what, "call %s %u [%d], held back (%s)", k >= 0 ? conns[k].label : "?", sel, id, hold_s[hold]);
				words(what, b, ss);
			}
			/* (the marks: the written ones numbered in order, as the helper counts them; one it can't tell the part of
			 * isn't written: marks no call has) */
			r = rv ? made_up(b, ss, at, id, dst, rs, k >= 0 ? (uint32_t)nheld : 0xffu) : MACH_MSG_SUCCESS;
			if (k >= 0) nheld++;
			depth--;
			pthread_mutex_unlock(&mx);
			return r;
		}
	}
	if (k >= 0 && !swap_mode && (strstr(conns[k].label, "SGX") || strstr(conns[k].label, "IOSurface") || strstr(conns[k].label, "CLCD") ||
	               strstr(conns[k].label, "Framebuffer")) &&
	    conns[k].times[sel < 64 ? sel : 64] < 2) {
		conns[k].times[sel < 64 ? sel : 64]++;
		dump = 1;
		snprintf(what, sizeof what, "call %s %u [%d]", conns[k].label, sel, id);
		words(what, b, ss); /* before the answer takes its place */
	}
	r = pass(m, o, ss, rs, rn, to, nt, rm, rl, ow);
	if (dump && rv) {
		snprintf(what, sizeof what, "answer %s %u", conns[k].label, sel);
		if (r == MACH_MSG_SUCCESS && dst->msgh_size >= 24 && dst->msgh_size <= rs) words(what, (const uint8_t *)dst, dst->msgh_size);
		else if (lines < MAX_LINES) out("gpu %s: mach_msg error %x", what, (unsigned)r), lines++;
	}
	if ((id == 2862 || id == 2863) && rv && lines < MAX_LINES) {
		const uint8_t *a = (const uint8_t *)dst;
		uint32_t sz = r == MACH_MSG_SUCCESS ? dst->msgh_size : 0, res;
		char cls[128] = "?";
		int acx = r == MACH_MSG_SUCCESS && (dst->msgh_bits & MACH_MSGH_BITS_COMPLEX);
		if (id == 2862) {
			if (!get_class || get_class(port, cls)) snprintf(cls, sizeof cls, "?");
			res = acx && sz >= 52 ? g32(a + 48) : sz >= 36 ? g32(a + 32) : (uint32_t)r;
			if (!res && acx) remember(g32(a + 28), cls, type);
			if (swap_mode) lines--; /* (0.1.33: the swap's lines only) */
			else if (res) out("gpu open %s type %u (2862): error %x; properties: %s", cls, type, res, pr);
			else out("gpu open %s type %u (2862): ok; properties: %s", cls, type, pr);
		} else {
			k = conn_of(port);
			res = sz >= 36 ? g32(a + 32) : (uint32_t)r;
			if (swap_mode) lines--;
			else if (res) out("gpu map %s, memory %u: error %x", k >= 0 ? conns[k].label : "?", type, res);
			else if (k >= 0 && strstr(conns[k].label, "SGX") && sz >= 52 && g32(a + 36) && g32(a + 44)) { /* (0.1.72) kept */
				gmaps[(n_gmaps & 7)].at = g32(a + 36), gmaps[(n_gmaps & 7)].n = g32(a + 44), gmaps[(n_gmaps & 7)].type = type, n_gmaps++;
				out("gpu map %s, memory %u: ok, at %x, %x bytes", conns[k].label, type, g32(a + 36), g32(a + 44));
			} else /* (2863's answer: its address at 36, its size at 44, 64-bit each) */
				out("gpu map %s, memory %u: ok, at %x, %x bytes", k >= 0 ? conns[k].label : "?", type, sz >= 44 ? g32(a + 36) : 0,
				    sz >= 52 ? g32(a + 44) : 0);
		}
		lines++;
	}
	depth--;
	pthread_mutex_unlock(&mx);
	return r;
}

static mach_msg_return_t t_mach_msg(mach_msg_header_t *m, mach_msg_option_t o, mach_msg_size_t ss, mach_msg_size_t rs, mach_port_name_t rn,
                                    mach_msg_timeout_t to, mach_port_name_t nt) {
	return seen(m, o, ss, rs, rn, to, nt, NULL, 0, 0);
}

static mach_msg_return_t t_mach_msg_overwrite(mach_msg_header_t *m, mach_msg_option_t o, mach_msg_size_t ss, mach_msg_size_t rs,
                                              mach_port_name_t rn, mach_msg_timeout_t to, mach_port_name_t nt, mach_msg_header_t *rm,
                                              mach_msg_size_t rl) {
	return seen(m, o, ss, rs, rn, to, nt, rm, rl, 1);
}

/* ---------- the pointers to mach_msg, set by hand in every library (as the helper does) ---------- */

static const struct mach_header *self_hdr;
static int n_set, n_libs, iokit_set;

static int in_le(const struct segment_command *le, uint32_t off, uint32_t n, uint32_t size) {
	return off >= le->fileoff && (uint64_t)off + (uint64_t)n * size <= (uint64_t)le->fileoff + le->filesize;
}

static void set_ptr(void **p, void *to) {
	uintptr_t pg = (uintptr_t)p & ~(uintptr_t)4095;
	if (*p == to) return;
	if (vm_protect(mach_task_self(), (vm_address_t)pg, 4096, FALSE, VM_PROT_READ | VM_PROT_WRITE | VM_PROT_COPY) == KERN_SUCCESS) {
		*p = to;
		n_set++;
	}
}

static void rebind_image(const struct mach_header *h, intptr_t slide) {
	const struct load_command *lc;
	const struct segment_command *le = NULL;
	const struct symtab_command *st = NULL;
	const struct dysymtab_command *ds = NULL;
	const struct nlist *sym;
	const uint32_t *ind;
	const char *str;
	uintptr_t base;
	uint32_t i, j, k;
	int before = n_set;
	Dl_info di;
	if (!h || h == self_hdr || h->magic != MH_MAGIC) return;
	for (i = 0, lc = (const struct load_command *)(h + 1); i < h->ncmds; i++, lc = (const void *)((const char *)lc + lc->cmdsize)) {
		if (lc->cmd == LC_SEGMENT && !strncmp(((const struct segment_command *)lc)->segname, "__LINKEDIT", 16)) le = (const void *)lc;
		else if (lc->cmd == LC_SYMTAB) st = (const void *)lc;
		else if (lc->cmd == LC_DYSYMTAB) ds = (const void *)lc;
	}
	if (!le || !st || !ds || !ds->nindirectsyms || !in_le(le, st->symoff, st->nsyms, sizeof *sym) ||
	    !in_le(le, st->stroff, st->strsize, 1) || !in_le(le, ds->indirectsymoff, ds->nindirectsyms, 4))
		return;
	base = (uintptr_t)slide + le->vmaddr - le->fileoff;
	sym = (const struct nlist *)(base + st->symoff);
	str = (const char *)(base + st->stroff);
	ind = (const uint32_t *)(base + ds->indirectsymoff);
	for (i = 0, lc = (const struct load_command *)(h + 1); i < h->ncmds; i++, lc = (const void *)((const char *)lc + lc->cmdsize)) {
		const struct segment_command *sg = (const void *)lc;
		const struct section *sc = (const void *)(sg + 1);
		if (lc->cmd != LC_SEGMENT) continue;
		for (j = 0; j < sg->nsects; j++, sc++) {
			uint32_t t = sc->flags & SECTION_TYPE;
			void **p = (void **)((uintptr_t)slide + sc->addr);
			if (t != S_LAZY_SYMBOL_POINTERS && t != S_NON_LAZY_SYMBOL_POINTERS && t != S_LAZY_DYLIB_SYMBOL_POINTERS) continue;
			for (k = 0; k < (sc->size >> 2) && sc->reserved1 + k < ds->nindirectsyms; k++) {
				uint32_t si = ind[sc->reserved1 + k], sx;
				if ((si & (INDIRECT_SYMBOL_LOCAL | INDIRECT_SYMBOL_ABS)) || si >= st->nsyms) continue;
				if ((sx = sym[si].n_un.n_strx) >= st->strsize || st->strsize - sx < 10) continue; /* the whole name, NUL too */
				if (!memcmp(str + sx, "_mach_msg", 10)) set_ptr(p + k, (void *)t_mach_msg);
				else if (st->strsize - sx >= 20 && !memcmp(str + sx, "_mach_msg_overwrite", 20))
					set_ptr(p + k, (void *)t_mach_msg_overwrite);
			}
		}
	}
	if (n_set > before) {
		n_libs++;
		if (dladdr(h, &di) && di.dli_fname && strstr(di.dli_fname, "IOKit.framework")) iokit_set = 1;
	}
}

static void add_image(const struct mach_header *h, intptr_t slide) {
	pthread_mutex_lock(&mx);
	rebind_image(h, slide);
	pthread_mutex_unlock(&mx);
}

/* ---------- OpenGL ES ---------- */

typedef void *obj_t;
static obj_t (*cls_)(const char *);
static void *(*sel_)(const char *);
static void *send_; /* objc_msgSend, called as each method's own type */

static obj_t send0(obj_t o, const char *s) { return ((obj_t(*)(obj_t, void *))send_)(o, sel_(s)); }
static obj_t send_u(obj_t o, const char *s, unsigned v) { return ((obj_t(*)(obj_t, void *, unsigned))send_)(o, sel_(s), v); }
static signed char send_o(obj_t o, const char *s, obj_t v) { return ((signed char (*)(obj_t, void *, obj_t))send_)(o, sel_(s), v); }

static void *gl;
static void *G(const char *n) { return dlsym(gl, n); }

static void names(int api) {
	const char *(*gs)(unsigned) = (const char *(*)(unsigned))G("glGetString");
	const char *v;
	if (!gs) {
		out("glGetString: not there");
		return;
	}
	out("vendor: %s", (v = gs(0x1F00)) ? v : "?");
	out("renderer: %s", (v = gs(0x1F01)) ? v : "?");
	out("version: %s", (v = gs(0x1F02)) ? v : "?");
	if (api == 2) out("shading language: %s", (v = gs(0x8B8C)) ? v : "?");
	out("extensions: %s", (v = gs(0x1F03)) ? v : "?");
}

/* OpenGL ES's limits, as CoreAnimation asks them (0.1.32): iOS 3's wants two texture units at least, or it draws
 * nothing ("unsupported graphics hardware"); the helper writes what iOS 3's OpenGL ES tells it in the same words */
static void limits(int api) {
	static const struct {
		unsigned p;
		const char *n;
		int api; /* 0: both */
	} q[] = {{0x84E2, "GL_MAX_TEXTURE_UNITS", 1},     {0x8872, "GL_MAX_TEXTURE_IMAGE_UNITS", 2}, {0x0D33, "GL_MAX_TEXTURE_SIZE", 0},
	         {0x84E8, "GL_MAX_RENDERBUFFER_SIZE", 0}, {0x0D3A, "GL_MAX_VIEWPORT_DIMS", 0}};
	void (*gi)(unsigned, int *) = (void (*)(unsigned, int *))G("glGetIntegerv");
	unsigned i;
	if (!gi) {
		out("glGetIntegerv: not there");
		return;
	}
	for (i = 0; i < sizeof q / sizeof q[0]; i++) {
		int v[4] = {-1, -1, -1, -1};
		if (q[i].api && q[i].api != api) continue;
		gi(q[i].p, v);
		if (q[i].p == 0x0D3A) out("gpu gl: glGetIntegerv(%s): %d %d (OpenGL ES %d)", q[i].n, v[0], v[1], api);
		else out("gpu gl: glGetIntegerv(%s): %d (OpenGL ES %d)", q[i].n, v[0], api);
	}
}

/* a 16x16 picture of its own, cleared once (OpenGL ES 2): the calls that make the chip draw */
static void clear_once(int w, int h) {
	void (*gen_fb)(int, unsigned *) = (void (*)(int, unsigned *))G("glGenFramebuffers"),
	     (*gen_rb)(int, unsigned *) = (void (*)(int, unsigned *))G("glGenRenderbuffers"),
	     (*del_fb)(int, const unsigned *) = (void (*)(int, const unsigned *))G("glDeleteFramebuffers"),
	     (*del_rb)(int, const unsigned *) = (void (*)(int, const unsigned *))G("glDeleteRenderbuffers");
	void (*bind_fb)(unsigned, unsigned) = (void (*)(unsigned, unsigned))G("glBindFramebuffer"),
	     (*bind_rb)(unsigned, unsigned) = (void (*)(unsigned, unsigned))G("glBindRenderbuffer");
	void (*storage)(unsigned, unsigned, int, int) = (void (*)(unsigned, unsigned, int, int))G("glRenderbufferStorage");
	void (*attach)(unsigned, unsigned, unsigned, unsigned) = (void (*)(unsigned, unsigned, unsigned, unsigned))G("glFramebufferRenderbuffer");
	unsigned (*status)(unsigned) = (unsigned (*)(unsigned))G("glCheckFramebufferStatus");
	void (*color)(float, float, float, float) = (void (*)(float, float, float, float))G("glClearColor");
	void (*clear)(unsigned) = (void (*)(unsigned))G("glClear");
	void (*finish)(void) = (void (*)(void))G("glFinish");
	unsigned (*err)(void) = (unsigned (*)(void))G("glGetError");
	unsigned fb = 0, rb = 0, s;
	if (!gen_fb || !gen_rb || !del_fb || !del_rb || !bind_fb || !bind_rb || !storage || !attach || !status || !color || !clear || !finish || !err) {
		out("a picture of its own: the functions aren't there");
		return;
	}
	gen_fb(1, &fb), bind_fb(0x8D40, fb);
	gen_rb(1, &rb), bind_rb(0x8D41, rb);
	storage(0x8D41, 0x8058 /* RGBA8 */, w, h);
	attach(0x8D40, 0x8CE0, 0x8D41, rb);
	s = status(0x8D40);
	out("a picture of its own (%dx%d): %s (%x)", w, h, s == 0x8CD5 ? "ready" : "not ready", s);
	if (w == 16) gmaps_out("after the picture was made"); /* (0.1.72: compare with the helper's in iOS 3) */
	if (s == 0x8CD5) {
		color(0.0f, 0.0f, 0.0f, 1.0f);
		clear(0x4000);
		finish();
		out("cleared once: glGetError %x", err());
		if (w == 16) gmaps_out("after it was cleared"); /* (0.1.72) */
	}
	bind_fb(0x8D40, 0), bind_rb(0x8D41, 0);
	del_rb(1, &rb), del_fb(1, &fb);
}

/* ---------- the picture memory (0.1.32) ---------- */

/* iOS 4's own IOSurface framework makes a 16x16 picture memory (4 bytes a dot), finds it again by its number, locks
 * and unlocks it, and lets it go: its messages to the kernel's part for it (IOSurfaceRoot) are written as the
 * graphics chip's are, to compare with iOS 3's (the helper writes them the same way) */
typedef const void *cfref;
static void surface_once(void) {
	static const struct {
		const char *k;
		int32_t v;
	} p[] = {{"IOSurfaceWidth", 16}, {"IOSurfaceHeight", 16}, {"IOSurfaceBytesPerElement", 4}, {"IOSurfaceBytesPerRow", 64},
	         {"IOSurfacePixelFormat", 0x42475241 /* BGRA */}};
	void *cf = dlopen("/System/Library/Frameworks/CoreFoundation.framework/CoreFoundation", RTLD_NOW),
	     *sf = dlopen("/System/Library/PrivateFrameworks/IOSurface.framework/IOSurface", RTLD_NOW);
	cfref (*dict)(cfref, long, const void *, const void *), (*num)(cfref, long, const void *),
	    (*str)(cfref, const char *, uint32_t), (*create)(cfref), (*lookup)(uint32_t);
	void (*set)(cfref, cfref, cfref), (*rel)(cfref);
	uint32_t (*get_id)(cfref);
	int (*lock)(cfref, uint32_t, uint32_t *), (*unlock)(cfref, uint32_t, uint32_t *);
	void *(*base)(cfref);
	const void *kcb, *vcb;
	cfref d, s, s2;
	uint32_t seed = 0, id, i;
	const char *e;
	out("-- the picture memory (IOSurface) --");
	if (!cf || !sf) {
		e = dlerror();
		out("can't load CoreFoundation or IOSurface: %s", e ? e : "?");
		return;
	}
	dict = (cfref(*)(cfref, long, const void *, const void *))dlsym(cf, "CFDictionaryCreateMutable");
	num = (cfref(*)(cfref, long, const void *))dlsym(cf, "CFNumberCreate");
	str = (cfref(*)(cfref, const char *, uint32_t))dlsym(cf, "CFStringCreateWithCString");
	set = (void (*)(cfref, cfref, cfref))dlsym(cf, "CFDictionarySetValue");
	rel = (void (*)(cfref))dlsym(cf, "CFRelease");
	kcb = dlsym(cf, "kCFTypeDictionaryKeyCallBacks");
	vcb = dlsym(cf, "kCFTypeDictionaryValueCallBacks");
	create = (cfref(*)(cfref))dlsym(sf, "IOSurfaceCreate");
	lookup = (cfref(*)(uint32_t))dlsym(sf, "IOSurfaceLookup");
	get_id = (uint32_t(*)(cfref))dlsym(sf, "IOSurfaceGetID");
	lock = (int (*)(cfref, uint32_t, uint32_t *))dlsym(sf, "IOSurfaceLock");
	unlock = (int (*)(cfref, uint32_t, uint32_t *))dlsym(sf, "IOSurfaceUnlock");
	base = (void *(*)(cfref))dlsym(sf, "IOSurfaceGetBaseAddress");
	if (!dict || !num || !str || !set || !rel || !kcb || !vcb || !create || !lookup || !get_id || !lock || !unlock || !base) {
		out("its functions aren't there");
		return;
	}
	if (!(d = dict(NULL, 0, kcb, vcb))) {
		out("no dictionary");
		return;
	}
	for (i = 0; i < sizeof p / sizeof p[0]; i++) {
		cfref k = str(NULL, p[i].k, 0x08000100 /* UTF-8 */), v = num(NULL, 3 /* 32-bit */, &p[i].v);
		if (k && v) set(d, k, v);
		if (k) rel(k);
		if (v) rel(v);
	}
	s = create(d);
	rel(d);
	if (!s) {
		out("IOSurfaceCreate (16x16, 4 bytes a dot, BGRA): none");
		return;
	}
	id = get_id(s);
	out("IOSurfaceCreate (16x16, 4 bytes a dot, BGRA): number %u, %s", id, base(s) ? "it has an address here" : "no address");
	out("IOSurfaceLock: %x", (unsigned)lock(s, 0, &seed));
	out("IOSurfaceUnlock: %x", (unsigned)unlock(s, 0, &seed));
	s2 = lookup(id);
	out("IOSurfaceLookup (its number): %s", s2 ? "found" : "not found");
	if (s2) rel(s2);
	rel(s);
	out("let go");
}

/* ---------- the screen (0.1.32) ---------- */

/* (0.1.33) iOS 4's own swap, held back (see seen and made_up): layer 0 shows the screen's own picture memory, all of
 * it (w x h). Nothing gets to the kernel in it */
typedef struct {
	float x, y, w, h;
} rect_t; /* CGRect (CGFloat is a float on these phones) */
static void swap_once(void *fw, void *fb, cfref s, unsigned w, unsigned h) {
	int (*begin)(void *, int *) = (int (*)(void *, int *))dlsym(fw, "IOMobileFramebufferSwapBegin");
	int (*layer)(void *, int, cfref, rect_t, rect_t, int) = (int (*)(void *, int, cfref, rect_t, rect_t, int))dlsym(fw, "IOMobileFramebufferSwapSetLayer");
	int (*end)(void *) = (int (*)(void *))dlsym(fw, "IOMobileFramebufferSwapEnd");
	rect_t all;
	int token = 0, r1, r2 = -1, r3 = -1;
	out("-- the swap (how iOS 4 puts a picture on the screen), held back: none of its calls gets to the kernel, iOS 4's screen doesn't change --");
	if (!begin || !layer || !end) {
		out("swap: its functions aren't there");
		return;
	}
	all.x = all.y = 0, all.w = (float)w, all.h = (float)h;
	hold = 1;
	r1 = begin(fb, &token);
	if (!r1) {
		hold = 2;
		r2 = layer(fb, 0, s, all, all, 0);
		hold = 3;
		r3 = end(fb);
	}
	hold = 0;
	out("swap, held back: SwapBegin %x (its number %x), SwapSetLayer %x, SwapEnd %x; calls held back: %d", (unsigned)r1, (unsigned)token,
	    (unsigned)r2, (unsigned)r3, nheld);
}

/* iOS 4's own IOMobileFramebuffer finds the screen and its picture memory (layer 0's own), the way the helper does in
 * iOS 3 to draw the screen with the main chip: their messages are written as above, to compare with iOS 3's. Its size
 * and format only: its memory isn't locked or read (it holds what iOS 4's screen shows now), nothing is changed */
static void screen_once(void) {
	void *fw = dlopen("/System/Library/PrivateFrameworks/IOMobileFramebuffer.framework/IOMobileFramebuffer", RTLD_NOW),
	     *sf = dlopen("/System/Library/PrivateFrameworks/IOSurface.framework/IOSurface", RTLD_NOW);
	int (*main_display)(void **), (*display_size)(void *, float *), (*default_surface)(void *, int, cfref *);
	size_t (*width)(cfref), (*height)(cfref), (*row)(cfref);
	uint32_t (*format)(cfref);
	void *fb = NULL;
	cfref s = NULL;
	float sz[2] = {0, 0};
	int r;
	const char *e;
	out("-- the screen (IOMobileFramebuffer): its size and format only, never its dots --");
	if (!fw || !sf) {
		e = dlerror();
		out("can't load IOMobileFramebuffer or IOSurface: %s", e ? e : "?");
		return;
	}
	main_display = (int (*)(void **))dlsym(fw, "IOMobileFramebufferGetMainDisplay");
	display_size = (int (*)(void *, float *))dlsym(fw, "IOMobileFramebufferGetDisplaySize");
	default_surface = (int (*)(void *, int, cfref *))dlsym(fw, "IOMobileFramebufferGetLayerDefaultSurface");
	width = (size_t(*)(cfref))dlsym(sf, "IOSurfaceGetWidth");
	height = (size_t(*)(cfref))dlsym(sf, "IOSurfaceGetHeight");
	row = (size_t(*)(cfref))dlsym(sf, "IOSurfaceGetBytesPerRow");
	format = (uint32_t(*)(cfref))dlsym(sf, "IOSurfaceGetPixelFormat");
	if (!main_display || !default_surface || !width || !height || !row || !format) {
		out("its functions aren't there");
		return;
	}
	r = main_display(&fb);
	out("IOMobileFramebufferGetMainDisplay: %s%x", r ? "error " : "ok ", (unsigned)r);
	if (r || !fb) return;
	if (display_size) {
		r = display_size(fb, sz);
		out("its size: %s%x, %ux%u", r ? "error " : "ok ", (unsigned)r, (unsigned)sz[0], (unsigned)sz[1]);
	}
	r = default_surface(fb, 0, &s);
	out("its picture memory (layer 0's own): %s%x%s", r ? "error " : "ok ", (unsigned)r, !r && !s ? ", none" : "");
	if (r || !s) return;
	out("%ux%u dots, %u bytes a row, format %x", (unsigned)width(s), (unsigned)height(s), (unsigned)row(s), format(s));
	swap_once(fw, fb, s, (unsigned)width(s), (unsigned)height(s)); /* (0.1.33) */
}

/* ---------- the screen's light (0.1.34) ---------- */

/* IOKit's and CoreFoundation's functions it uses (dlsym) */
static struct {
	cfref (*matching)(const char *), (*prop)(uint32_t, cfref, cfref, uint32_t), (*str)(cfref, const char *, uint32_t);
	cfref (*value)(cfref, cfref), (*desc)(cfref);
	uint32_t (*service)(mach_port_t, cfref);
	kern_return_t (*release)(uint32_t);
	unsigned long (*type)(cfref), (*dict_t)(void), (*num_t)(void);
	unsigned char (*num)(cfref, long, void *), (*cstr)(cfref, char *, long, uint32_t);
	void (*rel)(cfref);
} L;
#define L_UTF8 0x08000100u

/* d's value under k (not kept) */
static cfref l_in(cfref d, const char *k) {
	cfref s = L.str(NULL, k, L_UTF8), v = s ? L.value(d, s) : NULL;
	if (s) L.rel(s);
	return v;
}

/* e's property k, if it's a dictionary (NULL: not; let go by the caller) */
static cfref l_dict(uint32_t e, const char *k) {
	cfref s = L.str(NULL, k, L_UTF8), p = s ? L.prop(e, s, NULL, 0) : NULL;
	if (s) L.rel(s);
	if (p && L.type(p) != L.dict_t()) L.rel(p), p = NULL;
	return p;
}

/* the whole number in d under k: 1 if it's there */
static int l_num(cfref d, const char *k, long *v) {
	cfref n = l_in(d, k);
	int64_t x = 0;
	if (!n || L.type(n) != L.num_t() || !L.num(n, 4 /* 64-bit */, &x) || x < -2147483647 || x > 2147483647) return 0;
	*v = (long)x;
	return 1;
}

/* text added at o[*l] (room: cap), never past it */
static void l_add(char *o, size_t cap, size_t *l, const char *f, ...) {
	va_list ap;
	int n;
	if (*l + 1 >= cap) return;
	va_start(ap, f);
	n = vsnprintf(o + *l, cap - *l, f, ap);
	va_end(ap);
	if (n > 0) *l += (size_t)n < cap - *l ? (size_t)n : cap - *l - 1;
}

/* the light's line and the power line (L's functions are there) */
static void light_lines(void) {
	static const char *const parts[3] = {"AppleCLCD", "ApplePinotLCD", "AppleARMBacklight"};
	char o[400], t[2048], one[320];
	size_t l = 0, i, j;
	long mn, mx, v, cur, max;
	uint32_t e, s;
	cfref p, b, d;
	int sp;
	o[0] = 0;
	e = L.service(MACH_PORT_NULL, L.matching("AppleARMBacklight"));
	if (!e) out("backlight: no AppleARMBacklight");
	else {
		p = l_dict(e, "IODisplayParameters");
		b = p ? l_in(p, "brightness") : NULL;
		if (b && L.type(b) == L.dict_t() && l_num(b, "min", &mn) && l_num(b, "max", &mx) && l_num(b, "value", &v))
			out("backlight: AppleARMBacklight brightness %ld (min %ld, max %ld)", v, mn, mx);
		else if (!p)
			out("backlight: AppleARMBacklight has no IODisplayParameters");
		else { /* what's in it, on one line */
			t[0] = 0;
			if ((d = L.desc(p))) {
				if (!L.cstr(d, t, sizeof t, L_UTF8)) strcpy(t, "(too long)");
				L.rel(d);
			}
			for (i = j = 0, sp = 0; t[i] && j < sizeof one - 2; i++) {
				if (t[i] == ' ' || t[i] == '\n' || t[i] == '\t' || t[i] == '\r') {
					sp = 1;
					continue;
				}
				if (sp && j) one[j++] = ' ';
				sp = 0;
				one[j++] = t[i];
			}
			one[j] = 0;
			out("backlight: AppleARMBacklight's IODisplayParameters, not as expected: %s", one);
		}
		if (p) L.rel(p);
		L.release(e);
	}
	for (i = 0; i < 3; i++) {
		cfref pm = NULL;
		s = L.service(MACH_PORT_NULL, L.matching(parts[i]));
		if (s) pm = l_dict(s, "IOPowerManagement");
		l_add(o, sizeof o, &l, "%s%s ", i ? ", " : "", parts[i]);
		if (!s) l_add(o, sizeof o, &l, "isn't there");
		else if (!pm || !l_num(pm, "CurrentPowerState", &cur)) l_add(o, sizeof o, &l, "?");
		else if (l_num(pm, "MaxPowerState", &max)) l_add(o, sizeof o, &l, "%ld of %ld", cur, max);
		else l_add(o, sizeof o, &l, "%ld", cur);
		if (pm) L.rel(pm);
		if (s) L.release(s);
	}
	out("power: %s", o);
}

/* read only: the screen's light and its parts' power states (io: IOKit) */
static void light_once(void *io) {
	void *cf = dlopen("/System/Library/Frameworks/CoreFoundation.framework/CoreFoundation", RTLD_NOW);
	const char *e;
	out("-- the screen's light and its parts' power states (read only) --");
	if (!cf || !io) {
		e = dlerror();
		out("can't load CoreFoundation or IOKit: %s", e ? e : "?");
		return;
	}
	L.matching = (cfref(*)(const char *))dlsym(io, "IOServiceMatching");
	L.service = (uint32_t(*)(mach_port_t, cfref))dlsym(io, "IOServiceGetMatchingService");
	L.prop = (cfref(*)(uint32_t, cfref, cfref, uint32_t))dlsym(io, "IORegistryEntryCreateCFProperty");
	L.release = (kern_return_t(*)(uint32_t))dlsym(io, "IOObjectRelease");
	L.str = (cfref(*)(cfref, const char *, uint32_t))dlsym(cf, "CFStringCreateWithCString");
	L.value = (cfref(*)(cfref, cfref))dlsym(cf, "CFDictionaryGetValue");
	L.desc = (cfref(*)(cfref))dlsym(cf, "CFCopyDescription");
	L.type = (unsigned long (*)(cfref))dlsym(cf, "CFGetTypeID");
	L.dict_t = (unsigned long (*)(void))dlsym(cf, "CFDictionaryGetTypeID");
	L.num_t = (unsigned long (*)(void))dlsym(cf, "CFNumberGetTypeID");
	L.num = (unsigned char (*)(cfref, long, void *))dlsym(cf, "CFNumberGetValue");
	L.cstr = (unsigned char (*)(cfref, char *, long, uint32_t))dlsym(cf, "CFStringGetCString");
	L.rel = (void (*)(cfref))dlsym(cf, "CFRelease");
	if (!L.matching || !L.service || !L.prop || !L.release || !L.str || !L.value || !L.desc || !L.type || !L.dict_t || !L.num_t || !L.num ||
	    !L.cstr || !L.rel) {
		out("light: its functions aren't there");
		return;
	}
	light_lines();
}

/* ---------- 0.1.35: "gpuprobe gputest": iOS 4's graphics chip while iOS 3 runs ----------
 * ios3_boot go's watcher (an iOS 4 program, outside iOS 3's folder) runs it once iOS 3's home screen is up. It asks:
 * can an iOS 4 program still use the graphics chip (iOS 4's own OpenGL ES) while iOS 3 runs, and how fast? It draws
 * only in pictures of its own: nothing on the screen. Its lines ("gt ...") go in the report. If it works, a program
 * like it can do the helper's heavy part (making the picture big, sliding pages) on the chip. */
typedef void (*gl_v)(void);
static struct {
	void (*gen_fb)(int, unsigned *), (*gen_rb)(int, unsigned *), (*gen_tex)(int, unsigned *);
	void (*bind_fb)(unsigned, unsigned), (*bind_rb)(unsigned, unsigned), (*bind_tex)(unsigned, unsigned);
	void (*storage)(unsigned, unsigned, int, int);
	void (*attach)(unsigned, unsigned, unsigned, unsigned);
	unsigned (*status)(unsigned);
	void (*color)(float, float, float, float);
	void (*clear)(unsigned);
	void (*finish)(void);
	unsigned (*err)(void);
	void (*read)(int, int, int, int, unsigned, unsigned, void *);
	void (*viewport)(int, int, int, int);
	void (*tex_param)(unsigned, unsigned, int);
	void (*tex_img)(unsigned, int, int, int, int, int, unsigned, unsigned, const void *);
	void (*tex_sub)(unsigned, int, int, int, int, int, unsigned, unsigned, const void *);
	unsigned (*mk_shader)(unsigned), (*mk_prog)(void);
	void (*src)(unsigned, int, const char *const *, const int *);
	void (*compile)(unsigned), (*link)(unsigned), (*use)(unsigned);
	void (*sh_iv)(unsigned, unsigned, int *), (*pr_iv)(unsigned, unsigned, int *);
	void (*att_sh)(unsigned, unsigned);
	void (*bind_attr)(unsigned, unsigned, const char *);
	void (*attr_ptr)(unsigned, int, unsigned, unsigned char, int, const void *);
	void (*attr_on)(unsigned);
	void (*draw)(unsigned, int, int);
} g;

static uint32_t us_now(void) {
	struct timeval tv;
	gettimeofday(&tv, NULL);
	return (uint32_t)tv.tv_sec * 1000000u + (uint32_t)tv.tv_usec;
}

/* a / b the long way (the phone's main chip has no divide: no library call for it) */
static uint32_t div_u(uint32_t a, uint32_t b) {
	uint32_t q = 0, bit = 1;
	if (!b) return 0;
	while (b < a && !(b & 0x80000000u)) b <<= 1, bit <<= 1;
	for (; bit; b >>= 1, bit >>= 1)
		if (a >= b) a -= b, q |= bit;
	return q;
}

/* "N times in X.Y ms" */
static void took(const char *what, int n, uint32_t us) {
	uint32_t t = div_u(us, 100u);
	out("gt %s: %d times in %u.%u ms", what, n, div_u(t, 10u), t - 10u * div_u(t, 10u));
}

static int gl_fns(void) {
#define F(m, n) (*(void **)&g.m = G(n)) != NULL
	return F(gen_fb, "glGenFramebuffers") && F(gen_rb, "glGenRenderbuffers") && F(gen_tex, "glGenTextures") &&
	       F(bind_fb, "glBindFramebuffer") && F(bind_rb, "glBindRenderbuffer") && F(bind_tex, "glBindTexture") &&
	       F(storage, "glRenderbufferStorage") && F(attach, "glFramebufferRenderbuffer") && F(status, "glCheckFramebufferStatus") &&
	       F(color, "glClearColor") && F(clear, "glClear") && F(finish, "glFinish") && F(err, "glGetError") &&
	       F(read, "glReadPixels") && F(viewport, "glViewport") && F(tex_param, "glTexParameteri") &&
	       F(tex_img, "glTexImage2D") && F(tex_sub, "glTexSubImage2D") && F(mk_shader, "glCreateShader") &&
	       F(mk_prog, "glCreateProgram") && F(src, "glShaderSource") && F(compile, "glCompileShader") &&
	       F(link, "glLinkProgram") && F(use, "glUseProgram") && F(sh_iv, "glGetShaderiv") && F(pr_iv, "glGetProgramiv") &&
	       F(att_sh, "glAttachShader") && F(bind_attr, "glBindAttribLocation") && F(attr_ptr, "glVertexAttribPointer") &&
	       F(attr_on, "glEnableVertexAttribArray") && F(draw, "glDrawArrays");
#undef F
}

/* a picture of its own, w x h, made current; 0: not ready */
static unsigned gt_fbo(int w, int h, unsigned *rb) {
	unsigned fb = 0, s;
	g.gen_fb(1, &fb), g.bind_fb(0x8D40, fb);
	g.gen_rb(1, rb), g.bind_rb(0x8D41, *rb);
	g.storage(0x8D41, 0x8058 /* RGBA8 */, w, h);
	g.attach(0x8D40, 0x8CE0, 0x8D41, *rb);
	s = g.status(0x8D40);
	if (s != 0x8CD5) {
		out("gt a %dx%d picture: not ready (%x, error %x)", w, h, s, g.err());
		return 0;
	}
	g.viewport(0, 0, w, h);
	return fb;
}

/* 1 off at most (a half is 7f or 80) */
static int near1(uint8_t a, uint8_t b) { return a > b ? a - b <= 1 : b - a <= 1; }

/* clear to a color, read one dot back: is it that color? */
static int gt_check(float r, float gg, float b, const uint8_t want[4]) {
	uint8_t px[4] = {1, 2, 3, 4};
	g.color(r, gg, b, 1.0f);
	g.clear(0x4000);
	g.read(5, 5, 1, 1, 0x1908, 0x1401, px);
	out("gt cleared to %02x%02x%02x, read back %02x%02x%02x%02x: %s (error %x)", want[0], want[1], want[2], px[0], px[1], px[2], px[3],
	    near1(px[0], want[0]) && near1(px[1], want[1]) && near1(px[2], want[2]) ? "RIGHT" : "wrong", g.err());
	return near1(px[0], want[0]) && near1(px[1], want[1]) && near1(px[2], want[2]);
}

static unsigned gt_shader(unsigned type, const char *s) {
	unsigned h = g.mk_shader(type);
	int ok = 0;
	g.src(h, 1, &s, NULL);
	g.compile(h);
	g.sh_iv(h, 0x8B81, &ok);
	if (!ok) out("gt shader %x: doesn't compile", type);
	return ok ? h : 0;
}

/* the EAGLContext's own methods with "Surface" or "Drawable" in their names (only their names, from the Objective-C
 * runtime): a way to draw straight into the screen's picture memory, if there is one */
static void gt_methods(void *objc, obj_t ec) {
	void *(*list)(obj_t, unsigned *) = (void *(*)(obj_t, unsigned *))dlsym(objc, "class_copyMethodList");
	void *(*name)(void *) = (void *(*)(void *))dlsym(objc, "method_getName");
	const char *(*sname)(void *) = (const char *(*)(void *))dlsym(objc, "sel_getName");
	obj_t (*meta)(const char *) = (obj_t(*)(const char *))dlsym(objc, "objc_getMetaClass");
	int k;
	if (!list || !name || !sname || !meta) {
		out("gt EAGLContext's methods: can't list them");
		return;
	}
	for (k = 0; k < 2; k++) {
		unsigned n = 0, i, shown = 0;
		void **m = (void **)list(k ? meta("EAGLContext") : ec, &n);
		char l[1000];
		size_t at = 0;
		l[0] = 0;
		for (i = 0; m && i < n; i++) {
			const char *s = sname(name(m[i]));
			if (s && (strstr(s, "Surface") || strstr(s, "urface:") || strstr(s, "Drawable") || strstr(s, "rawable:")) && at + 80 < sizeof l)
				at += (size_t)snprintf(l + at, sizeof l - at, "%s%c%s", shown++ ? ", " : "", k ? '+' : '-', s);
		}
		out("gt EAGLContext's %s methods: %u; with Surface or Drawable: %s", k ? "class" : "own", n, shown ? l : "none");
		if (m) free(m);
	}
}

/* ---------- 0.1.37: can the chip draw straight into picture memory that can go on the screen? ----------
 * iOS 4.1's EAGLContext has one way to draw into memory outside OpenGL ES: renderbufferStorage:fromDrawable:, with a
 * CAEAGLLayer (what apps use). Here: a CAEAGLLayer of its own, the screen's size, never shown; does the context give
 * it memory with no window server (iOS 4's SpringBoard is stopped)? Which picture memories (IOSurface) are new after
 * it (looked up by number: the numbers between two of its own, made before and after)? When the chip clears it to a
 * color, does that color appear in one of them? Nothing is shown on the screen. */
static struct {
	cfref (*create)(cfref), (*lookup)(uint32_t);
	uint32_t (*get_id)(cfref);
	int (*lock)(cfref, uint32_t, uint32_t *), (*unlock)(cfref, uint32_t, uint32_t *);
	void *(*base)(cfref);
	size_t (*w)(cfref), (*h)(cfref), (*bpr)(cfref), (*size)(cfref);
	uint32_t (*fmt)(cfref);
	cfref (*dict)(cfref, long, const void *, const void *), (*num)(cfref, long, const void *), (*str)(cfref, const char *, uint32_t);
	void (*set)(cfref, cfref, cfref), (*rel)(cfref);
	const void *kcb, *vcb;
} sf;

static int sf_load(void) {
	void *cf = dlopen("/System/Library/Frameworks/CoreFoundation.framework/CoreFoundation", RTLD_NOW),
	     *s = dlopen("/System/Library/PrivateFrameworks/IOSurface.framework/IOSurface", RTLD_NOW);
	if (!cf || !s) return 0;
#define D(m, l, n) (*(void **)&sf.m = dlsym(l, n))
	D(create, s, "IOSurfaceCreate"), D(lookup, s, "IOSurfaceLookup"), D(get_id, s, "IOSurfaceGetID"), D(lock, s, "IOSurfaceLock");
	D(unlock, s, "IOSurfaceUnlock"), D(base, s, "IOSurfaceGetBaseAddress"), D(w, s, "IOSurfaceGetWidth"), D(h, s, "IOSurfaceGetHeight");
	D(bpr, s, "IOSurfaceGetBytesPerRow"), D(size, s, "IOSurfaceGetAllocSize"), D(fmt, s, "IOSurfaceGetPixelFormat");
	D(dict, cf, "CFDictionaryCreateMutable"), D(num, cf, "CFNumberCreate"), D(str, cf, "CFStringCreateWithCString");
	D(set, cf, "CFDictionarySetValue"), D(rel, cf, "CFRelease");
	sf.kcb = dlsym(cf, "kCFTypeDictionaryKeyCallBacks"), sf.vcb = dlsym(cf, "kCFTypeDictionaryValueCallBacks");
#undef D
	return sf.create && sf.lookup && sf.get_id && sf.lock && sf.unlock && sf.base && sf.w && sf.h && sf.bpr && sf.dict && sf.num &&
	       sf.str && sf.set && sf.rel && sf.kcb && sf.vcb;
}

/* a 16x16 one of its own, let go at once: its number (0: none). The numbers count up: they mark a place in time */
static uint32_t sf_mark(void) {
	static const struct {
		const char *k;
		int32_t v;
	} p[] = {{"IOSurfaceWidth", 16}, {"IOSurfaceHeight", 16}, {"IOSurfaceBytesPerElement", 4}, {"IOSurfacePixelFormat", 0x42475241}};
	cfref d = sf.dict(NULL, 0, sf.kcb, sf.vcb), s;
	uint32_t i, id;
	if (!d) return 0;
	for (i = 0; i < sizeof p / sizeof p[0]; i++) {
		cfref k = sf.str(NULL, p[i].k, 0x08000100), v = sf.num(NULL, 3, &p[i].v);
		if (k && v) sf.set(d, k, v);
		if (k) sf.rel(k);
		if (v) sf.rel(v);
	}
	s = sf.create(d);
	sf.rel(d);
	if (!s) return 0;
	id = sf.get_id(s);
	sf.rel(s);
	return id;
}

/* the first dot and the middle one of picture memory s, as its bytes are */
static void sf_dots(cfref s, uint32_t *first, uint32_t *mid) {
	uint32_t seed = 0;
	uint8_t *b;
	*first = *mid = 0xdeadbeef;
	if (sf.lock(s, 1 /* read only */, &seed)) return;
	if ((b = (uint8_t *)sf.base(s))) {
		size_t w = sf.w(s), h = sf.h(s), r = sf.bpr(s);
		memcpy(first, b, 4);
		if (w && h && r) memcpy(mid, b + (h / 2) * r + (w / 2) * 4, 4);
	}
	(void)sf.unlock(s, 1, &seed);
}

static uint32_t le32(uint8_t a, uint8_t b, uint8_t c, uint8_t d) { return a | (uint32_t)b << 8 | (uint32_t)c << 16 | (uint32_t)d << 24; }

static int dot_is(uint32_t v, uint32_t want) { /* each byte 1 off at most */
	int i;
	for (i = 0; i < 32; i += 8)
		if (!near1((uint8_t)(v >> i), (uint8_t)(want >> i))) return 0;
	return 1;
}

struct t0rect {
	float x, y, w, h;
};

static void gt_layer(obj_t ctx) {
	void *qc = dlopen("/System/Library/Frameworks/QuartzCore.framework/QuartzCore", RTLD_NOW);
	void (*rb_iv)(unsigned, unsigned, int *) = (void (*)(unsigned, unsigned, int *))G("glGetRenderbufferParameteriv");
	obj_t lc, layer;
	unsigned fb = 0, rb = 0, s;
	uint32_t m0, m1, m2, id, t;
	int w = 0, h = 0, n = 0, i, k;
	signed char ok;
	cfref found[8];
	uint32_t fid[8];
	out("gt -- straight into picture memory (0.1.37) --");
	if (!qc || !(lc = cls_("CAEAGLLayer"))) {
		out("gt CAEAGLLayer: not there");
		return;
	}
	if (!sf_load()) {
		out("gt IOSurface's functions: not there");
		return;
	}
	m0 = sf_mark();
	layer = send0(send0(lc, "alloc"), "init");
	if (!layer) {
		out("gt a CAEAGLLayer: none");
		return;
	}
	((void (*)(obj_t, void *, struct t0rect))send_)(layer, sel_("setBounds:"), (struct t0rect){0, 0, 320, 480});
	if (((signed char (*)(obj_t, void *, void *))send_)(layer, sel_("respondsToSelector:"), sel_("setContentsScale:")))
		((void (*)(obj_t, void *, float))send_)(layer, sel_("setContentsScale:"), 2.0f);
	else
		out("gt the layer has no setContentsScale: (320x480 then)");
	((void (*)(obj_t, void *, signed char))send_)(layer, sel_("setOpaque:"), 1);
	g.gen_fb(1, &fb), g.bind_fb(0x8D40, fb);
	g.gen_rb(1, &rb), g.bind_rb(0x8D41, rb);
	t = us_now();
	ok = ((signed char (*)(obj_t, void *, unsigned, obj_t))send_)(ctx, sel_("renderbufferStorage:fromDrawable:"), 0x8D41u, layer);
	t = us_now() - t;
	if (rb_iv) rb_iv(0x8D41, 0x8D42, &w), rb_iv(0x8D41, 0x8D43, &h);
	out("gt renderbufferStorage:fromDrawable: (a CAEAGLLayer of its own, never shown): %s, %dx%d, in %u ms (error %x)",
	    ok ? "YES" : "NO", w, h, div_u(t, 1000u), g.err());
	m1 = sf_mark();
	if (!ok) {
		out("gt picture memories made meanwhile: numbers %u to %u", m0, m1);
		return;
	}
	g.attach(0x8D40, 0x8CE0, 0x8D41, rb);
	s = g.status(0x8D40);
	out("gt a picture on it: %s (%x)", s == 0x8CD5 ? "ready" : "not ready", s);
	if (s != 0x8CD5) return;
	g.viewport(0, 0, w, h);
	g.color(1.0f, 0.0f, 0.0f, 1.0f), g.clear(0x4000), g.finish();
	m2 = sf_mark();
	out("gt marks: %u (before), %u (after the memory), %u (after a clear)", m0, m1, m2);
	for (id = m0 + 1; id < m2 && id < m0 + 200 && n < 8; id++) {
		cfref x;
		if (id == m1 || !(x = sf.lookup(id))) continue;
		out("gt picture memory %u: %ux%u, %u bytes a row, %u in all, format %08x", id, (unsigned)sf.w(x), (unsigned)sf.h(x),
		    (unsigned)sf.bpr(x), sf.size ? (unsigned)sf.size(x) : 0u, sf.fmt ? sf.fmt(x) : 0u);
		found[n] = x, fid[n++] = id;
	}
	if (!n) out("gt picture memories found by number: none (not here, or not to be looked up)");
	{
		uint32_t red[8], grn[8], f, md;
		int yes = -1;
		for (k = 0; k < n; k++) sf_dots(found[k], &f, &red[k]), out("gt after red: memory %u: first dot %08x, middle %08x", fid[k], f, red[k]);
		g.color(0.0f, 1.0f, 0.0f, 1.0f), g.clear(0x4000), g.finish();
		for (k = 0; k < n; k++) {
			sf_dots(found[k], &f, &md);
			grn[k] = md;
			out("gt after green: memory %u: first dot %08x, middle %08x", fid[k], f, md);
			if ((dot_is(red[k], le32(0xff, 0, 0, 0xff)) || dot_is(red[k], le32(0, 0, 0xff, 0xff))) && dot_is(grn[k], le32(0, 0xff, 0, 0xff)))
				yes = k;
		}
		if (yes >= 0) out("gt the chip draws straight into picture memory %u: YES", fid[yes]);
		else out("gt the chip draws straight into picture memory: not seen");
		if (yes >= 0) { /* how fast: a clear and a 2x drawing of a picture, into it */
			t = us_now();
			for (i = 0; i < 60; i++) g.draw(5, 0, 4), g.finish();
			took("draw the 320x480 picture 2x big into it and wait", 60, us_now() - t);
		}
	}
	for (k = 0; k < n; k++) sf.rel(found[k]);
	{ /* (0.1.38) shown: presentRenderbuffer: (nothing gets to the screen: no window server). Its memory then? */
		const char *(*cname)(obj_t) = (const char *(*)(obj_t))dlsym(RTLD_DEFAULT, "object_getClassName");
		static const float cl[3][3] = {{1, 0, 0}, {0, 1, 0}, {1, 0, 0}};
		uint32_t from = m2, to;
		int p;
		for (p = 0; p < 3; p++) {
			obj_t c;
			g.color(cl[p][0], cl[p][1], cl[p][2], 1.0f), g.clear(0x4000);
			t = us_now();
			ok = ((signed char (*)(obj_t, void *, unsigned))send_)(ctx, sel_("presentRenderbuffer:"), 0x8D41u);
			t = us_now() - t;
			to = sf_mark();
			c = send0(layer, "contents");
			out("gt shown %d (%s): presentRenderbuffer: %s in %u ms (error %x); the layer's contents: %s; marks %u to %u", p + 1,
			    p == 1 ? "green" : "red", ok ? "YES" : "NO", div_u(t, 1000u), g.err(), c ? (cname ? cname(c) : "?") : "none", from, to);
			for (id = from + 1; id < to && id < from + 200; id++) {
				cfref x;
				uint32_t f, md;
				if (!(x = sf.lookup(id))) continue;
				sf_dots(x, &f, &md);
				out("gt   picture memory %u: %ux%u, %u bytes a row, format %08x; first dot %08x, middle %08x", id, (unsigned)sf.w(x),
				    (unsigned)sf.h(x), (unsigned)sf.bpr(x), sf.fmt ? sf.fmt(x) : 0u, f, md);
				sf.rel(x);
			}
			from = to;
		}
	}
}

/* 0.1.37, "gpuprobe gputest drawable": what the context asks of a drawable of its own (an object that answers
 * nothing itself: each message is written down, and gets nil). To learn what a CAEAGLLayer gives it. It may stop
 * the program (a message that needs a real answer): it runs on its own, after the rest */
static int nmsg;
static void *ns_resp, *ns_sig;
static signed char d_resp(obj_t self, void *cmd, void *s) {
	const char *(*sname)(void *) = (const char *(*)(void *))dlsym(RTLD_DEFAULT, "sel_getName");
	signed char r = ((signed char (*)(obj_t, void *, void *))ns_resp)(self, cmd, s);
	if (nmsg++ < 40) out("gt the context asked: does it answer %s? %s", sname ? sname(s) : "?", r ? "yes" : "no");
	return r;
}
static obj_t d_sig(obj_t self, void *cmd, void *s) {
	const char *(*sname)(void *) = (const char *(*)(void *))dlsym(RTLD_DEFAULT, "sel_getName");
	obj_t r = ((obj_t(*)(obj_t, void *, void *))ns_sig)(self, cmd, s);
	if (nmsg++ < 40) out("gt the context sent it: %s", sname ? sname(s) : "?");
	if (!r) r = ((obj_t(*)(obj_t, void *, const char *))send_)(cls_("NSMethodSignature"), sel_("signatureWithObjCTypes:"), "@@:");
	return r;
}
static void d_fwd(obj_t self, void *cmd, obj_t inv) { (void)self, (void)cmd, (void)inv; }

static int gt_drawable(void *objc) {
	obj_t (*alloc_pair)(obj_t, const char *, size_t) = (obj_t(*)(obj_t, const char *, size_t))dlsym(objc, "objc_allocateClassPair");
	void (*reg)(obj_t) = (void (*)(obj_t))dlsym(objc, "objc_registerClassPair");
	signed char (*add)(obj_t, void *, void *, const char *) = (signed char (*)(obj_t, void *, void *, const char *))dlsym(objc, "class_addMethod");
	void *(*imp)(obj_t, void *) = (void *(*)(obj_t, void *))dlsym(objc, "class_getMethodImplementation");
	obj_t ec = cls_("EAGLContext"), ns = cls_("NSObject"), c, d, ctx;
	unsigned rb = 0;
	signed char ok;
	out("gt -- what the context asks of a drawable (0.1.37) --");
	if (!alloc_pair || !reg || !add || !imp || !ec || !ns || !gl_fns()) {
		out("gt the runtime's functions: not there");
		return 1;
	}
	ns_resp = imp(ns, sel_("respondsToSelector:")), ns_sig = imp(ns, sel_("methodSignatureForSelector:"));
	if (!(c = alloc_pair(ns, "T0Drawable", 0))) {
		out("gt a class of its own: none");
		return 1;
	}
	add(c, sel_("respondsToSelector:"), (void *)d_resp, "c@::");
	add(c, sel_("methodSignatureForSelector:"), (void *)d_sig, "@@::");
	add(c, sel_("forwardInvocation:"), (void *)d_fwd, "v@:@");
	reg(c);
	d = send0(send0(c, "alloc"), "init");
	ctx = send_u(send0(ec, "alloc"), "initWithAPI:", 2u);
	if (!d || !ctx || !send_o(ec, "setCurrentContext:", ctx)) {
		out("gt no drawable or no context");
		return 1;
	}
	g.gen_rb(1, &rb), g.bind_rb(0x8D41, rb);
	out("gt renderbufferStorage:fromDrawable: with it: asking");
	ok = ((signed char (*)(obj_t, void *, unsigned, obj_t))send_)(ctx, sel_("renderbufferStorage:fromDrawable:"), 0x8D41u, d);
	out("gt renderbufferStorage:fromDrawable: with it: %s (error %x)", ok ? "YES" : "NO", g.err());
	return 0;
}

static int gputest(void *objc) {
	static const char *const vs = "attribute vec2 p; varying vec2 t;\n"
	                              "void main() { t = p * 0.5 + 0.5; gl_Position = vec4(p, 0.0, 1.0); }\n";
	static const char *const fs = "precision mediump float; varying vec2 t; uniform sampler2D s;\n"
	                              "void main() { gl_FragColor = texture2D(s, t); }\n";
	static const float quad[8] = {-1, -1, 1, -1, -1, 1, 1, 1};
	static const uint8_t red[4] = {0xff, 0, 0, 0xff}, blue[4] = {0, 0x80, 0xff, 0xff};
	obj_t ec = cls_("EAGLContext"), ctx;
	unsigned fb, rb, tex = 0, v, f, pr;
	uint32_t t, *pic, *back;
	uint8_t px[4] = {0, 0, 0, 0};
	int i, ok = 0;
	if (!ec) {
		out("gt EAGLContext: not there");
		return 1;
	}
	t = us_now();
	ctx = send_u(send0(ec, "alloc"), "initWithAPI:", 2u);
	if (!ctx) {
		out("gt OpenGL ES 2: no context (iOS 4's graphics chip can't be used now)");
		return 1;
	}
	if (!send_o(ec, "setCurrentContext:", ctx)) {
		out("gt OpenGL ES 2: setCurrentContext: no");
		return 1;
	}
	out("gt OpenGL ES 2: a context, made current, in %u ms", div_u(us_now() - t, 1000u));
	{
		const char *(*gs)(unsigned) = (const char *(*)(unsigned))G("glGetString");
		const char *r = gs ? gs(0x1F01) : NULL;
		out("gt renderer: %s", r ? r : "?");
	}
	gt_methods(objc, ec);
	if (!gl_fns()) {
		out("gt OpenGL ES's functions: some aren't there");
		return 1;
	}
	/* 1: does the chip draw? */
	if (!(fb = gt_fbo(64, 64, &rb))) return 1;
	ok = gt_check(1.0f, 0.0f, 0.0f, red) & gt_check(0.0f, 0.5f, 1.0f, blue);
	out("gt the chip draws: %s", ok ? "YES" : "NO");
	if (!ok) return 1;
	/* 2: how fast, the size of the screen */
	if (!(fb = gt_fbo(640, 960, &rb))) return 1;
	t = us_now();
	for (i = 0; i < 60; i++) g.color(0.0f, (float)(i & 1), 0.0f, 1.0f), g.clear(0x4000), g.finish();
	took("clear 640x960 and wait", 60, us_now() - t);
	if (!(pic = (uint32_t *)calloc(320 * 480, 4)) || !(back = (uint32_t *)calloc(640 * 960, 4))) {
		out("gt no memory");
		return 1;
	}
	for (i = 0; i < 320 * 480; i++) pic[i] = 0xffc08040u; /* (bytes 40 80 c0 ff) */
	g.gen_tex(1, &tex), g.bind_tex(0x0DE1, tex);
	g.tex_param(0x0DE1, 0x2801, 0x2601), g.tex_param(0x0DE1, 0x2800, 0x2601); /* linear */
	g.tex_param(0x0DE1, 0x2802, 0x812F), g.tex_param(0x0DE1, 0x2803, 0x812F); /* clamp: a size that isn't 2^n */
	g.tex_img(0x0DE1, 0, 0x1908, 320, 480, 0, 0x1908, 0x1401, pic);
	out("gt a 320x480 picture given to the chip: error %x", g.err());
	t = us_now();
	for (i = 0; i < 30; i++) g.tex_sub(0x0DE1, 0, 0, 0, 320, 480, 0x1908, 0x1401, pic), g.finish();
	took("give it a 320x480 picture (RGBA) and wait", 30, us_now() - t);
	t = us_now();
	for (i = 0; i < 30; i++) g.tex_sub(0x0DE1, 0, 0, 0, 320, 480, 0x80E1 /* BGRA */, 0x1401, pic), g.finish();
	took("the same, BGRA (the screen's order)", 30, us_now() - t);
	out("gt BGRA: error %x", g.err());
	g.tex_sub(0x0DE1, 0, 0, 0, 320, 480, 0x1908, 0x1401, pic);
	if (!(v = gt_shader(0x8B31, vs)) || !(f = gt_shader(0x8B30, fs))) return 1;
	pr = g.mk_prog();
	g.att_sh(pr, v), g.att_sh(pr, f);
	g.bind_attr(pr, 0, "p");
	g.link(pr);
	g.pr_iv(pr, 0x8B82, &ok);
	if (!ok) {
		out("gt the program doesn't link");
		return 1;
	}
	g.use(pr);
	g.attr_ptr(0, 2, 0x1406, 0, 0, quad), g.attr_on(0);
	t = us_now();
	for (i = 0; i < 60; i++) g.draw(5, 0, 4), g.finish();
	took("draw the 320x480 picture 2x big (640x960) and wait", 60, us_now() - t);
	g.read(320, 480, 1, 1, 0x1908, 0x1401, px);
	out("gt the big picture's middle: %02x%02x%02x%02x: %s (error %x)", px[0], px[1], px[2], px[3],
	    near1(px[0], 0x40) && near1(px[1], 0x80) && near1(px[2], 0xc0) ? "RIGHT" : "wrong", g.err());
	t = us_now();
	for (i = 0; i < 60; i++) g.tex_sub(0x0DE1, 0, 0, 0, 320, 480, 0x80E1, 0x1401, pic), g.draw(5, 0, 4), g.finish();
	took("both: give a picture and draw it big", 60, us_now() - t);
	t = us_now();
	for (i = 0; i < 10; i++) g.read(0, 0, 640, 960, 0x1908, 0x1401, back);
	took("read the whole 640x960 back (RGBA)", 10, us_now() - t);
	t = us_now();
	for (i = 0; i < 10; i++) g.read(0, 0, 640, 960, 0x80E1, 0x1401, back);
	took("read it back BGRA", 10, us_now() - t);
	out("gt BGRA read: error %x, first dot %08x", g.err(), back[0]);
	t = us_now();
	for (i = 0; i < 10; i++) {
		int q;
		for (q = 0; q < 4; q++) memcpy(back + q * 320 * 480, pic, 320 * 480 * 4); /* (640x960 is 4 of 320x480) */
	}
	took("(for comparing: the main chip copies 640x960)", 10, us_now() - t);
	free(pic), free(back);
	gt_layer(ctx); /* (0.1.37) */
	(void)send_o(ec, "setCurrentContext:", NULL);
	(void)send0(ctx, "release");
	out("gt done: the chip works from iOS 4 while iOS 3 runs");
	return 0;
}

/* ---------- 0.1.146: "gpuprobe show <file> <seconds>": iOS 1's picture on the real screen ----------
 * iOS 1 can't reach this phone's screen. Its helper (sb1.c) writes its picture in a file (16 words: a sign, a count that is
 * odd while it's being written, width, height, bytes a row, the colors' order; then the dots), and this iOS 4 program,
 * outside iOS 1's folder, makes it twice as big and shows it, with iOS 4's own way (IOMobileFramebuffer). Until there is a
 * picture: a dark gray screen with three dots, one after the other lit: so one can see that the screen part works. It
 * keeps the screen's light on too: nothing in iOS 1 can */
#include <fcntl.h>
#include <signal.h>
#include <sys/wait.h>
#include <poll.h>
#include <sys/param.h>
#include <sys/stat.h>
#include <time.h>
#include <sys/sysctl.h>
#ifndef SHOW_TEST
static volatile int show_end;
static void show_stop(int s) { (void)s, show_end = 1; }
static long show_light(void *io, long to) { /* the light's level now (-1: can't tell); to > 0: made that */
	static cfref (*prop)(uint32_t, cfref, cfref, uint32_t), (*matching)(const char *), (*str)(cfref, const char *, uint32_t), (*value)(cfref, cfref),
	    (*mknum)(cfref, long, const void *);
	static uint32_t (*service)(mach_port_t, cfref);
	static kern_return_t (*release)(uint32_t), (*set)(uint32_t, cfref);
	static unsigned char (*num)(cfref, long, void *);
	static void *(*mdict)(cfref, long, const void *, const void *);
	static void (*put)(void *, cfref, cfref), (*rel)(cfref);
	static const void *kcb, *vcb;
	static int looked;
	cfref p, b, v, k1, k2, k3;
	uint32_t e;
	int32_t now = -1;
	if (!looked++) {
		void *cf = dlopen("/System/Library/Frameworks/CoreFoundation.framework/CoreFoundation", RTLD_NOW);
		if (!cf || !io) return -1;
		*(void **)&prop = dlsym(io, "IORegistryEntryCreateCFProperty"), *(void **)&matching = dlsym(io, "IOServiceMatching");
		*(void **)&service = dlsym(io, "IOServiceGetMatchingService"), *(void **)&release = dlsym(io, "IOObjectRelease");
		*(void **)&set = dlsym(io, "IORegistryEntrySetCFProperties"), *(void **)&str = dlsym(cf, "CFStringCreateWithCString");
		*(void **)&value = dlsym(cf, "CFDictionaryGetValue"), *(void **)&mknum = dlsym(cf, "CFNumberCreate"), *(void **)&num = dlsym(cf, "CFNumberGetValue");
		*(void **)&mdict = dlsym(cf, "CFDictionaryCreateMutable"), *(void **)&put = dlsym(cf, "CFDictionarySetValue"), *(void **)&rel = dlsym(cf, "CFRelease");
		kcb = dlsym(cf, "kCFTypeDictionaryKeyCallBacks"), vcb = dlsym(cf, "kCFTypeDictionaryValueCallBacks");
	}
	if (!prop || !matching || !service || !release || !set || !str || !value || !mknum || !num || !mdict || !put || !rel || !kcb || !vcb) return -1;
	if (!(e = service(0, matching("AppleARMBacklight")))) return -1;
	k1 = str(NULL, "IODisplayParameters", 0x08000100), k2 = str(NULL, "brightness", 0x08000100), k3 = str(NULL, "value", 0x08000100);
	if (k1 && k2 && k3 && (p = prop(e, k1, NULL, 0))) {
		if ((b = value(p, k2)) && (v = value(b, k3))) (void)num(v, 3, &now);
		rel(p);
	}
	if (to > 0) {
		static const char *const ks[3] = {"brightness", "backlight-level", "FadePeriod"};
		int32_t vs[3];
		void *d = mdict(NULL, 0, kcb, vcb);
		int j;
		vs[0] = (int32_t)to, vs[1] = 255, vs[2] = 0;
		for (j = 0; j < 3 && d; j++) {
			cfref k = str(NULL, ks[j], 0x08000100), n = mknum(NULL, 3, &vs[j]);
			if (k && n) put(d, k, n);
			if (k) rel(k);
			if (n) rel(n);
		}
		static int said;
		if (d) {
			unsigned r = (unsigned)set(e, d);
			if (said++ < 40) out("show: the light: %ld, made %ld: %x", (long)now, to, r);
			rel(d);
		}
	}
	if (k1) rel(k1);
	if (k2) rel(k2);
	if (k3) rel(k3);
	(void)release(e);
	return now;
}
#endif
/* the picture p (w x h, bpr bytes a row, info: its colors' order) into the screen's memory at (sw x sh), twice as big (in the
 * middle if it isn't half of it) */
static void show_big(uint32_t *at, unsigned sw, unsigned sh, unsigned sr, const uint32_t *p, unsigned w, unsigned h, unsigned bpr, uint32_t info,
                     unsigned y0, unsigned y1) { /* (rows y0 to y1, not y1 itself) */
	unsigned k = w > (sw >> 1) || h > (sh >> 1) ? 1 : 2; /* (0.1.169: a picture as big as the screen goes in as it is) */
	unsigned x, y, ox = sw > k * w ? (sw - k * w) / 2 : 0, oy = sh > k * h ? (sh - k * h) / 2 : 0;
	for (y = y0; y < y1 && y < h && k * y + k - 1 + oy < sh; y++) {
		const uint32_t *q = (const uint32_t *)((const char *)p + (size_t)y * bpr);
		uint32_t *a = (uint32_t *)((char *)at + (size_t)(k * y + oy) * sr) + ox, *b = (uint32_t *)((char *)at + (size_t)(k * y + k - 1 + oy) * sr) + ox;
		for (x = 0; x < w && k * x + k - 1 + ox < sw; x++) {
			uint32_t v = q[x];
			if (info & 0x2000) v |= 0xff000000u; /* blue, green, red */
			else if ((info & 0x1f) == 1) v = 0xff000000u | (v & 0xff) << 16 | (v & 0xff00) | (v >> 16 & 0xff); /* red, green, blue, see-through */
			else v = 0xff000000u | (v >> 24) | (v >> 8 & 0xff00) | (v << 8 & 0xff0000); /* see-through, red, green, blue */
			if (k == 1) a[x] = v;
			else a[2 * x] = a[2 * x + 1] = b[2 * x] = b[2 * x + 1] = v;
		}
	}
}
#define SHOW_DARK 20 /* (0.1.153) the light while iOS 1's screen is off */
static void show_black(uint32_t *at, unsigned sw, unsigned sh, unsigned sr) {
	unsigned x, y;
	for (y = 0; y < sh; y++)
		for (x = 0; x < sw; x++) ((uint32_t *)((char *)at + (size_t)y * sr))[x] = 0xff000000u;
}
static void show_dots(uint32_t *at, unsigned sw, unsigned sh, unsigned sr, int lit) {
	unsigned x, y;
	int i;
	for (y = 0; y < sh; y++)
		for (x = 0; x < sw; x++) ((uint32_t *)((char *)at + (size_t)y * sr))[x] = 0xff202020u;
	for (i = 0; i < 3; i++)
		for (y = sh / 2 - 12; y < sh / 2 + 12; y++)
			for (x = 0; x < 24; x++) ((uint32_t *)((char *)at + (size_t)y * sr))[sw / 2 - 72 + (unsigned)i * 60 + x] = i == lit ? 0xffffffffu : 0xff606060u;
}
/* the file's newest whole picture: 1 (and *seq), 0: nothing new, or being written */
static int show_read(int fd, uint32_t *hd, uint32_t *p, size_t cap, uint32_t *seq) {
	uint32_t h2[16];
	size_t n;
	if (pread(fd, hd, 64, 0) != 64 || hd[0] != 0x53314254u || (hd[1] & 1) || !hd[1] || hd[1] == *seq) return 0;
	if (hd[2] < 16 || hd[2] > 640 || hd[3] < 16 || hd[3] > 960 || hd[4] < hd[2] * 4 || hd[4] > 4096 || (n = (size_t)hd[4] * hd[3]) > cap) return 0;
	if (*seq && hd[1] == *seq + 2 && hd[9] > hd[8] && hd[9] <= hd[3]) { /* (0.1.169) only these rows changed since the last one read */
		size_t r0 = (size_t)hd[8] * hd[4], rn = (size_t)(hd[9] - hd[8]) * hd[4];
		if (pread(fd, (char *)p + r0, rn, 64 + (off_t)r0) != (ssize_t)rn || pread(fd, h2, 64, 0) != 64 || h2[1] != hd[1]) return *seq = 0, 0; /* (all of it next time) */
		*seq = hd[1];
		return 2;
	}
	if (pread(fd, p, n, 64) != (ssize_t)n || pread(fd, h2, 64, 0) != 64 || h2[1] != hd[1]) return 0;
	*seq = hd[1];
	return 1;
}
/* what's new in it since the last one (kept): only those rows are made big (0.1.147) */
static int show_rows(const uint32_t *p, uint32_t *was, unsigned w, unsigned h, unsigned bpr, unsigned *y0, unsigned *y1) {
	unsigned a = 0, b = h;
	const char *q = (const char *)p;
	char *o = (char *)was;
	while (a < h && !memcmp(q + (size_t)a * bpr, o + (size_t)a * bpr, w * 4)) a++;
	if (a == h) return 0;
	while (b > a + 1 && !memcmp(q + (size_t)(b - 1) * bpr, o + (size_t)(b - 1) * bpr, w * 4)) b--;
	memcpy(o + (size_t)a * bpr, q + (size_t)a * bpr, (size_t)(b - a) * bpr);
	*y0 = a, *y1 = b;
	return 1;
}
#ifndef SHOW_TEST
/* ---------- 0.1.147: the finger and the buttons ----------
 * iOS 1 can't read this phone's touch screen. This side can, iOS 4's own way: IOKit's HID event system, the one iOS 4's
 * SpringBoard uses (it's stopped now). Each finger event goes to iOS 1's helper through a pipe (a file made with mkfifo in
 * iOS 1's folder): sign, kind (1 down, 2 moved, 3 up; 11 a button down, 13 up), x and y from 0 to 1 (a button: which), ms.
 * If no finger event came in 30 s, the touch screen's own library (MultitouchSupport) is asked too. */
typedef struct { uint32_t sign; int kind; float x, y; uint32_t ms; } trec_t;
static struct {
	int fd, down, n, sent, lost, src, raws, keys; /* src: who gave the first one (1: HID, 2: the library) */
	float x, y;
	pthread_mutex_t mx;
	int (*type)(void *), (*num)(void *, int);
	uint64_t (*fl)(void *, int);
	void *(*kids)(void *);
	long (*count)(void *);
	void *(*at)(void *, long);
} tc = {.fd = -1, .mx = PTHREAD_MUTEX_INITIALIZER};
static void touch_send(int kind, float x, float y) {
	trec_t r;
	r.sign = 0x48435554u, r.kind = kind, r.x = x, r.y = y, r.ms = us_now();
	if (tc.fd < 0) return;
	if (write(tc.fd, &r, sizeof r) == (ssize_t)sizeof r) tc.sent++;
	else tc.lost++;
}
static void touch_now(int src, int on, float x, float y) { /* one finger's place: down, moved or up */
	pthread_mutex_lock(&tc.mx);
	if (!tc.src) tc.src = src, out("touch: the first finger event, from %s", src == 1 ? "iOS 4's HID events" : "the touch screen's library");
	if (tc.src == src) {
		tc.n++;
		if (on && !(x >= -0.2f && x <= 1.2f && y >= -0.2f && y <= 1.2f)) on = tc.down, x = tc.x, y = tc.y;
		if (on && !tc.down) tc.down = 1, touch_send(1, x, y);
		else if (on && (x != tc.x || y != tc.y)) touch_send(2, x, y);
		else if (!on && tc.down) tc.down = 0, x = tc.x, y = tc.y, touch_send(3, x, y);
		if (on) tc.x = x, tc.y = y;
	}
	pthread_mutex_unlock(&tc.mx);
}
/* a HID number with a fraction: a float in this phone's IOKit; if it doesn't look like one, a double */
static float hid_f(void *e, int f) {
	union { uint64_t u; uint32_t w[2]; float f; double d; } v;
	v.u = tc.fl(e, f);
	if (v.w[0] && !(v.f > 1e-6f && v.f < 4096.f) && v.d > -1 && v.d < 4096) return (float)v.d;
	return v.f;
}
static void hid_event(void *target, void *ref, void *service, void *e) {
	int t;
	(void)target, (void)ref, (void)service;
	if (!e) return;
	t = tc.type(e);
	if (t == 11) { /* a finger (digitizer): the hand, with its fingers in it */
		void *k = tc.kids ? tc.kids(e) : NULL, *f = e;
		int on = tc.num(e, 0xb0009), i, n = k ? (int)tc.count(k) : 0;
		float x, y;
		for (i = 0; i < n; i++) {
			void *c = tc.at(k, i);
			if (c && tc.type(c) == 11 && (f == e || (!on && tc.num(c, 0xb0009)))) f = c, on = tc.num(c, 0xb0009);
		}
		x = hid_f(f, 0xb0000), y = hid_f(f, 0xb0001);
		if (tc.raws++ < 12) {
			union { float f; uint32_t w; } a, b;
			a.f = x, b.f = y;
			out("touch: event %d: fingers %d, down %d, mask %x, at %d/1000, %d/1000 (%x %x)", tc.raws, n, on, (unsigned)tc.num(f, 0xb0007), (int)(x * 1000), (int)(y * 1000), a.w, b.w);
		}
		touch_now(1, on, x, y);
	} else if (t == 3) { /* a button */
		int page = tc.num(e, 0x30000), use = tc.num(e, 0x30001), dn = tc.num(e, 0x30002);
		if (tc.keys++ < 12) out("touch: button %x of %x: %s", (unsigned)use, (unsigned)page, dn ? "down" : "up");
		if (page == 12 && (use == 0x40 || use == 0x30)) touch_send(dn ? 11 : 13, (float)use, 0);
	}
}
static void *hid_thread(void *io) {
	void *cf = dlopen("/System/Library/Frameworks/CoreFoundation.framework/CoreFoundation", RTLD_NOW), *sys;
	void *(*make)(void *);
	unsigned char (*open_)(void *, void (*)(void *, void *, void *, void *), void *, void *, void *), ok;
	void (*run)(void);
	if (!cf || !io) return NULL;
#define D(v, l, n) (*(void **)&v = dlsym(l, n))
	D(make, io, "IOHIDEventSystemCreate"), D(open_, io, "IOHIDEventSystemOpen"), D(run, cf, "CFRunLoopRun");
	D(tc.type, io, "IOHIDEventGetType"), D(tc.num, io, "IOHIDEventGetIntegerValue"), D(tc.fl, io, "IOHIDEventGetFloatValue"), D(tc.kids, io, "IOHIDEventGetChildren");
	D(tc.count, cf, "CFArrayGetCount"), D(tc.at, cf, "CFArrayGetValueAtIndex");
	if (!make || !open_ || !run || !tc.type || !tc.num || !tc.fl || !tc.count || !tc.at) {
		out("touch: iOS 4's HID events: a function isn't there (%d%d%d%d%d%d)", !!make, !!open_, !!run, !!tc.type, !!tc.num, !!tc.fl);
		return NULL;
	}
	if (!(sys = make(NULL))) {
		out("touch: iOS 4's HID events: can't make them");
		return NULL;
	}
	ok = open_(sys, hid_event, NULL, NULL, NULL);
	out("touch: iOS 4's HID events: %s", ok ? "open" : "NOT open");
	for (;;) run(), usleep(200000); /* (it comes back when there's nothing to wait for on this thread: they come on their own then) */
	return NULL;
}
/* the library's way: a list of fingers. The first one's words as known from others' work: its state at 16, x at 28, y at 32
 * (from the bottom up) */
static int mt_frame(void *dev, void *d, int n, double at, int frame) {
	const uint8_t *b = (const uint8_t *)d;
	static int said;
	float x = 0, y = 0;
	int st = 0;
	(void)dev, (void)at, (void)frame;
	if (n > 0 && b) {
		memcpy(&st, b + 16, 4), memcpy(&x, b + 28, 4), memcpy(&y, b + 32, 4);
		if (said++ < 6) {
			uint32_t w[14];
			memcpy(w, b, sizeof w);
			out("touch: library: fingers %d: %x %x %x %x %x %x %x %x %x %x %x %x %x %x", n, w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7], w[8], w[9], w[10], w[11], w[12], w[13]);
		}
	}
	touch_now(2, n > 0 && st >= 3 && st <= 5, x, 1 - y);
	return 0;
}
static void *mt_thread(void *x) {
	void *l = dlopen("/System/Library/PrivateFrameworks/MultitouchSupport.framework/MultitouchSupport", RTLD_NOW),
	     *cf = dlopen("/System/Library/Frameworks/CoreFoundation.framework/CoreFoundation", RTLD_NOW), *dev;
	void *(*make)(void);
	void (*reg)(void *, int (*)(void *, void *, int, double, int)), (*start)(void *, int), (*run)(void);
	(void)x;
	if (!l || !cf) return out("touch: the touch screen's library isn't there"), NULL;
	D(make, l, "MTDeviceCreateDefault"), D(reg, l, "MTRegisterContactFrameCallback"), D(start, l, "MTDeviceStart"), D(run, cf, "CFRunLoopRun");
#undef D
	if (!make || !reg || !start || !run) return out("touch: the touch screen's library: a function isn't there"), NULL;
	if (!(dev = make())) return out("touch: the touch screen's library: no touch screen"), NULL;
	reg(dev, mt_frame), start(dev, 0);
	out("touch: the touch screen's library: started");
	for (;;) run(), usleep(200000);
	return NULL;
}
/* (0.1.153) the phone must not sleep while iOS 1 runs (iOS 3's side does the same, 0.1.129): the kernel asks before it
 * does, and this thread says no; and its "System Idle Seconds" made 30 days */
static struct {
	unsigned (*reg)(void *, void **, void (*)(void *, unsigned, uint32_t, void *), unsigned *), root;
	int (*yes)(unsigned, long), (*no)(unsigned, long);
	void *io;
} aw;
static void awake_cb(void *x, unsigned sv, uint32_t type, void *arg) {
	static int said;
	const char *w = "";
	int r = 0;
	(void)x, (void)sv;
	if (type == 0xe0000270u) r = aw.no(aw.root, (long)arg), w = "the kernel asks if the phone may sleep: no";
	else if (type == 0xe0000280u) r = aw.yes(aw.root, (long)arg), w = "the phone GOES TO SLEEP";
	else if (type == 0xe0000300u) w = "the phone woke up";
	else return;
	if (said++ < 20) out("sleep: %s (%x)", w, (unsigned)r);
}
static void *awake_thread(void *x) {
	void *cf = dlopen("/System/Library/Frameworks/CoreFoundation.framework/CoreFoundation", RTLD_NOW), *port = NULL, *d;
	void *(*src)(void *), *(*loop)(void), *(*mdict)(cfref, long, const void *, const void *);
	void (*add)(void *, void *, const void *), (*run)(void), (*put)(void *, cfref, cfref);
	cfref (*matching)(const char *), (*str)(cfref, const char *, uint32_t), (*mknum)(cfref, long, const void *);
	uint32_t (*service)(mach_port_t, cfref), e;
	kern_return_t (*set)(uint32_t, cfref);
	const void *const *common, *kcb, *vcb;
	unsigned it = 0;
	int32_t long_ = 2592000;
	(void)x;
	if (!cf || !aw.io) return NULL;
#define D(v, l, n) (*(void **)&v = dlsym(l, n))
	D(aw.reg, aw.io, "IORegisterForSystemPower"), D(aw.yes, aw.io, "IOAllowPowerChange"), D(aw.no, aw.io, "IOCancelPowerChange"), D(src, aw.io, "IONotificationPortGetRunLoopSource");
	D(loop, cf, "CFRunLoopGetCurrent"), D(add, cf, "CFRunLoopAddSource"), D(run, cf, "CFRunLoopRun"), D(common, cf, "kCFRunLoopCommonModes");
	D(matching, aw.io, "IOServiceMatching"), D(service, aw.io, "IOServiceGetMatchingService"), D(set, aw.io, "IORegistryEntrySetCFProperties");
	D(str, cf, "CFStringCreateWithCString"), D(mknum, cf, "CFNumberCreate"), D(mdict, cf, "CFDictionaryCreateMutable"), D(put, cf, "CFDictionarySetValue");
	D(kcb, cf, "kCFTypeDictionaryKeyCallBacks"), D(vcb, cf, "kCFTypeDictionaryValueCallBacks");
#undef D
	if (matching && service && set && str && mknum && mdict && put && kcb && vcb && (e = service(0, matching("IOPMrootDomain"))) && (d = mdict(NULL, 0, kcb, vcb))) {
		cfref k = str(NULL, "System Idle Seconds", 0x08000100), n = mknum(NULL, 3, &long_);
		if (k && n) put(d, k, n), out("sleep: when idle: after 30 days: %x", (unsigned)set(e, d));
	}
	if (!aw.reg || !aw.yes || !aw.no || !src || !loop || !add || !run || !common) return out("sleep: a function isn't there"), NULL;
	aw.root = aw.reg(NULL, &port, awake_cb, &it);
	out("sleep: %s", aw.root && port ? "this side says no when the kernel asks" : "can't listen for the kernel's question");
	if (!aw.root || !port) return NULL;
	add(loop(), src(port), *common);
	run();
	return NULL;
}
#define SHOW_CALM 120 /* (0.1.161) the most the light is when it's calm (the screen can flash: a weaker light, a weaker flash) */
static int show(const char *file, int secs, void *io, const char *pipe_, int calm) {
	void *fw = dlopen("/System/Library/PrivateFrameworks/IOMobileFramebuffer.framework/IOMobileFramebuffer", RTLD_NOW),
	     *sfl = dlopen("/System/Library/PrivateFrameworks/IOSurface.framework/IOSurface", RTLD_NOW);
	int (*main_display)(void **), (*default_surface)(void *, int, cfref *), (*begin)(void *, int *), (*layer)(void *, int, cfref, rect_t, rect_t, int),
	    (*end)(void *), (*lock)(cfref, uint32_t, uint32_t *), (*unlock)(cfref, uint32_t, uint32_t *);
	size_t (*width)(cfref), (*height)(cfref), (*row)(cfref);
	void *(*base)(cfref);
	static uint32_t p[640 * 960], was[640 * 960], hd[16];
	unsigned y0, y1, wd = 0;
	uint32_t seq = 0, seed = 0, *at;
	unsigned w, h, br;
	void *fb = NULL;
	cfref s = NULL;
	rect_t all;
	struct timeval a, n;
	int fd = -1, r, tok, i, pics = 0, sw = 0, bad = 0, first = 0, dot = -1, round = 60, mt = 0, need = 1, idle = 0, dk = 0, darks = 0, here = 0, gone = 0; /* here: iOS 1's picture is on the screen */
	pthread_t th;
	long lv, want;
	out("show: gpuprobe %s: iOS 1's picture on the screen, for %d s (0: till the end)", VERSION, secs);
	if (!fw || !sfl) return out("show: can't load IOMobileFramebuffer or IOSurface"), 1;
#define D(v, l, n) (*(void **)&v = dlsym(l, n))
	D(main_display, fw, "IOMobileFramebufferGetMainDisplay"), D(default_surface, fw, "IOMobileFramebufferGetLayerDefaultSurface");
	D(begin, fw, "IOMobileFramebufferSwapBegin"), D(layer, fw, "IOMobileFramebufferSwapSetLayer"), D(end, fw, "IOMobileFramebufferSwapEnd");
	D(lock, sfl, "IOSurfaceLock"), D(unlock, sfl, "IOSurfaceUnlock"), D(base, sfl, "IOSurfaceGetBaseAddress");
	D(width, sfl, "IOSurfaceGetWidth"), D(height, sfl, "IOSurfaceGetHeight"), D(row, sfl, "IOSurfaceGetBytesPerRow");
#undef D
	if (!main_display || !default_surface || !begin || !layer || !end || !lock || !unlock || !base || !width || !height || !row)
		return out("show: its functions aren't there"), 1;
	if ((r = main_display(&fb)) || !fb) return out("show: the screen: error %x", (unsigned)r), 1;
	if ((r = default_surface(fb, 0, &s)) || !s) return out("show: the screen's memory: error %x", (unsigned)r), 1;
	w = (unsigned)width(s), h = (unsigned)height(s), br = (unsigned)row(s);
	if (w < 320 || h < 480 || w > 4096 || h > 4096 || br < w * 4) return out("show: a strange screen: %ux%u, %u a row", w, h, br), 1;
	all.x = all.y = 0, all.w = (float)w, all.h = (float)h;
	lv = show_light(io, 0), want = lv > 100 ? lv : 260;
	if (calm && want > SHOW_CALM) want = SHOW_CALM, (void)show_light(io, want);
	out("show: the screen: %ux%u, %u bytes a row; its light: %ld", w, h, br, lv);
	signal(SIGTERM, show_stop), signal(SIGPIPE, SIG_IGN);
	if (pipe_) { /* (0.1.147) */
		tc.fd = open(pipe_, O_RDWR | O_NONBLOCK); /* (read and write: it stays open whoever is there) */
		out("touch: the pipe to iOS 1: %s", tc.fd >= 0 ? "open" : "can't open it");
		if (tc.fd >= 0 && pthread_create(&th, NULL, hid_thread, io)) out("touch: no thread");
	}
	aw.io = io; /* (0.1.153) */
	if (pthread_create(&th, NULL, awake_thread, NULL)) out("sleep: no thread");
	gettimeofday(&a, NULL);
	for (i = 0; !show_end; i++) {
		long ms;
		int nw = 0, d;
		gettimeofday(&n, NULL);
		ms = (n.tv_sec - a.tv_sec) * 1000L + 1000 + (long)div_u((uint32_t)(1000000 + n.tv_usec - a.tv_usec), 1000) - 2000;
		if (secs && ms > secs * 1000L) break;
		if (!mt && !tc.src && ms > 30000) mt = 1, (void)pthread_create(&th, NULL, mt_thread, NULL);
		{
			if (fd < 0) fd = open(file, O_RDONLY);
			if (fd >= 0) nw = show_read(fd, hd, p, sizeof p, &seq);
			if (nw && (hd[7] & 1) != (uint32_t)dk) { /* (0.1.153) iOS 1's screen goes off, or on again */
				dk = hd[7] & 1, need = 1, wd = 0; /* (on: all of the picture again) */
				if (darks++ < 20) out("show: %ld s: the screen goes %s", (long)div_u((uint32_t)ms, 1000), dk ? "off" : "on");
				if (dk) {
					r = lock(s, 0, &seed);
					if ((at = (uint32_t *)base(s))) show_black(at, w, h, br);
					if (!r) (void)unlock(s, 0, &seed);
				}
				(void)show_light(io, dk ? SHOW_DARK : want), round = 0;
			}
			if (nw && (hd[7] & 2)) { /* (0.1.180) SpringBoard stopped (ios3_boot says it): its last picture would look stuck. The dots, till it's back */
				if (gone++ < 20) out("show: %ld s: SpringBoard stopped: the dots till it's back", (long)div_u((uint32_t)ms, 1000));
				nw = 0, here = 0, wd = 0, dot = -1;
			}
			if (dk) nw = 0;
			d = (int)div_u((uint32_t)ms, 500), d -= 3 * (int)div_u((uint32_t)d, 3);
			if (nw == 2 && here && hd[2] == wd) y0 = hd[8], y1 = hd[9];
			else if (nw && here && hd[2] == wd) nw = show_rows(p, was, hd[2], hd[3], hd[4], &y0, &y1);
			else if (nw) wd = hd[2], y0 = 0, y1 = hd[3], memcpy(was, p, (size_t)hd[4] * hd[3]), dot = 9; /* (the first: all of it, on black) */
			if (nw || (!here && !dk && d != dot)) {
				need = 1;
				if ((r = lock(s, 0, &seed)) && !bad++) out("show: lock: error %x", (unsigned)r);
				if ((at = (uint32_t *)base(s))) {
					if (nw) {
						show_big(at, w, h, br, p, hd[2], hd[3], hd[4], hd[5], y0, y1);
						here = 1;
						if (!pics++) first = (int)div_u((uint32_t)ms, 1000), out("show: iOS 1's first picture is on the screen, after %d s (%ux%u, kind %x)", first, hd[2], hd[3], hd[5]);
					} else show_dots(at, w, h, br, d), dot = d;
				} else if (bad++ < 3) out("show: the screen's memory isn't here");
				if (!r) (void)unlock(s, 0, &seed);
			}
		}
		/* (0.1.152) a swap only when something changed, or each half second: 60 a second was too many for iOS 4's kernel
		 * ("fCommandPool ... returned NULL"). One that didn't go is tried again at the next turn */
		if (!need && ++idle < 32) r = 0;
		else if ((r = begin(fb, &tok)) || (r = layer(fb, 0, s, all, all, 0)) || (r = end(fb))) {
			if (r != (int)0xe00002d8u && bad++ < 5) out("show: swap %d: error %x", i, (unsigned)r);
			need = 1;
		} else {
			need = idle = 0;
			if (!sw++) out("show: the first swap went");
		}
		if (++round == 120) { /* (every 2 s) */
			round = 0;
			lv = show_light(io, 0);
			/* (0.1.153: always, it was 20 times at most; dark: very low, never 0: 0 turns the screen's power off) */
			if (dk ? lv >= 0 && (lv < SHOW_DARK / 2 || lv > 2 * SHOW_DARK) : lv >= 0 && lv < (want >> 1)) (void)show_light(io, dk ? SHOW_DARK : want);
		}
		if (i == 600 || i == 6000 || i == 20000) out("show: after %ld s: %d swaps, %d pictures, light %ld; touch: %d events, %d sent, %d lost", (long)div_u((uint32_t)ms, 1000), sw, pics, lv, tc.n, tc.sent, tc.lost);
		usleep(15000);
	}
	out("show: done: %d swaps, %d pictures, %d errors; touch: %d events, %d sent, %d lost", sw, pics, bad, tc.n, tc.sent, tc.lost);
	return 0;
}
/* ---------- 0.1.168: "gpuprobe pace <mark file>": what puts black pictures on iOS 3's screen? ----------
 * 0.1.165 did 2 redraws a second. The screen was black and the picture blinked on for one or two of a video's pictures
 * each time, and its report counted the kernel's swap numbers: about 45 a second weren't ours. So something else swaps
 * too, and its swap takes our picture off; at 55.6 redraws a second it takes every place of the screen's 60 that's free.
 * 0.1.166: only SpringBoard (twice) and this program have the screen open, and 6 other programs aren't it. 0.1.167:
 * with SpringBoard asleep there are none (18 in 3 s before), and with only its main thread asleep 2 or 3 (20 before).
 * That thread runs iOS 3's own animations, and our helper's drawing. So this one changes one thing in it at a time, for
 * 3 s, and counts: our helper doesn't draw; it copies its picture without locking the picture memory; one of its
 * connections to the screen doesn't answer. What stops the others, twice, stays that way (but not "doesn't draw").
 * And the helper keeps SpringBoard's last 128 messages to the kernel's parts (0.1.38's list): written down too, with who
 * sent them. All of it is in the helper's own memory, at places known for the one sb.dylib that's released (checked).
 * The program that ios3_boot starts only looks after a second one, which does it: if that one stops or hangs, it's
 * started again, and puts back what was changed: the picture must never stay away */
#define PACE_US 18000 /* between two redraws: the helper's usual 55 a second */
static struct {
	void *fb;
	cfref s;
	int (*begin)(void *, int *), (*layer)(void *, int, cfref, rect_t, rect_t, int), (*end)(void *);
	rect_t all;
	unsigned went, bad, none, others, late; /* none: no place left; others: numbers the kernel gave to someone else's; late: over 34 ms after the one before */
	int err, tok;
	uint32_t last;
} pc;
static uint32_t pace_us(void) { /* (its 32 bits go round each 71 minutes: only differences are used) */
	struct timeval t;
	gettimeofday(&t, NULL);
	return (uint32_t)t.tv_sec * 1000000u + (uint32_t)t.tv_usec;
}
static int pace_one(void) {
	int r, tok = 0;
	uint32_t t;
	if ((r = pc.begin(pc.fb, &tok)) || (r = pc.layer(pc.fb, 0, pc.s, pc.all, pc.all, 0)) || (r = pc.end(pc.fb))) {
		if (r == (int)0xe00002d8u) pc.none++;
		else pc.bad++;
		return pc.err = r;
	}
	t = pace_us();
	if (pc.went && t - pc.last > 34000u) pc.late++;
	pc.last = t;
	if (pc.went++ && tok - pc.tok > 1 && tok - pc.tok < 100000) pc.others += (unsigned)(tok - pc.tok - 1);
	pc.tok = tok;
	return 0;
}
/* on time: as iOS's own sound threads ask (THREAD_TIME_CONSTRAINT_POLICY) */
static void pace_rt(void) {
	struct { uint32_t numer, denom; } f = {0, 0};
	int (*tb)(void *) = (int (*)(void *))dlsym(RTLD_DEFAULT, "mach_timebase_info");
	int (*pol)(unsigned, unsigned, uint32_t *, unsigned) = (int (*)(unsigned, unsigned, uint32_t *, unsigned))dlsym(RTLD_DEFAULT, "thread_policy_set");
	unsigned (*me)(void) = (unsigned (*)(void))dlsym(RTLD_DEFAULT, "mach_thread_self");
	uint32_t v[4], k;
	int r = -1;
	if (tb) (void)tb(&f);
	if (pol && me && f.numer && f.denom && f.numer < 100000 && f.denom < 100000) {
		k = (uint32_t)(1000.0 * (double)f.denom / (double)f.numer); /* the clock's ticks in a us */
		if (!k) k = 1;
		v[0] = PACE_US * k, v[1] = 3000 * k, v[2] = 8000 * k, v[3] = 1;
		r = pol(me(), 2, v, 4);
	}
	out("pace: on time: %s (%x)", r ? "no" : "yes", (unsigned)r);
}
#ifndef PACE_TEST
static int pace_pid(const char *name) { /* iOS 3's program of that name (iOS 4's are all stopped), 0: none */
	static char b[96 * 1024];
	int mib[3] = {CTL_KERN, KERN_PROC, KERN_PROC_ALL};
	size_t n = sizeof b, i;
	struct kinfo_proc *k = (struct kinfo_proc *)(void *)b;
	if (sysctl(mib, 3, b, &n, NULL, 0)) return 0;
	for (i = 0; i + sizeof *k <= n; i += sizeof *k, k++)
		if (k->kp_proc.p_pid > 1 && !strncmp(k->kp_proc.p_comm, name, MAXCOMLEN - 1)) return k->kp_proc.p_pid;
	return 0;
}
/* SpringBoard's helper from outside (0.1.168): the released sb.dylib's places (nm, and scr's from the source's own order) */
#define PH_FILE "/usr/libexec/thr0wback/sb.dylib"
#define PH_TEXT 0x24000u
#define PH_COPY0 0xffccu /* scr_copy4_at: from, to */
#define PH_COPY1 0x100dcu
#define PH_SCR 0x24c9cu
#define PH_CONNS 0x2c564u
#define PH_RING_N 0x29960u
#define PH_RING 0x29964u
static const uint8_t ph_uuid[16] = {0xf1, 0x46, 0x86, 0xf5, 0x87, 0x8a, 0x3c, 0xfd, 0xab, 0x45, 0xbc, 0xa0, 0xbf, 0x35, 0xdf, 0x8f};
typedef struct { uint32_t c; char cls[64]; uint32_t type; } ph_conn;
typedef struct { int32_t t, id, sel; uint32_t port, b; int32_t r; char what[48]; uint32_t from[3]; int32_t nfrom; } ph_msg;
static mach_port_t pt_task;
static thread_act_t pt_main;
static uint32_t ph_base; /* where the helper is in SpringBoard */
static int ph_get(uint32_t off, void *to, uint32_t n) {
	vm_size_t got = 0;
	return ph_base && !vm_read_overwrite(pt_task, ph_base + off, n, (vm_address_t)to, &got) && got == n;
}
static int ph_open(int pid) { /* 1: found, and it's the one known */
	static uint8_t f[4096], m[4096];
	thread_act_array_t th;
	mach_msg_type_number_t n = 0;
	vm_address_t at = 0x1000;
	uint32_t i;
	kern_return_t r = task_for_pid(mach_task_self(), pid, &pt_task);
	int fd = open(PH_FILE, O_RDONLY), k = fd >= 0 ? (int)read(fd, f, sizeof f) : 0;
	if (fd >= 0) close(fd);
	ph_base = 0;
	if (r || task_threads(pt_task, &th, &n) || !n) return out("pace: can't look into SpringBoard (%x)", (unsigned)r), 0;
	pt_main = th[0];
	for (i = 0; k == (int)sizeof f && i + 16 <= sizeof f && memcmp(f + i, ph_uuid, 16); i += 4)
		;
	if (k != (int)sizeof f || i + 16 > sizeof f) return out("pace: the helper isn't the one known"), 0;
	for (i = 0; i < 4000; i++) {
		vm_size_t sz = 0;
		vm_region_basic_info_data_64_t bi;
		mach_msg_type_number_t c = VM_REGION_BASIC_INFO_COUNT_64;
		mach_port_t o = 0;
		if (vm_region_64(pt_task, &at, &sz, VM_REGION_BASIC_INFO_64, (vm_region_info_t)&bi, &c, &o) || at >= 0x30000000u) break;
		if (sz == PH_TEXT) {
			ph_base = (uint32_t)at;
			if (ph_get(0, m, sizeof m) && !memcmp(f, m, sizeof m)) return 1;
			ph_base = 0;
		}
		at += sz;
	}
	return out("pace: the helper wasn't found in SpringBoard"), 0;
}
/* writes 4 bytes there, never while the main thread is in the helper's copy to the screen (between lock and unlock) */
static int ph_put(uint32_t off, uint32_t v) {
	int t, r = 0;
	for (t = 0; t < 40 && !r; t++) {
		arm_thread_state_t st;
		mach_msg_type_number_t n = ARM_THREAD_STATE_COUNT;
		int k, in = 1;
		uint32_t fp, f[2];
		if (!ph_base || thread_suspend(pt_main)) return 0;
		if (!thread_get_state(pt_main, ARM_THREAD_STATE, (thread_state_t)&st, &n)) {
#define IN_COPY(a) ((a) - ph_base >= PH_COPY0 && (a) - ph_base < PH_COPY1)
			in = IN_COPY(st.__pc) || IN_COPY(st.__lr);
			for (fp = st.__r[7], k = 0; !in && fp && !(fp & 3) && k < 40; k++, fp = f[0]) {
				vm_size_t got = 0;
				if (fp < st.__sp || fp - st.__sp > (1u << 20)) break;
				if (vm_read_overwrite(pt_task, fp, 8, (vm_address_t)f, &got) || got != 8 || f[0] <= fp) break;
				in = IN_COPY(f[1]);
			}
#undef IN_COPY
		}
		if (!in) r = !vm_write(pt_task, ph_base + off, (vm_offset_t)&v, 4);
		(void)thread_resume(pt_main);
		if (in) usleep(700);
	}
	return r;
}
/* one of its connections has another number for a while: what's sent to its old one goes nowhere */
static int ph_name(uint32_t c, int away) { return c && !(away ? mach_port_rename(pt_task, c, c ^ 0x40000000u) : mach_port_rename(pt_task, c ^ 0x40000000u, c)); }
/* who has the screen open: the programs' names the kernel keeps with each connection to it, if it does (only read) */
static void pace_who(void) {
	void *io = dlopen("/System/Library/Frameworks/IOKit.framework/IOKit", RTLD_NOW),
	     *cf = dlopen("/System/Library/Frameworks/CoreFoundation.framework/CoreFoundation", RTLD_NOW);
	cfref (*matching)(const char *), (*prop)(uint32_t, cfref, cfref, uint32_t), (*str)(cfref, const char *, uint32_t), k, v;
	uint32_t (*service)(uint32_t, cfref), (*next)(uint32_t), e, it = 0, c;
	int (*kids)(uint32_t, const char *, uint32_t *), (*cls)(uint32_t, char *), (*rel)(uint32_t), n = 0;
	unsigned char (*cstr)(cfref, char *, long, uint32_t);
	unsigned long (*type)(cfref), (*str_t)(void);
	void (*cfrel)(cfref);
	if (!io || !cf) return;
#define D(v, l, n) (*(void **)&v = dlsym(l, n))
	D(matching, io, "IOServiceMatching"), D(service, io, "IOServiceGetMatchingService"), D(next, io, "IOIteratorNext"), D(rel, io, "IOObjectRelease");
	D(prop, io, "IORegistryEntryCreateCFProperty"), D(kids, io, "IORegistryEntryGetChildIterator"), D(cls, io, "IOObjectGetClass");
	D(str, cf, "CFStringCreateWithCString"), D(cstr, cf, "CFStringGetCString"), D(type, cf, "CFGetTypeID"), D(str_t, cf, "CFStringGetTypeID"), D(cfrel, cf, "CFRelease");
#undef D
	if (!matching || !service || !next || !rel || !prop || !kids || !cls || !str || !cstr || !type || !str_t || !cfrel) return;
	if (!(e = service(0, matching("AppleCLCD"))) || kids(e, "IOService", &it) || !it) {
		out("pace: who has the screen open: can't look");
		return;
	}
	k = str(NULL, "IOUserClientCreator", 0x08000100);
	while ((c = next(it)) && n++ < 24) {
		char cn[128] = "?", who[64] = "(no name)";
		(void)cls(c, cn);
		if (k && (v = prop(c, k, NULL, 0))) {
			if (type(v) == str_t()) (void)cstr(v, who, sizeof who, 0x08000100);
			cfrel(v);
		}
		out("pace: the screen's connection %d: %.60s, %s", n, cn, who);
		(void)rel(c);
	}
	if (k) cfrel(k);
	(void)rel(it), (void)rel(e);
}
#endif
/* 1: SpringBoard's helper hasn't written who's in front for a while (it does 10 times a second): SpringBoard stands still */
static int pace_stuck(const char *mark) {
	char p[256];
	size_t n = strlen(mark);
	struct stat st;
	long d;
	if (n < 10 || n >= sizeof p || strcmp(mark + n - 10, "screen.txt")) return 0;
	memcpy(p, mark, n - 10), memcpy(p + n - 10, "front.txt", 10);
	if (stat(p, &st)) return 0;
	d = (long)time(NULL) - (long)st.st_mtime;
	return d > 4 && d < 3600;
}
#define PACE_MS(x) ((x) * 1000u)
/* the changes, one at a time. st: 0 wait, 1 count with nothing changed, 2 changed (settles), 3 count with it, 4 put back
 * (settles), 5 one stays changed, 6 done */
enum { PX_DRAW, PX_LOCK, PX_CONN, PX_N = PX_CONN + 8 };
static struct { int st, ready, x, twice, tries, nc; unsigned base, from; uint32_t at; ph_conn c[8]; } pq;
static void pace_to(int st, uint32_t now) { pq.st = st, pq.at = now, pq.from = pc.others; }
static uint32_t ph_scr(uint32_t off) {
	uint32_t v = 0;
	return ph_get(PH_SCR + off, &v, 4) ? v : 0;
}
#define SCR_W 0x78u
#define SCR_H 0x7cu
#define SCR_STATE 0x88u
#define SCR_FBC 0xacu
#define SCR_WAY4 0xb8u
#define SCR_LK 0xbcu
/* does change x (on) or puts it back; its name in w */
static int pace_x(int x, int on, char *w, size_t cap) {
	if (x == PX_DRAW) return snprintf(w, cap, "our helper not drawing"), ph_put(PH_SCR + SCR_STATE, on ? 0xffffffffu : 1);
	if (x == PX_LOCK) return snprintf(w, cap, "our helper not locking the picture memory"), ph_put(PH_SCR + SCR_LK, on ? 0 : 1);
	x -= PX_CONN;
	if (x >= pq.nc) return 0;
	snprintf(w, cap, "SpringBoard's connection to %.40s (type %u%s) cut", pq.c[x].cls, (unsigned)pq.c[x].type, pq.c[x].c == ph_scr(SCR_FBC) ? ", the helper's" : "");
	return ph_name(pq.c[x].c, on);
}
/* SpringBoard's last messages to the kernel's parts: how many of each, who sent them */
static void pace_ring(const char *when) {
	static ph_msg m[128];
	static ph_conn c[48];
	static int n[128];
	uint32_t total = 0;
	int i, j, k, shown;
	if (!ph_get(PH_RING_N, &total, 4) || !ph_get(PH_RING, m, sizeof m) || !ph_get(PH_CONNS, c, sizeof c)) return;
	k = total < 128 ? (int)total : 128;
	memset(n, 0, sizeof n);
	for (i = 0; i < k; i++) {
		for (j = 0; j < i; j++)
			if (m[j].id == m[i].id && m[j].port == m[i].port && m[j].b == m[i].b && m[j].from[0] == m[i].from[0] && m[j].from[1] == m[i].from[1]) break;
		n[j]++;
	}
	out("pace: SpringBoard's last %d messages to the kernel's parts, %s (%u in all):", k, when, (unsigned)total);
	for (shown = 0; shown < 14; shown++) {
		char f[80] = "";
		size_t l = 0;
		for (i = 0, j = -1; i < k; i++)
			if (n[i] && (j < 0 || n[i] > n[j])) j = i;
		if (j < 0) break;
		for (i = 0; i < 48 && !(c[i].c && c[i].c == m[j].port); i++)
			;
		if (i < 48) c[i].cls[63] = 0;
		for (int q = 0; q < 3 && q < m[j].nfrom && l + 12 < sizeof f; q++) l += (size_t)snprintf(f + l, sizeof f - l, "%s 0x%x", q ? "" : " from", (unsigned)m[j].from[q]);
		out("pace: %d x message %d to %.40s, %s %d, answer %x%s", n[j], (int)m[j].id, i < 48 ? c[i].cls : "another part", m[j].sel ? "call" : "(no call)",
		    m[j].sel ? (int)m[j].b : 0, (unsigned)m[j].r, f);
		n[j] = 0;
	}
}
static int pace_ready(void) { /* finds the helper and what can be changed; puts back what one before this left changed */
	static ph_conn c[48];
	int i, pid = pace_pid("SpringBoard");
	if (!pid || !ph_open(pid) || !ph_get(PH_CONNS, c, sizeof c)) return 0;
	out("pace: the helper is at 0x%x in SpringBoard; pictures so far: %u", (unsigned)ph_base, (unsigned)ph_scr(0x8c));
	if (ph_scr(SCR_W) != 640 || ph_scr(SCR_H) != 960 || ph_scr(SCR_WAY4) != 1) return out("pace: the helper's own numbers aren't what they should be: nothing is changed"), 0;
	for (i = 0; i < 48; i++) {
		c[i].cls[63] = 0;
		if (!c[i].c) continue;
		if (strstr(c[i].cls, "CLCD") || strstr(c[i].cls, "Framebuffer")) {
			if (ph_name(c[i].c, 0)) out("pace: a connection put back");
			if (pq.nc < 8) pq.c[pq.nc++] = c[i];
		}
		if (strstr(c[i].cls, "CLCD") || strstr(c[i].cls, "Framebuffer") || strstr(c[i].cls, "SGX") || strstr(c[i].cls, "Surface"))
			out("pace: SpringBoard opened %.40s, type %u%s", c[i].cls, (unsigned)c[i].type, c[i].c == ph_scr(SCR_FBC) ? " (the helper)" : "");
	}
	if (ph_scr(SCR_STATE) == 0xffffffffu) (void)ph_put(PH_SCR + SCR_STATE, 1);
	if (!ph_scr(SCR_LK)) (void)ph_put(PH_SCR + SCR_LK, 1);
	return 1;
}
static void pace_ask(const char *mark) {
	uint32_t now = pace_us(), ago = now - pq.at;
	unsigned n = pc.others - pq.from;
	char w[120] = "";
	int it;
	if (pq.st == 6) return;
	if (!pq.at) {
		pace_to(0, now);
		return;
	}
	if (pq.st == 0 && ago > PACE_MS(5000)) {
		if (!pq.ready) {
			pace_who();
			if (!pace_ready()) {
				pq.st = 6;
				return;
			}
			pq.ready = 1;
		}
		pace_to(1, pace_us());
	} else if (pq.st == 1 && ago > PACE_MS(3000)) {
		pq.base = n;
		if (n < 5) { /* too few to tell */
			out("pace: others' redraws in 3 s: %u: too few to look for whose", n);
			pace_to(++pq.tries < 12 ? 0 : 6, now);
			return;
		}
		if (!pq.x && !pq.twice) pace_ring("as always");
		for (; pq.x < PX_N && !pace_x(pq.x, 1, w, sizeof w); pq.x++)
			if (w[0]) out("pace: %s: that didn't go", w), w[0] = 0;
		if (pq.x == PX_N) {
			out("pace: none of these stops the others' redraws for good");
			pq.st = 6;
			return;
		}
		pace_to(2, pace_us());
	} else if (pq.st == 2 && ago > PACE_MS(300)) pace_to(3, now);
	else if (pq.st == 3 && ago > PACE_MS(3000)) {
		it = n * 4 <= pq.base;
		if (it && pq.twice && pq.x != PX_DRAW) {
			snprintf(w, sizeof w, "%s", pq.x == PX_LOCK ? "the lock" : "that connection");
			out("pace: others' redraws in 3 s: %u, now %u: IT'S %s (twice). It stays like this: no blinks now?", pq.base, n, w);
			pace_to(5, now);
			return;
		}
		if (pq.x == PX_DRAW && !pq.twice) pace_ring("while the helper doesn't draw");
		if (!pace_x(pq.x, 0, w, sizeof w)) out("pace: it couldn't be put back");
		out("pace: others' redraws in 3 s: %u; %s: %u%s", pq.base, w, n, !it ? "" : pq.twice ? ": IT'S THERE (twice)" : ": it could be that");
		if (it && !pq.twice) pq.twice = 1;
		else pq.twice = 0, pq.x++;
		pace_to(4, now);
	} else if (pq.st == 4 && ago > PACE_MS(1000)) pace_to(1, now);
	else if (pq.st == 5) { /* (to the end; SpringBoard standing still: put back) */
		if (ago > PACE_MS(6000) && pace_stuck(mark)) {
			(void)pace_x(pq.x, 0, w, sizeof w), pq.st = 6;
			out("pace: put back after %u s (SpringBoard stood still): others' redraws while it was changed: %u", (unsigned)((double)ago / 1e6), n);
		} else if (++pq.tries == 3000) out("pace: about a minute like this: others' redraws in it: %u", n);
	}
}
static void pace_say(unsigned s) {
	out("pace: %u s: %u redraws, %u late (over 34 ms), %u with no place left, %u errors (%x); others' redraws %u", s, pc.went, pc.late, pc.none, pc.bad,
	    (unsigned)pc.err, pc.others);
	(void)fsync(1);
}
/* the second one: does it. Writes a byte to beat with each redraw */
static int pace_do(const char *mark, int beat) {
	void *fw = dlopen("/System/Library/PrivateFrameworks/IOMobileFramebuffer.framework/IOMobileFramebuffer", RTLD_NOW),
	     *sfl = dlopen("/System/Library/PrivateFrameworks/IOSurface.framework/IOSurface", RTLD_NOW);
	int (*main_display)(void **), (*default_surface)(void *, int, cfref *), r;
	size_t (*width)(cfref), (*height)(cfref);
	unsigned up = 0, s = 0, said = 0;
	uint32_t next, sec;
	out("pace: gpuprobe %s: iOS 3's picture on the screen, 55 redraws a second, and who else redraws", VERSION);
	if (!fw || !sfl) return out("pace: can't load IOMobileFramebuffer or IOSurface"), 1;
#define D(v, l, n) (*(void **)&v = dlsym(l, n))
	D(main_display, fw, "IOMobileFramebufferGetMainDisplay"), D(default_surface, fw, "IOMobileFramebufferGetLayerDefaultSurface");
	D(pc.begin, fw, "IOMobileFramebufferSwapBegin"), D(pc.layer, fw, "IOMobileFramebufferSwapSetLayer"), D(pc.end, fw, "IOMobileFramebufferSwapEnd");
	D(width, sfl, "IOSurfaceGetWidth"), D(height, sfl, "IOSurfaceGetHeight");
#undef D
	if (!main_display || !default_surface || !pc.begin || !pc.layer || !pc.end || !width || !height) return out("pace: its functions aren't there"), 1;
	if ((r = main_display(&pc.fb)) || !pc.fb) return out("pace: the screen: error %x", (unsigned)r), 1;
	if ((r = default_surface(pc.fb, 0, &pc.s)) || !pc.s) return out("pace: the screen's memory: error %x", (unsigned)r), 1;
	pc.all.x = pc.all.y = 0, pc.all.w = (float)width(pc.s), pc.all.h = (float)height(pc.s);
	for (;; usleep(100000)) { /* the helper's first picture: its mark says "ok" ("drawing" while it draws the first three) */
		char b[24];
		int fd = open(mark, O_RDONLY), n = fd >= 0 ? (int)read(fd, b, sizeof b - 1) : 0;
		if (fd >= 0) close(fd);
		b[n > 0 ? n : 0] = 0;
		(void)write(beat, "w", 1);
		if (!strncmp(b, "ok", 2) || (!strncmp(b, "drawing", 7) && ++up > 8)) break;
	}
	out("pace: iOS 3 has a picture: the redraws start");
	pace_rt();
	next = sec = pace_us();
	for (;;) {
		uint32_t now;
		if (!pace_one()) (void)write(beat, "r", 1);
		else if (pc.err == (int)0xe00002d8u) { /* (no place left: again very soon) */
			usleep(3000);
			if (!pace_one()) (void)write(beat, "r", 1);
		}
		pace_ask(mark);
		now = pace_us();
		while (now - sec >= 1000000u && now - sec < 0x80000000u) {
			sec += 1000000u, s++;
			if ((s == 5 || s == 15 || s == 30 || s == 60 || s == 120 || !(s & 255)) && said++ < 40) pace_say(s);
		}
		next += PACE_US;
		if (next - now > PACE_US) next = now; /* (late: now, and on from here) */
		else usleep(next - now);
	}
}
/* the first one: starts it, and again if it stops or its redraws do */
static volatile pid_t pace_kid;
static void pace_stop(int s) {
	(void)s;
	if (pace_kid > 1) (void)kill(pace_kid, SIGKILL);
	_exit(0);
}
static int pace_keep(const char *self, const char *mark) {
	int n, p[2], quiet;
	signal(SIGTERM, pace_stop), signal(SIGPIPE, SIG_IGN);
	for (n = 0; n < 50; n++) {
		char num[12], b[64];
		if (pipe(p)) return out("pace: no pipe"), 1;
		if ((pace_kid = fork()) < 0) return out("pace: can't start"), 1;
		if (!pace_kid) {
			snprintf(num, sizeof num, "%d", p[1]);
			signal(SIGTERM, SIG_DFL), close(p[0]);
			execl(self, self, "pace-do", mark, num, (char *)NULL);
			_exit(127);
		}
		close(p[1]);
		for (quiet = 0; quiet < 5;) { /* (2.5 s without a redraw) */
			struct pollfd f = {p[0], POLLIN, 0};
			if (poll(&f, 1, 500) <= 0) {
				quiet++;
				continue;
			}
			if (read(p[0], b, sizeof b) <= 0) break; /* (it ended) */
			quiet = 0;
		}
		out("pace: it %s: started again (%d)", quiet >= 5 ? "stood still" : "ended", n + 1);
		(void)kill(pace_kid, SIGKILL);
		(void)waitpid(pace_kid, NULL, WNOHANG); /* (never waited for: it may hang in the kernel) */
		close(p[0]);
		if (n > 3) usleep(500000);
	}
	return 1;
}
#endif

/* ---------- 0.1.175: "gpuprobe buzz": a test of the buzzer and the speaker, while iOS 4 runs ----------
 * For the iPod (3.0.3): does the phone give a short buzz, and can a program of ours make a click sound that goes to the
 * speaker, or to the earphones when they are in? 1: iOS 4's own buzz (long). 2-4: short buzzes, with the buzzer's on/off
 * switch (CoreTelephony asks iOS 4's CommCenter; nothing is put in it). 5: five clicks, with iOS 4's sound (AudioQueue,
 * the "media" kind: it plays with the side switch on silent too, and iOS 4 picks the speaker or the earphones). Only
 * asks; nothing is changed or kept. */
typedef struct { int32_t domain, error; } ct_err_t;
static void *ct_conn;
static ct_err_t (*ct_vib)(void *, uint32_t, float, float, float, float);
static void ct_cb(void *c, const void *n, const void *d, void *x) { (void)c, (void)n, (void)d, (void)x; }
typedef struct { double rate; uint32_t id, flags, bpp, fpp, bpf, ch, bits, res; } asbd_t;
typedef struct { uint32_t cap; void *data; uint32_t size; void *ud; uint32_t pd_cap; void *pd; uint32_t pd_n; } aq_buf_t;
static void aq_cb(void *u, void *q, aq_buf_t *b) { (void)u, (void)q, (void)b; }
/* (0.1.177) the sound: 3 beeps (2 kHz, 80 ms each) into a 2-second buffer */
static void beeps(int16_t *at, uint32_t n) {
	uint32_t i, b, ph = 0;
	memset(at, 0, n * 2);
	for (b = 0; b < 3; b++) {
		int16_t *s = at + 4410 + b * 13230;
		if (4410 + b * 13230 + 3528 > n) break;
		for (i = 0; i < 3528; i++) { /* a triangle wave, made with adds: no dividing, no sin() */
			int v;
			ph = (ph + 760862u) & 0xffffffu; /* 2000/44100 of a turn, in 24 bits (2^24 * 2000 / 44100) */
			v = (int)(ph >> 8) - 32768; v = v < 0 ? -v : v; v = (v - 16384) * 2;
			s[i] = (int16_t)((v * 3) >> 2);
		}
	}
}
static int buzz_step(int k) { /* (0.1.176) one test, in its own process: a crash only stops that one */
	void *ct = NULL, *at = dlopen("/System/Library/Frameworks/AudioToolbox.framework/AudioToolbox", RTLD_NOW),
	     *cf = dlopen("/System/Library/Frameworks/CoreFoundation.framework/CoreFoundation", RTLD_NOW),
	     *io = dlopen("/System/Library/Frameworks/IOKit.framework/IOKit", RTLD_NOW);
	void (*sys)(uint32_t) = at ? (void (*)(uint32_t))dlsym(at, "AudioServicesPlaySystemSound") : NULL;
	int i;
	if (k == 1) {
		if (!sys) return out("   not there"), 1;
		sys(4095), sleep(2);
		return out("   done"), 0;
	}
	if (k == 2) { /* a: the long buzz, cut off */
		int32_t (*stop)(uint32_t) = at ? (int32_t (*)(uint32_t))dlsym(at, "AudioServicesStopSystemSound") : NULL;
		void *(*with)(uint32_t, const void *) = at ? (void *(*)(uint32_t, const void *))dlsym(at, "AudioServicesPlaySystemSoundWithVibration") : NULL;
		out("   a way to stop it: %s; buzz patterns: %s", stop ? "there" : "not there", with ? "there" : "not there (iOS 5)");
		if (!sys || !stop) return 1;
		for (i = 0; i < 3; i++) { int32_t e; sys(4095), usleep(60000), e = stop(4095); out("   buzz %d: cut off after 60 ms (%d)", i + 1, (int)e); usleep(700000); }
		return 0;
	}
	if (k == 3) { /* b: the switch, two other ways */
		void *(*ct_new)(const void *, void (*)(void *, const void *, const void *, void *), void *);
		int32_t (*run)(const void *, double, uint8_t) = cf ? (int32_t (*)(const void *, double, uint8_t))dlsym(cf, "CFRunLoopRunInMode") : NULL;
		const void **mode = cf ? (const void **)dlsym(cf, "kCFRunLoopDefaultMode") : NULL;
		ct_err_t e;
		if (!(ct = dlopen("/System/Library/Frameworks/CoreTelephony.framework/CoreTelephony", RTLD_NOW))) return out("   CoreTelephony isn't there"), 1;
		ct_new = (void *(*)(const void *, void (*)(void *, const void *, const void *, void *), void *))dlsym(ct, "_CTServerConnectionCreate");
		ct_vib = (ct_err_t (*)(void *, uint32_t, float, float, float, float))dlsym(ct, "_CTServerConnectionSetVibratorState");
		if (!ct_new || !ct_vib || !(ct_conn = ct_new(NULL, ct_cb, NULL))) return out("   the switch isn't there"), 1;
		if (run && mode) (void)run(*mode, 0.2, 0);
		e = ct_vib(ct_conn, 1, 1.0f, 0, 0, 0); out("   way 1 on: %d.%d", (int)e.domain, (int)e.error);
		usleep(150000); e = ct_vib(ct_conn, 0, 0, 0, 0, 0); out("   off: %d.%d", (int)e.domain, (int)e.error);
		usleep(700000);
		e = ct_vib(ct_conn, 3, 1.0f, 1.0f, 1.0f, 1.0f); out("   way 2 on: %d.%d", (int)e.domain, (int)e.error);
		if (run && mode) (void)run(*mode, 0.15, 0); else usleep(150000);
		e = ct_vib(ct_conn, 0, 0, 0, 0, 0); out("   off: %d.%d", (int)e.domain, (int)e.error);
		return 0;
	}
	if (k == 4) { /* c: the buzzer's own driver? only names are read */
		int32_t (*all)(mach_port_t, const void *, uint32_t *) = io ? (int32_t (*)(mach_port_t, const void *, uint32_t *))dlsym(io, "IOServiceGetMatchingServices") : NULL;
		const void *(*match)(const char *) = io ? (const void *(*)(const char *))dlsym(io, "IOServiceMatching") : NULL;
		uint32_t (*next)(uint32_t) = io ? (uint32_t (*)(uint32_t))dlsym(io, "IOIteratorNext") : NULL;
		int32_t (*name)(uint32_t, char *) = io ? (int32_t (*)(uint32_t, char *))dlsym(io, "IORegistryEntryGetName") : NULL;
		int32_t (*cls)(uint32_t, char *) = io ? (int32_t (*)(uint32_t, char *))dlsym(io, "IOObjectGetClass") : NULL;
		int32_t (*rel)(uint32_t) = io ? (int32_t (*)(uint32_t))dlsym(io, "IOObjectRelease") : NULL;
		uint32_t it = 0, o, seen = 0, shown = 0;
		if (!all || !match || !next || !name || !cls || !rel) return out("   IOKit isn't there"), 1;
		if (all(0, match("IOService"), &it) || !it) return out("   can't list the drivers"), 1;
		while ((o = next(it)) != 0) {
			char nm[128] = "", cl[128] = "", lo[260];
			size_t j, l;
			seen++;
			(void)name(o, nm), (void)cls(o, cl);
			l = (size_t)snprintf(lo, sizeof lo, "%s %s", nm, cl);
			for (j = 0; j < l && j < sizeof lo; j++) if (lo[j] >= 'A' && lo[j] <= 'Z') lo[j] = (char)(lo[j] + 32);
			if ((strstr(lo, "vib") || strstr(lo, "haptic") || strstr(lo, "motor") || strstr(lo, "pmu") || strstr(lo, "buzz")) && shown < 12) shown++, out("   %s (%s)", nm, cl);
			(void)rel(o);
		}
		(void)rel(it);
		return out("   %u drivers, %u with buzz-like names", seen, shown), 0;
	}
	if (k == 5 || k == 6) { /* d: 3 beeps, our own sound; e: iOS 4's own click (the keyboard's) */
		int32_t (*s_init)(void *, const void *, void *, void *) = at ? (int32_t (*)(void *, const void *, void *, void *))dlsym(at, "AudioSessionInitialize") : NULL;
		int32_t (*s_set)(uint32_t, uint32_t, const void *) = at ? (int32_t (*)(uint32_t, uint32_t, const void *))dlsym(at, "AudioSessionSetProperty") : NULL;
		int32_t (*s_get)(uint32_t, uint32_t *, void *) = at ? (int32_t (*)(uint32_t, uint32_t *, void *))dlsym(at, "AudioSessionGetProperty") : NULL;
		int32_t (*s_on)(uint8_t) = at ? (int32_t (*)(uint8_t))dlsym(at, "AudioSessionSetActive") : NULL;
		int32_t (*q_new)(const asbd_t *, void (*)(void *, void *, aq_buf_t *), void *, void *, const void *, uint32_t, void **) =
		    at ? (int32_t (*)(const asbd_t *, void (*)(void *, void *, aq_buf_t *), void *, void *, const void *, uint32_t, void **))dlsym(at, "AudioQueueNewOutput") : NULL;
		int32_t (*q_buf)(void *, uint32_t, aq_buf_t **) = at ? (int32_t (*)(void *, uint32_t, aq_buf_t **))dlsym(at, "AudioQueueAllocateBuffer") : NULL;
		int32_t (*q_add)(void *, aq_buf_t *, uint32_t, const void *) = at ? (int32_t (*)(void *, aq_buf_t *, uint32_t, const void *))dlsym(at, "AudioQueueEnqueueBuffer") : NULL;
		int32_t (*q_go)(void *, const void *) = at ? (int32_t (*)(void *, const void *))dlsym(at, "AudioQueueStart") : NULL;
		int32_t (*q_vol)(void *, uint32_t, float) = at ? (int32_t (*)(void *, uint32_t, float))dlsym(at, "AudioQueueSetParameter") : NULL;
		int32_t (*q_end)(void *, uint8_t) = at ? (int32_t (*)(void *, uint8_t))dlsym(at, "AudioQueueDispose") : NULL;
		int32_t (*mk)(const void *, uint32_t *) = at ? (int32_t (*)(const void *, uint32_t *))dlsym(at, "AudioServicesCreateSystemSoundID") : NULL;
		uint8_t (*cs)(const void *, char *, long, uint32_t) = cf ? (uint8_t (*)(const void *, char *, long, uint32_t))dlsym(cf, "CFStringGetCString") : NULL;
		const void *(*url)(const void *, const char *, long, uint8_t) = cf ? (const void *(*)(const void *, const char *, long, uint8_t))dlsym(cf, "CFURLCreateFromFileSystemRepresentation") : NULL;
		asbd_t f = {44100, 0x6c70636d /* lpcm */, 4 | 8 /* signed, packed */, 2, 1, 2, 1, 16, 0};
		uint32_t cat = 0x616d6269 /* ambi: says if the side switch is on silent */, n = sizeof(void *), sid = 0;
		float vol = -1;
		char route[64] = "";
		void *q = NULL, *r = NULL;
		aq_buf_t *b = NULL;
		int32_t e;
		if (!s_init || !s_set || !s_on) return out("   iOS 4's sound isn't there"), 1;
		if ((e = s_init(NULL, NULL, NULL, NULL)) && e != 0x696e6974 /* already */) out("   sound start: error %d", (int)e);
		if (k == 5) {
			if (!s_set(0x61636174 /* acat */, 4, &cat) && !s_on(1) && s_get && cs && !s_get(0x726f7574 /* rout */, &n, &r))
				out("   the side switch: %s", r && cs(r, route, sizeof route, 0x08000100) && route[0] ? "sound on" : "SILENT (orange): flip it");
			n = 4;
			if (s_get && !s_get(0x63686f76 /* chov: the volume */, &n, &vol)) out("   the volume: %d of 100", (int)(vol * 100));
			(void)s_on(0);
			cat = 0x6d656469; /* media: plays with the side switch on silent too */
			if ((e = s_set(0x61636174, 4, &cat))) out("   sound kind: error %d", (int)e);
			if ((e = s_on(1))) out("   sound on: error %d", (int)e);
			n = sizeof(void *), r = NULL, route[0] = 0;
			if (s_get && cs && !s_get(0x726f7574, &n, &r) && r) (void)cs(r, route, sizeof route, 0x08000100);
			out("   plays on: %s", route[0] ? route : "?");
			if (!q_new || !q_buf || !q_add || !q_go || !q_end) return out("   no sound queue"), 1;
			if ((e = q_new(&f, aq_cb, NULL, NULL, NULL, 0, &q)) || !q) return out("   no sound: error %d", (int)e), 1;
			if ((e = q_buf(q, 44100 * 2 * 2, &b)) || !b) return out("   no sound memory: error %d", (int)e), 1;
			beeps((int16_t *)b->data, 44100 * 2), b->size = 44100 * 2 * 2;
			if (q_vol) (void)q_vol(q, 1 /* volume */, 1.0f);
			if ((e = q_add(q, b, 0, NULL))) return out("   no sound: error %d", (int)e), 1;
			if ((e = q_go(q, NULL))) return out("   no sound: error %d", (int)e), 1;
			out("   playing");
			sleep(2);
			(void)q_end(q, 1), (void)s_on(0);
			return out("   done"), 0;
		}
		if (!mk || !url || !sys) return out("   not there"), 1;
		{
			static const char tock[] = "/System/Library/Audio/UISounds/Tock.caf";
			const void *u = url(NULL, tock, (long)strlen(tock), 0);
			if (access(tock, R_OK)) return out("   iOS 4's click file isn't there"), 1;
			if (!u || (e = mk(u, &sid))) return out("   can't use it: error %d", (int)(u ? e : -1)), 1;
			for (i = 0; i < 3; i++) sys(sid), usleep(500000);
			sleep(1);
			return out("   done (it's quiet if the side switch is on silent)"), 0;
		}
	}
	return 2;
}
#ifndef BUZZ_WAIT
#define BUZZ_WAIT 120 /* tenths of a second */
#endif
static int buzz(const char *self) {
	static const char *const what[] = {"", "1. iOS 4's own buzz (long).", "2. a: the long buzz, cut off: 3 short buzzes?", "3. b: the switch, 2 other ways: 2 short buzzes?",
	                                   "4. c: the buzzer's driver (only looking)", "5. d: 3 beeps (our own sound)", "6. e: 3 clicks (iOS 4's keyboard click)"};
	int k, ok = 0;
	out("buzz: gpuprobe %s: the buzzer and the speaker", VERSION);
	for (k = 1; k <= 6; k++) {
		pid_t c;
		int st = 0, w;
		pid_t r = 0;
		char n[4];
		sleep(1);
		out("%s", what[k]);
		snprintf(n, sizeof n, "%d", k);
		if ((c = fork()) < 0) { out("   can't start it"); continue; }
		if (!c) { const char *a[] = {self, "buzz-step", n, NULL}; alarm(10); execv(self, (char *const *)a); _exit(127); }
		for (w = 0; w < BUZZ_WAIT && (r = waitpid(c, &st, WNOHANG)) == 0; w++) usleep(100000);
		if (!r) { kill(c, SIGKILL), (void)waitpid(c, &st, 0); out("   stuck: stopped after %d s", BUZZ_WAIT / 10); continue; }
		if (r < 0) { out("   lost it"); continue; }
		if (WIFSIGNALED(st)) out("   crashed (signal %d)", WTERMSIG(st));
		else if (WEXITSTATUS(st) == 0) ok++;
		sleep(1);
	}
	out("%d of 6 ran.", ok);
	out("Tell the chat: 1 felt? 2 short? 3 short? 5 beeps? 6 clicks? And the app's own 3 clicks at the start?");
	return ok ? 0 : 1;
}

int main(int argc, char **argv) {
	pthread_mutexattr_t ma;
	void *objc, *io, *fdn;
	obj_t pool = NULL, ctx, ec;
	int api;
	uint32_t i, n;
	Dl_info di;
	swap_mode = argc > 1 && !strcmp(argv[1], "swap");
	alarm(swap_mode ? 8 : 25); /* ios3_boot stops it after 20 s anyway (10 s at go) */
	pthread_mutexattr_init(&ma);
	pthread_mutexattr_settype(&ma, PTHREAD_MUTEX_RECURSIVE);
	pthread_mutex_init(&mx, &ma);
	if (dladdr((const void *)main, &di)) self_hdr = (const struct mach_header *)di.dli_fbase;
	io = dlopen("/System/Library/Frameworks/IOKit.framework/IOKit", RTLD_NOW);
	if (argc > 1 && !strcmp(argv[1], "buzz")) return alarm(90), buzz(argv[0]); /* (0.1.175; 0.1.176: each test on its own) */
	if (argc > 2 && !strcmp(argv[1], "buzz-step")) return buzz_step(atoi(argv[2]));
	if (argc > 3 && !strcmp(argv[1], "show")) { /* (0.1.146) */
		int t = atoi(argv[3]);
		if (t < 0 || t > 3600) t = 0;
		alarm(t ? (unsigned)t + 10 : 0); /* (0.1.147: 0: till the phone restarts) */
		return show(argv[2], t, io, argc > 4 ? argv[4] : NULL, argc > 5 && !strcmp(argv[5], "calm"));
	}
	if (argc > 2 && !strcmp(argv[1], "pace")) return alarm(0), pace_keep(argv[0], argv[2]); /* (0.1.164) */
	if (argc > 3 && !strcmp(argv[1], "pace-do")) return alarm(0), pace_do(argv[2], atoi(argv[3]));
	if (swap_mode) { /* (0.1.33) ios3_boot go: the screen and its swap only, for the helper */
		out("gpuprobe %s swap: iOS 4's own swap, held back (iOS 4's screen doesn't change)", VERSION);
		get_class = io ? (kern_return_t(*)(mach_port_t, char *))dlsym(io, "IOObjectGetClass") : NULL;
		if (!io || !get_class) {
			const char *e = dlerror();
			out("can't load IOKit: %s", e ? e : "?");
			return 1;
		}
		_dyld_register_func_for_add_image(add_image);
		screen_once();
		light_once(io); /* (0.1.34) */
		out("done");
		return 0;
	}
	if (argc > 1 && !strcmp(argv[1], "gputest")) { /* (0.1.35) while iOS 3 runs: nothing written word by word */
		alarm(20);
		out("gt gpuprobe %s gputest: iOS 4's graphics chip while iOS 3 runs (nothing on the screen)", VERSION);
		objc = dlopen("/usr/lib/libobjc.A.dylib", RTLD_NOW);
		fdn = dlopen("/System/Library/Frameworks/Foundation.framework/Foundation", RTLD_NOW);
		gl = dlopen("/System/Library/Frameworks/OpenGLES.framework/OpenGLES", RTLD_NOW);
		if (!objc || !fdn || !gl || !(cls_ = (obj_t(*)(const char *))dlsym(objc, "objc_getClass")) ||
		    !(sel_ = (void *(*)(const char *))dlsym(objc, "sel_registerName")) || !(send_ = dlsym(objc, "objc_msgSend"))) {
			const char *e = dlerror();
			out("gt can't load the Objective-C runtime, Foundation or OpenGL ES: %s", e ? e : "?");
			return 1;
		}
		if (cls_("NSAutoreleasePool")) pool = send0(send0(cls_("NSAutoreleasePool"), "alloc"), "init");
		i = (uint32_t)(argc > 2 && !strcmp(argv[2], "drawable") ? gt_drawable(objc) : gputest(objc));
		if (pool) (void)send0(pool, "release");
		return (int)i;
	}
	out("gpuprobe %s: iOS 4's own OpenGL ES, started once (nothing on the screen)", VERSION);
	objc = dlopen("/usr/lib/libobjc.A.dylib", RTLD_NOW);
	fdn = dlopen("/System/Library/Frameworks/Foundation.framework/Foundation", RTLD_NOW);
	gl = dlopen("/System/Library/Frameworks/OpenGLES.framework/OpenGLES", RTLD_NOW);
	get_class = io ? (kern_return_t(*)(mach_port_t, char *))dlsym(io, "IOObjectGetClass") : NULL;
	if (!io || !objc || !fdn || !gl || !get_class || !(cls_ = (obj_t(*)(const char *))dlsym(objc, "objc_getClass")) ||
	    !(sel_ = (void *(*)(const char *))dlsym(objc, "sel_registerName")) || !(send_ = dlsym(objc, "objc_msgSend"))) {
		const char *e = dlerror();
		out("can't load IOKit, the Objective-C runtime, Foundation or OpenGL ES: %s", e ? e : "?");
		return 1;
	}
	_dyld_register_func_for_add_image(add_image); /* every library there now, and each one loaded later */
	out("mach_msg's pointers set by hand: %d in %d libraries (IOKit's: %s)", n_set, n_libs, iokit_set ? "yes" : "no");
	if (cls_("NSAutoreleasePool")) pool = send0(send0(cls_("NSAutoreleasePool"), "alloc"), "init");
	if (!(ec = cls_("EAGLContext"))) {
		out("EAGLContext: not there");
		return 1;
	}
	for (api = 1; api <= 2; api++) {
		out("-- OpenGL ES %d --", api);
		ctx = send_u(send0(ec, "alloc"), "initWithAPI:", (unsigned)api);
		if (!ctx) {
			out("no context");
			continue;
		}
		if (!send_o(ec, "setCurrentContext:", ctx)) out("setCurrentContext: no");
		else {
			names(api);
			limits(api);
			if (api == 2) clear_once(16, 16), clear_once(32, 8); /* (0.1.69: 32x8 too: its corners' numbers, for the helper) */
			(void)send_o(ec, "setCurrentContext:", NULL);
		}
		(void)send0(ctx, "release");
	}
	out("-- the graphics libraries it used --");
	for (i = 0, n = _dyld_image_count(); i < n; i++) {
		const char *p = _dyld_get_image_name(i);
		if (p && (strstr(p, "/System/Library/Extensions/") || strstr(p, "OpenGLES.framework") || strstr(p, "IOSurface") ||
		          strstr(p, "GLEngine") || strstr(p, "libGL") || strstr(p, "libGFX")))
			out("%s", p);
	}
	surface_once(); /* (0.1.32: last, so the report can show it on its own) */
	screen_once();  /* (after it: the report shows it on its own too) */
	light_once(io); /* (0.1.34: in the screen's part of the report) */
	if (pool) (void)send0(pool, "release");
	out("mach_msg's pointers set by hand in the end: %d in %d libraries; lines: %d%s", n_set, n_libs, lines,
	    lines >= MAX_LINES ? " (the most there can be: some left out)" : "");
	out("done");
	return 0;
}
