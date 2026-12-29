"""Writes bounds, sockets and clip info the C++ side relies on -> SourceArt/Exports/mesh_info.json"""
import os, sys, json
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ue_common import *
out = {}
for d in ('Furniture', 'Building', 'Objects', 'Weapons', 'Vehicles', 'Parts', 'Nature'):
    for p in EAL.list_assets('/Game/Meshes/' + d, False, False):
        m = EAL.load_asset(p)
        if not isinstance(m, unreal.StaticMesh):
            continue
        b = m.get_bounding_box()
        s = {}
        for t in ('Head', 'Muzzle', 'Eye', 'Left', 'Turret', 'Gun', 'Gun0', 'Gun1', 'Gun2', 'Gun3', 'Rotor', 'TailRotor', 'Light0', 'Light1') + tuple(f'Eye{i}' for i in range(33)):
            k = m.find_socket(t)
            if k:
                l, r = k.get_editor_property('relative_location'), k.get_editor_property('relative_rotation')
                s[t] = [round(l.x, 1), round(l.y, 1), round(l.z, 1), round(r.yaw, 1), round(r.pitch, 1)]
        out[m.get_name()] = dict(min=[round(b.min.x, 1), round(b.min.y, 1), round(b.min.z, 1)], max=[round(b.max.x, 1), round(b.max.y, 1), round(b.max.z, 1)], sockets=s, nanite=m.get_editor_property('nanite_settings').get_editor_property('enabled'), slots=[str(x.get_editor_property('material_slot_name')) for x in m.get_editor_property('static_materials')])
an = {}
for p in EAL.list_assets('/Game/Characters/Mannequins/Anims', True, False):
    a = EAL.load_asset(p)
    if isinstance(a, unreal.AnimSequence):
        L = a.get_play_length()
        r0 = unreal.AnimationLibrary.get_bone_pose_for_time(a, 'root', 0, False).translation
        r1 = unreal.AnimationLibrary.get_bone_pose_for_time(a, 'root', L, False).translation
        an[a.get_name()] = dict(len=round(L, 3), root=[round(r1.x - r0.x, 1), round(r1.y - r0.y, 1), round(r1.z - r0.z, 1)], rm=a.get_editor_property('enable_root_motion'), lock=a.get_editor_property('force_root_lock'), add=str(a.get_editor_property('additive_anim_type')))
json.dump(dict(meshes=out, anims=an), open(os.path.join(ART, 'Exports', 'mesh_info.json'), 'w'), indent=0)
log('mesh info', len(out), 'anims', len(an))
