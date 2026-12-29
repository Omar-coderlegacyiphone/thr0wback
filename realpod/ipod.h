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
	struct { uint32_t cmd; int has; uint8_t keys, touch, pos, hold; } wheel;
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
	int reset, stop; char why[96];
	pod_note_t note[POD_NOTES]; int notes, cur;
	char say[2048]; int said;
} ipod_t;

ipod_t *ipod_new(int disk_fd, uint32_t sectors);
void ipod_free(ipod_t *);
const char *ipod_load(ipod_t *, int fd);   /* an iPod software file ("[hi]"); NULL: fine, or what is wrong */
void ipod_run(ipod_t *, uint32_t us);
void ipod_keys(ipod_t *, int keys, int touch, int pos); /* pos 0..95, clockwise */
void ipod_hold(ipod_t *, int on);
void ipod_screen(ipod_t *, uint8_t *shade);  /* POD_W * POD_H, 0 black .. 3 white */
#endif
