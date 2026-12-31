/* linuxbox's parts, the kinds Linux knows: two serial lines (16550), interrupts (PLIC), two disks (virtio), a clock (goldfish);
 * and one of our own: the glass page, for the desktop (glass.h) */
#include "cpu.h"
#include "glass.h"
#include <string.h>
#include <sys/types.h>
#include <unistd.h>
#define INRAM(pa, n) ((pa) - RAM_AT <= RAM_SIZE - (n))
enum { IRQ_DISK = 1, IRQ_DISK2 = 2, IRQ_LINE = 10, IRQ_LINE2 = 12 };

/* ---- which interrupt is on ---- */
void dev_lines(cpu_t *c) {
	uint32_t l = 0, go; int i;
	for (i = 0; i < 2; i++) {
		const uart_t *u = &c->uart[i];
		if ((u->ier & 1 && u->a != u->b) || (u->ier & 2 && u->thri)) l |= 1u << (i ? IRQ_LINE2 : IRQ_LINE);
		if (c->blk[i].isr) l |= 1u << (i ? IRQ_DISK2 : IRQ_DISK);
	}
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

/* ---- the serial lines: the keyboard and the text; the finger and the keys for the desktop ---- */
void cpu_key(cpu_t *c, int ch) {
	uart_t *u = &c->uart[0]; unsigned n = (u->b + 1) % 1024;
	if (n == u->a) return; /* full */
	u->in[u->b] = ch < 0 ? 256 : (uint16_t)(ch & 255); u->b = n;
	dev_lines(c);
}
int cpu_rec(cpu_t *c, const uint8_t rec[6]) {
	uart_t *u = &c->uart[1]; int i;
	if ((u->b + 1024 - u->a) % 1024 > 1000) return 1; /* full */
	for (i = 0; i < 6; i++) u->in[u->b] = rec[i], u->b = (u->b + 1) % 1024;
	dev_lines(c);
	return 0;
}
int cpu_recs_left(cpu_t *c) { return (int)((c->uart[1].b + 1024 - c->uart[1].a) % 1024) / 6; }
int cpu_keys_left(cpu_t *c) { return (int)((c->uart[0].b + 1024 - c->uart[0].a) % 1024); }
static uint32_t uart_read(cpu_t *c, uart_t *u, uint32_t r) {
	uint32_t v = 0;
	switch (r) {
	case 0:
		if (u->lcr & 128) return u->dll;
		if (u->a != u->b) v = u->in[u->a] & 255, u->a = (u->a + 1) % 1024;
		break;
	case 1: return u->lcr & 128 ? u->dlm : u->ier;
	case 2:
		if (u->ier & 1 && u->a != u->b) v = 0xc4;
		else if (u->ier & 2 && u->thri) v = 0xc2, u->thri = 0;
		else v = 0xc1;
		break;
	case 3: return u->lcr;
	case 4: return u->mcr;
	case 5: v = 0x60; if (u->a != u->b) v |= u->in[u->a] & 256 ? 0x11 : 1; return v;
	case 6: return u->mcr & 16 ? (u->mcr & 12) << 4 | (u->mcr & 2) << 3 | (u->mcr & 1) << 5 : 0xb0;
	case 7: return u->scr;
	}
	dev_lines(c);
	return v;
}
static void uart_write(cpu_t *c, uart_t *u, uint32_t r, uint8_t v) {
	switch (r) {
	case 0: if (u->lcr & 128) u->dll = v; else { if (!(u->mcr & 16) && u->out) u->out(v); u->thri = 1; } break;
	case 1: if (u->lcr & 128) u->dlm = v; else { if (v & 2 && !(u->ier & 2)) u->thri = 1; u->ier = v & 15; } break;
	case 2: if (v & 2) u->a = u->b; break;
	case 3: u->lcr = v; break;
	case 4: u->mcr = v & 31; break;
	case 7: u->scr = v; break;
	}
	dev_lines(c);
}

/* ---- the disks ---- */
static void blk_go(cpu_t *c, blk_t *b) {
	uint32_t num = b->num; uint8_t *m = c->ram; int did = 0;
	if (!b->ready || !num || num > 128 || !INRAM(b->desc, num * 16) || !INRAM(b->avail, 4 + 2 * num) || !INRAM(b->used, 4 + 8 * num)) return;
	for (;;) {
		uint16_t idx, head, n; uint8_t kind[16], st = 0; uint32_t got = 0, k = 0, type; uint64_t at; uint8_t *d, *status = NULL;
		memcpy(&idx, m + (b->avail - RAM_AT) + 2, 2);
		if (idx == b->last) break;
		memcpy(&head, m + (b->avail - RAM_AT) + 4 + 2 * (b->last % num), 2); b->last++;
		n = head; memset(kind, 0, 16); type = 99, at = 0;
		for (;;) {
			uint32_t a, len; uint16_t fl, nx;
			if (n >= num || k > num) { st = 1; break; }
			d = m + (b->desc - RAM_AT) + 16 * n; memcpy(&a, d, 4), memcpy(&len, d + 8, 4), memcpy(&fl, d + 12, 2), memcpy(&nx, d + 14, 2);
			if (!len || len > RAM_SIZE || !INRAM(a, len)) { st = 1; if (!(fl & 1)) break; n = nx, k++; continue; }
			if (!k) { if (len >= 16) memcpy(kind, m + (a - RAM_AT), 16); memcpy(&type, kind, 4), memcpy(&at, kind + 8, 8); if (at > b->size / 512) st = 1; at *= 512; }
			else if (!(fl & 1)) { status = m + (a - RAM_AT); break; } /* the last one: how it went */
			else if (type == 0 && fl & 2) {
				if (st || at + len > b->size || pread(b->fd, m + (a - RAM_AT), len, (off_t)at) != (ssize_t)len) st = 1;
				at += len, got += len, b->reads++;
			} else if (type == 1 && !(fl & 2)) {
				if (st || b->ro || at + len > b->size || pwrite(b->fd, m + (a - RAM_AT), len, (off_t)at) != (ssize_t)len) st = 1;
				at += len, b->writes++;
			} else if (type == 8 && fl & 2) { memset(m + (a - RAM_AT), 0, len); strncpy((char *)m + (a - RAM_AT), "thr0wback", len < 20 ? len : 20); got += len; }
			else st = 2;
			if (!(fl & 1)) break;
			n = nx, k++;
		}
		if (type == 4 && fsync(b->fd)) st = 1;
		if (type != 0 && type != 1 && type != 4 && type != 8) st = 2;
		if (status) *status = st, got++;
		{
			uint16_t u; uint8_t *p = m + (b->used - RAM_AT); uint32_t id = head;
			memcpy(&u, p + 2, 2); memcpy(p + 4 + 8 * (u % num), &id, 4), memcpy(p + 8 + 8 * (u % num), &got, 4); u++; memcpy(p + 2, &u, 2);
		}
		did = 1;
	}
	if (did) b->isr |= 1;
}
static uint32_t blk_read(blk_t *b, uint32_t o, int n) {
	if (o >= 0x100) { uint8_t cfg[8]; uint32_t v = 0; uint64_t s = b->size / 512; int i; for (i = 0; i < 8; i++) cfg[i] = (uint8_t)(s >> (8 * i)); if (o - 0x100 + (uint32_t)n <= 8) memcpy(&v, cfg + o - 0x100, (size_t)n); return v; }
	switch (o) {
	case 0x000: return 0x74726976;
	case 0x004: return 2;
	case 0x008: return b->fd < 0 ? 0 : 2;
	case 0x00c: return 0x30776274;
	case 0x010: return b->fsel == 1 ? 1 : b->fsel ? 0 : 1u << 9 | (b->ro ? 32u : 0); /* version 1; it can be told to save now; only to read */
	case 0x034: return 128;
	case 0x044: return b->ready;
	case 0x060: return b->isr;
	case 0x070: return b->status;
	}
	return 0;
}
static void blk_write(cpu_t *c, blk_t *b, uint32_t o, uint32_t v) {
	switch (o) {
	case 0x014: b->fsel = v; break;
	case 0x020: b->drv[b->dsel & 1] = v; break;
	case 0x024: b->dsel = v; break;
	case 0x038: b->num = v; break;
	case 0x044: b->ready = v & 1; break;
	case 0x050: blk_go(c, b); break;
	case 0x064: b->isr &= ~v; break;
	case 0x070: b->status = v; if (!v) b->ready = b->isr = 0, b->last = 0; break;
	case 0x080: b->desc = v; break;
	case 0x090: b->avail = v; break;
	case 0x0a0: b->used = v; break;
	}
	dev_lines(c);
}

/* ---- the glass page ---- */
static uint32_t glass_read(cpu_t *c, uint32_t o) { return o == G_SIGN ? GLASS_SIGN : o == G_SIZE ? GW << 16 | GH : o == G_ON ? (uint32_t)c->glass.on : o == G_KEYS ? (uint32_t)c->glass.keys : o == G_MOUSE ? (uint32_t)c->glass.mouse : 0; }
static void glass_write(cpu_t *c, uint32_t o, uint32_t v) {
	int a = (int)(v >> 16), b = (int)(v & 65535);
	if (b > GW) b = GW;
	if (o == G_ON) c->glass.on = v & 1, c->glass.keys = 0, c->glass.top = c->glass.end = 0;
	else if (o == G_COLS && a < b) { if (a < c->glass.x0) c->glass.x0 = a; if (b > c->glass.x1) c->glass.x1 = b; }
	else if (o == G_TOP) c->glass.top = a < b ? a : 0, c->glass.end = a < b ? b : 0;
	else if (o == G_KEYS) c->glass.keys = v == 2 ? !c->glass.keys : v == 1;
	else if (o == G_MOUSE) c->glass.mouse = v == 2 ? !c->glass.mouse : v == 1;
	else if (o == G_CLICK) c->glass.click = 1;
}

uint32_t dev_read(cpu_t *c, uint32_t pa, int n) {
	if (pa - 0x10000000u < 8) return uart_read(c, &c->uart[0], pa & 7);
	if (pa - 0x10003000u < 8) return uart_read(c, &c->uart[1], pa & 7);
	if (pa - 0xc000000u < 0x600000) return plic_read(c, pa - 0xc000000u);
	if (pa - 0x10001000u < 0x1000) return blk_read(&c->blk[0], pa & 0xfff, n);
	if (pa - 0x10004000u < 0x1000) return blk_read(&c->blk[1], pa & 0xfff, n);
	if (pa - GLASS_AT < 0x1000) return glass_read(c, pa & 0xfff);
	if (pa == 0x101000) { uint64_t t = ((uint64_t)c->epoch_us + c->now()) * 1000; c->rtc_hi = (uint32_t)(t >> 32); return (uint32_t)t; }
	if (pa == 0x101004) return c->rtc_hi;
	return 0;
}
void dev_write(cpu_t *c, uint32_t pa, uint32_t v, int n) {
	(void)n;
	if (pa - 0x10000000u < 8) uart_write(c, &c->uart[0], pa & 7, (uint8_t)v);
	else if (pa - 0x10003000u < 8) uart_write(c, &c->uart[1], pa & 7, (uint8_t)v);
	else if (pa - 0xc000000u < 0x600000) plic_write(c, pa - 0xc000000u, v);
	else if (pa - 0x10001000u < 0x1000) blk_write(c, &c->blk[0], pa & 0xfff, v);
	else if (pa - 0x10004000u < 0x1000) blk_write(c, &c->blk[1], pa & 0xfff, v);
	else if (pa - GLASS_AT < 0x1000) glass_write(c, pa & 0xfff, v);
}
