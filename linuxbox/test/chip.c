/* a RISC-V program that makes random programs, runs them, and prints sums of what they did. It runs on linuxbox's Linux and on QEMU: the same words must come out */
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>
static uint32_t s = 1; static uint32_t rnd(void) { s ^= s << 13, s ^= s >> 17, s ^= s << 5; return s; }
static uint32_t code[1024 * 4] __attribute__((aligned(4096))); static uint32_t mem[64]; static uint32_t regs[32];
static uint32_t odd(void) { static const uint32_t e[] = {0, 1, 0xffffffff, 0x80000000, 0x7fffffff, 2, 0xfffffffe, 31, 32, 0x8000, 0xffff, 0x10000, 0xff, 0x80}; uint32_t r = rnd(); return r & 1 ? e[(r >> 1) % 14] : rnd(); }
/* registers used: x5 to x15 values, x16 = mem; run: loads them from regs, does the code, stores them */
static int R(void) { return 5 + (int)(rnd() % 11); }
static uint32_t one(int kind, int i, int n) {
	static const uint8_t bf[6] = {0, 1, 4, 5, 6, 7}, lf[5] = {0, 1, 2, 4, 5}, am[9] = {0, 1, 4, 8, 12, 16, 20, 24, 28}; uint32_t f3 = rnd() & 7, rd = (uint32_t)(rnd() % 20 ? R() : 0) << 7, a = (uint32_t)R() << 15, b = (uint32_t)R() << 20, im; int o;
	switch (kind) {
	case 0: case 1: return 0x33 | rd | a | b | f3 << 12 | (rnd() & 1 ? 1u << 25 : (f3 == 0 || f3 == 5) && rnd() & 1 ? 32u << 25 : 0);
	case 2: case 3: im = rnd() & 0xfff; if (f3 == 1) im &= 31; if (f3 == 5) im = (im & 31) | (rnd() & 1) << 10; return 0x13 | rd | a | f3 << 12 | im << 20;
	case 4: return (rnd() & 1 ? 0x37 : 0x17 & 0x37) | rd | (rnd() & 0xfffff000); /* lui (auipc gives addresses: tried apart) */
	case 5: f3 = lf[rnd() % 5]; im = rnd() % 240; return 0x03 | rd | 16u << 15 | f3 << 12 | im << 20;
	case 6: f3 = rnd() % 3; im = rnd() % 240; return 0x23 | 16u << 15 | b | f3 << 12 | (im >> 5) << 25 | (im & 31) << 7;
	case 7: f3 = bf[rnd() % 6]; o = 4 * (1 + (int)(rnd() % (uint32_t)(n - i > 9 ? 9 : n - i))); return 0x63 | a | b | f3 << 12 | (uint32_t)(o & 0x1e) << 7 | (uint32_t)(o >> 5 & 63) << 25;
	case 8: o = 4 * (1 + (int)(rnd() % (uint32_t)(n - i > 9 ? 9 : n - i))); return 0x6f | (uint32_t)o << 20; /* (rd x0: an address) */
	case 9: return 0x2f | rd | b | 2u << 12 | 17u << 15 | (uint32_t)am[rnd() % 9] << 27;
	default: return 0x0f;
	}
}
static void go(void) { /* x31 is its own */
	__asm__ volatile(
		"mv x31,%0\n mv x30,%1\n mv x16,%2\n addi x17,x16,128\n sw ra,0(x31)\n"
		"lw x5,20(x31)\nlw x6,24(x31)\nlw x7,28(x31)\nlw x8,32(x31)\nlw x9,36(x31)\nlw x10,40(x31)\nlw x11,44(x31)\nlw x12,48(x31)\nlw x13,52(x31)\nlw x14,56(x31)\nlw x15,60(x31)\n"
		"jalr ra,0(x30)\n"
		"sw x5,20(x31)\nsw x6,24(x31)\nsw x7,28(x31)\nsw x8,32(x31)\nsw x9,36(x31)\nsw x10,40(x31)\nsw x11,44(x31)\nsw x12,48(x31)\nsw x13,52(x31)\nsw x14,56(x31)\nsw x15,60(x31)\nlw ra,0(x31)\n"
		: : "r"(regs), "r"(code), "r"(mem) : "x5", "x6", "x7", "x8", "x9", "x10", "x11", "x12", "x13", "x14", "x15", "x16", "x17", "x30", "x31", "memory");
}
static volatile int hit; static void on(int k) { hit = k; signal(k, on); }
static volatile sig_atomic_t got; static uint32_t *vol;
static void segv(int k, siginfo_t *i, void *u) { (void)k, (void)u; got = (int)((uintptr_t)i->si_addr & 4095) + 1; mprotect(vol, 4096, PROT_READ | PROT_WRITE); }
int main(int argc, char **argv) {
	uint32_t sum = 0; int t, i, n, runs = argc > 1 ? atoi(argv[1]) : 3000;
	mprotect(code, sizeof code, PROT_READ | PROT_WRITE | PROT_EXEC);
	for (t = 1; t <= runs; t++) {
		n = 8 + (int)(rnd() % 200);
		for (i = 0; i < n; i++) code[i] = one((int)(rnd() % 11), i, n);
		code[n] = 0x00008067; __asm__ volatile("fence.i");
		for (i = 5; i < 16; i++) regs[i] = odd();
		for (i = 0; i < 64; i++) mem[i] = odd();
		go();
		for (i = 5; i < 16; i++) sum = (sum << 5 | sum >> 27) * 31 + regs[i];
		for (i = 0; i < 64; i++) sum = (sum << 5 | sum >> 27) * 31 + mem[i];
		if (t % (runs / 6) == 0) printf("chip %d %08x\n", t, sum);
	}
	{ /* auipc, far jumps, lr/sc, odd addresses over a page's edge */
		uint32_t a, b, w = 5, r1, r2; unsigned char *p = mmap(NULL, 8192, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
		__asm__ volatile("1: auipc %0,0x12345\n auipc %1,0x12345\n" : "=r"(a), "=&r"(b)); printf("auipc %u\n", b - a);
		__asm__ volatile("lr.w %0,(%2)\n sc.w %1,%3,(%2)\n" : "=&r"(r1), "=&r"(r2) : "r"(&w), "r"(9) : "memory"); printf("lr/sc %u %u %u\n", r1, r2, w);
		__asm__ volatile("sc.w %0,%2,(%1)\n" : "=&r"(r2) : "r"(&w), "r"(11) : "memory"); printf("sc alone %u %u\n", !!r2, w);
		*(volatile uint32_t *)(void *)(p + 4094) = 0x11223344; printf("edge %02x %02x %02x %02x %x %x\n", p[4094], p[4095], p[4096], p[4097], *(volatile uint32_t *)(void *)(p + 4094), *(volatile uint16_t *)(void *)(p + 4095));
	}
	fflush(stdout);
	{ /* pages: written after a fork, taken away, given back; signals */
		struct sigaction sa; int st, fd[2]; uint32_t big = 0; static uint32_t arr[200000]; memset(&sa, 0, sizeof sa);
		for (i = 0; i < 200000; i++) arr[i] = (uint32_t)i;
		if (pipe(fd)) return 1;
		for (t = 0; t < 4; t++) if (!fork()) { uint32_t q = 0; for (i = 0; i < 200000; i += 7) arr[i] += (uint32_t)t; for (i = 0; i < 200000; i++) q = q * 33 + arr[i]; if (write(fd[1], &q, 4) != 4) _exit(1); _exit(t); }
		for (t = 0, n = 0; t < 4; t++) { uint32_t q; if (read(fd[0], &q, 4) == 4) big += q; wait(&st), n += WEXITSTATUS(st); }
		for (i = 0; i < 200000; i++) if (arr[i] != (uint32_t)i) return printf("fork BAD\n"), 1;
		printf("fork %08x %d\n", big, n);
		vol = mmap(NULL, 4096, PROT_READ, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0); sa.sa_sigaction = segv, sa.sa_flags = SA_SIGINFO; sigaction(SIGSEGV, &sa, NULL);
		*(volatile uint32_t *)(vol + 5) = 77; printf("page %d %u\n", (int)got, vol[5]);
		signal(SIGUSR1, on); raise(SIGUSR1); printf("signal %d\n", hit == SIGUSR1);
		if (!fork()) { __asm__ volatile(".word 0xffffffff"); _exit(0); } wait(&st); printf("bad word: signal %d\n", WIFSIGNALED(st) ? WTERMSIG(st) : 0);
		if (!fork()) { __asm__ volatile("csrr a0, sstatus" : : : "a0"); _exit(0); } wait(&st); printf("not allowed: signal %d\n", WIFSIGNALED(st) ? WTERMSIG(st) : 0);
		if (!fork()) { signal(SIGSEGV, SIG_DFL); *(volatile int *)8 = 1; _exit(0); } wait(&st); printf("nowhere: signal %d\n", WIFSIGNALED(st) ? WTERMSIG(st) : 0);
	}
	{ double x = 1; for (i = 1; i < 2000; i++) x += 1.0 / i / i; printf("soft float %.12f\n", x); }
	return 0;
}
