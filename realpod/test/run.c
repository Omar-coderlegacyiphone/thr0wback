#include "../arm7.h"
#include "../fast.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <elf.h>
static arm7_t s; static uint8_t *ram, *low, *st; static int done;
static uint32_t in(arm7_t *c, uint32_t a, int z) { (void)c; printf("BAD read %x %d pc %x\n", a, z, c->r[15]); exit(1); }
static void out(arm7_t *c, uint32_t a, uint32_t v, int z) {
	if (a != 0xf0000000u) { printf("BAD write %x %x %d pc %x\n", a, v, z, c->r[15]); exit(1); }
	if (v == 4) { uint32_t i; for (i = 0; i < c->r[2]; i++) putchar(c->rd[(c->r[1] + i) >> 16][(c->r[1] + i) & 65535]); } else done = 1, c->halt = 1;
}
int main(int n, char **v) {
	FILE *f = fopen(v[1], "rb"); static uint8_t e[8 << 20]; size_t l = fread(e, 1, sizeof e, f); Elf32_Ehdr *h = (void *)e; int i; double t;
	static const uint32_t vec[] = {0xeafffffe, 0xeafffffe, 0xea000004, 0xeafffffe, 0xeafffffe, 0xeafffffe, 0xeafffffe, 0xeafffffe, 0xe92d1000, 0xe3a0c20f, 0xe58c7000, 0xe8bd1000, 0xe1b0f00e};
	(void)n, (void)l; low = valloc((16 << 20) + 131072), memset(low, 0, (16 << 20) + 131072), st = low + 65536, ram = st + 65536; if (getenv("FAST") && !fast_on(atoi(getenv("FAST")), low, (16 << 20) + 131072)) return 3; arm7_reset(&s), s.in = in, s.out = out;
	memcpy(low, vec, sizeof vec), arm7_map(&s, 0, 65536, low, 1), arm7_map(&s, 0x10000, 16 << 20, ram, 1), arm7_map(&s, 0x7fff0000, 65536, st, 1);
	for (i = 0; i < h->e_phnum; i++) { Elf32_Phdr *p = (void *)(e + h->e_phoff + i * h->e_phentsize); if (p->p_type == PT_LOAD) memcpy(ram + p->p_vaddr - 0x10000, e + p->p_offset, p->p_filesz); }
	s.r[13] = 0x7fff1000, s.bank[0][0] = 0x7ffff000, s.bank[0][1] = 0; s.mode = 16; { uint32_t x = s.r[13]; s.r[13] = 0x7ffff000; s.bank[3][0] = x; }
	s.r[15] = h->e_entry; t = (double)clock();
	while (!done && !s.bad) fast_run(&s, 100000);
	t = ((double)clock() - t) / CLOCKS_PER_SEC;
	if (s.bad) printf("BAD %s %x at %x\n", s.bad, s.bad_op, s.bad_pc);
	fprintf(stderr, "%s: %.1f million instructions, %.2f s: %.0f million a second\n", v[1], (double)s.count / 1e6, t, (double)s.count / 1e6 / t);
	{ char b[300]; fast_say(b, 300); fprintf(stderr, "  %s\n", b); }
	return !!s.bad;
}
