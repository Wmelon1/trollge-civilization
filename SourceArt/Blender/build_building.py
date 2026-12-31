"""Modular office building kit. Cell = 4 m, storey = 4.4 m (0.3 m slab included).
Pivot of wall pieces: bottom centre of the wall line, wall runs along Y, +X = outside / room A side.
Floor/ceiling tiles: pivot at the cell centre, floor surface at Z = 0.
Run: blender -b --python build_building.py -- [filter] [--preview]"""
import sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from tclib import *

CAT = 'Building'
C, H, SLAB = 4.0, 4.4, .30
CEIL = 3.15                       # suspended ceiling height


def frame(M, w, h, y=0, z=0, t=.08, d=.14, m='MetalDark', x=0, sill=True):
    """Rectangular frame in the YZ plane, opening w x h, bottom at z."""
    M.box((d, t, h + t * 2), (x, y - w / 2 - t / 2, z + h / 2), m, bevel=.008)
    M.box((d, t, h + t * 2), (x, y + w / 2 + t / 2, z + h / 2), m, bevel=.008)
    M.box((d, w, t), (x, y, z + h + t / 2), m, bevel=.008)
    if sill:
        M.box((d, w, t), (x, y, z - t / 2), m, bevel=.008)


# ------------------------------------------------------------------ floors, ceilings, roof
def floor(n):
    M = Model(n)
    M.box((C, C, .10), (0, 0, -.05), 'Carpet', bevel=0)
    M.col((C, C, SLAB), (0, 0, -SLAB / 2))
    return M


def slab(n):
    """Structural slab seen from below (basements, plenums) and as roof deck."""
    M = Model(n)
    M.box((C, C, .20), (0, 0, -.20), 'Concrete', bevel=0)
    M.box((.30, C, .22), (-C / 2 + .15, 0, -.40), 'Concrete', bevel=.02)
    M.col((C, C, .2), (0, 0, -.2))
    return M


def ceiling(n, light=False, vent=False):
    M = Model(n)
    M.box((C, C, .03), (0, 0, CEIL + .015), 'Ceiling', bevel=0)
    if light:
        for sx in (-1, 1):
            for sy in (-1, 1):
                M.box((1.18, .58, .02), (sx * .9, sy * 1.2, CEIL - .004), 'EmitWhite', bevel=0)
                for a, b, s in ((0, .31, (1.26, .04, .03)), (0, -.31, (1.26, .04, .03)), (.61, 0, (.04, .60, .03)), (-.61, 0, (.04, .60, .03))):
                    M.box(s, (sx * .9 + a, sy * 1.2 + b, CEIL - .008), 'PaintWhite', bevel=.004, seg=1)
                for i in range(5):
                    M.box((.008, .57, .012), (sx * .9 - .45 + i * .225, sy * 1.2, CEIL - .018), 'PlasticWhite', bevel=0)
    if vent:
        M.box((.62, .62, .03), (0, 0, CEIL - .006), 'PaintWhite', bevel=.006)
        for i in range(4):
            r = .27 - i * .06
            for s in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                M.box((.02 if s[0] else r * 2, .02 if s[1] else r * 2, .02), (s[0] * r, s[1] * r, CEIL - .024), 'PaintWhite', rot=(18 * s[1], -18 * s[0], 0), bevel=.003, seg=1)
        M.cyl(.055, .05, (1.1, .4, CEIL - .02), 'PlasticWhite', n=20)
        M.cyl(.018, .06, (-1.1, -.6, CEIL - .03), 'Brass', n=12)
        M.cyl(.04, .006, (-1.1, -.6, CEIL - .055), 'Brass', n=12)
    return M


