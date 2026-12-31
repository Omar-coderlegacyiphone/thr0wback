# linuxbox's desktop with a finger: desk.py <program> <system> <work folder> [slower: 2 waits twice as long]; checks what's on the glass and what's on its disk after, and leaves pictures (.png)
import os, struct, subprocess, sys, time
from PIL import Image
prog, system, work = map(os.path.abspath, sys.argv[1:4]); slow = float(sys.argv[4]) if len(sys.argv) > 4 else 1; os.makedirs(work, exist_ok=True); os.chdir(work); bad = []; n = 0
for f in ('home.img', 'pic', 'pipe', 'log'):
    if os.path.exists(f): os.unlink(f)
os.mkfifo('pipe')
def check(ok, what):
    global n; n += 1
    if not ok: bad.append(what); print('BAD:', what)
def nap(t): time.sleep(t * slow)
assert subprocess.run([prog, 'make', '.', system], stdout=subprocess.DEVNULL).returncode == 0
r = subprocess.Popen([prog, 'run', '.', system, 'pic', 'pipe', 'log', 'desk'], stdout=subprocess.DEVNULL)
while not os.path.exists('pic') or os.path.getsize('pic') < 64: time.sleep(.02)
p = os.open('pipe', os.O_WRONLY); ax, ay = 240., 160.
def glass(k, x, y): os.write(p, struct.pack('<IiffI', 0x48435554, k, x / 639, y / 959, 0))
def side(k, x, y): glass(k, 639 - y, x) # the phone on its side: 960x640
def go(px, py, x, y, most): # the finger slides till the arrow is at x, y (the same sums as gui.c's)
    global ax, ay
    for _ in range(400):
        t = [max(-most, min(most, round(e / .75) or (1 if e > .5 else -1 if e < -.5 else 0))) if abs(e) >= .7 else 0 for e in (x - ax, y - ay)]
        if not (20 < px + t[0] < 940): t[0] = 0
        if not (20 < py + t[1] < 330): t[1] = 0
        if t == [0, 0]: break
        px += t[0]; py += t[1]; side(2, px, py); v = abs(t[0]) + abs(t[1]); k = .55 if v < 8 else .55 + (v - 8) * .022 if v < 40 else 1.25
        ax = max(0, min(479, ax + t[0] * k)); ay = max(0, min(319, ay + t[1] * k)); time.sleep(.004)
    return px, py
def move(x, y):
    global ax, ay
    while abs(x - ax) > 1 or abs(y - ay) > 1:
        side(1, 480, 200); side(2, 486, 206); ax = min(479, ax + 6 * .638); ay = min(319, ay + 6 * .638); e = go(486, 206, x, y, 20); side(3, *e); time.sleep(.02)
    nap(.05)
def tap(): side(1, 480, 200); time.sleep(.03); side(3, 480, 200)
def click(x, y, wait=.4): move(x, y); tap(); nap(.3 + wait)
def right(x, y): move(x, y); side(1, 480, 200); time.sleep(.65); side(3, 480, 200); nap(.4)
def drag(x, y, x1, y1): move(x, y); tap(); time.sleep(.04); side(1, 480, 170); e = go(480, 170, x1, y1, 6); time.sleep(.05); side(3, *e); nap(.5)
P = [["qwertyuiop", "asdfghjkl", "zxcvbnm"], ["1234567890", "-/:;()$&@\"", ".,?!'*="], ["[]{}#%^*+=", "_\\|~<>`$&@", ".,?!'/-"]]; page = 0; desk = True
def key(x, row):
    for k in (1, 3): side(k, x * 1.5, 363 + row * 55 + 27) if desk else glass(k, x, 560 + row * 79 + 39); time.sleep(.012)
