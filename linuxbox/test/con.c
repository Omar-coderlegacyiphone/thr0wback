/* linuxbox without a screen: con <kernel> <programs> <parts> <disk> <seconds> [text to type, \n for return, \t<n> waits n s]...: what it says goes to stdout */
#include "../cpu.h"
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <unistd.h>
static uint64_t now(void) { static struct timeval a; struct timeval n; gettimeofday(&n, NULL); if (!a.tv_sec) a = n; return (uint64_t)(n.tv_sec - a.tv_sec) * 1000000u + (uint64_t)n.tv_usec - (uint64_t)a.tv_usec; }
static void out(uint8_t b) { putchar(b); if (b == '\n') fflush(stdout); }
int main(int argc, char **argv) {
	static cpu_t c; const char *bad = "no room"; struct stat st; int fd, k = 6; uint64_t us, base = 0, end, idle = 0; struct timeval tv;
	if (argc < 6) return 2;
	fd = open(argv[4], O_RDWR); if (fd >= 0) fstat(fd, &st); else st.st_size = 0;
	if (cpu_new(&c, now, out, fd, (uint64_t)st.st_size, open("desktop.img", O_RDONLY), 1 << 30) || (bad = cpu_load(&c, argv[1], argv[2], argv[3]))) return printf("BAD: %s\n", bad), 1;
	gettimeofday(&tv, NULL); c.epoch_us = (int64_t)tv.tv_sec * 1000000 + tv.tv_usec;
	end = (uint64_t)(atof(argv[5]) * 1e6);
	while ((us = now()) < end && !c.off) {
		cpu_run(&c, 4000);
		if (c.wfi) { uint64_t a = now(); usleep(1000); idle += now() - a; }
		if (k < argc && us >= base) { char *p = argv[k++]; if (!strncmp(p, "\\t", 2)) base = us + (uint64_t)(atof(p + 2) * 1e6); else for (; *p; p++) if (p[0] == '\\' && p[1] == 'n') cpu_key(&c, '\n'), p++; else if (p[0] == '\\' && p[1] == 'b') cpu_key(&c, -1), p++; else cpu_key(&c, (uint8_t)*p); }
	}
	fflush(stdout);
	fprintf(stderr, "end: off %d, %.2f s (%.2f idle), %.1f million jumps, %.1f million steps; disk %u read, %u written; at %x\n", c.off, us / 1e6, idle / 1e6, c.jumps / 1e6, c.steps / 1e6, c.blk[0].reads + c.blk[1].reads, c.blk[0].writes, c.pc);
	cpu_free(&c); return c.off ? 0 : 3;
}
