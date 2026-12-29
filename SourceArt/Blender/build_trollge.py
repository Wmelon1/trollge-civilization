"""Sculpts the four Trollge phases from the reference drawings.
Heads: volumes inflated from the traced silhouettes (OpenVDB), with carved wrinkles, a real mouth cavity and raised teeth.
Bodies: ink strokes traced from the drawings and swept in 3D. Run: blender -b --python build_trollge.py -- [p1 p2 p3 p4] [--preview]
"""
import sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from tclib import *
import openvdb

TEX = os.path.join(ROOT, 'Textures', 'Trollge')
ATLAS = {'p1': ('p1', 0, 0, 1), 'p2': ('p2', 0, 0, 1), 'p3': ('p3', 0, 0, 1), 'p4a': ('p4', 0, 0, .5), 'p4b': ('p4', .5, 0, .5), 'p4c': ('p4', 0, .5, .5)}


def blur(a, s):
    r = int(max(1, round(s * 3)))
    k = np.exp(-.5 * (np.arange(-r, r + 1) / s) ** 2)
    k /= k.sum()
    p = np.pad(a, ((r, r), (0, 0)), mode='edge')
    a = sum(k[i] * p[i:i + a.shape[0]] for i in range(2 * r + 1))
    p = np.pad(a, ((0, 0), (r, r)), mode='edge')
    return sum(k[i] * p[:, i:i + a.shape[1]] for i in range(2 * r + 1)).astype(np.float32)


def bil(a, y, x):
    y = np.clip(y, 0, a.shape[0] - 1.001)
    x = np.clip(x, 0, a.shape[1] - 1.001)
    y0, x0 = y.astype(np.int32), x.astype(np.int32)
    fy, fx = y - y0, x - x0
    return a[y0, x0] * (1 - fy) * (1 - fx) + a[y0 + 1, x0] * fy * (1 - fx) + a[y0, x0 + 1] * (1 - fy) * fx + a[y0 + 1, x0 + 1] * fy * fx


def poly(shape, pts):
    Y, X = np.mgrid[0:shape[0], 0:shape[1]].astype(np.float32)
    ins = np.zeros(shape, bool)
    n = len(pts)
    for i in range(n):
        (x1, y1), (x2, y2) = pts[i], pts[(i + 1) % n]
        if y1 == y2:
            continue
        c = ((y1 > Y) != (y2 > Y)) & (X < (x2 - x1) * (Y - y1) / (y2 - y1) + x1)
        ins ^= c
    return ins


def edt_small(mask, cap=40):
    """Capped distance (chamfer) - enough for rounding teeth."""
    d = np.where(mask, np.float32(cap), np.float32(0))
    for _ in range(cap):
        p = np.pad(d, 1, mode='constant')
        n = np.minimum.reduce([p[:-2, 1:-1] + 1, p[2:, 1:-1] + 1, p[1:-1, :-2] + 1, p[1:-1, 2:] + 1, p[:-2, :-2] + 1.414, p[:-2, 2:] + 1.414, p[2:, :-2] + 1.414, p[2:, 2:] + 1.414])
        n = np.where(mask, np.minimum(d, n), 0)
        if np.array_equal(n, d):
            break
        d = n
    return d


def prof(t):
    t = np.clip(t, 0, 1)
    return np.sqrt(np.clip(1 - (1 - t) ** 2, 0, 1))


# (tile offset, tile scale, box origin) of the zoomed reference sheet the feature points were read from
TILE = {'p1': (0, 0, 760 / 410, 330, 135), 'p2': (775, 0, 760 / 365, 190, 185), 'p3': (0, 775, 760 / 370, 205, 0)}


# Owner rule: the WHOLE HEAD is almost flat, a thin slab with the face drawn on the front. Features are linework with a whisper of relief.
FLAT_FORM, FLAT_LINE = .10, .42


