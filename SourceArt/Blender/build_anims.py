"""Hand-authored activity animations for the Unreal mannequin skeleton, written as .tcan (see UTCEditorLib::BuildAnimation).
A pose is described by where hips, spine, head, hands and feet are; arms and legs are solved with two-bone IK.
Works in Unreal component space: centimetres, +Y forward, +X the character's left, Z up.
Run: python build_anims.py [clip names]"""
import json, math, os, struct, sys
import numpy as np

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
OUT = os.path.join(ROOT, 'Exports', 'Anims')
os.makedirs(OUT, exist_ok=True)
B = json.load(open(os.path.join(ROOT, 'Characters', 'skeleton_manny.json')))
NAMES = [b['name'] for b in B]
PAR = [b['parent'] for b in B]
RP = np.array([b['loc'] for b in B], float)
RQ = np.array([b['rot'] for b in B], float) if 'rot' in B[0] else None
I = {n: i for i, n in enumerate(NAMES)}
pi, sin, cos = math.pi, math.sin, math.cos
TAU = 2 * pi


# ------------------------------------------------------------------ small maths
def V(*a):
    return np.array(a, float)


def unit(v):
    n = np.linalg.norm(v)
    return v / n if n > 1e-9 else v


def rot(axis, deg):
    a = unit(np.array(axis, float))
    t = math.radians(deg)
    K = np.array([[0, -a[2], a[1]], [a[2], 0, -a[0]], [-a[1], a[0], 0]])
    return np.eye(3) + sin(t) * K + (1 - cos(t)) * K @ K


def rx(d): return rot((1, 0, 0), d)
def ry(d): return rot((0, 1, 0), d)
def rz(d): return rot((0, 0, 1), d)


def basis(d, p):
    d = unit(d)
    p = unit(p - d * (p @ d))
    return np.stack([d, p, np.cross(d, p)], 1)


def q2m(q):
    x, y, z, w = q
    return np.array([[1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)], [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)], [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]])


def m2q(m):
    t = np.trace(m)
    if t > 0:
        s = math.sqrt(t + 1) * 2
        q = [(m[2, 1] - m[1, 2]) / s, (m[0, 2] - m[2, 0]) / s, (m[1, 0] - m[0, 1]) / s, s / 4]
    else:
        i = int(np.argmax(np.diag(m)))
        j, k = (i + 1) % 3, (i + 2) % 3
        s = math.sqrt(max(1e-12, 1 + m[i, i] - m[j, j] - m[k, k])) * 2
        q = [0, 0, 0, (m[k, j] - m[j, k]) / s]
        q[i], q[j], q[k] = s / 4, (m[j, i] + m[i, j]) / s, (m[k, i] + m[i, k]) / s
    q = np.array(q)
    return q / np.linalg.norm(q)


def noise(t, seed, f=1.0):
    """Smooth loopable wobble, t in 0..1."""
    r = np.random.RandomState(seed)
    return sum(r.uniform(.4, 1) / (k + 1) * sin(TAU * (k + 1) * f * t + r.uniform(0, TAU)) for k in range(3)) / 1.7


def pulse(t, a, b, e=.06):
    """1 between a and b with eased edges."""
    s = lambda x: max(0, min(1, x)) ** 2 * (3 - 2 * max(0, min(1, x)))
    return s((t - a) / e) * (1 - s((t - b) / e))


def mix(a, b, k):
    return a + (b - a) * k


# ------------------------------------------------------------------ reference frames of the limbs
S = {'l': 1.0, 'r': -1.0}
CH = [[j for j in range(len(B)) if PAR[j] == i] for i in range(len(B))]
REF = {}
for s in 'lr':
    sh, el, ha = RP[I[f'upperarm_{s}']], RP[I[f'lowerarm_{s}']], RP[I[f'hand_{s}']]
    REF['ap' + s] = unit(el - (sh + ha) / 2)
    f = RP[I[f'middle_01_{s}']] - ha
    side = RP[I[f'index_01_{s}']] - RP[I[f'pinky_01_{s}']]
    palm = np.cross(unit(f), unit(side)) * (1 if s == 'r' else -1)      # points out of the palm
    # the thumb lies on the palm side
    if (RP[I[f'thumb_03_{s}']] - ha) @ palm < 0:
        palm = -palm
    REF['hb' + s] = basis(f, palm)
WREL = {'rifle': np.array([-0.09268, -0.14915, 0.98091, 0.08353])}
WLOC = V(-7.012, 2.049, 0)
LQ = np.array([0.90028, 0.26262, -0.11087, -0.329])
LPALM = V(7.52, -2.529, 0)
RHQ = {s: q2m(RQ[I[f'hand_{s}']]) if RQ is not None else np.eye(3) for s in 'lr'}


