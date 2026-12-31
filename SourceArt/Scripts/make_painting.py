"""Turns a picture taken in the game into the oil painting for the lobby (T_Painting_D): python make_painting.py <picture.png>"""
import os, sys
import numpy as np
from PIL import Image


def box(x, r, axis):
    """Mean over 2r+1 neighbours."""
    p = np.concatenate([np.repeat(np.take(x, [0], axis), r + 1, axis), x, np.repeat(np.take(x, [-1], axis), r, axis)], axis)
    c = np.cumsum(p, axis, dtype=np.float64)
    n = x.shape[axis]
    return ((np.take(c, np.arange(2 * r + 1, 2 * r + 1 + n), axis) - np.take(c, np.arange(n), axis)) / (2 * r + 1)).astype(np.float32)


def uniform_filter(x, size):
    return box(box(x, size[0] // 2, 0), size[1] // 2, 1)


def gaussian_filter(x, sigma):
    sy, sx = sigma if isinstance(sigma, tuple) else (sigma, sigma)
    for axis, sg in ((0, sy), (1, sx)):
        for _ in range(3):
            x = box(x, max(1, int(round(sg * .98))), axis)
    return x


im = Image.open(sys.argv[1]).convert('RGB').crop((330, 170, 1453, 970)).resize((1440, 1026), Image.LANCZOS)
a = np.asarray(im).astype(np.float32) / 255
rng = np.random.default_rng(4)


def kuwahara(x, r):
    """Flat strokes with sharp borders: the calmest of the four corners around every pixel."""
    m = uniform_filter(x, (r, r, 1))
    v = (uniform_filter(x * x, (r, r, 1)) - m * m).sum(2)
    h = r // 2 + 1
    M, V = [], []
    for dy in (-h, h):
        for dx in (-h, h):
            M.append(np.roll(m, (dy, dx), (0, 1)))
            V.append(np.roll(v, (dy, dx), (0, 1)))
    i = np.argmin(np.stack(V), 0)
    return np.take_along_axis(np.stack(M), i[None, ..., None], 0)[0]


b = kuwahara(kuwahara(a, 9), 7) * .75 + kuwahara(a, 5) * .25
H, W, _ = b.shape
# bristles: noise smeared along slow curves
n = gaussian_filter(rng.standard_normal((H, W)), (1.0, 9))
n2 = gaussian_filter(rng.standard_normal((H, W)), (8, 1.1))
k = gaussian_filter(rng.standard_normal((H, W)), 60)
n = np.where(k > 0, n / n.std(), n2 / n2.std())
g = b.mean(2)
b = b * (1 + .055 * n[..., None])
# old varnish, a darker rim
yy, xx = np.mgrid[0:H, 0:W]
rim = np.clip(np.hypot((xx / W - .5) * 1.25, (yy / H - .5) * 1.25), 0, 1) ** 2.4
b = (b - .5) * 1.18 + .46
b = b * np.array([1.05, .94, .74]) * (1 - .75 * rim[..., None])
b += np.array([.018, .012, .004])
out = Image.fromarray((np.clip(b, 0, 1) * 255).astype(np.uint8)).resize((2048, 2048), Image.LANCZOS)
out.save(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'Textures', 'Generated', 'T_Painting_D.png'))
