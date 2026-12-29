"""Trees, bushes, grass, rocks and forest-floor props. Leaves are real geometry (Nanite friendly, no masked overdraw).
Run: blender -b --python build_nature.py -- [name filter] [--preview]"""
import sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from tclib import *

CAT = 'Nature'


class Cards:
    """Fast collector for thousands of leaf/blade polygons in a single part."""

    def __init__(self):
        self.v, self.f, self.var, self.uv = [], [], [], []

    def blade(self, base, tip, width, bend, side, var, seg=3):
        """Tapered curved blade from base to tip; bend is a sideways offset vector for the middle."""
        i = len(self.v)
        for k in range(seg):
            t = k / seg
            c = base.lerp(tip, t) + bend * (4 * t * (1 - t))
            w = width * (1 - t ** 1.6) * (.75 + .5 * t if t < .5 else 1)
            self.v += [c - side * w, c + side * w]
            self.uv += [(0, t), (1, t)]
        self.v.append(tip)
        self.uv.append((.5, 1))
        for k in range(seg - 1):
            a = i + 2 * k
            self.f.append((a, a + 1, a + 3, a + 2))
        a = i + 2 * (seg - 1)
        self.f.append((a, a + 1, i + 2 * seg))
        self.var += [var] * (2 * seg + 1)

    def leaf(self, base, d, up, ln, wd, var, cup=.18):
        """Broad leaf: 6 triangles folded along the midrib."""
        s = d.cross(up)
        s = s.normalized() if s.length > 1e-5 else Vector((1, 0, 0))
        n = s.cross(d).normalized()
        i = len(self.v)
        self.v += [base, base + d * ln * .38 + s * wd * .5 + n * cup * wd, base + d * ln * .38 - s * wd * .5 + n * cup * wd, base + d * ln * .45, base + d * ln - n * ln * .12]
        self.uv += [(0, .5), (.38, 1), (.38, 0), (.45, .5), (1, .5)]
        self.f += [(i, i + 1, i + 3), (i, i + 3, i + 2), (i + 1, i + 4, i + 3), (i + 3, i + 4, i + 2)]
        self.var += [var] * 5

    def quad(self, a, b, c, d, var):
        i = len(self.v)
        self.v += [a, b, c, d]
        self.uv += [(0, 0), (1, 0), (1, 1), (0, 1)]
        self.f.append((i, i + 1, i + 2, i + 3))
        self.var += [var] * 4

    def build(self, M, m):
        ob = M.add(self.v, self.f, m)
        at = ob.data.attributes.new('lvar', 'FLOAT', 'POINT')
        at.data.foreach_set('value', self.var)
        vi = np.empty(len(ob.data.loops), np.int32)
        ob.data.loops.foreach_get('vertex_index', vi)
        ob.data.uv_layers.new(name='UVMap').data.foreach_set('uv', np.array(self.uv, np.float32)[vi].ravel())
        ob['keep_uv'] = 1
        ob['smooth'] = True
        return ob


def finish_plant(M, collision='none', cat=CAT, foliage=True, ao=True, ao_dist=1.2):
    """Merge a plant; keeps per-leaf variation in vertex colour B and bakes canopy occlusion in R."""
    for ob in M.parts:
        _shade_all(ob)
        if not ob.get('keep_uv'):
            box_uv(ob.data)
        if 'lvar' not in ob.data.attributes:
            at = ob.data.attributes.new('lvar', 'FLOAT', 'POINT')
            at.data.foreach_set('value', [.5] * len(ob.data.vertices))
    keep = M.parts[0]
    if len(M.parts) > 1:
        with bpy.context.temp_override(active_object=keep, object=keep, selected_objects=M.parts, selected_editable_objects=M.parts):
            bpy.ops.object.join()
    keep.name = keep.data.name = M.name
    var = np.empty(len(keep.data.vertices), np.float32)
    keep.data.attributes['lvar'].data.foreach_get('value', var)
    bake_masks(keep, var, 10 if ao else 0, ao_dist)
    keep.data.attributes.remove(keep.data.attributes['lvar'])
    save_asset(keep, cat, collision, foliage=foliage, model=M)
    return keep