def sculpt_head(key, s, R, front, back, vox, relief_fn, tri_target, Rf=34):
    """Returns a head mesh object centred on its silhouette, face towards +X.
    Front and back are flat planes `front` + `back` metres apart with softly rounded edges (Rf / R source px)."""
    z = np.load(os.path.join(TEX, key + '.npz'))
    face, raw, sd, G, box = z['face'], z['raw'], z['sd'], float(z['scale']), z['box']
    H, W = sd.shape
    ys, xs = np.nonzero(sd > 0)
    cx, cy = (xs.min() + xs.max()) / 2, (ys.min() + ys.max()) / 2
    px = s / G                                        # metres per map pixel
    relief = relief_fn(face, raw, sd, box, G)          # metres, + = towards viewer
    pad = 6
    ny = int((xs.max() - xs.min()) * px / vox) + 2 * pad
    nz = int((ys.max() - ys.min()) * px / vox) + 2 * pad
    fmax = front + max(.02, float(relief.max())) + .03
    nx0, nx1 = int((back + .03) / vox) + pad, int(fmax / vox) + pad
    yy = (np.arange(ny) - ny / 2 + .5) * vox
    zz = (np.arange(nz) - nz / 2 + .5) * vox
    mx = yy[:, None] / px + cx
    my = cy - zz[None, :] / px
    mx, my = np.broadcast_to(mx, (ny, nz)), np.broadcast_to(my, (ny, nz))
    d = bil(sd, my, mx) / G                            # source px
    rel = bil(relief, my, mx)
    rim = np.clip(d / 14, 0, 1)
    rel = rel * rim * rim * (3 - 2 * rim)
    e = np.maximum(R - d, 0) / R
    ef = np.maximum(Rf - d, 0) / Rf
    arr = np.empty((nx0 + nx1, ny, nz), np.float32)
    for i in range(nx0 + nx1):
        x = (i - nx0) * vox
        if x >= 0:
            t = min(1, x / (front * .55))
            t = t * t * (3 - 2 * t)
            xx = np.maximum(x - rel * t, 0) / front
            ee = ef
        else:
            xx = np.full((ny, nz), -x / back, np.float32)
            ee = e
        arr[i] = (np.sqrt(ee * ee + xx * xx) - 1) * min(front, Rf * s)
    grid = openvdb.FloatGrid(1.0)
    grid.copyFromArray(arr)
    P, T, Q = grid.convertToPolygons(0.0, 0.0)
    P = np.asarray(P, np.float32)
    co = np.stack([(P[:, 0] - nx0) * vox, (P[:, 1] - ny / 2 + .5) * vox, (P[:, 2] - nz / 2 + .5) * vox], 1)
    me = bpy.data.meshes.new(key)
    me.from_pydata(co.tolist(), [], [tuple(int(a) for a in q) for q in Q] + [tuple(int(a) for a in t) for t in T])
    ob = bpy.data.objects.new(key, me)
    bpy.context.scene.collection.objects.link(ob)
    # smooth voxel stepping, keep only the main shell, orient outwards
    bm = bmesh.new()
    bm.from_mesh(me)
    seen, best = set(), []
    for f in bm.faces:
        if f.index in seen:
            continue
        st, isl = [f], []
        seen.add(f.index)
        while st:
            g = st.pop()
            isl.append(g)
            for ed in g.edges:
                for h2 in ed.link_faces:
                    if h2.index not in seen:
                        seen.add(h2.index)
                        st.append(h2)
        if len(isl) > len(best):
            best = isl
    keep = set(f.index for f in best)
    bmesh.ops.delete(bm, geom=[f for f in bm.faces if f.index not in keep], context='FACES')
    for _ in range(3):
        bmesh.ops.smooth_vert(bm, verts=bm.verts, factor=.5, use_axis_x=True, use_axis_y=True, use_axis_z=True)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    if bm.calc_volume(signed=True) < 0:
        bmesh.ops.reverse_faces(bm, faces=bm.faces)
    bm.to_mesh(me)
    bm.free()
    n = tris(ob)
    if n > tri_target:
        modify(ob, 'DECIMATE', ratio=tri_target / n)
    me = ob.data
    # UVs: planar from the front; the back reuses the rim colours so skin tones wrap around the skull
    c = np.empty(len(me.vertices) * 3, np.float32)
    me.vertices.foreach_get('co', c)
    c = c.reshape(-1, 3)
    u2 = c[:, 1] / px + cx
    v2 = cy - c[:, 2] / px
    t = np.clip((.35 * front - c[:, 0]) / (.7 * front), 0, 1)
    bk = me.attributes.new('backf', 'FLOAT', 'POINT')
    bk.data.foreach_set('value', t * t * (3 - 2 * t))
    _, ox, oy, sc = ATLAS[key]
    U = ox + np.clip((u2 + .5) / W, .002, .998) * sc
    V = 1 - (oy + np.clip((v2 + .5) / H, .002, .998) * sc)
    vi = np.empty(len(me.loops), np.int32)
    me.loops.foreach_get('vertex_index', vi)
    uv = me.uv_layers.new(name='UVMap')
    uv.data.foreach_set('uv', np.stack([U[vi], V[vi]], 1).ravel())
    me.materials.append(face_mat(ATLAS[key][0]))
    me.polygons.foreach_set('use_smooth', [True] * len(me.polygons))
    return ob


