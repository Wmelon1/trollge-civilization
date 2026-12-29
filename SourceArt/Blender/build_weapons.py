"""First-person quality weapons. Origin = centre of the right-hand grip, +X = barrel, +Z = up. Sockets: Muzzle, Eye (sight line), Left (support hand).
Run: blender -b --python build_weapons.py -- [filter] [--preview]"""
import sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from tclib import *

J = {}
G, P, D = 'Gunmetal', 'Plastic', 'MetalDark'


def job(fn):
    J[fn.__name__] = fn
    return fn


def grip(M, m=P, h=.105, tilt=17, w=.030, d=.046, tex=True):
    """Pistol grip centred on the origin."""
    with M.at((0, 0, 0), (0, -tilt, 0)):
        M.prism([(-.022, -h / 2), (.020, -h / 2), (.024, -h * .15), (.019, .010), (.024, h * .32), (.020, h / 2), (-.022, h / 2), (-.029, h * .25), (-.024, 0)], w, (0, 0, 0), m, bevel=.007, seg=3)
        M.box((d + .004, w + .003, .006), (-.001, 0, -h / 2 + .002), m, bevel=.002)
        if tex:
            for s in (-1, 1):
                for i in range(7):
                    M.box((.030, .0014, .0024), (-.002, s * (w / 2 + .0002), -.036 + i * .0095), m, rot=(0, 8, 0), bevel=0)


def trigger(M, x=.045, z=.040, m=D):
    M.tube([(x - .024, 0, z), (x - .020, 0, z - .030), (x + .012, 0, z - .034), (x + .034, 0, z - .026), (x + .036, 0, z + .002)], .0030, m, n=8, smooth_path=3, flat=1.7)
    M.tube([(x + .004, 0, z + .004), (x + .008, 0, z - .010), (x + .004, 0, z - .023)], .0030, D, n=8, smooth_path=3)


def rail(M, x0, x1, z, y=0, m=G, rot=0):
    """Picatinny rail."""
    with M.at((0, y, z), (rot, 0, 0)):
        L = x1 - x0
        M.box((L, .0155, .006), ((x0 + x1) / 2, 0, .003), m, bevel=.0008)
        n = int(L / .010)
        for i in range(n):
            M.box((.0052, .0212, .0046), (x0 + (i + .5) * L / n, 0, .0075), m, bevel=.0008, seg=1)


def tubeX(M, r, x0, x1, z, m=G, y=0, n=24, inner=0, r2=None, bevel=.0012):
    M.cyl(r, x1 - x0, ((x0 + x1) / 2, y, z), m, rot=(0, 90, 0), n=n, inner=inner, r2=r2, bevel=bevel)


def reddot(M, x, z):
    """Open holographic sight: you look straight through the frame, the reticle floats in the window."""
    M.box((.058, .030, .010), (x, 0, z + .005), G, bevel=.002)
    M.box((.050, .034, .006), (x, 0, z + .012), P, bevel=.002)
    for s in (-1, 1):
        M.prism([(-.022, .012), (.022, .012), (.020, .046), (-.012, .050), (-.020, .044)], .0028, (x, s * .0205, z), G, bevel=.0010)
        M.cyl(.0032, .0022, (x + .010, s * .0222, z + .020), D, rot=(90, 0, 0), n=12, bevel=.0005)
    M.prism([(-.014, .0488), (.020, .0455), (.020, .0485), (-.013, .0518)], .0430, (x, 0, z), G, bevel=.0010)
    M.box((.0016, .0385, .0320), (x + .014, 0, z + .031), 'GlassSight', rot=(0, -8, 0), bevel=0)
    M.sphere(.00055, (x + .0118, 0, z + .033), 'EmitRed', n=8)
    M.torus(.0052, .00016, (x + .0118, 0, z + .033), 'EmitRed', rot=(0, 90, 0), n=40)
    for a in range(4):
        M.box((.0003, .0003, .0018), (x + .0118, .0063 * math.cos(a * PI / 2), z + .033 + .0063 * math.sin(a * PI / 2)), 'EmitRed', rot=(90 - a * 90, 0, 0), bevel=0)
    M.cyl(.0052, .010, (x - .012, -.0235, z + .016), D, rot=(90, 0, 0), n=16)
    M.socket('Eye', (x, 0, z + .033))


def mag(M, x, z, w=.022, d=.060, L=.155, curve=.030, m=G, ribs=5):
    pts = []
    n = 9
    R = []
    for i in range(n):
        t = i / (n - 1)
        cx = x + curve * t * t
        zz = z - L * t
        a = math.atan2(2 * curve * t, L)
        q = []
        for u, v in ((-1, -1), (1, -1), (1, 1), (-1, 1)):
            q.append((cx + u * d / 2 * math.cos(a), v * w / 2, zz + u * d / 2 * math.sin(a)))
        R.append(q)
    M.loft(R, m, smooth=False, bevel=.003)
    for i in range(ribs):
        t = .30 + i * .13
        for s in (-1, 1):
            M.box((d * .72, .0016, .0042), (x + curve * t * t, s * w / 2, z - L * t), m, rot=(0, -math.degrees(math.atan2(2 * curve * t, L)), 0), bevel=.0006, seg=1)
    M.box((d + .008, w + .006, .010), (x + curve + .001, 0, z - L - .003), P, rot=(0, -math.degrees(math.atan2(2 * curve, L)), 0), bevel=.003)


def screws(M, pts, r=.0032):
    for x, y, z in pts:
        s = 1 if y > 0 else -1
        M.cyl(r, .0022, (x, y, z), D, rot=(90, 0, 0), n=14, bevel=.0005)
        M.box((r * 1.5, .0008, .0008), (x, y + s * .0011, z), 'Rubber', rot=(0, 30, 0), bevel=0)


@job
def Rifle(M):
    grip(M)
    trigger(M)
    M.prism([(-.075, .038), (.128, .038), (.132, .066), (-.092, .066), (-.092, .050)], .031, (0, 0, 0), G, bevel=.0035)
    M.prism([(-.094, .066), (.168, .066), (.168, .100), (-.082, .100), (-.094, .092)], .033, (0, 0, 0), G, bevel=.004)
    M.prism([(.050, .008), (.124, .012), (.130, .044), (.048, .044)], .030, (0, 0, 0), G, bevel=.004)
    mag(M, .086, .012, m=G)
    rail(M, -.080, .455, .100)
    M.box((.060, .002, .019), (.055, -.0170, .083), D, bevel=.001)
    M.box((.052, .002, .013), (.055, -.0178, .083), 'Metal', bevel=.001)
    M.cyl(.0065, .013, (-.018, -.020, .086), G, rot=(90, 0, 0), n=16)
    M.box((.030, .040, .006), (-.088, 0, .096), G, bevel=.002)
    M.box((.022, .0024, .007), (-.012, .0165, .052), D, rot=(0, 20, 0), bevel=.001)
    M.cyl(.006, .004, (-.012, .0170, .052), D, rot=(90, 0, 0), n=16)
    screws(M, [(.012, s * .0162, .046) for s in (-1, 1)] + [(-.070, s * .0162, .046) for s in (-1, 1)] + [(.120, s * .0162, .050) for s in (-1, 1)])
    # handguard
    M.cyl(.0245, .285, (.312, 0, .083), P, rot=(0, 90, 0), n=8, bevel=.003, smooth=False)
    for rot in (90, 180, 270):
        rail(M, .185, .440, .083 if rot != 180 else .083, 0, G, 0) if False else None
    for s in (-1, 1):
        rail(M, .205, .440, .083, s * .0225, G, -s * 90)
        for i in range(6):
            M.box((.022, .0016, .0055), (.215 + i * .040, s * .0212, .070), 'Rubber', bevel=0)
    rail(M, .205, .440, .0605, 0, G, 180)
    tubeX(M, .0085, .445, .610, .083, G)
    M.box((.022, .024, .030), (.480, 0, .086), G, bevel=.003)
    tubeX(M, .0045, .30, .480, .100, G)
    M.prism([(.468, .098), (.492, .098), (.484, .142), (.476, .142)], .006, (0, 0, 0), G, bevel=.001)
    tubeX(M, .0125, .605, .655, .083, G, n=20)
    for i in range(5):
        a = i * PI / 5
        M.box((.030, .026, .0026), (.632, 0, .083), 'Rubber', rot=(math.degrees(a), 0, 0), bevel=0)
    tubeX(M, .0050, .6545, .6560, .083, 'Rubber', bevel=0)
    # stock
    tubeX(M, .0145, -.250, -.090, .080, G)
    M.prism([(-.335, -.030), (-.318, -.030), (-.205, .046), (-.150, .050), (-.150, .098), (-.330, .100), (-.338, .090)], .034, (0, 0, 0), P, bevel=.006)
    M.box((.012, .036, .132), (-.340, 0, .036), 'Rubber', bevel=.004)
    M.box((.030, .038, .010), (-.185, 0, .042), P, bevel=.003)
    # vertical foregrip
    M.lathe([(.013, -.085), (.0155, -.075), (.0135, -.045), (.0155, -.010), (.0135, 0)], (.300, 0, .053), P, n=18)
    reddot(M, .030, .1095)
    M.box((.045, .020, .022), (.395, .035, .083), 'PaintTan', bevel=.003)
    M.cyl(.0085, .006, (.420, .035, .083), 'EmitWhite', rot=(0, 90, 0), n=16)
    M.socket('Muzzle', (.660, 0, .083))
    M.socket('Left', (.300, 0, .020))


