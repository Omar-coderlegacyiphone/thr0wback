/* linuxbox's glass, for programs in its Linux (the X server, "glass"): a page of registers at GLASS_AT, the picture in /dev/fb0,
 * and the mouse and keys as 6 bytes each on /dev/ttyS1. The desktop lies on its side, like a PC's screen (Home on the right), and is
 * half as big as the glass: each dot is 2x2. */
#ifndef GLASS_H
#define GLASS_H
#define GLASS_AT 0x10002000u
#define GLASS_SIGN 0x53414c47u /* "GLAS" */
#define GW 480
#define GH 320
#define GBAR 24 /* the bar on top: always on the glass */
enum { G_SIGN = 0x00, G_SIZE = 0x04 /* width << 16 | height */, G_ON = 0x08 /* 1: the desktop is on, 0: the text */, G_COLS = 0x0c /* write: columns changed, first << 16 | after the last */,
	G_TOP = 0x10 /* write: where the window that's typed in is: first row << 16 | after the last; 0: none */, G_KEYS = 0x14 /* the keyboard: 0 away, 1 there, 2 the other of the two */,
	G_CLICK = 0x18 /* write: a click */, G_MOUSE = 0x1c /* the finger: 1 it moves the arrow, like a laptop's, 0 it's where it touches, 2 the other of the two */ };
/* the records on /dev/ttyS1: the mouse: 'P', buttons (1 left, 4 right), x low, x high, y low, y high. A key: 'K', a letter or one of these, 1 = with ctrl, 0, 0, 0 */
enum { GK_UP = 128, GK_DOWN, GK_RIGHT, GK_LEFT };
#endif
