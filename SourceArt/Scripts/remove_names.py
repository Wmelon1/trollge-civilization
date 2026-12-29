"""Removes the Windows user name from files that will be published.

  python SourceArt/Scripts/remove_names.py [--check] [file ...]      without files: everything git knows or would add

Unreal, Blender and the compiler store full paths like C:/Users/<name>/... in what they write. The name is overwritten with one of the
same length, so nothing inside the files moves. Handles plain and UTF-16 text and compressed .blend files (needs Python 3.14).
"""
import os, subprocess, sys
from compression import zstd

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..'))
NAME = os.path.basename(os.path.expanduser('~'))
NEW = ('Trollge Studio' + '_' * len(NAME))[:len(NAME)]
PAIRS = [(NAME.encode(c), NEW.encode(c)) for c in ('utf-8', 'utf-16-le')]
PAIRS += [(a.replace(b' ', b'%20'), b.replace(b' ', b'%20')) for a, b in PAIRS[:1] if b' ' in a and b.count(b' ') == a.count(b' ')]


def clean(path, check):
    raw = data = open(path, 'rb').read()
    packed = raw[:4] == b'\x28\xb5\x2f\xfd'
    if packed:
        data = zstd.decompress(raw)
    n = sum(data.count(a) for a, _ in PAIRS)
    if n and not check:
        for a, b in PAIRS:
            data = data.replace(a, b)
        open(path, 'wb').write(zstd.compress(data, 9) if packed else data)
    return n


if __name__ == '__main__':
    check = '--check' in sys.argv
    files = [f for f in sys.argv[1:] if f != '--check']
    if not files:
        out = subprocess.run(['git', '-C', ROOT, 'ls-files', '-z', '-c', '-o', '--exclude-standard'], capture_output=True, check=True).stdout
        files = sorted({os.path.join(ROOT, f) for f in out.decode().split('\0') if f})
    hit = [f for f in files if os.path.isfile(f) and clean(f, check)]
    print(len(files), 'files looked at,', len(hit), 'with the name' if check else 'cleaned')
    for f in hit[:20] if check else []:
        print('  ', os.path.relpath(f, ROOT))
    sys.exit(1 if check and hit else 0)
