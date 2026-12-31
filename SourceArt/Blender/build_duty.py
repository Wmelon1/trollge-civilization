"""What Directors work with: tools for emergencies, a room of their own, and the trophies on its shelf.
Pivot of everything that stands or hangs = the floor below it, front faces +X. Tools: see build_weapons.py.
Run: blender -b --python build_duty.py -- [filter] [--preview]      or  live()  inside an open Blender (scene of its own)."""
import sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import tclib
from tclib import *
from build_weapons import grip, trigger

CAT = 'Duty'
J = {}


def job(name, col='box', cat=CAT, ao=.25, uv=1.0):
    def deco(fn):
        J[name] = (fn, col, cat, ao, uv)
        return fn
    return deco


# ================================================================== tools
@job('SM_Wpn_Extinguisher', cat='Weapons', ao=.06, uv=4.5)
def Extinguisher(M):
    """A bottle carried like a rifle: grip below, valve, gauge and horn in front."""
    grip(M, 'PlasticRed', .105, 15)
    trigger(M, .042, .040, 'Metal')
    z = .118
    # the bottle
    M.lathe([(.0, -.150), (.040, -.148), (.061, -.132), (.066, -.108), (.066, .225), (.062, .258), (.046, .286), (.028, .300), (.024, .318), (.0, .318)], (0, 0, z), 'PaintRed', rot=(0, 90, 0), n=48)
    M.cyl(.0672, .006, (-.108, 0, z), 'PaintBlack', rot=(0, 90, 0), n=48, bevel=.001)
    M.cyl(.0664, .120, (.075, 0, z), 'PaintWhite', rot=(0, 90, 0), n=48, bevel=.001)
    M.cyl(.0668, .010, (.142, 0, z), 'PaintYellow', rot=(0, 90, 0), n=48, bevel=.001)
    # what to do, in pictures: three little signs on both sides
    for s in (-1, 1):
        for i in range(3):
            x = .040 + i * .034
            M.box((.024, .0012, .026), (x, s * .0672, z + .004), 'PaintBlue', bevel=0)
            M.box((.004, .0016, .016), (x - .004 + i * .003, s * .0675, z + .004), 'PaintWhite', rot=(0, 25 - i * 25, 0), bevel=0)
    # saddle that holds the bottle on the grip
    M.prism([(-.060, .040), (.085, .040), (.095, .056), (-.070, .056)], .034, (0, 0, 0), 'MetalDark', bevel=.004)
    for x in (-.048, .072):
        M.torus(.0668, .0034, (x, 0, z), 'Metal', rot=(0, 90, 0), n=44, k=8)
        M.box((.012, .010, .016), (x, 0, z - .070), 'MetalDark', bevel=.002)
    # valve, gauge, levers
    M.cyl(.024, .040, (.334, 0, z), 'Brass', rot=(0, 90, 0), n=24, bevel=.003)
    M.box((.034, .034, .034), (.366, 0, z), 'Brass', bevel=.005)
    with M.at((.352, .026, z + .008), (-90, 0, 0)):
        M.cyl(.017, .012, (0, 0, .004), 'Chrome', n=28, bevel=.002)
        M.cyl(.0145, .002, (0, 0, .011), 'PaintWhite', n=28, bevel=0)
        M.box((.0014, .011, .001), (.002, .003, .0125), 'PaintRed', rot=(0, 0, -30), bevel=0)
        M.torus(.0145, .0012, (0, 0, .0115), 'EmitGreen', n=28, k=6, arc=120)
    M.tube([(.352, 0, z + .020), (.330, 0, z + .058), (.250, 0, z + .092), (.150, 0, z + .098)], .0062, 'MetalDark', n=10, smooth_path=5, flat=1.8)
    M.tube([(.360, 0, z + .018), (.344, 0, z + .044), (.260, 0, z + .072), (.165, 0, z + .074)], .0055, 'Metal', n=10, smooth_path=5, flat=1.8)
    M.torus(.010, .0016, (.318, .010, z + .058), 'PaintYellow', rot=(90, 0, 0), n=20, k=6)
    # hose and horn
    M.tube([(.366, 0, z - .016), (.372, 0, z - .058), (.410, 0, z - .070), (.452, 0, z - .040), (.470, 0, z - .008)], .0092, 'Rubber', n=14, smooth_path=7)
    M.lathe([(.011, 0), (.013, .030), (.018, .070), (.036, .190), (.040, .200), (.036, .200), (.030, .180), (.010, .050)], (.462, 0, z), 'Plastic', rot=(0, 90, 0), n=36, closed=True)
    M.cyl(.0145, .060, (.490, 0, z), 'Rubber', rot=(0, 90, 0), n=24, bevel=.004)
    for i in range(5):
        M.torus(.0150, .0016, (.468 + i * .011, 0, z), 'Rubber', rot=(0, 90, 0), n=24, k=6)
    M.socket('Muzzle', (.672, 0, z))
    M.socket('Eye', (0, 0, .23))
    M.socket('Left', (.300, 0, .040))


@job('SM_Wpn_Wrench', cat='Weapons', ao=.05, uv=4.5)
def Wrench(M):
    """A pipe wrench, held like the crowbar."""
    M.tube([(0, 0, -.13), (0, 0, .02), (0, 0, .20), (0, 0, .30)], [.0135, .0135, .0150, .0170], 'PaintRed', n=14, smooth_path=4, flat=.62)
    M.box((.030, .021, .030), (0, 0, -.138), 'PaintRed', bevel=.008, seg=3)
    M.cyl(.0062, .040, (.001, 0, -.139), 'PaintBlack', rot=(90, 0, 0), n=16)
    for i in range(7):
        M.box((.0255, .0195, .005), (0, 0, -.082 + i * .017), 'Rubber', bevel=.002)
    # head: fixed jaw, hook jaw, nut
    M.prism([(-.020, .290), (.020, .290), (.024, .330), (.022, .372), (-.022, .372), (-.026, .330)], .030, (0, 0, 0), 'PaintRed', bevel=.005, seg=3)
    M.cyl(.0215, .026, (.004, 0, .331), 'Metal', n=30, bevel=.002)
    for a in range(18):
        with M.at((.004, 0, .331), (0, 0, a * 20)):
            M.box((.004, .003, .024), (.0212, 0, 0), 'Metal', bevel=.0008)
    M.box((.018, .017, .150), (-.004, 0, .395), 'Metal', bevel=.0025)
    M.prism([(-.016, .455), (.002, .455), (.020, .462), (.066, .462), (.074, .474), (.066, .496), (.030, .506), (-.006, .500), (-.018, .480)], .024, (0, 0, 0), 'MetalDark', bevel=.003, seg=2)
    M.prism([(.012, .372), (.060, .384), (.066, .396), (.060, .404), (.014, .404)], .026, (0, 0, 0), 'MetalDark', bevel=.002)
    for i in range(8):
        for zz, r in ((.4055, 0), (.4605, 180)):
            M.prism([(-.0026, 0), (.0026, 0), (0, .0036)], .022, (.018 + i * .0056, 0, zz), 'Metal', rot=(0, r, 0), bevel=0)
    M.socket('Muzzle', (.04, 0, .43))
    M.socket('Eye', (0, 0, .2))


