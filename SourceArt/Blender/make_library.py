"""Collects every exported model into tidy .blend files (one per category, models on a grid with their names) for browsing and editing.
Run: blender -b --python make_library.py -- [Category ...]"""
import sys, os, glob
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from tclib import *

LIB = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'Library')
os.makedirs(LIB, exist_ok=True)
argv = sys.argv[sys.argv.index('--') + 1:] if '--' in sys.argv else []
for cat in argv or ['Trollge', 'Building', 'Furniture', 'Nature', 'Objects', 'Parts', 'Vehicles', 'Weapons']:
    reset()
    x = y = row = 0.0
    n = 0
    for f in sorted(glob.glob(os.path.join(EXPORTS, cat, '*.fbx'))):
        before = set(bpy.data.objects)
        try:
            bpy.ops.import_scene.fbx(filepath=f)
        except Exception:
            bpy.ops.wm.fbx_import(filepath=f)
        new = [o for o in bpy.data.objects if o not in before]
        bpy.context.view_layer.update()
        name = os.path.splitext(os.path.basename(f))[0]
        ms = [o for o in new if o.type == 'MESH' and not o.name.startswith(('UCX', 'UBX', 'USP'))]
        if not ms:
            continue
        for o in new:
            if o.type == 'MESH':
                for s in o.material_slots:
                    if s.material:
                        s.material = mat(s.material.name.split('.')[0])
            if o.name.startswith(('UCX', 'UBX', 'USP')):
                o.hide_viewport = o.hide_render = True
        P = [o.matrix_world @ Vector(c) for o in ms for c in o.bound_box]
        w = max(p.x for p in P) - min(p.x for p in P) + .6
        d = max(p.y for p in P) - min(p.y for p in P) + .6
        if x + w > (60 if cat in ('Building', 'Vehicles', 'Nature') else 30):
            x, y, row = 0.0, y + row, 0.0
        c = Vector((x + w / 2 - (max(p.x for p in P) + min(p.x for p in P)) / 2, y + d / 2 - (max(p.y for p in P) + min(p.y for p in P)) / 2, 0))
        col = bpy.data.collections.new(name)
        bpy.context.scene.collection.children.link(col)
        for o in new:
            if o.parent is None:
                o.location += c
            for k in list(o.users_collection):
                k.objects.unlink(o)
            col.objects.link(o)
        x += w
        row = max(row, d)
        n += 1
    bpy.ops.outliner.orphans_purge(do_recursive=True)
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(LIB, cat + '.blend'), compress=True)
    print('LIBRARY', cat, n, 'models', flush=True)
