"""Character tailoring library.
Fits Blender Studio's CC0 base bodies to the Unreal mannequin skeleton, then cuts garments out of offset body shells.
Space: metres, Z up, character faces -Y, its left hand is +X (mirrored to Unreal on export)."""
import sys, os, json, heapq, struct
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from tclib import *

CH = os.path.join(ROOT, 'Characters')
OUT = os.path.join(EXPORTS, 'People')

for n, c in {'Skin': (.60, .38, .28, 0, .48), 'Hair': (.06, .035, .02, 0, .55), 'Eye': (.85, .84, .82, 0, .12), 'Iris': (.10, .06, .03, 0, .1), 'Suit': (.10, .10, .11, 0, .8), 'SuitNavy': (.03, .045, .09, 0, .8), 'Jersey': (.32, .32, .34, 0, .9), 'CamoCloth': (.17, .18, .10, 0, .9),
             'FabricBlue': (.05, .12, .30, 0, .9), 'FabricBlack': (.022, .022, .025, 0, .9), 'FabricGreen': (.05, .17, .08, 0, .9), 'Teeth': (.8, .78, .72, 0, .3)}.items():
    PALETTE.setdefault(n, c)

FINGERS = ('thumb', 'index', 'middle', 'ring', 'pinky')
BASE_J = {  # joints read off the base meshes (left side)
    'm': dict(H=1.684, upperarm=(.183, .004, 1.368), lowerarm=(.298, .000, 1.066), hand=(.369, -.056, .897), thigh=(.093, -.012, .880), calf=(.139, .018, .468), foot=(.172, .056, .086), ball=(.203, -.048, .022), clavicle=(.022, -.010, 1.392), neck=1.425, head=1.514, eye=(.0315, -.1204, 1.5592), eyer=.0121),
    'f': dict(H=1.641, upperarm=(.163, .012, 1.330), lowerarm=(.250, .025, 1.033), hand=(.336, -.026, .872), thigh=(.090, -.004, .862), calf=(.113, .014, .448), foot=(.122, .040, .084), ball=(.142, -.062, .021), clavicle=(.020, -.004, 1.352), neck=1.392, head=1.474, eye=(.0305, -.1216, 1.5308), eyer=.0119)}


def V3(a):
    return np.asarray(a, np.float64)


def ue_joints(sex):
    b = json.load(open(os.path.join(CH, 'skeleton_%s.json' % ('manny' if sex == 'm' else 'quinn'))))
    return {x['name']: V3((x['loc'][0], -x['loc'][1], x['loc'][2])) / 100 for x in b}, {x['name']: (b[x['parent']]['name'] if x['parent'] >= 0 else None) for x in b}


_TIPS = {}


