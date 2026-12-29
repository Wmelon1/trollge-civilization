"""Close-up detail textures at 2K-4K: paint damage, metal, moulded plastic, skin pores, hair, leaf veins, computer screens, labels and posters.
Channel packing for *_M is documented next to each set (all linear masks); *_N are DirectX normals."""
import os, math, random
import numpy as np
from PIL import Image, ImageDraw, ImageFont, ImageFilter
HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, '..', 'Textures', 'Generated')
rng = np.random.default_rng(77)
rnd = random.Random(77)
N = 2048
FD = 'C:/Windows/Fonts/'


def font(n, s):
    for f in ({'mono': 'consolab.ttf', 'sans': 'bahnschrift.ttf', 'bold': 'arialbd.ttf', 'black': 'ariblk.ttf', 'hand': 'segoepr.ttf'}[n], 'arial.ttf'):
        try:
            return ImageFont.truetype(FD + f, s)
        except OSError:
            continue
    return ImageFont.load_default()


def spec(n, fn):
    f = np.fft.fftfreq(n) * n
    fy, fx = np.meshgrid(f, f, indexing='ij')
    z = np.fft.ifft2(fn(np.abs(fx), np.abs(fy), np.hypot(fx, fy)) * np.exp(2j * np.pi * rng.random((n, n)))).real
    return ((z - z.mean()) / z.std()).astype(np.float32)


def fbm(n, b, lo=1, hi=1e9):
    return spec(n, lambda x, y, r: np.where((r >= lo) & (r <= hi), np.maximum(r, 1) ** -b, 0))


def n01(a, k=2.2):
    return np.clip(a / (2 * k) + .5, 0, 1)


def cells(n, m, jitter=1.0):
    p = rng.random((m, m, 2)).astype(np.float32) * jitter + (1 - jitter) / 2
    v = rng.random((m, m)).astype(np.float32)
    y, x = np.mgrid[0:n, 0:n].astype(np.float32) / n * m
    iy, ix = y.astype(int), x.astype(int)
    d1 = np.full((n, n), 9.0, np.float32)
    d2 = d1.copy()
    idv = np.zeros((n, n), np.float32)
    for oy in (-1, 0, 1):
        for ox in (-1, 0, 1):
            cy, cx = (iy + oy) % m, (ix + ox) % m
            d = np.hypot(iy + oy + p[cy, cx, 0] - y, ix + ox + p[cy, cx, 1] - x)
            idv = np.where(d < d1, v[cy, cx], idv)
            d2 = np.where(d < d1, d1, np.minimum(d2, d))
            d1 = np.minimum(d1, d)
    return d1, d2, idv


