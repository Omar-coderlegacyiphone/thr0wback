/* runs an iPod software file: pod <file> <disk> <seconds x 1000> <picture out> [<at ms>:<keys>:<touch>:<pos> ...] */
#include "../ipod.h"
#include "../fast.h"
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <time.h>
int main(int c, char **v) {
	if (c < 5) return 2;
	int f = open(v[1], O_RDONLY), d = open(v[2], O_RDWR); struct stat st;
	if (f < 0 || d < 0 || fstat(d, &st)) return perror("open"), 2;
	ipod_t *p = ipod_new(d, (uint32_t)(st.st_size / 512)); p->epoch = 1100000000; if (getenv("FAST") && !fast_on(atoi(getenv("FAST")), p->ram, POD_ALL)) return 3;
	if (getenv("SLICE")) p->slice = atoi(getenv("SLICE")), p->tick = p->slice / 40; 
	if (getenv("QUICK")) p->slice = 80, p->tick = 1, p->quick = 5;
	const char *bad = ipod_load(p, f); if (bad) { printf("%s\n", bad); return 1; }
	int ms = atoi(v[3]), k = 5; struct timespec a, b; clock_gettime(CLOCK_MONOTONIC, &a);
	for (int t = 0; t < ms && !p->stop; t++) {
		while (k < c) { int at, keys, touch, pos; if (sscanf(v[k], "%d:%d:%d:%d", &at, &keys, &touch, &pos) != 4 || at > t) break; ipod_keys(p, keys, touch, pos); k++; }
		ipod_run(p, 1000);
	}
	clock_gettime(CLOCK_MONOTONIC, &b);
	double s = (double)(b.tv_sec - a.tv_sec) + (double)(b.tv_nsec - a.tv_nsec) / 1e9;
	printf("%s; %.2f s on the iPod, %.2f s here; %.0f + %.0f million steps; disk: %llu read, %llu written; screen: %llu words\n", p->stop ? p->why : "fine", (double)p->t / 1e6, s,
		(double)p->cpu[0].count / 1e6, (double)p->cpu[1].count / 1e6, (unsigned long long)p->ide.reads, (unsigned long long)p->ide.wrote, (unsigned long long)p->lcd.writes);
	for (int i = 0; i < 2; i++) printf("chip %d: at %08x, status %08x, asleep %08x\n", i, p->cpu[i].r[15], arm7_cpsr(&p->cpu[i]), p->ctl[i]);
	for (int i = 0; i < p->notes; i++) printf("not known: %s %08x (%08x) from %08x, %d times\n", p->note[i].wr ? "write" : "read", p->note[i].at, p->note[i].v, p->note[i].pc, p->note[i].n);
	{ char q[300]; fast_say(q, 300); printf("%s\n", q); }
	if (p->said) printf("it said: %.*s\n", p->said, p->say);
	static uint8_t px[POD_W * POD_H], shade[4] = {0, 0x68, 0xb8, 0xff}; ipod_screen(p, px);
	FILE *o = fopen(v[4], "wb"); if (!o) return 2;
	fprintf(o, "P5 %d %d 255\n", POD_W, POD_H); for (int i = 0; i < POD_W * POD_H; i++) fputc(shade[px[i]], o); fclose(o);
	ipod_free(p); return 0;
}
