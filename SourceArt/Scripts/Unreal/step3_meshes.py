"""Imports every exported static mesh FBX with Nanite + collision and binds /Game/Materials/MI_<slot>.
Each FBX may have a sidecar .json: {"collision": "box|kdop|complex|none|convex:N|ucx", "nanite": true}
TC_CAT=Name[,Name] limits categories, TC_FORCE=1 re-imports everything."""
import os, sys, glob, json, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ue_common import *
cats = [c for c in os.environ.get('TC_CAT', '').split(',') if c]
force = os.environ.get('TC_FORCE') == '1'
names = [c for c in os.environ.get('TC_NAMES', '').split(',') if c]
files = [f for f in sorted(glob.glob(os.path.join(ART, 'Exports', '*', '*.fbx'))) if os.path.basename(f).startswith('SM_') and (not cats or os.path.basename(os.path.dirname(f)) in cats)]


def options():
    o = unreal.FbxImportUI()
    for k, v in dict(import_mesh=True, import_textures=False, import_materials=False, import_as_skeletal=False, import_animations=False, create_physics_asset=False, automated_import_should_detect_type=False,
                     mesh_type_to_import=unreal.FBXImportType.FBXIT_STATIC_MESH, original_import_type=unreal.FBXImportType.FBXIT_STATIC_MESH).items():
        o.set_editor_property(k, v)
    d = o.get_editor_property('static_mesh_import_data')
    for k, v in dict(combine_meshes=True, auto_generate_collision=False, generate_lightmap_u_vs=False, one_convex_hull_per_ucx=True, build_nanite=True, remove_degenerates=True,
                     vertex_color_import_option=unreal.VertexColorImportOption.REPLACE, normal_import_method=unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS).items():
        d.set_editor_property(k, v)
    return o


def hulls(sm, opt):
    b = opt.get('boxes') or []
    if opt.get('collision') == 'ucx' and b:
        rot = [unreal.MathLibrary.make_rot_from_xz(unreal.Vector(*x[2]), unreal.Vector(*x[3])) for x in b]
        unreal.TCEditorLib.set_boxes(sm, [unreal.Vector(*x[0]) for x in b], [unreal.Vector(*x[1]) for x in b], rot)


if os.environ.get('TC_HULLS') == '1':
    # only refresh collision, without importing anything again
    k = 0
    for f in files:
        cat, n = os.path.basename(os.path.dirname(f)), os.path.splitext(os.path.basename(f))[0]
        side = os.path.splitext(f)[0] + '.json'
        opt = json.load(open(side)) if os.path.exists(side) else {}
        if opt.get('collision') == 'ucx':
            sm = EAL.load_asset(f'/Game/Meshes/{cat}/{n}')
            hulls(sm, opt)
            EAL.save_loaded_asset(sm, False)
            k += 1
    log('hulls refreshed', k)
    files = []
FACE = {'TrollFace_p1': 'MI_TrollFace_p1', 'TrollFace_p2': 'MI_TrollFace_p2', 'TrollFace_p3': 'MI_TrollFace_p3', 'TrollFace_p4': 'MI_TrollFace_p4'}
missing = set()
todo = []
for f in files:
    cat, n = os.path.basename(os.path.dirname(f)), os.path.splitext(os.path.basename(f))[0]
    if names and not any(k in n for k in names):
        continue
    if force or newer(f, f'/Game/Meshes/{cat}/{n}'):
        todo.append((f, f'/Game/Meshes/{cat}', n))
log('meshes', len(files), 'to import', len(todo))
t0 = time.time()
for i in range(0, len(todo), 12):
    chunk = todo[i:i + 12]
    import_files([(f, d, n, options()) for f, d, n in chunk])
    for f, d, n in chunk:
        sm = EAL.load_asset(f'{d}/{n}')
        if not isinstance(sm, unreal.StaticMesh):
            unreal.log_error(f'TCPY import failed {n}')
            continue
        side = os.path.splitext(f)[0] + '.json'
        opt = json.load(open(side)) if os.path.exists(side) else {}
        for k, s in enumerate(sm.get_editor_property('static_materials')):
            slot = str(s.get_editor_property('material_slot_name')).split('.')[0]
            mi = '/Game/Materials/' + FACE.get(slot, 'MI_' + slot)
            if n.endswith('_P4') and slot == 'Ink':
                mi += 'P4'
            if n.startswith('SM_Prj_RopeBit') and EAL.does_asset_exist('/Game/Materials/MI_Bit' + slot):
                mi = '/Game/Materials/MI_Bit' + slot         # ropes swing: see step2d_rope
            if EAL.does_asset_exist(mi):
                sm.set_material(k, EAL.load_asset(mi))
            else:
                missing.add(slot)
        clear = any(str(x.get_editor_property('material_slot_name')).startswith(('Glass', 'Water')) for x in sm.get_editor_property('static_materials'))
        if 'precision' in opt:
            # fine details like twisted rope need more than the automatic grid
            ns = sm.get_editor_property('nanite_settings')
            ns.set_editor_property('position_precision', int(opt['precision']))
            sm.set_editor_property('nanite_settings', ns)
        unreal.TCEditorLib.finish_static_mesh(sm, bool(opt.get('nanite', True)) and not clear, opt.get('collision', 'box'), bool(opt.get('foliage', False)))
        hulls(sm, opt)
        mark(f'{d}/{n}', f)
        EAL.save_loaded_asset(sm, False)
    log(f'{min(i + 12, len(todo))}/{len(todo)} {time.time() - t0:.0f}s')
if missing:
    log('MISSING MATERIALS', sorted(missing))
chk = [EAL.load_asset(f'{d}/{n}') for f, d, n in todo[:4]]
for sm in chk:
    if isinstance(sm, unreal.StaticMesh):
        b = sm.get_bounding_box()
        log(sm.get_name(), 'min', [round(x) for x in (b.min.x, b.min.y, b.min.z)], 'max', [round(x) for x in (b.max.x, b.max.y, b.max.z)], 'mats', [str(s.get_editor_property('material_interface').get_name()) if s.get_editor_property('material_interface') else None for s in sm.get_editor_property('static_materials')],
            'nanite', sm.get_editor_property('nanite_settings').get_editor_property('enabled'), 'tris', sm.get_num_triangles(0))
log('meshes done')
