"""Vehicles with modelled interiors for the first-person seat views. Origin = ground centre, +X = forward, +Y = left.
Parts: SM_Veh_<Id> (body), _Wheel, _Turret, _Gun, _Rotor, _TailRotor. Sockets Eye0..n = seat eye points, Turret, Gun*, Rotor, TailRotor, Light*.
Run: blender -b --python build_vehicles.py -- [filter] [--preview]"""
import sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from tclib import *
from build_objects import screen, vents, hazard, barrel

J = {}


def part(name, col='none'):
    def deco(fn):
        J['SM_Veh_' + name] = (fn, col)
        return fn
    return deco


# ------------------------------------------------------------------ vocabulary
def arch(x, r, z0, n=9):
    """Points over a wheel arch, travelling towards -X."""
    a0 = math.asin(min(.95, max(-.6, (z0 - r[1]) / r[0])))
    return [(x + r[0] * math.cos(a0 + (PI - 2 * a0) * i / n), r[1] + r[0] * math.sin(a0 + (PI - 2 * a0) * i / n)) for i in range(n + 1)]


def side(M, top, z0, x0, x1, arches, W, m, t=.07, bevel=.012):
    """Both body sides: `top` lists (x, z) from rear to front; bottom edge at z0 with wheel arches."""
    bot = [(x1, z0)]
    for x, r in sorted(arches, reverse=True):
        bot += arch(x, r, z0)
    bot += [(x0, z0)]
    poly = list(top) + bot
    for s in (-1, 1):
        M.prism(poly, t, (0, s * (W / 2 - t / 2), 0), m, bevel=bevel)


def panel(M, a, b, W, m, t=.05, bevel=.01, y=0):
    """Full-width sheet between two (x, z) points."""
    dx, dz = b[0] - a[0], b[1] - a[1]
    L = math.hypot(dx, dz)
    return M.box((L, W, t), ((a[0] + b[0]) / 2, y, (a[1] + b[1]) / 2), m, rot=(0, -math.degrees(math.atan2(dz, dx)), 0), bevel=bevel)


def pane(M, a, b, W, m='Glass', y=0):
    panel(M, a, b, W, m, .012, 0, y)


def seat(M, x, y, z, m='FabricGrey', w=.50, back=.62, tilt=-12):
    M.box((.50, w, .14), (x, y, z), m, bevel=.05, seg=3)
    M.box((.14, w, back), (x - .27, y, z + back / 2 + .02), m, rot=(0, tilt, 0), bevel=.05, seg=3)
    M.box((.10, .26, .17), (x - .27 - math.sin(math.radians(-tilt)) * back * .62, y, z + back + .12), m, rot=(0, tilt, 0), bevel=.04, seg=3)
    M.box((.42, w * .7, z * .0 + .10), (x, y, z - .12), 'MetalDark', bevel=.01)


def wheel_steer(M, x, y, z, r=.19, tilt=58):
    with M.at((x, y, z), (0, -tilt, 0)):
        M.torus(r, .016, (0, 0, 0), 'LeatherBlack', n=36)
        for a in (90, 210, 330):
            M.box((r, .030, .012), (r / 2 * math.cos(math.radians(a)), r / 2 * math.sin(math.radians(a)), -.004), 'Plastic', rot=(0, 0, a), bevel=.004)
        M.cyl(.048, .03, (0, 0, 0), 'Plastic', n=24)
        M.cyl(.022, .32, (0, 0, -.16), 'Plastic', n=16)


def dash(M, x, z, W, h=.24, d=.34, m='Plastic', gauges=0, screens=()):
    M.prism([(-d / 2, -h), (d / 2, -h), (d / 2, 0), (-d / 2 + .06, .02), (-d / 2, -.06)], W, (x, 0, z), m, bevel=.02, seg=3)
    for y in ([gauges] if gauges else []):
        M.box((.03, .34, .15), (x - d / 2 + .01, y, z - .02), m, rot=(0, -14, 0), bevel=.012)
        for k, r in ((-.09, .052), (.09, .052), (0, .026)):
            M.cyl(r, .008, (x - d / 2 - .010, y + k, z - .02), 'PaintBlack', rot=(0, 76, 0), n=24)
            M.cyl(r * .86, .002, (x - d / 2 - .016, y + k, z - .02), 'ScreenCode' if r > .04 else 'EmitGreen', rot=(0, 76, 0), n=24, bevel=0)
    for y, w, hh, mm in screens:
        screen(M, w, hh, (x - d / 2 - .01, y, z + .01), (0, -10, 180), mm, .03)


def lamp(M, x, y, z, r=.085, m='EmitWhite', rim='Chrome', back=False):
    d = -1 if back else 1
    M.cyl(r * 1.18, .05, (x, y, z), rim, rot=(0, 90, 0), n=28)
    M.cyl(r, .012, (x + d * .028, y, z), m, rot=(0, 90, 0), n=28, bevel=.002)


def tyre(M, r, w, m='Rubber', rim='MetalDark', lugs=22, spokes=8, block=.018):
    M.lathe([(r * .60, -w * .46), (r * .90, -w / 2), (r * .985, -w * .40), (r, -w * .18), (r, w * .18), (r * .985, w * .40), (r * .90, w / 2), (r * .60, w * .46)], (0, 0, 0), m, rot=(90, 0, 0), n=44)
    for i in range(lugs):
        a = 2 * PI * i / lugs
        for s in (-1, 1):
            M.box((r * .13, w * .44, block * 2), (r * math.cos(a + s * .06), s * w * .24, r * math.sin(a + s * .06)), m, rot=(0, -math.degrees(a + s * .06) + 90, s * 14), bevel=.004, seg=1)
    for s in (-1, 1):
        M.lathe([(0, .02), (r * .16, .03), (r * .20, .0), (r * .52, -.03), (r * .62, .03), (r * .60, -.05), (0, -.05)], (0, s * w * .40, 0), rim, rot=(-90 * s, 0, 0), n=36)
        for i in range(spokes):
            a = 2 * PI * i / spokes
            M.cyl(r * .045, .03, (r * .34 * math.cos(a), s * w * .41, r * .34 * math.sin(a)), 'Metal', rot=(90, 0, 0), n=6, smooth=False)


def eyes(M, L):
    for i, p in enumerate(L):
        M.socket(f'Eye{i}', p)


# ------------------------------------------------------------------ quad bike
@part('Quad', 'box')
def quad(M):
    P = 'PaintRed'
    M.box((1.15, .30, .22), (0, 0, .52), 'MetalDark', bevel=.03)
    M.box((.42, .34, .34), (.02, 0, .50), 'Metal', bevel=.03)
    for i in range(7):
        M.box((.36, .38, .012), (.02, 0, .40 + i * .038), 'MetalDark', bevel=0)
    M.loft([[(x, w * math.cos(a) * .5, z + h * math.sin(a) * .5) for a in [i * PI / 10 for i in range(20)]] for x, w, z, h in ((.78, .20, .72, .12), (.66, .46, .80, .26), (.35, .44, .90, .28), (.12, .34, .90, .22), (.02, .26, .86, .14))], P)
    M.box((.72, .34, .13), (-.30, 0, .84), 'LeatherBlack', bevel=.05, seg=4)
    M.box((.10, .34, .20), (-.68, 0, .92), 'LeatherBlack', bevel=.04, seg=3)
    for x in (.66, -.62):
        for s in (-1, 1):
            M.grid(lambda u, v: (x + .42 * math.cos(PI * (.10 + .80 * u)), s * (.26 + .36 * v), .38 + .42 * math.sin(PI * (.10 + .80 * u)) - .03 * v), 16, 4, P, two_sided=.02)
    for x, L in ((.72, .46), (-.70, .55)):
        for k in range(5):
            M.tube([(x - L / 2, -.36 + k * .18, .92), (x + L / 2, -.36 + k * .18, .92)], .012, 'MetalDark', n=8)
        for q in (-1, 1):
            M.tube([(x + q * L / 2, -.38, .92), (x + q * L / 2, .38, .92)], .014, 'MetalDark', n=8)
    M.tube([(.46, 0, .86), (.36, 0, 1.08)], .024, 'MetalDark', n=12)
    M.tube([(.24, -.40, 1.13), (.34, -.24, 1.12), (.36, 0, 1.08), (.34, .24, 1.12), (.24, .40, 1.13)], .014, 'Metal', n=10, smooth_path=4)
    for s in (-1, 1):
        M.tube([(.26, s * .36, 1.13), (.20, s * .47, 1.135)], .019, 'Rubber', n=12)
        lamp(M, .80, s * .15, .82, .055)
        M.box((.02, .09, .05), (-.80, s * .20, .84), 'EmitRed', bevel=.006)
        M.box((.50, .16, .03), (.02, s * .38, .36), 'MetalPlate', bevel=.008)
        for x in (.62, -.60):
            M.tube([(x, s * .14, .52), (x, s * .40, .34)], .022, 'MetalDark', n=8)
            M.cyl(.032, .30, (x - .05, s * .28, .56), 'PaintYellow', rot=(s * 30, 0, 0), n=14)
    screen(M, .10, .06, (.33, 0, 1.14), (0, -50, 180), 'ScreenCode', .02)
    M.tube([(-.10, -.18, .50), (-.50, -.24, .52), (-.85, -.24, .60)], .035, 'Chrome', n=14, smooth_path=4)
    M.box((.03, .54, .16), (.94, 0, .56), 'MetalDark', bevel=.01)
    eyes(M, [(-.12, 0, 1.62), (-.52, 0, 1.70)])
    M.socket('Light0', (.84, .15, .82))
    M.socket('Light1', (.84, -.15, .82))


@part('Quad_Wheel')
def quad_w(M):
    tyre(M, .31, .24, lugs=16, spokes=4, block=.022)


