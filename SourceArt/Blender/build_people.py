"""Tailors every role's outfit on the fitted bodies and writes skinned meshes for Unreal.
Run: blender -b --python build_people.py -- [name filter] [--preview] [--refit]"""
import sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from people_lib import *
from mathutils.bvhtree import BVHTree

FR = V3((0, -1, 0))


class Tailor:
    def __init__(self, sex, seed=0):
        self.B = B = Body(sex, cache='--refit' not in sys.argv)
        self.sex, self.seed, self.r = sex, seed, random.Random(seed)
        self.J, self.V = B.J, B.V
        self.parts = []
        P = self.V
        self.wl = {s: B.weight(f'upperarm_{s}', f'lowerarm_{s}', f'lowerarm_twist_01_{s}', f'lowerarm_twist_02_{s}') for s in 'lr'}
        self.wh = {s: B.weight(f'hand_{s}', *[f'{f}_0{k}_{s}' for f in FINGERS for k in (1, 2, 3)]) for s in 'lr'}
        self.wf = {s: B.weight(f'foot_{s}', f'ball_{s}') for s in 'lr'}
        self.wg = {s: B.weight(f'thigh_{s}', f'calf_{s}') for s in 'lr'}
        self.warm = sum(self.wl.values()) + sum(self.wh.values())
        self.whead = B.weight('head')
        self.tu = {s: B.along(P, f'upperarm_{s}', f'lowerarm_{s}') for s in 'lr'}
        self.tl = {s: B.along(P, f'lowerarm_{s}', f'hand_{s}') for s in 'lr'}
        self.tc = {s: B.along(P, f'calf_{s}', f'foot_{s}') for s in 'lr'}
        fs = [f for f in B.F if all(self.warm[i] < .35 for i in f)]
        self.bvh = BVHTree.FromPolygons([Vector(p) for p in P], fs)
        self.cover = []                                    # skin masks hidden under clothes
        self.top = P[:, 2].max()
        self.eye = B.eyeL                                  # landmark that hats, hair and mouth are measured from
        # the eyeballs themselves: centre of the opening between the lids, as far forward as the lids allow
        self.look = B.eyeL + V3((.0023, .0033, .0137) if sex == 'm' else (.0030, .0014, .0037))
        self.eyer = .0130
        self.k = self.top / 1.809
        h = P[(self.whead > .6) & (np.abs(P[:, 2] - self.eye[2] - .055) < .012)]
        self.hy = (h[:, 1].min() + h[:, 1].max()) / 2
        self.hrx, self.hry = np.abs(h[:, 0]).max() + .010, (h[:, 1].max() - h[:, 1].min()) / 2 + .010

    # ------------------------------------------------ measuring
    def ring(self, z, n=48, off=0.0, cy=0.0, bvh=None):
        """Closed outline around the torso/legs at height z, sampled from outside."""
        out = []
        for i in range(n):
            a = 2 * PI * i / n
            d = Vector((math.sin(a), -math.cos(a), 0))
            c = Vector((0, cy, z))
            h = (bvh or self.bvh).ray_cast(c + d * .8, -d, .8)
            r = (h[0] - c).length if h[0] else .10
            out.append(r + off)
        out = np.array(out)
        # hull-ish: cloth bridges hollows
        for _ in range(6):
            out = np.maximum(out, (np.roll(out, 1) + np.roll(out, -1)) / 2)
        ang = [2 * PI * i / n for i in range(n)]
        return [V3((math.sin(a) * r, cy - math.cos(a) * r, z)) for a, r in zip(ang, out)]

    def inner_ring(self, tr, z, n, off):
        """Outline of a garment at height z seen from inside: arms hanging beside it do not count."""
        out = np.zeros(n)
        c = Vector((0, 0, z))
        for i in range(n):
            a = 2 * PI * i / n
            h = tr.ray_cast(c, Vector((math.sin(a), -math.cos(a), 0)), .32)
            out[i] = (h[0] - c).length + off if h[0] else 0
        for _ in range(n):                                   # the open front borrows from its neighbours
            gap = out == 0
            if not gap.any():
                break
            out = np.where(gap, np.maximum(np.roll(out, 1), np.roll(out, -1)), out)
        for _ in range(3):
            out = np.maximum(out, (np.roll(out, 1) + np.roll(out, -1)) / 2)
        ang = [2 * PI * i / n for i in range(n)]
        return [V3((math.sin(a) * r, -math.cos(a) * r, z)) for a, r in zip(ang, out)]

    def front(self, x, z, off=.004, bvh=None, side=-1):
        h = (bvh or self.bvh).ray_cast(Vector((x, side * .8, z)), Vector((0, -side, 0)), 1.6)
        if h[0] is None:
            return V3((x, side * .1, z)), V3((0, side, 0))
        return V3(h[0]) + V3(h[1]) * off, V3(h[1])

    @staticmethod
    def tree(*obs):
        v, f = [], []
        for o in obs:
            b = len(v)
            v += [x.co.copy() for x in o.data.vertices]
            f += [tuple(b + i for i in p.vertices) for p in o.data.polygons]
        return BVHTree.FromPolygons(v, f)

    def add(self, *obs):
        self.parts += [o for o in obs if o is not None]
        return obs[0] if obs else None

    def bone(self, M, b):
        return self.add(rigid(M, b))

    def near(self, ob, *bones):
        return self.add(copy_weights(ob, self.B, 6, bones or None))

    # ------------------------------------------------ skin
    def skin(self, stubble=0.0, head=True):
        if not head:
            self.cover.append(self.whead > .2)
        B, P = self.B, self.V
        hide = np.zeros(len(P), bool)
        for c in self.cover:
            hide |= c
        keep = [i for i, f in enumerate(B.F) if not all(hide[j] for j in f)]
        ob = B.object('skin', keep, 'Skin')
        used = sorted({i for k in keep for i in B.F[k]})
        Q = P[used]
        ez, fy = self.eye[2], P[:, 1].min()
        mz = ez - (.0605 if self.sex == 'm' else .0665) * self.k * 1.07
        f = np.zeros(len(Q))
        x, y, z = Q[:, 0], Q[:, 1], Q[:, 2]
        frontal = y < -.085
        lip = np.exp(-((x / .021) ** 4 + ((z - mz) / np.where(z > mz, .0075, .0095)) ** 4)) * frontal
        f = np.maximum(f, lip)
        for s in (-1, 1):
            f = np.maximum(f, .30 * np.exp(-(((x - s * .044) / .020) ** 2 + ((z - ez + .036) / .018) ** 2)) * frontal)
            f = np.maximum(f, .32 * np.exp(-(((np.abs(x) - .082) / .012) ** 2 + ((z - ez + .012) / .028) ** 2)))
        f = np.maximum(f, .30 * np.exp(-((x / .012) ** 2 + ((z - ez + .030) / .014) ** 2)) * frontal)
        f = np.maximum(f, .25 * (self.wh['l'] + self.wh['r'])[used] * (np.sin(Q[:, 2] * 260) > .3))
        beard = np.clip((mz + .020 - z) / .012, 0, 1) * np.clip((z - (mz - .085)) / .03, 0, 1) * np.clip((-.02 - y) / .03, 0, 1) * (self.whead[used] > .5)
        beard = np.maximum(beard, .9 * np.exp(-((x / .022) ** 4 + ((z - mz - .016) / .008) ** 2)) * frontal) * (1 - lip)
        for n, a in (('flush', f), ('brow', beard * stubble)):
            at = ob.data.attributes.new(n, 'FLOAT', 'POINT')
            at.data.foreach_set('value', a.astype(np.float32))
        self.head_bvh = BVHTree.FromPolygons([Vector(p) for p in P], [q for q in B.F if all(self.whead[i] > .5 for i in q)])
        self.add(ob)
        if not head:
            return
        # eyes
        M = Model('eyes')
        for e, s in ((self.look, 1), (self.look * V3((-1, 1, 1)), -1)):
            M.sphere(self.eyer, tuple(e), 'Eye', n=20)
            with M.at(tuple(e), (90 - (7 if self.sex == 'f' else 3), 0, s * 2)):
                M.lathe([(.0060, self.eyer * .885), (.0045, self.eyer * .965), (.0001, self.eyer * 1.03)], (0, 0, 0), 'Iris', n=20)
                M.lathe([(.0025, self.eyer * 1.008), (.0001, self.eyer * 1.036)], (0, 0, 0), 'PaintBlack', n=14)
        self.bone(M, 'head')
        # brows
        v, fc = [], []
        for s in (-1, 1):
            n = 12
            b0 = len(v)
            for i in range(n + 1):
                t = i / n
                xx = s * (.013 + .040 * t)
                zz = self.look[2] + .0157 + .0065 * math.sin(min(1, t * 1.25) * PI * .62) - .010 * max(0, t - .7) ** 1.3 * 3
                w = (.0042 if self.sex == 'm' else .0028) * (1 - .75 * t ** 2.2) * (.6 + .4 * min(1, t * 5))
                for q in (-1, 0, 1):
                    h = self.head_bvh.ray_cast(Vector((xx, -.5, zz + q * w)), Vector((0, 1, 0)), 1)
                    p = h[0] + h[1] * (.0022 if q == 0 else .0004) if h[0] else Vector((xx, -.14, zz))
                    v.append(p)
            for i in range(n):
                for q in range(2):
                    a = b0 + i * 3 + q
                    fc.append((a, a + 1, a + 4, a + 3) if s > 0 else (a + 3, a + 4, a + 1, a))
        ob = raw_object('brows', v, fc, 'Hair')
        ob.vertex_groups.new(name='head').add(list(range(len(v))), 1, 'REPLACE')
        self.add(ob)

    # ------------------------------------------------ hair
    def scalp(self, low=0.0, inner=0.0):
        P, ez, k = self.V, self.eye[2], self.k
        x, y, z = P[:, 0], P[:, 1], P[:, 2]
        ax = np.clip((np.abs(x) - .034) / .036, 0, 1)
        fl = ez + .070 - .040 * ax * ax * (3 - 2 * ax)
        line = np.where(y < -.055, fl, np.where(y < .0, np.minimum(fl, ez + .040 + (y + .055) / .055 * -.023), np.where(y < .03, ez + .017 - (y / .03) * .035, ez - .055 - low)))
        ear = (np.abs(x) > .070) & (z < ez + .026) & (y > -.03) & (y < .035)
        return (z > line + inner) & (self.whead > .35) & ~ear

    def bare(self, inner):
        """Take away the skin below the hair, so it can never show through; a margin stays along the hairline."""
        gone = {tuple(np.round(p, 5)) for p in self.V[self.scalp(inner=inner)]}
        for ob in self.parts:
            if not ob.name.startswith('skin'):
                continue
            bm = bmesh.new()
            bm.from_mesh(ob.data)
            bmesh.ops.delete(bm, geom=[f for f in bm.faces if all(tuple(np.round(V3(v.co), 5)) in gone for v in f.verts)], context='FACES')
            bm.to_mesh(ob.data)
            bm.free()

    def hair(self, style='short', clumps=230):
        if style == 'bald':
            return
        r, J, ez = self.r, self.J, self.eye[2]
        mask = self.scalp()
        cap = shell(self.B, 'cap', mask, .0055 if style != 'buzz' else .0042, 'Hair', smooth=3, sub=1)
        P = coords(cap)
        N = normals(cap)
        s0 = Vector((self.seed * 1.7, 3, 1))
        set_coords(cap, P + N * np.array([.0016 * noise.noise(Vector(p) * 160 + s0) for p in P])[:, None])
        self.add(cap)
        self.bare(.012)
        if style == 'buzz':
            return
        V, whole = self.V, BVHTree.FromPolygons([Vector(p) for p in self.V], [f for f in self.B.F if all(self.warm[i] < .3 for i in f)])
        C = Vector((0, .012, ez + .035))
        crown = Vector((0, .055, self.top - .012))
        roots = [i for i in np.nonzero(mask)[0]]
        M = Model('hair')
        zmin = V[roots][:, 2].min()
        for c in range(clumps):
            i = r.choice(roots)
            p = Vector(V[i]) + Vector((r.uniform(-.006, .006), r.uniform(-.006, .006), r.uniform(-.004, .004)))
            q, n, _, _ = self.head_bvh.find_nearest(p)
            hfrac = min(1, max(0, (q.z - zmin) / (self.top - zmin)))
            flow = (q - crown)
            flow.z -= .02
            L, lift, w = .055, .012, .0085
            if style == 'short':
                if q.y < -.03:
                    flow = Vector((.35, -.35, .10))
                    L, lift = .050, .016
                elif hfrac > .72:
                    flow = Vector((.25, -.6, .05))
                    L, lift = .050, .017
                else:
                    L, lift = .034, .006
            elif style == 'side':
                if hfrac > .55:
                    flow = Vector((1.0 if q.x > -.028 else -1.0, .22, -.10))
                    L, lift, w = .085, .017, .011
                elif q.y > .02:                              # neatly cut back of the head
                    nape = min(1, max(0, (ez + .015 - q.z) / .055))
                    flow = Vector((q.x * .5, .12, -1))
                    L, lift, w = .040 - .020 * nape, .0062 - .0030 * nape, .0082 - .0030 * nape
                else:
                    L, lift = .036, .006
            elif style == 'slick':
                flow = Vector((q.x * 1.2, 1.0, -.15 if q.y > 0 else .25))
                L, lift, w = .085, .011, .010
            elif style in ('bun', 'pony'):
                flow = (Vector((0, .095, ez + .045)) - q)
                L, lift, w = .12, .008, .010
            elif style == 'bob':
                sd = 1 if q.x > .018 else -1
                flow = Vector((sd * (1.0 if q.y < .02 else .25), .55 if q.y < -.03 else .25, -.75))
                L, lift, w = .19 + .03 * hfrac, .013, .012
            elif style == 'long':
                sd = 1 if q.x > -.012 else -1
                flow = Vector((sd * (1.0 if q.y < .02 else .2), .75 if q.y < -.03 else .30, -.7))
                L, lift, w = .34, .012, .012
            elif style == 'curly':
                L, lift, w = .045, .030, .012
            L *= r.uniform(.78, 1.18)
            steps = 7 if L < .15 else 11
            pts, rad = [q - n * .002], [w * .55]
            d = (flow - n * flow.dot(n)).normalized()
            for s in range(1, steps + 1):
                t = s / steps
                g = pts[-1] + d * L / steps
                hq, hn, _, dist = whole.find_nearest(g)
                on = hq is not None and (dist < .05)
                off = lift * math.sin(min(1, t * 1.35) * PI * .5) * r.uniform(.85, 1.1) * (1 if style not in ('short', 'side') else (1 - .45 * t))
                if style == 'curly':
                    g = g + Vector((math.sin(s * 2.3 + c), math.cos(s * 2.1 + c * 1.3), math.sin(s * 1.9 + c * .7))) * .008
                if on:
                    out = (g - hq).dot(hn)
                    want = max(off, .003) if style not in ('bob', 'long') or hq.z > ez - .02 else max(.008, out)
                    g = hq + hn * want if style not in ('bob', 'long') or out < want else g
                    d = ((g - pts[-1]).normalized() * .6 + (flow - hn * flow.dot(hn)).normalized() * .4).normalized()
                if style in ('bob', 'long'):
                    if hq is not None and dist > lift + .012:         # stay close to the head and shoulders
                        g = g.lerp(hq + hn * lift, .55)
                    if g.z < ez + .045:                               # frame the face, never cover it
                        if g.y < -.015 and abs(g.x) < .083:
                            g.x = math.copysign(.083, g.x if abs(g.x) > .01 else sd)
                        d = (d * .5 + Vector((-g.x * (1.6 if style == 'bob' and t > .65 else 0), .10 if g.y < 0 else 0, -1)) * .5).normalized()
                pts.append(g)
                rad.append(w * (.95 - .15 * t) * (1 - t ** 3.2) + .0008)
            M.tube(pts, rad, 'Hair', n=5, flat=.42, cap=False)
        if style == 'bun':
            for k in range(9):
                a0 = k * .7
                M.tube([(.030 * math.cos(a0 + t * 1.4) * math.sin(.35 + t * .5), .125 + .020 * math.cos(t * .9 + k), ez + .05 + .030 * math.sin(a0 + t * 1.4) * math.sin(.35 + t * .5)) for t in range(6)], [.005, .010, .012, .012, .010, .004], 'Hair', n=6)
            M.sphere(.031, (0, .122, ez + .05), 'Hair', n=16)
        if style == 'pony':
            for k in range(16):
                a = k * .82
                o = Vector((math.cos(a), 0, math.sin(a))) * r.uniform(.004, .015)
                M.tube([Vector((0, .098, ez + .045)) + o * .4, Vector((0, .150, ez + .040)) + o, Vector((0, .168, ez - .04)) + o * 1.4, Vector((0, .150, ez - .13)) + o * 1.3, Vector((r.uniform(-.015, .015), .135, ez - .20 + r.uniform(-.02, .02)))], [.006, .009, .009, .007, .001], 'Hair', n=5, smooth_path=3, flat=.6)
            M.torus(.013, .004, (0, .112, ez + .044), 'PlasticRed', rot=(90, 0, 0), n=16)
        ob = finish(M, ao=False)
        copy_weights(ob, self.B, 3, ('head', 'neck_01', 'neck_02', 'spine_05') if style in ('bob', 'long', 'pony') else ('head',))
        self.add(ob)

    # ------------------------------------------------ basic garments
    def sleeves(self, sleeve):
        """vertex mask for arms: number = how far along, 0..1 upper arm, 1..2 forearm."""
        m = np.zeros(len(self.V), bool)
        for s in 'lr':
            arm = (self.wl[s] + self.wh[s]) > .5
            lim = (self.tu[s] < sleeve + .10) & (self.tl[s] < 0.12) if sleeve <= 1 else (self.tl[s] < sleeve - 1 + .14) & (self.wh[s] < .8)
            m |= arm & lim
        return m

    def top_(self, m, sleeve=1.95, hem=.93, offset=.011, folds=.0065, smooth=14, neck='crew', name='top', sub=1, drape=.6, thick=.004, seed=None, gap=.004, tuck=False):
        """Shirt / sweater / jacket body."""
        B, J, V, k = self.B, self.J, self.V, self.k
        torso = (self.warm < .5) & (V[:, 2] > hem - .07) & (self.whead < .5) & (V[:, 2] < J['neck_01'][2] + .075) & (sum(self.wf.values()) < .1)
        mask = torso | self.sleeves(sleeve)
        dz = lambda P: P[:, 2]

        def relax(P):
            # cloth hangs from the chest: fill in below the bust and the small of the back
            Q = P.copy()
            t = np.abs(P[:, 0]) < J['upperarm_l'][0] - .02
            r0 = np.hypot(P[:, 0], P[:, 1])
            zc = J['spine_05'][2] - .10
            low = np.clip((zc - P[:, 2]) / .30, 0, 1)
            tgt = .128 + .030 * np.abs(np.sin(np.arctan2(P[:, 0], -P[:, 1])))
            f = np.maximum(1, 1 + (tgt / np.maximum(r0, 1e-4) - 1) * low * drape)
            Q[t, 0] *= f[t]
            Q[t, 1] *= f[t]
            if not tuck:                                    # worn over the trousers
                w = np.clip((1.115 * k - P[:, 2]) / .09, 0, 1) * (np.hypot(P[:, 0], P[:, 1]) < .24)
                rr = np.maximum(np.hypot(Q[:, 0], Q[:, 1]), 1e-4)
                Q[:, :2] *= (1 + w * .013 / rr)[:, None]
            return Q

        def amp(P):
            a = np.full(len(P), .75)
            for s in 'lr':
                tl, tu = B.along(P, f'lowerarm_{s}', f'hand_{s}'), B.along(P, f'upperarm_{s}', f'lowerarm_{s}')
                side = P[:, 0] * (1 if s == 'l' else -1) > J['upperarm_l'][0] - .01
                a = np.where(side, .55 + .9 * np.exp(-((tu - 1) / .22) ** 2) + .8 * np.exp(-((tl - .92) / .12) ** 2) * (sleeve > 1.5) + .4 * np.exp(-((tu - .1) / .2) ** 2), a)
            a += .5 * np.exp(-((P[:, 2] - 1.04) / .07) ** 2) * (np.abs(P[:, 0]) < .2)
            return a
        ob = shell(B, name, mask, offset, m, smooth, sub, folds, 11, (1, 1, .55), self.seed * 3 + 1 if seed is None else seed, amp, relax, gap)
        bisect(ob, (0, 0, hem), (0, 0, -1))
        for s in 'lr':
            A, E, H = J[f'upperarm_{s}'], J[f'lowerarm_{s}'], J[f'hand_{s}']
            co, d = (A + (E - A) * sleeve, E - A) if sleeve <= 1 else (E + (H - E) * (sleeve - 1), H - E)
            cut_limb(ob, {f'upperarm_{s}', f'lowerarm_{s}', f'lowerarm_twist_01_{s}', f'lowerarm_twist_02_{s}', f'hand_{s}'}, co, d)
        nz = {'crew': (1.527, .55), 'shirt': (1.522, .42), 'v': (1.527, .55), 'high': (1.560, .15), 'scoop': (1.490, .75)}[neck]
        bisect(ob, (0, .010, nz[0] * k), (0, -nz[1], 1))
        self.nz = nz
        self.last_top = ob
        self.cover.append(((self.warm < .5) & (V[:, 2] > hem + .04) & (V[:, 2] < nz[0] * k - .055) & (self.whead < .3)) | self.sleeves(max(.02, sleeve - .24)))
        return ob

    def neckline(self, ob, r=.0055, m=None, flat=1.6):
        """Rib along the neck opening."""
        loops = self.boundary(ob)
        loops = [l for l in loops if np.mean([p[2] for p in l]) > 1.44 * self.k and abs(np.mean([p[0] for p in l])) < .03]
        for l in loops:
            M = Model('rib')
            M.tube([tuple(p) for p in l[::2]], r, m or ob.data.materials[0].name, n=8, closed=True, flat=flat)
            o = finish(M, ao=False)
            self.near(o)

    @staticmethod
    def boundary(ob):
        bm = bmesh.new()
        bm.from_mesh(ob.data)
        E = {}
        for e in bm.edges:
            if e.is_boundary:
                a, b = e.verts
                E.setdefault(a.index, []).append(b.index)
                E.setdefault(b.index, []).append(a.index)
        co = {v.index: V3(v.co) for v in bm.verts if v.index in E}
        bm.free()
        loops, seen = [], set()
        for s in E:
            if s in seen:
                continue
            l, cur, prev = [s], s, None
            seen.add(s)
            while True:
                nx = [q for q in E[cur] if q != prev and q not in seen]
                if not nx:
                    break
                prev, cur = cur, nx[0]
                seen.add(cur)
                l.append(cur)
            if len(l) > 8:
                loops.append([co[i] for i in l])
        return loops

    def pants(self, m, length=.93, offset=.011, leg=.074, folds=.0075, waist=1.035, smooth=8, sub=1, name='pants', cuff=None):
        B, J, V, k = self.B, self.J, self.V, self.k
        W = waist * k
        mask = (self.warm < .4) & (V[:, 2] < W + .06) & ((V[:, 2] > .5) | (self.tc['l'] < length + .10) & (V[:, 0] > 0) | (self.tc['r'] < length + .10) & (V[:, 0] < 0)) & (sum(self.wf.values()) < .75)

        def relax(P):
            Q = P.copy()
            for s in 'lr':
                sg = 1 if s == 'l' else -1
                A, E, F_ = J[f'thigh_{s}'], J[f'calf_{s}'], J[f'foot_{s}']
                for a, e, r0, r1, z0, z1 in ((A, E, 0, leg, .15, 1.0), (E, F_, leg, leg * .97, 0, 1.3)):
                    d = e - a
                    t = (P - a) @ d / (d @ d)
                    sel = (P[:, 0] * sg > 0) & (t > z0) & (t <= z1) & (P[:, 2] < J['thigh_l'][2] - .02)
                    ax = a + np.outer(t, d)
                    v = Q - ax
                    r = np.linalg.norm(v, axis=1)
                    want = np.maximum(r, (r0 + (r1 - r0) * np.clip(t, 0, 1)) * 1.0)
                    w = np.clip((t - z0) / .4, 0, 1) if r0 == 0 else 1.0
                    f = 1 + (want / np.maximum(r, 1e-4) - 1) * w
                    if cuff and r0:
                        c = np.clip((t - length + .16) / .12, 0, 1)
                        f = f * (1 - c) + c * cuff / np.maximum(r, 1e-4)
                    Q[sel] = (ax + v * f[:, None])[sel]
            w = np.clip((P[:, 2] - .96 * k) / .04, 0, 1)
            rr = np.maximum(np.hypot(Q[:, 0], Q[:, 1]), 1e-4)
            Q[:, :2] *= (1 + w * .003 / rr)[:, None]
            return Q

        def amp(P):
            a = np.full(len(P), .45)
            for s in 'lr':
                sg = 1 if s == 'l' else -1
                sel = P[:, 0] * sg > 0
                tk = B.along(P, f'thigh_{s}', f'calf_{s}')
                tc = B.along(P, f'calf_{s}', f'foot_{s}')
                a = np.where(sel, .45 + .8 * np.exp(-((tk - 1) / .20) ** 2) + 1.1 * np.exp(-((tc - length) / .16) ** 2) + .55 * np.exp(-((tk - .05) / .12) ** 2), a)
            return a
        ob = shell(B, name, mask, offset, m, smooth, sub, folds, 10, (1, 1, .75), self.seed * 5 + 2, amp, relax)
        bisect(ob, (0, 0, W), (0, 0, 1))
        for s in 'lr':
            sg = 1 if s == 'l' else -1
            E, F_ = J[f'calf_{s}'], J[f'foot_{s}']
            c = E + (F_ - E) * length
            bm = bmesh.new()
            bm.from_mesh(ob.data)
            geom = [f for f in bm.faces if f.calc_center_median().x * sg > 0 and f.calc_center_median().z < .45]
            vs, es = {v for f in geom for v in f.verts}, {e for f in geom for e in f.edges}
            bmesh.ops.bisect_plane(bm, geom=list(vs) + list(es) + geom, dist=1e-5, plane_co=Vector(c), plane_no=Vector((0, 0, -1)), clear_outer=True)
            bm.to_mesh(ob.data)
            bm.free()
        self.cover.append((self.warm < .3) & (V[:, 2] < W - .03) & ((V[:, 2] > .5) | (self.tc['l'] < length - .06) & (V[:, 0] > 0) | (self.tc['r'] < length - .06) & (V[:, 0] < 0)) & (sum(self.wf.values()) < .5))
        self.last_pants = ob
        return self.add(hem(ob, .0035))

    def shoes(self, m='LeatherBlack', sole='Rubber', high=.105, kind='shoe'):
        B, J, V = self.B, self.J, self.V
        for s in 'lr':
            sg = 1 if s == 'l' else -1
            side = V[:, 0] * sg > 0
            mask = side & (V[:, 2] < high + .05) & ((self.wf[s] > .15) | (self.tc[s] > .55))
            ob = shell(B, f'shoe_{s}', mask, .0095, m, 26, 1, .0018 if kind == 'shoe' else .004, 26, (1, 1, 1), 7)
            P = coords(ob)
            P[:, 2] = np.maximum(P[:, 2], .016)
            toe = np.clip((J[f'ball_{s}'][1] - P[:, 1]) / .06, 0, 1)
            P[:, 2] += toe * np.clip((.055 - P[:, 2]) / .05, 0, 1) * .010
            set_coords(ob, P)
            bisect(ob, (0, 0, high), (0, 0, 1))
            self.add(hem(ob, .004))
            # sole from the footprint hull
            pts = P[P[:, 2] < .055][:, :2]
            c = pts.mean(0)
            n = 40
            hull = []
            for i in range(n):
                a = 2 * PI * i / n
                d = np.array([math.cos(a), math.sin(a)])
                hull.append(((pts - c) @ d).max() + .0045)
            poly = []
            for i in range(n):                             # intersect neighbouring support lines
                a, b = 2 * PI * i / n, 2 * PI * (i + 1) / n
                A = np.array([[math.cos(a), math.sin(a)], [math.cos(b), math.sin(b)]])
                poly.append(tuple(np.linalg.solve(A, [hull[i], hull[(i + 1) % n]]) + c))
            M = Model('sole')
            M.prism(poly, .024, (0, 0, .012), sole, axis='z', bevel=.005)
            hy = J[f'foot_{s}'][1]
            heel = [p for p in poly if p[1] > hy - .02]
            if len(heel) > 3 and kind != 'sneaker':
                M.prism([(x, y) for x, y in heel], .012, (0, 0, .004), sole, axis='z', bevel=.002)
            o = finish(M, ao=False)
            self.near(o, f'foot_{s}', f'ball_{s}')
            L = Model('laces')
            tr = self.tree(ob)
            q = 5 if high < .2 else 8
            for i in range(q):
                t = i / (q - 1)
                y = J[f'ball_{s}'][1] + .045 + t * (.075 if high < .2 else .07)
                xx = J[f'ball_{s}'][0] + (J[f'foot_{s}'][0] - J[f'ball_{s}'][0]) * t
                h = tr.ray_cast(Vector((xx, y, .35)), Vector((0, 0, -1)), .5)
                if h[0]:
                    L.tube([h[0] + Vector((-.021, .006, -.004)), h[0] + Vector((0, 0, .004)), h[0] + Vector((.021, .006, -.004))], .0026, 'PlasticWhite' if kind == 'sneaker' else 'Rubber', n=5)
            if L.parts:
                self.near(finish(L, ao=False), f'foot_{s}', f'ball_{s}')
            self.cover.append(side & (V[:, 2] < high - .02) & ((self.wf[s] > .15) | (self.tc[s] > .8)))

    def gloves(self, m='LeatherBlack', full=True):
        for s in 'lr':
            mask = (self.wh[s] > .5) | ((self.tl[s] > .82) & (self.wl[s] > .5))
            ob = shell(self.B, f'glove_{s}', mask, .0032, m, 1, 1, .0012, 40, min_gap=.0025)
            E, H = self.J[f'lowerarm_{s}'], self.J[f'hand_{s}']
            bisect(ob, E + (H - E) * .86, -(H - E))
            self.add(hem(ob, .002))
            self.cover.append((self.wh[s] > .45))

    # ------------------------------------------------ details
    def collar(self, m, spread=.6, h=.034, stand=.022, grow=0.0):
        """Turned-down shirt collar. grow = how much wider than the neck, for a coat over a shirt."""
        z0 = 1.523 * self.k
        nk = BVHTree.FromPolygons([Vector(p) for p in self.V], [f for f in self.B.F if all(self.warm[i] < .2 for i in f)])
        v, f = [], []
        n = 40
        for i in range(n + 1):
            a = -PI + .055 + (2 * PI - .11) * i / n              # opening at the front (-Y)
            d = Vector((math.sin(a + PI), -math.cos(a + PI), 0))
            fr = max(0, math.cos(a + PI))                       # 1 at the front
            c = Vector((0, .010, z0 + .020 - .030 * fr))
            hit = nk.ray_cast(c + d * .3, -d, .3)
            r = (hit[0] - c).length if hit[0] else .065
            r = min(max(r, .055), .078) + .005 + grow
            pt = fr ** 6 * spread
            for q, (dr, dz) in enumerate(((.0, -.012), (.001, stand), (.005, stand + .004), (.011, stand - .006), (.016 + .012 * pt, -h * .55 - .012 * pt), (.013 + .012 * pt, -h * .55 - .012 * pt), (.007, stand - .010))):
                v.append(c + d * (r + dr) + Vector((0, 0, dz)) + (Vector((d.x * .010, 0, 0)) * pt if q in (4, 5) else Vector()))
        k = 7
        for i in range(n):
            for q in range(k - 1):
                a = i * k + q
                f.append((a, a + k, a + k + 1, a + 1))
        ob = raw_object('collar', v, f, m)
        fix_normals(ob)
        ob['smooth'] = True
        self.near(ob, 'neck_01', 'spine_05', 'neck_02')

    def strip(self, pts, w, m, off=.005, bvh=None, thick=.003, bones=(), hang=False):
        """Cloth strip laid on the front of the clothing through (x, z) points; w = width or list."""
        n = len(pts)
        W = w if isinstance(w, (list, tuple)) else [w] * n
        nc = max(3, min(19, int(max(W) / .022) | 1))
        v, f = [], []
        prev = None
        for (x, z), ww in zip(pts, W):
            row = []
            for q in range(nc):
                u = q / (nc - 1) * 2 - 1
                p, nn = self.front(x + u * ww / 2, z, off + (.002 if nc == 3 and q == 1 else 0), bvh)
                if hang and prev is not None:
                    p[1] = min(p[1], prev[q][1] + .004) if p[1] < .02 else prev[q][1] + .004
                row.append(p)
            prev = row
            v += row
        for i in range(n - 1):
            for q in range(nc - 1):
                a = i * nc + q
                f.append((a, a + 1, a + nc + 1, a + nc))
        ob = raw_object('strip', v, f, m)
        fix_normals(ob)
        modify(ob, 'SOLIDIFY', thickness=thick, offset=0)
        return self.near(ob, *bones)

    def buttons(self, zs, x=0.0, m='PlasticWhite', r=.0055, bvh=None):
        M = Model('buttons')
        for z in zs:
            p, n = self.front(x, z, .003, bvh)
            M.cyl(r, .003, tuple(p), m, rot=(90, 0, 0), n=12, bevel=.0008)
        self.near(finish(M, ao=False))

    def band(self, z, h, m, off=.012, t=.006, tilt=0.0, bvh=None, bones=('pelvis', 'spine_01')):
        R = self.ring(z, 56, off, 0, bvh)
        v, f = [], []
        n = len(R)
        for p in R:
            d = V3((p[0], p[1], 0))
            d /= np.linalg.norm(d)
            zz = -tilt * p[1]
            for dr, dz in ((0, -h / 2), (t, -h / 2 + .002), (t, h / 2 - .002), (0, h / 2)):
                v.append(p + d * dr + V3((0, 0, dz + zz)))
        for i in range(n):
            j = (i + 1) % n
            for q in range(3):
                f.append((i * 4 + q, j * 4 + q, j * 4 + q + 1, i * 4 + q + 1))
        ob = raw_object('band', v, f, m)
        fix_normals(ob)
        return self.near(ob, *bones)

    def belt(self, m='LeatherBlack', z=1.022, off=.0135):
        z *= self.k
        self.band(z, .034, m, off, .005)
        p, n = self.front(0, z, off + .008)
        M = Model('buckle')
        M.box((.046, .006, .036), tuple(p), 'Brass', bevel=.003)
        M.box((.030, .008, .020), tuple(p), m, bevel=.002)
        self.bone(M, 'pelvis')

    def pouch(self, x, z, size, m, bone='spine_03', bvh=None, off=.0, side=-1, flap=True):
        p, n = self.front(x, z, size[1] / 2 + off, bvh, side)
        yaw = math.degrees(math.atan2(n[0], -n[1])) if side < 0 else math.degrees(math.atan2(-n[0], n[1]))
        M = Model('pouch')
        with M.at(tuple(p), (0, 0, yaw)):
            M.box(size, (0, 0, 0), m, bevel=.006, seg=2)
            if flap:
                M.box((size[0] + .004, size[1] + .006, size[2] * .34), (0, side * .001, size[2] * .36), m, bevel=.005)
                M.box((.014, .004, .018), (0, side * (size[1] / 2 + .004), size[2] * .20), 'Plastic', bevel=.002)
        self.bone(M, bone)

    def coat(self, m, length=.55, front=.05, offset=.021, folds=.006, close=None, lapel=True, sleeve=1.97, name='coat', flare=.10, smooth=20, collar=True, joined=True):
        """Open or buttoned coat/jacket with skirt. close = height of the top button (None = hangs open)."""
        J, k = self.J, self.k
        z0 = 1.02 * k
        up = self.top_(m, sleeve, z0 - .03, offset, folds, smooth, 'shirt', name, 1, .85, gap=.0145)
        g = front
        edge = lambda z: g if close is None else (max(.004, min(1, (z - close) / max(.01, 1.50 * k - close)) * .085) if z > close else .004)
        if close is None:
            for s in (-1, 1):
                bisect(up, (s * g, 0, 0), (s, 0, 0), clear=False)
            drop_faces(up, lambda c: abs(c.x) < g - 1e-4 and c.y < -.02)
        else:
            top = 1.50 * k
            for s in (-1, 1):
                a, b = Vector((s * .004, 0, close)), Vector((s * .085, 0, top))
                d = b - a
                bisect(up, a, Vector((d.z * s, 0, -d.x * s)).normalized(), clear=False)
                bisect(up, (s * .004, 0, 0), (s, 0, 0), clear=False)
            bisect(up, (0, 0, close), (0, 0, 1), clear=False)
            drop_faces(up, lambda c: c.y < -.02 and abs(c.x) < edge(c.z) - 1e-5 and c.z > close)
        calm_hips(up)
        tr = self.tree(up)
        # skirt
        if length < z0 - .06:
            nz, nt = 14, 72
            R = self.inner_ring(tr, z0, nt, .0014) if joined else self.ring(z0, nt, offset + .012)
            rr = np.array([np.hypot(p[0], p[1]) for p in R])
            hip = np.max([[np.hypot(p[0], p[1]) for p in self.ring(z, nt, offset * .8)] for z in (.98 * k, .93 * k, .88 * k, .84 * k)], axis=0)
            v, f = [], []
            for j in range(nz + 1):
                t = j / nz
                z = z0 + (length - z0) * t
                for i in range(nt + 1):
                    gap = math.asin(min(.9, (g if close is None else .003) / rr[0])) * (1 + (.25 * t if close is None else 0))
                    a = gap + (2 * PI - 2 * gap) * i / nt
                    q = a / (2 * PI) * nt
                    i0 = int(q) % nt
                    fr = q - int(q)
                    r1 = rr[i0] * (1 - fr) + rr[(i0 + 1) % nt] * fr
                    r2 = hip[i0] * (1 - fr) + hip[(i0 + 1) % nt] * fr
                    r = max(r1, r1 + (max(r1, r2) - r1) * min(1, t * (z0 - length) / .12)) + flare * (z0 - z)
                    r += .010 * t * math.sin(a * 11 + self.seed) + .006 * t * math.sin(a * 17 + 2 * self.seed + t * 2)
                    v.append(V3((math.sin(a) * r, -math.cos(a) * r, z)))
            w = nt + 1
            f = [(j * w + i, (j + 1) * w + i, (j + 1) * w + i + 1, j * w + i + 1) for j in range(nz) for i in range(nt)]
            sk = raw_object('skirt', v, f, m)
            fix_normals(sk)
            modify(sk, 'SOLIDIFY', thickness=.004, offset=-1)
            P = coords(sk)
            for b in ('pelvis', 'thigh_l', 'thigh_r', 'spine_01'):
                sk.vertex_groups.new(name=b)
            for i, p in enumerate(P):
                t = min(1, max(0, (z0 - p[2]) / .55))
                L = .5 + .5 * max(-1, min(1, p[0] / .11))
                wp = 1 - .62 * t ** .8
                sk.vertex_groups['pelvis'].add([i], wp * min(1, t * 6 + .3), 'REPLACE')
                sk.vertex_groups['spine_01'].add([i], wp * max(0, .7 - t * 6), 'REPLACE')
                sk.vertex_groups['thigh_l'].add([i], (1 - wp) * L, 'REPLACE')
                sk.vertex_groups['thigh_r'].add([i], (1 - wp) * (1 - L), 'REPLACE')
            if joined:
                follow(sk, up, lambda p: 1 - min(1, max(0, (z0 - .035 - p[2]) / .16)))
            self.add(sk)
        if lapel:
            top, bot = 1.462 * k, (close if close is not None else 1.16 * k)
            for s in (-1, 1):
                v, f = [], []
                n = 12
                for i in range(n + 1):
                    t = i / n
                    z = bot + (top - bot) * t
                    e = edge(z) if close is not None else g
                    w = .066 * math.sin(min(1, t * 1.12) * PI * .55) if t < .80 else .066 * (.55 if t < .86 else .70)
                    for q in range(3):
                        x = s * (e + w * q / 2)
                        p, nn = self.front(x, z + .012 * (q / 2) * (1 if t > .75 else 0), .0055 - .002 * q / 2, tr)
                        v.append(p)
                for i in range(n):
                    for q in range(2):
                        a = i * 3 + q
                        f.append((a, a + 1, a + 4, a + 3))
                ob = raw_object('lapel', v, f, m)
                fix_normals(ob)
                modify(ob, 'SOLIDIFY', thickness=.004, offset=0)
                self.near(ob)
        self.add(hem(up, .005))
        if collar:
            self.collar(m, .35, .050, .026)
        self.outer = tr
        self.edge = edge
        return tr

    def back(self, tr, m):
        """What a long coat shows from behind: yoke, seam, half-belt with buttons."""
        k = self.k
        # yoke across the shoulder blades
        v, f = [], []
        nx, nz = 28, 12
        for j in range(nz + 1):
            for i in range(nx + 1):
                u = i / nx * 2 - 1
                x = u * (.172 - .020 * (1 - j / nz)) * k
                zt, zb = (1.468 - .030 * abs(u) ** 2.2) * k, (1.258 + .030 * abs(u) ** 2 - .012 * math.cos(u * PI * 1.0)) * k
                z = zb + (zt - zb) * j / nz
                lift = .0085 - .0035 * j / nz
                p, n = self.front(x, z, lift, tr, 1)
                v.append(p)
        f = [(j * (nx + 1) + i, j * (nx + 1) + i + 1, (j + 1) * (nx + 1) + i + 1, (j + 1) * (nx + 1) + i) for j in range(nz) for i in range(nx)]
        ob = raw_object('yoke', v, f, m)
        P = lap(ob, coords(ob), 3, .5)
        set_coords(ob, P)
        fix_normals(ob)
        modify(ob, 'SOLIDIFY', thickness=.0045, offset=0)
        ob['smooth'] = True
        self.near(ob)
        # centre seam
        M = Model('seam')
        for s in (-1, 1):
            M.tube([tuple(self.front(s * .0042, z * k, .0008, tr, 1)[0]) for z in np.linspace(1.262, 1.045, 14)], .0019, m, n=5)
        self.near(finish(M, ao=False))
        # half-belt
        v, f = [], []
        n, w = 40, .046
        for i in range(n + 1):
            u = i / n * 2 - 1
            a = PI + u * 1.12
            d = Vector((math.sin(a), -math.cos(a), 0))
            for q in range(4):
                z = (1.022 + .004 * abs(u)) * k + (q / 3 - .5) * w * (1 - .25 * max(0, abs(u) - .94) / .06)
                h = tr.ray_cast(Vector((0, 0, z)), d, .32)
                r = ((h[0] - Vector((0, 0, z))).length if h[0] else .15) + .0085
                v.append(Vector((0, 0, z)) + d * r)
        for i in range(n):
            for q in range(3):
                a = i * 4 + q
                f.append((a, a + 4, a + 5, a + 1))
        ob = raw_object('halfbelt', v, f, m)
        set_coords(ob, lap(ob, coords(ob), 4, .5))
        fix_normals(ob)
        modify(ob, 'SOLIDIFY', thickness=.0055, offset=0)
        ob['smooth'] = True
        follow(self.near(ob), self.last_top, lambda p: 1)
        M = Model('beltbuttons')
        for s in (-1, 1):
            for x in (.074,):
                p, nn = self.front(s * x, 1.0235 * k, .0125, tr, 1)
                yaw = math.degrees(math.atan2(-nn[0], nn[1]))
                with M.at(tuple(p), (0, 0, yaw)):
                    M.cyl(.0105, .0045, (0, 0, 0), 'Brass', rot=(90, 0, 0), n=20, bevel=.0012)
        self.near(finish(M, ao=False))

    # ------------------------------------------------ headgear + props
    def on_head(self, M, z=.055):
        """Local frame at the hat line: unit radius = skull outline incl. hair."""
        return M.at((0, self.hy, self.eye[2] + z), (0, 0, 0), (self.hrx, self.hry, 1))

    def epaulettes(self, tr, m, stars=0, metal='Gold'):
        for s in 'lr':
            sg = 1 if s == 'l' else -1
            q = []
            for x in (.088, .168):
                h = tr.ray_cast(Vector((sg * x, .004, 1.8)), Vector((0, 0, -1)), 1)
                q.append(V3(h[0]) + V3((0, 0, .006)) if h[0] else V3((sg * x, .004, 1.47)))
            c, d = (q[0] + q[1]) / 2, q[1] - q[0]
            L = np.linalg.norm(d)
            M = Model('ep')
            with M.at(tuple(c), (0, -math.degrees(math.atan2(d[2], d[0])) if sg > 0 else math.degrees(math.atan2(d[2], -d[0])), 0)):
                M.box((L, .046, .009), (0, 0, 0), m, bevel=.003)
                M.cyl(.006, .006, (-sg * L * .38, 0, .006), metal, n=12)
                for i in range(stars):
                    M.box((.007, .036, .004), (sg * L * (-.05 + i * .16), 0, .006), metal, bevel=0)
            self.bone(M, f'clavicle_{s}')

    def headshell(self, name, m, off, smooth, zlow, back=None, folds=0):
        P = self.V
        zl = np.where(P[:, 1] < .0, zlow, back if back is not None else zlow)
        ob = shell(self.B, name, (self.whead > .5) & (P[:, 2] > zl - .02), off, m, smooth, 1, folds, 20)
        a, b = V3((0, -.10, zlow)), V3((0, .10, back if back is not None else zlow))
        d = b - a
        bisect(ob, (a + b) / 2, (0, d[2], -d[1]))
        return ob

    def cap(self, m, brim=None, badge=None):
        ez = self.eye[2]
        self.add(hem(self.headshell('cap', m, .019, 22, ez + .050, ez + .020), .003))
        M = Model('brim')
        with self.on_head(M, .054):
            M.grid(lambda u, v: (lambda a: (math.sin(a) * (1.10 - .10 * v), -math.cos(a) * 1.10 - .62 * v * math.cos(a) ** .6, -.016 * v - .010 * math.sin(a) ** 2))((u - .5) * 2.3), 20, 6, brim or m, two_sided=.0035)
        if badge:
            M.box((.034, .006, .024), (0, self.hy - self.hry - .014, ez + .088), badge, rot=(-14, 0, 0), bevel=.002)
        M.sphere(.006, (0, self.hy, self.top + .020), m, n=10)
        self.bone(M, 'head')

    def helmet(self, m='CamoCloth', nvg=True):
        ez = self.eye[2]
        ob = self.headshell('helmet', m, .031, 34, ez + .045, ez - .030)
        self.add(hem(ob, .007))
        M = Model('hel')
        for s in (-1, 1):
            M.tube([(s * .086, -.02, ez + .03), (s * .080, -.045, ez - .04), (s * .042, -.105, ez - .098), (0, -.118, ez - .112)], .0045, 'FabricBlack', n=6, smooth_path=4, flat=2.0)
            M.tube([(s * .088, .045, ez + .01), (s * .080, -.01, ez - .035)], .004, 'FabricBlack', n=6, flat=2.0)
            M.box((.012, .055, .030), (s * .110, .005, ez + .062), 'Plastic', bevel=.003)
        if nvg:
            M.box((.036, .014, .034), (0, -.145, ez + .098), 'Plastic', bevel=.003)
            M.box((.020, .030, .014), (0, -.158, ez + .112), 'Plastic', bevel=.003)
        M.box((.040, .008, .026), (0, .140, ez + .05), 'FabricOlive', bevel=.002)
        self.bone(M, 'head')

    def glasses(self, m='Plastic', goggles=False):
        ez, y = self.look[2], self.eye[1] - .021
        M = Model('glasses')
        for s in (-1, 1):
            x = s * abs(self.look[0])
            if goggles:
                M.torus(.026, .006, (x, y + .002, ez), m, rot=(90, 0, 0), n=24, k=8)
                M.cyl(.024, .003, (x, y - .002, ez), 'GlassGreen' if False else 'EmitCyan', rot=(90, 0, 0), n=24, bevel=0)
            else:
                pts = [(x + .0225 * math.copysign(abs(math.cos(a)) ** .7, math.cos(a)), y + .0025 * abs(math.cos(a)) ** 2, ez - .002 + .0165 * math.copysign(abs(math.sin(a)) ** .7, math.sin(a))) for a in [i * PI / 12 for i in range(24)]]
                M.tube(pts, .0016, m, n=6, closed=True)
            M.tube([(x + s * .0225, y + .004, ez + .006), (s * .072, y + .025, ez + .008), (s * .083, -.030, ez + .008), (s * .084, .006, ez - .004)], .0017 if not goggles else .005, m, n=5, smooth_path=3)
        M.tube([(-.010, y - .001, ez + .003), (0, y - .004, ez + .006), (.010, y - .001, ez + .003)], .0016, m, n=6)
        self.bone(M, 'head')

    def headset(self):
        ez = self.eye[2]
        M = Model('headset')
        M.tube([(math.sin(a) * .094, .004, ez + .010 + (self.top - ez + .004) * max(0, math.cos(a)) ** .8) for a in [(-1 + i / 10) * PI / 2 for i in range(21)]], .0055, 'Plastic', n=8, flat=1.7)
        for s in (-1, 1):
            M.cyl(.032, .024, (s * .094, .004, ez - .004), 'Plastic', rot=(0, 90, 0), n=24, bevel=.006)
            M.torus(.026, .008, (s * .084, .004, ez - .004), 'LeatherBlack', rot=(0, 90, 0), n=24)
        M.tube([(.098, -.010, ez - .020), (.090, -.070, ez - .058), (.045, -.125, ez - .070)], .0024, 'Metal', n=6, smooth_path=4)
        M.sphere(.008, (.040, -.128, ez - .071), 'Rubber', n=12)
        self.bone(M, 'head')

    def badge(self, x=.085, z=1.335, m='PlasticWhite', bvh=None):
        p, n = self.front(x, z * self.k, .006, bvh)
        M = Model('badge')
        with M.at(tuple(p), (0, 0, math.degrees(math.atan2(n[0], -n[1])))):
            M.box((.052, .003, .076), (0, 0, 0), m, bevel=.002)
            M.box((.024, .001, .028), (0, -.0022, .010), 'PaintNavy', bevel=0)
            M.box((.040, .001, .006), (0, -.0022, -.018), 'PaintRed', bevel=0)
            M.box((.012, .004, .012), (0, 0, .042), 'Metal', bevel=.001)
        self.bone(M, 'spine_05')

    def tie(self, m='FabricRed', bvh=None, end=1.06):
        zt = 1.500 * self.k
        self.strip([(0, zt - i * (zt - end * self.k) / 11) for i in range(12)] + [(0, end * self.k - .028)], [.026, .030, .036, .042, .048, .054, .060, .066, .071, .075, .078, .076, .004], m, .009, bvh, .004)
        p, n = self.front(0, zt + .006, .014, bvh)
        M = Model('knot')
        M.box((.034, .018, .036), tuple(p), m, taper=(1.25, 1.1), bevel=.006)
        self.bone(M, 'spine_05')

    def done(self, name, ao=True):
        ob = assemble([p for p in self.parts], name, ao)
        return ob


