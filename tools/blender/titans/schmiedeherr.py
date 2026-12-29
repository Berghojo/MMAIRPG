"""The forge overlord, a walking furnace of black iron, after docs/concept/titan_schmiedeherr.png."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from titan_kit import TAU, Vector, build, lerp  # noqa: E402

THIGH, SHIN, ANKLE = 27.0, 25.0, 6.0
BELLY = 15.0


def slits(p, count, width, height, gap, tilt=0.0):
    """Glowing vents on a plate that faces -Y at the origin."""
    for k in range(count):
        x = (k - (count - 1) / 2) * gap
        with p.at((x, 0, x * tilt)):
            p.box("ember", (0, 0, 0), (width, 0.5, height), bevel=width * 0.3)
            for s in (-1, 1):
                p.beam("royal_steel", (s * (width / 2 + 0.2), -0.25, -height / 2), (s * (width / 2 + 0.2), -0.25, height / 2), 0.35, 0.7)


def rim_plate(p, z0, z1, r0, r1, half, turn, bulge=0.5, point=0.0, mat="royal_steel", trim="bronze", rim=1.0, squash=1.0):
    p.plate(mat, trim, z0, z1, r0, r1, half, turn, bulge, point, 9, 6, rim, 1.0, squash)


def body(p):
    """Furnace belly, waist and shoulder yoke; the origin is between the hip joints."""
    p.slab("royal_steel", [(-7.5, 3.2, 3.0), (-6, 5.0, 4.4), (-2, 7.0, 5.6), (3, 7.6, 6.2), (7, 6.8, 5.8), (13, 6.4, 5.6)], 0.6, 20)
    p.axle("royal_steel", (0, 0, 0), 4.4, 20.5, cap="bronze")
    p.loft("royal_steel", [[(-4.6, y, 9), (4.6, y, 9), (3.8, y - 0.8, -3), (2.2, y - 1.2, -12.0), (-2.2, y - 1.2, -12.0), (-3.8, y - 0.8, -3)] for y in (-6.6, -8.4)], smooth=False)
    for a, b in (((-4.6, 9), (-3.8, -3)), ((-3.8, -3), (-2.2, -12)), ((-2.2, -12), (2.2, -12)), ((2.2, -12), (3.8, -3)), ((3.8, -3), (4.6, 9)), ((-3.8, -1.5), (3.8, -1.5))):
        y = lambda z: -8.0 - 0.8 * (9 - z) / 12 if z > -3 else -8.8 - 0.4 * (-3 - z) / 9
        p.beam("bronze", (a[0], y(a[1]), a[1]), (b[0], y(b[1]), b[1]), 0.9, 0.9)
    for s in (-1, 1):
        rim_plate(p, 10.0, -5.0, 7.6, 10.4, 0.42, s * 1.0, 0.4, 2.4)
        rim_plate(p, 8.0, -6.0, 7.8, 10.0, 0.5, math.pi + s * 0.6, 0.4, 1.5)
        p.curve("copper_red", [(s * 13.5, -6.5, 24), (s * 16.0, -8.5, 17), (s * 13.0, -11.0, 11.5), (s * 7.0, -10.5, 10.5)], 1.5, 12, 6)
        for q in ((s * 15.9, -8.0, 18.5), (s * 12.2, -11.0, 11.4), (s * 8.4, -10.8, 10.6)):
            p.lathe("gold", q, [(1.5, -0.8), (2.1, -0.6), (2.1, 0.6), (1.5, 0.8)], segs=14, smooth=False)
    with p.at((0, -9.4, 5.2), (0.12, 0, 0)):
        slits(p, 3, 1.2, 5.0, 2.4)
    with p.at((0, 0, 24.5)):
        r = BELLY
        p.lathe("royal_steel", (0, 0, 0), [(0, -r), (r * 0.45, -r * 0.92), (r * 0.78, -r * 0.68), (r * 0.99, -r * 0.24), (r * 1.02, r * 0.1), (r * 0.94, r * 0.46), (r * 0.7, r * 0.8), (0, r * 0.98)], segs=36)

        def shell(a, b, out):
            return (math.sin(a) * math.cos(b) * (r + out), -math.cos(a) * math.cos(b) * (r + out), math.sin(b) * (r + out))

        p.sheet("ember", lambda u, v: shell((u - 0.5) * 1.9, 0.56 - 0.86 * v + 0.0, 0.9), 14, 8, -0.4)
        for k in range(9):
            a = (k / 8 - 0.5) * 1.9
            low, high = -0.36 + 0.10 * (abs(k - 4) / 4) ** 2, 0.56 - 0.34 * (abs(k - 4) / 4) ** 2.2
            line = [shell(a, low + (high - low) * t / 6, 1.8) for t in range(7)]
            p.tube("royal_steel", line, 0.72, 6)
        rim_low = [shell((k / 16 - 0.5) * 2.1, -0.36 + 0.10 * (abs(k - 8) / 8) ** 2, 1.7) for k in range(17)]
        rim_high = [shell((k / 16 - 0.5) * 2.1, 0.56 - 0.34 * (abs(k - 8) / 8) ** 2.2, 1.7) for k in range(17)]
        p.tube("bronze", rim_low, 1.15, 8)
        p.tube("bronze", rim_high, 1.0, 8)
        for q in rim_low[1::2] + rim_high[1::2]:
            p.box("gold", tuple(Vector(q) * 1.07), (0.8, 0.8, 0.8), bevel=0.2)
        for a0, a1 in ((-1.05, -0.36), (-0.32, 0.32), (0.36, 1.05)):
            p.sheet("royal_steel", lambda u, v, a0=a0, a1=a1: shell(a0 + (a1 - a0) * u, 1.12 - (0.50 + 0.22 * abs((a0 + (a1 - a0) * u) / 1.05) ** 2) * v, 1.4 + 0.5 * v), 7, 5, -1.0, None, "bronze", 0.95)
        for s in (-1, 1):
            p.sheet("royal_steel", lambda u, v, s=s: shell(s * (1.12 + 1.0 * u), 0.62 - 1.25 * v, 0.9), 7, 7, 1.0 if s < 0 else -1.0, None, "bronze", 0.95)
            p.torus_ring("bronze", (s * (r + 1.4), 0.5, 4.5), 6.6, 1.0, segs=28, tube_segs=7, rot=(0, math.pi / 2, 0))
            p.cyl("royal_steel", (s * (r - 3) if s > 0 else -r - 3.4, 0.5, 4.5), 5.6, 5.6, 6.4, segs=22, rot=(0, math.pi / 2, 0))
        for s in (-1, 1):
            for a in (1.22, 1.5):
                line = [shell(s * a, 0.46 - 0.16 * t, 2.3) for t in range(6)]
                p.hose("copper_red", line, 0.42, 3)
            p.gauge(shell(s * 1.16, -0.34, 1.9), (0.3, 0, s * 1.16), 1.7, "ember")
            p.hatch(shell(s * 2.05, -0.1, 2.0), (0.1, 0, s * 2.05), 2.6, 4.2)
        for k in range(26):
            a = -1.3 + 2.6 * k / 25
            q = Vector(shell(a, -0.66, 0.5))
            p.box("gold", tuple(q), (0.75, 0.75, 0.75), rot=(0, 0, a), bevel=0.2)
        for b in (-0.62, -0.92):
            p.tube("bronze", [shell(-1.5 + 3.0 * k / 24, b, 0.2) for k in range(25)], 0.5, 6)
        for k in range(7):
            a = (k - 3) * 0.42
            p.tube("bronze", [shell(a, -0.62 - 0.05 * t, 0.2) for t in range(7)], 0.34, 5)
        for k in range(5):
            a = math.pi + (k - 2) * 0.5
            p.sheet("royal_steel", lambda u, v, a=a: shell(a + (u - 0.5) * 0.44, 0.7 - 1.3 * v, 1.0), 4, 6, -0.9, None, "bronze", 0.8)
    yoke(p)


def yoke(p):
    """Collar ring, chimneys and the hump behind the helmet."""
    p.lathe("royal_steel", (0, 1.5, 0), [(13.5, 33), (14.2, 35.5), (10.8, 40.0), (7.4, 41.5), (0, 41.5)], segs=32)
    p.lathe("bronze", (0, 1.5, 0), [(6.6, 41.0), (7.8, 41.0), (7.8, 42.3), (6.2, 42.3)], segs=28, smooth=False)
    for s in (-1, 1):
        p.plate("royal_steel", "bronze", 41.0, 33.4, 8.6, 15.4, 0.5, s * 0.95, 1.2, 1.0, 8, 5, 0.95, 1.1)
        p.plate("royal_steel", "bronze", 40.6, 33.0, 9.0, 16.0, 0.55, math.pi - s * 0.75, 1.2, 1.0, 8, 5, 0.95, 1.1)
        p.rivets("gold", 39.4, 9.6, 3, 0.7, s * 0.95 - 0.3, 0.9)
        p.slab("royal_steel", [(39, 2.0, 2.0, 5), (44, 1.9, 1.9, 5), (45.4, 1.2, 1.2, 5)], 0.9, 14)
    walk = [(math.sin(a) * 12.2, 1.5 - math.cos(a) * 12.2, 38.6) for a in [1.75 + 2.8 * k / 14 for k in range(15)]]
    p.tube("bronze", walk, 0.45, 6)
    p.railing(walk, 2.6)
    p.ladder((-5.5, 17.4, 14.0), (-5.5, 14.4, 38.0), (1, 0, 0))
    p.louvres((5.0, 16.9, 26.0), (0, 0, math.pi), 6.0, 7.0, 6, light="ember")
    for s in (-1, 1):
        p.hose("copper_red", [(s * 15.5, 9.4, 33), (s * 13.5, 14.0, 28), (s * 9.5, 16.4, 21), (s * 8.0, 14.0, 14)], 1.0, 4)
        p.hose("copper_red", [(s * 12.6, 9.4, 35), (s * 8.0, 15.2, 33), (s * 2.6, 13.4, 39)], 0.7, 3)
    chimney(p, (-15.5, 6.5, 32), 3.4, 19.0)
    chimney(p, (15.5, 6.5, 32), 3.4, 18.0)
    chimney(p, (0, 8.5, 38), 4.0, 21.0)
    for x, y, r, h in ((-11.2, 8.5, 1.2, 9.0), (11.2, 8.5, 1.2, 8.0), (7.6, 6.5, 1.7, 7.0)):
        p.lathe("royal_steel", (x, y, 36), [(r, 0), (r, h), (r * 1.35, h + 0.2), (r * 1.35, h + 1.2), (r * 0.7, h + 1.2), (r * 0.6, h)], segs=14)
        p.band("bronze", 36 + h * 0.6, r + 0.2, 0.3, 0.8) if x == 0 else p.lathe("bronze", (x, y, 36 + h * 0.6), [(r, -0.4), (r * 1.3, -0.3), (r * 1.3, 0.3), (r, 0.4)], segs=14, smooth=False)
    p.lathe("royal_steel", (-7.6, 6.5, 38), [(1.9, 0), (1.9, 6), (1.7, 6.4), (1.2, 7.8), (0, 8.4)], segs=14)
    p.lathe("bronze", (-7.6, 6.5, 38), [(1.8, 3.2), (2.4, 3.4), (2.4, 4.4), (1.8, 4.6)], segs=14, smooth=False)


def chimney(p, base, r, h):
    x, y, z = base
    p.lathe("royal_steel", (x, y, z), [(r * 1.5, -3), (r * 1.5, h * 0.22), (r * 1.1, h * 0.3), (r, h * 0.34), (r, h * 0.52), (0, h * 0.52)], segs=20, smooth=False)
    p.cyl("ember", (x, y, z + h * 0.5), r * 0.9, r * 0.9, h * 0.36, segs=16)
    for k in range(9):
        a = TAU * k / 9
        p.beam("royal_steel", (x + math.cos(a) * r * 0.98, y + math.sin(a) * r * 0.98, z + h * 0.5), (x + math.cos(a) * r * 0.98, y + math.sin(a) * r * 0.98, z + h * 0.86), r * 0.4, r * 0.3)
    for t, w in ((0.36, 1.22), (0.52, 1.2), (0.84, 1.22)):
        p.lathe("bronze", (x, y, z + h * t), [(r * 0.9, -0.6), (r * w, -0.5), (r * w, 0.5), (r * 0.9, 0.6)], segs=20, smooth=False)
    p.lathe("royal_steel", (x, y, z + h * 0.86), [(r * 1.12, 0), (r * 1.12, h * 0.1), (r * 0.9, h * 0.14), (r * 0.72, h * 0.14), (r * 0.7, h * 0.03), (0, h * 0.03)], segs=20, smooth=False)


def head(p):
    """Riveted helmet with one burning slit; the origin is the neck ring."""
    with p.at((0, -0.6, -0.2), scale=(1.02, 1.06, 1.12)):
        helmet(p)


def helm_shape(a, z, out=0.0):
    """Two flat cheeks that meet in a keel, round behind, a dome on top."""
    r = min(5.15 / math.cos(abs(a) - 0.55), 6.0) if abs(a) < 1.6 else 6.0
    r *= lerp([(-3.0, 0.86), (0, 0.97), (3.0, 1.0), (5.2, 0.98), (6.8, 0.90), (8.2, 0.72), (9.3, 0.46), (10.0, 0.02)], z)
    round_top = max(0.0, min(1.0, (z - 5.0) / 2.0))
    r = r * (1 - round_top) + round_top * lerp([(5.0, 5.9), (6.8, 5.2), (8.2, 4.1), (9.3, 2.7), (10.0, 0.05)], z)
    up = max(0.0, min(1.0, (z - 6.0) / 4.0))
    return (math.sin(a) * (r + out * (1 - up)), -math.cos(a) * (r + out * (1 - up)), z + out * up)


def helmet(p):
    """Knight's helm: gilded cross band over the dome, burning T-slit between two framed cheek plates."""
    radius = 5.6
    p.lathe("black_iron", (0, 0, 0), [(3.4, -2.6), (3.7, 0), (3.7, 5.0), (4.2, 6.4), (2.2, 8.8), (0, 9.2)], segs=32)
    p.cutout("ember", helm_shape, radius, [(-1.06, 2.9), (1.06, 2.9), (1.06, 4.9), (-1.06, 4.9)], 0.1, lift=-0.75)
    p.cutout("ember", helm_shape, radius, [(-0.12, -2.4), (0.12, -2.4), (0.12, 3.2), (-0.12, 3.2)], 0.1, lift=-0.75)
    p.halves("royal_steel", helm_shape, radius, [(0.055, 2.95), (0.98, 3.3), (1.16, 4.3), (1.46, 4.55), (1.50, 0.6), (1.18, -1.9), (0.055, -3.0)], 0.35, trim="bronze", rim=0.62, bolts=11)
    p.halves("royal_steel", helm_shape, radius, [(0.30, 1.6), (1.05, 1.85), (1.12, -0.5), (0.95, -1.05), (0.30, -1.55)], 0.28, lift=0.35, bevel=0.2)
    for s in (-1, 1):
        for k in range(4):
            z = 1.1 - 0.58 * k
            p.cutout("eye_dark", helm_shape, radius, [(s * 0.42, z), (s * 0.92, z + 0.12), (s * 0.92, z + 0.36), (s * 0.42, z + 0.24)], 0.06, lift=0.62, bevel=0.03)
        for a, z in ((0.40, 1.42), (0.98, 1.6), (0.40, -1.2), (0.98, -0.6)):
            p.bolt("bronze", helm_shape(s * a, z, 0.62), (math.sin(s * a), -math.cos(s * a), 0), 0.3)
        p.axle("bronze", (s * 6.0, 0.6, 2.6), 1.5, 1.0)
        p.torus_ring("gold", (s * 6.5, 0.6, 2.6), 1.15, 0.24, segs=28, rot=(0, math.pi / 2, 0))
    p.halves("royal_steel", helm_shape, radius, [(1.58, 4.6), (2.3, 4.6), (2.3, -1.6), (1.58, -1.4)], 0.3, trim="bronze", rim=0.42)
    p.cutout("royal_steel", helm_shape, radius, [(2.38, 4.6), (3.9, 4.6), (3.9, -1.6), (2.38, -1.6)], 0.3, trim="bronze", rim=0.42)
    p.cutout("bronze", helm_shape, radius, [(-1.55, 4.5), (-1.02, 4.42), (-0.5, 4.05), (-0.16, 3.7), (0, 2.75), (0.16, 3.7), (0.5, 4.05), (1.02, 4.42), (1.55, 4.5), (1.6, 6.0), (0.24, 5.9), (0, 6.3), (-0.24, 5.9), (-1.6, 6.0)], 0.62, trim="gold", rim=0.34, lift=0.1)
    p.cutout("bronze", helm_shape, radius, [(1.6, 4.6), (2 * math.pi - 1.6, 4.6), (2 * math.pi - 1.6, 5.9), (1.6, 5.9)], 0.45, trim="gold", rim=0.3)
    for k in range(4):
        middle = math.pi / 4 + k * math.pi / 2
        p.cutout("royal_steel", helm_shape, radius, [(middle - 0.62, 6.1), (middle + 0.62, 6.1), (middle + 0.60, 7.6), (middle + 0.46, 9.1), (middle - 0.46, 9.1), (middle - 0.60, 7.6)], 0.22, step=0.35)
    for turn in (0.0, math.pi / 2):
        with p.at((0, 0, 0), (0, 0, turn)):
            band = [helm_shape(0 if k <= 12 else math.pi, 5.6 + 4.4 * (k if k <= 12 else 24 - k) / 12, 0.0) for k in range(25)]
            rings = []
            for k, q in enumerate(band):
                q, before, after = Vector(q), Vector(band[max(k - 1, 0)]), Vector(band[min(k + 1, 24)])
                up = Vector((1, 0, 0)).cross(after - before).normalized()
                up = up if up.dot(q - Vector((0, 0, 4))) > 0 else -up
                rings.append([q + Vector((x, 0, 0)) + up * h for x, h in ((-1.0, -0.3), (-1.0, 0.45), (-0.8, 0.72), (-0.5, 0.72), (-0.4, 0.5), (0.4, 0.5), (0.5, 0.72), (0.8, 0.72), (1.0, 0.45), (1.0, -0.3))])
                if k % 4 == 2:
                    p.bolt("gold", q + up * 0.5, up, 0.42)
            p.moulded("bronze", rings, False)
    p.lathe("gold", helm_shape(0, 5.6, 0.95), [(0, 0.75), (0.42, 0), (0, -0.75)], segs=4, smooth=False)
    p.lathe("bronze", (0, 0, 0), [(5.0, -3.2), (6.0, -3.1), (6.3, -2.6), (6.1, -2.3), (6.1, -1.9), (5.4, -1.6)], segs=40, smooth=False)
    p.rivets("gold", -2.1, 6.1, 18, 0.4)