# ------------------------------------------------------------------ pickup
@part('Pickup', 'box')
def pickup(M):
    P, W = 'PaintBlue', 1.95
    A = [(1.65, (.50, .44)), (-1.65, (.50, .44))]
    belt = 1.10
    side(M, [(-2.68, belt), (-2.66, 1.02), (-2.62, belt), (.95, belt), (2.35, 1.02), (2.62, .92)], .42, -2.68, 2.64, A, W, P)
    # bonnet, grille, bumpers
    panel(M, (1.02, 1.115), (2.42, 1.03), W - .10, P, .05, .02)
    for y in (-.42, .42):
        panel(M, (1.10, 1.135), (2.30, 1.055), .34, P, .03, .014, y)
    M.box((.10, W - .06, .42), (2.60, 0, .76), 'MetalDark', bevel=.03)
    for i in range(5):
        M.box((.03, 1.05, .032), (2.655, 0, .64 + i * .065), 'Chrome', bevel=.008)
    M.box((.20, W + .02, .20), (2.70, 0, .48), 'Chrome', bevel=.05, seg=3)
    M.box((.18, W, .18), (-2.74, 0, .52), 'Chrome', bevel=.05, seg=3)
    for s in (-1, 1):
        lamp(M, 2.655, s * .76, .82, .10)
        M.box((.03, .16, .06), (2.66, s * .78, .64), 'EmitOrange', bevel=.006)
        M.box((.03, .14, .34), (-2.69, s * .86, .90), 'EmitRed', bevel=.01)
        # cabin pillars
        zr = 1.72
        M.tube([(.98, s * .90, belt), (.38, s * .80, zr)], .040, P, n=8)
        M.tube([(-.32, s * .92, belt), (-.34, s * .81, zr)], .050, P, n=8)
        M.tube([(-1.02, s * .92, belt), (-.94, s * .81, zr)], .060, P, n=8)
        M.tube([(.38, s * .80, zr), (-.94, s * .81, zr)], .042, P, n=8)
        for x0, x1, x2, x3 in ((.93, -.29, -.31, .36), (-.36, -.99, -.92, -.37)):
            M.add([(x0, s * .905, belt), (x1, s * .905, belt), (x2, s * .80, zr - .02), (x3, s * .80, zr - .02)], [(0, 1, 2, 3) if s < 0 else (3, 2, 1, 0)], 'Glass')
        for x in (.30, -.62):
            M.box((.16, .03, .028), (x, s * (W / 2 + .008), .98), 'Chrome', bevel=.008)
        for x in (.96, -.33, -1.03):
            M.box((.012, .012, .60), (x, s * (W / 2 + .001), .78), 'PaintBlack', bevel=0)
        M.box((.12, .20, .14), (.78, s * 1.07, 1.20), P, bevel=.03, seg=3)
        M.box((.006, .15, .10), (.716, s * 1.07, 1.20), 'Chrome', bevel=0)
        M.box((1.6, .12, .05), (0, s * .98, .42), 'MetalDark', bevel=.02)
    panel(M, (.44, 1.745), (-1.0, 1.745), 1.66, P, .05, .02)
    pane(M, (.96, 1.12), (.40, 1.71), 1.62)
    pane(M, (-1.04, 1.12), (-.96, 1.70), 1.60)
    # interior
    M.box((3.9, W - .16, .06), (.1, 0, .46), 'Carpet', bevel=0)
    M.box((.05, W - .14, .68), (-1.06, 0, .78), P, bevel=0)
    M.box((.06, W - .14, .60), (1.02, 0, .76), 'Plastic', bevel=0)
    dash(M, .84, 1.09, W - .22, .30, .36, 'Plastic', .42, [(0, .24, .14, 'ScreenMap')])
    wheel_steer(M, .56, .42, 1.06)
    for y in (.42, -.42):
        seat(M, .02, y, .72, 'FabricGrey')
    seat(M, -.66, 0, .72, 'FabricGrey', 1.45, .55)
    for s in (-1, 1):
        M.box((1.9, .05, .50), (-.03, s * .87, .82), 'PlasticGrey', bevel=.02)
    # bed
    M.box((1.60, W - .16, .05), (-1.86, 0, .72), 'MetalPlate', bevel=0)
    M.box((.06, W - .06, .42), (-2.66, 0, .88), P, bevel=.012)
    for s in (-1, 1):
        M.box((.72, .22, .26), (-1.65, s * .76, .85), 'MetalDark', bevel=.02)
        M.tube([(-1.12, s * .90, 1.12), (-1.14, s * .82, 1.78), (-1.14, -s * .02, 1.80)], .032, 'MetalDark', n=10, smooth_path=2)
    for i in range(3):
        M.box((.50, .44, .32), (-2.25 + .02 * i, -.55 + i * .52, .92), ('Cardboard', 'PaintOlive', 'WoodPlanks')[i], rot=(0, 0, i * 6 - 6), bevel=.01)
    eyes(M, [(.02, .42, 1.50), (.02, -.42, 1.50), (-.66, .45, 1.48), (-.66, -.45, 1.48), (-1.7, 0, 1.75)])
    M.socket('Light0', (2.70, .76, .82))
    M.socket('Light1', (2.70, -.76, .82))


@part('Pickup_Wheel')
def pickup_w(M):
    tyre(M, .42, .27, rim='Metal', lugs=22, spokes=6)


# ------------------------------------------------------------------ humvee
@part('Humvee', 'box')
def humvee(M):
    P, W = 'Camo', 2.16
    A = [(1.65, (.60, .52)), (-1.70, (.60, .52))]
    belt = 1.28
    side(M, [(-2.34, 1.26), (-1.25, belt), (.86, belt), (.95, 1.30), (2.24, 1.16), (2.36, 1.02)], .60, -2.36, 2.36, A, W, P, .08, .016)
    panel(M, (.92, 1.325), (2.30, 1.18), W - .12, P, .05, .02)
    M.box((.72, .96, .05), (1.55, 0, 1.275), P, rot=(0, 6, 0), bevel=.014)
    vents(M, .80, .40, 6, (1.55, 0, 1.31), (0, -84, 0))
    M.box((.08, W - .10, .56), (2.34, 0, .86), P, bevel=.02)
    for i in range(7):
        M.box((.03, .075, .30), (2.385, -.36 + i * .12, .92), 'PaintBlack', bevel=.01)
    M.box((.20, W + .06, .24), (2.44, 0, .60), 'MetalDark', bevel=.03)
    M.cyl(.09, .60, (2.52, 0, .66), 'Metal', rot=(90, 0, 0), n=20)
    M.box((.16, W, .20), (-2.42, 0, .66), 'MetalDark', bevel=.03)
    zr = 1.92
    for s in (-1, 1):
        lamp(M, 2.39, s * .82, .98, .095, rim='MetalDark')
        M.box((.03, .10, .08), (2.39, s * 1.0, .78), 'EmitOrange', bevel=.006)
        M.box((.03, .12, .14), (-2.38, s * .92, .98), 'EmitRed', bevel=.01)
        for a, b, r in (((.88, 1.02, belt), (.42, .92, zr), .045), ((-.38, 1.03, belt), (-.38, .93, zr), .055), ((-1.25, 1.03, belt), (-1.20, .93, zr), .055)):
            M.tube([(a[0], s * a[1], a[2]), (b[0], s * b[1], b[2])], r, P, n=4, smooth_path=0)
        M.box((1.75, .07, .07), (-.39, s * .93, zr), P, bevel=.01)
        for x0, x1, x2, x3 in ((.82, -.34, -.34, .42), (-.43, -1.20, -1.16, -.43)):
            M.add([(x0, s * 1.03, belt), (x1, s * 1.03, belt), (x2, s * .93, zr - .03), (x3, s * .93, zr - .03)], [(0, 1, 2, 3) if s < 0 else (3, 2, 1, 0)], 'Glass')
        for x in (.28, -.80):
            M.box((.92 if x > 0 else .74, .035, .60), (x - .04, s * (W / 2 + .012), .95), P, bevel=.014)
            M.box((.13, .04, .03), (x - .34, s * (W / 2 + .04), 1.10), 'MetalDark', bevel=.008)
            for q in (-1, 1):
                M.cyl(.02, .02, (x + q * .30, s * (W / 2 + .03), .72), 'Metal', rot=(90, 0, 0), n=6, smooth=False)
        M.box((.10, .22, .30), (.90, s * 1.20, 1.50), 'MetalDark', bevel=.02)
        M.box((.006, .18, .25), (.846, s * 1.20, 1.50), 'Chrome', bevel=0)
        M.box((1.75, .16, .06), (-.2, s * 1.08, .52), 'MetalPlate', bevel=.012)
        M.tube([(.95, s * .98, 1.30), (.98, s * .98, 1.62), (.92, s * .96, 2.35)], .034, 'MetalDark', n=10, smooth_path=3) if s < 0 else None
    # roof with gunner ring
    for y, w in ((.74, .42), (-.74, .42)):
        M.box((1.72, w, .06), (-.38, y, zr + .02), P, bevel=.012)
    M.box((.40, 1.1, .06), (.28, 0, zr + .02), P, bevel=.012)
    M.box((.40, 1.1, .06), (-1.04, 0, zr + .02), P, bevel=.012)
    M.torus(.50, .045, (-.35, 0, zr + .06), 'MetalDark', n=40)
    panel(M, (-1.24, zr + .01), (-2.32, 1.30), W - .14, P, .06, .02)
    pane(M, (.88, belt + .02), (.44, zr - .02), 1.80)
    M.box((.05, .06, .66), (.66, 0, 1.60), P, rot=(0, -34, 0), bevel=.01)
    M.box((4.2, W - .18, .06), (-.1, 0, .62), 'MetalPlate', bevel=0)
    M.box((.05, W - .16, .66), (.98, 0, .95), 'Plastic', bevel=0)
    M.box((.05, W - .16, .66), (-1.28, 0, .95), P, bevel=0)
    dash(M, .82, 1.25, W - .30, .34, .30, 'PaintOlive', .52, [(-.05, .26, .16, 'ScreenMap'), (-.60, .22, .14, 'ScreenCode')])
    wheel_steer(M, .54, .54, 1.22, .20, 50)
    M.box((1.8, .50, .42), (-.1, 0, .84), 'PaintOlive', bevel=.03)
    for x in (.02, -.88):
        for y in (.62, -.62):
            seat(M, x, y, .86, 'FabricOlive', .46, .56)
    M.cyl(.20, .52, (-1.75, -.62, 1.55), 'PaintOlive', rot=(0, 90, 0), n=24, bevel=.03)
    M.cyl(.40, .22, (-2.38, .30, 1.26), 'Rubber', rot=(0, 72, 0), n=32, bevel=.04)
    eyes(M, [(.02, .62, 1.66), (-.35, 0, 2.42), (.02, -.62, 1.66), (-.88, .62, 1.64), (-.88, -.62, 1.64), (-1.8, 0, 2.05)])
    M.socket('Turret', (-.35, 0, zr + .10))
    M.socket('Light0', (2.44, .82, .98))
    M.socket('Light1', (2.44, -.82, .98))


@part('Humvee_Wheel')
def humvee_w(M):
    tyre(M, .49, .33, rim='PaintOlive', lugs=24, spokes=8, block=.022)


@part('Humvee_Turret')
def humvee_t(M):
    M.torus(.48, .035, (0, 0, .02), 'Metal', n=40)
    for a, w in ((0, .84), (62, .46), (-62, .46)):
        with M.at((0, 0, 0), (0, 0, a)):
            for s in ((-1, 1) if a == 0 else (0,)):
                M.box((.05, w * .36 if a == 0 else w, .50), (.52, s * w * .32, .30), 'PaintOlive', rot=(0, -8, 0), bevel=.012)
    M.box((.10, .10, .34), (.44, 0, .20), 'MetalDark', bevel=.014)
    M.socket('Gun', (.44, 0, .40))


def mg_gun(M, L=1.05):
    M.box((.56, .13, .16), (.02, 0, 0), 'Gunmetal', bevel=.014)
    M.box((.26, .14, .05), (.04, 0, .09), 'Gunmetal', bevel=.012)
    barrel(M, L, .021, (.28, 0, .01))
    M.cyl(.040, .40, (.46, 0, .01), 'Gunmetal', rot=(0, 90, 0), n=20)
    for i in range(6):
        for a in range(6):
            M.cyl(.007, .012, (.31 + i * .06, .040 * math.cos(a * PI / 3), .01 + .040 * math.sin(a * PI / 3)), 'Rubber', rot=(a * 60 - 90, 0, 0), n=8, bevel=0)
    M.box((.24, .16, .20), (.02, .18, -.03), 'PaintOlive', bevel=.012)
    for i in range(6):
        M.cyl(.010, .09, (.02, .10 - i * .016, .07 + .02 * math.sin(i)), 'Brass', rot=(0, 90, 0), n=10)
    for s in (-1, 1):
        M.tube([(-.26, s * .05, 0), (-.34, s * .08, .02), (-.36, s * .08, -.09)], .014, 'Plastic', n=10, smooth_path=3)
    M.box((.02, .05, .05), (-.27, 0, .02), 'EmitRed', bevel=.004)
    M.prism([(.90, .03), (.92, .03), (.915, .10), (.905, .10)], .008, (0, 0, 0), 'Gunmetal', bevel=.001)
    M.socket('Muzzle', (.30 + L, 0, .01))