def calm_hips(ob):
    """A coat hangs from the hips: when a knee comes up, its waist stays where it is instead of folding with the leg."""
    names = {g.index: g.name for g in ob.vertex_groups}
    pel = ob.vertex_groups.get('pelvis') or ob.vertex_groups.new(name='pelvis')
    for v in ob.data.vertices:
        t = [(g.group, g.weight) for g in v.groups if names[g.group].startswith(('thigh', 'calf'))]
        if t:
            pel.add([v.index], sum(w for _, w in t), 'ADD')
            for g, _ in t:
                ob.vertex_groups[g].remove([v.index])


def follow(ob, src, amount):
    """Blend the weights of ob towards the nearest point of src: amount(p) = 1 follows it completely, so a seam never opens."""
    from mathutils.kdtree import KDTree
    kd = KDTree(len(src.data.vertices))
    for v in src.data.vertices:
        kd.insert(v.co, v.index)
    kd.balance()
    sn, on = {g.index: g.name for g in src.vertex_groups}, {g.index: g.name for g in ob.vertex_groups}
    rows = []
    for v in ob.data.vertices:
        a = amount(V3(v.co))
        w = {on[g.group]: g.weight * (1 - a) for g in v.groups}
        if a > 0:
            near = kd.find_n(v.co, 4)
            f = [1 / (d + .004) ** 2 for _, _, d in near]
            for (_, i, _), k in zip(near, f):
                gs = src.data.vertices[i].groups
                t = sum(g.weight for g in gs) or 1
                for g in gs:
                    w[sn[g.group]] = w.get(sn[g.group], 0) + a * k / sum(f) * g.weight / t
        rows.append(w)
    for n in {n for w in rows for n in w}:
        g = ob.vertex_groups.get(n) or ob.vertex_groups.new(name=n)
        for i, w in enumerate(rows):
            if w.get(n, 0) > .004:
                g.add([i], w[n], 'REPLACE')
            else:
                g.remove([i])


