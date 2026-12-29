"""Every placeable object of the spawn menu + the basic construction parts.
Turrets, searchlight, wind turbine and artillery have a separate `_Head` mesh whose pivot sits on the base's SOCKET_Head.
Run: blender -b --python build_objects.py -- [filter] [--preview]"""
import sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from tclib import *

J = {}


def job(cat='Objects', col='kdop'):
    def deco(fn):
        J[('SM_Obj_' if cat == 'Objects' else 'SM_Part_') + fn.__name__] = (fn, cat, col)
        return fn
    return deco


# ------------------------------------------------------------------ small vocabulary
def vents(M, w, h, n, loc, rot=(0, 0, 0), m='MetalDark', t=.02):
    with M.at(loc, rot):
        for i in range(n):
            M.box((t, w, h / n * .45), (0, 0, -h / 2 + (i + .5) * h / n), m, rot=(0, 28, 0), bevel=.003, seg=1)


def screen(M, w, h, loc, rot=(0, 0, 0), m='Screen', t=.04, frame='Plastic'):
    with M.at(loc, rot):
        M.box((t, w + .03, h + .03), (0, 0, 0), frame, bevel=.008)
        M.box((.004, w, h), (t / 2 + .001, 0, 0), m, bevel=0)


def feet(M, x, y, r=.03, h=.05, m='Rubber'):
    for sx in (-1, 1):
        for sy in (-1, 1):
            M.cyl(r, h, (sx * x, sy * y, h / 2), m, n=12)


def hazard(M, L, w, loc, rot=(0, 0, 0), n=8):
    with M.at(loc, rot):
        for i in range(n):
            y = -L / 2 + (i + .5) * L / n
            M.box((.006, L / n * .98, w), (0, y, 0), 'PaintYellow' if i % 2 else 'PaintBlack', bevel=0)


def tripod(M, h, spread=.55, m='MetalDark', legs=4):
    M.cyl(.075, h * .55, (0, 0, h * .72), m, n=20)
    M.cyl(.11, .08, (0, 0, h - .04), 'Metal', n=24)
    for i in range(legs):
        a = 2 * PI * (i + .5) / legs
        c, s = math.cos(a), math.sin(a)
        M.tube([(c * .05, s * .05, h * .72), (c * spread * .6, s * spread * .6, h * .32), (c * spread, s * spread, .05)], [.035, .032, .028], m, n=8)
        M.cyl(.085, .035, (c * spread, s * spread, .018), 'Rubber', n=16)
        M.tube([(c * .04, s * .04, h * .38), (c * spread * .62, s * spread * .62, h * .30)], .016, 'Metal', n=6)


def barrel(M, L, r, loc=(0, 0, 0), m='Gunmetal', brake=True, n=20):
    """Gun barrel along +X from loc."""
    x, y, z = loc
    M.cyl(r, L, (x + L / 2, y, z), m, rot=(0, 90, 0), n=n)
    if brake:
        M.cyl(r * 1.7, L * .10, (x + L * .95, y, z), m, rot=(0, 90, 0), n=n)
        for i in range(3):
            M.box((L * .012, r * 3.6, r * .9), (x + L * (.915 + .03 * i), y, z), 'MetalDark', bevel=0)
    M.cyl(r * .55, .01, (x + L + .001, y, z), 'Rubber', rot=(0, 90, 0), n=n, bevel=0)


# ------------------------------------------------------------------ power
@job()
def Generator(M):
    M.box((1.9, .95, .12), (0, 0, .10), 'MetalDark', bevel=.015)
    M.box((1.72, .86, .92), (0, 0, .62), 'PaintYellow', bevel=.03)
    M.box((1.76, .90, .05), (0, 0, 1.10), 'MetalDark', bevel=.012)
    for s in (-1, 1):
        vents(M, .80, .50, 9, (-.30, s * .435, .62), (0, 0, s * 90))
        M.box((.62, .012, .55), (.48, s * .434, .60), 'PaintYellow', bevel=.006)
        M.box((.06, .03, .12), (.24, s * .45, .62), 'Metal', bevel=.006)
    screen(M, .26, .15, (.87, .16, .80), (0, 0, 0), 'ScreenCode')
    for i in range(3):
        M.cyl(.02, .02, (.87, -.12 - i * .08, .80), ('EmitGreen', 'EmitOrange', 'EmitRed')[i], rot=(0, 90, 0), n=14)
    for i in range(2):
        M.cyl(.05, .05, (.88, -.08 - i * .16, .45), 'PlasticBlue', rot=(0, 90, 0), n=18)
    M.tube([(-.55, .10, 1.10), (-.55, .10, 1.42), (-.62, .10, 1.52), (-.78, .10, 1.55)], .045, 'MetalRust', n=14, smooth_path=4)
    M.cyl(.10, .06, (.35, 0, 1.15), 'PaintRed', n=20)
    hazard(M, .84, .07, (.868, 0, .24))
    feet(M, .85, .40, .05, .05)
    M.label(0, .20, .20, (.872, .28, .50))
    M.label(10, .30, .30, (.60, -.442, .62), (0, 0, -90))


@job()
def SolarPanel(M):
    M.box((.10, .10, .75), (0, 0, .38), 'Metal', bevel=.01)
    M.box((.5, .5, .06), (0, 0, .03), 'ConcreteDark', bevel=.015)
    with M.at((0, 0, .95), (0, -28, 0)):
        M.box((2.0, 3.1, .05), (0, 0, 0), 'Metal', bevel=.008)
        for sx in (-1, 1):
            for sy in (-1, 0, 1):
                o = M.box((.94, .98, .012), (sx * .485, sy * 1.02, .032), 'Solar', bevel=0)
        for y in (-1.0, 1.0):
            M.box((1.8, .06, .07), (0, y, -.055), 'MetalDark', bevel=.008)
        M.box((.06, 2.9, .07), (0, 0, -.11), 'MetalDark', bevel=.008)
    for s in (-1, 1):
        M.tube([(0, 0, .55), (-.55, s * .8, .72)], .022, 'Metal', n=8)
        M.tube([(0, 0, .40), (.5, s * .8, 1.10)], .022, 'Metal', n=8)
    M.box((.16, .22, .28), (.10, 0, .42), 'PlasticGrey', bevel=.015)


@job(col='ucx')
def WindTurbine(M):
    M.box((1.2, 1.2, .20), (0, 0, .10), 'ConcreteDark', bevel=.03)
    M.lathe([(.26, .20), (.24, .5), (.17, 4), (.13, 7.6)], (0, 0, 0), 'PaintWhite', n=28)
    M.cyl(.34, .10, (0, 0, .25), 'Metal', n=28)
    M.bolts([(.29 * math.cos(a * PI / 5), .29 * math.sin(a * PI / 5), .31) for a in range(10)], .022, .02)
    M.loft([[(x, r * math.cos(a * PI / 8), 7.85 + r * math.sin(a * PI / 8)) for a in range(16)] for x, r in ((-1.0, .10), (-.8, .20), (-.2, .28), (.45, .27), (.62, .22))], 'PaintWhite')
    M.box((.5, .02, .55), (-1.0, 0, 8.05), 'PaintRed', shear=(-.18, 0), bevel=.004)
    M.box((.30, .06, .9), (.30, 0, .75), 'PaintGrey', bevel=.01)
    M.socket('Head', (.66, 0, 7.85))
    M.col((1.2, 1.2, .2), (0, 0, .1))
    M.col((.5, .5, 7.6), (0, 0, 3.9))


@job(col='none')
def WindTurbine_Head(M):
    M.lathe([(0, .34), (.10, .30), (.18, .16), (.21, 0), (.20, -.06), (0, -.06)][::-1], (0, 0, 0), 'PaintWhite', rot=(0, 90, 0), n=28)
    for k in range(3):
        with M.at((0, 0, 0), (k * 120, 0, 0)):
            R = []
            for i in range(9):
                t = i / 8
                z = .16 + t * 2.75
                c = .30 * (1 - t) ** .8 + .06
                tw = math.radians(26 * (1 - t) + 3)
                pts = []
                for q in range(12):
                    a = 2 * PI * q / 12
                    y, x = c * .5 * math.cos(a), c * .10 * math.sin(a) * (1 + .5 * math.cos(a))
                    pts.append((x * math.cos(tw) - y * math.sin(tw) + .08, x * math.sin(tw) + y * math.cos(tw), z))
                R.append(pts)
            M.loft(R, 'PaintWhite')
            M.box((.012, .10, .16), (.085, 0, 2.70), 'PaintRed', bevel=0)


@job()
def Battery(M):
    M.box((.95, 1.65, .10), (0, 0, .07), 'MetalDark', bevel=.012)
    for i in range(3):
        y = -.52 + i * .52
        M.box((.86, .48, 1.45), (0, y, .85), 'PaintGrey', bevel=.018)
        M.box((.012, .40, 1.10), (.436, y, .92), 'PlasticGrey', bevel=.006)
        for k in range(6):
            M.box((.010, .30, .022), (.445, y, .55 + k * .14), 'EmitGreen' if k < 5 else 'MetalDark', bevel=0)
        M.cyl(.05, .05, (-.15, y, 1.60), 'PaintRed', n=18)
        M.cyl(.05, .05, (.15, y, 1.60), 'PaintBlack', n=18)
    M.tube([(-.15, -.52, 1.64), (-.15, -.26, 1.78), (.15, 0, 1.64)], .022, 'PlasticRed', n=10, smooth_path=5)
    M.tube([(-.15, 0, 1.64), (-.15, .26, 1.78), (.15, .52, 1.64)], .022, 'Rubber', n=10, smooth_path=5)
    feet(M, .40, .74)
    for i in range(3):
        M.label(0, .16, .16, (.445, -.52 + i * .52, 1.42))


@job()
def Reactor(M):
    M.cyl(1.55, .25, (0, 0, .125), 'ConcreteDark', n=48, bevel=.03)
    M.cyl(1.05, 1.9, (0, 0, 1.2), 'PaintWhite', n=48, bevel=.05)
    M.sphere(1.05, (0, 0, 2.15), 'PaintWhite', n=48, half=True, scale=(1, 1, .55))
    for z in (.45, 1.2, 1.95):
        M.torus(1.07, .045, (0, 0, z), 'Metal', n=48)
    M.ring(6, lambda i, a: (M.box((.03, .34, .95), (1.055, 0, 1.55 - .32), 'MetalDark', bevel=.012), M.box((.02, .24, .80), (1.075, 0, 1.23), 'EmitCyan', bevel=.01)))
    M.ring(4, lambda i, a: (M.tube([(1.0, 0, 2.2), (1.38, 0, 2.05), (1.42, 0, 1.0), (1.42, 0, .25)], .085, 'Metal', n=16, smooth_path=5), M.cyl(.14, .06, (1.42, 0, .30), 'PaintYellow', n=20)), start=30)
    M.cyl(.30, .32, (0, 0, 2.80), 'MetalDark', n=28)
    M.cyl(.20, .06, (0, 0, 2.98), 'EmitCyan', n=28)
    with M.at((1.55, 0, 0), (0, 0, 0)):
        M.box((.40, .80, 1.05), (.12, 0, .55), 'PaintGrey', bevel=.02)
        screen(M, .55, .30, (.27, 0, 1.18), (0, -30, 0), 'ScreenMap')
    M.label(3, .42, .42, (.744, .744, 1.75), (0, 0, 45))


# ------------------------------------------------------------------ food and water
@job(col='ucx')
def WaterTank(M):
    for sx in (-1, 1):
        for sy in (-1, 1):
            M.tube([(sx * 1.05, sy * 1.05, 0), (sx * .82, sy * .82, 3.0)], .07, 'MetalDark', n=10)
            M.box((.30, .30, .05), (sx * 1.05, sy * 1.05, .025), 'ConcreteDark', bevel=.01)
    for z, k in ((.9, .98), (2.0, .90)):
        for a in range(4):
            M.push(rot=(0, 0, a * 90))
            M.tube([(k, -k, z), (k, k, z)], .03, 'Metal', n=8)
            M.tube([(k, -k, z), (k - .05, k - .05, z + 1.0)], .016, 'Metal', n=6)
            M.pop()
    M.cyl(1.25, .10, (0, 0, 3.02), 'MetalDark', n=40)
    M.cyl(1.18, 1.75, (0, 0, 3.95), 'PaintTeal', n=48, bevel=.03)
    for z in (3.35, 3.95, 4.55):
        M.torus(1.19, .022, (0, 0, z), 'Metal', n=48)
    M.lathe([(1.24, 0), (.75, .34), (.12, .52), (0, .54)], (0, 0, 4.82), 'PaintTeal', n=48)
    M.cyl(.14, .10, (0, 0, 5.38), 'Metal', n=20)
    M.tube([(0, 0, 3.0), (0, 0, .35), (.55, 0, .25), (1.0, 0, .25)], .055, 'PaintBlue', n=12, smooth_path=3)
    M.torus(.11, .016, (.62, 0, .42), 'PaintRed', n=20)
    for i in range(14):
        M.box((.02, .36, .02), (1.23, 0, .4 + i * .32), 'Metal', bevel=0)
    for s in (-1, 1):
        M.tube([(1.23, s * .19, .2), (1.23, s * .19, 4.9)], .014, 'Metal', n=6)
    M.text('H2O', .55, (0, -1.195, 3.95), 'PaintWhite', rot=(90, 0, 0), depth=.006)
    M.col((2.4, 2.4, 1.9), (0, 0, 4.0))
    for sx in (-1, 1):
        for sy in (-1, 1):
            M.col((.2, .2, 3.0), (sx * .94, sy * .94, 1.5))


@job()
def RainCollector(M):
    M.cyl(.36, .92, (0, 0, .52), 'PlasticBlue', n=36, bevel=.03)
    for z in (.25, .52, .80):
        M.torus(.365, .018, (0, 0, z), 'PlasticBlue', n=36)
    M.lathe([(.30, 0), (.95, .55), (.97, .55), (.32, -.02)], (0, 0, 1.0), 'PlasticGrey', n=8, closed=True, smooth=False)
    for a in range(4):
        c, s = math.cos(a * PI / 2 + PI / 4), math.sin(a * PI / 2 + PI / 4)
        M.tube([(c * .55, s * .55, 0), (c * .82, s * .82, 1.40)], .025, 'Metal', n=8)
    M.cyl(.025, .10, (.40, 0, .22), 'Brass', rot=(0, 90, 0), n=12)
    M.box((.02, .10, .02), (.44, 0, .26), 'PaintRed', bevel=.004)