def _shade_all(ob):
    ob.data.polygons.foreach_set('use_smooth', [True] * len(ob.data.polygons))


def rv(r, s=1):
    return Vector((r.uniform(-1, 1), r.uniform(-1, 1), r.uniform(-1, 1))) * s


def trunk(M, r, h, r0, m='Bark', lean=.04, wob=.05, n=12, segs=14, top=.12):
    pts, rad = [], []
    p = Vector((0, 0, -.35))
    d = Vector((r.uniform(-lean, lean), r.uniform(-lean, lean), 1))
    for i in range(segs + 1):
        t = i / segs
        pts.append(p.copy())
        flare = 1 + 1.1 * math.exp(-t * 16)
        rad.append(r0 * ((1 - t) ** .85 * (1 - top) + top) * flare)
        p += (d + Vector((r.uniform(-wob, wob), r.uniform(-wob, wob), 0))) * (h + .35) / segs
    ob = M.tube(pts, rad, m, n=n)
    displace_noise(ob, r0 * .13, 3.2, 3, r.random() * 9)
    return pts, rad


def along(pts, t):
    f = t * (len(pts) - 1)
    i = min(int(f), len(pts) - 2)
    return pts[i].lerp(pts[i + 1], f - i)


def pine(name, seed, h, spread, dens=1.0, dead=False):
    r = random.Random(seed)
    M = Model(name)
    pts, rad = trunk(M, r, h, h * .0165, 'BarkDead' if dead else 'Bark', .02, .025)
    C = Cards()
    layers = int(h * 2.7 * dens)
    z0 = .16 if not dead else .28
    for i in range(layers):
        t = z0 + (1 - z0) * (i / layers) ** .92
        ln = spread * (1 - t) ** .72 * r.uniform(.72, 1.12) + .22
        k = r.randint(5, 7) if not dead else r.randint(1, 3)
        a0 = r.random() * 6.28
        for j in range(k):
            a = a0 + 6.283 * j / k + r.uniform(-.3, .3)
            out = Vector((math.cos(a), math.sin(a), 0))
            base = along(pts, min(.995, t + r.uniform(-.6, .6) / layers))
            droop = -.52 + .75 * t ** 2.2 + r.uniform(-.14, .14)
            L = ln * r.uniform(.8, 1.1)
            B = [base, base + out * L * .35 + Vector((0, 0, droop * L * .10)), base + out * L * .72 + Vector((0, 0, droop * L * .42)), base + out * L + Vector((0, 0, droop * L * .62))]
            br = max(.010, h * .0022 * (1 - t) + .006)
            M.tube(B, [br, br * .75, br * .5, br * .2], 'BarkDead' if dead else 'Bark', n=5, smooth_path=2, cap=False)
            if dead:
                for q in range(3):
                    s = r.uniform(.4, .95)
                    b = along(B, s)
                    d = (out + Vector((-out.y, out.x, 0)) * r.choice((-1, 1)) * r.uniform(.5, 1) + Vector((0, 0, r.uniform(-.3, .3)))).normalized()
                    M.tube([b, b + d * L * .16, b + d * L * .28 + Vector((0, 0, -.05))], [br * .4, br * .3, br * .1], 'BarkDead', n=4, cap=False)
                continue
            side = Vector((-out.y, out.x, 0))
            sprigs = int(8 + L * 9 * dens)
            for q in range(sprigs):
                s = .10 + .90 * (q + r.random()) / sprigs
                b = along(B, min(s, .999))
                w = (1 - .62 * s) * L * .36 + .10
                sg = 1 if q % 2 else -1
                d = (side * sg * r.uniform(.75, 1) + out * r.uniform(.35, .75) + Vector((0, 0, r.uniform(-.28, .05)))).normalized()
                tip = b + d * w
                var = r.random()
                nl = int(4 + w * 11)
                nn = d.cross(Vector((0, 0, 1))).normalized()
                for u in range(nl):           # needle fans along each sprig
                    f = (u + .5) / nl
                    c = b.lerp(tip, f)
                    ll = .20 * (1.15 - .4 * f) * r.uniform(.8, 1.2)
                    for sd in (-1, 1):
                        nd = (nn * sd + d * .75 + Vector((0, 0, r.uniform(-.25, .25)))).normalized()
                        C.blade(c, c + nd * ll, .026, Vector((0, 0, -.012)), nd.cross(Vector((0, 0, 1))).normalized(), var, 1)
                C.blade(b, tip + d * .10, .045, Vector((0, 0, -.02)), nn, var, 2)
    if not dead:
        C.build(M, 'LeafPine')
    M.col((h * .045, h * .045, h * .8), (0, 0, h * .4))
    return finish_plant(M, 'ucx', ao_dist=1.6)


