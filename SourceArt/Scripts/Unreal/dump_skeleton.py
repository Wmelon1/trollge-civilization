import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ue_common import *
m = EAL.load_asset('/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple')
q = EAL.load_asset('/Game/Characters/Mannequins/Meshes/SKM_Quinn_Simple')
os.makedirs(os.path.join(ART, 'Characters'), exist_ok=True)
log('manny', unreal.TCEditorLib.dump_skeleton(m, os.path.join(ART, 'Characters', 'skeleton_manny.json')), 'quinn', unreal.TCEditorLib.dump_skeleton(q, os.path.join(ART, 'Characters', 'skeleton_quinn.json')))
for n in ('Unarmed/MM_Idle', 'Unarmed/Walk/MF_Unarmed_Walk_Fwd', 'Unarmed/Jog/MF_Unarmed_Jog_Fwd', 'Rifle/Walk/MF_Rifle_Walk_Fwd', 'Rifle/MM_Rifle_Reload', 'Pistol/MM_Pistol_Fire', 'Death/MM_Death_Back_01'):
    a = EAL.load_asset('/Game/Characters/Mannequins/Anims/' + n)
    log(n, a.get_play_length() if a else None, a.get_editor_property('skeleton').get_path_name() if a else None)