@job()
def Purifier(M):
    M.box((1.5, .85, .10), (0, 0, .06), 'MetalDark', bevel=.012)
    for i in range(3):
        x = -.50 + i * .36
        M.cyl(.155, 1.05, (x, .12, .72), ('GlassBlue', 'PaintWhite', 'PaintWhite')[i], n=28, bevel=.03)
        for z in (.20, 1.26):
            M.cyl(.17, .08, (x, .12, z), 'Metal', n=28)
        M.tube([(x, .12, 1.30), (x, .12, 1.42), (x + .18, .12, 1.46), (x + .36, .12, 1.42), (x + .36, .12, 1.30)][:5 if i < 2 else 2], .028, 'Metal', n=10, smooth_path=4)
    M.box((.46, .74, 1.10), (.48, 0, .66), 'PaintTeal', bevel=.025)
    screen(M, .30, .20, (.72, 0, .95), (0, 0, 0), 'Screen')
    vents(M, .5, .28, 6, (.715, 0, .42))
    M.cyl(.10, .34, (-.32, -.24, .26), 'PaintGrey', rot=(0, 90, 0), n=24)
    M.cyl(.075, .10, (-.10, -.24, .26), 'PaintBlue', rot=(0, 90, 0), n=24)
    M.tube([(-.05, -.24, .26), (.10, -.24, .30), (.25, -.24, .55)], .025, 'Copper', n=10, smooth_path=4)


@job(col='ucx')
def Greenhouse(M):
    L, W, h = 6.0, 4.0, 2.3
    M.box((L, W, .14), (0, 0, .07), 'ConcreteDark', bevel=.01)
    for s in (-1, 1):
        M.box((L, .12, .35), (0, s * (W / 2 - .06), .30), 'WoodPlanks', bevel=.01)
        M.box((.12, W, .35), (s * (L / 2 - .06), 0, .30), 'WoodPlanks', bevel=.01) if s < 0 else [M.box((.12, 1.35, .35), (s * (L / 2 - .06), q * 1.32, .30), 'WoodPlanks', bevel=.01) for q in (-1, 1)]
    ribs = 7
    prof = [(-W / 2 + .06, .4), (-W / 2 + .06, 1.55), (-1.25, h), (0, 2.85), (1.25, h), (W / 2 - .06, 1.55), (W / 2 - .06, .4)]
    for i in range(ribs):
        x = -L / 2 + .06 + i * (L - .12) / (ribs - 1)
        M.tube([(x, y, z) for y, z in prof], .032, 'PaintWhite', n=8, smooth_path=4)
    for y, z in prof[1:-1]:
        M.tube([(-L / 2 + .06, y, z), (L / 2 - .06, y, z)], .024, 'PaintWhite', n=8)
    for a, b in zip(prof[:-1], prof[1:]):
        M.add([(-L / 2 + .06, *a), (L / 2 - .06, *a), (L / 2 - .06, *b), (-L / 2 + .06, *b)], [(0, 1, 2, 3)], 'Glass')
    for s in (-1, 1):
        x = s * (L / 2 - .06)
        if s < 0:
            M.add([(x, y, z) for y, z in prof], [tuple(range(7))], 'Glass')
        else:
            M.add([(x, -W / 2 + .06, .4), (x, -.65, .4), (x, -.65, 2.1), (x, -1.25, h), (x, -W / 2 + .06, 1.55)], [(0, 1, 2, 3, 4)], 'Glass')
            M.add([(x, W / 2 - .06, .4), (x, .65, .4), (x, .65, 2.1), (x, 1.25, h), (x, W / 2 - .06, 1.55)], [(4, 3, 2, 1, 0)], 'Glass')
            for q in (-1, 1):
                M.tube([(x, q * .65, .1), (x, q * .65, 2.15)], .03, 'PaintWhite', n=8)
            M.tube([(x, -.65, 2.15), (x, .65, 2.15)], .03, 'PaintWhite', n=8)
    r = random.Random(4)
    for s in (-1, 1):
        M.box((5.3, 1.05, .34), (-.1, s * 1.25, .32), 'WoodPlanks', bevel=.012)
        M.box((5.2, .95, .06), (-.1, s * 1.25, .48), 'Soil', bevel=.01)
        for i in range(13):
            for j in range(2):
                x, y, H_ = -2.55 + i * .41, s * 1.25 + (j - .5) * .46, r.uniform(.35, .75)
                M.tube([(x, y, .48), (x + r.uniform(-.03, .03), y, .48 + H_)], .008, 'LeafCrop', n=4, cap=False)
                v, f = [], []
                for k in range(16):
                    a, z = r.uniform(0, 6.28), .50 + H_ * r.uniform(.15, 1.05)
                    d = Vector((math.cos(a), math.sin(a), r.uniform(-.2, .5)))
                    q = d.cross(Vector((0, 0, 1))).normalized() * .035
                    b = Vector((x, y, z))
                    n_ = len(v)
                    v += [b, b + d * .09 + q, b + d * .19, b + d * .09 - q]
                    f.append((n_, n_ + 1, n_ + 2, n_ + 3))
                M.add(v, f, 'LeafCrop')
                if r.random() < .5:
                    M.sphere(.032, (x + .05, y + .03, .55 + H_ * .5), 'PlasticRed', n=8)
        M.box((5.2, .10, .05), (0, s * 1.25, 2.12), 'PaintWhite', bevel=.008)
        M.box((5.1, .06, .02), (0, s * 1.25, 2.09), 'EmitPurple', bevel=0)
    M.col((L, W, .2), (0, 0, .1))
    for s in (-1, 1):
        M.col((L, .12, 2.0), (0, s * (W / 2 - .06), 1.1))
        M.col((5.3, 1.05, .5), (-.1, s * 1.25, .3))
    M.col((.12, W, 2.2), (-L / 2 + .06, 0, 1.2))
    for q in (-1, 1):
        M.col((.12, 1.3, 2.2), (L / 2 - .06, q * 1.33, 1.2))
    M.col((L, W, .15), (0, 0, 2.6))


@job()
def FarmPlot(M):
    for s in (-1, 1):
        M.box((4.0, .10, .24), (0, s * 1.95, .12), 'WoodPlanks', bevel=.01)
        M.box((.10, 3.8, .24), (s * 1.95, 0, .12), 'WoodPlanks', bevel=.01)
    M.box((3.8, 3.8, .12), (0, 0, .10), 'Soil', bevel=0)
    r = random.Random(8)
    for i in range(6):
        y = -1.55 + i * .62
        ob = M.tube([(-1.85, y, .14), (1.85, y, .14)], .15, 'Soil', n=8, flat=1.0, cap=False)
        for k in range(12):
            x = -1.72 + k * .31
            v, f = [], []
            for q in range(12):
                a = q * 2.4 + r.random()
                d = Vector((math.cos(a), math.sin(a), .55 + q * .05))
                sd = d.cross(Vector((0, 0, 1))).normalized() * .045
                b = Vector((x, y, .26))
                n_ = len(v)
                v += [b, b + d * .10 + sd, b + d * .22, b + d * .10 - sd]
                f.append((n_, n_ + 1, n_ + 2, n_ + 3))
            M.add(v, f, 'LeafCrop')


@job()
def Coop(M):
    M.box((1.9, 1.5, .08), (0, 0, .55), 'WoodPlanks', bevel=.01)
    for sx in (-1, 1):
        for sy in (-1, 1):
            M.box((.09, .09, 1.75), (sx * .88, sy * .68, .87), 'WoodPlanks', bevel=.01)
    for s in (-1, 1):
        for i in range(5):
            M.box((1.8, .03, .20), (0, s * .73, .72 + i * .21), 'WoodPlanks', bevel=.006)
    for i in range(5):
        M.box((.03, 1.4, .20), (-.93, 0, .72 + i * .21), 'PaintRed', bevel=.006)
        if i > 2:
            M.box((.03, 1.4, .20), (.93, 0, .72 + i * .21), 'PaintRed', bevel=.006)
    for q in (-1, 1):
        M.box((.03, .45, .60), (.93, q * .48, .90), 'PaintRed', bevel=.006)
        M.box((2.15, 1.05, .05), (0, q * .42, 1.98), 'Corrugated', rot=(q * -28, 0, 0), bevel=.006)
    M.box((1.0, .40, .03), (1.38, 0, .30), 'WoodPlanks', rot=(0, 30, 0), bevel=.005)
    for i in range(6):
        M.box((.02, .38, .02), (1.0 + i * .15, 0, .53 - i * .088), 'WoodPlanks', bevel=0)
    for k, (x, y, a) in enumerate(((1.7, .7, 20), (1.2, -.9, 200), (-1.4, .4, 90))):
        with M.at((x, y, 0), (0, 0, a)):
            c = 'PlasticWhite' if k != 1 else 'Leather'
            M.sphere(.13, (0, 0, .22), c, n=16, scale=(1.35, .9, 1))
            M.sphere(.065, (.17, 0, .38), c, n=12)
            M.tube([(.09, 0, .26), (.16, 0, .36)], .05, c, n=8)
            M.cyl(.02, .06, (.25, 0, .375), 'PaintYellow', rot=(0, 90, 0), n=8, r2=.002)
            M.box((.06, .012, .05), (.17, 0, .455), 'PaintRed', bevel=.004)
            M.box((.14, .03, .14), (-.18, 0, .30), c, rot=(0, -40, 0), bevel=.01)
            for s in (-1, 1):
                M.tube([(0, s * .04, .12), (.01, s * .04, .01), (.05, s * .04, .008)], .008, 'PaintYellow', n=5)


@job()
def Stove(M):
    M.box((.85, 1.7, .86), (0, 0, .47), 'Metal', bevel=.015)
    M.box((.90, 1.76, .05), (0, 0, .92), 'Chrome', bevel=.008)
    for sy in (-1, 1):
        for sx in (-1, 1):
            M.torus(.11, .010, (sx * .19, sy * .30 - .25, .955), 'MetalDark', n=24)
            for a in range(4):
                M.box((.26, .012, .012), (sx * .19, sy * .30 - .25, .965), 'MetalDark', rot=(0, 0, a * 45), bevel=0)
    M.box((.012, .72, .46), (.432, -.36, .48), 'GlassDark', bevel=.01)
    M.tube([(.47, -.68, .76), (.47, -.04, .76)], .014, 'Chrome', n=10)
    for i in range(5):
        M.cyl(.026, .04, (.44, -.66 + i * .15, .85), 'Plastic', rot=(0, 90, 0), n=16)
    M.box((.55, .50, .02), (0, .55, .95), 'MetalDark', bevel=.004)
    M.cyl(.15, .20, (.0, -.55, 1.07), 'Metal', n=28)
    M.cyl(.155, .015, (.0, -.55, 1.18), 'Chrome', n=28)
    M.sphere(.02, (0, -.55, 1.20), 'Plastic', n=10)
    M.cyl(.13, .05, (.18, .05, .99), 'MetalDark', n=28)
    M.tube([(.30, .05, 1.0), (.55, .10, 1.03)], .013, 'Plastic', n=8)
    M.box((.05, 1.7, .55), (-.41, 0, 1.22), 'Metal', bevel=.01)
    feet(M, .36, .78)


# ------------------------------------------------------------------ turrets: base + head
@job()
def TurretMG(M):
    tripod(M, 1.02, .58)
    M.box((.26, .20, .30), (-.18, 0, .62), 'PaintOlive', bevel=.02)
    M.cyl(.012, .05, (-.04, .06, .70), 'EmitGreen', rot=(0, 90, 0), n=10)
    M.socket('Head', (0, 0, 1.04))


def gun_yoke(M, w=.24, h=.26, m='PaintOlive'):
    M.cyl(.12, .06, (0, 0, .03), 'Metal', n=28)
    for s in (-1, 1):
        M.box((.20, .035, h + .08), (0, s * w / 2, .06 + h / 2), m, bevel=.012)
        M.cyl(.05, .03, (0, s * (w / 2 + .025), .06 + h * .72), 'Metal', rot=(90, 0, 0), n=20)


@job(col='none')
def TurretMG_Head(M):
    gun_yoke(M)
    z = .25
    M.box((.56, .17, .19), (-.02, 0, z), 'PaintOlive', bevel=.018)
    M.box((.30, .12, .06), (-.05, 0, z + .12), 'Gunmetal', bevel=.012)
    barrel(M, .78, .022, (.26, 0, z + .01))
    M.cyl(.036, .34, (.42, 0, z + .01), 'Gunmetal', rot=(0, 90, 0), n=16)
    for i in range(5):
        for a in range(6):
            M.cyl(.006, .012, (.30 + i * .06, .036 * math.cos(a * PI / 3), z + .01 + .036 * math.sin(a * PI / 3)), 'Rubber', rot=(a * 60 - 90, 0, 0), n=6, bevel=0)
    M.box((.24, .20, .22), (-.06, .20, z - .03), 'PaintOlive', bevel=.015)
    M.tube([(-.06, .16, z + .09), (-.03, .12, z + .13), (0, .07, z + .10)], .022, 'Brass', n=8, smooth_path=4, flat=.5)
    M.box((.12, .09, .09), (.12, -.14, z + .08), 'Plastic', bevel=.012)
    M.cyl(.032, .03, (.19, -.14, z + .08), 'EmitRed', rot=(0, 90, 0), n=20)
    M.box((.16, .13, .15), (-.34, 0, z), 'MetalDark', bevel=.015)
    M.cyl(.008, .28, (-.36, .05, z + .20), 'Plastic', n=6)


@job()
def TurretMinigun(M):
    M.cyl(.52, .12, (0, 0, .06), 'ConcreteDark', n=36, bevel=.02)
    M.lathe([(.40, .12), (.34, .22), (.24, .55), (.24, .95), (.30, 1.05), (.30, 1.10)], (0, 0, 0), 'PaintGrey', n=32)
    M.ring(6, lambda i, a: M.box((.05, .05, .50), (.31, 0, .36), 'MetalDark', rot=(0, -18, 0), bevel=.01))
    hazard(M, .40, .06, (.25, 0, .82))
    M.socket('Head', (0, 0, 1.12))
    M.label(15, .24, .24, (.262, .0, .60), (0, -12, 0))