@job
def Pistol(M):
    grip(M, P, .112, 14, .029, .050)
    trigger(M, .040, .042, P)
    M.prism([(-.040, .036), (.140, .036), (.142, .056), (-.052, .056)], .027, (0, 0, 0), P, bevel=.003)
    M.prism([(-.062, .056), (.146, .056), (.146, .084), (.138, .090), (-.056, .090), (-.062, .084)], .0265, (0, 0, 0), G, bevel=.0035)
    for s in (-1, 1):
        for i in range(6):
            M.box((.0030, .0014, .024), (-.050 + i * .0068, s * .0132, .073), D, rot=(0, 12, 0), bevel=0)
            if i < 4:
                M.box((.0030, .0014, .020), (.110 + i * .0068, s * .0132, .072), D, rot=(0, 12, 0), bevel=0)
        M.box((.030, .003, .0055), (-.012, s * .0145, .050), D, bevel=.001)
    M.box((.046, .010, .003), (.040, -.0085, .0895), D, bevel=.001)
    tubeX(M, .0072, .140, .152, .073, 'Metal', n=20)
    tubeX(M, .0046, .1515, .1530, .073, 'Rubber', bevel=0)
    M.box((.010, .018, .008), (-.050, 0, .094), G, bevel=.0015)
    for s in (-1, 1):
        M.sphere(.0014, (-.0553, s * .0055, .0955), 'EmitGreen', n=8)
    M.box((.008, .005, .008), (.134, 0, .094), G, bevel=.001)
    M.sphere(.0014, (.1298, 0, .0955), 'EmitGreen', n=8)
    for i in range(4):
        M.box((.0040, .0225, .0030), (.090 + i * .011, 0, .0345), P, bevel=.0006, seg=1)
    M.box((.056, .031, .010), (-.013, 0, -.060), P, rot=(0, -14, 0), bevel=.003)
    screws(M, [(.010, s * .0136, .044) for s in (-1, 1)])
    M.socket('Muzzle', (.155, 0, .073))
    M.socket('Eye', (-.05, 0, .0985))
    M.socket('Left', (.010, .02, -.01))


@job
def SMG(M):
    grip(M, P, .115, 8, .032, .056)
    trigger(M, .046, .040, P)
    M.prism([(-.115, .038), (.190, .038), (.200, .050), (.200, .098), (.180, .108), (-.105, .108), (-.120, .095)], .040, (0, 0, 0), P, bevel=.007, seg=3)
    M.box((.150, .043, .016), (.05, 0, .062), G, bevel=.003)
    rail(M, -.095, .180, .108)
    M.box((.046, .026, .080), (.002, 0, -.078), G, rot=(0, -8, 0), bevel=.003)
    M.box((.054, .031, .008), (.008, 0, -.120), P, rot=(0, -8, 0), bevel=.002)
    M.box((.050, .002, .018), (.040, -.0205, .086), D, bevel=.001)
    tubeX(M, .0115, .195, .300, .080, G, n=20)
    tubeX(M, .0190, .295, .425, .080, P, n=24)
    for i in range(4):
        tubeX(M, .0197, .315 + i * .027, .320 + i * .027, .080, D, n=24, bevel=0)
    tubeX(M, .0060, .4245, .4260, .080, 'Rubber', bevel=0)
    for s in (-1, 1):
        tubeX(M, .0050, -.290, -.100, .092, 'Metal', y=s * .015, n=12)
        rail(M, .110, .180, .080, s * .020, P, -s * 90)
    M.box((.014, .036, .105), (-.292, 0, .060), 'Rubber', bevel=.004)
    M.prism([(.115, .040), (.165, .040), (.158, -.040), (.128, -.040)], .026, (0, 0, 0), P, bevel=.006, seg=3)
    reddot(M, .025, .1175)
    M.box((.014, .030, .006), (-.118, 0, .101), D, bevel=.002)
    screws(M, [(x, s * .0205, .048) for x in (-.09, .02, .17) for s in (-1, 1)])
    M.socket('Muzzle', (.428, 0, .080))
    M.socket('Left', (.140, 0, .0))


@job
def Shotgun(M):
    W = 'WoodDark'
    M.prism([(-.024, .034), (.150, .034), (.156, .048), (.156, .088), (.140, .096), (-.030, .096), (-.044, .080)], .036, (0, 0, 0), G, bevel=.005)
    M.box((.070, .002, .024), (.090, -.0186, .074), D, bevel=.001)
    trigger(M, .038, .034, G)
    # semi-pistol stock
    prof = [(-.018, .088), (-.055, .080), (-.120, .062), (-.340, .052), (-.352, .040), (-.346, -.078), (-.330, -.084), (-.150, .000), (-.080, .006), (-.020, -.045), (.012, -.052), (.022, -.040), (-.006, .034)]
    M.prism(prof, .036, (0, 0, 0), W, bevel=.011, seg=4)
    for s in (-1, 1):
        for i in range(8):
            M.box((.040, .0012, .0016), (-.022, s * .0182, -.030 + i * .008), 'Rubber', rot=(0, 30, 0), bevel=0)
    M.box((.016, .038, .128), (-.352, 0, -.018), 'Rubber', rot=(0, 3, 0), bevel=.005)
    tubeX(M, .0122, .150, .690, .080, G, n=24)
    tubeX(M, .0128, .150, .600, .052, G, n=24)
    tubeX(M, .0145, .598, .618, .052, G, n=24)
    M.box((.016, .020, .048), (.560, 0, .067), G, bevel=.004)
    tubeX(M, .0098, .6895, .6910, .080, 'Rubber', bevel=0)
    # pump
    M.lathe([(.020, 0), (.0245, .010), (.0245, .150), (.021, .165), (.015, .165)], (.290, 0, .052), W, rot=(0, 90, 0), n=20)
    for i in range(9):
        tubeX(M, .0252, .308 + i * .0135, .3125 + i * .0135, .052, W, n=20, bevel=.0008)
    M.sphere(.0042, (.680, 0, .096), 'Brass', n=12)
    M.box((.120, .006, .005), (.02, 0, .098), G, bevel=.001)
    for i in range(5):
        M.cyl(.0098, .052, (-.215 + i * .026, .0265, .022), 'PlasticRed', n=16, bevel=.001)
        M.cyl(.0102, .012, (-.215 + i * .026, .0265, .001), 'Brass', n=16, bevel=.001)
    M.box((.140, .012, .022), (-.163, .020, .018), P, bevel=.002)
    M.socket('Muzzle', (.695, 0, .080))
    M.socket('Eye', (.02, 0, .108))
    M.socket('Left', (.370, 0, .036))


@job
def Sniper(M):
    W = 'PaintOlive'
    prof = [(-.020, .060), (-.075, .058), (-.110, .070), (-.330, .072), (-.352, .060), (-.350, -.060), (-.300, -.056), (-.200, -.012), (-.120, .004), (-.080, -.050), (-.035, -.062), (-.008, -.050), (.004, .010), (.060, .020), (.420, .034), (.440, .050), (.430, .066), (.10, .062)]
    M.prism(prof, .042, (0, 0, 0), W, bevel=.012, seg=4)
    M.box((.018, .042, .130), (-.356, 0, .004), 'Rubber', bevel=.005)
    M.box((.140, .046, .026), (-.225, 0, .086), W, bevel=.009, seg=3)
    trigger(M, .030, .030, G)
    tubeX(M, .0165, -.070, .185, .082, G, n=28)
    tubeX(M, .0125, .180, .900, .082, G, n=28, r2=.0095)
    tubeX(M, .0150, .895, .965, .082, G, n=24)
    for i in range(4):
        M.box((.008, .032, .010), (.908 + i * .014, 0, .082), 'Rubber', bevel=0)
    tubeX(M, .0055, .9645, .9660, .082, 'Rubber', bevel=0)
    # bolt
    M.tube([(-.040, -.014, .082), (-.040, -.044, .066), (-.040, -.060, .042)], .0046, 'Metal', n=10, smooth_path=3)
    M.sphere(.0105, (-.040, -.064, .036), 'Metal', n=18)
    M.box((.060, .018, .012), (.060, -.012, .094), D, bevel=.002)
    M.prism([(.030, .020), (.100, .024), (.096, -.022), (.034, -.022)], .026, (0, 0, 0), G, bevel=.004)
    # scope
    rail(M, -.050, .150, .098)
    zs = .140
    tubeX(M, .0135, -.090, .210, zs, G, n=28)
    M.lathe([(.0135, 0), (.0225, .030), (.0235, .085), (.0205, .085), (.0195, .060)], (.205, 0, zs), G, rot=(0, 90, 0), n=32)
    M.lathe([(.0195, -.060), (.0205, -.075), (.0215, -.070), (.0205, -.020), (.0135, 0)], (-.085, 0, zs), G, rot=(0, 90, 0), n=32)
    M.cyl(.0190, .001, (.272, 0, zs), 'GlassBlue' if False else 'PaintNavy', rot=(0, 90, 0), n=32, bevel=0)
    M.cyl(.0180, .001, (-.146, 0, zs), 'PaintBlack', rot=(0, 90, 0), n=32, bevel=0)
    for d, loc, rot in ((.012, (.060, 0, zs + .022), (0, 0, 0)), (.012, (.060, -.022, zs), (90, 0, 0)), (.010, (.060, .021, zs), (90, 0, 0))):
        M.cyl(d, .020, loc, D, rot=rot, n=24)
    for x in (-.020, .125):
        M.cyl(.0175, .018, (x, 0, zs), G, rot=(0, 90, 0), n=24)
        M.box((.018, .024, .030), (x, 0, .118), G, bevel=.003)
    for s in (-1, 1):
        M.tube([(.400, s * .012, .034), (.560, s * .022, .026)], .0055, G, n=10)
        tubeX(M, .0072, .545, .610, .026, D, y=s * .022, n=12)
    M.box((.030, .040, .012), (.400, 0, .034), G, bevel=.003)
    M.socket('Muzzle', (.970, 0, .082))
    M.socket('Eye', (-.15, 0, zs))
    M.socket('Left', (.300, 0, .015))


