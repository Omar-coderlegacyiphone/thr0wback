/* A pretend iPod (4th generation, black and white, click wheel) around our pretend chip. Our own code.
   How the parts behave was learned from Rockbox, iPodLinux and the notes in daniel5151/clicky. */
#ifndef IPOD_H
#define IPOD_H
#include "arm7.h"
#define POD_W 160
#define POD_H 128
#define POD_RAM (32 << 20)
#define POD_IRAM (128 << 10)
#define POD_ROM (1 << 20)
#define POD_ALL (POD_RAM + POD_IRAM + POD_ROM) /* one piece */
#define POD_NOTES 96
#define POD_SOUND 16384
enum { POD_ACTION = 1, POD_RIGHT = 2, POD_LEFT = 4, POD_PLAY = 8, POD_MENU = 16 };

typedef struct { uint32_t at, pc, v; uint16_t n; uint8_t wr, cpu; } pod_note_t; /* asked for something we don't have */
typedef struct { uint32_t ctl, apb_seq, ahb, ahb_seq, apb, a, b, left; int eoc; } pod_dma_t;

typedef struct { uint32_t pc, at, v, last, n, us; uint8_t wr, cpu; } pod_io_t;
typedef struct { uint32_t from, to, n; uint8_t cpu; } pod_jump_t;
typedef struct { uint32_t pc; char s[60]; } pod_text_t;
#define POD_IO 700
#define POD_JUMPS 256
#define POD_TEXTS 80
typedef struct { pod_io_t io[POD_IO]; int ios; pod_jump_t j[POD_JUMPS]; uint32_t js; pod_text_t s[POD_TEXTS]; int ss; uint32_t pc, lr, r[2][16]; } pod_trace_t; /* what it did, step by step */

enum { WAY_TIME = 1, WAY_GOON = 2, WAY_HW13 = 4, WAY_ROM = 8, WAY_LATCH = 16, WAY_PLAIN = 32, WAY_FIRST = 64, WAY_LESS = 128, WAY_CABLE = 256 }; /* (128: a shorter note about the model; 256: a charger is in) */ /* its time goes slower; a restart is ignored; the other model number; a full list in its start chip; the wheel: its "ready" goes off when told; an order gets a normal answer; it speaks first */
#define POD_WAYS 511
typedef struct { uint32_t us, pc, r[4], v, back[14]; int cpu, n; } pod_rst_t; /* it asked for a restart: from where (the calls) */
#define POD_WLOG 90
typedef struct { uint32_t us, pc, at, v, n; uint8_t wr, cpu; } pod_wlog_t;
typedef struct ipod {
	arm7_t cpu[2];
	uint8_t *ram, *iram, *rom;
	uint32_t d6[0x4000], d7[0x4000], usb[0x80], fw[0x80], eide[0x110]; /* what was written, for the simple parts */
	uint64_t t, epoch;                  /* microseconds since the start; the date then (seconds) */
	int slice, tick;                    /* steps in one go, and how many microseconds they take */
	int quick;                          /* one chip asleep: the other goes this many times as far in one go (0: not) */
	uint32_t (*now)(struct ipod *);     /* real microseconds since the start, or NULL: counted from the steps */
	void (*rest)(struct ipod *, uint32_t us); /* both chips sleep */
	/* chips asleep, and until when (0: only an interrupt) */
	uint32_t ctl[2]; uint64_t wake[2];
	uint32_t map[2][8][2], cache[2][4];
	uint32_t on[2][2], prio[2][2], force[2]; /* interrupts: [chip][low/high] */
	uint32_t line[2], mbox_irq[2], mbox, queue[2][4];
	struct { uint32_t cfg; uint64_t due; int irq; } tim[2];
	uint32_t rtc; uint64_t rtc_at;
	struct { uint8_t en, oe, ov, iv, st, ie, lv; } gpio[12];
	struct { uint8_t data[4], a[2], reg, pick, r[256]; } i2c;
	struct { uint32_t cmd, st, told, heard, rings; int has, line; uint64_t off; uint8_t keys, touch, pos, hold; } wheel; /* told: changes; heard: it read them after; line: 0: its own (40), or another one to try */
	pod_wlog_t wlog[POD_WLOG]; uint32_t wlogs; /* what it asks the wheel: the first 50, then the last 40 */
	struct { uint16_t ir, ac, r[0x20], px[0x1080]; int hi, rhi; uint64_t writes; } lcd;
	struct {
		int fd; uint32_t sectors;
		uint8_t feat, cnt, lba[4], st, err, ctl, multi, buf[512];
		int mode, next, dma, left, idx, block, irq; uint64_t due, reads, wrote;
		uint32_t dctl, dlen, daddr, dcur, dleft;
	} ide;
	pod_dma_t dma[4]; int dma_irq;
	uint32_t snd[POD_SOUND], snd_w, snd_r; uint64_t snd_t;
	uint64_t clicks;                    /* the little speaker was asked to click */
	int reset, stop, off, way, resets; pod_rst_t rst[8]; uint32_t soft, flip, flip_to, flipped; /* its software: how long; one step of it changed: where, into what */
	uint8_t *seen;
	 char why[96];
	pod_trace_t *trace;
	pod_note_t note[POD_NOTES]; int notes, cur;
	char say[2048]; int said;
} ipod_t;

ipod_t *ipod_new(int disk_fd, uint32_t sectors);
void ipod_free(ipod_t *);
int ipod_peek(ipod_t *, int chip, uint32_t at, uint32_t *v); /* its memory: 1 fine */
typedef struct { uint8_t pcf[256], note[0x18]; uint32_t rtc; int resets; } pod_kept_t; /* what a real one still knows after a restart: power chip, clock, a note */
void ipod_keep(const ipod_t *, pod_kept_t *);
void ipod_again(ipod_t *, const pod_kept_t *);
const char *ipod_load(ipod_t *, int fd);   /* an iPod software file ("[hi]"); NULL: fine, or what is wrong */
void ipod_run(ipod_t *, uint32_t us);
int ipod_call(ipod_t *, uint32_t f);         /* while chip 0 sleeps: it does one of its own functions; 1: done, 0: not now, -1: it never came back */
void ipod_keys(ipod_t *, int keys, int touch, int pos); /* pos 0..95, clockwise */
void ipod_hold(ipod_t *, int on);
int ipod_ring(ipod_t *, int line);           /* the wheel rings on this interrupt (0: its own); 1: it listens there */
void ipod_screen(ipod_t *, uint8_t *shade);  /* POD_W * POD_H, 0 black .. 3 white */
#endif