class Pose:
    def __init__(self):
        self.hip = V(0, 0, 0)           # offset of the pelvis
        self.hipR = np.eye(3)
        self.spine = (0, 0, 0)          # pitch forward, twist left, lean left (degrees)
        self.neck = (0, 0, 0)
        self.clav = {'l': 0, 'r': 0}
        self.hand = {}                  # side -> (pos, finger dir, palm dir) or (pos,)
        self.elbow = {'l': V(.55, -.55, -.75), 'r': V(-.55, -.55, -.75)}
        self.foot = {'l': (V(14.1, -1, 8.2), 0, 0), 'r': (V(-14.1, -1, 8.2), 0, 0)}   # ankle, yaw out, pitch
        self.knee = {'l': V(.12, 1, .1), 'r': V(-.12, 1, .1)}
        self.curl = {'l': .25, 'r': .25}
        self.spread = {'l': None, 'r': None}  # per finger curl override
        self.weapon = None              # (pos, yaw, pitch, roll): both hands on a rifle
        self.local = False              # hand targets are relative to the chest

    def solve(self):
        n = len(B)
        D = [np.eye(3)] * n
        P = RP.copy()
        done = set()

        def fk(i):
            p = PAR[i]
            if p >= 0:
                P[i] = P[p] + D[p] @ (RP[i] - RP[p])
                if i not in done:
                    D[i] = D[p]

        def setr(i, m):
            D[i] = m
            done.add(i)
        order = range(n)
        pel = I['pelvis']
        fixed = {}
        for i in order:
            nm = NAMES[i]
            fk(i)
            if i == pel:
                P[i] = RP[i] + self.hip
                setr(i, self.hipR)
            elif nm.startswith('spine_0'):
                k = .2
                a, b, c = self.spine
                setr(i, D[PAR[i]] @ rz(b * k) @ rx(-a * k) @ ry(c * k))
            elif nm in ('neck_01', 'neck_02', 'head'):
                a, b, c = self.neck
                setr(i, D[PAR[i]] @ rz(b / 3) @ rx(-a / 3) @ ry(c / 3))
            elif nm.startswith('clavicle_'):
                s = nm[-1]
                setr(i, D[PAR[i]] @ ry(-S[s] * self.clav[s]))
        self.chest = (P[I['spine_05']].copy(), D[I['spine_05']].copy())
        # weapon hold
        hands = dict(self.hand)
        exact = {}
        if self.weapon is not None:
            pos, yaw, pitch, roll = self.weapon
            Rw = rz(90 + yaw) @ ry(-pitch) @ rx(roll)                   # columns: barrel, right-hand side, up
            Qrel = q2m(WREL['rifle'])
            Rh = Rw @ Qrel.T
            exact['r'] = (np.array(pos, float) - Rh @ WLOC, Rh)
            Rl = Rw @ q2m(LQ)
            exact['l'] = (np.array(pos, float) + Rw @ V(30, -2.6, 2.4) - Rl @ LPALM, Rl)
        for s in 'lr':
            ua, la, ha = I[f'upperarm_{s}'], I[f'lowerarm_{s}'], I[f'hand_{s}']
            a, b = np.linalg.norm(RP[la] - RP[ua]), np.linalg.norm(RP[ha] - RP[la])
            Sh = P[ua]
            if s in exact:
                T, Rh = exact[s]
            elif s in hands:
                T = np.array(hands[s][0], float)
                if self.local:
                    T = self.chest[0] + self.chest[1] @ T
                Rh = None
            else:
                continue
            d = T - Sh
            L = np.linalg.norm(d)
            if L > (a + b) * .995:
                T = Sh + d / L * (a + b) * .995
                d = T - Sh
                L = np.linalg.norm(d)
            pole = self.elbow[s]
            if self.local:
                pole = self.chest[1] @ pole
            u = d / L
            pole = unit(pole - u * (pole @ u))
            x = (a * a - b * b + L * L) / (2 * L)
            h = math.sqrt(max(0, a * a - x * x))
            E = Sh + u * x + pole * h
            mid = (Sh + T) / 2
            pt = E - mid if np.linalg.norm(E - mid) > 1 else pole
            setr(ua, basis(E - Sh, pt) @ basis(RP[la] - RP[ua], REF['ap' + s]).T)
            setr(la, basis(T - E, pt) @ basis(RP[ha] - RP[la], REF['ap' + s]).T)
            P[la], P[ha] = E, T
            if Rh is not None:
                setr(ha, Rh @ RHQ[s].T)
            elif len(hands[s]) >= 3:
                fd, pd = np.array(hands[s][1], float), np.array(hands[s][2], float)
                if self.local:
                    fd, pd = self.chest[1] @ fd, self.chest[1] @ pd
                setr(ha, basis(fd, pd) @ REF['hb' + s].T)
            else:
                setr(ha, D[la])
        for s in 'lr':
            t, c, f, bl = I[f'thigh_{s}'], I[f'calf_{s}'], I[f'foot_{s}'], I[f'ball_{s}']
            a, b = np.linalg.norm(RP[c] - RP[t]), np.linalg.norm(RP[f] - RP[c])
            T, yaw, pit = self.foot[s]
            T = np.array(T, float)
            H = P[t]
            d = T - H
            L = np.linalg.norm(d)
            if L > (a + b) * .998:
                T = H + d / L * (a + b) * .998
                d = T - H
                L = np.linalg.norm(d)
            u = d / L
            pole = self.knee[s]
            pole = unit(pole - u * (pole @ u))
            x = (a * a - b * b + L * L) / (2 * L)
            h = math.sqrt(max(0, a * a - x * x))
            K = H + u * x + pole * h
            setr(t, basis(K - H, pole) @ basis(RP[c] - RP[t], V(0, 1, 0)).T)
            setr(c, basis(T - K, pole) @ basis(RP[f] - RP[c], V(0, 1, 0)).T)
            P[c], P[f] = K, T
            setr(f, rz(-S[s] * yaw) @ rx(pit) if not isinstance(yaw, np.ndarray) else yaw)
            setr(bl, D[f])
        # everything else follows its parent; fingers curl around the palm
        for i in order:
            nm = NAMES[i]
            if i in done or PAR[i] < 0:
                continue
            p = PAR[i]
            D[i] = D[p]
            s = nm[-1]
            if nm[:-5] in ('thumb', 'index', 'middle', 'ring', 'pinky') and nm[-4:-2].isdigit():
                k = int(nm[-3])
                f = nm[:-5]
                hi = I[f'hand_{s}']
                hb = D[hi] @ REF['hb' + s]
                ax = np.cross(hb[:, 0], hb[:, 1])
                c = self.curl[s]
                if self.spread[s] is not None:
                    c = self.spread[s].get(f, c)
                g = (32, 46, 34)[k - 1] * c if f != 'thumb' else (10, 22, 26)[k - 1] * c
                D[i] = rot(ax, g) @ D[p]
        return D, P