def face_mat(k):
    n = 'TrollFace_' + k
    if n in _face:
        return _face[n]
    m = bpy.data.materials.new(n)
    m.use_nodes = True
    nt = m.node_tree
    b = next(x for x in nt.nodes if x.type == 'BSDF_PRINCIPLED')
    t = nt.nodes.new('ShaderNodeTexImage')
    t.image = bpy.data.images.load(os.path.join(TEX, f'T_TrollFace_{k}.png'))
    t.image.colorspace_settings.name = 'Non-Color'
    mx = nt.nodes.new('ShaderNodeMapRange')
    mx.inputs['To Min'].default_value, mx.inputs['To Max'].default_value = .006, .86
    r = nt.nodes.new('ShaderNodeMapRange')
    r.inputs['To Min'].default_value, r.inputs['To Max'].default_value = .30, .62
    sep = nt.nodes.new('ShaderNodeSeparateColor')
    at = nt.nodes.new('ShaderNodeAttribute')
    at.attribute_name = 'backf'
    lp = nt.nodes.new('ShaderNodeMix')
    lp.data_type = 'FLOAT'
    nt.links.new(t.outputs[0], sep.inputs[0])
    nt.links.new(at.outputs['Fac'], lp.inputs[0])
    nt.links.new(sep.outputs[0], lp.inputs[2])
    nt.links.new(sep.outputs[1], lp.inputs[3])
    nt.links.new(lp.outputs[0], mx.inputs['Value'])
    nt.links.new(lp.outputs[0], r.inputs['Value'])
    nt.links.new(mx.outputs[0], b.inputs['Base Color'])
    nt.links.new(r.outputs[0], b.inputs['Roughness'])
    _face[n] = m
    return m


_face = {}