def typ(s):
    global page
    for c in s:
        if c in ' ,.\n': key({' ': 295, ',': 142, '.': 448, '\n': 560}[c], 4); page = 0 if c == ' ' else page; continue
        q = next(q for q in [page, 0, 1, 2] if any(c in w for w in P[q]))
        if q == 0 and page: key(55, 4)
        if q and not page: key(55, 4); page = 1
        if q == 2 and page == 1 or q == 1 and page == 2: key(46, 3)
        page = q; w = next(w for w in P[q] if c in w); i = w.index(c); u = P[q].index(w); key(i * 64 + 32 if u == 0 else (640 - len(w) * 64) // 2 + i * 64 + 32 if u == 1 else 96 + i * 64 + 32, 1 + u)
def look(name):
    global im
    b = open('pic', 'rb').read()[64:]; im = Image.frombytes('RGB', (640, 960), b, 'raw', 'BGRX').transpose(Image.ROTATE_90); im.save(name + '.png'); return im
def dot(x, y): return im.getpixel((x * 2, y * 2))
def near(a, b, d=12): return all(abs(i - j) <= d for i, j in zip(a, b))
def till(f, what, most=20): # looks again and again till it's there
    t = time.time()
    while time.time() - t < most * slow:
        look('now')
        if f(): break
        time.sleep(.1)
    check(f(), what); return time.time() - t
BAR, DOCK = (29, 29, 29), lambda i: (22, 26 + 36 * i + 18)
t = till(lambda: near(dot(200, 3), BAR) and dot(250, 270) == (255, 255, 255), 'the desktop, with its first page'); print('the desktop after %.1f s' % t); nap(.6); look('1-welcome')
click(431, 34); look('2-closed'); check(dot(250, 270) != (255, 255, 255), 'the first page is away'); check(near(dot(3, 300), (34, 20, 36)), 'the dock')
# notes, with the keyboard
click(*DOCK(2)); till(lambda: near(dot(100, 317), (62, 72, 80), 30) or dot(75, 160) == (255, 255, 255), 'notes'); nap(.5); typ('omar was here\n(6*7) = 42!'); nap(1.8); look('3-notes'); check(near(im.getpixel((900, 24)), (0, 0, 0), 255), 'the bar')
# terminal
click(*DOCK(1)); till(lambda: dot(300, 170) == (0x30, 0x0a, 0x24), 'terminal'); nap(1); typ('echo desk-$((6*7)) > t; uname -srm >> t; seq 1 40\n'); nap(.7); look('4-terminal')
# the keyboard away, paint: an orange line
click(424, 12); click(*DOCK(3)); till(lambda: dot(200, 250) == (255, 255, 255) and near(dot(424, 101), (0xe9, 0x54, 0x20)), 'paint'); nap(.3); click(424, 101); drag(100, 100, 300, 220); nap(2); look('5-paint'); check(near(dot(150, 150), (0xe9, 0x54, 0x20)), 'its line on the glass')
# files: the first page is deleted; the right button
click(*DOCK(0)); till(lambda: near(dot(98, 75), (0xe8, 0xe8, 0xe8), 30), 'files'); nap(.5); look('6-files'); right(250, 91 + 26 * 3 + 12); look('7-ask'); check(near(dot(100, 91 + 26 * 3 + 5), (0xc7, 0x16, 0x2b)), 'it asks first'); tap(); nap(.6); look('8-deleted')
drag(200, 51, 230, 150); look('9-dragged'); check(near(dot(200, 45), (0x2b, 0x2b, 0x2b)) is False, 'a window is dragged')
# all the programs, and the rest of them
for i, name in ((4, 'calc'), (5, 'blocks'), (6, 'system'), (7, 'mines'), (8, 'snake'), (9, 'eyes')):
    click(30, 12, .3); look('grid'); check(near(dot(60, 316), (31, 17, 37), 14), 'all the programs'); a = im; click(44 + 18 + 80 * (i % 5) + 40, 64 + 110 * (i // 5) + 40, 1.6); look('a-' + name); check(im.tobytes() != a.tobytes(), name)
check(r.poll() is None, 'still on')
# the text screen, and the desktop again
click(460, 12); click(400, 46, 0); till(lambda: im.getpixel((20, 630)) == (16, 20, 24), 'the text screen'); nap(.5); look('b-text'); desk = False; page = 0; typ('echo text > u\nstartx\n'); t = till(lambda: near(dot(200, 3), BAR) and near(dot(3, 300), (34, 20, 36)), 'the desktop again'); print('again after %.1f s' % t); nap(.6); desk = True; ax, ay = 240., 160.
# the finger the other way: where it touches
click(388, 12); look('c-finger'); side(1, 44, 160); time.sleep(.05); side(3, 44, 160); till(lambda: dot(300, 170) == (0x30, 0x0a, 0x24), 'a touch on the dock: the terminal'); nap(1); page = 0; typ('ls /desk/bin > v; poweroff\n')
try: rc = r.wait(25 * slow)
except subprocess.TimeoutExpired: rc = -1; r.kill()
check(rc == 0, 'the end: %d' % rc); log = open('log').read(); print(log[-600:]); check('it switched itself off' in log, 'its last word')
def cat(f): return subprocess.run(['/usr/sbin/debugfs', '-R', 'cat /' + f, 'home.img'], capture_output=True).stdout
check(subprocess.run(['/usr/sbin/e2fsck', '-fn', 'home.img'], capture_output=True).returncode == 0, 'its disk is whole')
check(cat('notes.txt') == b'omar was here\n(6*7) = 42!', 'notes.txt: %r' % cat('notes.txt')); check(cat('t').startswith(b'desk-42\nLinux 6.'), 't: %r' % cat('t')); check(cat('u') == b'text\n', 'u'); check(b'Xlinuxbox' in cat('v'), 'v'); check(cat('welcome.txt') == b'', 'the first page is deleted')
b = cat('paint.ppm'); o = len(b) - 330 * 262 * 3; check(o > 0 and near(b[o + (93 * 330 + 101) * 3:][:3], (0xe9, 0x54, 0x20)) and b[-3:] == b'\xff\xff\xff', "paint.ppm: the line's color")
print('desk: %d tests, %d bad' % (n, len(bad))); sys.exit(bool(bad))
