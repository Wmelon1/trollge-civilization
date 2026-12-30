"""The Soldier Lab: the glass front, the console, the machines around the pedestal, and everything the upgrades put on a body.

Room pieces: origin on the floor, +X points from the watchers into the chamber, +Y is left. Numbers that the game has to know
(button grid, screens) are repeated in TCLab.h.
Body parts: modelled in place on the male base body (origin between the feet, facing -Y); TCLab.cpp hangs each one on a bone.
Wings are the exception: their origin is the joint they flap around.
Run: blender -b --python build_lab.py -- [filter] [--preview]     or live in an open Blender: see live()."""
import sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from tclib import *
import tclib

CAT = 'Lab'
J = {}
PALETTE.setdefault('ConcreteWall', (.50, .49, .46, 0, .85))
PALETTE.setdefault('LabPanel', (.012, .015, .018, 0, .42))
D, G, W = 'MetalDark', 'PaintGrey', 'PaintWhite'

# ---- the console: a slope of TILT degrees; 10 x 4 buttons, spacing PU x PV metres
TILT, PC, PU, PV = 24.0, (-.0615, 1.0952), .415, .205


def job(name, col='none', precision=None):
    def deco(fn):
        J['SM_Lab_' + name] = (fn, col, precision)
        return fn
    return deco


def bolts_on(M, xs, ys, z, r=.010, m='Metal'):
    for x in xs:
        for y in ys:
            M.cyl(r, .010, (x, y, z), m, n=6, bevel=.002, seg=1, smooth=False)


def hazard_x(M, y0, y1, z, x, h, n, face=-1):
    """Yellow and black bars on a wall that faces -X (face -1) or +X."""
    w = (y1 - y0) / n
    for i in range(n):
        M.box((.006, abs(w) * .98, h), (x, y0 + (i + .5) * w, z), 'PaintYellow' if i % 2 else 'PaintBlack', bevel=0)


# ================================================================== the room
@job('Window', 'ucx')
def window(M):
    """Twelve metres of wall between the watchers and the chamber: one huge pane, two smaller ones, a door opening on the right."""
    y1, y0, sill, head, top = 5.83, -3.86, .56, 3.05, 3.90
    mid, wid = (y0 + y1) / 2, y1 - y0
    for s in (-1, 1):                                                 # plinth and lintel, clad with steel plates on both sides
        for z, h in ((sill / 2 + .02, sill - .08), ((head + top) / 2 + .02, top - head - .10)):
            n = 9
            for i in range(n):
                y = y0 + (i + .5) * wid / n
                M.box((.030, wid / n - .014, h), (s * .128, y, z), W if z < 1 else G, bevel=.008)
                for dy in (-1, 1):
                    for dz in (-1, 1):
                        M.cyl(.009, .010, (s * .146, y + dy * (wid / n / 2 - .06), z + dz * (h / 2 - .05)), 'Metal', rot=(0, 90, 0), n=6, bevel=.002, seg=1, smooth=False)
        M.box((.036, wid, .06), (s * .130, mid, .03), D, bevel=.006)
        M.box((.012, wid, .030), (s * .148, mid, sill - .055), 'EmitCyan', bevel=0)
    M.box((.236, wid, sill), (0, mid, sill / 2), 'ConcreteWall', bevel=0)
    M.box((.236, 11.66, top - head), (0, 0, (head + top) / 2), 'ConcreteWall', bevel=0)
    # the frame of the glass
    for z in (sill + .045, head - .045):
        M.box((.30, wid, .09), (0, mid, z), D, bevel=.014, seg=3)
        for s in (-1, 1):
            M.box((.016, wid - .02, .018), (s * .152, mid, z), 'Chrome', bevel=.004)
    for y, w in ((5.76, .14), (2.86, .11), (-2.86, .11), (-3.78, .16)):
        M.box((.30, w, head - sill), (0, y, (head + sill) / 2), D, bevel=.014, seg=3)
        for s in (-1, 1):
            for k in range(5):
                M.cyl(.012, .012, (s * .156, y, sill + .22 + k * .49), 'Chrome', rot=(0, 90, 0), n=8, bevel=.003, seg=1)
    for a, b in ((5.69, 2.915), (2.805, -2.805), (-2.915, -3.70)):
        z0, z1 = sill + .09, head - .09
        M.box((.046, a - b, z1 - z0), (0, (a + b) / 2, (z0 + z1) / 2), 'Glass', bevel=0)
        for s in (-1, 1):                                             # rubber seal all round
            for z in (z0 + .009, z1 - .009):
                M.box((.020, a - b, .018), (s * .030, (a + b) / 2, z), 'Rubber', bevel=.003)
            for y in (a - .009, b + .009):
                M.box((.020, .018, z1 - z0), (s * .030, y, (z0 + z1) / 2), 'Rubber', bevel=.003)
    # the door: opening from -4.04 to -5.72
    dy, dw, dh = -4.88, 1.68, 2.62
    M.box((.236, .10, dh), (0, -3.93, dh / 2), 'ConcreteWall', bevel=0)
    M.box((.236, .11, dh), (0, -5.775, dh / 2), 'ConcreteWall', bevel=0)
    M.box((.236, 1.97, head - dh + .02), (0, -4.845, (head + dh) / 2), 'ConcreteWall', bevel=0)
    for s in (-1, 1):
        M.box((.40, .10, dh + .10), (0, dy + s * (dw / 2 + .02), (dh + .10) / 2), 'PaintYellow', bevel=.014)
        hazard_x(M, dy + s * (dw / 2 + .02) - .05, dy + s * (dw / 2 + .02) + .05, .80, -.203, 1.2, 1)
        for k in range(6):
            M.box((.008, .10, .085), (-.203, dy + s * (dw / 2 + .02), .28 + k * .20), 'PaintBlack', rot=(24, 0, 0), bevel=0)
    M.box((.40, dw + .24, .13), (0, dy, dh + .065), 'PaintYellow', bevel=.014)
    M.box((.030, .54, .10), (-.205, dy, dh + .27), 'PaintBlack', bevel=.010)
    M.text('TEST CHAMBER', .062, (-.222, dy, dh + .27), 'EmitGreen', (90, 0, -90), .003)
    for s in (-1, 1):
        M.sphere(.045, (-.17, dy + s * .52, dh + .27), 'EmitOrange', n=16, scale=(.8, 1, 1))
        M.cyl(.055, .03, (-.150, dy + s * .52, dh + .27), D, rot=(0, 90, 0), n=20)
    M.box((.10, 3.62, .11), (.205, -4.05, dh + .09), 'Metal', bevel=.010)          # rail of the sliding door, on the chamber side
    M.box((.05, 3.60, .05), (.225, -4.05, dh + .02), D, bevel=.006)
    M.box((.05, .13, .22), (-.150, -3.93, 1.18), D, bevel=.012)                    # card reader
    M.box((.006, .08, .06), (-.178, -3.93, 1.23), 'EmitCyan', bevel=0)
    # the sign above the window
    M.box((.030, 3.1, .34), (-.165, 1.0, 3.47), 'PaintBlack', bevel=.014)
    M.text('SOLDIER LAB', .235, (-.184, 1.0, 3.475), 'EmitCyan', (90, 0, -90), .004)
    for s in (-1, 1):
        M.box((.012, .05, .24), (-.183, 1.0 + s * 1.42, 3.47), 'EmitOrange', bevel=0)
        M.box((.020, wid - .3, .035), (s * .160, mid, head + .03), 'EmitWhite', bevel=0)
    M.col((.26, wid + .12, top), (0, mid - .06, top / 2))
    M.col((.26, .12, top), (0, -5.79, top / 2))
    M.col((.26, 1.9, top - dh), (0, -4.88, (top + dh) / 2))