def make_atlases():
    """Square 2K masks: white = skin, black = ink. Phase 4 packs its three heads into one sheet."""
    def load(k):
        im = bpy.data.images.load(os.path.join(TEX, f'T_face_{k}_src.png'))
        im.colorspace_settings.name = 'Non-Color'
        a = np.array(im.pixels[:], np.float32).reshape(im.size[1], im.size[0], im.channels)[::-1, :, 0]
        bpy.data.images.remove(im)
        return a

    def fit(a, n):
        y, x = np.meshgrid((np.arange(n) + .5) / n * a.shape[0] - .5, (np.arange(n) + .5) / n * a.shape[1] - .5, indexing='ij')
        return bil(a, y, x)
    def back(k):
        """Clean skin tone for the rim and the back of the skull."""
        z = np.load(os.path.join(TEX, k + '.npz'))
        G, d = float(z['scale']), z['sd'] / float(z['scale'])
        if k == 'p1':
            return np.ones_like(d)
        if k.startswith('p4'):
            return np.zeros_like(d)
        if k == 'p2':                                   # split along the shadow line of the drawing, with a brushed edge
            (x0, y0), (x1, y1) = pts_map('p2', [(1160, 35), (1212, 600)], z['box'], G)
            Y, X = np.mgrid[0:d.shape[0], 0:d.shape[1]].astype(np.float32)
            L = math.hypot(x1 - x0, y1 - y0)
            side = ((X - x0) * (y1 - y0) - (Y - y0) * (x1 - x0)) / L
            along = ((X - x0) * (x1 - x0) + (Y - y0) * (y1 - y0)) / L
            side += (np.sin(along * .11) * 5 + np.sin(along * .31 + 1) * 4 + np.sin(along * .73 + 2) * 2.5) * G * .6
            return np.clip(.5 - side / (3 * G), 0, 1)
        ring = ((d > 4) & (d < 26)).astype(np.float32)
        f = blur(ring * blur(z['face'], 5 * G), 26 * G) / (blur(ring, 26 * G) + 1e-5)
        t = np.clip((f - .42) / .16, 0, 1)
        return t * t * (3 - 2 * t)

    def pair(k, n):
        z = np.load(os.path.join(TEX, k + '.npz'))
        t = {'p1': 15.5, 'p2': 8.0, 'p3': 8.5}.get(k, 3.0)
        rim = fit(np.clip((t - z['sd'] / float(z['scale'])) / 2 + .5, 0, 1).astype(np.float32), n)
        tone = fit(back(k).astype(np.float32), n)
        return np.stack([fit(load(k), n) * (1 - rim) + tone * rim, tone], -1)
    out = {k: pair(k, 2048) for k in ('p1', 'p2', 'p3')}
    p4 = np.zeros((2048, 2048, 2), np.float32)
    p4[:1024, :1024], p4[:1024, 1024:], p4[1024:, :1024] = pair('p4a', 1024), pair('p4b', 1024), pair('p4c', 1024)
    out['p4'] = p4
    for k, a in out.items():
        im = bpy.data.images.new('x', 2048, 2048)
        im.colorspace_settings.name = 'Non-Color'
        px = np.ones((2048, 2048, 4), np.float32)
        px[..., :2] = a[::-1]
        px[..., 2] = 0
        im.pixels.foreach_set(px.ravel())
        im.filepath_raw, im.file_format = os.path.join(TEX, f'T_TrollFace_{k}.png'), 'PNG'
        im.save()
        bpy.data.images.remove(im)


def pts_map(key, pts, box, G):
    tx, ty, sc, bx, by = TILE[key]
    return [(((x - tx) / sc + bx - box[0]) * G, ((y - ty) / sc + by - box[1]) * G) for x, y in pts]


def bumps(key, shape, box, G, items):
    Y, X = np.mgrid[0:shape[0], 0:shape[1]].astype(np.float32)
    out = np.zeros(shape, np.float32)
    sc = TILE[key][2]
    for x, y, rx, ry, h in items:
        (mx, my), = pts_map(key, [(x, y)], box, G)
        out += h * np.exp(-.5 * (((X - mx) / (rx / sc * G)) ** 2 + ((Y - my) / (ry / sc * G)) ** 2))
    return out


def relief_p1(face, raw, sd, box, G):
    ink = 1 - face
    r = bumps('p1', sd.shape, box, G, [(95, 205, 50, 60, .055), (660, 235, 50, 75, .075), (215, 105, 75, 32, .035), (450, 100, 90, 34, .045), (330, 262, 62, 38, .085),
                                       (300, 215, 26, 60, .035), (190, 535, 120, 45, .06), (470, 500, 120, 40, .03), (210, 215, 45, 26, .022), (450, 200, 60, 26, .022), (400, 50, 200, 30, .025)])
    mouth = poly(sd.shape, pts_map('p1', [(128, 238), (150, 288), (205, 318), (290, 332), (400, 322), (505, 292), (600, 232), (645, 262), (612, 300), (562, 388), (482, 440), (390, 466), (280, 472), (180, 458), (128, 432), (104, 360), (108, 290)], box, G))
    mm = blur(mouth.astype(np.float32), 2.2 * G)
    lip = blur(mouth.astype(np.float32), 7 * G) - mm
    teeth = edt_small(mouth & (face > .5), 26)
    r += np.clip(lip, 0, 1) * .085 - .075 * mm
    r += mm * .092 * prof(blur(teeth, 1.2) / (11 * G)) * (teeth > 0)
    return blur(r * FLAT_FORM - FLAT_LINE * .016 * blur(ink * (1 - mm), .7 * G), .8 * G)


