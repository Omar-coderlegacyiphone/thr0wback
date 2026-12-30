/* A pretend iPod (4th generation). Our own code. See ipod.h. */
#include "ipod.h"
#include "fast.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#define BIT(v, b) (((v) >> (b)) & 1u)
enum { IRQ_T1 = 0, IRQ_T2 = 1, IRQ_MBOX = 4, IRQ_IDE = 23, IRQ_DMA = 26, IRQ_HI = 30, IRQ_WHEEL = 8 /* high */ };
enum { ID_IDLE, ID_BUSY, ID_READ, ID_WRITE };
enum { BSY = 0x80, DRDY = 0x40, DSC = 0x10, DRQ = 8, ERR = 1 };

static void note(ipod_t *p, uint32_t at, uint32_t v, int wr) {
	uint32_t pc = p->cpu[p->cur].r[15];
	for (int i = 0; i < p->notes; i++) if (p->note[i].at == at && p->note[i].wr == wr) { if (p->note[i].n < 65535) p->note[i].n++; return; }
	if (p->notes < POD_NOTES) p->note[p->notes++] = (pod_note_t){at, pc, v, 1, (uint8_t)wr, (uint8_t)p->cur};
}
static void stop(ipod_t *p, const char *why, uint32_t v) {
	if (!p->stop) snprintf(p->why, sizeof p->why, "%s %08x", why, (unsigned)v);
	p->stop = 1; p->cpu[0].halt = p->cpu[1].halt = 1;
}

/* ---- memory ---- */
static uint32_t phys(ipod_t *p, int c, uint32_t a, int wr) {
	if (a < 0x40000000) for (int i = 0; i < 8; i++) {
		uint32_t l = p->map[c][i][0], f = p->map[c][i][1], m = (l & 0x3fff) << 16;
		if (!l || !f || (wr ? (f & 0x600) != 0x600 : !(f & 0x100) || !(f & 0xc00)) || ((a ^ l) & m)) continue;
		a = (a & ~m) | (f & 0x3fff0000 & m); break;
	}
	return (a & 0x70000000) == 0x10000000 ? 0x10000000 | (a & (POD_RAM - 1)) : a;
}
static void touched(ipod_t *p, uint8_t *at, uint32_t n) { arm7_t *s = &p->cpu[0]; if (s->mark && (s->mark[(uintptr_t)at >> 8] || s->mark[(uintptr_t)(at + n - 1) >> 8] || n > 256)) s->touch(s, at, n); }
static uint8_t *real(ipod_t *p, uint32_t f, int wr) {
	if (f - 0x10000000 < POD_RAM) return p->ram + (f - 0x10000000);
	if (f - 0x40000000 < POD_IRAM) return p->iram + (f - 0x40000000);
	return f < POD_ROM && !wr ? p->rom + f : NULL;
}
static void remap(ipod_t *p, int c) {
	arm7_t *s = &p->cpu[c]; s->flush = 1;
	for (uint32_t g = 0; g < 1u << (32 - PG); g++) {
		uint32_t a = g << PG;
		s->rd[g] = real(p, phys(p, c, a, 0), 0); s->wr[g] = real(p, phys(p, c, a, 1), 1);
	}
}

/* ---- interrupts ---- */
static void lines(ipod_t *p) {
	uint32_t lo = 0, hi = 0;
	if (p->tim[0].irq) lo |= 1u << IRQ_T1;
	if (p->tim[1].irq) lo |= 1u << IRQ_T2;
	if (p->ide.irq) lo |= 1u << IRQ_IDE;
	if (p->dma_irq) lo |= 1u << IRQ_DMA;
	for (int i = 0; i < 12; i++) if (p->gpio[i].st & p->gpio[i].ie) hi |= 1u << (i / 4);
	if (p->wheel.has) { int w = p->wheel.line ? p->wheel.line : 32 + IRQ_WHEEL; if (w > 31) hi |= 1u << (w - 32); else lo |= 1u << w; }
	p->line[0] = lo; p->line[1] = hi;
	for (int c = 0; c < 2; c++) {
		uint32_t l = (lo | (p->mbox_irq[c] ? 1u << IRQ_MBOX : 0) | p->force[0]) & p->on[c][0];
		uint32_t h = BIT(p->on[c][0], IRQ_HI) ? (hi | p->force[1]) & p->on[c][1] : 0;
		arm7_t *s = &p->cpu[c];
		s->irq = (l & ~p->prio[c][0]) || (h & ~p->prio[c][1]);
		s->firq = (l & p->prio[c][0]) || (h & p->prio[c][1]);
		if ((s->irq || s->firq) && BIT(p->ctl[c], 31)) p->ctl[c] &= 0x1fffffff, p->wake[c] = 0, s->halt = p->stop;
	}
}
static uint32_t int_read(ipod_t *p, uint32_t o) {
	int h = o >> 8 & 1; uint32_t raw = p->line[h] | (h ? 0 : (p->mbox_irq[0] || p->mbox_irq[1]) ? 1u << IRQ_MBOX : 0);
	uint32_t st[2];
	for (int c = 0; c < 2; c++) {
		st[c] = ((h ? p->line[1] : p->line[0] | (p->mbox_irq[c] ? 1u << IRQ_MBOX : 0)) | p->force[h]) & p->on[c][h];
		if (!h && BIT(p->on[c][0], IRQ_HI) && ((p->line[1] | p->force[1]) & p->on[c][1])) st[c] |= 1u << IRQ_HI;
	}
	switch (o & 0xff) {
	case 0x00: return st[0] & ~p->prio[0][h];
	case 0x04: return st[1] & ~p->prio[1][h];
	case 0x08: return st[0] & p->prio[0][h];
	case 0x0c: return st[1] & p->prio[1][h];
	case 0x10: return raw;
	case 0x14: return p->force[h];
	case 0x20: case 0x24: case 0x28: return p->on[0][h];
	case 0x2c: return p->prio[0][h];
	case 0x30: case 0x34: case 0x38: return p->on[1][h];
	case 0x3c: return p->prio[1][h];
	}
	return 0;
}
static void int_write(ipod_t *p, uint32_t o, uint32_t v) {
	int h = o >> 8 & 1, c = o >> 4 & 1;
	switch (o & 0xff) {
	case 0x18: p->force[h] |= v; break;
	case 0x1c: p->force[h] &= ~v; break;
	case 0x24: case 0x34: p->on[c][h] |= v; break;
	case 0x28: case 0x38: p->on[c][h] &= ~v; break;
	case 0x2c: case 0x3c: p->prio[c][h] = v; break;
	}
}

