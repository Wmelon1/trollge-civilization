"""Builds the 8 km world: heightmap, paint layers, office sites, road network, lakes, forests and the tactical map picture.
Grid: 4033 x 4033 points, 2 m apart, HQ in the middle. +X east, +Y south (Unreal, Y down in the image)."""
import os, json, heapq, math, time
import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, '..', 'Terrain')
DATA = os.path.join(HERE, '..', '..', 'Content', 'Data')
os.makedirs(OUT, exist_ok=True)
os.makedirs(DATA, exist_ok=True)
N, STEP = 4033, 2.0
HALF = (N - 1) * STEP / 2          # 4032 m
rng = np.random.default_rng(2024)
T0 = time.time()


def log(*a):
    print(f'[{time.time() - T0:5.1f}s]', *a, flush=True)


def perlin(x, y, seed, deriv=False):
    r = np.random.default_rng(seed)
    m = 256
    ang = r.random((m, m)) * 2 * np.pi
    gx, gy = np.cos(ang).astype(np.float32), np.sin(ang).astype(np.float32)
    xi, yi = np.floor(x).astype(np.int32), np.floor(y).astype(np.int32)
    fx, fy = (x - xi).astype(np.float32), (y - yi).astype(np.float32)
    xi &= m - 1
    yi &= m - 1
    x1, y1 = (xi + 1) & (m - 1), (yi + 1) & (m - 1)
    u, v = fx * fx * fx * (fx * (fx * 6 - 15) + 10), fy * fy * fy * (fy * (fy * 6 - 15) + 10)
    a = gx[yi, xi] * fx + gy[yi, xi] * fy
    b = gx[yi, x1] * (fx - 1) + gy[yi, x1] * fy
    c = gx[y1, xi] * fx + gy[y1, xi] * (fy - 1)
    d = gx[y1, x1] * (fx - 1) + gy[y1, x1] * (fy - 1)
    n = a + u * (b - a) + v * (c - a) + u * v * (a - b - c + d)
    return n * 1.5


def fbm(x, y, wl, octs, seed, gain=.5, eroded=0.0):
    """Fractal noise; eroded>0 damps detail on slopes, which reads as natural erosion."""
    s = np.zeros_like(x)
    amp, f = 1.0, 1 / wl
    dx, dy = np.zeros_like(x), np.zeros_like(x)
    for o in range(octs):
        n = perlin(x * f + o * 17.3, y * f - o * 9.1, seed + o)
        if eroded:
            gy, gx = np.gradient(n)
            k = wl * f * 60
            dx += gx * k * amp
            dy += gy * k * amp
            s += amp * n / (1 + eroded * (dx * dx + dy * dy))
        else:
            s += amp * n
        amp *= gain
        f *= 2.03
    return s


def blur(a, s):
    r = int(max(1, round(s * 3)))
    k = np.exp(-.5 * (np.arange(-r, r + 1) / s) ** 2).astype(np.float32)
    k /= k.sum()
    n = a.shape[0] + 2 * r
    for ax in (0, 1):
        p = np.pad(a, [(r, r) if i == ax else (0, 0) for i in (0, 1)], mode='edge')
        L = p.shape[ax]
        F = np.fft.rfft(p, axis=ax) * (np.fft.rfft(k, n=L)[:, None] if ax == 0 else np.fft.rfft(k, n=L)[None, :])
        q = np.fft.irfft(F, n=L, axis=ax).astype(np.float32)
        a = np.take(q, range(2 * r, L), axis=ax)
    return a


def resize(a, n):
    return np.array(Image.fromarray(a.astype(np.float32), 'F').resize((n, n), Image.BICUBIC), dtype=np.float32)


def smooth(e0, e1, x):
    t = np.clip((x - e0) / (e1 - e0), 0, 1)
    return t * t * (3 - 2 * t)


# ------------------------------------------------------------------ large forms at 8 m
n8 = 1009
c = np.linspace(-HALF, HALF, n8, dtype=np.float32)
X, Y = np.meshgrid(c, c)
wx = X + 220 * fbm(X, Y, 1400, 3, 50)
wy = Y + 220 * fbm(X, Y, 1400, 3, 70)
plains = smooth(-.18, .32, fbm(X, Y, 2600, 3, 90) + .25 * np.exp(-(X ** 2 + Y ** 2) / 900 ** 2))   # 1 = plains
hills = fbm(wx, wy, 1500, 6, 10, .48, eroded=.35) * 95
ridges = (1 - np.abs(fbm(wx, wy, 1900, 5, 30, .5))) ** 3 * 85 - 25
H8 = hills * (1 - .74 * plains) + ridges * (1 - plains) * .75 + fbm(X, Y, 3400, 2, 5) * 34
edge = np.maximum(np.abs(X), np.abs(Y))
H8 += smooth(3250, 4032, edge) * (95 + 70 * (1 - np.abs(fbm(X, Y, 900, 5, 77))) ** 2)               # mountain rim closes the world
H8 -= np.median(H8[(np.abs(X) < 600) & (np.abs(Y) < 600)])
log('large forms', H8.min(), H8.max())