def relief_p2(face, raw, sd, box, G):
    ink = 1 - face
    r = bumps('p2', sd.shape, box, G, [(850, 420, 42, 60, .06), (1290, 260, 80, 110, .035), (985, 210, 90, 40, .035), (1045, 330, 45, 60, .075), (1150, 250, 40, 40, .02), (1080, 655, 90, 45, .06), (1210, 150, 90, 60, .03)])
    mouth = poly(sd.shape, pts_map('p2', [(900, 480), (950, 452), (1010, 468), (1100, 425), (1190, 425), (1222, 500), (1210, 560), (1130, 592), (1040, 604), (985, 592), (940, 540)], box, G))
    mm = blur(mouth.astype(np.float32), 2.4 * G)
    teeth = edt_small(mouth & (face > .5), 22)
    r += np.clip(blur(mouth.astype(np.float32), 7 * G) - mm, 0, 1) * .07 - .085 * mm + mm * .10 * prof(blur(teeth, 1.2) / (8 * G)) * (teeth > 0)
    skin = blur(face, 9 * G)
    line = .014 * blur(ink, .8 * G) * np.clip(skin * 2.2, 0, 1) * (1 - mm)
    # the shadowed half keeps a sunken eye and cheekbone so light still finds a face in it
    r += bumps('p2', sd.shape, box, G, [(1140, 250, 34, 30, -.05), (1185, 205, 60, 22, .035), (1290, 420, 60, 80, .03)])
    return blur(r * FLAT_FORM - FLAT_LINE * line, .8 * G)


def relief_p3(face, raw, sd, box, G):
    ink = 1 - face
    big = blur(ink, 10 * G)
    maw = np.clip((big - .62) / .25, 0, 1) * np.clip((sd / G - 15) / 24, 0, 1)
    maw = maw * maw * (3 - 2 * maw)
    maw = blur(maw, 3 * G)
    r = bumps('p3', sd.shape, box, G, [(110, 880, 60, 50, .05), (300, 985, 70, 90, .035), (200, 1110, 60, 80, .03), (290, 1100, 36, 36, .05), (380, 900, 90, 50, .025)])
    edge = np.clip(blur(maw, 8 * G) - maw, 0, 1)
    r += edge * .10 - maw * .30
    line = .015 * blur(ink, .7 * G) * (1 - np.clip(big * 1.6, 0, 1))
    return blur(r * FLAT_FORM - FLAT_LINE * line, .9 * G)


def relief_p4(scale):
    def fn(face, raw, sd, box, G):
        w = blur(face, .8 * G)
        Y, X = np.mgrid[0:sd.shape[0], 0:sd.shape[1]].astype(np.float32)
        lump = np.sin(X / G / 17 + 1.3) * np.sin(Y / G / 21 + .4) * .05 + np.sin(X / G / 8 + Y / G / 11) * .018
        return (w * .20 + lump * .8) * scale * FLAT_FORM
    return fn


def outline_of(ob, t, tri_target):
    """Inverted hull: a black shell seen only from inside, i.e. a true ink contour from every angle."""
    d = ob.copy()
    d.data = ob.data.copy()
    bpy.context.scene.collection.objects.link(d)
    n = tris(d)
    if n > tri_target:
        modify(d, 'DECIMATE', ratio=tri_target / n)
    me = d.data
    me.update()
    for v, nn in [(v, v.normal.copy()) for v in me.vertices]:
        v.co += nn * t
    me.flip_normals()
    me.materials.clear()
    me.materials.append(mat('Outline'))
    return d


def place(ob, loc, rot=(0, 0, 0)):
    ob.data.transform(Matrix.LocRotScale(Vector(loc), Euler([math.radians(a) for a in rot]), None))
    return ob


def stroke(M, pts, r, seed=0, wob=.07, steps=7, n=16):
    """One ink stroke: Catmull-Rom swept tube with hand-drawn thickness wobble."""
    N = len(pts)
    rr = list(r) if isinstance(r, (list, tuple)) else [r] * N
    f = lambda t: (rr[min(int(t * (N - 1)), N - 2)] * (1 - (t * (N - 1)) % 1) + rr[min(int(t * (N - 1)) + 1, N - 1)] * ((t * (N - 1)) % 1) if t < 1 else rr[-1]) * (1 + wob * noise.noise(Vector((t * N * 1.3, seed * 5.1, 0))) * 2)
    P = [Vector(p) for p in pts]
    Q = []
    for i in range(N - 1):
        p0, p1, p2, p3 = P[max(i - 1, 0)], P[i], P[i + 1], P[min(i + 2, N - 1)]
        for k in range(steps):
            t = k / steps
            Q.append(.5 * ((2 * p1) + (p2 - p0) * t + (2 * p0 - 5 * p1 + 4 * p2 - p3) * t * t + (3 * p1 - p0 - 3 * p2 + p3) * t ** 3))
    Q.append(P[-1])
    return M.tube(Q, f, 'Ink', n=n)