/* ---- the two chips' sleep, timers ---- */
static void cpu_ctl(ipod_t *p, int c, uint32_t v) {
	uint32_t n = v & 0xff; uint64_t us = 0;
	p->ctl[c] = v; p->wake[c] = 0;
	if (BIT(v, 30)) {
		if (BIT(v, 25)) us = n; else if (BIT(v, 24)) us = n * 1000ull; else if (BIT(v, 23)) us = n * 1000000ull;
		else if (BIT(v, 27)) { p->ctl[c] = v & 0x1fffffff; }
		if (us) p->wake[c] = p->t + us; else if (v & 0x0f800000) p->ctl[c] = v & 0x1fffffff;
	}
	p->cpu[c].halt = p->stop || p->ctl[c] >> 29;
	if (c != p->cur) p->cpu[p->cur].brk = 1; /* (its turn now) */
}
static void tim_write(ipod_t *p, int i, uint32_t v) {
	uint32_t old = p->tim[i].cfg;
	p->tim[i].cfg = v;
	if (!BIT(v, 31)) p->tim[i].due = 0;
	else if (!BIT(old, 31) || ((old ^ v) & 0x1fffffff)) p->tim[i].due = p->t + (v & 0x1fffffff) + 1;
}
static void tim_tick(ipod_t *p) {
	for (int i = 0; i < 2; i++) if (p->tim[i].due && p->t >= p->tim[i].due) {
		uint32_t every = (p->tim[i].cfg & 0x1fffffff) + 1;
		p->tim[i].irq = 1;
		if (!BIT(p->tim[i].cfg, 30)) p->tim[i].due = 0;
		else { p->tim[i].due += every; if (p->tim[i].due <= p->t) p->tim[i].due = p->t + every; }
	}
	for (int c = 0; c < 2; c++) if (p->wake[c] && p->t >= p->wake[c]) p->wake[c] = 0, p->ctl[c] &= 0x1fffffff, p->cpu[c].halt = p->stop;
}

/* ---- pins ---- */
static void gpio_up(ipod_t *p, int i) { /* A5: high while the hold switch is off; B0: high while it isn't charging, C2: high without a FireWire charger, D3: low without USB */
	static const uint8_t which[4] = {0x20, 0x01, 0x04, 0x08}; uint8_t in = i == 0 ? (p->wheel.hold ? 0 : 0x20) : p->way & WAY_CABLE ? 0 : i == 1 ? 0x01 : i == 2 ? 0x04 : 0, m;
	if (i < 4) m = which[i] & p->gpio[i].en & (uint8_t)~p->gpio[i].oe, p->gpio[i].iv = (uint8_t)((p->gpio[i].iv & ~which[i]) | (in & m));
	p->gpio[i].st |= p->gpio[i].ie & ~(p->gpio[i].iv ^ p->gpio[i].lv);
}
static uint32_t gpio_read(ipod_t *p, uint32_t o) {
	int i = (o >> 7 & 3) * 4 + (o >> 2 & 3); if (i > 11) return 0;
	switch (o >> 4 & 7) {
	case 0: return p->gpio[i].en; case 1: return p->gpio[i].oe; case 2: return p->gpio[i].ov; case 3: return p->gpio[i].iv;
	case 4: return p->gpio[i].st; case 5: return p->gpio[i].ie; case 6: return p->gpio[i].lv;
	}
	return 0;
}
static void gpio_write(ipod_t *p, uint32_t o, uint32_t v) {
	int i = (o >> 7 & 3) * 4 + (o >> 2 & 3); if (i > 11) return;
	if (o & 0x800) v = (gpio_read(p, o & 0x7ff) & ~(v >> 8)) | (v & (v >> 8)); /* only the pins named in the high byte */
	switch (o >> 4 & 7) {
	case 0: p->gpio[i].en = v; break; case 1: p->gpio[i].oe = v; break; case 2: p->gpio[i].ov = v; break;
	case 5: p->gpio[i].ie = v; break; case 6: p->gpio[i].lv = v; break; case 7: p->gpio[i].st &= ~v; break;
	}
	gpio_up(p, i);
}

/* ---- the power chip (PCF50605) and the sound chip, on their two wires ---- */
static uint8_t bcd(int v) { return (uint8_t)(v / 10 << 4 | v % 10); }
static uint8_t pcf_read(ipod_t *p, uint8_t r) {
	static const uint16_t adc[8] = {621, 232, 621, 621, 385, 0, 0, 255}; /* a full battery at room heat */
	if (r == 0) return 74;
	if (r >= 2 && r <= 4) return 0;
	if (r >= 0x0a && r <= 0x10) {
		time_t t = (time_t)(p->epoch + p->t / 1000000); struct tm m;
		localtime_r(&t, &m);
		switch (r) {
		case 0x0a: return bcd(m.tm_sec); case 0x0b: return bcd(m.tm_min); case 0x0c: return bcd(m.tm_hour);
		case 0x0d: return (uint8_t)((m.tm_wday + 6) % 7 + 1); case 0x0e: return bcd(m.tm_mday); case 0x0f: return bcd(m.tm_mon + 1);
		} return bcd(m.tm_year % 100);
	}
	int a = adc[p->i2c.r[0x2f] >> 1 & 7];
	if (r == 0x30) return (uint8_t)(a >> 2);
	if (r == 0x31) return (uint8_t)(0x80 | (a & 3));
	if (r == 0x32) return 0;
	return r == 0x2f ? p->i2c.r[r] & 0xfe : p->i2c.r[r];
}
static void i2c_go(ipod_t *p, uint32_t v) {
	int n = (v >> 1 & 3) + 1, two = BIT(v, 3);
	for (int k = 0; k <= two; k++) {
		uint8_t dev = p->i2c.a[k] >> 1, rd = BIT(v, 5 + k); uint8_t *d = p->i2c.data + k * n;
		if (k * n + n > 4) return;
		for (int i = 0; i < n; i++) {
			if (dev != 8) { if (rd) d[i] = 0; continue; }
			if (rd) d[i] = pcf_read(p, p->i2c.reg++);
			else if (!i) p->i2c.reg = d[0];
			else { if (p->i2c.reg == 8 && BIT(d[i], 0) && p->t > 3000000) p->off = 1, stop(p, "it switched itself off", d[i]); p->i2c.r[p->i2c.reg++] = d[i]; } /* (its power chip was told: off, till a key) */
		}
	}
}

/* ---- the screen (HD66753, four shades) ---- */
static void lcd_put(ipod_t *p, uint16_t v) {
	uint16_t *r = p->lcd.r, wm = r[0x10]; int rt = (r[6] & 7) * 2, inc = BIT(r[5], 4), ac = p->lcd.ac;
	if (p->lcd.ir != 0x12) {
		if (p->lcd.ir < 0x20) r[p->lcd.ir] = v;
		if (p->lcd.ir == 0x11) p->lcd.ac = v % 0x1080;
		return;
	}
	uint16_t old = p->lcd.px[ac];
	if (rt) v = (uint16_t)(v << rt | v >> (16 - rt));
	switch (r[5] & 3) { case 1: v |= old; break; case 2: v &= old; break; case 3: v ^= old; break; }
	p->lcd.px[ac] = (old & wm) | (v & ~wm); p->lcd.writes++;
	if (!(r[5] >> 2 & 3)) { /* along the row: 21 words, then the next row */
		ac = (ac + (inc ? 1 : -1) + 0x1080) % 0x1080;
		if ((ac & 31) > 20) ac = inc ? (ac & ~31) + 32 : (ac & ~31) + 20;
	} else { /* down */
		int col = ac & 31; ac += 32;
		if (ac >= 0x1080) ac = inc ? (col >= 20 ? 0 : col + 1) : (col ? col - 1 : 20);
	}
	p->lcd.ac = (uint16_t)(ac % 0x1080);
}
void ipod_screen(ipod_t *p, uint8_t *out) {
	int sgs = BIT(p->lcd.r[1], 8), rev = BIT(p->lcd.r[7], 1);
	for (int y = 0; y < POD_H; y++) for (int x = 0; x < POD_W; x++) {
		int c = sgs ? x : 167 - x, v = p->lcd.px[y * 32 + c / 8] >> (c % 8 * 2) & 3;
		if (BIT(p->lcd.r[8], 2)) { /* its own cursor box */
			int hs = p->lcd.r[11] & 255, he = p->lcd.r[11] >> 8, vs = p->lcd.r[12] & 255, ve = p->lcd.r[12] >> 8, on = p->t / 500000 & 1;
			if (x >= hs && x <= he && y >= vs && y <= ve) switch (p->lcd.r[8] & 3) {
			case 0: if (on) v = rev ? 3 : 0; break; case 1: if (on) v = rev ? 0 : 3; break; case 2: v = 3 - v; break; case 3: if (on) v = 3 - v; }
		}
		*out++ = (uint8_t)(rev ? v : 3 - v);
	}
}