@job('Door', 'box')
def door(M):
    """Sliding leaf of glass and steel, parked in front of the wall on the chamber side. Origin: middle of the opening."""
    w, h, x = 1.80, 2.62, .225
    for s in (-1, 1):
        M.box((.070, .13, h), (x, s * (w / 2 - .065), h / 2), 'Metal', bevel=.012)
    for z, t in ((.13, .26), (h - .08, .16), (1.12, .12)):
        M.box((.070, w - .20, t), (x, 0, z), 'Metal', bevel=.012)
    M.box((.026, w - .24, h - .36), (x, 0, h / 2 + .04), 'Glass', bevel=0)
    for s in (-1, 1):
        M.box((.012, w - .5, .10), (x + s * .036, 0, 1.12), 'PaintYellow', bevel=0)
        for i in range(7):
            M.box((.004, .075, .13), (x + s * .043, -.52 + i * .173, 1.12), 'PaintBlack', rot=(s * 30, 0, 0), bevel=0)
        M.box((.045, .045, .46), (x + s * .062, .72, 1.12), 'Chrome', bevel=.014)
        M.cyl(.055, .09, (x, s * .55, h + .03), D, rot=(0, 90, 0), n=20)


@job('Console', 'ucx')
def console(M):
    """The desk of forty buttons. The caps themselves are placed by the game, so that they can sink in and glow."""
    a = math.radians(TILT)
    ca, sa = math.cos(a), math.sin(a)
    px, pz = PC
    w, L = 4.52, .96
    fx, fz = px - ca * L / 2, pz - sa * L / 2
    bx, bz = px + ca * L / 2, pz + sa * L / 2
    prof = [(-.30, .06), (.44, .06), (.46, bz - .02), (bx, bz - .012), (fx, fz - .012), (fx - .035, fz - .07), (fx - .01, fz - .13), (-.30, .66)]
    M.prism(prof, w - .16, (0, 0, 0), W, bevel=.012, seg=3)
    M.box((.66, w - .30, .07), (.07, 0, .035), D, bevel=.008)
    for s in (-1, 1):                                                 # heavy end pieces
        q = [(-.36, 0), (.50, 0), (.51, bz + .05), (bx - .02, bz + .055), (fx - .03, fz + .045), (fx - .075, fz - .03), (fx - .05, fz - .16), (-.36, .62)]
        M.prism(q, .085, (0, s * (w / 2 - .0425), 0), D, bevel=.016, seg=3)
        M.box((.40, .010, .05), (.06, s * (w / 2 + .003), .40), 'EmitCyan', bevel=0)
        for i in range(5):
            M.box((.34, .012, .022), (.06, s * (w / 2 + .003), .58 + i * .048), 'Gunmetal', bevel=.003)
    # the sloping panel
    with M.at((px, 0, pz), (0, -TILT, 0)):
        M.box((L - .02, w - .19, .012), (0, 0, -.004), 'LabPanel', bevel=0)
        for s in (-1, 1):
            M.box((.020, w - .17, .020), (s * (L / 2 - .010), 0, .004), 'Chrome', bevel=.006)
            M.box((L - .02, .020, .020), (0, s * (w / 2 - .095), .004), 'Chrome', bevel=.006)
        for c in range(10):
            for r in range(4):
                u, v = (1.5 - r) * PV + .030, (4.5 - c) * PU
                with M.at((u, v, 0)):                                 # bezel: a frame with a well for the cap
                    for s in (-1, 1):
                        M.box((.010, .104, .014), (s * .041, 0, .008), 'Gunmetal', bevel=.004)
                        M.box((.074, .010, .014), (0, s * .047, .008), 'Gunmetal', bevel=.004)
        for s in (-1, 1):                                             # wells of the two big buttons
            M.torus(.082, .012, (.03, s * 2.075, .008), 'Gunmetal', n=36, k=10)
            M.torus(.100, .005, (.03, s * 2.075, .003), 'PaintYellow', n=36, k=8)
            for k in range(3):
                M.cyl(.012, .012, (-.24, s * (2.03 + k * .045), .006), ('EmitGreen', 'EmitOrange', 'EmitRed')[k], n=14)
            M.cyl(.030, .018, (-.36, s * 2.075, .010), 'Chrome', n=20)
            M.box((.012, .050, .010), (-.36, s * 2.075, .022), D, bevel=.003)
    # back edge: a light bar and cables that run into the floor
    M.box((.05, w - .24, .04), (bx + .035, 0, bz + .018), D, bevel=.010)
    M.box((.012, w - .34, .016), (bx + .010, 0, bz + .040), 'EmitCyan', bevel=0)
    M.box((.022, w - .5, .024), (fx - .050, 0, fz - .055), 'EmitCyan', bevel=.004)
    M.tube([(fx - .03, -w / 2 + .12, fz - .10), (fx - .09, -w / 2 + .13, fz - .092), (fx - .12, -w / 2 + .19, fz - .09), (fx - .12, -w / 2 + .30, fz - .09), (fx - .12, w / 2 - .30, fz - .09), (fx - .12, w / 2 - .19, fz - .09), (fx - .09, w / 2 - .13, fz - .092), (fx - .03, w / 2 - .12, fz - .10)], .016, 'Chrome', n=12)
    for k in range(7):                                                # doors of the cabinet
        y = -1.86 + k * .62
        M.box((.014, .57, .50), (-.306, y, .36), G, bevel=.008)
        M.box((.020, .10, .016), (-.318, y, .56), 'Chrome', bevel=.004)
        for i in range(4):
            M.box((.018, .40, .012), (-.314, y, .18 + i * .035), D, bevel=.002, seg=1)
    for k in range(6):
        y = -1.5 + k * .6
        M.tube([(.44, y, .72), (.56, y, .60), (.55, y + .05, .20), (.62, y + .06, .02)], .024 + .004 * (k % 3), ('Rubber', 'PlasticRed', 'Rubber', 'PlasticBlue')[k % 4], n=10, smooth_path=5)
    for k, s in enumerate((-1.2, 0, 1.2)):
        M.label((0, 13, 3)[k], .17, .17, (-.318, s + .31, .80), (0, 0, 180))
    M.col((.80, w, .80), (.08, 0, .40))
    M.col((.62, w, .52), (.16, 0, .80))
    M.col((L, w, .08), (px, 0, pz - .035), (0, -TILT, 0))


@job('Button', 'none')
def button(M):
    """One cap. Origin: on the panel, lights up all over."""
    M.box((.066, .082, .030), (0, 0, .013), 'EmitWhite', bevel=.010, seg=3, taper=(.93, .94))


@job('BigButton', 'none')
def big_button(M):
    M.cyl(.066, .030, (0, 0, .014), 'EmitWhite', n=36, bevel=.010, seg=3)
    M.torus(.048, .004, (0, 0, .029), 'Chrome', n=36, k=8)


@job('Display', 'ucx')
def display(M):
    """A screen on a stand, facing -X. The picture is drawn by the game in front of the dark glass."""
    w, h, z = 1.56, 1.00, 1.70
    M.cyl(.36, .05, (0, 0, .025), D, n=36, bevel=.012)
    M.cyl(.30, .03, (0, 0, .062), 'Metal', n=36, bevel=.008)
    M.cyl(.055, z - .4, (.02, 0, (z - .4) / 2 + .06), 'Metal', n=20)
    M.box((.16, .20, .22), (.02, 0, z - .50), D, bevel=.02)
    for s in (-1, 1):
        M.tube([(.02, s * .06, z - .46), (.05, s * .28, z - .30), (.05, s * .34, z - .05)], .024, 'Metal', n=10, smooth_path=5)
        M.tube([(.10, s * .02, z - .2), (.14, s * .03, .9), (.10, s * .05, .12)], .014, 'Rubber', n=8, smooth_path=5)
    M.box((.085, w + .12, h + .12), (.045, 0, z), G, bevel=.026, seg=3)
    M.box((.030, w + .06, h + .06), (-.006, 0, z), 'PaintBlack', bevel=.012)
    M.box((.004, w, h), (-.0225, 0, z), 'GlassDark', bevel=0)
    for s in (-1, 1):
        M.box((.020, .020, h * .8), (-.012, s * (w / 2 + .046), z), 'EmitCyan', bevel=.004)
    for i in range(8):
        M.box((.012, w * .7, .020), (.090, 0, z - .30 + i * .075), D, bevel=.003)
    M.col((.72, .72, 1.1), (0, 0, .55))
    M.col((.14, w + .12, h + .12), (.03, 0, z))