@job(col='none')
def TurretMinigun_Head(M):
    gun_yoke(M, .34, .34, 'PaintGrey')
    z = .32
    M.box((.52, .26, .26), (-.10, 0, z), 'PaintGrey', bevel=.025)
    M.cyl(.105, .16, (.20, 0, z), 'Gunmetal', rot=(0, 90, 0), n=28)
    for i in range(6):
        a = i * PI / 3
        barrel(M, .80, .014, (.26, .058 * math.cos(a), z + .058 * math.sin(a)), brake=False, n=12)
    for x in (.50, .78, 1.0):
        M.cyl(.085, .022, (x, 0, z), 'MetalDark', rot=(0, 90, 0), n=28)
    for s in (-1, 1):
        M.box((.42, .20, .34), (-.12, s * .30, z - .02), 'PaintOlive', bevel=.02)
        M.tube([(-.05, s * .24, z + .14), (.04, s * .18, z + .19), (.10, s * .09, z + .10)], .028, 'Brass', n=8, smooth_path=4, flat=.5)
    M.box((.14, .20, .12), (.10, 0, z + .20), 'Plastic', bevel=.014)
    for y in (-.045, .045):
        M.cyl(.030, .03, (.18, y, z + .20), 'EmitRed', rot=(0, 90, 0), n=18)


@job()
def TurretCannon(M):
    M.cyl(.85, .16, (0, 0, .08), 'ConcreteDark', n=40, bevel=.03)
    M.lathe([(.68, .16), (.62, .34), (.45, .80), (.45, 1.25), (.56, 1.40), (.56, 1.48)], (0, 0, 0), 'PaintOlive', n=36)
    M.ring(8, lambda i, a: M.box((.05, .10, .62), (.53, 0, .50), 'PaintOlive', rot=(0, -18, 0), bevel=.012))
    M.ring(12, lambda i, a: M.cyl(.022, .03, (.76, 0, .175), 'Metal', n=6, smooth=False))
    M.socket('Head', (0, 0, 1.50))
    M.label(15, .30, .30, (.465, 0, 1.02))


@job(col='none')
def TurretCannon_Head(M):
    M.cyl(.50, .08, (0, 0, .04), 'Metal', n=36)
    z = .42
    M.prism([(-.62, .08), (.48, .08), (.62, .36), (.40, .74), (-.50, .74), (-.68, .40)], .74, (0, 0, 0), 'PaintOlive', bevel=.025)
    M.box((.34, .28, .26), (.52, 0, z), 'MetalDark', bevel=.03)
    for s in (-1, 1):
        barrel(M, 1.65, .038, (.62, s * .085, z), 'Gunmetal')
        M.cyl(.058, .55, (.92, s * .085, z), 'MetalDark', rot=(0, 90, 0), n=20)
        M.box((.60, .16, .42), (-.12, s * .45, .42), 'PaintOlive', bevel=.02)
        for i in range(4):
            M.cyl(.030, .12, (-.32 + i * .13, s * .54, .42), 'Brass', rot=(0, 90, 0), n=12)
    M.box((.20, .30, .18), (.10, .10, .84), 'Plastic', bevel=.018)
    M.cyl(.055, .04, (.21, .10, .84), 'EmitRed', rot=(0, 90, 0), n=24)
    M.cyl(.10, .16, (-.30, -.15, .82), 'PlasticGrey', n=24)
    M.cyl(.10, .04, (-.30, -.15, .92), 'EmitOrange', n=24)


@job()
def TurretMissile(M):
    M.box((1.6, 1.6, .16), (0, 0, .08), 'ConcreteDark', bevel=.03)
    M.lathe([(.60, .16), (.50, .30), (.38, .60), (.38, 1.15), (.48, 1.30)], (0, 0, 0), 'PaintTan', n=8, smooth=False)
    for s in (-1, 1):
        M.box((.9, .10, .30), (0, s * .52, .32), 'PaintTan', bevel=.02)
    M.socket('Head', (0, 0, 1.32))


@job(col='none')
def TurretMissile_Head(M):
    M.cyl(.44, .10, (0, 0, .05), 'Metal', n=32)
    M.box((.50, .46, .50), (-.10, 0, .34), 'PaintTan', bevel=.025)
    for s in (-1, 1):
        with M.at((.05, s * .60, .52), (0, -8, 0)):
            M.box((1.25, .62, .66), (0, 0, 0), 'PaintTan', bevel=.02)
            for j in range(2):
                for k in range(2):
                    y, z = (j - .5) * .29, (k - .5) * .31
                    M.cyl(.125, .03, (.63, y, z), 'MetalDark', rot=(0, 90, 0), n=24, inner=.105)
                    M.lathe([(0, .16), (.05, .10), (.092, 0), (.092, -.20)][::-1], (.50, y, z), 'PaintRed' if (j + k) % 2 else 'PaintWhite', rot=(0, 90, 0), n=20)
            M.box((.02, .60, .64), (-.63, 0, 0), 'MetalDark', bevel=0)
        M.cyl(.09, .20, (-.10, s * .30, .46), 'Metal', rot=(90, 0, 0), n=20)
    M.box((.20, .28, .22), (.12, 0, .70), 'Plastic', bevel=.02)
    M.cyl(.06, .03, (.23, 0, .70), 'EmitRed', rot=(0, 90, 0), n=24)
    M.lathe([(.02, 0), (.20, .05), (.24, .12)], (-.25, 0, .72), 'PlasticWhite', rot=(0, 55, 0), n=24)


@job()
def TurretFlame(M):
    tripod(M, .98, .52, 'PaintRed')
    M.cyl(.14, .55, (-.38, .18, .34), 'PaintRed', n=28, bevel=.05)
    M.cyl(.14, .55, (-.38, -.18, .34), 'PaintRed', n=28, bevel=.05)
    for s in (-1, 1):
        M.cyl(.04, .08, (-.38, s * .18, .65), 'Brass', n=16)
        M.tube([(-.38, s * .18, .68), (-.22, s * .10, .80), (-.06, 0, .82)], .02, 'Rubber', n=8, smooth_path=4)
    M.socket('Head', (0, 0, 1.0))


@job(col='none')
def TurretFlame_Head(M):
    gun_yoke(M, .24, .24, 'PaintRed')
    z = .23
    M.box((.42, .16, .18), (-.04, 0, z), 'PaintRed', bevel=.02)
    M.cyl(.05, .45, (.38, 0, z), 'MetalDark', rot=(0, 90, 0), n=20)
    M.lathe([(.045, 0), (.05, .10), (.085, .22), (.075, .22), (.04, .06)], (.60, 0, z), 'MetalRust', rot=(0, 90, 0), n=24, closed=True)
    M.tube([(.10, 0, z - .10), (.45, 0, z - .11), (.72, 0, z - .06)], .012, 'Brass', n=8)
    M.cyl(.012, .03, (.75, 0, z - .045), 'EmitBlue', rot=(0, 60, 0), n=10)
    M.box((.10, .08, .08), (.10, -.13, z + .08), 'Plastic', bevel=.012)
    M.cyl(.028, .03, (.16, -.13, z + .08), 'EmitRed', rot=(0, 90, 0), n=18)


@job(col='ucx')
def TurretTesla(M):
    M.cyl(.85, .20, (0, 0, .10), 'ConcreteDark', n=8, bevel=.03, smooth=False)
    M.cyl(.55, .50, (0, 0, .45), 'PaintNavy', n=36, bevel=.03)
    M.ring(8, lambda i, a: M.box((.03, .16, .36), (.55, 0, .45), 'MetalDark', bevel=.01))
    M.cyl(.24, 2.1, (0, 0, 1.75), 'PlasticGrey', n=32)
    pts = [(.30 * math.cos(i * .62), .30 * math.sin(i * .62), .78 + i * .0133) for i in range(150)]
    M.tube(pts, .024, 'Copper', n=8)
    for z in (.74, 2.82):
        M.cyl(.36, .06, (0, 0, z), 'MetalDark', n=36)
    M.torus(.50, .15, (0, 0, 3.10), 'Chrome', n=48, k=18)
    M.cyl(.36, .10, (0, 0, 3.10), 'Metal', n=36)
    M.sphere(.17, (0, 0, 3.36), 'EmitBlue', n=28)
    M.ring(4, lambda i, a: (M.tube([(.62, 0, .55), (.66, 0, 1.3), (.42, 0, 2.7)], .03, 'MetalDark', n=8, smooth_path=3), M.cyl(.06, .14, (.64, 0, 1.0), 'PlasticWhite', n=16)))
    M.col((1.6, 1.6, .7), (0, 0, .35))
    M.col((1.1, 1.1, 2.9), (0, 0, 2.1))


@job()
def TurretLaser(M):
    M.cyl(.62, .14, (0, 0, .07), 'ConcreteDark', n=6, bevel=.02, smooth=False)
    M.lathe([(.46, .14), (.40, .26), (.24, .50), (.22, 1.10), (.32, 1.26), (.32, 1.32)], (0, 0, 0), 'PlasticWhite', n=36)
    M.ring(3, lambda i, a: (M.box((.10, .07, .85), (.31, 0, .60), 'MetalDark', rot=(0, -10, 0), bevel=.015), M.box((.02, .03, .60), (.365, 0, .62), 'EmitCyan', rot=(0, -10, 0), bevel=0)))
    M.socket('Head', (0, 0, 1.34))


@job(col='none')
def TurretLaser_Head(M):
    M.cyl(.28, .06, (0, 0, .03), 'Metal', n=36)
    for s in (-1, 1):
        M.box((.24, .06, .48), (0, s * .32, .28), 'PlasticWhite', bevel=.025)
        M.cyl(.09, .05, (0, s * .37, .38), 'EmitCyan', rot=(90, 0, 0), n=28)
    M.sphere(.27, (0, 0, .38), 'PlasticWhite', n=36)
    M.cyl(.15, .42, (.32, 0, .38), 'MetalDark', rot=(0, 90, 0), n=32)
    for i in range(4):
        M.torus(.155, .016, (.20 + i * .10, 0, .38), 'Chrome', rot=(0, 90, 0), n=32)
    M.cyl(.115, .02, (.535, 0, .38), 'EmitCyan', rot=(0, 90, 0), n=32)
    M.cyl(.165, .04, (.52, 0, .38), 'Metal', rot=(0, 90, 0), n=32, inner=.12)
    M.box((.20, .26, .10), (-.24, 0, .38), 'MetalDark', bevel=.02)


@job()
def TurretRail(M):
    M.box((2.4, 2.4, .24), (0, 0, .12), 'ConcreteDark', bevel=.04)
    M.lathe([(1.0, .24), (.92, .50), (.70, .90), (.70, 1.70), (.88, 1.90), (.88, 2.0)], (0, 0, 0), 'PaintNavy', n=40)
    M.ring(8, lambda i, a: (M.box((.12, .16, 1.0), (.84, 0, .80), 'MetalDark', rot=(0, -12, 0), bevel=.02), M.box((.02, .06, .70), (.915, 0, .85), 'EmitBlue', rot=(0, -12, 0), bevel=0)))
    for s in (-1, 1):
        M.box((.60, .36, .90), (-.80, s * .75, .68), 'PaintGrey', bevel=.03)
    M.socket('Head', (0, 0, 2.02))
    M.label(15, .46, .46, (.715, 0, 1.35))


@job(col='none')
def TurretRail_Head(M):
    M.cyl(.80, .10, (0, 0, .05), 'Metal', n=40)
    M.prism([(-1.05, .10), (.75, .10), (.95, .45), (.70, .95), (-.85, .95), (-1.15, .55)], 1.15, (0, 0, 0), 'PaintNavy', bevel=.035)
    for s in (-1, 1):
        M.box((3.7, .10, .26), (2.35, s * .125, .55), 'Gunmetal', bevel=.015)
        M.box((3.6, .012, .05), (2.35, s * .072, .55), 'EmitBlue', bevel=0)
    for i in range(9):
        M.box((.14, .46, .44), (.80 + i * .40, 0, .55), 'MetalDark' if i % 2 else 'Metal', bevel=.02)
        M.box((.05, .47, .05), (.80 + i * .40, 0, .78), 'EmitBlue', bevel=0)
    for s in (-1, 1):
        for i in range(3):
            M.cyl(.13, .55, (-.55 + i * .38, s * .66, .52), 'Copper', n=24, bevel=.03)
            M.cyl(.14, .05, (-.55 + i * .38, s * .66, .82), 'MetalDark', n=24)
    M.box((.30, .40, .20), (.35, 0, 1.05), 'Plastic', bevel=.02)
    M.cyl(.075, .04, (.52, 0, 1.05), 'EmitRed', rot=(0, 90, 0), n=28)


# ------------------------------------------------------------------ other defenses
@job()
def Sonic(M):
    M.cyl(.60, .16, (0, 0, .08), 'ConcreteDark', n=36, bevel=.02)
    M.cyl(.12, 1.5, (0, 0, .90), 'MetalDark', n=24)
    for k in range(4):
        with M.at((0, 0, 1.75), (0, 0, k * 90)):
            M.lathe([(.05, 0), (.10, .10), (.20, .22), (.36, .30), (.38, .30), (.21, .19), (.11, .06)], (.12, 0, 0), 'PaintOrange', rot=(0, 90, 0), n=32, closed=True)
            M.cyl(.055, .06, (.18, 0, 0), 'EmitPurple', rot=(0, 90, 0), n=20)
    M.box((.30, .30, .34), (0, 0, 1.75), 'MetalDark', bevel=.03)
    M.sphere(.09, (0, 0, 2.05), 'EmitPurple', n=20)
    M.box((.34, .24, .48), (-.26, 0, .42), 'PaintGrey', bevel=.02)


@job()
def Shield(M):
    M.cyl(1.25, .20, (0, 0, .10), 'ConcreteDark', n=8, bevel=.03, smooth=False)
    M.cyl(.85, .32, (0, 0, .34), 'PaintNavy', n=44, bevel=.03)
    M.torus(.86, .05, (0, 0, .50), 'EmitCyan', n=48)
    M.ring(4, lambda i, a: (M.tube([(.80, 0, .45), (.98, 0, 1.0), (.78, 0, 1.75), (.36, 0, 2.15)], [.11, .10, .085, .05], 'PlasticWhite', n=14, smooth_path=5), M.tube([(.915, 0, .70), (1.065, 0, 1.05), (.90, 0, 1.70)], .018, 'EmitCyan', n=8, smooth_path=4)), start=45)
    M.cyl(.24, .55, (0, 0, .75), 'Metal', n=32)
    M.sphere(.36, (0, 0, 1.42), 'GlassBlue', n=40)
    M.sphere(.20, (0, 0, 1.42), 'EmitCyan', n=28)
    for k in range(3):
        M.torus(.44, .018, (0, 0, 1.42), 'Chrome', rot=(k * 60, 35, k * 40), n=44)
    M.label(0, .30, .30, (.86, 0, .32))


