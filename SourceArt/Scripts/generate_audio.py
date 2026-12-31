"""Synthesises every sound of the game (48 kHz, 16 bit). Loops are seamless. Run: python generate_audio.py [names]"""
import math, os, sys, wave
import numpy as np

SR = 48000
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'Audio')
os.makedirs(OUT, exist_ok=True)
R = np.random.RandomState(4711)
J = {}
LOOPS = set()


def snd(loop=False):
    def deco(fn):
        J[fn.__name__] = fn
        if loop:
            LOOPS.add(fn.__name__)
        return fn
    return deco


# ------------------------------------------------------------------ toolbox
def T(s): return np.arange(int(s * SR)) / SR
def noise(s): return R.uniform(-1, 1, int(s * SR))


def pink(s, p=.5):
    n = int(s * SR)
    f = np.fft.rfft(R.normal(0, 1, n))
    k = np.maximum(1, np.arange(len(f)))
    x = np.fft.irfft(f / k ** p, n)
    return x / np.abs(x).max()


def band(x, lo=20, hi=20000, soft=.35):
    """Smooth band pass (keeps loops seamless because it is circular)."""
    n = len(x)
    f = np.maximum(1e-3, np.fft.rfftfreq(n, 1 / SR))
    g = 1 / (1 + (lo / f) ** (2 / soft)) / (1 + (f / hi) ** (2 / soft))
    return np.fft.irfft(np.fft.rfft(x) * np.sqrt(g), n)


def env(s, a=.002, d=.2, curve=1.0):
    t = T(s)
    e = np.exp(-np.maximum(0, t - a) / d * curve)
    e[t < a] = t[t < a] / a
    k = min(len(e), int(.006 * SR))
    e[-k:] *= np.linspace(1, 0, k)
    return e


def sweep(s, f0, f1, k=6.0):
    t = T(s)
    f = f1 + (f0 - f1) * np.exp(-t * k)
    return np.sin(2 * np.pi * np.cumsum(f) / SR)


def tone(s, f, shape='sin', ph=0.0):
    p = np.cumsum(np.broadcast_to(f, (int(s * SR),))) / SR + ph
    if shape == 'sin':
        return np.sin(2 * np.pi * p)
    q = p % 1
    if shape == 'saw':
        return 2 * q - 1
    if shape == 'tri':
        return 4 * np.abs(q - .5) - 1
    return np.where(q < .5, 1.0, -1.0)


def sat(x, k=2.0): return np.tanh(x * k) / math.tanh(k)


def pad(x, s):
    n = int(s * SR)
    return np.r_[x, np.zeros(max(0, n - len(x)))][:max(n, len(x))]


def add(base, x, at=0.0, g=1.0):
    i = int(at * SR)
    j = min(len(base), i + len(x))
    if j > i:
        base[i:j] += x[:j - i] * g
    return base


def verb(x, s=.8, lo=200, hi=5000, wet=.25, tail=True):
    n = int(s * SR)
    ir = band(R.normal(0, 1, n), lo, hi) * np.exp(-np.arange(n) / SR / (s / 5.5))
    ir /= np.sqrt((ir ** 2).sum())
    m = len(x) + n
    y = np.fft.irfft(np.fft.rfft(x, m) * np.fft.rfft(ir, m), m)
    out = np.r_[x, np.zeros(n)] + y * wet
    return out if tail else out[:len(x)]


def norm(x, peak=.92): return x / max(1e-9, np.abs(x).max()) * peak


def looped(x, fade=.25):
    """Cross-fades the end into the start."""
    k = int(fade * SR)
    a = np.sqrt(np.linspace(0, 1, k))
    y = x[:-k].copy()
    y[:k] = x[:k] * a + x[-k:] * a[::-1]
    return y


def cyc(f, s): return max(1, round(f * s)) / s           # nearest frequency that fits a loop of s seconds


# ------------------------------------------------------------------ guns
def shot(body=95, low=48, crack=.8, thump=1.0, len_=.32, tail=.7, hi=9000, drive=3.0, wet=.35, mid=900):
    s = len_ + .05
    x = noise(s) * env(s, .0004, .018) * crack
    x += band(noise(s), 300, hi) * env(s, .0006, len_ * .22) * 1.1
    x += band(noise(s), 90, mid) * env(s, .001, len_ * .45) * 1.3
    x += sweep(s, body * 3.2, low, 26) * env(s, .001, len_ * .5) * 1.5 * thump
    x = sat(x, drive)
    x = np.r_[x, np.zeros(int(.02 * SR))]
    add(x, band(noise(.03), 1800, 7000) * env(.03, .001, .006), .055, .10)
    return norm(verb(x, tail, 120, 4200, wet))


@snd()
def Pistol(): return shot(110, 62, .9, .7, .20, .55, 10000, 2.6, .28, 1300)
@snd()
def SMG(): return shot(125, 75, .8, .55, .13, .38, 9500, 2.4, .20, 1500)
@snd()
def Rifle(): return shot(100, 52, 1.0, .9, .24, .75, 9500, 3.2, .33, 1000)
@snd()
def LMG(): return shot(88, 46, .9, 1.1, .22, .60, 8000, 3.4, .28, 850)
@snd()
def Minigun(): return shot(120, 66, .7, .8, .10, .30, 8500, 3.0, .18, 1200)
@snd()
def Shotgun(): return shot(80, 38, 1.0, 1.4, .36, .9, 7500, 4.0, .38, 700)
@snd()
def Sniper(): return shot(85, 36, 1.4, 1.5, .42, 1.9, 11000, 4.2, .55, 800)


@snd()
def Cannon():
    x = shot(60, 24, 1.0, 2.0, .7, 2.2, 5200, 5.0, .55, 420)
    return norm(x + np.r_[sweep(1.2, 70, 22, 5) * env(1.2, .002, .35), np.zeros(max(0, len(x) - int(1.2 * SR)))][:len(x)])


@snd()
def Launcher():
    x = band(noise(.4), 80, 1800) * env(.4, .002, .07) + sweep(.4, 260, 60, 18) * env(.4, .002, .09) * 1.4
    return norm(verb(sat(x, 2.5), .6, 100, 2500, .3))


@snd()
def Rocket():
    x = band(noise(1.4), 200, 6500) * env(1.4, .012, .42) + band(noise(1.4), 40, 260) * env(1.4, .004, .30) * 2
    return norm(verb(sat(x, 2.2), 1.2, 100, 3000, .35))


@snd(True)
def RocketFly():
    s = 2.0
    x = band(noise(s + .3), 120, 3800) * (1 + .25 * np.sin(2 * np.pi * 11 * T(s + .3)))
    return norm(looped(x + band(noise(s + .3), 40, 160) * 1.5, .3), .7)