@job('Pedestal', 'ucx')
def pedestal(M):
    M.cyl(1.16, .10, (0, 0, .05), D, n=64, bevel=.02)
    M.cyl(1.02, .20, (0, 0, .18), W, n=64, bevel=.03, seg=3)
    M.cyl(1.05, .045, (0, 0, .205), 'EmitCyan', n=64, bevel=.004)
    M.cyl(1.00, .06, (0, 0, .320), 'Metal', n=64, bevel=.014)
    M.cyl(.84, .012, (0, 0, .354), 'MetalPlate', n=64, bevel=.004)
    M.torus(.90, .014, (0, 0, .354), 'EmitWhite', n=64, k=8)
    M.torus(.62, .008, (0, 0, .361), 'PaintYellow', n=48, k=6)
    for i in range(12):
        an = math.radians(i * 30 + 15)
        M.cyl(.020, .012, (.945 * math.cos(an), .945 * math.sin(an), .356), 'Chrome', n=6, bevel=.003, seg=1, smooth=False)
    for s in (-1, 1):                                                 # where the feet go
        M.prism([(-.13, .06), (.03, .10), (.15, .06), (.15, -.03), (.02, -.04), (-.13, -.05)], .004, (-.02, s * .16, .362), 'PaintYellow', axis='z', bevel=0)
    M.ring(6, lambda i, a: (M.box((.16, .30, .13), (1.10, 0, .115), G, bevel=.018), M.box((.006, .18, .05), (1.183, 0, .12), 'EmitCyan' if i % 2 else 'EmitOrange', bevel=0), M.cyl(.030, .05, (1.10, .10, .20), 'Chrome', n=16)), start=30)
    for i, an in enumerate((160, 200, 60, 300, 110, 250)):
        c, s = math.cos(math.radians(an)), math.sin(math.radians(an))
        M.tube([(1.12 * c, 1.12 * s, .10), (1.32 * c, 1.32 * s, .07), (1.62 * c, 1.62 * s, .035)], .032, ('Rubber', 'PlasticRed', 'PlasticBlue')[i % 3], n=10, smooth_path=5)
    M.col((2.0, 1.2, .355), (0, 0, .1775))
    M.col((1.2, 2.0, .355), (0, 0, .1775))
    M.col((1.66, 1.66, .355), (0, 0, .1775))


@job('Rails', 'ucx')
def rails(M):
    """The two towers the scanner ring climbs."""
    for s in (-1, 1):
        with M.at((0, s * 1.62, 0)):
            M.box((.42, .34, .10), (0, 0, .05), D, bevel=.016)
            M.box((.16, .13, 3.30), (0, s * .03, 1.70), G, bevel=.014)
            M.box((.05, .03, 3.16), (0, -s * .045, 1.70), 'Chrome', bevel=.006)
            for i in range(38):
                M.box((.03, .020, .040), (.055, -s * .045, .22 + i * .080), D, bevel=.003, seg=1)
            M.box((.26, .24, .16), (0, 0, 3.40), D, bevel=.02)
            M.cyl(.050, .04, (0, 0, 3.50), 'EmitOrange', n=20)
            for z in (.7, 1.6, 2.5):
                M.box((.175, .145, .05), (0, s * .03, z), 'PaintYellow', bevel=.006)
            M.tube([(-.09, s * .08, .10), (-.11, s * .09, 1.2), (-.09, s * .08, 3.3)], .016, 'Rubber', n=8, smooth_path=4)
            M.col((.30, .30, 3.5), (0, s * .02, 1.75))


@job('Ring', 'none')
def ring(M):
    """Scanner ring. Origin: its middle, so that it can travel up and down."""
    prof = [(1.27, -.055), (1.40, -.075), (1.47, -.05), (1.47, .05), (1.40, .075), (1.27, .055)]
    M.lathe(prof, (0, 0, 0), W, n=72, closed=True, bevel=.010)
    M.torus(1.262, .014, (0, 0, 0), 'EmitCyan', n=72, k=8)
    M.ring(12, lambda i, a: (M.box((.10, .15, .10), (1.335, 0, 0), D, bevel=.014), M.cyl(.026, .06, (1.27, 0, 0), 'EmitWhite' if i % 3 == 0 else 'GlassBlue', rot=(0, 90, 0), n=16)), start=15)
    for s in (-1, 1):
        M.box((.24, .20, .22), (0, s * 1.55, 0), D, bevel=.02)
        M.box((.14, .012, .06), (0, s * 1.652, .02), 'EmitOrange', bevel=0)
    M.ring(4, lambda i, a: M.text('SCAN', .055, (1.474, 0, 0), D, (90, 0, 90), .002), start=45)


@job('ArmBase', 'ucx')
def arm_base(M):
    M.cyl(.34, .07, (0, 0, .035), D, n=40, bevel=.014)
    M.cyl(.24, .16, (0, 0, .14), 'PaintYellow', n=36, bevel=.02)
    M.cyl(.17, .62, (0, 0, .52), W, n=32, r2=.13, bevel=.012)
    M.cyl(.18, .12, (0, 0, .88), D, n=32, bevel=.02)
    M.torus(.182, .010, (0, 0, .88), 'EmitCyan', n=36, k=8)
    M.ring(8, lambda i, a: M.cyl(.018, .016, (.29, 0, .075), 'Chrome', n=6, bevel=.003, seg=1, smooth=False))
    M.tube([(-.14, 0, .80), (-.30, .02, .60), (-.30, .02, .20), (-.40, .03, .03)], .030, 'Rubber', n=10, smooth_path=5)
    M.col((.50, .50, 1.0), (0, 0, .5))


def _arm(M, tip):
    """An arm that reaches towards +X. Origin: its shoulder, 0.94 m above the floor."""
    M.cyl(.15, .10, (0, 0, .03), 'PaintYellow', n=32, bevel=.02)
    M.cyl(.115, .30, (0, 0, .20), D, rot=(90, 0, 0), n=32, bevel=.02)
    M.cyl(.060, .33, (0, 0, .20), 'Chrome', rot=(90, 0, 0), n=20)
    M.box((.13, .15, .92), (-.09, 0, .62), W, rot=(0, -12, 0), bevel=.03, seg=3)
    for s in (-1, 1):
        M.box((.05, .014, .70), (-.09, s * .080, .62), 'PaintYellow', rot=(0, -12, 0), bevel=.004)
    M.cyl(.026, .66, (.05, .0, .58), 'Chrome', rot=(0, -16, 0), n=14)
    M.cyl(.040, .34, (.08, .0, .46), D, rot=(0, -16, 0), n=16)
    M.cyl(.105, .26, (-.19, 0, 1.08), D, rot=(90, 0, 0), n=32, bevel=.02)
    M.cyl(.052, .29, (-.19, 0, 1.08), 'Chrome', rot=(90, 0, 0), n=20)
    M.box((.86, .115, .12), (.24, 0, 1.02), W, rot=(0, 9, 0), bevel=.026, seg=3)
    M.box((.50, .125, .022), (.24, 0, 1.085), 'PaintYellow', rot=(0, 9, 0), bevel=.004)
    M.tube([(-.30, .05, 1.10), (-.02, .09, 1.24), (.40, .08, 1.12), (.62, .05, 1.02)], .018, 'Rubber', n=8, smooth_path=6)
    M.tube([(-.30, -.05, 1.08), (-.02, -.09, 1.21), (.40, -.08, 1.10), (.62, -.05, 1.00)], .014, 'PlasticRed', n=8, smooth_path=6)
    M.cyl(.075, .16, (.68, 0, .95), D, rot=(0, 90, 0), n=28, bevel=.014)
    M.torus(.078, .008, (.74, 0, .95), 'EmitCyan', rot=(0, 90, 0), n=28, k=8)
    tip(M)


@job('ArmA', 'none')
def arm_a(M):
    """Injector: a bank of needles behind glass cylinders."""
    def tip(M):
        with M.at((.76, 0, .95), (0, 100, 0)):
            M.cyl(.062, .20, (0, 0, .10), 'GlassGreen', n=24, bevel=0)
            M.cyl(.046, .18, (0, 0, .10), 'EmitGreen', n=20, bevel=.004)
            M.cyl(.070, .024, (0, 0, .208), 'Metal', n=24, bevel=.006)
            for k in range(3):
                b = k * 2.0944
                M.cyl(.006, .24, (.030 * math.cos(b), .030 * math.sin(b), .33), 'Chrome', n=8, r2=.0015, bevel=0)
            M.cyl(.010, .10, (0, 0, .27), 'Metal', n=10)
    _arm(M, tip)


