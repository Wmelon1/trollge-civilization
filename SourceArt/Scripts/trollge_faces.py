"""Turns the four Trollge reference drawings into clean face textures + height data for the Blender sculpt.

For every head: silhouette mask (body strokes removed), crisp re-vectorised line art, signed distance field,
the outline peeled off (the game draws a real 3D ink outline instead) and connected 'teeth' islands.
Usage: python trollge_faces.py
"""
import os
import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
REF = os.path.join(HERE, '..', 'References')
OUT = os.path.join(HERE, '..', 'Textures', 'Trollge')
os.makedirs(OUT, exist_ok=True)


def blur(a, s):
    if s <= 0:
        return a
    r = int(max(1, round(s * 3)))
    k = np.exp(-0.5 * (np.arange(-r, r + 1) / s) ** 2)
    k /= k.sum()
    p = np.pad(a, ((r, r), (0, 0)), mode='edge')
    a = sum(k[i] * p[i:i + a.shape[0]] for i in range(2 * r + 1))
    p = np.pad(a, ((0, 0), (r, r)), mode='edge')
    return sum(k[i] * p[:, i:i + a.shape[1]] for i in range(2 * r + 1))


def edt(mask):
    """Exact distance from every True pixel to the nearest False pixel."""
    h, w = mask.shape
    big = 1e6
    g = np.where(mask, big, 0.0).astype(np.float64)
    for y in range(1, h):
        g[y] = np.minimum(g[y], g[y - 1] + 1)
    for y in range(h - 2, -1, -1):
        g[y] = np.minimum(g[y], g[y + 1] + 1)
    g2 = g * g
    x = np.arange(w)
    off = (x[:, None] - x[None, :]) ** 2
    out = np.empty_like(g)
    for y in range(h):
        out[y] = (off + g2[y][None, :]).min(1)
    return np.sqrt(out).astype(np.float32)


def opening(mask, r):
    core = edt(mask) > r
    return edt(~core) <= r


def upscale(a, f):
    im = Image.fromarray((np.clip(a, 0, 1) * 65535).astype(np.uint16).astype(np.int32), mode='I').convert('F')
    im = im.resize((a.shape[1] * f, a.shape[0] * f), Image.BICUBIC)
    return np.asarray(im, dtype=np.float32) / 65535.0


def sharpen(a, width=0.10):
    t = np.clip((a - 0.5 + width) / (2 * width), 0, 1)
    return t * t * (3 - 2 * t)


def label(mask, min_px):
    """Connected components (4-neighbour) by iterative label propagation."""
    lab = np.where(mask, np.arange(mask.size).reshape(mask.shape) + 1, 0).astype(np.int64)
    while True:
        p = np.pad(lab, 1)
        m = np.maximum.reduce([p[1:-1, 1:-1], p[:-2, 1:-1], p[2:, 1:-1], p[1:-1, :-2], p[1:-1, 2:]])
        m = np.where(mask, m, 0)
        # pointer jumping keeps this fast for long shapes
        flat = m.ravel()
        j = flat[np.maximum(flat - 1, 0)]
        m = np.where(mask, np.maximum(m, j.reshape(m.shape)), 0)
        if np.array_equal(m, lab):
            break
        lab = m
    ids, cnt = np.unique(lab[lab > 0], return_counts=True)
    return [lab == i for i, c in zip(ids, cnt) if c >= min_px]


def sample(a, y, x):
    y = np.clip(y, 0, a.shape[0] - 1.001)
    x = np.clip(x, 0, a.shape[1] - 1.001)
    y0, x0 = y.astype(int), x.astype(int)
    fy, fx = y - y0, x - x0
    return (a[y0, x0] * (1 - fy) * (1 - fx) + a[y0 + 1, x0] * fy * (1 - fx) + a[y0, x0 + 1] * (1 - fy) * fx + a[y0 + 1, x0 + 1] * fy * fx)


def poly_mask(shape, pts):
    from PIL import ImageDraw
    im = Image.new('L', (shape[1], shape[0]), 0)
    ImageDraw.Draw(im).polygon([tuple(p) for p in pts], fill=255)
    return np.asarray(im) > 127


P3_OUTLINE = [(40, 960), (42, 900), (50, 862), (72, 836), (108, 822), (140, 822), (175, 815), (215, 795), (262, 779), (297, 780), (328, 806), (447, 916),
              (518, 984), (568, 1050), (595, 1120), (595, 1165), (583, 1205), (583, 1290), (557, 1318), (477, 1368), (428, 1437), (392, 1508), (350, 1524),
              (300, 1513), (222, 1458), (162, 1377), (122, 1314), (82, 1224), (38, 1115), (22, 1040), (28, 985)]

