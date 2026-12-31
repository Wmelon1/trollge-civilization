"""Things for the fun of it: the office cat, pool table with balls and cue, the shooting range, what the new colleague wears, a portrait.
Pivot = the floor below, front faces +X. The cat: pivot between its paws; the head is a mesh of its own, attached at the neck.
Run: blender -b --python build_fun.py -- [filter] [--preview]"""
import sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import tclib
from tclib import *

CAT = 'Fun'
J = {}


def job(name, col='box', cat=CAT, ao=.25, uv=1.0, precision=None):
    def deco(fn):
        J[name] = (fn, col, cat, ao, uv, precision)
        return fn
    return deco


# ================================================================== the cat
FUR = 'FurBlack'
PALETTE['FurBlack'] = (.022, .019, .018, 0, .75)
PALETTE['FurWhite'] = (.74, .71, .66, 0, .8)
PALETTE['CatEye'] = (.62, .70, .08, 0, .08)
PALETTE['CatNose'] = (.42, .16, .15, 0, .45)


def blob(name, elems, res=.0065):
    """Metaballs melted into one body. elems: (x, y, z, r) or (a, b, ra, rb) for a limb."""
    mb = bpy.data.metaballs.new(name)
    mb.resolution = mb.render_resolution = res
    mb.threshold = .35
    ob = bpy.data.objects.new(name, mb)
    bpy.context.scene.collection.objects.link(ob)

    def ball(p, r):
        e = mb.elements.new()
        e.co = p
        e.radius = r * 1.50
        e.stiffness = 2.2
    for e in elems:
        if len(e) == 4 and isinstance(e[0], (int, float)):
            ball(e[:3], e[3])
        else:
            a, b, ra, rb = e
            a, b = Vector(a), Vector(b)
            n = max(2, int((b - a).length / (min(ra, rb) * .55)) + 1)
            for i in range(n + 1):
                t = i / n
                ball(a.lerp(b, t), ra + (rb - ra) * t)
    bpy.context.view_layer.update()
    me = bpy.data.meshes.new_from_object(ob.evaluated_get(bpy.context.evaluated_depsgraph_get()))
    bpy.data.objects.remove(ob)
    out = bpy.data.objects.new(name, me)
    bpy.context.scene.collection.objects.link(out)
    modify(out, 'SMOOTH', factor=.6, iterations=6)
    apply_mods(out)
    return out


def coat(M, ob, white, flow, tufts, long=.009, seed=1, puff=.0, skip=None):
    """Two colours of fur by face, and short tufts that break the outline. white(p, n) -> bool, flow(p, n) -> direction the hair lies."""
    me = ob.data
    me.materials.clear()
    for m in ('FurBlack', 'FurWhite'):
        me.materials.append(mat(m))
    rr = random.Random(seed)
    W = []
    for f in me.polygons:
        c = f.center
        j = Vector((rr.uniform(-1, 1), rr.uniform(-1, 1), rr.uniform(-1, 1))) * .0009
        w = white(c + j, f.normal)
        W.append(w)
        f.material_index = 1 if w else 0
        f.use_smooth = True
    areas = np.array([f.area for f in me.polygons])
    pick = np.random.default_rng(seed).choice(len(areas), size=tufts, p=areas / areas.sum())
    V, F, mi = [], [], []
    for i in pick:
        f = me.polygons[int(i)]
        v = [me.vertices[k].co for k in f.vertices]
        a, b = rr.random(), rr.random()
        if a + b > 1:
            a, b = 1 - a, 1 - b
        p = v[0] + (v[1] - v[0]) * a + (v[-1] - v[0]) * b
        n = f.normal
        d = Vector(flow(p, n))
        d = d - n * d.dot(n)
        d = d.normalized() if d.length > 1e-6 else n.orthogonal().normalized()
        if skip and skip(p):
            continue
        d = (d + n * (.13 + puff) + Vector((rr.uniform(-.14, .14), rr.uniform(-.14, .14), rr.uniform(-.14, .14)))).normalized()
        s = d.cross(n).normalized() * rr.uniform(.0006, .0012)
        L = long * rr.uniform(.6, 1.25) * (1 + puff)
        k = len(V)
        q = p - n * .0012
        V += [q - s, q + s, q + d * L * .55 + s * .7 + n * .0005, q + d * L * .55 - s * .7 + n * .0005, q + d * L]
        F += [(k, k + 1, k + 2, k + 3), (k + 3, k + 2, k + 4)]
        mi += [1 if W[int(i)] else 0] * 2
    t = bpy.data.meshes.new('tufts')
    t.from_pydata([tuple(x) for x in V], [], F)
    for m in ('FurBlack', 'FurWhite'):
        t.materials.append(mat(m))
    for f, k in zip(t.polygons, mi):
        f.material_index = k
        f.use_smooth = True
    to = bpy.data.objects.new('tufts', t)
    bpy.context.scene.collection.objects.link(to)
    for o in (ob, to):
        o['bevel'] = 0.0
        o['wear'] = 0.0
        M.parts.append(o)


def ik(a, c, la, lb, bend):
    """Middle joint of a leg between a and c."""
    a, c = Vector(a), Vector(c)
    d = c - a
    L = min(d.length, (la + lb) * .999)
    x = (la * la - lb * lb + L * L) / (2 * L)
    h = math.sqrt(max(0, la * la - x * x))
    n = d.normalized()
    b = Vector(bend)
    b = (b - n * b.dot(n)).normalized()
    return a + n * x + b * h


def paw(E, p, s=1.0):
    x, y, z = p
    E += [(x + .012 * s, y, z + .010, .0125 * s), (x + .021 * s, y - .006, z + .0085, .0085 * s), (x + .021 * s, y + .006, z + .0085, .0085 * s), (x, y, z + .013, .011 * s)]