def write(name, fn, seconds, fps=30):
    n = int(round(seconds * fps)) + 1
    Rq, H = [], []
    for f in range(n):
        t = f / (n - 1)
        p = fn(t)
        D, P = p.solve()
        Rq.append([m2q(m) for m in D])
        H.append(p.hip)
    Rq = np.array(Rq, np.float32)
    for f in range(1, n):                                               # shortest path between frames
        flip = np.sum(Rq[f] * Rq[f - 1], -1) < 0
        Rq[f][flip] *= -1
    with open(os.path.join(OUT, f'A_{name}.tcan'), 'wb') as o:
        o.write(struct.pack('<iii', n, fps, len(B)))
        for nm in NAMES:
            b = nm.encode()
            o.write(struct.pack('<i', len(b)) + b)
        o.write(Rq.tobytes())
        o.write(np.array(H, np.float32).tobytes())
    print('ANIM', name, n, 'frames', flush=True)


# ------------------------------------------------------------------ building blocks
FWD, BACK, UP, DOWN, LEFT, RIGHT = V(0, 1, 0), V(0, -1, 0), V(0, 0, 1), V(0, 0, -1), V(1, 0, 0), V(-1, 0, 0)
C = {}


def clip(sec):
    def deco(fn):
        C[fn.__name__] = (fn, sec)
        return fn
    return deco


def stand(t, seed=1, sway=1.0):
    p = Pose()
    b = sin(TAU * 2 * t)
    w = noise(t, seed)
    p.hip = V(w * 2.0 * sway, noise(t, seed + 1) * .6, -1.2 - .3 * b)
    p.hipR = rz(w * 2.2 * sway) @ ry(w * 1.3 * sway)
    p.spine = (1.5 + b * .7, -w * 2.5 * sway, -w * 1.8 * sway)
    p.neck = (noise(t, seed + 2) * 3, noise(t, seed + 3) * 9, noise(t, seed + 4) * 2)
    p.foot = {'l': (V(15, 2, 8.2), 9, 0), 'r': (V(-15, -3, 8.2), 12, 0)}
    p.hand = {'l': (V(25 + w, 4 + b * .3, 82), V(.1, .15, -1), V(-1, 0, 0)), 'r': (V(-25 + w, 4 + b * .3, 82), V(-.1, .15, -1), V(1, 0, 0))}
    return p


def sit(t, seed=1, seat=51.0, lean=0.0):
    p = Pose()
    b = sin(TAU * 2 * t)
    p.hip = V(noise(t, seed) * .5, -4, seat + 9.5 - 95.9 + 2.4)
    p.hipR = rx(6 - lean * .2)
    p.spine = (8 + lean + b * .8, noise(t, seed + 1) * 2, noise(t, seed + 2) * 1.2)
    p.neck = (-3 + noise(t, seed + 3) * 3, noise(t, seed + 4) * 8, noise(t, seed + 5) * 2)
    p.foot = {'l': (V(15, 40, 8.2), 8, 0), 'r': (V(-15, 36, 8.2), 8, 0)}
    p.knee = {'l': V(.10, .7, 1), 'r': V(-.10, .7, 1)}
    p.hand = {'l': (V(14, 26, 70), V(-.2, 1, -.25), DOWN), 'r': (V(-14, 26, 70), V(.2, 1, -.25), DOWN)}
    p.elbow = {'l': V(.6, -.7, -.3), 'r': V(-.6, -.7, -.3)}
    return p


# ------------------------------------------------------------------ clips
@clip(8)
def SitIdle(t):
    p = sit(t, 3)
    f = pulse(t, .55, .72, .08)                                         # rubs the chin once
    a = V(-14, 26, 70)
    p.hand['r'] = (mix(a, V(-3, 17, 112), f), mix(V(.2, 1, -.25), V(.35, .1, 1), f), mix(DOWN, V(.2, -1, .2), f))
    p.neck = (p.neck[0] + f * 6, p.neck[1], p.neck[2])
    return p


