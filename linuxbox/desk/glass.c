/* glass keys [on|off]: linuxbox's keyboard on the glass: there or away (no word: the other of the two). It asks the glass page (glass.h) */
#include "../glass.h"
#include <fcntl.h>
#include <stdint.h>
#include <string.h>
#include <sys/mman.h>
int main(int argc, char **argv) {
	int f = open("/dev/mem", O_RDWR | O_SYNC); volatile uint32_t *g = f < 0 ? MAP_FAILED : mmap(0, 4096, PROT_READ | PROT_WRITE, MAP_SHARED, f, GLASS_AT);
	if (g == MAP_FAILED || g[G_SIGN / 4] != GLASS_SIGN || argc < 2 || strcmp(argv[1], "keys")) return 1;
	g[G_KEYS / 4] = argc < 3 ? 2 : !strcmp(argv[2], "on");
	return 0;
}
