/* Makes the pretend iPod's disk: the iPod's own way ("WinPod"): a small part with its software, then a FAT32 part for the rest. */
#include "disk.h"
#include <fcntl.h>
#include <stdint.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
static void p16(uint8_t *b, uint32_t v) { b[0] = v; b[1] = v >> 8; }
static void p32(uint8_t *b, uint32_t v) { p16(b, v); p16(b + 2, v >> 16); }
static int at(int fd, uint32_t sector, const void *b, size_t n) { return pwrite(fd, b, n, (off_t)sector * 512) != (ssize_t)n; }
const char *pod_disk(const char *software, const char *disk) {
	static uint8_t b[65536]; struct stat st; ssize_t n; off_t o = 0; const char *bad = NULL;
	int in = open(software, O_RDONLY), fd; uint32_t first = 2048, second, size = 65536 * 2 * (POD_DISK_MB / 64), fat, k;
	if (in < 0 || fstat(in, &st) || st.st_size < 0x4400 || st.st_size > 32 << 20) { if (in >= 0) close(in); return "the iPod's software isn't there"; }
	if ((fd = open(disk, O_RDWR | O_CREAT | O_TRUNC, 0600)) < 0) { close(in); return "can't make its disk"; }
	second = first + (uint32_t)((st.st_size + 511) / 512); if (second < 12288) second = 12288; second = (second + 63) & ~63u;
	/* all of it is written (iOS 4's disks have no holes) */
	memset(b, 0, sizeof b);
	for (k = 0; k < size && !bad; k += 128) if (at(fd, k, b, sizeof b)) bad = "no room for its disk";
	while (!bad && (n = pread(in, b, sizeof b, o)) > 0) { if (pwrite(fd, b, (size_t)n, (off_t)first * 512 + o) != n) bad = "can't write its disk"; o += n; }
	if (!bad && o != st.st_size) bad = "can't read the iPod's software";
	/* its list of parts: "aupd" (the update of the iPod's start chip) is marked as done: there is no such chip */
	if (!bad && pread(fd, b, 512, (off_t)first * 512 + 0x100) == 512) {
		uint32_t dir = (uint32_t)b[4] | (uint32_t)b[5] << 8 | (uint32_t)b[6] << 16; dir += 0x200;
		if (memcmp(b, "]ih[", 4) || pread(fd, b, 512, (off_t)first * 512 + dir) != 512) bad = "not an iPod software file";
		for (k = 0; k < 12 && !bad; k++) if (!memcmp(b + 40 * k + 4, "dpua", 4)) { b[40 * k + 8] = 1; if (pwrite(fd, b, 512, (off_t)first * 512 + dir) != 512) bad = "can't write its disk"; }
	}
	/* the list of the two parts */
	memset(b, 0, 512); b[446] = 0x80; p32(b + 446 + 8, first); p32(b + 446 + 12, second - first);
	b[446 + 16 + 4] = 0x0b; p32(b + 446 + 24, second); p32(b + 446 + 28, size - second); b[510] = 0x55; b[511] = 0xaa;
	if (!bad && at(fd, 0, b, 512)) bad = "can't write its disk";
	/* the empty FAT32 */
	size -= second; fat = (size - 32 + 2 * 129) / 130 + 1; /* 128 clusters of one sector for each sector of a list, two lists */
	memset(b, 0, 1024); memcpy(b, "\xeb\x58\x90MSDOS5.0", 11); p16(b + 11, 512); b[13] = 1; p16(b + 14, 32); b[16] = 2; b[21] = 0xf8; p16(b + 24, 63); p16(b + 26, 255);
	p32(b + 28, second); p32(b + 32, size); p32(b + 36, fat); p32(b + 44, 2); p16(b + 48, 1); p16(b + 50, 6); b[64] = 0x80; b[66] = 0x29; p32(b + 67, 0x20041019); memcpy(b + 71, "IPOD       FAT32   ", 19); b[510] = 0x55; b[511] = 0xaa;
	p32(b + 512, 0x41615252); p32(b + 512 + 484, 0x61417272); p32(b + 512 + 488, size - 32 - 2 * fat - 1); p32(b + 512 + 492, 3); b[1022] = 0x55; b[1023] = 0xaa;
	if (!bad && (at(fd, second, b, 1024) || at(fd, second + 6, b, 1024))) bad = "can't write its disk";
	memset(b, 0, 512); p32(b, 0x0ffffff8); p32(b + 4, 0x0fffffff); p32(b + 8, 0x0fffffff);
	if (!bad && (at(fd, second + 32, b, 512) || at(fd, second + 32 + fat, b, 512))) bad = "can't write its disk";
	memset(b, 0, 512); memcpy(b, "IPOD       \x08", 12);
	if (!bad && at(fd, second + 32 + 2 * fat, b, 512)) bad = "can't write its disk";
	if (!bad && fsync(fd)) bad = "can't save its disk";
	close(in); if (close(fd) && !bad) bad = "can't save its disk";
	if (bad) unlink(disk);
	return bad;
}