# thermal erosion softens spikes and fills gullies
for _ in range(40):
    for ax, d in ((0, 1), (0, -1), (1, 1), (1, -1)):
        diff = H8 - np.roll(H8, d, ax)
        mv = np.clip(diff - 5.2, 0, None) * .18
        H8 -= mv
        H8 += np.roll(mv, -d, ax)
log('eroded')

# ------------------------------------------------------------------ sites
SITES = [  # name, type, bearing deg, distance m, population, specialty
    ('Director HQ', 'HQ', 0, 0, 48, 'Command'), ('Northgate Office Park', 'Bustling', 278, 1450, 74, 'Trade'), ('Pinecrest Annex', 'Struggling', 318, 2450, 23, 'Farming'),
    ('Harlow Data Center', 'Bustling', 8, 1750, 61, 'Technology'), ('Riverside Plaza', 'Abandoned', 52, 1300, 0, 'Salvage'), ('Summit Relay Station', 'Military', 338, 3150, 46, 'Military'),
    ('Old Mill Offices', 'Abandoned', 205, 1500, 0, 'Salvage'), ('Eastfield Logistics', 'Bustling', 30, 2900, 88, 'Trade'), ('Blackwood Research Park', 'Struggling', 148, 2350, 27, 'Science'),
    ('Southport Medical', 'Bustling', 98, 2150, 57, 'Medical'), ('Greywater Utilities', 'Abandoned', 178, 3050, 0, 'Salvage'), ('Cedar Flats Cooperative', 'Bustling', 118, 3300, 69, 'Farming'), ('Fort Kessler Bunker', 'Military', 238, 2800, 52, 'Military')]
gy, gx = np.gradient(H8, 8.0)
slope8 = np.hypot(gx, gy)
flat8 = blur(slope8, 9)
sites = []
for nm, ty, b, d, pop, sp in SITES:
    x, y = d * math.cos(math.radians(b)), d * math.sin(math.radians(b))
    if d:                                                     # slide to the flattest ground nearby
        m = (np.hypot(X - x, Y - y) < 320) & (edge < 3420)
        j = np.argmin(np.where(m, flat8 + np.hypot(X - x, Y - y) * 2e-5, 9))
        x, y = float(X.flat[j]), float(Y.flat[j])
    r = 150 if ty == 'HQ' else 74
    hh = float(np.median(H8[np.hypot(X - x, Y - y) < r * .8]))
    if ty == 'HQ':
        hh = 0.0
    w = 1 - smooth(r, r * (1.9 if ty == 'HQ' else 2.3), np.hypot(X - x, Y - y))
    H8 = H8 * (1 - w) + hh * w
    sites.append(dict(name=nm, type=ty, x=round(x, 1), y=round(y, 1), z=round(hh, 2), r=r, pop=pop, spec=sp))
log('sites', [(s['name'], s['x'], s['y'], s['z']) for s in sites][:4])

# ------------------------------------------------------------------ lakes in natural basins
lakes = []
cand = blur(H8, 12)
used = np.zeros_like(H8, bool)
for s in sites:
    used |= np.hypot(X - s['x'], Y - s['y']) < 520
used |= edge > 3150
for k in range(4):
    j = np.argmin(np.where(used, 1e9, cand))
    x, y, z = float(X.flat[j]), float(Y.flat[j]), float(H8.flat[j])
    R = [330, 260, 230, 190][k]
    ang = np.arctan2(Y - y, X - x)
    rr = R * (1 + .22 * np.sin(ang * 2 + k) + .12 * np.sin(ang * 3 + 2 * k) + .07 * np.sin(ang * 5 + k * 3))
    dd = np.hypot(X - x, Y - y) / rr
    lvl = z + 3.0
    bowl = lvl - 7.0 * (1 - smooth(.10, 1.0, dd)) + np.clip(dd - 1, 0, None) * 11
    w = 1 - smooth(1.0, 2.35, dd)
    H8 = H8 * (1 - w) + bowl * w
    lakes.append(dict(x=round(x, 1), y=round(y, 1), z=round(lvl - .6, 2), r=round(R * 1.45, 1)))
    used |= np.hypot(X - x, Y - y) < 1700