def broadleaf(name, seed, h, crown, m='LeafGreen', leaves=5200, dead=False):
    r = random.Random(seed)
    M = Model(name)
    bark = 'BarkDead'
    pts, rad = trunk(M, r, h * .62, h * .030, bark, .06, .09, n=12, segs=10, top=.45)
    tips = []

    def grow(p, d, L, rr, depth):
        q = [p]
        dd = d.copy()
        k = 4
        for i in range(k):
            dd = (dd + rv(r, .22) + Vector((0, 0, .07 if depth < 3 else .01))).normalized()
            q.append(q[-1] + dd * L / k)
        M.tube(q, [rr * (1 - .5 * i / k) for i in range(k + 1)], bark, n=max(4, 9 - depth * 2), cap=False)
        if depth >= (3 if not dead else 4) or L < .35:
            tips.append((q[-1], dd))
            tips.append((q[2], dd))
            return
        for i in range(r.randint(2, 4)):
            a = r.uniform(0, 6.28)
            perp = dd.orthogonal().normalized()
            perp = Matrix.Rotation(a, 3, dd) @ perp
            nd = (dd * r.uniform(.55, .95) + perp * r.uniform(.5, .95)).normalized()
            grow(q[r.randint(2, 4)], nd, L * r.uniform(.58, .80), rr * .52, depth + 1)
    for i in range(6):
        t = .52 + .48 * i / 5
        a = i * 2.4 + r.uniform(-.4, .4)
        grow(along(pts, t), Vector((math.cos(a), math.sin(a), r.uniform(.45, 1.0))).normalized(), crown * r.uniform(.42, .58), rad[-1] * .62, 1)
    grow(pts[-1], Vector((0, 0, 1)), crown * .55, rad[-1] * .8, 1)
    if not dead:
        C = Cards()
        per = max(1, leaves // max(1, len(tips)))
        for p, d in tips:
            var = r.random()
            for i in range(per):
                o = rv(r)
                o = o.normalized() * (r.random() ** .5) * crown * .23
                b = p + o
                dd = (o.normalized() * .8 + rv(r, .6) + Vector((0, 0, -.15))).normalized()
                s = r.uniform(.15, .26) * (h / 9) ** .3
                C.leaf(b, dd, Vector((r.uniform(-.4, .4), r.uniform(-.4, .4), 1)).normalized(), s * 1.6, s, min(1, max(0, var * .6 + r.random() * .4)))
        C.build(M, m)
    M.col((h * .06, h * .06, h * .6), (0, 0, h * .3))
    return finish_plant(M, 'ucx', ao_dist=1.6)


def bush(name, seed, rad, m='LeafGreen', n=1500):
    r = random.Random(seed)
    M = Model(name)
    C = Cards()
    for i in range(16):
        a = r.uniform(0, 6.28)
        d = Vector((math.cos(a) * r.uniform(.3, .9), math.sin(a) * r.uniform(.3, .9), r.uniform(.6, 1.1))).normalized()
        L = rad * r.uniform(.7, 1.1)
        P = [Vector((0, 0, -.05)), d * L * .5 + rv(r, .04), d * L + rv(r, .08)]
        M.tube(P, [.014, .009, .004], 'BarkDead', n=4, smooth_path=2, cap=False)
        var = r.random()
        for k in range(n // 16):
            t = r.uniform(.25, 1.05)
            b = d * L * t + rv(r, rad * .22 * t)
            b.z = max(b.z, .02)
            o = (b.normalized() + rv(r, .7)).normalized()
            s = r.uniform(.045, .085)
            C.leaf(b, o, Vector((0, 0, 1)), s * 1.6, s, min(1, var * .6 + r.random() * .4))
    C.build(M, m)
    return finish_plant(M, 'none', ao_dist=.5)


def grass(name, seed, rad, h, n, m='Grass', width=.0045, heads=0, flower=None):
    r = random.Random(seed)
    M = Model(name)
    C = Cards()
    for i in range(n):
        a = r.uniform(0, 6.28)
        q = rad * math.sqrt(r.random())
        b = Vector((math.cos(a) * q, math.sin(a) * q, -.02))
        hh = h * r.uniform(.45, 1.1) * (1 - .35 * q / rad)
        lean = Vector((math.cos(a), math.sin(a), 0)) * r.uniform(.05, .42) * hh + rv(r, .10 * hh)
        lean.z = 0
        tip = b + Vector((0, 0, hh)) + lean
        az = r.uniform(0, 6.28)
        C.blade(b, tip, width * r.uniform(.7, 1.3), -lean * .22, Vector((math.cos(az), math.sin(az), 0)), r.random(), 3)
        if heads and i % heads == 0:
            for k in range(7):
                c = b.lerp(tip, .80 + .03 * k)
                nd = Vector((r.uniform(-1, 1), r.uniform(-1, 1), 1.4)).normalized()
                C.blade(c, c + nd * .035, .004, Vector(), nd.orthogonal().normalized(), 1.0, 1)
    C.build(M, m)
    if flower:
        F = Cards()
        for i in range(9):
            a, q = r.uniform(0, 6.28), rad * r.uniform(.1, .9)
            b = Vector((math.cos(a) * q, math.sin(a) * q, h * r.uniform(.7, 1.05)))
            up = (Vector((0, 0, 1)) + rv(r, .35)).normalized()
            u = up.orthogonal().normalized()
            for k in range(8):
                d = Matrix.Rotation(k * PI / 4, 3, up) @ u
                F.leaf(b, (d + up * .25).normalized(), up, .022, .013, r.random(), .1)
            F.blade(b - up * h * .5, b, .0022, Vector((.01, 0, 0)), u, .2, 1)
        F.build(M, flower)
    return finish_plant(M, 'none', ao_dist=.25)


def rock(name, seed, size, m='Rock', subdiv=6, strata=0):
    r = random.Random(seed)
    bm = bmesh.new()
    bmesh.ops.create_icosphere(bm, subdivisions=subdiv, radius=1)
    me = bpy.data.meshes.new(name)
    bm.to_mesh(me)
    bm.free()
    ob = bpy.data.objects.new(name, me)
    bpy.context.scene.collection.objects.link(ob)
    planes = []
    for i in range(16):                                  # chop with random planes for believable facets
        n = rv(r).normalized()
        planes.append((n, r.uniform(.62, .92)))
    s = Vector((r.random() * 50, r.random() * 50, r.random() * 50))
    for v in me.vertices:
        p = v.co.copy()
        for n, d in planes:
            q = p.dot(n) - d
            if q > 0:
                p -= n * q * .93
        k = noise.fractal(p * 1.7 + s, 1, 2.1, 4) * .13 + noise.ridged_multi_fractal(p * 3.1 + s, .9, 2.2, 5, 1, 2) * .035 + noise.fractal(p * 11 + s, 1, 2, 3) * .012
        if strata:
            k += math.sin(p.z * strata + noise.noise(p * 1.4 + s) * 3) * .022
        p += v.co.normalized() * k
        v.co = Vector((p.x * size[0], p.y * size[1], p.z * size[2])) / 2
    lo = min(v.co.z for v in me.vertices)
    for v in me.vertices:
        v.co.z -= lo * .74
    me.materials.append(mat(m))
    me.polygons.foreach_set('use_smooth', [True] * len(me.polygons))
    box_uv(me)
    bake_masks(ob, .5, 12, max(size) * .3)
    ob.name = me.name = name
    save_asset(ob, CAT, 'kdop')
    return ob


def log_(name, seed, L, R):
    r = random.Random(seed)
    M = Model(name)
    pts = [Vector((L * (i / 9 - .5), .10 * math.sin(i * .7), R * .8 + .05 * math.sin(i * 1.3))) for i in range(10)]
    ob = M.tube(pts, [R * (1.12 - .35 * i / 9) for i in range(10)], 'BarkDead', n=18)
    displace_noise(ob, R * .14, 3.5, 4, seed)
    for i in range(5):
        p = pts[2 + i]
        a = r.uniform(.3, 2.8)
        d = Vector((.4, math.cos(a), math.sin(a))).normalized()
        M.tube([p, p + d * R * 1.9, p + d * R * (2.6 + r.random() * 2)], [R * .26, R * .18, R * .07], 'BarkDead', n=7)
    M.col((L, R * 1.8, R * 1.8), (0, 0, R * .8))
    return finish_plant(M, 'ucx', foliage=False)


def stump(name, seed, R):
    M = Model(name)
    r = random.Random(seed)
    ob = M.tube([(0, 0, -.2), (0, 0, .02), (.01, 0, .2), (.02, 0, .46)], [R * 1.7, R * 1.35, R * 1.06, R], 'BarkDead', n=30, cap=False)
    displace_noise(ob, R * .13, 5, 4, seed)
    M.cyl(R * 1.02, .03, (.02, 0, .452), 'Wood', n=30, bevel=.012)
    for i in range(6):
        a = i * 1.05 + r.uniform(-.2, .2)
        d = Vector((math.cos(a), math.sin(a), 0))
        M.tube([d * R * .8 + Vector((0, 0, .14)), d * R * 1.9 + Vector((0, 0, .03)), d * R * 3.1 + Vector((0, 0, -.12))], [R * .34, R * .22, R * .07], 'BarkDead', n=7, smooth_path=3)
    return finish_plant(M, 'box', foliage=False)


def crop(name, seed, kind):
    """Farm crops for greenhouses and fields."""
    r = random.Random(seed)
    M = Model(name)
    C = Cards()
    if kind == 'corn':
        for i in range(3):
            x = Vector((r.uniform(-.12, .12), r.uniform(-.12, .12), 0))
            h = r.uniform(1.5, 1.9)
            M.tube([x, x + Vector((.02, 0, h * .5)), x + Vector((0, .03, h))], [.016, .013, .006], 'LeafCrop', n=6)
            for k in range(9):
                b = x + Vector((0, 0, h * (.15 + .085 * k)))
                a = k * 2.5 + i
                d = Vector((math.cos(a), math.sin(a), 0))
                C.blade(b, b + d * .55 + Vector((0, 0, -.02)), .034, Vector((0, 0, .17)), Vector((-d.y, d.x, 0)), r.random(), 5)
            M.sphere(.032, x + Vector((.05, 0, h * .55)), 'Flower', n=10, scale=(1, 1, 3))
    elif kind == 'cabbage':
        for k in range(26):
            a = k * 2.4
            t = k / 26
            d = Vector((math.cos(a) * (1 - t * .7), math.sin(a) * (1 - t * .7), .25 + t * 1.2)).normalized()
            C.leaf(Vector((0, 0, .03)), d, Vector((0, 0, 1)), .24 * (1 - t * .35), .20 * (1 - t * .3), t, .35)
        M.sphere(.085, (0, 0, .11), 'LeafCrop', n=14)
    else:
        M.tube([(0, 0, 0), (.01, 0, .5), (0, .01, 1.0)], [.009, .007, .004], 'LeafCrop', n=5)
        for k in range(60):
            z = r.uniform(.12, 1.0)
            a = r.uniform(0, 6.28)
            d = Vector((math.cos(a), math.sin(a), r.uniform(-.2, .5))).normalized()
            C.leaf(Vector((0, 0, z)) + d * r.uniform(.02, .16), d, Vector((0, 0, 1)), .10, .06, r.random())
        for k in range(8):
            a, z = r.uniform(0, 6.28), r.uniform(.25, .85)
            M.sphere(.030, (math.cos(a) * .12, math.sin(a) * .12, z), 'PlasticRed', n=12)
    C.build(M, 'LeafCrop')
    return finish_plant(M, 'none', ao_dist=.3)


JOBS = {
    'SM_Pine_A': lambda n: pine(n, 1, 15.5, 3.3), 'SM_Pine_B': lambda n: pine(n, 2, 11.5, 2.7), 'SM_Pine_C': lambda n: pine(n, 5, 6.5, 1.9),
    'SM_PineDead_A': lambda n: pine(n, 7, 12.5, 2.2, .75, True), 'SM_Oak_A': lambda n: broadleaf(n, 3, 10.5, 5.2, leaves=21000), 'SM_Oak_B': lambda n: broadleaf(n, 8, 8.0, 4.2, leaves=16000),
    'SM_OakDry_A': lambda n: broadleaf(n, 12, 9.0, 4.4, 'LeafDry', 11000), 'SM_OakDead_A': lambda n: broadleaf(n, 15, 8.5, 4.6, dead=True), 'SM_Bush_A': lambda n: bush(n, 1, .9), 'SM_Bush_B': lambda n: bush(n, 2, .65, 'LeafDry', 1100),
    'SM_Grass_A': lambda n: grass(n, 1, .42, .42, 110), 'SM_Grass_B': lambda n: grass(n, 2, .36, .62, 80, heads=4), 'SM_Grass_C': lambda n: grass(n, 3, .50, .24, 130), 'SM_GrassDry_A': lambda n: grass(n, 4, .38, .55, 80, 'GrassDry', heads=3),
    'SM_Flowers_A': lambda n: grass(n, 5, .40, .34, 45, flower='Flower'), 'SM_Flowers_B': lambda n: grass(n, 6, .36, .30, 45, flower='FlowerWhite'),
    'SM_Rock_A': lambda n: rock(n, 1, (2.6, 2.1, 1.7)), 'SM_Rock_B': lambda n: rock(n, 2, (1.3, 1.0, .75)), 'SM_Rock_C': lambda n: rock(n, 3, (4.8, 3.6, 3.4), 'RockMoss'), 'SM_Rock_D': lambda n: rock(n, 4, (.55, .45, .32), subdiv=5),
    'SM_Rock_E': lambda n: rock(n, 6, (8.0, 5.5, 6.0), 'RockMoss', strata=14), 'SM_Log_A': lambda n: log_(n, 1, 4.2, .24), 'SM_Stump_A': lambda n: stump(n, 1, .30),
    'SM_Crop_Corn': lambda n: crop(n, 1, 'corn'), 'SM_Crop_Cabbage': lambda n: crop(n, 2, 'cabbage'), 'SM_Crop_Tomato': lambda n: crop(n, 3, 'tomato'),
}

if __name__ == '__main__':
    argv = sys.argv[sys.argv.index('--') + 1:] if '--' in sys.argv else []
    flt = [a for a in argv if not a.startswith('--')]
    shots = []
    for n, fn in JOBS.items():
        if flt and not any(f in n for f in flt):
            continue
        reset()
        ob = fn(n)
        print('BUILT', n, 'tris', tris(ob), 'dims', [round(d, 2) for d in ob.dimensions], flush=True)
        if '--preview' in argv:
            p = os.path.join(RENDERS, 'tmp', n + '.png')
            shoot(p, ob, (1, -.7, .28), (420, 420), 1.05, 12)
            shots.append(p)
    if shots:
        contact(shots, os.path.join(RENDERS, 'nature_sheet.png'), cols=7, size=300)