# crop box, opening radius, outline thickness, optional cut polygon to exclude body strokes
HEADS = {
    'p1': dict(img=1, box=(330, 135, 742, 475), open=0, outline=15.0, cut=lambda X, Y: ~((Y > 443) & (X > 481) & (X < 530))),
    'p2': dict(img=2, box=(190, 185, 512, 552), open=13, outline=7.0, cut=lambda X, Y: (Y - 415) * (408 - 461) - (X - 461) * (473 - 415) > -60),
    'p3': dict(img=3, box=(205, 0, 495, 372), open=6, outline=8.0, cut=lambda X, Y: poly_mask(X.shape, [((205 + a / 2.054) - X[0, 0], (b - 775) / 2.054 - Y[0, 0]) for a, b in P3_OUTLINE])),
    'p4a': dict(img=4, box=(362, 228, 622, 468), open=11, outline=3.0, cut=None),
    'p4b': dict(img=4, box=(200, 352, 402, 592), open=11, outline=3.0, cut=lambda X, Y: X < 396),
    'p4c': dict(img=4, box=(596, 352, 800, 592), open=11, outline=3.0, cut=lambda X, Y: X > 604),
}
F = 5          # texture upscale
G = 2          # geometry map upscale

for name, h in HEADS.items():
    im = Image.open(os.path.join(REF, f"trollge_phase{h['img']}.png")).convert('RGBA')
    x0, y0, x1, y1 = h['box']
    pad = 12
    full = np.zeros((im.height + 400, im.width + 400, 4), np.float32)
    full[200:200 + im.height, 200:200 + im.width] = np.asarray(im, np.float32) / 255
    a = full[200 + y0 - pad:200 + y1 + pad, 200 + x0 - pad:200 + x1 + pad]
    alpha = a[..., 3]
    lum = a[..., :3].mean(-1)
    H, W = alpha.shape
    Y, X = np.mgrid[0:H, 0:W]
    m = alpha > 0.5
    if h['cut'] is not None:
        m &= h['cut'](X + x0 - pad, Y + y0 - pad)
    if h['open']:
        m = opening(m, h['open'])
    comps = label(m, 400)
    m = max(comps, key=lambda c: c.sum())
    # fill pin holes
    holes = label(~m, 1)
    for c in holes:
        if not (c[0].any() or c[-1].any() or c[:, 0].any() or c[:, -1].any()):
            m |= c

    # ---- crisp high-res line art
    mu = sharpen(blur(upscale(blur(m.astype(np.float32), 0.8), F), F * 0.55), 0.12)
    lu = upscale(np.where(alpha > 0.3, lum, 0.0), F)
    lu = sharpen(blur(lu, F * 0.42), 0.16)
    inside = mu > 0.5
    d = edt(inside)                      # px at upscaled res
    t = h['outline'] * F
    ds = blur(d, F * 2.0)
    gy, gx = np.gradient(ds)
    n = np.sqrt(gx * gx + gy * gy) + 1e-6
    gx, gy = gx / n, gy / n
    YY, XX = np.mgrid[0:lu.shape[0], 0:lu.shape[1]].astype(np.float32)
    push = np.clip(t + 2 * F - d, 0, None) * (d < t)
    wide = sharpen(blur(sample(lu, YY + gy * push, XX + gx * push), F * 7), 0.10)   # broad skin tone only, no line streaks
    ring = np.clip((t - d) / (2.5 * F) + 0.5, 0, 1)
    face = lu * (1 - ring) + wide * ring                    # outline peeled: skin tone carried out to the rim
    # extend colours beyond the silhouette so bilinear/mips never pick up background
    od = edt(~inside)
    os_ = blur(od, F * 2.0)
    oy, ox = np.gradient(os_)
    n = np.sqrt(ox * ox + oy * oy) + 1e-6
    face = np.where(inside, face, sample(face, YY - oy / n * (od + 2 * F), XX - ox / n * (od + 2 * F)))
    face = np.clip(face, 0, 1)

    # ---- geometry maps at G x source
    S = F // 1
    step = F / G
    hh, ww = int(H * G), int(W * G)
    gyc = (np.arange(hh) + 0.5) * step - 0.5
    gxc = (np.arange(ww) + 0.5) * step - 0.5
    gg, ggx = np.meshgrid(gyc, gxc, indexing='ij')
    face_g = sample(blur(face, F * 0.5), gg, ggx).astype(np.float32)
    raw_g = sample(blur(lu, F * 0.5), gg, ggx).astype(np.float32)
    sd = np.where(inside, d, -od) / F * G                    # signed distance in geometry px
    sd_g = sample(blur(sd.astype(np.float32), F * 0.6), gg, ggx).astype(np.float32)

    tex = Image.fromarray((face * 255).astype(np.uint8), 'L')
    tex.save(os.path.join(OUT, f'T_face_{name}_src.png'))
    np.savez_compressed(os.path.join(OUT, f'{name}.npz'), face=face_g, raw=raw_g, sd=sd_g, scale=np.float32(G), box=np.array([x0 - pad, y0 - pad, x1 + pad, y1 + pad]))
    print(name, 'src', (W, H), 'tex', tex.size, 'mask%', round(float(m.mean()) * 100, 1), 'max depth px', round(float(sd_g.max() / G), 1))