log('lakes', lakes)

# ------------------------------------------------------------------ roads: slope-aware A* on a 16 m grid
n16 = 505
H16 = resize(blur(H8, 1.2), n16)
c16 = np.linspace(-HALF, HALF, n16)
gy, gx = np.gradient(H16, 16.0)
cost = 1 + (np.hypot(gx, gy) * 11) ** 2
X16, Y16 = np.meshgrid(c16, c16)
for l in lakes:
    cost += 400 * (np.hypot(X16 - l['x'], Y16 - l['y']) < l['r'] * .92)
cost += 60 * (np.maximum(np.abs(X16), np.abs(Y16)) > 3600)
roadness = np.zeros_like(cost)


def astar(a, b):
    ia = tuple(int(round((v + HALF) / 16)) for v in (a[1], a[0]))
    ib = tuple(int(round((v + HALF) / 16)) for v in (b[1], b[0]))
    pq, G, P = [(0, ia)], {ia: 0}, {}
    while pq:
        _, u = heapq.heappop(pq)
        if u == ib:
            break
        for dy, dx in ((1, 0), (-1, 0), (0, 1), (0, -1), (1, 1), (1, -1), (-1, 1), (-1, -1), (2, 1), (1, 2), (-2, 1), (-1, 2), (2, -1), (1, -2), (-2, -1), (-1, -2)):
            v = (u[0] + dy, u[1] + dx)
            if not (0 <= v[0] < n16 and 0 <= v[1] < n16):
                continue
            L = math.hypot(dy, dx)
            climb = abs(H16[v] - H16[u]) / (16 * L)
            g = G[u] + L * (cost[v] * (.42 if roadness[v] else 1) + (climb * 13) ** 2)
            if g < G.get(v, 1e18):
                G[v] = g
                P[v] = u
                heapq.heappush(pq, (g + .42 * math.hypot(v[0] - ib[0], v[1] - ib[1]), v))
    path = [ib]
    while path[-1] != ia:
        path.append(P[path[-1]])
    return path[::-1]


def smooth_path(P, it):
    P = np.array(P, float)
    for _ in range(it):
        P[1:-1] = P[1:-1] * .5 + (P[:-2] + P[2:]) * .25
    return P


S = sites


def rect_dist(x, y, s):
    """Distance to an office footprint (HQ 72 x 48 m, others 48 x 32 m, see TCLayout.cpp)."""
    hx, hy = (36, 24) if s['type'] == 'HQ' else (24, 16)
    return np.hypot(np.maximum(np.abs(x - s['x']) - hx, 0), np.maximum(np.abs(y - s['y']) - hy, 0))


links = [(0, i) for i in range(1, len(S)) if math.hypot(S[i]['x'], S[i]['y']) < 2300]
links += [(min((j for j in range(len(S)) if j != i and math.hypot(S[j]['x'], S[j]['y']) < math.hypot(S[i]['x'], S[i]['y'])), key=lambda j: math.hypot(S[i]['x'] - S[j]['x'], S[i]['y'] - S[j]['y'])), i) for i in range(1, len(S)) if math.hypot(S[i]['x'], S[i]['y']) >= 2300]
outer = sorted(range(1, len(S)), key=lambda i: math.atan2(S[i]['y'], S[i]['x']))
for i, a in enumerate(outer):                                     # ring of gravel roads between neighbours
    b = outer[(i + 1) % len(outer)]
    if (a, b) not in links and (b, a) not in links and math.hypot(S[a]['x'] - S[b]['x'], S[a]['y'] - S[b]['y']) < 2700:
        links.append((a, b))
roads = []
for k, (a, b) in enumerate(links):
    pa = astar((S[a]['x'], S[a]['y']), (S[b]['x'], S[b]['y']))
    for q in pa:
        roadness[max(0, q[0] - 1):q[0] + 2, max(0, q[1] - 1):q[1] + 2] = 1
    P = smooth_path([(c16[q[1]], c16[q[0]]) for q in pa], 14)
    d = np.r_[0, np.cumsum(np.hypot(*np.diff(P, axis=0).T))]
    t = np.arange(0, d[-1], 6.0)
    P = np.stack([np.interp(t, d, P[:, 0]), np.interp(t, d, P[:, 1])], 1)
    # stop at the edge of each site's forecourt
    keep = np.ones(len(P), bool)
    for s in (S[a], S[b]):
        keep &= rect_dist(P[:, 0], P[:, 1], s) > 7
    P = P[keep]
    roads.append(dict(a=a, b=b, paved=bool(a == 0 or k < len(S) + 1), pts=P))