# ------------------------------------------------------------------ outfits
def base_shirt(T, m, neck='crew', sleeve=1.95, hem_z=.935, **k):
    ob = T.top_(m, sleeve, hem_z * T.k, neck=neck, **k)
    if neck in ('crew', 'scoop', 'high', 'v'):
        T.neckline(ob)
    T.add(hem(ob, .0035))
    return T.tree(ob)


def civ_a(T):
    base_shirt(T, 'Jersey', 'crew', .62, .93, folds=.007)
    T.pants('Denim')
    T.shoes('FabricWhite', 'PlasticWhite', .085, 'sneaker')
    T.skin(.35 if T.sex == 'm' else 0)
    T.hair('short' if T.sex == 'm' else 'long')


def civ_b(T):
    tr = base_shirt(T, 'Fabric', 'high', 1.95, .92, offset=.018, folds=.010, smooth=22)
    # hood lying on the back + drawstrings + pocket
    M = Model('hood')
    k = T.k
    M.grid(lambda u, v: (.105 * math.cos((u - .5) * 2.9 + PI / 2) * (1 + .35 * math.sin(v * PI)), .040 + (.055 + .062 * math.sin(v * PI)) * math.sin((u - .5) * 2.9 + PI / 2), 1.560 * k - .115 * v + .020 * math.sin(v * PI * 1.5)), 22, 10, 'Fabric', two_sided=.006)
    T.near(finish(M, ao=False), 'spine_05', 'neck_01')
    for s in (-1, 1):
        T.strip([(s * .028, 1.50 * k - i * .02) for i in range(7)], .005, 'FabricWhite', .008, tr, .004)
    T.strip([(0, 1.13 * k - i * .02) for i in range(7)], [.16, .18, .20, .215, .225, .23, .235], 'Fabric', .006, tr, .006)
    T.pants('FabricBlack', leg=.070)
    T.shoes('FabricRed', 'PlasticWhite', .085, 'sneaker')
    T.skin(.7 if T.sex == 'm' else 0)
    T.hair('curly' if T.sex == 'm' else 'pony')


