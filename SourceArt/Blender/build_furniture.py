"""Interior furnishing for every room type. Pivot = floor centre, front faces +X.
Run: blender -b --python build_furniture.py -- [filter] [--preview]"""
import sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from tclib import *
from build_objects import screen, feet, vents, hazard

J = {}


def job(col='box'):
    def deco(fn):
        J['SM_Fur_' + fn.__name__] = (fn, col)
        return fn
    return deco


@job('box')
def OfficeChair(M):
    M.cyl(.03, .30, (0, 0, .27), 'Chrome', n=16)
    for i in range(5):
        a = i * 2 * PI / 5
        M.tube([(0, 0, .13), (.30 * math.cos(a), .30 * math.sin(a), .07)], [.028, .018], 'Plastic', n=8)
        M.cyl(.03, .03, (.30 * math.cos(a), .30 * math.sin(a), .03), 'Rubber', rot=(90, 0, math.degrees(a)), n=14)
    M.box((.48, .50, .09), (.02, 0, .47), 'FabricGrey', bevel=.035, seg=4)
    with M.at((-.23, 0, .52), (0, -9, 0)):
        M.box((.07, .46, .58), (0, 0, .36), 'FabricGrey', bevel=.032, seg=4)
        M.box((.03, .08, .42), (-.05, 0, .16), 'Plastic', bevel=.01)
    for s in (-1, 1):
        M.tube([(-.05, s * .24, .46), (-.05, s * .31, .56), (-.05, s * .31, .68)], .016, 'Plastic', n=8)
        M.box((.26, .06, .03), (0, s * .31, .69), 'Plastic', bevel=.012)


@job('box')
def Chair(M):
    M.box((.42, .42, .04), (0, 0, .45), 'PlasticBlue', bevel=.015)
    M.box((.04, .40, .32), (-.21, 0, .74), 'PlasticBlue', rot=(0, -10, 0), bevel=.015)
    for sx in (-1, 1):
        for sy in (-1, 1):
            M.tube([(sx * .16, sy * .17, .44), (sx * .20, sy * .20, 0)], .012, 'Chrome', n=8)
    for s in (-1, 1):
        M.tube([(-.18, s * .17, .44), (-.24, s * .17, .88)], .012, 'Chrome', n=8)


@job('ucx')
def Cubicle(M):
    """Two-sided workstation divider: 2 x 2 m L-shape with shelf."""
    for size, loc in (((.06, 2.0, 1.35), (-1.0, 0, .68)), ((2.0, .06, 1.35), (0, -1.0, .68))):
        M.box(size, loc, 'FabricGrey', bevel=.01)
        M.box((size[0] + .015, size[1] + .015, .03), (loc[0], loc[1], 1.36), 'Metal', bevel=.006)
        M.col(size, loc)
    M.box((.26, 1.2, .03), (-.84, .1, 1.18), 'WoodWhite', bevel=.006)
    r = random.Random(3)
    y = -.42
    for i in range(12):
        w = r.uniform(.03, .055)
        M.box((.17, w, r.uniform(.20, .26)), (-.86, y, 1.31), ('PlasticRed', 'PlasticBlue', 'PaintNavy', 'PlasticGreen', 'Paper')[i % 5], bevel=.003)
        y += w + .004
    for i in range(5):
        M.box((.004, .15, .20), (-.962, -.6 + i * .24, .92 + (i % 2) * .05), 'Paper', rot=(r.uniform(-6, 6), 0, 0), bevel=0)


@job()
def FilingCabinet(M):
    M.box((.60, .46, 1.32), (0, 0, .67), 'PlasticBeige', bevel=.012)
    for i in range(4):
        M.box((.014, .42, .30), (.303, 0, .19 + i * .32), 'PlasticBeige', bevel=.006)
        M.box((.03, .14, .02), (.322, 0, .24 + i * .32), 'Chrome', bevel=.004)
        M.box((.006, .10, .045), (.312, 0, .29 + i * .32), 'Paper', bevel=0)


@job()
def Bookshelf(M):
    for s in (-1, 1):
        M.box((.32, .03, 2.0), (0, s * .585, 1.0), 'WoodDark', bevel=.005)
    M.box((.02, 1.18, 2.0), (-.15, 0, 1.0), 'WoodDark', bevel=0)
    r = random.Random(9)
    for i in range(6):
        z = .05 + i * .385
        M.box((.31, 1.15, .03), (0, 0, z), 'WoodDark', bevel=.004)
        if i < 5:
            y = -.55
            while y < .46:
                w = r.uniform(.025, .06)
                if r.random() < .10:
                    y += .10
                    continue
                hh = r.uniform(.21, .32)
                M.box((.21, w, hh), (.01, y + w / 2, z + .015 + hh / 2), r.choice(('PlasticRed', 'PaintNavy', 'PaintGreen', 'Leather', 'Paper', 'PaintTeal', 'PaintOrange', 'PlasticGrey')), bevel=.004)
                y += w + .003


@job()
def ConferenceTable(M):
    prof = [(1.75 * math.cos(a) * (abs(math.cos(a)) ** -.35 if abs(math.cos(a)) > .01 else 1), .68 * math.sin(a) * (abs(math.sin(a)) ** -.35 if abs(math.sin(a)) > .01 else 1)) for a in [i * PI / 24 for i in range(48)]]
    M.prism(prof, .05, (0, 0, .745), 'WoodDark', axis='z', bevel=.012)
    for s in (-1, 1):
        M.box((.10, .70, .68), (s * 1.0, 0, .37), 'MetalDark', bevel=.012)
        M.box((.40, .90, .04), (s * 1.0, 0, .02), 'MetalDark', bevel=.01)
    M.cyl(.10, .05, (0, 0, .795), 'Plastic', n=28)
    M.cyl(.035, .012, (0, 0, .825), 'EmitGreen', n=18)
    for i, (x, y) in enumerate(((-1.2, .40), (.7, -.42), (1.25, .38), (-.4, -.42))):
        M.box((.21, .30, .010), (x, y, .776), 'Paper', rot=(0, 0, 80 + i * 9), bevel=0)
        M.cyl(.035, .10, (x + .22, y * .8, .82), ('PlasticWhite', 'PlasticRed', 'PlasticBlue', 'PlasticWhite')[i], n=16)


# who sits where at the long table, from the board to the head: the staff first, the rest is for Directors (see UTCDuty::CallBriefing)
LONG_SEATS, LONG_PITCH, LONG_A = 10, .74, 3.80
LONG_CARDS = ('MANAGER', 'MILITARY', 'RESEARCH', 'COUNSELOR', 'ENGINEER')


def long_half(x):
    """Half the width of the long table x metres from its middle."""
    return .88 - .15 * (x / LONG_A) ** 2


