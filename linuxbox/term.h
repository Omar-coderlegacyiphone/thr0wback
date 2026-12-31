/* linuxbox's text screen (what a "linux" terminal does) and its keyboard on the glass */
#ifndef TERM_H
#define TERM_H
#include <stdint.h>
#define W 640
#define H 960
#ifdef TERM_DESK /* the desktop's Terminal (desk/): any size, and it draws by itself */
extern int term_rows, term_cols;
#define ROWS term_rows
#define COLS term_cols
#define ROWSMAX 40
#define COLSMAX 90
void term_size(int rows, int cols);
int term_row(int y, uint16_t *g, uint8_t *fg, uint8_t *bg); /* what's in a row; 1: it changed since the last time */
int term_cursor(int *x, int *y);     /* 1: it shows */
uint32_t term_color(int c);
#else
#define COLS 53
#define ROWS 22
#define ROWSMAX ROWS
#define COLSMAX COLS
#endif
#define TX 2
#define TY 10
#define KY 552 /* where the keyboard starts */
#define SW 960 /* the keyboard on its side, for the desktop */
#define SH 280
extern uint32_t kbd_side[SW * SH];
extern uint32_t fb[W * H];
void term_new(void (*answer)(int));  /* answer: bytes it says back */
void term_out(uint8_t b);
void term_text(const char *s);
int term_look(int lines);            /* look back (up is more); gives how far back it is now */
int term_apps(void);                 /* 1: the arrow keys in the other way (ESC O) */
int term_draw(int *y0, int *y1);     /* draws what changed; 1: rows y0 to y1 changed */
void term_all(void);                 /* draw all of it again */
char *term_line(int y, char *out);   /* (the tests) */
/* the keyboard: kind 1 down, 2 moved, 3 up; it types with key() */
void kbd_new(void (*key)(int), void (*tick)(void));
void kbd_touch(int kind, int x, int y, uint64_t us);
void kbd_time(uint64_t us);
void kbd_raw(int on);                /* 1: for the desktop: on its side (kbd_side), and an arrow is one code (glass.h) */
void kbd_all(void);                  /* draw all of it again */
int kbd_draw(int *y0, int *y1);
int kbd_where(const char *name, int *x, int *y); /* (the tests) */
#endif