@job('ArmB', 'none')
def arm_b(M):
    """Emitter: a ribbed electrode for rays and lightning."""
    def tip(M):
        with M.at((.76, 0, .95), (0, 100, 0)):
            for k in range(5):
                M.cyl(.066 - k * .008, .018, (0, 0, .03 + k * .042), 'Copper', n=26, bevel=.005)
            M.cyl(.030, .26, (0, 0, .13), D, n=16)
            M.sphere(.034, (0, 0, .29), 'EmitPurple', n=20)
            for k in range(3):
                b = k * 2.0944 + .5
                M.tube([(.052 * math.cos(b), .052 * math.sin(b), .20), (.062 * math.cos(b), .062 * math.sin(b), .30), (.020 * math.cos(b), .020 * math.sin(b), .37)], .007, 'Chrome', n=8, smooth_path=5)
    _arm(M, tip)


@job('Bank', 'ucx')
def bank(M):
    """Wall unit: three tall tanks and the pumps below them, seen from -X."""
    w = 3.0
    M.box((.70, w, .62), (.02, 0, .33), W, bevel=.018, seg=3)
    M.box((.72, w + .04, .06), (.02, 0, .03), D, bevel=.01)
    M.box((.70, w, .07), (.02, 0, .67), D, bevel=.014)
    M.box((.26, w, 2.0), (.24, 0, 1.70), G, bevel=.016)
    M.box((.70, w, .22), (.02, 0, 2.62), D, bevel=.020, seg=3)
    M.box((.010, w - .3, .03), (-.335, 0, 2.60), 'EmitWhite', bevel=0)
    for k, (gl, em) in enumerate((('GlassGreen', 'EmitGreen'), ('GlassBlue', 'EmitBlue'), ('Glass', 'EmitPurple'))):
        y = (k - 1) * .96
        M.cyl(.27, .12, (-.07, y, .76), 'Metal', n=36, bevel=.016)
        M.cyl(.27, .12, (-.07, y, 2.46), 'Metal', n=36, bevel=.016)
        M.cyl(.235, 1.60, (-.07, y, 1.61), gl, n=36, bevel=0)
        M.cyl(.050, 1.56, (-.07, y, 1.61), em, n=16, bevel=0)
        M.lathe([(.10, -.55), (.13, -.35), (.085, -.10), (.14, .15), (.09, .40), (.12, .60)], (-.07, y, 1.55), 'Ink' if k == 2 else em, n=18)
        for i in range(7):
            b = i * 2.4 + k
            M.sphere(.012 + .010 * ((i * 7) % 3) / 2, (-.07 + .16 * math.cos(b), y + .16 * math.sin(b), 1.0 + i * .19), 'EmitWhite', n=8)
        M.ring(1, lambda i, a: None)
        for z in (1.18, 2.04):
            M.torus(.244, .012, (-.07, y, z), 'Chrome', n=36, k=8)
        M.box((.014, .60, .36), (-.336, y, .36), G, bevel=.008)
        M.box((.010, .26, .12), (-.344, y - .12, .42), 'Screen', bevel=0)
        for i in range(3):
            M.cyl(.018, .014, (-.346, y + .12 + i * .06, .42), ('EmitGreen', 'EmitOrange', 'EmitRed')[(i + k) % 3], rot=(0, 90, 0), n=12)
            M.cyl(.026, .02, (-.348, y + .12 + i * .06, .30), 'Metal', rot=(0, 90, 0), n=14)
        M.tube([(-.07, y + .14, 2.52), (-.07, y + .20, 2.80), (.16, y + .20, 2.95), (.30, y + .20, 3.10)], .045, 'Copper', n=12, smooth_path=5)
    M.col((.74, w, .74), (.02, 0, .37))
    M.col((.60, w, 2.0), (.06, 0, 1.74))


@job('Coil', 'ucx')
def coil(M):
    M.cyl(.36, .10, (0, 0, .05), D, n=40, bevel=.016)
    M.cyl(.27, .36, (0, 0, .28), G, n=36, bevel=.02)
    M.ring(6, lambda i, a: M.box((.02, .10, .20), (.272, 0, .28), 'EmitPurple' if i % 2 else D, bevel=.003))
    M.cyl(.13, 1.50, (0, 0, 1.20), 'PlasticWhite', n=32, bevel=0)
    for i in range(34):
        M.torus(.142, .012, (0, 0, .52 + i * .040), 'Copper', n=30, k=6)
    M.cyl(.17, .05, (0, 0, 1.96), D, n=32, bevel=.010)
    M.torus(.26, .095, (0, 0, 2.10), 'Chrome', n=48, k=16)
    M.sphere(.075, (0, 0, 2.24), 'EmitPurple', n=20)
    M.col((.56, .56, 2.2), (0, 0, 1.1))


@job('Heart', 'ucx')
def reactor(M):
    """The power column at the back wall that feeds the experiments."""
    M.box((.50, 2.0, .16), (0, 0, .08), D, bevel=.02)
    M.cyl(.42, .30, (0, 0, .30), W, n=44, bevel=.03, seg=3)
    M.cyl(.30, 2.30, (0, 0, 1.55), 'GlassBlue', n=40, bevel=0)
    M.cyl(.10, 2.30, (0, 0, 1.55), 'EmitCyan', n=24, bevel=0)
    for i in range(8):
        M.torus(.17, .030, (0, 0, .62 + i * .27), 'Chrome', n=32, k=10)
    M.ring(4, lambda i, a: M.box((.07, .10, 2.36), (.36, 0, 1.55), D, bevel=.014), start=45)
    M.cyl(.42, .30, (0, 0, 2.82), W, n=44, bevel=.03, seg=3)
    M.cyl(.24, .50, (0, 0, 3.20), D, n=32, bevel=.02)
    for s in (-1, 1):
        M.tube([(0, s * .38, 2.85), (0, s * .75, 2.80), (0, s * .86, 2.2), (0, s * .86, .16)], .065, 'Metal', n=14, smooth_path=6)
        M.tube([(-.05, s * .40, .32), (-.10, s * .70, .30), (-.12, s * .95, .10)], .05, 'Rubber', n=12, smooth_path=5)
        M.cyl(.085, .10, (0, s * .86, 1.3), 'PaintRed', n=20)
        M.torus(.12, .012, (-.10, s * .86, 1.3), 'PaintRed', rot=(0, 90, 0), n=24, k=8)
    M.label(3, .26, .26, (-.425, 0, .30), (0, 0, 180))
    M.col((.84, .84, 3.3), (0, 0, 1.65))
    M.col((.24, 2.0, 2.9), (.04, 0, 1.45))


@job('Halo', 'none')
def halo(M):
    """Lamp over the pedestal. Origin: where it hangs from the ceiling."""
    for i in range(3):
        an = math.radians(90 + i * 120)
        M.cyl(.016, .50, (.80 * math.cos(an), .80 * math.sin(an), -.25), 'Metal', n=10)
    M.lathe([(.98, -.62), (1.20, -.62), (1.22, -.50), (1.10, -.44), (.98, -.50)], (0, 0, 0), D, n=64, closed=True, bevel=.010)
    M.lathe([(1.00, -.634), (1.17, -.634), (1.17, -.622), (1.00, -.622)], (0, 0, 0), 'EmitWhite', n=64, closed=True)
    M.cyl(.34, .10, (0, 0, -.50), D, n=40, bevel=.02)
    M.cyl(.25, .02, (0, 0, -.555), 'EmitCyan', n=36, bevel=0)
    M.ring(4, lambda i, a: M.box((.70, .06, .05), (.66, 0, -.52), 'Metal', bevel=.010), start=45)


