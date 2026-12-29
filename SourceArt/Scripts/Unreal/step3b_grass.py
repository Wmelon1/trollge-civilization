"""Grass types the landscape material spawns around the camera."""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ue_common import *
N = '/Game/Meshes/Nature/SM_'
# every kind ends at several distances, so the meadow thins out instead of stopping at a line
SETS = {
    'GT_Meadow': [('Grass_A', 92, 2600, 3600), ('Grass_A', 86, 3600, 4900), ('Grass_A', 80, 5000, 6600), ('Grass_A', 72, 7000, 9200), ('Grass_C', 120, 2200, 3100), ('Grass_C', 100, 3200, 4300), ('Grass_C', 80, 4400, 5800),
                  ('Grass_B', 50, 4500, 6200), ('Grass_B', 42, 8000, 11500), ('Flowers_A', 14, 3500, 5500), ('Flowers_B', 10, 3500, 5500), ('Rock_D', .5, 6000, 9000)],
    'GT_Forest': [('Grass_C', 60, 2400, 3600), ('Grass_C', 50, 3800, 5400), ('Grass_B', 26, 3600, 5000), ('Grass_B', 20, 5600, 7800), ('GrassDry_A', 26, 3500, 5500), ('Rock_D', 1.2, 5000, 8000)],
    'GT_Dry': [('GrassDry_A', 22, 3000, 4600), ('GrassDry_A', 18, 5000, 7200), ('Rock_D', 2.0, 5000, 8000)],
}
for n, items in SETS.items():
    t = ensure_asset('/Game/Landscape/' + n, unreal.LandscapeGrassType, unreal.LandscapeGrassTypeFactory())
    ms = [EAL.load_asset(N + i[0]) for i in items]
    ok = unreal.TCEditorLib.set_grass_varieties(t, ms, [float(i[1]) for i in items], [float(i[2]) for i in items], [float(i[3]) for i in items], .75, 1.35)
    EAL.save_loaded_asset(t, False)
    log(n, ok, [m is not None for m in ms])
