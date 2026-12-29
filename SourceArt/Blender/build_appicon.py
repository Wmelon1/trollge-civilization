"""Program icon: a grinning Trollge head on dark ground."""
import sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from tclib import *
reset()
f = os.path.join(EXPORTS, 'Trollge', 'SM_Trollge_P2.fbx')
try:
    bpy.ops.import_scene.fbx(filepath=f)
except Exception:
    bpy.ops.wm.fbx_import(filepath=f)
ms = [o for o in bpy.data.objects if o.type == 'MESH' and not o.name.startswith('UCX')]
img = None
for n in os.listdir(os.path.join(ROOT, 'Textures', 'Trollge')):
    print('TEX', n)
for o in ms:
    for s in o.material_slots:
        print('SLOT', s.name)
top = max((o.matrix_world @ Vector(c)).z for o in ms for c in o.bound_box)
for o in ms:
    for s in o.material_slots:
        k = s.name.split('.')[0]
        m = mat('TrollWhite' if k.startswith('TrollFace') else k if k in PALETTE else 'Ink')
        if k.startswith('TrollFace'):
            m = m.copy()
            t = m.node_tree.nodes.new('ShaderNodeTexImage')
            t.image = bpy.data.images.load(os.path.join(ROOT, 'Textures', 'Trollge', 'T_TrollFace_p2.png'))
            m.node_tree.links.new(t.outputs['Color'], next(x for x in m.node_tree.nodes if x.type == 'BSDF_PRINCIPLED').inputs['Base Color'])
        s.material = m
shoot(os.path.join(RENDERS, 'appicon.png'), ms, (1, -.16, .03), (1024, 1024), 1, 32, ground=False, lens=70, target=(0, 0, top - .40), dist=2.35, transparent=True, sun=3.4)
