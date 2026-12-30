/* snake: a small game for the Linux in Thr0wback. Arrows or w a s d; q ends it. */
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>
#define MAXC 2400
static struct termios was; static int raw_on;
static void back(void) { if (raw_on) tcsetattr(0, TCSANOW, &was), raw_on = 0; printf("\033[0m\033[?25h\033[2J\033[H"); fflush(stdout); }
static void stop(int s) { (void)s; back(); _exit(0); }
int main(void) {
	static int sx[MAXC], sy[MAXC]; static unsigned char map[60][120]; struct winsize w; struct termios t; int best = 0, W = 26, H = 18; FILE *f; char name[200];
	if (!ioctl(1, TIOCGWINSZ, &w) && w.ws_col > 20 && w.ws_row > 8) W = w.ws_col / 2 - 1, H = w.ws_row - 3;
	if (W > 60) W = 60;
	if (H > 40) H = 40;
	snprintf(name, sizeof name, "%s/.snake", getenv("HOME") ? getenv("HOME") : "/tmp");
	if ((f = fopen(name, "r"))) { if (fscanf(f, "%d", &best) != 1) best = 0; fclose(f); }
	if (tcgetattr(0, &was)) return puts("snake needs a screen"), 1;
	t = was, t.c_lflag &= ~(ICANON | ECHO), t.c_cc[VMIN] = 0, t.c_cc[VTIME] = 0; tcsetattr(0, TCSANOW, &t), raw_on = 1;
	signal(SIGINT, stop), signal(SIGTERM, stop), signal(SIGHUP, stop); srand((unsigned)time(NULL) ^ (unsigned)getpid());
	for (;;) {
		int len = 4, dx = 1, dy = 0, head = 3, i, x, y, fx = 0, fy = 0, dead = 0, score = 0, grow = 0, ms = 170; char c;
		memset(map, 0, sizeof map); printf("\033[0m\033[?25l\033[2J\033[H");
		printf("\033[1;32m snake\033[0m  arrows: turn   q: quit   best %d\r\n", best);
		for (y = 0; y < H; y++) for (x = 0; x < W; x++) if (!x || !y || x == W - 1 || y == H - 1) map[y][x] = 9, printf("\033[%d;%dH\033[44m  ", y + 2, x * 2 + 1);
		for (i = 0; i < len; i++) sx[i] = 3 + i, sy[i] = H / 2, map[H / 2][3 + i] = 1, printf("\033[%d;%dH\033[42m  ", H / 2 + 2, (3 + i) * 2 + 1);
#define FOOD do { do fx = 1 + rand() % (W - 2), fy = 1 + rand() % (H - 2); while (map[fy][fx]); map[fy][fx] = 2; printf("\033[%d;%dH\033[41m  ", fy + 2, fx * 2 + 1); } while (0)
		FOOD;
		while (!dead) {
			int nx = dx, ny = dy, e = 0; struct timespec a, b; struct pollfd p = {0, POLLIN, 0}; long left = ms;
			printf("\033[0m\033[%d;1H score %d ", H + 2, score); fflush(stdout);
			clock_gettime(CLOCK_MONOTONIC, &a);
			while (left > 0 && poll(&p, 1, (int)left) >= 0) {
				while (read(0, &c, 1) == 1) {
					if (c == 'q') { back(); printf("score %d, best %d\n", score, best > score ? best : score); goto end; }
					if (c == 27) { e = 1; continue; }
					if (e == 1 && (c == '[' || c == 'O')) { e = 2; continue; }
					if (e == 2) c = c == 'A' ? 'w' : c == 'B' ? 's' : c == 'C' ? 'd' : c == 'D' ? 'a' : 0;
					e = 0;
					if (c == 'w' && !dy) nx = 0, ny = -1; else if (c == 's' && !dy) nx = 0, ny = 1; else if (c == 'a' && !dx) nx = -1, ny = 0; else if (c == 'd' && !dx) nx = 1, ny = 0;
				}
				clock_gettime(CLOCK_MONOTONIC, &b); left = ms - ((b.tv_sec - a.tv_sec) * 1000 + (b.tv_nsec - a.tv_nsec) / 1000000);
			}
			dx = nx, dy = ny; x = sx[head] + dx, y = sy[head] + dy;
			if (map[y][x] == 2) { score++, grow += 2; if (ms > 70) ms -= 3; if (score > best) best = score; map[y][x] = 0; FOOD; }
			if (grow && len < MAXC - 1) grow--, len++;
			else { int tl = (head - len + 1 + MAXC) % MAXC; map[sy[tl]][sx[tl]] = 0; printf("\033[%d;%dH\033[0m  ", sy[tl] + 2, sx[tl] * 2 + 1); }
			if (map[y][x] == 1 || map[y][x] == 9) { dead = 1; break; }
			head = (head + 1) % MAXC, sx[head] = x, sy[head] = y, map[y][x] = 1;
			printf("\033[%d;%dH\033[42m  ", y + 2, x * 2 + 1);
		}
		if ((f = fopen(name, "w"))) fprintf(f, "%d\n", best), fclose(f);
		printf("\033[0m\033[%d;1H\033[1;33m score %d.\033[0m Return: again, q: quit ", H + 2, score); fflush(stdout);
		for (;;) { struct pollfd p = {0, POLLIN, 0}; poll(&p, 1, -1); if (read(0, &c, 1) != 1) continue; if (c == 'q') { back(); printf("score %d, best %d\n", score, best); goto end; } if (c == '\n' || c == '\r' || c == ' ') break; }
	}
end:
	if ((f = fopen(name, "w"))) fprintf(f, "%d\n", best), fclose(f);
	return 0;
}