def shoulder_arm(p, s):
    """Huge pauldron and upper arm; the origin is the shoulder joint, the elbow is ELBOW below."""
    with p.side(s):
        p.axle("royal_steel", (0, 0, 0), 5.4, 7.0)
        p.torus_ring("bronze", (-2.6, 0, 0), 6.4, 1.0, segs=30, tube_segs=7, rot=(0, math.pi / 2, 0))
        with p.at((0, 0, 0.6), scale=1.2):
            pauldron(p)
        upper_arm(p)


def pauldron(p):
    """Three plates over the shoulder: a crowned cap, a skirt with points in front, outside and behind, and a lame below."""
    def shell(u, v, out=0.0):
        a = -0.62 + (math.pi + 1.0) * u
        point = 2.6 * max(0.0, math.cos((u - 0.18) * TAU * 1.55)) ** 3 * v ** 5
        z = lerp([(0, 11.2), (0.25, 9.6), (0.55, 4.6), (0.8, -1.6), (1, -6.0)], v) - point
        r = lerp([(0, 2.2), (0.25, 7.2), (0.55, 10.8), (0.8, 12.0), (1, 12.6)], v) + out
        square = 1.0 + 0.07 * math.cos(4 * (a - 0.78 + math.pi / 4))
        return (5.0 + math.sin(a) * r * square, -math.cos(a) * r * 1.02 * square, z)

    p.panelled = False
    p.sheet("royal_steel", lambda u, v: shell(u, 0.02 + 0.98 * v), 24, 12, -1.4, None, "bronze", 1.7)
    for u0, u1 in ((0.05, 0.34), (0.37, 0.64), (0.67, 0.95)):
        p.sheet("royal_steel", lambda u, v, u0=u0, u1=u1: shell(u0 + (u1 - u0) * u, 0.24 + 0.32 * v, 1.3), 8, 4, -0.9, None, "bronze", 0.7)
        p.sheet("royal_steel", lambda u, v, u0=u0, u1=u1: shell(u0 + (u1 - u0) * u, 0.61 + 0.27 * v, 1.3), 8, 4, -0.9, None, "bronze", 0.7)
    p.sheet("royal_steel", lambda u, v: (lambda q: (q[0], q[1], q[2] - 6.6 - 3.4 * v))(shell(0.08 + 0.84 * u, 0.86, -1.8 - 0.8 * v)), 18, 3, -0.9, None, "bronze", 1.0)
    p.panelled = True
    for k in range(34):
        q = Vector(shell((k + 0.5) / 34, 0.945, 1.5))
        p.bolt("gold", q, (q.x - 5, q.y, 0.0), 0.8)
    for u in (0.355, 0.655):
        p.sheet("bronze", lambda a, v, u=u: shell(u - 0.022 + 0.044 * a, 0.12 + 0.76 * v, 1.9), 2, 10, -0.7)
        for k in range(7):
            q = Vector(shell(u, 0.18 + 0.1 * k, 2.65))
            p.bolt("gold", q, (q.x - 5, q.y, max(0.0, q.z)), 0.8)
    for u in (0.2, 0.505, 0.81):
        p.filigree(shell, u, 0.42, 8.0, centre=(5.0, 0), lift=2.35)
    for k in range(3):
        a = -0.62 + (math.pi + 1.0) * (0.44 + 0.055 * k)
        with p.at(shell(0.44 + 0.055 * k, 0.42, 2.2), (-0.62, 0, a)):
            p.box("ember", (0, 0, 0), (1.0, 0.8, 4.0), bevel=0.3)
            for s in (-1, 1):
                p.beam("bronze", (s * 0.75, -0.3, -2.2), (s * 0.75, -0.3, 2.2), 0.35, 0.6)
    p.box("bronze", (5.0, -1.0, 11.4), (3.4, 12.0, 1.6), rot=(0, 0, 0.1), bevel=0.5)
    p.rivet_line("gold", (4.4, -6.4, 12.3), (5.6, 4.4, 12.3), 6, 0.6)
    p.ladder(shell(0.9, 0.95, 2.6), shell(0.9, 0.4, 2.6), (1, 0.3, 0), 1.3)
    p.hatch(shell(0.8, 0.74, 2.4), (-0.12, 0, -0.62 + (math.pi + 1.0) * 0.8), 2.2, 3.0)