def finger_chains(V, faces, wrist, side, order=None):
    """Centre lines of the five fingers from geodesic rings around each fingertip."""
    adj = {}
    for f in faces:
        q = [i for i in f if i >= 0]
        for a, b in zip(q, q[1:] + q[:1]):
            adj.setdefault(a, set()).add(b)
            adj.setdefault(b, set()).add(a)
    sel = set(np.nonzero((V[:, 0] * side > wrist[0] * side - .015) & (V[:, 2] < wrist[2] + .02) & (V[:, 2] > .6))[0].tolist())

    def geo(src, lim=9):
        D = {src: 0.0}
        pq = [(0.0, src)]
        while pq:
            d, u = heapq.heappop(pq)
            if d > D[u] or d > lim:
                continue
            for w in adj[u]:
                if w in sel:
                    e = d + float(np.linalg.norm(V[u] - V[w]))
                    if e < D.get(w, 1e9):
                        D[w] = e
                        heapq.heappush(pq, (e, w))
        return D
    if order:                                             # same topology: reuse the fingertip vertices found on the male body
        sel |= set(order)
    root = min(sel, key=lambda i: np.linalg.norm(V[i] - wrist))
    D = geo(root)
    tips = []
    for i in sorted(D, key=lambda i: -D[i]):
        if all(np.linalg.norm(V[i] - V[t]) > .016 for t in tips) and all(D[i] >= D.get(w, 0) for w in adj[i]):
            tips.append(i)
        if len(tips) == 5:
            break
    if order:
        tips = list(order)
    chains = []
    for t in tips:
        G = geo(t, .11)
        line = []
        for d in np.arange(.006, .088, .004):
            ring = [i for i, e in G.items() if abs(e - d) < .0045]
            if len(ring) > 3:
                P = V[ring]
                if np.linalg.norm(P.max(0) - P.min(0)) > .034 and d > .03:
                    break
                line.append((d, P.mean(0)))
        chains.append((t, line))
    # order: thumb is the tip closest to the wrist along the arm; others sorted across the palm
    tipP = {t: V[t] for t, _ in chains}
    thumb = min(chains, key=lambda c: np.linalg.norm(tipP[c[0]] - wrist))
    rest = [c for c in chains if c is not thumb]
    rest.sort(key=lambda c: np.linalg.norm(tipP[c[0]] - tipP[thumb[0]]))
    if order:
        thumb, rest = chains[0], chains[1:]
    else:
        _TIPS[side] = [thumb[0]] + [c[0] for c in rest]
    out = {}
    for n, (t, line) in zip(FINGERS, [thumb] + rest):
        P = np.array([p for _, p in line])
        L = np.array([d for d, _ in line])
        at = lambda d: np.array([np.interp(d, L, P[:, k]) for k in range(3)]) if d <= L[-1] else P[-1] + (P[-1] - P[max(0, len(P) - 5)]) / max(1e-6, L[-1] - L[max(0, len(L) - 5)]) * (d - L[-1])
        k = {'thumb': (.029, .060, .100), 'index': (.024, .047, .088), 'middle': (.026, .052, .097), 'ring': (.025, .049, .090), 'pinky': (.021, .039, .072)}[n]
        out[n] = dict(tip=V[t], j3=at(k[0]), j2=at(k[1]), j1=at(k[2]))
    return out


def rot_between(a, b):
    a, b = a / np.linalg.norm(a), b / np.linalg.norm(b)
    v, c = np.cross(a, b), float(a @ b)
    if c > .999999:
        return np.eye(3)
    K = np.array([[0, -v[2], v[1]], [v[2], 0, -v[0]], [-v[1], v[0], 0]])
    return np.eye(3) + K + K @ K / (1 + c)


def basis(a, b):
    x = a / np.linalg.norm(a)
    z = np.cross(x, b)
    z /= np.linalg.norm(z)
    return np.stack([x, np.cross(z, x), z], 1)