def ceiling_base(n):
    """Basement ceiling: concrete, beams, cable trays, pipes, caged lamps."""
    M = Model(n)
    M.box((C, C, .12), (0, 0, 3.95), 'ConcreteWall', bevel=0)
    for y in (-2, 0):
        M.box((C, .34, .34), (0, y + .17 if y else -C / 2 + .17, 3.74), 'ConcreteWall', bevel=.02)
    for k, (y, r, m) in enumerate(((1.25, .085, 'PaintRed'), (1.02, .06, 'MetalDark'), (.84, .05, 'Copper'))):
        M.cyl(r, C, (0, y, 3.52), m, rot=(0, 90, 0), n=18, bevel=0)
        for x in (-1.2, .8):
            M.cyl(r * 1.35, .07, (x, y, 3.52), 'Metal', rot=(0, 90, 0), n=18)
            M.box((.03, .03, .36), (x, y, 3.72), 'MetalDark', bevel=0)
    M.box((C, .34, .02), (0, -1.15, 3.48), 'Metal', bevel=0)
    for s in (-1, 1):
        M.box((C, .015, .09), (0, -1.15 + s * .17, 3.52), 'Metal', bevel=0)
    for i in range(5):
        M.cyl(.014, C, (0, -1.27 + i * .055, 3.505), 'Rubber' if i % 2 else 'PlasticRed', rot=(0, 90, 0), n=6, bevel=0)
    for x in (-1, 1):
        M.box((1.05, .20, .08), (x, .12, 3.50), 'PaintGrey', bevel=.015)
        M.box((.98, .13, .05), (x, .12, 3.45), 'EmitWhite', bevel=.01)
        for i in range(6):
            M.box((.012, .19, .012), (x - .45 + i * .18, .12, 3.42), 'MetalDark', bevel=0)
    return M


def roof(n):
    M = Model(n)
    M.box((C, C, .14), (0, 0, -.07), 'Concrete', bevel=0)
    M.box((C, .025, .012), (0, 0, .002), 'Rubber', bevel=0)
    M.box((.025, C, .012), (0, 0, .002), 'Rubber', bevel=0)
    M.col((C, C, .30), (0, 0, -.15))
    return M


def parapet(n, corner=False):
    M = Model(n)
    if corner:
        M.box((.36, .36, 1.12), (0, 0, .36), 'ExteriorWall', bevel=.012)
        M.box((.44, .44, .09), (0, 0, .96), 'MetalDark', bevel=.012)
        M.col((.4, .4, 1.3), (0, 0, .35))
    else:
        M.box((.26, C, 1.08), (0, 0, .34), 'ExteriorWall', bevel=0)
        M.box((.36, C, .08), (0, 0, .92), 'MetalDark', bevel=.012)
        M.box((.05, C, .05), (.17, 0, -.02), 'MetalDark', bevel=.01)
        M.col((.3, C, 1.3), (0, 0, .33))
    return M


# ------------------------------------------------------------------ interior walls
def wall_core(M, w, h, y, z, m='Plaster', t=.13):
    M.box((t, w, h), (0, y, z + h / 2), m, bevel=0)


def skirting(M, w, y=0, both=True):
    for s in ((1, -1) if both else (1,)):
        M.box((.018, w, .11), (s * .074, y, .055), 'WoodWhite', bevel=.006)


def wall_int(n):
    M = Model(n)
    wall_core(M, C, H - SLAB, 0, 0)
    skirting(M, C)
    M.col((.14, C, H - SLAB), (0, 0, (H - SLAB) / 2))
    return M


def door_opening(M, w=1.25, h=2.25, m='Plaster', t=.13):
    side = (C - w) / 2
    for s in (-1, 1):
        wall_core(M, side, H - SLAB, s * (w / 2 + side / 2), 0, m, t)
        M.col((t, side, H - SLAB), (0, s * (w / 2 + side / 2), (H - SLAB) / 2))
    wall_core(M, w, H - SLAB - h, 0, h, m, t)
    M.col((t, w, H - SLAB - h), (0, 0, h + (H - SLAB - h) / 2))


def wall_door(n):
    M = Model(n)
    door_opening(M)
    for s in (-1, 1):
        skirting(M, 1.30, s * 1.34)
    frame(M, 1.25, 2.25, t=.07, d=.18, m='MetalDark', sill=False)
    M.box((.02, .30, .12), (.10, 0, 2.52), 'SignGreen', bevel=.006)
    return M


def wall_glass(n, door=False):
    """Office partition: mullions, glazing with frosted band, solid header."""
    M = Model(n)
    top = 2.62
    wall_core(M, C, H - SLAB - top, 0, top)
    M.col((.12, C, H - SLAB - top), (0, 0, top + (H - SLAB - top) / 2))
    panes = 3
    pw = C / panes
    for i in range(panes + 1):
        M.box((.09, .055, top), (0, -C / 2 + i * pw, top / 2), 'MetalDark', bevel=.006)
    M.box((.09, C, .06), (0, 0, top - .03), 'MetalDark', bevel=.006)
    for i in range(panes):
        y = -C / 2 + (i + .5) * pw
        if door and i == 1:
            continue
        M.box((.09, pw, .09), (0, y, .045), 'MetalDark', bevel=.006)
        M.box((.014, pw - .05, top - .14), (0, y, top / 2 + .01), 'Glass', bevel=0)
        M.box((.017, pw - .05, .22), (0, y, 1.25), 'PlasticWhite', bevel=0)
        M.col((.08, pw, top), (0, y, top / 2))
    return M