def ss(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def lines(n, count, lmin, lmax, wmin, wmax, ang=None, bright=(60, 255), wrap=True):
    im = Image.new('L', (n, n), 0)
    d = ImageDraw.Draw(im)
    for _ in range(count):
        x, y = rnd.uniform(0, n), rnd.uniform(0, n)
        a = rnd.uniform(0, math.pi) if ang is None else ang + rnd.gauss(0, .18)
        L = rnd.uniform(lmin, lmax) * rnd.random() ** .5
        c = rnd.uniform(-.0009, .0009)
        pts = []
        for i in range(9):
            t = i / 8 * L
            aa = a + c * t
            pts.append((x + math.cos(aa) * t, y + math.sin(aa) * t))
        for ox in ((-n, 0, n) if wrap else (0,)):
            for oy in ((-n, 0, n) if wrap else (0,)):
                d.line([(p[0] + ox, p[1] + oy) for p in pts], fill=int(rnd.uniform(*bright)), width=int(rnd.uniform(wmin, wmax)))
    return np.asarray(im.filter(ImageFilter.GaussianBlur(.6)), np.float32) / 255


def nrm(h, s):
    gx = (np.roll(h, -1, 1) - np.roll(h, 1, 1)) * s
    gy = (np.roll(h, -1, 0) - np.roll(h, 1, 0)) * s
    v = np.stack([-gx, -gy, np.ones_like(h)], -1)
    return v / np.linalg.norm(v, axis=-1, keepdims=True) * .5 + .5


def save(name, a):
    a = np.clip(a, 0, 1)
    Image.fromarray((a * 255 + .5).astype(np.uint8)).save(os.path.join(OUT, name + '.png'))
    print(name, a.shape, flush=True)


# ---- painted metal: R chips, G scratches, B rain streaks and grime
big, mid, fine = n01(fbm(N, 1.5, 2, 90)), n01(fbm(N, 1.1, 10, 300)), n01(fbm(N, .55, 90, 700))
d1, d2, idv = cells(N, 46)
flake = big * .62 + mid * .24 + idv * .22
chips = ss(.705, .725, flake)
d1b, d2b, idb = cells(N, 150)
small = ss(.80, .815, mid * .55 + idb * .55)
chips = np.maximum(chips, small * ss(.42, .60, big))
scr = lines(N, 520, 60, 900, 1, 3) * .9
strk = n01(spec(N, lambda x, y, r: np.where(r > 0, (np.maximum(x, 1) ** -.55) / (1 + (y * .42) ** 2), 0)), 2.0)
save('T_Paint_M', np.stack([chips, scr, strk * .75 + big * .25], -1))
peel = n01(fbm(N, .2, 90, 230))
save('T_Paint_N', nrm(-chips * .55 - scr * .16 + peel * .05 + fine * chips * .12, 5.5))

# ---- bare metal: R brushed grain, G scratches, B smudges
br = n01(spec(N, lambda x, y, r: np.where(r > 0, (np.maximum(y, 1) ** -.35) / (1 + (x * .10) ** 2), 0)), 2.4)
sc2 = np.maximum(lines(N, 900, 40, 700, 1, 2, None, (40, 200)), lines(N, 160, 200, 1600, 1, 4, .1, (120, 255)))
sm = n01(fbm(N, 1.7, 2, 60))
save('T_Metal_M', np.stack([br, sc2, sm], -1))
save('T_Metal_N', nrm(br * .10 - sc2 * .30 + n01(fbm(N, .4, 200, 900)) * .05, 4.0))

# ---- moulded plastic / rubber grain: R mottling, G scuffs, B dust
c1, c2, cv = cells(N, 220, .9)
grain = np.clip(c2 - c1, 0, .6) / .6
scuff = lines(N, 260, 30, 420, 1, 6, None, (30, 160))
scuff = np.asarray(Image.fromarray((scuff * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(1.6)), np.float32) / 255
dust = ss(.52, .80, n01(fbm(N, .9, 3, 500))) * .8 + ss(.93, .96, idb) * .5
save('T_Grain_M', np.stack([n01(fbm(N, 1.2, 4, 200)), scuff, dust], -1))
save('T_Grain_N', nrm(grain * .30 + n01(fbm(N, .3, 200, 900)) * .10 - scuff * .08, 3.2))

# ---- skin: R mottling, G pores (cavity), B freckles
p1, p2, pv = cells(N, 170)
pores = 1 - ss(.10, .34, p1)
q1, q2, qv = cells(N, 95)
creases = 1 - ss(.02, .13, q2 - q1)
fk1, _, fkv = cells(N, 34)
freck = (1 - ss(.10, .24, fk1)) * (fkv > .62)
save('T_SkinDetail_M', np.stack([n01(fbm(N, 1.3, 3, 120)), pores * .8 + creases * .35, freck], -1))
save('T_SkinDetail_N', nrm(-pores * .34 - creases * .30 + n01(fbm(N, .5, 60, 500)) * .16, 3.0))

# ---- hair strands along V: R strand tone, G gaps
xs = np.arange(N, dtype=np.float32)
warp = (n01(fbm(N, 2.0, 1, 12)) - .5) * 60
tone = np.zeros((N, N), np.float32)
for oct_, amp in ((130, .42), (310, .34), (700, .24)):
    t = rng.random(oct_).astype(np.float32)
    u = ((np.arange(N)[None, :] + warp) / N * oct_) % oct_
    i0 = u.astype(int) % oct_
    f = u - np.floor(u)
    prof = np.sin(np.pi * f) ** .6
    tone += amp * (t[i0] * .7 + .3) * prof
save('T_HairStrands_M', np.stack([tone / tone.max(), 1 - ss(.12, .35, tone / tone.max()), n01(fbm(N, 1.4, 2, 40))], -1))
save('T_HairStrands_N', nrm(tone, 5.0))

# ---- a single leaf (U along the midrib, V across): R veins, G mottling, B dry edge
v_, u_ = np.mgrid[0:1024, 0:1024].astype(np.float32) / 1024
a = np.abs(v_ - .5) * 2
mid_ = np.exp(-(a / (.035 * (1.2 - u_))) ** 2)
side = np.exp(-((((u_ - a * .42) * 11) % 1 - .5) / .085) ** 2) * ss(0, .05, a) * (1 - ss(.70, 1.0, a))
sub = np.exp(-((((u_ + a * .30) * 46) % 1 - .5) / .16) ** 2) * .35
l1, l2, _ = cells(1024, 58)
net = (1 - ss(.03, .16, l2 - l1)) * .30
veins = np.clip(np.maximum.reduce([mid_, side * .8, sub, net]), 0, 1)
mott = np.asarray(Image.fromarray((n01(fbm(1024, 1.3, 2, 120)) * 255).astype(np.uint8)), np.float32) / 255
edge = ss(.72, 1.02, np.maximum(a, np.abs(u_ - .5) * 2) + (mott - .5) * .5)
save('T_Leaf_M', np.stack([veins, mott, edge], -1))
save('T_Leaf_N', nrm(-veins * .5 + (1 - a) * .12 + mott * .08, 5.0))

# ---- grass blade / needles (V along the blade): R fibres, G tone, B tip
fib = np.repeat(rng.random(40)[None, :], 1024, 0)
fib = np.asarray(Image.fromarray((fib * 255).astype(np.uint8)).resize((1024, 1024), Image.BICUBIC), np.float32) / 255
save('T_Blade_M', np.stack([fib, mott, np.linspace(1, 0, 1024, dtype=np.float32)[:, None].repeat(1024, 1)], -1))

# ------------------------------------------------------------------ 16 computer screens, 1024 px each
TILE = 1024
A = Image.new('RGB', (TILE * 4, TILE * 4), (4, 8, 12))
CY, GR, AM, RD, WH, DM = (70, 215, 240), (90, 240, 130), (255, 180, 60), (255, 80, 60), (225, 240, 245), (28, 62, 74)


def base(title, col=CY, sub=''):
    im = Image.new('RGB', (TILE, TILE), (5, 11, 16))
    d = ImageDraw.Draw(im)
    for i in range(0, TILE, 32):
        d.line([(i, 0), (i, TILE)], fill=(8, 18, 25))
        d.line([(0, i), (TILE, i)], fill=(8, 18, 25))
    d.rectangle([0, 0, TILE, 84], fill=tuple(int(c * .22) for c in col))
    d.rectangle([0, 80, TILE, 86], fill=col)
    d.text((28, 16), title, font=font('sans', 48), fill=WH)
    d.text((TILE - 28, 26), sub, font=font('mono', 30), fill=col, anchor='ra')
    d.rectangle([0, TILE - 46, TILE, TILE], fill=(9, 20, 28))
    d.text((24, TILE - 40), 'TC-OS 4.2   LINK OK   ' + ''.join(rnd.choice('0123456789ABCDEF') for _ in range(12)), font=font('mono', 26), fill=DM)
    return im, d


def graph(d, box, col, seed, fill=False, k=1.0):
    x0, y0, x1, y1 = box
    d.rectangle(box, outline=DM, width=2)
    r = random.Random(seed)
    v, pts = .3, []
    n = 60
    for i in range(n + 1):
        v = min(.95, max(.05, v + r.uniform(-.09, .10) * k + (.006 if k > .9 else 0)))
        pts.append((x0 + (x1 - x0) * i / n, y1 - (y1 - y0) * v))
    if fill:
        d.polygon([(x0, y1)] + pts + [(x1, y1)], fill=tuple(int(c * .25) for c in col))
    d.line(pts, fill=col, width=5, joint='curve')


S = []
im, d = base('TROLLGE POPULATION', RD, 'WORLD EST.')
pts = [(60 + i * 9, 760 - 600 * (math.exp(i / 26) - 1) / (math.exp(100 / 26) - 1)) for i in range(101)]
d.polygon([(60, 780)] + pts + [(960, 780)], fill=(60, 14, 12))
d.line(pts, fill=RD, width=9)
for i, t in enumerate(('DOCILE', 'HOSTILE', 'REFORMED', 'TANGLED')):
    d.rectangle([60 + i * 230, 830, 250 + i * 230, 900], outline=(WH, RD, AM, CY)[i], width=3)
    d.text((155 + i * 230, 866), t, font=font('sans', 34), fill=(WH, RD, AM, CY)[i], anchor='mm')
S.append(im)
im, d = base('RADAR SWEEP', GR, 'RANGE 2.5 KM')
for r in (120, 240, 360, 440):
    d.ellipse([512 - r, 520 - r, 512 + r, 520 + r], outline=(40, 120, 66), width=3)
d.line([(72, 520), (952, 520)], fill=(30, 90, 50), width=2)
d.line([(512, 80), (512, 960)], fill=(30, 90, 50), width=2)
d.pieslice([72, 80, 952, 960], -60, -28, fill=(18, 70, 36))
for _ in range(46):
    a_, r_ = rnd.uniform(0, 6.28), rnd.uniform(60, 430)
    x, y = 512 + math.cos(a_) * r_, 520 + math.sin(a_) * r_
    s_ = rnd.choice((5, 7, 10))
    d.ellipse([x - s_, y - s_, x + s_, y + s_], fill=rnd.choice((GR, GR, RD)))
S.append(im)
im = Image.open(os.path.join(OUT, 'T_WorldMap_D.png')).resize((TILE, TILE), Image.LANCZOS).convert('L')
im = Image.merge('RGB', [im.point(lambda v: int(v * .28)), im.point(lambda v: int(v * .95)), im.point(lambda v: int(v * .75))])
d = ImageDraw.Draw(im)
for i in range(0, TILE, 128):
    d.line([(i, 0), (i, TILE)], fill=(30, 100, 90))
    d.line([(0, i), (TILE, i)], fill=(30, 100, 90))
d.rectangle([486, 486, 538, 538], outline=WH, width=5)
d.text((548, 480), 'HQ', font=font('sans', 46), fill=WH)
for x, y, t in ((330, 200, 'SUMMIT RELAY'), (760, 330, 'EASTFIELD'), (300, 640, 'OLD MILL'), (720, 520, 'HARLOW')):
    d.polygon([(x, y - 14), (x + 12, y + 8), (x - 12, y + 8)], fill=AM)
    d.text((x + 20, y - 18), t, font=font('mono', 28), fill=AM)
S.append(im)
im, d = base('RESEARCH TERMINAL', CY, 'LAB 02')
for i, (t, v) in enumerate((('INK ANATOMY', 1), ('CONTAINMENT', 1), ('SUPPRESSANT', .72), ('HIVE DECRYPTION', .31), ('COLLAPSE SERUM', .08))):
    y = 140 + i * 118
    d.text((60, y), t, font=font('sans', 40), fill=WH if v < 1 else GR)
    d.rectangle([60, y + 52, 700, y + 82], outline=DM, width=2)
    d.rectangle([62, y + 54, 62 + int(636 * v), y + 80], fill=GR if v == 1 else CY)
    d.text((730, y + 46), f'{int(v * 100)}%', font=font('mono', 40), fill=WH)
graph(d, (60, 760, 960, 940), CY, 3, True)
S.append(im)
code = ['> trace ink.sample --deep', 'reform_window = 5.50s', 'if (phase == HOSTILE) {', '    delay(reform_window);', '    phase = REFORMED;', '}', 'assert(head.flatness > 0.98)', '> warn: subject is smiling', '> warn: subject was already smiling', 'compile serum_v7 ... ok', 'simulate 10000 cycles', '  collapse  : 0.604', '  tangle    : 0.396', 'push results to HQ', '> _']
im, d = base('TERMINAL  //  root@hq', GR)
for i, t in enumerate(code):
    d.text((44, 118 + i * 54), t, font=font('mono', 38), fill=AM if 'warn' in t else GR if t.startswith('>') else (170, 220, 190))
S.append(im)
im, d = base('VITALS  BED 04', GR, 'STABLE')
for k, (c, t, v) in enumerate(((GR, 'HR', '72'), (CY, 'SpO2', '97'), (AM, 'RESP', '16'))):
    y0 = 130 + k * 270
    pts = []
    for i in range(0, 700, 4):
        p = (i / 140) % 1
        h = (math.exp(-((p - .3) / .02) ** 2) * 150 - math.exp(-((p - .36) / .02) ** 2) * 50 + math.exp(-((p - .6) / .06) ** 2) * 28) if k == 0 else math.sin(i / (22 if k == 1 else 55)) * (44 if k == 1 else 60)
        pts.append((40 + i, y0 + 150 - h))
    d.line(pts, fill=c, width=6)
    d.text((960, y0 + 40), v, font=font('sans', 130), fill=c, anchor='ra')
    d.text((960, y0 + 10), t, font=font('sans', 36), fill=c, anchor='ra')
S.append(im)
im, d = base('POWER GRID', AM, '84.2 kW')
for i, (n_, v) in enumerate((('SOLAR', .62), ('WIND', .35), ('DIESEL', .80), ('REACTOR', .10), ('LABS', .55), ('TURRETS', .72), ('LIGHTS', .44), ('PUMPS', .30))):
    x = 60 + i * 114
    d.rectangle([x, 780 - int(560 * v), x + 80, 780], fill=AM if i < 4 else CY)
    d.rectangle([x, 220, x + 80, 780], outline=DM, width=2)
    d.text((x + 40, 806), n_, font=font('sans', 24), fill=WH, anchor='ma')
d.text((60, 860), 'BATTERY 61%   NO FAULTS', font=font('mono', 40), fill=GR)
S.append(im)
im, d = base('CAM 07  ROOF NORTH', RD, 'REC')
g = Image.fromarray((n01(fbm(256, 1.4, 1, 60)) * 60 + 30).astype(np.uint8)).resize((TILE, 860), Image.BICUBIC)
im.paste(Image.merge('RGB', [g, g.point(lambda v: int(v * 1.15)), g]), (0, 100))
d = ImageDraw.Draw(im)
d.polygon([(0, 700), (300, 560), (600, 610), (1024, 520), (1024, 960), (0, 960)], fill=(20, 26, 22))
for x, y, s_ in ((640, 560, 1.0), (430, 600, .7), (820, 545, .55)):
    d.line([(x, y - 20 * s_), (x, y + 70 * s_)], fill=(3, 3, 3), width=int(9 * s_))
    d.ellipse([x - 40 * s_, y - 90 * s_, x + 44 * s_, y - 22 * s_], fill=(215, 220, 214))
    d.arc([x - 24 * s_, y - 74 * s_, x + 28 * s_, y - 34 * s_], 10, 170, fill=(5, 5, 5), width=int(8 * s_))
d.rectangle([590, 440, 700, 650], outline=RD, width=4)
d.text((590, 398), 'TROLLGE 98%', font=font('mono', 32), fill=RD)
d.text((40, 120), '02:14:33', font=font('mono', 40), fill=WH)
S.append(im)
im, d = base('INCIDENT LOG', AM)
for i, t in enumerate(('03:12  motion east fence', '03:14  docile x6, passing', '03:40  noise complaint, B1', '04:02  hostile neutralised', '04:07  it got back up', '04:08  hostile neutralised', '04:08  DO NOT DO THAT AGAIN', '05:30  coffee ran out', '05:31  morale critical')):
    d.text((44, 130 + i * 86), t, font=font('mono', 44), fill=RD if i in (4, 6, 8) else WH)
S.append(im)
im, d = base('SQUAD STATUS', GR, 'ALPHA')
for i in range(8):
    x, y = 60 + (i % 2) * 470, 130 + (i // 2) * 200
    d.rectangle([x, y, x + 440, y + 170], outline=DM, width=3)
    d.ellipse([x + 24, y + 22, x + 84, y + 82], fill=(60, 90, 70))
    d.rounded_rectangle([x + 10, y + 90, x + 98, y + 160], 20, fill=(60, 90, 70))
    d.text((x + 120, y + 18), ('REYES', 'OKAFOR', 'LINDQVIST', 'TANAKA', 'BAUER', 'MOREAU', 'SINGH', 'NOVAK')[i], font=font('sans', 40), fill=WH)
    hp = rnd.uniform(.35, 1)
    d.rectangle([x + 120, y + 84, x + 410, y + 108], outline=DM, width=2)
    d.rectangle([x + 122, y + 86, x + 122 + int(286 * hp), y + 106], fill=GR if hp > .5 else AM)
S.append(im)
im, d = base('WATER / FOOD', CY)
for i, (t, c, v) in enumerate((('WATER', CY, .66), ('FOOD', AM, .41), ('MEDICINE', RD, .23))):
    x = 80 + i * 310
    d.rounded_rectangle([x, 180, x + 230, 800], 40, outline=c, width=6)
    yy = 794 - int(600 * v)
    d.rounded_rectangle([x + 10, yy, x + 220, 790], 30, fill=tuple(int(q * .55) for q in c))
    d.text((x + 115, 850), t, font=font('sans', 44), fill=WH, anchor='ma')
    d.text((x + 115, yy + 20), f'{int(v * 100)}%', font=font('sans', 60), fill=WH, anchor='ma')
S.append(im)
im, d = base('FINANCE Q4', GR, 'SOMEHOW UP')
graph(d, (60, 140, 960, 620), GR, 9, True)
for i, t in enumerate(('REVENUE   +12%', 'HEADCOUNT -31%', 'SCREAMING +240%')):
    d.text((60, 670 + i * 84), t, font=font('mono', 56), fill=(GR, RD, AM)[i])
S.append(im)
im, d = base('INK SPECTRUM', (190, 110, 255), 'SAMPLE 0042')
for i in range(110):
    h = 40 + 560 * abs(math.sin(i * .31) * math.sin(i * .087 + 1)) * rnd.uniform(.7, 1)
    d.rectangle([60 + i * 8, 820 - h, 65 + i * 8, 820], fill=(int(120 + i), 90, 255 - i))
d.text((60, 860), 'ALBEDO 0.003   MOOD: SMUG', font=font('mono', 42), fill=WH)
S.append(im)
im, d = base('RADIO  BAND 7', CY, '146.520')
for k in range(3):
    pts = [(40 + i, 300 + k * 200 + 70 * math.sin(i / (9 + k * 7)) * math.sin(i / 90 + k)) for i in range(0, 944, 3)]
    d.line(pts, fill=(CY, GR, AM)[k], width=5)
    d.text((44, 200 + k * 200), ('NORTHGATE', 'HARLOW', 'FORT KESSLER')[k], font=font('sans', 36), fill=(CY, GR, AM)[k])
S.append(im)
im, d = base('TARGETING', RD, 'ARMED')
for r in (90, 200, 330):
    d.ellipse([512 - r, 530 - r, 512 + r, 530 + r], outline=RD, width=5)
d.line([(130, 530), (894, 530)], fill=RD, width=4)
d.line([(512, 150), (512, 910)], fill=RD, width=4)
d.text((60, 890), 'RNG 2140 m   WIND 3.2', font=font('mono', 40), fill=WH)
S.append(im)
im, d = base('BREAK ROOM TV', WH, 'CH 3')
for i, c in enumerate(((235, 235, 235), (235, 235, 20), (20, 235, 235), (20, 235, 20), (235, 20, 235), (235, 20, 20), (20, 20, 235))):
    d.rectangle([i * 147, 90, (i + 1) * 147, 720], fill=tuple(int(v * .75) for v in c))
d.rectangle([0, 720, TILE, 978], fill=(10, 10, 12))
d.text((512, 800), 'PLEASE STAND BY', font=font('sans', 76), fill=WH, anchor='ma')
d.text((512, 896), 'since day 1', font=font('sans', 38), fill=(140, 150, 155), anchor='ma')
S.append(im)
for i, im in enumerate(S):
    A.paste(im, ((i % 4) * TILE, (i // 4) * TILE))
A.save(os.path.join(OUT, 'T_Screens_D.png'))
print('screens', len(S), A.size, flush=True)

# ------------------------------------------------------------------ labels + posters: 4x4 tiles of 1024
B = Image.new('RGB', (TILE * 4, TILE * 4), (235, 232, 222))


def poster(bg, fn):
    im = Image.new('RGB', (TILE, TILE), bg)
    d = ImageDraw.Draw(im)
    fn(im, d)
    a_ = np.asarray(im, np.float32) / 255
    wear = 1 - .10 * n01(fbm(TILE, 1.2, 2, 200))[..., None] - .05 * rng.random((TILE, TILE, 1))
    return Image.fromarray((np.clip(a_ * wear, 0, 1) * 255).astype(np.uint8))


def troll(d, x, y, s, line=(8, 8, 8), fill=(248, 248, 244)):
    """Simple flat head silhouette with a grin (own drawing, used on signage)."""
    pts = [(-1, -.35), (-.72, -.72), (.45, -.80), (.80, -.42), (1.02, -.10), (.86, .30), (.30, .62), (-.55, .82), (-.92, .60), (-.90, .10)]
    d.polygon([(x + a_ * s, y + b_ * s) for a_, b_ in pts], fill=fill, outline=line)
    d.line([(x + a_ * s, y + b_ * s) for a_, b_ in pts + pts[:2]], fill=line, width=max(3, int(s * .05)), joint='curve')
    d.chord([x - .72 * s, y - .30 * s, x + .74 * s, y + .52 * s], 8, 172, fill=line)
    for i in range(7):
        a_ = x - .52 * s + i * .17 * s
        d.rectangle([a_, y + .13 * s, a_ + .13 * s, y + .24 * s], fill=fill)
    for q in (-.42, .22):
        d.arc([x + (q - .18) * s, y - .46 * s, x + (q + .20) * s, y - .16 * s], 190, 350, fill=line, width=max(3, int(s * .06)))


def ctext(d, y, t, f, fill, x=512):
    d.text((x, y), t, font=f, fill=fill, anchor='ma')


def p0(im, d):
    d.polygon([(512, 70), (950, 830), (74, 830)], fill=(20, 20, 20))
    d.polygon([(512, 140), (890, 795), (134, 795)], fill=(248, 200, 20))
    d.polygon([(560, 270), (420, 540), (510, 540), (450, 740), (640, 470), (540, 470), (620, 270)], fill=(20, 20, 20))
    ctext(d, 860, 'HIGH VOLTAGE', font('black', 98), (20, 20, 20))


def p1(im, d):
    d.rectangle([0, 0, 1024, 1024], outline=(180, 20, 16), width=44)
    ctext(d, 120, 'FRAGILE', font('black', 190), (180, 20, 16))
    d.polygon([(420, 420), (604, 420), (570, 640), (530, 660), (530, 800), (600, 830), (424, 830), (494, 800), (494, 660), (454, 640)], fill=(180, 20, 16))
    ctext(d, 870, 'LIKE US', font('sans', 76), (180, 20, 16))


def p2(im, d):
    ctext(d, 60, 'CAL 5.56  BALL', font('black', 96), (235, 200, 60))
    ctext(d, 210, '840 RDS', font('black', 170), (235, 200, 60))
    for i in range(9):
        x = 130 + i * 88
        d.rectangle([x, 560, x + 44, 860], fill=(200, 150, 60))
        d.polygon([(x, 560), (x + 22, 440), (x + 44, 560)], fill=(180, 100, 60))
    ctext(d, 900, 'LOT TC-0042', font('mono', 60), (235, 200, 60))


def p3(im, d):
    for a_ in (90, 210, 330):
        x, y = 512 + 175 * math.cos(math.radians(a_)), 440 - 175 * math.sin(math.radians(a_))
        d.ellipse([x - 190, y - 190, x + 190, y + 190], outline=(15, 15, 15), width=62)
    d.ellipse([430, 358, 594, 522], fill=(245, 130, 20), outline=(15, 15, 15), width=30)
    ctext(d, 820, 'INK HAZARD', font('black', 118), (15, 15, 15))


def p4(im, d):
    troll(d, 512, 420, 300)
    ctext(d, 60, 'IF IT SMILES', font('black', 108), (250, 246, 235))
    ctext(d, 760, 'DO NOT', font('black', 130), (235, 60, 40))
    ctext(d, 890, 'SMILE BACK', font('black', 98), (250, 246, 235))


def p5(im, d):
    ctext(d, 110, 'KEEP', font('black', 150), (248, 244, 236))
    ctext(d, 270, 'CALM', font('black', 150), (248, 244, 236))
    ctext(d, 440, 'AND LET', font('sans', 80), (248, 244, 236))
    ctext(d, 540, 'THE DOCILE', font('black', 116), (248, 244, 236))
    ctext(d, 680, 'ONES PASS', font('black', 116), (248, 244, 236))
    d.rectangle([90, 60, 934, 960], outline=(248, 244, 236), width=8)


def p6(im, d):
    d.rectangle([60, 180, 964, 860], fill=(255, 255, 255), outline=(40, 40, 40), width=6)
    ctext(d, 60, 'EVACUATION PLAN', font('black', 84), (20, 110, 50))
    for x0, y0, x1, y1 in ((60, 180, 400, 480), (400, 180, 700, 400), (700, 180, 964, 520), (60, 480, 360, 860), (600, 560, 964, 860)):
        d.rectangle([x0, y0, x1, y1], outline=(40, 40, 40), width=6)
    d.line([(520, 460), (520, 720), (440, 720), (440, 900)], fill=(20, 150, 60), width=16)
    d.polygon([(400, 880), (480, 880), (440, 950)], fill=(20, 150, 60))
    d.ellipse([500, 440, 540, 480], fill=(210, 30, 30))


def p7(im, d):
    d.rectangle([0, 0, 1024, 560], fill=(240, 150, 70))
    d.ellipse([360, 160, 700, 500], fill=(255, 215, 120))
    d.polygon([(0, 560), (260, 300), (470, 520), (720, 260), (1024, 560)], fill=(70, 80, 110))
    d.rectangle([0, 556, 1024, 1024], fill=(24, 26, 34))
    ctext(d, 620, 'PERSEVERANCE', font('sans', 112), (245, 245, 245))
    ctext(d, 770, 'The quarterly targets survived.', font('sans', 50), (190, 195, 205))
    ctext(d, 836, 'So can you.', font('sans', 50), (190, 195, 205))


def p8(im, d):
    ctext(d, 50, 'KNOW YOUR TROLLGE', font('black', 78), (20, 20, 20))
    for i, (t, s_) in enumerate((('1  DOCILE', 'leave it alone'), ('2  HOSTILE', 'run or shoot'), ('3  REFORMED', 'STOP SHOOTING'), ('4  TANGLED', 'good luck'))):
        y = 190 + i * 200
        d.rectangle([60, y, 964, y + 180], outline=(20, 20, 20), width=5)
        troll(d, 170, y + 90, 74, fill=(248, 248, 244) if i != 3 else (12, 12, 12), line=(8, 8, 8) if i != 3 else (240, 240, 240))
        d.text((300, y + 26), t, font=font('black', 62), fill=(20, 20, 20))
        d.text((300, y + 108), s_, font=font('sans', 46), fill=(170, 30, 24))


def p9(im, d):
    ctext(d, 80, 'BLOOD DRIVE', font('black', 116), (190, 24, 24))
    d.polygon([(512, 260), (700, 560), (512, 780), (324, 560)], fill=(190, 24, 24))
    d.ellipse([330, 430, 694, 790], fill=(190, 24, 24))
    ctext(d, 840, 'red only, please', font('sans', 72), (40, 40, 40))


def p10(im, d):
    ctext(d, 90, 'TC', font('black', 420), (240, 244, 248))
    ctext(d, 640, 'TROLLGE CIVILIZATION', font('sans', 82), (240, 244, 248))
    ctext(d, 760, 'HUMAN RESOURCES', font('sans', 60), (120, 190, 220))
    d.rectangle([140, 600, 884, 612], fill=(120, 190, 220))


def p11(im, d):
    for i in range(70):
        w = rnd.choice((5, 8, 12, 16))
        x = 90 + i * 12
        d.rectangle([x, 140, x + w * .7, 640], fill=(12, 12, 12))
    ctext(d, 670, '0 42000 69420 7', font('mono', 86), (12, 12, 12))
    ctext(d, 820, 'RATION PACK  B', font('black', 86), (12, 12, 12))


def p12(im, d):
    ctext(d, 70, 'CANTEEN', font('black', 130), (244, 240, 226))
    for i, t in enumerate(('MON  beans', 'TUE  beans', 'WED  surprise (beans)', 'THU  greenhouse salad', 'FRI  chef cried')):
        d.text((90, 300 + i * 122), t, font=font('hand', 66), fill=(240, 236, 220))


def p13(im, d):
    d.rectangle([0, 0, 1024, 1024], fill=(180, 24, 20))
    d.rectangle([60, 60, 964, 964], outline=(255, 255, 255), width=14)
    ctext(d, 150, 'AUTHORIZED', font('black', 122), (255, 255, 255))
    ctext(d, 310, 'PERSONNEL', font('black', 122), (255, 255, 255))
    ctext(d, 470, 'ONLY', font('black', 200), (255, 255, 255))
    ctext(d, 800, 'containment level B', font('sans', 66), (255, 220, 210))


def p14(im, d):
    ctext(d, 60, 'MISSING', font('black', 170), (20, 20, 20))
    d.rectangle([250, 270, 774, 740], fill=(200, 200, 198), outline=(20, 20, 20), width=6)
    d.ellipse([430, 340, 594, 520], fill=(120, 120, 120))
    d.chord([360, 520, 664, 900], 180, 360, fill=(120, 120, 120))
    ctext(d, 770, 'the outside', font('hand', 84), (20, 20, 20))
    ctext(d, 900, 'last seen: day 0', font('sans', 50), (90, 90, 90))


def p15(im, d):
    for i in range(12):
        d.polygon([(i * 180 - 300, 0), (i * 180 - 210, 0), (i * 180 - 510 + 300, 1024), (i * 180 - 600 + 300, 1024)], fill=(20, 20, 20))
    d.rectangle([110, 330, 914, 690], fill=(248, 200, 20), outline=(20, 20, 20), width=14)
    ctext(d, 380, 'DANGER', font('black', 170), (20, 20, 20))
    ctext(d, 590, 'automatic turrets', font('sans', 66), (20, 20, 20))


for i, (bg, fn) in enumerate((((248, 200, 20), p0), ((240, 236, 226), p1), ((70, 78, 44), p2), ((245, 130, 20), p3), ((22, 30, 44), p4), ((178, 30, 34), p5), ((236, 238, 234), p6), ((24, 26, 34), p7), ((238, 232, 214), p8), ((242, 238, 232), p9), ((18, 34, 58), p10), ((240, 238, 230), p11), ((30, 56, 44), p12), ((180, 24, 20), p13), ((240, 238, 232), p14), ((248, 200, 20), p15))):
    B.paste(poster(bg, fn), ((i % 4) * TILE, (i // 4) * TILE))
B.save(os.path.join(OUT, 'T_Labels_D.png'))
print('labels', B.size)