class Body:
    """A fitted, weighted body in the Unreal bind pose."""

    def __init__(self, sex, cache=True):
        self.sex = sex
        d = np.load(os.path.join(CH, 'base.npz'))
        V, F = d[sex].astype(np.float64), d['faces']
        self.F = [tuple(int(i) for i in f if i >= 0) for f in F]
        self.J, self.parent = ue_joints(sex)
        self.b = BASE_J[sex]
        fn = os.path.join(CH, f'fit_{sex}.npz')
        if cache and os.path.exists(fn):
            z = np.load(fn, allow_pickle=True)
            self.V, self.W, self.names, self.eyeL, self.eyeR, self.eyer = z['V'], z['W'], [str(n) for n in z['names']], z['eyeL'], z['eyeR'], float(z['eyer'])
            self.BV = V
            return
        self._fit(V, F)
        np.savez_compressed(fn, V=self.V, W=self.W, names=np.array(self.names), eyeL=self.eyeL, eyeR=self.eyeR, eyer=self.eyer)
        self.BV = V

    def _fit(self, V, F):
        J, b = self.J, self.b
        src, dst = {}, {}                                   # bone -> (head, tail)
        zb = lambda zm: b['thigh'][2] + (zm - J['thigh_l'][2]) * (b['upperarm'][2] - b['thigh'][2]) / (J['upperarm_l'][2] - J['thigh_l'][2])
        chain = ['pelvis', 'spine_01', 'spine_02', 'spine_03', 'spine_04', 'spine_05', 'neck_01', 'neck_02', 'head']
        bz = {c: zb(J[c][2]) for c in chain[:6]}
        bz['neck_01'], bz['head'] = b['neck'], b['head']
        bz['neck_02'] = (b['neck'] + b['head']) / 2
        by = lambda c: J[c][1] - (J['pelvis'][1] - (-.004)) if c in chain[:6] else {'neck_01': .012, 'neck_02': .004, 'head': -.004}[c]
        for c, n in zip(chain, chain[1:] + [None]):
            h = V3((0, by(c), bz[c]))
            t = V3((0, by(n), bz[n])) if n else h + V3((0, 0, .165))
            src[c] = (h, t)
            dst[c] = (J[c], J[n] if n else J[c] + V3((0, 0, .165 * J['head'][2] / b['head'])))
        sc = J['head'][2] / b['head']
        for s, sg in (('l', 1), ('r', -1)):
            m = V3((sg, 1, 1))
            p = {k: V3(b[k]) * m for k in ('clavicle', 'upperarm', 'lowerarm', 'hand', 'thigh', 'calf', 'foot', 'ball')}
            for a, n in (('clavicle', 'upperarm'), ('upperarm', 'lowerarm'), ('lowerarm', 'hand'), ('thigh', 'calf'), ('calf', 'foot'), ('foot', 'ball')):
                src[f'{a}_{s}'], dst[f'{a}_{s}'] = (p[a], p[n]), (J[f'{a}_{s}'], J[f'{n}_{s}'])
            d = V3((p['ball'][0] + sg * .012, p['ball'][1] - .085, .012))
            dj = J[f'ball_{s}'] - J[f'foot_{s}']
            dj[2] = 0
            src[f'ball_{s}'], dst[f'ball_{s}'] = (p['ball'], d), (J[f'ball_{s}'], J[f'ball_{s}'] + dj / np.linalg.norm(dj) * .075)
            if self.sex == 'f' and sg not in _TIPS:
                bm_ = BASE_J['m']
                finger_chains(np.load(os.path.join(CH, 'base.npz'))['m'].astype(np.float64), self.F, V3(bm_['hand']) * m, sg)
            ch = finger_chains(V, self.F, p['hand'], sg, _TIPS.get(sg) if self.sex == 'f' else None)
            for f in FINGERS:
                q = ch[f]
                jj = [J[f'{f}_0{k}_{s}'] for k in (1, 2, 3)]
                pts = [q['j1'], q['j2'], q['j3'], q['tip']]
                tgt = jj + [jj[2] + (jj[2] - jj[1]) / np.linalg.norm(jj[2] - jj[1]) * np.linalg.norm(q['tip'] - q['j3']) * sc]
                for k in range(3):
                    src[f'{f}_0{k + 1}_{s}'], dst[f'{f}_0{k + 1}_{s}'] = (pts[k], pts[k + 1]), (tgt[k], tgt[k + 1])
            src[f'hand_{s}'], dst[f'hand_{s}'] = (p['hand'], ch['middle']['j1']), (J[f'hand_{s}'], J[f'middle_01_{s}'])
            self_h = (ch['index']['j1'] - ch['pinky']['j1'], J[f'index_01_{s}'] - J[f'pinky_01_{s}'])
            src[f'_palm_{s}'] = self_h
        # ---- heat-diffusion weights on the base pose
        me = bpy.data.meshes.new('base')
        me.from_pydata(V.tolist(), [], self.F)
        ob = bpy.data.objects.new('base', me)
        bpy.context.scene.collection.objects.link(ob)
        arm = bpy.data.armatures.new('a')
        ao = bpy.data.objects.new('a', arm)
        bpy.context.scene.collection.objects.link(ao)
        bpy.context.view_layer.objects.active = ao
        bpy.ops.object.mode_set(mode='EDIT')
        names = [n for n in src if not n.startswith('_')]
        for n in names:
            e = arm.edit_bones.new(n)
            e.head, e.tail = Vector(src[n][0]), Vector(src[n][1])
        bpy.ops.object.mode_set(mode='OBJECT')
        for o in bpy.context.selected_objects:
            o.select_set(False)
        ob.select_set(True)
        ao.select_set(True)
        bpy.context.view_layer.objects.active = ao
        bpy.ops.object.parent_set(type='ARMATURE_AUTO')
        W = np.zeros((len(V), len(names)))
        gi = {g.index: names.index(g.name) for g in ob.vertex_groups if g.name in names}
        for v in me.vertices:
            for g in v.groups:
                if g.group in gi:
                    W[v.index, gi[g.group]] = g.weight
        print('unweighted', int((W.sum(1) < 1e-4).sum()))
        # fallback: nearest bone
        for i in np.nonzero(W.sum(1) < 1e-4)[0]:
            best = min(range(len(names)), key=lambda k: self._seg(V[i], *src[names[k]]))
            W[i, best] = 1
        arm_b = [k for k, n in enumerate(names) if n.startswith(('upperarm', 'lowerarm', 'hand') + FINGERS)]
        body_b = [k for k in range(len(names)) if k not in arm_b]
        da = np.min([self._segs(V, *src[names[k]]) for k in arm_b if not names[k].startswith('upperarm')], axis=0)
        db = np.min([self._segs(V, *src[names[k]]) for k in body_b], axis=0)
        isarm = (da < .058) & (da < db) & (np.abs(V[:, 0]) > b['upperarm'][0])
        W[np.ix_(isarm, body_b)] = 0
        for i in np.nonzero(W.sum(1) < 1e-4)[0]:
            W[i, min(arm_b, key=lambda k: self._seg(V[i], *src[names[k]]))] = 1
        # the head must stay rigid above the jaw line
        jaw = b['head'] - .045
        k = np.clip((V[:, 2] - jaw) / .03, 0, 1) * (np.abs(V[:, 0]) < .12)
        W *= (1 - k)[:, None]
        W[:, names.index('head')] += k * np.maximum(W.sum(1), 1e-9) / np.maximum(1 - k, 1e-9) * (k < 1) + (k >= 1)
        W /= W.sum(1, keepdims=True)
        # ---- pose + proportion the body to the Unreal joints
        out = np.zeros_like(V)
        for k, n in enumerate(names):
            (h, t), (H, T) = src[n], dst[n]
            L, L2 = np.linalg.norm(t - h), np.linalg.norm(T - H)
            if n.startswith('hand'):
                a, c = src['_palm_' + n[-1]]
                R = basis(T - H, c) @ basis(t - h, a).T
                M = R * (L2 / L * .5 + sc * .5)
            elif n in chain:
                S = np.diag([sc if n in ('head', 'neck_01', 'neck_02') else (J['upperarm_l'][0] / b['upperarm'][0]) * .5 + sc * .5, sc, (T[2] - H[2]) / (t[2] - h[2]) if n != 'head' else sc])
                M = S
            else:
                R = rot_between(t - h, T - H)
                u = (t - h) / L
                M = R @ (np.eye(3) * sc + np.outer(u, u) * (L2 / L - sc))
            out += W[:, k:k + 1] * ((V - h) @ M.T + H)
            if n == 'head':
                self.eyeL = M @ (V3(b['eye']) - h) + H
                self.eyeR = M @ (V3(b['eye']) * V3((-1, 1, 1)) - h) + H
                self.eyer = b['eyer'] * sc
        lo = out[:, 2].min()
        out[:, 2] -= lo * np.clip(1 - out[:, 2] / .3, 0, 1)
        # ---- spread forearm weight over the twist bones
        names2 = list(names)
        for s in 'lr':
            a, e = J[f'lowerarm_{s}'], J[f'hand_{s}']
            t = np.clip((out - a) @ (e - a) / ((e - a) @ (e - a)), 0, 1)
            w = W[:, names.index(f'lowerarm_{s}')].copy()
            tw = [(np.clip((J[f'lowerarm_twist_0{q}_{s}'] - a) @ (e - a) / ((e - a) @ (e - a)), .05, .98), f'lowerarm_twist_0{q}_{s}') for q in (1, 2)]
            tw.sort()
            (t1, n1), (t2, n2) = tw
            w0 = np.clip(1 - t / t1, 0, 1)
            w2 = np.clip((t - t1) / max(1e-3, t2 - t1), 0, 1)
            w1 = np.clip(1 - w0 - w2, 0, 1)
            W[:, names.index(f'lowerarm_{s}')] = w * w0
            W = np.concatenate([W, (w * w1)[:, None], (w * w2)[:, None]], 1)
            names2 += [n1, n2]
        self.V, self.W, self.names = out, W, names2
        bpy.data.objects.remove(ob)
        bpy.data.objects.remove(ao)

    @staticmethod
    def _segs(P, a, b):
        t = np.clip((P - a) @ (b - a) / ((b - a) @ (b - a)), 0, 1)
        return np.linalg.norm(P - a - t[:, None] * (b - a), axis=1)

    @staticmethod
    def _seg(p, a, b):
        t = np.clip((p - a) @ (b - a) / ((b - a) @ (b - a)), 0, 1)
        return np.linalg.norm(p - a - t * (b - a))

    # ------------------------------------------------------------ helpers for tailoring
    def along(self, P, a, b):
        """0..1 position of points along the joint segment a -> b (unclamped)."""
        A, B = self.J[a], self.J[b]
        return (P - A) @ (B - A) / ((B - A) @ (B - A))

    def weight(self, *prefix):
        k = [i for i, n in enumerate(self.names) if n.startswith(prefix)]
        return self.W[:, k].sum(1)

    def object(self, name, faces=None, m='Skin'):
        """New mesh object with vertex groups from (a subset of) the body."""
        fs = self.F if faces is None else [self.F[i] for i in faces]
        used = sorted({i for f in fs for i in f})
        mp = {v: i for i, v in enumerate(used)}
        me = bpy.data.meshes.new(name)
        me.from_pydata(self.V[used].tolist(), [], [tuple(mp[i] for i in f) for f in fs])
        me.materials.append(mat(m))
        ob = bpy.data.objects.new(name, me)
        bpy.context.scene.collection.objects.link(ob)
        W = self.W[used]
        for k, n in enumerate(self.names):
            idx = np.nonzero(W[:, k] > .004)[0]
            g = ob.vertex_groups.new(name=n)
            for i in idx:
                g.add([int(i)], float(W[i, k]), 'REPLACE')
        return ob


