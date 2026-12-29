"""The scrap baron on their six-legged walking throne, after docs/concept/titan_schrottbaron.png."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from titan_kit import TAU, Vector, build  # noqa: E402

THIGH, SHIN, ANKLE = 20.0, 27.0, 3.0


def patch(p, mat, corners, thick=0.7, trim=None, rim=0.6):
    """A bolted scrap plate over four corners."""
    a, b, c, d = (Vector(q) for q in corners)
    n = (b - a).cross(d - a).normalized() * thick
    p.loft(mat, [[tuple(q) for q in (a, b, c, d)], [tuple(q + n) for q in (a, b, c, d)]], smooth=False)
    ring = [q + n for q in (a, b, c, d)]
    for q0, q1 in zip(ring, ring[1:] + ring[:1]):
        if trim:
            p.beam(trim, tuple(q0), tuple(q1), rim, rim)
    middle = sum(ring, Vector()) / 4
    inner = [q + (middle - q) * 0.26 for q in ring]
    lift = n.normalized() * 0.3
    p.loft(mat, [[tuple(q) for q in inner], [tuple(q + lift + (middle - q) * 0.06) for q in inner]], smooth=False)
    for q in ring:
        p.box("gold", tuple(q + (middle - q) * 0.2 + n * 0.3), (0.6, 0.6, 0.6), bevel=0.15)


def throne(p):
    """Machine hull, foot platform, seat, arm rests and the tall back; the origin is the hull between the hips."""
    p.slab("rust", [(-7, 5.0, 6.0), (-5, 9.0, 10.0), (0, 11.0, 13.0), (5, 11.5, 13.5), (8, 10.5, 12.5)], 0.45, 20, False)
    p.slab("black_iron", [(-3.4, 11.4, 13.4), (-1.0, 12.2, 14.2)], 0.45, 20, False)
    p.slab("bronze", [(4.6, 12.2, 14.2), (6.0, 12.2, 14.2)], 0.45, 20, False)
    for x, y in ((-9, 9), (9, 9), (-11, 0), (11, 0), (-9, -9), (9, -9)):
        d = Vector((x, y, 0)).normalized()
        with p.at((x * 0.86, y * 0.86, 0), (0, 0, math.atan2(d.y, d.x))):
            p.cyl("black_iron", (0, 3.0, 0), 3.4, 3.4, 6.0, segs=18, rot=(math.pi / 2, 0, 0))
            p.box("rust", (-1.4, 0, 1.4), (5.0, 7.4, 5.0), bevel=0.6)
            p.torus_ring("bronze", (0, -3.1, 0), 3.0, 0.55, segs=20, tube_segs=5, rot=(math.pi / 2, 0, 0))
            p.torus_ring("bronze", (0, 3.1, 0), 3.0, 0.55, segs=20, tube_segs=5, rot=(math.pi / 2, 0, 0))
    for s in (-1, 1):
        p.curve("rust", [(s * 8, -12.0, -2.5), (s * 6.5, -14.6, -4.4), (s * 3.6, -14.0, -5.0), (s * 2.4, -11.0, -3.6)], 1.3, 10)
        p.curve("rust", [(s * 10.6, 5, -3.5), (s * 12.0, 1, -6.0), (s * 9.5, -4, -6.6)], 1.0, 9)
    with p.at((0, -14.6, -0.8)):
        p.box("black_iron", (0, 0, 0), (9.4, 1.4, 5.2), bevel=0.4)
        for k in range(6):
            p.box("rust", (-3.5 + 1.4 * k, -0.8, 0), (0.6, 0.5, 4.0), bevel=0.1)
        p.box("ember", (0, -0.55, 0), (7.8, 0.3, 3.6))
    for s in (-1, 1):
        p.louvres((s * 5.6, -13.6, -4.8), (0.12, 0, s * 0.22), 4.0, 3.4, 4)
        for k in range(7):
            y = -10.0 + 3.3 * k
            p.beam("bronze", (s * 11.9, y, 4.6), (s * 11.2, y, -0.4), 0.6, 0.8)
            p.bolt("gold", (s * 12.5, y, -2.2), (s, 0, 0), 0.8)
        for y0, z0 in ((-6.0, 1.8), (1.0, -0.4), (6.0, 2.6)):
            p.hose("copper_red", [(s * 11.2, y0, z0), (s * 14.0, y0 + 1.6, z0 - 2.0), (s * 13.6, y0 + 4.4, z0 - 1.0), (s * 11.0, y0 + 5.6, z0 + 0.6)], 0.5, 3)
        p.gauge((s * 9.4, -14.3, 2.4), (0, 0, s * 0.4), 1.3)
    for x in (-6.0, -2.0, 2.0, 6.0):
        p.hose("rust", [(x, -9.0, -5.6), (x * 1.1, -2.0, -8.6), (x * 0.9, 6.0, -8.2), (x, 11.0, -4.8)], 0.8, 5)
    p.ladder((8.6, -20.1, -3.6), (8.6, -20.1, 7.6), (1, 0, 0), 1.7)
    platform(p)
    seat(p)
    back(p)
    lumber(p)


def platform(p):
    """Grated foot plate with the big gear at its front."""
    p.box("rust", (0, -13.0, 5.6), (24.0, 12.0, 4.0), bevel=0.5)
    p.box("black_iron", (0, -13.0, 8.0), (25.0, 13.0, 1.2), bevel=0.3)
    for s in (-1, 1):
        p.box("bronze", (s * 12.2, -13.0, 8.2), (1.5, 13.6, 1.7), bevel=0.3)
        p.beam("bronze", (s * 11.6, -19.4, 7.4), (s * 7.4, -17.4, 0.4), 1.4, 1.2)
        p.beam("bronze", (s * 7.4, -17.4, 0.4), (0, -17.4, 0.0), 1.2, 1.2)
        patch(p, "rust", [(s * 10.6, -19.4, 7.0), (s * 5.6, -19.4, 7.0), (s * 5.2, -18.0, 1.4), (s * 7.6, -18.0, 1.4)][:: -s], 0.6, None)
    p.box("bronze", (0, -19.6, 8.2), (25.6, 1.4, 1.7), bevel=0.3)
    for k in range(17):
        p.box("bronze", (-11.2 + 1.4 * k, -13.0, 8.8), (0.55, 11.4, 0.6))
    p.railing([(-12.4, -19.4 + 1.6 * k, 9.0) for k in range(8)], 2.0)
    p.railing([(12.4, -19.4 + 1.6 * k, 9.0) for k in range(8)], 2.0)
    for k in range(19):
        p.bolt("gold", (-12.0 + 24.0 * k / 18, -20.35, 8.2), (0, -1, 0), 0.55)
    for x in (-8.6, 8.6):
        p.hatch((x * 0.98, -19.9, 4.6), (0.12, 0, 0), 2.0, 3.0, "rust")
    p.box("black_iron", (0, -18.6, 4.0), (12.5, 1.4, 8.0), bevel=0.4)
    p.gear("gold", (0, -19.9, 3.8), 4.4, 9, 1.4, (0, 0, 0), 4)
    p.cyl("bronze", (0, -19.0, 3.8), 1.4, 1.4, 1.6, segs=16, rot=(math.pi / 2, 0, 0))


def seat(p):
    p.box("rust", (0, 1.0, 10.8), (17.0, 17.0, 6.8), bevel=0.6)
    for s in (-1, 1):
        x = s * 15.2
        p.box("black_iron", (x, -4.0, 14.6), (8.8, 10.0, 13.0), bevel=0.5)
        p.box("bronze", (x, -4.0, 8.4), (10.0, 11.2, 1.8), bevel=0.4)
        p.box("rust", (x, -4.0, 19.6), (9.8, 11.0, 2.2), bevel=0.5)
        p.box("bronze", (x, -4.2, 21.9), (11.4, 14.0, 2.0), bevel=0.4)
        p.box("bronze", (x, -10.2, 21.6), (11.8, 2.4, 3.4), bevel=0.5)
        for dx in (-3.8, 3.8):
            p.beam("bronze", (x + dx, -9.2, 9.0), (x + dx, -9.2, 19.6), 1.0, 0.8)
        for z in (10.6, 18.0):
            for dx in (-2.9, 2.9):
                p.bolt("gold", (x + dx, -9.1, z), (0, -1, 0), 0.7)
        p.box("rust", (x, -9.15, 14.4), (6.4, 0.7, 6.2), bevel=0.2)
        p.louvres((x + s * 4.6, -4.4, 13.0), (0, 0, s * math.pi / 2), 5.0, 4.4, 5)
        p.gauge((x + s * 4.8, 3.6, 12.6), (0, 0, s * math.pi / 2), 1.4)
        for dx in (-5.0, -2.5, 0.0, 2.5, 5.0):
            p.bolt("gold", (x + dx, -11.45, 21.6), (0, -1, 0), 0.7)
        for k in range(6):
            p.bolt("gold", (x + s * 5.8, -9.4 + 2.2 * k, 21.9), (s, 0, 0), 0.6)
        p.hose("copper_red", [(x + s * 2.0, 8.0, 19.0), (x + s * 5.2, 8.6, 14.0), (x + s * 5.6, 7.0, 8.4), (x + s * 1.0, 6.0, 4.6)], 0.7, 5)
        p.gear("gold", (x, -9.8, 14.4), 3.5, 9, 1.2, (0, 0, 0), 4)
        p.box("black_iron", (x, 5.6, 13.0), (8.0, 9.6, 10.0), bevel=0.5)
        p.box("red_plate", (x + s * 0.6, -8.6, 4.6), (6.4, 5.2, 5.6), rot=(0, s * 0.08, 0), bevel=0.5)
        p.piston((x + s * 4.8, -6.0, 5.0), (x + s * 3.4, 3.4, 11.5), 1.3)
        p.tube("gold", [(x + s * 5.6, -5.5, 16.8), (x + s * 5.6, 4.0, 16.8)], 1.8, 14)
        for y in (-5.2, -1.0, 3.4):
            p.tube("bronze", [(x + s * 5.6, y - 0.5, 16.8), (x + s * 5.6, y + 0.5, 16.8)], 2.3, 14)
        p.box("black_iron", (x + s * 7.6, 5.0, 15.5), (3.0, 3.4, 9.0), rot=(0, s * 0.12, 0), bevel=0.4)
        p.box("bronze", (x + s * 9.0, 5.0, 19.6), (5.2, 2.8, 2.0), bevel=0.4)
        p.chain("rust", [(x + s * 11.0, 4.4, 19.0), (x + s * 11.6, 4.0, 14.5), (x + s * 10.4, 3.6, 11.0), (x + s * 8.6, 3.6, 12.6)], 2.2, 0.42)


def back(p):
    """Back rest with the sun of cogs."""
    p.box("rust", (0, 9.6, 27.0), (24.0, 3.4, 28.0), bevel=0.6)
    for s in (-1, 1):
        p.box("bronze", (s * 11.6, 8.4, 27.0), (2.0, 4.0, 29.0), bevel=0.4)
        for z in (18, 27, 36):
            p.box("black_iron", (s * 6.0, 7.8, z), (9.4, 1.2, 7.6), rot=(0, 0.04 * s, 0), bevel=0.4)
    for s in (-1, 1):
        for z in (18, 27, 36):
            for dx in (-3.6, 3.6):
                for dz in (-2.8, 2.8):
                    p.bolt("gold", (s * 6.0 + dx, 7.1, z + dz), (0, -1, 0), 0.8)
        for z in (15.5, 22.5, 31.5, 40.0):
            p.box("bronze", (s * 11.6, 6.3, z), (2.6, 0.7, 1.2), bevel=0.2)
    p.ladder((3.0, 11.9, 14.0), (3.0, 11.9, 40.0), (1, 0, 0), 2.0)
    p.louvres((-5.0, 11.6, 24.0), (0, 0, math.pi), 7.0, 9.0, 7, light="ember")
    for x in (7.0, 8.8, 10.4):
        p.hose("copper_red", [(x, 11.6, 13.0), (x + 0.6, 12.8, 22.0), (x - 0.8, 12.6, 32.0), (x, 11.0, 39.0)], 0.6, 6)
    with p.at((0, 8.4, 40.0)):
        rot = (math.pi / 2, 0, 0)
        p.torus_ring("bronze", (0, 0, 0), 11.4, 1.7, segs=44, tube_segs=6, rot=rot)
        p.torus_ring("rust", (0, 0.6, 0), 8.6, 1.4, segs=40, tube_segs=6, rot=rot)
        p.cyl("black_iron", (0, 1.4, 0), 8.6, 8.6, 1.4, segs=36, rot=rot)
        for k in range(13):
            a = -0.25 + (math.pi + 0.5) * k / 12
            c, s = math.cos(a), math.sin(a)
            long = 20.0 - 2.2 * abs(k - 6) / 6 + (0.9 if k % 2 == 0 else 0)
            p.beam("bronze", (c * 11, 0, s * 11), (c * long, 0, s * long), 2.7, 2.2)
            for d in (-0.95, 0.95):
                p.beam("rust", (c * 12.2 - s * d, -1.15, s * 12.2 + c * d), (c * (long - 1.0) - s * d, -1.15, s * (long - 1.0) + c * d), 0.4, 0.4)
            p.bolt("gold", (c * (long - 1.6), -1.2, s * (long - 1.6)), (0, -1, 0), 0.9)
            p.beam("gold", (c * (long - 0.4), 0, s * (long - 0.4)), (c * (long + 0.5), 0, s * (long + 0.5)), 3.1, 2.6)
            b = a + (math.pi + 0.5) / 24
            p.beam("rust", (math.cos(b) * 11, 0.6, math.sin(b) * 11), (math.cos(b) * 14.4, 0.6, math.sin(b) * 14.4), 1.9, 1.6)
            p.box("gold", (c * 11.4, -1.8, s * 11.4), (0.9, 0.8, 0.9), rot=(0, -a, 0), bevel=0.2)


def lumber(p):
    """Beams, pipes, wheels and chains that stick out behind the arm rests."""
    beams = [(-14.4, 9.6, 40.5, 2.8, -0.10, "rust"), (-18.0, 8.6, 45.0, 3.0, -0.16, "black_iron"), (-21.4, 9.8, 38.0, 2.6, -0.22, "rust"), (-23.0, 7.4, 32.0, 2.4, 0.06, "black_iron"),
             (15.0, 9.4, 51.0, 3.2, 0.03, "rust"), (19.4, 8.8, 45.0, 2.8, 0.13, "black_iron"), (24.0, 9.6, 41.0, 2.8, 0.24, "rust"), (12.4, 11.6, 46.0, 2.4, 0.0, "black_iron")]
    for x, y, top, w, lean, mat in beams:
        low = Vector((x - lean * 24, y, 14))
        high = Vector((x + lean * 6, y, top))
        p.beam(mat, tuple(low), tuple(high), w, w * 0.8)
        d = (high - low).normalized()
        p.beam("bronze", tuple(high - d * 1.6), tuple(high + d * 0.4), w + 0.7, w * 0.8 + 0.7)
        for side in (-1, 1):
            edge = Vector((side * w * 0.42, -w * 0.44, 0))
            p.beam("bronze" if mat == "rust" else "rust", tuple(low + edge), tuple(high + edge - d * 2.0), 0.4, 0.4)
        for k in range(8):
            q = low + (high - low) * (0.34 + 0.075 * k)
            p.box("black_iron" if mat == "rust" else "rust", tuple(q + Vector((0, -w * 0.40, 0))), (w * 0.62, 0.3, 0.9), bevel=0.08)
        for k in range(3):
            q = low + (high - low) * (0.5 + 0.17 * k)
            p.box("gold", tuple(q + Vector((0, -w * 0.45, 0))), (0.8, 0.6, 0.8), bevel=0.2)
    p.curve("rust", [(-11.8, 9.6, 34), (-11.8, 9.6, 45), (-11.8, 9.4, 48.4), (-9.0, 9.0, 49.8), (-6.8, 8.8, 49.4)], 1.5, 12)
    p.lathe("bronze", (-11.8, 9.6, 41.6), [(1.4, -0.8), (2.2, -0.7), (2.2, 0.7), (1.4, 0.8)], segs=16, smooth=False)
    p.lathe("rust", (10.4, 9.0, 40.0), [(2.2, 0), (2.2, 6), (2.7, 6.2), (2.7, 7.4), (1.8, 8.2), (1.2, 10.0), (0, 10.6)], segs=16, smooth=False)
    for x, z, r in ((-24.4, 27.5, 6.4), (24.6, 25.0, 4.6)):
        p.gear("bronze", (x, 5.4, z), r, 12, 1.6, (0, 0, 0), 6)
        p.cyl("black_iron", (x, 9.0, z), 1.6, 1.6, 6.0, segs=14, rot=(math.pi / 2, 0, 0))
        p.box("black_iron", (x * 0.97, 8.4, z - 7), (2.6, 2.6, 12.0), bevel=0.4)
    p.chain("rust", [(-21.8, 7.6, 37), (-18.0, 7.0, 33.4), (-14.4, 7.2, 37.6)], 2.4, 0.45)
    p.chain("rust", [(16.0, 7.0, 42.0), (20.4, 6.4, 37.0), (24.6, 7.0, 39.4)], 2.4, 0.45)
    p.chain("rust", [(13.6, 7.6, 47.0), (16.4, 7.0, 42.6), (19.6, 7.0, 44.0)], 2.0, 0.4)
    patch(p, "red_plate", [(-22.0, 6.6, 20.0), (-13.0, 6.6, 20.0), (-13.6, 6.6, 29.0), (-21.0, 6.6, 27.0)], 0.9, "bronze")
    patch(p, "rust", [(13.0, 6.6, 20.0), (22.0, 6.6, 20.0), (21.0, 6.6, 28.0), (13.6, 6.6, 30.0)], 0.9, "bronze")


def body(p):
    """The seated baron: riveted belly, ragged skirts, boots and the feather collar; the origin is the seat."""
    p.slab("rust", [(0, 10.5, 9.0, 0), (4, 12.4, 11.4, -0.8), (9, 12.8, 12.2, -1.0), (14, 11.6, 11.0, -0.4), (18.5, 9.4, 8.0, 0.4), (21.4, 5.0, 4.8, 0.6)], 0.9, 30)
    for k, z in enumerate((3.4, 7.4, 11.4, 15.0)):
        a0, b0, c0 = ((13.0, 12.2, -0.9), (13.4, 12.9, -1.0), (12.8, 12.2, -0.8), (11.4, 10.2, -0.1))[k]

        def lame(u, v, a0=a0, b0=b0, c0=c0, z=z):
            a = (u - 0.5) * 2.7
            bow = 0.9 * math.cos(a)
            return (math.sin(a) * (a0 + 0.5 * v), -math.cos(a) * (b0 + 0.5 * v) + c0, z + 2.4 - 4.2 * v + bow * 0.8)

        p.sheet("rust" if k % 2 else "bronze", lame, 16, 3, -0.8, None, "gold", 0.8)
        for j in range(9):
            q = Vector(lame((j + 0.5) / 9, 0.82))
            p.box("gold", tuple(q + Vector((q.x * 0.03, -0.4, 0))), (0.7, 0.7, 0.7), bevel=0.2)
    for k in range(7):
        a = (k - 3) * 0.36
        p.tube("bronze", [(math.sin(a) * r, -math.cos(a) * r2 - 0.9, z) for r, r2, z in ((13.4, 12.6, 1.6), (13.9, 13.3, 6.0), (13.6, 12.9, 10.6), (12.0, 10.9, 15.0), (10.0, 8.6, 18.0))], 0.34, 5)
    p.gauge((3.4, -14.9, 11.4), (0.05, 0, 0.24), 1.5)
    p.hatch((8.4, -12.0, 5.6), (0, 0, 0.62), 2.2, 3.0, "rust")
    for x, z in ((-1.2, 13.6), (5.6, 15.4)):
        p.hose("copper_red", [(x, -11.6, z + 2.4), (x + 1.4, -14.0, z), (x + 3.6, -13.0, z - 1.0), (x + 5.0, -10.4, z + 1.2)], 0.45, 3)
    for s in (-1, 1):
        def lapel(u, v, s=s):
            return (s * (3.4 + 6.6 * v + (u - 0.5) * 3.8), -8.6 - 4.6 * math.sin(min(1.0, v * 1.15) * 1.9) + 0.9 * u, 19.6 - 13.6 * v)

        p.sheet("rust", lapel, 5, 8, 0.7 * s, None, "bronze", 0.7)
        leg(p, s)
    p.sheet("cloth_crimson", lambda u, v: (-4.0 - 3.2 * v + (u - 0.5) * (4.6 + 1.6 * v), -11.6 - 3.6 * math.sin(v * 2.2), 18.6 - 14.6 * v + 1.0 * math.sin(u * 9) * v ** 3), 7, 8, -0.4)
    with p.at((-5.6, -11.4, 19.4), (0.3, 0, -0.35)):
        p.gear("gold", (0, 0, 0), 3.7, 9, 1.0, (0, 0, 0), 5)
        p.cyl("bronze", (0, 0.6, 0), 1.4, 1.4, 1.6, segs=14, rot=(math.pi / 2, 0, 0))
    skirts(p)
    feathers(p)


def leg(p, s):
    knee = Vector((s * 9.6, -14.0, 2.4))
    p.tube("rust", [(s * 5.4, -1.0, 2.6), (s * 7.6, -8.0, 3.8), tuple(knee)], [6.4, 6.2, 5.2], 18)
    p.lathe("rust", tuple(knee), [(0, 5.4), (3.4, 4.4), (5.2, 1.6), (5.0, -2.0), (3.6, -4.6), (0, -5.0)], segs=18)
    with p.at(tuple(knee), (0, 0, s * 0.12)):
        for z in (-3.0, -5.6):
            p.plate("rust", "bronze", z + 1.3, z - 1.6, 5.5, 5.9, 1.25, 0, 0.3, 0.6, 9, 3, 0.5, 0.6)
        for x in (-2.4, 0.0, 2.4):
            p.bolt("gold", (x, -6.6 + 0.06 * x * x, 3.6), (0, -1, 0.3), 0.7)
        p.plate("rust", "bronze", 3.6, -11.5, 5.4, 4.6, 1.2, 0, 1.0, 1.6, 9, 6, 0.8, 0.8)
        p.plate("bronze", "gold", 5.6, -1.6, 4.6, 6.2, 0.75, 0, 0.8, 1.6, 7, 4, 0.7, 0.8)
        p.slab("rust", [(2, 4.6, 4.6), (-6, 4.6, 4.8), (-12, 4.0, 4.2)], 0.9, 18)
        for z, r in ((-8.6, 5.0), (-11.6, 4.8)):
            p.lathe("bronze", (0, 0, z), [(r - 0.6, -0.8), (r + 0.6, -0.6), (r + 0.6, 0.6), (r - 0.6, 0.8)], segs=20, smooth=False)
        rows = ((4.2, 4.2, -8.4), (0.8, 5.0, -9.4), (-4.0, 5.2, -11.0), (-7.4, 4.8, -12.6), (-9.6, 2.6, -14.0))
        base = -15.2
        p.loft("rust", [[(w * c, y, base + (hi - base) * h) for c, h in ((-1, 0), (-1, 0.6), (-0.6, 1), (0.6, 1), (1, 0.6), (1, 0))] for y, w, hi in rows])
        p.box("black_iron", (0, -2.6, base - 0.3), (11.0, 14.6, 1.4), bevel=0.4)
        for y, w, hi in ((-3.6, 5.5, -10.2), (-7.0, 5.1, -11.8)):
            p.tube("bronze", [(w * c, y, base + (hi - base) * h) for c, h in ((-1, 0.1), (-1, 0.6), (-0.6, 1.05), (0.6, 1.05), (1, 0.6), (1, 0.1))], 0.6, 6)


def rag(p, mat, a, b, drop, waves, ragged, thick=-0.45, push=0.0):
    """Torn cloth that hangs from the line a-b over the front of the seat."""
    a, b = Vector(a), Vector(b)

    def cloth(u, v):
        q = a + (b - a) * u
        tooth = abs(((u * ragged) % 1.0) * 2 - 1)
        long = drop * (0.80 + 0.20 * tooth + 0.10 * math.sin(u * 11))
        return (q.x + 0.4 * math.sin(v * 5 + u * 3), q.y - push * math.sin(min(1.0, v * 2.4) * math.pi / 2) + 0.7 * math.sin(u * waves) * v, q.z - long * v ** 1.15)

    p.sheet(mat, cloth, max(8, int(ragged * 4)), 8, thick)


def skirts(p):
    for s in (-1, 1):
        p.sheet("cloth_rag", lambda u, v, s=s: (s * (9.4 + (u - 0.5) * 14.5 * (1 - 0.12 * v)), -1.0 - 18.6 * min(1.0, v * 1.7) - 0.6 * math.sin(u * 8), 8.6 + 1.4 * math.cos((u - 0.5) * 2.6) - 0.6 * min(1.0, v * 1.7) - max(0.0, v - 0.59) * 2.44 * (6.6 + 2.6 * abs(((u * 4) % 1.0) * 2 - 1)) - 7.0 * abs(2 * u - 1) ** 3), 20, 12, 0.6 * s)
    for x, y, z, turn, mat in ((-11.4, -12.2, 9.9, 0.2, "rust"), (-6.2, -15.6, 9.2, -0.3, "bronze"), (8.0, -14.6, 9.6, 0.1, "rust"), (12.6, -11.8, 9.4, -0.2, "bronze")):
        with p.at((x, y, z), (0.18, 0, turn)):
            p.box(mat, (0, 0, 0), (4.4, 5.2, 0.5), bevel=0.15)
            for dx in (-1.6, 1.6):
                for dy in (-2.0, 2.0):
                    p.bolt("gold", (dx, dy, 0.3), (0, 0, 1), 0.55)
    rag(p, "cloth_rag", (6.4, -18.8, 8.2), (12.6, -18.2, 8.2), 14.0, 8, 5, push=0.9)
    rag(p, "cloth_rag", (-13.8, -18.0, 7.6), (-9.8, -19.4, 7.8), 11.0, 7, 4, push=1.4)
    rag(p, "cloth_crimson", (-15.6, -13.8, 7.4), (-7.6, -19.8, 8.4), 18.0, 9, 5, push=1.0)
    rag(p, "cloth_crimson", (-4.6, -18.6, 8.6), (-0.8, -17.2, 6.4), 17.0, 7, 3, push=0.6)
    rag(p, "cloth_crimson", (14.6, -17.4, 7.6), (17.0, -8.0, 7.0), 13.0, 8, 4, 0.45)
    rag(p, "cloth_rag", (-1.8, -13.0, 4.4), (5.0, -13.2, 4.4), 12.6, 9, 4, push=1.2)
    p.sheet("cloth_crimson", lambda u, v: (-15.4 + 11.6 * u + 0.8 * v, -3.0 - 16.4 * v - 0.5 * math.sin(u * 9), 9.4 + 1.5 * math.cos((u - 0.55) * 2.4) - 0.8 * v), 14, 8, -0.4)


def feathers(p):
    """Four rows of quills around the shoulders."""
    for row, (r, z, long, count, dip) in enumerate(((18.5, 17.0, 10.0, 34, 0.62), (15.6, 19.8, 9.6, 30, 0.40), (12.4, 22.0, 8.8, 26, 0.18), (9.0, 23.4, 7.2, 20, -0.12))):
        for k in range(count):
            a = 0.62 + (TAU - 1.24) * k / (count - 1) + 0.05 * math.sin(k * 2.7 + row)
            side = abs(math.sin(a))
            root = Vector((math.sin(a) * r * (0.62 + 0.34 * side), -math.cos(a) * r * 0.58 + 0.8, z - 1.6 * (1 - side)))
            out = Vector((math.sin(a) * 1.0, -math.cos(a) * 0.75, -dip - 0.22 * math.sin(k * 1.9))).normalized()
            across = out.cross(Vector((0, 0, 1))).normalized()
            up = across.cross(out)
            l = long * (0.86 + 0.18 * math.sin(k * 2.3 + row * 1.1))
            ring = []
            for t, w, bend in ((0, 0.8, 0), (0.3, 2.0, 0.7), (0.7, 1.6, 0.7), (1.0, 0.1, -0.6)):
                c = root + out * l * t + up * bend
                ring.append([tuple(c - across * w), tuple(c + up * 0.55 * (1 - 0.6 * t)), tuple(c + across * w), tuple(c - up * 0.2)])
            p.loft("cloth_crimson", ring, smooth=False)
    p.lathe("cloth_crimson", (0, 0.8, 0), [(5.4, 21.0), (11.0, 19.0), (15.0, 14.5), (9.0, 13.5), (4.6, 20.0)], segs=26)
    p.lathe("bronze", (0, 0.2, 0), [(4.6, 20.6), (6.2, 20.8), (6.0, 23.0), (4.4, 23.2)], segs=24, smooth=False)


def head(p):
    """Dented helmet over the goggle mask; the origin is the neck."""
    p.slab("black_iron", [(-1.5, 3.4, 3.4), (1.2, 3.8, 3.9), (4.4, 4.2, 4.4), (7.4, 3.9, 4.2), (8.6, 2.6, 3.0)], 0.85, 22)
    with p.at((0, -3.0, 2.0)):
        p.slab("rust", [(-2.4, 1.7, 1.6), (-1.2, 2.7, 2.2), (1.2, 3.0, 2.2), (2.2, 2.4, 1.6)], 0.7, 16)
        for k in range(5):
            x = (k - 2) * 0.9
            p.box("black_iron", (x, -2.2, -0.2), (0.42, 0.5, 2.6), bevel=0.1)
        for s in (-1, 1):
            p.cyl("bronze", (s * 2.9, -0.9, -0.6), 1.1, 1.1, 1.4, segs=14, rot=(math.pi / 2 - 0.2, 0, s * 0.6))
            p.curve("rust", [(s * 3.0, -1.6, -1.0), (s * 4.6, -1.4, -2.6), (s * 5.2, 1.4, -4.2), (s * 4.0, 4.0, -5.0)], 0.6, 8)
    for s in (-1, 1):
        with p.at((s * 1.95, -4.4, 5.4), (0, 0, s * 0.18)):
            p.torus_ring("bronze", (0, -0.3, 0), 1.55, 0.46, segs=22, tube_segs=6, rot=(math.pi / 2, 0, 0))
            p.cyl("black_iron", (0, 1.2, 0), 1.6, 1.6, 1.4, segs=18, rot=(math.pi / 2, 0, 0))
            p.lathe("amber", (0, -0.2, 0), [(0, 1.0), (0.9, 0.62), (1.24, 0), (0.9, -0.62), (0, -1.0)], segs=14)
        p.box("bronze", (s * 4.2, -1.0, 5.4), (0.7, 5.0, 1.3), bevel=0.2)
    p.lathe("rust", (0, 0.2, 7.0), [(5.0, 0), (5.1, 1.2), (4.6, 3.0), (3.2, 4.6), (1.4, 5.4), (0, 5.5)], segs=26)
    p.lathe("bronze", (0, 0.2, 6.6), [(4.8, -0.2), (6.0, -0.3), (6.3, 0.5), (5.2, 1.4), (4.8, 1.2)], segs=26, smooth=False)
    p.sheet("rust", lambda u, v: (math.sin((u - 0.5) * 2.2) * (5.2 + 2.2 * v), 0.2 - math.cos((u - 0.5) * 2.2) * (5.2 + 2.2 * v), 7.6 - 0.8 * v), 10, 3, 0.5, None, "bronze", 0.4)
    p.tube("bronze", [(0, -math.cos(a) * 5.2 + 0.2, 7.2 + math.sin(a) * 5.7) for a in [0.2 + 2.7 * k / 10 for k in range(11)]], 0.55, 6)
    p.rivets("gold", 7.0, 6.2, 18, 0.4)
    for a in (-1.2, 1.2, 2.2, -2.2):
        p.tube("bronze", [(math.sin(a) * r, 0.2 - math.cos(a) * r, z) for r, z in ((5.2, 8.2), (4.7, 10.0), (3.3, 11.6), (1.4, 12.5))], 0.3, 5)
    p.gauge((4.0, -3.4, 9.6), (-0.4, 0, 0.85), 0.8)


def arm(p, s):
    """Massive arm that rests on the throne; the origin is the shoulder."""
    with p.side(s):
        e, w = Vector((8.6, -0.6, -8.8)), Vector((6.0, -7.4, -4.8))
        p.tube("rust", [(0, 0, 1.0), (4.0, -0.8, -4.0), tuple(e), tuple(w)], [5.6, 6.0, 5.6, 4.8], 20)
        for t, r in ((0.15, 6.8), (0.45, 7.0), (0.75, 6.6)):
            with p.along((0, 0, 0), tuple(e)):
                p.lathe("bronze" if t == 0.45 else "rust", (0, 0, e.length * t), [(r - 1.2, -2.0), (r - 0.2, -1.8), (r + 0.4, 1.4), (r - 0.4, 2.0), (r - 1.4, 2.0)], segs=24, smooth=False)
        with p.along(tuple(e), tuple(w)):
            n = (w - e).length
            p.lathe("rust", (0, 0, 0), [(0, -5.4), (4.2, -4.6), (6.0, -1.4), (6.8, 2.6), (7.2, n * 0.7), (6.0, n + 0.6), (0, n + 0.6)], segs=24)
            for z, r in ((-1.0, 6.2), (3.6, 7.0), (n * 0.86, 7.0)):
                p.lathe("bronze", (0, 0, z), [(r - 0.5, -0.9), (r + 0.7, -0.7), (r + 0.7, 0.7), (r - 0.5, 0.9)], segs=24, smooth=False)
                p.rivets("gold", z, r + 0.7, 16, 0.6)
            for k in range(5):
                p.plate("rust", "bronze", 0.4, 2.8, 7.0, 7.2, 0.46, TAU * k / 5, 0.1, 0.0, 4, 3, 0.4, 0.4)
        gauntlet(p, w)


def gauntlet(p, w):
    """The hand lies on the arm rest, fingers bent over its edge."""
    with p.at((w.x, w.y - 0.6, w.z + 0.9), scale=1.2):
        p.loft("rust", [[(-5.4, y, z0), (5.4, y, z0), (5.0, y, z1 - 1.2), (3.2, y, z1), (-3.2, y, z1), (-5.0, y, z1 - 1.2)] for y, z0, z1 in ((1.0, -3.4, 4.2), (-3.4, -3.6, 4.4), (-6.8, -3.8, 3.4))], smooth=False)
        p.box("bronze", (0, -1.2, 4.3), (6.0, 3.0, 0.5), bevel=0.15)
        for dx in (-2.4, 2.4):
            p.bolt("gold", (dx, -1.2, 4.6), (0, 0, 1), 0.7)
        p.beam("bronze", (-5.0, -3.4, 3.8), (5.0, -3.4, 3.8), 1.2, 1.2)
        for k in range(4):
            x = -4.05 + 2.7 * k
            q = Vector((x, -6.2, 1.6))
            for angle, long, wide in ((-0.12, 4.6, 2.5), (-0.95, 3.8, 2.35), (-1.55, 3.4, 2.1)):
                d = Vector((0, -math.cos(angle), math.sin(angle)))
                n = q + d * long
                p.beam("rust", tuple(q + d * 0.2), tuple(n), wide, wide)
                p.axle("bronze", tuple(q), 1.1, 2.4)
                up = Vector((0, d.z, -d.y))
                p.beam("black_iron", tuple(q + d * 0.9 + up * wide * 0.5), tuple(n - d * 0.5 + up * wide * 0.5), wide * 0.7, 0.4)
                q = n
        q = Vector((-5.4, -1.6, -0.4))
        for d, long, wide in ((Vector((-0.35, -0.9, -0.1)).normalized(), 4.6, 2.7), (Vector((0.1, -0.86, -0.5)).normalized(), 3.8, 2.4)):
            p.beam("rust", tuple(q), tuple(q + d * long), wide, wide)
            q = q + d * long


# Spider legs: a short thigh that climbs away from the hull and a long armoured shin.

def thigh(p):
    p.axle("black_iron", (0, 0, 0), 3.2, 7.0)
    p.slab("black_iron", [(0, 2.2, 2.6), (-6, 2.4, 3.0), (-THIGH + 1, 1.9, 2.2)], 0.6, 14, False)
    p.piston((0, -3.4, -2.0), (0, -3.2, -THIGH + 1.0), 1.9, share=0.62)
    for s in (-1, 1):
        p.piston((s * 2.8, 1.2, -1.5), (s * 2.6, 1.0, -THIGH + 1.0), 1.1, share=0.5)
        patch(p, "rust", [(s * 3.2, 2.8, -3), (s * 3.2, -2.0, -3), (s * 3.0, -2.0, -14), (s * 3.0, 2.8, -15)][:: s], 0.7, "bronze", 0.5)
    p.box("rust", (0, 3.4, -9.0), (5.4, 1.6, 12.0), bevel=0.4)
    p.box("red_plate", (0, 4.3, -9.0), (3.8, 0.6, 9.0), bevel=0.2)
    for z in (-5.4, -9.0, -12.6):
        for dx in (-2.1, 2.1):
            p.bolt("gold", (dx, 4.4, z), (0, 1, 0), 0.55)
    p.hose("copper_red", [(2.0, -1.8, -1.0), (3.6, -3.6, -7.0), (2.0, -2.6, -15.0)], 0.4, 4)


def shin(p):
    p.axle("black_iron", (0, 0, 0), 3.4, 7.6)
    p.slab("black_iron", [(1.5, 2.2, 2.4), (-8, 2.3, 2.6), (-SHIN + 3, 1.6, 1.6), (-SHIN, 1.5, 1.5)], 0.6, 14, False)
    outer = [(4.0, -1.8, 2.9), (0.6, -5.4, 3.7), (-6.4, -5.8, 3.8), (-13.0, -4.6, 3.2), (-20.6, -3.0, 2.5)]
    for k, mat in enumerate(("rust", "rust", "bronze", "rust")):
        (z0, y0, w0), (z1, y1, w1) = outer[k], outer[k + 1]
        lap = 0.9
        p.loft(mat, [[(-w0 - 0.3, y0 + 2.6, z0), (-w0 * 0.75, y0 - 0.3, z0 + 0.3), (w0 * 0.75, y0 - 0.3, z0 + 0.3), (w0 + 0.3, y0 + 2.6, z0)], [(-w1 - 0.5, y1 + 2.4, z1 - lap), (-w1 * 0.8, y1 - 0.7, z1 - lap), (w1 * 0.8, y1 - 0.7, z1 - lap), (w1 + 0.5, y1 + 2.4, z1 - lap)]], smooth=False)
        for s in (-1, 1):
            p.box("gold", (s * w1 * 0.6, y1 - 0.8, z1 + 0.6), (0.7, 0.6, 0.7), bevel=0.2)
    for s in (-1, 1):
        patch(p, "red_plate", [(s * 3.9, -3.4, -1.0), (s * 3.9, 1.2, -0.6), (s * 3.5, 0.6, -10.4), (s * 3.7, -3.6, -9.0)][:: -s], 0.6, "bronze", 0.45)
    for k, (z, w) in enumerate(((-3.4, 2.4), (-9.8, 2.3), (-16.8, 1.8))):
        y = (-6.6, -6.3, -4.9)[k]
        p.box("rust", (0, y, z), (w * 1.7, 0.6, 3.8), rot=((-0.06, 0.18, 0.2)[k], 0, 0), bevel=0.15)
        for dx in (-w * 0.6, w * 0.6):
            p.bolt("gold", (dx, y - 0.35, z + 1.3), (0, -1, 0), 0.5)
    for s in (-1, 1):
        p.hose("copper_red", [(s * 2.2, 2.4, 0.0), (s * 3.2, 4.0, -7.0), (s * 2.4, 3.0, -15.0), (s * 1.2, 1.8, -SHIN + 2.6)], 0.42, 5)
    p.piston((0, 3.0, -7.0), (0, 2.6, -SHIN + 4.6), 1.6, share=0.6)
    p.axle("black_iron", (0, 2.4, -SHIN + 4.4), 1.9, 3.4)
    p.axle("black_iron", (0, 3.0, -6.6), 1.9, 3.8)
    p.lathe("rust", (0, 0, 0), [(1.4, -SHIN + 3.4), (2.2, -SHIN + 2.8), (2.2, -SHIN + 0.6), (1.4, -SHIN)], segs=12, smooth=False)


def foot(p):
    p.lathe("bronze", (0, 0, 0), [(0, 1.4), (2.6, 1.3), (4.2, 0.9), (4.4, -0.4), (3.6, -0.8), (0, -0.8)], segs=22, smooth=False)
    p.rivets("gold", 0.2, 4.3, 10, 0.6)
    p.lathe("black_iron", (0, 0, 0), [(3.4, -0.5), (4.0, -1.0), (4.0, -ANKLE + 0.3), (0, -ANKLE + 0.3)], segs=16, smooth=False)
    for k in range(6):
        with p.at((0, 0, 0), (0, 0, TAU * k / 6)):
            rings = [[(-w, y, -ANKLE), (w, y, -ANKLE), (w * 0.86, y, t), (-w * 0.86, y, t)] for y, w, t in ((-3.4, 1.7, -0.6), (-5.6, 1.8, -0.7), (-7.8, 1.9, -1.9), (-8.6, 1.6, -2.6))]
            p.loft("rust", rings, smooth=False)
            p.box("bronze", (0, -5.0, -0.7), (3.4, 0.7, 0.6), bevel=0.1)
            p.box("rust", (0, -6.9, -1.05), (2.2, 1.8, 0.5), rot=(0.5, 0, 0), bevel=0.1)
            p.box("bronze", (0, -6.2, -ANKLE + 0.35), (4.1, 5.4, 0.7), bevel=0.12)


if __name__ == "__main__":
    build({"baron_throne": throne, "baron_body": body, "baron_head": head, "baron_arm_left": lambda p: arm(p, 1), "baron_arm_right": lambda p: arm(p, -1), "baron_leg_thigh": thigh, "baron_leg_shin": shin,
           "baron_leg_foot": foot})
