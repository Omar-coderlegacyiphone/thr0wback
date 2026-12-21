/* sys/disk.h isn't shipped in the public iPhoneOS SDK (it's a private/BSD
 * header). DKIOCGETBLOCKSIZE is a long-standing, stable Darwin ioctl
 * constant, unchanged across macOS/iOS releases; declared here instead of
 * sourced from Apple's own (currently unreachable) published xnu headers. */
#include <sys/ioctl.h>
#ifndef DKIOCGETBLOCKSIZE
#define DKIOCGETBLOCKSIZE _IOR('d', 24, uint32_t)
#endif
extern int fsctl(const char *, unsigned long, void *, unsigned int);