/* ---- the disk ---- */
static uint32_t ide_at(ipod_t *p) {
	uint8_t *l = p->ide.lba; uint32_t cyl = (uint32_t)(l[2] << 8 | l[1]);
	return BIT(l[3], 6) ? (uint32_t)(l[3] & 15) << 24 | cyl << 8 | l[0] : (cyl * 16 + (l[3] & 15)) * 63 + l[0] - 1;
}
static void ide_irq(ipod_t *p) { if (!BIT(p->ide.ctl, 1)) p->ide.irq = 1; }
static void ide_done(ipod_t *p) { p->ide.mode = ID_IDLE; p->ide.st = DRDY | DSC; ide_irq(p); }
static void ide_bad(ipod_t *p) { p->ide.mode = ID_IDLE; p->ide.st = DRDY | DSC | ERR; p->ide.err = 4; ide_irq(p); }
static void ide_busy(ipod_t *p, int next) { p->ide.mode = ID_BUSY; p->ide.next = next; p->ide.st = BSY | DRDY; p->ide.due = p->t + 20; }
static int ide_io(ipod_t *p, int wr) { /* one sector at its place, then the next place */
	uint32_t at = ide_at(p); uint8_t *l = p->ide.lba;
	if (at >= p->ide.sectors || p->ide.fd < 0) return 0;
	if (wr) { if (pwrite(p->ide.fd, p->ide.buf, 512, (off_t)at * 512) != 512) return 0; p->ide.wrote++; }
	else { ssize_t n = pread(p->ide.fd, p->ide.buf, 512, (off_t)at * 512); if (n < 0) return 0; memset(p->ide.buf + n, 0, 512 - (size_t)n); p->ide.reads++; }
	if (BIT(l[3], 6)) { at++; l[0] = at; l[1] = at >> 8; l[2] = at >> 16; l[3] = (l[3] & 0xf0) | (at >> 24 & 15); }
	else if (++l[0] > 63) { l[0] = 1; if ((++l[3] & 15) == 0) { l[3] = ((l[3] - 1) & 0xf0); if (!++l[1]) l[2]++; } }
	return 1;
}
static void ide_text(uint16_t *w, int n, const char *s) {
	for (int i = 0; i < n; i++) { int a = *s ? *s++ : ' ', b = *s ? *s++ : ' '; w[i] = (uint16_t)(a << 8 | b); }
}
static void ide_who(ipod_t *p) {
	uint16_t w[256] = {0}; uint32_t n = p->ide.sectors, cyl = n / 1008 > 16383 ? 16383 : n / 1008;
	w[0] = 0x40; w[1] = w[54] = (uint16_t)cyl; w[3] = w[55] = 16; w[6] = w[56] = 63;
	ide_text(w + 10, 10, "0001"); ide_text(w + 23, 4, "1.0"); ide_text(w + 27, 20, "Folder disk");
	w[47] = 0x8010; w[49] = 0x0f00; w[51] = 0x200; w[53] = 7; w[57] = (uint16_t)(cyl * 1008); w[58] = (uint16_t)(cyl * 1008 >> 16);
	w[59] = 0x100 | p->ide.multi; w[60] = (uint16_t)n; w[61] = (uint16_t)(n >> 16); w[63] = 0x407; w[64] = 3;
	w[65] = w[66] = w[67] = w[68] = 120; w[80] = 0x3e; w[82] = w[85] = 0x68; w[83] = w[86] = 0x5008; w[84] = w[87] = 0x4000; w[88] = 7;
	memcpy(p->ide.buf, w, 512);
}
static void ide_ready(ipod_t *p, int mode) { p->ide.mode = mode; p->ide.idx = 0; p->ide.st = DRDY | DSC | DRQ; }
static void ide_cmd(ipod_t *p, uint8_t c) {
	int wr = 0, dma = 0, multi = 0;
	p->ide.irq = 0; p->ide.err = 0;
	if (BIT(p->ide.lba[3], 4)) { p->ide.st = 0; return; } /* there is no second disk */
	switch (c) {
	case 0xec: ide_who(p); p->ide.left = 1; p->ide.block = 1; p->ide.dma = 0; ide_ready(p, ID_READ); ide_irq(p); return;
	case 0xc5: wr = 1; /* fall through */
	case 0xc4: multi = 1; if (!p->ide.multi) { ide_bad(p); return; } break;
	case 0x30: case 0x31: wr = 1; break;
	case 0x20: case 0x21: break;
	case 0xca: case 0xcb: wr = 1; /* fall through */
	case 0xc8: case 0xc9: dma = 1; break;
	case 0xc6: if (p->ide.cnt > 16) { ide_bad(p); return; } p->ide.multi = p->ide.cnt; ide_done(p); return;
	case 0xf8: { uint32_t n = p->ide.sectors - 1; for (int i = 0; i < 3; i++) p->ide.lba[i] = n >> (8 * i); p->ide.lba[3] = (p->ide.lba[3] & 0xf0) | (n >> 24 & 15); ide_done(p); return; }
	case 0xe5: case 0x98: p->ide.cnt = 0xff; ide_done(p); return; /* awake */
	case 0xe0: case 0xe1: case 0xe2: case 0xe3: case 0xe6: case 0xe7: case 0xef: case 0x91: case 0x94: case 0x95: case 0x96: case 0x97: case 0x99: case 0x40: case 0x41: case 0x70:
		ide_done(p); return;
	default: if (c >> 4 == 1) ide_done(p); else ide_bad(p); return;
	}
	p->ide.left = p->ide.cnt ? p->ide.cnt : 256; p->ide.dma = dma; p->ide.block = multi ? p->ide.multi : 1;
	if (wr) { ide_ready(p, ID_WRITE); return; }
	ide_busy(p, ID_READ);
}
static int ide_next(ipod_t *p) { /* a sector went through; 0: the command is over */
	int sect = --p->ide.left, more = 0;
	if (p->ide.mode == ID_WRITE) { if (!ide_io(p, 1)) { ide_bad(p); return 0; } if (!sect) { ide_busy(p, ID_IDLE); return 0; } }
	else { if (!sect) { p->ide.mode = ID_IDLE; p->ide.st = DRDY | DSC; if (p->ide.dma) ide_irq(p); return 0; } }
	if (p->ide.dma) more = 1; else if (p->ide.block > 1) more = (((p->ide.cnt ? p->ide.cnt : 256) - sect) % p->ide.block) != 0;
	if (!more) { ide_busy(p, p->ide.mode); return 1; }
	if (p->ide.mode == ID_READ && !ide_io(p, 0)) { ide_bad(p); return 0; }
	p->ide.idx = 0; return 1;
}
static void ide_tick(ipod_t *p) {
	if (p->ide.mode == ID_BUSY && p->t >= p->ide.due) {
		if (p->ide.next == ID_IDLE) ide_done(p);
		else if (p->ide.next == ID_READ && !ide_io(p, 0)) ide_bad(p);
		else { ide_ready(p, p->ide.next); if (!p->ide.dma) ide_irq(p); }
	}
	while (p->ide.dma && (p->ide.mode == ID_READ || p->ide.mode == ID_WRITE) && BIT(p->ide.dctl, 0)) {
		int rd = BIT(p->ide.dctl, 3), n = 512 - p->ide.idx;
		if (rd != (p->ide.mode == ID_READ)) break;
		if ((uint32_t)n > p->ide.dleft) n = (int)p->ide.dleft;
		uint8_t *m = rd ? p->cpu[0].wr[p->ide.dcur >> PG] : p->cpu[0].rd[p->ide.dcur >> PG]; uint32_t o = p->ide.dcur & ((1u << PG) - 1);
		if (!m) { note(p, p->ide.dcur, 0, rd); p->ide.dctl &= ~1u; break; }
		if (o + (uint32_t)n > 1u << PG) n = (int)((1u << PG) - o);
		if (rd) memcpy(m + o, p->ide.buf + p->ide.idx, (size_t)n), touched(p, m + o, (uint32_t)n); else memcpy(p->ide.buf + p->ide.idx, m + o, (size_t)n);
		p->ide.idx += n; p->ide.dcur += (uint32_t)n; p->ide.dleft -= (uint32_t)n;
		if (!p->ide.dleft) p->ide.dctl = (p->ide.dctl & ~1u) | 0x80000000;
		if (p->ide.idx == 512) ide_next(p);
	}
}
static uint32_t ide_read(ipod_t *p, uint32_t o) {
	uint32_t v = 0; int second = BIT(p->ide.lba[3], 4);
	switch (o) {
	case 0x028: return (p->eide[10] & ~0x18u) | (p->ide.irq ? 0x18 : 0);
	case 0x1e0:
		if (p->ide.mode != ID_READ || p->ide.dma) { note(p, 0xc30001e0, 0, 0); return 0; }
		v = (uint32_t)(p->ide.buf[p->ide.idx] | p->ide.buf[p->ide.idx + 1] << 8);
		if ((p->ide.idx += 2) == 512) ide_next(p);
		return v;
	case 0x1e4: return p->ide.err; case 0x1e8: return p->ide.cnt;
	case 0x1ec: case 0x1f0: case 0x1f4: case 0x1f8: return p->ide.lba[(o - 0x1ec) / 4];
	case 0x1fc: p->ide.irq = 0; return second ? 0 : p->ide.st;
	case 0x3f8: return second ? 0 : p->ide.st;
	case 0x400: v = p->ide.dctl; p->ide.dctl &= 0x7fffffff; return v;
	case 0x408: return p->ide.dlen; case 0x40c: return p->ide.daddr;
	}
	return o < sizeof p->eide ? p->eide[o / 4] : 0;
}
static void ide_write(ipod_t *p, uint32_t o, uint32_t v) {
	uint32_t was;
	if (o < sizeof p->eide) p->eide[o / 4] = v;
	switch (o) {
	case 0x1e0:
		if (p->ide.mode != ID_WRITE || p->ide.dma) { note(p, 0xc30001e0, v, 1); break; }
		p->ide.buf[p->ide.idx] = v; p->ide.buf[p->ide.idx + 1] = v >> 8;
		if ((p->ide.idx += 2) == 512) ide_next(p);
		break;
	case 0x1e4: p->ide.feat = v; break; case 0x1e8: p->ide.cnt = v; break;
	case 0x1ec: case 0x1f0: case 0x1f4: case 0x1f8: p->ide.lba[(o - 0x1ec) / 4] = v; break;
	case 0x1fc: ide_cmd(p, (uint8_t)v); break;
	case 0x3f8:
		if (BIT(p->ide.ctl, 2) && !BIT(v, 2)) { p->ide.mode = ID_IDLE; p->ide.st = DRDY | DSC; p->ide.err = 1; p->ide.cnt = p->ide.lba[0] = 1; p->ide.lba[1] = p->ide.lba[2] = p->ide.lba[3] = 0; }
		p->ide.ctl = v; break;
	case 0x400: was = p->ide.dctl; p->ide.dctl = v & 0x7fffffff; if (BIT(v, 0) && !BIT(was, 0)) p->ide.dcur = p->ide.daddr, p->ide.dleft = p->ide.dlen + 4; break;
	case 0x408: p->ide.dlen = v & 0xfffffffc; break; case 0x40c: p->ide.daddr = v & ~1u; break;
	}
}

