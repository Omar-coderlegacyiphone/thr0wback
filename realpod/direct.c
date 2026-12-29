/* "realpod direct": can the iPod's kind of code run straight on this phone's chip, as iOS 3's programs do? Small tests with
 * code of our own (nothing of Apple's), each in a program of its own: if iOS 4 stops one, the others still run. */
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <unistd.h>
#include "direct.h"
#ifndef MAP_ANON
#define MAP_ANON MAP_ANONYMOUS
#endif
#if !defined __arm__
void pod_direct(void) { printf("direct: only on an ARM chip\n"); }
#else
#ifdef __APPLE__
#include <sys/ucontext.h>
#define REG(u, n) ((uint32_t *)&((ucontext_t *)(u))->uc_mcontext->__ss)[n]
extern void sys_icache_invalidate(void *, size_t);
#define FLUSH(p, n) sys_icache_invalidate(p, n)
#else
#include <ucontext.h>
#define REG(u, n) ((uint32_t *)&((ucontext_t *)(u))->uc_mcontext.arm_r0)[n]
#define FLUSH(p, n) __builtin___clear_cache((char *)(p), (char *)(p) + (n))
#endif
#define RAM 0x10000000u /* where the iPod's memory is */
static volatile uint32_t asked, faults;
static void on_fault(int s, siginfo_t *si, void *u) { /* it asked for a part the phone doesn't have: answered here */
	uint32_t a = (uint32_t)(uintptr_t)si->si_addr;
	if ((a & 0xf0000000u) != 0x60000000u && (a & 0xf0000000u) != 0x70000000u && (a & 0xf0000000u) != 0xc0000000u) { signal(s, SIG_DFL); return; }
	asked = a, faults++; REG(u, 0) = 0x55, REG(u, 15) += 4;
}
static uint32_t us(void) { struct timeval t; gettimeofday(&t, NULL); return (uint32_t)t.tv_sec * 1000000u + (uint32_t)t.tv_usec; }
typedef uint32_t (*code_t)(uint32_t, uint32_t);
static uint32_t *ram(const uint32_t *c, size_t n, int both) {
	uint32_t *p = mmap((void *)(uintptr_t)RAM, 0x100000, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON | MAP_FIXED, -1, 0);
	if (p == MAP_FAILED) { printf("no memory at %x\n", RAM); return NULL; }
	memcpy(p, c, n);
	if (mprotect(p, 0x100000, PROT_READ | PROT_EXEC | (both ? PROT_WRITE : 0))) { printf("it may not be code\n"); return NULL; }
	FLUSH(p, n);
	return p;
}
static void t_run(int both) {
	static const uint32_t c[] = {0xe2500001, 0xe2811003, 0x1afffffc, 0xe1a00001, 0xe12fff1e}; /* 1: subs r0,#1; add r1,#3; bne 1b; mov r0,r1; bx lr */
	uint32_t *p = ram(c, sizeof c, both), a, r; if (!p) return;
	a = us(); r = ((code_t)(uintptr_t)p)(20000000, 5); a = us() - a;
	printf("%s; 60 million steps in %u ms\n", r == 60000005u ? "right" : "WRONG", (unsigned)a / 1000);
	if (both) { p[4 + 1] = 0; printf("  and it can still be written\n"); }
}
static void t_parts(void) {
	static const uint32_t c[] = {0xe5900000, 0xe12fff1e}; /* ldr r0,[r0]; bx lr */
	static const uint32_t at[] = {0x60000000, 0x60005010, 0x70003000, 0xc0000000};
	uint32_t *p = ram(c, sizeof c, 0), a, i, ok = 0; struct sigaction s; if (!p) return;
	memset(&s, 0, sizeof s); s.sa_sigaction = on_fault, s.sa_flags = SA_SIGINFO; sigaction(SIGSEGV, &s, NULL), sigaction(SIGBUS, &s, NULL);
	for (i = 0; i < 4; i++) { asked = 0; ok += ((code_t)(uintptr_t)p)(at[i], 0) == 0x55 && asked == at[i]; }
	a = us(); for (i = 0; i < 2000; i++) (void)((code_t)(uintptr_t)p)(0x60005010, 0);
	a = us() - a; printf("%u of 4 answered; 2000 asks in %u ms\n", (unsigned)ok, (unsigned)a / 1000);
}
static void t_fast(void) { /* the iPod's fast memory: iOS 4 keeps a page of its own there */
	void *p = mmap((void *)0x40000000, 0x18000, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0); /* (asked, not forced) */
	printf("%s\n", p == (void *)0x40000000 ? "free" : "taken: its code has to be sent to another place");
}
static void t_boss(void) { /* a boss's order (irqs off), as a normal program: is it an error, or is nothing done? */
	static const uint32_t c[] = {0xe321f0d3, 0xe10f0000, 0xe12fff1e}; /* msr cpsr_c,#0xd3; mrs r0,cpsr; bx lr */
	uint32_t *p = ram(c, sizeof c, 0), r; if (!p) return;
	r = ((code_t)(uintptr_t)p)(0, 0); printf("nothing done (mode %x): its code has to be changed there\n", (unsigned)(r & 0xff));
}
static void one(const char *name, int k) {
	int st = 0; pid_t c; printf("direct %d, %s: ", k, name); fflush(stdout);
	if ((c = fork()) < 0) { printf("can't start\n"); return; }
	if (!c) { alarm(10); if (k == 1) t_run(0); else if (k == 2) t_run(1); else if (k == 3) t_parts(); else if (k == 4) t_fast(); else t_boss(); fflush(stdout); _exit(0); }
	while (waitpid(c, &st, 0) < 0) ;
	if (WIFSIGNALED(st)) printf("STOPPED by signal %d\n", WTERMSIG(st));
}
void pod_direct(void) {
	one("its kind of code on the chip", 1), one("code that can change itself", 2), one("parts the phone doesn't have", 3), one("the iPod's fast memory", 4), one("a boss's order", 5);
}
#endif
