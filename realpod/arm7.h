/* A pretend ARM7TDMI, the chip in the old click wheel iPods (ARMv4T: ARM and Thumb code). Our own code. */
#ifndef ARM7_H
#define ARM7_H
#include <stdint.h>
#define PG 16 /* memory is mapped in pieces of 64 KB */
typedef struct arm7 {
	uint32_t r[16];             /* r[15]: the next instruction while running */
	uint32_t n, z, c, v;        /* n: bit 31 counts; z: zero means "equal"; c, v: 0 or 1 */
	uint32_t mode, i, f, t;     /* cpsr's other bits */
	uint32_t bank[6][2], fiq[5], usr[5], spsr[6];
	uint32_t irq, firq, halt;   /* the lines from outside */
	uint64_t count;
	/* for fast.c: the iPod's code on the real chip */
	int32_t left; uint32_t key, apsr, done, fl; void *slot, *next, *miss, *side, *res, *tab, *go; const uint8_t *mark; /* mark[its address / 256]: code is there */
	void (*touch)(struct arm7 *, uint8_t *at, uint32_t n); /* that was written to */
	int flush, who, brk;
	uint8_t *rd[1 << (32 - PG)], *wr[1 << (32 - PG)]; /* fast memory, or NULL: ask */
	uint32_t (*in)(struct arm7 *, uint32_t a, int size);
	void (*out)(struct arm7 *, uint32_t a, uint32_t v, int size);
	void *user;
	const uint32_t *vec;        /* where the eight exceptions go, or NULL: 0x00..0x1c */
	const char *bad; uint32_t bad_pc, bad_op;
	uint8_t *seen, *seen_mem; uint32_t seen_n; /* look.c: which of its steps were ever done (a bit for each 4 bytes of seen_mem), or NULL */
} arm7_t;
void arm7_reset(arm7_t *);
void arm7_map(arm7_t *, uint32_t at, uint32_t size, uint8_t *mem, int writable);
int arm7_run(arm7_t *, int steps); /* how many were done (fewer: halted) */
uint32_t arm7_cpsr(const arm7_t *);
#endif