def boat(d, n=26, k=9):
    """Outline of the long table, d metres inside its edge."""
    A = LONG_A - d
    r = max(.05, .27 - d * .8)
    xc = A - r
    yc = long_half(xc) - d - r
    p = []
    for cx, cy, a0 in ((xc, -yc, -90), (xc, yc, 0), (-xc, yc, 90), (-xc, -yc, 180)):
        p += [(cx + r * math.cos(math.radians(a0 + 90 * i / k)), cy + r * math.sin(math.radians(a0 + 90 * i / k))) for i in range(k + 1)]
        s = {0: 1, 180: -1}.get(a0)
        if s:
            p += [(x, s * (long_half(x) - d)) for x in [s * (xc - 2 * xc * i / n) for i in range(1, n)]]
    return p


@job('ucx')
def ConferenceTableLong(M):
    """For the whole management and every Director: ten chairs on each side and one at the head (-X). The board stands at +X."""
    r = random.Random(41)
    T = .770
    M.prism(boat(0), .040, (0, 0, T - .020), 'WoodDark', axis='z', bevel=.011, seg=3)
    M.prism(boat(.016), .010, (0, 0, T - .044), 'Brass', axis='z', bevel=.002)
    M.prism(boat(.045), .036, (0, 0, T - .066), 'WoodDark', axis='z', bevel=.008)
    M.prism(boat(.110), .004, (0, 0, T - .0003), 'Brass', axis='z', bevel=0)
    M.prism(boat(.119), .005, (0, 0, T + .0007), 'WoodDark', axis='z', bevel=.0008, seg=1)
    Z = T + .0032
    # a channel along the middle: light, sockets, microphones
    L, w = 2.95, .092
    slot = [(L + w * math.cos(math.radians(a)), w * math.sin(math.radians(a))) for a in range(-90, 91, 15)] + [(-L - w * math.cos(math.radians(a)), w * math.sin(math.radians(a))) for a in range(90, -91, -15)]
    M.prism(slot, .005, (0, 0, Z - .0005), 'Brass', axis='z', bevel=0)
    M.prism([(x * .9977, y * .93) for x, y in slot], .006, (0, 0, Z + .0002), 'Plastic', axis='z', bevel=0)
    for s in (-1, 1):
        M.box((L * 1.94, .004, .004), (0, s * .066, Z + .0030), 'EmitWarm', bevel=0)
    for x in (-2.35, -1.35, 1.35, 2.35):
        M.box((.270, .090, .008), (x, 0, Z + .006), 'Metal', bevel=.003)
        for i in range(3):
            M.cyl(.024, .004, (x - .085 + i * .070, 0, Z + .0112), 'Plastic', n=26, bevel=.001)
            for t in (-1, 1):
                M.cyl(.0032, .003, (x - .085 + i * .070, t * .0095, Z + .0122), 'Chrome', n=10, bevel=0)
        M.cyl(.0045, .004, (x + .112, 0, Z + .0112), 'EmitGreen', n=12, bevel=0)
    # the telephone everybody shouts at
    for sx in (-1.85, 0, 1.85):
        with M.at((sx, 0, Z + .003)):
            M.lathe([(0, 0), (.092, 0), (.096, .010), (.078, .030), (.050, .042), (0, .044)], (0, 0, 0), 'Plastic', n=48)
            M.torus(.0795, .0026, (0, 0, .0305), 'EmitGreen', n=48, k=8)
            for a in (0, 120, 240):
                with M.at((0, 0, 0), (0, 0, a)):
                    M.box((.110, .052, .024), (.105, 0, .013), 'Plastic', bevel=.008, seg=3, taper=(.8, .7))
                    M.cyl(.004, .003, (.142, 0, .026), 'EmitRed', n=10, bevel=0)
            for i in range(9):
                M.cyl(.0052, .004, (-.020 + (i % 3) * .020, -.020 + (i // 3) * .020, .0445), 'PlasticGrey', n=12, bevel=.001)
    # what stands on it: a place for everybody
    for s in (-1, 1):
        for k in range(LONG_SEATS):
            x = (4.5 - k) * LONG_PITCH
            staff = k < len(LONG_CARDS)
            turn = math.degrees(math.atan(.30 * x / LONG_A ** 2)) * s
            with M.at((x, s * (long_half(x) - .125), Z), (0, 0, (0 if s < 0 else 180) + turn)):
                # local: whoever sits here is at -Y
                M.box((.400, .280, .004), (0, .105, .0016), 'LeatherBlack', bevel=.0015)
                for q in range(r.randint(1, 3)):
                    M.box((.210, .297 * .86, .0016), (-.045 + r.uniform(-.01, .01), .105 + r.uniform(-.008, .008), .0045 + q * .0016), 'Paper', rot=(0, 0, r.uniform(-6, 6)), bevel=0)
                M.cyl(.0042, .135, (.115 + r.uniform(-.01, .01), .10, .0080), r.choice(('PlasticBlue', 'PaintBlack', 'Chrome', 'PlasticRed')), rot=(90, 0, r.uniform(-14, 14)), n=12)
                if r.random() < .72:                                       # coffee
                    cx, cy, c = .235 + r.uniform(-.012, .012), .16 + r.uniform(-.04, .04), r.choice(('PlasticWhite', 'PlasticWhite', 'PaintTeal', 'PlasticRed', 'PaintNavy'))
                    M.lathe([(0, 0), (.034, 0), (.038, .010), (.039, .092), (.0355, .092), (.0345, .012), (0, .010)], (cx, cy, 0), c, n=30)
                    M.cyl(.0350, .002, (cx, cy, .078), 'Bark', n=26, bevel=0)
                    a = r.uniform(-60, 200)
                    with M.at((cx, cy, .048), (0, 0, a)):
                        M.tube([(.036, 0, .026), (.062, 0, .020), (.064, 0, -.014), (.037, 0, -.026)], .0050, c, n=10, smooth_path=5)
                else:                                                      # or a folder
                    M.box((.225, .315, .012), (.255, .185, .0065), r.choice(('PlasticBlue', 'Cardboard', 'PlasticGreen')), rot=(0, 0, r.uniform(-12, 12)), bevel=.0025)
                # the card with who sits here, to be read from both sides
                with M.at((0, .315, .002)):
                    M.prism([(-.031, 0), (.031, 0), (.0015, .070), (-.0015, .070)], .225, (0, 0, 0), 'Paper', rot=(0, 0, 90), bevel=.0006, seg=1)
                    for f in (0, 180):
                        with M.at((0, 0, 0), (0, 0, f)):
                            M.text(LONG_CARDS[k] if staff else 'DIRECTOR', .034, (0, -.0172, .0350), 'PaintNavy' if staff else 'PaintRed', rot=(66.7, 0, 0), depth=.0007)
                            M.box((.190, .0010, .0022), (0, -.0262, .0120), 'PaintNavy' if staff else 'PaintRed', rot=(-23.3, 0, 0), bevel=0)
    # goosenecks, one for two people
    for s in (-1, 1):
        for k in range(0, LONG_SEATS, 2):
            x = (4.0 - k) * LONG_PITCH + s * .10
            M.cyl(.026, .014, (x, s * .046, Z + .010), 'PaintBlack', n=28, bevel=.004)
            M.tube([(x, s * .046, Z + .015), (x, s * .050, Z + .090), (x, s * .085, Z + .165), (x, s * .150, Z + .192)], .0040, 'MetalDark', n=10, smooth_path=6)
            M.tube([(x, s * .146, Z + .1905), (x, s * .186, Z + .201)], .0095, 'Rubber', n=14)
            M.torus(.0088, .0018, (x, s * .143, Z + .1895), 'EmitRed', rot=(75 * s, 0, 0), n=20, k=6)
    # water, and what the briefing is really about
    for x, y in ((-2.22, .275), (-.74, -.275), (.74, .275), (2.22, -.275)):
        M.lathe([(0, 0), (.150, 0), (.156, .010), (.150, .010), (.146, .004), (0, .004)], (x, y, Z), 'Metal', n=48)
        M.lathe([(0, .004), (.046, .004), (.052, .016), (.050, .090), (.030, .160), (.026, .200), (.032, .224), (.029, .224), (.0235, .200), (.0275, .160), (.0475, .090), (.0490, .018), (0, .010)], (x, y, Z + .004), 'GlassBlue', n=40)
        for i in range(3):
            a = math.radians(80 + i * 100)
            M.lathe([(0, .002), (.027, .002), (.031, .098), (.0288, .098), (.0252, .008), (0, .007)], (x + .100 * math.cos(a), y + .100 * math.sin(a), Z + .004), 'Glass', n=28)
    for x, y in ((-1.48, -.330), (1.48, .330)):
        M.lathe([(0, 0), (.070, 0), (.130, .012), (.133, .015), (.070, .005), (0, .005)], (x, y, Z), 'PlasticWhite', n=48)
        for i in range(7):
            a = math.radians(i * 60 + 11)
            q = (0, 0) if i == 6 else (.074 * math.cos(a), .074 * math.sin(a))
            c = ('PlasticRed', 'FoodGreen', 'Bark')[i % 3]
            with M.at((x + q[0], y + q[1], Z + (.044 if i == 6 else .020)), (r.uniform(-6, 6), r.uniform(-6, 6), 0)):
                M.torus(.0230, .0118, (0, 0, 0), 'Wood', n=30, k=12)
                M.torus(.0230, .0112, (0, 0, .0026), c, n=30, k=12)
    # the head: a red folder and a gavel
    M.box((.300, .420, .004), (-LONG_A + .290, 0, Z + .0016), 'LeatherBlack', bevel=.0015)
    M.box((.300, .230, .012), (-LONG_A + .280, -.050, Z + .0100), 'PlasticRed', rot=(0, 0, 3), bevel=.003)
    with M.at((-LONG_A + .280, -.050, Z + .0162), (0, 0, 3)):
        M.text('TODAY', .050, (0, 0, .0004), 'Gold', rot=(0, 0, -90), depth=.0006)
    with M.at((-LONG_A + .235, .275, Z)):
        M.lathe([(0, 0), (.058, 0), (.058, .016), (.050, .024), (0, .024)], (0, 0, 0), 'WoodDark', n=40, bevel=.003)
        with M.at((.004, 0, .055), (0, 90, 82)):
            M.lathe([(0, -.050), (.022, -.050), (.026, -.044), (.026, -.030), (.021, -.024), (.021, .024), (.026, .030), (.026, .044), (.022, .050), (0, .050)], (0, 0, 0), 'WoodDark', n=36)
            for z in (-.020, .020):
                M.torus(.0215, .0016, (0, 0, z), 'Gold', n=36, k=8)
        with M.at((.004, 0, .055), (0, 0, 82)):
            M.tube([(0, .015, 0), (0, .100, -.012), (0, .225, -.036)], [.0070, .0078, .0110], 'WoodDark', n=14, smooth_path=4)
    # what carries it
    M.box((6.30, .120, .090), (0, 0, T - .130), 'MetalDark', bevel=.008)
    for x in (-3.02, -1.02, 1.02, 3.02):
        M.box((.420, .980, .018), (x, 0, T - .094), 'MetalDark', bevel=.004)
        M.box((.110, .700, .610), (x, 0, .345), 'WoodDark', bevel=.010)
        for t in (-1, 1):
            M.box((.126, .030, .614), (x, t * .345, .345), 'MetalDark', bevel=.006)
            M.box((.006, .560, .470), (x + t * .056, 0, .345), 'WoodDark', bevel=.003)
        M.box((.480, 1.040, .040), (x, 0, .020), 'MetalDark', bevel=.012)
        for a in (-1, 1):
            for b in (-1, 1):
                M.cyl(.026, .012, (x + a * .200, b * .470, .003), 'Rubber', n=20)
        M.col((.46, 1.00, .70), (x, 0, .35))
    M.col((7.40, 1.50, .07), (0, 0, T - .035))
    M.col((5.20, 1.72, .07), (0, 0, T - .035))


@job('box')
def Whiteboard(M):
    M.box((.03, 2.2, 1.2), (0, 0, 1.55), 'Metal', bevel=.008)
    M.box((.006, 2.12, 1.12), (.017, 0, 1.55), 'PlasticWhite', bevel=0)
    M.box((.08, 2.0, .02), (.05, 0, .97), 'Metal', bevel=.004)
    P = 'PlasticBlue'
    M.tube([(.022, -.95, 1.25), (.022, -.95, 1.95)], .006, 'PlasticRed', n=4)
    M.tube([(.022, -.95, 1.25), (.022, -.05, 1.25)], .006, 'PlasticRed', n=4)
    M.tube([(.022, -.92 + i * .085, 1.27 + .60 * (i / 10) ** 2.4) for i in range(11)], .008, P, n=4, smooth_path=2)
    M.text('TROLLGE x4 / WEEK', .11, (.022, .52, 1.95), P, depth=.002)
    for i in range(4):
        M.tube([(.022, .15, 1.72 - i * .13), (.022, .15 + (.75, .55, .85, .4)[i], 1.72 - i * .13)], .006, 'PaintBlack', n=4)
    for i, c in enumerate(('PlasticRed', 'PlasticBlue', 'PlasticGreen')):
        M.cyl(.010, .13, (.055, -.3 + i * .16, .99), c, rot=(90, 0, 0), n=10)


@job()
def WaterCooler(M):
    M.box((.34, .34, .98), (0, 0, .50), 'PlasticWhite', bevel=.02)
    M.box((.04, .22, .26), (.165, 0, .72), 'PlasticGrey', bevel=.01)
    for s, m in ((-1, 'PlasticBlue'), (1, 'PlasticRed')):
        M.box((.05, .035, .04), (.20, s * .05, .80), m, bevel=.008)
    M.lathe([(.04, 0), (.06, .05), (.135, .12), (.135, .40), (.11, .44), (0, .44)], (0, 0, .98), 'GlassBlue', n=32)
    for z in (1.18, 1.28):
        M.torus(.137, .008, (0, 0, z), 'GlassBlue', n=32)


@job()
def Printer(M):
    M.box((.62, .66, .55), (0, 0, .30), 'PlasticGrey', bevel=.02)
    M.box((.60, .64, .34), (0, 0, .76), 'PlasticWhite', bevel=.03)
    M.box((.62, .66, .08), (0, 0, .99), 'PlasticWhite', bevel=.02)
    M.box((.30, .50, .02), (.02, 0, .80), 'Paper', bevel=0)
    M.box((.08, .24, .04), (.31, .16, .98), 'Plastic', rot=(0, 20, 0), bevel=.008)
    M.box((.03, .16, .012), (.335, .16, 1.0), 'ScreenCode', rot=(0, 20, 0), bevel=0)
    for i in range(2):
        M.box((.014, .56, .20), (.313, 0, .16 + i * .23), 'PlasticWhite', bevel=.006)
    feet(M, .26, .28)


@job('ucx')
def ReceptionDesk(M):
    n = 14
    R0, R1 = 2.1, 1.35
    for i in range(n):
        a0, a1 = [math.radians(-62 + (i + k) * 124 / n) for k in (0, 1)]
        q = lambda r, a, z: (r * math.cos(a) - 1.5, r * math.sin(a), z)
        for r0, r1, z0, z1, m in ((R0 - .06, R0, 0, 1.12, 'WoodDark'), (R0 - .34, R0 + .06, 1.12, 1.17, 'TileWhite'), (R1, R0 - .06, .72, .76, 'WoodWhite')):
            v = [q(r0, a0, z0), q(r1, a0, z0), q(r1, a1, z0), q(r0, a1, z0), q(r0, a0, z1), q(r1, a0, z1), q(r1, a1, z1), q(r0, a1, z1)]
            M.add(v, [(0, 3, 2, 1), (4, 5, 6, 7), (0, 1, 5, 4), (1, 2, 6, 5), (2, 3, 7, 6), (3, 0, 4, 7)], m)
        am = (a0 + a1) / 2
        M.box((.02, .02, 1.05), q(R0 + .012, a0, .55), 'Brass', bevel=0)
        M.col((.40, .36, 1.17), q(R0 - .14, am, .585), (0, 0, math.degrees(am)))
    M.box((.02, 2.2, .03), (R0 - 1.48, 0, .06), 'EmitWarm', bevel=0)
    for s in (-1, 1):
        with M.at((.12, s * .62, .76), (0, 0, 180 - s * 22)):
            M.cyl(.10, .015, (0, 0, .008), 'Plastic', n=20)
            M.box((.03, .05, .20), (-.02, 0, .10), 'Plastic', bevel=.006)
            screen(M, .50, .30, (.02, 0, .30), (0, 0, 0), 'Screen', .03)
    M.sphere(.04, (.42, .95, 1.19), 'Brass', n=18, half=True)


@job()
def WarTable(M):
    """Holographic command table with a relief of the surrounding land."""
    M.box((2.2, 3.4, .62), (0, 0, .33), 'PaintBlack', bevel=.03)
    M.box((2.5, 3.7, .16), (0, 0, .76), 'MetalDark', bevel=.03)
    M.box((2.16, 3.36, .02), (0, 0, .846), 'ScreenMap', bevel=0)
    for s in (-1, 1):
        M.box((.012, 3.3, .03), (s * 1.106, 0, .20), 'EmitCyan', bevel=0)
        M.box((2.1, .012, .03), (0, s * 1.706, .20), 'EmitCyan', bevel=0)
    M.grid(lambda u, v: ((u - .5) * 1.9, (v - .5) * 3.1, .90 + .16 * (noise.noise(Vector((u * 3.1, v * 4.7, 2.2))) + .5 * noise.noise(Vector((u * 7, v * 10, 5)))) * (1 - max(0, 1 - 9 * ((u - .5) ** 2 + (v - .5) ** 2)))), 44, 66, 'GlassGreen', two_sided=.004)
    M.box((.14, .10, .06), (0, 0, .93), 'EmitWhite', bevel=.006)
    for x, y in ((.5, -.9), (-.6, .7), (.3, 1.2), (-.4, -1.2), (.75, .3)):
        M.cyl(.018, .12, (x, y, 1.0), 'EmitRed' if x > 0 else 'EmitCyan', n=10, r2=.002)
    for sx in (-1, 1):
        for sy in (-1, 1):
            M.box((.14, .40, .05), (sx * 1.18, sy * 1.0, .86), 'Plastic', bevel=.01)
            for i in range(4):
                M.cyl(.016, .014, (sx * 1.18, sy * 1.0 - .13 + i * .085, .892), ('EmitGreen', 'EmitOrange', 'EmitRed', 'EmitCyan')[i], n=12)


@job('box')
def WallScreen(M):
    for i in range(3):
        for j in range(2):
            screen(M, 1.12, .64, (.05, (i - 1) * 1.17, 1.45 + j * .69), (0, 0, 0), ('ScreenMap', 'Screen', 'ScreenCode', 'Screen', 'ScreenMap', 'ScreenCode')[i * 2 + j], .06)
    M.box((.03, 3.6, .08), (.0, 0, 1.05), 'MetalDark', bevel=.006)


@job()
def OpTable(M):
    M.box((.55, .42, .10), (0, 0, .05), 'MetalDark', bevel=.02)
    M.cyl(.11, .62, (0, 0, .40), 'Chrome', n=28)
    M.box((1.95, .58, .05), (0, 0, .78), 'Metal', bevel=.012)
    for x, l in ((-.62, .62), (.05, .66), (.72, .52)):
        M.box((l, .55, .09), (x, 0, .85), 'LeatherBlack', bevel=.03, seg=3)
    M.tube([(-.9, -.6, .02), (-.9, -.6, 1.95), (-.75, -.45, 2.25), (-.2, 0, 2.32)], .028, 'PlasticWhite', n=12, smooth_path=5)
    M.lathe([(.05, .06), (.30, .02), (.34, -.03), (.32, -.03)], (-.1, 0, 2.24), 'PlasticWhite', n=36)
    for i in range(7):
        a = i * PI / 3
        k = 0 if i == 6 else .19
        M.cyl(.060, .02, (-.1 + k * math.cos(a), k * math.sin(a), 2.215), 'EmitWhite', n=20)
    M.box((.45, .60, .03), (.4, .85, .92), 'Metal', bevel=.008)
    for sx in (-1, 1):
        M.cyl(.012, .90, (.4 + sx * .18, .85, .46), 'Chrome', n=10)
    for i in range(6):
        M.box((.16, .010, .008), (.36, .66 + i * .06, .94), 'Chrome', rot=(0, 0, i * 4), bevel=0)


@job()
def HospitalBed(M):
    M.box((2.0, .86, .08), (0, 0, .48), 'Metal', bevel=.01)
    M.box((1.34, .82, .14), (.30, 0, .60), 'FabricWhite', bevel=.05, seg=3)
    M.box((.68, .82, .14), (-.62, 0, .72), 'FabricWhite', rot=(0, 24, 0), bevel=.05, seg=3)
    M.box((1.10, .87, .06), (.40, 0, .67), 'FabricGreen' if 'FabricGreen' in PALETTE else 'Fabric', bevel=.028, seg=3)
    M.box((.32, .52, .11), (-.76, 0, .88), 'FabricWhite', rot=(0, 24, 0), bevel=.045, seg=3)
    for s in (-1, 1):
        M.box((.04, .90, .52), (s * 1.02, 0, .68), 'PlasticWhite', bevel=.02)
        for z in (.72, .84):
            M.tube([(-.35, s * .45, z), (.45, s * .45, z)], .012, 'Chrome', n=8)
        for x in (-.35, .45):
            M.cyl(.012, .30, (x, s * .45, .70), 'Chrome', n=8)
        for x in (-.85, .85):
            M.cyl(.025, .36, (x, s * .34, .27), 'Metal', n=10)
            M.cyl(.055, .04, (x, s * .34, .055), 'Rubber', rot=(90, 0, 0), n=18)
    M.cyl(.014, 1.95, (-1.05, .62, .98), 'Chrome', n=10)
    M.tube([(-1.05, .50, 1.95), (-1.05, .74, 1.95)], .010, 'Chrome', n=8)
    M.box((.04, .14, .24), (-1.05, .53, 1.78), 'GlassBlue', bevel=.02)
    M.tube([(-1.05, .53, 1.66), (-1.0, .52, 1.2), (-.6, .36, .85)], .006, 'Glass', n=6, smooth_path=5)
    M.box((.26, .34, .30), (-1.05, -.66, 1.20), 'PlasticWhite', bevel=.02)
    M.box((.006, .28, .20), (-.917, -.66, 1.22), 'ScreenCode', bevel=0)
    M.cyl(.018, 1.05, (-1.05, -.66, .53), 'Metal', n=10)


@job()
def CafeteriaTable(M):
    M.box((.80, 2.4, .04), (0, 0, .75), 'WoodWhite', bevel=.012)
    M.box((.82, 2.42, .02), (0, 0, .735), 'PlasticGrey', bevel=.006)
    for s in (-1, 1):
        M.cyl(.03, .72, (0, s * .8, .37), 'Chrome', n=16)
        M.box((.60, .07, .03), (0, s * .8, .015), 'MetalDark', bevel=.008)
        for y in (-.80, 0, .80):
            M.cyl(.17, .035, (s * .72, y, .46), 'PlasticRed' if s > 0 else 'PlasticBlue', n=28, bevel=.012)
            M.tube([(s * .72, y, .44), (s * .55, y, .22), (0, y, .12)], .018, 'Chrome', n=8, smooth_path=3)
    for i, (x, y) in enumerate(((.18, -.7), (-.20, .1), (.16, .8))):
        M.box((.30, .40, .015), (x, y, .78), 'PlasticGrey', bevel=.008)
        M.lathe([(.05, 0), (.11, .02), (.115, .03)], (x, y - .05, .79), 'PlasticWhite', n=24)
        M.sphere(.055, (x, y - .05, .815), ('Food', 'FoodGreen', 'Food')[i], n=12, scale=(1.2, 1.2, .5))
        M.cyl(.032, .09, (x, y + .13, .83), 'GlassBlue', n=16)


@job()
def Fridge(M):
    M.box((.72, 1.4, 2.0), (0, 0, 1.0), 'Metal', bevel=.02)
    for s in (-1, 1):
        M.box((.03, .67, 1.86), (.37, s * .345, 1.02), 'Chrome', bevel=.012)
        M.tube([(.40, s * .06, .75), (.44, s * .06, .78), (.44, s * .06, 1.42), (.40, s * .06, 1.45)], .013, 'MetalDark', n=8)
    M.box((.02, .20, .10), (.392, .34, 1.62), 'ScreenCode', bevel=0)
    vents(M, 1.2, .12, 3, (.37, 0, .06))
    M.label(12, .30, .30, (.388, -.34, 1.50))


@job()
def Counter(M):
    M.box((.66, 2.0, .86), (0, 0, .45), 'WoodWhite', bevel=.008)
    M.box((.70, 2.02, .045), (.01, 0, .90), 'Tile', bevel=.008)
    for i in range(4):
        M.box((.014, .47, .74), (.334, -.74 + i * .493, .47), 'WoodWhite', bevel=.006)
        M.box((.02, .02, .14), (.35, -.56 + i * .493 - (.0 if i % 2 else 0), .70), 'Chrome', bevel=.004)
    M.box((.42, .60, .02), (.02, .45, .925), 'Chrome', bevel=.004)
    M.box((.34, .52, .02), (.02, .45, .918), 'MetalDark', bevel=0)
    M.tube([(-.20, .45, .92), (-.20, .45, 1.18), (-.06, .45, 1.24), (.02, .45, 1.16)], .014, 'Chrome', n=10, smooth_path=5)
    M.box((.26, .34, .28), (-.10, -.62, 1.06), 'Plastic', bevel=.02)
    M.cyl(.055, .12, (.0, -.62, 1.0), 'GlassDark', n=20)
    for i in range(4):
        M.cyl(.038, .09, (.16, -.25 + i * .10, .97), 'PlasticWhite', n=16)
    M.box((.34, 2.0, .60), (-.16, 0, 1.75), 'WoodWhite', bevel=.008)
    for i in range(4):
        M.box((.014, .47, .56), (.017, -.74 + i * .493, 1.75), 'WoodWhite', bevel=.006)


@job()
def Lockers(M):
    M.box((.48, 1.52, 1.86), (0, 0, .97), 'PaintGreen', bevel=.01)
    for i in range(4):
        y = -.57 + i * .38
        M.box((.014, .355, 1.78), (.243, y, .97), 'PaintGreen', bevel=.006)
        for k in range(4):
            M.box((.008, .20, .012), (.252, y, 1.62 - k * .035), 'Rubber', bevel=0)
        M.box((.03, .03, .10), (.258, y + .12, 1.02), 'Chrome', bevel=.005)
    M.box((.44, 1.48, .06), (0, 0, .03), 'MetalDark', bevel=.006)


@job()
def ShelfFood(M):
    for sx in (-1, 1):
        for sy in (-1, 1):
            M.box((.045, .045, 2.1), (sx * .24, sy * .97, 1.05), 'Metal', bevel=.004)
    r = random.Random(12)
    for i in range(5):
        z = .12 + i * .47
        M.box((.54, 2.0, .03), (0, 0, z), 'Metal', bevel=.004)
        if i == 4:
            break
        y = -.90
        while y < .86:
            k = r.randrange(3)
            if k == 0:
                for q in range(2):
                    for l in range(2):
                        M.cyl(.042, .11, (.12 - q * .10, y + .045, z + .07 + l * .112), r.choice(('PlasticRed', 'PlasticGreen', 'PaintYellow', 'Metal')), n=16)
                y += .10
            elif k == 1:
                h = r.uniform(.20, .32)
                M.box((.20, .14, h), (.06, y + .07, z + .015 + h / 2), r.choice(('Cardboard', 'PaintOrange', 'PaintYellow', 'PlasticBlue')), bevel=.004)
                y += .155
            else:
                M.box((.34, .30, .24), (.02, y + .15, z + .135), 'Cardboard', bevel=.006)
                M.box((.345, .05, .245), (.02, y + .15, z + .135), 'PaintTan', bevel=0)
                y += .32


@job()
def ShelfBox(M):
    for sx in (-1, 1):
        for sy in (-1, 1):
            M.box((.05, .05, 2.2), (sx * .30, sy * 1.0, 1.1), 'PaintOrange', bevel=.004)
    r = random.Random(4)
    for i in range(4):
        z = .14 + i * .66
        M.box((.66, 2.05, .05), (0, 0, z), 'PaintBlue', bevel=.004)
        if i == 3:
            break
        y = -.95
        while y < .70:
            w, h = r.uniform(.32, .55), r.uniform(.26, .48)
            m = r.choice(('Cardboard', 'Cardboard', 'PaintOlive', 'PlasticGrey', 'WoodPlanks'))
            M.box((.50, w, h), (r.uniform(-.03, .03), y + w / 2, z + .025 + h / 2), m, rot=(0, 0, r.uniform(-4, 4)), bevel=.008)
            if m == 'Cardboard':
                M.box((.505, .05, h + .004), (0, y + w / 2, z + .026 + h / 2), 'PaintTan', bevel=0)
            y += w + .05


@job()
def RadioConsole(M):
    M.box((.75, 1.9, .72), (-.05, 0, .37), 'PaintOlive', bevel=.015)
    M.prism([(-.42, .74), (.38, .74), (.38, .80), (-.12, 1.02), (-.12, 1.55), (-.42, 1.55)], 1.9, (0, 0, 0), 'PaintOlive', bevel=.012)
    for i in range(3):
        y = -.62 + i * .62
        M.box((.012, .54, .44), (-.112, y, 1.28), 'MetalDark', bevel=.006)
        if i == 1:
            M.cyl(.15, .02, (-.10, y, 1.30), 'ScreenMap', rot=(0, 90, 0), n=32)
            M.torus(.155, .012, (-.095, y, 1.30), 'Metal', rot=(0, 90, 0), n=32)
        else:
            M.box((.006, .42, .10), (-.103, y, 1.42), 'EmitOrange' if i else 'ScreenCode', bevel=0)
            for k in range(4):
                M.cyl(.026, .035, (-.09, y - .18 + k * .12, 1.24), 'Plastic', rot=(0, 90, 0), n=18)
                M.cyl(.010, .02, (-.10, y - .18 + k * .12, 1.15), ('EmitGreen', 'EmitRed')[k % 2], rot=(0, 90, 0), n=10)
    for i in range(14):
        M.box((.03, .05, .02), (.16 - (i % 2) * .08, -.75 + (i // 2) * .11, .885 + (i % 2) * .034), 'PlasticWhite' if i % 3 else 'PlasticRed', rot=(0, 24, 0), bevel=.004)
    M.cyl(.05, .03, (.18, .62, .87), 'MetalDark', n=20)
    M.tube([(.18, .62, .88), (.16, .62, 1.08), (.24, .58, 1.20)], .010, 'Chrome', n=8, smooth_path=4)
    M.cyl(.028, .09, (.27, .565, 1.22), 'MetalDark', rot=(0, 60, 0), n=16)
    M.torus(.085, .016, (.10, .30, .92), 'Plastic', rot=(20, 0, 0), n=24, arc=200)
    M.cyl(.010, .95, (-.36, .85, 2.0), 'Metal', n=8, r2=.004)


@job()
def Weights(M):
    M.box((1.25, .30, .06), (0, 0, .44), 'LeatherBlack', bevel=.022, seg=3)
    for x in (-.5, .5):
        M.box((.06, .40, .42), (x, 0, .21), 'MetalDark', bevel=.008)
    for s in (-1, 1):
        M.box((.06, .06, 1.15), (-.55, s * .50, .58), 'PaintRed', bevel=.008)
        M.box((.40, .07, .05), (-.55, s * .50, .025), 'PaintRed', bevel=.008)
    M.cyl(.014, 2.0, (-.52, 0, 1.12), 'Chrome', rot=(90, 0, 0), n=12)
    for s in (-1, 1):
        for i, r in enumerate((.22, .22, .16)):
            M.cyl(r, .035, (-.52, s * (.72 + i * .045), 1.12), 'Rubber', rot=(90, 0, 0), n=32, bevel=.008)
    for i in range(4):
        with M.at((.9, -.5 + i * .30, .08)):
            M.cyl(.014, .26, (0, 0, 0), 'Chrome', rot=(0, 90, 0), n=10)
            for s in (-1, 1):
                M.cyl(.065, .07, (s * .12, 0, 0), 'Rubber', rot=(0, 90, 0), n=6, bevel=.008, smooth=False)


@job()
def PoolTable(M):
    L, W = 2.5, 1.35
    M.box((L, W, .16), (0, 0, .72), 'WoodDark', bevel=.02)
    M.box((L - .24, W - .24, .02), (0, 0, .805), 'FabricGreen' if 'FabricGreen' in PALETTE else 'PaintGreen', bevel=0)
    for s in (-1, 1):
        M.box((L, .12, .06), (0, s * (W / 2 - .06), .825), 'WoodDark', bevel=.018)
        M.box((.12, W, .06), (s * (L / 2 - .06), 0, .825), 'WoodDark', bevel=.018)
        for x in (-1, 0, 1):
            M.cyl(.062, .012, (x * (L / 2 - .10), s * (W / 2 - .10), .852), 'Rubber', n=24)
        for q in (-1, 1):
            M.lathe([(.08, 0), (.10, .06), (.055, .30), (.10, .58), (.10, .66)], (q * .95, s * .45, 0), 'WoodDark', n=20)
    cols = ('PaintYellow', 'PaintBlue', 'PaintRed', 'PaintNavy', 'PaintOrange', 'PaintGreen', 'Leather', 'PaintBlack', 'PlasticRed', 'PlasticBlue')
    k = 0
    for i in range(4):
        for j in range(i + 1):
            M.sphere(.029, (.45 + i * .052, (j - i / 2) * .06, .845), cols[k % 10], n=14)
            k += 1
    M.sphere(.029, (-.70, .05, .845), 'PlasticWhite', n=14)
    M.tube([(-.60, -.30, .86), (-1.2, .55, .92)], [.006, .014], 'Wood', n=8)


@job()
def Toilet(M):
    for s in (-1, 1):
        M.box((1.5, .04, 1.95), (0, s * .60, 1.10), 'PaintTeal', bevel=.006)
    M.box((.04, .62, 1.75), (.74, .10, 1.05), 'PaintTeal', bevel=.006)
    M.lathe([(.11, 0), (.12, .10), (.10, .22), (.19, .38), (.20, .41), (.15, .41), (.10, .28), (0, .24)], (-.18, 0, 0), 'PlasticWhite', n=32)
    M.torus(.17, .024, (-.17, 0, .425), 'PlasticWhite', n=32)
    M.box((.18, .42, .38), (-.50, 0, .62), 'PlasticWhite', bevel=.03)
    M.box((.20, .44, .04), (-.50, 0, .83), 'PlasticWhite', bevel=.012)
    M.box((.05, .04, .02), (-.39, .13, .74), 'Chrome', bevel=.004)
    M.cyl(.05, .10, (-.1, .55, .72), 'Paper', rot=(90, 0, 0), n=20)


@job()
def Sinks(M):
    M.box((.55, 2.0, .05), (0, 0, .86), 'TileWhite', bevel=.012)
    M.box((.03, 2.0, 1.0), (-.26, 0, 1.6), 'Chrome', bevel=.004)
    M.box((.05, 2.0, .03), (-.24, 0, 2.13), 'EmitWhite', bevel=0)
    for s in (-1, 1):
        M.lathe([(0, -.10), (.13, -.09), (.19, 0), (.21, .012), (.21, 0), (.14, -.11), (0, -.12)][::-1], (.03, s * .5, .885), 'PlasticWhite', n=32)
        M.tube([(-.18, s * .5, .88), (-.18, s * .5, 1.04), (-.05, s * .5, 1.06), (-.03, s * .5, 1.0)], .013, 'Chrome', n=10, smooth_path=4)
        M.cyl(.025, .55, (-.05, s * .5, .58), 'Chrome', n=14)
        M.box((.06, .10, .18), (-.21, s * .85, 1.08), 'PlasticWhite', bevel=.012)


@job()
def HydroRack(M):
    for sx in (-1, 1):
        for sy in (-1, 1):
            M.box((.05, .05, 2.4), (sx * .38, sy * 1.45, 1.2), 'PaintWhite', bevel=.006)
    r = random.Random(7)
    for i in range(3):
        z = .35 + i * .74
        M.box((.82, 2.95, .14), (0, 0, z), 'PlasticWhite', bevel=.012)
        M.box((.74, 2.85, .02), (0, 0, z + .072), 'Water', bevel=0)
        M.box((.50, 2.85, .03), (0, 0, z + .64), 'PaintWhite', bevel=.006)
        for y in (-.18, .18):
            M.box((.05, 2.8, .02), (y, 0, z + .615), 'EmitPurple', bevel=0)
        v, f = [], []
        for a in range(3):
            for b in range(12):
                x, y = (a - 1) * .24, -1.32 + b * .24
                M.cyl(.035, .05, (x, y, z + .09), 'Plastic', n=10, bevel=0)
                for q in range(11):
                    an = q * 2.4 + r.random()
                    d = Vector((math.cos(an), math.sin(an), .5 + q * .10)).normalized()
                    s = d.cross(Vector((0, 0, 1))).normalized() * .035
                    p = Vector((x, y, z + .11))
                    n = len(v)
                    L = r.uniform(.10, .18)
                    v += [p, p + d * L * .5 + s, p + d * L, p + d * L * .5 - s]
                    f.append((n, n + 1, n + 2, n + 3))
        M.add(v, f, 'LeafCrop')
    M.tube([(-.44, -1.45, .1), (-.44, -1.45, 2.3)], .025, 'PaintBlue', n=10)
    M.cyl(.16, .34, (-.10, -1.1, .17), 'PaintBlue', n=24)


@job()
def Turbine(M):
    M.box((4.6, 1.9, .30), (0, 0, .15), 'ConcreteDark', bevel=.03)
    M.lathe([(.30, -1.2), (.72, -1.05), (.86, -.5), (.86, .4), (.60, .85), (.45, .95)], (-.8, 0, 1.20), 'PaintGreen', rot=(0, 90, 0), n=44)
    for x in (-1.75, -1.15, -.55):
        M.torus(.88 if x > -1.7 else .76, .035, (x, 0, 1.20), 'Metal', rot=(0, 90, 0), n=44)
    M.cyl(.14, 1.0, (.35, 0, 1.20), 'Chrome', rot=(0, 90, 0), n=28)
    M.box((1.5, 1.35, 1.35), (1.35, 0, 1.05), 'PaintGrey', bevel=.05)
    for i in range(9):
        M.box((.05, 1.42, 1.15), (.80 + i * .14, 0, 1.08), 'PaintGrey', bevel=.01)
    M.tube([(-.8, 0, 2.0), (-.8, 0, 2.9), (-.8, .9, 3.2), (-.8, 1.6, 3.2)], .17, 'Metal', n=20, smooth_path=6)
    M.tube([(-1.7, .4, 1.0), (-1.9, .9, .6), (-1.9, 1.6, .6)], .13, 'PaintRed', n=18, smooth_path=5)
    M.box((.30, .70, 1.1), (2.35, -.55, .80), 'PaintGrey', bevel=.02)
    screen(M, .44, .28, (2.52, -.55, 1.15), (0, 0, 0), 'Screen')
    hazard(M, 1.8, .10, (2.305, 0, .16))


@job()
def WaterPump(M):
    M.cyl(1.0, .16, (0, 0, .08), 'ConcreteDark', n=40, bevel=.02)
    M.cyl(.62, 1.9, (-.15, 0, 1.12), 'PaintBlue', n=40, bevel=.05)
    M.sphere(.62, (-.15, 0, 2.05), 'PaintBlue', n=40, half=True, scale=(1, 1, .45))
    for z in (.45, 1.25, 1.95):
        M.torus(.63, .025, (-.15, 0, z), 'Metal', n=40)
    M.cyl(.17, .60, (.80, .30, .45), 'PaintTeal', rot=(90, 0, 0), n=28)
    M.cyl(.13, .20, (.80, -.08, .45), 'Metal', rot=(90, 0, 0), n=28)
    M.tube([(.80, -.20, .45), (.80, -.45, .55), (.55, -.45, 1.2), (.40, -.10, 1.5)], .07, 'PaintBlue', n=16, smooth_path=5)
    M.torus(.13, .018, (.62, -.45, 1.05), 'PaintRed', rot=(0, 60, 0), n=28)
    for i, z in enumerate((1.35, 1.65)):
        M.cyl(.08, .03, (.47, .15, z), 'PlasticWhite', rot=(0, 90, 0), n=24)
        M.box((.01, .008, .06), (.49, .15, z + .015), 'PaintRed', rot=(30 + i * 40, 0, 0), bevel=0)
    M.tube([(-.15, 0, 2.30), (-.15, 0, 3.4)], .08, 'PaintBlue', n=16)


@job()
def Armchair(M):
    M.box((.78, .80, .22), (0, 0, .24), 'Leather', bevel=.05, seg=3)
    M.box((.58, .52, .16), (.08, 0, .42), 'Leather', bevel=.06, seg=4)
    M.box((.20, .74, .60), (-.30, 0, .58), 'Leather', rot=(0, -10, 0), bevel=.07, seg=4)
    for s in (-1, 1):
        M.box((.74, .16, .42), (.02, s * .36, .40), 'Leather', bevel=.06, seg=4)
    feet(M, .30, .32, .025, .12, 'WoodDark')


@job()
def CoffeeTable(M):
    M.box((.62, 1.15, .04), (0, 0, .42), 'Wood', bevel=.012)
    M.box((.54, 1.05, .025), (0, 0, .16), 'Wood', bevel=.008)
    for sx in (-1, 1):
        for sy in (-1, 1):
            M.box((.045, .045, .42), (sx * .26, sy * .52, .21), 'MetalDark', bevel=.006)
    for i in range(3):
        M.box((.20, .28, .012), (.05, -.25 + i * .02, .448 + i * .012), ('PaintTeal', 'PaintRed', 'Paper')[i], rot=(0, 0, 10 * i), bevel=0)
    M.cyl(.038, .09, (-.10, .25, .485), 'PlasticWhite', n=18)


@job('box')
def TrashBin(M):
    M.lathe([(.12, 0), (.16, .42), (.17, .43), (.15, .43), (.115, .02), (0, .02)], (0, 0, 0), 'Plastic', n=28)
    r = random.Random(2)
    for i in range(6):
        M.sphere(.05, (r.uniform(-.07, .07), r.uniform(-.07, .07), .36 + r.uniform(0, .07)), 'Paper', n=7, smooth=False)


@job('box')
def Extinguisher(M):
    M.box((.02, .20, .50), (-.07, 0, 1.15), 'PaintWhite', bevel=.004)
    M.cyl(.065, .40, (0, 0, 1.10), 'PaintRed', n=24, bevel=.025)
    M.cyl(.02, .06, (0, 0, 1.33), 'MetalDark', n=12)
    M.box((.10, .02, .02), (.02, 0, 1.37), 'Metal', rot=(0, -15, 0), bevel=.004)
    M.tube([(.02, .02, 1.34), (.07, .07, 1.25), (.05, .08, 1.02)], .009, 'Rubber', n=8, smooth_path=4)


@job('box')
def Clock(M):
    M.cyl(.16, .04, (.02, 0, 2.5), 'Plastic', rot=(0, 90, 0), n=36)
    M.cyl(.145, .006, (.042, 0, 2.5), 'PlasticWhite', rot=(0, 90, 0), n=36)
    M.box((.004, .010, .09), (.047, 0, 2.54), 'PaintBlack', bevel=0)
    M.box((.004, .010, .12), (.049, .035, 2.54), 'PaintBlack', rot=(-40, 0, 0), bevel=0)


@job('box')
def Rug(M):
    M.box((2.4, 3.2, .012), (0, 0, .008), 'FabricRed', bevel=.004)
    M.box((2.1, 2.9, .012), (0, 0, .010), 'FabricTan', bevel=0)
    M.box((1.95, 2.75, .012), (0, 0, .012), 'FabricRed', bevel=0)


@job()
def FumeHood(M):
    M.box((.85, 1.7, .88), (0, 0, .44), 'PlasticWhite', bevel=.012)
    M.box((.90, 1.74, .05), (0, 0, .91), 'MetalDark', bevel=.008)
    for s in (-1, 1):
        M.box((.80, .06, 1.15), (0, s * .84, 1.50), 'PlasticWhite', bevel=.008)
    M.box((.05, 1.7, 1.15), (-.38, 0, 1.50), 'PlasticWhite', bevel=0)
    M.box((.85, 1.74, .30), (0, 0, 2.20), 'PlasticWhite', bevel=.012)
    M.box((.02, 1.6, .62), (.38, 0, 1.76), 'Glass', bevel=0)
    M.box((.04, 1.6, .04), (.39, 0, 1.45), 'Metal', bevel=.006)
    M.box((.50, 1.4, .02), (0, 0, 2.04), 'EmitWhite', bevel=0)
    M.lathe([(.09, 0), (.10, .02), (.03, .16), (.03, .24)], (0, -.35, .935), 'GlassGreen', n=24)
    M.sphere(.10, (.0, .30, 1.10), 'Ink', n=24)
    M.torus(.13, .012, (0, .30, 1.0), 'Metal', n=28)
    for i in range(3):
        M.cyl(.006, .10, (.12 * math.cos(i * 2.1), .30 + .12 * math.sin(i * 2.1), .97), 'Metal', n=6)
    M.cyl(.13, .9, (0, 0, 2.75), 'Metal', n=24)


@job('box')
def Specimen(M):
    """Sample jar with a sliver of ink inside, for shelves and labs."""
    M.cyl(.16, .05, (0, 0, .025), 'MetalDark', n=28)
    M.cyl(.14, .46, (0, 0, .28), 'GlassGreen', n=28)
    M.cyl(.16, .06, (0, 0, .54), 'MetalDark', n=28)
    M.tube([(0, 0, .08), (.04, .02, .18), (-.04, -.02, .28), (.03, .01, .40)], .02, 'Ink', n=10, smooth_path=4)


@job('box')
def Papers(M):
    r = random.Random(8)
    for i in range(16):
        M.box((.21, .29, .002), (r.uniform(-.7, .7), r.uniform(-.7, .7), .004 + i * .0015), 'Paper', rot=(0, 0, r.uniform(0, 180)), bevel=0)


@job()
def Couchbed(M):
    """Therapist's chaise longue."""
    M.box((1.75, .68, .14), (0, 0, .30), 'Leather', bevel=.05, seg=4)
    M.box((.60, .68, .14), (-.72, 0, .50), 'Leather', rot=(0, 38, 0), bevel=.05, seg=4)
    M.cyl(.09, .60, (-.93, 0, .72), 'Leather', rot=(90, 0, 0), n=24, bevel=.03)
    feet(M, .70, .26, .025, .22, 'WoodDark')


def _poster(tile, w, h, frame):
    def fn(M):
        if frame:
            M.box((.022, w + .05, h + .05), (.011, 0, 1.62), frame, bevel=.004)
        M.label(tile, w, h, (.024 if frame else .004, 0, 1.62))
        if not frame:
            for sy in (-1, 1):
                M.cyl(.008, .006, (.008, sy * (w / 2 - .03), 1.62 + h / 2 - .03), 'PlasticRed', rot=(0, 90, 0), n=12)
    return fn


for _i, (_t, _w, _h, _f) in enumerate(((4, .62, .62, None), (5, .62, .62, None), (6, .60, .60, 'Metal'), (7, .95, .95, 'WoodDark'), (8, .70, .70, None), (9, .60, .60, None), (10, .90, .90, 'Metal'), (12, .85, .85, 'WoodDark'), (13, .50, .50, 'Metal'), (14, .42, .42, None), (0, .32, .32, None), (3, .40, .40, None))):
    J[f'SM_Fur_Poster{_i}'] = (_poster(_t, _w, _h, _f), 'box')


if __name__ == '__main__':
    argv = sys.argv[sys.argv.index('--') + 1:] if '--' in sys.argv else []
    flt = [a for a in argv if not a.startswith('--')]
    shots = []
    for n, (fn, col) in J.items():
        if flt and not any(f in n for f in flt):
            continue
        reset()
        M = Model(n)
        fn(M)
        ob = finish(M, ao_dist=.4, ao_samples=14)
        save_asset(ob, 'Furniture', col, model=M)
        print('BUILT', n, tris(ob), [round(d, 2) for d in ob.dimensions], flush=True)
        if '--preview' in argv:
            p = os.path.join(RENDERS, 'tmp', n + '.png')
            shoot(p, ob, (1, -.7, .45), (340, 340), 1.04, 10)
            shots.append(p)
    if shots:
        contact(shots, os.path.join(RENDERS, 'furniture_sheet.png'), cols=8, size=260)