def merge(M, heads, name):
    for ob in M.parts:
        _s = ob.data
        _s.polygons.foreach_set('use_smooth', [True] * len(_s.polygons))
        box_uv(_s)
    objs = M.parts + heads
    keep = objs[0]
    with bpy.context.temp_override(active_object=keep, object=keep, selected_objects=objs, selected_editable_objects=objs):
        bpy.ops.object.join()
    keep.name = keep.data.name = name
    lo = min(v.co.z for v in keep.data.vertices)
    keep.data.transform(Matrix.Translation((0, 0, -lo)))
    at = keep.data.attributes.get('backf')
    f = np.zeros(len(keep.data.vertices), np.float32)
    if at:
        at.data.foreach_get('value', f)
    bake_masks(keep, f, 10, .5)
    return keep


def build_p1():
    s = 2.1 / 802
    g = lambda x, y, f=0: (f, (x - 505) * s, (950 - y) * s)
    M = Model('SM_Trollge_P1')
    stroke(M, [g(505, 436, -.02), g(504, 455, -.02), g(503, 474, -.02), g(502, 500, -.02), g(502, 560, -.02), g(504, 640, -.01), g(505, 700), g(505, 757)], [10 * s, 14 * s, 18 * s, 19 * s, 16 * s, 15 * s, 14.5 * s, 14 * s], 1)
    stroke(M, [g(494, 484, -.02), g(465, 522, 0), g(441, 580, .03), g(415, 642, .05), g(392, 700, .07), g(380, 745, .08)], 9.6 * s, 2)
    stroke(M, [g(514, 484, -.02), g(541, 526, -.02), g(561, 585, -.02), g(577, 645, 0), g(589, 690, .02), g(590, 718, .03)], 9.6 * s, 3)
    stroke(M, [g(503, 748), g(496, 800, .02), g(486, 850, .05), g(480, 890, .06), g(478, 924, .06), g(466, 934, .12), g(452, 937, .20)], 9.4 * s, 4)
    stroke(M, [g(508, 738), g(528, 780, -.02), g(545, 840, -.05), g(560, 890, -.07), g(567, 932, -.08), g(560, 941, 0), g(548, 942, .08)], 9.4 * s, 5)
    h = sculpt_head('p1', s, 13, .036, .040, .0036, relief_p1, 60000, 12)
    place(h, (-.015, (534 - 505) * s, (950 - 305) * s), (0, 2, 0))
    return merge(M, [h, outline_of(h, .013, 16000)], 'SM_Trollge_P1')


def build_p2():
    s = 2.2 / 770
    g = lambda x, y, lat=0: (-(x - 545) * s, lat, (965 - y) * s)
    M = Model('SM_Trollge_P2')
    stroke(M, [g(352, 398), g(392, 388), g(430, 396), g(456, 416), g(481, 447), g(505, 495), g(531, 562), g(556, 642), g(573, 715), g(578, 770), g(579, 815)], [11 * s, 11 * s, 11 * s, 11 * s, 11.5 * s, 12 * s, 11.5 * s, 11 * s, 11 * s, 11.5 * s, 11 * s], 1)
    stroke(M, [g(500, 486), g(507, 478, .10), g(505, 500, .19), g(495, 565, .22), g(480, 652, .22), g(466, 742, .20), g(460, 822, .18)], 10 * s, 2)
    stroke(M, [g(496, 478), g(480, 462, -.10), g(462, 474, -.19), g(446, 535, -.23), g(428, 625, -.23), g(411, 720, -.21), g(397, 795, -.20)], 10 * s, 3)
    stroke(M, [g(578, 790), g(546, 820, .08), g(513, 860, .12), g(503, 905, .13), g(506, 943, .13), g(490, 957, .13), g(437, 952, .14)], 10 * s, 4)
    stroke(M, [g(579, 800), g(600, 846, -.07), g(631, 881, -.11), g(660, 908, -.13), g(655, 920, -.13), g(600, 931, -.14)], 10 * s, 5)
    h = sculpt_head('p2', s, 12, .036, .040, .0036, relief_p2, 60000, 11)
    place(h, (-(350 - 545) * s, 0, (965 - 372) * s), (0, 8, 0))
    return merge(M, [h, outline_of(h, .012, 16000)], 'SM_Trollge_P2')