def civ_c(T):
    tr = base_shirt(T, 'FabricTan', 'shirt', 1.45, 1.0, folds=.007, tuck=True)
    T.collar('FabricTan')
    T.strip([(0, 1.49 * T.k - i * .04) for i in range(14)], .030, 'FabricTan', .004, tr, .002)
    T.buttons([(1.46 - i * .075) * T.k for i in range(7)], 0, 'PlasticBeige', bvh=tr)
    T.pants('FabricGrey', leg=.076)
    T.belt('Leather')
    T.shoes('Leather', 'Rubber', .095)
    T.skin(1.0 if T.sex == 'm' else 0)
    T.hair('side' if T.sex == 'm' else 'bob')


def researcher(T):
    in_ = base_shirt(T, 'FabricBlue', 'shirt', 1.0, 1.0, offset=.009, folds=.004, tuck=True)
    T.collar('FabricBlue')
    if T.sex == 'm':
        T.tie('FabricBlack', in_)
    T.pants('FabricGrey', leg=.072)
    tr = T.coat('FabricWhite', .50 * T.k, .052, .021)
    T.badge(.095, 1.34, bvh=tr)
    T.pouch(-.120, 1.33 * T.k, (.075, .004, .090), 'FabricWhite', 'spine_04', tr, .002, flap=False)
    M = Model('pens')
    p, n = T.front(-.125, 1.385 * T.k, .010, tr)
    for i, c in enumerate(('PlasticBlue', 'PlasticRed')):
        M.cyl(.0035, .045, (p[0] + i * .012, p[1], p[2]), c, n=8)
    T.bone(M, 'spine_04')
    T.shoes('LeatherBlack', 'Rubber', .090)
    T.skin(.25 if T.sex == 'm' else 0)
    T.hair('side' if T.sex == 'm' else 'bun')
    T.glasses()


