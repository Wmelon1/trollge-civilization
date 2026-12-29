"""Materials of ropes: hemp and climbing rope, and the moving variants that long ropes are drawn with."""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ue_common import *
M = '/Game/Materials/'
S = '/Game/Textures/Surfaces/T_'
sf = EAL.load_asset(M + 'M_Surface')
P = lambda n: {'BaseTex': S + n + '_D', 'NormalTex': S + n + '_N', 'ARMTex': S + n + '_ARM'}
# the same looks as in step2_materials, so that only these need to be built when ropes change
instance(M + 'MI_Rope', sf, dict(FlatColor=1, FlatDetail=.6, TexMean=.45, RoughMul=.4, RoughAdd=.55, MetalMul=0, Wear=0, Dirt=.2, Tiling=6, NormalStrength=.8, Outdoor=1), {'Tint': (.60, .44, .255)}, P('rough_linen'))
instance(M + 'MI_RopeOrange', sf, dict(FlatColor=1, FlatDetail=.85, TexMean=.45, RoughMul=.4, RoughAdd=.52, MetalMul=0, Wear=0, Dirt=.22, Tiling=6, NormalStrength=1.0, Outdoor=1), {'Tint': (.62, .15, .025)}, P('rough_linen'))
# The pieces of long ropes: like the materials they come from, but marked as moving on their own. Otherwise the
# flicker filter of the temporal image smoothing takes a swinging rope for noise and wipes it away.
if not EAL.does_asset_exist(M + 'M_SurfaceMoving'):
    EAL.duplicate_asset(M + 'M_Surface', M + 'M_SurfaceMoving')
mv = EAL.load_asset(M + 'M_SurfaceMoving')
mv.set_editor_property('has_pixel_animation', True)
MEL.recompile_material(mv)
EAL.save_loaded_asset(mv, False)
for n in ('Rope', 'Metal', 'MetalDark', 'RopeOrange', 'FabricTeal', 'PlasticWhite'):
    if EAL.does_asset_exist(M + 'MI_Bit' + n):
        EAL.delete_asset(M + 'MI_Bit' + n)
    EAL.duplicate_asset(M + 'MI_' + n, M + 'MI_Bit' + n)
    mi = EAL.load_asset(M + 'MI_Bit' + n)
    MEL.set_material_instance_parent(mi, mv)
    MEL.update_material_instance(mi)
    EAL.save_loaded_asset(mi, False)
for i in range(4):
    sm = EAL.load_asset(f'/Game/Meshes/Weapons/SM_Prj_RopeBit{i}')
    if sm:
        for k, s in enumerate(sm.get_editor_property('static_materials')):
            slot = str(s.get_editor_property('material_slot_name')).split('.')[0]
            sm.set_material(k, EAL.load_asset(M + ('MI_Bit' if EAL.does_asset_exist(M + 'MI_Bit' + slot) else 'MI_') + slot))
        EAL.save_loaded_asset(sm, False)
log('rope materials done')