@job()
def Repeller(M):
    M.cyl(.45, .14, (0, 0, .07), 'ConcreteDark', n=36, bevel=.02)
    M.lathe([(.26, .14), (.16, .45), (.11, 1.4), (.14, 1.62)], (0, 0, 0), 'PlasticWhite', n=32)
    for i in range(4):
        M.torus(.17 - i * .008, .015, (0, 0, .60 + i * .22), 'EmitGreen', n=36)
    M.lathe([(.14, 0), (.40, .10), (.44, .18), (.40, .20), (.10, .10)], (0, 0, 1.62), 'PlasticWhite', n=40, closed=True)
    M.sphere(.16, (0, 0, 1.88), 'EmitGreen', n=28)
    M.ring(3, lambda i, a: M.tube([(.38, 0, 1.80), (.30, 0, 2.05), (0, 0, 2.16)], .014, 'Chrome', n=8, smooth_path=4))


@job()
def Searchlight(M):
    tripod(M, 1.30, .62, 'PaintGrey')
    M.socket('Head', (0, 0, 1.34))


@job(col='none')
def Searchlight_Head(M):
    M.cyl(.10, .06, (0, 0, .03), 'Metal', n=24)
    M.tube([(0, -.36, .40), (0, -.36, .12), (0, 0, .06), (0, .36, .12), (0, .36, .40)], .028, 'PaintGrey', n=10, smooth_path=4)
    M.lathe([(0, -.34), (.16, -.32), (.26, -.18), (.31, .02), (.32, .24), (.29, .24), (.27, .04), (0, .02)], (0, 0, .42), 'PaintGrey', rot=(0, 90, 0), n=40)
    M.cyl(.285, .02, (.20, 0, .42), 'EmitWhite', rot=(0, 90, 0), n=40)
    for i in range(3):
        M.box((.012, .57, .014), (.235, 0, .28 + i * .14), 'MetalDark', bevel=0)
    for i in range(4):
        M.torus(.27 - i * .02, .012, (-.10 - i * .05, 0, .42), 'MetalDark', rot=(0, 90, 0), n=36)


@job()
def Siren(M):
    M.cyl(.24, .08, (0, 0, .04), 'ConcreteDark', n=28)
    M.cyl(.045, 2.3, (0, 0, 1.2), 'MetalDark', n=16)
    for s in (-1, 1):
        M.lathe([(.05, 0), (.07, .12), (.13, .28), (.26, .42), (.27, .42), (.14, .26), (.08, .10)], (0, s * .08, 2.32), 'PaintRed', rot=(s * -90, 0, 0), n=32, closed=True)
    M.cyl(.10, .20, (0, 0, 2.32), 'MetalDark', rot=(90, 0, 0), n=24)
    M.cyl(.07, .12, (0, 0, 2.50), 'EmitOrange', n=20)
    M.box((.14, .20, .28), (.10, 0, 1.25), 'PaintGrey', bevel=.015)


@job(col='ucx')
def Watchtower(M):
    h = 5.2
    for sx in (-1, 1):
        for sy in (-1, 1):
            M.tube([(sx * 1.35, sy * 1.35, 0), (sx * 1.10, sy * 1.10, h)], .085, 'WoodPlanks', n=8)
            M.box((.4, .4, .10), (sx * 1.35, sy * 1.35, .05), 'ConcreteDark', bevel=.015)
            M.box((.11, .11, 2.3), (sx * 1.38, sy * 1.38, h + 1.2), 'WoodPlanks', bevel=.01)
    for a in range(4):
        with M.at((0, 0, 0), (0, 0, a * 90)):
            for z0, z1 in ((.5, 2.6), (2.6, 4.7)):
                k0, k1 = 1.35 - .25 * z0 / h, 1.35 - .25 * z1 / h
                M.tube([(k0, -k0, z0), (k1, k1, z1)], .035, 'WoodPlanks', n=6)
                M.tube([(k0, k0, z0), (k1, -k1, z1)], .035, 'WoodPlanks', n=6)
                M.tube([(k1, -k1, z1), (k1, k1, z1)], .05, 'WoodPlanks', n=6)
            if a:
                for i in range(4):
                    M.box((.035, 2.75, .20), (1.44, 0, h + .22 + i * .24), 'WoodPlanks', bevel=.006)
            M.box((.06, 2.9, .07), (1.44, 0, h + 1.12), 'WoodPlanks', bevel=.01)
    for i in range(12):
        M.box((2.95, .235, .06), (0, -1.36 + i * .247, h), 'WoodPlanks', bevel=.006)
    M.lathe([(2.25, 0), (0, .95)], (0, 0, h + 2.32), 'Corrugated', rot=(0, 0, 45), n=4, smooth=False)
    M.box((2.9, 2.9, .05), (0, 0, h + 2.33), 'WoodPlanks', bevel=0)
    for i in range(17):
        M.box((.05, .50, .05), (1.62 - i * .008, 0, .30 + i * .30), 'WoodPlanks', bevel=.008)
    for s in (-1, 1):
        M.tube([(1.64, s * .27, 0), (1.50, s * .27, h + 1.1)], .035, 'WoodPlanks', n=6)
    M.sphere(.10, (0, 0, h + 2.15), 'EmitWarm', n=16)
    M.col((2.95, 2.95, .12), (0, 0, h))
    for a in range(1, 4):
        M.col((.08, 2.9, 1.1) if a == 2 else (2.9, .08, 1.1), ((-1.44, 0, h + .6) if a == 2 else (0, 1.44 if a == 1 else -1.44, h + .6)))
    for sx in (-1, 1):
        for sy in (-1, 1):
            M.col((.25, .25, h), (sx * 1.22, sy * 1.22, h / 2))
    M.col((3.0, 3.0, .2), (0, 0, h + 2.4))


@job()
def Sandbags(M):
    r = random.Random(2)
    for row in range(4):
        n = 5 - (row % 2)
        for i in range(n):
            for d in range(2 if row < 3 else 1):
                y = (i - (n - 1) / 2) * .50
                x = (d - .5) * .34 if row < 3 else 0
                M.sphere(.27, (x + r.uniform(-.02, .02), y + r.uniform(-.02, .02), .11 + row * .185), 'Burlap', rot=(r.uniform(-5, 5), r.uniform(-5, 5), r.uniform(-8, 8)), n=18, scale=(.72, 1.0, .42))
                M.box((.05, .05, .05), (x, y + .26, .13 + row * .185), 'Burlap', bevel=.012)


@job()
def Barricade(M):
    for s in (-1, 1):
        M.prism([(-.42, 0), (.42, 0), (.06, 1.25), (-.06, 1.25)], .07, (0, s * .92, 0), 'MetalDark', bevel=.012)
    M.box((.05, 2.05, 1.05), (.10, 0, .66), 'MetalPlate', rot=(0, -14, 0), bevel=.01)
    hazard(M, 2.0, .16, (.165, 0, .98), (0, -14, 0), 10)
    for s in (-1, 1):
        M.tube([(.30, s * .92, .30), (.95, s * .92, .85)], .035, 'Metal', n=8)
        M.cyl(.02, .30, (1.05, s * .92, .94), 'Metal', rot=(0, 50, 0), n=8, r2=.002)
    M.bolts([(.19, y, z) for y in (-.92, .92) for z in (.35, .75)], .022, .02, rot=(0, 90, 0))


@job()
def Barrier(M):
    M.prism([(-.32, 0), (.32, 0), (.32, .08), (.16, .32), (.10, .95), (-.10, .95), (-.16, .32), (-.32, .08)], 2.4, (0, 0, 0), 'Concrete', bevel=.012)
    for s in (-1, 1):
        M.box((.10, .30, .08), (0, s * .75, .04), 'ConcreteDark', bevel=0)
        M.tube([(-.05, s * .6, .95), (-.05, s * .6, 1.02), (.05, s * .6, 1.02), (.05, s * .6, .95)], .012, 'MetalRust', n=6)


@job(col='box')
def BarbedWire(M):
    pts = [(.42 * math.cos(i * .42), -1.95 + i * .0197, .46 + .42 * math.sin(i * .42)) for i in range(199)]
    M.tube(pts, .009, 'Metal', n=5)
    r = random.Random(1)
    for i in range(0, 198, 3):
        p = pts[i]
        for k in range(2):
            d = Vector((r.uniform(-1, 1), r.uniform(-1, 1), r.uniform(-1, 1))).normalized() * .045
            M.tube([Vector(p) - d, Vector(p) + d], .005, 'Metal', n=3, cap=False)
    for s in (-1, 0, 1):
        M.tube([(-.35, s * 1.8, 0), (.30, s * 1.8, 1.0)], .025, 'MetalRust', n=6)
        M.tube([(.35, s * 1.8, 0), (-.30, s * 1.8, 1.0)], .025, 'MetalRust', n=6)


@job(col='box')
def Fence(M):
    for s in (-1, 0, 1):
        M.cyl(.035, 2.3, (0, s * 1.96, 1.15), 'Metal', n=14)
        M.sphere(.045, (0, s * 1.96, 2.31), 'Metal', n=12)
    for z in (.10, 2.2):
        M.tube([(0, -1.98, z), (0, 1.98, z)], .022, 'Metal', n=8)
    n = 26
    for i in range(-14, n):
        y0 = -1.96 + i * .152
        for sg in (-1, 1):
            a = (y0 if sg > 0 else -y0, .12)
            b = (a[0] + sg * 2.08, 2.20)
            lo, hi = -1.96, 1.96
            pts = [a, b]
            t0, t1 = 0, 1
            dy = b[0] - a[0]
            for lim, s in ((lo, 1), (hi, -1)):
                fa, fb = (a[0] - lim) * s, (b[0] - lim) * s
                if fa < 0 and fb < 0:
                    t0 = 2
                elif fa < 0:
                    t0 = max(t0, fa / (fa - fb))
                elif fb < 0:
                    t1 = min(t1, fa / (fa - fb))
            if t0 < t1:
                M.tube([(sg * .003, a[0] + dy * t, .12 + 2.08 * t) for t in (t0, t1)], .0042, 'Metal', n=3, cap=False)
    for k in range(3):
        M.tube([(.08 + k * .07, -1.98, 2.36 + k * .09), (.08 + k * .07, 1.98, 2.36 + k * .09)], .006, 'Metal', n=4)
    for s in (-1, 0, 1):
        M.tube([(0, s * 1.96, 2.28), (.25, s * 1.96, 2.60)], .018, 'Metal', n=6)


@job(col='box')
def FenceWood(M):
    for s in (-1, 0, 1):
        M.box((.13, .13, 1.35), (0, s * 1.92, .67), 'WoodPlanks', bevel=.02)
        M.lathe([(.092, 0), (0, .09)], (0, s * 1.92, 1.345), 'WoodPlanks', rot=(0, 0, 45), n=4, smooth=False)
    for z in (.40, .78, 1.14):
        M.box((.05, 3.98, .15), (.085, 0, z), 'WoodPlanks', bevel=.012)


@job(col='ucx')
def Gate(M):
    for s in (-1, 1):
        M.box((.42, .42, 2.8), (0, s * 2.0, 1.4), 'Concrete', bevel=.025)
        M.box((.50, .50, .10), (0, s * 2.0, 2.85), 'MetalDark', bevel=.02)
        M.cyl(.07, .12, (0, s * 2.0, 2.97), 'EmitOrange', n=18)
        M.col((.42, .42, 2.8), (0, s * 2.0, 1.4))
    for z in (.25, 1.25, 2.3):
        M.box((.07, 3.56, .09), (0, 0, z), 'MetalDark', bevel=.01)
    for i in range(22):
        M.box((.03, .03, 2.25), (0, -1.70 + i * .162, 1.30), 'MetalDark', bevel=.004)
        M.cyl(.022, .14, (0, -1.70 + i * .162, 2.48), 'MetalDark', n=4, r2=.002, smooth=False)
    M.box((.09, .9, .42), (0, 0, 1.40), 'PaintYellow', bevel=.012)
    M.text('STAFF ONLY', .13, (.05, 0, 1.40), 'PaintBlack', depth=.004)


@job()
def Mine(M):
    M.lathe([(.20, 0), (.22, .03), (.20, .07), (.12, .09), (0, .095)], (0, 0, 0), 'PaintOlive', n=32)
    M.cyl(.055, .03, (0, 0, .105), 'MetalDark', n=24)
    M.cyl(.02, .02, (0, 0, .125), 'EmitRed', n=14)
    M.ring(4, lambda i, a: M.box((.07, .03, .03), (.21, 0, .035), 'MetalDark', bevel=.006))


# ------------------------------------------------------------------ science and comms
@job(col='ucx')
def RadioTower(M):
    M.box((1.7, 1.7, .22), (0, 0, .11), 'ConcreteDark', bevel=.03)
    h, w0, w1 = 13.0, .62, .20
    lv = 13
    leg = lambda k, t: (w0 + (w1 - w0) * t) * Vector((math.cos(k * 2 * PI / 3), math.sin(k * 2 * PI / 3), 0)) + Vector((0, 0, .2 + h * t))
    for k in range(3):
        M.tube([leg(k, 0), leg(k, 1)], [.045, .028], 'PaintRed', n=8)
        for i in range(lv):
            t, u = i / lv, (i + 1) / lv
            M.tube([leg(k, t), leg((k + 1) % 3, t)], .016, 'PaintWhite' if i % 4 < 2 else 'PaintRed', n=5)
            M.tube([leg(k, t), leg((k + 1) % 3, u)], .014, 'PaintWhite' if i % 4 < 2 else 'PaintRed', n=5)
    M.cyl(.03, 2.4, (0, 0, h + 1.3), 'Metal', n=10)
    M.sphere(.10, (0, 0, h + 2.55), 'EmitRed', n=16)
    for z, a in ((8.6, 0), (9.4, 130), (10.4, 240)):
        with M.at((0, 0, z), (0, 0, a)):
            M.lathe([(.04, .10), (.26, .14), (.36, .24), (.345, .25), (.25, .16), (.03, .125)], (.30, 0, 0), 'PlasticWhite', rot=(0, 90, 0), n=28, closed=True)
            M.cyl(.02, .30, (.45, 0, 0), 'Metal', rot=(0, 90, 0), n=8)
    for z in (11.2, 12.0):
        for a in range(3):
            with M.at((0, 0, z), (0, 0, a * 120 + 60)):
                M.box((.07, .14, .75), (.38, 0, 0), 'PlasticWhite', bevel=.02)
                M.tube([(.10, 0, 0), (.36, 0, 0)], .015, 'Metal', n=6)
    M.box((.55, .75, 1.05), (.95, 0, .72), 'PaintGrey', bevel=.025)
    screen(M, .36, .22, (1.24, 0, .95), (0, 0, 0), 'ScreenCode')
    M.tube([(.70, 0, 1.0), (.35, 0, 1.4), (.12, 0, 2.2)], .03, 'Rubber', n=8, smooth_path=4)
    for k in range(3):
        d = Vector((math.cos(k * 2 * PI / 3 + PI / 3), math.sin(k * 2 * PI / 3 + PI / 3), 0))
        M.tube([d * .3 + Vector((0, 0, 9)), d * 2.6 + Vector((0, 0, .05))], .008, 'Metal', n=4)
        M.box((.24, .24, .12), tuple(d * 2.6 + Vector((0, 0, .06))), 'ConcreteDark', bevel=.02)
    M.col((1.7, 1.7, .22), (0, 0, .11))
    M.col((1.1, 1.1, 13), (0, 0, 6.5))
    M.col((.55, .75, 1.05), (.95, 0, .72))