@job
def LMG(M):
    grip(M)
    trigger(M)
    M.prism([(-.110, .038), (.210, .038), (.220, .055), (.220, .108), (-.100, .108), (-.120, .090)], .050, (0, 0, 0), G, bevel=.005)
    M.prism([(-.040, .108), (.190, .108), (.180, .128), (-.030, .128)], .052, (0, 0, 0), G, bevel=.005)
    rail(M, -.030, .175, .128)
    M.box((.130, .105, .130), (.095, .020, -.030), 'PaintOlive', bevel=.010, seg=3)
    M.box((.136, .112, .016), (.095, .020, .040), 'PaintOlive', bevel=.004)
    for i in range(9):
        t = i / 8
        tubeX(M, .0045, .070, .120, .044 + .055 * math.sin(t * 1.6), 'Brass', y=.062 - .050 * t, n=10)
    tubeX(M, .0110, .215, .700, .092, G, n=24)
    M.cyl(.0240, .190, (.330, 0, .080), P, rot=(0, 90, 0), n=10, bevel=.004, smooth=False)
    for i in range(6):
        for s in (-1, 1):
            M.box((.018, .0018, .010), (.255 + i * .030, s * .0232, .092), 'Rubber', bevel=0)
    tubeX(M, .0082, .230, .610, .058, G, n=16)
    M.tube([(.235, 0, .115), (.250, 0, .165), (.330, 0, .172), (.350, 0, .160)], .0095, P, n=12, smooth_path=4)
    tubeX(M, .0150, .690, .765, .092, G, n=20)
    for i in range(4):
        M.box((.036, .031, .003), (.728, 0, .092), 'Rubber', rot=(i * 45, 0, 0), bevel=0)
    M.prism([(.600, .100), (.624, .100), (.616, .150), (.608, .150)], .007, (0, 0, 0), G, bevel=.001)
    for s in (-1, 1):
        M.tube([(.590, s * .010, .050), (.630, s * .060, -.090), (.640, s * .070, -.175)], .0065, G, n=10)
        M.box((.030, .018, .008), (.644, s * .072, -.180), 'Rubber', bevel=.003)
    M.prism([(-.115, .095), (-.110, .050), (-.200, .040), (-.300, -.030), (-.345, -.036), (-.350, .098)], .040, (0, 0, 0), P, bevel=.008, seg=3)
    M.box((.014, .044, .140), (-.352, 0, .032), 'Rubber', bevel=.005)
    reddot(M, .020, .1375)
    M.socket('Muzzle', (.770, 0, .092))
    M.socket('Left', (.330, 0, .060))


@job
def Minigun(M):
    grip(M, P, .115, 6)
    trigger(M, .046, .044)
    z = .02
    M.cyl(.075, .260, (.100, 0, .105), G, rot=(0, 90, 0), n=32, bevel=.006)
    M.box((.250, .100, .080), (-.040, 0, .100), 'PaintOlive', bevel=.012, seg=3)
    for i in range(6):
        a = i * PI / 3
        tubeX(M, .0125, .225, .830, .105 + .046 * math.sin(a), G, y=.046 * math.cos(a), n=16)
        tubeX(M, .0075, .8295, .8310, .105 + .046 * math.sin(a), 'Rubber', y=.046 * math.cos(a), n=14, bevel=0)
    for x, r in ((.330, .066), (.560, .066), (.790, .068)):
        tubeX(M, r, x - .010, x + .010, .105, D, n=32)
    tubeX(M, .078, .225, .245, .105, 'Metal', n=32)
    M.tube([(-.020, 0, .140), (-.010, 0, .215), (.060, 0, .232), (.200, 0, .232), (.262, 0, .215), (.270, 0, .170)], .0125, P, n=12, smooth_path=4)
    tubeX(M, .0185, .060, .200, .232, 'Rubber', n=20)
    M.box((.130, .070, .090), (-.010, .085, .080), G, bevel=.008)
    M.tube([(-.010, .120, .100), (-.020, .190, .070), (-.090, .230, -.060), (-.220, .220, -.180)], .030, 'Brass', n=10, smooth_path=6, flat=.35)
    M.cyl(.036, .110, (.020, -.075, .120), D, rot=(0, 90, 0), n=24)
    M.box((.060, .030, .020), (-.080, 0, .150), P, bevel=.004)
    M.box((.040, .020, .008), (-.080, 0, .163), 'EmitOrange', bevel=0)
    screws(M, [(x, s * .0505, .085) for x in (-.13, .05) for s in (-1, 1)], .005)
    M.socket('Muzzle', (.840, 0, .105))
    M.socket('Eye', (0, 0, .30))
    M.socket('Left', (.130, 0, .232))


@job
def GrenadeLauncher(M):
    grip(M)
    trigger(M)
    M.prism([(-.090, .042), (.060, .042), (.064, .120), (-.080, .120)], .034, (0, 0, 0), G, bevel=.005)
    M.cyl(.062, .130, (.135, 0, .080), 'PaintOlive', rot=(0, 90, 0), n=36, bevel=.005)
    for i in range(6):
        a = i * PI / 3 + PI / 6
        tubeX(M, .0205, .068, .202, .080 + .037 * math.sin(a), G, y=.037 * math.cos(a), n=20)
        tubeX(M, .0180, .2015, .2035, .080 + .037 * math.sin(a), 'Brass', y=.037 * math.cos(a), n=20, bevel=0)
        M.box((.120, .010, .010), (.135, .062 * math.cos(a + PI / 6), .080 + .062 * math.sin(a + PI / 6)), D, rot=(math.degrees(a + PI / 6), 0, 0), bevel=.002)
    M.box((.190, .020, .014), (.130, 0, .150), G, bevel=.003)
    M.box((.014, .060, .110), (.215, 0, .100), G, bevel=.005)
    tubeX(M, .0265, .215, .440, .117, G, n=28, inner=.0205)
    tubeX(M, .0204, .432, .434, .117, 'Rubber', bevel=0)
    tubeX(M, .0300, .425, .445, .117, G, n=28, inner=.0205)
    rail(M, -.030, .200, .157)
    M.lathe([(.013, -.085), (.0165, -.070), (.0140, -.040), (.0165, -.010), (.0140, 0)], (.320, 0, .094), P, n=18)
    tubeX(M, .0140, -.250, -.085, .090, G)
    M.prism([(-.330, -.030), (-.316, -.030), (-.230, .055), (-.180, .060), (-.180, .108), (-.330, .108)], .034, (0, 0, 0), P, bevel=.006)
    M.box((.012, .036, .140), (-.336, 0, .040), 'Rubber', bevel=.004)
    reddot(M, .040, .1665)
    M.socket('Muzzle', (.450, 0, .117))
    M.socket('Left', (.320, 0, .050))


@job
def RocketLauncher(M):
    grip(M, 'WoodDark')
    trigger(M, .046, .044)
    z = .110
    tubeX(M, .0420, -.420, .400, z, 'PaintOlive', n=36, inner=.036)
    M.lathe([(.042, 0), (.060, -.060), (.074, -.130), (.070, -.130), (.055, -.055), (.036, 0)], (-.415, 0, z), D, rot=(0, 90, 0), n=36, closed=True)
    tubeX(M, .0470, .385, .410, z, D, n=36, inner=.036)
    M.cyl(.0455, .260, (-.100, 0, z), 'WoodDark', rot=(0, 90, 0), n=28, bevel=.004)
    M.box((.130, .036, .040), (.030, 0, .060), G, bevel=.006)
    M.lathe([(.018, 0), (.022, .040), (.046, .110), (.048, .165), (.030, .250), (.010, .310), (0, .318)], (.420, 0, z), 'PaintOlive', rot=(0, 90, 0), n=36)
    tubeX(M, .0490, .530, .545, z, 'PaintYellow', n=36)
    M.cyl(.006, .020, (.742, 0, z), 'Brass', rot=(0, 90, 0), n=12)
    M.lathe([(.011, -.090), (.0145, -.075), (.0125, -.040), (.0145, 0)], (.200, 0, .068), 'WoodDark', n=18)
    M.box((.090, .030, .070), (.060, .062, .175), G, bevel=.006)
    tubeX(M, .0165, .010, .125, .195, G, y=.062, n=24)
    M.cyl(.0140, .001, (.1255, .062, .195), 'PaintNavy', rot=(0, 90, 0), n=24, bevel=0)
    M.prism([(.300, .150), (.316, .150), (.312, .205), (.304, .205)], .006, (0, 0, 0), G, bevel=.001)
    M.socket('Muzzle', (.750, 0, z))
    M.socket('Eye', (.010, .062, .195))
    M.socket('Left', (.200, 0, .030))


