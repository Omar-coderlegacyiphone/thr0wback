/* linuxbox's chip: RISC-V, 32 bits, "ima", supervisor and user (what sits under a supervisor is done here, by sbi()).
 * Each page of code is turned into a list of small steps once, and kept until the program says its code changed (fence.i). */
#include "cpu.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define S_SIE 2u
#define S_SPIE 32u
#define S_SPP 256u
#define S_SUM (1u << 18)
#define S_MXR (1u << 19)
#define S_ALL (S_SIE | S_SPIE | S_SPP | S_SUM | S_MXR)
#define T_IALIGN 0
#define T_IACC 1
#define T_ILL 2
#define T_BRK 3
#define T_LACC 5
#define T_SACC 7
#define T_ECALL 8
#define NOTAG 1u
#define INRAM(pa, n) ((pa) - RAM_AT <= RAM_SIZE - (n))

static void flush_all(cpu_t *c) {
	int m, i;
	for (m = 0; m < 3; m++) {
		for (i = 0; i < TLBN; i++) c->tlb[m].r[i].tag = c->tlb[m].w[i].tag = NOTAG;
		for (i = 0; i < ITLBN; i++) c->tlb[m].x[i].tag = NOTAG;
	}
}
static void flush_code(cpu_t *c) { int m, i; for (m = 0; m < 3; m++) for (i = 0; i < ITLBN; i++) c->tlb[m].x[i].tag = NOTAG; }
static void flush_one(cpu_t *c, uint32_t va) {
	int m; for (m = 0; m < 3; m++) c->tlb[m].r[(va >> 12) % TLBN].tag = c->tlb[m].w[(va >> 12) % TLBN].tag = NOTAG, c->tlb[m].x[(va >> 12) % ITLBN].tag = NOTAG;
}
static void set_mode(cpu_t *c) { c->mode = !c->priv ? 0 : c->sstatus & S_SUM ? 2 : 1; }