@job()
def SatDish(M):
    M.cyl(.55, .14, (0, 0, .07), 'ConcreteDark', n=36, bevel=.02)
    M.cyl(.12, 1.0, (0, 0, .60), 'PaintWhite', n=24)
    M.box((.34, .40, .30), (0, 0, 1.16), 'PaintGrey', bevel=.03)
    with M.at((0, 0, 1.30), (0, 48, 0)):
        M.lathe([(0, 0), (.5, .07), (.95, .26), (1.25, .48), (1.27, .47), (.96, .23), (.5, .04), (0, -.03)], (0, 0, .15), 'PaintWhite', n=48)
        for a in range(3):
            c, s = math.cos(a * 2.094), math.sin(a * 2.094)
            M.tube([(c * 1.05, s * 1.05, .48), (c * .05, s * .05, 1.30)], .016, 'Metal', n=6)
        M.cyl(.07, .16, (0, 0, 1.32), 'MetalDark', n=20)
        M.cyl(.09, .10, (0, 0, .08), 'MetalDark', n=20)
        for k in range(8):
            with M.at((0, 0, .15), (0, 0, k * 45)):
                M.tube([(.15, 0, -.03), (.65, 0, .06), (1.15, 0, .36)], .012, 'Metal', n=5)


@job()
def Radar(M):
    M.cyl(1.45, .22, (0, 0, .11), 'ConcreteDark', n=44, bevel=.03)
    M.cyl(1.15, 1.35, (0, 0, .90), 'PaintGrey', n=12, bevel=.03, smooth=False)
    M.box((.08, .85, 1.1), (1.12, 0, .80), 'PaintTeal', bevel=.012)
    M.cyl(1.32, .10, (0, 0, 1.62), 'MetalDark', n=44)
    rings, seg = 7, 16
    pts = [[Vector((1.45 * math.cos(b) * math.cos(a), 1.45 * math.cos(b) * math.sin(a), 2.55 + 1.45 * math.sin(b))) for a in [2 * PI * (i + .5 * (j % 2)) / seg for i in range(seg)]] for j, b in enumerate([-.68 + j * (PI / 2 + .60) / rings for j in range(rings)])]
    v, f = [p for r in pts for p in r], []
    for j in range(rings - 1):
        for i in range(seg):
            a, b = j * seg + i, j * seg + (i + 1) % seg
            c, d = a + seg, b + seg
            if j % 2 == 0:
                f += [(a, b, c), (b, d, c)]
            else:
                f += [(a, d, c), (a, b, d)]
    v.append(Vector((0, 0, 4.0)))
    f += [((rings - 1) * seg + i, (rings - 1) * seg + (i + 1) % seg, len(v) - 1) for i in range(seg)]
    M.add(v, f, 'PlasticWhite', bevel=.012, seg=1)
    M.sphere(.06, (0, 0, 4.05), 'EmitRed', n=12)


@job()
def Computer(M):
    M.box((.78, 1.55, .04), (0, 0, .74), 'WoodWhite', bevel=.008)
    for s in (-1, 1):
        M.box((.70, .035, .72), (0, s * .74, .36), 'PlasticGrey', bevel=.006)
    M.box((.02, 1.44, .40), (-.34, 0, .50), 'PlasticGrey', bevel=.004)
    for s, m in ((-1, 'Screen'), (1, 'ScreenCode')):
        with M.at((-.14, s * .32, .76), (0, 0, s * -12)):
            M.cyl(.11, .015, (0, 0, .008), 'Plastic', n=24)
            M.box((.03, .05, .22), (-.02, 0, .11), 'Plastic', bevel=.006)
            screen(M, .56, .32, (.02, 0, .33), (0, 0, 0), m, .03)
    M.box((.15, .44, .018), (.18, 0, .77), 'Plastic', bevel=.006)
    for i in range(4):
        M.box((.022, .41, .008), (.13 + i * .032, 0, .782), 'PlasticGrey', bevel=0)
    M.sphere(.035, (.20, -.34, .765), 'Plastic', n=14, scale=(1.5, 1, .7))
    M.box((.45, .20, .44), (-.05, .56, .24), 'Plastic', bevel=.012)
    M.box((.006, .03, .20), (.178, .56, .30), 'EmitBlue', bevel=0)
    M.cyl(.04, .10, (.10, .60, .81), 'PlasticRed', n=20)
    for i in range(3):
        M.box((.21, .29, .012), (.12, -.62, .768 + i * .012), 'Paper', rot=(0, 0, i * 7), bevel=0)


@job()
def LabBench(M):
    M.box((.80, 2.0, .05), (0, 0, .90), 'MetalDark', bevel=.008)
    M.box((.72, 1.94, .80), (0, 0, .47), 'PlasticWhite', bevel=.01)
    for i in range(4):
        for z, h in ((.68, .30), (.30, .40)):
            M.box((.012, .45, h - .02), (.364, -.73 + i * .485, z), 'PlasticWhite', bevel=.006)
            M.box((.02, .14, .014), (.378, -.73 + i * .485, z + h * .32), 'Chrome', bevel=.003)
    with M.at((.05, -.65, .925), (0, 0, 20)):
        M.box((.24, .18, .03), (0, 0, .015), 'PlasticGrey', bevel=.008)
        M.tube([(-.08, 0, .03), (-.10, 0, .22), (-.02, 0, .34)], .025, 'PlasticWhite', n=12, smooth_path=4)
        M.cyl(.026, .16, (.03, 0, .33), 'PlasticWhite', rot=(0, -28, 0), n=16)
        M.cyl(.018, .10, (.035, 0, .17), 'Chrome', n=12)
        M.box((.12, .12, .012), (.03, 0, .10), 'MetalDark', bevel=.003)
    for i in range(5):
        x, y = .15 - (i % 2) * .16, -.22 + i * .10
        M.cyl(.026, .13, (x, y, .99), ('GlassGreen', 'GlassBlue', 'Glass', 'GlassGreen', 'GlassBlue')[i], n=16)
        M.cyl(.022, .06, (x, y, .96), ('EmitGreen', 'EmitPurple', 'Ink', 'EmitCyan', 'Ink')[i], n=16)
    M.lathe([(.075, 0), (.08, .02), (.02, .13), (.02, .19), (.028, .20)], (-.12, .42, .925), 'Glass', n=24)
    M.lathe([(.066, .005), (.066, .02), (.03, .08), (0, .08)], (-.12, .42, .925), 'Ink', n=24)
    M.cyl(.15, .22, (-.02, .78, 1.04), 'PlasticWhite', n=32, bevel=.03)
    M.cyl(.12, .02, (-.02, .78, 1.155), 'GlassDark', n=32)
    screen(M, .10, .05, (.14, .78, 1.0), (0, 0, 0), 'ScreenCode', .02)
    M.box((.20, 1.9, .03), (-.26, 0, 1.55), 'Metal', bevel=.004)
    for s in (-1, 1):
        M.box((.03, .03, .62), (-.34, s * .92, 1.24), 'Metal', bevel=.004)
    for i in range(9):
        M.cyl(.035, .15, (-.26, -.80 + i * .20, 1.64), ('PlasticBlue', 'PlasticWhite', 'GlassGreen')[i % 3], n=16)


@job()
def ServerRack(M):
    M.box((1.0, .64, 2.05), (0, 0, 1.03), 'PaintBlack', bevel=.012)
    for i in range(16):
        z = .20 + i * .112
        M.box((.012, .54, .098), (.503, 0, z), 'MetalDark', bevel=.004)
        for k in range(5):
            M.box((.004, .014, .014), (.512, -.22 + k * .03, z + .02), ('EmitGreen', 'EmitBlue', 'EmitGreen', 'EmitOrange', 'EmitGreen')[(i + k) % 5], bevel=0)
        for k in range(8):
            M.box((.004, .022, .055), (.511, -.02 + k * .032, z), 'Rubber', bevel=0)
    M.box((.012, .60, .06), (.505, 0, 2.0), 'EmitCyan', bevel=0)
    for i in range(5):
        M.tube([(-.40 + i * .08, .15 - i * .07, 2.05), (-.40 + i * .08, .15 - i * .07, 2.25)], .016, ('PlasticBlue', 'Rubber', 'PlasticRed')[i % 3], n=8)
    feet(M, .44, .27, .03, .03)
    M.label(0, .14, .14, (0, .322, 1.6), (0, 0, 90))


@job(col='ucx')
def Cell(M):
    M.cyl(1.05, .30, (0, 0, .15), 'MetalDark', n=44, bevel=.03)
    M.cyl(.92, .06, (0, 0, .32), 'EmitCyan', n=44)
    M.cyl(.86, 2.45, (0, 0, 1.58), 'Glass', n=44, inner=.83)
    M.cyl(1.0, .30, (0, 0, 2.93), 'MetalDark', n=44, bevel=.03)
    M.cyl(.60, .26, (0, 0, 3.18), 'PaintGrey', n=36, bevel=.03)
    M.ring(4, lambda i, a: (M.box((.12, .14, 2.5), (.95, 0, 1.58), 'PaintYellow' if i % 2 == 0 else 'MetalDark', bevel=.02), M.cyl(.05, .10, (.72, 0, 3.12), 'EmitRed', n=16)), start=45)
    M.ring(3, lambda i, a: M.tube([(.40, 0, 3.28), (.70, 0, 3.42), (1.0, 0, 3.25), (1.03, 0, 3.0)], .05, 'Rubber', n=10, smooth_path=4), start=20)
    with M.at((1.12, 0, 0)):
        M.box((.24, .50, 1.05), (.05, 0, .55), 'PaintGrey', bevel=.02)
        screen(M, .36, .22, (.14, 0, 1.12), (0, -30, 0), 'ScreenMap')
    M.col((2.1, 2.1, .32), (0, 0, .16))
    M.col((1.75, 1.75, 2.5), (0, 0, 1.6))
    M.col((2.0, 2.0, .6), (0, 0, 3.05))
    M.label(3, .30, .30, (1.005, 0, .16))
    M.label(13, .26, .26, (1.292, 0, .62))


# ------------------------------------------------------------------ living
@job()
def Bed(M):
    for sx in (-1, 1):
        for sy in (-1, 1):
            M.box((.05, .05, 1.75), (sx * 1.0, sy * .46, .875), 'MetalDark', bevel=.006)
    for z in (.38, 1.28):
        M.box((2.0, .92, .05), (0, 0, z), 'MetalDark', bevel=.006)
        M.box((1.92, .86, .16), (0, 0, z + .10), 'FabricWhite', bevel=.05, seg=3)
        M.box((1.30, .90, .07), (-.32, 0, z + .175), 'FabricOlive' if z < 1 else 'Fabric', bevel=.03, seg=3)
        M.box((.36, .60, .12), (.74, 0, z + .23), 'FabricWhite', bevel=.05, seg=3)
        for sx in (-1, 1):
            M.box((.03, .88, .03), (sx * 1.0, 0, z + .34), 'MetalDark', bevel=.005)
    for i in range(4):
        M.box((.03, .34, .03), (-1.0, .25, .30 + i * .30), 'Metal', bevel=.005)
    M.box((1.0, .03, .03), (.3, -.46, 1.62), 'MetalDark', bevel=.005)


@job()
def Tent(M):
    W, L, h = 2.9, 3.8, 1.95
    prof = [(-W / 2, 0), (-W / 2 + .08, .55), (0, h), (W / 2 - .08, .55), (W / 2, 0)]
    for a, b in zip(prof[:-1], prof[1:]):
        g = M.grid(lambda u, v, a=a, b=b: (-L / 2 + u * L, a[0] + (b[0] - a[0]) * v, a[1] + (b[1] - a[1]) * v - .06 * math.sin(u * PI * 3) ** 2 * math.sin(v * PI)), 24, 6, 'FabricOlive', two_sided=.02)
    M.add([(-L / 2, y, z) for y, z in prof], [tuple(range(5))], 'FabricOlive')
    for s in (-1, 1):
        M.add([(L / 2, s * W / 2, 0), (L / 2, s * (W / 2 - .08), .55), (L / 2, 0, h), (L / 2 + .25, s * .70, 0)], [(0, 1, 2, 3)], 'FabricOlive')
        M.tube([(s * L / 2, 0, 0), (s * L / 2, 0, h + .05)], .025, 'Metal', n=8)
        for x in (-1, 0, 1):
            M.tube([(x * L / 2 * .95, s * (W / 2 - .08), .55), (x * L / 2, s * (W / 2 + .55), 0)], .007, 'Burlap', n=4)
            M.tube([(x * L / 2, s * (W / 2 + .55), .12), (x * L / 2, s * (W / 2 + .60), -.05)], .012, 'Metal', n=5)
    M.tube([(-L / 2, 0, h), (L / 2, 0, h)], .03, 'Metal', n=8)
    for s in (-1, 1):
        M.box((1.9, .70, .10), (-.5, s * .72, .06), 'FabricTan' if s > 0 else 'Fabric', bevel=.04, seg=3)
        M.box((.32, .46, .12), (.30, s * .72, .13), 'FabricWhite', bevel=.05, seg=3)
    M.sphere(.07, (.2, 0, 1.55), 'EmitWarm', n=14)


