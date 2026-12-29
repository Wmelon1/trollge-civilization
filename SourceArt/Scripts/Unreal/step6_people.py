"""Builds every skinned person and custom animation from the Blender exports."""
import os, sys, glob, json, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ue_common import *
A = '/Game/Characters/Mannequins/Meshes/'
TM = {'m': EAL.load_asset(A + 'SKM_Manny_Simple'), 'f': EAL.load_asset(A + 'SKM_Quinn_Simple')}
names = [c for c in os.environ.get('TC_NAMES', '').split(',') if c]
t0 = time.time()
n = 0
for f in sorted(glob.glob(os.path.join(ART, 'Exports', 'People', '*.tcsk'))):
    k = os.path.splitext(os.path.basename(f))[0]
    if names and not any(x in k for x in names):
        continue
    dst = '/Game/Characters/People/' + k
    if not newer(f, dst) and os.environ.get('TC_FORCE') != '1':
        continue
    side = json.load(open(f[:-5] + '.json'))
    m = unreal.TCEditorLib.build_skeletal_mesh(f.replace('\\', '/'), TM[side['sex']], dst, '/Game/Materials')
    if m:
        mark(dst, f)
        EAL.save_loaded_asset(m, False)
        n += 1
    else:
        unreal.log_error('TCPY failed ' + k)
log('people built', n, f'{time.time() - t0:.0f}s')
n = 0
for f in sorted(glob.glob(os.path.join(ART, 'Exports', 'Anims', '*.tcan'))):
    k = os.path.splitext(os.path.basename(f))[0]
    dst = '/Game/Characters/Anims/' + k
    if not newer(f, dst) and os.environ.get('TC_FORCE') != '1':
        continue
    a = unreal.TCEditorLib.build_animation(f.replace('\\', '/'), TM['m'], dst)
    if a:
        mark(dst, f)
        EAL.save_loaded_asset(a, False)
        n += 1
        log('anim', k, round(a.get_play_length(), 2))
    else:
        unreal.log_error('TCPY failed anim ' + k)
log('anims built', n, f'{time.time() - t0:.0f}s')
sk = EAL.load_asset('/Game/Characters/Mannequins/Meshes/SK_Mannequin')
EAL.save_loaded_asset(sk, False)