# ================================================================== what breaks
@job('SM_Duty_Cabinet', ao=.12)
def Cabinet(M):
    """Beside every elevator: an extinguisher above, a wrench below."""
    w, h, d, z0 = .52, 1.10, .17, .85
    t = .018
    zc = z0 + h / 2
    M.box((t, w, h), (t / 2, 0, zc), 'PaintWhite', bevel=.002)
    for s in (-1, 1):
        M.box((d, t, h), (d / 2, s * (w / 2 - t / 2), zc), 'PaintRed', bevel=.003)
    for z in (z0 + t / 2, z0 + h - t / 2, z0 + .40):
        M.box((d, w - .01, t), (d / 2, 0, z), 'PaintRed', bevel=.003)
    # an open front with a hazard edge
    for s in (-1, 1):
        M.box((.010, .022, h), (d - .002, s * (w / 2 - .011), zc), 'PaintRed', bevel=.003)
        for i in range(9):
            M.box((.0025, .016, .055), (d + .0035, s * (w / 2 - .011), z0 + .06 + i * .122), 'PaintWhite', rot=(0, 0, 0), bevel=.001)
    M.box((.008, w - .10, .010), (.030, 0, z0 + h - .030), 'EmitWhite', bevel=.002)
    M.box((.008, w - .10, .010), (.030, 0, z0 + .372), 'EmitWhite', bevel=.002)
    # sign on top, readable from far away
    M.box((.040, w + .05, .150), (.050, 0, z0 + h + .085), 'PaintRed', bevel=.006)
    M.text('EMERGENCY', .073, (.0712, 0, z0 + h + .092), 'PaintWhite', depth=.0015)
    M.box((.012, w - .02, .012), (.076, 0, z0 + h + .018), 'EmitRed', bevel=.002)
    # upper: extinguisher on its hook
    ez = z0 + .41
    M.lathe([(0, 0), (.052, .002), (.058, .014), (.058, .345), (.052, .385), (.030, .412), (.020, .420), (.020, .440), (0, .440)], (.085, -.02, ez + .02), 'PaintRed', n=36)
    M.cyl(.0585, .10, (.085, -.02, ez + .19), 'PaintWhite', n=36, bevel=.001)
    M.cyl(.0588, .012, (.085, -.02, ez + .30), 'PaintYellow', n=36, bevel=.001)
    M.box((.040, .040, .032), (.085, -.02, ez + .474), 'Brass', bevel=.005)
    M.tube([(.088, .000, ez + .488), (.090, .060, ez + .512), (.090, .100, ez + .514)], .0055, 'MetalDark', n=8, smooth_path=4, flat=1.8)
    M.tube([(.085, -.040, ez + .470), (.090, -.100, ez + .440), (.095, -.128, ez + .330), (.095, -.128, ez + .230)], .0085, 'Rubber', n=12, smooth_path=6)
    M.lathe([(.011, 0), (.030, -.110), (.034, -.118), (.028, -.118), (.008, -.020)], (.095, -.128, ez + .235), 'Plastic', n=26, closed=True)
    M.box((.030, .150, .010), (.030, -.02, ez + .37), 'MetalDark', bevel=.002)
    # lower: wrench and a coil of tape
    with M.at((.055, -.02, z0 + .175), (0, 0, 90)):
        with M.at((0, 0, 0), (0, 62, 0), .62):
            Wrench(M)
            M.sockets.clear()
    for y in (-.13, .11):
        M.tube([(.018, y, z0 + .15), (.070, y, z0 + .15), (.078, y, z0 + .165)], .005, 'Metal', n=8, smooth_path=3)
    M.torus(.042, .016, (.070, .165, z0 + .037), 'PlasticGrey', n=30, k=10)
    M.cyl(.030, .030, (.070, .165, z0 + .037), 'Cardboard', n=26, inner=.026)


@job('SM_Duty_Pipe', ao=.15)
def Pipe(M):
    """A water pipe on the wall that has burst at the joint."""
    x, r = .085, .038
    M.cyl(r, .66, (x, 0, .33), 'PaintBlue', n=28, bevel=0)
    M.cyl(r, .72, (x, 0, 1.96), 'PaintBlue', n=28, bevel=0)
    for z in (.68, 1.02, 1.58):
        M.cyl(.062, .020, (x, 0, z), 'Metal', n=30, bevel=.003)
        M.cyl(.062, .020, (x, 0, z + .023), 'Metal', n=30, bevel=.003)
        for a in range(6):
            with M.at((x, 0, z + .012), (0, 0, a * 60)):
                M.cyl(.0075, .062, (.050, 0, 0), 'MetalDark', n=6, bevel=.001, smooth=False)
    # stop valve with its wheel
    M.lathe([(r, -.13), (.050, -.10), (.060, -.05), (.066, 0), (.060, .05), (.050, .10), (r, .13)], (x, 0, .855), 'Brass', n=30)
    M.cyl(.020, .090, (x + .085, 0, .855), 'Brass', rot=(0, 90, 0), n=20)
    M.cyl(.008, .060, (x + .150, 0, .855), 'Metal', rot=(0, 90, 0), n=14)
    with M.at((x + .165, 0, .855), (0, 90, 0)):
        M.torus(.085, .0115, (0, 0, 0), 'PaintRed', n=40, k=12)
        for a in range(5):
            with M.at((0, 0, 0), (0, 0, a * 72)):
                M.box((.080, .016, .009), (.043, 0, 0), 'PaintRed', bevel=.003)
        M.cyl(.020, .022, (0, 0, .004), 'PaintRed', n=20)
    # the burst: two torn ends that no longer meet
    for s in (-1, 1):
        n, prof = 30, []
        rr = random.Random(5 + s)
        ring0 = [(x + r * math.cos(2 * PI * i / n), r * math.sin(2 * PI * i / n), 1.045 if s < 0 else 1.580) for i in range(n)]
        zz = 1.27 if s < 0 else 1.36
        lip = []
        for i in range(n):
            a = 2 * PI * i / n
            open_ = max(0, math.cos(a)) ** 2                              # torn open towards the room
            q = r * (1 + .95 * open_ * rr.uniform(.6, 1.2))
            lip.append((x + q * math.cos(a), q * math.sin(a), zz + s * (.075 * open_ + rr.uniform(-.012, .012))))
        mid = [tuple(a * .35 + b * .65 for a, b in zip(p, q)) for p, q in zip(ring0, [(x + r * math.cos(2 * PI * i / n), r * math.sin(2 * PI * i / n), zz + s * .05) for i in range(n)])]
        rows = [ring0, mid, lip] if s < 0 else [lip, mid, ring0]
        ob = M.loft(rows, 'PaintBlue', caps=False)
        modify(ob, 'SOLIDIFY', thickness=.005, offset=-1)
        M.torus(r * 1.05, .006, (x, 0, 1.12 if s < 0 else 1.51), 'MetalRust', n=30, k=8)
    # clamps to the wall, a second thinner pipe and a gauge
    for z in (.45, 1.86):
        M.box((.050, .150, .050), (.025, 0, z), 'MetalDark', bevel=.004)
        M.torus(r + .004, .007, (x, 0, z), 'MetalDark', n=28, k=8)
    M.tube([(.045, .16, .02), (.045, .16, 2.30)], .016, 'Copper', n=14)
    for z in (.45, 1.86):
        M.box((.030, .060, .028), (.020, .16, z), 'MetalDark', bevel=.003)
    M.tube([(x, 0, 1.72), (x + .07, 0, 1.72)], .010, 'Brass', n=12)
    with M.at((x + .082, 0, 1.72), (0, 90, 0)):
        M.cyl(.046, .026, (0, 0, 0), 'Chrome', n=34, bevel=.004)
        M.cyl(.040, .002, (0, 0, .014), 'PaintWhite', n=34, bevel=0)
        M.box((.030, .003, .001), (-.010, .008, .0155), 'PaintRed', rot=(0, 0, 210), bevel=0)
    M.box((.004, .30, .11), (.004, -.26, 1.72), 'PaintBlue', bevel=.001)
    M.text('MAIN WATER', .036, (.0066, -.26, 1.72), 'PaintWhite', depth=.001)
    M.socket('Leak', (x + .05, 0, 1.315))