/* where is this address? acc: 0 read, 1 write, 2 run. 0: fine, or what went wrong (its cause) */
static int walk(cpu_t *c, uint32_t va, int acc, uint32_t *pa) {
	static const int pf[3] = {13, 15, 12};
	uint32_t a, pte = 0, at = 0; int l;
	if (!(c->satp >> 31)) { *pa = va; return 0; }
	a = (c->satp & 0xfffff) << 12;
	for (l = 1; l >= 0; l--) {
		at = a + (l ? va >> 22 : (va >> 12) & 1023) * 4;
		if (!INRAM(at, 4)) return acc == 2 ? T_IACC : acc ? T_SACC : T_LACC;
		memcpy(&pte, c->ram + (at - RAM_AT), 4);
		if (!(pte & 1) || (pte & 6) == 4) return pf[acc];
		if (pte & 10) break;
		a = (pte >> 10 & 0xfffff) << 12;
	}
	if (l < 0) return pf[acc];
	if (acc == 2 ? !(pte & 8) : acc ? !(pte & 4) : !(pte & 2 || (c->sstatus & S_MXR && pte & 8))) return pf[acc];
	if (c->mode == 0 ? !(pte & 16) : pte & 16 && (acc == 2 || c->mode != 2)) return pf[acc];
	if (l && pte >> 10 & 1023) return pf[acc];
	if ((pte & (acc == 1 ? 0xc0 : 0x40)) != (acc == 1 ? 0xc0u : 0x40u)) { pte |= acc == 1 ? 0xc0 : 0x40; memcpy(c->ram + (at - RAM_AT), &pte, 4); }
	*pa = l ? (pte >> 20 & 0x3ff) << 22 | (va & 0x3fffff) : (pte >> 10 & 0xfffff) << 12 | (va & 0xfff);
	return 0;
}
static uint32_t fail(cpu_t *c, int cause, uint32_t va) { c->fault = 1, c->cause = (uint32_t)cause, c->tval = va; return 0; }
static uint32_t ld_slow(cpu_t *c, uint32_t va, int n) {
	uint32_t pa, v = 0; int r, i;
	if (va & (uint32_t)(n - 1)) { for (i = 0; i < n; i++) { v |= ld_slow(c, va + (uint32_t)i, 1) << (8 * i); if (c->fault) return 0; } return v; }
	if ((r = walk(c, va, 0, &pa))) return fail(c, r, va);
	if (INRAM(pa, 4096) || INRAM(pa, (uint32_t)n)) {
		tlbe_t *t = &c->tlb[c->mode].r[(va >> 12) % TLBN];
		uint8_t *p = c->ram + (pa - RAM_AT);
		t->tag = va & ~4095u, t->add = (uintptr_t)p - va;
		if (n == 1) return *p;
		if (n == 2) return *(uint16_t *)(void *)p;
		return *(uint32_t *)(void *)p;
	}
	return dev_read(c, pa, n);
}
static void st_slow(cpu_t *c, uint32_t va, uint32_t v, int n) {
	uint32_t pa; int r, i;
	if (va & (uint32_t)(n - 1)) {
		uint32_t p2; /* (both pages first: nothing is written if one can't be) */
		if ((r = walk(c, va, 1, &pa))) { fail(c, r, va); return; }
		if ((r = walk(c, va + (uint32_t)n - 1, 1, &p2))) { fail(c, r, va + (uint32_t)n - 1); return; }
		for (i = 0; i < n; i++) st_slow(c, va + (uint32_t)i, v >> (8 * i) & 255, 1);
		return;
	}
	if ((r = walk(c, va, 1, &pa))) { fail(c, r, va); return; }
	if (INRAM(pa, (uint32_t)n)) {
		tlbe_t *t = &c->tlb[c->mode].w[(va >> 12) % TLBN];
		uint8_t *p = c->ram + (pa - RAM_AT);
		t->tag = va & ~4095u, t->add = (uintptr_t)p - va;
		if (n == 1) *p = (uint8_t)v; else if (n == 2) *(uint16_t *)(void *)p = (uint16_t)v; else *(uint32_t *)(void *)p = v;
		return;
	}
	dev_write(c, pa, v, n);
}
static uint32_t atomic(cpu_t *c, uint32_t va, uint32_t b, int f) { /* f: funct5; gives what goes to rd */
	uint32_t pa, a, r; uint32_t *p; int e;
	if (va & 3) return fail(c, f == 2 ? 4 : 6, va);
	if ((e = walk(c, va, f == 2 ? 0 : 1, &pa))) return fail(c, e, va);
	if (!INRAM(pa, 4)) return fail(c, f == 2 ? T_LACC : T_SACC, va);
	p = (uint32_t *)(void *)(c->ram + (pa - RAM_AT)); a = *p;
	switch (f) {
	case 2: c->has_resv = 1, c->resv = pa; return a;
	case 3: e = c->has_resv && c->resv == pa; c->has_resv = 0; if (e) *p = b; return !e;
	case 0: r = a + b; break;
	case 1: r = b; break;
	case 4: r = a ^ b; break;
	case 8: r = a | b; break;
	case 12: r = a & b; break;
	case 16: r = (int32_t)a < (int32_t)b ? a : b; break;
	case 20: r = (int32_t)a > (int32_t)b ? a : b; break;
	case 24: r = a < b ? a : b; break;
	default: r = a > b ? a : b; break;
	}
	*p = r;
	return a;
}

static void trap(cpu_t *c, uint32_t cause, uint32_t tval) {
	c->scause = cause, c->stval = tval, c->sepc = c->pc;
	c->sstatus = (c->sstatus & ~(S_SPIE | S_SPP | S_SIE)) | (c->sstatus & S_SIE ? S_SPIE : 0) | (c->priv ? S_SPP : 0);
	c->priv = 1; set_mode(c);
	c->pc = (c->stvec & ~3u) + (c->stvec & 1 && cause >> 31 ? 4 * (cause & 31) : 0);
}
static int irq(cpu_t *c) { /* one that's waiting and allowed: goes there */
	uint32_t p = c->sip & c->sie;
	if (!p || (c->priv && !(c->sstatus & S_SIE))) return 0;
	trap(c, 0x80000000u | (p & 512 ? 9 : p & 2 ? 1 : 5), 0);
	return 1;
}
static void clock_look(cpu_t *c) { if (c->due != ~0ull && c->now() >= c->due) c->sip |= 32; }

