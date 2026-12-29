/* interrupts: a counter that goes on while an interrupt comes in at every place; nothing may be lost */
#include "../arm7.h"
#include "../fast.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
static arm7_t s; static uint8_t *m;
static uint32_t in(arm7_t *c, uint32_t a, int z) { (void)c, (void)a, (void)z; return 0; }
static void out(arm7_t *c, uint32_t a, uint32_t v, int z) { (void)v, (void)z; if (a == 0xf0000000u) c->irq = 0; if (a == 0xf0000004u) c->firq = 0; }
int main(void) {
	/* 18: irq  1c: fiq  40: add r0,#1 / adds r1,r1,r0 / b 40    80: irq: push r0,r12,lr.. add [0x200] ; ack ; pop ; subs pc,lr,#4 */
	static const uint32_t irq[] = {0xe92d5001, 0xe3a0cc02, 0xe59c0000, 0xe2900001, 0xe58c0000, 0xe3a0c20f, 0xe58c0000, 0xe8bd5001, 0xe25ef004},
		fiq[] = {0xe3a08c02, 0xe5989004, 0xe2899001, 0xe5889004, 0xe3a0820f, 0xe5889004, 0xe25ef004}, loop[] = {0xe2800001, 0xe0911000, 0xe2a22000, 0xeafffffb};
	uint32_t j, x, want0 = 0; uint64_t w = 0; int i, n = 0, k = 0;
	m = valloc(65536), memset(m, 0, 65536); if (getenv("FAST") && !fast_on(atoi(getenv("FAST")), m, 65536)) return 3;
	memcpy(m + 0x18, (uint32_t[]){0xea000018}, 4), memcpy(m + 0x1c, (uint32_t[]){0xea000037}, 4), memcpy(m + 0x80, irq, sizeof irq), memcpy(m + 0x100, fiq, sizeof fiq), memcpy(m + 0x40, loop, sizeof loop);
	arm7_reset(&s), s.in = in, s.out = out, arm7_map(&s, 0, 65536, m, 1);
	s.bank[2][0] = 0x8000, s.mode = 31, s.i = s.f = 0, s.r[15] = 0x40;
	for (i = 0; i < 200000; i++) { if (i % 37 == 5) s.irq = 1, n++; if (i % 101 == 7) s.firq = 1, k++; fast_run(&s, 1 + i % 3); }
	s.i = s.f = 1; while (s.mode != 31 || s.r[15] != 0x40) arm7_run(&s, 1);
	for (j = 1; j <= s.r[0]; j++) w += j;
	want0 = (uint32_t)w; memcpy(&x, m + 0x200, 4); memcpy(&j, m + 0x204, 4);
	printf("irq: sum %s, irqs %u of %d, fiqs %u of %d, loops %u\n", s.r[1] == want0 && s.r[2] == (uint32_t)(w >> 32) ? "right" : "WRONG", x, n, j, k, s.r[0]);
	return 0;
}
