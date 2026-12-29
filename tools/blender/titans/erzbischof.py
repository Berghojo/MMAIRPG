"""The archbishop of the black mass on a floating gothic altar, after docs/concept/titan_erzbischof.png."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from titan_kit import TAU, Vector, build, lerp  # noqa: E402

ALTAR = 28.0
ROBE = [(0.0, 5.2, 4.4), (0.12, 7.6, 6.2), (0.3, 8.6, 7.2), (0.5, 10.8, 9.6), (0.75, 14.6, 13.0), (1.0, 18.5, 16.0)]


def altar(p):
    r = ALTAR
    p.lathe("ashlar_dark", (0, 0, 0), [(0, 0.4), (9.5, 0.4), (9.7, 0.15), (r - 2.6, 0.15), (r - 2.4, 0.0)], segs=48, smooth=False)
    for radius, wide in ((13.0, 0.34), (14.4, 0.2), (9.0, 0.22)):
        p.lathe("violet", (0, 0, 0), [(radius - wide, 0.2), (radius - wide, 0.62), (radius + wide, 0.62), (radius + wide, 0.2)], segs=48, smooth=False)
    for k in range(8):
        a = TAU * k / 8
        p.beam("violet", (math.sin(a) * 9, math.cos(a) * 9, 0.45), (math.sin(a) * 13, math.cos(a) * 13, 0.45), 0.3, 0.3)
    for k in range(24):
        a = TAU * k / 24
        p.beam("black_iron", (math.sin(a) * 15.5, math.cos(a) * 15.5, 0.16), (math.sin(a) * 21, math.cos(a) * 21, 0.16), 0.22, 0.12)
    p.lathe("gold", (0, 0, 0), [(r - 2.6, 0.0), (r - 2.4, 0.7), (r - 0.6, 0.9), (r, 0.4), (r, -0.6), (r - 0.7, -1.1), (r - 1.2, -1.6)], segs=48, smooth=False)
    p.lathe("ashlar", (0, 0, 0), [(r - 1.3, -1.2), (r - 1.6, -4.6), (r - 2.8, -6.6), (r - 6.5, -8.4), (r - 11, -9.4), (r - 13.0, -10.6), (0, -10.8)], segs=48, smooth=False)
    p.lathe("gold", (0, 0, 0), [(r - 2.6, -6.2), (r - 2.2, -6.6), (r - 2.7, -7.3), (r - 3.4, -7.0)], segs=48, smooth=False)
    for ring, count in ((r - 3.4, 48), (r - 8.0, 36), (11.6, 22)):
        for k in range(count):
            a = TAU * k / count
            p.beam("black_iron", (math.sin(a) * (ring - 2.1), math.cos(a) * (ring - 2.1), 0.17), (math.sin(a) * (ring + 2.0), math.cos(a) * (ring + 2.0), 0.17), 0.16, 0.12)
        p.torus_ring("black_iron", (0, 0, 0.17), ring - 2.1, 0.08, segs=48, tube_segs=4)
    for k in range(64):
        a = TAU * (k + 0.5) / 64
        if min(k % 8, 7 - k % 8) == 0:
            continue
        x, y = math.sin(a) * (r - 1.5), -math.cos(a) * (r - 1.5)
        p.lathe("gold", (x, y, 0.7), [(0.36, 0), (0.2, 0.3), (0.26, 0.9), (0.14, 1.5), (0.3, 1.9)], segs=6)
        if k % 2:
            p.cyl("cloth_white", (x, y, 2.9), 0.18, 0.18, 0.9, segs=6)
            p.lathe("soul", (x, y, 3.8), [(0.12, 0), (0.16, 0.2), (0, 0.8)], segs=6)
    p.torus_ring("gold", (0, 0, 2.6), r - 1.5, 0.22, segs=64, tube_segs=6)
    for k in range(40):
        a = TAU * k / 40
        for z, radius, low in ((-4.6, r - 1.6, -1.6), (-8.4, r - 6.5, -6.8)):
            p.beam("ashlar_dark", (math.sin(a) * (radius - 0.1), -math.cos(a) * (radius - 0.1), z), (math.sin(a) * (radius + (0.35 if low > -3 else 3.4)), -math.cos(a) * (radius + (0.35 if low > -3 else 3.4)), low), 0.16, 0.3)
    bays = 16
    for k in range(bays):
        a = TAU * (k + 0.5) / bays
        with p.at((0, 0, 0), (0, 0, a)):
            half = math.pi / bays * (r - 1)
            for s in (-1, 1):
                steps = [(s * half * (1 - t ** 1.9), -6.2 + 4.4 * t) for t in (0, 0.25, 0.5, 0.75, 1.0)]
                for (x0, z0), (x1, z1) in zip(steps[:-1], steps[1:]):
                    y0, y1 = (-math.sqrt((r - 1.05) ** 2 - x * x) for x in (x0, x1))
                    p.beam("gold", (x0, y0, z0), (x1, y1, z1), 0.6, 0.8)
                p.beam("gold", (s * half * 0.45, -r + 1.5, -6.3), (s * half * 0.45, -r + 1.5, -3.6), 0.3, 0.4)
            p.torus_ring("gold", (0, -r + 1.6, -3.4), 0.9, 0.18, segs=10, tube_segs=4, rot=(math.pi / 2, 0, 0))
            p.box("black_iron", (0, -r + 1.9, -4.2), (half * 1.3, 0.8, 3.6))
            for x in (-half * 0.3, half * 0.3):
                p.box("amber", (x, -r + 1.62, -5.0), (half * 0.42, 0.3, 1.9), bevel=0.1)
                p.beam("gold", (x, -r + 1.42, -6.1), (x, -r + 1.42, -3.9), 0.16, 0.2)
                p.beam("gold", (x - half * 0.24, -r + 1.42, -4.9), (x + half * 0.24, -r + 1.42, -4.9), 0.16, 0.2)
            for s in (-1, 1):
                p.lathe("gold", (s * half * 0.98, -math.sqrt((r - 1.0) ** 2 - half * half) - 0.1, -6.4), [(0.7, 0), (0.6, -0.8), (0.3, -1.3), (0.36, -1.7), (0, -2.6)], segs=6, smooth=False)
    for k in range(8):
        a = TAU * k / 8
        front = k == 0
        with p.at((0, 0, 0), (0, 0, a)):
            tall = 6.5 if front else 7.5
            y = -r - 0.1
            p.box("ashlar_dark", (0, y + 0.5, -2.8), (3.0, 2.6, 7.0), bevel=0.2)
            for s in (-1, 1):
                p.box("gold", (s * 1.6, y - 0.4, -2.8), (0.6, 1.2, 7.4), bevel=0.1)
            for z in (0.9, -6.4):
                p.box("gold", (0, y + 0.2, z), (4.4, 3.8, 0.9), bevel=0.2)
            p.box("ashlar_dark", (0, y + 0.4, 3.0), (2.4, 2.4, tall * 0.55), bevel=0.15)
            for s in (-1, 1):
                p.beam("gold", (s * 1.2, y - 0.8, 1.2), (s * 1.2, y - 0.8, 4.4), 0.4, 0.4)
                p.beam("gold", (s * 1.2, y - 0.8, 4.2), (0, y - 0.8, 5.6), 0.4, 0.4)
            p.cross("gold", (0, y - 0.95, -2.6), 3.8, 0.35)
            for z in (-5.2, -4.4, 0.0):
                p.beam("gold", (-1.4, y - 0.9, z), (1.4, y - 0.9, z), 0.22, 0.3)
            for sx in (-1, 1):
                for sy in (-1, 1):
                    p.cone("gold", (sx * 1.7, y + 0.2 + sy * 1.5, 1.3), 0.42, 1.9, segs=4, smooth=False)
                    p.cone("gold", (sx * 1.35, y + 0.4 + sy * 1.35, 5.2), 0.3, 1.5, segs=4, smooth=False)
            p.box("gold", (0, y + 0.4, 5.0), (3.2, 3.2, 0.6), bevel=0.1)
            p.cone("gold", (0, y + 0.4, 5.2), 1.7, 4.4, segs=4, smooth=False)
            p.lathe("gold", (0, y + 0.4, 9.2), [(0, 0.9), (0.45, 0.35), (0, -0.5)], segs=8)
            p.lathe("gold", (0, y + 0.3, -6.8), [(1.9, 0), (1.5, -1.2), (0.7, -1.8), (0.8, -2.4), (0, -3.6)], segs=8, smooth=False)
    with p.at((0, -ALTAR - 1.6, -3.4)):
        p.box("ashlar_dark", (0, 0.5, 0), (6.2, 2.4, 9.6), bevel=0.2)
        for s in (-1, 1):
            p.box("gold", (s * 3.2, -0.2, -0.4), (0.8, 2.8, 9.4), bevel=0.15)
            p.beam("gold", (s * 4.2, -0.4, 4.2), (0, -0.4, 8.6), 1.0, 2.8)
        p.box("gold", (0, -0.2, -5.0), (7.6, 3.2, 1.0), bevel=0.2)
        p.loft("ashlar_dark", [[(-3.2, y, 4.2), (3.2, y, 4.2), (0, y, 7.8)] for y in (-0.9, 1.5)], smooth=False)
        p.cross("gold", (0, -1.0, -0.2), 7.2, 0.6)
        p.lathe("gold", (0, 0.4, -5.4), [(2.6, 0), (2.0, -1.4), (0.8, -2.4), (0.9, -3.2), (0, -5.0)], segs=8, smooth=False)
        p.lathe("gold", (0, 0.4, 8.8), [(0, 4.6), (0.9, 1.6), (1.2, 0.8), (0.6, 0), (0, -0.4)], segs=4, smooth=False)


def heart(p):
    """What hangs below the altar and turns."""
    for z, r in ((0, 12.5), (-4.2, 8.6)):
        p.torus_ring("bronze", (0, 0, z), r, 0.55, segs=40, tube_segs=6)
        p.torus_ring("violet", (0, 0, z), r - 1.5, 0.42, segs=40, tube_segs=5)
        for k in range(6):
            a = TAU * k / 6 + z
            c, s = math.cos(a), math.sin(a)
            p.tube("gold", [(c * r - s * 1.2, s * r + c * 1.2, z), (c * r + s * 1.2, s * r - c * 1.2, z)], 1.0, 8)
            p.beam("bronze", (c * 2.4, s * 2.4, z + 0.8), (c * r, s * r, z), 0.6, 0.6)
    p.lathe("gold", (0, 0, 0), [(2.4, 2.2), (2.4, -5.0), (3.4, -5.6), (3.4, -6.6), (2.2, -7.2), (1.4, -8.2), (1.9, -9.2), (1.9, -10.0), (0.9, -10.8), (0, -14.4)], segs=20, smooth=False)


def folds(a, v, count, deep):
    return deep * v ** 0.8 * (math.sin(a * count + 1.3 * math.sin(a * 2 + v)) + 0.35 * math.sin(a * count * 2.3 + 2))


def robe(p):
    """Under-robe, mantle, plates and stole; the origin is the floor of the altar."""
    top = 47.0

    def gown(u, v):
        a = TAU * u
        rx, ry = lerp(ROBE, v)
        r = 1 + folds(a, v, 13, 0.055)
        return (math.sin(a) * rx * r, -math.cos(a) * ry * r, top * (1 - v) + 0.9 + 0.7 * math.sin(a * 9) * v ** 6)

    p.sheet("cloth_dusk", gown, 110, 18, 0.4, closed=True)
    for v in (0.9, 0.94):
        p.tube("gold", [Vector(gown(k / 160 % 1.0, v)) * 1.006 for k in range(161)], 0.2, 5)
    for a0, reach in ((-0.62, 0.9), (0.72, 0.86), (-1.25, 0.8), (1.5, 0.75), (2.4, 0.8), (-2.3, 0.85)):
        line = []
        for k, dv in enumerate((0.35, 0.44, 0.5, 0.6, 0.66, 0.78, 0.86, 0.96)):
            v = 1 - (1 - dv) * reach
            q = Vector(gown((a0 + 0.05 * (-1) ** k) / TAU % 1.0, v))
            line.append(q * 1.012 + Vector((q.x, q.y, 0)) * 0.022)
        p.tube("violet", line, [0.12, 0.3, 0.34, 0.4, 0.36, 0.34, 0.26, 0.08], 5)
    for s in (-1, 1):
        for row, (z, reach, drop, half) in enumerate(((36.0, 9.6, 4.6, 0.36), (29.5, 11.6, 6.6, 0.36), (21.0, 14.2, 8.0, 0.36))):
            turn = s * (0.86 + 0.06 * row)
            p.plate("bronze", "gold", z, z - drop, reach, reach + 1.6, half, turn, 0.5, 0.0, 7, 4, 0.7, 0.9, 0.92)
            for low in (0.16, 0.84):
                line = [(math.sin(turn + half * t / 6) * (reach + 1.6 * low + 1.1), -math.cos(turn + half * t / 6) * (reach + 1.6 * low + 1.1) * 0.92, z - drop * low) for t in range(-5, 6)]
                p.tube("gold", line, 0.2, 5)
            for t in range(-4, 5):
                b = turn + half * t / 5
                p.bolt("gold", (math.sin(b) * (reach + 1.75), -math.cos(b) * (reach + 1.75) * 0.92, z - drop * 0.27), (math.sin(b), -math.cos(b), 0), 0.42)
            for t in (-0.42, 0.42):
                b = turn + half * t
                p.beam("leather_brown", (math.sin(b) * (reach + 0.9), -math.cos(b) * (reach + 0.9) * 0.92, z + 1.4), (math.sin(b) * (reach + 2.4), -math.cos(b) * (reach + 2.4) * 0.92, z - drop - 0.6), 0.9, 0.35)
            for k in (-1, 1):
                b = turn + k * half * 0.86
                p.box("gold", (math.sin(b) * (reach + 1.2), -math.cos(b) * (reach + 1.2) * 0.92, z - drop * 0.55), (1.3, 1.1, 1.6), rot=(0, 0, b), bevel=0.25)
        p.sheet("cloth_cream", lambda u, v, s=s: ((s * (2.6 + 1.1 * v)) + (u - 0.5) * (2.6 + 0.8 * v), -lerp([(0, 6.4), (0.3, 8.6), (0.6, 11.8), (1, 15.4)], v) - 0.5, 45.5 - 32.0 * v - 2.6 * (1 - abs(2 * u - 1)) * v ** 6), 5, 14, -0.5, None, "gold", 0.55)
        p.cross("gold", (s * 3.7, -16.1, 17.4), 3.6, 0.5, (0.32, 0, 0))

    def apron(u, v):
        y = lerp([(0, 7.0), (0.3, 9.6), (0.6, 12.8), (1, 17.4)], v)
        return ((u - 0.5) * (5.6 + 4.4 * v), -y - 0.9 * (1 - (2 * u - 1) ** 2), 41 - 37.5 * v - 2.0 * (1 - abs(2 * u - 1)) * v ** 6)

    p.sheet("cloth_black", apron, 8, 14, -0.6, None, "gold", 0.8)
    p.sheet("cloth_cream", lambda u, v: tuple(Vector(apron(0.12 + 0.76 * u, 0.74 + 0.235 * v)) + Vector((0, -0.35, 0))), 8, 5, -0.4, None, "gold", 0.55)
    p.cross("gold", (0, -14.9, 19.5), 13.0, 0.8, (0.38, 0, 0))
    for s in (-1, 1):
        p.beam("gold", (s * 3.9, -16.2, 11.4), (0, -17.7, 6.2), 0.6, 0.6)
    p.sheet("cloth_black", lambda u, v: ((u - 0.5) * 8.4, -7.0 - 2.6 * v - 0.8 * (1 - (2 * u - 1) ** 2), 47 - 11 * v - 2.0 * (1 - abs(2 * u - 1)) * v ** 4), 8, 6, -0.6, None, "gold", 0.6)
    for z, w in ((44.5, 3.8), (41.6, 3.4), (38.8, 2.8)):
        p.beam("gold", (-w, -8.0 - (47 - z) * 0.24, z), (0, -9.4 - (47 - z) * 0.24, z - 1.0), 0.6, 0.5)
        p.beam("gold", (w, -8.0 - (47 - z) * 0.24, z), (0, -9.4 - (47 - z) * 0.24, z - 1.0), 0.6, 0.5)
    p.ornament(lambda u, v: tuple(Vector(apron(0.12 + 0.76 * u, 0.74 + 0.235 * v)) + Vector((0, -0.35, 0))), 0.5, 0.45, 5.6, 4.4)
    for t in (0.10, 0.17, 0.24):
        p.ornament(apron, 0.5, t, 2.2, 3.4)
    p.cross("gold", (0, -10.8, 37.0), 6.4, 0.7, (0.2, 0, 0))
    p.chain("gold", [(-5.2, -7.4, 48.6), (-3.4, -9.2, 45.0), (0, -10.4, 42.2), (3.4, -9.2, 45.0), (5.2, -7.4, 48.6)], 1.3, 0.24)

    mantle_back(p)
    collar(p)


def mantle_back(p):
    """The wide outer mantle that falls behind and beside the robe and swings out at the hem."""

    def mantle(u, v):
        a = 0.95 + (TAU - 1.9) * u
        side = abs(math.sin(a)) ** 1.5
        rx = lerp([(0, 6.2), (0.14, 10.4), (0.4, 14.6), (0.7, 23.5), (1, 34.0)], v) * (0.84 + 0.16 * side)
        ry = lerp([(0, 5.0), (0.14, 7.6), (0.4, 11.0), (0.7, 15.5), (1, 20.5)], v)
        wave = 1 + folds(a, v, 11, 0.085)
        z = 50 - (43 - 11.0 * side) * v + 2.8 * math.sin(a * 7 + 1) * v ** 3
        return (math.sin(a) * rx * wave, -math.cos(a) * ry * wave, z)

    p.sheet("cloth_cream", mantle, 96, 20, 0.6, "cloth_violet", "gold", 0.9)
    for k in range(11):
        u = 0.045 + 0.91 * k / 10
        p.ornament(mantle, u, 0.79 if k % 2 == 0 else 0.7, 8.6 if k % 2 == 0 else 6.4)
        p.ornament(mantle, u, 0.42 if k % 2 == 0 else 0.36, 4.6)
    for v in (0.2, 0.225):
        p.trace("gold", mantle, [(0.02 + 0.96 * k / 40, v) for k in range(41)], 0.2)
    for u0, lean in ((0.03, 0.5), (0.10, -0.4), (0.19, 0.5), (0.81, -0.5), (0.90, 0.4), (0.97, -0.5)):
        line = []
        for k in range(9):
            v = 0.34 + 0.07 * k
            q = Vector(mantle(min(0.99, max(0.01, u0 + 0.004 * lean * k + 0.006 * (-1) ** k)), v))
            line.append(q - Vector((q.x, q.y, 0)).normalized() * 1.0)
        p.tube("violet", line, [0.06, 0.2, 0.28, 0.32, 0.34, 0.32, 0.26, 0.18, 0.05], 5)

def collar(p):
    def cape(u, v):
        a = 1.0 + (TAU - 2.0) * u
        r = 1 + 0.035 * v * math.sin(a * 10)
        return (math.sin(a) * (6.2 + 8.6 * v ** 0.8) * r, -math.cos(a) * (5.4 + 6.4 * v ** 0.8) * r, 52.8 - 9.6 * v - 1.4 * abs(math.sin(a * 5)) * v)

    p.sheet("cloth_cream", cape, 40, 8, 0.5, "cloth_violet", "gold", 0.8)
    for k in range(9):
        p.ornament(cape, 0.06 + 0.88 * k / 8, 0.56, 4.0)
    for turn in (-0.62, 0.62):
        p.plate("cloth_violet", "gold", 53.2, 47.4, 5.0, 9.4, 0.7, turn, 0.6, 1.8, 9, 6, 0.8, 0.8, 0.9)
    p.plate("cloth_violet", "gold", 54.0, 46.0, 5.2, 12.2, 1.55, math.pi, 0.8, 0.0, 18, 5, 0.8, 0.8, 0.8)
    for s in (-1, 1):
        p.plate("cloth_cream", "gold", 52.4, 43.6, 6.4, 14.6, 0.75, s * 1.35, 1.8, 2.4, 9, 6, 0.9, 0.9, 0.86)
        with p.at((s * 6.2, -8.4, 49.4), (0.5, 0, s * 0.55)):
            p.torus_ring("gold", (0, 0, 0), 1.9, 0.42, segs=20, tube_segs=6, rot=(math.pi / 2, 0, 0))
            p.cyl("bronze", (0, 0.3, 0), 1.8, 1.8, 0.7, segs=18, rot=(math.pi / 2, 0, 0))
            p.cross("gold", (0, -0.5, 0), 2.6, 0.4)
    p.plate("gold", None, 49.8, 47.2, 6.6, 8.6, 1.2, 0, 0.5, 2.6, 12, 3, 0.6, 1.1, 0.95)
    p.lathe("violet", (0, -10.4, 46.4), [(0, 1.0), (0.8, 0.2), (0.8, -0.2), (0, -1.0)], segs=8, smooth=False)
    p.torus_ring("gold", (0, -10.3, 46.4), 1.3, 0.3, segs=14, tube_segs=5, rot=(math.pi / 2, 0, 0))


def head(p):
    """Black bone mask under the mitre; the origin is the neck."""
    p.tube("glove_plum", [(0, 0.4, -2.5), (0, 0, 2.4)], [2.4, 2.1], 14)
    with p.at((0, 0, 5.4)):
        p.head_form("eye_dark", 9.4, [(0, -0.1, 0.05, 0.2, 0.05), (0, 0.13, 0.26, 0.05, 0.05), (-0.13, 0.04, 0.08, 0.05, -0.09), (0.13, 0.04, 0.08, 0.05, -0.09), (-0.2, -0.12, 0.07, 0.1, 0.03), (0.2, -0.12, 0.07, 0.1, 0.03)], 32, 24)
        p.loft("porcelain", [[(-x, -y, z), (x, -y, z), (x * 0.4, -y - 0.35, z)] for x, y, z in ((0.55, 4.3, 1.3), (0.8, 4.55, 0.2), (0.75, 4.55, -2.4), (0.15, 3.7, -4.6))], smooth=False)
        for s in (-1, 1):
            p.loft("porcelain", [[(s * a, -y, z), (s * b, -y + 0.5, z - 0.1), (s * b, -y + 0.6, z - 0.75), (s * a, -y + 0.1, z - 0.9)] for a, b, y, z in ((0.5, 0.6, 4.4, 1.7), (1.2, 1.3, 4.25, 1.85), (2.6, 2.7, 3.2, 2.2))], smooth=False)
            p.loft("porcelain", [[(s * (x - 0.35), -y, z), (s * (x + 0.35), -y + 0.3, z), (s * x, -y - 0.3, z)] for x, y, z in ((2.5, 3.3, -0.4), (2.0, 3.8, -1.8), (1.2, 3.9, -3.6))], smooth=False)
            p.lathe("violet", (s * 1.35, -3.75, 0.55), [(0, 0.26), (0.55, 0), (0, -0.26)], segs=8)
            p.sheet("cloth_cream", lambda u, v, s=s: (s * (3.4 + 1.0 * math.sin(3 * v) + 0.6 * v), -2.2 + 4.2 * u - 0.6 * v, 7.0 - 12.6 * v), 5, 9, 0.4, None, "gold", 0.4)

    def mitre(u, v):
        a = TAU * u
        lift = v ** 0.9
        peak = (abs(math.cos(a)) ** 1.6)
        r = lerp([(0, 3.9), (0.35, 4.6), (0.7, 3.4), (1, 0.5)], lift)
        return (math.sin(a) * r, -math.cos(a) * r * (0.98 - 0.45 * lift), 8.0 + lift * (10.4 + 4.4 * peak))

    p.sheet("silver", mitre, 36, 12, 0.4, closed=True)
    for u in (0.0, 0.25, 0.5, 0.75):
        p.ornament(mitre, max(0.01, u), 0.52, -4.6, 3.6, lift=0.5)
        p.ornament(mitre, max(0.01, u), 0.22, -2.0, 2.6, lift=0.5)
    p.rivets("gold", 8.0, 4.85, 20, 0.36)
    p.lathe("gold", (0, 0, 8.0), [(4.1, -0.9), (4.7, -0.6), (4.8, 0.8), (4.2, 1.1), (3.7, 0.2)], segs=28, smooth=False)
    for a0 in (0, math.pi):
        line = [Vector(mitre(a0 / TAU, k / 8)) * 1.0 + Vector((0, -0.25 if a0 == 0 else 0.25, 0)) for k in range(9)]
        p.tube("gold", line, 0.5, 6)
        for s in (-1, 1):
            line = [Vector(mitre(((a0 + s * (0.95 * (1 - (k / 8) ** 2))) / TAU) % 1.0, 0.1 + 0.88 * k / 8)) for k in range(9)]
            p.tube("gold", [q * 1.0 + Vector((q.x, q.y, 0)).normalized() * 0.2 for q in line], 0.4, 6)
    p.lathe("gold", (0, 0, 22.6), [(0, 2.2), (0.6, 0.6), (0.8, 0), (0, -0.8)], segs=8, smooth=False)


def halo(p):
    """The burning sun wheel behind the head; turns around its centre."""
    rot = (math.pi / 2, 0, 0)
    p.torus_ring("halo", (0, 0, 0), 12.4, 0.62, segs=56, tube_segs=6, rot=rot)
    p.torus_ring("halo", (0, 0, 0), 10.6, 0.28, segs=48, tube_segs=5, rot=rot)
    p.torus_ring("halo", (0, 0, 0), 5.6, 0.3, segs=36, tube_segs=5, rot=rot)
    for k in range(24):
        a = TAU * k / 24
        c, s = math.cos(a), math.sin(a)
        p.beam("halo", (c * 5.6, 0, s * 5.6), (c * 10.6, 0, s * 10.6), 0.26, 0.26)
    for k in range(16):
        a = TAU * k / 16
        c, s = math.cos(a), math.sin(a)
        long = 20.5 if k % 4 == 0 else 16.8 if k % 2 == 0 else 14.8
        p.loft("halo", [[(c * 12.4 - s * w, y, s * 12.4 + c * w) for w, y in ((-0.75, 0), (0, -0.4), (0.75, 0), (0, 0.4))], [(c * long - s * w, y, s * long + c * w) for w, y in ((-0.05, 0), (0, -0.05), (0.05, 0), (0, 0.05))]], smooth=False)


def sleeve(p, s, elbow, wrist, drop):
    """Wide hanging sleeve from the shoulder at the origin to the wrist."""
    e, w = Vector(elbow), Vector(wrist)

    def cloth(u, v):
        t = v * 2
        axis = e * t if t < 1 else e + (w - e) * (t - 1)
        a = TAU * u
        d = (w * 0.5 + e * 0.5).normalized()
        x = d.cross(Vector((0, 0, 1))).normalized()
        z = x.cross(d)
        r = lerp([(0, 4.6), (0.4, 4.4), (0.8, 4.6), (1, 5.0)], v)
        hang = max(0.0, -math.cos(a)) ** 1.3 * drop * v ** 1.6
        q = axis + x * math.sin(a) * r * (1 - 0.35 * v * max(0.0, -math.cos(a))) + z * math.cos(a) * r
        return tuple(q + Vector((0, 0, -hang)) + d * 0.25 * hang * math.sin(a * 5) * 0.3)

    p.sheet("cloth_cream", cloth, 28, 14, -0.5, "cloth_violet", "gold", 0.9, closed=True, edges="b")
    middle = (e.x * 0.9, e.y * 0.9)
    for u in (0.32, 0.5, 0.68):
        for v, h in ((0.36, 3.6), (0.62, 5.0), (0.86, 5.6)):
            p.ornament(cloth, u, v, h, centre=middle)
    d = (w - e).normalized()
    p.tube("glove_plum", [e * 0.4, e, w - d * 2.4, w + d * 0.6], [2.6, 2.5, 1.9, 1.5], 14)
    with p.along(e, w):
        z = (w - e).length - 3.0
        p.lathe("gold", (0, 0, z), [(1.9, -1.4), (2.6, -1.6), (2.9, 0), (2.6, 1.6), (1.7, 1.4)], segs=18, smooth=False)
        p.lathe("bronze", (0, 0, z - 3.4), [(2.0, -1.0), (2.5, -1.0), (2.6, 1.0), (2.0, 1.0)], segs=18, smooth=False)


def arm_blessing(p):
    """The right arm, held out with an open palm."""
    elbow, wrist = (-9.5, -4.5, -5.5), (-19.5, -8.5, 1.5)
    sleeve(p, -1, elbow, wrist, 22.0)
    with p.at(wrist, (0.0, 1.95, 0.35)):
        p.hand("glove_plum", 7.6, [0.10, 0.16, 0.2, 0.3], 0.3, 0.1)


def arm_staff(p):
    """The left arm with the staff of the soul lantern."""
    elbow, wrist = (7.5, -2.5, -7.5), (12.6, -8.6, -2.0)
    sleeve(p, 1, elbow, wrist, 19.0)
    x, y = 16.0, -9.6
    with p.at((13.2, -9.6, 0.2), (0.0, -1.35, 0.0), (1, -1, 1)):
        p.hand("glove_plum", 6.8, 1.25, 0.03, 0.75)
    low = -49.0
    p.lathe("gold", (x, y, 0), [(0, low), (1.9, low + 0.2), (1.9, low + 2.6), (1.3, low + 3.0), (1.3, low + 5.0), (1.8, low + 5.6), (1.8, low + 6.6), (0.95, low + 7.4), (0.95, -16), (1.5, -15.6), (1.5, -14.4), (0.95, -14)], segs=14, smooth=False)
    p.cyl("violet", (x, y, -14), 0.7, 0.7, 5.4, segs=10)
    for k in range(3):
        a = TAU * k / 3
        p.beam("gold", (x + math.cos(a) * 1.05, y + math.sin(a) * 1.05, -14.4), (x + math.cos(a) * 1.05, y + math.sin(a) * 1.05, -8.4), 0.4, 0.4)
    p.lathe("gold", (x, y, 0), [(0.95, -9), (1.5, -8.6), (1.5, -7.4), (0.9, -7), (0.9, 9), (1.6, 9.6), (1.6, 11), (1.1, 11.6), (2.0, 12.6), (3.4, 13.4), (3.4, 14.4), (0, 14.4)], segs=16, smooth=False)
    p.lathe("soul", (x, y, 0), [(0, 14.4), (2.9, 14.4), (2.7, 22), (0, 22)], segs=8, smooth=False)
    for k in range(8):
        a = TAU * k / 8
        c, s = math.cos(a), math.sin(a)
        p.beam("gold", (x + c * 3.2, y + s * 3.2, 14), (x + c * 3.0, y + s * 3.0, 22), 0.55, 0.55)
        if k % 2 == 0:
            p.curve("gold", [(x + c * 2.6, y + s * 2.6, 25.4), (x + c * 5.4, y + s * 5.4, 26.6), (x + c * 6.6, y + s * 6.6, 23.6), (x + c * 5.6, y + s * 5.6, 21.6)], [0.5, 0.5, 0.42, 0.2], 6)
            p.chain("gold", [(x + c * 6.4, y + s * 6.4, 23.2), (x + c * 6.4, y + s * 6.4, 17.6)], 1.2, 0.2)
            p.lathe("gold", (x + c * 6.4, y + s * 6.4, 16.8), [(0, 1.0), (0.6, 0), (0, -2.0)], segs=6, smooth=False)
    p.lathe("gold", (x, y, 0), [(3.0, 21.6), (4.1, 22), (4.1, 23), (3.4, 23.6), (3.0, 25.4), (1.7, 27), (0.8, 27.6), (1.1, 28.4), (0.5, 29), (0, 29)], segs=16, smooth=False)
    p.cross("gold", (x, y, 32.0), 6.2, 0.8)


def altar_lantern(p):
    """Hangs from an iron arm at the rim of the altar."""
    p.chain("gold", [(0, 0, 0), (0, 0, -3.4)], 1.5, 0.28)
    with p.at((0, 0, -3.2)):
        p.lantern("soul", 11.5)


build({"archon_altar": altar, "archon_heart": heart, "archon_robe": robe, "archon_head": head, "archon_halo": halo, "archon_arm_open": arm_blessing, "archon_arm_staff": arm_staff,
       "archon_lantern": altar_lantern})
