"""The chronophage monarch floating in their gyroscope, after docs/concept/titan_monarch.png."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from titan_kit import TAU, Vector, build, glide, lerp  # noqa: E402
from titan_settle import hang  # noqa: E402

RING = 38.0


def band_ring(p, r, half, deep, plates=24, light="bronze"):
    """A flat ring in the XZ plane: dark core, golden rims, bright plates between rivets."""
    def cut(rows, mat):
        bm_rows = []
        n = 72
        for k in range(n):
            a = TAU * k / n
            bm_rows.append([(math.cos(a) * (r + x), y, math.sin(a) * (r + x)) for x, y in rows])
        bm = p._bm(mat)
        made = [[bm.verts.new(q) for q in ring] for ring in bm_rows]
        m = len(rows)
        for k in range(n):
            for j in range(m):
                bm.faces.new((made[k][j], made[k][(j + 1) % m], made[(k + 1) % n][(j + 1) % m], made[(k + 1) % n][j]))

    cut([(-half * 0.8, -deep * 0.7), (half * 0.8, -deep * 0.7), (half * 0.8, deep * 0.7), (-half * 0.8, deep * 0.7)], "bronze")
    for s in (-1, 1):
        cut([(s * half * 0.62, -deep), (s * half, -deep * 0.85), (s * half, deep * 0.85), (s * half * 0.62, deep)], "gold")
    for k in range(plates):
        a = TAU * (k + 0.5) / plates
        with p.at((math.cos(a) * r, 0, math.sin(a) * r), (0, -a, 0)):
            long = TAU * r / plates
            if k % 2 == 0:
                p.box("gold", (0, 0, 0), (half * 1.3, deep * 2.05, long * 0.62), bevel=0.15)
                p.box(light, (0, 0, 0), (half * 0.7, deep * 2.3, long * 0.44))
            else:
                for face in (-1, 1):
                    p.box("bronze", (0, face * deep * 0.72, 0), (half * 1.0, 0.3, long * 0.66), bevel=0.1)
                    for t in range(5):
                        p.box("gold", (0, face * deep * 0.86, (t - 2) * long * 0.13), (half * (0.8 if t % 2 == 0 else 0.45), 0.24, 0.16))
            for s in (-1, 1):
                p.beam("gold", (-half * 1.05, 0, s * long * 0.46), (half * 1.05, 0, s * long * 0.46), deep * 2.2, 0.5)
                for face in (-1, 1):
                    for x in (-half * 0.8, half * 0.8):
                        p.bolt("bronze", (x, face * deep * 1.02, s * long * 0.36), (0, face, 0), 0.42)


def great_ring(p):
    """The upright ring with its bearings, the crown gear and the small clock ring; the origin is its centre."""
    band_ring(p, RING, 1.7, 1.5, 28)
    for s in (-1, 1):
        with p.at((s * RING, 0, 0)):
            p.cyl("gold", (-6.0, 0, 0), 2.0, 2.0, 12.0, segs=16, rot=(0, math.pi / 2, 0))
            for x, r in ((-4.6, 3.6), (-1.8, 4.2), (1.2, 4.2), (4.2, 3.6)):
                p.cyl("gold" if abs(x) > 3 else "bronze", (x - 0.9, 0, 0), r, r, 2.0, segs=22, rot=(0, math.pi / 2, 0))
                p.torus_ring("gold", (x + 0.1, 0, 0), r, 0.4, segs=24, tube_segs=5, rot=(0, math.pi / 2, 0))
            for x, r in ((-4.6, 3.6), (4.2, 3.6)):
                for k in range(12):
                    a = TAU * k / 12
                    p.beam("bronze", (x - 1.0, math.cos(a) * (r + 0.1), math.sin(a) * (r + 0.1)), (x + 1.0, math.cos(a) * (r + 0.1), math.sin(a) * (r + 0.1)), 0.6, 0.4)
            p.gear("bronze", (-0.3, 0, 0), 5.2, 18, 0.9, (0, 0, math.pi / 2), 0)
            with p.at((s * 6.0, 0, 0), (0, s * math.pi / 2, 0)):
                p.lathe("gold", (0, 0, 0), [(2.4, -0.4), (2.4, 0.8), (1.2, 1.4), (0.8, 2.6), (0, 4.4)], segs=12, smooth=False)
            for h in (-1, 1):
                p.curve("gold", [(s * 1.6, 0, h * 3.4), (s * 1.8, 0, h * 8.0), (s * -1.6, 0, h * 10.4), (s * -4.6, 0, h * 9.8)], [0.9, 0.9, 0.8, 0.6], 8)
    with p.at((0, 0, RING)):
        p.gear("gold", (0, 1.6, 0), 5.6, 12, 1.2, (0, 0.26, 0), 6)
        with p.at((0, -1.6, 0)):
            clock_face(p, 5.0)
        p.box("gold", (0, 0, -0.4), (12.0, 3.4, 2.2), bevel=0.5)
        p.lathe("gold", (0, 0, 5.4), [(1.6, 0), (1.6, 1.2), (0.8, 1.8), (1.2, 2.6), (0, 6.0)], segs=8, smooth=False)
        p.tube("gold", [(0, 1.0, -3.0), (0, 9.0, -12.0), (0, 12.4, -RING + 4.0)], 0.7, 10)
        for s in (-1, 1):
            p.gear("bronze", (s * 7.4, 0.6, -1.6), 3.0, 10, 1.0, (0, 0.1 * s, 0), 5)
            p.curve("gold", [(s * 5.6, 0, 1.0), (s * 9.0, 0, 1.4), (s * 11.6, 0, -1.4)], [0.7, 0.6, 0.3], 7)
    with p.at((0, 1.0, 19.6)):
        p.torus_ring("gold", (0, 0, 0), 17.4, 0.85, segs=52, tube_segs=6, rot=(math.pi / 2, 0, 0))
        for k in range(48):
            a = TAU * k / 48
            p.beam("gold", (math.cos(a) * 15.8, -0.6, math.sin(a) * 15.8), (math.cos(a) * 17.0, -0.6, math.sin(a) * 17.0), 0.7 if k % 4 == 0 else 0.3, 0.3)
        p.torus_ring("bronze", (0, 0, 0), 16.4, 0.6, segs=52, tube_segs=6, rot=(math.pi / 2, 0, 0))
    rear_cross(p)


def rear_cross(p):
    """Hub and spokes that carry the figure from behind."""
    for s in (-1, 1):
        p.tube("gold", [(s * (RING - 1.0), 0.6, 0), (s * 26.0, 9.0, 0), (s * 4.0, 13.0, 0)], 0.75, 10)
        p.lathe("bronze", (s * 26.0, 9.0, 0), [(0, 1.5), (1.4, 0.8), (1.4, -0.8), (0, -1.5)], segs=14)
        p.tube("gold", [(s * 3.0, 13.4, 3.0), (s * 9.0, 12.0, 12.0), (s * 7.0, 8.0, 22.0), (s * 2.0, 4.0, 32.0)], 0.5, 8)
    with p.at((0, 13.4, 0)):
        p.cyl("bronze", (0, 0, 0), 4.6, 4.6, 2.6, segs=28, rot=(math.pi / 2, 0, 0))
        p.gear("gold", (0, 1.7, 0), 5.8, 14, 1.0, (0, 0, 0), 6)
        p.torus_ring("gold", (0, 2.4, 0), 3.0, 0.5, segs=28, tube_segs=6, rot=(math.pi / 2, 0, 0))
        p.lathe("violet", (0, 2.2, 0), [(0, 1.3), (1.2, 0), (0, -1.3)], segs=14)


def clock_face(p, r, hands=(0.4, 2.0)):
    """A dial with twelve marks and two hands in a turned bezel; faces -Y."""
    rot = (math.pi / 2, 0, 0)
    p.cyl("gold", (0, 0.4, 0), r, r, 1.6, segs=36, rot=rot)
    p.torus_ring("gold", (0, -1.2, 0), r * 0.96, r * 0.11, segs=40, tube_segs=8, rot=rot)
    p.cyl("dial_ivory", (0, -1.0, 0), r * 0.86, r * 0.86, 0.5, segs=36, rot=rot)
    for k in range(12):
        a = TAU * k / 12
        c, s = math.cos(a), math.sin(a)
        p.beam("eye_dark", (c * r * 0.6, -1.56, s * r * 0.6), (c * r * 0.78, -1.56, s * r * 0.78), r * (0.09 if k % 3 == 0 else 0.05), 0.12)
        p.bolt("bronze", (c * r * 1.02, -0.9, s * r * 1.02), (0, -1, 0), r * 0.11)
    for a, long, wide in ((hands[0], 0.44, 0.09), (hands[1], 0.66, 0.06)):
        p.beam("eye_dark", (0, -1.68, 0), (math.cos(a) * r * long, -1.68, math.sin(a) * r * long), r * wide, 0.14)
    p.lathe("gold", (0, -1.7, 0), [(0, r * 0.1), (r * 0.09, 0), (0, -r * 0.1)], segs=10)


def tilted_ring(p):
    """The time dial arm before the figure: a pierced beam with clock, hourglass and mechanism; the origin is the axis of the great ring."""
    y, long = -17.0, 27.0
    for z in (-1.7, 1.7):
        p.beam("gold", (-long, y, z), (long, y, z), 0.8, 1.5)
        p.beam("bronze", (-long, y - 0.8, z), (long, y - 0.8, z), 0.36, 0.3)
    for k in range(18):
        x0, x1 = -long + 4 + (2 * long - 8) * k / 18, -long + 4 + (2 * long - 8) * (k + 1) / 18
        if abs((x0 + x1) / 2) < 3.4:
            continue
        for s in (-1, 1):
            p.beam("gold", (x0, y, -1.5 * s), (x1, y, 1.5 * s), 0.34, 0.6)
        p.lathe("bronze", ((x0 + x1) / 2, y - 0.3, 0), [(0, 0.5), (0.5, 0), (0, -0.5)], segs=8)
    p.box("gold", (0, y, 0), (6.4, 2.6, 6.4), bevel=0.6)
    p.box("bronze", (0, y - 1.2, 0), (4.8, 0.5, 4.8), bevel=0.2)
    for s in (-1, 1):
        p.loft("gold", [[(-1.7, q, s * 2.0), (1.7, q, s * 2.0), (0.14, q, 0), (-0.14, q, 0)] for q in (y - 1.5, y - 1.8)], smooth=False)
        p.loft("violet", [[(-1.0, q, s * 1.7), (1.0, q, s * 1.7), (0.1, q, s * 0.4), (-0.1, q, s * 0.4)] for q in (y - 1.8, y - 1.95)], smooth=False)
    with p.at((-long - 2.0, y, 0)):
        clock_face(p, 5.8, (1.2, 2.6))
    with p.at((long + 2.0, y, 0)):
        rot = (math.pi / 2, 0, 0)
        p.cyl("gold", (0, 0.4, 0), 5.2, 5.2, 1.8, segs=36, rot=rot)
        p.gear("bronze", (0, -1.7, 0), 4.6, 16, 0.6, (0, 0, 0), 8)
        for r, w in ((5.0, 0.55), (2.4, 0.36)):
            p.torus_ring("gold", (0, -1.9, 0), r, w, segs=36, tube_segs=8, rot=rot)
        p.lathe("violet", (0, -2.2, 0), [(0, 1.1), (1.1, 0), (0, -1.1)], segs=14)
    for s in (-1, 1):
        p.tube("gold", [(s * (long + 6.6), y, 0), (s * (long + 9.0), y, 0)], [1.1, 0.7], 12)
        p.lathe("gold", (s * (long + 9.6), y, 0), [(0, 1.1), (1.1, 0), (0, -1.1)], segs=12)
        p.box("bronze", (s * (long - 5.0), y, 0), (1.8, 2.4, 5.0), bevel=0.4)


def base_ring(p):
    """The levitation ring under the gyroscope with its violet circles and the lower spike."""
    with p.at((0, 0, 0), (math.pi / 2, 0, 0)):
        band_ring(p, 19.0, 1.4, 1.3, 18, "gold")
    p.gear("gold", (0, -19.6, 0), 4.2, 12, 1.6, (0, 0, 0), 6)
    for a in (0.5, 2.64, 3.7, 5.7):
        with p.at((math.cos(a) * 19, math.sin(a) * 19, 0), (0, 0, a)):
            p.box("gold", (0, 0, 0), (4.2, 3.4, 3.8), bevel=0.5)
    for r, z, w in ((15.8, 0.2, 0.42), (12.6, 0.8, 0.34), (7.0, 6.4, 0.34), (10.6, 8.4, 0.42)):
        p.torus_ring("violet", (0, 0, z), r, w, segs=52, tube_segs=5)
    for k in range(24):
        a = TAU * k / 24
        p.beam("gold", (math.cos(a) * 9.6, math.sin(a) * 9.6, 3.5), (math.cos(a) * 9.6, math.sin(a) * 9.6, 1.7), 0.9, 1.6)
        p.beam("bronze", (math.cos(a) * 11.4, math.sin(a) * 11.4, 0), (math.cos(a) * 17.6, math.sin(a) * 17.6, 0), 0.3, 0.3)
    for r in (11.4, 14.4):
        p.torus_ring("gold", (0, 0, 0), r, 0.3, segs=52, tube_segs=5)
    p.railing([(math.cos(TAU * k / 28) * 19.0, math.sin(TAU * k / 28) * 19.0, 1.3) for k in range(29)], 1.8, "gold")
    p.lathe("gold", (0, 0, 2.6), [(9.0, -0.9), (10.2, -0.7), (10.2, 0.7), (9.0, 0.9), (8.6, 0)], segs=40, smooth=False)
    p.lathe("bronze", (0, 0, 0), [(0, 13.4), (5.2, 13.4), (5.6, 12.6), (5.6, 11.6), (4.2, 11.0), (2.4, 10.2), (2.2, 6.6), (3.2, 5.8), (3.2, 4.6), (4.6, 3.8), (7.6, 2.6), (7.6, 1.2), (3.4, 0.2), (3.2, -2.6), (4.2, -3.2), (4.2, -4.6),
                                 (2.6, -5.4), (2.0, -7.4), (2.8, -8.0), (2.8, -9.0), (1.2, -9.8), (0, -14.0)], segs=24, smooth=False)
    p.cyl("violet", (0, 0, 5.8), 2.9, 2.9, 5.2, segs=28)
    for k in range(6):
        a = TAU * k / 6
        p.beam("gold", (math.cos(a) * 3.5, math.sin(a) * 3.5, 5.6), (math.cos(a) * 3.5, math.sin(a) * 3.5, 11.4), 0.4, 0.4)
    for k in range(4):
        a = TAU * k / 4 + 0.785
        p.beam("bronze", (math.cos(a) * 3, math.sin(a) * 3, -2), (math.cos(a) * 18, math.sin(a) * 18, 0), 0.9, 0.9)


GOWN = [(0.0, 4.6, 4.0), (0.16, 6.2, 4.8), (0.3, 5.0, 4.2), (0.42, 6.0, 5.0), (0.65, 8.6, 7.4), (0.85, 9.4, 8.4), (1.0, 7.4, 6.8)]


def body(p):
    """The floating figure: ivory mantle strips over a violet gown; the origin is the hem."""
    top = 44.0

    def gown(u, v):
        a = TAU * u
        rx, ry = lerp(GOWN, v)
        return (math.sin(a) * rx, -math.cos(a) * ry, top * (1 - v) + 3.4 * math.sin(a * 5 + 1) * v ** 5)

    gown = hang(gown, 1.9, closed=True, held=0.28)
    p.sheet("cloth_royal", gown, 76, 28, 0.4, closed=True)
    p.slab("cloth_black", [(27, 5.4, 4.6), (31, 5.0, 4.2), (36, 6.6, 5.0), (41, 7.4, 5.2), (44, 4.8, 4.0), (46, 2.8, 2.8)], 0.85, 24)
    strips = [(0.64, 13.0, 40), (1.0, 18.0, 38), (1.5, 21.0, 35), (2.05, 20.0, 37), (2.7, 17.0, 40)]
    under = [(0.78, 10.0, 43), (1.25, 13.5, 42), (1.8, 14.0, 41), (2.4, 13.0, 42), (2.95, 11.0, 43)]
    for s in (-1, 1):
        for k, (turn, swing, long) in enumerate(under):
            def lining(u, v, s=s, turn=turn, swing=swing, long=long, k=k):
                a = s * (turn + (u - 0.5) * 0.62)
                r = lerp([(0, 6.2), (0.12, 8.2), (0.45, 9.0), (0.75, 12.0), (1, 8.0 + swing)], v) - 0.9
                return (math.sin(a) * r, -math.cos(a) * r * 0.86, 43.0 - long * v - 3.4 * (1 - abs(2 * u - 1)) * v ** 5)

            lining = hang(lining, 1.4, held=0.12, holds=0.04, centre=(0, 0, 22))
            p.sheet("cloth_royal", lining, 14, 20, 0.18 * s, "cloth_dusk", "gold", 0.55)
    for s in (-1, 1):
        for k, (turn, swing, long) in enumerate(strips):
            def strip(u, v, s=s, turn=turn, swing=swing, long=long, k=k):
                a = s * (turn + (u - 0.5) * (0.56 + 0.10 * v))
                r = lerp([(0, 6.6), (0.12, 8.8), (0.45, 9.6), (0.75, 13.0), (1, 9.0 + swing)], v)
                r += 1.1 * math.sin(v * 7 + k) * v + 1.0 * abs(2 * u - 1) * v
                z = 43.6 - long * v - 6.0 * (1 - abs(2 * u - 1)) * v ** 5 + 3.0 * v ** 4 * math.sin(k * 2.1)
                return (math.sin(a) * r, -math.cos(a) * r * 0.86, z)

            strip = hang(strip, 1.7, held=0.12, holds=0.04, centre=(0, 0, 22))
            p.sheet("cloth_ivory", strip, 16, 22, 0.2 * s, "cloth_royal", "gold", 0.8)
            for v0, high in ((0.3, 4.6), (0.55, 6.4), (0.8, 8.0)):
                p.ornament(strip, 0.5, v0, high, high * 0.5, lift=0.75)
    def tabard(u, v):
        return ((u - 0.5) * (4.8 + 3.8 * v), -5.6 - 6.4 * v ** 1.3 - 0.7 * (1 - (2 * u - 1) ** 2), 29.0 - 30.0 * v - 4.4 * (1 - abs(2 * u - 1)) * v ** 6)

    tabard = hang(tabard, 0.9, held=0.1, holds=0.08, centre=(0, 0, 14))
    p.sheet("cloth_ivory", tabard, 14, 20, -0.3, None, "gold", 0.8)
    for v0 in (0.24, 0.42, 0.84):
        p.ornament(tabard, 0.5, v0, 4.2, 3.4, lift=0.75)
    for side in (-1, 1):
        p.trace("gold", tabard, [(0.5 - 0.2, 0.62 + side * 0.09), (0.5 + 0.2, 0.62 + side * 0.09), (0.5, 0.62), (0.5 - 0.2, 0.62 + side * 0.09)], 0.26, lift=0.8)
    p.gear("gold", (0, -13.0, 4.0), 2.2, 8, 0.7, (0.24, 0, 0), 0)
    p.lathe("gold", (0, -13.2, -0.4), [(0, 1.6), (0.7, 0), (0, -2.6)], segs=4, smooth=False)
    chest(p)


def chest(p):
    """Golden harness, belt and the winged shoulder collar."""
    for z, half, deep in ((38.6, 6.6, 5.6), (35.4, 6.4, 5.0), (32.6, 5.6, 4.7)):
        for a0 in (-1.0, 0.35):
            p.tube("bronze", [(math.sin(a) * half, -math.cos(a) * deep - 0.5, z - 0.6 * math.cos(a)) for a in [a0 + 0.65 * t / 6 for t in range(7)]], 0.32, 6)
    for k in range(12):
        a = -1.2 + 2.4 * k / 11
        p.bolt("gold", (math.sin(a) * 5.8, -math.cos(a) * 5.4 - 0.9, 31.2), (math.sin(a), -math.cos(a), 0), 0.6)
    for s in (-1, 1):
        for turn, z in ((0.45, 30.4), (0.95, 29.6)):
            p.plate("bronze", "gold", z, z - 5.4, 6.0, 7.6, 0.24, s * turn, 0.3, 1.2, 4, 4, 0.5, 0.5)
        p.chain("gold", [(s * 1.2, -7.6, 39.4), (s * 4.0, -7.6, 36.4), (s * 6.6, -6.0, 38.6)], 1.0, 0.18)
    for s in (-1, 1):
        p.sheet("cloth_ivory", lambda u, v, s=s: (s * (3.0 + 16.0 * u), -5.2 + 8.6 * v * (1 - 0.55 * u ** 2) + 1.4 * math.sin(u * 3) - 1.4 * u, 43.0 + 1.5 * math.sin(math.pi * v) + 5.4 * u ** 2.2 - 0.6 * v + 1.2 * (1 - u)), 9, 7, 0.7 * -s, None, "gold", 0.9, held=1.0)
        p.sheet("cloth_ivory", lambda u, v, s=s: (s * (4.6 + 9.6 * u), -6.0 - 0.7 * u + 1.6 * v + 1.0 * math.sin(math.pi * u), 43.6 - 6.4 * v * (1 - 0.35 * u) - 1.0 * u), 7, 5, 0.6 * s, "cloth_royal", "gold", 0.8, held=0.5)
        p.sheet("cloth_ivory", lambda u, v, s=s: (s * (2.0 + 2.6 * u + 0.8 * v), -3.2 + 5.4 * u - 0.6, 43.4 + 4.6 * v), 5, 4, 0.5 * s, None, "gold", 0.6, held=1.0)
        with p.at((s * 6.6, -6.8, 42.0), (0.2, 0, s * 0.3)):
            p.torus_ring("gold", (0, 0, 0), 1.7, 0.5, segs=20, tube_segs=6, rot=(math.pi / 2, 0, 0))
            p.cyl("bronze", (0, 0.3, 0), 1.5, 1.5, 0.8, segs=16, rot=(math.pi / 2, 0, 0))
        p.curve("gold", [(s * 6.4, -6.6, 41.0), (s * 3.6, -7.4, 38.6), (s * 1.0, -7.2, 38.0)], 0.7, 7)
        p.curve("gold", [(s * 2.0, -7.0, 40.4), (s * 4.6, -6.6, 36.0), (s * 5.2, -5.4, 32.0)], 0.6, 7)
        p.curve("gold", [(s * 1.0, -6.4, 30.4), (s * 4.0, -6.4, 27.4), (s * 6.2, -5.4, 25.0)], [0.9, 0.9, 0.4], 7)
        p.curve("gold", [(s * 1.0, -6.4, 31.0), (s * 3.6, -5.8, 31.8), (s * 5.4, -4.0, 32.0), (s * 5.6, 0, 32.0)], 0.7, 7)
    p.gear("gold", (0, -7.6, 40.6), 3.0, 12, 0.9, (0.1, 0, 0), 8)
    p.gear("gold", (0, -7.0, 30.8), 2.2, 8, 0.8, (0, 0, 0), 0)
    p.beam("gold", (0, -7.6, 38.0), (0, -6.6, 32.8), 1.3, 0.7)
    p.lathe("violet", (0, -8.4, 40.6), [(0, 1.0), (0.9, 0), (0, -1.0)], segs=8)


def head(p):
    """Faceless helm of silver segments with golden seams and a medallion on the brow; the origin is the neck."""
    p.tube("eye_dark", [(0, 0.5, -3.0), (0, 0.2, 2.2)], [2.0, 1.8], 16)
    for k in range(5):
        p.torus_ring("helm_silver" if k % 2 else "gold", (0, 0.3, -2.6 + 1.0 * k), 2.1, 0.3, segs=20, tube_segs=6)
    for s in (-1, 1):
        p.tube("helm_silver", [(s * 1.9, -0.8, -3.0), (s * 1.5, -0.8, 1.6)], 0.42, 8)

    def helm(a, z, out=0.0):
        front = 0.5 + 0.5 * math.cos(a)
        r = glide([(-0.6, 1.7), (0.6, 2.35), (2.2, 3.2), (4.0, 4.0), (6.2, 4.5), (8.2, 4.3), (9.8, 3.35), (10.8, 2.0), (11.4, 0.1)], z)
        chin = 0.55 * front ** 3 * max(0.0, 1 - abs(z - 1.2) / 2.4)
        up = max(0.0, min(1.0, (z - 7.5) / 3.9)) ** 1.5
        flank = out * (1 - up)
        return (math.sin(a) * (r * 0.93 + flank), -math.cos(a) * (r * (1.0 + 0.07 * front) + flank) - chin, z + out * up)

    radius = 4.3
    p.sheet("gold", lambda u, v: helm(TAU * u, 11.2 - 11.7 * v, -0.36), 40, 24, -0.1, closed=True)
    panels = ([(0.05, 6.75), (0.60, 6.95), (0.62, 9.3), (0.44, 10.75), (0.10, 11.05), (0.05, 9.2)],
              [(0.68, 6.95), (1.50, 6.75), (1.50, 9.4), (1.35, 10.85), (0.53, 10.75), (0.70, 9.3)],
              [(1.58, 6.75), (2.30, 6.75), (2.30, 9.4), (2.2, 10.85), (1.46, 10.85), (1.58, 9.4)],
              [(2.38, 6.75), (3.12, 6.75), (3.12, 10.95), (2.32, 10.85), (2.38, 9.4)],
              [(0.05, 6.62), (0.46, 6.76), (0.40, 4.4), (0.33, 2.2), (0.24, 0.1), (0.05, -0.35)],
              [(0.53, 6.80), (1.22, 6.72), (1.14, 5.0), (0.90, 3.2), (0.42, 2.9), (0.47, 4.4)],
              [(0.42, 2.76), (0.92, 3.05), (1.18, 4.7), (1.52, 3.9), (1.5, 1.6), (0.95, 0.4), (0.33, 0.0)],
              [(1.60, 6.60), (2.30, 6.60), (2.30, 1.6), (1.60, 1.6)], [(2.38, 6.60), (3.12, 6.60), (3.12, 1.6), (2.38, 1.6)],
              [(1.60, 1.45), (3.12, 1.45), (3.12, -0.3), (1.60, 0.2)])
    for outline in panels:
        p.halves("helm_silver", helm, radius, outline, 0.2, step=0.28, bevel=0.09)
    for s in (-1, 1):
        for line in ([(0.14, 5.6), (0.24, 4.4), (0.18, 2.6), (0.10, 1.2)], [(0.62, 6.2), (0.98, 6.1), (1.0, 5.2), (0.80, 4.0), (0.58, 3.6)], [(0.16, 7.5), (0.42, 7.9), (0.44, 9.2), (0.26, 10.3)]):
            fine = [(x0 + (x1 - x0) * k / 8, z0 + (z1 - z0) * k / 8) for (x0, z0), (x1, z1) in zip(line, line[1:]) for k in range(8)] + [line[-1]]
            p.tube("gold", [helm(s * a, z, 0.21) for a, z in fine], 0.055, 6)
        for a, z in ((0.55, 6.3), (1.1, 5.6), (1.35, 1.9), (0.5, 0.6), (1.4, 9.9), (0.62, 10.2)):
            p.bolt("gold", helm(s * a, z, 0.18), (math.sin(s * a), -math.cos(a), 0), 0.2)
        with p.at((s * 4.15, 0.25, 5.6), (0, s * math.pi / 2, 0)):
            p.lathe("gold", (0, 0, 0), [(0, -0.4), (1.75, -0.4), (1.8, 0.1), (1.6, 0.35), (1.42, 0.28), (1.32, 0.5), (1.12, 0.5), (1.05, 0.2), (0.7, 0.2), (0.62, 0.55), (0, 0.6)], segs=44, smooth=False)
            p.lathe("helm_silver", (0, 0, 0.22), [(0.7, 0), (1.05, 0), (1.0, 0.1), (0.75, 0.1)], segs=40)
            p.lathe("violet", (0, 0, 0.58), [(0.42, 0), (0.36, 0.16), (0, 0.24)], segs=20)
            for k in range(12):
                p.bolt("gold", (math.cos(TAU * k / 12) * 1.6, math.sin(TAU * k / 12) * 1.6, 0.36), (0, 0, 1), 0.2)
    with p.at(helm(0, 7.6, 0.25), (math.pi / 2 - 0.18, 0, 0)):
        p.lathe("gold", (0, 0, 0), [(0, -0.3), (1.2, -0.3), (1.25, 0.05), (1.08, 0.25), (0.95, 0.16), (0.88, 0.1), (0, 0.1)], segs=40, smooth=False)
        p.lathe("dial_ivory", (0, 0, 0.1), [(0.86, 0), (0.84, 0.05), (0, 0.05)], segs=36)
        for k in range(12):
            a = TAU * k / 12
            p.beam("eye_dark", (math.cos(a) * 0.62, math.sin(a) * 0.62, 0.16), (math.cos(a) * 0.78, math.sin(a) * 0.78, 0.16), 0.05, 0.04)
        for a, long in ((1.2, 0.6), (2.7, 0.42)):
            p.beam("gold", (0, 0, 0.2), (math.cos(a) * long, math.sin(a) * long, 0.2), 0.08, 0.05)
        p.lathe("violet", (0, 0, 0.18), [(0.14, 0), (0, 0.14)], segs=12)
    p.lathe("gold", (0, 0, 11.3), [(1.1, 0), (1.0, 0.2), (0.55, 0.35), (0.4, 0.8), (0.62, 1.1), (0.4, 1.4), (0.16, 2.2), (0, 3.4)], segs=20)


def dial(p):
    """The halo behind the helm: two thin rings with spikes, open below where the neck passes."""
    gap = 0.42
    arc = [-math.pi / 2 + gap + (TAU - 2 * gap) * k / 72 for k in range(73)]
    for r, w in ((11.0, 0.5), (7.6, 0.34)):
        p.tube("gold", [(math.cos(a) * r, 0, math.sin(a) * r) for a in arc], w, 10)
    for a in (arc[0], arc[-1]):
        p.tube("gold", [(math.cos(a) * 6.6, 0, math.sin(a) * 6.6), (math.cos(a) * 12.4, 0, math.sin(a) * 12.4)], [0.5, 0.5], 10)
    for k in range(25):
        a = -math.pi / 2 + gap + (TAU - 2 * gap) * (k + 0.5) / 25
        c, s = math.cos(a), math.sin(a)
        tip = 15.6 if k == 12 else 13.2 if k % 2 == 0 else 12.4
        p.tube("gold", [(c * 11.0, 0, s * 11.0), (c * tip, 0, s * tip)], [0.42, 0.06], 8)
        p.beam("gold", (c * 7.8, 0, s * 7.8), (c * 8.6, 0, s * 8.6), 0.24, 0.3)
        if k % 4 == 0:
            p.tube("gold", [(c * 7.6, 0, s * 7.6), (c * 11.0, 0, s * 11.0)], 0.24, 8)
            p.lathe("violet", (c * 11.0, -0.4, s * 11.0), [(0, 0.5), (0.5, 0), (0, -0.5)], segs=8)


def arm(p, s):
    """An arm held out with an open palm; the origin is the shoulder."""
    e, w = Vector((s * 8.6, -2.4, -2.4)), Vector((s * 18.4, -7.0, -1.6))

    def sleeve(u, v):
        t = v * 1.5
        axis = e * t if t < 1 else e + (w - e) * (t - 1)
        d = w.normalized()
        x = d.cross(Vector((0, 0, 1))).normalized()
        z = x.cross(d)
        a = TAU * u
        r = lerp([(0, 3.4), (0.4, 3.6), (0.8, 3.9), (1, 4.4)], v)
        low = max(0.0, -math.cos(a))
        q = axis + x * math.sin(a) * r * (1 - 0.3 * v * low) + z * math.cos(a) * r
        return tuple(q + Vector((0, 0, -low ** 1.4 * 10.5 * v ** 1.8)))

    def inner(u, v):
        t = 0.3 + 1.7 * v
        axis, d = (e * t, e) if t < 1 else (e + (w - e) * (t - 1), w - e)
        x = d.cross(Vector((0, 0, 1))).normalized()
        return tuple(axis + (x * math.sin(TAU * u) + x.cross(d.normalized()) * math.cos(TAU * u)) * 2.5)

    sleeve = hang(sleeve, 1.2, closed=True, held=0.06, holds=0.04, over=[(inner, True)], grips=lambda u, v: 0.5 * max(0.0, math.cos(TAU * u)))
    p.sheet("cloth_ivory", sleeve, 44, 20, -0.12, "cloth_royal", "gold", 0.7, closed=True, edges="b")
    for u in (0.35, 0.5, 0.65):
        p.ornament(sleeve, u, 0.8, 4.4, centre=(e.x, e.y), lift=0.6)
    p.tube("bronze", [tuple(e * 0.5), tuple(e), tuple(e + (w - e) * 0.5), tuple(w)], [1.9, 1.8, 1.6, 1.3], 14)
    with p.along(tuple(e), tuple(w)):
        n = (w - e).length
        for t, r in ((0.72, 1.9), (0.8, 2.0), (0.94, 1.8)):
            p.lathe("gold", (0, 0, n * t), [(r - 0.6, -0.4), (r + 0.3, -0.3), (r + 0.3, 0.3), (r - 0.6, 0.4)], segs=18, smooth=False)
    with p.at((w.x + s * 0.4, w.y - 0.2, w.z + 0.1), (0.05, 1.72 * -1 if s > 0 else 1.72, 0.42 * s), (1, 1, 1) if s < 0 else (1, -1, 1)):
        p.sculpted_hand("helm_silver", 10.5, [0.12, 0.14, 0.2, 0.32], 0.1, 0.05, rings="gold")
        p.glove_cuff("helm_silver", "gold", 10.5)


def rift(p):
    """The gate the monarch steps through: a broken clock ring around a violet whirl."""
    band_ring(p, 15.0, 1.2, 1.0, 20)
    for k in range(6):
        a = TAU * k / 6
        line = [(math.cos(a + t * 0.32) * (13.6 - 2.1 * t), 0.5 * math.sin(t + k), math.sin(a + t * 0.32) * (13.6 - 2.1 * t)) for t in range(7)]
        p.tube("violet", line, [0.2, 0.9, 1.3, 1.4, 1.1, 0.7, 0.2], 6)
    p.lathe("violet", (0, 0, 0), [(0, 1.6), (1.4, 0.8), (1.4, -0.8), (0, -1.6)], segs=12)
    for k in range(12):
        a = TAU * k / 12
        p.beam("gold", (math.cos(a) * 11.4, 0, math.sin(a) * 11.4), (math.cos(a) * 13.6, 0, math.sin(a) * 13.6), 0.8, 0.8)
    for q, turn in (((17.4, 0.6, 6.0), 0.5), ((-16.8, -0.4, -9.0), 1.3), ((-9.6, 0.5, 16.4), 0.9), ((12.0, -0.6, -15.6), 0.2)):
        p.box("gold", q, (2.2, 1.0, 1.4), rot=(0.4, turn, 0.3), bevel=0.2)


if __name__ == "__main__":
    build({"monarch_ring": great_ring, "monarch_tilted_ring": tilted_ring, "monarch_base": base_ring, "monarch_body": body, "monarch_head": head, "monarch_dial": dial, "monarch_arm_left": lambda p: arm(p, 1),
           "monarch_arm_right": lambda p: arm(p, -1), "monarch_rift": rift})
