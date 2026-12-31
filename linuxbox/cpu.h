/* linuxbox: a pretend computer that runs a real Linux, on iOS 4's kernel. The chip (rv32ima, supervisor and user), its
 * memory and its parts. Written from the RISC-V manuals; our own code. */
#ifndef CPU_H
#define CPU_H
#include <stdint.h>
#include <stddef.h>
#define RAM_AT 0x80000000u
#define RAM_SIZE (64u << 20)
#define TLBN 256
#define ITLBN 64
#define SLOTS 512 /* pages of code kept ready */
typedef struct { const void *h; int32_t imm; union { struct { uint8_t rs1, rs2; } r; uint16_t at; } u; uint8_t rd, f; } op_t;
typedef struct { uint32_t tag; uintptr_t add; } tlbe_t;
typedef struct { uint32_t tag; op_t *ops; } itlbe_t;
typedef struct { uint32_t page, gen; uint8_t *mem; op_t ops[1025]; } slot_t;
typedef struct { uint16_t in[1024]; unsigned a, b; uint8_t ier, lcr, mcr, scr, dll, dlm, brk; int thri; void (*out)(uint8_t); } uart_t;
typedef struct { int fd, ro; uint64_t size; uint32_t fsel, dsel, drv[2], status, isr, num, ready, desc, avail, used; uint16_t last; uint32_t reads, writes; } blk_t;
typedef struct cpu {
	uint32_t x[33], pc; /* x[32]: what's written to x0 */
	int priv;           /* 0 user, 1 supervisor */
	uint32_t sstatus, sie, sip, stvec, sscratch, sepc, scause, stval, satp, scounteren, senvcfg;
	uint32_t resv; int has_resv;
	int fault; uint32_t cause, tval; /* what the slow ways found */
	int mode;           /* 0 user, 1 supervisor, 2 supervisor that may touch the user's pages */
	struct { tlbe_t r[TLBN], w[TLBN]; itlbe_t x[ITLBN]; } tlb[3];
	uint32_t gen;
	slot_t *slot;
	uint8_t *ram;
	uint64_t due;       /* its timer */
	uint64_t steps;     /* (only counted with COUNT) */
	uint64_t jumps;
	int wfi, off;       /* off: 1 switched off, 2 it wants to start again */
	uint64_t (*now)(void); /* microseconds */
	/* its parts */
	uart_t uart[2];     /* the text; the finger and the keys (the desktop) */
	struct { uint32_t prio[32], en[2], thr[2], busy, level; } plic;
	blk_t blk[2];       /* your files; the desktop (only to read) */
	struct { int on, keys, mouse, top, end, x0, x1, click; } glass; /* the desktop: is it on, its keyboard, how the finger works, the window that's typed in, the columns that changed */
	uint32_t rtc_hi; int64_t epoch_us;
} cpu_t;
int cpu_new(cpu_t *c, uint64_t (*now)(void), void (*out)(uint8_t), int disk, uint64_t disk_size, int disk2, uint64_t disk2_size); /* 0: fine; disk2: -1, or one that's only read */
void cpu_free(cpu_t *c);
const char *cpu_load(cpu_t *c, const char *kernel, const char *initrd, const char *dtb); /* NULL: fine */
void cpu_run(cpu_t *c, int jumps);  /* a while: till so many jumps, or it waits (c->wfi), or it's off */
void cpu_key(cpu_t *c, int ch);     /* a byte typed; -1: a break */
int cpu_keys_left(cpu_t *c);        /* typed, and not read yet */
int cpu_rec(cpu_t *c, const uint8_t rec[6]); /* for the desktop: a finger or a key (glass.h); 1: full */
int cpu_recs_left(cpu_t *c);
#define PIC_AT 0x3e00000u /* the desktop's picture, in ram */
/* dev.c */
uint32_t dev_read(cpu_t *c, uint32_t pa, int n);
void dev_write(cpu_t *c, uint32_t pa, uint32_t v, int n);
void dev_lines(cpu_t *c);
#endif
