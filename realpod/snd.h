/* the iPod's buzz and click on the iPhone (3.0.6): snd.c */
#ifndef SND_H
#define SND_H
#include <stdint.h>
const char *snd_start(const char *folder); /* NULL: fine; or what's missing (then it stays quiet) */
void snd_buzz(uint64_t us, unsigned ms);   /* a press or a let-go */
void snd_time(uint64_t us);                /* often: ends a buzz on time */
void snd_click(uint64_t us);               /* the iPod clicked */
void snd_end(void);
void snd_count(unsigned *buzzes, unsigned *clicks);
#endif