@job('SM_Duty_Puddle', col='none', ao=.05)
def Puddle(M):
    rr = random.Random(4)
    n = 48
    ph = [rr.uniform(0, 2 * PI) for _ in range(5)]
    R = [1 + sum(.13 / (k + 1) * math.sin((k + 2) * 2 * PI * i / n + ph[k]) for k in range(5)) for i in range(n)]
    rings = [[(q * R[i] * math.cos(2 * PI * i / n), q * R[i] * math.sin(2 * PI * i / n), z) for i in range(n)] for q, z in ((1.0, .001), (.985, .006), (.94, .009), (.5, .010), (.02, .010))]
    M.loft(rings, 'Water', caps=True)


@job('SM_Duty_Fuse', ao=.12)
def Fuse(M):
    """The switch box of the floor, wide open, with one burnt breaker."""
    w, h, d, z0 = .62, .86, .20, .95
    zc = z0 + h / 2
    M.box((.012, w, h), (.006, 0, zc), 'PaintGrey', bevel=.002)
    for s in (-1, 1):
        M.box((d, .012, h), (d / 2, s * (w / 2 - .006), zc), 'PaintGrey', bevel=.003)
        M.box((d, w, .012), (d / 2, 0, zc + s * (h / 2 - .006)), 'PaintGrey', bevel=.003)
    with M.at((d, -w / 2, zc), (0, 0, -112)):
        M.box((.014, w - .01, h - .01), (0, w / 2, 0), 'PaintGrey', bevel=.004)
        M.box((.004, .20, .20), (.0092, w / 2, .16), 'Hazard', rot=(45, 0, 0), bevel=.001)
        M.prism([(-.020, .075), (.016, .075), (.000, .012), (.026, .012), (-.022, -.082), (-.004, -.016), (-.030, -.016)], .003, (.0125, w / 2, .16), 'PaintBlack', axis='x', bevel=0)
        M.box((.018, .020, .100), (-.004, w - .045, 0), 'Chrome', bevel=.003)
    M.box((.010, w - .06, h - .06), (.040, 0, zc), 'Metal', bevel=.002)
    # rows of breakers
    rr = random.Random(9)
    for row in range(3):
        z = z0 + h - .17 - row * .215
        M.box((.020, w - .10, .014), (.052, 0, z), 'Chrome', bevel=.001)
        for i in range(10):
            y = -.225 + i * .050
            bad = row == 1 and i in (5, 6)
            M.box((.052, .044, .120), (.082, y, z), 'PaintBlack' if bad else 'PlasticWhite', bevel=.004)
            M.box((.022, .020, .034), (.114, y, z + (-.012 if rr.random() < .3 or bad else .012)), 'PaintBlack' if bad else 'PlasticBlue', rot=(0, 24 if bad else -24, 0), bevel=.003)
            M.box((.002, .006, .006), (.1085, y, z - .044), 'EmitRed' if bad or rr.random() < .15 else 'EmitGreen', bevel=0)
    # cables: tidy ones above, two that hang out
    for i in range(9):
        y = -.22 + i * .055
        M.tube([(.060, y, z0 + h - .105), (.064, y * .92, z0 + h - .055), (.060, y * .55, z0 + h - .010), (.060, y * .4, z0 + h + .14)], .0072, ('PaintBlack', 'PaintRed', 'PaintBlue', 'PaintYellow')[i % 4], n=8, smooth_path=5)
    M.cyl(.060, .40, (.066, 0, z0 + h + .28), 'PlasticGrey', n=26, bevel=.004)
    M.tube([(.100, .030, 1.36), (.190, .060, 1.30), (.250, .090, 1.16), (.262, .100, 1.03)], .0070, 'PaintRed', n=8, smooth_path=6)
    M.tube([(.100, .075, 1.36), (.180, .130, 1.28), (.225, .190, 1.12)], .0070, 'PaintYellow', n=8, smooth_path=6)
    for p in ((.262, .100, 1.022), (.225, .190, 1.112)):
        M.cyl(.0034, .026, p, 'Copper', n=8, bevel=0)
    # soot
    ob = M.box((.0015, .24, .26), (.0465, .050, 1.40), 'PaintBlack', bevel=0)
    M.socket('Spark', (.13, .05, 1.36))


# ================================================================== a room of one's own
@job('SM_Duty_Nameplate', col='none', ao=.03, uv=2.0)
def Nameplate(M):
    """Beside the door, 1.52 m up: origin in the middle of the plate."""
    M.box((.012, .460, .170), (.006, 0, 0), 'WoodDark', bevel=.005, seg=3)
    M.box((.006, .424, .134), (.0145, 0, 0), 'Brass', bevel=.0022, seg=2)
    M.box((.0016, .404, .114), (.0178, 0, 0), 'PaintBlack', bevel=.0006)
    for s in (-1, 1):
        for q in (-1, 1):
            M.cyl(.0052, .003, (.0186, s * .194, q * .049), 'Chrome', rot=(0, 90, 0), n=16, bevel=.001)