/* what a real board's start software does for a supervisor */
static void sbi(cpu_t *c) {
	uint32_t e = c->x[17], f = c->x[16], *a = c->x + 10; int32_t err = 0; uint32_t v = 0;
	switch (e) {
	case 0: c->due = a[0] | (uint64_t)a[1] << 32; c->sip &= ~32u; clock_look(c); a[0] = 0; return;
	case 1: c->uart[0].out((uint8_t)a[0]); a[0] = 0; return;
	case 2: a[0] = ~0u; return;
	case 8: c->off = 1; return;
	case 0x10:
		if (f == 0) v = 1u << 24; else if (f == 1) v = 0x54; else if (f == 2) v = 1;
		else if (f == 3) v = a[0] == 0x10 || a[0] == 0x54494d45 || a[0] == 0x53525354 || a[0] < 2 || a[0] == 8;
		else if (f > 6) err = -2;
		break;
	case 0x54494d45: if (f) err = -2; else c->due = a[0] | (uint64_t)a[1] << 32, c->sip &= ~32u, clock_look(c); break;
	case 0x53525354: if (f) err = -2; else c->off = a[0] ? 2 : 1; break;
	default: err = -2;
	}
	a[0] = (uint32_t)err, a[1] = v;
}
static int csr_get(cpu_t *c, uint32_t n, uint32_t *v) { /* 0: there is no such one here */
	switch (n) {
	case 0xc00: case 0xc02: *v = (uint32_t)(c->jumps * 5); break;
	case 0xc80: case 0xc82: *v = (uint32_t)((c->jumps * 5) >> 32); break;
	case 0xc01: *v = (uint32_t)c->now(); break;
	case 0xc81: *v = (uint32_t)(c->now() >> 32); break;
	case 0x100: *v = c->sstatus; break;
	case 0x104: *v = c->sie; break;
	case 0x105: *v = c->stvec; break;
	case 0x106: *v = c->scounteren; break;
	case 0x10a: *v = c->senvcfg; break;
	case 0x140: *v = c->sscratch; break;
	case 0x141: *v = c->sepc; break;
	case 0x142: *v = c->scause; break;
	case 0x143: *v = c->stval; break;
	case 0x144: *v = c->sip; break;
	case 0x180: *v = c->satp; break;
	default: return 0;
	}
	return 1;
}
static void csr_set(cpu_t *c, uint32_t n, uint32_t v) {
	uint32_t was;
	switch (n) {
	case 0x100: was = c->sstatus; c->sstatus = v & S_ALL; if ((was ^ v) & S_MXR) flush_all(c); set_mode(c); break;
	case 0x104: c->sie = v & 0x222; break;
	case 0x105: c->stvec = v & ~2u; break;
	case 0x106: c->scounteren = v; break;
	case 0x10a: c->senvcfg = v & 1; break;
	case 0x140: c->sscratch = v; break;
	case 0x141: c->sepc = v & ~3u; break;
	case 0x142: c->scause = v; break;
	case 0x143: c->stval = v; break;
	case 0x144: c->sip = (c->sip & ~2u) | (v & 2); break;
	case 0x180: c->satp = v & 0x803fffff; flush_all(c); break; /* (no ASIDs) */
	}
}