@job
def Flamethrower(M):
    grip(M)
    trigger(M)
    M.prism([(-.110, .042), (.210, .042), (.225, .060), (.215, .100), (-.100, .100), (-.118, .080)], .044, (0, 0, 0), 'PaintRed', bevel=.007, seg=3)
    tubeX(M, .0230, .210, .560, .078, D, n=24)
    for i in range(8):
        tubeX(M, .0275, .240 + i * .026, .246 + i * .026, .078, 'Metal', n=24)
    M.lathe([(.023, 0), (.034, .040), (.040, .130), (.036, .130), (.030, .045), (.018, .010)], (.550, 0, .078), 'MetalRust', rot=(0, 90, 0), n=32, closed=True)
    for i in range(8):
        a = i * PI / 4
        M.cyl(.004, .010, (.640, .0385 * math.cos(a), .078 + .0385 * math.sin(a)), 'Rubber', rot=(math.degrees(a) - 90, 0, 0), n=8, bevel=0)
    M.cyl(.038, .230, (.130, 0, -.010), 'PaintRed', rot=(0, 90, 0), n=28, bevel=.016, seg=4)
    tubeX(M, .0390, .100, .112, -.010, 'PaintYellow', n=28)
    tubeX(M, .0390, .150, .162, -.010, 'PaintYellow', n=28)
    M.cyl(.014, .030, (.260, 0, -.010), 'Brass', rot=(0, 90, 0), n=16)
    M.tube([(.275, 0, -.010), (.310, 0, .000), (.330, 0, .040), (.360, 0, .055)], .0072, 'Rubber', n=10, smooth_path=5)
    M.tube([(.320, .020, .100), (.480, .024, .118), (.650, .012, .120), (.672, 0, .104)], .0050, 'Copper', n=8, smooth_path=4)
    M.cone = None
    M.lathe([(.006, 0), (.009, .012), (.001, .040)], (.676, 0, .100), 'EmitBlue', rot=(0, 78, 0), n=14)
    M.tube([(-.115, .010, .075), (-.200, .040, .040), (-.300, .080, -.080), (-.380, .090, -.250)], .0130, 'Rubber', n=12, smooth_path=6)
    M.cyl(.020, .012, (.060, -.026, .075), 'PlasticWhite', rot=(90, 0, 0), n=24)
    M.box((.010, .001, .002), (.064, -.0325, .078), 'PaintRed', rot=(0, 40, 0), bevel=0)
    M.lathe([(.014, -.080), (.017, -.066), (.0145, -.035), (.017, 0)], (.400, 0, .052), P, n=18)
    M.socket('Muzzle', (.690, 0, .078))
    M.socket('Eye', (0, 0, .150))
    M.socket('Left', (.400, 0, .015))


@job
def Railgun(M):
    grip(M, P)
    trigger(M)
    W = 'PlasticWhite'
    M.prism([(-.130, .044), (.240, .044), (.270, .064), (.250, .118), (-.110, .122), (-.150, .095)], .054, (0, 0, 0), W, bevel=.010, seg=3)
    M.prism([(-.080, .050), (.200, .050), (.210, .062), (-.090, .062)], .057, (0, 0, 0), D, bevel=.002)
    for s in (-1, 1):
        M.box((.690, .012, .034), (.590, s * .0170, .088), G, bevel=.003)
        M.box((.680, .0015, .010), (.590, s * .0104, .088), 'EmitBlue', bevel=0)
        M.box((.180, .0020, .006), (.070, s * .0276, .088), 'EmitBlue', bevel=0)
    for i in range(8):
        x = .290 + i * .082
        M.prism([(-.012, -.030), (.012, -.030), (.016, 0), (.012, .034), (-.012, .034), (-.016, 0)], .060, (x, 0, .088), W if i % 2 else D, bevel=.004)
        M.box((.010, .062, .003), (x, 0, .1235), 'EmitBlue', bevel=0)
    for i in range(3):
        M.cyl(.019, .060, (-.060 + i * .055, 0, .135), 'Copper', rot=(90, 0, 0), n=24, bevel=.004)
        M.cyl(.012, .064, (-.060 + i * .055, 0, .135), 'EmitBlue', rot=(90, 0, 0), n=20)
    M.box((.120, .030, .055), (.090, 0, .010), D, bevel=.008)
    M.box((.090, .032, .010), (.090, 0, -.004), 'EmitBlue', bevel=0)
    M.prism([(-.140, .100), (-.130, .056), (-.240, .040), (-.330, -.040), (-.352, -.040), (-.360, .104)], .040, (0, 0, 0), W, bevel=.009, seg=3)
    M.box((.014, .044, .146), (-.360, 0, .032), 'Rubber', bevel=.005)
    rail(M, .060, .230, .118)
    tubeX(M, .0145, .055, .235, .153, D, n=24)
    M.cyl(.0125, .001, (.2355, 0, .153), 'EmitCyan', rot=(0, 90, 0), n=24, bevel=0)
    M.cyl(.0125, .001, (.0545, 0, .153), 'PaintBlack', rot=(0, 90, 0), n=24, bevel=0)
    M.lathe([(.014, -.080), (.017, -.064), (.0145, -.034), (.017, 0)], (.350, 0, .058), P, n=18)
    M.socket('Muzzle', (.945, 0, .088))
    M.socket('Eye', (.04, 0, .153))
    M.socket('Left', (.350, 0, .020))


@job
def Tesla(M):
    grip(M, P)
    trigger(M)
    M.prism([(-.120, .044), (.160, .044), (.175, .070), (.160, .112), (-.105, .112), (-.130, .085)], .054, (0, 0, 0), 'PaintNavy', bevel=.010, seg=3)
    tubeX(M, .0200, .160, .540, .080, 'PlasticGrey', n=24)
    pts = [(.180 + i * .0026, .0265 * math.cos(i * .55), .080 + .0265 * math.sin(i * .55)) for i in range(128)]
    M.tube(pts, .0038, 'Copper', n=7)
    for x in (.170, .525):
        tubeX(M, .034, x - .007, x + .007, .080, D, n=28)
    M.torus(.044, .012, (.570, 0, .080), 'Chrome', rot=(0, 90, 0), n=36, k=14)
    for i in range(3):
        a = i * 2 * PI / 3 + PI / 2
        c, s = math.cos(a), math.sin(a)
        M.tube([(.540, .020 * c, .080 + .020 * s), (.620, .052 * c, .080 + .052 * s), (.700, .024 * c, .080 + .024 * s)], [.006, .005, .0015], 'Metal', n=10, smooth_path=5)
    M.sphere(.018, (.640, 0, .080), 'EmitBlue', n=20)
    for i in range(4):
        M.cyl(.011, .050, (-.080 + i * .036, 0, .137), 'GlassDark' if False else 'PaintBlack', n=18, bevel=.002)
        M.cyl(.0075, .040, (-.080 + i * .036, 0, .150), 'EmitBlue', n=14)
    M.cyl(.026, .110, (.060, 0, .010), 'PaintYellow', rot=(0, 90, 0), n=24, bevel=.006)
    M.prism([(-.125, .100), (-.115, .054), (-.220, .040), (-.300, -.030), (-.322, -.030), (-.328, .100)], .038, (0, 0, 0), 'PaintNavy', bevel=.008, seg=3)
    M.box((.014, .042, .134), (-.330, 0, .035), 'Rubber', bevel=.005)
    M.tube([(-.090, -.030, .070), (.020, -.042, .050), (.150, -.036, .070)], .005, 'PlasticRed', n=8, smooth_path=4)
    M.lathe([(.014, -.080), (.017, -.064), (.0145, -.034), (.017, 0)], (.330, 0, .052), P, n=18)
    M.socket('Muzzle', (.700, 0, .080))
    M.socket('Eye', (0, 0, .185))
    M.socket('Left', (.330, 0, .015))


@job
def Cryo(M):
    grip(M, P)
    trigger(M)
    M.prism([(-.115, .044), (.180, .044), (.195, .068), (.185, .106), (-.100, .106), (-.125, .082)], .050, (0, 0, 0), 'PlasticWhite', bevel=.010, seg=3)
    for s in (-1, 1):
        M.cyl(.030, .240, (.030, s * .030, .150), 'PaintTeal', rot=(0, 90, 0), n=28, bevel=.014, seg=4)
        tubeX(M, .0310, .000, .010, .150, 'EmitCyan', y=s * .030, n=28)
        tubeX(M, .0310, .060, .070, .150, 'EmitCyan', y=s * .030, n=28)
        M.tube([(.150, s * .030, .150), (.200, s * .026, .140), (.240, s * .014, .100)], .008, 'Metal', n=10, smooth_path=4)
    tubeX(M, .0250, .185, .480, .076, 'PlasticWhite', n=28)
    for i in range(6):
        tubeX(M, .0310, .220 + i * .040, .228 + i * .040, .076, 'Metal', n=28)
        tubeX(M, .0265, .236 + i * .040, .250 + i * .040, .076, 'EmitCyan', n=28)
    M.lathe([(.025, 0), (.036, .030), (.044, .150), (.040, .150), (.030, .040), (.016, .010)], (.475, 0, .076), 'Metal', rot=(0, 90, 0), n=32, closed=True)
    r = random.Random(3)
    for i in range(26):
        a = r.uniform(0, 6.28)
        x = r.uniform(.52, .625)
        rr = .034 + (x - .475) * .06
        M.cyl(.005, r.uniform(.012, .030), (x, rr * math.cos(a), .076 + rr * math.sin(a)), 'GlassBlue' if False else 'PlasticWhite', rot=(math.degrees(a) - 90, r.uniform(-30, 30), 0), n=5, r2=.0004, smooth=False, bevel=0)
    M.prism([(-.120, .096), (-.110, .052), (-.210, .040), (-.300, -.030), (-.320, -.030), (-.326, .098)], .036, (0, 0, 0), 'PlasticWhite', bevel=.008, seg=3)
    M.box((.014, .040, .132), (-.328, 0, .034), 'Rubber', bevel=.005)
    M.lathe([(.014, -.080), (.017, -.064), (.0145, -.034), (.017, 0)], (.330, 0, .050), P, n=18)
    M.socket('Muzzle', (.630, 0, .076))
    M.socket('Eye', (0, 0, .200))
    M.socket('Left', (.330, 0, .012))