@job()
def MedStation(M):
    M.box((.55, 1.1, .95), (0, 0, .50), 'PlasticWhite', bevel=.02)
    M.box((.60, 1.15, .04), (0, 0, .99), 'Metal', bevel=.008)
    for i in range(3):
        for j in range(2):
            M.box((.012, .50, .26), (.278, (j - .5) * .53, .22 + i * .28), 'PlasticWhite', bevel=.006)
            M.box((.02, .16, .016), (.292, (j - .5) * .53, .28 + i * .28), 'Chrome', bevel=.003)
    M.box((.10, 1.1, .85), (-.23, 0, 1.42), 'PlasticWhite', bevel=.015)
    for a, b in ((.36, .12), (.12, .36)):
        M.box((.012, a, b), (-.175, 0, 1.55), 'EmitRed', bevel=0)
    for i in range(5):
        M.cyl(.035, .14, (.05, -.42 + i * .12, 1.08), ('PlasticWhite', 'GlassBlue', 'PlasticRed', 'PlasticWhite', 'GlassGreen')[i], n=16)
    M.box((.28, .36, .16), (.05, .34, 1.09), 'PaintRed', bevel=.02)
    M.box((.012, .10, .03), (.195, .34, 1.09), 'PaintWhite', bevel=0)
    M.box((.012, .03, .10), (.195, .34, 1.09), 'PaintWhite', bevel=0)
    M.cyl(.015, 1.9, (-.18, .68, .95), 'Chrome', n=10)
    M.tube([(-.18, .56, 1.9), (-.18, .80, 1.9)], .010, 'Chrome', n=8)
    M.box((.05, .13, .22), (-.18, .58, 1.74), 'GlassBlue', bevel=.02)
    feet(M, .22, .48)


@job()
def Couch(M):
    M.box((.92, 2.05, .24), (0, 0, .24), 'Fabric', bevel=.04, seg=3)
    for s in (-1, 1):
        M.box((.62, .84, .17), (.10, s * .43, .44), 'Fabric', bevel=.06, seg=4)
        M.box((.20, .84, .46), (-.27, s * .43, .70), 'Fabric', rot=(0, -12, 0), bevel=.07, seg=4)
        M.box((.90, .20, .52), (0, s * .97, .38), 'Fabric', bevel=.06, seg=4)
        M.box((.13, .40, .38), (-.10, s * .62, .70), 'FabricRed' if s > 0 else 'FabricTan', rot=(0, -20, s * 9), bevel=.06, seg=4)
    M.box((.22, 2.0, .74), (-.38, 0, .48), 'Fabric', bevel=.05, seg=3)
    feet(M, .36, .92, .03, .12, 'WoodDark')


@job()
def TV(M):
    M.box((.42, 1.7, .46), (0, 0, .25), 'WoodDark', bevel=.012)
    for i in range(3):
        M.box((.012, .52, .36), (.212, (i - 1) * .55, .26), 'Wood', bevel=.006)
        M.box((.02, .12, .012), (.225, (i - 1) * .55, .36), 'Chrome', bevel=.002)
    M.box((.22, .50, .02), (-.02, 0, .49), 'Plastic', bevel=.006)
    M.box((.05, .10, .12), (-.02, 0, .55), 'Plastic', bevel=.006)
    screen(M, 1.45, .82, (0, 0, 1.03), (0, 0, 0), 'Screen', .06)
    M.box((.16, .34, .05), (.04, -.58, .505), 'Plastic', bevel=.008)
    M.box((.10, .16, .12), (.02, .62, .54), 'Wood', bevel=.01)


@job()
def Arcade(M):
    side = [(-.42, 0), (.36, 0), (.36, .85), (.46, .98), (.40, 1.06), (.12, 1.12), (.02, 1.52), (.22, 1.62), (.22, 1.90), (-.42, 1.90)]
    for s in (-1, 1):
        M.prism(side, .04, (0, s * .36, 0), 'PaintNavy', bevel=.006)
        M.prism([(x * .985 + (.008 if x > 0 else -.008), z) for x, z in side], .008, (0, s * .383, 0), 'PaintRed', bevel=0) if False else None
    M.box((.72, .68, .84), (-.02, 0, .43), 'PaintBlack', bevel=0)
    M.box((.50, .68, .06), (.12, 0, 1.0), 'PaintBlack', rot=(0, 12, 0), bevel=.008)
    screen(M, .56, .46, (.05, 0, 1.33), (0, -14, 0), 'Screen', .03)
    M.box((.30, .68, .24), (.06, 0, 1.76), 'PaintBlack', bevel=0)
    M.box((.012, .64, .22), (.222, 0, 1.76), 'EmitPurple', bevel=0)
    M.text('TROLL ATTACK', .095, (.232, 0, 1.76), 'PaintWhite', depth=.006)
    for s, m in ((-1, 'PlasticRed'), (1, 'PlasticBlue')):
        M.cyl(.012, .08, (.20, s * .22 - .05, 1.06), 'Chrome', n=8)
        M.sphere(.026, (.20, s * .22 - .05, 1.11), m, n=14)
        for i in range(3):
            M.cyl(.018, .02, (.22 - (i % 2) * .04, s * .22 + .03 + i * .045, 1.03), m, n=14)
    M.box((.012, .22, .30), (.345, 0, .40), 'MetalDark', bevel=.006)
    for s in (-1, 1):
        M.box((.01, .05, .07), (.354, s * .05, .46), 'EmitOrange', bevel=0)
    M.box((.86, .012, .05), (-.02, .385, .10), 'EmitBlue', bevel=0)
    M.box((.86, .012, .05), (-.02, -.385, .10), 'EmitBlue', bevel=0)