@clip(6)
def SitType(t):
    p = sit(t, 7, lean=5)
    ty = lambda k, s: max(0, sin(TAU * k * t + s))
    look = pulse(t, .42, .60, .05)                                      # reads something on the desk
    p.neck = (7 + look * 12, -4 + look * 18 + noise(t, 8) * 4, 0)
    p.hand = {'l': (V(11 + noise(t, 9) * 2.0, 46, 83.5 + ty(23, 0) * .7), V(-.12, 1, -.12), DOWN), 'r': (V(-11 + noise(t, 10) * 2.6, 46 + look * 2, 83.5 + ty(19, 1) * .7), V(.12, 1, -.12), DOWN)}
    for s, o in (('l', 0), ('r', 2.1)):
        p.spread[s] = {f: .30 + .30 * max(0, sin(TAU * (9 + 3 * i) * t + o + i * 1.7)) for i, f in enumerate(('index', 'middle', 'ring', 'pinky'))}
    return p


@clip(7)
def SitTalk(t):
    p = sit(t, 11)
    g = .5 + .5 * sin(TAU * 3 * t)
    k = pulse(t, .08, .50, .08)
    k2 = pulse(t, .58, .90, .08)
    p.hand['r'] = (mix(V(-14, 26, 70), V(-21, 38, 98 + 7 * g), k), mix(V(.2, 1, -.25), V(-.1, .9, .5), k), mix(DOWN, V(.45, -.1, .9), k))
    p.hand['l'] = (mix(V(14, 26, 70), V(20, 36, 95 + 6 * (1 - g)), k2), mix(V(-.2, 1, -.25), V(.1, .9, .45), k2), mix(DOWN, V(-.45, -.1, .9), k2))
    p.neck = (-2 + 3 * sin(TAU * 4 * t), 12 * sin(TAU * t) + 5, 4 * sin(TAU * 2 * t))
    p.spine = (6 + 2 * k, 5 * sin(TAU * t), 0)
    return p


@clip(5)
def SitEat(t):
    p = sit(t, 13, seat=48, lean=10)
    k = pulse(t, .22, .40, .11) + pulse(t, .72, .88, .10)
    p.hand['r'] = (mix(V(-9, 47, 88), V(-4.5, 23, 117), k), mix(V(.25, .9, -.4), V(.55, -.35, .55), k), mix(V(.6, -.2, -.6), V(.5, -.8, -.1), k))
    p.hand['l'] = (V(17, 42, 81), V(-.5, .8, 0), DOWN)
    p.curl = {'l': .2, 'r': .75}
    ch = sin(TAU * 11 * t) * (1 - k)
    p.neck = (13 - 6 * k + ch * .9, noise(t, 14) * 7, 0)
    p.spine = (17 + 3 * k, 0, 0)
    return p


@clip(8)
def Sleep(t):
    p = Pose()
    b = sin(TAU * 2 * t)
    p.hip = V(0, -8, -95.9 + 11)
    p.hipR = rz(180) @ rx(90)
    p.spine = (-1.5 + 1.1 * b, 0, 0)
    p.neck = (9, 16, 0)
    p.foot = {'l': (V(-13, -93, 9), rz(180) @ rx(90) @ rx(38) @ rz(-14), 0), 'r': (V(13, -91, 9), rz(180) @ rx(90) @ rx(38) @ rz(14), 0)}
    p.knee = {'l': V(-.3, 0, 1), 'r': V(.3, 0, 1)}
    p.hand = {'l': (V(-7, 10, 24 + 1.4 * b), V(1, -.35, -.1), DOWN), 'r': (V(31, -14, 9), V(.2, -1, 0), DOWN)}
    p.elbow = {'l': V(-1, 0, -.4), 'r': V(1, 0, -.4)}
    p.curl = {'l': .35, 'r': .45}
    return p


@clip(8)
def Wounded(t):
    p = Sleep(t)
    w = noise(t, 21, 2)
    p.neck = (6 + 5 * w, 14 * sin(TAU * t), 0)
    p.spine = (-1.5 + 2.2 * sin(TAU * 3 * t), 2 * w, 0)
    p.hand['l'] = (V(-6, 4 + w, 25 + 1.6 * sin(TAU * 3 * t)), V(1, -.2, -.1), DOWN)
    p.hand['r'] = (V(8, 6, 25 + 1.6 * sin(TAU * 3 * t)), V(-1, -.3, -.1), DOWN)
    return p