@job
def Plasma(M):
    grip(M, P)
    trigger(M)
    B = 'PaintBlack'
    M.prism([(-.140, .046), (.220, .040), (.260, .064), (.240, .130), (-.060, .138), (-.150, .110)], .066, (0, 0, 0), B, bevel=.012, seg=3)
    M.sphere(.044, (.080, 0, .100), 'EmitPurple', n=28)
    M.torus(.050, .010, (.080, .034, .100), 'Metal', rot=(90, 0, 0), n=32)
    M.torus(.050, .010, (.080, -.034, .100), 'Metal', rot=(90, 0, 0), n=32)
    for k in range(3):
        a = k * 2 * PI / 3 + PI / 2
        c, s = math.cos(a), math.sin(a)
        M.tube([(.235, .034 * c, .088 + .034 * s), (.420, .052 * c, .088 + .052 * s), (.640, .044 * c, .088 + .044 * s), (.780, .026 * c, .088 + .026 * s)], [.018, .017, .013, .006], B, n=12, smooth_path=5)
        M.tube([(.260, .024 * c, .088 + .024 * s), (.420, .036 * c, .088 + .036 * s), (.640, .032 * c, .088 + .032 * s)], .0040, 'EmitPurple', n=8, smooth_path=5)
    for x, r in ((.300, .056), (.470, .070), (.640, .058)):
        M.torus(r, .0065, (x, 0, .088), 'Metal', rot=(0, 90, 0), n=36)
    M.sphere(.017, (.740, 0, .088), 'EmitPurple', n=20)
    tubeX(M, .0100, .235, .720, .088, 'EmitPurple', n=14)
    for i in range(5):
        M.box((.012, .070, .040), (-.120 + i * .022, 0, .100), D, bevel=.003)
    M.prism([(-.150, .118), (-.140, .056), (-.250, .036), (-.330, -.046), (-.356, -.046), (-.362, .118)], .046, (0, 0, 0), B, bevel=.010, seg=3)
    M.box((.014, .050, .160), (-.363, 0, .036), 'Rubber', bevel=.005)
    M.box((.200, .0020, .006), (-.250, .0236, .090), 'EmitPurple', bevel=0)
    M.box((.200, .0020, .006), (-.250, -.0236, .090), 'EmitPurple', bevel=0)
    rail(M, .000, .200, .134)
    reddot(M, .070, .1435)
    M.lathe([(.015, -.080), (.018, -.064), (.0150, -.034), (.018, 0)], (.340, 0, .040), P, n=18)
    M.socket('Muzzle', (.800, 0, .088))
    M.socket('Left', (.340, 0, .004))


@job
def Containment(M):
    grip(M, P)
    trigger(M)
    M.prism([(-.110, .044), (.170, .044), (.185, .066), (.170, .104), (-.095, .104), (-.120, .082)], .050, (0, 0, 0), 'PaintYellow', bevel=.009, seg=3)
    for i in range(6):
        M.box((.018, .052, .020), (-.070 + i * .040, 0, .096), 'PaintBlack' if i % 2 else 'PaintYellow', rot=(0, 28, 0), bevel=0)
    tubeX(M, .0340, .165, .420, .076, D, n=32, inner=.030)
    M.lathe([(.034, 0), (.062, .110), (.058, .110), (.030, .004)], (.415, 0, .076), 'Metal', rot=(0, 90, 0), n=32, closed=True)
    for i in range(8):
        a = i * PI / 4
        M.sphere(.0085, (.518, .056 * math.cos(a), .076 + .056 * math.sin(a)), 'Brass', n=12)
        for j in range(3):
            b = a + PI / 4
            r0 = .018 + j * .015
            M.tube([(.505, r0 * math.cos(a), .076 + r0 * math.sin(a)), (.505, r0 * math.cos(b), .076 + r0 * math.sin(b))], .0014, 'EmitGreen', n=5)
        M.tube([(.500, 0, .076), (.512, .054 * math.cos(a), .076 + .054 * math.sin(a))], .0014, 'EmitGreen', n=5)
    M.cyl(.030, .120, (.060, 0, .000), 'PaintGrey', rot=(0, 90, 0), n=24, bevel=.010)
    M.cyl(.016, .012, (.126, 0, .000), 'EmitGreen', rot=(0, 90, 0), n=20)
    M.prism([(-.115, .094), (-.105, .052), (-.210, .038), (-.300, -.030), (-.320, -.030), (-.326, .096)], .036, (0, 0, 0), 'PaintYellow', bevel=.008, seg=3)
    M.box((.014, .040, .130), (-.328, 0, .033), 'Rubber', bevel=.005)
    M.lathe([(.014, -.080), (.017, -.064), (.0145, -.034), (.017, 0)], (.300, 0, .046), P, n=18)
    rail(M, -.040, .160, .104)
    reddot(M, .030, .1135)
    M.socket('Muzzle', (.530, 0, .076))
    M.socket('Left', (.300, 0, .010))


@job
def Manipulator(M):
    """The build tool: three claws around a gravity core."""
    grip(M, P)
    trigger(M)
    W = 'PlasticWhite'
    M.prism([(-.130, .044), (.150, .040), (.190, .066), (.170, .122), (-.080, .132), (-.142, .104)], .070, (0, 0, 0), W, bevel=.014, seg=3)
    M.prism([(-.100, .048), (.130, .046), (.140, .058), (-.108, .060)], .073, (0, 0, 0), 'PaintOrange', bevel=.003)
    M.cyl(.050, .070, (.195, 0, .086), D, rot=(0, 90, 0), n=36, bevel=.006)
    M.cyl(.038, .012, (.236, 0, .086), 'EmitCyan', rot=(0, 90, 0), n=36)
    M.sphere(.024, (.330, 0, .086), 'EmitCyan', n=28)
    M.torus(.036, .0032, (.330, 0, .086), 'EmitBlue', rot=(0, 60, 20), n=36)
    M.torus(.044, .0024, (.330, 0, .086), 'EmitBlue', rot=(70, 20, 0), n=36)
    for k in range(3):
        with M.at((0, 0, .086), (k * 120 + 30, 0, 0)):
            M.box((.070, .026, .022), (.225, 0, .052), W, rot=(0, -16, 0), bevel=.006)
            M.cyl(.012, .034, (.262, 0, .064), 'Metal', rot=(90, 0, 0), n=20)
            M.prism([(.255, .054), (.330, .080), (.420, .066), (.470, .030), (.462, .022), (.410, .046), (.332, .058), (.266, .038)], .018, (0, 0, 0), D, bevel=.004)
            M.box((.090, .0195, .004), (.345, 0, .0755), 'PaintOrange', rot=(0, 4, 0), bevel=0)
            M.sphere(.0055, (.468, 0, .026), 'EmitCyan', n=12)
    M.tube([(.120, .038, .110), (.170, .058, .126), (.215, .046, .118)], .0055, 'PlasticBlue', n=8, smooth_path=4)
    M.tube([(.120, -.038, .110), (.170, -.058, .126), (.215, -.046, .118)], .0055, 'PlasticRed', n=8, smooth_path=4)
    with M.at((-.020, 0, .146), (0, -24, 0)):
        M.box((.070, .080, .010), (0, 0, 0), P, bevel=.004)
        M.box((.058, .068, .002), (0, 0, .0056), 'ScreenMap', bevel=0)
    M.prism([(-.138, .108), (-.126, .054), (-.230, .040), (-.300, -.024), (-.322, -.024), (-.328, .106)], .042, (0, 0, 0), W, bevel=.010, seg=3)
    M.box((.014, .046, .134), (-.330, 0, .041), 'Rubber', bevel=.005)
    M.lathe([(.015, -.080), (.018, -.064), (.0150, -.034), (.018, 0)], (.200, 0, .040), P, n=18)
    M.socket('Muzzle', (.330, 0, .086))
    M.socket('Eye', (0, 0, .20))
    M.socket('Left', (.200, 0, .004))