/* a page of code, as steps */
static const void *undone;
static op_t *page_of(cpu_t *c, uint32_t pa) {
	uint32_t pg = pa >> 12; slot_t *s = &c->slot[pg % SLOTS]; int i;
	if (s->page != pg || s->gen != c->gen) {
		if (s->page != pg) flush_code(c);
		s->page = pg, s->gen = c->gen, s->mem = c->ram + ((pg << 12) - RAM_AT);
		for (i = 0; i < 1024; i++) s->ops[i].h = undone;
	}
	return s->ops;
}

void cpu_run(cpu_t *c, int left) {
	/* the steps, in the order of the list below */
	enum { O_DEC, O_END, O_ILL, O_LUI, O_AUIPC, O_JAL, O_JALX, O_JALR, O_BEQ, O_BNE, O_BLT, O_BGE, O_BLTU, O_BGEU, O_BEQX, O_BNEX, O_BLTX, O_BGEX, O_BLTUX, O_BGEUX,
		O_LB, O_LH, O_LW, O_LBU, O_LHU, O_SB, O_SH, O_SW, O_ADDI, O_LI, O_MV, O_SLTI, O_SLTIU, O_XORI, O_ORI, O_ANDI, O_SLLI, O_SRLI, O_SRAI,
		O_ADD, O_SUB, O_SLL, O_SLT, O_SLTU, O_XOR, O_SRL, O_SRA, O_OR, O_AND, O_MUL, O_MULH, O_MULHSU, O_MULHU, O_DIV, O_DIVU, O_REM, O_REMU,
		O_NOP, O_FENCEI, O_AMO, O_CSR, O_ECALL, O_EBREAK, O_SRET, O_WFI, O_SFENCE };
	static const void *const go[] = {&&DEC, &&END, &&ILL, &&LUI, &&AUIPC, &&JAL, &&JALX, &&JALR, &&BEQ, &&BNE, &&BLT, &&BGE, &&BLTU, &&BGEU, &&BEQX, &&BNEX, &&BLTX, &&BGEX, &&BLTUX, &&BGEUX,
		&&LB, &&LH, &&LW, &&LBU, &&LHU, &&SB, &&SH, &&SW, &&ADDI, &&LI, &&MV, &&SLTI, &&SLTIU, &&XORI, &&ORI, &&ANDI, &&SLLI, &&SRLI, &&SRAI,
		&&ADD, &&SUB, &&SLL, &&SLT, &&SLTU, &&XOR, &&SRL, &&SRA, &&OR, &&AND, &&MUL, &&MULH, &&MULHSU, &&MULHU, &&DIV, &&DIVU, &&REM, &&REMU,
		&&NOP, &&FENCEI, &&AMO, &&CSR, &&ECALL, &&EBREAK, &&SRET, &&WFI, &&SFENCE};
	op_t *ip, *ops; uint32_t *const x = c->x; uint32_t pgva; tlbe_t *rt, *wt; int start = left;
	if (!c) return;
	if (!undone) { int i; undone = go[O_DEC]; for (i = 0; i < SLOTS; i++) c->slot[i].page = ~0u; }
	c->wfi = 0;
	clock_look(c), dev_lines(c), (void)irq(c);
#ifdef COUNT
#define TICK c->steps++;
#else
#define TICK
#endif
#define GO do { TICK goto *ip->h; } while (0)
#define NEXT do { ip++; GO; } while (0)
#define R1 x[ip->u.r.rs1]
#define R2 x[ip->u.r.rs2]
#define RD x[ip->rd]
#define PC (pgva + (uint32_t)(ip - ops) * 4)
	goto jump;
fault:
	c->fault = 0; trap(c, c->cause, c->tval);
jump: /* to c->pc */
	if (--left < 0) goto out;
	rt = c->tlb[c->mode].r, wt = c->tlb[c->mode].w;
	{
		itlbe_t *t = &c->tlb[c->mode].x[(c->pc >> 12) % ITLBN];
		if (t->tag != (c->pc & ~4095u)) {
			uint32_t pa; int r = walk(c, c->pc, 2, &pa);
			if (!r && !INRAM(pa, 4)) r = T_IACC;
			if (r) { c->fault = 1, c->cause = (uint32_t)r, c->tval = c->pc; goto fault; }
			ops = page_of(c, pa); ops[1024].h = go[O_END];
			t->tag = c->pc & ~4095u, t->ops = ops;
		} else ops = t->ops;
		pgva = c->pc & ~4095u; ip = ops + (c->pc >> 2 & 1023);
	}
	GO;
DEC: {
	uint32_t i, at = (uint32_t)(ip - ops), rd, f3, k; slot_t *s = (slot_t *)(void *)((char *)ops - offsetof(slot_t, ops)); int32_t im;
#ifdef COUNT
	c->steps--;
#endif
	memcpy(&i, s->mem + at * 4, 4);
	rd = i >> 7 & 31, f3 = i >> 12 & 7; im = (int32_t)i >> 20; k = O_ILL;
	ip->u.r.rs1 = i >> 15 & 31, ip->u.r.rs2 = i >> 20 & 31, ip->rd = rd ? rd : 32, ip->f = 0;
	switch (i & 127) {
	case 0x37: k = O_LUI, im = (int32_t)(i & 0xfffff000); break;
	case 0x17: k = O_AUIPC, im = (int32_t)(i & 0xfffff000), ip->u.at = (uint16_t)(at * 4); break;
	case 0x6f:
		im = (int32_t)((uint32_t)((int32_t)i >> 31) << 20 | (i & 0xff000) | (i >> 9 & 0x800) | (i >> 20 & 0x7fe)); ip->u.at = (uint16_t)(at * 4);
		if (im & 3) break;
		if ((uint32_t)((int32_t)at + im / 4) < 1024) k = O_JAL, im = im / 4 * (int32_t)sizeof(op_t); else k = O_JALX;
		break;
	case 0x67: if (!f3) k = O_JALR; break;
	case 0x63:
		im = (int32_t)((uint32_t)((int32_t)i >> 31) << 12 | (i << 4 & 0x800) | (i >> 20 & 0x7e0) | (i >> 7 & 0x1e));
		if (f3 == 2 || f3 == 3 || im & 3) break;
		k = O_BEQ + (f3 < 2 ? f3 : f3 - 2);
		if ((uint32_t)((int32_t)at + im / 4) < 1024) im = im / 4 * (int32_t)sizeof(op_t); else k += O_BEQX - O_BEQ;
		break;
	case 0x03: if (f3 < 3) k = O_LB + f3; else if (f3 == 4 || f3 == 5) k = O_LBU + f3 - 4; break;
	case 0x23: im = (int32_t)((uint32_t)((int32_t)i >> 25) << 5 | (i >> 7 & 31)); if (f3 < 3) k = O_SB + f3; break;
	case 0x13:
		if (f3 == 1) { if (!(i >> 25)) k = O_SLLI, im = i >> 20 & 31; }
		else if (f3 == 5) { if (!(i >> 25)) k = O_SRLI, im = i >> 20 & 31; else if (i >> 25 == 32) k = O_SRAI, im = i >> 20 & 31; }
		else if (!f3) k = !(i >> 15 & 31) ? O_LI : !im ? O_MV : O_ADDI;
		else k = f3 == 2 ? O_SLTI : f3 == 3 ? O_SLTIU : f3 == 4 ? O_XORI : f3 == 6 ? O_ORI : O_ANDI;
		if (!rd && k != O_ILL) k = O_NOP;
		break;
	case 0x33: {
		static const uint8_t b[8] = {O_ADD, O_SLL, O_SLT, O_SLTU, O_XOR, O_SRL, O_OR, O_AND};
		if (!(i >> 25)) k = b[f3]; else if (i >> 25 == 1) k = O_MUL + f3; else if (i >> 25 == 32) k = !f3 ? O_SUB : f3 == 5 ? O_SRA : O_ILL;
		break;
	}
	case 0x0f: k = f3 == 1 ? O_FENCEI : O_NOP; break;
	case 0x2f: { uint32_t f = i >> 27; if (f3 == 2 && (f < 5 || !(f & 3)) && !(f == 2 && i >> 20 & 31)) k = O_AMO, ip->f = (uint8_t)f; break; }
	case 0x73:
		if (f3 && f3 != 4) k = O_CSR, ip->f = (uint8_t)f3, im = (int32_t)(i >> 20);
		else if (i == 0x73) k = O_ECALL;
		else if (i == 0x100073) k = O_EBREAK;
		else if (i == 0x10200073) k = O_SRET;
		else if (i == 0x10500073) k = O_WFI;
		else if (i >> 25 == 9 && !f3 && !rd) k = O_SFENCE;
		break;
	}
	if (k == O_ILL) im = (int32_t)i;
	ip->imm = im, ip->h = go[k];
	GO;
}
END: c->pc = pgva + 4096; goto jump;
ILL: c->pc = PC; trap(c, T_ILL, (uint32_t)ip->imm); goto jump;
LUI: RD = (uint32_t)ip->imm; NEXT;
AUIPC: RD = pgva + ip->u.at + (uint32_t)ip->imm; NEXT;
JAL: RD = pgva + ip->u.at + 4; if (--left < 0) { c->pc = PC + (uint32_t)(ip->imm / (int32_t)sizeof(op_t) * 4); goto out; } ip = (op_t *)(void *)((char *)ip + ip->imm); GO;
JALX: c->pc = pgva + ip->u.at + (uint32_t)ip->imm; RD = pgva + ip->u.at + 4; goto jump;
JALR: {
	uint32_t t = (R1 + (uint32_t)ip->imm) & ~1u, n = PC + 4;
	if (t & 2) { c->pc = PC; trap(c, T_IALIGN, t); goto jump; }
	RD = n;
	if ((t & ~4095u) == pgva && --left >= 0) { ip = ops + (t >> 2 & 1023); GO; }
	c->pc = t; goto jump;
}
#define BR(N, C) N: if (C) { if (--left < 0) { c->pc = PC + (uint32_t)(ip->imm / (int32_t)sizeof(op_t) * 4); goto out; } ip = (op_t *)(void *)((char *)ip + ip->imm); GO; } NEXT; \
	N##X: if (C) { c->pc = PC + (uint32_t)ip->imm; goto jump; } NEXT;
	BR(BEQ, R1 == R2) BR(BNE, R1 != R2) BR(BLT, (int32_t)R1 < (int32_t)R2) BR(BGE, (int32_t)R1 >= (int32_t)R2) BR(BLTU, R1 < R2) BR(BGEU, R1 >= R2)
#define LD(N, T, S) N: { uint32_t a = R1 + (uint32_t)ip->imm; tlbe_t *t = &rt[(a >> 12) % TLBN]; \
	if ((a & (~4095u | (S - 1))) == t->tag) RD = (uint32_t)(int32_t)*(T *)(t->add + a); \
	else { uint32_t v = ld_slow(c, a, S); if (c->fault) { c->pc = PC; goto fault; } RD = (uint32_t)(int32_t)(T)v; } NEXT; }
	LD(LB, int8_t, 1) LD(LH, int16_t, 2) LD(LW, int32_t, 4) LD(LBU, uint8_t, 1) LD(LHU, uint16_t, 2)