@job('FloorMark', 'none')
def floor_mark(M):
    """Paint on the floor around the pedestal and the covers of the cables from the console."""
    for i in range(48):
        a0, a1 = math.radians(i * 7.5), math.radians(i * 7.5 + 7.5)
        p = [(r * math.cos(a), r * math.sin(a)) for r, a in ((1.95, a0), (2.10, a0), (2.10, a1), (1.95, a1))]
        M.prism(p, .004, (0, 0, .002), 'PaintYellow' if i % 2 else 'PaintBlack', axis='z', bevel=0)
    M.torus(3.05, .010, (0, 0, .001), 'PaintTeal', n=96, k=4)
    for y in (-.34, 0, .34):
        M.box((2.55, .20, .024), (-2.42, y, .012), 'MetalPlate', bevel=.006)
        for k in range(4):
            bolts_on(M, (-3.5 + k * .72,), (y - .075, y + .075), .026, .008)


@job('Bubble', 'none')
def bubble(M):
    M.sphere(1.0, (0, 0, 0), 'Glass', n=64)


@job('Tendril', 'none')
def tendril(M):
    """20 cm of living ink; the game threads many of them on a curve. Runs along +X."""
    M.tube([(-.115, 0, 0), (-.05, .006, .004), (.02, -.005, .006), (.08, .004, -.004), (.115, 0, 0)], [.036, .040, .038, .041, .037], 'Ink', n=12, smooth_path=3)


# ================================================================== on the body
_T = {}


def T():
    """Measures of the male body: joints, and points on its surface."""
    if not _T:
        import build_people
        t = build_people.Tailor('m')
        _T['t'] = t
    return _T['t']


def limb(a, b, t):
    return a + (b - a) * t


def cuff(M, a, b, r0, r1, m=D, n=24):
    """A ring of metal around a limb, from a to b."""
    a, b = Vector(a), Vector(b)
    e = [math.degrees(x) for x in Vector((0, 0, 1)).rotation_difference((b - a).normalized()).to_euler()]
    M.cyl(r0, (b - a).length, tuple((a + b) / 2), m, rot=e, n=n, r2=r1, inner=r0 - .009, bevel=.0035)


def shard(M, base, d, L, r, m='GlassBlue', n=6, seed=0):
    """A pointed crystal."""
    d = Vector(d).normalized()
    q = Vector((0, 0, 1)).rotation_difference(d).to_euler()
    M.cyl(r, L * .72, Vector(base) + d * L * .30, m, rot=[math.degrees(x) for x in q], n=n, r2=r * .86, bevel=0, smooth=False)
    M.cyl(r * .86, L * .34, Vector(base) + d * L * .83, m, rot=[math.degrees(x) for x in q], n=n, r2=.0008, bevel=0, smooth=False)


@job('Chest', 'none')
def chest(M):
    """Plating: breast and back plate."""
    t = T()
    for side in (-1, 1):
        rows = []
        for i in range(9):
            z = 1.10 + i * .0375
            r = []
            for k in range(13):
                x = (-.172 + k * .172 / 6) * (1 - .10 * max(0, (z - 1.30) / .1))
                p, n = t.front(x, z, .026, None, side)
                r.append(tuple(p))
            rows.append(r)
        g = M.grid(lambda u, v, rows=rows: rows[int(round(v * 8))][int(round(u * 12))], 12, 8, G, two_sided=.012)
        fix_normals(g)
        for z, h in ((1.36, .020), (1.24, .014), (1.14, .014)):
            for s in (-1, 1):
                p, n = t.front(s * .075, z, .040, None, side)
                M.box((.10, .008, h), tuple(p), 'EmitCyan' if z == 1.36 and side < 0 else D, bevel=.002)
    for s in (-1, 1):
        for z in (1.16, 1.27):
            p, _ = t.front(s * .150, z, .0, None, -1)
            M.box((.030, .20, .040), (s * .178, p[1] + .110, z), D, bevel=.008)