# ---------------------------------------------------------------- rope
def rope(M, pts, r=.0055, m='Rope', pitch=4.6, closed=False, step=.36, n=6):
    """Real laid rope: three strands twisted around a path."""
    P = [Vector(p) for p in pts]
    if closed:
        P.append(P[0].copy())
    # even steps along the path
    out, acc, want = [P[0].copy()], 0.0, r * step
    for a, b in zip(P, P[1:]):
        L = (b - a).length
        while L > 1e-9 and acc + L >= want:
            t = (want - acc) / L
            a = a.lerp(b, t)
            out.append(a.copy())
            L, acc = (b - a).length, 0.0
        acc += L
    P = out
    total = r * step * (len(P) - 1)
    turns = max(1, round(total / (r * pitch))) if closed else total / (r * pitch)
    # frames that do not roll
    T = [(P[min(i + 1, len(P) - 1)] - P[max(i - 1, 0)]).normalized() for i in range(len(P))]
    N = T[0].orthogonal().normalized()
    F = []
    for i, t in enumerate(T):
        N = (N - t * N.dot(t)).normalized()
        F.append((N.copy(), t.cross(N)))
    for k in range(3):
        q = []
        for i, p in enumerate(P):
            a = 2 * PI * (k / 3 + turns * i / max(1, len(P) - 1))
            q.append(tuple(p + (F[i][0] * math.cos(a) + F[i][1] * math.sin(a)) * r * .50))
        M.tube(q, r * .56, m, n=n)


def coil(c, R, w, turns, layers=1, r=.0055, n=30, axis='y'):
    """Path of a wound rope: side by side turns, layer upon layer."""
    out = []
    total = int(turns * layers * n)
    for i in range(total + 1):
        t = i / n
        ly = min(layers - 1, int(t / turns))
        f = t / turns - ly
        f = f if ly % 2 == 0 else 1 - f
        a = 2 * PI * t
        rr = R + ly * r * 1.75
        u, v, s = math.cos(a) * rr, math.sin(a) * rr, (f - .5) * w
        out.append((c[0] + u, c[1] + s, c[2] + v) if axis == 'y' else (c[0] + u, c[1] + v, c[2] + s))
    return out


@job
def RopeGun(M):
    """Pneumatic line launcher: rope drum with winch on top, pressure bottle below the barrel, roller fairlead at the muzzle."""
    Y, S = 'PaintYellow', 'Metal'
    grip(M, P)
    trigger(M)
    # receiver
    M.prism([(-.124, .046), (.150, .042), (.186, .060), (.186, .118), (.128, .132), (-.092, .132), (-.134, .106)], .058, (0, 0, 0), Y, bevel=.009, seg=3)
    M.prism([(-.112, .040), (.146, .036), (.160, .050), (-.120, .054)], .062, (0, 0, 0), P, bevel=.004)
    for s in (-1, 1):
        M.prism([(-.076, .062), (.098, .060), (.112, .072), (.108, .100), (-.070, .102), (-.084, .090)], .003, (0, s * .0295, 0), D, bevel=.0012)
        for i in range(5):
            M.box((.015, .0022, .020), (-.050 + i * .026, s * .0316, .081), G, rot=(0, 24, 0), bevel=.0008)
        screws(M, [(-.108, s * .0296, .064), (-.108, s * .0296, .112), (.140, s * .0296, .056), (.150, s * .0296, .110), (.030, s * .0296, .118)])
    # stock
    M.prism([(-.128, .110), (-.120, .054), (-.214, .042), (-.274, -.018), (-.296, -.018), (-.300, .108)], .036, (0, 0, 0), Y, bevel=.008, seg=3)
    M.prism([(-.150, .096), (-.146, .068), (-.206, .058), (-.250, .018), (-.262, .092)], .040, (0, 0, 0), D, bevel=.003)
    M.box((.014, .042, .130), (-.303, 0, .044), 'Rubber', bevel=.005)
    # barrel in a cooling jacket
    tubeX(M, .0215, .180, .386, .096, G, inner=.0135)
    for i in range(6):
        tubeX(M, .0262, .200 + i * .019, .211 + i * .019, .096, D, bevel=.0016)
    tubeX(M, .0290, .318, .334, .096, S, bevel=.002)
    # fairlead: four rollers the rope runs over
    M.prism([(-.037, -.037), (.037, -.037), (.037, .037), (-.037, .037)], .012, (.3850, 0, .096), D, rot=(0, 0, 90), bevel=.0045, seg=3)
    tubeX(M, .0170, .3860, .4050, .096, S, inner=.0125, bevel=.001)
    for s in (-1, 1):
        M.cyl(.0062, .052, (.400, 0, .096 + s * .0245), 'Chrome', rot=(90, 0, 0), n=20, bevel=.001)
        M.cyl(.0062, .040, (.413, s * .0245, .096), 'Chrome', n=20, bevel=.001)
        for q in (-1, 1):
            M.box((.026, .0055, .015), (.402, s * .0285, .096 + q * .0245), Y, bevel=.0016)
            M.box((.013, .013, .0055), (.414, s * .0245, .096 + q * .0230), Y, bevel=.0014)
            M.cyl(.0030, .0030, (.402, s * .0320, .096 + q * .0245), S, rot=(90, 0, 0), n=6, bevel=.0004)
    # pressure bottle and foregrip
    M.lathe([(.0001, 0), (.0110, .001), (.0195, .010), (.0210, .022), (.0210, .150), (.0180, .164), (.0090, .172), (.0085, .184), (.0001, .184)], (.168, 0, .049), 'PaintRed', rot=(0, 90, 0), n=30)
    for x in (.200, .300):
        tubeX(M, .0228, x - .005, x + .005, .049, D, bevel=.001)
        M.box((.010, .012, .030), (x, 0, .072), D, bevel=.002)
    M.cyl(.0105, .012, (.356, 0, .049), 'Brass', rot=(0, 90, 0), n=6, bevel=.001)
    M.tube([(.360, 0, .049), (.372, 0, .050), (.376, 0, .058), (.372, 0, .068)], .0038, 'Brass', n=10, smooth_path=4)
    M.lathe([(.0145, -.092), (.0185, -.078), (.0150, -.050), (.0182, -.018), (.0170, 0)], (.246, 0, .030), P, n=22)
    for i in range(6):
        M.torus(.0163, .0014, (.246, 0, -.050 + i * .011), P, n=22, k=6)
    # drum with two layers of rope between spoked flanges
    C, W = (-.012, 0, .196), .058
    M.cyl(.030, W, C, D, rot=(90, 0, 0), n=32, bevel=0)
    rope(M, coil(C, .0365, W - .013, 4.2, 2, .0054), .0054)
    for s in (-1, 1):
        y = s * (W / 2 + .0015)
        M.cyl(.0600, .0040, (C[0], y, C[2]), D, rot=(90, 0, 0), n=48, inner=.0490, bevel=.0010)
        M.cyl(.0220, .0052, (C[0], y, C[2]), D, rot=(90, 0, 0), n=32, bevel=.0010)
        for a in range(6):
            with M.at(C, (0, a * 60 + 30, 0)):
                M.box((.034, .0036, .0088), (.036, y, 0), D, bevel=.0010)
        M.prism([(-.052, .124), (.030, .124), (.014, .176), (.004, .208), (-.026, .208), (-.036, .176)], .0060, (0, s * (W / 2 + .0085), 0), Y, bevel=.003, seg=2)
        M.cyl(.0088, .0060, (C[0], s * (W / 2 + .0130), C[2]), 'Chrome', rot=(90, 0, 0), n=20, bevel=.001)
    # winch: motor and gears on the right, crank on the left
    R = -(W / 2 + .0125)
    M.cyl(.0190, .044, (.062, R + .002, .150), D, rot=(90, 0, 0), n=30, bevel=.003)
    M.prism([(.034, .120), (.092, .120), (.084, .146), (.074, .153), (.050, .153), (.040, .146)], .020, (0, R + .010, 0), Y, bevel=.003, seg=2)
    M.box((.012, .006, .030), (.038, R + .0060, .160), S, rot=(0, -52, 0), bevel=.0015)
    for i in range(5):
        M.torus(.0192, .0012, (.062, R - .013 + i * .007, .150), 'Copper', rot=(90, 0, 0), n=28, k=6)
    for c, r0, k in (((C[0], R - .0040, C[2]), .0250, 22), ((.0245, R - .0040, .1735), .0152, 13)):
        M.cyl(r0, .0052, c, 'Brass', rot=(90, 0, 0), n=40, bevel=.0008)
        for i in range(k):
            with M.at(c, (0, i * 360 / k, 0)):
                M.box((.0042, .0050, .0036), (r0 + .0012, 0, 0), 'Brass', bevel=.0006)
    M.box((.040, .0055, .0075), (C[0] + .014, -R + .0052, C[2] + .010), D, rot=(0, -36, 0), bevel=.0018)
    M.cyl(.0052, .022, (C[0] + .0295, -R + .0175, C[2] + .0214), 'Rubber', rot=(90, 0, 0), n=16, bevel=.0014)
    # the rope leaves the drum through an eyelet and dives into the barrel
    M.prism([(.112, .128), (.140, .128), (.133, .168), (.119, .168)], .010, (0, 0, 0), D, bevel=.002)
    M.torus(.0105, .0032, (.126, 0, .178), 'Chrome', rot=(0, 78, 0), n=28)
    rope(M, [(C[0] + .0455 * math.sin(a), 0, C[2] + .0455 * math.cos(a)) for a in (.10, .22, .34)] + [(.060, 0, .2150), (.100, 0, .1905), (.126, 0, .1780), (.150, 0, .1640), (.180, 0, .1460), (.206, 0, .1290), (.222, 0, .1130)], .0054)
    M.prism([(.186, .112), (.244, .112), (.236, .1275), (.192, .1275)], .026, (0, 0, 0), D, bevel=.003)
    M.torus(.0088, .0028, (.210, 0, .1275), 'Chrome', rot=(0, 30, 0), n=24)
    # pressure gauge facing the shooter
    with M.at((-.100, 0, .150), (0, -58, 0)):
        M.cyl(.0190, .014, (0, 0, 0), 'Brass', n=32, bevel=.0018)
        M.cyl(.0160, .0016, (0, 0, .0072), 'PaintWhite', n=32, bevel=0)
        for i in range(9):
            a = math.radians(-120 + i * 30)
            M.box((.0032, .0009, .0006), (-.0128 * math.cos(a), .0128 * math.sin(a), .0083), 'PaintBlack' if i < 7 else 'PaintRed', rot=(0, 0, -math.degrees(a)), bevel=0)
        M.box((.0125, .0013, .0008), (-.0040, .0034, .0088), 'PaintRed', rot=(0, 0, -40), bevel=0)
        M.cyl(.0022, .0020, (0, 0, .0088), 'Chrome', n=12, bevel=.0003)
    M.cyl(.0060, .020, (-.093, 0, .137), 'Brass', rot=(0, -58, 0), n=6, bevel=.0008)
    # state light, hose and lettering
    for s in (-1, 1):
        M.box((.034, .0030, .0085), (-.074, s * .0292, .1135), D, bevel=.0010)
        M.box((.028, .0034, .0040), (-.074, s * .0296, .1135), 'EmitOrange', bevel=.0008)
    M.tube([(.140, .030, .062), (.160, .046, .052), (.186, .040, .040), (.205, .022, .036)], .0046, 'Rubber', n=10, smooth_path=5)
    for s in (-1, 1):
        M.text('LINE LAUNCHER', .0098, (.013, s * .0312, .1090), 'PaintBlack', rot=(90, 0, 180 if s > 0 else 0), depth=.0008)
        M.text('900 KG', .0115, (-.213, s * .0205, .0735), 'PaintYellow', rot=(90, 0, 180 if s > 0 else 0), depth=.0008)
    M.socket('Muzzle', (.420, 0, .096))
    M.socket('Eye', (0, 0, .275))
    M.socket('Left', (.246, 0, -.012))


