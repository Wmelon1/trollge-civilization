"""Transparent menu pictures of every weapon, vehicle, object and part, rendered from the exported models.
Run: blender -b --python build_icons.py -- [filter]"""
import sys, os, glob
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from tclib import *

OUT = os.path.join(ROOT, 'Icons')
os.makedirs(OUT, exist_ok=True)


def bring(path):
    before = set(bpy.data.objects)
    try:
        bpy.ops.import_scene.fbx(filepath=path)
    except Exception:
        bpy.ops.wm.fbx_import(filepath=path)
    new = [o for o in bpy.data.objects if o not in before]
    bpy.context.view_layer.update()
    for o in new:
        if o.type == 'MESH':
            for s in o.material_slots:
                if s.material:
                    s.material = mat(s.material.name.split('.')[0])
    return new


def sock(objs, name):
    for o in objs:
        if o.type == 'EMPTY' and o.name.split('.')[0] == 'SOCKET_' + name:
            return o.matrix_world.translation.copy()
    return None


def shift(objs, v, rz=0):
    roots = [o for o in objs if o.parent is None]
    for r in roots:
        r.matrix_world = Matrix.Translation(v) @ Matrix.Rotation(math.radians(rz), 4, 'Z') @ r.matrix_world
    bpy.context.view_layer.update()


def pictures():
    """Posters, labels and screens show their real picture in the menu."""
    for slot, img, glow in (('Label', 'T_Labels_D.png', 0), ('Screen', 'T_Screens_D.png', 1), ('ScreenMap', 'T_Screens_D.png', 1), ('ScreenCode', 'T_Screens_D.png', 1)):
        f = os.path.join(ROOT, 'Textures', 'Generated', img)
        if slot not in PALETTE or not os.path.exists(f):
            continue
        nt = mat(slot).node_tree
        b = next(n for n in nt.nodes if n.type == 'BSDF_PRINCIPLED')
        t = nt.nodes.new('ShaderNodeTexImage')
        t.image = bpy.data.images.load(f, check_existing=True)
        nt.links.new(t.outputs['Color'], b.inputs['Base Color'])
        if glow:
            nt.links.new(t.outputs['Color'], b.inputs['Emission Color'])


def one(cat, name, id_, res, view, lens=60, extra=None):
    reset()
    pictures()
    f = os.path.join(EXPORTS, cat, name + '.fbx')
    if not os.path.exists(f):
        print('MISSING', f)
        return
    base = bring(f)
    allo = list(base)
    if extra:
        allo += extra(base, os.path.join(EXPORTS, cat, name))
    ms = [o for o in allo if o.type == 'MESH' and not o.name.startswith(('UCX', 'UBX', 'USP'))]
    for o in allo:
        if o not in ms:
            o.hide_render = True
    shoot(os.path.join(OUT, f'I_{id_}.png'), ms, view, res, 1.04, 20, ground=False, lens=lens, transparent=True, sun=3.6)
    print('ICON', id_, flush=True)


def head(base, stem):
    p = stem + '_Head.fbx'
    if not os.path.exists(p):
        return []
    n = bring(p)
    shift(n, sock(base, 'Head') or Vector((0, 0, 1)))
    return n


VEH = {'Quad': ((.68, .46), (-.62, .46), .31), 'Pickup': ((1.65, .82), (-1.65, .82), .42), 'Humvee': ((1.65, .92), (-1.70, .92), .49), 'Ambulance': ((1.95, .90), (-1.75, .90), .43), 'Bus': ((3.35, 1.05), (-2.55, 1.05), .52),
       'Truck': ((2.65, 1.02), (-1.35, 1.02), (-2.65, 1.02), .56), 'APC': ((2.25, 1.10), (.95, 1.10), (-.55, 1.10), (-1.85, 1.10), .56), 'Tank': ((2.75, 1.42), (1.65, 1.42), (.55, 1.42), (-.55, 1.42), (-1.65, 1.42), (-2.75, 1.42), .38)}


def vehicle(base, stem):
    out = []
    k = os.path.basename(stem).replace('SM_Veh_', '')
    if k in VEH:
        r = VEH[k][-1]
        for x, y in VEH[k][:-1]:
            for s in (-1, 1):
                n = bring(stem + '_Wheel.fbx')
                shift(n, Vector((x, y * s, r)), 0 if s < 0 else 180)
                out += n
    if os.path.exists(stem + '_Turret.fbx'):
        t = bring(stem + '_Turret.fbx')
        at = sock(base, 'Turret') or Vector((0, 0, 1.5))
        shift(t, at)
        out += t
        if os.path.exists(stem + '_Gun.fbx'):
            g = bring(stem + '_Gun.fbx')
            shift(g, sock(t, 'Gun') or at)
            out += g
    for a, b in (('_Rotor', 'Rotor'), ('_TailRotor', 'TailRotor')):
        if os.path.exists(stem + a + '.fbx') and sock(base, b):
            n = bring(stem + a + '.fbx')
            shift(n, sock(base, b), 24)
            out += n
    return out


argv = sys.argv[sys.argv.index('--') + 1:] if '--' in sys.argv else []
flt = [a for a in argv if not a.startswith('--')]
ok = lambda n: not flt or any(f in n for f in flt)
for f in sorted(glob.glob(os.path.join(EXPORTS, 'Weapons', 'SM_Wpn_*.fbx'))):
    n = os.path.basename(f)[:-4]
    if ok(n):
        one('Weapons', n, n[7:], (512, 210), (.30, -1, .22), 70)
for f in sorted(glob.glob(os.path.join(EXPORTS, 'Vehicles', 'SM_Veh_*.fbx'))):
    n = os.path.basename(f)[:-4]
    if ok(n) and n.count('_') == 2:
        one('Vehicles', n, n[7:], (640, 360), (1, -.85, .42), 60, vehicle)
for f in sorted(glob.glob(os.path.join(EXPORTS, 'Objects', 'SM_Obj_*.fbx'))):
    n = os.path.basename(f)[:-4]
    if ok(n) and not n.endswith('_Head'):
        one('Objects', n, n[7:], (320, 246), (1, -.72, .48), 60, head)
for f in sorted(glob.glob(os.path.join(EXPORTS, 'Parts', 'SM_Part_*.fbx'))):
    n = os.path.basename(f)[:-4]
    if ok(n):
        one('Parts', n, 'P_' + n[8:], (320, 246), (1, -.72, .48), 60)
for n in ('Duty_Desk', 'Duty_Chair', 'Duty_Shelf', 'Duty_Board'):
    if ok('SM_' + n):
        one('Duty', 'SM_' + n, n, (320, 246), (1, -.72, .48), 60)
for n in ('Fun_CueRack', 'Rng_Counter', 'Rng_Base', 'Rng_Trap', 'Rng_Console', 'Rng_Board'):
    if ok('SM_' + n):
        one('Fun', 'SM_' + n, n, (320, 246), (1, -.72, .48), 60)
for cat, pre, cut in (('Furniture', 'Fur_', 7), ('Nature', 'Nat_', 3), ('Building', 'Bld_', 7)):
    for f in sorted(glob.glob(os.path.join(EXPORTS, cat, 'SM_*.fbx'))):
        n = os.path.basename(f)[:-4]
        if ok(n) or ok(pre):
            one(cat, n, pre + n[cut:], (320, 246), (1, -.72, .48), 60)