/* ---- moving memory by itself (sound) ---- */
static uint32_t dev_in(arm7_t *s, uint32_t a, int size);
static void dev_out(arm7_t *s, uint32_t a, uint32_t v, int size);
static uint32_t wrapped(uint32_t base, uint32_t at, uint32_t step, uint32_t words) { return words ? base + (at - base + step) % (words * 4) : at + step; }
static void dma_tick(ipod_t *p) {
	for (int i = 0; i < 4; i++) {
		pod_dma_t *d = &p->dma[i]; int n = 64, snd = BIT(d->ctl, 24) && (d->ctl >> 16 & 15) == 2;
		if (!BIT(d->ctl, 31) || !d->left) continue;
		if (snd) { uint64_t due = (p->t - p->snd_t) * 441 / 10000; if (!due) continue; n = due > 512 ? 512 : (int)due; p->snd_t = due > 512 ? p->t : p->snd_t + due * 10000 / 441; }
		uint32_t w = d->apb_seq >> 28 & 7, step = w == 0 ? 1 : w == 1 ? 2 : 4, hw = d->ahb_seq >> 16 & 7, bw = d->apb_seq >> 16 & 7;
		for (; n-- > 0 && BIT(d->ctl, 31); ) {
			arm7_t *s = &p->cpu[0]; int out = BIT(d->ctl, 27); uint32_t from = out ? d->a : d->b, to = out ? d->b : d->a, v = 0, off = (1u << PG) - 1;
			uint8_t *m = s->rd[from >> PG], *k = s->wr[to >> PG];
			if (m) memcpy(&v, m + (from & off), step); else v = dev_in(s, from, (int)step);
			if (k) memcpy(k + (to & off), &v, step), touched(p, k + (to & off), step); else dev_out(s, to, v, (int)step);
			d->a = wrapped(d->ahb, d->a, step, hw ? 16u << hw : 0); d->b = wrapped(d->apb, d->b, step, bw ? 1u << (bw - 1) : 0);
			if (d->left > step) { d->left -= step; continue; }
			if (BIT(d->ctl, 26)) d->ctl &= 0x7fffffff, d->left = 0; else d->a = d->ahb, d->b = d->apb, d->left = (d->ctl & 0xfffc) + 4;
			if (BIT(d->ctl, 30)) d->eoc = 1, p->dma_irq = 1;
		}
	}
}
static uint32_t dma_read(ipod_t *p, uint32_t o) {
	if (o < 0x1000) { uint32_t b = 0; for (int i = 0; i < 4; i++) b |= BIT(p->dma[i].ctl, 31) << (24 + i); return (o & 15) == 4 ? b : (o & 15) == 8 ? 0x081c : p->d6[(0xa000 + (o & 15)) / 4]; }
	pod_dma_t *d = &p->dma[o >> 5 & 3]; uint32_t v = 0;
	switch (o & 0x1f) {
	case 0: return d->ctl;
	case 4: v = (d->ctl & 0x80000000) | (d->eoc ? 0x40000000 : 0) | (d->left & 0xfffc); d->eoc = 0; p->dma_irq = p->dma[0].eoc || p->dma[1].eoc || p->dma[2].eoc || p->dma[3].eoc; return v;
	case 8: case 0xc: case 0x1c: return d->apb_seq; case 0x10: return d->ahb; case 0x14: return d->ahb_seq; case 0x18: return d->apb;
	}
	return 0;
}
static void dma_write(ipod_t *p, uint32_t o, uint32_t v) {
	pod_dma_t *d = &p->dma[o >> 5 & 3]; uint32_t was = d->ctl;
	if (o < 0x1000) { p->d6[(0xa000 + (o & 15)) / 4] = v; return; }
	switch (o & 0x1f) {
	case 0: d->ctl = v; if (BIT(v, 31) && !BIT(was, 31)) d->a = d->ahb, d->b = d->apb, d->left = (v & 0xfffc) + 4, p->snd_t = p->t; break;
	case 8: case 0xc: case 0x1c: d->apb_seq = v; break; case 0x10: d->ahb = v & ~3u; break; case 0x14: d->ahb_seq = v; break; case 0x18: d->apb = (v & 0xfffc) | 0x70000000; break;
	}
}

