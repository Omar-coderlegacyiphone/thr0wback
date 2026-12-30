/* linuxbox's parts, the kinds Linux knows: a serial line (16550), interrupts (PLIC), a disk (virtio), a clock (goldfish) */
#include "cpu.h"
#include <string.h>
#include <sys/types.h>
#include <unistd.h>
#define INRAM(pa, n) ((pa) - RAM_AT <= RAM_SIZE - (n))
enum { IRQ_DISK = 1, IRQ_LINE = 10 };

/* ---- which interrupt is on ---- */
void dev_lines(cpu_t *c) {
	uint32_t l = 0, go; int i;
	if ((c->uart.ier & 1 && c->uart.a != c->uart.b) || (c->uart.ier & 2 && c->uart.thri)) l |= 1u << IRQ_LINE;
	if (c->blk.isr) l |= 1u << IRQ_DISK;
	c->plic.level = l;
	go = l & c->plic.en[1] & ~c->plic.busy;
	for (i = 1; go && i < 32; i++) if (go >> i & 1 && c->plic.prio[i] <= c->plic.thr[1]) go &= ~(1u << i);
	if (go) c->sip |= 512; else c->sip &= ~512u;
}
static uint32_t plic_read(cpu_t *c, uint32_t o) {
	if (o < 128) return c->plic.prio[o / 4];
	if (o == 0x1000) return c->plic.level;
	if (o == 0x2000 || o == 0x2080) return c->plic.en[o == 0x2080];
	if (o == 0x200000 || o == 0x201000) return c->plic.thr[o == 0x201000];
	if (o == 0x201004) {
		uint32_t go = c->plic.level & c->plic.en[1] & ~c->plic.busy; int i, best = 0;
		for (i = 1; i < 32; i++) if (go >> i & 1 && c->plic.prio[i] > c->plic.thr[1] && (!best || c->plic.prio[i] > c->plic.prio[best])) best = i;
		if (best) c->plic.busy |= 1u << best;
		dev_lines(c);
		return (uint32_t)best;
	}
	return 0;
}
static void plic_write(cpu_t *c, uint32_t o, uint32_t v) {
	if (o < 128) c->plic.prio[o / 4] = v & 7;
	else if (o == 0x2000 || o == 0x2080) c->plic.en[o == 0x2080] = v & ~1u;
	else if (o == 0x200000 || o == 0x201000) c->plic.thr[o == 0x201000] = v & 7;
	else if (o == 0x201004 && v < 32) c->plic.busy &= ~(1u << v);
	dev_lines(c);
}

/* ---- the serial line: the keyboard and the text ---- */
void cpu_key(cpu_t *c, int ch) {
	unsigned n = (c->uart.b + 1) % 1024;
	if (n == c->uart.a) return; /* full */
	c->uart.in[c->uart.b] = ch < 0 ? 256 : (uint16_t)(ch & 255); c->uart.b = n;
	dev_lines(c);
}
int cpu_keys_left(cpu_t *c) { return (int)((c->uart.b + 1024 - c->uart.a) % 1024); }
static uint32_t uart_read(cpu_t *c, uint32_t r) {
	uint32_t v = 0;
	switch (r) {
	case 0:
		if (c->uart.lcr & 128) return c->uart.dll;
		if (c->uart.a != c->uart.b) v = c->uart.in[c->uart.a] & 255, c->uart.a = (c->uart.a + 1) % 1024;
		break;
	case 1: return c->uart.lcr & 128 ? c->uart.dlm : c->uart.ier;
	case 2:
		if (c->uart.ier & 1 && c->uart.a != c->uart.b) v = 0xc4;
		else if (c->uart.ier & 2 && c->uart.thri) v = 0xc2, c->uart.thri = 0;
		else v = 0xc1;
		break;
	case 3: return c->uart.lcr;
	case 4: return c->uart.mcr;
	case 5: v = 0x60; if (c->uart.a != c->uart.b) v |= c->uart.in[c->uart.a] & 256 ? 0x11 : 1; return v;
	case 6: return c->uart.mcr & 16 ? (c->uart.mcr & 12) << 4 | (c->uart.mcr & 2) << 3 | (c->uart.mcr & 1) << 5 : 0xb0;
	case 7: return c->uart.scr;
	}
	dev_lines(c);
	return v;
}
static void uart_write(cpu_t *c, uint32_t r, uint8_t v) {
	switch (r) {
	case 0: if (c->uart.lcr & 128) c->uart.dll = v; else { if (!(c->uart.mcr & 16)) c->uart.out(v); c->uart.thri = 1; } break;
	case 1: if (c->uart.lcr & 128) c->uart.dlm = v; else { if (v & 2 && !(c->uart.ier & 2)) c->uart.thri = 1; c->uart.ier = v & 15; } break;
	case 2: if (v & 2) c->uart.a = c->uart.b; break;
	case 3: c->uart.lcr = v; break;
	case 4: c->uart.mcr = v & 31; break;
	case 7: c->uart.scr = v; break;
	}
	dev_lines(c);
}