for _s, _g in (('L', 1), ('R', -1)):
    def shoulder(M, g=_g):
        U = T().J['upperarm_l'] * (g, 1, 1)
        for k in range(3):
            M.sphere(.112 - k * .012, (U[0] + g * (.022 + k * .022), U[1], U[2] + .016 - k * .040), G if k != 1 else W, n=30, scale=(.95, 1.02, .78), half=False)
        M.torus(.100, .010, (U[0] + g * .070, U[1], U[2] - .078), D, rot=(0, g * 34, 0), n=36)
        M.box((.085, .012, .016), (U[0] + g * .046, U[1] - .108, U[2] + .030), 'EmitCyan', rot=(0, g * 20, 0), bevel=0)
        for a in (-40, 0, 40):
            M.cyl(.008, .012, (U[0] + g * .060, U[1] + .105 * math.sin(math.radians(a)), U[2] + .098 * math.cos(math.radians(a))), 'Metal', n=8)

    def fore(M, g=_g):
        E, H = T().J['lowerarm_l'] * (g, 1, 1), T().J['hand_l'] * (g, 1, 1)
        M.tube([limb(E, H, q) for q in (.08, .40, .92)], [.066, .066, .051], G, n=10, cap=False)
        cuff(M, limb(E, H, .04), limb(E, H, .15), .072, .072)
        cuff(M, limb(E, H, .86), limb(E, H, .95), .058, .056)
        M.tube([limb(E, H, q) + V((g * .030, -.050, .020)) for q in (.22, .74)], .008, 'EmitCyan', n=6)

    def shin(M, g=_g):
        K, F = T().J['calf_l'] * (g, 1, 1), T().J['foot_l'] * (g, 1, 1)
        M.tube([limb(K, F, q) + V((0, d, 0)) for q, d in ((.12, .012), (.30, .020), (.55, .016), (.90, .010))], [.094, .104, .101, .094], G, n=14, cap=False)
        M.sphere(.078, (K[0], K[1] - .040, K[2]), D, n=22, scale=(.95, .74, 1.10))
        M.box((.028, .012, .050), (K[0], K[1] - .097, K[2]), 'EmitCyan', bevel=.003)
        cuff(M, limb(K, F, .84) + V((0, .010, 0)), limb(K, F, .93) + V((0, .010, 0)), .101, .100)
        cuff(M, limb(K, F, .11) + V((0, .012, 0)), limb(K, F, .17) + V((0, .015, 0)), .102, .106)

    def blade(M, g=_g):
        """A blade of bone that grew out of the forearm."""
        E, H = T().J['lowerarm_l'] * (g, 1, 1), T().J['hand_l'] * (g, 1, 1)
        d = Vector(H - E).normalized()
        o = Vector((g * .8, .25, .55)).normalized()
        o = (o - d * o.dot(d)).normalized()
        n = d.cross(o)
        A = Vector(limb(E, H, .30))
        rings = []
        for i in range(15):
            q = i / 14
            c = A + o * (.030 + .075 * math.sin(q * 2.2)) + d * (q * .74 - .02)
            w = .052 * (1 - q) ** .55 * (.55 + .45 * math.sin(min(1, q * 4) * PI / 2)) + .0015
            th = .013 * (1 - q) ** .7 + .0008
            rings.append([tuple(c + o * w), tuple(c + n * th), tuple(c - o * w * .75), tuple(c - n * th)])
        M.loft(rings, 'Bone', smooth=True)
        for i in range(5):
            q = .10 + i * .13
            c = A + o * (.075 + .075 * math.sin(q * 2.2)) + d * (q * .74)
            shard(M, c, o - d * .8, .050 - i * .005, .009, 'Bone', 5)
        cuff(M, limb(E, H, .18), limb(E, H, .38), .066, .062, 'Ink')

    def crystal_arm(M, g=_g):
        E, H = T().J['lowerarm_l'] * (g, 1, 1), T().J['hand_l'] * (g, 1, 1)
        r = random.Random(5)
        for i in range(17):
            q, a = .12 + .70 * i / 16, i * 2.4
            c = limb(E, H, q)
            d = Vector((math.cos(a), math.sin(a), .55))
            shard(M, Vector(c) + d.normalized() * .036, d, r.uniform(.045, .105), r.uniform(.010, .018), 'GlassBlue' if i % 3 else 'Glass')

    def coil_arm(M, g=_g):
        E, H = T().J['lowerarm_l'] * (g, 1, 1), T().J['hand_l'] * (g, 1, 1)
        d = Vector(H - E).normalized()
        q = Vector((0, 0, 1)).rotation_difference(d).to_euler()
        e = [math.degrees(x) for x in q]
        for i in range(9):
            t = .22 + i * .065
            M.torus(.058 - i * .0012, .0075, tuple(limb(E, H, t)), 'Copper', rot=e, n=28, k=8)
        for t in (.16, .82):
            M.cyl(.064 if t < .5 else .052, .022, tuple(limb(E, H, t)), D, rot=e, n=28, bevel=.004)
        M.sphere(.017, tuple(Vector(limb(E, H, .12)) + Vector((g * .055, .02, .03))), 'EmitBlue', n=14)
        M.sphere(.013, tuple(Vector(limb(E, H, .86)) + Vector((g * .045, .01, .03))), 'EmitBlue', n=14)

    def fist(M, g=_g):
        """Pile-driver gauntlet around the hand."""
        H, F = T().J['hand_l'] * (g, 1, 1), T().J['middle_01_l'] * (g, 1, 1)
        d = Vector(F - H).normalized()
        e = [math.degrees(x) for x in Vector((0, 0, 1)).rotation_difference(d).to_euler()]
        c = Vector(limb(H, F, .72))
        M.cyl(.074, .13, tuple(c), D, rot=e, n=8, bevel=.014)
        M.cyl(.062, .045, tuple(c + d * .075), 'PaintYellow', rot=e, n=8, bevel=.010)
        M.cyl(.048, .030, tuple(c + d * .105), 'Metal', rot=e, n=8, bevel=.008)
        M.torus(.076, .009, tuple(c - d * .045), 'EmitOrange', rot=e, n=28, k=8)
        for i in range(4):
            a = i * PI / 2 + PI / 4
            M.cyl(.010, .14, tuple(c + Vector((math.cos(a) * .080, math.sin(a) * .080, 0)) - d * .02), 'Chrome', rot=e, n=10)

    def halo_hand(M, g=_g):
        """Two rings that hover around the hand and bend space."""
        H, F = T().J['hand_l'] * (g, 1, 1), T().J['middle_01_l'] * (g, 1, 1)
        c = tuple(limb(H, F, .8))
        M.torus(.120, .0065, c, 'EmitPurple', rot=(62, 20, 0), n=40, k=8)
        M.torus(.142, .0050, c, 'EmitPurple', rot=(-48, 34, 10), n=40, k=8)

    def spring(M, g=_g):
        """Leaf springs and pistons along the calf, a hoof of rubber under the heel."""
        K, F = T().J['calf_l'] * (g, 1, 1), T().J['foot_l'] * (g, 1, 1)
        cuff(M, limb(K, F, .10) + V((0, .014, 0)), limb(K, F, .22) + V((0, .018, 0)), .100, .104)
        cuff(M, limb(K, F, .84) + V((0, .010, 0)), limb(K, F, .93) + V((0, .010, 0)), .100, .099)
        for s in (-1, 1):
            a, b = Vector(limb(K, F, .15)) + Vector((s * .100, .016, 0)), Vector(limb(K, F, .89)) + Vector((s * .096, .010, 0))
            M.tube([a, a + (b - a) * .55], .012, 'Metal', n=12)
            M.tube([a + (b - a) * .5, b], .0075, 'Chrome', n=10)
            for i in range(9):
                M.torus(.0155, .0030, tuple(a + (b - a) * (.52 + i * .042)), 'PaintOrange', n=14, k=6)
        M.tube([(K[0], K[1] + .104, K[2] - .08), (K[0], K[1] + .175, K[2] - .22), (F[0], F[1] + .155, F[2] + .06), (F[0], F[1] + .080, .012)], .010, 'Metal', n=10, smooth_path=6, flat=2.4)

    def wing(M, g=_g):
        """Bone, flesh and three layers of feathers. Origin: the joint at the shoulder blade."""
        r = random.Random(11)
        A, B_, C_, E_ = Vector((0, 0, 0)), Vector((g * .50, .20, .42)), Vector((g * 1.12, .28, .30)), Vector((g * 1.86, .24, .02))
        arm = [A, A + (B_ - A) * .5 + Vector((0, .05, .06)), B_, (B_ + C_) / 2 + Vector((0, .02, .05)), C_, (C_ + E_) / 2 + Vector((0, 0, .05)), E_]
        M.tube(arm, [.042, .040, .044, .032, .034, .022, .010], 'FabricGrey', n=12, smooth_path=5)

        def at(t):
            t *= len(arm) - 1
            i = min(int(t), len(arm) - 2)
            return arm[i] + (arm[i + 1] - arm[i]) * (t - i)
        for layer, (n, L0, L1, wd, mt, lift) in enumerate(((23, .62, 1.05, .070, 'FabricWhite', .012), (24, .36, .62, .056, 'FabricGrey', .0), (25, .17, .28, .046, 'FabricWhite', -.012))):
            for i in range(n):
                t = i / (n - 1)
                p = at(.05 + .95 * t) + Vector((0, -lift, -.012 * layer))
                fan = -1.32 + t ** 1.35 * 1.55                        # angle of the feather: down at the body, outwards at the tip
                d = Vector((g * math.cos(fan), .10 + .05 * layer * (1 - t), math.sin(fan))).normalized()
                L = (L0 + (L1 - L0) * math.sin(min(1, .25 + t * .95) * PI / 2)) * r.uniform(.94, 1.05)
                side = d.cross(Vector((0, 1, 0))).normalized()
                rings = []
                for k in range(7):
                    q = k / 6
                    w = wd * (math.sin(min(1, q * 2.6 + .10) * PI / 2)) * (1 - max(0, (q - .62) / .38) ** 2.2 * .94)
                    c = p + d * L * q + Vector((0, .030 * math.sin(q * PI) + .05 * q * q, 0))
                    rings.append([tuple(c + side * w), tuple(c + Vector((0, -.0035 * (1.2 - q), 0))), tuple(c - side * w), tuple(c + Vector((0, .0035 * (1.2 - q), 0)))])
                M.loft(rings, mt, smooth=True)
                if layer == 0:
                    M.tube([p, p + d * L * .5 + Vector((0, .028, 0)), p + d * L * .93 + Vector((0, .046, 0))], [.0045, .0032, .0012], 'PlasticGrey', n=5)

    def streaks(M, g=_g):
        """Quick fibres: glowing sinews on the outside of a thigh."""
        A, K = T().J['thigh_l'] * (g, 1, 1), T().J['calf_l'] * (g, 1, 1)
        for k in range(3):
            M.tube([Vector(limb(A, K, q)) + Vector((g * (.098 - .012 * q), -.030 + .030 * k, 0)) for q in (.14, .45, .78)], .0050, 'EmitBlue', n=6, smooth_path=4)

    for _n, _f in (('Streaks', streaks), ('Shoulder', shoulder), ('Fore', fore), ('Shin', shin), ('Blade', blade), ('CrystalArm', crystal_arm), ('CoilArm', coil_arm), ('Fist', fist), ('HaloHand', halo_hand), ('Spring', spring), ('Wing', wing)):
        J['SM_Lab_' + _n + _s] = (_f, 'none', None)


def V(p):
    return np.asarray(p, np.float64)


@job('Spikes')
def spikes(M):
    """Thorns along the spine and over the shoulder blades."""
    t = T()
    for i in range(7):
        z = 1.02 + i * .066
        p, n = t.front(0, z, .006, None, 1)
        L = .10 + .085 * math.sin((i + .6) / 7 * PI)
        rings = []
        d = Vector((0, .80, .55)).normalized()
        for k in range(8):
            q = k / 7
            c = Vector(p) + d * L * q + Vector((0, 0, .035 * q * q))
            w = .026 * (1 - q) ** .8 + .0006
            rings.append([tuple(c + Vector((math.cos(a) * w * .75, math.sin(a) * w * .5, math.sin(a) * w))) for a in [j * PI / 4 for j in range(8)]])
        M.loft(rings, 'Bone', smooth=True)
    for s in (-1, 1):
        for i in range(5):
            x, z = s * (.075 + .030 * i), 1.395 - .012 * i - .010 * (i % 2)
            p, n = t.front(x, z - .03, .004, None, 1)
            d = Vector((s * (.15 + .16 * i), .62, .80)).normalized()
            L = .150 - .014 * i
            rings = []
            for k in range(8):
                q = k / 7
                c = Vector(p) + d * L * q + Vector((s * .02 * q * q, 0, .030 * q * q))
                w = .022 * (1 - q) ** .8 + .0006
                rings.append([tuple(c + Vector((math.cos(a) * w, math.sin(a) * w * .8, 0))) for a in [j * PI / 4 for j in range(8)]])
            M.loft(rings, 'Bone', smooth=True)


