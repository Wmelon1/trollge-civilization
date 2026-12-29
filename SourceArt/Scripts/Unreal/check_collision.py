"""Lists meshes whose sidecar asks for UCX collision but that have no simple shapes."""
import glob, json, os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ue_common import *
bad, good = [], 0
for f in sorted(glob.glob(os.path.join(ART, 'Exports', '*', 'SM_*.json'))):
    cat, n = f.replace('\\', '/').split('/')[-2:]
    n = n[:-5]
    want = json.load(open(f)).get('collision', 'box')
    a = EAL.load_asset(f'/Game/Meshes/{cat}/{n}')
    if not a:
        log('MISSING', cat, n)
        continue
    c = unreal.TCEditorLib.count_shapes(a)
    if want != 'none' and want != 'complex' and c == 0:
        bad.append(f'{cat}/{n}({want})')
    else:
        good += 1
log('collision ok', good, 'without shapes', len(bad))
for i in range(0, len(bad), 8):
    log('BAD', ' '.join(bad[i:i + 8]))