/* ---- the disk ---- */
static void blk_go(cpu_t *c) {
	uint32_t num = c->blk.num; uint8_t *m = c->ram; int did = 0;
	if (!c->blk.ready || !num || num > 128 || !INRAM(c->blk.desc, num * 16) || !INRAM(c->blk.avail, 4 + 2 * num) || !INRAM(c->blk.used, 4 + 8 * num)) return;
	for (;;) {
		uint16_t idx, head, n; uint8_t kind[16], st = 0; uint32_t got = 0, k = 0, type; uint64_t at; uint8_t *d, *status = NULL;
		memcpy(&idx, m + (c->blk.avail - RAM_AT) + 2, 2);
		if (idx == c->blk.last) break;
		memcpy(&head, m + (c->blk.avail - RAM_AT) + 4 + 2 * (c->blk.last % num), 2); c->blk.last++;
		n = head; memset(kind, 0, 16); type = 99, at = 0;
		for (;;) {
			uint32_t a, len; uint16_t fl, nx;
			if (n >= num || k > num) { st = 1; break; }
			d = m + (c->blk.desc - RAM_AT) + 16 * n; memcpy(&a, d, 4), memcpy(&len, d + 8, 4), memcpy(&fl, d + 12, 2), memcpy(&nx, d + 14, 2);
			if (!len || len > RAM_SIZE || !INRAM(a, len)) { st = 1; if (!(fl & 1)) break; n = nx, k++; continue; }
			if (!k) { if (len >= 16) memcpy(kind, m + (a - RAM_AT), 16); memcpy(&type, kind, 4), memcpy(&at, kind + 8, 8); if (at > c->blk.size / 512) st = 1; at *= 512; }
			else if (!(fl & 1)) { status = m + (a - RAM_AT); break; } /* the last one: how it went */
			else if (type == 0 && fl & 2) {
				if (st || at + len > c->blk.size || pread(c->blk.fd, m + (a - RAM_AT), len, (off_t)at) != (ssize_t)len) st = 1;
				at += len, got += len, c->blk.reads++;
			} else if (type == 1 && !(fl & 2)) {
				if (st || at + len > c->blk.size || pwrite(c->blk.fd, m + (a - RAM_AT), len, (off_t)at) != (ssize_t)len) st = 1;
				at += len, c->blk.writes++;
			} else if (type == 8 && fl & 2) { memset(m + (a - RAM_AT), 0, len); strncpy((char *)m + (a - RAM_AT), "thr0wback", len < 20 ? len : 20); got += len; }
			else st = 2;
			if (!(fl & 1)) break;
			n = nx, k++;
		}
		if (type == 4 && fsync(c->blk.fd)) st = 1;
		if (type != 0 && type != 1 && type != 4 && type != 8) st = 2;
		if (status) *status = st, got++;
		{
			uint16_t u; uint8_t *p = m + (c->blk.used - RAM_AT); uint32_t id = head;
			memcpy(&u, p + 2, 2); memcpy(p + 4 + 8 * (u % num), &id, 4), memcpy(p + 8 + 8 * (u % num), &got, 4); u++; memcpy(p + 2, &u, 2);
		}
		did = 1;
	}
	if (did) c->blk.isr |= 1;
}
static uint32_t blk_read(cpu_t *c, uint32_t o, int n) {
	if (o >= 0x100) { uint8_t cfg[8]; uint32_t v = 0; uint64_t s = c->blk.size / 512; int i; for (i = 0; i < 8; i++) cfg[i] = (uint8_t)(s >> (8 * i)); if (o - 0x100 + (uint32_t)n <= 8) memcpy(&v, cfg + o - 0x100, (size_t)n); return v; }
	switch (o) {
	case 0x000: return 0x74726976;
	case 0x004: return 2;
	case 0x008: return c->blk.fd < 0 ? 0 : 2;
	case 0x00c: return 0x30776274;
	case 0x010: return c->blk.fsel == 1 ? 1 : c->blk.fsel ? 0 : 1u << 9; /* version 1; it can be told to save now */
	case 0x034: return 128;
	case 0x044: return c->blk.ready;
	case 0x060: return c->blk.isr;
	case 0x070: return c->blk.status;
	}
	return 0;
}
static void blk_write(cpu_t *c, uint32_t o, uint32_t v) {
	switch (o) {
	case 0x014: c->blk.fsel = v; break;
	case 0x020: c->blk.drv[c->blk.dsel & 1] = v; break;
	case 0x024: c->blk.dsel = v; break;
	case 0x038: c->blk.num = v; break;
	case 0x044: c->blk.ready = v & 1; break;
	case 0x050: blk_go(c); break;
	case 0x064: c->blk.isr &= ~v; break;
	case 0x070: c->blk.status = v; if (!v) c->blk.ready = c->blk.isr = 0, c->blk.last = 0; break;
	case 0x080: c->blk.desc = v; break;
	case 0x090: c->blk.avail = v; break;
	case 0x0a0: c->blk.used = v; break;
	}
	dev_lines(c);
}

uint32_t dev_read(cpu_t *c, uint32_t pa, int n) {
	if (pa - 0x10000000u < 8) return uart_read(c, pa & 7);
	if (pa - 0xc000000u < 0x600000) return plic_read(c, pa - 0xc000000u);
	if (pa - 0x10001000u < 0x1000) return blk_read(c, pa & 0xfff, n);
	if (pa == 0x101000) { uint64_t t = ((uint64_t)c->epoch_us + c->now()) * 1000; c->rtc_hi = (uint32_t)(t >> 32); return (uint32_t)t; }
	if (pa == 0x101004) return c->rtc_hi;
	return 0;
}
void dev_write(cpu_t *c, uint32_t pa, uint32_t v, int n) {
	(void)n;
	if (pa - 0x10000000u < 8) uart_write(c, pa & 7, (uint8_t)v);
	else if (pa - 0xc000000u < 0x600000) plic_write(c, pa - 0xc000000u, v);
	else if (pa - 0x10001000u < 0x1000) blk_write(c, pa & 0xfff, v);
}
