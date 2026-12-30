# linuxbox's text screen against pyte's: term.py <the program from term.c> <how many>
import random, subprocess, sys, pyte
bad = 0; N = int(sys.argv[2]); R = random.Random(7)
def piece():
    k = R.randrange(20); n = R.randrange(0, 12); E = '\033['
    if k < 6: return ''.join(R.choice('abcdefghijklmnopqrstuvwxyz XYZ0123') for _ in range(R.randrange(1, 70))) + R.choice(['\r', E + '%d;%dH' % (R.randrange(1, 23), R.randrange(1, 40))]) # (pyte does the right edge another way)
    if k < 9: return '\r\n' * R.randrange(1, 4)
    if k == 9: return E + '%d;%dH' % (R.randrange(1, 23), R.randrange(1, 54))
    if k == 10: return E + '%d%s' % (n, R.choice('ABCD'))
    if k == 11: return E + str(R.randrange(3)) + R.choice('JK')
    if k == 12: return E + str(R.randrange(1, 9)) + R.choice('LM')
    if k == 13: return E + str(R.randrange(1, 9)) + R.choice('P@X')
    if k == 14: a = R.randrange(1, 18); return E + '%d;%dr' % (a, R.randrange(a + 1, 23))
    if k == 15: return '\033M' * R.randrange(1, 4)
    if k == 16: return E + '%d;%dm' % (R.choice([0, 1, 7]), R.randrange(30, 48))
    if k == 17: return R.choice(['\b', '\t', '\r', '\0337', '\033D', E + '%dG' % R.randrange(1, 54), E + '%dd' % R.randrange(1, 23)])
    if k == 18: return E + '1;22r' # (pyte stays where it is after the short way; Linux goes to the corner)
    return R.choice([E + '4h' + 'ins' + E + '4l', '\r\033D', '\u2014\u00e9'.encode().decode()])
class Scr(pyte.Screen): # where pyte isn't what Linux does: up and down outside the part that moves; the place after L and M
    def lim(self): return self.margins or pyte.screens.Margins(0, self.lines - 1)
    def cursor_up(self, n=None): t = self.lim().top; self.cursor.y = max(self.cursor.y - (n or 1), t if self.cursor.y >= t else 0)
    def cursor_down(self, n=None): b = self.lim().bottom; self.cursor.y = min(self.cursor.y + (n or 1), b if self.cursor.y <= b else self.lines - 1)
    def insert_lines(self, n=None): x = self.cursor.x; super().insert_lines(n); self.cursor.x = x
    def delete_lines(self, n=None): # (pyte's own leaves old text where an empty line moves in)
        l = self.lim(); y = self.cursor.y
        if not l.top <= y <= l.bottom: return
        for k in range(y, l.bottom + 1):
            a = self.buffer.pop(k + (n or 1), None) if k + (n or 1) <= l.bottom else None; self.buffer.pop(k, None)
            if a is not None: self.buffer[k] = a
def same(s):
    t = Scr(53, 22); st = pyte.Stream(t); st.feed(s)
    o = subprocess.run([sys.argv[1]], input=s.encode(), capture_output=True).stdout.decode().split('\n')[:22]
    w = [''.join(c if ord(c) < 127 else '~' for c in l).rstrip() for l in t.display]; o = [l.rstrip() for l in o]
    return o == w, o, w
for i in range(N):
    p = [piece() for _ in range(60)]
    if same(''.join(p))[0]: continue
    bad += 1
    if bad > 3: continue
    k = 0
    while k < len(p): # the smallest that's still not the same
        if not same(''.join(p[:k] + p[k + 1:]))[0]: p = p[:k] + p[k + 1:]
        else: k += 1
    _, o, w = same(''.join(p)); print('BAD', i, p); [print('%2d %-54s|%s' % (y, o[y], w[y])) for y in range(22) if o[y] != w[y]]
print('term: %d screens, %d not the same' % (N, bad)); sys.exit(bool(bad))