def upper_arm(p):
    e = ELBOW
    p.axle("royal_steel", e, 4.4, 9.6)
    with p.at((0, 0, 0), scale=(1.28, 1.28, 1.0)):
        e = (ELBOW[0] / 1.28, ELBOW[1] / 1.28, ELBOW[2])
        arm_core(p, e)


def arm_core(p, e):
    with p.along((0, 0, 0), e):
        n = Vector(e).length
        p.slab("royal_steel", [(0, 3.6, 3.6), (n * 0.35, 4.4, 4.2), (n * 0.6, 3.6, 3.4), (n, 2.6, 2.6)], 0.7, 16)
        for x in (-3.2, 3.2):
            p.piston((x, -3.4, n * 0.36), (x * 0.9, -2.8, n * 0.92), 1.7, share=0.5)
        p.piston((0, 4.0, n * 0.36), (0, 3.2, n * 0.92), 1.5, share=0.5)
        for z in (0.34, 0.62):
            p.lathe("bronze", (0, 0, n * z), [(3.6, -0.9), (5.2, -0.7), (5.2, 0.7), (3.6, 0.9)], segs=20, smooth=False)
            p.rivets("gold", n * z, 5.3, 12, 0.6)
        for x in (-4.6, 4.6):
            p.hose("copper_red", [(x, 1.6, n * 0.2), (x * 1.25, 2.4, n * 0.5), (x * 0.8, 1.4, n * 0.9)], 0.5, 4)


