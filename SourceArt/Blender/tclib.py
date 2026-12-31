"""Trollge Civilization modelling library for Blender 5.3 (headless).

Conventions: metres, +Z up, models FACE +X, +Y is the model's left. Unreal receives the same +X forward.
Every part is a real mesh built here; `finish()` merges parts, bevels, box-projects UVs at real-world scale
(1 UV unit = 1 m) and bakes masks into vertex colour: R = ambient occlusion, G = edge wear, B = part variation.
"""
import bpy, bmesh, math, os, sys, random
import numpy as np
from mathutils import Vector, Matrix, Euler, noise

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
EXPORTS = os.path.join(ROOT, 'Exports')
RENDERS = os.path.join(ROOT, 'Renders')
PI = math.pi

# ---------------------------------------------------------------- materials (preview colours; Unreal binds by name)
PALETTE = {
    'Concrete': (.42, .41, .39, 0, .85), 'ConcreteDark': (.22, .22, .22, 0, .85), 'Plaster': (.78, .77, .74, 0, .8), 'PlasterAccent': (.16, .33, .38, 0, .7),
    'Brick': (.32, .14, .10, 0, .85), 'Carpet': (.10, .13, .16, 0, .95), 'Tile': (.55, .56, .56, 0, .35), 'TileWhite': (.85, .86, .86, 0, .25), 'WoodFloor': (.42, .25, .13, 0, .5),
    'Ceiling': (.82, .82, .80, 0, .9), 'Wood': (.48, .30, .16, 0, .5), 'WoodDark': (.18, .10, .06, 0, .45), 'WoodPlanks': (.30, .22, .15, 0, .8), 'WoodWhite': (.80, .79, .76, 0, .45),
    'Metal': (.55, .56, .58, 1, .35), 'MetalDark': (.10, .105, .11, 1, .42), 'MetalRust': (.30, .13, .06, .6, .8), 'MetalPlate': (.32, .33, .34, 1, .45), 'Corrugated': (.45, .47, .48, .9, .45),
    'Chrome': (.8, .8, .82, 1, .12), 'Gunmetal': (.055, .06, .065, 1, .38), 'Brass': (.75, .52, .20, 1, .3), 'Copper': (.72, .36, .20, 1, .35), 'Gold': (.9, .62, .2, 1, .25),
    'PaintWhite': (.80, .80, .78, .1, .4), 'PaintBlack': (.02, .02, .022, .1, .45), 'PaintOlive': (.13, .145, .075, .1, .6), 'PaintTan': (.43, .35, .23, .1, .6), 'PaintGrey': (.28, .29, .30, .1, .5),
    'PaintRed': (.50, .035, .025, .1, .4), 'PaintYellow': (.75, .47, .03, .1, .4), 'PaintBlue': (.03, .12, .32, .1, .4), 'PaintGreen': (.05, .22, .08, .1, .45), 'PaintOrange': (.75, .20, .02, .1, .4),
    'PaintTeal': (.02, .26, .28, .1, .4), 'PaintNavy': (.02, .035, .08, .1, .45), 'Camo': (.17, .18, .10, 0, .75), 'Plastic': (.05, .05, .055, 0, .45), 'PlasticGrey': (.32, .33, .34, 0, .5),
    'PlasticWhite': (.82, .82, .80, 0, .4), 'PlasticBeige': (.58, .54, .44, 0, .5), 'PlasticRed': (.55, .03, .03, 0, .35), 'PlasticBlue': (.03, .16, .48, 0, .35), 'PlasticGreen': (.04, .32, .12, 0, .4),
    'Rope': (.50, .36, .19, 0, .95), 'RopeOrange': (.62, .15, .025, 0, .9), 'FabricTeal': (.04, .22, .24, 0, .95), 'Rubber': (.018, .018, .019, 0, .85), 'Leather': (.13, .065, .035, 0, .5), 'LeatherBlack': (.022, .02, .02, 0, .45), 'Fabric': (.22, .26, .32, 0, .95), 'FabricGrey': (.24, .24, .25, 0, .95),
    'FabricOlive': (.14, .15, .08, 0, .95), 'FabricTan': (.42, .35, .24, 0, .95), 'FabricRed': (.34, .05, .05, 0, .95), 'FabricWhite': (.80, .80, .78, 0, .95), 'Burlap': (.40, .32, .20, 0, .98), 'Denim': (.07, .12, .22, 0, .95),
    'Glass': (.55, .68, .70, 0, .05), 'GlassSight': (.6, .7, .7, 0, .03), 'GlassDark': (.02, .03, .035, 0, .06), 'GlassGreen': (.10, .60, .35, 0, .08), 'GlassBlue': (.12, .42, .75, 0, .08),
    'EmitWhite': (1, .95, .85, 0, .5, 4), 'EmitWarm': (1, .72, .38, 0, .5, 4), 'EmitRed': (1, .08, .04, 0, .5, 5), 'EmitGreen': (.10, 1, .30, 0, .5, 4), 'EmitBlue': (.12, .55, 1, 0, .5, 5), 'EmitCyan': (.1, .95, 1, 0, .5, 5),
    'EmitOrange': (1, .42, .06, 0, .5, 5), 'EmitPurple': (.62, .15, 1, 0, .5, 5), 'Screen': (.05, .45, .52, 0, .3, 2), 'ScreenMap': (.05, .35, .20, 0, .3, 2), 'ScreenCode': (.02, .30, .12, 0, .3, 2),
    'Bark': (.16, .11, .075, 0, .95), 'BarkDead': (.20, .18, .16, 0, .95), 'LeafPine': (.045, .10, .04, 0, .8), 'LeafGreen': (.10, .19, .045, 0, .75), 'LeafDry': (.30, .22, .07, 0, .85), 'LeafCrop': (.10, .30, .05, 0, .7),
    'Grass': (.14, .22, .055, 0, .85), 'GrassDry': (.38, .32, .14, 0, .9), 'Rock': (.30, .29, .27, 0, .9), 'RockMoss': (.20, .23, .13, 0, .95), 'Soil': (.12, .08, .05, 0, .98), 'Flower': (.85, .75, .18, 0, .7), 'FlowerWhite': (.88, .87, .85, 0, .7),
    'Food': (.65, .22, .08, 0, .6), 'FoodGreen': (.18, .42, .08, 0, .6), 'Paper': (.86, .85, .80, 0, .9), 'Cardboard': (.42, .29, .17, 0, .9), 'Hazard': (.75, .52, .03, 0, .5), 'Water': (.05, .16, .20, 0, .04),
    'Ink': (.006, .006, .007, 0, .28), 'TrollWhite': (.86, .86, .84, 0, .6), 'Outline': (0, 0, 0, 0, 1), 'Sign': (.7, .7, .7, 0, .5), 'SignGreen': (.02, .22, .10, 0, .4), 'Solar': (.012, .022, .07, .3, .12), 'Label': (.85, .80, .55, 0, .7), 'Bone': (.72, .66, .52, 0, .7),
}
_mats = {}


