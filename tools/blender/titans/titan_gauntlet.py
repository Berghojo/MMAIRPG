"""A jointed iron hand: plates, hinges and pins on the finger bones of the CC0 hand, so an armoured fist keeps the proportions of a real one.

Same frame as `Titan.hand`: wrist at the origin, fingers along -Z, palm towards +X, thumb towards -Y, `size` from wrist to fingertip.
"""

import math

import sculpted_hand
from mathutils import Matrix, Vector

FINGER_WIDTH = (0.135, 0.108, 0.112, 0.106, 0.094)
PALM_SHARE, LONGER = 0.76, 1.36
SECTION = ((-0.5, -0.30), (-0.32, -0.48), (0.32, -0.48), (0.5, -0.30), (0.5, 0.22), (0.34, 0.5), (-0.34, 0.5), (-0.5, 0.22))


class Bone:
    """One link of a finger: origin at its hinge, `d` towards the tip, `back` away from the palm."""

    def __init__(self, a, b, back):
        self.a, self.long = a, (b - a).length
        self.d = (b - a).normalized()
        self.back = (back - self.d * back.dot(self.d)).normalized()
        self.side = self.d.cross(self.back)

    def ring(self, at, wide, high, lift=0.0):
        return [self.a + self.d * at + self.side * x * wide + self.back * (y * high + lift) for x, y in SECTION]

    def matrix(self, at=0.0, lift=0.0):
        m = Matrix((self.side, self.back, self.side.cross(self.back))).transposed().to_4x4()
        return Matrix.Translation(self.a + self.d * at + self.back * lift) @ m


def link(p, plate, trim, core, bone, wide, last):
    """An armoured link with a raised plate on its back, a trimmed edge and two pins."""
    long, start, end = bone.long, wide * 0.30, bone.long + (wide * 0.12 if last else -wide * 0.34)
    p.tube(core, [tuple(bone.a), tuple(bone.a + bone.d * long)], wide * 0.33, 14)
    shapes = [(start, 0.86, 0.90), (start + wide * 0.10, 1.0, 1.02), (end - wide * (0.42 if last else 0.10), 0.98, 1.0), (end, 0.62 if last else 0.86, 0.60 if last else 0.90)]
    p.loft(plate, [bone.ring(at, wide * w, wide * h, -wide * 0.10 if last and k == 3 else 0.0) for k, (at, w, h) in enumerate(shapes)], smooth=False)
    a, b = start + wide * 0.16, end - wide * (0.52 if last else 0.18)
    if b - a < wide * 0.2:
        return
    raised = lambda at, grow: [bone.a + bone.d * at + bone.side * x * wide * grow + bone.back * wide * y for x, y in ((-0.40, 0.46), (0.40, 0.46), (0.31, 0.60), (-0.31, 0.60))]
    p.loft(plate, [raised(a, 0.9), raised(a + wide * 0.06, 1.0), raised(b - wide * 0.06, 1.0), raised(b, 0.9)], smooth=False)
    p.loft(trim, [bone.ring(start + wide * z, wide * 1.09, wide * 1.12) for z in (0.03, 0.15)], smooth=False)
    for x in (-1, 1):
        pin = bone.a + bone.d * (a + b) / 2 + bone.side * x * wide * 0.5
        p.bolt(trim, tuple(pin), tuple(bone.side * x), wide * 0.24)


def hinge(p, core, trim, bone, wide):
    """A pin through the joint, capped on both sides."""
    with p.moved(bone.matrix()):
        p.axle(core, (0, 0, 0), wide * 0.40, wide * 0.94, cap=trim)


