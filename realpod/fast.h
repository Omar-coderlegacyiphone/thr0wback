/* The iPod's code on this phone's own chip. Our own code. */
#ifndef FAST_H
#define FAST_H
#include "arm7.h"
int fast_can(void);                        /* may memory be code here? 0 no, 1 yes, 2 yes and written at the same time (asked in a program of its own) */
int fast_on(int how, uint8_t *mem, uint32_t size); /* mem: all of the iPod's memory, in one piece; 1: on */
void fast_off(void);
int fast_run(arm7_t *, int steps);         /* arm7_run's way; the pretend chip if it's off */
void fast_say(char *out, int n);           /* how it went */
int fast_where(uint32_t pc, uint32_t *key); /* a crash at pc: -1 not in its pieces, or how far into the piece of key */
#endif