def build_p3():
    s = .0029
    g = lambda x, y, lat=0: ((x - 118) * s, lat, (646 - y) * s)
    M = Model('SM_Trollge_P3')
    stroke(M, [g(384, 104), g(345, 58), g(300, 29), g(255, 24), g(230, 45), g(200, 90), g(170, 147), g(140, 216), g(116, 300), g(100, 380), g(95, 440), g(95, 490)], 11 * s, 1)
    stroke(M, [g(172, 140), g(166, 128, .10), g(170, 150, .19), g(180, 225, .22), g(192, 312, .22), g(203, 402, .20), g(208, 495, .19)], 10 * s, 2)
    stroke(M, [g(178, 130), g(196, 116, -.10), g(212, 135, -.19), g(228, 215, -.23), g(243, 315, -.23), g(257, 400, -.21), g(268, 466, -.20)], 10 * s, 3)
    stroke(M, [g(95, 472), g(126, 496, .08), g(153, 531, .12), g(165, 576, .13), g(163, 624, .13), g(180, 640, .13), g(232, 634, .14)], 10 * s, 4)
    stroke(M, [g(95, 478), g(80, 521, -.07), g(51, 560, -.11), g(20, 592, -.13), g(26, 602, -.13), g(73, 611, -.14)], 10 * s, 5)
    h = sculpt_head('p3', s, 12, .036, .040, .0036, relief_p3, 60000, 11)
    place(h, ((352 - 118) * s, 0, (646 - 196) * s), (0, 14, 0))
    return merge(M, [h, outline_of(h, .012, 16000)], 'SM_Trollge_P3')


P4_C = [[(489, 415), (489, 455), (489, 500), (491, 540), (500, 560), (497, 580), (486, 602), (489, 628), (499, 648), (505, 672), (504, 700), (496, 726), (485, 752), (486, 772), (506, 790), (531, 815), (547, 845), (552, 872)],
        [(558, 854), (520, 862), (496, 888), (530, 908), (588, 931), (540, 943), (500, 952), (432, 957)], [(520, 950), (570, 951), (623, 951)], [(470, 524), (489, 534)]]
P4_L = [[(352, 498), (388, 512), (410, 540), (425, 580), (431, 630)], [(425, 588), (410, 602), (413, 626), (432, 643), (396, 666), (364, 690), (376, 722), (398, 745), (437, 747), (420, 768), (404, 800), (395, 845), (365, 870)],
        [(383, 826), (362, 860), (357, 902), (380, 919), (416, 920), (380, 926), (322, 940), (276, 945), (262, 918), (258, 850), (262, 770), (268, 692), (260, 671), (235, 668), (208, 684), (190, 716), (180, 746), (166, 722), (150, 714), (134, 720), (135, 748), (150, 776), (170, 792), (155, 820), (148, 850), (166, 871), (195, 887), (178, 920), (170, 953)],
        [(75, 938), (92, 951), (182, 945)]]
P4_R = [[(648, 498), (610, 512), (585, 545), (568, 590), (562, 612), (570, 640), (572, 667), (593, 669), (598, 704), (604, 750), (640, 761), (687, 765), (665, 800), (650, 838), (655, 868), (690, 876), (725, 871)],
        [(688, 885), (704, 860), (735, 816), (766, 789), (805, 788), (808, 700), (796, 630), (784, 572), (840, 569), (896, 571), (893, 612), (875, 670), (850, 715), (880, 746), (892, 790), (880, 832), (848, 880), (856, 902), (875, 916), (886, 937), (955, 938)]]