def palm(p, plate, trim, core, roots, size):
    """Bevelled palm box, a plate over the back of the hand with a riveted rim, and the wrist drum."""
    low, high = min(q.y for q in roots) - 0.062 * size, max(q.y for q in roots) + 0.056 * size
    floor, middle = sum(q.z for q in roots) / 4 + 0.012 * size, sum(q.x for q in roots) / 4
    mid, half = (low + high) / 2, (high - low) / 2

    def ring(z, w, deep, x):
        return [(x + b * deep, mid * min(1.0, w * 1.1) + a * half * w, z) for a, b in ((-1, -0.25), (-0.84, -0.5), (0.84, -0.5), (1, -0.25), (1, 0.3), (0.8, 0.5), (-0.8, 0.5), (-1, 0.3))]

    p.loft(plate, [ring(0.02 * size, 0.62, 0.17 * size, 0), ring(-0.05 * size, 0.74, 0.20 * size, middle * 0.2), ring(floor * 0.6, 0.97, 0.21 * size, middle * 0.7), ring(floor, 1.0, 0.165 * size, middle)], smooth=False)

    def back(u, v):
        z = -0.03 * size + (floor * 1.0 + 0.02 * size) * v
        w = 0.60 + 0.34 * min(1.0, v * 1.5)
        x = middle * min(1.0, v * 1.1) - (0.128 - 0.018 * v) * size
        return (x + 0.05 * size * abs(2 * u - 1) ** 3, mid * w + (1 - 2 * u) * half * w, z)

    p.sheet(plate, back, 10, 7, 0.028 * size, None, trim, 0.024 * size, held=1.0)
    for u in (0.16, 0.84):
        for v in (0.18, 0.82):
            p.bolt(trim, back(u, v), (-1, 0, 0), 0.036 * size)
    for x, y in ((0.105, -0.35), (0.105, 0.35)):
        p.beam(core, (x * size + middle * 0.3, mid + y * half, -0.08 * size), (x * size + middle * 0.7, mid + y * half, floor * 0.85), 0.05 * size, 0.03 * size)
    p.lathe(trim, (0, 0, 0), [(0, -0.045 * size), (0.135 * size, -0.045 * size), (0.155 * size, -0.02 * size), (0.155 * size, 0.045 * size), (0.13 * size, 0.07 * size), (0, 0.07 * size)], segs=28, smooth=False)


def lined_up(chains, spread, stout, size):
    """The bones of the sculpt with the four fingers side by side, one plate's width apart, instead of the loose fan of a relaxed hand, on a shorter palm."""
    chains = [[Vector(chain[0]) * PALM_SHARE + (Vector(q) - Vector(chain[0])) * LONGER for q in chain] for chain in chains]
    out = [[Vector((q[0], q[1] * stout - 0.035 * stout, q[2])) * size for q in chains[0]]]
    for k, chain in enumerate(chains[1:]):
        place = (k - 1.5) * 0.112 * stout
        lines = [0.0]
        for a, b in zip(chain, chain[1:]):
            lines.append(lines[-1] + math.dist((a[0], a[2]), (b[0], b[2])))
        out.append([Vector((q[0], place + spread * (k - 1.5) / 1.5 * t, q[2])) * size for q, t in zip(chain, lines)])
    return out


def iron_hand(p, plate, trim, core, size, curl, spread=0.0, thumb=0.3, stout=1.0):
    """`stout` widens the whole hand and its fingers without making it longer."""
    chains = lined_up(sculpted_hand.posed(curl, 0.0, thumb, 0)[4], spread, stout, size)
    for k, chain in enumerate(chains):
        wide = FINGER_WIDTH[k] * size * stout
        for n in range(1 if k == 0 else 0, 3):
            a, b = Vector(chain[n]), Vector(chain[n + 1])
            d = (b - a).normalized()
            bone = Bone(a, b, Vector((-0.45, -1.0, 0.0)) if k == 0 else Vector((0, 1, 0)).cross(d))
            link(p, plate, trim, core, bone, wide * (1.0 - 0.05 * n), n == 2)
            hinge(p, core, trim, bone, wide)
    thumb_root = chains[0]
    p.tube(core, [tuple(thumb_root[0]), tuple(thumb_root[1])], FINGER_WIDTH[0] * size * stout * 0.42, 16)
    base = Bone(Vector(thumb_root[0]), Vector(thumb_root[1]), Vector((-0.45, -1.0, 0.0)))
    wide = FINGER_WIDTH[0] * size * stout
    p.loft(plate, [base.ring(base.long * t, wide * w, wide * w) for t, w in ((0.05, 1.05), (0.25, 1.18), (0.72, 1.08), (0.80, 0.9))], smooth=False)
    palm(p, plate, trim, core, [Vector(c[0]) for c in chains[1:]], size)