@job
def Prj_RopeHook(M):
    """Grapple that sits in the muzzle and flies with the first end. Origin = where the rope is tied, +X = flight."""
    M.lathe([(.0001, 0), (.0070, .001), (.0088, .008), (.0088, .040), (.0120, .046), (.0120, .060), (.0070, .070), (.0060, .104), (.0001, .122)], (-.012, 0, 0), 'Metal', rot=(0, 90, 0), n=24)
    M.torus(.0092, .0028, (-.016, 0, 0), 'Chrome', rot=(90, 0, 0), n=24)
    for k in range(4):
        with M.at((0, 0, 0), (k * 90 + 45, 0, 0)):
            M.tube([(.034, 0, .008), (.046, 0, .020), (.066, 0, .034), (.084, 0, .044), (.090, 0, .054), (.080, 0, .062), (.064, 0, .062)], [.0052, .0052, .0048, .0044, .0040, .0032, .0010], 'MetalDark', n=10, smooth_path=4, flat=1.35)
            M.cyl(.0044, .013, (.038, 0, .0128), 'Brass', rot=(90, 0, 0), n=16, bevel=.0008)
            M.box((.020, .0060, .0030), (.060, 0, .0345), 'PaintYellow', rot=(0, -34, 0), bevel=.0008)


@job
def Prj_RopeAnchor(M):
    """What holds a rope on a surface: bolted plate, ring, knot. Origin on the surface, +X = away from it."""
    with M.at((0, 0, 0), (0, 90, 0)):
        M.lathe([(.0001, .0110), (.0230, .0110), (.0300, .0085), (.0480, .0060), (.0520, .0030), (.0520, -.0040), (.0001, -.0040)], (0, 0, 0), 'MetalPlate', n=40)
        for a in range(4):
            x, y = .0385 * math.cos(a * PI / 2 + PI / 4), .0385 * math.sin(a * PI / 2 + PI / 4)
            M.cyl(.0072, .0014, (x, y, .0082), 'Metal', n=20, bevel=.0004)
            M.cyl(.0052, .0062, (x, y, .0112), 'Chrome', n=6, bevel=.0009)
        M.cyl(.0125, .0190, (0, 0, .0170), 'MetalDark', n=24, bevel=.0024)
    M.torus(.0215, .0052, (.0440, 0, 0), 'Metal', rot=(90, 0, 0), n=40, k=14)
    # the rope goes round the ring and is wrapped back on itself
    r = .0085
    rope(M, [(.0600 + .0165 * math.cos(a), .0165 * math.sin(a) * .95, .0045 * math.sin(a * .5)) for a in [i * PI / 9 - PI * .88 for i in range(17)]] + [(.0905, -.004, 0), (.1200, -.001, 0), (.1500, 0, 0)], r)
    rope(M, [(.0820 + i * .0009, .0155 * math.cos(i * .42), .0155 * math.sin(i * .42)) for i in range(62)], r * .78)
    for k in range(9):
        a = k * .7
        M.tube([(.138, .010 * math.cos(a), .010 * math.sin(a)), (.150, .017 * math.cos(a), .017 * math.sin(a)), (.158 + .004 * (k % 3), .024 * math.cos(a + .2), .024 * math.sin(a + .2) - .004)], [.0022, .0018, .0004], 'Rope', n=5, smooth_path=2)


@job
def Prj_RopeLoop(M):
    """Three turns around a chest with a knot. Origin = centre of the body, +X = knot."""
    r, A, B = .0110, .170, .205                                    # half depth (x), half width (y)
    P0 = []
    for i in range(3 * 40 + 1):
        a = 2 * PI * i / 40
        P0.append((A * math.cos(a) * (1 + .012 * math.sin(a * 3 + 1)), B * math.sin(a), -.030 + .060 * i / 120 + .006 * math.sin(a * 2 + i * .05)))
    rope(M, P0, r)
    # knot: a tight crossing wrap, a loop end and a loose tail
    c = A + .012
    rope(M, [(c + .020 * math.cos(a) * .55, .026 * math.cos(a + .5), .036 * math.sin(a)) for a in [i * PI / 10 for i in range(20)]], r * .92, closed=True)
    rope(M, [(c + .012, -.030, -.020), (c + .028, -.010, -.006), (c + .030, .012, .010), (c + .014, .032, .022)], r * .92)
    rope(M, [(c + .010, .000, .000), (c + .040, .000, .000), (c + .075, 0, 0)], r)
    rope(M, [(c + .014, .018, -.014), (c + .026, .034, -.050), (c + .014, .040, -.100), (c + .010, .036, -.150)], r * .86)
    for k in range(8):
        a = k * PI / 4
        M.tube([(c + .010, .036, -.146), (c + .010 + .008 * math.cos(a), .036 + .008 * math.sin(a), -.164), (c + .010 + .013 * math.cos(a), .036 + .013 * math.sin(a), -.184)], [.0034, .0028, .0006], 'Rope', n=5, smooth_path=2)


# Pieces of 10 cm that make up every rope in the world. One full lay each, so they join without a seam; the ends overlap a little.
def _lay(M, strands, off, rad, m, yarns=0, step=26, n=7):
    x0, x1 = -.0025, .1025
    for k in range(strands):
        def mid(x):
            a = 2 * PI * (k / strands + x / .10)
            return a, off * math.cos(a), off * math.sin(a)
        xs = [x0 + (x1 - x0) * i / step for i in range(step + 1)]
        if not yarns:
            M.tube([(x, *mid(x)[1:]) for x in xs], rad, m, n=n)
            continue
        for y in range(yarns):
            q = []
            for x in xs:
                a, cy, cz = mid(x)
                b = 2 * PI * (y / yarns - 2 * x / .10) + a
                q.append((x, cy + rad * .56 * math.cos(b), cz + rad * .56 * math.sin(b)))
            M.tube(q, rad * .47, m, n=6)


@job
def Prj_RopeBit0(M):
    """Hemp: three strands of five yarns each."""
    _lay(M, 3, .0068, .0072, 'Rope', 5, 24)


@job
def Prj_RopeBit1(M):
    """Steel cable: six strands round a core."""
    _lay(M, 6, .0067, .0035, 'Metal', 0, 22, 8)
    M.tube([(-.0025, 0, 0), (.1025, 0, 0)], .0042, 'MetalDark', n=8)


@job
def Prj_RopeBit2(M):
    """Climbing rope: woven sheath with a crossing pattern."""
    M.tube([(-.0025, 0, 0), (.05, 0, 0), (.1025, 0, 0)], .0114, 'RopeOrange', n=20)
    for s, m, w in ((1, 'FabricTeal', .0019), (-1, 'FabricTeal', .0019), (1, 'RopeOrange', .0014), (-1, 'RopeOrange', .0014)):
        for k in range(3):
            q = []
            for i in range(31):
                x = -.0025 + .105 * i / 30
                a = 2 * PI * (k / 3 + s * x / .10) + (0 if m == 'FabricTeal' else PI / 3)
                q.append((x, .0109 * math.cos(a), .0109 * math.sin(a)))
            M.tube(q, w, m, n=6)


@job
def Prj_RopeBit3(M):
    """Glowing line with thin rings."""
    M.tube([(-.0025, 0, 0), (.05, 0, 0), (.1025, 0, 0)], .0085, 'EmitCyan', n=16)
    for x in (.025, .075):
        M.torus(.0088, .0011, (x, 0, 0), 'PlasticWhite', rot=(0, 90, 0), n=20, k=6)