#define ST(N, T, S) N: { uint32_t a = R1 + (uint32_t)ip->imm; tlbe_t *t = &wt[(a >> 12) % TLBN]; \
	if ((a & (~4095u | (S - 1))) == t->tag) *(T *)(t->add + a) = (T)R2; \
	else { st_slow(c, a, R2, S); if (c->fault) { c->pc = PC; goto fault; } } NEXT; }
	ST(SB, uint8_t, 1) ST(SH, uint16_t, 2) ST(SW, uint32_t, 4)
ADDI: RD = R1 + (uint32_t)ip->imm; NEXT;
LI: RD = (uint32_t)ip->imm; NEXT;
MV: RD = R1; NEXT;
SLTI: RD = (int32_t)R1 < ip->imm; NEXT;
SLTIU: RD = R1 < (uint32_t)ip->imm; NEXT;
XORI: RD = R1 ^ (uint32_t)ip->imm; NEXT;
ORI: RD = R1 | (uint32_t)ip->imm; NEXT;
ANDI: RD = R1 & (uint32_t)ip->imm; NEXT;
SLLI: RD = R1 << ip->imm; NEXT;
SRLI: RD = R1 >> ip->imm; NEXT;
SRAI: RD = (uint32_t)((int32_t)R1 >> ip->imm); NEXT;
ADD: RD = R1 + R2; NEXT;
SUB: RD = R1 - R2; NEXT;
SLL: RD = R1 << (R2 & 31); NEXT;
SLT: RD = (int32_t)R1 < (int32_t)R2; NEXT;
SLTU: RD = R1 < R2; NEXT;
XOR: RD = R1 ^ R2; NEXT;
SRL: RD = R1 >> (R2 & 31); NEXT;
SRA: RD = (uint32_t)((int32_t)R1 >> (R2 & 31)); NEXT;
OR: RD = R1 | R2; NEXT;
AND: RD = R1 & R2; NEXT;
MUL: RD = R1 * R2; NEXT;
MULH: RD = (uint32_t)(((int64_t)(int32_t)R1 * (int32_t)R2) >> 32); NEXT;
MULHSU: RD = (uint32_t)(((int64_t)(int32_t)R1 * (int64_t)R2) >> 32); NEXT;
MULHU: RD = (uint32_t)(((uint64_t)R1 * R2) >> 32); NEXT;
DIV: { uint32_t a = R1, b = R2; RD = !b ? ~0u : a == 0x80000000u && b == ~0u ? a : (uint32_t)((int32_t)a / (int32_t)b); NEXT; }
DIVU: { uint32_t a = R1, b = R2; RD = b ? a / b : ~0u; NEXT; }
REM: { uint32_t a = R1, b = R2; RD = !b ? a : a == 0x80000000u && b == ~0u ? 0 : (uint32_t)((int32_t)a % (int32_t)b); NEXT; }
REMU: { uint32_t a = R1, b = R2; RD = b ? a % b : a; NEXT; }
NOP: NEXT;
FENCEI: c->pc = PC + 4; c->gen++; flush_code(c); goto jump;
AMO: { uint32_t v = atomic(c, R1, R2, ip->f); if (c->fault) { c->pc = PC; goto fault; } RD = v; NEXT; }
CSR: {
	uint32_t n = (uint32_t)ip->imm, v = 0, s = ip->f & 4 ? ip->u.r.rs1 : R1; int w = (ip->f & 3) == 1 || ip->u.r.rs1;
	if ((n >> 8 & 3) > (uint32_t)c->priv || (w && n >> 10 == 3) || !csr_get(c, n, &v)) {
		c->pc = PC; trap(c, T_ILL, n << 20 | (uint32_t)ip->u.r.rs1 << 15 | (uint32_t)ip->f << 12 | (uint32_t)(ip->rd & 31) << 7 | 0x73); goto jump;
	}
	if (w) csr_set(c, n, (ip->f & 3) == 1 ? s : (ip->f & 3) == 2 ? v | s : v & ~s);
	RD = v;
	if (!w || n == 0x140 || n == 0x141) NEXT;
	c->pc = PC + 4; (void)irq(c); goto jump; /* (a page or an allowed interrupt may have changed) */
}
ECALL:
	c->pc = PC;
	if (!c->priv) { trap(c, T_ECALL, 0); goto jump; }
	sbi(c); c->pc += 4;
	if (c->off) goto out;
	(void)irq(c); goto jump;