/* ---- the wheel ---- */
static void wheel_news(ipod_t *p) { p->wheel.has = 1, p->wheel.st |= 0x04000000, p->wheel.rings++; p->wheel.off = p->wheel.line ? p->t + 3000 : 0; /* (a line that may be another part's: only a short ring) */ }
int ipod_ring(ipod_t *p, int w) { int l = w ? w : 32 + IRQ_WHEEL; p->wheel.line = w, p->wheel.has = 0; lines(p); return l > 31 ? BIT(p->on[0][0], IRQ_HI) && BIT(p->on[0][1], l - 32) : BIT(p->on[0][0], l); }
static void wheel_log(ipod_t *p, arm7_t *s, uint32_t a, uint32_t v, int wr) {
	uint32_t pc = s->r[15] - (s->t ? 2 : 4), i, n = p->wlogs; int c = s == &p->cpu[1];
	for (i = 1; i <= 6 && i <= n; i++) { uint32_t k = n - i; pod_wlog_t *q = &p->wlog[k < 50 ? k : 50 + (k - 50) % 40]; if (q->pc == pc && q->at == a && q->v == v && q->wr == wr) { q->n++; return; } }
	pod_wlog_t *q = &p->wlog[n < 50 ? n : 50 + (n - 50) % 40]; p->wlogs++;
	q->us = (uint32_t)p->t, q->pc = pc, q->at = a, q->v = v, q->n = 1, q->wr = (uint8_t)wr, q->cpu = (uint8_t)c;
}
static uint32_t wheel_read(ipod_t *p) {
	uint32_t c = p->wheel.cmd, w = p->wheel.keys; int off = !p->wheel.hold;
	p->wheel.cmd = 0, p->wheel.heard = p->wheel.told;
	if ((c & 0x8000ffff) == 0x8000023a && !(p->way & WAY_PLAIN)) return 0x8000023a | w << 16;
	return (off ? 0x8000001a : 0) | w << 8 | (uint32_t)p->wheel.pos << 16 | (p->wheel.touch ? 0x40000000 : 0);
}
void ipod_keys(ipod_t *p, int keys, int touch, int pos) {
	if (p->wheel.keys == keys && p->wheel.touch == touch && p->wheel.pos == pos) return;
	p->wheel.keys = keys & 31; p->wheel.touch = !!touch; p->wheel.pos = (uint8_t)(((pos % 96) + 96) % 96); p->wheel.told++, wheel_news(p); lines(p);
}
void ipod_hold(ipod_t *p, int on) { p->wheel.hold = !!on; gpio_up(p, 0); wheel_news(p); lines(p); }