# ------------------------------------------------------------------ garment operations (work on objects with vertex groups)
def coords(ob):
    a = np.empty(len(ob.data.vertices) * 3, np.float32)
    ob.data.vertices.foreach_get('co', a)
    return a.reshape(-1, 3).astype(np.float64)


def set_coords(ob, P):
    ob.data.vertices.foreach_set('co', P.astype(np.float32).ravel())
    ob.data.update()


def normals(ob):
    ob.data.update()
    a = np.empty(len(ob.data.vertices) * 3, np.float32)
    ob.data.vertices.foreach_get('normal', a)
    return a.reshape(-1, 3).astype(np.float64)


def lap(ob, P, it, k=.5, keep_boundary=True):
    e = np.empty(len(ob.data.edges) * 2, np.int32)
    ob.data.edges.foreach_get('vertices', e)
    e = e.reshape(-1, 2)
    n = len(P)
    deg = np.bincount(e.ravel(), minlength=n).astype(np.float64)
    bd = np.zeros(n, bool)
    if keep_boundary:
        cnt = {}
        for p in ob.data.polygons:
            for q in p.edge_keys:
                cnt[q] = cnt.get(q, 0) + 1
        for q, c in cnt.items():
            if c == 1:
                bd[list(q)] = True
    for _ in range(it):
        S = np.zeros_like(P)
        np.add.at(S, e[:, 0], P[e[:, 1]])
        np.add.at(S, e[:, 1], P[e[:, 0]])
        S /= np.maximum(deg, 1)[:, None]
        Q = P + (S - P) * k
        Q[bd] = P[bd]
        P = Q
    return P


