"""The chronophage monarch floating in their gyroscope, after docs/concept/titan_monarch.png."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from titan_kit import TAU, Vector, build, lerp  # noqa: E402

RING = 38.0


def band_ring(p, r, half, deep, plates=24, light="halo"):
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

    cut([(-half * 0.8, -deep * 0.7), (half * 0.8, -deep * 0.7), (half * 0.8, deep * 0.7), (-half * 0.8, deep * 0.7)], "rust")
    for s in (-1, 1):
        cut([(s * half * 0.62, -deep), (s * half, -deep * 0.85), (s * half, deep * 0.85), (s * half * 0.62, deep)], "gold")
    for k in range(plates):
        a = TAU * (k + 0.5) / plates
        with p.at((math.cos(a) * r, 0, math.sin(a) * r), (0, -a, 0)):
            long = TAU * r / plates
            if k % 2 == 0:
                p.box("gold", (0, 0, 0), (half * 1.3, deep * 2.05, long * 0.62), bevel=0.15)
                p.box(light, (0, 0, 0), (half * 0.7, deep * 2.3, long * 0.44))
            for s in (-1, 1):
                p.beam("gold", (-half * 1.05, 0, s * long * 0.46), (half * 1.05, 0, s * long * 0.46), deep * 2.2, 0.5)


def great_ring(p):
    """The upright ring with its bearings, the crown gear and the small clock ring; the origin is its centre."""
    band_ring(p, RING, 1.7, 1.5, 28)
    for s in (-1, 1):
        with p.at((s * RING, 0, 0)):
            p.cyl("gold", (-6.0, 0, 0), 2.0, 2.0, 12.0, segs=16, rot=(0, math.pi / 2, 0))
            for x, r in ((-4.6, 3.6), (-1.8, 4.2), (1.2, 4.2), (4.2, 3.6)):
                p.cyl("gold" if abs(x) > 3 else "bronze", (x - 0.9, 0, 0), r, r, 2.0, segs=22, rot=(0, math.pi / 2, 0))
                p.torus_ring("gold", (x + 0.1, 0, 0), r, 0.4, segs=24, tube_segs=5, rot=(0, math.pi / 2, 0))
            with p.at((s * 6.0, 0, 0), (0, s * math.pi / 2, 0)):
                p.lathe("gold", (0, 0, 0), [(2.4, -0.4), (2.4, 0.8), (1.2, 1.4), (0.8, 2.6), (0, 4.4)], segs=12, smooth=False)
            for h in (-1, 1):
                p.curve("gold", [(s * 1.6, 0, h * 3.4), (s * 1.8, 0, h * 8.0), (s * -1.6, 0, h * 10.4), (s * -4.6, 0, h * 9.8)], [0.9, 0.9, 0.8, 0.6], 8)
    with p.at((0, 0, RING)):
        p.gear("gold", (0, -1.4, 0), 5.6, 12, 1.6, (0, 0, 0), 6)
        p.gear("gold", (0, 1.6, 0), 5.6, 12, 1.2, (0, 0.26, 0), 6)
        p.lathe("bronze", (0, -2.6, 0), [(0, 1.4), (1.2, 0.8), (1.2, -0.8), (0, -1.4)], segs=12)
        p.box("gold", (0, 0, -0.4), (12.0, 3.4, 2.2), bevel=0.5)
        p.lathe("gold", (0, 0, 5.4), [(1.6, 0), (1.6, 1.2), (0.8, 1.8), (1.2, 2.6), (0, 6.0)], segs=8, smooth=False)
        p.cyl("gold", (0, 0, -13.0), 0.6, 0.6, 12.0, segs=8)
    for k in range(28):
        a = TAU * k / 28
        if min(abs(math.cos(a)), abs(math.sin(a))) < 0.24 or k % 2:
            continue
        c, s = math.cos(a), math.sin(a)
        p.spike("gold", (c * (RING + 1.2), 0, s * (RING + 1.2)), (c * (RING + 8.4) - s * 3.4, 0, s * (RING + 8.4) + c * 3.4), 1.3, "bronze")
    with p.at((0, 1.0, 19.6)):
        p.torus_ring("gold", (0, 0, 0), 17.4, 0.85, segs=52, tube_segs=6, rot=(math.pi / 2, 0, 0))
        p.torus_ring("rust", (0, 0, 0), 16.4, 0.6, segs=52, tube_segs=6, rot=(math.pi / 2, 0, 0))
        for s in (-1, 1):
            p.gear("gold", (s * 16.9, -1.2, 0), 3.4, 10, 1.2, (0, 0, 0), 5)


def tilted_ring(p):
    """The slanting ring that sweeps around the figure."""
    with p.at((0, 0, 0), (math.pi / 2, 0, 0)):
        band_ring(p, 32.0, 1.5, 1.3, 26)
    p.gear("gold", (-17.0, -27.6, 0), 6.0, 14, 1.8, (0, 0, -0.55), 8)
    for a in (-0.9, 1.6, 2.9):
        with p.at((math.cos(a) * 32, math.sin(a) * 32, 0), (0, 0, a)):
            p.box("gold", (0, 0, 0), (4.6, 5.0, 4.4), bevel=0.5)
            p.box("bronze", (2.0, 0, 0), (1.4, 3.0, 2.6), bevel=0.3)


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
    p.lathe("gold", (0, 0, 2.6), [(9.0, -0.9), (10.2, -0.7), (10.2, 0.7), (9.0, 0.9), (8.6, 0)], segs=40, smooth=False)
    p.lathe("bronze", (0, 0, 0), [(0, 13.4), (5.2, 13.4), (5.6, 12.6), (5.6, 11.6), (4.2, 11.0), (2.4, 10.2), (2.2, 6.6), (3.2, 5.8), (3.2, 4.6), (4.6, 3.8), (7.6, 2.6), (7.6, 1.2), (3.4, 0.2), (3.2, -2.6), (4.2, -3.2), (4.2, -4.6),
                                 (2.6, -5.4), (2.0, -7.4), (2.8, -8.0), (2.8, -9.0), (1.2, -9.8), (0, -14.0)], segs=24, smooth=False)
    for k in range(4):
        a = TAU * k / 4 + 0.785
        p.beam("bronze", (math.cos(a) * 3, math.sin(a) * 3, -2), (math.cos(a) * 18, math.sin(a) * 18, 0), 0.9, 0.9)


GOWN = [(0.0, 4.6, 4.0), (0.16, 6.2, 4.8), (0.3, 5.0, 4.2), (0.42, 6.0, 5.0), (0.65, 8.6, 7.4), (0.85, 9.4, 8.4), (1.0, 7.4, 6.8)]


def body(p):
    """The floating figure: porcelain-white mantle strips over a violet gown; the origin is the hem."""
    top = 44.0

    def gown(u, v):
        a = TAU * u
        rx, ry = lerp(GOWN, v)
        r = 1 + 0.10 * v * math.sin(a * 11 + 2 * math.sin(a * 2)) + 0.04 * v * math.sin(a * 23)
        return (math.sin(a) * rx * r, -math.cos(a) * ry * r, top * (1 - v) + 3.4 * math.sin(a * 5 + 1) * v ** 5)

    p.sheet("cloth_violet", gown, 80, 18, 0.4, closed=True)
    for layer, (reach, low, mat) in enumerate(((25.0, 6.0, "cloth_dusk"), (20.0, 14.0, "cloth_violet"))):
        def cape(u, v, reach=reach, low=low, layer=layer):
            a = 0.9 + (TAU - 1.8) * u
            r = lerp([(0, 7.4), (0.2, 10.4), (0.6, 13.6 + reach * 0.12), (1, reach)], v) + 1.5 * v * math.sin(a * 9 + layer * 2)
            z = 45.0 - (45.0 - low) * v
            if v > 0.84:
                z += (v - 0.84) / 0.16 * max(0.0, 3.4 * math.sin(a * 13 + layer) + 2.6 * math.sin(a * 31))
            return (math.sin(a) * r, -math.cos(a) * r * 0.8 + 1.4 - layer * 0.8, z)

        p.sheet(mat, cape, 60, 14, 0.5, "cloth_violet", "gold", 0.7)
    p.slab("cloth_black", [(27, 5.4, 4.6), (31, 5.0, 4.2), (36, 6.6, 5.0), (41, 7.4, 5.2), (44, 4.8, 4.0), (46, 2.8, 2.8)], 0.85, 24)
    strips = [(0.55, 9.0, 40), (1.05, 12.5, 39), (1.6, 14.5, 36), (2.2, 14.0, 38), (2.85, 13.0, 40)]
    for s in (-1, 1):
        for k, (turn, swing, long) in enumerate(strips):
            def strip(u, v, s=s, turn=turn, swing=swing, long=long, k=k):
                a = s * (turn + (u - 0.5) * (0.56 + 0.10 * v))
                r = lerp([(0, 6.6), (0.12, 8.8), (0.45, 9.6), (0.75, 13.0), (1, 9.0 + swing)], v)
                r += 0.8 * math.sin(v * 7 + k) * v + 1.1 * abs(2 * u - 1) * v
                z = 43.6 - long * v - 4.6 * (1 - abs(2 * u - 1)) * v ** 5 + 3.0 * v ** 4 * math.sin(k * 2.1)
                return (math.sin(a) * r, -math.cos(a) * r * 0.86, z)

            p.sheet("cloth_white", strip, 7, 16, 0.6 * s, "cloth_violet", "gold", 0.8)
            for v0 in (0.4, 0.66):
                q = [Vector(strip(0.5 + 0.12 * math.sin(j * 1.9), v0 + 0.035 * j)) for j in range(5)]
                p.tube("gold", [c + Vector((c.x, c.y, 0)).normalized() * 0.35 for c in q], [0.1, 0.4, 0.5, 0.36, 0.08], 5)
    p.sheet("cloth_white", lambda u, v: ((u - 0.5) * (4.6 + 3.2 * v), -5.6 - 6.4 * v ** 1.3 - 0.7 * (1 - (2 * u - 1) ** 2), 29.0 - 30.0 * v - 3.4 * (1 - abs(2 * u - 1)) * v ** 6), 7, 14, -0.6, None, "gold", 0.8)
    p.tube("gold", [(0, -7.2 - 6.2 * (k / 10) ** 1.3, 28.0 - 24.5 * k / 10) for k in range(11)], 0.35, 6)
    p.gear("gold", (0, -13.0, 4.0), 2.2, 8, 0.7, (0.24, 0, 0), 0)
    p.lathe("gold", (0, -13.2, -0.4), [(0, 1.6), (0.7, 0), (0, -2.6)], segs=4, smooth=False)
    chest(p)


def clock_hand(p, foot, tip, wide, mat="gold"):
    """A clock hand forged into a blade."""
    a, b = Vector(foot), Vector(tip)
    d = (b - a).normalized()
    across, flat = d.cross(Vector((0, 1, 0))).normalized(), Vector((0, 1, 0))
    p.loft(mat, [[tuple(q - across * w), tuple(q - flat * t), tuple(q + across * w), tuple(q + flat * t)] for q, w, t in ((a, wide * 0.35, 0.4), (a + (b - a) * 0.45, wide * 0.4, 0.4), (a + (b - a) * 0.56, wide, 0.5), (b, 0.05, 0.05))], smooth=False)
    p.torus_ring(mat, tuple(a + (b - a) * 0.36), wide * 0.8, 0.3, segs=16, tube_segs=5, rot=(math.pi / 2, 0, 0))


def chest(p):
    """Golden harness, belt and the winged shoulder collar."""
    for s in (-1, 1):
        for tip, wide in (((21.0, 5.0, 55.0), 1.5), ((24.0, 5.0, 47.0), 1.6), ((17.0, 6.0, 62.0), 1.4)):
            clock_hand(p, (s * 7.0, 3.4, 43.0), (s * tip[0], tip[1], tip[2]), wide)
    for s in (-1, 1):
        p.sheet("cloth_white", lambda u, v, s=s: (s * (3.0 + 13.5 * u), -5.2 + 8.6 * v + 1.4 * math.sin(u * 3) - 1.4 * u, 43.0 + 1.5 * math.sin(math.pi * v) + 3.6 * u ** 2.2 - 0.6 * v + 1.2 * (1 - u)), 9, 7, 0.7 * -s, None, "gold", 0.9)
        p.sheet("cloth_white", lambda u, v, s=s: (s * (4.6 + 9.6 * u), -6.0 - 0.7 * u + 1.6 * v + 1.0 * math.sin(math.pi * u), 43.6 - 6.4 * v * (1 - 0.35 * u) - 1.0 * u), 7, 5, 0.6 * s, "cloth_violet", "gold", 0.8)
        p.sheet("cloth_white", lambda u, v, s=s: (s * (2.0 + 2.6 * u + 0.8 * v), -3.2 + 5.4 * u - 0.6, 43.4 + 4.6 * v), 5, 4, 0.5 * s, None, "gold", 0.6)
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
    """Porcelain face with golden seams and a bare clockwork neck; the origin is the neck."""
    with p.at((0, -0.6, 0), (0.08, 0, 0), 1.15):
        mask(p)


def mask(p):
    for k in range(9):
        a = (k - 4) * 0.34
        long = 8.4 - 0.9 * abs(k - 4) if k % 2 == 0 else 5.0
        foot = Vector((math.sin(a) * 3.3, 0.2, 5.2 + math.cos(a) * 3.0))
        clock_hand(p, tuple(foot), tuple(foot + Vector((math.sin(a) * long, 0.4, math.cos(a) * long))), 0.75)
    for s in (-1, 1):
        p.sheet("porcelain", lambda u, v, s=s: (s * (0.15 + 2.6 * u), -4.7 + 1.7 * u * u - 0.25 * v, 5.0 + 0.9 * u + 0.8 * (1 - v)), 5, 2, 0.4 * s)
    for line in ([(-0.6, -4.3, 7.4), (-1.3, -4.1, 6.2), (-1.0, -4.2, 5.4)], [(-1.4, -4.2, 4.0), (-2.0, -3.7, 2.8), (-1.6, -3.7, 1.8), (-2.0, -3.2, 0.9)], [(1.9, -3.8, 7.2), (2.3, -3.5, 6.0)]):
        p.tube("violet", line, 0.13, 5)
    p.tube("bronze", [(0, 0.5, -3.0), (0, 0.2, 1.8)], [1.7, 1.5], 14)
    for k in range(5):
        p.torus_ring("gold", (0, 0.3, -2.4 + 0.9 * k), 1.8, 0.24, segs=16, tube_segs=5)
    for s in (-1, 1):
        p.tube("bronze", [(s * 1.6, -0.6, -3.0), (s * 1.2, -0.4, 1.6)], 0.4, 6)
    with p.at((0, -0.3, 4.6)):
        p.head_form("porcelain", 8.6, [(0, -0.01, 0.036, 0.11, 0.085), (0, -0.075, 0.052, 0.03, 0.05), (0, 0.08, 0.22, 0.03, 0.024), (-0.115, 0.03, 0.058, 0.034, -0.05), (0.115, 0.03, 0.058, 0.034, -0.05), (-0.17, -0.06, 0.06, 0.05, 0.03),
                                       (0.17, -0.06, 0.06, 0.05, 0.03), (0, -0.165, 0.075, 0.018, 0.035), (0, -0.2, 0.08, 0.02, 0.034), (0, -0.182, 0.09, 0.006, -0.02), (0, -0.31, 0.07, 0.05, 0.035)], 48, 40)
        for s in (-1, 1):
            p.lathe("violet", (s * 1.12, -3.42, 0.24), [(0, 0.40), (0.72, 0), (0, -0.40)], segs=10)
            p.tube("gold", [(s * 2.9, -1.6, 2.4), (s * 3.0, -1.7, 0.4), (s * 2.6, -2.2, -1.6), (s * 1.6, -2.8, -3.2)], 0.14, 5)
            p.gear("gold", (s * 3.1, 0.2, 0.0), 1.5, 9, 0.6, (0, 0, s * math.pi / 2), 0)
            p.cyl("bronze", (s * 3.0 if s > 0 else -4.1, 0.2, 0), 0.7, 0.7, 1.1, segs=12, rot=(0, math.pi / 2, 0))
        p.tube("gold", [(0, -3.4, 2.0), (0, -2.6, 3.4), (0, 0, 4.4), (0, 2.8, 3.2)], 0.2, 5)


def dial(p):
    """The clock face behind the head; turns against the rings."""
    rot = (math.pi / 2, 0, 0)
    p.torus_ring("gold", (0, 0, 0), 11.0, 0.75, segs=52, tube_segs=6, rot=rot)
    p.torus_ring("gold", (0, 0, 0), 4.6, 0.4, segs=32, tube_segs=5, rot=rot)
    for side in (-0.12, 0.12):
        bm = p._bm("porcelain")
        ring = [[bm.verts.new((math.cos(TAU * k / 48) * r, side, math.sin(TAU * k / 48) * r)) for k in range(48)] for r in (4.6, 8.0)]
        for k in range(48):
            bm.faces.new((ring[0][k], ring[0][(k + 1) % 48], ring[1][(k + 1) % 48], ring[1][k]))
    for k in range(12):
        a = TAU * k / 12
        c, s = math.cos(a), math.sin(a)
        p.beam("gold", (c * 7.2, 0, s * 7.2), (c * 10.6, 0, s * 10.6), 1.3 if k % 3 == 0 else 0.7, 0.9)
        p.beam("halo", (c * 7.8, -0.4, s * 7.8), (c * 9.8, -0.4, s * 9.8), 0.45, 0.5)
        if k % 2 == 0:
            p.beam("gold", (c * 4.6, 0, s * 4.6), (c * 7.2, 0, s * 7.2), 0.25, 0.4)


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
        return tuple(q + Vector((0, 0, -low ** 1.4 * 10.5 * v ** 1.8)) + d * math.sin(a * 5) * 0.5 * v)

    p.sheet("cloth_white", sleeve, 26, 12, -0.5, "cloth_violet", "gold", 0.7, closed=True, edges="b")
    p.tube("bronze", [tuple(e * 0.5), tuple(e), tuple(e + (w - e) * 0.5), tuple(w)], [1.9, 1.8, 1.6, 1.3], 14)
    with p.along(tuple(e), tuple(w)):
        n = (w - e).length
        for t, r in ((0.72, 1.9), (0.8, 2.0), (0.94, 1.8)):
            p.lathe("gold", (0, 0, n * t), [(r - 0.6, -0.4), (r + 0.3, -0.3), (r + 0.3, 0.3), (r - 0.6, 0.4)], segs=18, smooth=False)
    with p.at((w.x + s * 0.4, w.y - 0.2, w.z + 0.1), (0.05, 1.72 * -1 if s > 0 else 1.72, 0.42 * s), (1, 1, 1) if s < 0 else (1, -1, 1)):
        p.hand("bronze", 9.0, [0.12, 0.14, 0.2, 0.32], 0.3, 0.1)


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