@clip(6)
def Talk(t):
    p = stand(t, 31)
    g = sin(TAU * 4 * t)
    a = pulse(t, .04, .44, .08)
    b = pulse(t, .50, .92, .08)
    L0, R0 = p.hand['l'], p.hand['r']
    p.hand['r'] = (mix(R0[0], V(-23, 36, 112 + 5 * g), a), mix(R0[1], V(.05, .9, .45), a), mix(R0[2], V(.5, 0, .85), a))
    p.hand['l'] = (mix(L0[0], V(22, 37, 109 - 5 * g), b), mix(L0[1], V(-.05, .9, .4), b), mix(L0[2], V(-.5, 0, .85), b))
    both = pulse(t, .28, .44, .06)
    p.hand['l'] = (mix(p.hand['l'][0], V(24, 33, 108), both), mix(p.hand['l'][1], V(.1, .9, .4), both), mix(p.hand['l'][2], V(-.4, 0, .9), both))
    p.neck = (-2 + 4 * sin(TAU * 5 * t) * .6, 10 * sin(TAU * t), 5 * sin(TAU * 2 * t))
    p.spine = (2, 5 * sin(TAU * t + 1), 2 * sin(TAU * 2 * t))
    p.curl = {'l': .22, 'r': .22}
    return p


@clip(7)
def TalkCalm(t):
    p = stand(t, 35)
    a = pulse(t, .2, .7, .12)
    p.hand['r'] = (mix(V(-10, 24, 100), V(-19, 34, 106), a), V(.45, .8, .1), mix(V(.6, -.6, 0), V(.4, 0, .9), a))
    p.hand['l'] = (V(8, 23, 99), V(-.7, .6, 0), V(-.2, -.9, .1))
    p.neck = (2 + 3 * sin(TAU * 3 * t), 6 * sin(TAU * t), 2)
    return p


@clip(6)
def Work(t):
    """Standing at a bench, handling small things."""
    p = stand(t, 41, .5)
    p.spine = (13 + noise(t, 42), 5 * sin(TAU * t), 0)
    p.neck = (19 + 3 * noise(t, 43), 8 * sin(TAU * t + .5), 3)
    k = pulse(t, .15, .42, .09)
    q = pulse(t, .60, .85, .09)
    p.hand['r'] = (V(-9 - 14 * k, 43 + 5 * k, 103 + 9 * q + 1.2 * sin(TAU * 9 * t) * (1 - k)), V(.25, .9, -.3), V(.4, -.1, -.9))
    p.hand['l'] = (V(10 + 10 * q, 42 + 4 * q, 104 + 6 * q), V(-.3, .9, -.2), V(-.4, -.1, -.9))
    p.curl = {'l': .55, 'r': .6}
    return p


@clip(6)
def Console(t):
    p = stand(t, 45, .6)
    p.spine = (7, 4 * sin(TAU * t), 0)
    p.neck = (6 + 9 * pulse(t, .3, .55, .06), 10 * sin(TAU * t), 0)
    a = pulse(t, .1, .26, .05)
    b = pulse(t, .5, .66, .05)
    p.hand['r'] = (V(-14 - 12 * b, 46 + 5 * a, 104 + 12 * a), V(.1, 1, -.05), DOWN)
    p.hand['l'] = (V(14 + 11 * a, 46 + 4 * b, 103 + 7 * b), V(-.1, 1, -.05), DOWN)
    p.spread = {'l': {'index': .1, 'middle': .5, 'ring': .7, 'pinky': .7}, 'r': {'index': .05, 'middle': .55, 'ring': .7, 'pinky': .7}}
    return p


@clip(7)
def Clipboard(t):
    p = stand(t, 47, .7)
    p.hand['l'] = (V(9, 27, 112), V(-.9, .45, .1), V(.1, -.25, .95))
    w = pulse(t, .1, .55, .06)
    p.hand['r'] = (mix(V(-7, 32, 119), V(-22, 12, 96), 1 - w) + V(1.8 * sin(TAU * 16 * t), 0, 1.2 * sin(TAU * 9 * t)) * w, mix(V(-.2, .4, -1), V(.75, .6, -.35), w), mix(V(1, 0, 0), V(.3, -.2, -.9), w))
    p.neck = (24 * w + 2, 5 * w + 14 * (1 - w) * sin(TAU * t), 0)
    p.curl = {'l': .6, 'r': .7}
    return p


@clip(6)
def Farm(t):
    """One knee down, hands in the soil."""
    p = Pose()
    p.hip = V(1, -6 + 1.5 * sin(TAU * 2 * t), -46)
    p.hipR = rx(-12)
    p.spine = (33 + 4 * sin(TAU * 2 * t), 8 * sin(TAU * t), 0)
    p.neck = (6, 10 * sin(TAU * t), 0)
    p.foot = {'l': (V(16, 26, 8.2), 6, 0), 'r': (V(-13, -36, 13), 4, -52)}
    p.knee = {'l': V(.2, 1, .8), 'r': V(-.1, 1, -.2)}
    d = sin(TAU * 4 * t)
    p.hand = {'l': (V(17, 58 + 4 * d, 24 + 3 * d), V(-.2, .7, -.7), V(-.1, -.7, -.6)), 'r': (V(-9, 60 - 5 * d, 22 - 4 * d), V(.1, .7, -.7), V(.1, -.7, -.6))}
    p.elbow = {'l': V(.9, -.3, .1), 'r': V(-.9, -.3, .1)}
    p.curl = {'l': .6, 'r': .7}
    return p