/* ---- who lives where ---- */
static uint32_t in32(ipod_t *p, uint32_t a) {
	uint32_t o = a & 0xffff; int c = p->cur;
	switch (a >> 16) {
	case 0x6400: if (o >= 0x4000 && o < 0x4200) return int_read(p, o - 0x4000); break;
	case 0x6000:
		if (o < 0x1000) return c ? 0xaaaaaaaa : 0x55555555;
		if (o == 0x1000) { p->mbox_irq[c] = 0; return p->mbox; }
		if (o >= 0x1010 && o < 0x1030) { int q = o >= 0x1020, i = o >> 2 & 3; if (!i) p->mbox_irq[q] = 0; return p->queue[q][i]; }
		if (o >= 0x4000 && o < 0x4200) return int_read(p, o - 0x4000);
		switch (o) {
		case 0x5000: return p->tim[0].cfg; case 0x5008: return p->tim[1].cfg;
		case 0x5004: case 0x500c: { int i = o == 0x500c; p->tim[i].irq = 0; return p->tim[i].due > p->t ? (uint32_t)(p->tim[i].due - p->t) : 0; }
		case 0x5010: if (p->now) p->t = p->now(p); return (uint32_t)p->t;
		case 0x5014: { uint32_t r = p->rtc, s = (uint32_t)((p->t - p->rtc_at) / 1000000) + (r & 63) + 60 * ((r >> 8 & 63) + 60 * ((r >> 16 & 31) + 24 * (r >> 24 & 63))); return s % 60 | s / 60 % 60 << 8 | s / 3600 % 24 << 16 | s / 86400 % 64 << 24; }
		case 0x6038: p->d6[o / 4] = p->d6[o / 4] * 1103515245u + 12345u; return p->d6[o / 4] >> 16;
		case 0x603c: return p->d6[o / 4] | 0x80000000;
		case 0x7000: return p->ctl[0]; case 0x7004: return p->ctl[1];
		case 0xc000: return p->d6[o / 4] & 0x12;
		}
		if (o >= 0xa000 && o < 0xc000) return dma_read(p, o - 0xa000);
		if (o >= 0xd000 && o < 0xda00) return gpio_read(p, o & 0x7ff);
		if (o >= 0xf000 && o < 0xf120) return p->d6[(0xf000 + (o & 0x1f)) / 4];
		return p->d6[o / 4];
	case 0x7000:
		switch (o) {
		case 0x0000: return '2' << 24 | '0' << 16 | 'D' << 8 | ' ';
		case 0x0004: return 'P' << 24 | 'P' << 16 | '5' << 8 | '0';
		case 0x0028: return p->d7[o / 4] | 0x80; case 0x0030: return p->d7[o / 4] | 0x08000000; case 0x003c: return p->d7[o / 4] | 0x80000000;
		case 0x280c: return (p->d7[o / 4] & 0xffff) | 16 << 16;
		case 0x3000: return 0;
		case 0x3008: case 0x3010: {
			uint16_t v = o == 0x3008 ? p->lcd.r[4] & 0x7f : p->lcd.ir == 0 ? 0x0753 : p->lcd.ir == 0x12 ? p->lcd.px[p->lcd.ac] : p->lcd.r[p->lcd.ir & 31];
			if (p->lcd.rhi >= 0) { v = (uint16_t)p->lcd.rhi; p->lcd.rhi = -1; return v; }
			p->lcd.rhi = v & 255; return v >> 8; }
		case 0x6000: case 0x6040: return 0; case 0x6014: case 0x6054: return 0x60;
		case 0xc000: return p->d7[o / 4] & 0x7f; case 0xc004: return p->i2c.a[0]; case 0xc008: return p->i2c.a[1];
		case 0xc00c: case 0xc010: case 0xc014: case 0xc018: return p->i2c.data[(o - 0xc00c) / 4];
		case 0xc01c: return 0;
		case 0xc100: return p->d7[o / 4] & 0x7fffffff; /* bit 31: go. It's done at once */
		case 0xc104: return p->way & WAY_LATCH ? (p->d7[o / 4] & ~0x0c000000u) | p->wheel.st : p->d7[o / 4] | 0x04000000; case 0xc140: return wheel_read(p);
		}
		return p->d7[o / 4];
	case 0xc300: return ide_read(p, o);
	case 0xc500: if (o < 0x200) return o == 0x184 ? 0 : p->usb[o / 4] | (o == 0x1a4 ? 0x900 : 0); break;
	case 0xc600: if (o < 0x200) return p->fw[(o == 0x54 || o == 0x84 || o == 0x8c || o == 0xe4 || (o >= 0x180 && (o & 0x1f) == 4) ? o - 4 : o) / 4]; break;
	case 0xf000:
		if (o >= 0xf000 && o < 0xf040) return p->map[c][(o - 0xf000) / 8][o >> 2 & 1];
		if (o >= 0xf040 && o < 0xf050) return p->cache[c][(o - 0xf040) / 4];
		return 0;
	}
	note(p, a, 0, 0); return 0;
}
static void rst_note(ipod_t *p, uint32_t v) { /* who asks for a restart: the places on its stack that come after a call */
	pod_rst_t *q = &p->rst[p->resets & 7]; arm7_t *s = &p->cpu[p->cur]; uint32_t w, x, i;
	if (p->resets++ > 7) return;
	q->us = (uint32_t)p->t, q->pc = s->r[15] - (s->t ? 2 : 4), q->v = v, q->cpu = p->cur, q->n = 0; memcpy(q->r, s->r, 16); q->back[q->n++] = s->r[14];
	for (i = 0; i < 400 && q->n < 14; i++) if (ipod_peek(p, p->cur, s->r[13] + 4 * i, &w) && !(w & 3) && w > 4 && ipod_peek(p, p->cur, w - 4, &x) && (x >> 24 & 15) == 11 && x >> 28 != 15) q->back[q->n++] = w;
}
static void out32(ipod_t *p, uint32_t a, uint32_t v) {
	uint32_t o = a & 0xffff; int c = p->cur;
	switch (a >> 16) {
	case 0x6400: if (o >= 0x4000 && o < 0x4200) { int_write(p, o - 0x4000, v); return; } break;
	case 0x6000:
		p->d6[o / 4] = v;
		if (o == 0x1004 || o == 0x1008) { if (o == 0x1004) p->mbox |= v; else p->mbox &= ~v; p->mbox_irq[!c] = 1; }
		else if (o >= 0x1010 && o < 0x1030) { int q = o >= 0x1020, i = o >> 2 & 3; p->queue[q][i] = v; if (!i) p->mbox_irq[q] = 1; }
		else if (o >= 0x4000 && o < 0x4200) int_write(p, o - 0x4000, v);
		else if (o == 0x5000 || o == 0x5008) tim_write(p, o == 0x5008, v);
		else if (o == 0x5014) p->rtc = v, p->rtc_at = p->t;
		else if (o == 0x6004) { if (BIT(v, 2)) rst_note(p, v); if (BIT(v, 2) && !(p->way & WAY_GOON)) p->reset = 1, stop(p, "it asked for a restart", v); }
		else if (o == 0x7000 || o == 0x7004) cpu_ctl(p, o == 0x7004, v);
		else if (o >= 0xa000 && o < 0xc000) dma_write(p, o - 0xa000, v);
		else if (o == 0xc000) p->cpu[0].vec = p->cpu[1].vec = BIT(v, 4) ? p->d6 + 0xf000 / 4 : NULL;
		else if (o >= 0xd000 && o < 0xda00) gpio_write(p, o & 0xfff, v);
		else if (o >= 0xf000 && o < 0xf120) p->d6[(0xf000 + (o & 0x1f)) / 4] = v;
		return;
	case 0x7000:
		p->d7[o / 4] = v;
		switch (o) {
		case 0x2840: if (p->snd_w - p->snd_r < POD_SOUND) p->snd[p->snd_w++ % POD_SOUND] = v; break;
		case 0x3008: case 0x3010:
			if (p->lcd.hi < 0) { p->lcd.hi = v & 255; break; }
			v = (uint32_t)p->lcd.hi << 8 | (v & 255); p->lcd.hi = -1;
			if (o == 0x3008) p->lcd.ir = (uint16_t)v; else lcd_put(p, (uint16_t)v);
			break;
		case 0x6000: case 0x6040: if (p->said < (int)sizeof p->say - 1) p->say[p->said++] = (char)v; break;
		case 0xa000: if (BIT(v, 31) && v & 0xff0000) p->clicks++; break;
		case 0xc000: if (BIT(v, 7)) i2c_go(p, v); break;
		case 0xc004: case 0xc008: p->i2c.a[o == 0xc008] = (uint8_t)v; break;
		case 0xc00c: case 0xc010: case 0xc014: case 0xc018: p->i2c.data[(o - 0xc00c) / 4] = (uint8_t)v; break;
		case 0xc100: p->wheel.has = 0; break;
		case 0xc104: p->wheel.st &= ~v; if ((p->way & WAY_LATCH) && BIT(v, 26)) p->wheel.has = 0; break;
		case 0xc120: if (BIT(v, 31)) p->wheel.cmd = v, wheel_news(p), p->wheel.st |= 0x08000000; break;
		case 0xc140: p->wheel.cmd = 0; p->wheel.has = 0; break;
		}
		return;
	case 0xc300: ide_write(p, o, v); return;
	case 0xc500: if (o < 0x200) { p->usb[o / 4] = o == 0x140 ? v & ~2u : o == 0x1b0 || o == 0x1b4 ? 0 : v; return; } break;
	case 0xc600:
		if (o >= 0x200) break;
		if (o == 0x50 || o == 0x80 || o == 0x88 || o == 0xe0 || (o >= 0x180 && (o & 0x1f) == 0)) p->fw[o / 4] = (p->fw[o / 4] | v) & (o == 0x50 ? ~0x10000u : ~0u);
		else if (o == 0x54 || o == 0x84 || o == 0x8c || o == 0xe4 || (o >= 0x180 && (o & 0x1f) == 4)) p->fw[o / 4 - 1] &= ~v;
		else if (o == 0xec) p->fw[o / 4] = BIT(v, 15) ? (v & 0xf00) | (v & 0xf00) << 16 | 0x80000000 : v & ~0x4000u;
		else p->fw[o / 4] = v;
		return;
	case 0xf000:
		if (o >= 0xf000 && o < 0xf040) { p->map[c][(o - 0xf000) / 8][o >> 2 & 1] = v; remap(p, c); }
		else if (o >= 0xf040 && o < 0xf050) p->cache[c][(o - 0xf040) / 4] = v;
		return;
	}
	note(p, a, v, 1);
}
int ipod_peek(ipod_t *p, int c, uint32_t a, uint32_t *v) { uint8_t *m = p->cpu[c].rd[a >> PG]; if (!m) return 0; memcpy(v, m + (a & 0xfffc), 4); return 1; }
/* what it asks its parts, each place once, in order */
static void tr_io(ipod_t *p, arm7_t *s, uint32_t a, uint32_t v, int wr) {
	pod_trace_t *t = p->trace; uint32_t pc = s->r[15] - (s->t ? 2 : 4); int i, c = s == &p->cpu[1];
	for (i = t->ios - 1; i >= 0; i--) if (t->io[i].pc == pc && t->io[i].at == a && t->io[i].wr == wr && t->io[i].cpu == c) { t->io[i].n++, t->io[i].last = v; return; }
	if (t->ios < POD_IO) { pod_io_t *q = &t->io[t->ios++]; q->pc = pc, q->at = a, q->v = q->last = v, q->n = 1, q->wr = (uint8_t)wr, q->cpu = (uint8_t)c, q->us = (uint32_t)p->t; }
}
static void tr_text(ipod_t *p, int c, uint32_t a) { /* a text it hands to one of its functions */
	pod_trace_t *t = p->trace; char s[60]; int n = 0, i; uint32_t v;
	if (a < 0x100) return;
	for (; n < 59; n++) { if (!ipod_peek(p, c, a + (uint32_t)n, &v)) return; s[n] = (char)(v >> (8 * ((a + (uint32_t)n) & 3))); if (s[n] == '\n' && n) { s[n] = ' '; continue; } if (s[n] < 32 || s[n] > 126) break; }
	if (n < 5 || (n < 59 && s[n])) return;
	s[n] = 0; for (i = 0; i < t->ss; i++) if (!strcmp(t->s[i].s, s)) return;
	i = t->ss < POD_TEXTS ? t->ss++ : POD_TEXTS - 1; t->s[i].pc = p->cpu[c].r[14], memcpy(t->s[i].s, s, 60);
}
static int tr_run(ipod_t *p, int c, int steps) {
	arm7_t *s = &p->cpu[c]; pod_trace_t *t = p->trace; int k, i, r;
	for (k = 0; k < steps; k += r) {
		uint32_t pc = s->r[15], lr = s->r[14]; int w = s->t ? 2 : 4;
		if (!(r = arm7_run(s, 1)) || s->bad || p->stop) return k + r;
		if (s->r[15] == pc + (uint32_t)w) continue;
		if (s->r[14] != lr) tr_text(p, c, s->r[0]), tr_text(p, c, s->r[1]);
		for (i = 1; i <= 40 && (uint32_t)i <= t->js; i++) { pod_jump_t *q = &t->j[(t->js - (uint32_t)i) % POD_JUMPS]; if (q->from == pc && q->to == s->r[15] && q->cpu == c) { q->n++; break; } }
		if (i > 40 || (uint32_t)i > t->js) { pod_jump_t *q = &t->j[t->js++ % POD_JUMPS]; q->from = pc, q->to = s->r[15], q->n = 1, q->cpu = (uint8_t)c; }
	}
	return k;
}
static uint32_t dev_in(arm7_t *s, uint32_t a, int size) {
	ipod_t *p = s->user; p->cur = s == &p->cpu[1];
	uint32_t v = in32(p, a & ~3u) >> (8 * (a & 3));
	if (p->trace) tr_io(p, s, a, v, 0);
	if ((a & ~0xffu) == 0x7000c100) wheel_log(p, s, a, v, 0);
	lines(p); return size == 1 ? v & 0xff : size == 2 ? v & 0xffff : v;
}
static void dev_out(arm7_t *s, uint32_t a, uint32_t v, int size) {
	ipod_t *p = s->user; p->cur = s == &p->cpu[1];
	if (p->trace) tr_io(p, s, a, v, 1);
	if ((a & ~0xffu) == 0x7000c100 || ((a & ~0x4000000u) - 0x60004124 < 8 && BIT(v, IRQ_WHEEL))) wheel_log(p, s, a, v, 1); /* (and its interrupt: on, off) */
	out32(p, a & ~3u, (size == 1 ? v & 0xff : size == 2 ? v & 0xffff : v) << (8 * (a & 3)));
	lines(p);
}

