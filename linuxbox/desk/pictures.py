# The desktop's pictures and letters, made ready beforehand, for desk.c and aa.c: the wallpaper, the dock, the programs' page, the
# files' little pictures, the window buttons, and the letters (*.aa). All drawn here. pictures.py <out folder> <the text's font folder> <the terminal's font> <font.h>
import math, re, struct, sys
from PIL import Image, ImageDraw, ImageFont
out, inter, monof, fonth = sys.argv[1:5]; Q = 4 # (drawn 4 times as big, then made small: smooth edges)
MED, SEMI = inter + '/Inter-Medium.otf', inter + '/Inter-SemiBold.otf'
def mix(a, b, t): return tuple(round(x + (y - x) * t) for x, y in zip(a, b))
def save(im, n): w, h = im.size; open(f'{out}/{n}.pic', 'wb').write(b'PIC1' + struct.pack('<HH', w, h) + im.convert('RGB').tobytes('raw', 'BGRX'))
def small(im): return im.resize((im.width // Q, im.height // Q), Image.LANCZOS)
q = lambda *v: [x * Q for x in v]; WH = (255, 255, 255); K = (22, 26, 32)
# ---- the wallpaper ----
W, H = 480, 320; wall = Image.new('RGB', (W * Q, H * Q)); d = ImageDraw.Draw(wall)
for y in range(H * Q):
    t = y / (H * Q); d.line([(0, y), (W * Q, y)], fill=mix((30, 16, 52), (124, 44, 104), t / .55) if t < .55 else mix((124, 44, 104), (244, 142, 84), min(1, (t - .55) / .3)))
import random; r = random.Random(4)
for _ in range(80):
    x, y, s = r.randrange(W * Q), r.randrange(int(H * Q * .5)), r.choice((2, 3, 4, 5)); c = r.randrange(130, 235); d.ellipse([x, y, x + s, y + s], fill=(c, c, 250))
d.ellipse(q(196, 196, 252, 252), fill=(255, 214, 140))
def hills(base, amp, col, p): d.polygon([(0, H * Q)] + [(x, (base + amp * (math.sin(x / Q / 61 + p) + .5 * math.sin(x / Q / 23 + p * 2))) * Q) for x in range(0, W * Q + 1, 8)] + [(W * Q, H * Q)], fill=col)
hills(238, 13, (112, 42, 86), 1.0); hills(262, 11, (72, 28, 70), 2.6); hills(290, 8, (38, 16, 46), 4.1)
def penguin(cx, foot, h):
    s = h / 100 * Q; X = lambda x: cx * Q + x * s; Y = lambda y: foot * Q - y * s
    def e(x0, y0, x1, y1, c): d.ellipse([X(x0), Y(y1), X(x1), Y(y0)], fill=c)
    e(-34, 0, 34, 70, (16, 18, 24)); e(-22, 48, 22, 100, (16, 18, 24)); e(-25, 3, 25, 58, (244, 244, 240)); e(-42, 20, -26, 60, (16, 18, 24)); e(26, 20, 42, 60, (16, 18, 24))
    e(-13, 74, -2, 90, WH); e(2, 74, 13, 90, WH); e(-8, 77, -3, 85, (0, 0, 0)); e(3, 77, 8, 85, (0, 0, 0)); e(-10, 66, 10, 77, (245, 170, 40)); e(-32, -5, -6, 8, (245, 170, 40)); e(6, -5, 32, 8, (245, 170, 40))
penguin(352, 300, 62)
# ---- the programs (48x48) ----
def terminal(b): b.rounded_rectangle(q(6, 9, 42, 39), 3 * Q, fill=K); b.line(q(11, 17, 17, 22, 11, 27), fill=(126, 231, 135), width=2 * Q + 2, joint='curve'); b.line(q(20, 28, 30, 28), fill=WH, width=2 * Q + 2)
def files(b): b.rounded_rectangle(q(8, 12, 24, 22), 2 * Q, fill=(255, 226, 140)); b.rounded_rectangle(q(8, 16, 40, 37), 3 * Q, fill=(255, 240, 190))
def notes(b):
    b.rounded_rectangle(q(11, 7, 37, 41), 2 * Q, fill=(252, 250, 240))
    for y in (15, 20, 25, 30): b.line(q(15, y, 33 if y < 30 else 26, y), fill=(120, 130, 145), width=Q + 2)
    b.line(q(30, 38, 42, 22), fill=(224, 82, 76), width=4 * Q)
def paint(b):
    b.ellipse(q(7, 9, 41, 39), fill=(250, 240, 225)); b.ellipse(q(28, 27, 36, 35), fill=(150, 74, 160))
    for x, y, c in ((14, 17, (224, 82, 76)), (22, 13, (242, 204, 96)), (30, 15, (92, 194, 90)), (12, 26, (79, 143, 232))): b.ellipse(q(x, y, x + 7, y + 7), fill=c)
def calc(b):
    b.rounded_rectangle(q(11, 6, 37, 42), 3 * Q, fill=(236, 239, 242)); b.rectangle(q(14, 10, 34, 17), fill=(60, 72, 84))
    for y in range(3):
        for x in range(3): b.rounded_rectangle(q(14 + x * 7, 21 + y * 7, 19 + x * 7, 26 + y * 7), Q, fill=(233, 84, 32) if x == 2 else (120, 130, 140))
def eyes(b):
    for x in (6, 25): b.ellipse(q(x, 10, x + 17, 38), fill=WH); b.ellipse(q(x + 7, 22, x + 14, 32), fill=K)
def blocks(b):
    for x, y, c in ((0, 2, (63, 188, 196)), (1, 2, (63, 188, 196)), (1, 1, (63, 188, 196)), (2, 2, (242, 204, 96)), (3, 2, (242, 204, 96)), (3, 1, (242, 204, 96)), (2, 0, (224, 82, 76))): b.rounded_rectangle(q(7 + x * 9, 12 + y * 9, 14.6 + x * 9, 19.6 + y * 9), Q, fill=c)
def mines(b):
    for a in range(8): b.line([24 * Q, 24 * Q, (24 + 17 * math.cos(a * math.pi / 4)) * Q, (24 + 17 * math.sin(a * math.pi / 4)) * Q], fill=K, width=2 * Q + 2)
    b.ellipse(q(12, 12, 36, 36), fill=K); b.ellipse(q(17, 16, 23, 22), fill=WH)
def system(b): b.rounded_rectangle(q(6, 10, 42, 38), 3 * Q, fill=K); b.line(q(8, 28, 14, 26, 18, 30, 23, 15, 28, 33, 32, 24, 40, 25), fill=(126, 231, 135), width=2 * Q, joint='curve')
def snake(b): b.line(q(10, 36, 10, 24, 24, 24, 24, 12, 38, 12, 38, 26), fill=(40, 90, 40), width=8 * Q, joint='curve'); b.line(q(10, 36, 10, 24, 24, 24, 24, 12, 38, 12, 38, 26), fill=(150, 226, 90), width=6 * Q, joint='curve'); b.ellipse(q(33, 24, 43, 34), fill=(150, 226, 90)); b.ellipse(q(35, 28, 37, 30), fill=K); b.ellipse(q(39, 28, 41, 30), fill=K); b.ellipse(q(22, 33, 29, 40), fill=(224, 82, 76))
P = [('Files', (240, 150, 60), (222, 96, 32), files), ('Terminal', (92, 60, 86), (48, 16, 40), terminal), ('Notes', (250, 214, 96), (230, 176, 50), notes), ('Paint', (214, 120, 200), (150, 74, 160), paint), ('Calculator', (110, 122, 134), (66, 76, 88), calc),
     ('Blocks', (70, 78, 130), (38, 42, 80), blocks), ('System', (84, 200, 190), (38, 138, 140), system), ('Mines', (206, 212, 218), (156, 164, 174), mines), ('Snake', (70, 150, 80), (36, 100, 56), snake), ('Eyes', (90, 160, 235), (50, 104, 190), eyes)]
def icon(c0, c1, f): # 48x48, Q times as big, with its shape
    n = 48 * Q; bg = Image.new('RGB', (n, n)); b = ImageDraw.Draw(bg)
    for y in range(n): b.line([(0, y), (n, y)], fill=mix(c0, c1, y / n))
    m = Image.new('L', (n, n), 0); ImageDraw.Draw(m).rounded_rectangle([0, 0, n - 1, n - 1], 11 * Q, fill=255); f(b); return bg, m
def put(to, n, x, y, size):
    im, m = icon(*P[n][1:]); s = size * Q; im, m = im.resize((s, s), Image.LANCZOS), m.resize((s, s), Image.LANCZOS)
    to.paste((0, 0, 0), (x * Q, y * Q + Q), m.point(lambda v: v // 4)); to.paste(im, (x * Q, y * Q), m)
def under(im, x, y, w, t, f, c=WH, shade=True): # words in the middle of w
    b = ImageDraw.Draw(im); X = round(x + (w - f.getlength(t)) / 2)
    if shade: b.text((X, y + 1), t, font=f, fill=(0, 0, 0), anchor='ls')
    b.text((X, y), t, font=f, fill=c, anchor='ls')
put(wall, 0, 420, 246, 40); im = small(wall); under(im, 404, 303, 72, 'Files', ImageFont.truetype(MED, 11)); save(im, 'desk')
# ---- the dock (each place is 36 high; on the right: the same, lit), and all the programs ----
dock = Image.new('RGB', (88 * Q, 296 * Q), (34, 20, 36)); b = ImageDraw.Draw(dock)
for x in (0, 44):
    for i in range(8):
        if x: b.rounded_rectangle(q(x + 5, 2 + i * 36 + 1, x + 40, 2 + i * 36 + 35), 7 * Q, fill=(86, 66, 88))
        if i < 7: put(dock, i, x + 8, 2 + i * 36 + 3, 29)
        else: [b.ellipse(q(x + 12 + a * 8, 2 + i * 36 + 7 + c * 8, x + 17 + a * 8, 2 + i * 36 + 12 + c * 8), fill=WH) for a in range(3) for c in range(3)]
save(small(dock), 'dock')
grid = Image.new('RGB', (436 * Q, 296 * Q)); b = ImageDraw.Draw(grid)
for y in range(296 * Q): b.line([(0, y), (436 * Q, y)], fill=mix((52, 30, 56), (30, 16, 36), y / 296 / Q))
for i in range(10): put(grid, i, 18 + i % 5 * 80 + 15, 40 + i // 5 * 110 + 14, 50)
im = small(grid); under(im, 0, 28, 436, 'Programs', ImageFont.truetype(SEMI, 16), shade=False); [under(im, 18 + i % 5 * 80, 40 + i // 5 * 110 + 82, 80, P[i][0], ImageFont.truetype(MED, 12), shade=False) for i in range(10)]; save(im, 'grid')
# ---- the files' little pictures (22x20, on white) ----
def little(n, f): im = Image.new('RGB', (22 * Q, 20 * Q), WH); f(ImageDraw.Draw(im)); save(small(im), 'f-' + n)
def page(b, c): b.polygon(q(4, 1, 13, 1, 18, 6, 18, 19, 4, 19), fill=(160, 166, 174)); b.polygon(q(5, 2, 12.6, 2, 17, 6.4, 17, 18, 5, 18), fill=c)
little('folder', lambda b: (b.rounded_rectangle(q(1, 2, 11, 10), Q, fill=(222, 96, 32)), b.rounded_rectangle(q(1, 4, 21, 18), 2 * Q, fill=(240, 130, 60))))
little('text', lambda b: (page(b, WH), [b.line(q(7, y, 15, y), fill=(140, 146, 154), width=Q) for y in (8, 11, 14)]))
little('picture', lambda b: (page(b, (190, 224, 250)), b.polygon(q(5, 18, 5, 15, 9, 10, 13, 15, 15, 13, 17, 16, 17, 18), fill=(80, 160, 90)), b.ellipse(q(12, 7, 15, 10), fill=(250, 200, 60))))
little('program', lambda b: (page(b, (60, 24, 52)), b.line(q(7, 8, 10, 11, 7, 14), fill=(126, 231, 135), width=Q + 2), b.line(q(11, 15, 15, 15), fill=WH, width=Q + 1)))
# ---- the window buttons ----
def round_(n, c, f): im = Image.new('RGBA', (20 * Q, 20 * Q), c + (0,)); b = ImageDraw.Draw(im); b.ellipse(q(1.5, 1.5, 18.5, 18.5), fill=c + (255,)); f(b); im.resize((20, 20), Image.LANCZOS).save(f'{out}/{n}.png')
G = (92, 92, 92); w = 2 * Q - 2
round_('close', (233, 84, 32), lambda b: (b.line(q(6.6, 6.6, 13.4, 13.4), fill=WH, width=w), b.line(q(13.4, 6.6, 6.6, 13.4), fill=WH, width=w)))
round_('max', G, lambda b: b.rectangle(q(6.3, 6.3, 13.7, 13.7), outline=WH, width=w)); round_('min', G, lambda b: b.line(q(6, 12.6, 14, 12.6), fill=WH, width=w))
round_('unmax', G, lambda b: (b.rectangle(q(8.4, 5.6, 14.4, 11.6), outline=WH, width=w - 1), b.rectangle(q(5.6, 8.4, 11.6, 14.4), outline=WH, fill=G, width=w - 1))); Image.new('RGBA', (20, 20), (0, 0, 0, 0)).save(f'{out}/none.png')
# ---- the letters: how much of each dot is there ----
def aa(n, up, down, gl): # gl: (code, picture 'L' or None, left, top, next)
    o = b'AA01' + struct.pack('<HHH', up, down, len(gl))
    for c, im, left, top, nx in gl:
        box = im.getbbox() if im else None
        if box: im = im.crop(box); left += box[0]; top -= box[1]
        else: im, left, top = Image.new('L', (1, 1), 0), 0, 0
        o += struct.pack('<HBBbbBB', c, im.width, im.height, left, top, nx, 0) + im.tobytes()
    open(f'{out}/{n}.aa', 'wb').write(o)
def glyph(f, ch, w=None): # drawn on a big sheet, its line at 60,60
    im = Image.new('L', (160, 120), 0); ImageDraw.Draw(im).text((60, 60), ch, font=f, fill=255, anchor='ls'); return im, -60, 60, w or round(f.getlength(ch))
def letters(n, file, px, up, down): f = ImageFont.truetype(file, px); aa(n, up, down, [(c, *glyph(f, chr(c))) for c in range(32, 127)])
letters('text', MED, 12, 12, 4); letters('bold', SEMI, 12, 12, 4); letters('small', MED, 10, 10, 3); letters('big', MED, 23, 22, 6)
# the terminal's: 6x13 each; a letter's number is its place in font.h, and 32
f = ImageFont.truetype(monof, 10); codes = [int(x) for x in re.search(r'font_code\[FONT_N\] = \{([^}]*)\}', open(fonth).read()).group(1).split(',')]; gl = []
for i, c in enumerate(codes):
    if 0x2500 <= c < 0x25a0: # lines and blocks reach the edges: drawn bigger, then cut to the box
        F = ImageFont.truetype(monof, 80); im = Image.new('L', (48, 104), 0); ImageDraw.Draw(im).text((0, 80), chr(c), font=F, fill=255, anchor='ls')
        if c in (0x2588,): im.paste(255, (0, 0, 48, 104))
        im = im.resize((6, 13), Image.BOX); gl.append((i + 32, im, 0, 10, 6))
    else: gl.append((i + 32, *glyph(f, chr(c), 6)))
aa('mono', 10, 3, gl)
# signs, 18x18: m the arrow, h a finger, k the keyboard, p off, < back, ~ home, l r t d the game's, f a flag, * a mine
def sign(f): im = Image.new('L', (18 * Q, 18 * Q), 0); f(ImageDraw.Draw(im)); return im.resize((18, 18), Image.LANCZOS)
X = 255; w = 2 * Q
S = {'m': lambda b: b.polygon(q(4, 1, 4, 14.5, 7.4, 11.4, 9.8, 16.6, 12, 15.6, 9.7, 10.6, 14, 10.4), fill=X),
     'h': lambda b: (b.rounded_rectangle(q(6.4, 1, 9.2, 13), 1.4 * Q, fill=X), b.rounded_rectangle(q(6.4, 7.4, 15, 16.8), 2.6 * Q, fill=X), b.line(q(6.8, 14.6, 3.2, 10.6), fill=X, width=w + 2)),
     'k': lambda b: (b.rounded_rectangle(q(.6, 4, 17.4, 14.6), 1.6 * Q, outline=X, width=Q + 2), [b.rectangle(q(3.4 + a * 3.1, 6.4 + c * 2.6, 5 + a * 3.1, 7.8 + c * 2.6), fill=X) for a in range(4) for c in range(2)], b.rectangle(q(5.6, 11.6, 12.4, 12.8), fill=X)),
     'p': lambda b: (b.arc(q(2.6, 3.2, 15.4, 16), 305, 235, fill=X, width=w), b.line(q(9, 1.4, 9, 8.6), fill=X, width=w)),
     '<': lambda b: b.line(q(11.5, 4, 6.2, 9, 11.5, 14), fill=X, width=w, joint='curve'), '~': lambda b: (b.polygon(q(9, 2, 1.4, 9.4, 16.6, 9.4), fill=X), b.rectangle(q(3.8, 9, 14.2, 15.8), fill=X), b.rectangle(q(7.6, 11.4, 10.4, 15.8), fill=0)),
     'l': lambda b: b.polygon(q(13, 2, 13, 16, 3, 9), fill=X), 'r': lambda b: b.polygon(q(5, 2, 5, 16, 15, 9), fill=X), 'd': lambda b: (b.polygon(q(3, 5, 15, 5, 9, 13), fill=X), b.rectangle(q(3, 14, 15, 16), fill=X)),
     't': lambda b: (b.arc(q(3, 3, 15, 15), 300, 200, fill=X, width=w), b.polygon(q(8.8, 1, 16.4, 1.6, 12.4, 7.6), fill=X)),
     'f': lambda b: (b.rectangle(q(4.4, 2, 6, 16), fill=X), b.polygon(q(6, 2, 15, 5.6, 6, 9.4), fill=X)),
     '*': lambda b: (b.ellipse(q(4.6, 4.6, 13.4, 13.4), fill=X), [b.line([9 * Q, 9 * Q, (9 + 7.4 * math.cos(a * math.pi / 4)) * Q, (9 + 7.4 * math.sin(a * math.pi / 4)) * Q], fill=X, width=Q + 1) for a in range(8)])}
aa('icons', 18, 0, [(ord(k), sign(f), 0, 18, 18) for k, f in S.items()])