def build_p4():
    s = 6.4 / 720
    M = Model('SM_Trollge_P4')
    rnd = random.Random(4)

    def strokes(sets, rad, depth, seed, yaw=0, sc=1.0, zoff=0, base=0.0, top=None):
        cy, sy = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))
        for k, line in enumerate(sets):
            ph = seed * 1.7 + k * 2.1
            P = []
            for i, (x, y) in enumerate(line):
                Y, Z = (x - 490) * s * sc, max(rad * .8, (958 - y) * s * sc + zoff)
                low = min(1, Z / 1.0)
                X = base * min(1, Z / 2) + depth * (math.sin(i * .9 + ph) * .75 + math.sin(i * 2.3 + ph * 2) * .35) * (.35 + .65 * low)
                if top is not None and k == 0 and i < 4:            # neck: meet the head slab
                    X = top * (1 - i / 4) + X * i / 4
                P.append((X * cy - Y * sy, X * sy + Y * cy, Z))
            stroke(M, P, [rad * (.8 + .5 * rnd.random()) for _ in P], seed + k, .10, 6, 14)
    strokes(P4_C, .115, .30, 1, top=.10)
    strokes(P4_L, .105, .34, 5, top=.40)
    strokes(P4_R, .105, .34, 9, top=.40)
    # extra tangles give the scribble depth from every side
    strokes(P4_L[1:], .085, .42, 13, yaw=68, sc=.86)
    strokes(P4_R[1:], .085, .42, 17, yaw=74, sc=.80)
    strokes(P4_L[2:], .080, .40, 21, yaw=-62, sc=.78)
    strokes(P4_C[:2], .075, .50, 25, yaw=100, sc=.92)
    # the knot at the core
    for k in range(5):
        P = []
        for i in range(26):
            t = i / 25 * 2 * PI * (1.5 + .3 * k)
            r = .55 + .35 * math.sin(t * 1.7 + k)
            P.append((r * math.cos(t + k * 1.3), r * math.sin(t * 1.15 + k) * 1.25, 2.55 + .85 * math.sin(t * .83 + k * 2.2)))
        stroke(M, P, .065 + .012 * k, 40 + k, .12, 4, 12)
    Z = lambda y: (958 - y) * s
    a = place(sculpt_head('p4a', s, 11, .090, .100, .0095, relief_p4(.8), 44000, 10), (.10, 0, Z(345)), (0, 6, 0))
    b = place(sculpt_head('p4b', s, 11, .085, .095, .0095, relief_p4(.8), 34000, 10), (.42, (308 - 490) * s, Z(472)), (0, 8, -20))
    c = place(sculpt_head('p4c', s, 11, .085, .095, .0095, relief_p4(.8), 34000, 10), (.42, (696 - 490) * s, Z(472)), (0, 8, 20))
    return merge(M, [a, b, c], 'SM_Trollge_P4')


if __name__ == '__main__':
    argv = sys.argv[sys.argv.index('--') + 1:] if '--' in sys.argv else []
    want = [a for a in argv if a in ('p1', 'p2', 'p3', 'p4')] or ['p1', 'p2', 'p3', 'p4']
    shots = []
    for k in want:
        reset()
        _face.clear()
        if k == want[0]:
            make_atlases()
        ob = {'p1': build_p1, 'p2': build_p2, 'p3': build_p3, 'p4': build_p4}[k]()
        print('BUILT', ob.name, 'tris', tris(ob), 'dims', [round(d, 2) for d in ob.dimensions])
        export_fbx(ob, os.path.join(EXPORTS, 'Trollge', ob.name + '.fbx'))
        bpy.ops.wm.save_as_mainfile(filepath=os.path.join(os.path.dirname(os.path.abspath(__file__)), 'Library', ob.name + '.blend'), compress=True)
        if '--preview' in argv:
            for j, v in enumerate([(1, 0, .06), (1, -.9, .12), (.05, -1, .06), (-1, -.6, .2)]):
                p = os.path.join(RENDERS, 'tmp', f'{k}_{j}.png')
                shoot(p, ob, v, (560, 700), 1.08, 24)
                shots.append(p)
    if shots:
        contact(shots, os.path.join(RENDERS, 'trollge_sheet.png'), cols=8 if len(shots) > 8 else 4, size=380)