def bisect(ob, co, no, clear=True):
    """Crisp cut; the side the normal points to is removed when clear."""
    bm = bmesh.new()
    bm.from_mesh(ob.data)
    bmesh.ops.bisect_plane(bm, geom=bm.verts[:] + bm.edges[:] + bm.faces[:], dist=1e-5, plane_co=Vector(co), plane_no=Vector(no), clear_outer=clear)
    bm.to_mesh(ob.data)
    bm.free()


def cut_limb(ob, groups, co, no):
    """Bisect only the faces that follow the given bones."""
    gi = {g.index for g in ob.vertex_groups if g.name in groups}
    bm = bmesh.new()
    bm.from_mesh(ob.data)
    dl = bm.verts.layers.deform.active
    w = {v: sum(x for g, x in v[dl].items() if g in gi) for v in bm.verts}
    fs = [f for f in bm.faces if sum(w[v] for v in f.verts) / len(f.verts) > .5]
    vs, es = {v for f in fs for v in f.verts}, {e for f in fs for e in f.edges}
    bmesh.ops.bisect_plane(bm, geom=list(vs) + list(es) + fs, dist=1e-5, plane_co=Vector(co), plane_no=Vector(no).normalized(), clear_outer=True)
    bm.to_mesh(ob.data)
    bm.free()