@clip(4)
def Repair(t):
    """Leaning in with a wrench."""
    p = stand(t, 51, .4)
    k = abs(sin(TAU * 2 * t))
    p.hip = V(0, -5, -7)
    p.spine = (19, 7 * sin(TAU * 2 * t), 0)
    p.neck = (15, -6, 4)
    p.foot = {'l': (V(17, 16, 8.2), 8, 0), 'r': (V(-15, -17, 8.2), 16, 0)}
    p.hand['r'] = (V(-7 - 6 * k, 50 - 4 * k, 104 + 13 * k), V(.35, .8, .35 - .5 * k), V(.75, -.35, -.2))
    p.hand['l'] = (V(13, 49, 103), V(-.4, .85, .1), V(-.5, -.3, -.7))
    p.curl = {'l': .7, 'r': 1.0}
    return p


@clip(6)
def Treat(t):
    p = stand(t, 55, .5)
    p.hip = V(0, -7, -4)
    p.spine = (27 + 2 * sin(TAU * t), 5 * sin(TAU * t), 0)
    p.neck = (17, 7 * sin(TAU * t + 1), 0)
    a = pulse(t, .1, .5, .1)
    p.hand['r'] = (V(-12 + 9 * a, 50 + 5 * a, 90 + 3 * sin(TAU * 4 * t)), V(.2, .9, -.35), V(.1, -.3, -.95))
    p.hand['l'] = (V(15 - 6 * (1 - a), 52, 90 + 2 * sin(TAU * 3 * t)), V(-.2, .9, -.35), V(-.1, -.3, -.95))
    p.curl = {'l': .3, 'r': .5}
    return p


@clip(3)
def Salute(t):
    p = stand(t, 61, .3)
    k = pulse(t, .10, .82, .10)
    p.hand['r'] = (mix(V(-25, 4, 82), V(-15.5, 14, 164), k), mix(V(-.1, .15, -1), V(.72, .10, .62), k), mix(RIGHT * -1, V(.25, .2, -.95), k))
    p.elbow['r'] = mix(V(-.55, -.55, -.75), V(-1, .1, -.25), k)
    p.curl = {'l': .4, 'r': .06}
    p.neck = (-2, 0, 0)
    p.spine = (-3, 0, 0)
    return p


@clip(5)
def Cower(t):
    p = Pose()
    s = noise(t, 65, 5) * .8
    p.hip = V(s * .5, -13, -58)
    p.hipR = rx(-14)
    p.spine = (46 + 3 * sin(TAU * 3 * t), s, 0)
    p.neck = (22 + s * 2, 7 * sin(TAU * t), 0)
    p.foot = {'l': (V(13, 6, 8.6), 6, 0), 'r': (V(-13, 3, 8.6), 6, 0)}
    p.knee = {'l': V(.25, 1, .7), 'r': V(-.25, 1, .7)}
    p.local = True
    p.hand = {'l': (V(8 + s, 9, 27), V(-.65, -.45, .6), V(-.2, -.7, -.6)), 'r': (V(-8 + s, 9, 27), V(.65, -.45, .6), V(.2, -.7, -.6))}
    p.elbow = {'l': V(.75, .75, -.1), 'r': V(-.75, .75, -.1)}
    p.curl = {'l': .45, 'r': .45}
    return p


@clip(3)
def Panic(t):
    p = stand(t, 67, 2)
    s = sin(TAU * 4 * t)
    p.hip = V(3 * s, 0, -4)
    p.spine = (8, 14 * s, 0)
    p.neck = (-6, 36 * sin(TAU * 2 * t), 0)
    p.hand = {'l': (V(17 + 3 * s, 22, 152 - 5 * s), V(-.3, .2, .95), V(-.3, .9, 0)), 'r': (V(-17 + 3 * s, 22, 152 + 5 * s), V(.3, .2, .95), V(.3, .9, 0))}
    p.elbow = {'l': V(1, .1, -.5), 'r': V(-1, .1, -.5)}
    p.curl = {'l': .15, 'r': .15}
    return p


@clip(6)
def Drive(t):
    p = sit(t, 71, seat=45, lean=-9)
    a = 7 * noise(t, 72, 1)
    c, s = cos(math.radians(a)), sin(math.radians(a))
    for k, x in (('l', 17), ('r', -17)):
        p.hand[k] = (V(x * c, 47, 84 + x * s), V(-.35 * S[k], .55, .75), V(-.75 * S[k], .1, -.45))
    p.curl = {'l': .9, 'r': .9}
    p.neck = (2, 9 * noise(t, 73), 0)
    p.foot = {'l': (V(17, 58, 10), 6, 14), 'r': (V(-10, 62, 11), 4, 20)}
    return p


@clip(5)
def Gunner(t):
    p = stand(t, 75, .6)
    p.spine = (9, 0, 0)
    p.hand = {'l': (V(11, 43, 118), V(-.1, .8, .5), V(-.8, .1, -.4)), 'r': (V(-11, 43, 118), V(.1, .8, .5), V(.8, .1, -.4))}
    p.curl = {'l': 1, 'r': 1}
    p.neck = (3, 5 * noise(t, 76), 0)
    p.foot = {'l': (V(19, 13, 8.2), 10, 0), 'r': (V(-18, -15, 8.2), 16, 0)}
    return p


