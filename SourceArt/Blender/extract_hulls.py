"""One-time helper: reads the UCX boxes out of exported FBX files into their side files ("boxes": centre, size, axes in Unreal space)."""
import sys, os, glob, json
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from tclib import *
n = 0
for f in sorted(glob.glob(os.path.join(EXPORTS, '*', 'SM_*.fbx'))):
    side = f[:-4] + '.json'
    if not os.path.exists(side):
        continue
    j = json.load(open(side))
    if j.get('collision') != 'ucx':
        continue
    reset()
    try:
        bpy.ops.import_scene.fbx(filepath=f)
    except Exception:
        bpy.ops.wm.fbx_import(filepath=f)
    bpy.context.view_layer.update()
    j['boxes'] = []
    for o in sorted([o for o in bpy.data.objects if o.name.startswith('UCX')], key=lambda o: o.name):
        v = [o.matrix_world @ x.co for x in o.data.vertices]
        if len(v) != 8:
            print('NOT A BOX', f, len(v))
            continue
        j['boxes'].append(hull_box(v))
    json.dump(j, open(side, 'w'))
    n += 1
    print('HULLS', os.path.basename(f), len(j['boxes']), j['boxes'][0], flush=True)
print('FILES', n)