def doctor(T):
    in_ = base_shirt(T, 'PaintTeal' if False else 'FabricGreen', 'v', .70, .92, folds=.006)
    T.pants('FabricGreen', leg=.080)
    tr = T.coat('FabricWhite', .70 * T.k, .058, .021)
    M = Model('steth')
    k = T.k
    pts = []
    for x, z in ((-.060, 1.24), (-.074, 1.36), (-.080, 1.46)):
        p, _ = T.front(x, z * k, .010, tr)
        pts.append(p)
    pts += [V3((-.062, .045, 1.555 * k)), V3((0, .072, 1.562 * k)), V3((.062, .045, 1.555 * k))]
    for x, z in ((.080, 1.46), (.074, 1.36), (.066, 1.20)):
        p, _ = T.front(x, z * k, .010, tr)
        pts.append(p)
    M.tube(pts, .0042, 'Rubber', n=8, smooth_path=5)
    p, n = T.front(.066, 1.19 * k, .014, tr)
    M.cyl(.019, .010, tuple(p), 'Chrome', rot=(90, 0, 0), n=22)
    T.near(finish(M, ao=False), 'spine_03', 'spine_04', 'spine_05')
    T.badge(-.095, 1.33, bvh=tr)
    T.shoes('FabricWhite', 'PlasticWhite', .080, 'sneaker')
    T.skin(.3 if T.sex == 'm' else 0)
    T.hair('slick' if T.sex == 'm' else 'pony')