ELBOW = (5.5, -1.0, -20.0)


def forearm(p, s):
    """Forearm drum and fist; the origin is the elbow."""
    with p.side(s), p.at((0, 0, 0), scale=(1.42, 1.42, 1.12)):
        for z in (-8.0, -11.6):
            p.lathe("bronze", (0, 0, z), [(6.9, -0.3), (8.1, -0.25), (8.1, 0.25), (6.9, 0.3)], segs=28, smooth=False)
        for a in (0.42, -0.42, 1.95, -1.95, 2.7, -2.7, math.pi):
            p.beam("bronze", (math.sin(a) * 7.6, -math.cos(a) * 7.6, -5.6), (math.sin(a) * 8.1, -math.cos(a) * 8.1, -13.8), 0.7, 0.5)
            p.rivet_line("gold", (math.sin(a) * 7.9, -math.cos(a) * 7.9, -5.8), (math.sin(a) * 8.4, -math.cos(a) * 8.4, -13.6), 5, 0.42)
        p.gauge((-7.9, 0.0, -9.8), (0, 0, -math.pi / 2), 1.5, "ember")
        p.hatch((math.sin(2.3) * 8.0, -math.cos(2.3) * 8.0, -9.8), (0, 0, 2.3), 2.0, 3.0)
        for a in (0.9, -0.9, 2.5, -2.5):
            p.piston((math.sin(a) * 6.2, -math.cos(a) * 6.2, -15.6), (math.sin(a) * 5.4, -math.cos(a) * 5.8, -21.4), 0.7, share=0.5)
        p.rivets("gold", -17.0, 6.8, 18, 0.45)
        p.slab("royal_steel", [(1.5, 3.6, 3.6), (-1.5, 5.6, 5.6), (-4, 7.0, 7.0), (-15, 7.8, 7.8), (-17.5, 6.4, 6.4), (-20, 5.2, 5.6)], 0.85, 24)
        for z, r in ((-4.6, 7.2), (-14.8, 8.0)):
            p.lathe("bronze", (0, 0, z), [(r - 0.6, -1.3), (r + 0.9, -1.1), (r + 0.9, 1.1), (r - 0.6, 1.3)], segs=28, smooth=False)
            p.rivets("gold", z, r + 1.0, 14, 0.8)
        for turn in (-0.75, 0.75, 2.3, -2.3):
            p.plate("royal_steel", "bronze", 1.8, -5.6, 7.0, 9.0, 0.42, turn, 0.8, 0.8, 6, 4, 0.9, 1.0)
        with p.at((0, -8.0, -9.7)):
            slits(p, 3, 1.3, 5.2, 2.5, -0.18)
        with p.at((8.0, 0, -9.7), (0, 0, math.pi / 2)):
            slits(p, 3, 1.3, 5.2, 2.5, 0.18)
        p.slab("royal_steel", [(-18.5, 5.0, 6.0), (-20, 5.5, 6.7), (-24.6, 5.3, 6.9), (-26, 4.4, 6.4)], 0.42, 16, smooth=False)
        p.sheet("royal_steel", lambda u, v: (5.6 + 0.4 * math.sin(math.pi * v), -5.8 + 11.6 * u, -18.8 - 5.6 * v), 5, 4, -0.7, None, "bronze", 0.8)
        for k in range(4):
            y = -5.1 + 3.4 * k
            drop = 0.35 * abs(k - 1.4)
            for q, size, tilt in (((4.3, y, -26.4 + drop), (4.4, 3.15, 4.2), -0.30), ((1.4, y, -29.6 + drop), (5.2, 3.05, 3.3), 0.24), ((-2.9, y, -28.4 + drop), (3.3, 2.95, 4.6), 0.12)):
                p.box("royal_steel", q, size, rot=(0, tilt, 0), bevel=0.6)
                p.box("royal_steel", tuple(Vector(q) + Vector((0.45 if q[0] > 0 else -0.45, 0, -0.35))), tuple(x * 0.72 for x in size), rot=(0, tilt, 0), bevel=0.3)
            p.axle("royal_steel", (4.5, y, -28.7 + drop), 1.05, 2.9, axis="Y", cap="bronze")
            p.axle("royal_steel", (-1.5, y, -30.4 + drop), 0.95, 2.9, axis="Y", cap="bronze")
        for q, size, turn in (((-3.0, -7.4, -22.4), (4.2, 3.6, 5.2), (0.35, 0.2, 0)), ((-3.4, -8.4, -26.4), (3.8, 3.5, 4.6), (-0.15, 0.1, 0)), ((-0.8, -8.0, -29.4), (4.8, 3.3, 3.3), (-0.2, 0.4, 0))):
            p.box("royal_steel", q, size, rot=turn, bevel=0.6)
        p.axle("royal_steel", (-3.2, -8.0, -24.6), 1.4, 4.0, cap="bronze")


