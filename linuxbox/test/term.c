/* linuxbox's text screen: reads bytes, prints the 22 lines and where it is; with a number: feeds random bytes too (nothing may break) */
#include "../term.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static char said[4096]; static int sn; static void say(int c) { if (sn < 4000) said[sn++] = (char)c; }
int main(int argc, char **argv) {
	static uint8_t b[1 << 20]; size_t n, i; char l[COLS + 1]; int y, a, c;
	(void)argv;
	if (argc > 1) { srand(5); for (y = 0; y < 300; y++) { term_new(say); for (i = 0; i < 4000; i++) { static const char k[] = "\033[\033[;?0123456789ABCDEFGHJKLMPSTXrmhlsudf@()0M78c\n\r\b\t\016\017\xe2\x94\x80 abc"; term_out(rand() % 9 ? (uint8_t)k[(size_t)rand() % (sizeof k - 1)] : (uint8_t)rand()); if (!(rand() % 50)) term_look(rand() % 9 - 4), term_draw(&a, &c); } } printf("random: fine\n"); return 0; }
	term_new(say); n = fread(b, 1, sizeof b, stdin); for (i = 0; i < n; i++) term_out(b[i]);
	term_draw(&a, &c); for (y = 0; y < ROWS; y++) printf("%s\n", term_line(y, l)); printf("said %.*s\n", sn, said); return 0;
}