@part('Humvee_Gun')
def humvee_g(M):
    mg_gun(M)


# ------------------------------------------------------------------ ambulance
def van_cab(M, P, W, xf, belt, zr, x_wall, seats_y=(.5, -.5), eye=None):
    """Shared forward cabin for ambulance / truck: windshield, doors, dash, two seats. xf = front of the cabin."""
    for s in (-1, 1):
        y = W / 2 - .05
        M.tube([(xf, s * y, belt), (xf - .55, s * (y - .06), zr)], .045, P, n=6)
        M.tube([(x_wall + .06, s * y, belt), (x_wall + .06, s * (y - .06), zr)], .05, P, n=6)
        M.box((xf - x_wall - .5, .07, .07), ((xf + x_wall) / 2 - .24, s * (y - .06), zr), P, bevel=.01)
        M.add([(xf - .06, s * (y + .01), belt), (x_wall + .10, s * (y + .01), belt), (x_wall + .10, s * (y - .05), zr - .03), (xf - .56, s * (y - .05), zr - .03)], [(0, 1, 2, 3) if s < 0 else (3, 2, 1, 0)], 'Glass')
        M.box((.12, .22, .34), (xf - .14, s * (W / 2 + .14), belt + .28), 'Plastic', bevel=.03)
        M.box((.006, .18, .29), (xf - .204, s * (W / 2 + .14), belt + .28), 'Chrome', bevel=0)
        M.box((.16, .03, .03), (x_wall + .28, s * (W / 2 + .010), belt - .12), 'Chrome', bevel=.008)
    pane(M, (xf - .02, belt + .02), (xf - .56, zr - .02), W - .22)
    M.box((xf - x_wall - .5, W - .16, .05), ((xf + x_wall) / 2 - .24, 0, zr + .03), P, bevel=.014)
    dash(M, xf - .24, belt - .03, W - .24, .34, .40, 'Plastic', seats_y[0], [(0, .28, .17, 'ScreenMap')])
    wheel_steer(M, xf - .56, seats_y[0], belt - .05, .21, 48)
    for y in seats_y:
        seat(M, xf - 1.15, y, belt - .42, 'FabricGrey', .50)


@part('Ambulance', 'box')
def ambulance(M):
    P, W = 'PaintWhite', 2.10
    A = [(1.95, (.53, .46)), (-1.75, (.53, .46))]
    belt = 1.38
    side(M, [(-2.98, 1.0), (-2.98, belt), (1.70, belt), (1.78, 1.30), (2.86, 1.12), (2.98, 1.0)], .44, -2.98, 3.0, A, W, P)
    panel(M, (1.80, 1.36), (2.92, 1.13), W - .10, P, .05, .02)
    M.box((.10, W - .06, .52), (2.96, 0, .82), 'MetalDark', bevel=.03)
    for i in range(4):
        M.box((.03, 1.05, .04), (3.015, 0, .72 + i * .08), 'Chrome', bevel=.008)
    M.box((.20, W + .02, .22), (3.04, 0, .48), 'PlasticGrey', bevel=.05, seg=3)
    M.box((.20, W + .02, .20), (-3.05, 0, .48), 'PlasticGrey', bevel=.04)
    zr = 2.12
    van_cab(M, P, W, 1.92, belt, zr, .52)
    # patient box
    zb = 2.62
    for s in (-1, 1):
        M.box((3.50, .06, zb - belt + .02), (-1.23, s * (W / 2 - .03), (zb + belt) / 2), P, bevel=.012)
        M.box((3.52, .012, .22), (-1.23, s * (W / 2 + .004), 1.62), 'PaintRed', bevel=0)
        M.box((1.45, .012, .22), (1.05, s * (W / 2 + .004), 1.16), 'PaintRed', bevel=0)
        M.box((.012, .012, .0), (0, 0, 0), P, bevel=0) if False else None
        for a, b in ((.52, .16), (.16, .52)):
            M.box((a, .010, b), (-1.0, s * (W / 2 + .006), 2.16), 'PaintBlue', bevel=0)
        M.box((.72, .010, .42), (-2.25, s * (W / 2 + .004), 2.14), 'GlassDark', bevel=0)
        lamp(M, 3.01, s * .80, .92, .10)
        M.box((.03, .12, .30), (-3.0, s * .90, 1.0), 'EmitRed', bevel=.01)
        for x in (-2.7, -.0):
            M.box((.22, .03, .10), (x, s * (W / 2 + .012), 2.50), 'EmitRed' if s > 0 else 'EmitBlue', bevel=.008)
    M.box((3.52, W, .06), (-1.23, 0, zb), P, bevel=.02)
    M.box((.06, W, zb - zr + .06), (.50, 0, (zb + zr) / 2), P, rot=(0, 0, 0), bevel=.012)
    M.box((.05, W - .06, 1.26), (-2.96, 0, 1.98), P, bevel=.01)
    M.box((.05, W - .06, .50), (-2.96, 0, .95), P, bevel=.01)
    for s in (-1, 1):
        M.box((.02, .72, .46), (-2.99, s * .48, 2.10), 'GlassDark', bevel=0)
    M.box((.32, 1.50, .14), (.30, 0, zb + .09), 'PlasticGrey', bevel=.03)
    for i in range(6):
        M.box((.28, .20, .12), (.30, -.60 + i * .24, zb + .12), 'EmitRed' if i % 2 else 'EmitBlue', bevel=.03)
    # interior
    M.box((5.6, W - .16, .06), (-.3, 0, .52), 'PlasticGrey', bevel=0)
    M.box((.05, W - .16, .86), (1.82, 0, .92), 'Plastic', bevel=0)
    M.box((2.0, .62, .10), (-1.35, .15, .98), 'FabricWhite', bevel=.04, seg=3)
    M.box((1.95, .60, .06), (-1.35, .15, .90), 'Metal', bevel=.01)
    for x in (-2.1, -.6):
        M.cyl(.02, .36, (x, .15, .70), 'Metal', n=10)
    M.box((2.2, .42, .44), (-1.4, -.76, .76), 'PlasticWhite', bevel=.02)
    M.box((2.2, .40, .10), (-1.4, -.74, 1.02), 'LeatherBlack', bevel=.03)
    M.box((2.4, .30, .50), (-1.4, .84, 2.22), 'PlasticWhite', bevel=.02)
    for i in range(4):
        M.box((.50, .02, .42), (-2.3 + i * .60, .68, 2.22), 'PlasticBlue', bevel=.008)
    M.box((.30, .10, .24), (-.2, .92, 1.60), 'Plastic', bevel=.01)
    M.box((.24, .006, .18), (-.2, .865, 1.62), 'ScreenCode', bevel=0)
    M.box((2.8, .20, .02), (-1.3, 0, zb - .05), 'EmitWhite', bevel=0)
    eyes(M, [(.80, .50, 1.80), (.80, -.50, 1.80), (-.7, -.70, 1.72), (-1.4, -.70, 1.72), (-2.1, -.70, 1.72), (-1.0, .3, 1.75), (-1.7, .3, 1.75), (-2.3, .3, 1.75)])
    M.socket('Light0', (3.05, .80, .92))
    M.socket('Light1', (3.05, -.80, .92))


@part('Ambulance_Wheel')
def ambulance_w(M):
    tyre(M, .43, .27, rim='Metal', lugs=22, spokes=8)