def wall_base(n, door=False):
    """Basement wall: poured concrete, painted safety band, conduit."""
    M = Model(n)
    h = 4.05
    if door:
        door_opening(M, 1.5, 2.45, 'ConcreteWall', .30)
        frame(M, 1.5, 2.45, t=.12, d=.38, m='PaintYellow', sill=False)
        for s in (-1, 1):
            M.box((.31, 1.13, .16), (0, s * 1.435, 1.15), 'PaintTeal', bevel=0)
    else:
        wall_core(M, C, h, 0, 0, 'ConcreteWall', .30)
        M.box((.312, C, .16), (0, 0, 1.15), 'PaintTeal', bevel=0)
        for s in (-1, 1):
            for y in (-1.95, 1.95):
                M.box((.03, .10, h), (s * .16, y, h / 2), 'ConcreteWall', bevel=.008)
            M.cyl(.022, C, (s * .175, 0, 2.62), 'Metal', rot=(90, 0, 0), n=10, bevel=0)
            M.box((.05, .14, .20), (s * .175, .9, 2.62), 'PaintGrey', bevel=.01)
        M.col((.30, C, h), (0, 0, h / 2))
    return M


# ------------------------------------------------------------------ facade
def wall_ext(n, kind='win'):
    M = Model(n)
    h = H
    out = .10
    if kind == 'solid':
        M.box((.24, C, h), (0, 0, h / 2), 'ExteriorWall', bevel=0)
        for z in (.03, 1.47, 2.94):
            M.box((.02, C, .018), (.121, 0, z), 'MetalDark', bevel=0)
        M.box((.02, C, .11), (-.13, 0, .055), 'WoodWhite', bevel=.006)
        M.col((.26, C, h), (0, 0, h / 2))
    elif kind == 'win':
        sill, wh = .82, 2.05
        M.box((.24, C, sill), (0, 0, sill / 2), 'ExteriorWall', bevel=0)
        M.box((.24, C, h - sill - wh), (0, 0, sill + wh + (h - sill - wh) / 2), 'ExteriorWall', bevel=0)
        M.box((.34, C, .06), (.04, 0, sill + .01), 'MetalDark', bevel=.012)
        M.box((.36, C, .045), (-.08, 0, sill + .02), 'WoodWhite', bevel=.012)
        M.box((.30, C, .07), (.03, 0, sill + wh), 'MetalDark', bevel=.012)
        for i in range(4):
            y = -C / 2 + i * C / 3
            M.box((.13, .06, wh), (.04, y, sill + wh / 2), 'MetalDark', bevel=.008)
        M.box((.10, C, .045), (.04, 0, sill + wh * .70), 'MetalDark', bevel=.006)
        for i in range(3):
            y = -C / 2 + (i + .5) * C / 3
            M.box((.016, C / 3 - .05, wh - .05), (.04, y, sill + wh / 2), 'Glass', bevel=0)
        M.box((.02, C, .11), (-.13, 0, .055), 'WoodWhite', bevel=.006)
        # vertical blind stack and radiator
        for i in range(9):
            M.box((.05, .012, wh - .15), (-.10, -1.92 + i * .022, sill + wh / 2 + .02), 'FabricWhite', bevel=0)
        M.box((.03, C, .05), (-.10, 0, sill + wh - .02), 'PlasticWhite', bevel=.006)
        M.box((.10, 1.5, .52), (-.20, 0, .42), 'PaintWhite', bevel=.012)
        for i in range(14):
            M.box((.012, .06, .44), (-.256, -.68 + i * .105, .42), 'PaintWhite', bevel=.006, seg=1)
        for y in (-1.2, 0, 1.2):
            M.box((.02, .02, h - sill - wh), (.122, y, sill + wh + (h - sill - wh) / 2), 'MetalDark', bevel=0)
        M.col((.26, C, sill), (0, 0, sill / 2))
        M.col((.26, C, h - sill - wh), (0, 0, sill + wh + (h - sill - wh) / 2))
    elif kind == 'broken':
        sill, wh = .82, 2.05
        M.box((.24, C, sill), (0, 0, sill / 2), 'ExteriorWall', bevel=0)
        M.box((.24, C, h - sill - wh), (0, 0, sill + wh + (h - sill - wh) / 2), 'ExteriorWall', bevel=0)
        M.box((.34, C, .06), (.04, 0, sill + .01), 'MetalDark', bevel=.012)
        M.box((.30, C, .07), (.03, 0, sill + wh), 'MetalDark', bevel=.012)
        for i in (0, 3):
            M.box((.13, .06, wh), (.04, -C / 2 + i * C / 3, sill + wh / 2), 'MetalDark', bevel=.008)
        M.box((.13, .06, .8), (.10, -.72, sill + .36), 'MetalDark', rot=(14, 12, 0), bevel=.008)
        r = random.Random(5)
        for i in range(26):                                   # shards left in the frame
            y = r.uniform(-1.95, 1.95)
            top = r.random() < .5
            s = r.uniform(.12, .42)
            z = sill + .03 if not top else sill + wh - .03
            k = -1 if top else 1
            w = r.uniform(.08, .24)
            M.prism([(y - w, z), (y + w, z), (y + r.uniform(-w, w), z + k * s)], .012, (.04, 0, 0), 'Glass', axis='x', bevel=0)
        M.col((.26, C, sill), (0, 0, sill / 2))
        M.col((.26, C, h - sill - wh), (0, 0, sill + wh + (h - sill - wh) / 2))
    elif kind == 'entry':
        w, dh = 2.7, 2.7
        side = (C - w) / 2
        for s in (-1, 1):
            M.box((.24, side, h), (0, s * (w / 2 + side / 2), h / 2), 'ExteriorWall', bevel=0)
            M.col((.26, side, h), (0, s * (w / 2 + side / 2), h / 2))
        M.box((.24, w, h - dh), (0, 0, dh + (h - dh) / 2), 'ExteriorWall', bevel=0)
        M.col((.26, w, h - dh), (0, 0, dh + (h - dh) / 2))
        frame(M, w, dh, t=.11, d=.32, m='MetalDark', sill=False)
        M.box((1.7, C + .3, .16), (.92, 0, 3.12), 'MetalDark', bevel=.02)
        M.box((1.6, C + .1, .02), (.92, 0, 3.03), 'EmitWarm', bevel=0)
        for s in (-1, 1):
            M.tube([(1.55, s * 1.8, 3.2), (.13, s * 1.8, 4.1)], .022, 'Metal', n=8)
    elif kind == 'garage':
        w, dh = 3.5, 3.4
        side = (C - w) / 2
        for s in (-1, 1):
            M.box((.24, side, h), (0, s * (w / 2 + side / 2), h / 2), 'ExteriorWall', bevel=0)
            M.col((.26, side, h), (0, s * (w / 2 + side / 2), h / 2))
        M.box((.24, w, h - dh), (0, 0, dh + (h - dh) / 2), 'ExteriorWall', bevel=0)
        M.col((.26, w, h - dh), (0, 0, dh + (h - dh) / 2))
        frame(M, w, dh, t=.12, d=.34, m='PaintYellow', sill=False)
    return M