def drop_faces(ob, fn):
    bm = bmesh.new()
    bm.from_mesh(ob.data)
    kill = [f for f in bm.faces if fn(f.calc_center_median())]
    bmesh.ops.delete(bm, geom=kill, context='FACES')
    bm.to_mesh(ob.data)
    bm.free()


def subdivide(ob, lv=1):
    modify(ob, 'SUBSURF', levels=lv, render_levels=lv, boundary_smooth='PRESERVE_CORNERS')


def fold_noise(P, scale, seed, stretch=(1, 1, 1), sharp=1.6):
    """Cloth creases: ridged, warped, anisotropic noise in 0..1."""
    out = np.empty(len(P))
    s = Vector((seed * 3.1, seed * 1.7, seed * 5.3))
    for i, p in enumerate(P):
        q = Vector((p[0] * stretch[0], p[1] * stretch[1], p[2] * stretch[2])) * scale + s
        w = noise.noise(q * .6) * .9
        a = 1 - abs(noise.noise(q + Vector((w, w * .7, -w))))
        b = 1 - abs(noise.noise(q * 2.1 + Vector((-w, w, w * .5))))
        out[i] = (a ** (4 * sharp)) * .72 + (b ** (5 * sharp)) * .28
    return out


def shell(body, name, vmask, offset, m, smooth=10, sub=1, folds=0.0, fold_scale=9, stretch=(1, 1, 1), seed=0, amp_fn=None, relax=None, min_gap=.004):
    """Garment blank: the body faces whose vertices satisfy vmask, relaxed and pushed outwards."""
    keep = [i for i, f in enumerate(body.F) if all(vmask[j] for j in f)]
    ob = body.object(name, keep, m)
    P0 = coords(ob)
    P = lap(ob, P0, smooth, .5)
    set_coords(ob, P)
    N = normals(ob)
    off = offset(P) if callable(offset) else offset
    P = P + N * (off[:, None] if isinstance(off, np.ndarray) else off)
    # never sink below the skin
    set_coords(ob, P0)
    N0 = normals(ob)
    gap = ((P - P0) * N0).sum(1)
    P += N0 * np.clip(min_gap - gap, 0, None)[:, None]
    if relax:
        P = relax(P)
    P = lap(ob, P, 2, .4)
    set_coords(ob, P)
    if sub:
        subdivide(ob, sub)
    if folds:
        P = coords(ob)
        N = normals(ob)
        d = (fold_noise(P, fold_scale, seed, stretch) - .22) * folds
        if amp_fn is not None:
            d *= amp_fn(P)
        set_coords(ob, P + N * d[:, None])
    return ob


