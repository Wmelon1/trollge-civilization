import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ue_common import *
m = EAL.load_asset('/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple')
A = '/Game/Characters/Mannequins/Anims/'
for k, (n, t) in {'rifle_ads': ('Rifle/MF_Rifle_Idle_ADS', .2), 'pistol_ads': ('Pistol/MF_Pistol_Idle_ADS', .2), 'idle': ('Unarmed/MM_Idle', .2), 'rifle_walk': ('Rifle/Walk/MF_Rifle_Walk_Fwd', .3)}.items():
    log(k, unreal.TCEditorLib.dump_pose(EAL.load_asset(A + n), t, m, os.path.join(ART, 'Characters', f'pose_{k}.json')))
log('sockets', [str(s.get_editor_property('socket_name')) + '@' + str(s.get_editor_property('bone_name')) + str(s.get_editor_property('relative_location')) + str(s.get_editor_property('relative_rotation')) for s in [m.get_socket_by_index(i) for i in range(m.num_sockets())]] if m.num_sockets() else 'none')