# ------------------------------------------------------------------ armored bus
@part('Bus', 'box')
def bus(M):
    P, W = 'PaintYellow', 2.50
    A = [(3.35, (.63, .55)), (-2.55, (.63, .55))]
    belt = 1.52
    side(M, [(-5.18, belt), (4.98, belt), (5.14, 1.40), (5.20, 1.0)], .50, -5.20, 5.20, A, W, P, .08)
    zr = 2.92
    n = 9
    for s in (-1, 1):
        for i in range(n + 1):
            x = 4.35 - i * (9.45 / n)
            M.box((.09, .07, zr - belt), (x, s * (W / 2 - .04), (zr + belt) / 2), P, bevel=.01)
        for i in range(n):
            x = 4.35 - (i + .5) * (9.45 / n)
            if i % 3 != 1:
                M.box((.94, .014, .74), (x, s * (W / 2 - .05), belt + .40), 'Glass', bevel=0)
                for k in range(3):
                    M.tube([(x - .47, s * (W / 2 + .03), belt + .18 + k * .22), (x + .47, s * (W / 2 + .03), belt + .18 + k * .22)], .016, 'MetalDark', n=6)
            else:
                M.box((1.04, .05, .92), (x, s * (W / 2 + .02), belt + .40), 'MetalPlate', rot=(s * 2, 0, 0), bevel=.01)
                for q in (-1, 1):
                    for z in (.05, .76):
                        M.cyl(.022, .02, (x + q * .46, s * (W / 2 + .055), belt + z), 'Metal', rot=(90, 0, 0), n=6, smooth=False)
            M.box((.96, .05, .52), (x, s * (W / 2 - .04), zr - .27), P, bevel=.008)
        M.box((9.6, .014, .10), (-.3, s * (W / 2 + .004), 1.32), 'PaintBlack', bevel=0)
        M.box((9.6, .014, .06), (-.3, s * (W / 2 + .004), .98), 'PaintBlack', bevel=0)
        for x0, L in ((.45, 4.2), (-4.2, 1.7), (4.65, .9)):
            M.box((L, .06, .52), (x0, s * (W / 2 + .03), .80), 'MetalRust', bevel=.01)
        lamp(M, 5.22, s * .92, 1.12, .12)
        M.box((.03, .22, .12), (-5.22, s * .98, 1.20), 'EmitRed', bevel=.01)
        M.tube([(5.10, s * 1.18, 2.35), (5.42, s * 1.30, 2.42), (5.42, s * 1.30, 2.05)], .018, 'MetalDark', n=8, smooth_path=3)
        M.box((.05, .20, .36), (5.40, s * 1.30, 1.92), 'MetalDark', bevel=.02)
    M.text('LAST STOP', .34, (.4, -W / 2 - .012, 2.66), 'PaintBlack', rot=(90, 0, 0), depth=.004)
    M.text('LAST STOP', .34, (.4, W / 2 + .012, 2.66), 'PaintBlack', rot=(90, 0, 180), depth=.004)
    M.box((10.2, W - .04, .07), (-.08, 0, zr + .02), P, bevel=.03)
    for x in (-3.4, 0, 3.0):
        M.box((.70, .70, .08), (x, 0, zr + .09), 'MetalDark', bevel=.02)
    for s in (-1, 1):
        M.tube([(4.4, s * 1.0, zr + .30), (-4.8, s * 1.0, zr + .30)], .024, 'MetalDark', n=8)
        for i in range(7):
            M.tube([(4.4 - i * 1.53, s * 1.0, zr + .05), (4.4 - i * 1.53, s * 1.0, zr + .30)], .02, 'MetalDark', n=8)
    for i in range(3):
        M.box((.9, .7, .34), (-3.0 + i * 1.9, .3 - .3 * (i % 2), zr + .24), ('PaintOlive', 'WoodPlanks', 'FabricTan')[i], bevel=.03)
    # nose + plow
    M.box((.08, W - .10, 1.0), (5.16, 0, 1.0), P, bevel=.02)
    for i in range(6):
        M.box((.03, 1.10, .045), (5.215, 0, .80 + i * .085), 'PaintBlack', bevel=.01)
    pane(M, (5.06, 1.56), (4.86, 2.62), W - .20)
    M.box((.07, .08, 1.12), (4.97, 0, 2.08), P, rot=(0, -11, 0), bevel=.01)
    M.box((.55, W - .04, .34), (4.90, 0, 2.78), P, bevel=.03)
    M.box((.02, 1.5, .22), (5.185, 0, 2.78), 'EmitOrange', bevel=0)
    M.text('HOPE', .17, (5.20, 0, 2.78), 'PaintBlack', depth=.004)
    for s in (-1, 1):
        M.prism([(5.28, .24), (6.10, .24), (5.95, 1.02), (5.36, 1.12)], .05, (0, s * .02, 0), 'MetalRust', bevel=.006)
        with M.at((5.70, s * .66, .62), (0, 0, s * 34)):
            M.box((.06, 1.62, .82), (0, 0, 0), 'MetalPlate', rot=(0, -12, 0), bevel=.012)
            for k in range(5):
                M.cyl(.030, .26, (.10, -.66 + k * .33, .30), 'MetalRust', rot=(0, 78, 0), n=8, r2=.002)
    M.box((.08, W - .08, 2.2), (-5.18, 0, 1.90), P, bevel=.012)
    M.box((.03, .86, 1.7), (-5.23, 0, 1.75), 'PaintBlack', bevel=.01)
    M.box((.03, .76, .60), (-5.245, 0, 2.20), 'GlassDark', bevel=0)
    # interior
    M.box((10.1, W - .18, .06), (0, 0, .78), 'Rubber', bevel=0)
    for s in (-1, 1):
        M.box((9.4, .05, .72), (-.4, s * (W / 2 - .12), 1.15), 'PlasticGrey', bevel=.01)
        for i in range(8):
            x = 3.05 - i * .98
            M.box((.46, .86, .13), (x, s * .70, 1.24), 'Leather', bevel=.045, seg=3)
            M.box((.12, .86, .62), (x - .26, s * .70, 1.54), 'Leather', rot=(0, -8, 0), bevel=.045, seg=3)
            M.box((.36, .06, .36), (x, s * .36, .98), 'MetalDark', bevel=.01)
        M.tube([(4.2, s * .36, 2.70), (-4.8, s * .36, 2.70)], .018, 'Chrome', n=8)
    dash(M, 4.72, 1.54, W - .30, .44, .44, 'Plastic', .74, [(.18, .28, .17, 'ScreenMap')])
    wheel_steer(M, 4.36, .74, 1.60, .25, 34)
    seat(M, 3.86, .74, 1.24, 'LeatherBlack', .54)
    for x in (3.0, .5, -2.2):
        M.box((.9, .22, .03), (x, 0, zr - .05), 'EmitWarm', bevel=0)
    eyes(M, [(3.92, .74, 2.18)] + [(3.05 - i * .98, s * .70, 2.02) for i in range(8) for s in (-1, 1)] + [(3.0 - i * 1.1, 0, 2.35) for i in range(7)])
    M.socket('Light0', (5.30, .92, 1.12))
    M.socket('Light1', (5.30, -.92, 1.12))


@part('Bus_Wheel')
def bus_w(M):
    tyre(M, .52, .32, rim='PaintYellow', lugs=26, spokes=10)


# ------------------------------------------------------------------ 6x6 truck
@part('Truck', 'box')
def truck(M):
    P, W = 'PaintOlive', 2.40
    for s in (-1, 1):
        M.box((7.2, .16, .22), (-.15, s * .46, .88), 'MetalDark', bevel=.014)
    # bonnet + fenders
    M.box((1.35, 1.24, .60), (3.02, 0, 1.38), P, bevel=.04)
    for s in (-1, 1):
        M.grid(lambda u, v: (2.65 + .72 * math.cos(PI * (.06 + .88 * u)), s * (.60 + .60 * v), .56 + .78 * math.sin(PI * (.06 + .88 * u))), 18, 4, P, two_sided=.035)
        vents(M, .70, .34, 7, (3.0, s * .625, 1.40), (0, 0, s * 90))
        lamp(M, 3.72, s * .88, 1.22, .115, rim='MetalDark')
        M.box((.06, .30, .30), (3.68, s * .88, 1.22), P, bevel=.03)
        M.cyl(.24, .95, (.72, s * .98, .82), 'MetalDark', rot=(0, 90, 0), n=28, bevel=.02)
        M.box((.50, .30, .05), (1.55, s * 1.08, .80), 'MetalPlate', bevel=.01)
        M.box((.03, .16, .12), (-3.78, s * .96, .92), 'EmitRed', bevel=.01)
    M.box((.08, 1.10, .58), (3.72, 0, 1.36), 'PaintBlack', bevel=.02)
    for i in range(9):
        M.box((.04, .05, .56), (3.76, -.44 + i * .11, 1.36), P, bevel=.01)
    M.box((.22, W, .28), (3.86, 0, .82), 'MetalDark', bevel=.03)
    M.cyl(.10, .52, (3.96, 0, .96), 'Metal', rot=(90, 0, 0), n=20)
    # cab
    belt, zr = 1.80, 2.62
    M.box((1.30, .07, .92), (1.72, W / 2 - .06, 1.36), P, bevel=.014)
    M.box((1.30, .07, .92), (1.72, -W / 2 + .06, 1.36), P, bevel=.014)
    M.box((.06, W - .10, .90), (2.36, 0, 1.36), P, bevel=.012)
    M.box((.07, W - .10, 1.75), (1.05, 0, 1.78), P, bevel=.012)
    M.box((1.36, W - .16, .06), (1.70, 0, .94), 'MetalPlate', bevel=0)
    van_cab(M, P, W, 2.38, belt, zr, 1.08, (.58, -.58))
    M.box((.52, .02, .34), (1.012, 0, 2.20), 'GlassDark', rot=(0, 0, 90), bevel=0)
    # cargo bed with canvas
    M.box((4.75, W, .10), (-1.42, 0, 1.16), 'WoodPlanks', bevel=.01)
    for s in (-1, 1):
        for k in range(3):
            M.box((4.75, .05, .20), (-1.42, s * (W / 2 - .03), 1.32 + k * .23), 'WoodPlanks', bevel=.008)
        for i in range(5):
            M.box((.07, .09, .76), (.82 - i * 1.12, s * (W / 2), 1.52), 'MetalDark', bevel=.01)
        M.box((4.4, .40, .06), (-1.42, s * .92, 1.62), 'WoodPlanks', bevel=.01)
        for i in range(5):
            M.box((.05, .36, .42), (.6 - i * 1.0, s * .92, 1.40), 'MetalDark', bevel=0)
    bow = [(-W / 2 + .02, 1.90), (-W / 2 + .03, 2.72), (-W / 2 + .30, 3.02), (0, 3.12), (W / 2 - .30, 3.02), (W / 2 - .03, 2.72), (W / 2 - .02, 1.90)]
    for i in range(6):
        M.tube([(.88 - i * .92, y, z) for y, z in bow], .022, 'MetalDark', n=8, smooth_path=4)

    def canvas(u, v):
        q = v * (len(bow) - 1)
        i = min(int(q), len(bow) - 2)
        a, b = bow[i], bow[i + 1]
        t = q - i
        sag = .045 * math.sin(u * 5 * PI) ** 2
        y, z = a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t
        k = 1.015 - sag * .6
        return (.92 - 4.72 * u, y * k, 1.90 + (z - 1.90) * k + .02)
    M.grid(canvas, 50, 24, 'FabricOlive', two_sided=.015)
    M.box((.05, W - .06, .72), (-3.80, 0, 1.52), 'WoodPlanks', bevel=.01)
    for i, (x, y, sz, m) in enumerate(((.3, 0, (.9, .8, .7), 'WoodPlanks'), (-.8, .15, (.8, .7, .6), 'PaintOlive'), (-1.9, -.1, (.7, .9, .5), 'Cardboard'))):
        M.box(sz, (x, y, 1.21 + sz[2] / 2), m, rot=(0, 0, i * 7 - 6), bevel=.012)
    M.tube([(1.0, -1.28, .95), (.98, -1.28, 1.6), (.96, -1.22, 3.1)], .055, 'MetalRust', n=14, smooth_path=3)
    M.cyl(.52, .28, (.96, .72, 1.55), 'Rubber', rot=(0, 90, 0), n=32, bevel=.05) if False else None
    eyes(M, [(1.26, .58, 2.28), (1.26, -.58, 2.28)] + [(.5 - i * .75, s * .90, 2.42) for i in range(6) for s in (-1, 1)])
    M.socket('Light0', (3.78, .88, 1.22))
    M.socket('Light1', (3.78, -.88, 1.22))


@part('Truck_Wheel')
def truck_w(M):
    tyre(M, .56, .34, rim='PaintOlive', lugs=24, spokes=10, block=.026)