def thigh(p):
    with p.at((0, 0, 0), scale=(1.38, 1.38, 1.0)):
        thigh_plates(p)


def thigh_plates(p):
    for s in (-1, 1):
        p.hose("copper_red", [(s * 4.0, 4.0, -2.0), (s * 6.4, 5.4, -10.0), (s * 4.2, 4.2, -20.0)], 0.55, 4)
        p.beam("bronze", (s * 3.4, -6.5, -4.8), (s * 3.4, -6.6, -14.8), 0.5, 0.5)
    p.beam("bronze", (-3.4, -6.7, -9.8), (3.4, -6.7, -9.8), 0.5, 0.5)
    p.rivet_line("gold", (-3.4, -7.0, -9.8), (3.4, -7.0, -9.8), 6, 0.4)
    p.louvres((0, 5.6, -8.0), (0, 0, math.pi), 4.4, 5.0, 5)
    p.rivets("gold", -16.0, 5.7, 16, 0.5)
    p.axle("royal_steel", (0, 0, 0), 4.6, 9.5)
    p.slab("royal_steel", [(2, 4.0, 4.0), (-3, 5.2, 5.2), (-13, 5.6, 5.4), (-16, 4.4, 4.4), (-THIGH, 3.0, 3.0)], 0.6, 20)
    rim_plate(p, 5.0, -4.5, 6.2, 8.4, 0.95, 0, 1.2, 1.2)
    p.plate("royal_steel", None, -4.5, -15.0, 6.2, 6.4, 0.55, 0, 0.4, 0, 6, 4, 0, 0.8)
    for q in ((-2.6, -6.9, -6.4), (2.6, -6.9, -6.4), (-2.6, -7.0, -13.6), (2.6, -7.0, -13.6)):
        p.box("gold", q, (0.8, 0.7, 0.8), bevel=0.2)
    for s in (-1, 1):
        p.piston((s * 6.2, -2.4, -4.0), (s * 6.0, -1.4, -20.5), 1.7, share=0.5)
        rim_plate(p, 4.4, -8.0, 5.8, 7.4, 0.45, s * 1.75, 0.6, 0.8)
        p.axle("royal_steel", (s * 6.0, -1.2, -21.4), 3.0, 3.0)
    p.piston((0, 4.8, -6), (0, 3.2, -THIGH + 2), 1.9, share=0.55)
    p.lathe("bronze", (0, 0, -16.0), [(4.4, -1.0), (5.6, -0.8), (5.6, 0.8), (4.4, 1.0)], segs=22, smooth=False)