def hem(ob, t=.004, inward=True):
    """Give cloth thickness so edges read as real hems."""
    modify(ob, 'SOLIDIFY', thickness=t, offset=-1 if inward else 1, use_rim=True)
    return ob


def rigid(M, bone, bevel=True):
    """Turn a tclib Model into one object fully weighted to a bone."""
    ob = finish(M, ao=False)
    g = ob.vertex_groups.new(name=bone)
    g.add(list(range(len(ob.data.vertices))), 1.0, 'REPLACE')
    return ob


def copy_weights(ob, body, k=6, bones=None):
    """Weights for free-form cloth pieces from the nearest body vertices."""
    from mathutils.kdtree import KDTree
    kd = KDTree(len(body.V))
    for i, p in enumerate(body.V):
        kd.insert(p, i)
    kd.balance()
    P = coords(ob)
    acc = {}
    for i, p in enumerate(P):
        r = kd.find_n(p, k)
        w = np.array([1 / (d + .01) ** 2 for _, _, d in r])
        w /= w.sum()
        row = (body.W[[j for _, j, _ in r]] * w[:, None]).sum(0)
        if bones:
            row = np.array([v if body.names[q].startswith(bones) else 0 for q, v in enumerate(row)])
            if row.sum() < 1e-5:
                row[body.names.index(bones[0])] = 1
        row /= row.sum()
        for q in np.nonzero(row > .01)[0]:
            acc.setdefault(q, []).append((i, row[q]))
    for q, L in acc.items():
        g = ob.vertex_groups.get(body.names[q]) or ob.vertex_groups.new(name=body.names[q])
        for i, w in L:
            g.add([i], float(w), 'REPLACE')
    return ob


def raw_object(name, v, f, m):
    me = bpy.data.meshes.new(name)
    me.from_pydata([tuple(p) for p in v], [], f)
    me.materials.append(mat(m))
    ob = bpy.data.objects.new(name, me)
    bpy.context.scene.collection.objects.link(ob)
    return ob


# ------------------------------------------------------------------ assembly + export
def assemble(parts, name, ao=True):
    """Join, UV, vertex colours (R ambient occlusion, G flush mask, B brow/variation)."""
    rnd = random.Random(len(name) + len(parts))
    col = []
    for ob in parts:
        me = ob.data
        me.polygons.foreach_set('use_smooth', [True] * len(me.polygons))
        try:
            me.set_sharp_from_angle(angle=math.radians(58))
        except AttributeError:
            pass
        if not me.uv_layers:
            box_uv(me, 4.5 if name.startswith('SK_FP') else 2.4)   # finer weave and leather grain
        n = len(me.vertices)
        for an in ('flush', 'brow'):
            if an not in me.attributes:
                a = me.attributes.new(an, 'FLOAT', 'POINT')
                a.data.foreach_set('value', [0.0 if an == 'flush' else rnd.random()] * n)
        while len(me.color_attributes):
            me.color_attributes.remove(me.color_attributes[0])
    keep = parts[0]
    with bpy.context.temp_override(active_object=keep, object=keep, selected_objects=parts, selected_editable_objects=parts):
        bpy.ops.object.join()
    keep.name = keep.data.name = name
    modify(keep, 'TRIANGULATE')
    me = keep.data
    fl, br = np.empty(len(me.vertices), np.float32), np.empty(len(me.vertices), np.float32)
    me.attributes['flush'].data.foreach_get('value', fl)
    me.attributes['brow'].data.foreach_get('value', br)
    bake_masks(keep, br, 16 if ao else 0, .22, None)
    ca = me.color_attributes['Col']
    a = np.empty(len(me.loops) * 4, np.float32)
    ca.data.foreach_get('color_srgb', a)
    a = a.reshape(-1, 4)
    vi = np.empty(len(me.loops), np.int32)
    me.loops.foreach_get('vertex_index', vi)
    a[:, 1] = fl[vi]
    ca.data.foreach_set('color_srgb', a.ravel())
    return keep


