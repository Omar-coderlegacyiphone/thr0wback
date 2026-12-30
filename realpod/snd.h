/* the iPod's buzz and click on the iPhone (3.0.6): snd.c */
#ifndef SND_H
#define SND_H
#include <stdint.h>
#include <stddef.h>
const char *snd_start(const char *folder, unsigned ms); /* NULL: fine; or what's missing (then it stays quiet). ms: how long a buzz is */
enum { SND_PRESS, SND_LETGO, SND_WHEEL };
void snd_buzz(uint64_t us, int kind);      /* a press, a let-go, or a step of the wheel */
void snd_say(char *out, size_t n);
void snd_click(uint64_t us);               /* the iPod clicked */
void snd_end(void);
void snd_count(unsigned *buzzes, unsigned *clicks);
#endif
