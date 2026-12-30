/* Which parts of the iPod's software were done, and who should have switched the wheel on? Our own code. */
#ifndef LOOK_H
#define LOOK_H
#include "ipod.h"
typedef struct { uint32_t at, was, to, goal; } look_flip_t; /* one step that skips a part: where, what it is, what makes it go there; that part */
#define LOOK_FLIPS 8
int look_on(ipod_t *);           /* writes down which steps are done from now on */
void look_clear(ipod_t *);       /* (a new list) */
int look_did(ipod_t *, uint32_t a);
int look_wheel(ipod_t *, char *o, int n, look_flip_t *f, int *fs, uint32_t *never, int *nevers); /* (never: those that were never done) */      /* all that talks to the wheel, and who calls it; how many letters */
int look_new(ipod_t *, const uint8_t *before, uint32_t handler, char *o, int n); /* what was done now that isn't in "before" */
uint32_t look_top(ipod_t *, uint32_t a);  /* the function a is in */
int look_calls(ipod_t *, char *o, int n); /* who asked for a restart */
#endif