# ------------------------------------------------------------------ APC
@part('APC', 'box')
def apc(M):
    P = 'PaintOlive'
    W, w2 = 2.70, 1.95
    prof = lambda hw, s=1: None
    R = []
    for x, zl, zb, zt, wl, wb, wt in ((3.42, .92, 1.10, 1.30, 1.75, 2.20, 1.90), (2.65, .70, 1.25, 1.72, 1.9, W, 2.05), (1.6, .66, 1.32, 2.12, 1.9, W, w2), (-2.9, .66, 1.32, 2.16, 1.9, W, w2), (-3.42, .80, 1.32, 2.10, 1.9, W - .05, w2)):
        R.append([(x, -wl / 2, zl), (x, wl / 2, zl), (x, wb / 2, zb), (x, wt / 2, zt), (x, -wt / 2, zt), (x, -wb / 2, zb)])
    M.loft(R, P, smooth=False, bevel=.03)
    for s in (-1, 1):
        M.box((5.0, .10, .10), (-.6, s * 1.30, 1.34), P, bevel=.02)
        for i in range(6):
            M.box((.62, .05, .52), (1.55 - i * .82, s * 1.20, 1.72), 'PaintOlive', rot=(s * 25, 0, 0), bevel=.014)
        M.tube([(2.8, s * 1.0, 1.82), (2.8, s * 1.05, 2.02), (2.2, s * 1.05, 2.10)], .02, 'MetalDark', n=8, smooth_path=2)
        lamp(M, 3.30, s * .86, 1.42, .085, rim='MetalDark')
        M.box((.03, .14, .10), (-3.46, s * 1.05, 1.45), 'EmitRed', bevel=.008)
        for i in range(4):
            M.cyl(.052, .22, (1.2 - i * .13, s * .82, 2.30), 'MetalDark', rot=(s * -26, 0, 0), n=14)
        M.cyl(.13, .60, (-2.6, s * 1.32, 1.62), 'PaintOlive', rot=(0, 90, 0), n=20, bevel=.02)
    M.box((.05, 1.55, 1.12), (-3.46, 0, 1.38), P, bevel=.02)
    M.box((.03, .70, .92), (-3.50, 0, 1.36), 'MetalDark', bevel=.02)
    for x, y in ((2.25, .62), (2.25, -.62), (-1.9, .5), (-1.9, -.5)):
        M.cyl(.33, .06, (x, y, 2.10 if x > 0 else 2.19), P, rot=(0, 13 if x > 0 else 0, 0), n=32, bevel=.012)
        M.cyl(.27, .03, (x, y, 2.14 if x > 0 else 2.23), 'MetalDark', rot=(0, 13 if x > 0 else 0, 0), n=32)
    for i in range(3):
        M.box((.06, .24, .12), (2.62, .34 + i * .28, 2.02), 'GlassDark', rot=(0, 20, 0), bevel=.01)
    M.box((.30, 1.0, .10), (3.42, 0, 1.24), 'MetalDark', bevel=.02)
    M.cyl(.09, .44, (3.48, 0, 1.05), 'Metal', rot=(90, 0, 0), n=18)
    M.box((1.5, .9, .24), (-2.35, .0, 2.30), 'FabricOlive', bevel=.06, seg=3) if False else None
    # driver station (seen through the open hatch view)
    dash(M, 2.72, 1.78, 1.3, .26, .24, 'PaintOlive', .62)
    M.socket('Turret', (-.35, 0, 2.18))
    eyes(M, [(2.18, .62, 2.46), (-.35, .34, 3.05), (2.18, -.62, 2.46)] + [(-1.9 - (i // 4) * .6, (-.6, .6, -.25, .25)[i % 4], 2.62) for i in range(9)])
    M.socket('Light0', (3.36, .86, 1.42))
    M.socket('Light1', (3.36, -.86, 1.42))


@part('APC_Wheel')
def apc_w(M):
    tyre(M, .56, .36, rim='PaintOlive', lugs=24, spokes=8, block=.026)


@part('APC_Turret')
def apc_t(M):
    P = 'PaintOlive'
    M.cyl(.72, .10, (0, 0, .05), 'MetalDark', n=40)
    M.prism([(-.95, .10), (.62, .10), (.86, .34), (.55, .62), (-.80, .62), (-1.05, .38)], 1.12, (0, 0, 0), P, bevel=.03)
    M.cyl(.27, .08, (-.30, .30, .64), 'MetalDark', n=30)
    for i in range(5):
        a = i * 1.1 - 1.1
        M.box((.05, .14, .10), (-.30 + .30 * math.cos(a), .30 + .30 * math.sin(a), .70), 'GlassDark', rot=(0, 0, math.degrees(a)), bevel=.008)
    M.box((.26, .30, .24), (.25, -.32, .76), 'Plastic', bevel=.02)
    M.cyl(.07, .02, (.39, -.32, .78), 'EmitRed', rot=(0, 90, 0), n=24)
    for s in (-1, 1):
        for i in range(3):
            M.cyl(.045, .22, (.42 - i * .12, s * .66, .42), 'MetalDark', rot=(s * -35, 30, 0), n=14)
    M.cyl(.010, 1.7, (-.80, -.40, 1.45), 'Rubber', n=8, r2=.004)
    M.socket('Gun', (.72, 0, .36))


@part('APC_Gun')
def apc_g(M):
    M.box((.30, .30, .26), (0, 0, 0), 'MetalDark', bevel=.03)
    barrel(M, 1.95, .036, (.12, 0, .02), 'Gunmetal')
    M.cyl(.060, .60, (.42, 0, .02), 'MetalDark', rot=(0, 90, 0), n=24)
    barrel(M, .55, .016, (.14, -.10, -.03), 'Gunmetal', False)
    M.socket('Muzzle', (2.10, 0, .02))


# ------------------------------------------------------------------ tank
@part('Tank', 'box')
def tank(M):
    P = 'Camo'
    R = []
    for x, z0, z1, w0, w1 in ((3.85, 1.02, 1.18, 1.9, 2.0), (3.20, .52, 1.36, 2.0, 2.1), (-3.3, .48, 1.40, 2.0, 2.1), (-3.72, .72, 1.40, 2.0, 2.1)):
        R.append([(x, -w0 / 2, z0), (x, w0 / 2, z0), (x, w1 / 2, z1), (x, -w1 / 2, z1)])
    M.loft(R, P, smooth=False, bevel=.03)
    for s in (-1, 1):
        # track run
        r, zc = .36, .46
        path = []
        for a in [PI / 2 + i * PI / 12 for i in range(13)]:
            path.append((-3.22 + r * math.cos(a), .58 + r * math.sin(a)))
        path += [(-2.75, .05), (2.75, .05)]
        for a in [-PI / 2 + i * PI / 12 for i in range(13)]:
            path.append((3.25 + r * math.cos(a), .66 + r * math.sin(a)))
        path.append((0, .98))
        L = [0]
        P2 = path + [path[0]]
        for a, b in zip(P2, P2[1:]):
            L.append(L[-1] + math.hypot(b[0] - a[0], b[1] - a[1]))
        n = int(L[-1] / .155)
        for i in range(n):
            d = L[-1] * i / n
            k = max(j for j in range(len(L)) if L[j] <= d)
            k = min(k, len(P2) - 2)
            t = (d - L[k]) / max(1e-6, L[k + 1] - L[k])
            x, z = P2[k][0] + (P2[k + 1][0] - P2[k][0]) * t, P2[k][1] + (P2[k + 1][1] - P2[k][1]) * t
            an = math.degrees(math.atan2(P2[k + 1][1] - P2[k][1], P2[k + 1][0] - P2[k][0]))
            with M.at((x, s * 1.42, z), (0, -an, 0)):
                M.box((.125, .60, .040), (0, 0, 0), 'MetalDark', bevel=.006, seg=1)
                M.box((.050, .56, .030), (0, 0, -.030), 'Rubber', bevel=0)
        for x in (3.25, -3.22):
            M.cyl(.30, .50, (x, s * 1.42, .66 if x > 0 else .58), P, rot=(90, 0, 0), n=32, bevel=.02)
            M.cyl(.10, .56, (x, s * 1.42, .66 if x > 0 else .58), 'Metal', rot=(90, 0, 0), n=20)
        M.box((6.6, .72, .05), (-.05, s * 1.42, 1.18), P, bevel=.012)
        for i in range(6):
            M.box((1.02, .05, .52), (2.70 - i * 1.10, s * 1.80, .96), P, bevel=.014)
            M.box((.04, .06, .50), (2.16 - i * 1.10, s * 1.80, .96), 'MetalDark', bevel=0)
        M.box((.50, .70, .05), (3.42, s * 1.42, 1.12), P, rot=(0, 24, 0), bevel=.012)
        lamp(M, 3.52, s * .82, 1.30, .075, rim='MetalDark')
        M.box((.03, .16, .08), (-3.75, s * .86, 1.24), 'EmitRed', bevel=.006)
        M.tube([(3.72, s * .55, .92), (3.86, s * .55, .90), (3.86, s * .55, .78), (3.72, s * .55, .76)], .03, 'MetalDark', n=8)
    M.cyl(.30, .06, (2.35, 0, 1.40), P, n=32, bevel=.014)
    for i in range(3):
        M.box((.06, .20, .09), (2.66, -.22 + i * .22, 1.42), 'GlassDark', bevel=.01)
    M.box((1.9, 1.9, .08), (-2.55, 0, 1.43), P, bevel=.02)
    for y in (-.48, .48):
        vents(M, .80, 1.4, 14, (-2.55, y, 1.48), (0, -90, 0))
    M.box((.08, 1.7, .55), (-3.72, 0, 1.06), 'MetalDark', bevel=.02)
    for i in range(12):
        M.box((.05, .05, .48), (-3.77, -.76 + i * .138, 1.06), P, bevel=0)
    M.cyl(1.10, .06, (.05, 0, 1.43), 'MetalDark', n=48)
    M.socket('Turret', (.05, 0, 1.46))
    eyes(M, [(-.20, .45, 2.86), (-.20, -.45, 2.86), (2.30, 0, 1.95), (-1.9, 0, 2.3)])
    M.socket('Light0', (3.58, .82, 1.30))
    M.socket('Light1', (3.58, -.82, 1.30))


@part('Tank_Wheel')
def tank_w(M):
    M.cyl(.375, .20, (0, .14, 0), 'Rubber', rot=(90, 0, 0), n=36, bevel=.02)
    M.cyl(.375, .20, (0, -.14, 0), 'Rubber', rot=(90, 0, 0), n=36, bevel=.02)
    for s in (-1, 1):
        M.lathe([(0, .05), (.08, .05), (.10, .0), (.28, -.03), (.32, .02), (.32, -.06), (0, -.06)], (0, s * .22, 0), 'PaintOlive', rot=(-90 * s, 0, 0), n=36)
        for i in range(8):
            M.cyl(.016, .02, (.17 * math.cos(i * PI / 4), s * .225, .17 * math.sin(i * PI / 4)), 'Metal', rot=(90, 0, 0), n=6, smooth=False)


@part('Tank_Turret')
def tank_t(M):
    P = 'Camo'
    R = []
    for x, w0, w1, z1 in ((1.55, 1.0, .80, .52), (.95, 2.5, 2.05, .74), (-1.0, 3.0, 2.60, .80), (-2.05, 2.6, 2.40, .76)):
        R.append([(x, -w0 / 2, .05), (x, w0 / 2, .05), (x, w0 / 2, .30), (x, w1 / 2, z1), (x, -w1 / 2, z1), (x, -w0 / 2, .30)])
    M.loft(R, P, smooth=False, bevel=.03)
    M.box((.50, 1.05, .56), (1.42, 0, .36), P, bevel=.05)
    M.cyl(.34, .10, (-.25, -.45, .84), 'MetalDark', n=36)
    for i in range(7):
        a = -PI * .75 + i * PI * .25
        M.box((.06, .17, .13), (-.25 + .36 * math.cos(a), -.45 + .36 * math.sin(a), .92), 'GlassDark', rot=(0, 0, math.degrees(a)), bevel=.01)
    M.cyl(.30, .06, (-.25, -.45, .98), P, n=32)
    M.cyl(.31, .08, (-.25, .50, .84), P, n=32, bevel=.014)
    M.box((.30, .40, .30), (.70, -.62, .92), P, bevel=.03)
    M.box((.012, .28, .18), (.86, -.62, .95), 'GlassDark', bevel=0)
    M.box((.26, .24, .30), (.55, .62, .94), 'Plastic', bevel=.02)
    M.cyl(.075, .02, (.69, .62, .97), 'EmitRed', rot=(0, 90, 0), n=24)
    with M.at((-.10, .50, 1.02)):
        M.box((.42, .10, .13), (0, 0, .06), 'Gunmetal', bevel=.012)
        barrel(M, .85, .016, (.18, 0, .07))
        M.box((.18, .12, .16), (0, .13, .04), 'PaintOlive', bevel=.01)
    for s in (-1, 1):
        for i in range(6):
            M.cyl(.045, .20, (.55 - (i % 3) * .13, s * (1.30 - .05 * (i // 3)), .40 + (i // 3) * .15), 'MetalDark', rot=(s * -50, 20, 0), n=14)
        M.tube([(-1.1, s * 1.36, .62), (-2.35, s * 1.25, .62)], .02, 'MetalDark', n=6)
        M.tube([(-1.1, s * 1.46, .22), (-2.40, s * 1.30, .22)], .02, 'MetalDark', n=6)
        M.box((.90, .22, .30), (-1.70, s * 1.42, .40), 'FabricOlive', bevel=.06, seg=3)
        M.cyl(.012, 2.3, (-1.85, s * .85, 1.95), 'Rubber', n=8, r2=.004)
    M.box((.50, 2.2, .44), (-2.38, 0, .42), 'MetalDark', bevel=.03)
    M.text('TROLL TAMER', .20, (.2, -1.30, .56), 'PaintWhite', rot=(68, 0, 4), depth=.004) if False else None
    M.socket('Gun', (1.60, 0, .38))


@part('Tank_Gun')
def tank_g(M):
    M.box((.42, .62, .44), (.05, 0, 0), 'Camo', bevel=.06, seg=3)
    M.cyl(.115, 4.35, (2.35, 0, 0), 'PaintOlive', rot=(0, 90, 0), n=32, r2=.090)
    M.cyl(.165, .75, (2.30, 0, 0), 'PaintOlive', rot=(0, 90, 0), n=32, bevel=.02)
    M.cyl(.118, .10, (4.48, 0, 0), 'MetalDark', rot=(0, 90, 0), n=32)
    M.cyl(.060, .012, (4.532, 0, 0), 'Rubber', rot=(0, 90, 0), n=28, bevel=0)
    M.box((.10, .06, .05), (4.40, 0, .12), 'MetalDark', bevel=.008)
    barrel(M, .40, .014, (.24, -.22, .05), 'Gunmetal', False)
    M.socket('Muzzle', (4.62, 0, 0))


# ------------------------------------------------------------------ helicopters
def hull(M, st, m, n=22, sq=2.6):
    """Fuselage from stations (x, half width, z bottom, z top) with superellipse sections."""
    R = []
    for x, w, z0, z1 in st:
        zc, h = (z0 + z1) / 2, (z1 - z0) / 2
        R.append([(x, w * math.copysign(abs(math.cos(a)) ** (2 / sq), math.cos(a)), zc + h * math.copysign(abs(math.sin(a)) ** (2 / sq), math.sin(a))) for a in [2 * PI * i / n for i in range(n)]])
    return M.loft(R, m, caps=True)


def blades(M, n, L, c, root=.45, m='MetalDark', tip='PaintYellow', droop=.0):
    for k in range(n):
        with M.at((0, 0, 0), (0, 0, k * 360 / n)):
            M.box((root, .14, .06), (root / 2 + .10, 0, 0), 'Metal', bevel=.012)
            R = []
            for i in range(9):
                t = i / 8
                x = root + (L - root) * t
                cc = c * (1 if t < .92 else .75)
                R.append([(x, cc * .5 * math.cos(a) - cc * .15, .045 * math.sin(a) * (1 + .5 * math.cos(a)) * c - droop * t * t + .05 * (1 - t) * math.cos(a) * c) for a in [2 * PI * q / 12 for q in range(12)]])
            M.loft(R, m)
            M.box((.26, c * .98, .055), (L - .30, -c * .15, -droop * .85), tip, bevel=.008)


@part('Heli', 'box')
def heli(M):
    P = 'PaintOlive'
    # tail boom + cabin shell built as frames so the inside stays open
    hull(M, [(-1.9, 1.05, 1.02, 3.02), (-2.6, .82, 1.45, 3.0), (-3.6, .48, 2.05, 2.92), (-6.2, .28, 2.42, 2.92), (-8.1, .16, 2.72, 3.02)], P)
    hull(M, [(4.72, .28, 1.02, 1.34), (4.45, .72, .84, 1.58), (3.9, 1.05, .74, 1.62), (3.2, 1.20, .70, 1.62)], P)
    M.box((5.2, 2.36, .16), (.65, 0, .78), P, bevel=.05, seg=3)
    M.box((5.1, 2.28, .04), (.65, 0, .88), 'MetalPlate', bevel=0)
    M.box((5.0, 2.36, .16), (.55, 0, 2.92), P, bevel=.06, seg=3)
    M.box((3.4, 1.35, .52), (.0, 0, 3.22), P, bevel=.16, seg=4)
    M.box((.60, 1.10, .34), (1.85, 0, 3.12), 'MetalDark', bevel=.08, seg=3)
    for s in (-1, 1):
        for x, a in ((3.15, 0), (2.05, 0), (-1.92, 0)):
            M.box((.14, .10, 2.10), (x, s * 1.13, 1.84), P, bevel=.02)
        M.tube([(4.18, s * .82, 1.60), (3.55, s * .78, 2.72), (3.05, s * .82, 2.88)], .045, P, n=8, smooth_path=3)
        M.add([(4.10, s * .92, 1.58), (3.18, s * 1.14, 1.58), (3.18, s * 1.10, 2.82), (3.48, s * .84, 2.74)], [(0, 1, 2, 3) if s < 0 else (3, 2, 1, 0)], 'Glass')
        M.box((1.0, .06, .80), (2.62, s * 1.15, 1.26), P, bevel=.02)
        M.box((1.0, .012, .98), (2.62, s * 1.15, 2.26), 'Glass', bevel=0)
        M.box((1.05, .05, 2.02), (-1.40, s * 1.17, 1.86), P, bevel=.02)
        M.box((.62, .02, .50), (-1.40, s * 1.20, 2.26), 'GlassDark', bevel=.01)
        M.box((4.0, .06, .05), (.1, s * 1.20, 2.84), 'MetalDark', bevel=.01)
        # engines, wheels, stub gear
        M.cyl(.26, 1.7, (-.10, s * .78, 3.30), P, rot=(0, 90, 0), n=28, bevel=.05)
        M.cyl(.22, .10, (.78, s * .78, 3.30), 'MetalDark', rot=(0, 90, 0), n=28)
        M.cyl(.20, .30, (-1.05, s * .82, 3.30), 'MetalRust', rot=(0, 90, s * 14), n=24)
        M.tube([(2.35, s * 1.05, .85), (2.30, s * 1.45, .42)], .06, 'MetalDark', n=10)
        M.cyl(.33, .20, (2.30, s * 1.55, .34), 'Rubber', rot=(90, 0, 0), n=28, bevel=.05)
        M.cyl(.15, .22, (2.30, s * 1.55, .34), 'Metal', rot=(90, 0, 0), n=20)
        M.box((.70, .08, .30), (2.30, s * 1.25, .72), P, rot=(s * 40, 0, 0), bevel=.03)
        lamp(M, 4.52, s * .38, .98, .075)
    pane(M, (4.38, 1.60), (3.42, 2.76), 1.52)
    M.box((.06, .07, 1.5), (3.90, 0, 2.18), P, rot=(0, -40, 0), bevel=.012)
    M.box((.9, 1.7, .07), (3.0, 0, 2.90), P, bevel=.03)
    M.box((1.1, .16, 1.3), (-7.95, 0, 3.55), P, shear=(-.45, 0), bevel=.04)
    M.box((.55, 2.5, .07), (-7.55, 0, 2.80), P, bevel=.025)
    M.cyl(.20, .13, (-6.6, 0, 2.20), 'Rubber', rot=(90, 0, 0), n=22, bevel=.03)
    M.tube([(-6.3, 0, 2.55), (-6.6, 0, 2.20)], .04, 'MetalDark', n=8)
    M.cyl(.13, .70, (.25, 0, 3.45), 'MetalDark', n=20)
    M.sphere(.05, (-8.2, 0, 4.25), 'EmitRed', n=12)
    M.text('RESCUE', .34, (-3.9, -.50, 2.52), 'PaintWhite', rot=(90, 0, -7), depth=.004) if False else None
    # cockpit
    dash(M, 3.72, 1.66, 1.75, .36, .34, 'Plastic', 0, [(.50, .24, .18, 'ScreenMap'), (.20, .22, .18, 'Screen'), (-.20, .22, .18, 'Screen'), (-.50, .24, .18, 'ScreenCode')])
    M.box((.90, .34, .46), (3.15, 0, 1.12), 'Plastic', bevel=.03)
    for i in range(10):
        M.box((.03, .03, .02), (3.45 - (i // 5) * .10, -.08 + (i % 5) * .04, 1.36), ('EmitGreen', 'PlasticWhite', 'EmitOrange')[i % 3], bevel=0)
    for s in (-1, 1):
        seat(M, 2.86, s * .52, 1.22, 'LeatherBlack', .48, .64)
        M.tube([(3.28, s * .52, .92), (3.22, s * .52, 1.30), (3.16, s * .52, 1.44)], .016, 'Plastic', n=8, smooth_path=3)
        M.cyl(.022, .10, (3.155, s * .52, 1.48), 'Rubber', n=12)
        M.box((.50, .40, .10), (2.80, s * .52, 2.82), 'Plastic', bevel=.02)
    for x in (1.15, -.55):
        for i in range(4):
            y = -.80 + i * .53
            M.box((.42, .46, .05), (x, y, 1.28), 'FabricRed', bevel=.015)
            M.box((.05, .46, .62), (x - .22, y, 1.62), 'FabricRed', bevel=.015)
        M.box((.40, 2.10, .36), (x, 0, 1.06), 'MetalDark', bevel=0)
    M.box((1.6, .14, .02), (.2, 0, 2.83), 'EmitWarm', bevel=0)
    eyes(M, [(2.92, .52, 2.18), (1.55, .98, 2.10), (1.55, -.98, 2.10), (2.92, -.52, 2.18)] + [(1.20 - (i // 4) * 1.70, -.80 + (i % 4) * .53, 2.08) for i in range(8)])
    M.socket('Rotor', (.25, 0, 3.82))
    M.socket('TailRotor', (-8.10, -.22, 3.85))
    M.socket('Gun1', (1.72, 1.28, 1.62))
    M.socket('Gun2', (1.72, -1.28, 1.62))
    M.socket('Light0', (4.58, .38, .98))
    M.socket('Light1', (4.58, -.38, .98))
    for y in (1.28, -1.28):
        M.tube([(1.72, y * .9, .92), (1.72, y, 1.50)], .035, 'MetalDark', n=10)


@part('Heli_Rotor')
def heli_r(M):
    M.cyl(.24, .16, (0, 0, 0), 'Metal', n=28)
    M.cyl(.15, .22, (0, 0, .08), 'MetalDark', n=24)
    blades(M, 4, 7.6, .52, droop=.18)


@part('Heli_TailRotor')
def heli_tr(M):
    with M.at((0, 0, 0), (90, 0, 0)):
        M.cyl(.12, .14, (0, 0, 0), 'Metal', n=20)
        blades(M, 4, 1.25, .22, .16, tip='PaintRed')


@part('Heli_Gun')
def heli_g(M):
    mg_gun(M, .85)


@part('Gunship', 'box')
def gunship(M):
    P = 'Camo'
    hull(M, [(4.55, .16, 1.05, 1.32), (4.20, .42, .98, 1.60), (3.3, .56, .95, 1.78), (1.4, .60, .92, 1.90)], P)
    hull(M, [(.55, .62, .92, 3.0), (-.8, .66, 1.05, 3.05), (-2.2, .46, 1.55, 2.90), (-4.5, .24, 2.05, 2.62), (-7.6, .14, 2.45, 2.80)], P)
    M.box((2.4, 1.18, 1.0), (1.55, 0, 1.46), P, bevel=.10, seg=3) if False else None
    M.box((2.9, 1.10, .10), (1.9, 0, 1.02), 'MetalPlate', bevel=.02)
    # stepped tandem canopy
    for x0, z0, x1, z1, x2, z2 in ((3.55, 1.76, 2.95, 2.30, 2.05, 2.36), (2.05, 2.10, 1.62, 2.86, .62, 2.94)):
        for s in (-1, 1):
            M.tube([(x0, s * .44, z0), (x1, s * .36, z1), (x2, s * .38, z2)], .034, P, n=8)
            M.tube([(x2, s * .54, z0 - .02), (x2, s * .38, z2)], .038, P, n=8)
            M.add([(x0, s * .50, z0), (x2, s * .56, z0), (x2, s * .39, z2), (x1, s * .37, z1)], [(0, 1, 2, 3) if s < 0 else (3, 2, 1, 0)], 'Glass')
        pane(M, (x0, z0 + .02), (x1, z1), .80)
        pane(M, (x1, z1), (x2, z2), .74)
    for s in (-1, 1):
        M.box((2.9, .10, .75), (2.0, s * .55, 1.42), P, bevel=.03)
        M.box((.95, .30, .55), (-.30, s * .80, 2.72), P, bevel=.12, seg=3)
        M.cyl(.24, 1.3, (-.55, s * .86, 2.76), P, rot=(0, 90, 0), n=28, bevel=.05)
        M.cyl(.18, .20, (-1.28, s * .90, 2.76), 'MetalRust', rot=(0, 90, s * 16), n=24)
        M.box((.95, 1.85, .12), (.65, s * 1.42, 1.80), P, rot=(s * -5, 0, 0), bevel=.03)
        M.cyl(.25, 1.35, (.72, s * 1.75, 1.42), 'PaintOlive', rot=(0, 90, 0), n=30, bevel=.03)
        for i in range(7):
            a = i * PI / 3
            k = 0 if i == 6 else .15
            M.cyl(.050, .02, (1.40, s * 1.75 + k * math.cos(a), 1.42 + k * math.sin(a)), 'Rubber', rot=(0, 90, 0), n=18)
        for j in range(2):
            for k in range(2):
                M.lathe([(0, .82), (.05, .76), (.085, .60), (.085, -.62), (.05, -.66)][::-1], (.60, s * (2.22 + j * .20 - .10), 1.36 + k * .21), 'PaintGrey', rot=(0, 90, 0), n=18)
        M.tube([(1.5, s * .50, 1.0), (1.45, s * .95, .55), (1.35, s * 1.05, .30)], .055, 'MetalDark', n=10, smooth_path=3)
        M.cyl(.30, .18, (1.35, s * 1.08, .30), 'Rubber', rot=(90, 0, 0), n=28, bevel=.045)
        lamp(M, 4.10, s * .30, 1.05, .055)
    M.box((1.0, .14, 1.35), (-7.45, 0, 3.15), P, shear=(-.50, 0), bevel=.04)
    M.box((.50, 2.2, .06), (-6.9, 0, 2.62), P, bevel=.02)
    M.cyl(.17, .12, (-6.4, 0, 1.92), 'Rubber', rot=(90, 0, 0), n=22, bevel=.03)
    M.tube([(-6.1, 0, 2.35), (-6.4, 0, 1.92)], .035, 'MetalDark', n=8)
    M.sphere(.20, (4.45, 0, 1.52), 'MetalDark', n=24)
    M.cyl(.07, .04, (4.64, .06, 1.52), 'EmitRed', rot=(0, 90, 0), n=20)
    M.box((.9, .7, .40), (-.1, 0, 3.15), P, bevel=.12, seg=3)
    M.cyl(.12, .65, (-.1, 0, 3.45), 'MetalDark', n=20)
    dash(M, 3.12, 1.72, .84, .26, .24, 'Plastic', 0, [(.18, .26, .18, 'ScreenMap'), (-.18, .26, .18, 'Screen')])
    dash(M, 1.72, 2.12, .84, .30, .24, 'Plastic', 0, [(.18, .26, .18, 'Screen'), (-.18, .26, .18, 'ScreenCode')])
    seat(M, 2.42, 0, 1.24, 'LeatherBlack', .46, .60)
    seat(M, 1.02, 0, 1.62, 'LeatherBlack', .46, .64)
    M.box((.08, 1.0, 1.2), (.55, 0, 2.2), P, bevel=0)
    for x, z in ((2.76, 1.12), (1.38, 1.48)):
        M.tube([(x, 0, z), (x - .06, 0, z + .32)], .016, 'Plastic', n=8)
        M.cyl(.022, .10, (x - .065, 0, z + .36), 'Rubber', n=12)
    eyes(M, [(1.08, 0, 2.62), (2.48, 0, 2.12)])
    M.socket('Turret', (3.35, 0, .92))
    M.socket('Rotor', (-.1, 0, 3.80))
    M.socket('TailRotor', (-7.60, -.20, 3.30))
    M.socket('Gun1', (1.45, 1.75, 1.42))
    M.socket('Gun2', (1.45, -1.75, 1.42))
    M.socket('Light0', (4.14, .30, 1.05))
    M.socket('Light1', (4.14, -.30, 1.05))


@part('Gunship_Turret')
def gunship_t(M):
    M.cyl(.24, .10, (0, 0, -.03), 'MetalDark', n=30)
    for s in (-1, 1):
        M.box((.20, .04, .30), (0, s * .15, -.20), 'MetalDark', bevel=.012)
    M.socket('Gun', (0, 0, -.28))


@part('Gunship_Gun')
def gunship_g(M):
    M.box((.46, .20, .18), (-.02, 0, 0), 'Gunmetal', bevel=.02)
    barrel(M, 1.35, .028, (.18, 0, 0))
    M.cyl(.045, .40, (.40, 0, 0), 'Gunmetal', rot=(0, 90, 0), n=20)
    M.tube([(-.10, .10, .02), (-.20, .16, .16), (-.22, .10, .30)], .045, 'Brass', n=8, smooth_path=4, flat=.4)
    M.socket('Muzzle', (1.55, 0, 0))


@part('Gunship_Rotor')
def gunship_r(M):
    M.cyl(.22, .16, (0, 0, 0), 'Metal', n=28)
    M.sphere(.24, (0, 0, .34), 'PlasticGrey', n=24, scale=(1, 1, .7))
    M.cyl(.07, .30, (0, 0, .16), 'MetalDark', n=16)
    blades(M, 4, 7.0, .50, droop=.16)


@part('Gunship_TailRotor')
def gunship_tr(M):
    heli_tr(M)


# ------------------------------------------------------------------ hovership
@part('Hovership', 'ucx')
def hovership(M):
    P, D = 'PaintGrey', 'MetalDark'
    # armoured shell around an open troop bay: floor, roof, side walls
    M.prism([(-7.6, 1.15), (6.2, 1.15), (7.6, 1.75), (7.9, 2.15), (6.8, 2.3), (-7.6, 1.75)], 5.0, (0, 0, 0), P, bevel=.08, seg=3)
    M.box((13.4, 4.4, .05), (-.7, 0, 1.80), 'MetalPlate', bevel=0) if False else M.box((12.8, 4.4, .06), (-1.0, 0, 2.02), 'MetalPlate', bevel=0)
    M.prism([(-7.4, 4.55), (5.0, 4.55), (6.3, 4.42), (5.6, 4.85), (4.0, 5.05), (-6.4, 5.05), (-7.4, 4.80)], 4.8, (0, 0, 0), P, bevel=.08, seg=3)
    for s in (-1, 1):
        M.prism([(-7.4, 1.7), (-2.6, 1.7), (-2.6, 4.6), (-7.4, 4.6)], .16, (0, s * 2.38, 0), P, bevel=.03)
        M.prism([(-.2, 1.7), (4.6, 1.9), (4.6, 4.6), (-.2, 4.6)], .16, (0, s * 2.38, 0), P, bevel=.03)
        M.box((2.5, .16, .75), (-1.4, s * 2.38, 4.22), P, bevel=.03)
        for x in (-6.4, -5.2, -4.0, 1.0, 2.2, 3.4):
            M.box((.62, .02, .42), (x, s * 2.47, 3.55), 'GlassDark', bevel=.02)
            M.box((.72, .012, .52), (x, s * 2.462, 3.55), D, bevel=.01)
        M.box((11.5, .03, .16), (-1.2, s * 2.52, 2.12), 'EmitCyan', bevel=0)
        # outrigger thruster pods
        for x in (3.6, -5.0):
            M.prism([(x - 1.0, 2.4), (x + .9, 2.4), (x + .7, 3.0), (x - .8, 3.0)], 1.3, (0, s * 3.0, 0), D, bevel=.06)
            M.cyl(1.22, .95, (x, s * 4.05, 2.45), P, n=48, bevel=.12, seg=4)
            M.cyl(1.05, .14, (x, s * 4.05, 1.93), D, n=48)
            M.cyl(.92, .05, (x, s * 4.05, 1.86), 'EmitCyan', n=48)
            M.torus(1.23, .055, (x, s * 4.05, 2.35), D, n=48)
            M.cyl(.86, .06, (x, s * 4.05, 2.94), D, n=40)
            for i in range(9):
                with M.at((x, s * 4.05, 2.96), (0, 0, i * 40)):
                    M.box((.80, .13, .03), (.42, 0, 0), 'Metal', rot=(28, 0, 0), bevel=0)
            M.box((.16, .16, .16), (x + 1.18, s * 4.05, 2.60), 'EmitRed' if s > 0 else 'EmitGreen', bevel=.03)
        # rear engines
        M.cyl(.62, 2.3, (-7.3, s * 1.55, 4.55), D, rot=(0, 90, 0), n=36, bevel=.08, seg=3)
        M.cyl(.50, .10, (-8.46, s * 1.55, 4.55), 'EmitBlue', rot=(0, 90, 0), n=36)
        M.lathe([(.54, 0), (.62, .10), (.58, .42), (.50, .42), (.48, .05)], (-8.35, s * 1.55, 4.55), 'Metal', rot=(0, -90, 0), n=36, closed=True)
        M.box((2.4, .14, 1.7), (-7.0, s * 2.1, 5.6), P, rot=(s * -16, 0, 0), shear=(-.9, 0), bevel=.04)
        for x in (4.4, -5.8):
            M.box((.36, .36, .95), (x, s * 1.9, .85), D, bevel=.04)
            M.box((1.1, .75, .16), (x, s * 1.9, .32), 'MetalPlate', bevel=.05)
            M.tube([(x - .3, s * 1.9, 1.2), (x + .25, s * 1.9, .45)], .06, 'Chrome', n=12)
        lamp(M, 7.55, s * 1.55, 1.95, .16)
        lamp(M, 7.45, s * 1.05, 1.85, .11)
        M.socket('Light0' if s > 0 else 'Light1', (7.7, s * 1.55, 1.95))
    # cockpit
    for s in (-1, 1):
        M.tube([(7.45, s * 1.55, 2.32), (6.3, s * 1.70, 4.42)], .09, P, n=8)
        M.tube([(7.75, s * .62, 2.32), (6.45, s * .62, 4.45)], .055, P, n=8)
        M.add([(7.40, s * 1.60, 2.32), (4.7, s * 2.36, 2.32), (4.7, s * 2.34, 4.5), (6.28, s * 1.74, 4.42)], [(0, 1, 2, 3) if s < 0 else (3, 2, 1, 0)], 'Glass')
        M.add([(7.42, s * 1.56, 2.32), (7.75, s * .62, 2.32), (6.45, s * .62, 4.44), (6.30, s * 1.70, 4.42)], [(0, 1, 2, 3) if s > 0 else (3, 2, 1, 0)], 'Glass')
    pane(M, (7.76, 2.33), (6.46, 4.44), 1.22)
    dash(M, 6.75, 2.86, 3.0, .62, .55, 'Plastic', 0, [(0, .62, .30, 'ScreenMap'), (.72, .46, .26, 'Screen'), (-.72, .46, .26, 'ScreenCode'), (1.22, .30, .22, 'Screen'), (-1.22, .30, .22, 'Screen')])
    seat(M, 5.60, 0, 2.62, 'LeatherBlack', .62, .80)
    for s in (-1, 1):
        seat(M, 5.10, s * 1.35, 2.52, 'LeatherBlack', .56, .72)
        M.box((.60, .24, .30), (5.72, s * .48, 2.72), 'Plastic', bevel=.03)
        M.cyl(.030, .16, (5.86, s * .48, 2.94), 'Rubber', n=14)
    M.box((.12, 4.6, 2.5), (4.45, 0, 3.3), P, bevel=0) if False else None
    for s in (-1, 1):
        M.box((.12, 1.55, 2.5), (4.45, s * 1.55, 3.30), P, bevel=.02)
    M.box((.12, 1.6, .55), (4.45, 0, 4.28), P, bevel=.02)
    # troop bay
    for s in (-1, 1):
        for k, (x0, n) in enumerate(((-6.9, 6), (.3, 6))):
            for i in range(n):
                x = x0 + .35 + i * .66
                M.box((.56, .46, .09), (x, s * 2.02, 2.48), 'FabricOlive', bevel=.03, seg=3)
                M.box((.56, .09, .80), (x, s * 2.24, 2.92), 'FabricOlive', bevel=.03, seg=3)
                M.tube([(x - .22, s * 2.16, 3.45), (x - .24, s * 1.92, 3.0), (x - .20, s * 1.86, 2.66)], .018, 'PaintYellow', n=8, smooth_path=3)
                M.tube([(x + .22, s * 2.16, 3.45), (x + .24, s * 1.92, 3.0), (x + .20, s * 1.86, 2.66)], .018, 'PaintYellow', n=8, smooth_path=3)
            M.box((n * .66, .40, .36), (x0 + n * .33, s * 2.05, 2.24), D, bevel=.01)
        M.box((11.0, .10, .04), (-1.4, s * 1.2, 4.50), 'EmitWarm', bevel=0)
        hazard(M, 2.4, .22, (-1.4, s * 2.18, 2.056), (0, 90, 90), 12)
        M.tube([(-7.0, s * 1.1, 4.25), (4.0, s * 1.1, 4.25)], .025, 'Chrome', n=8)
    # rear ramp, open
    M.box((3.1, 3.6, .14), (-8.75, 0, 1.12), 'MetalPlate', rot=(0, -34, 0), bevel=.02)
    for s in (-1, 1):
        M.tube([(-7.4, s * 1.9, 3.6), (-9.6, s * 1.75, .75)], .035, 'Chrome', n=8)
    M.box((.30, 4.6, .40), (-7.45, 0, 4.35), P, bevel=.04)
    M.text('LEVIATHAN', .72, (1.9, -2.475, 2.72), 'PaintWhite', rot=(90, 0, 0), depth=.006)
    M.text('LEVIATHAN', .72, (1.9, 2.475, 2.72), 'PaintWhite', rot=(90, 0, 180), depth=.006)
    for x in (-3.5, 1.0):
        M.cyl(.45, .16, (x, 0, 5.10), D, n=32, bevel=.03)
    M.cyl(.018, 1.6, (-4.8, .8, 5.85), 'Metal', n=8, r2=.006)
    M.sphere(.07, (-6.6, 0, 5.15), 'EmitRed', n=14)
    M.socket('Turret', (6.6, 0, 1.18))
    M.socket('Gun1', (-1.4, 2.62, 2.95))
    M.socket('Gun2', (-1.4, -2.62, 2.95))
    eyes(M, [(5.68, 0, 3.72), (5.14, 1.35, 3.56), (-1.4, 1.95, 3.45), (-1.4, -1.95, 3.45), (5.14, -1.35, 3.56)] + [(x0 + .35 + i * .66, s * 1.95, 3.35) for x0 in (-6.9, .3) for i in range(6) for s in (-1, 1)] + [(-6.0 + i * 1.8, 0, 3.75) for i in range(3)])
    # collision: floor, roof, walls, ramp, pods - the bay stays walkable
    M.col((14.5, 5.0, .85), (-.2, 0, 1.62))
    M.col((13.0, 4.8, .5), (-1.0, 0, 4.80))
    for s in (-1, 1):
        M.col((4.8, .18, 2.9), (-5.0, s * 2.38, 3.15))
        M.col((4.9, .18, 2.9), (2.2, s * 2.38, 3.15))
        for x in (3.6, -5.0):
            M.col((2.5, 2.5, 1.2), (x, s * 4.05, 2.4))
        for x in (4.4, -5.8):
            M.col((1.1, .75, 1.2), (x, s * 1.9, .72))
    M.col((3.1, 3.6, .14), (-8.75, 0, 1.12), (0, -34, 0))
    M.col((1.6, 3.6, .9), (7.0, 0, 2.6))


@part('Hovership_Turret')
def hover_t(M):
    M.cyl(.46, .14, (0, 0, -.04), 'MetalDark', n=36)
    M.sphere(.42, (0, 0, -.24), 'PaintGrey', n=32, scale=(1, 1, .85))
    M.socket('Gun', (.12, 0, -.32))


@part('Hovership_Gun')
def hover_g(M):
    for s in (-1, 1):
        barrel(M, 1.75, .034, (.18, s * .11, 0))
        M.cyl(.060, .55, (.52, s * .11, 0), 'MetalDark', rot=(0, 90, 0), n=20)
    M.box((.42, .44, .24), (.05, 0, 0), 'MetalDark', bevel=.03)
    M.socket('Muzzle', (1.95, 0, 0))


@part('Hovership_SideGun')
def hover_sg(M):
    M.cyl(.10, .50, (.05, 0, 0), 'Gunmetal', rot=(0, 90, 0), n=28)
    for i in range(6):
        a = i * PI / 3
        barrel(M, 1.0, .016, (.28, .055 * math.cos(a), .055 * math.sin(a)), brake=False, n=14)
    for x in (.55, .85, 1.20):
        M.cyl(.082, .025, (x, 0, 0), 'MetalDark', rot=(0, 90, 0), n=28)
    M.box((.30, .24, .22), (-.10, 0, 0), 'PaintOlive', bevel=.02)
    M.box((.05, .50, .36), (.12, 0, .05), 'PaintGrey', bevel=.02)
    for s in (-1, 1):
        M.tube([(-.24, s * .08, 0), (-.36, s * .10, .02), (-.37, s * .10, -.10)], .015, 'Plastic', n=10, smooth_path=3)
    M.socket('Muzzle', (1.32, 0, 0))


# ------------------------------------------------------------------ drone
@part('Drone', 'box')
def drone(M):
    M.box((.40, .28, .11), (0, 0, .20), 'PaintGrey', bevel=.035, seg=4)
    M.box((.26, .18, .05), (-.02, 0, .275), 'Plastic', bevel=.02, seg=3)
    M.box((.10, .03, .01), (.05, 0, .303), 'EmitCyan', bevel=0)
    for sx in (-1, 1):
        for sy in (-1, 1):
            M.tube([(sx * .12, sy * .10, .21), (sx * .36, sy * .36, .23)], [.022, .016], 'Plastic', n=10)
            M.cyl(.036, .07, (sx * .36, sy * .36, .25), 'MetalDark', n=20)
            M.torus(.215, .010, (sx * .36, sy * .36, .27), 'PaintOrange', n=36, k=8)
            M.sphere(.010, (sx * .36, sy * .36, .205), 'EmitRed' if sx < 0 else 'EmitGreen', n=8)
            M.socket(f"Prop{(sx > 0) * 2 + (sy > 0)}", (sx * .36, sy * .36, .295))
        M.tube([(sx * .10, -.14, .15), (sx * .13, -.20, .02), (sx * .13, .20, .02), (sx * .10, .14, .15)], .008, 'Plastic', n=8, smooth_path=3)
    M.sphere(.055, (.20, 0, .13), 'Plastic', n=20)
    M.cyl(.026, .03, (.250, 0, .13), 'EmitRed', rot=(0, 90, 0), n=20)
    M.socket('Eye0', (.26, 0, .13))
    M.socket('Light0', (.24, 0, .20))


@part('Drone_Rotor')
def drone_r(M):
    M.cyl(.016, .02, (0, 0, 0), 'Metal', n=12)
    for k in range(2):
        M.box((.36, .026, .004), (0, 0, .004), 'Plastic', rot=(8 if k else -8, 0, k * 90), bevel=.001)


if __name__ == '__main__':
    argv = sys.argv[sys.argv.index('--') + 1:] if '--' in sys.argv else []
    flt = [a for a in argv if not a.startswith('--')]
    shots = []
    meta = {}
    built = {}
    for n, (fn, col) in J.items():
        if flt and not any(f in n for f in flt):
            continue
        reset()
        M = Model(n)
        fn(M)
        ob = finish(M, ao_dist=.5, ao_samples=14)
        save_asset(ob, 'Vehicles', col, model=M)
        print('BUILT', n, tris(ob), [round(d, 2) for d in ob.dimensions], 'sockets', len(M.sockets), flush=True)
        if '--preview' in argv:
            p = os.path.join(RENDERS, 'tmp', n + '.png')
            shoot(p, ob, (1, -.85, .38), (560, 400), 1.0, 14)
            shots.append(p)
            if '--cockpit' in argv and 'Eye0' in M.sockets:
                e = M.sockets['Eye0'].translation
                p = os.path.join(RENDERS, 'tmp', n + '_in.png')
                sc = bpy.context.scene
                sc.camera.location = e
                sc.camera.rotation_euler = (math.radians(84), 0, math.radians(-90))
                sc.camera.data.lens = 16
                sc.render.filepath = p
                bpy.ops.render.render(write_still=True)
                shots.append(p)
    if shots:
        contact(shots, os.path.join(RENDERS, 'vehicles_sheet.png'), cols=6, size=420)