def shin(p):
    with p.at((0, 0, 0), scale=(1.38, 1.38, 1.0)):
        shin_plates(p)


def shin_plates(p):
    for k in range(3):
        z = -10.8 - 3.6 * k
        p.tube("bronze", [(math.sin(a) * 6.9, -math.cos(a) * 6.9, z) for a in [-0.75 + 1.5 * t / 10 for t in range(11)]], 0.2, 5)
    for s in (-1, 1):
        p.hose("copper_red", [(s * 3.0, 5.0, -3.0), (s * 5.4, 6.4, -11.0), (s * 3.0, 4.4, -21.0)], 0.5, 4)
        p.rivet_line("gold", (s * 1.4, -7.4, -9.6), (s * 1.4, -6.9, -19.8), 7, 0.36)
    p.louvres((0, 5.9, -13.6), (0.05, 0, math.pi), 4.2, 5.2, 5)
    p.gauge((0, -9.3, 3.6), (-0.1, 0, 0), 1.0, "ember")
    p.axle("royal_steel", (0, 0, 0), 4.2, 9.6)
    p.slab("royal_steel", [(1, 3.2, 3.2), (-4, 4.6, 4.6), (-10, 5.4, 5.0), (-17, 5.0, 4.6), (-20, 3.6, 3.6), (-SHIN, 3.0, 3.0)], 0.6, 20)
    rim_plate(p, 5.4, -7.5, 5.8, 7.8, 1.0, 0, 2.0, 2.2)
    with p.at((0, -10.5, -0.6), (-0.06, 0, 0)):
        slits(p, 4, 1.05, 4.6, 2.0)
    p.plate("royal_steel", "bronze", -8.5, -20.5, 6.4, 5.8, 0.8, 0, 0.5, 0.0, 8, 5, 0.9, 1.0)
    p.beam("bronze", (0, -7.2, -9), (0, -6.6, -20), 0.8, 0.8)
    for s in (-1, 1):
        rim_plate(p, -5.0, -17.0, 6.2, 6.4, 0.42, s * 1.8, 0.8, 0.8)
        p.piston((s * 6.4, 0.6, -5.5), (s * 5.4, 0.2, -22.5), 1.6, share=0.6)
        p.axle("royal_steel", (s * 5.2, 0, -SHIN + 1.0), 2.7, 2.6)
        p.box("bronze", (s * 6.4, 0.6, -4.8), (3.0, 3.6, 3.0), bevel=0.5)
    rim_plate(p, 3.0, -9.0, 5.2, 6.6, 0.8, math.pi, 1.0, 1.0)