def pillar(n):
    M = Model(n)
    M.box((.42, .42, H), (0, 0, H / 2), 'ExteriorWall', bevel=.02)
    M.box((.50, .50, .30), (0, 0, .15), 'ConcreteDark', bevel=.02)
    M.col((.42, .42, H), (0, 0, H / 2))
    return M


def column(n):
    M = Model(n)
    M.box((.46, .46, H - SLAB), (0, 0, (H - SLAB) / 2), 'Plaster', bevel=.025)
    M.box((.52, .52, .14), (0, 0, .07), 'MetalDark', bevel=.01)
    M.col((.46, .46, H - SLAB), (0, 0, (H - SLAB) / 2))
    return M


# ------------------------------------------------------------------ doors (separate leaves so they can break)
def door_leaf(n, kind='office'):
    M = Model(n)
    if kind == 'entry':                                    # one leaf, 1.35 x 2.7, pivot bottom centre
        w, h = 1.33, 2.68
        for s in (-1, 1):
            M.box((.06, .10, h), (0, s * (w / 2 - .05), h / 2), 'MetalDark', bevel=.008)
        for z, t in ((.12, .24), (h - .06, .12), (1.05, .09)):
            M.box((.06, w, t), (0, 0, z), 'MetalDark', bevel=.008)
        M.box((.016, w - .16, h - .3), (0, 0, h / 2 + .05), 'Glass', bevel=0)
        for s in (-1, 1):
            M.tube([(s * .035, .44, .75), (s * .09, .44, .75), (s * .09, .44, 1.65), (s * .035, .44, 1.65)], .016, 'Chrome', n=10, smooth_path=3)
        M.col((.10, w, h), (0, 0, h / 2))
    elif kind == 'garage':
        w, h = 3.46, 3.38
        for i in range(6):
            M.box((.07, w, h / 6 - .015), (0, 0, (i + .5) * h / 6), 'PaintGrey', bevel=.014)
            for k in range(4):
                M.box((.02, .62, .04), (.04, -1.25 + k * .84, (i + .5) * h / 6), 'PaintGrey', bevel=.008)
        M.box((.09, w, .10), (0, 0, .05), 'Rubber', bevel=.01)
        for i in range(8):
            M.box((.075, .24, .13), (.002, -1.55 + i * .44, .32), 'PaintYellow' if i % 2 else 'PaintBlack', rot=(28, 0, 0), bevel=0)
        M.col((.12, w, h), (0, 0, h / 2))
    elif kind == 'blast':
        w, h = 1.5, 2.45
        M.box((.16, w, h), (0, 0, h / 2), 'PaintGrey', bevel=.02)
        for z in (.45, 1.22, 2.0):
            M.box((.20, w - .16, .14), (0, 0, z), 'MetalDark', bevel=.015)
        for s in (-1, 1):
            M.torus(.17, .022, (s * .15, 0, 1.22), 'PaintRed', rot=(0, 90, 0), n=28)
            for a in range(3):
                M.box((.02, .32, .024), (s * .15, 0, 1.22), 'PaintRed', rot=(a * 60, 0, 0), bevel=.004)
            for z in (.45, 2.0):
                for y in (-.55, 0, .55):
                    M.cyl(.026, .03, (s * .11, y, z), 'Metal', rot=(0, 90, 0), n=6, bevel=.003, smooth=False)
        M.col((.18, w, h), (0, 0, h / 2))
    else:
        w, h = 1.23, 2.23
        M.box((.045, w, h), (0, 0, h / 2), 'Wood', bevel=.004)
        M.box((.05, .16, .85), (0, .32, 1.45), 'Glass', bevel=0)
        for s in (-1, 1):
            frame(M, .16, .85, y=.32, z=1.025, t=.02, d=.012, m='MetalDark', x=s * .026)
            M.box((.004, w, .22), (s * .0245, 0, .12), 'Metal', bevel=0)
            M.box((.01, .05, .16), (s * .027, -.52, 1.03), 'Chrome', bevel=.004)
            M.tube([(s * .03, -.52, 1.05), (s * .07, -.52, 1.05), (s * .07, -.40, 1.05)], .009, 'Chrome', n=8, smooth_path=3)
        M.col((.06, w, h), (0, 0, h / 2))
    return M


