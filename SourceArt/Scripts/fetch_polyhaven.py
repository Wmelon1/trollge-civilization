"""Downloads the CC0 Poly Haven texture sets the game uses. Usage: python fetch_polyhaven.py <out_dir> [--go]"""
import json, os, sys, hashlib, urllib.request
from concurrent.futures import ThreadPoolExecutor
SETS = """leafy_grass forrest_ground_01 brown_mud_leaves_01 dry_ground_rocks rocky_trail_02 aerial_rocks_02 asphalt_02 rock_boulder_dry
concrete_floor_worn_001 concrete_layers_02 grey_plaster painted_plaster_wall dirty_carpet granite_tile laminate_floor_02 red_brick_03
metal_plate blue_metal_plate green_metal_rust rusty_metal_02 corrugated_iron_02 oak_veneer_01 weathered_brown_planks brown_leather
denim_fabric cotton_jersey rough_linen hessian_230 pine_bark bark_willow poly_wool_herringbone""".split()
UA = {'User-Agent': 'game-asset-fetch/1.0'}
def api(n): return json.load(urllib.request.urlopen(urllib.request.Request(f'https://api.polyhaven.com/files/{n}', headers=UA), timeout=60))
out, go = sys.argv[1], '--go' in sys.argv
jobs, total = [], 0
with ThreadPoolExecutor(8) as ex: infos = list(zip(SETS, ex.map(api, SETS)))
for n, f in infos:
    got = []
    for key, short in (('Diffuse', 'diff'), ('nor_dx', 'nor'), ('arm', 'arm'), ('Displacement', 'disp')):
        m = f.get(key)
        if not m or '2k' not in m or 'jpg' not in m['2k']: continue
        e = m['2k']['jpg']; total += e['size']; got.append(short); jobs.append((e['url'], os.path.join(out, n, f'{n}_{short}.jpg'), e['md5']))
    if len(got) < 3: print('INCOMPLETE', n, got, list(f)[:12])
print(f'{len(jobs)} files, {total/1e6:.1f} MB')
def dl(j):
    u, p, md5 = j
    os.makedirs(os.path.dirname(p), exist_ok=True)
    if not (os.path.exists(p) and hashlib.md5(open(p, 'rb').read()).hexdigest() == md5):
        d = urllib.request.urlopen(urllib.request.Request(u, headers=UA), timeout=180).read()
        if hashlib.md5(d).hexdigest() != md5: return 'BAD ' + p
        open(p, 'wb').write(d)
    return None
if go:
    with ThreadPoolExecutor(8) as ex: bad = [b for b in ex.map(dl, jobs) if b]
    print('done', len(jobs) - len(bad), 'ok', bad)