EBREAK: c->pc = PC; trap(c, T_BRK, c->pc); goto jump;
SRET:
	c->pc = PC;
	if (!c->priv) { trap(c, T_ILL, 0x10200073); goto jump; }
	c->pc = c->sepc; c->priv = !!(c->sstatus & S_SPP);
	c->sstatus = (c->sstatus & ~(S_SIE | S_SPP)) | (c->sstatus & S_SPIE ? S_SIE : 0) | S_SPIE;
	c->has_resv = 0; set_mode(c); (void)irq(c); goto jump;
WFI:
	c->pc = PC;
	if (!c->priv) { trap(c, T_ILL, 0x10500073); goto jump; }
	c->pc += 4; clock_look(c), dev_lines(c);
	if (!(c->sip & c->sie)) { c->wfi = 1; goto out; }
	(void)irq(c); goto jump;
SFENCE:
	c->pc = PC;
	if (!c->priv) { trap(c, T_ILL, 0x12000073); goto jump; }
	if (ip->u.r.rs1) flush_one(c, R1); else flush_all(c);
	c->pc += 4; goto jump;
out:
	c->jumps += (uint64_t)(start - (left < 0 ? 0 : left));
}

int cpu_new(cpu_t *c, uint64_t (*now)(void), void (*out)(uint8_t), int disk, uint64_t size, int disk2, uint64_t size2) {
	int i;
	memset(c, 0, sizeof *c);
	c->ram = calloc(1, RAM_SIZE), c->slot = calloc(SLOTS, sizeof(slot_t));
	if (!c->ram || !c->slot) { cpu_free(c); return 1; }
	for (i = 0; i < SLOTS; i++) c->slot[i].page = ~0u;
	c->now = now, c->uart[0].out = out, c->blk[0].fd = disk, c->blk[0].size = size, c->blk[1].fd = disk2, c->blk[1].size = size2, c->blk[1].ro = 1, c->glass.x0 = 9999, c->glass.mouse = 1, c->due = ~0ull, c->priv = 1;
	set_mode(c), flush_all(c);
	return 0;
}
void cpu_free(cpu_t *c) { free(c->ram), free(c->slot), c->ram = NULL, c->slot = NULL; }

