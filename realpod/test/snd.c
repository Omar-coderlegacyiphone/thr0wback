/* the buzz rules (snd.c), on Linux: cc -Wall test/snd.c snd.c -lpthread && SND_LOG=1 ./a.out <folder> */
#include "../snd.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>
static int bad, ok;
static void chk(const char *n, int c) { if (c) ok++; else bad++, printf("BAD %s\n", n); }
int main(int argc, char **argv) {
	unsigned b, c; struct stat st; char p[600], q[200];
	uint64_t t;
	if (argc < 2) return 2;
	chk("start", snd_start(argv[1], 30) == NULL);
	snprintf(p, sizeof p, "%s/click.wav", argv[1]); chk("click file", !stat(p, &st) && st.st_size == 44 + 176 * 2);
	/* a press, held, then let go: two buzzes */
	snd_buzz(0, SND_PRESS); snd_buzz(400000, SND_LETGO);
	snd_count(&b, &c); chk("held: 2 buzzes", b == 2);
	/* a quick tap: one buzz */
	snd_buzz(1000000, SND_PRESS); snd_buzz(1080000, SND_LETGO);
	snd_count(&b, &c); chk("tap: 1 buzz", b == 3);
	/* a wheel button (only the let-go): one */
	snd_buzz(2000000, SND_LETGO);
	snd_count(&b, &c); chk("wheel button: 1", b == 4);
	/* a swipe: a step every 20 ms for 1 s: about 11 buzzes, not 50 */
	for (t = 3000000; t < 4000000; t += 20000) snd_buzz(t, SND_WHEEL);
	snd_count(&b, &c); chk("swipe: about 10", b - 4 >= 9 && b - 4 <= 12);
	/* in real time: 5 presses, 0.2 s apart: each one cut off after 30 ms */
	usleep(100000); snd_say(q, sizeof q); { const char *x = strstr(q, "buzzes of 30 ms, "); int was = x ? atoi(x + 17) : -1, k;
	for (k = 0; k < 5; k++) { snd_buzz(10000000 + (uint64_t)k * 200000, SND_PRESS); usleep(200000); }
	snd_say(q, sizeof q); x = strstr(q, "buzzes of 30 ms, "); chk("5 cut off", x && atoi(x + 17) == was + 5); chk("on time", strstr(q, "at most ") && atoi(strstr(q, "at most ") + 8) <= 10); }
	/* clicks: not more than one in 15 ms */
	for (t = 15000000; t < 15100000; t += 5000) snd_click(t);
	snd_count(&b, &c); chk("clicks", c >= 6 && c <= 7);
	/* the timer cut each one off, on time */
	usleep(120000);
	snd_say(q, sizeof q); printf("%s\n", q);
	snd_end();
	printf("snd ok %d bad %d\n", ok, bad);
	return bad != 0;
}
