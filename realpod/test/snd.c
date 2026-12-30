/* the buzz rules (snd.c), on Linux: cc -Wall test/snd.c snd.c && SND_LOG=1 ./a.out <folder> */
#include "../snd.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
static int bad, ok;
static void chk(const char *n, int c) { if (c) ok++; else bad++, printf("BAD %s\n", n); }
int main(int argc, char **argv) {
	unsigned b, c; struct stat st; char p[600];
	uint64_t t;
	if (argc < 2) return 2;
	chk("start", snd_start(argv[1]) == NULL);
	snprintf(p, sizeof p, "%s/click.wav", argv[1]); chk("click file", !stat(p, &st) && st.st_size == 44 + 176 * 2);
	/* a press, held, then let go: two buzzes */
	snd_buzz(0, 60); for (t = 0; t <= 400000; t += 5000) snd_time(t);
	snd_buzz(400000, 60); for (t = 400000; t <= 600000; t += 5000) snd_time(t);
	snd_count(&b, &c); chk("held: 2 buzzes", b == 2);
	/* a quick tap: the let-go comes while it buzzes: one buzz, a bit longer */
	snd_buzz(1000000, 60); snd_time(1020000); snd_buzz(1040000, 60); snd_time(1070000); snd_time(1095000);
	snd_count(&b, &c); chk("tap: still 1 more", b == 3);
	snd_time(1100000);
	/* the let-go just after the buzz ended: on again, still counted as one */
	snd_buzz(2000000, 60); snd_time(2060000); snd_buzz(2090000, 60); for (t = 2090000; t <= 2300000; t += 5000) snd_time(t);
	snd_count(&b, &c); chk("just after: 1 more", b == 4);
	/* a wheel button: one 120 ms buzz */
	snd_buzz(3000000, 120); for (t = 3000000; t <= 3300000; t += 5000) snd_time(t);
	snd_count(&b, &c); chk("wheel button: 1", b == 5);
	/* clicks: not more than one in 15 ms */
	for (t = 4000000; t < 4100000; t += 5000) snd_click(t);
	snd_count(&b, &c); chk("clicks", c >= 6 && c <= 7);
	snd_end();
	printf("snd ok %d bad %d\n", ok, bad);
	return bad != 0;
}