def mat(name):
    m = _mats.get(name)
    if m is not None:
        return m
    c = PALETTE.get(name, (.5, .5, .5, 0, .6))
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    b = next(n for n in m.node_tree.nodes if n.type == 'BSDF_PRINCIPLED')
    b.inputs['Base Color'].default_value = (*c[:3], 1)
    b.inputs['Metallic'].default_value = c[3]
    b.inputs['Roughness'].default_value = c[4]
    if len(c) > 5:
        b.inputs['Emission Color'].default_value = (*c[:3], 1)
        b.inputs['Emission Strength'].default_value = c[5]
    if name.startswith('Glass'):
        b.inputs['Alpha'].default_value = .35
        m.surface_render_method = 'BLENDED'
    m.diffuse_color = (*c[:3], 1)
    if name == 'Outline':
        m.use_backface_culling = True
        m.use_backface_culling_shadow = True
    _mats[name] = m
    return m


def reset():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    _mats.clear()
    bpy.context.scene.unit_settings.system = 'METRIC'


# ---------------------------------------------------------------- part builder
def _v(p):
    return Vector(p)


class Model:
    """Collects parts. Every primitive takes a material name and optional rot (degrees, XYZ), and returns its object."""

    def __init__(self, name):
        self.name = name
        self.parts = []
        self._xf = [Matrix.Identity(4)]
        self.sockets = {}
        self.cols = []

    def col(self, size, loc=(0, 0, 0), rot=(0, 0, 0)):
        """Add a simple collision box (model space)."""
        self.cols.append((size, loc, rot))

    # transform stack ------------------------------------------------
    def push(self, loc=(0, 0, 0), rot=(0, 0, 0), scale=1):
        s = (scale,) * 3 if isinstance(scale, (int, float)) else scale
        m = Matrix.LocRotScale(_v(loc), Euler([math.radians(a) for a in rot]), _v(s))
        self._xf.append(self._xf[-1] @ m)
        return self

    def pop(self):
        self._xf.pop()
        return self

    def __enter__(self):
        return self

    def __exit__(self, *a):
        self.pop()

    def at(self, loc=(0, 0, 0), rot=(0, 0, 0), scale=1):
        return self.push(loc, rot, scale)

    def socket(self, name, loc, rot=(0, 0, 0)):
        m = self._xf[-1] @ Matrix.LocRotScale(_v(loc), Euler([math.radians(a) for a in rot]), None)
        self.sockets[name] = m

    # core -----------------------------------------------------------
    def add(self, verts, faces, m, loc=(0, 0, 0), rot=(0, 0, 0), bevel=0, seg=2, smooth=False, flip=False, wear=1.0):
        me = bpy.data.meshes.new(self.name)
        me.from_pydata([tuple(v) for v in verts], [], [tuple(f) for f in faces])
        x = self._xf[-1] @ Matrix.LocRotScale(_v(loc), Euler([math.radians(a) for a in rot]), None)
        me.transform(x)
        if (x.determinant() < 0) != flip:
            me.flip_normals()
        me.materials.append(mat(m))
        ob = bpy.data.objects.new(f'{self.name}_{len(self.parts)}', me)
        bpy.context.scene.collection.objects.link(ob)
        ob['bevel'] = float(bevel)
        ob['seg'] = int(seg)
        ob['smooth'] = bool(smooth)
        ob['wear'] = float(wear)
        self.parts.append(ob)
        return ob

    def box(self, size, loc=(0, 0, 0), m='Metal', rot=(0, 0, 0), bevel=.006, seg=2, taper=None, shear=None, smooth=False):
        """Box centred at loc. taper=(tx,ty) scales the top face; shear=(sx,sy) offsets the top face."""
        x, y, z = [s / 2 for s in size]
        tx, ty = taper or (1, 1)
        sx, sy = shear or (0, 0)
        v = [(-x, -y, -z), (x, -y, -z), (x, y, -z), (-x, y, -z), (-x * tx + sx, -y * ty + sy, z), (x * tx + sx, -y * ty + sy, z), (x * tx + sx, y * ty + sy, z), (-x * tx + sx, y * ty + sy, z)]
        f = [(0, 3, 2, 1), (4, 5, 6, 7), (0, 1, 5, 4), (1, 2, 6, 5), (2, 3, 7, 6), (3, 0, 4, 7)]
        return self.add(v, f, m, loc, rot, min(bevel, min(size) * .24), seg, smooth)

    def cyl(self, r, h, loc=(0, 0, 0), m='Metal', rot=(0, 0, 0), n=24, r2=None, bevel=.004, seg=2, caps=True, smooth=True, inner=0):
        """Cylinder/cone centred at loc along local Z. inner>0 makes a pipe."""
        r2 = r if r2 is None else r2
        if inner:
            prof = [(inner, -h / 2), (r, -h / 2), (r2, h / 2), (inner * r2 / r if r else inner, h / 2)]
            return self.lathe(prof, loc, m, rot, n, closed=True, bevel=bevel, seg=seg)
        v = []
        for rr, z in ((r, -h / 2), (r2, h / 2)):
            v += [(rr * math.cos(2 * PI * i / n), rr * math.sin(2 * PI * i / n), z) for i in range(n)]
        f = [(i, (i + 1) % n, n + (i + 1) % n, n + i) for i in range(n)]
        if caps:
            f += [tuple(range(n - 1, -1, -1)), tuple(range(n, 2 * n))]
        lim = min(r, max(r2, 1e-4), h / 2) * .45
        return self.add(v, f, m, loc, rot, min(bevel, lim) if caps else 0, seg, smooth)

    def lathe(self, prof, loc=(0, 0, 0), m='Metal', rot=(0, 0, 0), n=32, closed=False, bevel=0, seg=2, arc=360, smooth=True):
        """Revolve a (radius, z) profile, listed bottom to top on the outside, around local Z."""
        full = arc >= 360
        cols = n if full else n + 1
        v, f = [], []
        for i in range(cols):
            a = math.radians(arc) * i / n
            c, s = math.cos(a), math.sin(a)
            v += [(r * c, r * s, z) for r, z in prof]
        k = len(prof)
        for i in range(n):
            j = (i + 1) % cols
            for q in range(k if closed else k - 1):
                p = (q + 1) % k
                a0, a1, b0, b1 = i * k + q, i * k + p, j * k + q, j * k + p
                f.append((a0, b0, b1, a1))
        ob = self.add(v, f, m, loc, rot, bevel, seg, smooth)
        bm = bmesh.new()
        bm.from_mesh(ob.data)
        bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-6)
        bmesh.ops.dissolve_degenerate(bm, dist=1e-7, edges=bm.edges)
        if not closed:
            bmesh.ops.holes_fill(bm, edges=[e for e in bm.edges if e.is_boundary], sides=n + 1) if full else None
        bm.to_mesh(ob.data)
        bm.free()
        return ob

    def sphere(self, r, loc=(0, 0, 0), m='Metal', rot=(0, 0, 0), n=24, scale=(1, 1, 1), half=False, smooth=True):
        rings = max(6, n // 2)
        prof = []
        for i in range(rings + 1):
            a = -PI / 2 + PI * i / rings if not half else PI / 2 * i / rings
            prof.append((max(0, r * math.cos(a)), r * math.sin(a)))
        self.push(loc, rot, scale)
        ob = self.lathe(prof, (0, 0, 0), m, n=n, smooth=smooth)
        self.pop()
        return ob

    def torus(self, R, r, loc=(0, 0, 0), m='Metal', rot=(0, 0, 0), n=32, k=10, arc=360):
        prof = [(R + r * math.cos(2 * PI * i / k), r * math.sin(2 * PI * i / k)) for i in range(k)]
        return self.lathe(prof, loc, m, rot, n, closed=True, arc=arc)

    def tube(self, pts, r, m='Metal', n=10, closed=False, smooth_path=0, loc=(0, 0, 0), rot=(0, 0, 0), cap=True, flat=1.0, resample=0):
        """Sweep a circle along a path. r may be a number, list or f(t). smooth_path = Catmull-Rom steps per segment."""
        P = [_v(p) for p in pts]
        R = [r] * len(P) if isinstance(r, (int, float)) else (list(r) if not callable(r) else None)
        if smooth_path:
            Q, RR = [], []
            L = len(P)
            rng = range(L if closed else L - 1)
            for i in rng:
                p0, p1, p2, p3 = (P[(i - 1) % L], P[i], P[(i + 1) % L], P[(i + 2) % L]) if closed else (P[max(i - 1, 0)], P[i], P[i + 1], P[min(i + 2, L - 1)])
                for s in range(smooth_path):
                    t = s / smooth_path
                    Q.append(.5 * ((2 * p1) + (p2 - p0) * t + (2 * p0 - 5 * p1 + 4 * p2 - p3) * t * t + (3 * p1 - p0 - 3 * p2 + p3) * t ** 3))
                    if R:
                        RR.append(R[i] * (1 - t) + R[(i + 1) % L] * t)
            if not closed:
                Q.append(P[-1])
                if R:
                    RR.append(R[-1])
            P, R = Q, (RR if R else None)
        if R is None:
            R = [r(i / max(1, len(P) - 1)) for i in range(len(P))]
        N = len(P)
        T = []
        for i in range(N):
            a, b = (P[(i - 1) % N], P[(i + 1) % N]) if closed else (P[max(i - 1, 0)], P[min(i + 1, N - 1)])
            d = b - a
            T.append(d.normalized() if d.length > 1e-9 else (T[-1] if T else Vector((0, 0, 1))))
        up = Vector((0, 0, 1)) if abs(T[0].z) < .9 else Vector((1, 0, 0))
        nrm = (up - T[0] * up.dot(T[0])).normalized()
        v, f = [], []
        for i in range(N):
            if i:
                ax = T[i - 1].cross(T[i])
                if ax.length > 1e-8:
                    nrm = Matrix.Rotation(T[i - 1].angle(T[i], 0), 3, ax.normalized()) @ nrm
                nrm = (nrm - T[i] * nrm.dot(T[i])).normalized()
            bi = T[i].cross(nrm)
            for q in range(n):
                a = 2 * PI * q / n
                v.append(P[i] + nrm * math.cos(a) * R[i] + bi * math.sin(a) * R[i] * flat)
        for i in range(N if closed else N - 1):
            j = (i + 1) % N
            f += [(i * n + q, i * n + (q + 1) % n, j * n + (q + 1) % n, j * n + q) for q in range(n)]
        if cap and not closed:
            for end, base, sgn in ((0, 0, -1), (N - 1, (N - 1) * n, 1)):      # rounded caps
                prev = [base + q for q in range(n)]
                for s in (1, 2):
                    a = s / 3 * PI / 2
                    c = P[end] + T[end] * sgn * R[end] * math.sin(a) * .9
                    ring = []
                    for q in range(n):
                        ring.append(len(v))
                        v.append(c + (Vector(v[base + q]) - P[end]) * math.cos(a))
                    for q in range(n):
                        quad = (prev[q], prev[(q + 1) % n], ring[(q + 1) % n], ring[q])
                        f.append(quad if sgn > 0 else quad[::-1])
                    prev = ring
                tip = len(v)
                v.append(P[end] + T[end] * sgn * R[end] * .9)
                f += [(prev[q], prev[(q + 1) % n], tip) if sgn > 0 else (prev[(q + 1) % n], prev[q], tip) for q in range(n)]
        ob = self.add(v, f, m, loc, rot, 0, 1, True)
        if m == 'Hair':
            L = [0.0]
            for i in range(1, N):
                L.append(L[-1] + (P[i] - P[i - 1]).length)
            uv = ob.data.uv_layers.new(name='UVMap').data
            s0 = (hash(tuple(round(c, 3) for c in P[0])) % 997) / 997
            for k, pl in enumerate(ob.data.polygons):
                i, q = (k // n, k % n) if k < (N - 1) * n else (N - 1, 0)
                j = min(i + 1, N - 1)
                for c, (a_, b_) in enumerate(((i, q), (i, q + 1), (j, q + 1), (j, q))[:pl.loop_total]):
                    uv[pl.loop_start + c].uv = (s0 + b_ / n * .055, L[a_])
            ob['keep_uv'] = 1
        return ob

    def prism(self, poly, depth, loc=(0, 0, 0), m='Metal', rot=(0, 0, 0), bevel=.004, seg=2, axis='y', smooth=False, taper=1.0):
        """Extrude a 2D polygon. axis 'y': poly in XZ, thickness along Y. axis 'z': poly in XY. axis 'x': poly in YZ."""
        area = sum(poly[i][0] * poly[(i + 1) % len(poly)][1] - poly[(i + 1) % len(poly)][0] * poly[i][1] for i in range(len(poly)))
        if area < 0:
            poly = poly[::-1]
        n, h = len(poly), depth / 2
        cx = sum(p[0] for p in poly) / n
        cy = sum(p[1] for p in poly) / n
        mk = {'z': lambda a, b, d: (a, b, d), 'y': lambda a, b, d: (a, -d, b), 'x': lambda a, b, d: (d, a, b)}[axis]
        v = [mk(a, b, -h) for a, b in poly] + [mk(cx + (a - cx) * taper, cy + (b - cy) * taper, h) for a, b in poly]
        f = [tuple(range(n - 1, -1, -1)), tuple(range(n, 2 * n))] + [(i, (i + 1) % n, n + (i + 1) % n, n + i) for i in range(n)]
        return self.add(v, f, m, loc, rot, bevel, seg, smooth)

    def loft(self, rings, m='Metal', closed_ring=True, caps=True, loc=(0, 0, 0), rot=(0, 0, 0), smooth=True, bevel=0, seg=2):
        """Skin equal-length rings of 3D points (hulls, bodies, fuselages)."""
        k = len(rings[0])
        v = [p for r in rings for p in r]
        f = []
        for i in range(len(rings) - 1):
            for q in range(k if closed_ring else k - 1):
                p = (q + 1) % k
                f.append((i * k + q, i * k + p, (i + 1) * k + p, (i + 1) * k + q))
        if caps and closed_ring:
            f += [tuple(range(k - 1, -1, -1)), tuple(range((len(rings) - 1) * k, len(rings) * k))]
        ob = self.add(v, f, m, loc, rot, bevel, seg, smooth)
        fix_normals(ob)
        return ob

    def grid(self, fn, nu, nv, m='Metal', loc=(0, 0, 0), rot=(0, 0, 0), smooth=True, two_sided=0):
        """Parametric surface fn(u,v)->xyz for u,v in 0..1. two_sided>0 gives it that thickness."""
        v = [fn(i / nu, j / nv) for j in range(nv + 1) for i in range(nu + 1)]
        f = [(j * (nu + 1) + i, j * (nu + 1) + i + 1, (j + 1) * (nu + 1) + i + 1, (j + 1) * (nu + 1) + i) for j in range(nv) for i in range(nu)]
        ob = self.add(v, f, m, loc, rot, 0, 1, smooth)
        if two_sided:
            modify(ob, 'SOLIDIFY', thickness=two_sided, offset=0)
        return ob

    def bolts(self, pts, r=.008, h=.006, m='Metal', rot=(0, 0, 0), n=6):
        for p in pts:
            self.cyl(r, h, p, m, rot, n=n, bevel=r * .18, seg=1, smooth=False)

    def text(self, s, size, loc=(0, 0, 0), m='PaintWhite', rot=(90, 0, 90), depth=.004, align='CENTER'):
        cu = bpy.data.curves.new('t', 'FONT')
        cu.body, cu.size, cu.extrude, cu.align_x, cu.align_y = s, size, depth, align, 'CENTER'
        cu.resolution_u = 3
        ob = bpy.data.objects.new('t', cu)
        bpy.context.scene.collection.objects.link(ob)
        me = bpy.data.meshes.new_from_object(ob.evaluated_get(bpy.context.evaluated_depsgraph_get()))
        bpy.data.objects.remove(ob)
        me.materials.clear()
        v = [tuple(x.co) for x in me.vertices]
        f = [tuple(p.vertices) for p in me.polygons]
        return self.add(v, f, m, loc, rot, 0, 1, False, wear=0)

    def label(self, tile, w, h, loc, rot=(0, 0, 0), t=.003):
        """Printed sticker/poster facing local +X. tile = 0..15 in T_Labels_D (see generate_textures2.py)."""
        ob = self.box((t, w, h), loc, 'Label', rot, bevel=0)
        ob['tile'] = tile
        return ob

    def cut(self, target, *cutters, solver='EXACT'):
        """Boolean-subtract cutter parts from target (cutters are consumed)."""
        for c in cutters:
            md = target.modifiers.new('b', 'BOOLEAN')
            md.operation, md.object = 'DIFFERENCE', c
            try:
                md.solver = solver
            except TypeError:
                pass
        apply_mods(target)
        for c in cutters:
            self.parts.remove(c)
            bpy.data.objects.remove(c)
        return target

    def mirror_y(self, *parts):
        """Duplicate parts across the XZ plane of the model."""
        out = []
        for ob in parts:
            d = ob.copy()
            d.data = ob.data.copy()
            d.data.transform(Matrix.Scale(-1, 4, (0, 1, 0)))
            d.data.flip_normals()
            bpy.context.scene.collection.objects.link(d)
            self.parts.append(d)
            out.append(d)
        return out

    def ring(self, n, fn, start=0, arc=360):
        """Call fn(i, angle_deg) n times inside a transform rotated around Z."""
        for i in range(n):
            a = start + arc * i / n
            self.push(rot=(0, 0, a))
            fn(i, a)
            self.pop()


# ---------------------------------------------------------------- mesh helpers
def modify(ob, kind, **kw):
    md = ob.modifiers.new(kind, kind)
    for k, v in kw.items():
        setattr(md, k, v)
    apply_mods(ob)
    return ob


def apply_mods(ob):
    dg = bpy.context.evaluated_depsgraph_get()
    dg.update()
    me = bpy.data.meshes.new_from_object(ob.evaluated_get(dg), preserve_all_data_layers=True, depsgraph=dg)
    old = ob.data
    ob.modifiers.clear()
    ob.data = me
    if old.users == 0:
        bpy.data.meshes.remove(old)


def fix_normals(ob):
    bm = bmesh.new()
    bm.from_mesh(ob.data)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    bm.to_mesh(ob.data)
    bm.free()


def displace_noise(ob, amp, scale, octaves=3, seed=0, axis=None, falloff=None):
    n = ob.data.vertices
    ob.data.update()
    s = Vector((seed * 7.13, seed * 3.7, seed * 1.9))
    nr = [v.normal.copy() for v in n]
    for v, nn in zip(n, nr):
        d = noise.fractal(v.co * scale + s, 1.0, 2.0, octaves) * amp
        if falloff:
            d *= falloff(v.co)
        v.co += (nn if axis is None else Vector(axis)) * d
    ob.data.update()


def _shade(ob, angle=35):
    me = ob.data
    if ob.get('smooth') or ob.get('bevel', 0) > 0:
        me.polygons.foreach_set('use_smooth', [True] * len(me.polygons))
        try:
            me.set_sharp_from_angle(angle=math.radians(angle))
        except AttributeError:
            pass


def box_uv(me, scale=1.0):
    """Real-world box projection: 1 UV unit = `scale` metres."""
    if not me.uv_layers:
        me.uv_layers.new(name='UVMap')
    n = len(me.loops)
    co = np.empty(len(me.vertices) * 3, np.float32)
    me.vertices.foreach_get('co', co)
    co = co.reshape(-1, 3)
    vi = np.empty(n, np.int32)
    me.loops.foreach_get('vertex_index', vi)
    pn = np.empty(len(me.polygons) * 3, np.float32)
    me.polygons.foreach_get('normal', pn)
    pn = pn.reshape(-1, 3)
    tot = np.empty(len(me.polygons), np.int32)
    me.polygons.foreach_get('loop_total', tot)
    ln = np.repeat(pn, tot, axis=0)
    p = co[vi] / scale
    ax = np.abs(ln).argmax(1)
    s = np.sign(np.take_along_axis(ln, ax[:, None], 1))[:, 0]
    uv = np.empty((n, 2), np.float32)
    x, y, z = p[:, 0], p[:, 1], p[:, 2]
    uv[:, 0] = np.where(ax == 0, y * s, np.where(ax == 1, -x * s, x))
    uv[:, 1] = np.where(ax == 2, y * s, z)
    me.uv_layers[0].data.foreach_set('uv', uv.ravel())


SCREEN_POOL = {'Screen': (0, 3, 6, 11, 12, 10), 'ScreenMap': (2, 1, 14), 'ScreenCode': (4, 8, 9, 13)}
SCREEN_SET = {'SM_Obj_TV': (15,), 'SM_Fur_HospitalBed': (5,), 'SM_Obj_LabBench': (12,), 'SM_Fur_WallScreen': (0, 7, 2, 1, 9, 6), 'SM_Fur_RadioConsole': (13, 1, 13, 13), 'SM_Obj_Cell': (12,), 'SM_Obj_Arcade': (15,), 'SM_Obj_MissileSilo': (14,), 'SM_Obj_OrbitalUplink': (14,),
              'SM_Fur_ReceptionDesk': (8, 11), 'SM_Obj_Computer': (3, 4), 'SM_Fur_WarTable': (2,), 'SM_Obj_Generator': (6,), 'SM_Obj_Reactor': (6,), 'SM_Fur_Turbine': (6,), 'SM_Obj_Purifier': (10,), 'SM_Veh_Ambulance': (2, 5), 'SM_Wpn_Scanner': (12,), 'SM_Wpn_Manipulator': (4,)}


def atlas_uv(ob, tile, parts=()):
    """Map the biggest face of a flat part onto one tile of a 4x4 atlas, upright for whoever looks at it."""
    me = ob.data
    big = max(me.polygons, key=lambda q: q.area)
    back = [q for q in me.polygons if q.area > big.area * .9 and q.normal @ big.normal < -.9]
    if back and parts:                                   # front = the side that is not covered by the rest of the model
        def clear(q):
            c, n, best = q.center + q.normal * .0004, q.normal, 1.0
            for o in parts:
                if o is ob:
                    continue
                hit, loc, _, _ = o.ray_cast(c, n, distance=1.0)
                if hit:
                    best = min(best, (loc - c).length)
            return best
        if clear(back[0]) > clear(big) + .002:
            big = back[0]
    n = big.normal.copy()
    up = Vector((0, 0, 1)) - n * n.z
    up = up.normalized() if up.length > .05 else Vector((-1, 0, 0))
    rt = up.cross(n)
    P = [me.vertices[i].co for i in big.vertices]
    a = [p.dot(rt) for p in P]
    b = [p.dot(up) for p in P]
    a0, a1, b0, b1 = min(a), max(a), min(b), max(b)
    if not me.uv_layers:
        me.uv_layers.new(name='UVMap')
    d = me.uv_layers[0].data
    c, r = tile % 4, tile // 4
    for l in me.loops:
        p = me.vertices[l.vertex_index].co
        u = min(1, max(0, (p.dot(rt) - a0) / max(1e-6, a1 - a0)))
        v = min(1, max(0, (p.dot(up) - b0) / max(1e-6, b1 - b0)))
        d[l.index].uv = ((c + .004 + u * .992) / 4, 1 - (r + 1 - (.004 + v * .992)) / 4)


def leaf_uv(me):
    """Diamond leaves [base, side, tip, side] get the full vein texture; other faces keep box UVs."""
    box_uv(me)
    d = me.uv_layers[0].data
    q = ((0, .5), (.5, 1), (1, .5), (.5, 0))
    for p in me.polygons:
        if p.loop_total == 4:
            for k in range(4):
                d[p.loop_start + k].uv = q[k]


def bake_masks(ob, variation, ao_samples=24, ao_dist=.6, wear=None):
    """Vertex colour: R ambient occlusion (ray cast), G convex edge wear, B per-part variation."""
    from mathutils.bvhtree import BVHTree
    me = ob.data
    nv = len(me.vertices)
    me.update()
    bm = bmesh.new()
    bm.from_mesh(me)
    bm.normal_update()
    curv = np.zeros(nv, np.float32)
    for e in bm.edges:
        if len(e.link_faces) == 2:
            a = e.calc_face_angle_signed(0)
            if a > .12:
                w = min(1.0, a / .9)
                for v in e.verts:
                    curv[v.index] = max(curv[v.index], w)
    ao = np.ones(nv, np.float32)
    if ao_samples:
        tree = BVHTree.FromBMesh(bm)
        rnd = random.Random(7)
        dirs = []
        for i in range(ao_samples):
            z = (i + .5) / ao_samples
            a = i * 2.399963
            r = math.sqrt(1 - z * z)
            dirs.append(Vector((r * math.cos(a), r * math.sin(a), z)))
        for v in bm.verts:
            nn = v.normal
            if nn.length < .1:
                continue
            q = Vector((0, 0, 1)).rotation_difference(nn)
            o = v.co + nn * .004
            hit = 0.0
            for d in dirs:
                r = tree.ray_cast(o, q @ d, ao_dist)
                if r[0] is not None:
                    hit += 1 - r[3] / ao_dist
            ao[v.index] = 1 - hit / ao_samples * 1.15
    bm.free()
    if wear is not None:
        curv *= wear
    ca = me.color_attributes.get('Col') or me.color_attributes.new('Col', 'BYTE_COLOR', 'CORNER')
    vi = np.empty(len(me.loops), np.int32)
    me.loops.foreach_get('vertex_index', vi)
    col = np.ones((len(me.loops), 4), np.float32)
    col[:, 0] = np.clip(ao, 0, 1)[vi]
    col[:, 1] = np.clip(curv, 0, 1)[vi]
    col[:, 2] = variation[vi] if isinstance(variation, np.ndarray) else variation
    ca.data.foreach_set('color_srgb' if hasattr(ca.data[0], 'color_srgb') else 'color', col.ravel())


def finish(model, uv_scale=1.0, ao=True, ao_dist=.6, ao_samples=20, merge_only=False, seed=1, origin=None):
    """Bevel, shade, UV and merge every part into one object named after the model."""
    rnd = random.Random(seed + len(model.parts))
    var, wear = [], []
    nscr = 0
    for ob in model.parts:
        w = ob.get('bevel', 0)
        if w > 0:
            md = ob.modifiers.new('bev', 'BEVEL')
            md.width, md.segments, md.limit_method, md.angle_limit = w, ob.get('seg', 2), 'ANGLE', math.radians(32)
            md.harden_normals = False
            md.use_clamp_overlap = True
            apply_mods(ob)
        _shade(ob)
        mn = ob.data.materials[0].name if ob.data.materials else ''
        if mn == 'Label' or mn in SCREEN_POOL:
            pool = SCREEN_SET.get(model.name) or SCREEN_POOL.get(mn, (0,))
            atlas_uv(ob, ob['tile'] if 'tile' in ob else pool[nscr % len(pool)] if model.name in SCREEN_SET else pool[(nscr + sum(map(ord, model.name))) % len(pool)], model.parts if mn != 'Label' else ())
            nscr += mn != 'Label'
        elif mn.startswith('Leaf') and not ob.get('keep_uv'):
            leaf_uv(ob.data)
        elif not ob.data.uv_layers or not ob.get('keep_uv'):
            box_uv(ob.data, uv_scale)
        v1 = rnd.random()
        var.append(np.full(len(ob.data.vertices), ob.get('var', v1), np.float32))
        wear.append(np.full(len(ob.data.vertices), ob.get('wear', 1.0), np.float32))
    for o in bpy.context.selected_objects:
        o.select_set(False)
    keep = model.parts[0]
    if len(model.parts) > 1:
        with bpy.context.temp_override(active_object=keep, object=keep, selected_objects=model.parts, selected_editable_objects=model.parts):
            bpy.ops.object.join()
    keep.name = keep.data.name = model.name
    if origin is not None:
        keep.data.transform(Matrix.Translation(-_v(origin)))
        for k in model.sockets:
            model.sockets[k] = Matrix.Translation(-_v(origin)) @ model.sockets[k]
    model.parts = [keep]
    bake_masks(keep, np.concatenate(var), ao_samples if ao else 0, ao_dist, np.concatenate(wear))
    for k in list(keep.keys()):
        if k in ('bevel', 'seg', 'smooth', 'wear', 'keep_uv', 'tile'):
            del keep[k]
    return keep


# ---------------------------------------------------------------- export + previews
def export_fbx(objs, path, sockets=None, armature=False, anim=False, extra=None):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    objs = objs if isinstance(objs, (list, tuple)) else [objs]
    tmp = []
    for n, m in (sockets or {}).items():
        e = bpy.data.objects.new('SOCKET_' + n, None)
        e.empty_display_size = .05
        bpy.context.scene.collection.objects.link(e)
        e.parent = objs[0]
        e.matrix_world = m
        tmp.append(e)
    bpy.context.view_layer.update()
    for o in bpy.context.scene.objects:
        o.select_set(o in objs or o in tmp)
    bpy.context.view_layer.objects.active = objs[0]
    kw = dict(filepath=path, use_selection=True, object_types={'MESH', 'EMPTY'} | ({'ARMATURE'} if armature else set()), use_mesh_modifiers=True, mesh_smooth_type='FACE',
              use_tspace=False, add_leaf_bones=False, bake_anim=anim, colors_type='LINEAR', path_mode='AUTO', axis_forward='-Z', axis_up='Y')
    kw.update(extra or {})
    bpy.ops.export_scene.fbx(**kw)
    for e in tmp:
        bpy.data.objects.remove(e)


def hull_box(v):
    """Eight box corners (metres, Blender axes) -> [centre, size, forward, up] in Unreal centimetres."""
    c = sum(v, Vector()) / 8
    e = [v[1] - v[0], v[3] - v[0], v[4] - v[0]]
    ue = lambda a, k=1: [round(a.x * k, 4), round(-a.y * k, 4), round(a.z * k, 4)]
    return [ue(c, 100), [round(a.length * 100, 3) for a in e], ue(e[0].normalized()), ue(e[2].normalized())]


def save_asset(ob, category, collision='box', sockets=None, nanite=True, foliage=False, model=None, precision=None):
    """Export one finished asset plus its import settings, and remember it for the category's preview sheet."""
    import json
    path = os.path.join(EXPORTS, category, ob.name + '.fbx')
    objs = [ob]
    ucx, boxes = [], []
    for i, (size, loc, rot) in enumerate(getattr(model, 'cols', []) if model else []):
        me = bpy.data.meshes.new('ucx')
        x, y, z = [a / 2 for a in size]
        me.from_pydata([(-x, -y, -z), (x, -y, -z), (x, y, -z), (-x, y, -z), (-x, -y, z), (x, -y, z), (x, y, z), (-x, y, z)], [], [(0, 3, 2, 1), (4, 5, 6, 7), (0, 1, 5, 4), (1, 2, 6, 5), (2, 3, 7, 6), (3, 0, 4, 7)])
        me.transform(Matrix.LocRotScale(_v(loc), Euler([math.radians(a) for a in rot]), None))
        o = bpy.data.objects.new(f'UCX_{ob.name}_{i:02d}', me)
        bpy.context.scene.collection.objects.link(o)
        ucx.append(o)
        boxes.append(hull_box([v.co.copy() for v in me.vertices]))
    export_fbx(objs + ucx, path, sockets if sockets is not None else (model.sockets if model else None))
    json.dump({'collision': 'ucx' if ucx else collision, 'nanite': nanite, 'foliage': foliage, 'boxes': boxes, **({'precision': precision} if precision else {})}, open(path[:-4] + '.json', 'w'))
    for o in ucx:
        bpy.data.objects.remove(o)
    return path


def tris(ob):
    return sum(len(p.vertices) - 2 for p in ob.data.polygons)


def setup_render(res=(900, 900), samples=24, bg=(.55, .60, .68), sun=3.2, engine=None):
    sc = bpy.context.scene
    for e in ([engine] if engine else ['BLENDER_EEVEE', 'BLENDER_EEVEE_NEXT']):
        try:
            sc.render.engine = e
            break
        except TypeError:
            continue
    sc.render.resolution_x, sc.render.resolution_y = res
    sc.render.film_transparent = False
    try:
        sc.eevee.taa_render_samples = samples
        sc.eevee.use_raytracing = True
        sc.eevee.use_shadows = True
    except AttributeError:
        pass
    w = bpy.data.worlds.get('w') or bpy.data.worlds.new('w')
    sc.world = w
    w.use_nodes = True
    b = next(n for n in w.node_tree.nodes if n.type == 'BACKGROUND')
    b.inputs[0].default_value = (*bg, 1)
    b.inputs[1].default_value = .75
    sc.view_settings.view_transform = 'AgX'
    for n, rot, en in (('k', (50, 8, 35), sun), ('f', (65, 0, 215), sun * .25)):
        if n not in bpy.data.objects:
            l = bpy.data.lights.new(n, 'SUN')
            l.angle = .06
            o = bpy.data.objects.new(n, l)
            sc.collection.objects.link(o)
        o = bpy.data.objects[n]
        o.rotation_euler = [math.radians(a) for a in rot]
        o.data.energy = en


def shoot(path, objs=None, view=(1, -.75, .45), res=(900, 900), fill=1.12, samples=24, ground=True, lens=55, target=None, dist=None, bg=(.55, .60, .68), transparent=False, sun=3.2):
    """Render a preview framed on the given objects. view = direction from target to camera."""
    setup_render(res, samples, bg, sun)
    sc = bpy.context.scene
    objs = objs or [o for o in sc.objects if o.type == 'MESH' and o.name != 'ground_']
    objs = objs if isinstance(objs, (list, tuple)) else [objs]
    bpy.context.view_layer.update()
    pts = [o.matrix_world @ Vector(c) for o in objs for c in o.bound_box]
    lo = Vector([min(p[i] for p in pts) for i in range(3)])
    hi = Vector([max(p[i] for p in pts) for i in range(3)])
    c = _v(target) if target else (lo + hi) / 2
    g = bpy.data.objects.get('ground_')
    if g:
        bpy.data.objects.remove(g)
    if ground and not transparent:
        me = bpy.data.meshes.new('g')
        s = max((hi - lo).length * 12, 5)
        me.from_pydata([(-s, -s, 0), (s, -s, 0), (s, s, 0), (-s, s, 0)], [], [(0, 1, 2, 3)])
        g = bpy.data.objects.new('ground_', me)
        g.location = (c.x, c.y, lo.z - .001)
        gm = bpy.data.materials.new('g')
        gm.use_nodes = True
        next(n for n in gm.node_tree.nodes if n.type == 'BSDF_PRINCIPLED').inputs['Base Color'].default_value = (.30, .30, .31, 1)
        me.materials.append(gm)
        sc.collection.objects.link(g)
    cam = bpy.data.objects.get('cam_')
    if not cam:
        cam = bpy.data.objects.new('cam_', bpy.data.cameras.new('cam_'))
        sc.collection.objects.link(cam)
    sc.camera = cam
    cam.data.lens = lens
    cam.data.clip_end = 5000
    cam.data.clip_start = .01
    d = _v(view).normalized()
    cam.rotation_euler = d.to_track_quat('Z', 'Y').to_euler()
    m = cam.rotation_euler.to_matrix()
    right, up = m @ Vector((1, 0, 0)), m @ Vector((0, 1, 0))
    asp = res[0] / res[1]
    tx = 36 / 2 / lens if asp >= 1 else 36 / 2 / lens * asp
    ty = tx / asp
    need = 0
    for p in pts:
        q = p - c
        dep = q.dot(d)
        need = max(need, abs(q.dot(right)) / tx + dep, abs(q.dot(up)) / ty + dep)
    cam.location = c + d * (dist or need * fill)
    sc.render.film_transparent = transparent
    sc.render.image_settings.file_format = 'PNG'
    sc.render.image_settings.color_mode = 'RGBA' if transparent else 'RGB'
    sc.render.filepath = path
    os.makedirs(os.path.dirname(path), exist_ok=True)
    bpy.ops.render.render(write_still=True)


def contact(paths, out, cols=4, size=420, labels=None):
    """Tile rendered PNGs into one sheet (numpy only)."""
    ims = []
    for p in paths:
        im = bpy.data.images.load(p)
        a = np.array(im.pixels[:], np.float32).reshape(im.size[1], im.size[0], im.channels)[::-1, :, :3]
        s = max(1, int(round(im.size[0] / size)))
        a = a[:a.shape[0] // s * s, :a.shape[1] // s * s].reshape(a.shape[0] // s, s, a.shape[1] // s, s, 3).mean((1, 3))
        ims.append(a)
        bpy.data.images.remove(im)
    h, w = max(i.shape[0] for i in ims), max(i.shape[1] for i in ims)
    rows = (len(ims) + cols - 1) // cols
    S = np.full((rows * (h + 6), cols * (w + 6), 4), .08, np.float32)
    S[..., 3] = 1
    for k, i in enumerate(ims):
        y, x = (k // cols) * (h + 6), (k % cols) * (w + 6)
        S[y:y + i.shape[0], x:x + i.shape[1], :3] = i
    o = bpy.data.images.new('sheet', S.shape[1], S.shape[0])
    o.pixels.foreach_set(S[::-1].ravel())
    o.filepath_raw, o.file_format = out, 'PNG'
    o.save()