/* ---- running ---- */
static uint64_t first(uint64_t a, uint64_t b) { return b && b < a ? b : a; }
void ipod_run(ipod_t *p, uint32_t us) {
	uint64_t end = p->t + us;
	while (p->t < end && !p->stop) {
		int ran = 0, far = p->quick && (p->cpu[0].halt || p->cpu[1].halt) ? p->quick : 1;
		for (int c = 0; c < 2; c++) if (!p->cpu[c].halt) {
			ran += p->trace && !p->quick ? tr_run(p, c, p->slice * far) : fast_run(&p->cpu[c], p->slice * far);
			if (p->cpu[c].bad) { p->cur = c; stop(p, p->cpu[c].bad, p->cpu[c].bad_pc); return; }
		}
		if (p->now) { uint64_t n = p->now(p); if (n > p->t) p->t = n; }
		else if (ran) p->t += (uint64_t)(p->tick * far);
		if (!ran) { /* both asleep: on to the next thing that can wake them */
			uint64_t n = first(first(first(first(end, p->tim[0].due), p->tim[1].due), p->wake[0]), p->wake[1]);
			if (p->ide.mode == ID_BUSY) n = first(n, p->ide.due);
			for (int i = 0; i < 4; i++) if (BIT(p->dma[i].ctl, 31)) n = first(n, p->t + 1000);
			if (n > p->t) { if (p->rest) p->rest(p, (uint32_t)(n - p->t)); if (p->now) { uint64_t k = p->now(p); if (k > p->t) p->t = k; } else p->t = n; }
		}
		if (p->wheel.off && p->t >= p->wheel.off) p->wheel.off = 0, p->wheel.has = 0;
		tim_tick(p); ide_tick(p); dma_tick(p); lines(p);
	}
}
int ipod_call(ipod_t *p, uint32_t f) {
	arm7_t *s = &p->cpu[0]; uint32_t r[16], n = s->n, z = s->z, cf = s->c, v = s->v, i = s->i, fq = s->f, t = s->t, md = s->mode, ctl = p->ctl[0], w = 0; uint64_t wake = p->wake[0]; int k, naps = 0, ok = 0;
	if (!s->halt || p->stop) return 0;
	if (f < POD_RAM && s->rd[f >> PG] != p->ram + (f & ~65535u)) f |= 0x10000000; /* (its software may live at the other name of that memory) */
	memcpy(r, s->r, sizeof r); s->i = s->f = 1, s->t = 0, s->halt = 0, p->ctl[0] = 0, p->wake[0] = 0; s->r[0] = s->r[1] = s->r[2] = s->r[3] = 0, s->r[13] = (s->r[13] & ~7u) - 64, s->r[14] = 0xfffffff0, s->r[15] = f;
	for (k = 0; k < 3000000 && !p->stop && !s->bad; k++) {
		if (s->r[15] == 0xfffffff0) { ok = 1; break; }
		if (!arm7_run(s, 1)) { if (++naps > 200) break; if (p->wake[0] > p->t) p->t = p->wake[0]; else p->t += 1000; tim_tick(p), ide_tick(p); p->ctl[0] &= 0x1fffffff, p->wake[0] = 0, s->halt = p->stop; }
		if (!(++w & 15)) p->t++, tim_tick(p), ide_tick(p), dma_tick(p), lines(p);
	}
	if (p->stop || s->bad) return -1;
	memcpy(s->r, r, sizeof r); s->n = n, s->z = z, s->c = cf, s->v = v, s->i = i, s->f = fq, s->t = t, s->mode = md; p->ctl[0] = ctl, p->wake[0] = wake, s->halt = 1; lines(p);
	return ok ? 1 : -1;
}
ipod_t *ipod_new(int fd, uint32_t sectors) {
	ipod_t *p = calloc(1, sizeof *p);
	if (!p) return NULL;
	if (!(p->ram = valloc(POD_ALL))) { ipod_free(p); return NULL; } /* (at a page's start: fast.c) */
	memset(p->ram, 0, POD_ALL);
	p->iram = p->ram + POD_RAM; p->rom = p->iram + POD_IRAM;
	p->slice = 40; p->tick = 1; p->ide.fd = fd; p->ide.sectors = sectors; p->ide.st = DRDY | DSC; p->lcd.hi = p->lcd.rhi = -1; p->i2c.r[0x38] = 4;
	for (int i = 0; i < 8; i++) p->d6[0xf000 / 4 + i] = (uint32_t)i * 4;
	for (int c = 0; c < 2; c++) { arm7_reset(&p->cpu[c]); p->cpu[c].in = dev_in; p->cpu[c].out = dev_out; p->cpu[c].user = p; p->cpu[c].who = c; remap(p, c); }
	return p;
}
void ipod_free(ipod_t *p) { if (p) { free(p->ram); free(p->seen); free(p); } }