def barricade(n):
    """Boards nailed over a window or doorway."""
    M = Model(n)
    r = random.Random(3)
    for i in range(6):
        z = .75 + i * .40
        M.box((.04, 3.9 + r.uniform(-.2, .15), .24), (.18 + .02 * (i % 2), r.uniform(-.06, .06), z), 'WoodPlanks', rot=(r.uniform(-4, 4), 0, 0), bevel=.006)
    for s in (-1, 1):
        M.box((.05, .16, 2.6), (.24, s * 1.2, 1.75), 'WoodPlanks', rot=(s * 5, 0, 0), bevel=.006)
        for i in range(6):
            M.cyl(.012, .02, (.275, s * 1.2, .75 + i * .40), 'MetalDark', rot=(0, 90, 0), n=8)
    M.col((.12, 3.9, 2.6), (.2, 0, 1.75))
    return M


# ------------------------------------------------------------------ stairs + elevator (fills 2 x 1 cells: x -4..4, y -2..2)
def stair_band(n):
    """Edge of the floor around the stairwell: the walls below end under the slab, and this closes what is left open."""
    M = Model(n)
    for y in (-2, 2):
        M.box((8.30, .30, .37), (0, y, -.190), 'Concrete', bevel=.010)
    for x in (-4, 4):
        M.box((.30, 3.72, .37), (x, 0, -.190), 'Concrete', bevel=.010)
    return M