log('roads', len(roads), 'km', round(sum(len(r['pts']) for r in roads) * 6 / 1000, 1))

# ------------------------------------------------------------------ full resolution
c2 = np.linspace(-HALF, HALF, N, dtype=np.float32)
XX, YY = np.meshgrid(c2, c2)
H = resize(H8, N)
pad = np.zeros((N, N), np.float32)
for s in sites:
    pad = np.maximum(pad, 1 - smooth(s['r'] * .98, s['r'] * 1.35, np.hypot(XX - s['x'], YY - s['y'])))
wet = np.zeros((N, N), np.float32)
for l in lakes:
    wet = np.maximum(wet, 1 - smooth(l['r'] * .9, l['r'] * 1.3, np.hypot(XX - l['x'], YY - l['y'])))
H += fbm(XX, YY, 95, 4, 200, .5) * 2.1 * (1 - pad) * (1 - .8 * wet)
log('detail')

# carve roads: distance + target height by splatting densely sampled road points
rd = np.full((N, N), 1e9, np.float32)
rh = np.zeros((N, N), np.float32)
rp = np.zeros((N, N), np.float32)
Hs = resize(blur(H8, 2.0), N)
for r in roads:
    P = r['pts']
    idx = np.clip(np.round((P + HALF) / STEP).astype(int), 0, N - 1)
    z = Hs[idx[:, 1], idx[:, 0]].copy()
    for _ in range(60):
        z[1:-1] = z[1:-1] * .4 + (z[:-2] + z[2:]) * .3
    r['z'] = z
    W = 14
    for i in range(len(P)):
        ix, iy = idx[i]
        x0, x1, y0, y1 = max(0, ix - W), min(N, ix + W + 1), max(0, iy - W), min(N, iy + W + 1)
        a, b = P[max(0, i - 1)], P[min(len(P) - 1, i + 1)]
        ab = b - a
        L2 = max(1e-6, float(ab @ ab))
        sx, sy = XX[y0:y1, x0:x1], YY[y0:y1, x0:x1]
        t = np.clip(((sx - a[0]) * ab[0] + (sy - a[1]) * ab[1]) / L2, 0, 1)
        d = np.hypot(sx - a[0] - t * ab[0], sy - a[1] - t * ab[1])
        za, zb = z[max(0, i - 1)], z[min(len(P) - 1, i + 1)]
        sub = rd[y0:y1, x0:x1]
        m = d < sub
        sub[m] = d[m]
        rh[y0:y1, x0:x1][m] = (za + (zb - za) * t)[m]
        rp[y0:y1, x0:x1][m] = 1.0 if r['paved'] else 0.0
w = 1 - smooth(5.5, 24, rd)
H = H * (1 - w) + rh * w
for s in sites:                                                  # forecourts stay dead level
    w = 1 - smooth(s['r'] * .93, s['r'] * 1.25, np.hypot(XX - s['x'], YY - s['y']))
    H = H * (1 - w) + s['z'] * w
log('carved', H.min(), H.max())
assert H.min() > -250 and H.max() < 250

# ------------------------------------------------------------------ paint layers (sum to 1)
gy, gx = np.gradient(H, STEP)
sl = np.hypot(gx, gy)
nA = fbm(XX, YY, 240, 4, 300)
nB = fbm(XX, YY, 700, 3, 320)
road = (1 - smooth(3.6, 4.4, rd)) * rp
gravel = (1 - smooth(2.6, 4.0, rd)) * (1 - rp)
shoulder = (1 - smooth(4.2, 8.5, rd + nA * 2.5))
for s in sites:                                                  # gravel apron around every office (also keeps grass out of the building)
    gravel = np.maximum(gravel, 1 - smooth(8.0, 11.5, rect_dist(XX, YY, s) + nA * 2.2))
rock = smooth(.56, .86, sl + nA * .16)
forest = smooth(.05, .32, nB + .15 * nA) * (1 - smooth(.42, .7, sl)) * (1 - smooth(3500, 3950, np.maximum(np.abs(XX), np.abs(YY))) * .3)
forest *= smooth(16, 40, rd) * (1 - pad)
for s in sites:
    forest *= smooth(s['r'] * 1.5, s['r'] * 2.6, np.hypot(XX - s['x'], YY - s['y']))