def foot(p):
    with p.at((0, 0, 0), scale=(1.72, 1.62, 1.0)):
        foot_plates(p)


def foot_plates(p):
    for x in (-4.6, 0, 4.6):
        for y in (-9.0, -11.2):
            for w in (-1.2, 1.2):
                p.box("gold", (x + w, y, -0.45 if y > -10 else -0.7), (0.36, 0.36, 0.4), bevel=0.1)
    for s in (-1, 1):
        p.beam("bronze", (s * 6.3, -6.6, -4.2), (s * 6.3, 5.6, -4.2), 0.5, 0.8)
        p.rivet_line("gold", (s * 6.6, -6.2, -4.2), (s * 6.6, 5.2, -4.2), 8, 0.34)
        p.piston((s * 3.0, 6.8, -3.6), (s * 2.6, 3.0, 0.4), 0.6, share=0.5)
    p.axle("royal_steel", (0, 0, 0), 3.2, 8.6)
    p.slab("royal_steel", [(1.0, 3.6, 3.8, -0.5), (-0.4, 5.4, 5.6, -0.8), (-4.6, 6.0, 7.0, -1.2), (-ANKLE + 0.2, 6.2, 7.2, -1.2)], 0.45, 20)
    p.box("royal_steel", (0, 0.4, -ANKLE + 0.6), (12.4, 13.0, 1.2), bevel=0.35)

    def instep(u, v):
        x = (u - 0.5) * 12.6
        return (x, -2.6 - 5.4 * v, 1.0 - 0.9 * v - 2.0 * abs(2 * u - 1) ** 2.4)

    p.sheet("royal_steel", instep, 8, 4, 0.9, None, "bronze", 0.9)
    for x, w, reach, turn in ((-4.6, 4.0, 13.0, 0.14), (0, 4.3, 14.6, 0.0), (4.6, 4.0, 13.0, -0.14)):
        with p.at((x, -7.4, 0), (0, 0, turn)):
            deep = reach - 7.0
            rings = [[(-w / 2, y, -ANKLE), (w / 2, y, -ANKLE), (w / 2, y, top), (w / 2 - 0.7, y, top + 0.7), (-w / 2 + 0.7, y, top + 0.7), (-w / 2, y, top)] for y, top in ((0.6, -1.0), (-deep * 0.5, -1.3), (-deep * 0.86, -2.3), (-deep, -3.6))]
            p.loft("royal_steel", rings, smooth=False)
            p.box("royal_steel", (0, -deep / 2 - 0.1, -ANKLE + 0.5), (w + 0.3, deep + 0.4, 1.0), bevel=0.2)
    for s in (-1, 1):
        p.box("royal_steel", (s * 4.0, 7.2, -4.2), (4.6, 4.4, 3.6), rot=(0, 0, s * 0.2), bevel=0.6)
        p.box("royal_steel", (s * 4.0, 7.4, -ANKLE + 0.5), (5.0, 4.8, 1.0), rot=(0, 0, s * 0.2), bevel=0.2)
        p.box("gold", (s * 4.4, -4.8, -1.9), (0.8, 0.8, 0.7), bevel=0.2)
        p.axle("royal_steel", (s * 5.4, 3.4, -2.6), 2.2, 2.0)
    p.beam("bronze", (-5.6, -1.6, -1.2), (5.6, -1.6, -1.2), 1.4, 2.2)


if __name__ == "__main__":
    build({"overlord_body": body, "overlord_head": head, "overlord_shoulder_left": lambda p: shoulder_arm(p, 1), "overlord_shoulder_right": lambda p: shoulder_arm(p, -1),
           "overlord_fist_left": lambda p: forearm(p, 1), "overlord_fist_right": lambda p: forearm(p, -1), "overlord_leg_thigh": thigh, "overlord_leg_shin": shin, "overlord_leg_foot": foot})