void ipod_keep(const ipod_t *p, pod_kept_t *k) { memcpy(k->pcf, p->i2c.r, 256); memcpy(k->note, p->iram + 0x17f00, sizeof k->note); k->rtc = p->rtc; k->resets = p->resets; }
void ipod_again(ipod_t *p, const pod_kept_t *k) { memcpy(p->i2c.r, k->pcf, 256); memcpy(p->iram + 0x17f00, k->note, sizeof k->note); p->rtc = k->rtc; p->resets = k->resets; }
static uint32_t le(const uint8_t *b) { return (uint32_t)b[0] | (uint32_t)b[1] << 8 | (uint32_t)b[2] << 16 | (uint32_t)b[3] << 24; }
static void put(uint8_t *b, uint32_t v) { b[0] = v; b[1] = v >> 8; b[2] = v >> 16; b[3] = v >> 24; }
/* What the real iPod's little start program leaves behind: the software in memory and a note about the model. */
const char *ipod_load(ipod_t *p, int fd) {
	uint8_t h[12], e[40]; uint32_t dir, k;
	if (pread(fd, h, 12, 0x100) != 12) return "too short";
	if (memcmp(h, "]ih[", 4)) return "not an iPod software file";
	if ((h[10] | h[11] << 8) != 3) return "a kind we don't know";
	dir = le(h + 4) + 0x200;
	for (k = 0; k < 16; k++) {
		if (pread(fd, e, 40, (off_t)dir + 40 * k) != 40 || !le(e)) return "no system in it";
		if (!memcmp(e + 4, "soso", 4)) break;
	}
	if (k == 16) return "no system in it";
	uint32_t at = le(e + 12) + 0x200, len = le(e + 16), addr = le(e + 20), entry = le(e + 24);
	if (!len || len > POD_RAM || entry >= len) return "a strange size";
	for (uint32_t d = 0; d < len; ) { ssize_t n = pread(fd, p->ram + d, len - d, (off_t)at + d); if (n <= 0) return "cut off"; d += (uint32_t)n; }
	p->soft = len; if (p->flip && p->flip + 4 <= len && !(p->flip & 3)) put(p->ram + p->flip, p->flip_to), p->flipped = 1;
	uint32_t hw = p->way & WAY_HW13 ? 0x50013 : 0x50014;
	memcpy(p->rom + 0x2000, "gfCS", 4); put(p->rom + 0x2084, hw);
	if (p->way & WAY_ROM) { /* the list: 24 bytes, then a name and 16 bytes for each */
		static const char *const n[] = {"mNrS", "dIwF", "dIwH", "cdoC", "rVwS", "rVwH", "#doM"}; int i;
		put(p->rom + 0x2004, 24 + 7 * 20), put(p->rom + 0x200c, 0x10001), put(p->rom + 0x2014, 7);
		for (i = 0; i < 7; i++) memcpy(p->rom + 0x2018 + 20 * i, n[i], 4);
	}
	uint8_t *s = p->iram + 0xff18;
	if (p->way & WAY_FIRST) wheel_news(p);
	put(p->iram + 0x17f1c, 0x4000ff18); memcpy(s, "IsyS", 4); put(s + 4, 0x184); put(s + 0x128, hw);
	if (!(p->way & WAY_LESS)) { put(s + 0x48, hw), put(s + 0x68, 0), put(s + 0x6c, POD_ROM), put(s + 0x7c, 0x10000000), put(s + 0x80, POD_RAM), put(s + 0xa4, 0x40000000), put(s + 0xa8, 96 << 10); /* where its memories are */
	memcpy(s + 0x60, "hslF", 4), memcpy(s + 0x74, "mrdS", 4), memcpy(s + 0x9c, "marI", 4); }
	p->gpio[0].en = 0x20; gpio_up(p, 0);
	for (int c = 0; c < 2; c++) { p->cpu[c].r[15] = addr + entry; p->cpu[c].bank[2][0] = 0x40017bfc; }
	return NULL;
}
