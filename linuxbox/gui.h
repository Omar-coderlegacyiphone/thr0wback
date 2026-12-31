/* linuxbox's desktop on the glass: the picture Linux's X server draws (320x480), doubled; the finger becomes a mouse */
#ifndef GUI_H
#define GUI_H
#include "cpu.h"
void gui_new(cpu_t *c, void (*tick)(void));
int gui_turn(void);                  /* what's on the glass now changed: 1 the desktop, 0 the text, -1 the same as before */
int gui_on(void);
int gui_keys(void);                  /* 1: the keyboard is there */
void gui_touch(int kind, int x, int y, uint64_t us);
void gui_time(uint64_t us);
void gui_key(int k);                 /* a letter, or an arrow (glass.h) */
int gui_draw(int *y0, int *y1);
#endif
