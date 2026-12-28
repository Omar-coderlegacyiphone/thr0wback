#!/usr/bin/env python3
"""sb-fast.dylib from the released sb.dylib: only SW_PERIOD changes, 18000 to 16666.67 us (55 to 60 redraws a second, the
screen's own; 2.91 had 16000: about 62, it still blinked). The compiler put 18000 * 1000 / 8 = 2250000 in the code twice (movw + movt
each). 2083334 is the least that gives 400000 of the clock's ticks (24 million a second): 60.000. Sign it after (ldid -S).
Use: python3 -I fast.py sb.dylib sb-fast.dylib"""
import struct, sys

def dec(h):
    a, c = h
    return ((a & 15) << 12) | ((a >> 10 & 1) << 11) | ((c >> 12 & 7) << 8) | (c & 255)

def enc(h, v):
    a, c = h
    return (a & 0xfbf0) | (v >> 12 & 15) | ((v >> 11 & 1) << 10), (c & 0x8f00) | ((v >> 8 & 7) << 12) | (v & 255)

OLD, NEW = 2250000, 2083334
b = bytearray(open(sys.argv[1], 'rb').read())
for off, half in ((0x15654, 0), (0x15660, 16), (0x15d00, 0), (0x15d04, 16)):
    h = struct.unpack_from('<HH', b, off)
    assert h[0] & 0xfbf0 == (0xf2c0 if half else 0xf240) and dec(h) == OLD >> half & 0xffff, 'not the sb.dylib this is for'
    struct.pack_into('<HH', b, off, *enc(h, NEW >> half & 0xffff))
open(sys.argv[2], 'wb').write(b)