def stairs(n, base=False):
    """Switchback stairs, one storey. Entry landing at x>2.2. Elevator shaft is separate."""
    M = Model(n)
    steps, run = 12, .315
    rise = H / (2 * steps)
    x0 = 1.95
    for flight in range(2):
        y = (-1.0, 1.0)[flight]
        for i in range(steps):
            z = (i + 1) * rise + flight * H / 2
            x = x0 - (i + .5) * run if flight == 0 else x0 - steps * run + (i + .5) * run
            M.box((run + .025, 1.62, .045), (x, y, z - .022), 'Tile' if not base else 'MetalPlate', bevel=.006)
            M.box((.02, 1.60, rise), (x + (run / 2 if flight == 0 else -run / 2), y, z - rise / 2), 'Concrete', bevel=0)
            M.box((.03, 1.62, .012), (x + (run / 2 - .01 if flight == 0 else -run / 2 + .01), y, z + .003), 'PaintYellow' if base else 'Rubber', bevel=0)
        L = math.hypot(steps * run, H / 2)
        a = math.degrees(math.atan2(H / 2, steps * run))
        sg = 1 if flight == 0 else -1
        cx, cz = x0 - steps * run / 2, H / 4 + flight * H / 2 - .13
        M.box((L, 1.55, .16), (cx, y, cz - .05), 'Concrete', rot=(0, sg * a, 0), bevel=.01)
        for s in (-1, 1):
            yy = y + s * .82
            M.box((L + .1, .05, .30), (cx, yy, cz + .10), 'MetalDark', rot=(0, sg * a, 0), bevel=.008)
        # handrail + balusters on the open side
        yy = y + (.80 if flight == 0 else -.80)
        M.box((L + .1, .05, .06), (cx, yy, cz + 1.14), 'Wood', rot=(0, sg * a, 0), bevel=.018)
        for i in range(0, steps, 1):
            x = x0 - (i + .5) * run if flight == 0 else x0 - steps * run + (i + .5) * run
            z = (i + 1) * rise + flight * H / 2
            M.cyl(.011, .98, (x, yy, z + .47), 'MetalDark', n=8, bevel=0)
        M.col((L, 1.64, .12), (cx, y, H / 4 + flight * H / 2 + .02), (0, sg * a, 0))
        M.col((L, .06, 1.0), (cx, yy, H / 4 + flight * H / 2 + .55), (0, sg * a, 0))
    lx = x0 - steps * run
    M.box((abs(-4 - lx), 3.7, .20), ((-4 + lx) / 2, 0, H / 2 - .10), 'Concrete', bevel=0)
    M.box((abs(-4 - lx), 3.66, .02), ((-4 + lx) / 2, 0, H / 2 + .005), 'Tile' if not base else 'MetalPlate', bevel=0)
    M.col((abs(-4 - lx), 3.8, .2), ((-4 + lx) / 2, 0, H / 2 - .10))
    # upper floor edge the second flight lands on
    M.box((4 - x0, 3.96, .10), ((4 + x0) / 2, 0, H - .05), 'Carpet' if not base else 'Concrete', bevel=0)
    M.col((4 - x0, 3.96, .30), ((4 + x0) / 2, 0, H - .15))
    return M


def stairs_rail(n):
    """Railing around the opening on the topmost landing only: anywhere else the next flight starts here."""
    M = Model(n)
    x0 = 1.95
    M.box((.05, 1.75, .06), (x0 + .03, -1.0, H + 1.02), 'Wood', bevel=.018)
    for i in range(6):
        M.cyl(.011, 1.0, (x0 + .03, -1.75 + i * .30, H + .50), 'MetalDark', n=8, bevel=0)
    M.col((.08, 1.75, 1.0), (x0 + .03, -1.0, H + .5))
    return M


def elevator_front(n):
    """Shaft front with frame and call panel; leaves are separate."""
    M = Model(n)
    w, h = 1.5, 2.3
    side = (C - w) / 2
    for s in (-1, 1):
        M.box((.24, side, H - SLAB), (0, s * (w / 2 + side / 2), (H - SLAB) / 2), 'Tile', bevel=0)
        M.col((.24, side, H - SLAB), (0, s * (w / 2 + side / 2), (H - SLAB) / 2))
    M.box((.24, w, H - SLAB - h), (0, 0, h + (H - SLAB - h) / 2), 'Tile', bevel=0)
    M.col((.24, w, H - SLAB - h), (0, 0, h + (H - SLAB - h) / 2))
    frame(M, w, h, t=.10, d=.30, m='Metal', sill=False)
    M.box((.03, .16, .30), (.13, 1.02, 1.2), 'Metal', bevel=.01)
    for z in (1.14, 1.26):
        M.cyl(.026, .02, (.15, 1.02, z), 'EmitWarm', rot=(0, 90, 0), n=16)
    M.box((.03, .5, .16), (.14, 0, 2.62), 'PaintBlack', bevel=.01)
    M.box((.01, .40, .10), (.158, 0, 2.62), 'EmitOrange', bevel=0)
    return M


