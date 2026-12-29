"""Creates /Game/Maps/TrollgeWorld (landscape + navigation volume + player start). Run in the full editor: it needs the GPU to merge landscape layers."""
import os, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ue_common import *
T = os.path.join(ART, 'Terrain').replace('\\', '/')
MAP = '/Game/Maps/TrollgeWorld'
LES = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
t0 = time.time()
if EAL.does_asset_exist(MAP):
    LES.load_level(MAP)
    for a in unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors():
        if a.get_class().get_name() not in ('WorldSettings', 'Brush', 'DefaultPhysicsVolume'):
            a.destroy_actor()
else:
    LES.new_level(MAP, False)
names = ['Grass', 'Forest', 'Dirt', 'Rock', 'Road', 'Gravel']
ok = unreal.TCEditorLib.build_landscape(EAL.load_asset('/Game/Materials/M_Landscape'), T + '/height.r16', names, [f'{T}/weight_{n}.r8' for n in names], T + '/weight_Hole.r8', 4033, 200.0, 100.0, os.environ.get('TC_NANITE_LAND', '0') == '1')
log('landscape', ok, f'{time.time() - t0:.0f}s')
unreal.TCEditorLib.add_nav_volume(unreal.Vector(0, 0, -5000), unreal.Vector(403000, 403000, 32000))
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
for i in range(4):
    eas.spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(-300 + i * 200, 3600, 120), unreal.Rotator(0, 0, -90))
for a in eas.get_all_level_actors():                                # navigation data is created at runtime from the project settings
    if a.get_class().get_name() == 'RecastNavMesh':
        a.destroy_actor()
log('saved', LES.save_current_level(), f'{time.time() - t0:.0f}s')
EAL.save_directory('/Game/Landscape', False, True)
unreal.SystemLibrary.quit_editor()
