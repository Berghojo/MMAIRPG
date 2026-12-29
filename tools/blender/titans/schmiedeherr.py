"""The forge overlord, a walking furnace of black iron, after docs/concept/titan_schmiedeherr.png."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from titan_kit import TAU, Vector, build  # noqa: E402

THIGH, SHIN, ANKLE = 27.0, 25.0, 6.0
BELLY = 15.0


def slits(p, count, width, height, gap, tilt=0.0):
    """Glowing vents on a plate that faces -Y at the origin."""
    for k in range(count):
        x = (k - (count - 1) / 2) * gap
        with p.at((x, 0, x * tilt)):
            p.box("ember", (0, 0, 0), (width, 0.5, height), bevel=width * 0.3)
            for s in (-1, 1):
                p.beam("black_iron", (s * (width / 2 + 0.2), -0.25, -height / 2), (s * (width / 2 + 0.2), -0.25, height / 2), 0.35, 0.7)


def rim_plate(p, z0, z1, r0, r1, half, turn, bulge=0.5, point=0.0, studs=5, mat="black_iron", trim="bronze", rim=1.0, squash=1.0):
    p.plate(mat, trim, z0, z1, r0, r1, half, turn, bulge, point, 9, 6, rim, 1.0, squash)
    for k in range(studs):
        a = turn + half * 0.8 * (2 * (k + 0.5) / studs - 1)
        for z, r in ((z0 + (z1 - z0) * 0.07, r0 + 0.25), (z1 - (z1 - z0) * 0.07 - point * (1 - abs((a - turn) / half)), r1 + 0.25)):
            p.box("gold", (math.sin(a) * r, -math.cos(a) * r * squash, z), (0.6, 0.6, 0.6), rot=(0, 0, a), bevel=0.18)


def body(p):
    """Furnace belly, waist and shoulder yoke; the origin is between the hip joints."""
    p.slab("black_iron", [(-7.5, 3.2, 3.0), (-6, 5.0, 4.4), (-2, 7.0, 5.6), (3, 7.6, 6.2), (7, 6.8, 5.8), (13, 6.4, 5.6)], 0.6, 20)
    p.axle("black_iron", (0, 0, 0), 4.4, 20.5, cap="bronze")
    p.loft("black_iron", [[(-4.6, y, 9), (4.6, y, 9), (3.8, y - 0.8, -3), (2.2, y - 1.2, -12.0), (-2.2, y - 1.2, -12.0), (-3.8, y - 0.8, -3)] for y in (-6.6, -8.4)], smooth=False)
    for a, b in (((-4.6, 9), (-3.8, -3)), ((-3.8, -3), (-2.2, -12)), ((-2.2, -12), (2.2, -12)), ((2.2, -12), (3.8, -3)), ((3.8, -3), (4.6, 9)), ((-3.8, -1.5), (3.8, -1.5))):
        y = lambda z: -8.0 - 0.8 * (9 - z) / 12 if z > -3 else -8.8 - 0.4 * (-3 - z) / 9
        p.beam("bronze", (a[0], y(a[1]), a[1]), (b[0], y(b[1]), b[1]), 0.9, 0.9)
    for s in (-1, 1):
        rim_plate(p, 10.0, -5.0, 7.6, 10.4, 0.42, s * 1.0, 0.4, 2.4, 3)
        rim_plate(p, 8.0, -6.0, 7.8, 10.0, 0.5, math.pi + s * 0.6, 0.4, 1.5, 3)
        p.curve("copper_red", [(s * 13.5, -6.5, 24), (s * 16.0, -8.5, 17), (s * 13.0, -11.0, 11.5), (s * 7.0, -10.5, 10.5)], 1.5, 12, 6)
        for q in ((s * 15.9, -8.0, 18.5), (s * 12.2, -11.0, 11.4), (s * 8.4, -10.8, 10.6)):
            p.lathe("gold", q, [(1.5, -0.8), (2.1, -0.6), (2.1, 0.6), (1.5, 0.8)], segs=14, smooth=False)
    with p.at((0, -9.4, 5.2), (0.12, 0, 0)):
        slits(p, 3, 1.2, 5.0, 2.4)
    with p.at((0, 0, 24.5)):
        r = BELLY
        p.lathe("black_iron", (0, 0, 0), [(0, -r), (r * 0.45, -r * 0.92), (r * 0.78, -r * 0.68), (r * 0.99, -r * 0.24), (r * 1.02, r * 0.1), (r * 0.94, r * 0.46), (r * 0.7, r * 0.8), (0, r * 0.98)], segs=36)

        def shell(a, b, out):
            return (math.sin(a) * math.cos(b) * (r + out), -math.cos(a) * math.cos(b) * (r + out), math.sin(b) * (r + out))

        p.sheet("ember", lambda u, v: shell((u - 0.5) * 1.9, 0.56 - 0.86 * v + 0.0, 0.9), 14, 8, -0.4)
        for k in range(9):
            a = (k / 8 - 0.5) * 1.9
            low, high = -0.36 + 0.10 * (abs(k - 4) / 4) ** 2, 0.56 - 0.34 * (abs(k - 4) / 4) ** 2.2
            line = [shell(a, low + (high - low) * t / 6, 1.8) for t in range(7)]
            p.tube("black_iron", line, 0.72, 6)
        rim_low = [shell((k / 16 - 0.5) * 2.1, -0.36 + 0.10 * (abs(k - 8) / 8) ** 2, 1.7) for k in range(17)]
        rim_high = [shell((k / 16 - 0.5) * 2.1, 0.56 - 0.34 * (abs(k - 8) / 8) ** 2.2, 1.7) for k in range(17)]
        for k in range(8):
            a = ((k + 0.5) / 8 - 0.5) * 1.9
            away = (abs(k - 3.5) / 4) ** 2
            for b, way in ((-0.36 + 0.10 * away + 0.02, 1), (0.56 - 0.34 * away - 0.02, -1)):
                foot, tip = Vector(shell(a, b, 2.3)), Vector(shell(a, b + way * (0.25 - 0.07 * away), 2.5))
                p.spike("black_iron", tuple(foot), tuple(tip), 1.5, None)
        p.tube("bronze", rim_low, 1.15, 8)
        p.tube("bronze", rim_high, 1.0, 8)
        for q in rim_low[1::2] + rim_high[1::2]:
            p.box("gold", tuple(Vector(q) * 1.07), (0.8, 0.8, 0.8), bevel=0.2)
        for a0, a1 in ((-1.05, -0.36), (-0.32, 0.32), (0.36, 1.05)):
            p.sheet("black_iron", lambda u, v, a0=a0, a1=a1: shell(a0 + (a1 - a0) * u, 1.12 - (0.50 + 0.22 * abs((a0 + (a1 - a0) * u) / 1.05) ** 2) * v, 1.4 + 0.5 * v), 7, 5, -1.0, None, "bronze", 0.95)
        for s in (-1, 1):
            p.sheet("black_iron", lambda u, v, s=s: shell(s * (1.12 + 1.0 * u), 0.62 - 1.25 * v, 0.9), 7, 7, 1.0 if s < 0 else -1.0, None, "bronze", 0.95)
            p.torus_ring("bronze", (s * (r + 1.4), 0.5, 4.5), 6.6, 1.0, segs=28, tube_segs=7, rot=(0, math.pi / 2, 0))
            p.cyl("black_iron", (s * (r - 3) if s > 0 else -r - 3.4, 0.5, 4.5), 5.6, 5.6, 6.4, segs=22, rot=(0, math.pi / 2, 0))
        for k in range(5):
            a = math.pi + (k - 2) * 0.5
            p.sheet("black_iron", lambda u, v, a=a: shell(a + (u - 0.5) * 0.44, 0.7 - 1.3 * v, 1.0), 4, 6, -0.9, None, "bronze", 0.8)
    yoke(p)


def yoke(p):
    """Collar ring, chimneys and the hump behind the helmet."""
    p.lathe("black_iron", (0, 1.5, 0), [(13.5, 33), (14.2, 35.5), (10.8, 40.0), (7.4, 41.5), (0, 41.5)], segs=32)
    p.lathe("bronze", (0, 1.5, 0), [(6.6, 41.0), (7.8, 41.0), (7.8, 42.3), (6.2, 42.3)], segs=28, smooth=False)
    for s in (-1, 1):
        p.plate("black_iron", "bronze", 41.0, 33.4, 8.6, 15.4, 0.5, s * 0.95, 1.2, 1.0, 8, 5, 0.95, 1.1)
        p.plate("black_iron", "bronze", 40.6, 33.0, 9.0, 16.0, 0.55, math.pi - s * 0.75, 1.2, 1.0, 8, 5, 0.95, 1.1)
        p.rivets("gold", 39.4, 9.6, 3, 0.7, s * 0.95 - 0.3, 0.9)
        p.slab("black_iron", [(39, 2.0, 2.0, 5), (44, 1.9, 1.9, 5), (45.4, 1.2, 1.2, 5)], 0.9, 14)
    for s in (-1, 1):
        for a, h in ((0.62, 5.4), (1.18, 6.4)):
            foot = Vector((s * math.sin(a) * 13.2, 1.5 - math.cos(a) * 13.2, 38.0))
            p.spike("black_iron", tuple(foot), tuple(foot + Vector((s * math.sin(a) * h * 0.8, -math.cos(a) * h * 0.8, h * 0.75))), 1.35)
        p.chain("rust", [(s * 13.0, -7.6, 35.0), (s * 10.6, -13.2, 32.0), (s * 6.0, -15.2, 30.6), (s * 1.2, -15.4, 30.4)], 2.3, 0.42)
    p.spike("black_iron", (0, 14.0, 34.0), (0, 23.0, 39.0), 2.2)
    p.spike("black_iron", (0, 16.0, 26.0), (0, 25.0, 29.0), 2.2)
    chimney(p, (-15.5, 6.5, 32), 2.9, 18.5)
    chimney(p, (15.5, 6.5, 32), 2.9, 17.0)
    chimney(p, (0, 8.5, 38), 3.5, 20.0)
    p.lathe("black_iron", (-7.6, 6.5, 38), [(1.9, 0), (1.9, 6), (1.7, 6.4), (1.2, 7.8), (0, 8.4)], segs=14)
    p.lathe("bronze", (-7.6, 6.5, 38), [(1.8, 3.2), (2.4, 3.4), (2.4, 4.4), (1.8, 4.6)], segs=14, smooth=False)


def chimney(p, base, r, h):
    x, y, z = base
    p.lathe("black_iron", (x, y, z), [(r * 1.5, -3), (r * 1.5, h * 0.22), (r * 1.1, h * 0.3), (r, h * 0.34), (r, h * 0.52), (0, h * 0.52)], segs=20, smooth=False)
    p.cyl("ember", (x, y, z + h * 0.5), r * 0.9, r * 0.9, h * 0.36, segs=16)
    for k in range(9):
        a = TAU * k / 9
        p.beam("black_iron", (x + math.cos(a) * r * 0.98, y + math.sin(a) * r * 0.98, z + h * 0.5), (x + math.cos(a) * r * 0.98, y + math.sin(a) * r * 0.98, z + h * 0.86), r * 0.4, r * 0.3)
    for t, w in ((0.36, 1.22), (0.52, 1.2), (0.84, 1.22)):
        p.lathe("bronze", (x, y, z + h * t), [(r * 0.9, -0.6), (r * w, -0.5), (r * w, 0.5), (r * 0.9, 0.6)], segs=20, smooth=False)
    p.lathe("black_iron", (x, y, z + h * 0.86), [(r * 1.12, 0), (r * 1.12, h * 0.1), (r * 0.9, h * 0.14), (r * 0.72, h * 0.14), (r * 0.7, h * 0.03), (0, h * 0.03)], segs=20, smooth=False)


def head(p):
    """Riveted helmet with burning eyes under a heavy brow; the origin is the neck ring."""
    with p.at((0, -1.6, -0.4), (0.10, 0, 0), 1.24):
        helmet(p)


def helmet(p):
    for s in (-1, 1):
        p.horn("black_iron", [(s * 4.6, -0.4, 5.6), (s * 8.4, -0.8, 6.6), (s * 11.0, -2.4, 9.4), (s * 11.0, -4.4, 13.6)], 1.55)
        p.sheet("black_iron", lambda u, v, s=s: (s * (0.3 + 5.6 * u), -6.9 + 3.0 * u ** 2 - 1.0 * v, 4.9 + 2.0 * u + 1.5 * (1 - v)), 5, 2, 0.8 * s, None, "bronze", 0.5)
    for k in range(7):
        a = (k - 3) * 0.27
        p.fang("steel", (math.sin(a) * 6.6, -math.cos(a) * 6.6 - 0.35, 2.9), (1.25, 0.9, 2.2 - 0.12 * abs(k - 3)), a)
    for k in range(6):
        a = (k - 2.5) * 0.27
        p.fang("steel", (math.sin(a) * 6.9, -math.cos(a) * 6.9 - 0.35, -0.9), (1.25, 0.9, 2.0), a, down=False)
    p.lathe("black_iron", (0, 0, 0), [(5.4, -1.0), (5.6, 1.6), (5.6, 3.6), (5.2, 5.6), (3.9, 7.8), (1.8, 9.1), (0, 9.4)], segs=28)
    p.lathe("bronze", (0, 0, 0), [(5.4, 5.5), (6.1, 5.4), (6.1, 6.4), (5.0, 6.6)], segs=28, smooth=False)
    p.plate("ember", None, 5.0, 3.4, 5.75, 5.85, 0.95, 0, 0, 0, 10, 2, 0, 0.3)
    p.plate("black_iron", "bronze", 3.5, -1.0, 6.0, 6.4, 1.05, 0, 0.2, 1.0, 12, 3, 0.6, 0.6)
    for k in range(6):
        a = (k - 2.5) * 0.34
        p.beam("black_iron", (math.sin(a) * 6.5, -math.cos(a) * 6.5, 2.4), (math.sin(a) * 6.8, -math.cos(a) * 6.8, -1.2), 1.2, 0.8)
    p.box("black_iron", (0, -6.0, 4.2), (0.9, 0.7, 2.0))
    p.tube("bronze", [(0, -math.cos(a) * 5.7, 3.6 + math.sin(a) * 5.9) for a in [0.45 + 2.4 * k / 10 for k in range(11)]], 0.6, 6)
    for y, h in ((-3.0, 4.2), (0.2, 5.0), (3.2, 4.0)):
        p.spike("black_iron", (0, y, 8.6 - 0.09 * y * y), (0, y * 1.35, 8.6 + h), 0.95)
    p.rivets("gold", 6.0, 6.2, 14, 0.5)
    for s in (-1, 1):
        p.axle("black_iron", (s * 5.8, 0.4, 2.8), 1.7, 1.6)


def shoulder_arm(p, s):
    """Huge pauldron and upper arm; the origin is the shoulder joint, the elbow is ELBOW below."""
    with p.side(s):
        p.axle("black_iron", (0, 0, 0), 4.6, 7.0)

        def dome(u, v):
            a = -0.5 + (math.pi + 0.75) * u
            b = 1.35 - 1.42 * v
            r = 11.6 + 0.5 * v
            point = 1.6 * math.cos((u - 0.5) * 6) * v ** 4
            return (5.0 + math.sin(a) * math.cos(b) * r * 1.0, -math.cos(a) * math.cos(b) * r * 1.02, -1.5 + math.sin(b) * r * 1.02 - point)

        p.sheet("black_iron", dome, 20, 9, -1.4, None, "bronze", 1.5)
        for k in range(9):
            q = Vector(dome((k + 0.5) / 9, 0.93))
            p.box("gold", tuple(q + (q - Vector((5, 0, -1))).normalized() * 0.5), (0.9, 0.9, 0.9), bevel=0.25)
        p.tube("bronze", [Vector(dome(0.56, k / 10)) * 1.02 for k in range(1, 10)], 0.9, 6)
        for u, v, h in ((0.36, 0.30, 7.6), (0.56, 0.22, 8.8), (0.76, 0.30, 7.2)):
            q = Vector(dome(u, v))
            n = (q - Vector((5, 0, -6.0))).normalized()
            p.spike("black_iron", tuple(q - n * 0.2), tuple(q + n * h), 1.9)
        p.chain("rust", [(9.0, -10.4, -3.0), (13.0, -8.6, -7.6), (16.4, -3.0, -8.8), (16.6, 3.0, -4.0)], 2.2, 0.4)
        q = Vector(dome(0.22, 0.62))
        p.gear("gold", tuple(q + Vector((0.2, -1.2, 0.3))), 3.3, 10, 1.0, (-0.35, 0, 0.35))
        for k in range(3):
            q = Vector(dome(0.44 + 0.055 * k, 0.56))
            n = (q - Vector((5, 0, -1.5))).normalized()
            with p.at(tuple(q + n * 0.35), (-math.asin(n.z), 0, math.atan2(n.x, -n.y))):
                p.box("ember", (0, 0, 0), (0.95, 0.9, 3.6), bevel=0.3)
        p.box("bronze", tuple(Vector(dome(0.4, 0.12)) + Vector((0, 0, 0.8))), (6.0, 2.2, 1.6), rot=(0, 0.35, 0.2), bevel=0.4)
        e = ELBOW
        with p.along((0, 0, 0), e):
            n = Vector(e).length
            p.slab("black_iron", [(0, 3.6, 3.6), (n * 0.35, 4.4, 4.2), (n * 0.6, 3.6, 3.4), (n, 2.6, 2.6)], 0.7, 16)
            for x in (-3.2, 3.2):
                p.piston((x, -3.4, n * 0.36), (x * 0.9, -2.8, n * 0.92), 1.7, share=0.5)
            p.piston((0, 4.0, n * 0.36), (0, 3.2, n * 0.92), 1.5, share=0.5)
            p.lathe("bronze", (0, 0, n * 0.34), [(4.0, -0.9), (5.2, -0.7), (5.2, 0.7), (4.0, 0.9)], segs=20, smooth=False)
        p.axle("black_iron", e, 3.6, 8.0)


ELBOW = (5.5, -1.0, -20.0)


def forearm(p, s):
    """Forearm drum and fist; the origin is the elbow."""
    with p.side(s):
        p.slab("black_iron", [(1.5, 3.6, 3.6), (-1.5, 5.6, 5.6), (-4, 7.0, 7.0), (-15, 7.8, 7.8), (-17.5, 6.4, 6.4), (-20, 5.2, 5.6)], 0.85, 24)
        for z, r in ((-4.6, 7.2), (-14.8, 8.0)):
            p.lathe("bronze", (0, 0, z), [(r - 0.6, -1.3), (r + 0.9, -1.1), (r + 0.9, 1.1), (r - 0.6, 1.3)], segs=28, smooth=False)
            p.rivets("gold", z, r + 1.0, 14, 0.8)
        for turn in (-0.75, 0.75, 2.3, -2.3):
            p.plate("black_iron", "bronze", 1.8, -5.6, 7.0, 9.0, 0.42, turn, 0.8, 0.8, 6, 4, 0.9, 1.0)
        with p.at((0, -8.0, -9.7)):
            slits(p, 3, 1.3, 5.2, 2.5, -0.18)
        with p.at((8.0, 0, -9.7), (0, 0, math.pi / 2)):
            slits(p, 3, 1.3, 5.2, 2.5, 0.18)
        for k in range(5):
            a = -1.0 + 0.5 * k
            p.spike("black_iron", (math.cos(a) * 8.0, math.sin(a) * 8.0, -9.8), (math.cos(a) * 12.4, math.sin(a) * 12.4, -8.6), 1.25)
        p.chain("rust", [(-3.4, -8.6, -15.2), (-6.0, -9.6, -20.0), (-6.4, -8.8, -26.0)], 2.2, 0.4)
        with p.at((0, 0, -18.0), (0, 0, 0), 1.28):
            with p.at((0, 0, 18.0)):
                clenched(p)


def clenched(p):
    """The fist below the wrist: hand block, four fingers of three links, thumb and knuckle spikes."""
    p.slab("black_iron", [(-18.5, 5.0, 6.2), (-20, 5.4, 6.8), (-24.4, 5.2, 7.0), (-25.4, 4.6, 6.6)], 0.42, 16, smooth=False)
    p.sheet("black_iron", lambda u, v: (5.7 + 0.5 * math.sin(math.pi * v), -5.6 + 11.2 * u, -19.4 - 5.4 * v), 5, 4, -0.8, None, "bronze", 0.8)
    for k in range(4):
        y = -5.2 + 3.47 * k
        drop = 0.4 * abs(k - 1.4)
        for q, size, tilt in (((4.0, y, -26.6 + drop), (4.6, 3.15, 4.4), -0.30), ((1.0, y, -30.0 + drop), (5.4, 3.05, 3.4), 0.22), ((-3.2, y, -28.2 + drop), (3.4, 2.95, 5.0), 0.12)):
            p.box("black_iron", q, size, rot=(0, tilt, 0), bevel=0.55)
        p.axle("rust", (4.4, y, -29.0 + drop), 1.15, 3.0, axis="Y", cap="bronze")
        p.axle("rust", (-2.6, y, -30.6 + drop), 1.05, 3.0, axis="Y", cap="bronze")
        p.spike("steel", (5.8, y, -25.6 + drop), (9.4, y, -27.0 + drop), 1.15)
    for q, size, turn in (((-3.4, -7.8, -22.6), (4.4, 3.9, 5.6), (0.35, 0.2, 0)), ((-4.0, -8.9, -27.0), (3.9, 3.6, 5.0), (-0.15, 0.1, 0)), ((-1.2, -8.6, -30.4), (5.0, 3.4, 3.4), (-0.2, 0.4, 0))):
        p.box("black_iron", q, size, rot=turn, bevel=0.55)
    p.axle("rust", (-3.8, -8.6, -25.0), 1.5, 4.2, cap="bronze")


def thigh(p):
    p.axle("black_iron", (0, 0, 0), 4.6, 9.5)
    p.slab("black_iron", [(2, 4.0, 4.0), (-3, 5.2, 5.2), (-13, 5.6, 5.4), (-16, 4.4, 4.4), (-THIGH, 3.0, 3.0)], 0.6, 20)
    rim_plate(p, 5.0, -4.5, 6.2, 8.4, 0.95, 0, 1.2, 1.2, 5)
    p.plate("black_iron", None, -4.5, -15.0, 6.2, 6.4, 0.55, 0, 0.4, 0, 6, 4, 0, 0.8)
    for q in ((-2.6, -6.9, -6.4), (2.6, -6.9, -6.4), (-2.6, -7.0, -13.6), (2.6, -7.0, -13.6)):
        p.box("gold", q, (0.8, 0.7, 0.8), bevel=0.2)
    for s in (-1, 1):
        p.piston((s * 6.2, -2.4, -4.0), (s * 6.0, -1.4, -20.5), 1.7, share=0.5)
        rim_plate(p, 4.4, -8.0, 5.8, 7.4, 0.45, s * 1.75, 0.6, 0.8, 2)
        p.axle("black_iron", (s * 6.0, -1.2, -21.4), 3.0, 3.0)
    p.piston((0, 4.8, -6), (0, 3.2, -THIGH + 2), 1.9, share=0.55)
    p.lathe("bronze", (0, 0, -16.0), [(4.4, -1.0), (5.6, -0.8), (5.6, 0.8), (4.4, 1.0)], segs=22, smooth=False)


def shin(p):
    p.axle("black_iron", (0, 0, 0), 4.2, 9.6)
    p.slab("black_iron", [(1, 3.2, 3.2), (-4, 4.6, 4.6), (-10, 5.4, 5.0), (-17, 5.0, 4.6), (-20, 3.6, 3.6), (-SHIN, 3.0, 3.0)], 0.6, 20)
    rim_plate(p, 5.4, -7.5, 5.8, 7.8, 1.0, 0, 2.0, 2.2, 5)
    with p.at((0, -9.9, -0.6), (-0.06, 0, 0)):
        slits(p, 4, 1.05, 4.6, 2.0)
    p.spike("black_iron", (0, -7.6, 4.6), (0, -12.6, 10.4), 1.8)
    for s in (-1, 1):
        p.spike("black_iron", (s * 4.6, -6.4, 3.6), (s * 7.8, -9.6, 7.4), 1.3)
    p.plate("black_iron", "bronze", -8.5, -20.5, 6.4, 5.8, 0.8, 0, 0.5, 0.0, 8, 5, 0.9, 1.0)
    p.beam("bronze", (0, -7.2, -9), (0, -6.6, -20), 0.8, 0.8)
    for s in (-1, 1):
        rim_plate(p, -5.0, -17.0, 6.2, 6.4, 0.42, s * 1.8, 0.8, 0.8, 2)
        p.piston((s * 6.4, 0.6, -5.5), (s * 5.4, 0.2, -22.5), 1.6, share=0.6)
        p.axle("black_iron", (s * 5.2, 0, -SHIN + 1.0), 2.7, 2.6)
        p.box("bronze", (s * 6.4, 0.6, -4.8), (3.0, 3.6, 3.0), bevel=0.5)
    rim_plate(p, 3.0, -9.0, 5.2, 6.6, 0.8, math.pi, 1.0, 1.0, 3)


def foot(p):
    p.axle("black_iron", (0, 0, 0), 3.2, 8.6)
    p.slab("black_iron", [(-0.5, 4.2, 4.2, -0.5), (-2.5, 5.6, 6.0, -1.0), (-4.6, 6.0, 7.0, -1.2), (-ANKLE + 0.2, 6.2, 7.2, -1.2)], 0.45, 20)
    p.box("black_iron", (0, 0.4, -ANKLE + 0.6), (12.4, 13.0, 1.2), bevel=0.35)

    def instep(u, v):
        x = (u - 0.5) * 12.6
        return (x, -3.0 - 5.4 * v, -1.4 - 1.5 * v - 1.6 * abs(2 * u - 1) ** 2.4)

    p.sheet("black_iron", instep, 8, 4, 0.9, None, "bronze", 0.9)
    for x, w, reach, turn in ((-4.6, 4.0, 13.0, 0.14), (0, 4.3, 14.6, 0.0), (4.6, 4.0, 13.0, -0.14)):
        with p.at((x, -7.4, 0), (0, 0, turn)):
            deep = reach - 7.0
            rings = [[(-w / 2, y, -ANKLE), (w / 2, y, -ANKLE), (w / 2, y, top), (w / 2 - 0.7, y, top + 0.7), (-w / 2 + 0.7, y, top + 0.7), (-w / 2, y, top)] for y, top in ((0, -2.9), (-deep * 0.45, -2.9), (-deep * 0.85, -3.8), (-deep, -4.7))]
            p.loft("black_iron", rings, smooth=False)
            p.spike("steel", (0, -deep + 0.3, -4.9), (0, -deep - 3.4, -ANKLE + 0.1), 1.15)
            p.box("rust", (0, -deep / 2 - 0.1, -ANKLE + 0.5), (w + 0.3, deep + 0.4, 1.0), bevel=0.2)
    for s in (-1, 1):
        p.box("black_iron", (s * 4.0, 7.2, -4.2), (4.6, 4.4, 3.6), rot=(0, 0, s * 0.2), bevel=0.6)
        p.box("rust", (s * 4.0, 7.4, -ANKLE + 0.5), (5.0, 4.8, 1.0), rot=(0, 0, s * 0.2), bevel=0.2)
        p.box("gold", (s * 4.4, -4.8, -1.9), (0.8, 0.8, 0.7), bevel=0.2)
        p.axle("black_iron", (s * 5.4, 3.4, -2.6), 2.2, 2.0)
    p.beam("bronze", (-5.6, -1.6, -1.2), (5.6, -1.6, -1.2), 1.4, 2.2)


if __name__ == "__main__":
    build({"overlord_body": body, "overlord_head": head, "overlord_shoulder_left": lambda p: shoulder_arm(p, 1), "overlord_shoulder_right": lambda p: shoulder_arm(p, -1),
           "overlord_fist_left": lambda p: forearm(p, 1), "overlord_fist_right": lambda p: forearm(p, -1), "overlord_leg_thigh": thigh, "overlord_leg_shin": shin, "overlord_leg_foot": foot})
