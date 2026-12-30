# makes ../font.h from two Terminus console fonts (OFL 1.1, see OFL.txt): font.py <24x12 .psf.gz> <32x16 .psf.gz> > font.h
import sys, gzip, struct
def psf(n):
    b = gzip.open(n).read(); m, v, hs, fl, cnt, sz, h, w = struct.unpack('<8I', b[:32]); assert m == 0x864ab572
    g = [b[hs + i * sz:hs + (i + 1) * sz] for i in range(cnt)]; u = {}; i = 0
    for e in b[hs + cnt * sz:].split(b'\xff')[:cnt]:
        for c in e.split(b'\xfe')[0].decode('utf8', 'ignore'): u.setdefault(ord(c), i)
        i += 1
    return g, u, w, h, sz // h
def rows(gl, w, h, by): return [int.from_bytes(gl[r * by:r * by + by], 'big') >> (by * 8 - w) for r in range(h)]
want = list(range(32, 127)) + list(range(0xa1, 0x100)) + [0x2013, 0x2014, 0x2018, 0x2019, 0x201c, 0x201d, 0x2022, 0x2026, 0x20ac, 0x2190, 0x2191, 0x2192, 0x2193] + list(range(0x2500, 0x25a0)) + [0x25a0, 0x25c6, 0x25cf, 0x2713]
g, u, w, h, by = psf(sys.argv[1]); assert (w, h) == (12, 24)
want = [c for c in want if c in u]
print("/* the letters, made by sys/font.py from Terminus Font, Copyright (c) 2010 Dimitar Toshkov Zhekov, SIL Open Font License 1.1 (sys/OFL.txt) */\n#include <stdint.h>\n#define FONT_N %d" % len(want))
print('static const uint16_t font_code[FONT_N] = {%s};' % ','.join(map(str, want)))
print('static const uint16_t font_row[FONT_N][24] = {'); [print('{%s},' % ','.join(map(str, rows(g[u[c]], 12, 24, by)))) for c in want]; print('};')
g, u, w, h, by = psf(sys.argv[2]); assert (w, h) == (16, 32)
big = list(range(32, 127)) + [0x2190, 0x2191, 0x2192, 0x2193]
print('#define BIG_N %d\nstatic const uint16_t big_row[BIG_N][32] = { /* 32 to 126, then the arrows: left, up, right, down */' % len(big)); [print('{%s},' % ','.join(map(str, rows(g[u[c]], 16, 32, by)))) for c in big]; print('};')