for l in lakes:
    dl = np.hypot(XX - l['x'], YY - l['y'])
    forest *= np.where(dl < l['r'] * 1.3, smooth(l['z'] + .8, l['z'] + 4, H), 1)
beach = np.zeros_like(H)
for l in lakes:
    dl = np.hypot(XX - l['x'], YY - l['y'])
    beach = np.maximum(beach, (dl < l['r'] * 1.25) * (1 - smooth(l['z'] + .3, l['z'] + 2.2, H)))
dirt = np.clip(np.maximum.reduce([shoulder * .85, beach, smooth(.62, .86, nA + sl * .5) * .6, pad * .45 * smooth(-.2, .3, nA)]), 0, 1)
L = {}
rem = np.ones((N, N), np.float32)
for nm, a in (('Road', road), ('Gravel', gravel), ('Rock', rock), ('Dirt', dirt), ('Forest', forest * .95)):
    L[nm] = np.clip(a, 0, 1).astype(np.float32) * rem
    rem = rem - L[nm]
L['Grass'] = rem
for nm, a in L.items():
    (a * 255 + .5).astype(np.uint8).tofile(os.path.join(OUT, f'weight_{nm}.r8'))
hole = np.zeros((N, N), np.uint8)                                # stairwell + elevator core of every office opens into the basements
for s in sites:
    hole[(np.abs(XX - s['x']) <= 4.01) & (np.abs(YY - s['y']) <= 4.01)] = 255
hole.tofile(os.path.join(OUT, 'weight_Hole.r8'))
q = np.clip(np.round(H * 128 + 32768), 0, 65535).astype('<u2')      # z scale 100: 1 unit = 1/128 m
q.tofile(os.path.join(OUT, 'height.r16'))
Image.fromarray(q.astype(np.uint16)).save(os.path.join(OUT, 'height.png'))
log('layers', {k: round(float(v.mean()), 3) for k, v in L.items()})

# ------------------------------------------------------------------ runtime data for the simulation
q.tofile(os.path.join(DATA, 'height_2m.bin'))
f = resize(blur(forest, 3), 1008)
(np.clip(f, 0, 1) * 255).astype(np.uint8).tofile(os.path.join(DATA, 'forest_8m.bin'))
block = np.maximum.reduce([1 - smooth(5, 9, rd), pad, wet * 0])
(np.clip(resize(blur(block.astype(np.float32), 1), 1008), 0, 1) * 255).astype(np.uint8).tofile(os.path.join(DATA, 'clear_8m.bin'))
json.dump(dict(half=HALF, sites=sites, lakes=lakes, roads=[dict(a=r['a'], b=r['b'], paved=r['paved'], pts=[[round(float(p[0]), 1), round(float(p[1]), 1), round(float(z), 1)] for p, z in list(zip(r['pts'], r['z']))[::3]]) for r in roads]), open(os.path.join(DATA, 'world.json'), 'w'))

# ------------------------------------------------------------------ tactical map picture
s4 = 2
h = H[::s4, ::s4][:2016, :2016]
gy, gx = np.gradient(blur(h, 1), STEP * s4)
nn = np.stack([-gx, -gy, np.ones_like(h) * .55], -1)
nn /= np.linalg.norm(nn, axis=-1, keepdims=True)
shade = np.clip((nn * np.array([-.55, -.55, .63])).sum(-1), 0, 1)
g = lambda k: L[k][::s4, ::s4][:2016, :2016][..., None]
col = g('Grass') * [.33, .38, .22] + g('Forest') * [.15, .22, .13] + g('Dirt') * [.42, .36, .26] + g('Rock') * [.36, .35, .34]
col = col * (.35 + 1.05 * shade[..., None])
iso = np.abs(((h / 12) % 1) - .5) > .478
col = np.where(iso[..., None], col * .80, col)
XM, YM = XX[::s4, ::s4][:2016, :2016], YY[::s4, ::s4][:2016, :2016]
for l in lakes:
    col = np.where(((np.hypot(XM - l['x'], YM - l['y']) < l['r'] * 1.3) & (h < l['z']))[..., None], [.10, .23, .30], col)
dr = rd[::s4, ::s4][:2016, :2016]
col = np.where((dr < 9)[..., None], np.where(rp[::s4, ::s4][:2016, :2016][..., None] > .5, [.86, .80, .62], [.62, .54, .40]), col)
Image.fromarray((np.clip(col, 0, 1) ** (1 / 1.15) * 255).astype(np.uint8)).resize((2048, 2048), Image.LANCZOS).save(os.path.join(HERE, '..', 'Textures', 'Generated', 'T_WorldMap_D.png'))
log('done')