@job('Crystals')
def crystals(M):
    """Diamond skin: clusters on the shoulders and down the chest."""
    t = T()
    r = random.Random(3)
    for s in (-1, 1):
        U = t.J['upperarm_l'] * (s, 1, 1)
        for i in range(15):
            a = i * 2.39996
            q = math.sqrt(i / 15)
            d = Vector((s * .45 + math.cos(a) * q * .8, math.sin(a) * q * .8, 1 - .5 * q))
            b = Vector((U[0] + s * .006, U[1], U[2] + .004)) + d.normalized() * .046
            shard(M, b, d, r.uniform(.05, .15) * (1.2 - .5 * q), r.uniform(.012, .022), 'GlassBlue' if i % 3 else 'Glass')
        for i in range(6):
            p, n = t.front(s * (.035 + .020 * (i % 3)), 1.38 - .030 * i, .010, None, -1)
            shard(M, p, Vector((s * .3, -1, .25 - .1 * i)), r.uniform(.020, .045), r.uniform(.007, .012), 'GlassBlue')


@job('Tanks')
def tanks(M):
    """Regeneration: four cylinders of green serum on the back, tubes into the neck."""
    t = T()
    p, _ = t.front(0, 1.25, 0, None, 1)
    y = p[1] + .045
    M.box((.26, .050, .30), (0, y, 1.25), D, bevel=.016, seg=3)
    for i in range(4):
        x = -.096 + i * .064
        M.cyl(.026, .23, (x, y + .046, 1.25), 'GlassGreen', n=20, bevel=0)
        M.cyl(.017, .21, (x, y + .046, 1.25), 'EmitGreen', n=14, bevel=.003)
        for z in (1.125, 1.375):
            M.cyl(.030, .030, (x, y + .046, z), 'Metal', n=20, bevel=.005)
    for s in (-1, 1):
        M.tube([(s * .095, y + .04, 1.39), (s * .10, y + .02, 1.46), (s * .062, .055, 1.50), (s * .050, .012, 1.515)], .008, 'EmitGreen', n=8, smooth_path=6)
        S = [t.front(s * .112, z, .024, None, -1)[0] for z in (1.12, 1.18, 1.24, 1.30, 1.36, 1.41)]
        M.tube([V((s * .120, y, 1.14)), V((s * .165, y - .020, 1.125)), V((s * .196, .040, 1.115)), V((s * .180, -.050, 1.115))] + S + [V((s * .118, S[-1][1] + .055, 1.482)), V((s * .118, y - .05, 1.465)), V((s * .110, y - .01, 1.38))], .0075, 'LeatherBlack', n=8, smooth_path=4, flat=2.6)


def _core(M, x, z, m, r):
    t = T()
    p, n = t.front(x, z, .036, None, -1)
    e = [math.degrees(a) for a in Vector((0, 0, 1)).rotation_difference(Vector((n[0] * .5, n[1], n[2] * .3)).normalized()).to_euler()]
    M.cyl(r * 1.45, .022, tuple(p), D, rot=e, n=30, bevel=.006)
    M.torus(r * 1.16, r * .16, tuple(Vector(p) + Vector((0, -.012, 0))), 'Chrome', rot=e, n=32, k=8)
    M.sphere(r, tuple(Vector(p) + Vector((0, -.004, 0))), m, n=24, scale=(1, .75, 1))
    for i in range(4):
        a = i * PI / 2 + PI / 4
        q = t.front(x + math.cos(a) * r * 2.5, z + math.sin(a) * r * 2.5, .026, None, -1)[0]
        M.tube([Vector(p) + Vector((math.cos(a) * r * 1.3, -.004, math.sin(a) * r * 1.3)), Vector(q) + Vector((0, -.010, 0)), Vector(q)], .0055, m, n=6, smooth_path=4)


@job('CoreRed')
def core_red(M):
    _core(M, .078, 1.335, 'EmitRed', .028)


@job('CoreFire')
def core_fire(M):
    _core(M, 0, 1.235, 'EmitOrange', .038)


@job('Eyes')
def eyes(M):
    t = T()
    for s in (-1, 1):
        e = t.look * (s, 1, 1)
        M.sphere(.0145, (e[0], e[1] - .0065, e[2]), 'EmitWhite', n=16, scale=(1.05, .55, .72))


@job('Implant')
def implant(M):
    """Reflexes: a plate at the temple with needles into the skull."""
    t = T()
    z, y = t.eye[2] + .030, t.hy - .010
    for s in (-1, 1):
        x = s * (t.hrx - .004)
        M.box((.012, .070, .046), (x, y, z), D, bevel=.005)
        M.box((.004, .044, .007), (x + s * .008, y, z + .010), 'EmitCyan', bevel=0)
        for i in range(3):
            M.cyl(.0035, .022, (x + s * .004, y - .022 + i * .022, z + .032), 'Chrome', n=8)
        M.tube([(x, y + .035, z), (x * .92, y + .075, z - .03), (x * .45, y + .095, z - .09)], .005, 'Rubber', n=8, smooth_path=5)


@job('Throat')
def throat(M):
    """Scream: a collar of small horns."""
    n = T().J['neck_01']
    c = (0, n[1] - .012, n[2] + .045)
    M.torus(.088, .017, c, D, n=40, k=10)
    for i in range(9):
        a = math.radians(-160 + i * 40)
        d = Vector((math.sin(a), -math.cos(a), .10))
        e = [math.degrees(x) for x in Vector((0, 0, 1)).rotation_difference(d.normalized()).to_euler()]
        M.cyl(.011, .034, tuple(Vector(c) + d * .104), 'Brass', rot=e, n=14, r2=.021, bevel=0)
        M.cyl(.0165, .003, tuple(Vector(c) + d * .1195), 'PaintBlack', rot=e, n=14, bevel=0)


@job('Muzzle')
def muzzle(M):
    """Fire breath: a jaw of steel with a pilot flame."""
    t = T()
    z, y = t.eye[2] - .072, t.hy - t.hry
    M.prism([(-.058, -.050), (.058, -.050), (.070, -.006), (.050, .030), (-.050, .030), (-.070, -.006)], .080, (0, y + .046, z), D, axis='y', bevel=.014)
    M.cyl(.024, .055, (0, y - .008, z - .008), 'Metal', rot=(90, 0, 0), n=22, r2=.031, bevel=.004)
    M.cyl(.0215, .010, (0, y - .030, z - .008), 'EmitOrange', rot=(90, 0, 0), n=20, bevel=0)
    for s in (-1, 1):
        for k in range(3):
            M.box((.005, .040, .008), (s * .062, y + .040, z - .026 + k * .016), 'EmitOrange' if k == 1 else 'Gunmetal', bevel=.001)
        M.tube([(s * .060, y + .075, z - .01), (s * .078, y + .12, z - .02), (s * .070, .045, z - .06)], .010, 'Rubber', n=10, smooth_path=5)


@job('Bracer')
def bracer(M):
    """Blink: a bracelet with a splinter of somewhere else."""
    E, H = T().J['lowerarm_l'], T().J['hand_l']
    d = Vector(H - E).normalized()
    e = [math.degrees(x) for x in Vector((0, 0, 1)).rotation_difference(d).to_euler()]
    for q in (.52, .72):
        M.cyl(.052, .026, tuple(limb(E, H, q)), D, rot=e, n=28, bevel=.005, inner=.044)
    c = Vector(limb(E, H, .62)) + Vector((.045, .012, .030))
    M.sphere(.024, tuple(c), 'EmitPurple', n=6, scale=(.8, .8, 1.6), smooth=False)
    M.torus(.036, .0035, tuple(c), 'Gold', rot=(70, 20, 0), n=28, k=6)