def export_tcsk(ob, path):
    me = ob.data
    me.calc_loop_triangles()
    nv, nt = len(me.vertices), len(me.loop_triangles)
    P = coords(ob)
    P = np.stack([P[:, 0], -P[:, 1], P[:, 2]], 1) * 100
    names = [g.name for g in ob.vertex_groups]
    WI, WW = np.zeros((nv, 4), np.uint16), np.zeros((nv, 4), np.float32)
    for v in me.vertices:
        g = sorted(((x.weight, x.group) for x in v.groups), reverse=True)[:4]
        s = sum(w for w, _ in g) or 1
        for k, (w, i) in enumerate(g):
            WI[v.index, k], WW[v.index, k] = i, w / s
    vi = np.empty(nt * 3, np.int32)
    me.loop_triangles.foreach_get('vertices', vi)
    li = np.empty(nt * 3, np.int32)
    me.loop_triangles.foreach_get('loops', li)
    mi = np.empty(nt, np.int32)
    me.loop_triangles.foreach_get('material_index', mi)
    ln = np.empty(len(me.loops) * 3, np.float32)
    me.corner_normals.foreach_get('vector', ln)
    ln = ln.reshape(-1, 3)
    uv = np.empty(len(me.loops) * 2, np.float32)
    me.uv_layers[0].data.foreach_get('uv', uv)
    uv = uv.reshape(-1, 2)
    c = np.empty(len(me.loops) * 4, np.float32)
    me.color_attributes['Col'].data.foreach_get('color_srgb', c)
    c = c.reshape(-1, 4)
    N = ln[li] * np.array([1, -1, 1], np.float32)
    # mirrored space flips winding: keep Unreal's convention (v1-v2)x(v0-v2) facing the normal
    T = vi.reshape(-1, 3)
    o = np.arange(nt * 3).reshape(-1, 3)
    g = np.cross(P[T[:, 1]] - P[T[:, 2]], P[T[:, 0]] - P[T[:, 2]])
    bad = (g * N.reshape(-1, 3, 3).mean(1)).sum(1) < 0
    if bad.mean() > .5:
        o = o[:, [0, 2, 1]]
    o = o.ravel()
    slots = [m.name for m in me.materials]
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, 'wb') as f:
        f.write(struct.pack('<4i', nv, nt, len(slots), len(names)))
        for n in names + slots:
            b = n.encode()
            f.write(struct.pack('<i', len(b)) + b)
        f.write(P.astype('<f4').tobytes())
        f.write(WI.astype('<u2').tobytes())
        f.write(WW.astype('<f4').tobytes())
        f.write(vi[o].astype('<u4').tobytes())
        f.write(mi.astype(np.uint8).tobytes())
        f.write(N[o].astype('<f4').tobytes())
        u = uv[li][o].copy()
        u[:, 1] = 1 - u[:, 1]
        f.write(u.astype('<f4').tobytes())
        f.write((np.clip(c[li][o], 0, 1) * 255 + .5).astype(np.uint8).tobytes())
    return nv, nt, slots
