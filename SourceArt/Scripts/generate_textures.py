"""Procedural tileable textures: noise pack, camouflage, office ceiling tile, solar cells, crop soil rows."""
import os
import numpy as np
from PIL import Image
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'Textures', 'Generated')
os.makedirs(OUT, exist_ok=True)
rng = np.random.default_rng(11)


def fft_noise(n, beta, lo=1, hi=1e9):
    f = np.fft.fftfreq(n) * n
    r = np.sqrt(f[:, None] ** 2 + f[None, :] ** 2)
    a = np.where((r >= lo) & (r <= hi), 1 / np.maximum(r, 1) ** beta, 0)
    z = np.fft.ifft2(a * np.exp(2j * np.pi * rng.random((n, n)))).real
    z = (z - z.mean()) / z.std()
    return z


def norm(a, k=2.2):
    return np.clip(a / (2 * k) + .5, 0, 1)


def cells(n, m):
    p = rng.random((m, m, 2))
    y, x = np.mgrid[0:n, 0:n] / n * m
    iy, ix = y.astype(int), x.astype(int)
    d1 = np.full((n, n), 9.0)
    d2 = np.full((n, n), 9.0)
    for oy in (-1, 0, 1):
        for ox in (-1, 0, 1):
            cy, cx = (iy + oy) % m, (ix + ox) % m
            q = p[cy, cx]
            d = np.hypot(iy + oy + q[..., 0] - y, ix + ox + q[..., 1] - x)
            d2 = np.where(d < d1, d1, np.minimum(d2, d))
            d1 = np.minimum(d1, d)
    return d1, d2


def save(name, a):
    Image.fromarray((np.clip(a, 0, 1) * 255 + .5).astype(np.uint8)).save(os.path.join(OUT, name + '.png'))


def normal_from(h, s):
    gx = (np.roll(h, -1, 1) - np.roll(h, 1, 1)) * s
    gy = (np.roll(h, -1, 0) - np.roll(h, 1, 0)) * s
    n = np.stack([-gx, -gy, np.ones_like(h)], -1)          # DirectX: +Y down in image space
    n /= np.linalg.norm(n, axis=-1, keepdims=True)
    return n * .5 + .5


N = 1024
fbm, fine = norm(fft_noise(N, 1.6)), norm(fft_noise(N, .7, 30))
d1, d2 = cells(N, 14)
save('T_NoisePack_M', np.stack([fbm, np.clip(d2 - d1, 0, 1), fine], -1))
save('T_NoisePack_N', normal_from(fbm * .7 + fine * .3, 9))

b = [norm(fft_noise(N, 1.9, 2, 40)) for _ in range(3)]
c = np.array([[.205, .205, .120], [.120, .135, .070], [.300, .255, .165], [.055, .055, .045]]) ** (1 / 2.2)
img = np.broadcast_to(c[0], (N, N, 3)).copy()
for k, t in ((0, .54), (1, .58), (2, .635)):
    e = np.clip((b[k] - t) / .006, 0, 1)[..., None]
    img = img * (1 - e) + c[k + 1] * e
save('T_Camo_D', img * (.93 + .14 * fine[..., None]))

# 60 cm acoustic ceiling tile
y, x = np.mgrid[0:N, 0:N] / N
edge = np.minimum.reduce([x, 1 - x, y, 1 - y])
rail = edge < .021
bev = np.clip((edge - .021) / .012, 0, 1)
pits = (norm(fft_noise(N, .4, 60, 300)) > .70) * (~rail) * (bev >= 1)
h = np.where(rail, .55, .25 + .35 * bev) - pits * .22
save('T_CeilingTile_D', np.repeat((np.where(rail, .90, .86) - pits * .20 - (bev < 1) * (~rail) * .16 + (fine - .5) * .03)[..., None], 3, -1))
save('T_CeilingTile_N', normal_from(h, 5))

# solar cells: 6x10 mono cells with bus bars
gx, gy = (x * 6) % 1, (y * 10) % 1
gap = (np.minimum(gx, 1 - gx) < .025) | (np.minimum(gy, 1 - gy) < .025)
corner = (np.minimum(gx, 1 - gx) + np.minimum(gy, 1 - gy)) < .13
bus = np.abs((gx * 4) % 1 - .5) < .018
col = np.where((gap | corner)[..., None], .55, np.where(bus[..., None], .42, np.array([.045, .065, .16]) + (fbm[..., None] - .5) * .05))
save('T_SolarCell_D', col)
print('generated', os.listdir(OUT))