@clip(2.4)
def Cheer(t):
    p = stand(t, 81, .5)
    j = abs(sin(TAU * 2 * t))
    p.hip = V(0, 0, -5 + 5 * j)
    p.hand = {'l': (V(24, 14, 186 + 9 * j), V(-.1, .1, 1), V(-.3, 1, 0)), 'r': (V(-24, 14, 183 + 12 * j), V(.1, .1, 1), V(.3, 1, 0))}
    p.elbow = {'l': V(1, .1, -.3), 'r': V(-1, .1, -.3)}
    p.curl = {'l': 1, 'r': 1}
    p.neck = (-9, 5 * sin(TAU * t), 0)
    p.spine = (-4, 0, 4 * sin(TAU * t))
    return p


@clip(8)
def Think(t):
    p = stand(t, 85)
    p.hand['r'] = (V(-5, 19, 146 + .6 * sin(TAU * 2 * t)), V(.35, -.05, 1), V(.35, -.9, .1))
    p.hand['l'] = (V(-11, 21, 116), V(-.95, .3, -.1), V(0, -.3, .95))
    p.elbow['r'] = V(-.35, .25, -1)
    p.curl = {'l': .5, 'r': .75}
    p.spread['r'] = {'index': .25, 'middle': .85, 'ring': .95, 'pinky': .95}
    p.neck = (7 + 3 * noise(t, 86), 9 * sin(TAU * t), 4)
    return p


@clip(8)
def CrossArms(t):
    p = stand(t, 91)
    b = .6 * sin(TAU * 2 * t)
    p.hand = {'r': (V(14, 21.5, 117 + b), V(.92, .05, .35), V(-.1, -1, .1)), 'l': (V(-13, 25.5, 113 + b), V(-.95, -.15, .1), V(0, -1, 0))}
    p.elbow = {'l': V(.75, .1, -.75), 'r': V(-.75, .1, -.75)}
    p.curl = {'l': .4, 'r': .4}
    p.neck = (1, 15 * sin(TAU * t) * abs(sin(TAU * t)), 2)
    return p


@clip(8)
def Lean(t):
    p = stand(t, 95, .4)
    p.hip = V(0, -9, -4)
    p.hipR = rx(7)
    p.foot = {'l': (V(13, 20, 8.2), 8, 0), 'r': (V(-4, 24, 8.2), -6, 0)}
    p.hand = {'l': (V(17, 12, 92), V(-.5, .5, -.7), V(-.6, -.7, 0)), 'r': (V(-17, 12, 92), V(.5, .5, -.7), V(.6, -.7, 0))}
    p.neck = (4, 14 * sin(TAU * t), 0)
    return p


@clip(2.4)
def Pushups(t):
    p = Pose()
    k = .5 - .5 * cos(TAU * t)                                          # 0 up, 1 down
    a = mix(17, 5, k)
    p.hipR = rx(-90 + a)
    p.hip = V(0, -26, -95.9 + mix(38, 19, k))
    p.neck = (-22, 0, 0)
    p.foot = {'l': (V(10, -112, 11), rx(-62), 0), 'r': (V(-10, -112, 11), rx(-62), 0)}
    p.knee = {'l': V(0, 0, -1), 'r': V(0, 0, -1)}
    p.hand = {'l': (V(27, 27, 4), FWD, DOWN), 'r': (V(-27, 27, 4), FWD, DOWN)}
    p.elbow = {'l': V(.8, -.7, .5), 'r': V(-.8, -.7, .5)}
    p.curl = {'l': .05, 'r': .05}
    return p


@clip(3)
def Wave(t):
    p = stand(t, 101)
    k = pulse(t, .08, .88, .10)
    w = sin(TAU * 4 * t)
    p.hand['r'] = (mix(V(-25, 4, 82), V(-33 + 7 * w, 16, 163), k), mix(V(-.1, .15, -1), V(-.1 + .35 * w, .1, 1), k), mix(V(1, 0, 0), V(0, 1, 0), k))
    p.elbow['r'] = V(-1, -.1, -.6)
    p.curl['r'] = .08
    p.neck = (-2, -6 * k, -4 * k)
    return p


@clip(6)
def Point(t):
    p = stand(t, 105)
    k = pulse(t, .08, .46, .08)
    p.hand['r'] = (mix(V(-19, 30, 104), V(-17, 63, 123), k), mix(V(.2, .9, .1), V(.05, 1, -.12), k), mix(V(.6, -.2, -.6), V(.55, 0, -.8), k))
    p.spread['r'] = {'index': .03, 'middle': .9, 'ring': .95, 'pinky': .95}
    p.hand['l'] = (V(20, 13, 98), V(-.5, .35, -.75), V(-.8, -.5, 0))
    p.neck = (5, -9 * k + 12 * (1 - k) * sin(TAU * t), 0)
    p.spine = (6 * k + 2, 7 * k, 0)
    return p


@clip(8)
def Pray(t):
    p = stand(t, 111, .4)
    p.neck = (27 + noise(t, 112), 0, 0)
    p.spine = (6, 0, 0)
    p.hand = {'l': (V(5, 25, 96), V(-.8, .5, -.2), V(-.35, -.9, .1)), 'r': (V(-5, 27, 97), V(.8, .5, -.2), V(.35, -.9, .1))}
    p.curl = {'l': .5, 'r': .5}
    return p