def elevator_cab(n):
    M = Model(n)
    w, d, h = 1.9, 1.9, 2.45
    M.box((d, w, .10), (0, 0, -.05), 'Tile', bevel=0)
    M.box((d, w, .08), (0, 0, h + .04), 'Metal', bevel=0)
    M.box((1.3, 1.3, .02), (0, 0, h - .01), 'EmitWhite', bevel=0)
    M.box((.06, w, h), (-d / 2 + .03, 0, h / 2), 'Metal', bevel=0)
    for s in (-1, 1):
        M.box((d, .06, h), (0, s * (w / 2 - .03), h / 2), 'Metal', bevel=0)
        M.tube([(-.75, s * .86, .95), (.6, s * .86, .95)], .018, 'Chrome', n=10)
        for i in range(3):
            M.box((.56, .012, 2.0), (-.60 + i * .60, s * .885, 1.2), 'WoodDark', bevel=.004)
    M.box((.02, .26, .70), (.80, .885, 1.25), 'MetalDark', rot=(0, 0, 90), bevel=.006)
    for i in range(10):
        M.cyl(.02, .012, (.74 + (i % 2) * .10, .872, 1.02 + (i // 2) * .11), 'EmitWarm', rot=(90, 0, 0), n=14)
    M.col((d, w, .12), (0, 0, -.06))
    M.col((.08, w, h), (-d / 2, 0, h / 2))
    M.col((d, .08, h), (0, w / 2, h / 2))
    M.col((d, .08, h), (0, -w / 2, h / 2))
    M.col((d, w, .1), (0, 0, h + .05))
    return M


def elevator_leaf(n):
    M = Model(n)
    M.box((.05, .76, 2.29), (0, 0, 1.145), 'Metal', bevel=.006)
    M.box((.012, .60, 2.0), (.028, 0, 1.15), 'Chrome', bevel=.004)
    M.col((.06, .76, 2.29), (0, 0, 1.145))
    return M


def shaft_wall(n):
    M = Model(n)
    M.box((.20, C, H), (0, 0, H / 2), 'ConcreteDark', bevel=0)
    M.box((.06, .10, H), (.13, .85, H / 2), 'Metal', bevel=0)
    M.box((.06, .10, H), (.13, -.85, H / 2), 'Metal', bevel=0)
    M.col((.2, C, H), (0, 0, H / 2))
    return M


def stair_house(n):
    """Rooftop hut above the stairwell: 2 x 1 cells, open door towards +X."""
    M = Model(n)
    h = 2.9
    M.box((.22, 4.0, h), (-3.89, 0, h / 2), 'ExteriorWall', bevel=.01)
    for s in (-1, 1):
        M.box((8.0, .22, h), (0, s * 1.89, h / 2), 'ExteriorWall', bevel=.01)
        M.box((.22, 1.10, h), (3.89, s * 1.34, h / 2), 'ExteriorWall', bevel=.01)
        M.col((8.0, .22, h), (0, s * 1.89, h / 2))
        M.col((.22, 1.10, h), (3.89, s * 1.34, h / 2))
    M.box((.22, 1.6, h - 2.3), (3.89, 0, 2.3 + (h - 2.3) / 2), 'ExteriorWall', bevel=.01)
    with M.at((3.89, 0, 0)):
        frame(M, 1.58, 2.3, t=.08, d=.30, m='MetalDark', sill=False)
    M.box((8.3, 4.3, .18), (0, 0, h + .09), 'MetalDark', bevel=.02)
    M.box((.30, .22, .14), (4.06, 0, 2.62), 'EmitWarm', bevel=.02)
    M.box((1.3, .9, .6), (-2.2, .3, h + .48), 'Metal', bevel=.03)
    for i in range(7):
        M.box((1.1, .02, .04), (-2.2, .78, h + .28 + i * .07), 'MetalDark', bevel=0)
    M.cyl(.16, .8, (1.9, -1.0, h + .55), 'Metal', n=20)
    M.cyl(.24, .10, (1.9, -1.0, h + 1.0), 'Metal', n=20)
    M.col((.22, 4.0, h), (-3.89, 0, h / 2))
    M.col((.22, 1.6, h - 2.3), (3.89, 0, 2.3 + (h - 2.3) / 2))
    M.col((8.3, 4.3, .18), (0, 0, h + .09))
    return M


def plaza(n):
    """Forecourt paving slab, 4 x 4 m with kerb joint."""
    M = Model(n)
    for x in (-1, 1):
        for y in (-1, 1):
            M.box((1.985, 1.985, .12), (x, y, -.055), 'Concrete', bevel=.008)
    M.col((C, C, .12), (0, 0, -.055))
    return M


def sign(n):
    """Big logo over the entrance."""
    M = Model(n)
    M.box((.10, 9.6, 1.35), (0, 0, 0), 'PaintNavy', bevel=.02)
    M.text('TROLLGE CIVILIZATION', .62, (.07, 0, .16), 'EmitWhite', depth=.02)
    M.text('LAST OFFICE OF HUMANITY', .26, (.07, 0, -.38), 'EmitWarm', depth=.012)
    return M


JOBS = {
    'SM_Bld_Floor': floor, 'SM_Bld_Slab': slab, 'SM_Bld_Ceiling': lambda n: ceiling(n, vent=True), 'SM_Bld_CeilingLight': lambda n: ceiling(n, light=True), 'SM_Bld_CeilingBase': ceiling_base, 'SM_Bld_Roof': roof,
    'SM_Bld_Parapet': parapet, 'SM_Bld_ParapetCorner': lambda n: parapet(n, True), 'SM_Bld_WallInt': wall_int, 'SM_Bld_WallDoor': wall_door, 'SM_Bld_WallGlass': wall_glass, 'SM_Bld_WallGlassDoor': lambda n: wall_glass(n, True),
    'SM_Bld_StairBand': stair_band, 'SM_Bld_WallBase': wall_base, 'SM_Bld_WallBaseDoor': lambda n: wall_base(n, True), 'SM_Bld_ExtWin': wall_ext, 'SM_Bld_ExtBroken': lambda n: wall_ext(n, 'broken'), 'SM_Bld_ExtSolid': lambda n: wall_ext(n, 'solid'),
    'SM_Bld_ExtEntry': lambda n: wall_ext(n, 'entry'), 'SM_Bld_ExtGarage': lambda n: wall_ext(n, 'garage'), 'SM_Bld_Pillar': pillar, 'SM_Bld_Column': column, 'SM_Bld_DoorOffice': door_leaf, 'SM_Bld_DoorEntry': lambda n: door_leaf(n, 'entry'),
    'SM_Bld_DoorGarage': lambda n: door_leaf(n, 'garage'), 'SM_Bld_DoorBlast': lambda n: door_leaf(n, 'blast'), 'SM_Bld_Barricade': barricade, 'SM_Bld_Stairs': stairs, 'SM_Bld_StairsBase': lambda n: stairs(n, True), 'SM_Bld_StairsRail': stairs_rail, 'SM_Bld_ElevatorFront': elevator_front,
    'SM_Bld_ElevatorCab': elevator_cab, 'SM_Bld_ElevatorLeaf': elevator_leaf, 'SM_Bld_ShaftWall': shaft_wall, 'SM_Bld_StairHouse': stair_house, 'SM_Bld_Plaza': plaza, 'SM_Bld_Sign': sign,
}

if __name__ == '__main__':
    argv = sys.argv[sys.argv.index('--') + 1:] if '--' in sys.argv else []
    flt = [a for a in argv if not a.startswith('--')]
    shots = []
    for n, fn in JOBS.items():
        if flt and not any(f in n for f in flt):
            continue
        reset()
        M = fn(n)
        ob = finish(M, ao_dist=.5, ao_samples=14)
        save_asset(ob, CAT, 'box' if n != 'SM_Bld_Sign' else 'none', model=M)
        print('BUILT', n, 'tris', tris(ob), 'dims', [round(d, 2) for d in ob.dimensions], 'cols', len(M.cols), flush=True)
        if '--preview' in argv:
            p = os.path.join(RENDERS, 'tmp', n + '.png')
            shoot(p, ob, (1, -.75, .38) if 'Ceil' not in n and 'Slab' not in n else (1, -.75, -.6), (400, 400), 1.05, 10, ground='Ceil' not in n and 'Slab' not in n)
            shots.append(p)
    if shots:
        contact(shots, os.path.join(RENDERS, 'building_sheet.png'), cols=7, size=300)
