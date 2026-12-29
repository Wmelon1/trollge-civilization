"""Imports Poly Haven sets, Trollge faces and UI textures with correct compression settings."""
import os, sys, glob
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ue_common import *
TC = unreal.TextureCompressionSettings
jobs = []
for d in sorted(glob.glob(os.path.join(ART, 'Textures', 'PolyHaven', '*'))):
    n = os.path.basename(d)
    for suf, tag, comp, srgb in (('diff', 'D', TC.TC_DEFAULT, True), ('nor', 'N', TC.TC_NORMALMAP, False), ('arm', 'ARM', TC.TC_MASKS, False), ('disp', 'H', TC.TC_GRAYSCALE, False)):
        f = os.path.join(d, f'{n}_{suf}.jpg')
        if os.path.exists(f) and not (tag == 'H' and n not in ('leafy_grass', 'forrest_ground_01', 'brown_mud_leaves_01', 'dry_ground_rocks', 'rocky_trail_02', 'aerial_rocks_02', 'asphalt_02')):
            jobs.append((f, '/Game/Textures/Surfaces', f'T_{n}_{tag}', comp, srgb))
for f in sorted(glob.glob(os.path.join(ART, 'Textures', 'Trollge', 'T_TrollFace_*.png'))):
    jobs.append((f, '/Game/Textures/Trollge', os.path.splitext(os.path.basename(f))[0], TC.TC_MASKS, False))
for f in sorted(glob.glob(os.path.join(ART, 'Textures', 'Generated', '*.png'))):
    n = os.path.splitext(os.path.basename(f))[0]
    jobs.append((f, '/Game/Textures/Generated', n, TC.TC_NORMALMAP if n.endswith('_N') else (TC.TC_MASKS if n.endswith('_M') else TC.TC_DEFAULT), not (n.endswith('_N') or n.endswith('_M'))))
todo = [j for j in jobs if newer(j[0], f'{j[1]}/{j[2]}')]
log('textures', len(jobs), 'to import', len(todo))
import_files([(f, d, n, None) for f, d, n, c, s in todo])
for f, d, n, c, s in todo:
    t = EAL.load_asset(f'{d}/{n}')
    if not t:
        unreal.log_error('TCPY missing texture ' + n)
        continue
    t.set_editor_property('compression_settings', c)
    t.set_editor_property('srgb', s)
    mark(f'{d}/{n}', f)
    EAL.save_loaded_asset(t, False)
log('textures done')