@job('Injector')
def injector(M):
    """Adrenaline: a cartridge belt on the thigh with three orange vials."""
    A, K = T().J['thigh_r'], T().J['calf_r']
    c = limb(A, K, .38)
    e = [math.degrees(x) for x in Vector((0, 0, 1)).rotation_difference(Vector(K - A).normalized()).to_euler()]
    for q in (.30, .46):
        M.cyl(.093, .022, tuple(limb(A, K, q)), 'LeatherBlack', rot=e, n=28, bevel=.004, inner=.084)
    M.box((.034, .110, .125), (c[0] - .098, c[1], c[2]), D, bevel=.010)
    for i in range(3):
        y = c[1] - .034 + i * .034
        M.cyl(.012, .090, (c[0] - .118, y, c[2]), 'EmitOrange', n=14, bevel=.002)
        M.cyl(.014, .018, (c[0] - .118, y, c[2] + .052), 'Chrome', n=14, bevel=.003)


@job('Battery')
def battery(M):
    """Metabolism: a belt of cells that never run dry."""
    t = T()
    R = t.ring(1.00, 40, .020)
    M.tube([tuple(p) for p in R], .017, 'Rubber', n=8, closed=True, flat=1.6)
    for i in range(0, 40, 4):
        p = R[i]
        a = math.degrees(math.atan2(p[0], -p[1]))
        with M.at(tuple(p), (0, 0, a)):
            M.box((.046, .034, .060), (0, -.012, 0), D, bevel=.007)
            M.box((.022, .006, .038), (0, -.031, 0), 'EmitBlue', bevel=.002)


@job('Emitter')
def emitter(M):
    """Energy barrier: four pylons on the hips and shoulders."""
    t = T()
    R = t.ring(1.045, 40, .016)
    M.tube([tuple(p) for p in R], .009, 'Chrome', n=8, closed=True)
    for i in (5, 15, 25, 35):
        p = R[i]
        a = math.degrees(math.atan2(p[0], -p[1]))
        with M.at(tuple(p), (0, 0, a)):
            M.cyl(.030, .022, (0, -.014, 0), D, rot=(90, 0, 0), n=24, bevel=.005)
            M.cyl(.018, .014, (0, -.028, 0), 'EmitCyan', rot=(90, 0, 0), n=20, bevel=.003)
            M.torus(.026, .0035, (0, -.030, 0), 'Chrome', rot=(90, 0, 0), n=24, k=6)


@job('Gland')
def gland(M):
    """Pheromones: bladders at the neck that breathe out what Trollge cannot resist."""
    t = T()
    for s in (-1, 1):
        for k, (x, y, z, r) in enumerate(((.070, .035, 1.475, .026), (.098, .030, 1.462, .020), (.062, .062, 1.455, .019))):
            M.sphere(r, (s * x, y, z), 'PlasticRed' if k else 'FabricRed', n=18, scale=(1, .9, 1.1))
            M.torus(r * .42, r * .13, (s * x, y - r * .2, z + r * .98), 'Ink', n=14, k=6)


@job('Vials')
def vials(M):
    """Vitality: a strap of blood-red ampoules across the chest."""
    t = T()
    P = []
    for i in range(11):
        q = i / 10
        P.append(tuple(t.front(-.120 + .240 * q, 1.11 + .27 * q, .030, None, -1)[0]))
    M.tube(P, .010, 'LeatherBlack', n=8, smooth_path=3, flat=2.6)
    for i in range(1, 10):
        p = Vector(P[i])
        with M.at(tuple(p + Vector((0, -.014, 0))), (0, 42, 0)):
            M.cyl(.0080, .046, (0, 0, 0), 'EmitRed', n=12, bevel=.002)
            M.cyl(.0095, .012, (0, 0, .026), 'Chrome', n=12, bevel=.002)


@job('FaceMask')
def face_mask(M):
    """The face of a hostile Trollge, as thin as theirs, worn in front of the skull."""
    import build_trollge as BT
    t = T()
    h = BT.sculpt_head('p1', 2.1 / 802, 13, .036, .040, .0036, BT.relief_p1, 30000, 12)
    BT.place(h, (0, 0, 0), (0, 0, -90))                                # their faces look along +X, people along -Y
    k = .30 / h.dimensions.x if h.dimensions.x else .5
    lo = [min(v.co[i] for v in h.data.vertices) for i in range(3)]
    hi = [max(v.co[i] for v in h.data.vertices) for i in range(3)]
    k = .31 / (hi[0] - lo[0])
    mid = [(a + b) / 2 for a, b in zip(lo, hi)]
    h.data.transform(Matrix.Translation((0, t.hy - t.hry - .010, t.eye[2] - .012)) @ Matrix.Scale(k, 4) @ Matrix.Translation((-mid[0], -hi[1], -mid[2])))
    M.parts.append(h)
    h['keep_uv'] = 1
    M.torus(.112, .007, (0, t.hy + .004, t.eye[2] + .006), 'Ink', rot=(8, 0, 0), n=36, k=8)


# ================================================================== building
def build(name):
    fn, col, prec = J[name]
    M = Model(name)
    fn(M)
    room = name in ('SM_Lab_Window', 'SM_Lab_Bank', 'SM_Lab_Heart', 'SM_Lab_Console', 'SM_Lab_Pedestal', 'SM_Lab_Rails')
    small = J[name][1] == 'none' and name not in ('SM_Lab_Ring', 'SM_Lab_Halo', 'SM_Lab_FloorMark', 'SM_Lab_ArmA', 'SM_Lab_ArmB', 'SM_Lab_Bubble')
    thin = any(k in name for k in ('Wing', 'Blade', 'Spikes', 'Crystal'))         # feathers would shade each other until they are black
    ob = finish(M, uv_scale=1.0 if room else .5 if small else .8, ao=not thin, ao_dist=.35 if room else .05 if small else .2, ao_samples=12)
    if name == 'SM_Lab_FaceMask':
        at = ob.data.attributes.get('backf')                          # the skin needs to know where its back is, see build_trollge
        if at:
            f = np.zeros(len(ob.data.vertices), np.float32)
            at.data.foreach_get('value', f)
            bake_masks(ob, f, 8, .05)
    return ob, M, col, prec


def live(names=None, export=True, scene='Soldier Lab'):
    """Builds in a scene of its own inside a running Blender and lays everything out to look at."""
    sc = bpy.data.scenes.get(scene) or bpy.data.scenes.new(scene)
    sc.unit_settings.system = 'METRIC'
    wm = bpy.context.window_manager
    win = next((w for w in wm.windows if any(a.type == 'VIEW_3D' for a in w.screen.areas)), wm.windows[0])
    win.scene = sc
    for m in bpy.data.materials:                                      # keep one material per name
        if m.name in PALETTE:
            tclib._mats[m.name] = m
    out = {}
    with bpy.context.temp_override(window=win, scene=sc, view_layer=sc.view_layers[0]):
        for n in names or list(J):
            old = bpy.data.objects.get(n)
            at = old.location.copy() if old else None
            if old:
                bpy.data.objects.remove(old)
            before = set(sc.objects)
            try:
                ob, M, col, prec = build(n)
                if export:
                    save_asset(ob, CAT, col, model=M, precision=prec)
                out[n] = (tris(ob), [round(d, 2) for d in ob.dimensions])
                if at is None:
                    k = list(J).index(n)
                    at = Vector((-(k % 9) * 4.0, (k // 9) * 9.0, 0))
                ob.location = at
            except Exception as e:
                import traceback
                out[n] = traceback.format_exc()[-700:]
                for o in set(sc.objects) - before:
                    bpy.data.objects.remove(o)
    return out


if __name__ == '__main__':
    argv = sys.argv[sys.argv.index('--') + 1:] if '--' in sys.argv else []
    flt = [a for a in argv if not a.startswith('--')]
    shots = []
    for n in list(J):
        if flt and not any(f in n for f in flt):
            continue
        reset()
        _T.clear()
        ob, M, col, prec = build(n)
        save_asset(ob, CAT, col, model=M, precision=prec)
        print('BUILT', n, tris(ob), [round(d, 2) for d in ob.dimensions], flush=True)
        if '--preview' in argv:
            p = os.path.join(RENDERS, 'tmp', n + '.png')
            shoot(p, ob, (-1, -.75, .42), (340, 340), 1.04, 10)
            shots.append(p)
    if shots:
        contact(shots, os.path.join(RENDERS, 'lab_sheet.png'), cols=8, size=260)