static long file_in(const char *name, uint8_t *to, long max) {
	FILE *f = fopen(name, "rb"); long n;
	if (!f) return -1;
	n = (long)fread(to, 1, (size_t)max, f); if (fgetc(f) != EOF) n = -1;
	fclose(f); return n;
}
const char *cpu_load(cpu_t *c, const char *kernel, const char *initrd, const char *dtb) {
	const uint32_t INITRD = 0x3000000, DTB = 0x3f00000; uint32_t off; long n, d, i;
	if ((n = file_in(kernel, c->ram, 16 << 20)) < 64 || memcmp(c->ram + 0x38, "RSC\5", 4)) return "its kernel isn't there";
	memcpy(&off, c->ram + 8, 4); if (off > (16 << 20)) return "its kernel is another kind";
	memmove(c->ram + off, c->ram, (size_t)n); if (off) memset(c->ram, 0, off < (uint32_t)n ? off : (size_t)n);
	if ((n = file_in(initrd, c->ram + INITRD, 12 << 20)) <= 0) return "its programs aren't there";
	if ((d = file_in(dtb, c->ram + DTB, 65536)) <= 0) return "its list of parts isn't there";
	for (i = 0; i + 4 <= d; i += 4) if (!memcmp(c->ram + DTB + i, "\xde\xad\xbe\x01", 4)) { /* where the programs end */
		uint32_t e = RAM_AT + INITRD + (uint32_t)n; uint8_t *p = c->ram + DTB + i; p[0] = (uint8_t)(e >> 24), p[1] = (uint8_t)(e >> 16), p[2] = (uint8_t)(e >> 8), p[3] = (uint8_t)e; break;
	}
	if (i + 4 > d) return "its list of parts is another kind";
	c->x[10] = 0, c->x[11] = RAM_AT + DTB, c->pc = RAM_AT + off;
	return NULL;
}