def manager(T):
    in_ = base_shirt(T, 'FabricWhite', 'shirt', 1.96, 1.0, offset=.008, folds=.003, tuck=True)
    T.collar('FabricWhite')
    if T.sex == 'm':
        T.tie('FabricRed', in_, 1.165)
    T.pants('SuitNavy', leg=.074, folds=.004)
    T.belt('LeatherBlack')
    tr = T.coat('SuitNavy', .82 * T.k, .05, .019, .0045, close=1.17 * T.k, flare=.04, collar=False, sleeve=1.90)
    T.collar('SuitNavy', .2, .050, .022)
    T.buttons([1.15 * T.k, 1.07 * T.k], .012, 'PlasticGrey', .008, tr)
    T.strip([(-.095, 1.365 * T.k), (-.095, 1.35 * T.k)], .055, 'FabricWhite', .006, tr, .003)
    T.shoes('LeatherBlack', 'Rubber', .085)
    T.skin(.15 if T.sex == 'm' else 0)
    T.hair('slick' if T.sex == 'm' else 'bob')


def military(T):
    in_ = base_shirt(T, 'FabricTan', 'shirt', 1.95, 1.0, offset=.008, folds=.003, tuck=True)
    T.collar('FabricTan')
    T.tie('FabricBlack', in_, 1.25)
    T.pants('FabricOlive', leg=.076, folds=.004)
    k = T.k
    tr = T.coat('FabricOlive', .80 * k, .05, .020, .004, close=1.26 * k, flare=.05, collar=False)
    T.collar('FabricOlive', .2, .050, .022)
    T.buttons([(1.24 - i * .075) * k for i in range(4)], .012, 'Brass', .009, tr)
    T.belt('LeatherBlack', 1.035, .030)
    for i, c in enumerate(('PaintRed', 'PaintBlue', 'PaintYellow', 'PaintGreen', 'PaintWhite', 'PaintOrange')):
        p, n = T.front(.075 + (i % 3) * .024, (1.36 - (i // 3) * .014) * k, .006, tr)
        M = Model('rib')
        with M.at(tuple(p), (0, 0, math.degrees(math.atan2(n[0], -n[1])))):
            M.box((.023, .004, .012), (0, 0, 0), c, bevel=0)
        T.bone(M, 'spine_05')
    for i in range(3):
        p, n = T.front(.080 + i * .024, 1.305 * k, .006, tr)
        M = Model('med')
        M.box((.014, .004, .026), (p[0], p[1], p[2] + .014), ('PaintRed', 'PaintNavy', 'PaintGreen')[i], bevel=0)
        M.cyl(.010, .004, (p[0], p[1] - .001, p[2] - .008), 'Gold', rot=(90, 0, 0), n=10)
        T.bone(M, 'spine_05')
    T.epaulettes(tr, 'FabricOlive', 3)
    T.shoes('LeatherBlack', 'Rubber', .100)
    T.skin(.2 if T.sex == 'm' else 0)
    T.hair('buzz' if T.sex == 'm' else 'bun')
    ez = T.eye[2]
    M = Model('peaked')
    with T.on_head(M, .050):
        M.lathe([(1.04, 0), (1.06, .036), (1.36, .066), (1.34, .076), (.85, .084), (0, .086)], (0, 0, 0), 'FabricOlive', n=44)
        M.lathe([(1.05, .001), (1.07, .032)], (0, 0, 0), 'FabricBlack', n=44)
        M.grid(lambda u, v: (lambda a: (math.sin(a) * (1.06 - .06 * v), -math.cos(a) * 1.06 - .46 * v * math.cos(a) ** .6, .004 - .030 * v))((u - .5) * 2.3), 20, 6, 'PaintBlack', two_sided=.004)
    y = T.hy - T.hry * 1.10
    M.cyl(.016, .006, (0, y - .012, ez + .098), 'Gold', rot=(62, 0, 0), n=8)
    M.tube([(-T.hrx * .80, T.hy - T.hry * .70, ez + .062), (0, y - .004, ez + .058), (T.hrx * .80, T.hy - T.hry * .70, ez + .062)], .0035, 'Gold', n=6, smooth_path=5)
    T.bone(M, 'head')


def guard(T):
    in_ = base_shirt(T, 'FabricNavy' if False else 'FabricBlue', 'shirt', .72, 1.0, offset=.010, folds=.005, tuck=True)
    T.collar('FabricBlue')
    T.pants('FabricBlack', leg=.078)
    T.belt('LeatherBlack', 1.022, .015)
    vest(T, 'FabricBlack', 'SECURITY')
    k = T.k
    for x, z, sz, b in ((-.155, 1.00, (.050, .035, .075), 'pelvis'), (.150, 1.0, (.045, .045, .11), 'pelvis')):
        T.pouch(x, z * k, sz, 'LeatherBlack', b, None, .018)
    T.shoes('LeatherBlack', 'Rubber', .17, 'boot')
    T.skin(.6 if T.sex == 'm' else 0)
    T.hair('buzz' if T.sex == 'm' else 'bun')
    T.cap('FabricBlack', None, 'Gold')


def vest(T, m, text=None, heavy=False):
    V, J, k = T.V, T.J, T.k
    z0, z1 = 1.085 * k, 1.452 * k
    x = np.abs(V[:, 0])
    mask = (T.warm < .30) & (V[:, 2] > z0 - .05) & (V[:, 2] < z1 + .05) & (T.whead < .1) & (x < J['upperarm_l'][0] - .008)
    ob = shell(T.B, 'vest', mask, .034 if not heavy else .042, m, 26, 1, .0015, 14, min_gap=.024)
    bisect(ob, (0, 0, z0), (0, 0, -1))
    bisect(ob, (0, -.02, z1), (0, -.5, 1))
    for s in (-1, 1):
        bisect(ob, (s * (J['upperarm_l'][0] - .036), 0, 1.40), (s, 0, .16))
    tr = T.tree(ob)
    T.add(hem(ob, .016))
    for s in (-1, 1):
        for zz in (1.14, 1.20):
            T.strip([(s * .145, zz * k), (s * .150, zz * k)], .02, 'Plastic', .004, tr, .006)
    if text:
        for side in (-1, 1):
            p, n = T.front(0, 1.40 * k if side < 0 else 1.36 * k, .004, tr, side)
            M = Model('txt')
            M.text(text, .046 if side < 0 else .062, tuple(p), 'PaintWhite', rot=(90, 0, 0) if side < 0 else (90, 0, 180), depth=.002)
            T.bone(M, 'spine_04')
    return tr


def soldier(T, heavy=False):
    base_shirt(T, 'CamoCloth', 'high', 1.93, 1.0, offset=.014, folds=.009, smooth=16, tuck=True)
    T.pants('CamoCloth', .72, .015, .086, .011, cuff=.062)
    T.shoes('Leather', 'Rubber', .235, 'boot')
    k = T.k
    T.belt('FabricOlive', 1.022, .020)
    tr = vest(T, 'FabricOlive')
    for i in range(3):
        T.pouch(-.082 + i * .082, 1.145 * k, (.072, .034, .135), 'FabricOlive', 'spine_02', tr)
    T.pouch(.055, 1.335 * k, (.085, .024, .070), 'FabricOlive', 'spine_04', tr)
    T.pouch(-.085, 1.335 * k, (.046, .038, .110), 'Plastic', 'spine_04', tr, flap=False)
    p, n = T.front(-.085, 1.40 * k, .02, tr)
    M = Model('ant')
    M.cyl(.004, .20, (p[0] - .012, p[1], p[2] + .10), 'Rubber', n=6)
    T.bone(M, 'spine_04')
    # backpack
    q, _ = T.front(0, 1.25 * k, 0, tr, 1)
    M = Model('pack')
    y = q[1]
    M.box((.30, .15, .36), (0, y + .080, 1.26 * k), 'FabricOlive', bevel=.035, seg=3)
    M.box((.24, .07, .17), (0, y + .175, 1.18 * k), 'FabricOlive', bevel=.025, seg=3)
    M.box((.28, .15, .06), (0, y + .078, 1.455 * k), 'FabricOlive', bevel=.025, seg=3)
    M.cyl(.055, .34, (0, y + .085, 1.055 * k), 'FabricTan', rot=(0, 90, 0), n=20, bevel=.012)
    for s in (-1, 1):
        M.box((.022, .010, .34), (s * .075, y + .158, 1.27 * k), 'FabricBlack', bevel=.003)
        M.box((.04, .11, .19), (s * .165, y + .075, 1.20 * k), 'FabricOlive', bevel=.02)
    T.bone(M, 'spine_04')
    for s in 'lr':
        sg = 1 if s == 'l' else -1
        KN = T.J[f'calf_{s}']
        M = Model('knee')
        M.sphere(.080, (KN[0], KN[1] - .066, KN[2] + .005), 'Plastic', n=20, scale=(.86, .50, 1.08))
        M.torus(.099, .008, (KN[0], KN[1] + .004, KN[2] + .045), 'FabricBlack', n=24, k=6)
        M.torus(.097, .008, (KN[0], KN[1] + .004, KN[2] - .045), 'FabricBlack', n=24, k=6)
        T.bone(M, f'calf_{s}')
        T.pouch(sg * .165, .80 * k, (.050, .075, .12), 'FabricOlive', f'thigh_{s}', None, .012, flap=True)
    T.gloves('LeatherBlack')
    T.skin(.8 if T.sex == 'm' else 0)
    T.hair('buzz' if T.sex == 'm' else 'bun')
    T.helmet('CamoCloth')


def supersoldier(T):
    base_shirt(T, 'Rubber', 'high', 1.95, 1.0, offset=.010, folds=.003, tuck=True)
    T.pants('Rubber', .90, .010, .072, .003)
    T.gloves('Rubber')
    k, J = T.k, T.J
    A, D = 'PaintGrey', 'MetalDark'
    tr = vest(T, 'PaintGrey', None, True)
    M = Model('core')
    p, n = T.front(0, 1.33 * k, .012, tr)
    M.box((.26, .035, .13), (0, p[1] + .004, 1.365 * k), A, bevel=.018, seg=3)
    M.cyl(.040, .030, (0, p[1] - .018, 1.345 * k), D, rot=(90, 0, 0), n=28)
    M.cyl(.030, .012, (0, p[1] - .034, 1.345 * k), 'EmitCyan', rot=(90, 0, 0), n=28)
    for s in (-1, 1):
        M.box((.018, .010, .10), (s * .095, p[1] - .012, 1.36 * k), 'EmitCyan', rot=(0, s * 14, 0), bevel=0)
    q, _ = T.front(0, 1.30 * k, 0, tr, 1)
    M.box((.30, .16, .38), (0, q[1] + .07, 1.30 * k), D, bevel=.035, seg=3)
    for s in (-1, 1):
        M.cyl(.052, .34, (s * .085, q[1] + .165, 1.29 * k), A, n=24, bevel=.012)
        M.cyl(.035, .02, (s * .085, q[1] + .165, 1.115 * k), 'EmitOrange', n=20)
    T.bone(M, 'spine_04')
    for i, z in enumerate((1.05, 1.115)):
        T.band(z * k, .055, A if i else D, .024 + .006 * i, .012, bones=('spine_01', 'spine_02'))
    T.band(.985 * k, .060, D, .030, .014, bones=('pelvis',))
    M = Model('tasset')
    for s in (-1, 1):
        M.box((.13, .030, .15), (s * .090, -.150, .895 * k), A, rot=(-10, 0, s * -16), bevel=.012)
        M.box((.035, .15, .17), (s * .200, .0, .895 * k), A, rot=(0, s * -8, 0), bevel=.012)
    T.bone(M, 'pelvis')
    for s in 'lr':
        sg = 1 if s == 'l' else -1
        U, E, H = J[f'upperarm_{s}'], J[f'lowerarm_{s}'], J[f'hand_{s}']
        M = Model('pauldron')
        M.sphere(.118, (U[0] + sg * .028, U[1], U[2] + .010), A, n=28, scale=(.95, 1.02, .82))
        M.torus(.105, .012, (U[0] + sg * .034, U[1], U[2] - .030), D, rot=(0, sg * 24, 0), n=32)
        M.box((.10, .014, .022), (U[0] + sg * .040, U[1] - .110, U[2] + .035), 'EmitCyan', rot=(0, sg * 20, 0), bevel=0)
        T.bone(M, f'upperarm_{s}')
        for a, b, r0, r1, t0, t1, bn, mm in ((U, E, .068, .062, .45, .86, f'upperarm_{s}', D), (E, H, .066, .052, .12, .84, f'lowerarm_{s}', A)):
            M = Model('plate')
            M.tube([a + (b - a) * t for t in (t0, (t0 + t1) / 2, t1)], [r0, (r0 + r1) / 2 + .006, r1], mm, n=10, cap=True)
            if bn.startswith('lower'):
                M.tube([a + (b - a) * t for t in (t0 + .1, t1 - .1)], .010, 'EmitCyan', n=6, loc=(sg * .040, -.040, .020))
            ob = rigid(M, bn)
            T.add(ob)
        T1, C, F_ = J[f'thigh_{s}'], J[f'calf_{s}'], J[f'foot_{s}']
        for a, b, r0, r1, t0, t1, bn, mm in ((T1, C, .098, .080, .22, .80, f'thigh_{s}', A), (C, F_, .082, .062, .16, .88, f'calf_{s}', A)):
            M = Model('plate')
            M.tube([a + (b - a) * t for t in (t0, .45, t1)], [r0, (r0 + r1) / 2 + .008, r1], mm, n=10, cap=True)
            T.bone(M, bn)
        M = Model('knee')
        M.sphere(.074, (C[0], C[1] - .045, C[2]), D, n=20, scale=(.9, .65, 1.1))
        M.box((.030, .012, .050), (C[0], C[1] - .094, C[2]), 'EmitCyan', bevel=.003)
        T.bone(M, f'calf_{s}')
    T.shoes('MetalDark', 'Rubber', .21, 'boot')
    T.skin(0, False)
    ez = T.eye[2]
    M = Model('helm')
    y0, ry = T.hy, T.hry
    M.sphere(1, (0, y0 - .004, ez + .012), A, n=40, scale=(T.hrx + .034, ry + .030, .150))
    M.cyl(.074, .10, (0, y0 + .006, ez - .125), D, n=28)
    M.prism([(-.078, -.092), (.078, -.092), (.092, -.036), (.064, .014), (-.064, .014), (-.092, -.036)], .11, (0, y0 - ry * .72, ez - .034), D, axis='y', bevel=.018)
    M.box((.176, .060, .040), (0, y0 - ry - .006, ez + .010), 'PaintBlack', bevel=.014)
    M.box((.140, .008, .013), (0, y0 - ry - .037, ez + .010), 'EmitCyan', bevel=.003)
    for s in (-1, 1):
        M.cyl(.036, .034, (s * (T.hrx + .032), y0 + .01, ez + .002), D, rot=(0, 90, 0), n=24)
        M.cyl(.013, .020, (s * .046, y0 - ry * .72 - .058, ez - .080), 'Metal', rot=(90, 0, 0), n=14)
    M.box((.026, .20, .022), (0, y0, ez + .160), D, bevel=.006)
    T.bone(M, 'head')


def engineer(T):
    base_shirt(T, 'FabricOrange' if False else 'FabricGrey', 'shirt', 1.94, 1.0, folds=.007, tuck=True)
    T.collar('FabricGrey')
    T.pants('Denim', leg=.080)
    k = T.k
    V, J = T.V, T.J
    mask = (T.warm < .35) & (V[:, 2] > 1.0) & (V[:, 2] < 1.52) & (T.whead < .1) & (np.abs(V[:, 0]) < J['upperarm_l'][0])
    ob = shell(T.B, 'hivis', mask, .021, 'PaintYellow' if False else 'FabricHi', 16, 1, .004, 11, min_gap=.017)
    bisect(ob, (0, 0, 1.00 * k), (0, 0, -1))
    bisect(ob, (0, -.02, 1.475 * k), (0, -.9, 1))
    for s in (-1, 1):
        bisect(ob, (s * (J['upperarm_l'][0] - .030), 0, 1.4), (s, 0, .12))
    tr = T.tree(ob)
    T.add(hem(ob, .004))
    for z in (1.10, 1.22):
        T.band(z * k, .040, 'PaintWhite', .024, .002, bones=('spine_01', 'spine_02', 'spine_03'))
    for s in (-1, 1):
        T.strip([(s * .085, (1.24 + i * .025) * k) for i in range(9)], .036, 'PaintWhite', .003, tr, .002)
    T.belt('Leather', 1.0, .024)
    for x, sz, m in ((-.15, (.07, .05, .13), 'Leather'), (.15, (.08, .05, .11), 'Leather')):
        T.pouch(x, .97 * k, sz, m, 'pelvis', None, .022)
    T.gloves('Leather')
    T.shoes('Leather', 'Rubber', .15, 'boot')
    T.skin(.9 if T.sex == 'm' else 0)
    T.hair('short' if T.sex == 'm' else 'pony', 150)
    ez = T.eye[2]
    ob = T.headshell('hat', 'PaintYellow', .034, 40, ez + .060, ez + .045)
    T.add(hem(ob, .004))
    M = Model('brim')
    with T.on_head(M, .054):
        M.lathe([(1.16, .004), (1.42, -.003), (1.43, .002), (1.16, .010)], (0, -.06, 0), 'PaintYellow', n=44, closed=True)
    M.tube([(0, T.hy - T.hry - .020, ez + .10), (0, T.hy - T.hry * .55, T.top + .018), (0, T.hy + .01, T.top + .036), (0, T.hy + T.hry * .8, T.top + .004)], .008, 'PaintYellow', n=8, smooth_path=5, flat=1.8)
    T.bone(M, 'head')


def farmer(T):
    tr0 = base_shirt(T, 'FabricRed', 'shirt', 1.40, 1.0, folds=.007, tuck=True)
    T.collar('FabricRed')
    T.pants('Denim', leg=.084, waist=1.05)
    k = T.k
    T.strip([(0, (1.05 + i * .030) * k) for i in range(11)], [.27, .27, .26, .255, .25, .245, .24, .235, .23, .225, .22], 'Denim', .019, tr0, .005)
    for s in (-1, 1):
        T.strip([(s * (.098 - i * .001), (1.34 + i * .024) * k) for i in range(7)], .036, 'Denim', .021, tr0, .004)
        M = Model('st')
        A = J = T.J['upperarm_l']
        M.tube([(s * .092, -.075, 1.488 * k), (s * .088, -.01, 1.530 * k), (s * .080, .060, 1.500 * k), (s * .040, .118, 1.32 * k), (s * .02, .108, 1.10 * k)], .018, 'Denim', n=6, smooth_path=5, flat=.22)
        T.near(finish(M, ao=False), 'spine_05', 'spine_04', 'spine_03', 'spine_02')
        p, n = T.front(s * .096, 1.335 * k, .018, tr0)
        M = Model('bt')
        M.cyl(.011, .005, tuple(p), 'Brass', rot=(90, 0, 0), n=16)
        T.bone(M, 'spine_04')
    T.strip([(0, (1.20 + i * .022) * k) for i in range(5)], .13, 'Denim', .026, tr0, .004)
    T.shoes('Leather', 'Rubber', .19, 'boot')
    T.skin(1.0 if T.sex == 'm' else 0)
    T.hair('short' if T.sex == 'm' else 'long', 150)
    ez = T.eye[2]
    M = Model('straw')
    with T.on_head(M, .052):
        M.lathe([(1.10, 0), (1.08, .075), (.88, .104), (0, .110)], (0, 0, 0), 'Burlap', n=44)
        M.grid(lambda u, v: (math.sin(u * 2 * PI) * (1.06 + 1.15 * v), -math.cos(u * 2 * PI) * (1.06 + 1.0 * v), .004 + .018 * math.sin(u * 4 * PI) * v ** 1.5 - .012 * v), 52, 6, 'Burlap', two_sided=.004)
        M.lathe([(1.115, .002), (1.11, .024)], (0, 0, 0), 'FabricRed', n=44)
    T.bone(M, 'head')


def cook(T):
    tr = base_shirt(T, 'FabricWhite', 'high', 1.60, .90, offset=.013, folds=.006)
    k = T.k
    for s in (-1, 1):
        T.buttons([(1.42 - i * .07) * k for i in range(5)], s * .045, 'PaintBlack', .007, tr)
    T.pants('FabricGrey', leg=.080)
    T.strip([(0, (1.04 - i * .040) * k) for i in range(11)], [.30, .33, .35, .36, .37, .375, .38, .38, .38, .38, .38], 'FabricBlack', .044, None, .004, ('pelvis', 'thigh_l', 'thigh_r'), True)
    T.band(1.035 * k, .030, 'FabricBlack', .026, .004)
    T.shoes('LeatherBlack', 'Rubber', .085)
    T.skin(.9 if T.sex == 'm' else 0)
    T.hair('buzz' if T.sex == 'm' else 'bun')
    ez = T.eye[2]
    M = Model('toque')
    with T.on_head(M, .054):
        M.lathe([(1.06, 0), (1.08, .078)], (0, 0, 0), 'FabricWhite', n=44)
        M.grid(lambda u, v: (lambda r, z: (math.sin(u * 2 * PI) * r * (1 + .07 * v * math.sin(u * 24 * PI)), -math.cos(u * 2 * PI) * r * (1 + .07 * v * math.sin(u * 24 * PI)), z))(*[(1.07, .070), (1.42, .105), (1.56, .150), (1.34, .196), (.7, .212), (.01, .210)][min(5, int(v * 5 + 1e-6))]), 72, 5, 'FabricWhite')
    T.bone(M, 'head')


def radio(T):
    base_shirt(T, 'FabricOlive', 'crew', 1.94, .92, offset=.016, folds=.010, smooth=20)
    T.pants('FabricBlack', leg=.072)
    T.shoes('LeatherBlack', 'Rubber', .09)
    T.pouch(-.150, .99 * T.k, (.055, .035, .11), 'Plastic', 'pelvis', None, .020, flap=False)
    T.skin(.5 if T.sex == 'm' else 0)
    T.hair('short' if T.sex == 'm' else 'bob')
    T.headset()


def counselor(T):
    in_ = base_shirt(T, 'FabricWhite', 'crew', 1.2, 1.0, offset=.008, folds=.004, tuck=True)
    T.pants('FabricTan', leg=.076)
    T.coat('FabricTeal', .84 * T.k, .055, .019, .009, None, False, 1.94, flare=.03, collar=False)
    T.shoes('Leather', 'Rubber', .085)
    T.skin(.8 if T.sex == 'm' else 0)
    T.hair('curly' if T.sex == 'm' else 'long')
    T.glasses('Leather')


def director(T):
    in_ = base_shirt(T, 'FabricBlack', 'shirt', 1.95, 1.0, offset=.008, folds=.004, tuck=True)
    T.collar('FabricBlack')
    T.tie('FabricRed', in_)
    T.pants('FabricBlack', leg=.076)
    T.belt('LeatherBlack')
    k = T.k
    # only what the open coat shows of the clothes below it: nothing can poke through when bending or crouching
    def hidden(c):
        if c.z > 1.455 * k and math.hypot(c.x, c.y - .01) < .115:
            return False                                     # around the neck
        return c.z > .86 * k and (c.y > -.02 or abs(c.x) > .118)
    for ob in T.parts:
        drop_faces(ob, hidden)
    tr = T.coat('Suit', .36 * k, .060, .024, .007, None, True, 1.96, flare=.16, collar=False)
    T.collar('Suit', .15, .066, .038, .0085)
    T.epaulettes(tr, 'LeatherBlack', 0)
    T.back(tr, 'Suit')
    p, n = T.front(.098, 1.36 * k, .007, tr)
    M = Model('pin')
    M.cyl(.012, .004, tuple(p), 'Gold', rot=(90, 0, 0), n=6)
    T.bone(M, 'spine_05')
    T.gloves('LeatherBlack')
    T.shoes('LeatherBlack', 'Rubber', .22, 'boot')
    T.skin(.35 if T.sex == 'm' else 0)
    T.hair('side' if T.sex == 'm' else 'pony')


PALETTE['FabricHi'] = (.85, .42, .03, 0, .9)
PALETTE['FabricTeal'] = (.04, .22, .24, 0, .95)
JOBS = {'CivA': civ_a, 'CivB': civ_b, 'CivC': civ_c, 'Researcher': researcher, 'Doctor': doctor, 'Manager': manager, 'Military': military, 'Guard': guard, 'Soldier': soldier, 'Super': supersoldier, 'Engineer': engineer, 'Farmer': farmer, 'Cook': cook, 'Radio': radio,
        'Counselor': counselor, 'Director': director}
MALE_ONLY = {'Super'}


def fp_arms(T, sleeve, glove, name):
    """First-person arms: sleeves + hands only."""
    ob = T.top_(sleeve, 1.93, .93 * T.k, .011, .0045, 20, 'crew')
    J = T.J
    drop_faces(ob, lambda c: abs(c.x) < J['upperarm_l'][0] + .035)
    T.add(hem(ob, .004))
    T.parts[-1].name = name
    if glove:
        T.gloves(glove)
    else:
        V = T.V
        keep = [i for i, f in enumerate(T.B.F) if all((T.wh['l'] + T.wh['r'])[j] > .3 or max(T.tl['l'][j] * (V[j, 0] > 0), T.tl['r'][j] * (V[j, 0] < 0)) > .70 and T.warm[j] > .5 for j in f)]
        T.add(T.B.object('hands', keep, 'Skin'))


if __name__ == '__main__':
    argv = sys.argv[sys.argv.index('--') + 1:] if '--' in sys.argv else []
    flt = [a for a in argv if not a.startswith('--')]
    shots, faces = [], []
    seed = 0
    todo = [(n, s, fn) for n, fn in JOBS.items() for s in ('m', 'f') if not (s == 'f' and n in MALE_ONLY)]
    todo += [('FPArms_Director', 'm', lambda T: fp_arms(T, 'Suit', 'LeatherBlack', 'x')), ('FPArms_Bare', 'm', lambda T: fp_arms(T, 'Jersey', None, 'x'))]
    for n, s, fn in todo:
        seed += 1
        nm = f'SK_{n}_{s.upper()}' if not n.startswith('FP') else f'SK_{n}'
        if flt and not any(f in nm for f in flt):
            continue
        reset()
        T = Tailor(s, seed)
        fn(T)
        ob = T.done(nm)
        if '--blend-only' not in argv:
            nv, nt, slots = export_tcsk(ob, os.path.join(OUT, nm + '.tcsk'))
            json.dump({'sex': s, 'slots': slots}, open(os.path.join(OUT, nm + '.json'), 'w'))
            print('BUILT', nm, 'verts', nv, 'tris', nt, 'slots', len(slots), flush=True)
        if '--blend' in argv or '--blend-only' in argv:
            L = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'Library', 'People')
            os.makedirs(L, exist_ok=True)
            bpy.ops.wm.save_as_mainfile(filepath=os.path.join(L, nm + '.blend'), compress=True)
            print('LIBRARY', nm, flush=True)
        if '--preview' in argv:
            p = os.path.join(RENDERS, 'tmp', nm + '.png')
            shoot(p, ob, (.42, -1, .06), (380, 620), 1.03, 16)
            shots.append(p)
            if '--faces' in argv:
                p = os.path.join(RENDERS, 'tmp', nm + '_f.png')
                shoot(p, ob, (.35, -1, .04), (420, 420), 1, 16, target=(0, -.02, T.eye[2] - .03), dist=.95)
                faces.append(p)
    if shots:
        contact(shots, os.path.join(RENDERS, 'people_sheet.png'), cols=9, size=280)
    if faces:
        contact(faces, os.path.join(RENDERS, 'faces_sheet.png'), cols=6, size=380)
