"""Start picture of the game: SourceArt/Splash/background.png + title -> SourceArt/Splash/Splash.bmp and Splash_NVIDIA.bmp

NVIDIA's licence requires "NVIDIA RTX" on the splash screen of a game with DLSS (see README), and a game without DLSS must not show it.
TrollgeCivilization.Build.cs copies the right one to Content/Splash.
"""
import os
from PIL import Image, ImageDraw, ImageFont

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..'))
ENGINE = os.environ.get('UE_ROOT', os.path.expanduser('~/Epic Games/UE_5.9'))
FONTS = os.path.join(ENGINE, 'Engine', 'Content', 'Slate', 'Fonts')
W, H = 960, 540


def font(name, size):
    return ImageFont.truetype(os.path.join(FONTS, name + '.ttf'), size)


def spaced(d, xy, text, f, fill, gap):
    x, y = xy
    for c in text:
        d.text((x, y), c, font=f, fill=fill)
        x += d.textlength(c, font=f) + gap


bg = Image.open(os.path.join(ROOT, 'SourceArt', 'Splash', 'background.png')).convert('RGB').resize((W, H), Image.LANCZOS)
shade = Image.new('L', (W, H))
for x in range(W):
    for y in range(H):
        left = max(0.0, 1 - x / 640) * .9
        foot = max(0.0, (y - (H - 120)) / 120) * .85
        shade.putpixel((x, y), int(255 * max(left, foot)))
bg.paste(Image.new('RGB', (W, H), (6, 8, 10)), (0, 0), shade)
d = ImageDraw.Draw(bg)
d.text((46, 172), 'TROLLGE', font=font('Roboto-Black', 92), fill=(255, 255, 255))
spaced(d, (51, 270), 'CIVILIZATION', font('Roboto-Regular', 31), (26, 219, 206), 12)
out = os.path.join(ROOT, 'SourceArt', 'Splash')
bg.save(os.path.join(out, 'Splash.bmp'))
f, s = font('Roboto-Bold', 21), font('Roboto-Regular', 13)
mark, small = 'NVIDIA RTX\u2122', 'DLSS Super Resolution, DLSS Frame Generation, NVIDIA Reflex'
d.text((W - 24 - d.textlength(mark, font=f), H - 58), mark, font=f, fill=(255, 255, 255))
d.text((W - 24 - d.textlength(small, font=s), H - 31), small, font=s, fill=(196, 204, 206))
bg.save(os.path.join(out, 'Splash_NVIDIA.bmp'))
print(out, bg.size)