@job('SM_Duty_Desk', col='ucx', ao=.3)
def Desk(M):
    """The Director's desk. Visitors stand in front (+X), the Director sits at -X."""
    W, D, H = 1.96, .94, .765
    M.col((D, W, .06), (0, 0, H - .03))
    M.col((.05, W - .1, .66), (D / 2 - .10, 0, .36))
    top = M.box((D, W, .044), (0, 0, H - .022), 'WoodDark', bevel=.012, seg=3)
    M.box((D - .06, W - .06, .020), (0, 0, H - .054), 'WoodDark', bevel=.005)
    M.box((D - .012, W - .012, .006), (0, 0, H - .046), 'Brass', bevel=.002)
    for s in (-1, 1):
        y = s * (W / 2 - .235)
        M.col((D - .12, .42, .68), (0, y, .35))
        M.box((D - .12, .42, .640), (0, y, .380), 'WoodDark', bevel=.008)
        M.box((D - .09, .45, .060), (0, y, .032), 'WoodDark', bevel=.010)
        # drawers on the Director's side
        for i, (z, hh) in enumerate(((.620, .130), (.470, .130), (.235, .300))):
            M.box((.018, .366, hh), (-(D - .12) / 2 - .006, y, z), 'WoodDark', bevel=.006)
            M.tube([(-(D - .12) / 2 - .016, y - .055, z + .012), (-(D - .12) / 2 - .036, y - .046, z), (-(D - .12) / 2 - .036, y + .046, z), (-(D - .12) / 2 - .016, y + .055, z + .012)], .0045, 'Brass', n=8, smooth_path=4)
        # panels towards the visitor
        M.box((.012, .300, .480), ((D - .12) / 2 + .003, y, .390), 'Wood', bevel=.006)
        M.box((.012, .250, .430), ((D - .12) / 2 + .008, y, .390), 'WoodDark', bevel=.008)
    M.box((.022, W - .84, .600), (D / 2 - .10, 0, .400), 'WoodDark', bevel=.004)
    M.box((.012, W - .96, .480), (D / 2 - .086, 0, .400), 'Wood', bevel=.006)
    M.box((.012, W - 1.02, .420), (D / 2 - .081, 0, .400), 'WoodDark', bevel=.008)
    M.lathe([(0, 0), (.090, 0), (.086, .008), (.074, .010), (.070, .004), (0, .004)], (D / 2 - .072, 0, .420), 'Brass', rot=(0, 90, 0), n=48)
    M.text('TC', .078, (D / 2 - .064, 0, .420), 'Brass', depth=.003)
    z = H + .001
    # leather pad, paper, pen
    M.box((.440, .660, .006), (-.215, 0, z + .003), 'LeatherBlack', bevel=.003)
    M.box((.210, .297, .003), (-.215, -.05, z + .008), 'Paper', rot=(0, 0, 4), bevel=0)
    M.cyl(.0045, .130, (-.21, .135, z + .012), 'Gold', rot=(90, 0, 12), n=12)
    # banker's lamp
    lx, ly = .185, .690
    M.lathe([(0, 0), (.085, 0), (.088, .008), (.080, .018), (.030, .026), (.014, .040), (.010, .060), (.010, .300), (0, .305)], (lx, ly, z), 'Brass', n=40)
    M.tube([(lx, ly, z + .300), (lx - .030, ly, z + .332), (lx - .070, ly, z + .334)], .006, 'Brass', n=10, smooth_path=4)
    with M.at((lx - .070, ly, z + .318), (90, 0, 0)):
        M.lathe([(.062, -.130), (.066, -.126), (.066, .126), (.062, .130)], (0, 0, 0), 'PlasticGreen', n=28, arc=180, rot=(0, 0, 0))
        M.lathe([(.058, -.126), (.058, .126)], (0, 0, 0), 'EmitWarm', n=28, arc=180)
        M.cyl(.012, .220, (0, .020, 0), 'EmitWarm', n=14)
    for i in range(6):
        M.sphere(.0028, (lx + .020, ly - .03, z + .255 - i * .009), 'Brass', n=8)
    # screen and keyboard for the paperwork
    M.box((.180, .240, .010), (.110, -.330, z + .005), 'MetalDark', bevel=.003)
    M.box((.030, .050, .150), (.125, -.330, z + .080), 'MetalDark', bevel=.005)
    with M.at((.100, -.330, z + .270), (0, -7, 0)):
        M.box((.022, .580, .350), (0, 0, 0), 'Plastic', bevel=.006)
        M.box((.003, .550, .320), (-.0118, 0, .004), 'ScreenCode', bevel=0)
    M.box((.140, .420, .014), (-.170, -.450, z + .008), 'Plastic', rot=(0, 0, 8), bevel=.004)
    for r in range(4):
        for k in range(12):
            with M.at((-.170, -.450, z + .017), (0, 0, 8)):
                M.box((.024, .026, .005), (.045 - r * .030, -.180 + k * .0325, 0), 'PlasticGrey', bevel=.0015)
    # telephone, tray, name block, mug
    M.prism([(-.090, 0), (.090, 0), (.090, .022), (-.090, .060)], .170, (.150, .390, z), 'PaintBlack', bevel=.006)
    M.tube([(.150, .310, z + .058), (.150, .320, z + .084), (.150, .460, z + .084), (.150, .470, z + .058)], [.022, .015, .015, .022], 'PaintBlack', n=14, smooth_path=4)
    for i in range(12):
        M.box((.014, .014, .006), (.200 - (i // 3) * .021, .370 + (i % 3) * .020, z + .034 + (i // 3) * .004), 'PlasticWhite', rot=(0, 11, 0), bevel=.001)
    for i in range(3):
        M.box((.300, .220, .006), (.140, -.780, z + .010 + i * .052), 'MetalDark', bevel=.002)
        M.box((.290, .205, .012 + i * .006), (.138 + i * .004, -.780, z + .022 + i * .052), 'Paper', rot=(0, 0, 3 * i - 3), bevel=.001)
        for a in (-1, 1):
            M.box((.008, .008, .160), (.140 + a * .142, -.780 + .104, z + .080), 'MetalDark', bevel=.001) if i == 0 else None
    M.prism([(-.028, 0), (.028, 0), (.010, .052), (-.010, .052)], .320, (.380, 0, z), 'WoodDark', bevel=.003)
    with M.at((.4005, 0, z + .026), (0, -19, 0)):
        M.box((.002, .292, .036), (0, 0, 0), 'Brass', bevel=.0008)
        M.text('DIRECTOR', .026, (.0012, 0, 0), 'PaintBlack', depth=.0006)
    M.lathe([(0, 0), (.038, 0), (.041, .006), (.041, .092), (.038, .092), (.036, .010), (0, .010)], (-.060, .455, z), 'PlasticRed', n=30)
    M.torus(.026, .006, (-.060, .500, z + .048), 'PlasticRed', rot=(0, 90, 0), n=24, k=8)
    M.cyl(.0365, .002, (-.060, .455, z + .078), 'PaintBlack', n=26, bevel=0)


@job('SM_Duty_Chair', ao=.25)
def Chair(M):
    """High back, black leather, five wheels."""
    M.cyl(.030, .260, (0, 0, .270), 'Chrome', n=20)
    M.cyl(.045, .120, (0, 0, .190), 'PaintBlack', n=20, bevel=.006)
    for i in range(5):
        a = i * 2 * PI / 5
        c, s = math.cos(a), math.sin(a)
        M.tube([(0, 0, .140), (.16 * c, .16 * s, .125), (.325 * c, .325 * s, .078)], [.034, .026, .018], 'Chrome', n=10, smooth_path=3)
        for k in (-1, 1):
            M.cyl(.030, .018, (.325 * c - k * .014 * s, .325 * s + k * .014 * c, .030), 'Rubber', rot=(90, 0, math.degrees(a)), n=18, bevel=.004)
        M.cyl(.010, .050, (.325 * c, .325 * s, .060), 'Chrome', n=10)
    M.box((.300, .280, .040), (0, 0, .405), 'MetalDark', bevel=.010)
    # seat: three soft rolls
    M.box((.540, .560, .100), (.010, 0, .455), 'LeatherBlack', bevel=.046, seg=6)
    for i in range(3):
        M.box((.480, .176, .050), (.020, -.178 + i * .178, .494), 'LeatherBlack', bevel=.024, seg=5)
    # back: panels with seams
    with M.at((-.262, 0, .500), (0, -10, 0)):
        M.box((.090, .560, .780), (0, 0, .420), 'LeatherBlack', bevel=.042, seg=6)
        for r in range(4):
            for k in range(3):
                M.box((.050, .172, .166), (.040, -.176 + k * .176, .130 + r * .176), 'LeatherBlack', bevel=.024, seg=5)
        for r in range(3):
            for k in range(2):
                M.sphere(.011, (.062, -.088 + k * .176, .218 + r * .176), 'Brass', n=12, scale=(.5, 1, 1))
        M.box((.020, .480, .700), (-.045, 0, .420), 'WoodDark', bevel=.010, seg=3)
    for s in (-1, 1):
        M.tube([(-.150, s * .270, .440), (-.170, s * .325, .560), (-.100, s * .332, .690)], .015, 'Chrome', n=12, smooth_path=5)
        M.tube([(.130, s * .280, .440), (.150, s * .330, .560), (.090, s * .332, .690)], .015, 'Chrome', n=12, smooth_path=5)
        M.box((.330, .072, .040), (0, s * .332, .706), 'LeatherBlack', bevel=.019, seg=4)


SHELF = dict(w=2.04, d=.40, rows=(.86, 1.27, 1.68), cols=(-.72, -.24, .24, .72))


@job('SM_Duty_Shelf', ao=.25)
def Shelf(M):
    """Twelve places for trophies, back to the wall. The places are in TCDuty.cpp, too."""
    w, d = SHELF['w'], SHELF['d']
    H = 2.10
    M.box((d, w, .10), (0, 0, .05), 'WoodDark', bevel=.008)
    M.box((d - .02, w - .02, .640), (-.004, 0, .420), 'WoodDark', bevel=.006)
    for i in range(4):
        y = -.735 + i * .49
        M.box((.018, .460, .560), (d / 2 - .010, y, .425), 'WoodDark', bevel=.006)
        M.box((.012, .370, .470), (d / 2 + .002, y, .425), 'Wood', bevel=.006)
        M.box((.012, .320, .420), (d / 2 + .007, y, .425), 'WoodDark', bevel=.010)
        M.sphere(.013, (d / 2 + .018, y + (.195 if i % 2 == 0 else -.195), .560), 'Brass', n=16)
    M.box((d + .03, w + .03, .030), (.005, 0, .760), 'WoodDark', bevel=.010, seg=3)
    M.box((.018, w, H - .78), (-d / 2 + .009, 0, .78 + (H - .78) / 2), 'WoodDark', bevel=.002)
    for s in (-1, 1):
        M.box((d - .03, .036, H - .78), (-.012, s * (w / 2 - .018), .78 + (H - .78) / 2), 'WoodDark', bevel=.005)
        M.box((.014, .016, H - .82), (d / 2 - .022, s * (w / 2 - .018), .78 + (H - .78) / 2), 'Brass', bevel=.003)
    for i, z in enumerate(SHELF['rows']):
        if i:
            M.box((d - .04, w - .06, .024), (-.010, 0, z - .012), 'WoodDark', bevel=.004)
            M.box((.008, w - .07, .010), (d / 2 - .034, 0, z - .012), 'Brass', bevel=.002)
        else:
            M.box((d - .06, w - .08, .090), (-.012, 0, z - .045), 'WoodDark', bevel=.006)
        # a warm strip of light under the board above
        top = SHELF['rows'][i + 1] - .030 if i < 2 else H - .060
        M.box((.014, w - .12, .008), (d / 2 - .055, 0, top), 'EmitWarm', bevel=.002)
    M.box((d + .02, w + .04, .050), (0, 0, H - .010), 'WoodDark', bevel=.014, seg=3)
    M.box((d + .05, w + .07, .022), (.004, 0, H + .024), 'WoodDark', bevel=.008, seg=3)


@job('SM_Duty_Board', col='none', ao=.08)
def Board(M):
    """The plan of the day on an easel: what the briefing was about is written on it by the game."""
    for y in (-.36, .36):
        M.tube([(.00, y, 0), (-.10, y * .55, 1.86)], .018, 'Wood', n=12)
    M.tube([(-.52, 0, 0), (-.12, 0, 1.80)], .018, 'Wood', n=12)
    with M.at((-.045, 0, 1.24), (0, -3.2, 0)):
        M.box((.030, 1.120, .820), (0, 0, 0), 'Wood', bevel=.006)
        M.box((.012, 1.050, .750), (.013, 0, 0), 'PlasticWhite', bevel=.002)
        M.box((.050, .90, .016), (.032, 0, -.405), 'Wood', bevel=.004)
        for i, c in enumerate(('PaintRed', 'PaintBlue', 'PaintBlack')):
            M.cyl(.008, .120, (.040, -.28 + i * .15, -.390), c, rot=(90, 0, 0), n=12, bevel=.002)
        M.box((.024, .130, .050), (.040, .30, -.375), 'PaintBlue', bevel=.006)


# ================================================================== trophies: up to 30 cm high, on a little base with a plate
def base(M, r=.105, h=.038, square=False):
    if square:
        M.box((r * 1.7, r * 2.0, h), (0, 0, h / 2), 'WoodDark', bevel=.007, seg=3)
        M.box((r * 1.55, r * 1.85, .006), (0, 0, h + .002), 'WoodDark', bevel=.002)
        x = r * .85
    else:
        M.lathe([(0, 0), (r, 0), (r, h * .45), (r * .94, h * .62), (r * .92, h), (0, h)], (0, 0, 0), 'WoodDark', n=48, bevel=.003)
        x = r
    M.box((.004, .090 if square else .058, .018 if not square else .020), (x + (.0015 if square else .0002), 0, h * (.5 if square else .24)), 'Gold', bevel=.0008)
    return h


@job('SM_Tro_Raid', col='none', ao=.05, uv=3.0)
def TroRaid(M):
    """The office stood: a shield with the marks of claws, two rounds crossed behind it."""
    h = base(M, .110, .036)
    for s in (-1, 1):
        with M.at((-.016, 0, h + .128), (s * 38, 0, 0)):
            M.lathe([(0, -.120), (.0135, -.120), (.0145, -.112), (.0135, -.106), (.0140, .020), (.0095, .042), (.0095, .058), (.0055, .098), (.0008, .122), (0, .122)], (0, 0, 0), 'Brass', n=22)
            M.lathe([(.0097, .052), (.0056, .098), (.0008, .1225)], (0, 0, 0), 'Copper', n=22)
    pts = [(-.082, .246), (0, .262), (.082, .246), (.082, .140), (.070, .088), (.040, .048), (0, .022), (-.040, .048), (-.070, .088), (-.082, .140)]
    body = M.prism(pts, .022, (.010, 0, h - .008), 'Gold', axis='x', bevel=.006, seg=3)
    cut = []
    for i in range(3):
        cut.append(M.prism([(-.004, -.095), (.0060, -.010), (.0045, .090), (-.0050, .015)], .030, (.022, -.030 + i * .029, h + .142), 'Gold', rot=(-18, 0, 0), axis='x', bevel=0))
    M.cut(body, *cut)
    inner = [(p[0] * .80, .145 + (p[1] - .145) * .80) for p in pts]
    M.prism(inner, .010, (.012, 0, h - .008), 'PaintRed', axis='x', bevel=.002)


@job('SM_Tro_Mission', col='none', ao=.05, uv=3.0)
def TroMission(M):
    """A globe with a flag where you have been."""
    h = base(M)
    M.lathe([(0, 0), (.030, 0), (.012, .016), (.009, .050), (0, .052)], (0, 0, h), 'Gold', n=28)
    with M.at((0, 0, h + .145), (0, 0, 0)):
        M.sphere(.074, (0, 0, 0), 'PaintNavy', n=48)
        rr = random.Random(12)
        for k in range(7):
            a, b = rr.uniform(0, 2 * PI), rr.uniform(-.9, .9)
            c = Vector((math.cos(a) * math.cos(b), math.sin(a) * math.cos(b), math.sin(b)))
            t = c.cross(Vector((0, 0, 1))).normalized()
            u = c.cross(t)
            n = 16
            sz = rr.uniform(.28, .52)
            blob = []
            for i in range(n):
                q = 2 * PI * i / n
                rad = sz * (1 + .35 * math.sin(2 * q + a) + .20 * math.sin(3 * q + b * 9))
                blob.append(c + (t * math.cos(q) + u * math.sin(q) * .7) * rad)
            rows = [[tuple((c * (1 - s) + p * s).normalized() * (.0752 + .0012 * (1 - s))) for p in blob] for s in (1.0, .7, .4, .08)]
            M.loft(rows, 'Gold', caps=True)
        with M.at((0, 0, 0), (0, 23, 0)):
            M.torus(.088, .0042, (0, 0, 0), 'Gold', rot=(90, 0, 0), n=56, k=10, arc=360)
            for s in (-1, 1):
                M.cyl(.0045, .020, (0, 0, s * .082), 'Gold', n=14)
        M.tube([(.045, .010, .058), (.078, .018, .108)], .0020, 'Chrome', n=8)
        with M.at((.078, .018, .108), (0, 0, 0)):
            M.prism([(0, 0), (.040, -.011), (0, -.026)], .002, (0, 0, 0), 'PaintRed', rot=(0, 0, 60), bevel=0)


@job('SM_Tro_Reclaim', col='none', ao=.05, uv=3.0)
def TroReclaim(M):
    """The key of an office that is lived in again, on a piece of its wall."""
    h = base(M, .105, .036, True)
    ob = M.box((.110, .150, .070), (0, 0, h + .036), 'Concrete', rot=(0, 0, 8), bevel=.004)
    modify(ob, 'SUBSURF', levels=3, render_levels=3, subdivision_type='SIMPLE')
    displace_noise(ob, .010, 26, 3, 3)
    for y in (-.03, .035):
        M.cyl(.004, .060, (-.010, y, h + .078), 'MetalRust', rot=(12, 8 * (1 if y > 0 else -2), 0), n=10)
    with M.at((.012, 0, h + .150), (0, -8, 0)):
        with M.at((0, 0, 0), (28, 0, 0)):
            M.torus(.030, .0075, (0, 0, .062), 'Gold', rot=(0, 90, 0), n=40, k=12)
            for s in (-1, 1):
                M.torus(.0125, .0052, (0, s * .024, .030), 'Gold', rot=(0, 90, 0), n=28, k=10)
            M.tube([(0, 0, .034), (0, 0, -.098)], .0070, 'Gold', n=16)
            for z in (.020, .010, -.066):
                M.torus(.0085, .0030, (0, 0, z), 'Gold', n=22, k=8)
            for k, (z, L) in enumerate(((-.094, .030), (-.080, .020), (-.070, .026))):
                M.box((.008, L, .0085), (0, L / 2, z), 'Gold', bevel=.0015)


@job('SM_Tro_Tangled', col='none', ao=.05, uv=3.0)
def TroTangled(M):
    """The face of a Tangled one, small enough to like, on a plaque."""
    import build_trollge as BT
    h = base(M, .110, .036)
    M.tube([(-.030, 0, h), (-.030, 0, h + .040)], .012, 'Gold', n=16)
    plaque = [(-.088, .040), (.088, .040), (.104, .070), (.104, .220), (.070, .252), (0, .262), (-.070, .252), (-.104, .220), (-.104, .070)]
    M.prism(plaque, .018, (-.030, 0, h), 'WoodDark', axis='x', bevel=.007, seg=3)
    M.prism([(p[0] * .92, .150 + (p[1] - .150) * .92) for p in plaque], .006, (-.0205, 0, h), 'Gold', axis='x', bevel=.002)
    M.prism([(p[0] * .87, .150 + (p[1] - .150) * .87) for p in plaque], .006, (-.0190, 0, h), 'PaintRed', axis='x', bevel=.002)
    face = BT.sculpt_head('p1', 2.1 / 802, 13, .036, .040, .0036, BT.relief_p1, 26000, 12)
    lo = [min(v.co[i] for v in face.data.vertices) for i in range(3)]
    hi = [max(v.co[i] for v in face.data.vertices) for i in range(3)]
    k = .170 / (hi[2] - lo[2])
    mid = [(a + b) / 2 for a, b in zip(lo, hi)]
    face.data.transform(M._xf[-1] @ Matrix.Translation((-.004, 0, h + .152)) @ Matrix.Scale(k, 4) @ Matrix.Translation((-mid[0], -mid[1], -mid[2])))
    M.parts.append(face)
    face['keep_uv'] = 1
    # the tangle around it
    rr = random.Random(3)
    for i in range(16):
        a = rr.uniform(0, 2 * PI)
        p = [(-.006 + rr.uniform(-.004, .008), .072 * math.cos(a + j * .5) * rr.uniform(.85, 1.2), h + .152 + .090 * math.sin(a + j * .5) * rr.uniform(.85, 1.15)) for j in range(5)]
        M.tube(p, [.0030, .0046, .0050, .0040, .0016], 'Ink', n=8, smooth_path=5)


@job('SM_Tro_Capture', col='none', ao=.05, uv=3.0)
def TroCapture(M):
    """Something small and docile in a jar. It looks at you."""
    import build_trollge as BT
    h = base(M, .100, .036)
    M.cyl(.082, .018, (0, 0, h + .009), 'MetalDark', n=44, bevel=.004)
    M.cyl(.082, .022, (0, 0, h + .222), 'MetalDark', n=44, bevel=.005)
    M.lathe([(0, .012), (.026, .012), (.016, .022), (0, .024)], (0, 0, h + .222), 'Gold', n=28)
    M.torus(.0765, .0020, (0, 0, h + .021), 'EmitCyan', n=48, k=8)
    M.torus(.0765, .0020, (0, 0, h + .208), 'EmitCyan', n=48, k=8)
    for i in range(3):
        a = PI + (i - 1) * 1.1
        M.tube([(.080 * math.cos(a), .080 * math.sin(a), h + .010), (.080 * math.cos(a), .080 * math.sin(a), h + .222)], .0038, 'Metal', n=10)
    # the little one: a robe of ink and the flat face
    M.lathe([(0, 0), (.036, 0), (.034, .010), (.024, .045), (.019, .080), (.021, .098), (.012, .110), (0, .112)], (0, 0, h + .020), 'Ink', n=30)
    face = BT.sculpt_head('p1', 2.1 / 802, 13, .036, .040, .0036, BT.relief_p1, 16000, 12)
    lo = [min(v.co[i] for v in face.data.vertices) for i in range(3)]
    hi = [max(v.co[i] for v in face.data.vertices) for i in range(3)]
    k = .068 / (hi[2] - lo[2])
    mid = [(a + b) / 2 for a, b in zip(lo, hi)]
    face.data.transform(M._xf[-1] @ Matrix.Translation((.004, 0, h + .156)) @ Matrix.Scale(k, 4) @ Matrix.Translation((-mid[0], -mid[1], -mid[2])))
    M.parts.append(face)
    face['keep_uv'] = 1


@job('SM_Tro_Fix', col='none', ao=.05, uv=3.0)
def TroFix(M):
    """Fire, water, sparks: a golden extinguisher and wrench."""
    h = base(M)
    M.lathe([(0, 0), (.034, .001), (.038, .010), (.038, .140), (.034, .160), (.020, .174), (.013, .178), (.013, .188), (0, .188)], (0, .018, h), 'Gold', n=40)
    M.cyl(.0384, .034, (0, .018, h + .075), 'PaintRed', n=40, bevel=.0006)
    M.box((.024, .024, .018), (0, .018, h + .196), 'Gold', bevel=.004)
    M.tube([(.002, .026, h + .203), (.004, .052, h + .222), (.004, .076, h + .224)], .0036, 'Gold', n=10, smooth_path=4, flat=1.8)
    M.tube([(.004, .006, h + .196), (.020, -.014, h + .184), (.040, -.018, h + .140), (.044, -.016, h + .092)], .0050, 'Gold', n=12, smooth_path=6)
    M.lathe([(.006, 0), (.015, -.050), (.017, -.054), (.014, -.054), (.004, -.010)], (.044, -.016, h + .096), 'Gold', n=22, closed=True)
    with M.at((-.012, -.052, h + .070), (8, 0, 0), .40):
        n0 = len(M.parts)
        Wrench(M)
        M.sockets.clear()
        for ob in M.parts[n0:]:
            ob.data.materials.clear()
            ob.data.materials.append(mat('Gold'))


@job('SM_Tro_Medic', col='none', ao=.05, uv=3.0)
def TroMedic(M):
    """Lives saved: a golden heart with a bandage and a red cross."""
    h = base(M)
    M.tube([(0, 0, h), (0, 0, h + .050)], .0065, 'Gold', n=16)
    M.torus(.012, .003, (0, 0, h + .006), 'Gold', n=26, k=8)

    def heart(u, v):
        a = 2 * PI * u
        x = 16 * math.sin(a) ** 3 / 17
        y = (13 * math.cos(a) - 5 * math.cos(2 * a) - 2 * math.cos(3 * a) - math.cos(4 * a)) / 17
        k = math.sin(PI * v) ** .55
        return (.034 * -math.cos(PI * v), .086 * x * k, .090 * (y * k + .10 * (1 - k)) + h + .148)
    ob = M.grid(heart, 72, 22, 'Gold')
    bm = bmesh.new()
    bm.from_mesh(ob.data)
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=.0004)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.to_mesh(ob.data)
    bm.free()
    with M.at((.0335, .028, h + .160), (0, 6, 8)):
        M.box((.008, .040, .013), (0, 0, 0), 'PaintRed', bevel=.0015)
        M.box((.008, .013, .040), (0, 0, 0), 'PaintRed', bevel=.0015)
    with M.at((.0290, -.030, h + .128), (-38, 0, 0)):
        M.box((.0060, .074, .021), (0, 0, 0), 'FabricTan', bevel=.003, seg=3)
        M.box((.0070, .026, .019), (.0005, 0, 0), 'FabricWhite', bevel=.002)
        for s in (-1, 1):
            for i in range(6):
                M.sphere(.0011, (.0032, s * (.020 + (i % 3) * .005), -.004 + (i // 3) * .008), 'Plastic', n=6)


@job('SM_Tro_Work', col='none', ao=.05, uv=3.0)
def TroWork(M):
    """Paperwork, faithfully done: the golden stapler."""
    h = base(M, .105, .036, True)
    with M.at((0, 0, h + .004), (0, 0, 68), 1.05):
        M.prism([(-.088, 0), (.092, 0), (.096, .006), (.090, .012), (-.086, .014), (-.092, .008)], .038, (0, 0, 0), 'Gold', bevel=.003, seg=3)
        M.box((.018, .022, .003), (.074, 0, .0135), 'Chrome', bevel=.001)
        M.cyl(.0070, .044, (-.074, 0, .026), 'Gold', rot=(90, 0, 0), n=20)
        for y in (-1, 1):
            M.prism([(-.090, .006), (-.050, .006), (-.056, .046), (-.068, .056), (-.086, .050)], .004, (0, y * .0185, 0), 'Gold', bevel=.0012)
        with M.at((-.074, 0, .026), (0, -7, 0)):
            M.box((.158, .017, .014), (.080, 0, .000), 'Chrome', bevel=.0015)
            M.prism([(-.012, .002), (.166, .002), (.174, .012), (.170, .028), (.130, .040), (.030, .040), (-.008, .028)], .031, (0, 0, 0), 'Gold', bevel=.007, seg=4)
            M.box((.060, .0322, .010), (.084, 0, .022), 'PaintBlack', bevel=.002)
    for i in range(5):
        M.box((.100, .070, .0012), (-.012, .050 - i * .001, h + .003 + i * .0013), 'Paper', rot=(0, 0, 12 + i * 5), bevel=0)


@job('SM_Tro_Listen', col='none', ao=.05, uv=3.0)
def TroListen(M):
    """Whoever knocked was heard: a pair of scales."""
    h = base(M)
    M.lathe([(0, 0), (.036, 0), (.030, .008), (.012, .016), (.0075, .040), (.0068, .100), (.0105, .110), (.0068, .120), (.0060, .190), (.010, .202), (.004, .214), (0, .216)], (0, 0, h), 'Gold', n=30)
    with M.at((0, 0, h + .196), (7, 0, 0)):
        M.tube([(0, -.100, -.004), (0, -.050, .006), (0, 0, .002), (0, .050, .006), (0, .100, -.004)], [.0024, .0042, .0060, .0042, .0024], 'Gold', n=12, smooth_path=5)
    for s in (-1, 1):
        z = h + .192 + s * .0123
        y = s * .0993
        M.sphere(.0046, (0, y, z), 'Gold', n=14)
        pz = z - .088
        for a in range(3):
            q = a * 2 * PI / 3 + .4
            M.tube([(0, y, z - .003), (.033 * math.cos(q), y + .033 * math.sin(q), pz)], .0009, 'Gold', n=6)
        M.lathe([(0, -.014), (.018, -.012), (.031, -.003), (.036, .002), (.036, .0035), (.030, -.001), (.017, -.0095), (0, -.0115)], (0, y, pz), 'Gold', n=34)
    # a heart weighs more than a rule book
    M.box((.018, .026, .006), (0, -.0993, h + .192 - .0123 - .088 - .004), 'PaintRed', rot=(0, 0, 20), bevel=.001)
    M.sphere(.0085, (.002, .0993 - .006, h + .192 + .0123 - .088 - .001), 'PaintRed', n=16)
    M.sphere(.0085, (.002, .0993 + .006, h + .192 + .0123 - .088 - .001), 'PaintRed', n=16)


@job('SM_Tro_Radio', col='none', ao=.05, uv=3.0)
def TroRadio(M):
    """Somebody answered: a golden microphone."""
    h = base(M)
    M.tube([(0, 0, h), (0, 0, h + .070)], .0070, 'Gold', n=18)
    M.lathe([(0, 0), (.030, 0), (.024, .008), (.008, .014), (0, .015)], (0, 0, h), 'Gold', n=28)
    with M.at((0, 0, h + .150), (0, -8, 0)):
        prof = [(0, -.070), (.026, -.068), (.041, -.054), (.047, -.030), (.047, .034), (.042, .054), (.027, .068), (0, .071)]
        M.lathe(prof, (0, 0, 0), 'MetalDark', n=44)
        for i in range(-4, 5):
            a = i * 17
            with M.at((0, 0, 0), (0, 0, a)):
                M.tube([(.046, 0, -.052), (.0515, 0, -.028), (.0515, 0, .032), (.045, 0, .053)], .0030, 'Gold', n=8, smooth_path=4)
        M.torus(.0480, .0052, (0, 0, .002), 'Gold', n=48, k=10)
        for z in (-.060, .060):
            M.torus(.036, .0040, (0, 0, z), 'Gold', n=44, k=8)
        M.box((.004, .030, .012), (.0525, 0, .002), 'EmitRed', bevel=.001)


# ================================================================== building
def build(name):
    fn, col, cat, ao, uv = J[name]
    if name in ('SM_Tro_Tangled', 'SM_Tro_Capture'):
        import build_trollge as BT
        for v in vars(BT).values():                                   # materials of a scene that has been closed
            if isinstance(v, dict) and v and all(isinstance(x, bpy.types.Material) for x in v.values() if x is not None):
                v.clear()
    M = Model(name)
    fn(M)
    faces = name in ('SM_Tro_Tangled', 'SM_Tro_Capture')
    ob = finish(M, uv_scale=uv, ao_dist=ao, ao_samples=16)
    if faces:
        at = ob.data.attributes.get('backf')                          # the skin of a Trollge needs to know where its back is
        if at:
            f = np.zeros(len(ob.data.vertices), np.float32)
            at.data.foreach_get('value', f)
            bake_masks(ob, f, 12, ao)
    return ob, M, col, cat


def live(names=None, export=False, scene='Directors at work'):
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
                ob, M, col, cat = build(n)
                if export:
                    save_asset(ob, cat, col, model=M, precision=8 if n.startswith('SM_Tro') or 'Nameplate' in n else None)
                out[n] = (tris(ob), [round(d, 2) for d in ob.dimensions])
                if at is None:
                    k = list(J).index(n)
                    tro = n.startswith('SM_Tro')
                    at = Vector((2.0, -1.2 + (k - 11) * .32, .8)) if tro else Vector((-(k // 6) * 2.6, (k % 6) * 2.4 - 6, .9 if n.startswith('SM_Wpn') or 'Nameplate' in n else 0))
                ob.location = at
            except Exception:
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
        ob, M, col, cat = build(n)
        save_asset(ob, cat, col, model=M, precision=8 if n.startswith('SM_Tro') or 'Nameplate' in n else None)
        print('BUILT', n, tris(ob), [round(d, 3) for d in ob.dimensions], flush=True)
        if '--preview' in argv:
            p = os.path.join(RENDERS, 'tmp', n + '.png')
            view = (.35, -1, .28) if n.startswith('SM_Wpn') else (1, .55, .35) if n.startswith('SM_Tro') else (1, -.6, .4)
            shoot(p, ob, view, (560, 460), 1.03, 16, ground=not n.startswith('SM_Wpn'))
            shots.append(p)
    if shots:
        contact(shots, os.path.join(RENDERS, 'duty_sheet.png'), cols=5, size=560)
