# linuxbox run with a finger: glass.py <program> <system> <work folder> ; checks what Linux did, and leaves pictures (.ppm)
import os, struct, subprocess, sys, time, re
prog, system, work = map(os.path.abspath, sys.argv[1:4]); os.makedirs(work, exist_ok=True); os.chdir(work); bad = []; n = 0
W, H, KY = 640, 960, 552
for f in ('home.img', 'pic', 'pipe', 'log'):
    if os.path.exists(f): os.unlink(f)
os.mkfifo('pipe')
def check(ok, what):
    global n; n += 1
    if not ok: bad.append(what); print('BAD:', what)
assert subprocess.run([prog, 'make', '.', system]).returncode == 0
# where the keys are (the same table as kbd.c)
P = [["qwertyuiop", "asdfghjkl", "zxcvbnm"], ["1234567890", "-/:;()$&@\"", ".,?!'*="], ["[]{}#%^*+=", "_\\|~<>`$&@", ".,?!'/-"]]
def rowy(r): return KY + 8 + r * 79 + 39
top = {}; x = 0
for k, w in (('esc', 9), ('tab', 9), ('ctrl', 10), ('T/', 7), ('T-', 7), ('left', 5), ('up', 6), ('down', 6), ('right', 5)): top[k] = (x + w * 5, rowy(0)); x += w * 10
page = 0
def tap(x, y, t=0.012):
    for kind in (1, 3): os.write(p, struct.pack('<IiffI', 0x48435554, kind, x / (W - 1), y / (H - 1), 0)); time.sleep(t)
def key(c):
    global page
    if c in top: return tap(*top[c])
    if c in ('shift', 'sym', 'num2'): return tap(46, rowy(3))
    if c == 'del': return tap(594, rowy(3))
    if c == 'page': return tap(55, rowy(4))
    if c in (' ', ',', '.', '\n'):
        tap({' ': 295, ',': 142, '.': 448, '\n': 560}[c], rowy(4)); page = 0 if c == ' ' else page; return
    if c.isupper(): key_page(0); key('shift'); c = c.lower()
    for pg in ([page] + [q for q in (0, 1, 2) if q != page]):
        for r in range(3):
            if c in P[pg][r]:
                key_page(pg); i = P[pg][r].index(c); n_ = len(P[pg][r])
                return tap((i * 64 + 32) if r == 0 else (640 - n_ * 64) // 2 + i * 64 + 32 if r == 1 else 96 + i * 64 + 32, rowy(1 + r))
    raise KeyError(c)
def key_page(q):
    global page
    if q == page: return
    if q == 0: key('page')
    elif page == 0: key('page'); page = 1
    if q == 2 and page == 1: key('sym')
    if q == 1 and page == 2: key('num2')
    page = q
def typ(s):
    for c in s: key(c)
def ppm(name):
    b = open('pic', 'rb').read(); hd = struct.unpack('<16I', b[:64]); check(len(b) == 64 + W * H * 4 and hd[0] == 0x53314254 and hd[2:5] == (W, H, W * 4), 'the picture ' + name)
    d = b[64:]; o = bytearray(W * H * 3); o[0::3] = d[2::4]; o[1::3] = d[1::4]; o[2::3] = d[0::4]; open(name + '.ppm', 'wb').write(b'P6 640 960 255\n' + bytes(o)); return d
r = subprocess.Popen([prog, 'run', '.', system, 'pic', 'pipe', 'log'], stdout=subprocess.DEVNULL); time.sleep(0.4); p = os.open('pipe', os.O_WRONLY)
time.sleep(1.6); ppm('1-start')
typ('echo Hello-$((6*7)) > a; cat a; uname -srm\n'); time.sleep(0.4); ppm('2-typed')
typ('ls /bin\n'); time.sleep(0.6); ppm('3-ls'); 
typ('pwx'); key('del'); typ('d > b\n'); key('ctrl'); typ('l'); typ('sleep 50\n'); time.sleep(0.3); key('ctrl'); typ('c'); time.sleep(0.3); typ('echo $? >> b\n')
key('up'); key('up'); time.sleep(0.2); key('ctrl'); typ('c'); typ('vi t\n'); time.sleep(0.5); typ('iomar was here\n[]{}'); key('esc'); time.sleep(0.3); ppm('4-vi'); typ(':wq\n'); time.sleep(0.4)
typ('snake\n'); time.sleep(0.6); key('up'); time.sleep(0.5); key('left'); time.sleep(0.5); ppm('5-snake'); typ('q'); time.sleep(0.4)
typ('top\n'); time.sleep(1.2); ppm('6-top'); typ('q'); time.sleep(0.2)
typ("lua -e 'print(2^10, _VERSION)' > l\n"); time.sleep(0.5); typ('seq 1 60\n'); time.sleep(0.4); a = ppm('7-seq')
for y in range(60, 420, 6): os.write(p, struct.pack('<IiffI', 0x48435554, 1 if y == 60 else 2, 0.5, y / 959, 0))
os.write(p, struct.pack('<IiffI', 0x48435554, 3, 0.5, 420 / 959, 0)); time.sleep(0.3); check(ppm('8-back') != a, 'a swipe looks back'); check(r.poll() is None, 'still on')
if len(sys.argv) > 4: typ('poweroff\n')
else: os.write(p, struct.pack('<IiffI', 0x48435554, 11, 64, 0, 0)) # Home held
t = time.time(); rc = r.wait(20); print('off after %.1f s' % (time.time() - t)); ppm('9-end'); check(rc == 0, 'the end: %d' % rc)
log = open('log').read(); print(log); check(('it switched itself off' if len(sys.argv) > 4 else 'back to iOS 4\n') in log, 'its last word')
# what's on its disk, read by the next start
o = subprocess.run([os.path.join(os.path.dirname(prog), 'con'), system + '/Image', system + '/initrd.gz', system + '/linuxbox.dtb', 'home.img', '15', '\\t1', 'dmesg | grep -i "ext4\\|recover"; cat a b t l; echo; poweroff -f\\n'], capture_output=True).stdout.decode('utf8', 'replace').replace('\r', '')
print(o[o.find('poweroff -f'):][:900])
for w, what in (('\nHello-42\n', 'echo and cat'), ('\n/home\n130\n', 'del, and ctrl+c stops a program'), ('\nomar was here\n[]{}\n', 'vi'), ('\n1024.0\tLua 5.4\n', 'lua')): check(w in o, what)
check('error' not in o.lower(), 'an error on the disk')
print('glass: %d tests, %d bad' % (n, len(bad))); sys.exit(bool(bad))