@job
def Scanner(M):
    grip(M, P, .110, 10)
    trigger(M, .040, .046, P)
    M.prism([(-.040, .044), (.130, .044), (.150, .060), (.150, .092), (-.030, .092), (-.046, .078)], .064, (0, 0, 0), 'PaintYellow', bevel=.009, seg=3)
    with M.at((-.018, 0, .130), (0, -28, 0)):
        M.box((.014, .118, .084), (0, 0, 0), P, bevel=.006)
        M.box((.002, .104, .070), (-.0078, 0, 0), 'ScreenMap', bevel=0)
    M.lathe([(.018, 0), (.040, .030), (.044, .040), (.036, .034), (.014, .010)], (.148, 0, .076), P, rot=(0, 90, 0), n=28, closed=True)
    M.cyl(.016, .008, (.166, 0, .076), 'EmitGreen', rot=(0, 90, 0), n=24)
    for s in (-1, 1):
        M.tube([(.090, s * .026, .092), (.110, s * .030, .150)], .0024, 'Metal', n=6)
        M.sphere(.0045, (.110, s * .030, .152), 'EmitRed', n=10)
        for i in range(3):
            M.box((.010, .002, .014), (.020 + i * .022, s * .0325, .068), 'Rubber', bevel=0)
    M.socket('Muzzle', (.180, 0, .076))
    M.socket('Eye', (-.05, 0, .14))
    M.socket('Left', (.05, .03, .06))


@job
def Medkit(M):
    with M.at((.06, 0, -.09)):
        M.box((.120, .260, .180), (0, 0, 0), 'PaintRed', bevel=.018, seg=4)
        M.box((.124, .264, .010), (0, 0, .020), 'PaintWhite', bevel=.002)
        for s in (-1, 1):
            M.box((.003, .084, .028), (s * .0605, 0, -.030), 'PaintWhite', bevel=0)
            M.box((.003, .028, .084), (s * .0605, 0, -.030), 'PaintWhite', bevel=0)
            M.box((.022, .030, .026), (.050, s * .080, .020), 'Metal', bevel=.004)
        M.tube([(0, -.060, .088), (0, -.050, .118), (0, .050, .118), (0, .060, .088)], .0095, P, n=12, smooth_path=4)
    M.socket('Muzzle', (.12, 0, 0))
    M.socket('Eye', (0, 0, .1))
    M.socket('Left', (0, .05, 0))


@job
def Designator(M):
    grip(M, P, .110, 12)
    trigger(M, .040, .046, P)
    M.prism([(-.060, .044), (.140, .044), (.140, .100), (.110, .112), (-.050, .112), (-.068, .092)], .072, (0, 0, 0), 'PaintOlive', bevel=.010, seg=3)
    for s in (-1, 1):
        M.lathe([(.014, 0), (.0190, .010), (.0215, .055), (.0190, .055), (.0165, .040)], (.136, s * .019, .080), P, rot=(0, 90, 0), n=24)
        M.cyl(.0160, .001, (.178, s * .019, .080), 'PaintNavy' if s < 0 else 'EmitRed', rot=(0, 90, 0), n=24, bevel=0)
        M.cyl(.0165, .026, (-.074, s * .019, .080), 'Rubber', rot=(0, 90, 0), n=24, bevel=.004)
    M.tube([(.040, -.030, .112), (.046, -.034, .230)], .0034, 'Metal', n=8)
    M.box((.060, .040, .006), (.030, .008, .114), 'ScreenCode', bevel=.001)
    M.cyl(.0080, .006, (.085, .022, .115), 'EmitRed', n=14)
    rail(M, -.040, .110, .044, 0, P, 180) if False else None
    M.socket('Muzzle', (.195, 0, .080))
    M.socket('Eye', (-.09, .019, .080))
    M.socket('Left', (.06, .035, .06))


@job
def Frag(M):
    M.sphere(.031, (0, 0, 0), 'PaintOlive', n=24, scale=(1, 1, 1.22))
    for i in range(6):
        M.torus(.0310 * math.cos((i - 2.5) * .38), .0014, (0, 0, .0378 * math.sin((i - 2.5) * .38)), 'PaintOlive', n=24, k=6)
    M.cyl(.0110, .018, (0, 0, .044), D, n=18)
    M.tube([(.006, 0, .054), (.030, 0, .050), (.036, 0, .010), (.034, 0, -.018)], .0042, 'Metal', n=8, smooth_path=4, flat=2.2)
    M.torus(.0115, .0014, (-.016, 0, .048), 'Metal', rot=(90, 0, 0), n=22, k=6)
    M.cyl(.0318, .004, (0, 0, .013), 'PaintYellow', n=28, inner=.028)
    M.socket('Muzzle', (0, 0, 0))
    M.socket('Eye', (0, 0, .1))


@job
def Crowbar(M):
    M.tube([(0, 0, -.12), (0, 0, .30), (0, 0, .50), (.014, 0, .560), (.052, 0, .588), (.088, 0, .568), (.112, 0, .524)], [.0125, .0125, .0125, .0125, .0125, .0110, .0050], 'PaintRed', n=8, smooth_path=5)
    M.tube([(0, 0, -.12), (-.004, 0, -.150), (.010, 0, -.185), (.026, 0, -.205)], [.0125, .0125, .0110, .0046], 'PaintRed', n=8, smooth_path=4)
    for i in range(9):
        M.torus(.0135, .0022, (0, 0, -.075 + i * .0165), 'Rubber', n=16, k=6)
    M.tube([(.092, 0, .562), (.114, 0, .521)], [.0085, .0048], 'Metal', n=8)
    M.socket('Muzzle', (.08, 0, .56))
    M.socket('Eye', (0, 0, .2))


# projectiles
@job
def Prj_Rocket(M):
    M.lathe([(.030, -.34), (.034, -.30), (.034, .06), (.056, .14), (.058, .22), (.034, .33), (.008, .40), (0, .405)], (0, 0, 0), 'PaintOlive', rot=(0, 90, 0), n=28)
    tubeX(M, .0590, .17, .19, 0, 'PaintYellow', n=28)
    for a in range(4):
        M.prism([(-.34, .030), (-.24, .030), (-.28, .105), (-.35, .105)], .005, (0, 0, 0), D, rot=(a * 90, 0, 0), bevel=.001)
    M.cyl(.024, .02, (-.345, 0, 0), 'EmitOrange', rot=(0, 90, 0), n=20)


@job
def Prj_Grenade(M):
    M.lathe([(.020, -.045), (.020, .010), (.014, .035), (0, .046)], (0, 0, 0), 'PaintOlive', rot=(0, 90, 0), n=22)
    tubeX(M, .0206, -.020, -.008, 0, 'Brass', n=22)


@job
def Prj_Missile(M):
    M.lathe([(.075, -.62), (.080, -.56), (.080, .42), (.050, .58), (.012, .68), (0, .69)], (0, 0, 0), 'PaintWhite', rot=(0, 90, 0), n=28)
    tubeX(M, .0815, .30, .36, 0, 'PaintRed', n=28)
    for a in range(4):
        M.prism([(-.60, .07), (-.38, .07), (-.46, .22), (-.62, .22)], .010, (0, 0, 0), 'PaintRed', rot=(a * 90, 0, 0), bevel=.002)
    M.cyl(.055, .03, (-.625, 0, 0), 'EmitOrange', rot=(0, 90, 0), n=22)


@job
def Prj_Shell(M):
    M.lathe([(.055, -.22), (.058, -.18), (.058, .06), (.036, .20), (.006, .29), (0, .292)], (0, 0, 0), 'Brass', rot=(0, 90, 0), n=26)


@job
def Prj_Plasma(M):
    M.sphere(.11, (0, 0, 0), 'EmitPurple', n=22)


@job
def Prj_Net(M):
    for i in range(8):
        a = i * PI / 4
        M.sphere(.030, (0, .42 * math.cos(a), .42 * math.sin(a)), 'Brass', n=12)
        M.tube([(-.06, 0, 0), (0, .42 * math.cos(a), .42 * math.sin(a))], .006, 'EmitGreen', n=5)
        for j in range(3):
            b, r0 = a + PI / 4, .13 + j * .13
            M.tube([(-.05 + j * .02, r0 * math.cos(a), r0 * math.sin(a)), (-.05 + j * .02, r0 * math.cos(b), r0 * math.sin(b))], .005, 'EmitGreen', n=5)


if __name__ == '__main__':
    argv = sys.argv[sys.argv.index('--') + 1:] if '--' in sys.argv else []
    flt = [a for a in argv if not a.startswith('--')]
    shots = []
    for k, fn in J.items():
        n = ('SM_' + k) if k.startswith('Prj') else 'SM_Wpn_' + k
        if flt and not any(f in n for f in flt):
            continue
        reset()
        M = Model(n)
        fn(M)
        ob = finish(M, uv_scale=4.5, ao_dist=.06, ao_samples=20)
        save_asset(ob, 'Weapons', 'box', model=M, precision=8 if 'Rope' in n else None)
        print('BUILT', n, tris(ob), [round(d, 3) for d in ob.dimensions], flush=True)
        if '--preview' in argv:
            p = os.path.join(RENDERS, 'tmp', n + '.png')
            shoot(p, ob, (.35, -1, .28), (620, 360), 1.02, 16, ground=False)
            shots.append(p)
    if shots:
        contact(shots, os.path.join(RENDERS, 'weapons_sheet.png'), cols=5, size=480)