def body(M, spine, legs, tail, sock=.05, puff=0.0, bib=True, seed=1, belly=0.0):
    """spine: [(point, radius)] rump to neck. legs: {'fl','fr','hl','hr'}: (hip, paw)."""
    E = []
    for (a, ra), (b, rb) in zip(spine, spine[1:]):
        E.append((a, b, ra, rb))
    for k, (hip, foot) in legs.items():
        hip, foot = Vector(hip), Vector(foot)
        up = foot + Vector((-.004, 0, .020))
        if k[0] == 'f':
            el = ik(hip, up, .088, .098, (-1, 0, .1))
            E += [(tuple(hip), tuple(el), .030, .019), (tuple(el), tuple(up), .0165, .0115)]
        else:
            hock = foot + Vector((-.030, 0, .062))
            kn = ik(hip, hock, .092, .088, (1, 0, .15))
            E += [(tuple(hip), tuple(kn), .044, .026), (tuple(kn), tuple(hock), .021, .0125), (tuple(hock), tuple(up), .0115, .0112)]
        paw(E, foot)
    for (a, ra), (b, rb) in zip(tail, tail[1:]):
        E.append((a, b, ra, rb))
    ob = blob('body', E)
    neck, chest = Vector(spine[-1][0]), Vector(spine[-2][0])
    tip = Vector(tail[-1][0])
    feet = [Vector(f) for _, f in legs.values()]

    def white(p, n):
        if (p - tip).length < .030:
            return True
        for f in feet:
            if abs(p.x - f.x) < .060 and abs(p.y - f.y) < .034 and p.z < f.z + sock + .004 * math.sin(p.y * 160) + .003 * math.sin(p.x * 190):
                return True
        d = p - chest
        front = n.x > .10 and p.x > chest.x - .01 and abs(p.y - chest.y) < .032 + .006 * math.sin(p.z * 70) and p.z < neck.z + .004
        under = n.z < -.62 and abs(p.y) < .034 and p.x > spine[0][0][0]
        return (bib and front and d.z > -.10) or under

    def flow(p, n):
        # away from the neck, down the legs, along the tail
        if min((p - Vector(t)).length for t, _ in tail[1:]) < .035:
            i = min(range(1, len(tail)), key=lambda i: (p - Vector(tail[i][0])).length)
            return Vector(tail[i][0]) - Vector(tail[i - 1][0])
        if p.z < chest.z - .07:
            return (-.2, 0, -1)
        return (p - neck) + Vector((0, 0, -.06))
    coat(M, ob, white, flow, 17000, .0090 if not puff else .0175, seed, puff)
    # collar with a bell and the name nobody chose
    d = (neck - chest).normalized()
    c = neck - d * .012
    q = d.to_track_quat('Z', 'Y').to_euler()
    M.torus(.0335, .0040, tuple(c), 'PlasticRed', rot=tuple(math.degrees(a) for a in q), n=40, k=10)
    f = Vector((1, 0, -.35))
    f = (f - d * f.dot(d)).normalized()
    M.sphere(.0075, tuple(c + f * .042), 'Gold', n=18)
    M.cyl(.0095, .0016, tuple(c + f * .044 + Vector((0, .013, -.006))), 'Brass', rot=(0, 90, 0), n=20)