@snd(True)
def Flame():
    s = 2.4
    n = noise(s + .4)
    a = 1 + .5 * band(noise(s + .4), .5, 18) * 14
    return norm(looped(band(n, 90, 2200) * np.clip(a, .2, 2) + band(noise(s + .4), 1500, 7000) * .22, .4), .75)


@snd(True)
def Cryo():
    s = 2.0
    x = band(noise(s + .3), 2200, 12000) * .8 + band(noise(s + .3), 300, 900) * .4
    return norm(looped(x, .3), .6)


@snd()
def Railgun():
    s = 1.3
    c = tone(.16, np.linspace(300, 2600, int(.16 * SR)), 'saw') * np.linspace(0, 1, int(.16 * SR)) ** 2 * .35
    x = noise(s) * env(s, .0005, .03) + sweep(s, 1900, 60, 13) * env(s, .001, .22) * 1.5 + band(noise(s), 60, 700) * env(s, .001, .25) * 1.4
    x += tone(s, 48) * env(s, .002, .5) * .8
    y = np.zeros(int((s + .16) * SR))
    add(y, c)
    add(y, sat(x, 3.2), .15)
    return norm(verb(y, 1.6, 150, 6000, .45))


@snd()
def Tesla():
    s = .5
    t = T(s)
    g = (R.uniform(0, 1, len(t) // 180 + 1) > .45).repeat(180)[:len(t)]
    x = tone(s, 100, 'saw') * .7 + noise(s) * g * .9 + tone(s, 50, 'sq') * .4
    return norm(verb(band(sat(x * env(s, .001, .13), 3), 180, 9000), .5, 400, 8000, .3))


@snd()
def Laser():
    s = .22
    x = tone(s, 1500 * np.exp(-T(s) * 7) + 320, 'saw') * env(s, .001, .06) + tone(s, 3000 * np.exp(-T(s) * 9) + 600) * env(s, .001, .05) * .6
    return norm(verb(band(x, 250, 9000), .3, 500, 6000, .2), .8)


@snd()
def Plasma():
    s = .6
    x = sweep(s, 900, 90, 11) * env(s, .002, .13) + tone(s, 220 * np.exp(-T(s) * 3), 'saw') * env(s, .004, .10) * .5 + band(noise(s), 400, 5000) * env(s, .001, .05)
    return norm(verb(sat(x, 2.4), .8, 200, 5000, .4))


@snd()
def Swing():
    s = .32
    t = T(s)
    x = band(noise(s), 500, 3200) * np.exp(-((t - .12) / .055) ** 2)
    return norm(x, .6)


@snd()
def Throw():
    s = .3
    t = T(s)
    return norm(band(noise(s), 350, 2200) * np.exp(-((t - .10) / .06) ** 2) + add(np.zeros(len(t)), band(noise(.03), 2500, 7000) * env(.03, .001, .008), 0, .8), .55)


@snd()
def Net():
    x = band(noise(.5), 150, 2600) * env(.5, .002, .08) + tone(.5, 480 * np.exp(-T(.5) * 6)) * env(.5, .002, .1)
    return norm(verb(x, .4, 200, 4000, .25), .8)


@snd()
def RopeShot():
    """Pressurised air, a thump, and rope whirring off the drum."""
    s = .75
    t = T(s)
    puff = band(noise(s), 180, 2600) * env(s, .001, .045) * 1.5 + band(noise(s), 2500, 9000) * env(s, .004, .13) * .45
    thump = sweep(s, 170, 52, 22) * env(s, .001, .07) * 1.5
    whirr = band(noise(s), 700, 3800) * (.5 + .5 * np.sin(2 * np.pi * (46 * t - 9 * t * t))) ** 3 * np.exp(-((t - .22) / .15) ** 2) * .8
    return norm(verb(sat(puff + thump, 2.2) + whirr, .5, 200, 5000, .16), .85)


@snd()
def RopeHit():
    """Grapple bites into something hard."""
    s = .9
    x = bell((1240, 2130, 3310, 4720, 6100), s, .075) * .8 + band(noise(s), 900, 7000) * env(s, .0006, .016) * 1.2 + sweep(s, 190, 70, 30) * env(s, .001, .05) * 1.2
    y = add(np.zeros(int(1.1 * SR)), x)
    add(y, bell((1680, 2790, 4100), .4, .03) * .5, .07, .5)
    add(y, band(noise(.25), 250, 1800) * env(.25, .004, .05), .10, .35)
    return norm(verb(y, .6, 300, 6000, .2), .8)


@snd()
def RopeCut():
    """Rope slipping through hands, a soft slap."""
    s = .42
    x = band(noise(s), 500, 4200) * env(s, .03, .06) * .7
    add(x, band(noise(.2), 140, 1300) * env(.2, .001, .035) + sweep(.2, 150, 70, 20) * env(.2, .001, .04) * .8, .12, 1.0)
    return norm(verb(x, .25, 250, 3500, .1), .6)


@snd()
def RopeSnap():
    """Overloaded: a crack like a whip, the loose ends twang."""
    s = 1.1
    t = T(s)
    x = band(noise(s), 1200, 11000) * env(s, .0004, .014) * 2 + sweep(s, 260, 55, 16) * env(s, .001, .06) * 1.4
    x = x + np.sin(2 * np.pi * (150 * t + 60 * np.exp(-t * 9) / 9 * -1)) * env(s, .002, .20) * .5 * (1 + .4 * np.sin(2 * np.pi * 31 * t))
    return norm(verb(sat(x, 2.4), .9, 200, 6000, .3), .9)


@snd()
def RopeReel():
    """One tooth of the winch."""
    y = np.zeros(int(.14 * SR))
    add(y, click(1900, .006, .05), 0, 1.0)
    add(y, click(1250, .010, .07), .032, .8)
    add(y, band(noise(.1), 300, 1500) * env(.1, .01, .02), .01, .25)
    return norm(y, .5)


@snd()
def RopeCreak():
    """Fibres under load: stick and slip."""
    s = 1.2
    t = T(s)
    f = 62 + 26 * np.sin(2 * np.pi * .9 * t + .6) + 14 * np.sin(2 * np.pi * 2.3 * t)
    ph = np.cumsum(f) / SR
    teeth = (ph % 1.0) ** 6
    x = band(teeth * (.6 + .4 * R.uniform(-1, 1, len(t))), 260, 2600)
    a = np.clip(np.sin(np.pi * t / s), 0, 1) ** .7 * (.55 + .45 * np.sin(2 * np.pi * 1.7 * t + 1))
    return norm(verb(x * a, .3, 200, 3000, .12), .55)


def click(f=2600, d=.010, s=.06, g=1.0):
    return (band(noise(s), f * .5, f * 1.9) * env(s, .0006, d) + tone(s, f * .42) * env(s, .0006, d * 1.4) * .5) * g


@snd()
def Reload():
    y = np.zeros(int(2.0 * SR))
    for at, f, g in ((.16, 1700, .8), (.22, 900, .5), (.98, 1300, .7), (1.05, 700, .9), (1.50, 2300, .7), (1.60, 1500, 1.0)):
        add(y, click(f, .013, .09), at, g)
    add(y, band(noise(.22), 900, 3800) * env(.22, .03, .07), .50, .16)
    return norm(verb(y, .25, 400, 5000, .10), .7)


@snd()
def Dry(): return norm(click(2100, .006), .5)
@snd()
def Equip():
    y = np.zeros(int(.35 * SR))
    add(y, band(noise(.2), 600, 3000) * env(.2, .04, .05), 0, .3)
    add(y, click(1500, .012, .08), .15)
    return norm(y, .6)


@snd()
def Clink():
    y = np.zeros(int(.4 * SR))
    for f, d in ((2300, .07), (3650, .05), (5400, .03)):
        y += tone(.4, f) * env(.4, .0005, d)
    return norm(y, .5)


@snd()
def Mark(): return norm(tone(.07, 1650) * env(.07, .001, .016) + click(3000, .004, .07) * .6, .6)
@snd()
def MarkKill(): return norm(tone(.20, 720) * env(.20, .001, .05) + tone(.20, 1080) * env(.20, .001, .035) + click(1800, .01, .20), .7)


# ------------------------------------------------------------------ explosions, impacts
@snd()
def Explosion():
    s = 1.6
    x = noise(s) * env(s, .0008, .035) + band(noise(s), 60, 1500) * env(s, .002, .22) * 2.2 + sweep(s, 120, 26, 7) * env(s, .002, .42) * 2.4
    db = band(noise(s), 900, 5000) * env(s, .02, .35) * .18 * (R.uniform(0, 1, int(s * SR)) > .7)
    return norm(verb(sat(x + db, 2.8), 2.4, 60, 2400, .55))


@snd()
def ExplosionBig():
    s = 5.0
    x = noise(s) * env(s, .001, .06) + band(noise(s), 25, 600) * env(s, .01, 1.1) * 2.6 + sweep(s, 80, 17, 2.4) * env(s, .004, 1.5) * 2.4
    x += band(noise(s), 200, 2600) * env(s, .15, .8) * .5
    return norm(verb(sat(x, 2.6), 4.5, 30, 1400, .6))


@snd()
def Thunder():
    s = 5.5
    y = np.zeros(int(s * SR))
    add(y, noise(.4) * env(.4, .001, .05), .02, .7)
    for i in range(11):
        at = .05 + i * .31 + R.uniform(0, .2)
        add(y, band(noise(1.8), 28, 420 / (1 + i * .16)) * env(1.8, .02, .45), at, 1.0 / (1 + i * .35))
    return norm(verb(sat(y * 1.6, 1.8), 3.5, 40, 900, .5))


@snd()
def Thud(): return norm(verb(sat(sweep(.4, 150, 42, 18) * env(.4, .001, .09) * 1.6 + band(noise(.4), 100, 1300) * env(.4, .001, .04), 2), .4, 100, 1500, .2), .85)
@snd()
def Slam(): return norm(verb(sat(sweep(.9, 110, 28, 9) * env(.9, .001, .24) * 2 + band(noise(.9), 50, 900) * env(.9, .002, .14) * 1.6, 2.6), 1.0, 60, 1200, .35))
@snd()
def Ink():
    y = np.zeros(int(.5 * SR))
    for i in range(9):
        f = R.uniform(250, 900)
        d = .10
        add(y, tone(d, f * (1 + 1.6 * T(d) / d)) * env(d, .004, .022), R.uniform(0, .22), R.uniform(.4, 1))
    return norm(y + band(noise(.5), 200, 1400) * env(.5, .002, .06) * .8, .75)


@snd()
def Glass():
    y = band(noise(1.1), 1800, 12000) * env(1.1, .0006, .05)
    for i in range(46):
        f = R.uniform(1900, 8800)
        add(y, tone(.3, f) * env(.3, .0005, R.uniform(.015, .06)), abs(R.normal(0, .22)), R.uniform(.05, .35))
    add(y, sweep(.3, 180, 60, 20) * env(.3, .001, .06), 0, .9)
    return norm(verb(y, .6, 800, 8000, .2))


@snd()
def Step():
    x = band(noise(.16), 90, 1500) * env(.16, .001, .018) + sweep(.16, 140, 60, 30) * env(.16, .001, .022) * .9
    add(x, band(noise(.05), 1200, 5000) * env(.05, .002, .009), .035, .35)
    return norm(x, .6)


@snd()
def StepGrass():
    s = .24
    x = band(noise(s), 700, 6500) * np.exp(-((T(s) - .055) / .038) ** 2) * (.5 + .5 * (R.uniform(0, 1, int(s * SR)) > .6))
    return norm(x + sweep(s, 110, 50, 24) * env(s, .002, .03) * .5, .45)


# ------------------------------------------------------------------ doors, tools, interface
@snd()
def Door():
    y = np.zeros(int(.8 * SR))
    add(y, click(900, .012, .08), 0, .8)
    t = T(.45)
    add(y, tone(.45, 260 + 60 * np.sin(2 * np.pi * 3 * t) + 40 * t, 'saw') * env(.45, .08, .16) * .05, .06)
    add(y, band(noise(.2), 80, 700) * env(.2, .002, .03), .48, .9)
    return norm(verb(band(y, 80, 6000), .4, 200, 3000, .15), .6)


@snd()
def DoorSlide():
    s = .7
    x = band(noise(s), 250, 2600) * np.sin(np.pi * T(s) / s) ** 1.5 * .7
    add(x, band(noise(.15), 80, 500) * env(.15, .002, .03), .52, 1.0)
    return norm(verb(x, .4, 200, 3000, .15), .55)


def bell(fs, s, d): return sum(tone(s, f) * env(s, .002, d / (1 + i * .5)) / (1 + i * .7) for i, f in enumerate(fs))


@snd()
def Ding(): return norm(verb(bell((880, 1760, 2640, 3730), 1.6, .5), .8, 400, 5000, .2), .55)
@snd()
def Click(): return norm(click(3300, .004, .04), .4)
@snd()
def Tick(): return norm(click(2400, .005, .04), .4)
@snd()
def UiOpen(): return norm(add(add(np.zeros(int(.22 * SR)), tone(.12, 620) * env(.12, .004, .03)), tone(.14, 930) * env(.14, .004, .035), .06), .35)
@snd()
def UiClose(): return norm(add(add(np.zeros(int(.22 * SR)), tone(.12, 880) * env(.12, .004, .03)), tone(.14, 560) * env(.14, .004, .035), .06), .32)
@snd()
def Deny(): return norm(add(add(np.zeros(int(.3 * SR)), tone(.13, 196, 'sq') * env(.13, .003, .05)), tone(.16, 165, 'sq') * env(.16, .003, .05), .12) * .5, .35)
@snd()
def Beep(): return norm(tone(.12, 1320) * env(.12, .002, .035), .4)
@snd()
def Place(): return norm(verb(sweep(.2, 210, 80, 26) * env(.2, .001, .04) + click(1300, .01, .2) * .7, .25, 200, 3000, .15), .6)
@snd()
def Grab(): return norm(tone(.3, 260 + 480 * T(.3) / .3) * env(.3, .01, .10) + tone(.3, 520 + 960 * T(.3) / .3, 'tri') * env(.3, .01, .06) * .3, .45)
@snd()
def Zap(): return norm(tone(.28, 1500 * np.exp(-T(.28) * 10) + 120, 'saw') * env(.28, .001, .07) + band(noise(.28), 800, 6000) * env(.28, .001, .03), .5)
@snd()
def Scan(): return norm(tone(.09, 1180) * env(.09, .003, .02) + tone(.09, 2360) * env(.09, .003, .012) * .4, .4)
@snd()
def Heal(): return norm(verb(bell((523, 784, 1046), .9, .28) + band(noise(.9), 2500, 8000) * env(.9, .05, .10) * .10, .8, 400, 5000, .3), .5)
@snd()
def Hurt():
    s = .34
    f = 170 * np.exp(-T(s) * 2.2) + 14 * np.sin(2 * np.pi * 31 * T(s))
    x = band(tone(s, f, 'saw'), 200, 2100) * env(s, .012, .09) + band(noise(s), 500, 2400) * env(s, .01, .05) * .35
    return norm(verb(sweep(s, 120, 50, 22) * env(s, .001, .05) * .9 + x, .25, 200, 2500, .12), .65)


@snd()
def AlertInfo(): return norm(verb(add(add(np.zeros(int(.7 * SR)), bell((660, 1320), .5, .12)), bell((880, 1760), .6, .16), .11), .5, 400, 5000, .2), .45)
@snd()
def AlertWarn(): return norm(verb(sum(add(np.zeros(int(.9 * SR)), tone(.16, 587, 'tri') * env(.16, .006, .07), i * .22) for i in range(3)), .4, 300, 4000, .2), .5)
@snd()
def AlertDanger():
    y = np.zeros(int(1.5 * SR))
    for i in range(3):
        d = .36
        add(y, band(tone(d, 420 + 260 * np.sin(np.pi * T(d) / d), 'saw'), 200, 4200) * np.sin(np.pi * T(d) / d) ** .5, i * .42)
    return norm(verb(sat(y, 1.6), .8, 200, 3500, .3), .7)


@snd()
def AlertResearch(): return norm(verb(sum(add(np.zeros(int(1.6 * SR)), bell((f, f * 2, f * 3.01), 1.0, .30), i * .09) for i, f in enumerate((523, 659, 784, 1046))), 1.2, 400, 6000, .35), .5)


def radio(x): return band(sat(x + band(noise(len(x) / SR), 400, 3000)[:len(x)] * .22, 2.5), 450, 2700)


@snd()
def RadioBlip():
    y = np.zeros(int(.8 * SR))
    add(y, noise(.10) * env(.10, .002, .03), 0, .5)
    for i in range(3):
        add(y, tone(.05, 1050 + 180 * (i % 2)) * env(.05, .003, .03), .12 + i * .09)
    add(y, noise(.16) * env(.16, .01, .05), .52, .45)
    return norm(radio(y), .5)


# ------------------------------------------------------------------ the ink
def voice(s, f, formants, breath=.12, vib=5.0, dep=.012, seed=0, shape='saw'):
    r = np.random.RandomState(seed)
    t = T(s)
    v = 1 + dep * np.sin(2 * np.pi * cyc(vib, s) * t + r.uniform(0, 6)) + dep * .8 * np.sin(2 * np.pi * cyc(vib * .37, s) * t + r.uniform(0, 6))
    x = tone(s, f * v, shape, r.uniform(0, 1)) + breath * r.uniform(-1, 1, len(t))
    y = np.zeros(len(t))
    for c, w, g in formants:
        y += band(x, c - w, c + w, .5) * g
    return y


AH, OO, EE = ((700, 110, 1.0), (1150, 130, .6), (2500, 200, .25)), ((330, 80, 1.0), (760, 110, .45), (2300, 200, .08)), ((290, 70, .9), (2200, 200, .5), (3000, 260, .3))


@snd(True)
def TrollDocile():
    s = 8.0
    t = T(s)
    y = sum(voice(s, cyc(f, s), OO, .08, 4.2, .010, i) for i, f in enumerate((98, 98.7, 146.8)))
    y *= .55 + .45 * np.sin(2 * np.pi * t / s * 2 - 1.2)
    return norm(verb(np.r_[y, y], 1.5, 150, 2200, .4, False)[len(y):], .6)


@snd(True)
def TrollHostile():
    s = 5.0
    t = T(s)
    y = sum(voice(s, cyc(f, s), AH, .35, 7.5, .05, 20 + i) for i, f in enumerate((82, 87.3, 123.5)))
    laugh = np.clip(np.sin(2 * np.pi * cyc(5.4, s) * t), 0, 1) ** .7
    y = sat(y * (.35 + .9 * laugh), 4.0) * (.6 + .4 * np.sin(2 * np.pi * t / s * 3))
    return norm(verb(np.r_[y, y], .9, 150, 3000, .3, False)[len(y):], .75)


@snd(True)
def TrollReformed():
    s = 9.0
    t = T(s)
    g = 1 + .22 * np.sin(2 * np.pi * t / s * 2) - .10 * np.sin(2 * np.pi * t / s)
    y = sum(voice(s, cyc(f, s), OO, .10, 5.2, .02, 40 + i, 'tri') * a for i, (f, a) in enumerate(((220, 1), (233.1, .5), (110, .9))))
    y = y * np.clip(np.sin(2 * np.pi * t / s * 2 + .4) * .7 + .5, 0, 1.2) * g
    return norm(verb(np.r_[y, y], 2.4, 200, 2600, .55, False)[len(y):], .55)


@snd(True)
def TrollTangled():
    s = 6.0
    t = T(s)
    y = sum(voice(s, cyc(f, s), AH if i % 2 else OO, .5, 6 + i, .07, 60 + i) for i, f in enumerate((41, 43.6, 55, 61.7, 82.4)))
    y = sat(y * (.6 + .4 * np.sin(2 * np.pi * cyc(1.33, s) * t) * np.sin(2 * np.pi * cyc(.5, s) * t)), 5) + band(noise(s), 30, 110) * .9
    return norm(verb(np.r_[y, y], 1.6, 60, 1800, .4, False)[len(y):], .85)


@snd()
def TrollRoar():
    s = 2.6
    t = T(s)
    e = np.clip(t / .18, 0, 1) * np.exp(-np.maximum(0, t - 1.0) / .55)
    y = sum(voice(s, f * (1 + .5 * np.exp(-t * 1.3)), AH, .8, 9, .09, 80 + i) for i, f in enumerate((48, 52, 71, 97)))
    return norm(verb(sat(y * e, 6) + band(noise(s), 60, 900) * e * .7, 2.4, 60, 2200, .5))


@snd()
def TrollTurn():
    s = 1.1
    t = T(s)
    y = sum(voice(s, f * (1 + .9 * t / s), AH, .4, 8, .06, 90 + i) for i, f in enumerate((92, 97, 139)))
    return norm(verb(sat(y * np.clip(t / .5, 0, 1) ** 1.6 * np.clip((s - t) / .12, 0, 1), 5), 1.0, 150, 3500, .4), .8)


@snd()
def TrollDie():
    s = 1.3
    t = T(s)
    y = sum(voice(s, f * np.exp(-t * 1.1), AH, .5, 11, .10, 100 + i) for i, f in enumerate((165, 176, 110)))
    y = sat(y * env(s, .02, .34), 5)
    g = Ink()
    add(y, g, .10, .9)
    return norm(verb(y, 1.2, 120, 2600, .4), .85)


@snd()
def TrollHit():
    y = band(noise(.3), 250, 2600) * env(.3, .001, .03) + sweep(.3, 170, 55, 22) * env(.3, .001, .05) * 1.4
    add(y, Ink()[:int(.25 * SR)], .02, .6)
    return norm(sat(y, 2), .8)


# ------------------------------------------------------------------ machines
def engine(s, f, cyl, rough, lo, hi, sub=.6, whine=0.0, sd=1):
    """Firing pulses with uneven cylinders."""
    r = np.random.RandomState(sd)
    t = T(s)
    f = cyc(f, s)
    y = np.zeros(len(t))
    for c in range(cyl):
        p = (t * f + c / cyl) % 1
        y += np.exp(-p * (9 + r.uniform(-2, 2))) * r.uniform(1 - rough, 1 + rough) * np.sin(2 * np.pi * p * r.uniform(2.6, 4.2))
    x = np.r_[r.normal(0, 1, len(t))]
    y = y / cyl ** .5 + band(x, lo * 2, hi) * .16 * (1 + .6 * np.sin(2 * np.pi * f * t))
    y += tone(s, f * cyl / 2) * sub * .5 + tone(s, f) * sub * .4
    if whine:
        y += tone(s, cyc(f * 19, s)) * whine * .12 + tone(s, cyc(f * 27.3, s)) * whine * .07
    return norm(band(sat(y, 2.2), lo, hi), .75)


@snd(True)
def EngineTruck(): return engine(3.0, 22, 6, .35, 40, 2400, .8, .15, 1)
@snd(True)
def EngineSmall(): return engine(2.4, 42, 2, .30, 70, 4200, .5, .1, 2)
@snd(True)
def EngineHeavy(): return engine(3.4, 15, 6, .45, 30, 1900, 1.0, .2, 3)
@snd(True)
def EngineTank():
    x = engine(3.4, 13, 12, .4, 25, 2600, 1.1, .8, 4)
    t = T(3.4)
    return norm(x + band(np.random.RandomState(9).normal(0, 1, len(t)), 700, 3500) * .10 * (np.sin(2 * np.pi * cyc(17, 3.4) * t) > .55), .8)


@snd(True)
def EngineHeli():
    s = 3.0
    t = T(s)
    f = cyc(9.67, s)
    p = (t * f) % 1
    chop = np.exp(-((p - .3) / .10) ** 2)
    x = band(np.random.RandomState(5).normal(0, 1, len(t)), 45, 1500) * (.18 + 1.7 * chop) + np.sin(2 * np.pi * 62 * t) * chop * 1.6
    x += tone(s, cyc(1180, s)) * .06 + tone(s, cyc(2350, s)) * .035 + band(np.random.RandomState(6).normal(0, 1, len(t)), 1800, 6500) * .10
    return norm(sat(x, 1.7), .85)


@snd(True)
def EngineHover():
    s = 4.0
    t = T(s)
    x = sum(tone(s, cyc(f, s) * (1 + .003 * np.sin(2 * np.pi * cyc(.75, s) * t + i)), 'tri') / (i + 1) for i, f in enumerate((55, 82.5, 110.6, 165, 221)))
    x = x * (1 + .25 * np.sin(2 * np.pi * cyc(3.5, s) * t)) + band(np.random.RandomState(7).normal(0, 1, len(t)), 120, 1100) * .35
    return norm(sat(x, 1.4), .75)


@snd(True)
def EngineDrone():
    s = 2.0
    t = T(s)
    x = sum(band(tone(s, cyc(f, s), 'saw'), 150, 7000) for f in (182, 187, 193.5, 199)) + band(np.random.RandomState(8).normal(0, 1, len(t)), 900, 5000) * .4
    return norm(x, .5)


@snd(True)
def Generator():
    x = engine(3.0, 25, 4, .15, 45, 1700, .8, 0, 11)
    return norm(x, .6)


@snd(True)
def Hum():
    s = 4.0
    t = T(s)
    return norm(sum(tone(s, cyc(50 * k, s)) / k for k in (1, 2, 3, 5, 7)) * (1 + .12 * np.sin(2 * np.pi * cyc(.5, s) * t)) + tone(s, cyc(880, s)) * .03, .45)


@snd(True)
def Fire():
    s = 6.0
    x = band(noise(s + .5), 60, 700) * .5
    for i in range(130):
        add(x, band(noise(.03), 1200, 7000) * env(.03, .0004, R.uniform(.002, .008)), R.uniform(0, s + .4), R.uniform(.2, 1.4))
    return norm(looped(x, .5), .6)


@snd(True)
def Alarm():
    s = 4.0
    t = T(s)
    f = 430 + 250 * (.5 - .5 * np.cos(2 * np.pi * t / s * 2))
    x = band(tone(s, f, 'saw') + tone(s, f * 1.007, 'saw') * .7, 250, 3200)
    return norm(verb(np.r_[x, x], 1.4, 200, 2500, .35, False)[len(x):], .6)


# ------------------------------------------------------------------ places
@snd(True)
def AmbDay():
    s = 24.0
    L = []
    for ch in range(2):
        w = band(noise(s + 1), 120, 1100) * (.6 + .4 * band(noise(s + 1), .02, .25) * 60).clip(.15, 1.4) * .16
        for i in range(26):
            at, f, k = R.uniform(0, s - 1), R.uniform(2300, 5200), R.randint(2, 7)
            for q in range(k):
                d = R.uniform(.05, .12)
                add(w, tone(d, f * (1 + R.uniform(-.18, .18) * T(d) / d)) * np.sin(np.pi * T(d) / d), at + q * R.uniform(.09, .17), .05 * R.uniform(.2, 1))
        L.append(looped(w, 1.0))
    return norm(np.stack(L, 1), .45)


@snd(True)
def AmbNight():
    s = 24.0
    L = []
    for ch in range(2):
        t = T(s + 1)
        w = band(noise(s + 1), 70, 600) * (.6 + .4 * band(noise(s + 1), .02, .2) * 60).clip(.2, 1.4) * .20
        for f, r in ((4150, 13.1), (4620, 11.7), (3820, 15.3)):
            w += np.sin(2 * np.pi * f * t) * np.clip(np.sin(2 * np.pi * r * t + ch), 0, 1) ** 2 * (np.sin(2 * np.pi * t * R.uniform(.12, .3) + R.uniform(0, 6)) > -.2) * .018
        for i in range(4):
            add(w, verb(voice(2.6, R.uniform(140, 210), OO, .15, 5, .03, 200 + i + ch * 9, 'tri') * np.sin(np.pi * T(2.6) / 2.6) ** 2, 1.5, 200, 1800, .7, False), R.uniform(0, s - 3), .028)
        L.append(looped(w, 1.0))
    return norm(np.stack(L, 1), .42)


@snd(True)
def AmbIndoor():
    s = 14.0
    L = [looped(band(noise(s + 1), 60, 420) * .5 + tone(s + 1, 100) * .05 + tone(s + 1, 120) * .04 + band(noise(s + 1), 1500, 5000) * .025, 1.0) for _ in range(2)]
    return norm(np.stack(L, 1), .22)


@snd(True)
def AmbBasement():
    s = 16.0
    L = []
    for ch in range(2):
        w = band(noise(s + 1), 28, 170) * 1.1
        for i in range(9):
            f = R.uniform(700, 1500)
            add(w, verb(tone(.12, f * (1 + .7 * T(.12) / .12)) * env(.12, .002, .02), 1.4, 300, 3000, .8), R.uniform(0, s - 2), .10)
        for i in range(3):
            add(w, verb(sweep(.6, 160, 70, 6) * env(.6, .002, .12), 1.6, 80, 900, .8), R.uniform(0, s - 3), .14)
        L.append(looped(w, 1.0))
    return norm(np.stack(L, 1), .38)


@snd(True)
def RainLoop():
    s = 9.0
    L = [looped(band(noise(s + .7), 700, 9000) * .5 + band(noise(s + .7), 150, 700) * .35, .7) for _ in range(2)]
    return norm(np.stack(L, 1), .5)


@snd(True)
def WindLoop():
    s = 16.0
    L = []
    for ch in range(2):
        a = (.5 + band(noise(s + 1), .03, .4) * 40).clip(.08, 1.6)
        L.append(looped(band(noise(s + 1), 160, 900) * a + band(noise(s + 1), 900, 1600) * a ** 2 * .3, 1.0))
    return norm(np.stack(L, 1), .5)


# ------------------------------------------------------------------ music
def midi(n): return 440 * 2 ** ((n - 69) / 12)


def piano(n, s=3.0, v=1.0):
    f = midi(n)
    y = np.zeros(int(s * SR))
    for k in range(1, 9):
        y += tone(s, f * k * (1 + .00035 * k * k)) * env(s, .003, 1.5 / (1 + k * .55) * (60 / n) ** 1.2) / k ** 1.35
    return (y + band(noise(s), 800, 3000) * env(s, .001, .008) * .05) * v


def pads(ns, s, hi=1400, sd=0):
    r = np.random.RandomState(sd)
    y = np.zeros((int(s * SR), 2))
    e = np.minimum(1, np.minimum(T(s) / (s * .3), (s - T(s)) / (s * .3)))
    for n in ns:
        for d in (-.06, .0, .07):
            x = tone(s, midi(n + d), 'saw', r.uniform())
            y[:, 0] += x * r.uniform(.5, 1)
            y[:, 1] += tone(s, midi(n - d), 'saw', r.uniform()) * r.uniform(.5, 1)
    for c in range(2):
        y[:, c] = band(y[:, c], 90, hi) * e
    return y


def stereo(x, p=0.0): return np.stack([x * math.sqrt(.5 - p * .5), x * math.sqrt(.5 + p * .5)], 1)


def mixs(base, x, at, g=1.0):
    i = int(at * SR) % len(base)
    n = len(x)
    k = min(n, len(base) - i)
    base[i:i + k] += x[:k] * g
    if n > k:
        base[:min(n - k, len(base))] += x[k:k + len(base)] * g          # wrap around: seamless loop
    return base


def wet2(y, s, lo, hi, w):
    n = int(s * SR)
    out = y.copy()
    for c in range(2):
        ir = band(R.normal(0, 1, n), lo, hi) * np.exp(-np.arange(n) / SR / (s / 5))
        ir /= np.sqrt((ir ** 2).sum())
        z = np.fft.irfft(np.fft.rfft(y[:, c], len(y)) * np.fft.rfft(np.r_[ir, np.zeros(max(0, len(y) - n))][:len(y)], len(y)), len(y))
        out[:, c] += z * w
    return out


@snd(True)
def MusicCalm():
    """Slow piano over warm strings, A minor."""
    bar = 4.8
    ch = [(45, 52, 57, 60, 64), (41, 48, 57, 60, 65), (48, 55, 60, 64, 67), (43, 50, 55, 59, 62)] * 3 + [(41, 48, 57, 60, 64), (43, 50, 59, 62, 65), (45, 52, 57, 60, 64), (45, 52, 57, 59, 64)]
    y = np.zeros((int(bar * len(ch) * SR), 2))
    r = np.random.RandomState(12)
    mel = [76, 74, 72, 71, 72, 69, 67, 64, 65, 67, 69, 72, 71, 69, 67, 64]
    for i, c in enumerate(ch):
        mixs(y, pads(c[1:4], bar * 1.5, 900, i), i * bar - bar * .2, .035)
        mixs(y, stereo(piano(c[0], 4.5, .8), -.2), i * bar, .20)
        for k, n in enumerate((c[1], c[2], c[3], c[4], c[3], c[2])):
            if r.rand() < .82:
                mixs(y, stereo(piano(n, 3.2, .45), r.uniform(-.3, .3)), i * bar + (k + .5) * bar / 6.5, .14)
        if i % 4 != 3 or r.rand() < .5:
            mixs(y, stereo(piano(mel[i], 4.0, .8), .25), i * bar + bar * .02, .22)
            if r.rand() < .6:
                mixs(y, stereo(piano(mel[(i + 1) % 16] + (12 if r.rand() < .2 else 0), 3.5, .5), .3), i * bar + bar * .55, .17)
    return norm(wet2(y, 3.2, 200, 4500, .30), .6)


@snd(True)
def MusicNight():
    """Low strings that never settle."""
    bar = 9.0
    ch = [(33, 45, 52, 56), (32, 44, 51, 57), (33, 45, 53, 56), (31, 43, 50, 58)]
    y = np.zeros((int(bar * len(ch) * 2 * SR), 2))
    r = np.random.RandomState(31)
    for i in range(8):
        c = ch[i % 4]
        mixs(y, pads(c, bar * 1.6, 520, 50 + i), i * bar - 2, .05)
        for k in range(2):
            mixs(y, stereo(piano(r.choice([68, 75, 76, 80, 63]), 5, .5), r.uniform(-.6, .6)), i * bar + r.uniform(0, bar), .09)
        mixs(y, stereo(voice(4.0, midi(c[1]), OO, .1, 4.5, .02, 70 + i, 'tri') * np.sin(np.pi * T(4.0) / 4) ** 2, r.uniform(-.5, .5)), i * bar + 3, .10)
    return norm(wet2(y, 4.5, 120, 2800, .5), .55)


def kick(g=1.0): return sat(sweep(.45, 150, 40, 22) * env(.45, .001, .12) * 1.5 + click(1200, .004, .45) * .3, 1.8) * g
def tom(f): return sweep(.6, f * 1.5, f, 16) * env(.6, .001, .16) + band(noise(.6), 100, 900) * env(.6, .001, .03) * .4
def snare(): return band(noise(.35), 700, 8000) * env(.35, .001, .055) + sweep(.35, 260, 170, 25) * env(.35, .001, .04) * .8


@snd(True)
def MusicBattle():
    """War drums, driven bass, brass stabs."""
    bpm = 126
    b = 60 / bpm
    bars = 16
    y = np.zeros((int(b * 4 * bars * SR), 2))
    root = [38, 38, 41, 36, 38, 38, 43, 41] * 2
    for i in range(bars):
        t0 = i * 4 * b
        for k in (0, .75, 1.5, 2, 2.75, 3.5):
            mixs(y, stereo(kick()), t0 + k * b, .55 if k in (0, 2) else .32)
        for k in (1, 3):
            mixs(y, stereo(snare(), .1), t0 + k * b, .30)
        for k in range(16):
            mixs(y, stereo(band(noise(.06), 5000, 12000) * env(.06, .001, .012 if k % 4 else .02), .35), t0 + k * b / 4, .10 if k % 2 else .16)
        for k in range(8):
            n = root[i] + (12 if k in (3, 6) else 0)
            x = band(tone(b * .5, midi(n), 'saw') + tone(b * .5, midi(n) * 1.004, 'saw'), 40, 700) * env(b * .5, .004, .16)
            mixs(y, stereo(sat(x, 2)), t0 + k * b / 2, .26)
        if i % 2 == 0:
            for n in (0, 7, 12, 15):
                mixs(y, stereo(band(tone(b * 2.5, midi(root[i] + 12 + n), 'saw'), 200, 2600) * env(b * 2.5, .05, .55), (n - 6) / 14), t0, .10)
        if i % 4 == 3:
            for k, f in enumerate((180, 150, 120, 95, 95, 80)):
                mixs(y, stereo(tom(f), (k - 3) / 5), t0 + (2.5 + k * .25) * b, .42)
    return norm(sat(wet2(y, 1.4, 150, 4000, .16) * 1.3, 1.2), .72)


@snd(True)
def Jukebox():
    """A cheerful little swing number from an old record."""
    bpm = 148
    b = 60 / bpm
    prog = [(48, (52, 55, 58)), (53, (57, 60, 63)), (48, (52, 55, 58)), (48, (52, 55, 58)), (53, (57, 60, 63)), (54, (57, 60, 63)), (48, (52, 55, 60)), (57, (61, 64, 67)), (50, (53, 57, 60)), (55, (59, 62, 65)), (48, (52, 55, 58)), (55, (59, 62, 65))] * 2
    y = np.zeros((int(b * 4 * len(prog) * SR), 2))
    r = np.random.RandomState(8)
    sw = lambda k: (k // 2 + (.66 if k % 2 else 0)) * b
    sc = [60, 63, 64, 65, 67, 70, 72, 75, 76]
    p = 4
    for i, (ro, c) in enumerate(prog):
        t0 = i * 4 * b
        for k, n in enumerate((ro - 12, c[0] - 12, c[1] - 12, c[2] - 13)):
            mixs(y, stereo(band(tone(b, midi(n), 'tri'), 40, 900) * env(b, .006, .22), -.1), t0 + k * b, .5)
        for k in (1, 3):
            for n in c:
                mixs(y, stereo(piano(n, 1.0, .5) * env(1.0, .001, .10), -.3), t0 + k * b, .15)
        for k in range(8):
            mixs(y, stereo(band(noise(.09), 3500, 11000) * env(.09, .002, .02 + .02 * (k % 2 == 0)), .3), t0 + sw(k), .10)
        for k in range(8):
            if r.rand() < .62:
                p = int(np.clip(p + r.choice([-2, -1, -1, 1, 1, 2]), 0, 8))
                d = b * (.9 if r.rand() < .3 else .55)
                v = 1 + .006 * np.sin(2 * np.pi * 5.5 * T(d))
                x = band(tone(d, midi(sc[p]) * v, 'saw') * .6 + tone(d, midi(sc[p]) * v, 'sq') * .4, 350, 2600) * env(d, .02, .20)
                mixs(y, stereo(x, .15), t0 + sw(k), .20)
    m = wet2(y, .8, 300, 3500, .18).mean(1)
    m = band(sat(m, 1.4), 220, 3800) + band(R.normal(0, 1, len(m)), 1500, 6000) * .012
    for i in range(160):
        add(m, click(2600, .002, .01), R.uniform(0, len(m) / SR - .1), R.uniform(.01, .05))
    return norm(m, .7)


# ------------------------------------------------------------------ the cat
def _voice(s, f, form, breath=.03):
    """A throat: harmonics of f(t) through formants that move with time."""
    t = T(s)
    ph = 2 * np.pi * np.cumsum(f) / SR
    y = np.zeros_like(t)
    for k in range(1, 15):
        fk = f * k
        a = sum(g * np.exp(-((fk - c) / w) ** 2) for c, w, g in form(t))
        y += a * np.sin(ph * k + .3 * k) / k ** .35
    y /= np.abs(y).max()
    return y + band(R.normal(0, 1, len(t)), 1500, 7000) * breath


@snd()
def CatMeow():
    s = .78
    t = T(s) / s
    f = 480 + 330 * np.sin(np.pi * np.clip(t * 1.15, 0, 1)) ** 1.2 - 90 * t + 9 * np.sin(2 * np.pi * 6.5 * t * s)
    y = _voice(s, f, lambda _: ((700 + 900 * np.sin(np.pi * t) ** 2, 420, 1.0), (2300 + 700 * np.sin(np.pi * t), 600, .55), (4200, 900, .16)))
    return norm(y * np.sin(np.pi * t ** .62) ** .8, .62)


@snd()
def CatPurr():
    s = 3.2
    t = T(s)
    y = np.zeros(len(t))
    at, k = 0.0, 0
    while at < s - .06:
        breath_in = (at % 1.6) < .72
        p = band(noise(.045), 60, 420 if breath_in else 620) * env(.045, .004, .012)
        add(y, p, at, (.62 if breath_in else 1.0) * R.uniform(.8, 1.0))
        at += (1 / 24.0 if breath_in else 1 / 27.0) * R.uniform(.96, 1.04)
        k += 1
    y += band(R.normal(0, 1, len(t)), 90, 500) * .02
    return norm(y * np.minimum(1, np.minimum(t / .35, (s - t) / .5)), .55)


@snd()
def CatHiss():
    s = 1.05
    t = T(s) / s
    y = band(noise(s), 2300, 11000) * 1.0 + band(noise(s), 700, 1800) * .18
    e = np.minimum(1, t / .05) * (1 - t) ** .7 * (1 + .25 * band(R.normal(0, 1, len(t)), 5, 40) * 6)
    y = y * e
    f = 210 + 60 * (1 - t)
    y += _voice(s, f, lambda _: ((900, 500, 1.0), (1900, 600, .6)), 0) * np.exp(-((t - .10) / .10) ** 2) * .20
    return norm(y, .7)


# ------------------------------------------------------------------ games in the office
@snd()
def PoolHit():
    y = np.zeros(int(.16 * SR))
    for f, d, a in ((2150, .012, 1.0), (3400, .009, .7), (5200, .006, .45), (7900, .004, .3)):
        y += tone(.16, f, ph=.1) * env(.16, .0004, d) * a
    y += band(noise(.16), 1500, 9000) * env(.16, .0003, .0025) * .9
    return norm(y, .72)


@snd()
def PoolRail():
    y = tone(.22, 145) * env(.22, .003, .035) + band(noise(.22), 80, 700) * env(.22, .003, .022) * .7
    return norm(y, .5)


@snd()
def PoolCue():
    y = tone(.12, 620) * env(.12, .0005, .008) + tone(.12, 1450) * env(.12, .0005, .005) * .6 + band(noise(.12), 600, 5000) * env(.12, .0004, .004)
    return norm(y, .6)


@snd()
def PoolPocket():
    y = np.zeros(int(.75 * SR))
    add(y, band(noise(.2), 90, 900) * env(.2, .002, .03), 0, 1.0)
    for i, at in enumerate((.10, .19, .26, .33)):
        add(y, tone(.1, 1900 + 90 * i) * env(.1, .0005, .008) * .5 + band(noise(.1), 200, 2500) * env(.1, .001, .012), at, .55 - .1 * i)
    r = band(noise(.4), 120, 600) * np.linspace(1, 0, int(.4 * SR)) ** 1.5
    add(y, r, .30, .35)
    return norm(y, .6)


def _chip(s, f0, f1, shape='sq', d=.08, k=9.0):
    t = T(s)
    f = f1 + (f0 - f1) * np.exp(-t * k)
    return band(tone(s, f, shape), 120, 9000) * env(s, .001, d)


@snd()
def ArcShot(): return norm(_chip(.16, 1900, 380, 'sq', .05, 16), .32)


@snd()
def ArcBoom():
    y = band(np.repeat(R.uniform(-1, 1, int(.32 * SR / 12) + 1), 12)[:int(.32 * SR)], 80, 6000) * env(.32, .001, .08)
    return norm(y + _chip(.32, 420, 60, 'sq', .08, 12) * .5, .42)


@snd()
def ArcHurt():
    y = band(np.repeat(R.uniform(-1, 1, int(.8 * SR / 26) + 1), 26)[:int(.8 * SR)], 50, 3500) * env(.8, .001, .22)
    return norm(y + _chip(.8, 300, 40, 'saw', .2, 5) * .8, .5)


def _tune(notes, step, shape='sq'):
    y = np.zeros(int((len(notes) * step + .25) * SR))
    for i, n in enumerate(notes):
        if n:
            add(y, band(tone(step * 1.6, midi(n), shape), 150, 7000) * env(step * 1.6, .002, step * .55), i * step, 1.0)
    return y


@snd()
def ArcStart(): return norm(_tune([60, 64, 67, 72, 0, 67, 72, 76], .085), .36)


@snd()
def ArcOver(): return norm(_tune([64, 63, 62, 61, 60, 0, 55, 0, 48], .13, 'tri') + 0, .45)


@snd()
def ArcWave(): return norm(_tune([72, 76, 79, 84], .06), .32)


@snd()
def RangeUp():
    y = np.zeros(int(.4 * SR))
    add(y, band(noise(.1), 300, 4000) * env(.1, .001, .012), 0, .7)
    add(y, tone(.3, 310) * env(.3, .001, .05) + tone(.3, 790) * env(.3, .001, .03) * .6 + band(noise(.3), 500, 6000) * env(.3, .001, .01), .09, 1.0)
    return norm(y, .5)


@snd()
def RangeHit():
    y = np.zeros(int(.7 * SR))
    for f, d, a in ((1240, .13, 1.0), (2015, .10, .8), (3160, .07, .6), (4720, .05, .4), (6900, .03, .25)):
        y += tone(.7, f * 1.0, ph=.2) * env(.7, .0006, d) * a
    y += band(noise(.7), 900, 9000) * env(.7, .0004, .006) * 1.2
    return norm(y, .6)


@snd()
def RangeBuzz():
    y = tone(.55, 196, 'saw') + tone(.55, 247, 'saw') * .8
    y = band(y, 180, 3500) * np.minimum(1, np.minimum(T(.55) / .01, (.55 - T(.55)) / .05))
    return norm(y, .42)



def write(name, x):
    x = np.asarray(x)
    if x.ndim == 1:
        x = x[:, None]
    q = (np.clip(x, -1, 1) * 32767).astype('<i2')
    with wave.open(os.path.join(OUT, f'S_{name}.wav'), 'wb') as w:
        w.setnchannels(q.shape[1])
        w.setsampwidth(2)
        w.setframerate(SR)
        w.writeframes(q.tobytes())
    print('SOUND', name, round(len(q) / SR, 2), 's', 'loop' if name in LOOPS else '', flush=True)


if __name__ == '__main__':
    want = sys.argv[1:]
    for n, fn in J.items():
        if not want or n in want:
            write(n, fn())
    open(os.path.join(OUT, 'loops.txt'), 'w').write('\n'.join(sorted(LOOPS)))
