/* runs on the pretend chip and on QEMU: the answers must be the same. Results through system calls (Linux's write and exit) */
typedef unsigned int u32; typedef unsigned long long u64; typedef unsigned char u8;
static long sys(long n, long a, long b, long c) { register long r7 __asm__("r7") = n, r0 __asm__("r0") = a, r1 __asm__("r1") = b, r2 __asm__("r2") = c; __asm__ volatile("svc 0" : "+r"(r0) : "r"(r7), "r"(r1), "r"(r2) : "memory"); return r0; }
__attribute__((target("arm"))) static long sysa(long n, long a, long b, long c) { return sys(n, a, b, c); }
static void say(const char *n, u32 v) { char b[64]; int k = 0, i; while (*n) b[k++] = *n++; b[k++] = ' '; for (i = 28; i >= 0; i -= 4) b[k++] = "0123456789abcdef"[v >> i & 15]; b[k++] = '\n'; sysa(4, 1, (long)b, k); }
void *memset(void *d, int c, unsigned n) { u8 *p = d; while (n--) *p++ = (u8)c; return d; }
void *memcpy(void *d, const void *s, unsigned n) { u8 *p = d; const u8 *q = s; while (n--) *p++ = *q++; return d; }
static u32 seed = 1; static u32 rnd(void) { seed ^= seed << 13, seed ^= seed >> 17, seed ^= seed << 5; return seed; }
static u32 hsh = 2166136261u; static void mixin(u32 v) { hsh = (hsh ^ v) * 16777619u; hsh ^= hsh >> 15; }
__attribute__((target("arm"), noinline, used)) void note_a(const u32 *r, u32 cpsr) { int i; for (i = 0; i < 8; i++) mixin(r[i]); mixin(cpsr >> 28); }
void rnd_arm(u32 *m, u32 x); void rnd_thumb(u32 *m, u32 x);
static u32 mem[4096] __attribute__((aligned(8))); static int a[4096];
static void sort(int *v, int l, int r) { int i = l, j = r, p = v[(l + r) / 2], t; while (i <= j) { while (v[i] < p) i++; while (v[j] > p) j--; if (i <= j) t = v[i], v[i++] = v[j], v[j--] = t; } if (l < j) sort(v, l, j); if (i < r) sort(v, i, r); }
static u32 crc(const u8 *p, int n) { u32 c = ~0u; int k; while (n--) { c ^= *p++; for (k = 0; k < 8; k++) c = c >> 1 ^ (0xedb88320u & (0u - (c & 1))); } return ~c; }
int main_(int bench) {
	int i, j; u32 s = 0; u64 q = 1; double d = 1; float f = 0;
	if (!bench) for (i = 0; i < 60; i++) { for (j = 0; j < 64; j++) mem[j] = i % 7 == 0 ? (j % 3 ? 0u - (u32)(j & 1) : 0x80000000u) : rnd(); rnd_arm(mem, 0); for (j = 0; j < 32; j++) mixin(mem[j]); if (i % 20 == 19) say("arm  ", hsh); rnd_thumb(mem, 0); for (j = 0; j < 32; j++) mixin(mem[j]); if (i % 20 == 19) say("thumb", hsh); }
	for (j = 0; j < (bench ? 40 : 1); j++) {
		for (i = 0; i < 4096; i++) a[i] = (int)rnd(), mem[i] = (u32)a[i];
		sort(a, 0, 4095); for (i = 1; i < 4096; i++) s += a[i - 1] > a[i], s = s * 31 + (u32)a[i];
		s ^= crc((u8 *)mem, 16384);
		for (i = 1; i < 800; i++) s += rnd() / (u32)i + (u32)((int)rnd() % i), q = q * 6364136223846793005ull + (u32)i, s ^= (u32)(q >> 40), s += (u32)(q / (u32)(i * 7));
		for (i = 1; i < 300; i++) d += 1.0 / i / i, f += 1.0f / (float)i, s += (u32)(int)(d * 1000000) ^ (u32)(int)(f * 1000);
	}
	say("work ", s); return 0;
}
extern const int bench_;
__attribute__((used)) void go_(void) { main_(bench_); sysa(1, 0, 0, 0); for (;;) ; }
__attribute__((naked, target("arm"))) void _start(void) { __asm__("ldr r0,=go_\n mov lr,pc\n bx r0\n .ltorg"); }