def head(M, mood='open', seed=5):
    """Pivot = the neck, the nose points at +X."""
    c = Vector((.042, 0, .026))
    E = [(c.x - .002, 0, c.z + .001, .0335), (c.x + .012, 0, c.z - .004, .0235), (c.x + .034, .0080, c.z - .0165, .0088), (c.x + .034, -.0080, c.z - .0165, .0088), (c.x + .035, 0, c.z - .0085, .0068), (c.x + .026, 0, c.z - .025, .0080),
         (c.x + .010, .0205, c.z - .013, .0135), (c.x + .010, -.0205, c.z - .013, .0135), ((0, 0, 0), (c.x - .014, 0, c.z - .010), .026, .024)]
    ob = blob('head', E, .0030)

    def surf(y, z):
        hit, at, n, _ = ob.ray_cast((.3, y, z), (-1, 0, 0))
        return at.x if hit else c.x + .03
    back = mood == 'hiss'

    def white(p, n):
        # the muzzle, and a blaze that runs up between the eyes
        z = p.z - c.z
        return (p.x > c.x + .018 and z < -.006 + abs(p.y) * .10) or (p.x > c.x and abs(p.y) < .0042 + max(0, .004 - z) * .55 and z < .024) or (z < -.024 and p.x > .02)
    # short fur, none on the eyes, the nose and the mouth
    eye = [Vector((surf(s * .0162, c.z + .0045), s * .0162, c.z + .0045)) for s in (-1, 1)]
    nx, mx, jx = surf(0, c.z - .0085), surf(0, c.z - .0175), surf(0, c.z - .025)
    skip = lambda p: any((p - b).length < .0125 for b in eye) or (p.x > nx - .008 and abs(p.y) < .010)
    coat(M, ob, white, lambda p, n: Vector((-1, p.y * 9, (p.z - c.z) * 6)), 7000, .0048 if mood != 'hiss' else .0072, seed, 0 if mood != 'hiss' else .15, skip)
    for s in (-1, 1):
        # ears: a bent triangle with a pink inside
        with M.at((c.x - .004 - (.010 if back else 0), s * .0245, c.z + .026), ((s * 62) if back else (s * 16), -26 if back else -6, s * (-34 if back else -20))):
            w, h, t = .0175, .036, .0032
            v = [(t, -w, 0), (t, w, 0), (0, 0, h), (-t * 2.2, -w * .9, 0), (-t * 2.2, w * .9, 0), (t * 2.1, 0, .004)]
            M.add(v, [(0, 5, 2), (5, 1, 2), (4, 3, 2), (3, 0, 2), (1, 4, 2), (0, 3, 4, 1, 5)], 'FurBlack', bevel=.0009, seg=2, smooth=True, wear=0)
            M.add([(t * 1.15 + .0007, -w * .62, .004), (t * 1.15 + .0007, w * .62, .004), (.0012, 0, h * .80), (t * 2.1 + .0009, 0, .006)], [(0, 3, 2), (3, 1, 2)], 'CatNose', smooth=True, wear=0)
            rr = random.Random(9 + s)
            for i in range(9):
                y = rr.uniform(-w * .7, w * .7)
                M.tube([(t, y, .001), (t + .004, y * .8, .010), (t + .005, y * .5, .019)], [.0006, .0005, .0001], 'FurWhite', n=4, smooth_path=2)
        # eyes
        e = eye[(s + 1) // 2] - Vector((.0062, s * .0004, 0))
        if mood == 'shut':
            q = lambda y, z: (surf(y, z) + .0010, y, z)
            M.tube([q(e.y - .008, e.z + .001), q(e.y, e.z - .0030), q(e.y + .008, e.z + .001)], .0011, 'PaintBlack', n=6, smooth_path=4)
        else:
            with M.at(tuple(e), (0, 2, s * 22)):
                M.sphere(.0108, (-.0030, 0, 0), 'CatEye', n=30)
                w = .0060 if mood == 'hiss' else .0034
                M.sphere(.0080, (.0008, 0, 0), 'PlasticBlack', n=24, scale=(.92, w / .0080, 1.0))
                M.torus(.0102, .0010, (.0004, 0, 0), 'PlasticBlack', rot=(0, 90, 0), n=30, k=8)
                M.sphere(.0012, (.0074, -s * .0028, .0036), 'PlasticWhite', n=10)
        for i in range(4):
            a = (-8 + i * 7) * (1 if mood != 'hiss' else -1.6)
            r = math.radians(a)
            M.tube([(surf(s * .010, c.z - .016 + i * .0014) - .001, s * .010, c.z - .016 + i * .0014), (c.x + .040, s * .036, c.z - .012 + math.sin(r) * .02), (c.x + .026, s * .062, c.z - .016 + math.sin(r) * .05)], [.00042, .00034, .00008], 'PaintWhite', n=5, smooth_path=4)
    M.prism([(-.0056, .0034), (.0056, .0034), (.0024, -.0036), (-.0024, -.0036)], .0070, (nx - .0010, 0, c.z - .0085), 'CatNose', axis='x', bevel=.0016, seg=3)
    if mood == 'hiss':
        M.sphere(.0105, (mx - .0055, 0, c.z - .0235), 'CatNose', n=24, scale=(.80, .95, .85))
        M.sphere(.0090, (mx - .0025, 0, c.z - .0238), 'PlasticBlack', n=22, scale=(.75, .88, .72))
        M.sphere(.0052, (mx - .0005, 0, c.z - .0275), 'CatNose', n=18, scale=(1.0, .9, .45))
        for s in (-1, 1):
            M.cyl(.0013, .0075, (mx + .0035, s * .0048, c.z - .0205), 'Teeth', rot=(180, 0, 0), n=8, r2=.0002, bevel=0)
            M.cyl(.0010, .0050, (mx + .0030, s * .0040, c.z - .0285), 'Teeth', n=8, r2=.0002, bevel=0)
    else:
        q = lambda y, z: (surf(y, z) + .0005, y, z)
        for s in (-1, 1):
            M.tube([q(0, c.z - .0122), q(s * .0010, c.z - .0160), q(s * .0062, c.z - .0198), q(s * .0112, c.z - .0186)], .0006, 'PlasticBlack', n=5, smooth_path=4)


PALETTE['PlasticBlack'] = (.012, .012, .013, 0, .22)
PALETTE['FabricGreen'] = (.02, .16, .07, 0, .9)


def big_head(M, mood):
    head(M, mood)
    for ob in M.parts:
        ob.data.transform(Matrix.Scale(1.18, 4))


for _m in ('open', 'shut', 'hiss'):
    J['SM_Cat_Head_' + _m.title()] = (lambda M, m=_m: big_head(M, m), 'none', CAT, .04, 7.0, 8)


def walk(M, f):
    """One of eight pictures of a cat on its way."""
    t = f / 8
    bob = .004 * math.sin(4 * PI * t)
    sway = .006 * math.sin(2 * PI * t)

    def step(ph):
        p = (t + ph) % 1
        if p < .6:
            return .055 - .11 * p / .6, 0
        q = (p - .6) / .4
        return -.055 + .11 * (q * q * (3 - 2 * q)), .034 * math.sin(PI * q)
    legs = {}
    for k, ph, x, y, z in (('hl', 0, -.140, .036, .190), ('fl', .25, .115, .030, .205), ('hr', .5, -.140, -.036, .190), ('fr', .75, .115, -.030, .205)):
        dx, dz = step(ph)
        legs[k] = ((x, y, z + bob), (x + dx + (.012 if k[0] == 'f' else .018), y * .8, dz))
    sp = [((-.165, sway, .215 + bob), .050), ((-.060, -sway * .4, .214 + bob), .056), ((.060, -sway, .212 + bob), .056), ((.128, 0, .224 + bob), .050), ((.178, 0, .262 + bob), .032)]
    w = .030 * math.sin(2 * PI * t)
    tail = [((-.190, sway, .235 + bob), .017), ((-.235, w * .3, .275 + bob), .0135), ((-.262, w * .7, .335 + bob), .0125), ((-.262, w, .395 + bob), .0115), ((-.240, w * 1.2, .435 + bob), .0095)]
    body(M, sp, legs, tail, seed=3)


for _f in range(8):
    J[f'SM_Cat_Walk{_f}'] = (lambda M, f=_f: walk(M, f), 'none', CAT, .06, 6.0, 8)


@job('SM_Cat_Sit', 'none', ao=.06, uv=6.0, precision=8)
def CatSit(M):
    legs = {'fl': ((.066, .026, .190), (.092, .021, 0)), 'fr': ((.066, -.026, .190), (.092, -.021, 0)), 'hl': ((-.065, .052, .078), (.020, .058, 0)), 'hr': ((-.065, -.052, .078), (.020, -.058, 0))}
    sp = [((-.088, 0, .062), .062), ((-.060, 0, .110), .066), ((-.008, 0, .168), .058), ((.044, 0, .218), .048), ((.066, 0, .272), .032)]
    tail = [((-.130, .010, .032), .017), ((-.128, .080, .018), .0145), ((-.060, .122, .015), .0130), ((.020, .112, .014), .0125), ((.078, .080, .014), .0105)]
    body(M, sp, legs, tail, seed=4)


@job('SM_Cat_Sleep', 'none', ao=.06, uv=6.0, precision=8)
def CatSleep(M):
    """Curled up, the tail over the nose."""
    E = []
    pts = []
    for i in range(15):
        a = math.radians(62 + i * 17.5)
        w = math.sin(i / 14 * PI)
        r = .080 - .006 * w
        pts.append(((r * math.cos(a), r * math.sin(a), .044 + .010 * w), .040 + .020 * w))
    for (a, ra), (b, rb) in zip(pts, pts[1:]):
        E.append((a, b, ra, rb))
    E += [(0, 0, .034, .052), ((.030, -.060, .030), (.092, -.018, .016), .024, .013), ((.020, .050, .030), (.088, .030, .016), .030, .014)]
    paw(E, (.094, -.012, .004))
    paw(E, (.090, .030, .004))
    tl = [(math.radians(52 - i * 13), .118 + .002 * i) for i in range(9)]
    tail = [((r * math.cos(a), r * math.sin(a), .020), .0165 - i * .0008) for i, (a, r) in enumerate(tl)]
    for (a, ra), (b, rb) in zip(tail, tail[1:]):
        E.append((a, b, ra, rb))
    ob = blob('body', E)
    tip = Vector(tail[-1][0])
    coat(M, ob, lambda p, n: (p - tip).length < .030 or min((p - Vector((.094, -.012, .010))).length, (p - Vector((.090, .030, .010))).length) < .024, lambda p, n: (-p.y, p.x, -.2), 17000, .0095, 6)


@job('SM_Cat_Hiss', 'none', ao=.06, uv=6.0, precision=8)
def CatHiss(M):
    """The arch everybody knows, twice as big as the cat."""
    legs = {'fl': ((.092, .032, .215), (.150, .036, 0)), 'fr': ((.092, -.032, .215), (.138, -.038, 0)), 'hl': ((-.100, .038, .215), (-.085, .044, 0)), 'hr': ((-.100, -.038, .215), (-.105, -.046, 0))}
    sp = [((-.120, 0, .235), .050), ((-.075, 0, .300), .054), ((0, 0, .328), .056), ((.070, 0, .285), .054), ((.112, 0, .235), .048), ((.160, 0, .222), .032)]
    tail = [((-.140, 0, .262), .022), ((-.172, .008, .325), .024), ((-.176, 0, .395), .025), ((-.160, -.010, .455), .022), ((-.138, 0, .500), .013)]
    body(M, sp, legs, tail, puff=.55, seed=8)


# ================================================================== the pool table: 128 x 70 cm to the outside, 112 x 56 to the cushions
PX, PY, PZ = 1.120, .560, .800
POCKETS = [(sx * 1.138, sy * .578, .066) for sx in (-1, 1) for sy in (-1, 1)] + [(0, sy * .606, .062) for sy in (-1, 1)]


@job('SM_Fur_PoolTable', 'ucx', 'Furniture', ao=.3)
def PoolTable(M):
    """Without balls: the game puts them there."""
    slate = M.box((2.46, 1.34, .050), (0, 0, PZ - .025), 'FabricGreen', bevel=0)
    cutters = [M.cyl(r, .4, (x, y, PZ), 'FabricGreen', n=40, bevel=0) for x, y, r in POCKETS]
    M.cut(slate, *cutters)
    # cushions: six noses with cut corners
    def nose(a, b, inward):
        a, b, n = Vector(a), Vector(b), Vector(inward)
        d = (b - a).normalized()
        k = .034
        ring = lambda p, s: [tuple(p + Vector((0, 0, PZ))), tuple(p + Vector((0, 0, PZ + .034))), tuple(p + n * .052 + d * s * k * 1.35 + Vector((0, 0, PZ + .036))), tuple(p + n * .056 + d * s * k * 1.45 + Vector((0, 0, PZ + .031))), tuple(p + n * .040 + d * s * k + Vector((0, 0, PZ)))]
        M.loft([ring(a, 1), ring(b, -1)], 'FabricGreen', smooth=False)
    o = .056
    for s in (-1, 1):
        nose((s * (PX + o), -PY + .030, 0), (s * (PX + o), PY - .030, 0), (-s, 0, 0))
        for q in (-1, 1):
            nose((min(q * .062, q * (PX - .030)), s * (PY + o), 0), (max(q * .062, q * (PX - .030)), s * (PY + o), 0), (0, -s, 0))
    # rails of dark wood with mother of pearl
    rails = []
    for s in (-1, 1):
        rails.append(M.box((2.56, .090, .052), (0, s * .655, PZ + .012), 'WoodDark', bevel=.014, seg=4))
        rails.append(M.box((.108, 1.40, .052), (s * 1.226, 0, PZ + .012), 'WoodDark', bevel=.014, seg=4))
    for r in rails:
        cs = [M.cyl(rr + .004, .3, (x, y, PZ), 'WoodDark', n=40, bevel=0) for x, y, rr in POCKETS]
        M.cut(r, *cs)
    for s in (-1, 1):
        for i in range(-4, 5):
            if i:
                M.cyl(.0055, .003, (i * .28 - math.copysign(.0, i), s * .655, PZ + .0385), 'PlasticWhite', n=16, bevel=.0008)
        for i in (-1, 0, 1):
            M.cyl(.0055, .003, (s * 1.226, i * .28, PZ + .0385), 'PlasticWhite', n=16, bevel=.0008)
    # pockets: brass rim, leather bag
    for x, y, r in POCKETS:
        M.torus(r + .003, .0062, (x, y, PZ + .038), 'Brass', n=44, k=12)
        M.lathe([(r + .001, 0), (r * .98, -.050), (r * .86, -.110), (r * .45, -.142), (.002, -.148)], (x, y, PZ + .032), 'LeatherBlack', n=36)
        M.lathe([(r - .003, 0), (r * .94, -.050), (r * .80, -.106), (r * .40, -.134), (.002, -.138)][::-1], (x, y, PZ + .032), 'LeatherBlack', n=36)
        for k in range(8):
            a = k * PI / 4
            M.tube([(x + r * math.cos(a), y + r * math.sin(a), PZ - .02), (x + r * .90 * math.cos(a), y + r * .90 * math.sin(a), PZ - .07), (x + r * .5 * math.cos(a), y + r * .5 * math.sin(a), PZ - .112)], .0030, 'Leather', n=6, smooth_path=3)
    # body and legs
    for s in (-1, 1):
        M.box((2.30, .030, .150), (0, s * .600, PZ - .100), 'WoodDark', bevel=.006)
        M.box((.030, 1.17, .150), (s * 1.150, 0, PZ - .100), 'WoodDark', bevel=.006)
        M.box((2.10, .008, .060), (0, s * .618, PZ - .100), 'Wood', bevel=.002)
        M.box((.008, .98, .060), (s * 1.168, 0, PZ - .100), 'Wood', bevel=.002)
        for q in (-1, 1):
            with M.at((q * .98, s * .46, 0)):
                M.box((.200, .200, .100), (0, 0, .610), 'WoodDark', bevel=.012, seg=3)
                M.lathe([(0, 0), (.062, 0), (.078, .012), (.082, .032), (.070, .055), (.048, .075), (.052, .095), (.040, .130), (.056, .300), (.080, .430), (.086, .490), (.070, .520), (.060, .540), (.090, .556), (.090, .570), (0, .570)], (0, 0, 0), 'WoodDark', n=36)
                M.torus(.050, .0050, (0, 0, .085), 'Brass', n=32, k=8)
                M.torus(.066, .0050, (0, 0, .530), 'Brass', n=32, k=8)
    M.box((.120, .006, .034), (0, .6235, PZ - .100), 'Brass', bevel=.002)
    M.text('TC BILLIARDS', .013, (0, .6270, PZ - .100), 'PaintBlack', rot=(90, 0, 180), depth=.0006)
    # chalk and triangle on the rail
    M.box((.020, .020, .020), (.52, .662, PZ + .048), 'PlasticBlue', bevel=.002)
    M.col((2.50, 1.34, .22), (0, 0, .72))
    for s in (-1, 1):
        for q in (-1, 1):
            M.col((.17, .17, .62), (q * .98, s * .46, .31))


BALLS = ['PlasticWhite', 'PlasticYellow', 'PlasticBlue', 'PlasticRed', 'PlasticPurple', 'PlasticOrange', 'PlasticGreen', 'PlasticMaroon', 'PlasticBlack']
PALETTE['PlasticYellow'] = (.78, .50, .03, 0, .25)
PALETTE['PlasticPurple'] = (.16, .04, .30, 0, .25)
PALETTE['PlasticOrange'] = (.78, .22, .02, 0, .25)
PALETTE['PlasticMaroon'] = (.24, .02, .03, 0, .25)
PALETTE['PlasticBlack'] = (.012, .012, .013, 0, .22)
BR = .0286


def ball(M, i):
    """Pivot = the middle of the ball."""
    col = BALLS[i if i < 9 else i - 8]
    if i < 9:
        M.sphere(BR, (0, 0, 0), col, n=56)
        if i == 0:
            for a in range(6):
                d = Vector(((1, 0, 0), (-1, 0, 0), (0, 1, 0), (0, -1, 0), (0, 0, 1), (0, 0, -1))[a])
                with M.at(tuple(d * (BR - .0001)), tuple(math.degrees(q) for q in d.to_track_quat('Z', 'Y').to_euler())):
                    M.cyl(.0016, .0005, (0, 0, 0), 'PlasticRed', n=16, bevel=0)
            return
    else:
        z = BR * .56
        rows = lambda lo, hi, k: [(BR * math.cos(t), BR * math.sin(t)) for t in [lo + (hi - lo) * q / k for q in range(k + 1)]]
        b = math.asin(.56)
        M.lathe(rows(-b, b, 22), (0, 0, 0), col, n=56)
        for s in (-1, 1):
            M.lathe([(max(r, 0), zz) for r, zz in (rows(b, PI / 2, 14) if s > 0 else rows(-PI / 2, -b, 14))], (0, 0, 0), 'PlasticWhite', n=56)
    for s in (-1, 1):
        with M.at((s * (BR - .0011), 0, 0), (0, 90 * s, 0)):
            M.lathe([(.0088, 0), (.0086, .0009), (.005, .00125), (0, .0014)], (0, 0, 0), 'PlasticWhite', n=32)
            M.text(str(i), .0098, (0, 0, .0013), 'PlasticBlack', rot=(0, 0, 90 * s), depth=.0002)


for _i in range(16):
    J[f'SM_Fun_Ball{_i:02d}'] = (lambda M, i=_i: ball(M, i), 'none', CAT, 0, 2.0, 10)


@job('SM_Fun_Cue', 'none', ao=0, uv=2.0, precision=8)
def Cue(M):
    """The tip is at the origin, the butt at -X."""
    with M.at((0, 0, 0), (0, -90, 0)):
        M.lathe([(0, 0), (.0062, 0), (.0066, .003), (.0066, .008)], (0, 0, 0), 'PlasticBlue', n=24)
        M.lathe([(.0066, .008), (.0066, .034)], (0, 0, 0), 'PlasticWhite', n=24)
        M.lathe([(.0066, .034), (.0078, .40), (.0106, .74)], (0, 0, 0), 'Wood', n=24)
        M.lathe([(.0108, .74), (.0112, .752)], (0, 0, 0), 'Brass', n=24)
        M.lathe([(.0110, .752), (.0126, 1.02)], (0, 0, 0), 'WoodDark', n=24)
        M.lathe([(.0129, 1.02), (.0140, 1.30)], (0, 0, 0), 'LeatherBlack', n=24)
        M.lathe([(.0138, 1.30), (.0146, 1.42), (.0140, 1.435), (0, 1.436)], (0, 0, 0), 'WoodDark', n=24)
        for z in (1.02, 1.30, 1.40):
            M.torus(.0136, .0008, (0, 0, z), 'Brass', n=28, k=6)


@job('SM_Fun_CueRack', 'none', ao=.1)
def CueRack(M):
    """On the wall beside the table: cues, triangle, score beads."""
    for z in (.62, 1.72):
        M.box((.055, .62, .050), (.034, 0, z), 'WoodDark', bevel=.008)
    M.box((.018, .70, 1.30), (.010, 0, 1.17), 'WoodDark', bevel=.006)
    for i in range(6):
        y = -.225 + i * .09
        with M.at((.052, y, .63), (0, 0, 0)):
            M.lathe([(0, 0), (.0146, 0), (.0136, .12), (.0128, .40), (.0108, .70), (.0078, 1.04), (.0066, 1.43), (0, 1.436)], (0, 0, 0), ('Wood', 'WoodDark', 'Wood')[i % 3], n=18)
            M.torus(.0132, .0009, (0, 0, .40), 'Brass', n=22, k=6)
    M.box((.020, .66, .030), (.040, 0, 1.78), 'Brass', bevel=.004)


# ================================================================== the shooting range
def cutout(M, face):
    """Pops up on a hinge: pivot = the hinge, the target stands on +Z and looks at +X."""
    M.cyl(.016, .62, (0, 0, .010), 'MetalDark', rot=(90, 0, 0), n=20)
    M.box((.014, .050, .74), (-.006, -.10, .36), 'Wood', bevel=.002)
    M.box((.014, .050, .74), (-.006, .10, .36), 'Wood', bevel=.002)


@job('SM_Rng_Troll', 'ucx', ao=.1)
def RngTroll(M):
    """The famous face, printed on plywood, on a body of ink."""
    import build_trollge as BT
    cutout(M, 1)
    body_ = [(-.050, .06), (.050, .06), (.045, .92), (.030, 1.02), (-.030, 1.02), (-.045, .92)]
    M.prism(body_, .016, (.006, 0, 0), 'PaintBlack', axis='x', bevel=.002)
    for s in (-1, 1):
        M.prism([(s * .030, .96), (s * .055, .93), (s * .270, .42), (s * .235, .40)], .016, (.006, 0, 0), 'PaintBlack', axis='x', bevel=.002)
    f = BT.sculpt_head('p1', 2.1 / 802, 13, .036, .040, .0036, BT.relief_p1, 26000, 12)
    lo = [min(v.co[i] for v in f.data.vertices) for i in range(3)]
    hi = [max(v.co[i] for v in f.data.vertices) for i in range(3)]
    k = .78 / (hi[1] - lo[1])
    mid = [(a + b) / 2 for a, b in zip(lo, hi)]
    f.data.transform(Matrix.Translation((.010, 0, 1.30)) @ Matrix.Diagonal((k * .30, k, k, 1)) @ Matrix.Translation((-mid[0], -mid[1], -mid[2])))
    f['keep_uv'] = 1
    f['var'] = 0.0           # vertex blue: the face material shows its picture where this is 0, plain white elsewhere
    M.parts.append(f)
    M.col((.04, .74, .66), (0, 0, 1.30))
    M.col((.04, .30, .90), (0, 0, .52))


@job('SM_Rng_Clerk', 'ucx', ao=.1)
def RngClerk(M):
    """Do not shoot: he only wanted to bring the invoices."""
    cutout(M, 0)
    M.prism([(-.24, .05), (.24, .05), (.25, .95), (.19, 1.08), (.07, 1.13), (-.07, 1.13), (-.19, 1.08), (-.25, .95)], .016, (.006, 0, 0), 'PlasticBlue', axis='x', bevel=.002)
    M.prism([(.115 * math.cos(a), 1.29 + .150 * math.sin(a)) for a in [i * PI / 20 for i in range(40)]], .016, (.006, 0, 0), 'PlasticBeige', axis='x', bevel=.002)
    M.prism([(-.12, 1.30), (.12, 1.30), (.125, 1.40), (.06, 1.465), (-.06, 1.465), (-.125, 1.40)], .010, (.012, 0, 0), 'WoodDark', axis='x', bevel=.002)
    M.prism([(-.060, 1.125), (.060, 1.125), (.022, .98), (-.022, .98)], .006, (.016, 0, 0), 'PlasticWhite', axis='x', bevel=.001)
    M.prism([(-.020, 1.10), (.020, 1.10), (.028, .82), (0, .77), (-.028, .82)], .006, (.020, 0, 0), 'PlasticRed', axis='x', bevel=.001)
    for s in (-1, 1):
        M.torus(.030, .0035, (.018, s * .045, 1.295), 'PaintBlack', rot=(0, 90, 0), n=24, k=6)
        M.cyl(.007, .004, (.018, s * .045, 1.295), 'PaintBlack', rot=(0, 90, 0), n=14)
        M.prism([(s * .24, .92), (s * .33, .60), (s * .28, .58), (s * .19, .80)], .012, (.012, 0, 0), 'PlasticBlue', axis='x', bevel=.002)
    M.tube([(.018, -.035, 1.215), (.018, 0, 1.200), (.018, .035, 1.215)], .0035, 'PaintBlack', n=6, smooth_path=4)
    M.box((.008, .28, .20), (.022, .16, .56), 'Paper', rot=(6, 0, 0), bevel=.001)
    M.text('INVOICES', .036, (.027, .16, .60), 'PaintBlack', depth=.001)
    M.col((.04, .50, 1.10), (0, 0, .58))
    M.col((.04, .26, .34), (0, 0, 1.30))


@job('SM_Rng_Base', 'none', ao=.1)
def RngBase(M):
    """What a target hides in: a steel trough with an armoured lip towards the shooters (+X)."""
    M.box((.30, .92, .030), (0, 0, .015), 'MetalDark', bevel=.006)
    M.prism([(.10, 0), (.24, 0), (.13, .17), (.10, .17)], .92, (0, 0, .02), 'MetalPlate', bevel=.004)
    M.box((.10, .006, .10), (.172, -.463, .07), 'Hazard', bevel=0)
    for s in (-1, 1):
        M.box((.12, .05, .13), (-.02, s * .37, .085), 'PaintRed', bevel=.008)
        M.cyl(.010, .012, (.045, s * .37, .11), 'EmitRed', rot=(0, 90, 0), n=14)


@job('SM_Rng_Counter', 'ucx', ao=.25)
def RngCounter(M):
    """One lane, 2.4 m wide: bench, screens at the sides, lamp. The shooter stands at -X."""
    M.box((.62, 2.36, .050), (0, 0, 1.000), 'WoodDark', bevel=.008)
    M.box((.56, 2.30, .012), (0, 0, 1.030), 'Rubber', bevel=.002)
    M.box((.040, 2.34, .960), (.24, 0, .490), 'PaintOlive', bevel=.004)
    for i in range(5):
        M.box((.012, .38, .80), (.266, -.92 + i * .46, .49), 'PaintOlive', bevel=.006)
    M.box((.06, 2.36, .05), (.24, 0, .025), 'MetalDark', bevel=.006)
    for s in (-1, 1):
        M.box((1.05, .050, 2.15), (.02, s * 1.185, 1.075), 'PaintOlive', bevel=.006)
        M.box((.95, .012, .85), (.02, s * 1.155, 1.55), 'FabricGrey', bevel=.004)
        M.box((1.05, .064, .040), (.02, s * 1.185, 2.16), 'MetalDark', bevel=.006)
    M.box((.10, 2.30, .070), (.38, 0, 2.18), 'MetalDark', bevel=.008)
    M.box((.030, 2.10, .012), (.38, 0, 2.140), 'EmitWarm', bevel=0)
    # ear protection, boxes of rounds, a note
    M.tube([(-.16, .78, 1.05), (-.16, .74, 1.14), (-.16, .66, 1.17), (-.16, .58, 1.14), (-.16, .54, 1.05)], .008, 'PaintBlack', n=10, smooth_path=6)
    for y in (.78, .54):
        M.lathe([(0, 0), (.036, 0), (.042, .010), (.040, .030), (.026, .040), (0, .040)], (-.16, y, 1.075), 'PaintRed', rot=(90 if y < .6 else -90, 0, 0), n=30)
    for i in range(3):
        M.box((.085, .130, .050), (.02 + i * .012, -.76 - (i % 2) * .15, 1.061 + (i // 2) * .05), 'PaintOlive', rot=(0, 0, 8 * i - 6), bevel=.004)
        M.box((.050, .100, .002), (.02 + i * .012, -.76 - (i % 2) * .15, 1.087 + (i // 2) * .05), 'PaintYellow', rot=(0, 0, 8 * i - 6), bevel=0)
    for i in range(7):
        M.lathe([(0, 0), (.0055, 0), (.0055, .030), (.0030, .036), (0, .044)], (-.05 + (i % 3) * .035, -.40 - (i // 3) * .03, 1.037), 'Brass', n=14)
    M.col((.60, 2.36, 1.04), (0, 0, .52))
    for s in (-1, 1):
        M.col((1.05, .06, 2.15), (.02, s * 1.185, 1.075))


@job('SM_Rng_Console', 'ucx', ao=.2)
def RngConsole(M):
    """Starts a round. The screen faces +X."""
    M.box((.30, .42, .040), (0, 0, .020), 'MetalDark', bevel=.010)
    M.box((.13, .20, .94), (-.02, 0, .500), 'PaintBlack', bevel=.010)
    with M.at((.02, 0, 1.06), (0, -38, 0)):
        M.box((.050, .50, .36), (0, 0, 0), 'PaintBlack', bevel=.010)
        M.box((.004, .42, .20), (.0265, 0, .055), 'Screen', bevel=0)
        M.lathe([(0, 0), (.046, 0), (.046, .010), (.040, .014), (0, .014)], (.025, 0, -.105), 'PaintYellow', rot=(0, 90, 0), n=36)
        M.lathe([(0, 0), (.033, 0), (.033, .016), (.028, .022), (0, .024)], (.038, 0, -.105), 'EmitRed', rot=(0, 90, 0), n=36)
        for s in (-1, 1):
            M.cyl(.010, .008, (.027, s * .13, -.105), 'EmitGreen', rot=(0, 90, 0), n=16)
    M.box((.008, .36, .05), (.052, 0, .82), 'Hazard', bevel=0)
    M.col((.30, .46, 1.22), (0, 0, .61))


@job('SM_Rng_Board', 'none', ao=.1)
def RngBoard(M):
    """High scores, hangs on a wall. The game writes on it."""
    M.box((.050, 1.62, 1.16), (.025, 0, 1.72), 'WoodDark', bevel=.012, seg=3)
    M.box((.010, 1.50, 1.04), (.050, 0, 1.72), 'PaintBlack', bevel=.002)
    for s in (-1, 1):
        for q in (-1, 1):
            M.cyl(.012, .010, (.052, s * .775, 1.72 + q * .545), 'Brass', rot=(0, 90, 0), n=18)


@job('SM_Rng_Trap', 'ucx', ao=.3)
def RngTrap(M):
    """End of the lanes, 2.4 m wide: rubber slats and sandbags that swallow what misses. Front +X."""
    M.box((.10, 2.40, 2.60), (-.05, 0, 1.30), 'MetalPlate', bevel=.004)
    for i in range(12):
        M.box((.050, 2.38, .20), (.035, 0, .52 + i * .178), 'Rubber', rot=(0, 12, 0), bevel=.006)
    rr = random.Random(5)
    for r_ in range(3):
        for i in range(5 if r_ % 2 == 0 else 4):
            M.box((.34, .47, .16), (.18 - r_ * .04 + rr.uniform(-.01, .01), -.96 + i * .48 + (r_ % 2) * .24, .08 + r_ * .145), 'Burlap', rot=(rr.uniform(-3, 3), rr.uniform(-3, 3), rr.uniform(-4, 4)), bevel=.055, seg=4)
    M.col((.20, 2.40, 2.60), (0, 0, 1.30))


# ================================================================== the new colleague
@job('SM_Troy_Outfit', 'none', ao=.04, uv=3.0, precision=8)
def Troy(M):
    """Worn by a docile Trollge (SM_Trollge_P1, neck 1.17 m up): collar, tie, name badge, mug and briefcase."""
    y0 = .012
    M.lathe([(.052, 0), (.056, .004), (.050, .046), (.046, .046), (.049, .004)], (-.030, y0, 1.105), 'PlasticWhite', n=40, closed=True)
    for s in (-1, 1):
        M.prism([(0, .040), (s * .046, .034), (s * .052, -.018), (s * .012, -.006)], .006, (.030, y0, 1.110), 'PlasticWhite', rot=(0, 14, 0), axis='x', bevel=.0014)
    M.prism([(-.020, .020), (.020, .020), (.013, -.026), (-.013, -.026)], .020, (.036, y0, 1.108), 'FabricRed', rot=(0, 6, 0), axis='x', bevel=.004, seg=3)
    M.prism([(-.012, 0), (.012, 0), (.034, -.330), (0, -.385), (-.034, -.330)], .007, (.044, y0, 1.086), 'FabricRed', rot=(0, 2, 0), axis='x', bevel=.002)
    for i in range(5):
        M.prism([(-.016 - i * .003, 0), (-.016 - i * .003, -.012), (.016 + i * .003, .014), (.016 + i * .003, .026)], .0015, (.0482, y0, 1.030 - i * .058), 'Gold', rot=(0, 2, 0), axis='x', bevel=0)
    M.box((.004, .060, .004), (.0495, y0, .935), 'Gold', bevel=.001)
    # badge on a lanyard
    M.box((.003, .070, .046), (.050, y0 + .052, .985), 'PlasticWhite', rot=(0, 0, 0), bevel=.001)
    M.box((.0035, .070, .012), (.0503, y0 + .052, 1.003), 'PlasticBlue', bevel=0)
    M.text('TROY', .017, (.0520, y0 + .052, .982), 'PaintBlack', depth=.0004)
    M.text('LEDGE', .0085, (.0520, y0 + .052, .969), 'PaintBlack', depth=.0004)
    M.box((.006, .012, .012), (.048, y0 + .052, 1.013), 'Chrome', bevel=.002)
    # coffee in one hand
    with M.at((.055, -.345, .545)):
        M.lathe([(0, 0), (.034, 0), (.038, .008), (.039, .090), (.0355, .090), (.0345, .012), (0, .010)], (0, 0, 0), 'PlasticWhite', n=36)
        M.cyl(.0350, .002, (0, 0, .076), 'Bark', n=30, bevel=0)
        M.tube([(-.036, 0, .070), (-.062, 0, .062), (-.064, 0, .034), (-.037, 0, .022)], .0052, 'PlasticWhite', n=10, smooth_path=5)
        M.text('PROBLEM?', .0125, (.0392, 0, .046), 'PaintBlack', depth=.0004)
    # briefcase in the other
    with M.at((.020, .245, .535)):
        M.box((.40, .095, .285), (0, 0, -.190), 'Leather', bevel=.014, seg=3)
        M.box((.404, .099, .010), (0, 0, -.115), 'LeatherBlack', bevel=.002)
        M.tube([(-.060, 0, -.050), (-.055, 0, -.010), (.055, 0, -.010), (.060, 0, -.050)], .0085, 'LeatherBlack', n=12, smooth_path=5)
        for s in (-1, 1):
            for q in (-1, 1):
                M.box((.040, .006, .030), (s * .12, q * .049, -.115), 'Brass', bevel=.002)
        M.box((.006, .010, .040), (.203, 0, -.20), 'Paper', rot=(8, 0, 0), bevel=0)


# ================================================================== the office that was lost
@job('SM_Fun_Portrait', 'none', ao=.1, uv=2.0)
def Portrait(M):
    """A painting in a golden frame, 1.42 x 1.06 m, a lamp above and a plate below. Hangs on a wall, front +X."""
    w, h, zc = 1.42, 1.06, 1.72
    prof = [(0, 0), (.105, 0), (.105, .030), (.092, .046), (.072, .040), (.060, .052), (.040, .046), (.018, .030), (0, .028)]
    # the four sides, mitred
    for sx, sy, L, rot in ((0, 1, w, 0), (0, -1, w, 180), (1, 0, h, 90), (-1, 0, h, 270)):
        a = math.radians(rot)
        o = h / 2 if sy else w / 2
        def P(u, d, z):
            # u along the side, d inwards from the outer edge, z off the wall
            y, zz = u, o - d
            return (z, y * math.cos(a) - zz * math.sin(a), zc + y * math.sin(a) + zz * math.cos(a))
        rows = []
        for e in (-1, 1):
            rows.append([P(e * (L / 2 - d), d, z) for d, z in prof])
        M.loft(rows, 'Gold', smooth=False, bevel=.0015)
    q = M.box((.004, w - .17, h - .17), (.022, 0, zc), 'Painting', bevel=0)
    me = q.data
    uv = me.uv_layers.new(name='UVMap').data
    for f in me.polygons:
        for k in f.loop_indices:
            v = me.vertices[me.loops[k].vertex_index].co
            uv[k].uv = (v.y / (w - .17) + .5, (v.z - zc) / (h - .17) + .5)
    q['keep_uv'] = 1
    M.box((.012, .56, .115), (.010, 0, zc - h / 2 - .100), 'Brass', bevel=.004)
    for s in (-1, 1):
        M.cyl(.006, .006, (.017, s * .262, zc - h / 2 - .100), 'Brass', rot=(0, 90, 0), n=12)
    # picture lamp
    M.tube([(.01, 0, zc + h / 2 - .02), (.10, 0, zc + h / 2 + .055), (.18, 0, zc + h / 2 + .045)], .008, 'Brass', n=12, smooth_path=6)
    with M.at((.185, 0, zc + h / 2 + .035), (90, 0, 0)):
        M.lathe([(.030, -.26), (.034, -.256), (.034, .256), (.030, .26)], (0, 0, 0), 'Brass', n=28, arc=200, rot=(0, 0, -10))
        M.cyl(.010, .46, (0, 0, 0), 'EmitWarm', n=14)


PALETTE['Painting'] = (.30, .26, .20, 0, .55)


# ================================================================== trophies for the shelf's empty places
def build(name):
    fn, col, cat, ao, uv, prec = J[name]
    M = Model(name)
    fn(M)
    ob = finish(M, uv, ao=ao > 0, ao_dist=ao or .1, ao_samples=16)
    return ob, M, col, cat, prec


if __name__ == '__main__':
    argv = sys.argv[sys.argv.index('--') + 1:] if '--' in sys.argv else []
    flt = [a for a in argv if not a.startswith('--')]
    shots = []
    for n in list(J):
        if flt and not any(f in n for f in flt):
            continue
        reset()
        ob, M, col, cat, prec = build(n)
        save_asset(ob, cat, col, model=M, precision=prec)
        print('BUILT', n, tris(ob), [round(d, 3) for d in ob.dimensions], flush=True)
        if '--preview' in argv:
            p = os.path.join(RENDERS, 'tmp', n + '.png')
            shoot(p, ob, (1, -.62, .38), (560, 460), 1.05, 16, ground=True)
            shots.append(p)
    if shots:
        contact(shots, os.path.join(RENDERS, 'fun_sheet.png'), cols=5, size=560)