@job()
def Vending(M):
    M.box((.84, .98, 1.92), (0, 0, .97), 'PaintRed', bevel=.02)
    M.box((.02, .62, 1.35), (.42, -.12, 1.12), 'MetalDark', bevel=.006)
    M.box((.008, .58, 1.31), (.434, -.12, 1.12), 'Glass', bevel=0)
    cols = ('PlasticRed', 'PlasticBlue', 'PaintYellow', 'PlasticGreen', 'PaintOrange', 'PlasticWhite')
    for i in range(5):
        M.box((.06, .58, .012), (.395, -.12, .56 + i * .26), 'Metal', bevel=0)
        for k in range(6):
            M.cyl(.036, .14, (.40, -.36 + k * .096, .64 + i * .26), cols[(i * 2 + k) % 6], n=14)
    M.box((.02, .22, .55), (.425, .34, 1.25), 'Plastic', bevel=.008)
    M.box((.006, .16, .08), (.437, .34, 1.44), 'ScreenCode', bevel=0)
    for i in range(12):
        M.box((.010, .034, .034), (.437, .29 + (i % 3) * .048, 1.32 - (i // 3) * .048), 'PlasticGrey', bevel=.004, seg=1)
    M.box((.03, .60, .20), (.42, -.12, .26), 'Plastic', bevel=.01)
    M.box((.012, .94, .14), (.424, 0, 1.86), 'EmitWhite', bevel=0)
    feet(M, .36, .42)
    M.label(10, .5, .5, (0, .492, 1.2), (0, 0, 90))


@job()
def Table(M):
    for i in range(5):
        M.box((.145, 1.9, .045), (-.31 + i * .155, 0, .76), 'WoodPlanks', bevel=.008)
    for s in (-1, 1):
        for i in range(2):
            M.box((.14, 1.9, .045), (s * (.66 + i * .15), 0, .45), 'WoodPlanks', bevel=.008)
        M.box((1.62, .08, .09), (0, s * .70, .39), 'WoodPlanks', bevel=.008)
        M.box((.70, .08, .09), (0, s * .70, .70), 'WoodPlanks', bevel=.008)
        for q in (-1, 1):
            M.tube([(q * .24, s * .70, .74), (q * .72, s * .70, 0)], .05, 'WoodPlanks', n=4)
    M.cyl(.04, .10, (.10, .3, .83), 'PlasticBlue', n=16)
    M.box((.16, .22, .05), (-.10, -.35, .805), 'Paper', rot=(0, 0, 20), bevel=.004)


@job()
def Bench(M):
    for i in range(4):
        M.box((.095, 1.7, .035), (-.15 + i * .11, 0, .45), 'WoodPlanks', bevel=.008)
    for i in range(3):
        M.box((.03, 1.7, .095), (-.26 - i * .025, 0, .60 + i * .12), 'WoodPlanks', rot=(0, -12, 0), bevel=.008)
    for s in (-1, 1):
        M.tube([(.24, s * .68, 0), (.22, s * .68, .42), (-.20, s * .68, .42), (-.33, s * .68, .92)], .024, 'MetalDark', n=8)
        M.tube([(-.20, s * .68, .42), (-.28, s * .68, 0)], .024, 'MetalDark', n=8)
        M.tube([(.22, s * .68, .42), (.20, s * .68, .64), (-.24, s * .68, .66)], .018, 'MetalDark', n=8, smooth_path=3)


@job()
def Plant(M):
    M.lathe([(.17, 0), (.24, .40), (.26, .42), (.23, .42), (.21, .36), (0, .36)], (0, 0, 0), 'PlasticWhite', n=32)
    M.cyl(.205, .02, (0, 0, .37), 'Soil', n=32)
    r = random.Random(6)
    for k in range(3):
        a = k * 2.1
        M.tube([(.03 * math.cos(a), .03 * math.sin(a), .36), (.08 * math.cos(a), .08 * math.sin(a), .80), (.10 * math.cos(a + .6), .10 * math.sin(a + .6), 1.15)], .014, 'BarkDead', n=6, smooth_path=3)
    v, f = [], []
    for i in range(90):
        a, z = r.uniform(0, 6.28), r.uniform(.60, 1.35)
        d = Vector((math.cos(a), math.sin(a), r.uniform(-.1, 1.0))).normalized()
        b = Vector((math.cos(a) * .06, math.sin(a) * .06, z))
        L, w = r.uniform(.28, .52), r.uniform(.04, .07)
        s = d.cross(Vector((0, 0, 1))).normalized() * w
        n = len(v)
        t = b + d * L - Vector((0, 0, L * .35))
        v += [b, b + d * L * .45 + s, b + d * L * .5, b + d * L * .45 - s, t]
        f += [(n, n + 1, n + 2), (n, n + 2, n + 3), (n + 1, n + 4, n + 2), (n + 2, n + 4, n + 3)]
    M.add(v, f, 'LeafGreen')


@job()
def Campfire(M):
    M.cyl(.30, .86, (0, 0, .46), 'MetalRust', n=32, inner=.285)
    M.cyl(.285, .03, (0, 0, .20), 'MetalRust', n=32)
    for z in (.18, .46, .74):
        M.torus(.305, .014, (0, 0, z), 'MetalRust', n=32)
    for i in range(9):
        a = i * .7
        M.cyl(.025, .04, (.30 * math.cos(a), .30 * math.sin(a), .16 + (i % 3) * .05), 'EmitOrange', rot=(0, 90, math.degrees(a)), n=10, bevel=0)
    r = random.Random(3)
    for i in range(7):
        a = r.uniform(0, 6.28)
        M.tube([(.16 * math.cos(a), .16 * math.sin(a), .50), (-.10 * math.cos(a + .5), -.10 * math.sin(a + .5), .95 + r.uniform(-.1, .12))], .035, 'BarkDead', n=7)
    M.sphere(.20, (0, 0, .66), 'EmitOrange', n=14, scale=(1, 1, .5))


@job()
def Speaker(M):
    M.box((.62, .95, 1.10), (0, 0, .60), 'WoodDark', bevel=.03)
    M.prism([(-.475, 0)] + [(.475 * math.cos(PI - i * PI / 14), .45 * math.sin(i * PI / 14)) for i in range(1, 14)] + [(.475, 0)], .60, (0, 0, 1.12), 'WoodDark', axis='x', bevel=.02)
    M.prism([(-.36, 0)] + [(.36 * math.cos(PI - i * PI / 14), .34 * math.sin(i * PI / 14)) for i in range(1, 14)] + [(.36, 0)], .02, (.31, 0, 1.14), 'EmitWarm', axis='x', bevel=0)
    for k, m in enumerate(('EmitPurple', 'EmitCyan', 'EmitOrange')):
        r = .43 - k * .022
        M.tube([(.325, r * math.cos(PI - i * PI / 16), 1.13 + (r - .02) * math.sin(i * PI / 16)) for i in range(17)], .011, m, n=8)
        for s in (-1, 1):
            M.tube([(.325, s * r, 1.13), (.325, s * r, .12)], .011, m, n=8)
    M.box((.02, .66, .52), (.315, 0, .42), 'MetalDark', bevel=.01)
    for i in range(9):
        M.box((.02, .012, .50), (.328, -.30 + i * .075, .42), 'Chrome', bevel=0)
    M.box((.10, .64, .20), (.30, 0, .83), 'Chrome', rot=(0, -25, 0), bevel=.015)
    for i in range(10):
        M.box((.02, .045, .03), (.36, -.25 + i * .055, .85), 'PlasticWhite', rot=(0, -25, 0), bevel=.004)


@job()
def Statue(M):
    M.box((1.5, 1.5, .22), (0, 0, .11), 'Concrete', bevel=.02)
    M.box((1.15, 1.15, .95), (0, 0, .68), 'ConcreteDark', bevel=.02)
    M.box((1.28, 1.28, .10), (0, 0, 1.18), 'Concrete', bevel=.02)
    M.box((.02, .85, .42), (.585, 0, .74), 'Brass', bevel=.01)
    M.text('REMEMBER THEM', .085, (.60, 0, .84), 'PaintBlack', depth=.004)
    M.text('2026', .11, (.60, 0, .66), 'PaintBlack', depth=.004)
    # figure lifting a light
    z = 1.23
    for s in (-1, 1):
        M.tube([(s * .02, s * .10, z + .86), (s * .08, s * .13, z + .45), (s * .06, s * .14, z + .02)], [.095, .075, .055], 'Brass', n=14, smooth_path=4)
        M.box((.26, .10, .07), (s * .06 + .06, s * .14, z + .035), 'Brass', bevel=.025)
    M.tube([(0, 0, z + .80), (0, 0, z + 1.05), (0, 0, z + 1.35), (0, 0, z + 1.48)], [.15, .15, .19, .09], 'Brass', n=18, smooth_path=4, flat=1.25)
    M.sphere(.115, (.01, 0, z + 1.66), 'Brass', n=22, scale=(1.05, .9, 1.2))
    M.tube([(0, .20, z + 1.38), (.02, .36, z + 1.58), (.06, .26, z + 1.95)], [.062, .05, .038], 'Brass', n=12, smooth_path=4)
    M.tube([(0, -.20, z + 1.38), (.05, -.30, z + 1.10), (.16, -.24, z + .88)], [.062, .05, .038], 'Brass', n=12, smooth_path=4)
    M.sphere(.11, (.07, .25, z + 2.08), 'EmitWarm', n=22)


@job(col='box')
def Flag(M):
    M.cyl(.22, .12, (0, 0, .06), 'ConcreteDark', n=28)
    M.cyl(.03, 5.0, (0, 0, 2.6), 'Metal', n=14)
    M.sphere(.065, (0, 0, 5.15), 'Gold', n=18)
    w = lambda u, v: (.03 + 1.75 * u, .13 * math.sin(u * 6.5 + v * 1.2) * u ** .6, 4.98 - 1.10 * v - .10 * u * u)
    M.grid(w, 30, 10, 'PaintNavy', two_sided=.012)
    M.grid(lambda u, v: tuple(Vector(w(.04 + u * .92, .42 + v * .16)) + Vector((0, .012, 0))), 30, 2, 'PaintWhite', two_sided=.004)
    M.grid(lambda u, v: tuple(Vector(w(.04 + u * .92, .42 + v * .16)) - Vector((0, .012, 0))), 30, 2, 'PaintWhite', two_sided=.004)


# ------------------------------------------------------------------ utility
@job()
def LampPost(M):
    M.lathe([(.16, 0), (.16, .06), (.10, .14), (.07, .40), (.05, .55), (.045, 3.3)], (0, 0, 0), 'MetalDark', n=24)
    M.tube([(0, 0, 3.25), (.05, 0, 3.6), (.35, 0, 3.78), (.62, 0, 3.72)], .032, 'MetalDark', n=12, smooth_path=6)
    M.lathe([(.05, .10), (.17, .02), (.20, -.05), (.17, -.05)], (.66, 0, 3.66), 'MetalDark', n=28)
    M.sphere(.115, (.66, 0, 3.61), 'EmitWarm', n=22, scale=(1, 1, .6))


@job()
def Floodlight(M):
    tripod(M, 1.9, .62, 'PaintYellow', 3)
    M.box((.06, 1.25, .06), (0, 0, 1.94), 'MetalDark', bevel=.01)
    for s in (-1, 1):
        with M.at((.03, s * .36, 2.18), (0, 14, 0)):
            M.box((.14, .56, .40), (0, 0, 0), 'PaintYellow', bevel=.02)
            M.box((.012, .48, .32), (.074, 0, 0), 'EmitWhite', bevel=0)
            for i in range(7):
                M.box((.08, .02, .34), (-.09, -.22 + i * .073, 0), 'MetalDark', bevel=0)
            for i in range(4):
                M.box((.01, .52, .012), (.10, 0, -.13 + i * .085), 'MetalDark', bevel=0)


@job()
def NeonSign(M):
    for s in (-1, 1):
        M.box((.06, .06, 1.35), (0, s * .72, .67), 'MetalDark', bevel=.008)
        M.box((.50, .10, .05), (0, s * .72, .025), 'MetalDark', bevel=.008)
    M.box((.06, 1.75, .85), (0, 0, 1.55), 'PaintBlack', bevel=.03)
    M.text('OPEN', .44, (.05, 0, 1.62), 'EmitRed', depth=.018)
    M.tube([(.045, -.80, 1.20), (.045, .80, 1.20), (.045, .80, 1.90), (.045, -.80, 1.90)], .014, 'EmitBlue', n=8, closed=True)
    M.text('technically', .13, (.05, 0, 1.31), 'EmitCyan', depth=.01)


@job()
def Crate(M):
    M.box((.92, .92, .92), (0, 0, .48), 'WoodPlanks', bevel=.006)
    for a in range(4):
        with M.at((0, 0, .48), (0, 0, a * 90)):
            for s in (-1, 1):
                M.box((.04, 1.0, .11), (.475, 0, s * .445), 'Wood', bevel=.008)
                M.box((.04, .11, .78), (.475, s * .445, 0), 'Wood', bevel=.008)
            M.box((.035, .11, 1.02), (.472, 0, 0), 'Wood', rot=(45, 0, 0), bevel=.008)
            M.bolts([(.50, y, z) for y in (-.445, .445) for z in (-.445, .445)], .014, .012, rot=(0, 90, 0))
    for s in (-1, 1):
        M.box((1.0, .11, .04), (0, s * .445, .96), 'Wood', bevel=.008)
    M.label(1, .34, .34, (.463, 0, .48))
    M.label(11, .30, .30, (0, .463, .48), (0, 0, 90))


@job(col='ucx')
def Container(M):
    L, W, h = 6.06, 2.44, 2.59
    M.box((L - .1, W - .1, .14), (0, 0, .10), 'MetalDark', bevel=0)
    n = 40
    for s in (-1, 1):
        pts = []
        for i in range(n + 1):
            x = -L / 2 + .10 + (L - .20) * i / n
            pts.append((x, s * (W / 2 - (.02 if (i // 2) % 2 else .055))))
        v = [(x, y, .15) for x, y in pts] + [(x, y, h - .08) for x, y in pts]
        f = [(i, i + 1, n + 2 + i, n + 1 + i) if s < 0 else (i + 1, i, n + 1 + i, n + 2 + i) for i in range(n)]
        M.add(v, f, 'PaintOrange')
        M.box((L, .10, .14), (0, s * (W / 2 - .05), h - .06), 'PaintOrange', bevel=.012)
        M.box((L, .10, .16), (0, s * (W / 2 - .05), .09), 'PaintOrange', bevel=.012)
        for q in (-1, 1):
            M.box((.14, .14, h), (q * (L / 2 - .07), s * (W / 2 - .07), h / 2), 'PaintOrange', bevel=.012)
            for z in (.06, h - .06):
                M.box((.19, .17, .13), (q * (L / 2 - .08), s * (W / 2 - .07), z), 'MetalDark', bevel=.012)
    M.box((L - .1, W - .1, .05), (0, 0, h - .04), 'PaintOrange', bevel=0)
    M.box((.04, W - .2, h - .2), (-L / 2 + .06, 0, h / 2), 'PaintOrange', bevel=0)
    for s in (-1, 1):
        M.box((.05, W / 2 - .13, h - .30), (L / 2 - .05, s * (W / 4 - .02), h / 2), 'PaintOrange', bevel=.01)
        for k in (.25, .75):
            y = s * (W / 2 - .13) * k + s * .02
            M.cyl(.018, h - .25, (L / 2, y, h / 2), 'Metal', n=10)
            M.box((.03, .22, .03), (L / 2 + .015, y - s * .08, 1.12), 'Metal', bevel=.004)
    M.text('TC-LOGISTICS', .34, (.4, -W / 2 - .002, 1.75), 'PaintWhite', rot=(90, 0, 0), depth=.004)
    M.col((L, W, h), (0, 0, h / 2))
    M.label(10, 1.3, 1.3, (-1.7, -1.215, 1.35), (0, 0, -90))
    M.label(1, .5, .5, (3.035, .62, 1.75))


@job()
def Barrel(M):
    M.cyl(.29, .88, (0, 0, .45), 'PaintBlue', n=36, bevel=.015)
    for z in (.16, .33, .57, .74):
        M.torus(.292, .014, (0, 0, z), 'PaintBlue', n=36)
    for z in (.02, .88):
        M.torus(.285, .016, (0, 0, z), 'Metal', n=36)
    M.cyl(.035, .02, (.15, 0, .90), 'Metal', n=14)
    M.label(3, .26, .26, (.291, 0, .45))


@job()
def AmmoCrate(M):
    M.box((.62, 1.25, .48), (0, 0, .28), 'PaintOlive', bevel=.015)
    with M.at((-.31, 0, .52), (0, -68, 0)):
        M.box((.62, 1.25, .06), (.31, 0, .03), 'PaintOlive', bevel=.015)
    for s in (-1, 1):
        M.box((.66, .06, .52), (0, s * .45, .28), 'MetalDark', bevel=.008)
        M.tube([(-.10, s * .635, .30), (-.10, s * .68, .30), (.10, s * .68, .30), (.10, s * .635, .30)], .014, 'Metal', n=8)
    for i in range(12):
        for j in range(3):
            y = -.55 + i * .10
            M.cyl(.030, .18, (-.18 + j * .18, y, .56), 'Brass', n=12)
            M.lathe([(.028, 0), (.020, .05), (0, .09)], (-.18 + j * .18, y, .65), 'Copper', n=12)
    M.text('AMMO', .20, (.315, 0, .28), 'PaintYellow', depth=.004)
    feet(M, .26, .55, .03, .04)
    M.label(2, .26, .26, (0, .628, .30), (0, 0, 90))


@job()
def WeaponRack(M):
    for s in (-1, 1):
        M.box((.42, .06, 1.85), (0, s * .98, .925), 'MetalDark', bevel=.01)
        M.box((.60, .08, .06), (.05, s * .98, .03), 'MetalDark', bevel=.01)
    M.box((.03, 1.9, 1.75), (-.19, 0, .95), 'MetalPlate', bevel=0)
    for z in (.30, .95, 1.55):
        M.box((.10, 1.9, .05), (-.04, 0, z), 'Wood', bevel=.008)
    for i in range(6):
        y = -.78 + i * .312
        with M.at((-.02, y, .34), (0, -7, 0)):
            M.box((.07, .045, .30), (.0, 0, .14), 'Plastic', bevel=.01)
            M.box((.09, .05, .30), (.0, 0, .42), 'Gunmetal', bevel=.01)
            M.box((.06, .05, .28), (.0, 0, .70), 'Plastic', bevel=.01)
            M.cyl(.011, .32, (.01, 0, .98), 'Gunmetal', n=10)
            M.box((.16, .028, .05), (.10, 0, .40), 'Gunmetal', rot=(0, 20, 0), bevel=.006)
            M.box((.03, .03, .10), (-.05, 0, .52), 'Plastic', bevel=.006)
    M.box((.06, 1.9, .10), (.02, 0, 1.84), 'EmitWhite', bevel=0)
    M.box((.10, 1.98, .06), (.0, 0, 1.90), 'MetalDark', bevel=.01)


@job()
def Workbench(M):
    for i in range(5):
        M.box((.165, 2.1, .06), (-.33 + i * .168, 0, .90), 'WoodPlanks', bevel=.008)
    for sx in (-1, 1):
        for sy in (-1, 1):
            M.box((.09, .09, .87), (sx * .33, sy * .95, .435), 'WoodPlanks', bevel=.01)
    M.box((.72, 1.95, .04), (0, 0, .28), 'WoodPlanks', bevel=.006)
    M.box((.03, 2.1, .85), (-.41, 0, 1.36), 'MetalPlate', bevel=.004)
    r = random.Random(5)
    for i in range(7):
        y = -.85 + i * .28
        M.box((.02, .035, .22), (-.38, y, 1.42), ('PlasticRed', 'Wood', 'PlasticBlue')[i % 3], bevel=.008)
        M.box((.02, .09 if i % 2 else .03, .08), (-.38, y, 1.58), 'Metal', bevel=.006)
    M.box((.16, .16, .10), (.26, .70, .98), 'PaintBlue', bevel=.012)
    M.box((.04, .18, .12), (.36, .70, 1.04), 'Metal', bevel=.008)
    M.cyl(.012, .22, (.42, .70, 1.0), 'Metal', rot=(0, 90, 0), n=8)
    M.box((.30, .48, .20), (-.15, -.62, 1.03), 'PaintRed', bevel=.015)
    M.tube([(-.15, -.78, 1.13), (-.15, -.78, 1.20), (-.15, -.46, 1.20), (-.15, -.46, 1.13)], .012, 'Metal', n=8, smooth_path=2)
    M.torus(.10, .012, (.10, .1, .945), 'MetalRust', n=28)
    M.cyl(.05, .10, (.10, .1, .98), 'Metal', n=20)
    for i in range(3):
        M.box((.26, .40, .20), (.0, -.6 + i * .55, .40), 'Cardboard' if i % 2 else 'PlasticGrey', bevel=.01)


@job(col='box')
def Helipad(M):
    M.box((9.6, 9.6, .30), (0, 0, .15), 'Concrete', bevel=.05)
    M.box((9.1, 9.1, .02), (0, 0, .305), 'ConcreteDark', bevel=0)
    M.cyl(3.55, .012, (0, 0, .318), 'PaintYellow', n=96, inner=3.25, bevel=0)
    for s in (-1, 1):
        M.box((3.4, .52, .012), (0, s * 1.05, .318), 'PaintWhite', bevel=0)
    M.box((.52, 2.1, .012), (0, 0, .318), 'PaintWhite', bevel=0)
    for i in range(12):
        a = i * PI / 6
        k = min(4.45 / max(abs(math.cos(a)), 1e-3), 4.45 / max(abs(math.sin(a)), 1e-3))
        x, y = k * math.cos(a), k * math.sin(a)
        M.cyl(.09, .07, (x, y, .34), 'MetalDark', n=18)
        M.sphere(.06, (x, y, .375), 'EmitGreen' if i % 2 else 'EmitWhite', n=12, half=True)
    for s in (-1, 1):
        hazard(M, 9.0, .16, (s * 4.805, 0, .16), (0, 0, 0), 24)
        hazard(M, 9.0, .16, (0, s * 4.805, .16), (0, 0, 90), 24)


@job(col='box')
def VehiclePad(M):
    M.box((9.0, 5.4, .16), (0, 0, .08), 'Concrete', bevel=.04)
    M.box((8.4, 4.8, .02), (0, 0, .165), 'MetalPlate', bevel=0)
    for s in (-1, 1):
        M.box((8.4, .14, .014), (0, s * 2.45, .176), 'PaintYellow', bevel=0)
        M.box((.14, 4.9, .014), (s * 4.15, 0, .176), 'PaintYellow', bevel=0)
        for q in (-1, 1):
            M.box((.36, .36, 2.5), (q * 3.2, s * 2.52, 1.4), 'PaintYellow', bevel=.03)
            M.box((.44, .44, .14), (q * 3.2, s * 2.52, .20), 'MetalDark', bevel=.02)
            M.tube([(q * 3.2, s * 2.35, 1.0), (q * 2.6, s * 1.7, .26)], .06, 'Metal', n=10)
            M.cyl(.06, .10, (q * 3.2, s * 2.52, 2.70), 'EmitOrange', n=16)
    M.text('BAY', .9, (-3.1, 0, .180), 'PaintYellow', rot=(0, 0, 90), depth=.006)


# ------------------------------------------------------------------ superweapons
@job()
def Artillery(M):
    M.cyl(1.75, .22, (0, 0, .11), 'ConcreteDark', n=44, bevel=.03)
    M.lathe([(1.35, .22), (1.25, .40), (.95, .75), (.95, 1.05)], (0, 0, 0), 'PaintOlive', n=40)
    M.ring(10, lambda i, a: M.box((.07, .14, .52), (1.13, 0, .55), 'PaintOlive', rot=(0, -24, 0), bevel=.012))
    for i in range(4):
        with M.at((-1.35, -.55 + i * .36, .24)):
            M.lathe([(.085, 0), (.09, .10), (.085, .48), (.05, .66), (0, .74)], (0, 0, 0), 'Brass' if i % 2 else 'PaintOlive', n=24)
    M.socket('Head', (0, 0, 1.06))


@job(col='none')
def Artillery_Head(M):
    M.cyl(.92, .12, (0, 0, .06), 'Metal', n=40)
    M.prism([(-1.2, .12), (.9, .12), (1.15, .55), (.75, 1.15), (-1.0, 1.15), (-1.3, .65)], 1.5, (0, 0, 0), 'PaintOlive', bevel=.04)
    with M.at((.55, 0, .75), (0, -22, 0)):
        for s in (-1, 1):
            barrel(M, 4.4, .085, (.2, s * .28, 0), 'Gunmetal', n=28)
            M.cyl(.14, 1.3, (1.1, s * .28, 0), 'PaintOlive', rot=(0, 90, 0), n=28)
            M.cyl(.05, 1.6, (1.0, s * .28, .19), 'Metal', rot=(0, 90, 0), n=16)
        M.box((.55, .95, .50), (.35, 0, 0), 'MetalDark', bevel=.04)
    screen(M, .40, .24, (-1.05, .45, 1.0), (0, 0, 180), 'ScreenMap')


@job()
def OrbitalUplink(M):
    M.cyl(2.2, .28, (0, 0, .14), 'ConcreteDark', n=8, bevel=.04, smooth=False)
    M.lathe([(1.3, .28), (1.1, .60), (.62, .95), (.55, 2.2), (.75, 2.4)], (0, 0, 0), 'PlasticWhite', n=40)
    M.ring(4, lambda i, a: (M.box((.30, .34, 1.5), (1.02, 0, .95), 'PaintNavy', rot=(0, -20, 0), bevel=.04), M.box((.02, .10, 1.1), (1.195, 0, .95), 'EmitCyan', rot=(0, -20, 0), bevel=0)))
    with M.at((0, 0, 2.7), (0, 18, 0)):
        M.lathe([(0, 0), (1.0, .12), (1.8, .50), (2.3, .95), (2.33, .93), (1.82, .44), (1.0, .06), (0, -.06)], (0, 0, 0), 'PlasticWhite', n=56)
        for k in range(12):
            with M.at((0, 0, 0), (0, 0, k * 30)):
                M.tube([(.3, 0, .03), (1.2, 0, .22), (2.2, 0, .88)], .016, 'EmitCyan' if k % 3 == 0 else 'Metal', n=6, smooth_path=3)
        for a in range(3):
            c, s = math.cos(a * 2.094), math.sin(a * 2.094)
            M.tube([(c * 1.7, s * 1.7, .50), (c * .10, s * .10, 2.2)], .03, 'Metal', n=8)
        M.lathe([(.05, .5), (.16, .30), (.20, 0), (.10, -.22), (0, -.22)][::-1], (0, 0, 2.2), 'PaintNavy', n=28)
        M.sphere(.12, (0, 0, 1.95), 'EmitCyan', n=20)
    with M.at((1.9, 0, .28)):
        M.box((.40, .90, .95), (0, 0, .48), 'PaintGrey', bevel=.025)
        screen(M, .70, .38, (.14, 0, 1.08), (0, -32, 0), 'ScreenMap')


@job()
def MissileSilo(M):
    M.cyl(2.6, .45, (0, 0, .22), 'Concrete', n=56, bevel=.05)
    M.cyl(1.55, .06, (0, 0, .46), 'PaintYellow', n=56, inner=1.35)
    M.cyl(1.34, .05, (0, 0, .30), 'Rubber', n=56)
    for s in (-1, 1):
        with M.at((0, s * 1.40, .50), (s * 62, 0, 0)):
            M.prism([(1.42 * math.cos(i * PI / 18), s * -1.42 * math.sin(i * PI / 18) + s * 0) for i in range(19)], .22, (0, 0, 0), 'PaintGrey', axis='z', bevel=.02)
            for k in range(3):
                M.box((2.0 - k * .5, .10, .10), (0, s * -(.25 + k * .38), .14 * s if False else -.14), 'MetalDark', bevel=.012)
    # the missile
    M.lathe([(.42, -.2), (.44, .2), (.44, 2.6), (.40, 3.0), (.26, 3.6), (.08, 4.0), (0, 4.08)], (0, 0, 0), 'PaintWhite', n=40)
    M.cyl(.448, .16, (0, 0, 2.2), 'PaintRed', n=40)
    M.cyl(.448, .06, (0, 0, 1.2), 'PaintBlack', n=40)
    M.lathe([(.27, 3.56), (.082, 4.0), (0, 4.09)], (0, 0, 0), 'PaintRed', n=40)
    M.text('SORRY', .34, (.445, 0, 1.70), 'PaintBlack', depth=.012)
    for s in (0, 90, 180, 270):
        with M.at((0, 0, 0), (0, 0, s + 45)):
            M.prism([(.42, .35), (.80, .10), (.80, .55), (.42, 1.05)], .04, (0, 0, 0), 'PaintRed', bevel=.008)
    M.ring(4, lambda i, a: (M.box((.30, .22, 2.4), (1.15, 0, 1.45), 'PaintYellow', bevel=.03), M.tube([(1.0, 0, 2.4), (.50, 0, 2.4)], .06, 'Metal', n=10), M.cyl(.07, .12, (1.15, 0, 2.72), 'EmitRed', n=18)), start=0)
    with M.at((2.35, 1.2, .45), (0, 0, 25)):
        M.box((.35, .60, .90), (0, 0, .45), 'PaintGrey', bevel=.02)
        screen(M, .42, .26, (.12, 0, 1.0), (0, -30, 0), 'ScreenCode')
    M.label(13, .5, .5, (2.61, 0, .24))


@job()
def Singularity(M):
    M.cyl(2.5, .30, (0, 0, .15), 'ConcreteDark', n=12, bevel=.05, smooth=False)
    M.cyl(1.5, .36, (0, 0, .45), 'PaintBlack', n=56, bevel=.04)
    M.torus(1.52, .06, (0, 0, .62), 'EmitPurple', n=64)
    M.ring(3, lambda i, a: (M.tube([(1.75, 0, .30), (2.35, 0, 1.4), (2.15, 0, 2.9), (1.25, 0, 3.9)], [.26, .22, .17, .08], 'PaintBlack', n=16, smooth_path=6), M.tube([(2.02, 0, .55), (2.565, 0, 1.45), (2.30, 0, 2.95), (1.35, 0, 3.95)], .030, 'EmitPurple', n=8, smooth_path=6),
                            M.box((.55, .75, .60), (2.05, 0, .58), 'MetalDark', bevel=.05)), start=30)
    M.sphere(.52, (0, 0, 2.35), 'Ink', n=48)
    M.torus(.86, .025, (0, 0, 2.35), 'EmitPurple', rot=(72, 0, 20), n=64, k=8)
    M.torus(1.05, .016, (0, 0, 2.35), 'EmitOrange', rot=(68, 8, 24), n=64, k=8)
    M.torus(1.25, .010, (0, 0, 2.35), 'EmitWhite', rot=(74, -4, 18), n=64, k=8)
    M.lathe([(.55, .62), (.35, .85), (.10, 1.35), (0, 1.40)], (0, 0, 0), 'Metal', n=36)
    M.sphere(.06, (0, 0, 1.45), 'EmitPurple', n=16)


# ------------------------------------------------------------------ basic parts (1 UV unit = 1 m so any finish tiles correctly)
P = 'Concrete'


@job('Parts', 'box')
def Cube(M):
    M.box((1, 1, 1), (0, 0, .5), P, bevel=.012)


@job('Parts', 'box')
def CubeBig(M):
    M.box((2, 2, 2), (0, 0, 1), P, bevel=.016)


@job('Parts', 'box')
def Slab(M):
    M.box((4, 4, .25), (0, 0, .125), P, bevel=.012)


@job('Parts', 'box')
def SlabHalf(M):
    M.box((2, 2, .25), (0, 0, .125), P, bevel=.012)


@job('Parts', 'box')
def Wall(M):
    M.box((.25, 4, 3), (0, 0, 1.5), P, bevel=.012)


@job('Parts', 'box')
def WallHalf(M):
    M.box((.25, 4, 1.25), (0, 0, .625), P, bevel=.012)


@job('Parts', 'ucx')
def WallWindow(M):
    for size, loc in (((.25, 4, .95), (0, 0, .475)), ((.25, 4, .70), (0, 0, 2.65)), ((.25, .8, 1.35), (0, -1.6, 1.625)), ((.25, .8, 1.35), (0, 1.6, 1.625))):
        M.box(size, loc, P, bevel=0)
        M.col(size, loc)
    for s in (-1, 1):
        M.box((.30, .06, 1.35), (0, s * 1.2, 1.625), 'MetalDark', bevel=.008)
        M.box((.30, 2.4, .06), (0, 0, 1.625 + s * .675), 'MetalDark', bevel=.008)
    M.box((.02, 2.36, 1.32), (0, 0, 1.625), 'Glass', bevel=0)
    M.col((.04, 2.4, 1.35), (0, 0, 1.625))


@job('Parts', 'ucx')
def WallDoor(M):
    for size, loc in (((.25, 1.3, 3), (0, -1.35, 1.5)), ((.25, 1.3, 3), (0, 1.35, 1.5)), ((.25, 1.4, .65), (0, 0, 2.675))):
        M.box(size, loc, P, bevel=0)
        M.col(size, loc)
    for s in (-1, 1):
        M.box((.30, .06, 2.35), (0, s * .70, 1.175), 'MetalDark', bevel=.008)
    M.box((.30, 1.46, .06), (0, 0, 2.35), 'MetalDark', bevel=.008)


@job('Parts', 'box')
def Pillar(M):
    M.box((.4, .4, 3), (0, 0, 1.5), P, bevel=.014)


@job('Parts', 'box')
def Beam(M):
    M.box((4, .3, .3), (0, 0, .15), P, bevel=.012)


@job('Parts', 'complex')
def Ramp(M):
    M.prism([(-2, 0), (2, 0), (2, 2)], 4, (0, 0, 0), P, bevel=.012)


@job('Parts', 'complex')
def Stairs(M):
    n = 8
    pts = [(-2, 0), (2, 0), (2, 2)]
    for i in range(n):
        x = 2 - (i + 1) * 4 / n
        pts += [(x, 2 - i * 2 / n)] + ([(x, 2 - (i + 1) * 2 / n)] if i < n - 1 else [])
    M.prism(pts, 2, (0, 0, 0), P, bevel=.008)


@job('Parts', 'complex')
def Wedge(M):
    M.prism([(-.5, 0), (.5, 0), (.5, 1)], 1, (0, 0, 0), P, bevel=.012)


@job('Parts', 'kdop')
def Cylinder(M):
    M.cyl(.5, 1, (0, 0, .5), P, n=40, bevel=.014)


@job('Parts', 'kdop')
def Sphere(M):
    M.sphere(.5, (0, 0, .5), P, n=40)


@job('Parts', 'kdop')
def Cone(M):
    M.cyl(.5, 1, (0, 0, .5), P, n=40, r2=.004, bevel=0)


@job('Parts', 'complex')
def Pipe(M):
    M.cyl(.5, 4, (0, 0, .5), P, rot=(0, 90, 0), n=40, inner=.42)


@job('Parts', 'complex')
def Arch(M):
    o = [(2 * math.cos(PI - i * PI / 24), 1 + 2 * math.sin(i * PI / 24)) for i in range(25)]
    n = [(1.5 * math.cos(i * PI / 24), 1 + 1.5 * math.sin(i * PI / 24)) for i in range(25)]
    pts = [(-2, 0)] + o + [(2, 0), (1.5, 0)] + n + [(-1.5, 0)]
    f = []
    k = len(pts)
    v = [(-.25, a, b) for a, b in pts] + [(.25, a, b) for a, b in pts]
    for i in range(k // 2 - 1):
        a, b, c, d = i, i + 1, k - 2 - i, k - 1 - i
        f += [(a, d, c, b), (k + a, k + b, k + c, k + d)]
    f += [(i, (i + 1) % k, k + (i + 1) % k, k + i) for i in range(k)]
    ob = M.add(v, f, P)
    fix_normals(ob)


@job('Parts', 'box')
def Railing(M):
    for i in range(5):
        M.cyl(.024, 1.05, (0, -1.92 + i * .96, .525), P, n=14)
    for z in (.35, .70, 1.05):
        M.cyl(.024 if z < 1 else .032, 3.98, (0, 0, z), P, rot=(90, 0, 0), n=14)


@job('Parts', 'box')
def Panel(M):
    M.box((.08, 2, 2), (0, 0, 1), P, bevel=.012)


@job('Parts', 'box')
def Ladder(M):
    for sx in (-1, 1):
        for sy in (-1, 1):
            M.box((.07, .07, 4), (sx * .45, sy * .45, 2), P, bevel=.008)
    for a in range(4):
        with M.at((0, 0, 0), (0, 0, a * 90)):
            for i in range(5):
                M.box((.05, .90, .05), (.45, 0, .04 + i * .98), P, bevel=.006)
            for i in range(4):
                M.tube([(.45, -.43, .06 + i * .98), (.45, .43, 1.0 + i * .98)], .020, P, n=6)


@job('Parts', 'box')
def Plank(M):
    M.box((2, .25, .06), (0, 0, .03), P, bevel=.006)


if __name__ == '__main__':
    argv = sys.argv[sys.argv.index('--') + 1:] if '--' in sys.argv else []
    flt = [a for a in argv if not a.startswith('--')]
    shots = []
    for n, (fn, cat, col) in J.items():
        if flt and not any(f in n for f in flt):
            continue
        reset()
        M = Model(n)
        fn(M)
        ob = finish(M, ao_dist=.45, ao_samples=14)
        save_asset(ob, cat, col, model=M)
        print('BUILT', n, tris(ob), [round(d, 2) for d in ob.dimensions], flush=True)
        if '--preview' in argv:
            p = os.path.join(RENDERS, 'tmp', n + '.png')
            shoot(p, ob, (1, -.75, .42), (340, 340), 1.04, 10)
            shots.append(p)
    if shots:
        for k in range(0, len(shots), 40):
            contact(shots[k:k + 40], os.path.join(RENDERS, f'objects_sheet{k // 40 + 1}.png'), cols=8, size=260)