@clip(5)
def Cook(t):
    p = stand(t, 115, .6)
    a = TAU * 3 * t
    p.spine = (9, 5 * sin(TAU * t), 0)
    p.neck = (19, 6 * sin(TAU * t), 0)
    p.hand['r'] = (V(-11 + 6 * cos(a), 46 + 5 * sin(a), 118), V(.25, .7, -.6), V(.75, -.3, .1))
    p.hand['l'] = (V(18, 43, 103), V(-.35, .9, 0), V(-.75, -.1, -.4))
    p.curl = {'l': .8, 'r': .9}
    return p


@clip(7)
def Radio(t):
    p = sit(t, 121, lean=7)
    k = pulse(t, .1, .6, .08)
    p.hand['l'] = (mix(V(17, 42, 84), V(11.5, 6, 126), k), mix(V(-.2, 1, 0), V(-.2, -.1, 1), k), mix(DOWN, V(-1, 0, 0), k))
    p.elbow['l'] = V(1, .2, -.5)
    w = sin(TAU * 3 * t)
    p.hand['r'] = (V(-16 + 3 * w, 49, 92 + 5 * pulse(t, .65, .9, .06)), V(.15, 1, .1), DOWN)
    p.neck = (5, 5 * sin(TAU * t), 6 * k)
    p.curl = {'l': .35, 'r': .45}
    return p


@clip(8)
def AtEase(t):
    """Rifle held low and ready."""
    p = stand(t, 131, .9)
    b = .5 * sin(TAU * 2 * t)
    p.weapon = (V(-12, 20, 109 + b), 40 + 2 * noise(t, 132), -34 + noise(t, 133), 12)
    p.elbow = {'l': V(.7, -.2, -.8), 'r': V(-.75, -.4, -.7)}
    p.curl = {'l': .75, 'r': .9}
    p.neck = (0, 24 * sin(TAU * t) * abs(sin(TAU * t)), 0)
    return p


@clip(4)
def Dance(t):
    p = stand(t, 141, 0)
    a = TAU * 4 * t
    s = sin(a)
    p.hip = V(7 * s, 0, -6 - 3 * abs(cos(a)))
    p.hipR = rz(8 * s) @ ry(6 * s)
    p.spine = (4, -13 * s, -9 * s)
    p.neck = (5 * abs(s), 7 * sin(TAU * 2 * t), 6 * s)
    p.hand = {'l': (V(25 + 7 * s, 30, 112 + 15 * sin(a + .8)), V(-.4, .8, .5), V(-.4, .4, -.8)), 'r': (V(-25 + 7 * s, 30, 112 - 15 * sin(a + .8)), V(.4, .8, .5), V(.4, .4, -.8))}
    p.foot = {'l': (V(18, 3, 8.2 + 3.5 * max(0, -s)), 12, -10 * max(0, -s)), 'r': (V(-18, 0, 8.2 + 3.5 * max(0, s)), 12, -10 * max(0, s))}
    p.curl = {'l': .7, 'r': .7}
    return p


@clip(5)
def Carry(t):
    """Both arms under somebody who cannot walk. Only the upper body is used, the legs keep walking."""
    p = stand(t, 151, .3)
    b = sin(TAU * 2 * t)
    p.spine = (-7 + .6 * b, 0, 0)
    p.neck = (12 + noise(t, 152) * 2, -6 + 5 * noise(t, 153), 0)
    p.hand['l'] = (V(23, 45, 107 + .5 * b), V(-.55, .82, .1), V(0, -.1, 1))
    p.hand['r'] = (V(-25, 44, 109 + .5 * b), V(.5, .85, .12), V(0, -.1, 1))
    p.elbow = {'l': V(.6, -.5, -.6), 'r': V(-.6, -.5, -.6)}
    p.curl = {'l': .45, 'r': .45}
    return p


@clip(6)
def Carried(t):
    """Lying in somebody's arms: head and one arm hang down, the knees are held up. The hips are at the height of the origin."""
    p = Sleep(t)
    b = sin(TAU * 2 * t)
    p.hip = V(0, -8, -95.9)
    p.hipR = rz(180) @ rx(90)
    p.spine = (15 + .8 * b, 0, 0)
    p.neck = (-24 + b, 20, 6)
    p.foot = {'l': (V(-9, -62, -27 + b), rz(180) @ rx(18), 0), 'r': (V(9, -58, -31 + b), rz(180) @ rx(14), 0)}
    p.knee = {'l': V(-.12, -.2, 1), 'r': V(.12, -.2, 1)}
    p.hand = {'l': (V(-4, 9, 17 + b), V(1, -.35, -.2), DOWN), 'r': (V(37, 30, -30 + 1.5 * b), V(.15, .1, -1), V(-1, 0, 0))}
    p.elbow = {'l': V(-1, 0, .1), 'r': V(1, 0, -.2)}
    p.curl = {'l': .4, 'r': .35}
    return p


if __name__ == '__main__':
    want = sys.argv[1:]
    for n, (fn, sec) in C.items():
        if not want or n in want:
            write(n, fn, sec)
