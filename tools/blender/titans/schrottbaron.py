"""Gildrax, the clockwork king on a four-legged walking throne, after docs/concept/bosse_uebersicht.png."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from titan_kit import TAU, Vector, build, drape, lerp  # noqa: E402

THIGH, SHIN, ANKLE = 20.0, 27.0, 3.0
HIPS = ((-11, 10), (11, 10), (-11, -10), (11, -10))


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
    p.slab("royal_steel", [(-7, 5.0, 6.0), (-5, 9.0, 10.0), (0, 11.0, 13.0), (5, 11.5, 13.5), (8, 10.5, 12.5)], 0.45, 20, False)
    p.slab("black_iron", [(-3.4, 11.4, 13.4), (-1.0, 12.2, 14.2)], 0.45, 20, False)
    p.slab("bronze", [(4.6, 12.2, 14.2), (6.0, 12.2, 14.2)], 0.45, 20, False)
    for x, y in HIPS:
        d = Vector((x, y, 0)).normalized()
        with p.at((x * 0.86, y * 0.86, 0), (0, 0, math.atan2(d.y, d.x))):
            p.cyl("black_iron", (0, 3.0, 0), 4.2, 4.2, 6.0, segs=24, rot=(math.pi / 2, 0, 0))
            p.box("royal_steel", (-1.4, 0, 1.4), (6.4, 7.4, 7.0), bevel=0.8)
            p.torus_ring("bronze", (0, -3.1, 0), 3.7, 0.7, segs=20, tube_segs=5, rot=(math.pi / 2, 0, 0))
            p.torus_ring("bronze", (0, 3.1, 0), 3.7, 0.7, segs=20, tube_segs=5, rot=(math.pi / 2, 0, 0))
    for s in (-1, 1):
        p.curve("royal_steel", [(s * 8, -12.0, -2.5), (s * 6.5, -14.6, -4.4), (s * 3.6, -14.0, -5.0), (s * 2.4, -11.0, -3.6)], 1.3, 10)
        p.curve("royal_steel", [(s * 10.6, 5, -3.5), (s * 12.0, 1, -6.0), (s * 9.5, -4, -6.6)], 1.0, 9)
    with p.at((0, -14.6, -0.8)):
        p.box("black_iron", (0, 0, 0), (9.4, 1.4, 5.2), bevel=0.4)
        for k in range(6):
            p.box("royal_steel", (-3.5 + 1.4 * k, -0.8, 0), (0.6, 0.5, 4.0), bevel=0.1)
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
        p.hose("royal_steel", [(x, -9.0, -5.6), (x * 1.1, -2.0, -8.6), (x * 0.9, 6.0, -8.2), (x, 11.0, -4.8)], 0.8, 5)
    p.ladder((8.6, -20.1, -3.6), (8.6, -20.1, 7.6), (1, 0, 0), 1.7)
    platform(p)
    seat(p)
    back(p)


def platform(p):
    """Grated foot plate with the big gear at its front."""
    p.box("royal_steel", (0, -13.0, 5.6), (24.0, 12.0, 4.0), bevel=0.5)
    p.box("black_iron", (0, -13.0, 8.0), (25.0, 13.0, 1.2), bevel=0.3)
    for s in (-1, 1):
        p.box("bronze", (s * 12.2, -13.0, 8.2), (1.5, 13.6, 1.7), bevel=0.3)
        p.beam("bronze", (s * 11.6, -19.4, 7.4), (s * 7.4, -17.4, 0.4), 1.4, 1.2)
        p.beam("bronze", (s * 7.4, -17.4, 0.4), (0, -17.4, 0.0), 1.2, 1.2)
        patch(p, "royal_steel", [(s * 10.6, -19.4, 7.0), (s * 5.6, -19.4, 7.0), (s * 5.2, -18.0, 1.4), (s * 7.6, -18.0, 1.4)][:: -s], 0.6, None)
    p.box("bronze", (0, -19.6, 8.2), (25.6, 1.4, 1.7), bevel=0.3)
    for k in range(17):
        p.box("bronze", (-11.2 + 1.4 * k, -13.0, 8.8), (0.55, 11.4, 0.6))
    p.railing([(-12.4, -19.4 + 1.6 * k, 9.0) for k in range(8)], 2.0)
    p.railing([(12.4, -19.4 + 1.6 * k, 9.0) for k in range(8)], 2.0)
    for k in range(19):
        p.bolt("gold", (-12.0 + 24.0 * k / 18, -20.35, 8.2), (0, -1, 0), 0.55)
    for x in (-8.6, 8.6):
        p.hatch((x * 0.98, -19.9, 4.6), (0.12, 0, 0), 2.0, 3.0, "royal_steel")
    p.box("black_iron", (0, -18.6, 4.0), (12.5, 1.4, 8.0), bevel=0.4)
    p.gear("gold", (0, -19.9, 3.8), 4.4, 9, 1.4, (0, 0, 0), 4)
    p.cyl("bronze", (0, -19.0, 3.8), 1.4, 1.4, 1.6, segs=16, rot=(math.pi / 2, 0, 0))


def seat(p):
    p.box("royal_steel", (0, 1.0, 10.8), (17.0, 17.0, 6.8), bevel=0.6)
    for s in (-1, 1):
        p.box("ember", (s * 4.6, -13.0, 11.0), (5.0, 0.3, 1.2))
    for s in (-1, 1):
        x = s * 15.2
        p.box("black_iron", (x, -4.0, 14.6), (8.8, 10.0, 13.0), bevel=0.5)
        p.box("bronze", (x, -4.0, 8.4), (10.0, 11.2, 1.8), bevel=0.4)
        p.box("royal_steel", (x, -4.0, 19.6), (9.8, 11.0, 2.2), bevel=0.5)
        p.box("bronze", (x, -4.2, 21.9), (11.4, 14.0, 2.0), bevel=0.4)
        p.box("bronze", (x, -10.2, 21.6), (11.8, 2.4, 3.4), bevel=0.5)
        for dx in (-3.8, 3.8):
            p.beam("bronze", (x + dx, -9.2, 9.0), (x + dx, -9.2, 19.6), 1.0, 0.8)
        for z in (10.6, 18.0):
            for dx in (-2.9, 2.9):
                p.bolt("gold", (x + dx, -9.1, z), (0, -1, 0), 0.7)
        p.box("royal_steel", (x, -9.15, 14.4), (6.4, 0.7, 6.2), bevel=0.2)
        p.louvres((x + s * 4.6, -4.4, 13.0), (0, 0, s * math.pi / 2), 5.0, 4.4, 5)
        p.gauge((x + s * 4.8, 3.6, 12.6), (0, 0, s * math.pi / 2), 1.4)
        for dx in (-5.0, -2.5, 0.0, 2.5, 5.0):
            p.bolt("gold", (x + dx, -11.45, 21.6), (0, -1, 0), 0.7)
        for k in range(6):
            p.bolt("gold", (x + s * 5.8, -9.4 + 2.2 * k, 21.9), (s, 0, 0), 0.6)
        p.hose("copper_red", [(x + s * 2.0, 8.0, 19.0), (x + s * 5.2, 8.6, 14.0), (x + s * 5.6, 7.0, 8.4), (x + s * 1.0, 6.0, 4.6)], 0.7, 5)
        p.gear("gold", (x, -9.8, 14.4), 3.5, 9, 1.2, (0, 0, 0), 4)
        p.box("black_iron", (x, 5.6, 13.0), (8.0, 9.6, 10.0), bevel=0.5)
        p.box("royal_steel", (x + s * 0.6, -8.6, 4.6), (6.4, 5.2, 5.6), rot=(0, s * 0.08, 0), bevel=0.5)
        p.piston((x + s * 4.8, -6.0, 5.0), (x + s * 3.4, 3.4, 11.5), 1.3)
        p.tube("gold", [(x + s * 5.6, -5.5, 16.8), (x + s * 5.6, 4.0, 16.8)], 1.8, 14)
        for y in (-5.2, -1.0, 3.4):
            p.tube("bronze", [(x + s * 5.6, y - 0.5, 16.8), (x + s * 5.6, y + 0.5, 16.8)], 2.3, 14)
        p.box("black_iron", (x + s * 7.6, 5.0, 15.5), (3.0, 3.4, 9.0), rot=(0, s * 0.12, 0), bevel=0.4)
        p.box("bronze", (x + s * 9.0, 5.0, 19.6), (5.2, 2.8, 2.0), bevel=0.4)
        p.chain("royal_steel", [(x + s * 11.0, 4.4, 19.0), (x + s * 11.6, 4.0, 14.5), (x + s * 10.4, 3.6, 11.0), (x + s * 8.6, 3.6, 12.6)], 2.2, 0.42)


def back(p):
    """Tufted back rest in a gilded frame before the great cogwheel, with boiler and banner behind."""
    p.box("royal_steel", (0, 9.6, 25.0), (22.0, 3.4, 26.0), bevel=0.8)

    def padding(u, v):
        puff = abs(math.sin(u * 5 * math.pi)) ** 0.5 * abs(math.sin(v * 6 * math.pi)) ** 0.5
        return ((u - 0.5) * 17.0, 7.6 - 1.3 * puff, 37.0 - 22.0 * v)

    p.sheet("leather_red", padding, 40, 48, 0.4)
    for i in range(6):
        for j in range(7):
            p.bolt("gold", (-8.5 + 3.4 * i, 7.3, 15.0 + 3.67 * j), (0, -1, 0), 0.7)
    for s in (-1, 1):
        p.box("gold", (s * 9.8, 7.6, 25.0), (2.0, 3.0, 26.0), bevel=0.5)
        p.box("gold", (s * 7.4, 7.6, 38.4), (5.6, 3.0, 2.0), rot=(0, s * 0.5, 0), bevel=0.4)
        for k in range(7):
            p.bolt("bronze", (s * 9.8, 6.0, 14.6 + 3.5 * k), (0, -1, 0), 0.8)
    p.box("gold", (0, 7.6, 39.8), (10.0, 3.0, 2.0), bevel=0.4)
    cogwheel(p, (0, 11.8, 38.0), 17.5)
    boiler(p)


def cogwheel(p, centre, r):
    """The open cogwheel that stands behind the crown like a halo."""
    with p.at(centre):
        rot = (math.pi / 2, 0, 0)
        for radius, half, deep, mat in ((r, 1.6, 1.5, "gold"), (r - 0.2, 0.9, 1.9, "bronze"), (r * 0.62, 0.7, 0.9, "royal_steel")):
            with p.at((0, 0, 0), rot):
                p.lathe(mat, (0, 0, 0), [(radius - half, -deep), (radius + half, -deep), (radius + half, deep), (radius - half, deep), (radius - half, -deep)], segs=72, smooth=False)
        for k in range(16):
            a = TAU * k / 16
            c, s = math.cos(a), math.sin(a)
            p.loft("gold", [[(c * q - s * w, y, s * q + c * w) for w, y in ((-half, -1.5), (half, -1.5), (half, 1.5), (-half, 1.5))] for q, half in ((r + 1.2, 1.9), (r + 4.4, 1.4))], smooth=False)
            p.bolt("bronze", (c * r, -1.9, s * r), (0, -1, 0), 0.9)
            b = TAU * (k + 0.5) / 16
            p.tube("bronze", [(math.cos(b) * 3.6, 0, math.sin(b) * 3.6), (math.cos(b) * (r - 1.4), 0, math.sin(b) * (r - 1.4))], 0.42, 8)
            p.lathe("gold", (math.cos(b) * r * 0.62, 0, math.sin(b) * r * 0.62), [(0, 0.9), (0.9, 0), (0, -0.9)], segs=10)
        p.cyl("royal_steel", (0, 1.4, 0), 4.0, 4.0, 2.8, segs=28, rot=rot)
        p.torus_ring("gold", (0, -1.4, 0), 3.7, 0.6, segs=28, tube_segs=6, rot=rot)


def boiler(p):
    """Rear of the throne: ribbed steam drum with ember slits, pipes to both sides and the cog banner."""
    p.lathe("royal_steel", (0, 14.0, 0), [(0, 10.0), (6.0, 10.4), (6.6, 13.0), (6.6, 33.0), (5.4, 36.0), (2.6, 37.4), (0, 37.6)], segs=28)
    for z in (12.6, 19.0, 26.0, 33.0):
        p.lathe("gold", (0, 14.0, z), [(6.4, -0.7), (7.3, -0.6), (7.3, 0.6), (6.4, 0.7)], segs=28, smooth=False)
    p.louvres((0, 20.6, 15.8), (0, 0, math.pi), 5.4, 4.0, 5, light="ember")

    def banner(u, v):
        return ((0.5 - u) * 7.0, 21.6 + 0.4 * math.sin(math.pi * v), 34.0 - 14.4 * v - 2.0 * (1 - abs(2 * u - 1)) * v ** 3)

    banner = drape(banner, 3, 0.7, start=0.05, phase=0.6)
    p.sheet("cloth_crimson", banner, 20, 16, -0.4, None, "gold", 0.6)
    cog_emblem(p, lambda u, v: tuple(Vector(banner(u, v)) + Vector((0, 0.3, 0))), (0.5, 0.45), 0.3, 0.14)
    for s in (-1, 1):
        for r0, (x0, x1), top, back in ((1.7, (14.0, 17.5), 33.0, 12.0), (1.3, (17.8, 21.0), 27.0, 9.0)):
            p.curve("bronze", [(s * x0, back, 11.0), (s * x1, back + 1.2, 17.0), (s * x1, back + 1.2, top - 4), (s * x0, back, top), (s * 8.0, 13.0, top + 1.0)], r0, 14)
            for z in (17.0, top - 5):
                p.lathe("gold", (s * x1, back + 1.2, z), [(r0 - 0.1, -1.0), (r0 + 0.7, -0.8), (r0 + 0.7, 0.8), (r0 - 0.1, 1.0)], segs=18, smooth=False)
        for k in range(3):
            p.hose("copper_red", [(s * 11.0, 9.0 + k, 14.0 + 2 * k), (s * 14.6, 12.0 + k, 19.0 + k), (s * 12.0, 14.4, 26.0 + 2 * k), (s * 6.0, 15.6, 28.0 + 2 * k)], 0.55, 6)
        p.box("royal_steel", (s * 12.6, 10.0, 23.0), (3.6, 4.0, 14.0), bevel=0.6)
        p.gear("gold", (s * 14.6, 9.6, 26.0), 3.0, 10, 0.8, (0, 0, math.pi / 2), 5)
    p.ladder((4.4, 20.9, 11.0), (4.4, 20.9, 14.0), (1, 0, 0), 1.6)


def body(p):
    """The seated king: gilded cuirass, greaves, cog-embroidered drapery and mantle; the origin is the seat."""
    p.slab("royal_steel", [(0, 10.5, 9.0, 0), (4, 11.0, 9.8, -0.4), (8, 9.6, 8.6, 0), (12, 11.6, 9.8, 0.2), (16, 12.2, 9.8, 0.4), (19.5, 9.4, 7.6, 0.6), (21.6, 4.8, 4.6, 0.6)], 0.8, 30)
    for k, z in enumerate((3.0, 6.0, 9.0)):
        p.plate("royal_steel", "gold", z + 2.0, z - 1.6, 11.0 - 0.5 * k, 11.4 - 0.5 * k, 1.25, 0, 0.3, 0.8, 16, 3, 0.6, 0.8, 0.9)
        for j in range(7):
            a = (j - 3) * 0.34
            r = 11.9 - 0.5 * k
            p.bolt("gold", (math.sin(a) * r, -math.cos(a) * r * 0.9, z), (math.sin(a), -math.cos(a), 0), 0.7)
    for s in (-1, 1):
        def breast(u, v, s=s):
            a = s * (0.04 + 1.02 * u)
            r = 10.4 + 2.2 * math.sin(math.pi * min(1.0, v * 0.92 + 0.1)) * (1 - 0.35 * u)
            return (math.sin(a) * r * 1.04, -math.cos(a) * r * 0.92 + 0.4, 20.2 - 9.2 * v - 1.8 * (1 - u) * v)

        p.sheet("royal_steel", breast, 10, 9, -0.8 * s, None, "gold", 0.9)
        p.filigree(breast, 0.46, 0.42, 6.4, lift=1.5)
        p.trace("gold", breast, [(0.12, 0.84), (0.4, 0.8), (0.7, 0.76), (0.88, 0.6)], 0.24, lift=1.4)
        leg(p, s)
    with p.at((0, -11.4, 14.6), (0.12, 0, 0)):
        p.cyl("black_iron", (0, 0.4, 0), 2.6, 2.6, 1.2, segs=24, rot=(math.pi / 2, 0, 0))
        p.torus_ring("gold", (0, -0.5, 0), 2.7, 0.5, segs=28, tube_segs=6, rot=(math.pi / 2, 0, 0))
        p.lathe("amber", (0, -0.4, 0), [(0, 1.3), (1.3, 0.7), (1.7, 0), (1.3, -0.7), (0, -1.3)], segs=16)
        for k in range(8):
            a = TAU * k / 8
            p.box("gold", (math.cos(a) * 3.3, -0.4, math.sin(a) * 3.3), (0.9, 0.8, 0.8), rot=(0, -a, 0), bevel=0.12)
    p.lathe("gold", (0, 0.2, 0), [(9.6, 0.4), (12.0, 0.6), (12.2, 2.2), (9.8, 2.6)], segs=32, smooth=False)
    drapery(p)
    mantle(p)


def leg(p, s):
    knee = Vector((s * 9.6, -14.0, 2.4))
    p.tube("royal_steel", [(s * 5.4, -1.0, 2.6), (s * 7.6, -8.0, 3.8), tuple(knee)], [6.4, 6.2, 5.2], 18)
    p.lathe("royal_steel", tuple(knee), [(0, 5.4), (3.4, 4.4), (5.2, 1.6), (5.0, -2.0), (3.6, -4.6), (0, -5.0)], segs=18)
    with p.at(tuple(knee), (0, 0, s * 0.12)):
        for z in (-3.0, -5.6):
            p.plate("royal_steel", "bronze", z + 1.3, z - 1.6, 5.5, 5.9, 1.25, 0, 0.3, 0.6, 9, 3, 0.5, 0.6)
        for x in (-2.4, 0.0, 2.4):
            p.bolt("gold", (x, -6.6 + 0.06 * x * x, 3.6), (0, -1, 0.3), 0.7)
        p.plate("royal_steel", "gold", 3.6, -11.5, 5.4, 4.6, 1.2, 0, 1.0, 1.6, 9, 6, 0.8, 0.8)
        p.plate("royal_steel", "gold", 5.6, -1.6, 4.6, 6.2, 0.75, 0, 0.8, 1.6, 7, 4, 0.7, 0.8)
        p.slab("royal_steel", [(2, 4.6, 4.6), (-6, 4.6, 4.8), (-12, 4.0, 4.2)], 0.9, 18)
        for z, r in ((-8.6, 5.0), (-11.6, 4.8)):
            p.lathe("bronze", (0, 0, z), [(r - 0.6, -0.8), (r + 0.6, -0.6), (r + 0.6, 0.6), (r - 0.6, 0.8)], segs=20, smooth=False)
        rows = ((4.2, 4.2, -8.4), (0.8, 5.0, -9.4), (-4.0, 5.2, -11.0), (-7.4, 4.8, -12.6), (-9.6, 2.6, -14.0))
        base = -15.2
        p.loft("royal_steel", [[(w * c, y, base + (hi - base) * h) for c, h in ((-1, 0), (-1, 0.6), (-0.6, 1), (0.6, 1), (1, 0.6), (1, 0))] for y, w, hi in rows])
        p.box("black_iron", (0, -2.6, base - 0.3), (11.0, 14.6, 1.4), bevel=0.4)
        for y, w, hi in ((-3.6, 5.5, -10.2), (-7.0, 5.1, -11.8)):
            p.tube("bronze", [(w * c, y, base + (hi - base) * h) for c, h in ((-1, 0.1), (-1, 0.6), (-0.6, 1.05), (0.6, 1.05), (1, 0.6), (1, 0.1))], 0.6, 6)


def cog_emblem(p, shape, middle, wide, high):
    """The cog of the barony, embroidered so that it follows the cloth."""
    u0, v0 = middle
    around = [TAU * k / 48 for k in range(49)]
    for share, thick in ((0.72, 0.32), (0.44, 0.24)):
        p.trace("gold", shape, [(u0 + math.cos(a) * wide * share, v0 + math.sin(a) * high * share) for a in around], thick, lift=0.3)
    for k in range(8):
        a = TAU * k / 8
        c, s = math.cos(a), math.sin(a)
        p.trace("gold", shape, [(u0 + c * wide * 0.76, v0 + s * high * 0.76), (u0 + c * wide, v0 + s * high)], 0.52, lift=0.3)
        p.trace("gold", shape, [(u0 + c * wide * 0.12, v0 + s * high * 0.12), (u0 + c * wide * 0.44, v0 + s * high * 0.44)], 0.2, lift=0.3)


def drapery(p):
    """The cloth of state: over the lap, down between the greaves, with side falls over the thighs."""

    def state(u, v):
        x = (u - 0.5) * (13.0 - 1.4 * v)
        z = lerp([(0, 11.0), (0.12, 8.6), (0.4, 7.8), (0.52, 4.6), (1, -11.6)], v)
        y = lerp([(0, -9.8), (0.12, -11.6), (0.4, -18.6), (0.52, -20.4), (1, -21.0)], v)
        point = 2.6 * (1 - abs(2 * u - 1)) * max(0.0, v - 0.6) ** 2 * 6.25
        return (x, y - 0.4 * math.cos(math.pi * (u - 0.5)), z - point - 0.9 * abs(2 * u - 1) ** 2 * (0.2 < v < 0.5))

    state = drape(state, 5, 1.1, start=0.36, phase=0.3)
    p.sheet("cloth_crimson", state, 36, 34, -0.5, None, "gold", 0.9, held=0.54)
    p.trace("gold", state, [(0.09, 0.14 + 0.8 * k / 24) for k in range(25)], 0.2, lift=0.25)
    p.trace("gold", state, [(0.91, 0.14 + 0.8 * k / 24) for k in range(25)], 0.2, lift=0.25)
    cog_emblem(p, state, (0.5, 0.745), 0.3, 0.115)
    for s in (-1, 1):
        def fall(u, v, s=s):
            return (s * (11.0 + 4.6 * min(1.0, v * 2.2)), -2.0 - 13.0 * u, 10.4 - 1.2 * u - 2.0 * v - 9.0 * max(0.0, v - 0.3) - 1.2 * (1 - abs(2 * u - 1)) * v)

        fall = drape(fall, 6, 1.1, start=0.3, phase=s, centre=(0, -8.0, 4.0))
        p.sheet("cloth_crimson", fall, 40, 14, 0.5 * s, None, "gold", 0.8, held=0.35)


def mantle(p):
    """Royal mantle: a red cape behind the shoulders, an engraved gorget and layered collar plates."""

    def cape(u, v):
        a = 1.25 + (TAU - 2.5) * u
        r = lerp([(0, 6.4), (0.25, 13.6), (0.6, 16.6), (1, 18.6)], v)
        return (math.sin(a) * r, -math.cos(a) * r * 0.52 + 0.8, lerp([(0, 23.0), (0.25, 21.4), (0.6, 13.0), (1, 2.0)], v))

    cape = drape(cape, 13, 1.9, start=0.2, phase=1.1)
    p.sheet("cloth_crimson", cape, 88, 20, 0.5, "cloth_black", "gold", 0.9)
    p.trace("gold", cape, [(0.02 + 0.96 * k / 60, 0.9) for k in range(61)], 0.22, lift=0.3)
    for row, (z, r) in enumerate(((21.8, 8.0), (20.2, 10.0))):
        for k in range(9):
            a = TAU * k / 9
            p.plate("royal_steel" if row == 0 else "royal_steel", "gold", z + 1.6, z - 1.8, r - 2.0, r + 1.0, 0.36, a, 0.4, 0.9, 6, 4, 0.5, 0.6, 0.9)
    p.lathe("gold", (0, 0.4, 0), [(4.4, 20.8), (6.0, 21.2), (5.8, 23.6), (4.9, 24.6), (4.2, 24.4)], segs=28, smooth=False)


def visage(a, z, out=0.0):
    """Two flat halves meeting in a keel, narrowing to the chin; round behind."""
    r = min(3.95 / math.cos(abs(a) - 0.62), 4.55) if abs(a) < 1.7 else 4.55
    r *= lerp([(-1.6, 0.74), (0.6, 0.86), (3.4, 0.98), (6.0, 1.03), (9.0, 1.0), (11.5, 0.93)], z)
    return (math.sin(a) * (r + out), -math.cos(a) * (r + out) - 0.35, z)


def head(p):
    """The iron face of the king under the spiked crown; the origin is the neck."""
    p.tube("black_iron", [(0, 0.4, -2.4), (0, 0, 2.2)], [2.4, 2.2], 18)
    for z in (-1.6, -0.7, 0.2):
        p.torus_ring("bronze", (0, 0.2, z), 2.45, 0.28, segs=28)
    for s in (-1, 1):
        p.piston((s * 2.6, -0.6, -2.6), (s * 2.3, -0.4, 1.6), 0.42)
        p.hose("black_iron", [(s * 1.6, 2.6, -2.4), (s * 2.6, 3.2, 0.4), (s * 2.0, 3.0, 3.0)], 0.42, 3)
    radius = 4.2
    p.slab("eye_dark", [(-1.0, 2.3, 2.4, -0.3), (1.0, 3.1, 3.2, -0.2), (4.0, 3.7, 3.6), (6.6, 3.7, 3.5), (9.4, 3.9, 4.0), (11.6, 3.7, 3.9)], 0.8, 28)
    p.cutout("royal_steel", visage, radius, [(-0.62, 7.75), (0, 7.2), (0.62, 7.75), (1.35, 8.1), (1.45, 9.6), (-1.45, 9.6), (-1.35, 8.1)], 0.55, step=0.35)
    p.halves("royal_steel", visage, radius, [(0.13, 7.15), (0.66, 7.62), (1.28, 7.95), (1.32, 7.45), (0.98, 7.18), (0.66, 7.05), (0.36, 6.62), (0.24, 6.5)], 0.95, step=0.3, bevel=0.2)
    p.cutout("royal_steel", visage, radius, [(-0.20, 7.4), (0.20, 7.4), (0.27, 6.4), (0.40, 5.5), (0.30, 2.0), (0.24, -0.6), (0.14, -1.3), (-0.14, -1.3), (-0.24, -0.6), (-0.30, 2.0), (-0.40, 5.5), (-0.27, 6.4)], 0.62, step=0.3, bevel=0.2)
    p.cutout("royal_steel", visage, radius, [(-0.075, 6.9), (0.075, 6.9), (0.11, 0.2), (0.05, -0.9), (-0.05, -0.9), (-0.11, 0.2)], 0.3, lift=0.6, step=0.3, bevel=0.14)
    p.halves("gold", visage, radius, [(0.30, 5.35), (0.38, 5.35), (0.30, 1.9), (0.24, 1.9)], 0.18, lift=0.55, step=0.4, bevel=0.06)
    p.halves("royal_steel", visage, radius, [(0.62, 5.45), (1.16, 6.35), (1.24, 7.2), (1.62, 7.6), (1.66, 3.2), (1.34, 0.4), (0.92, -1.3), (0.66, -0.7), (0.70, 3.9), (0.52, 4.5)], 0.85, trim="gold", rim=0.36, step=0.35)
    p.halves("royal_steel", visage, radius, [(1.76, 8.6), (3.10, 8.6), (3.10, 1.4), (1.76, 2.2)], 0.35, trim="bronze", rim=0.34)
    for s in (-1, 1):
        p.cutout("eye_dark", visage, radius, [(s * 0.26, 5.7), (s * 1.16, 6.2), (s * 1.24, 7.3), (s * 0.6, 7.1), (s * 0.24, 6.6)], 0.1, lift=0.0)
        p.cutout("amber", visage, radius, [(s * 0.42, 6.12), (s * 0.62, 5.95), (s * 0.92, 6.28), (s * 1.0, 6.75), (s * 0.68, 6.68)], 0.2, lift=0.1, step=0.2, bevel=0.1)
        for k in range(4):
            z0, z1 = 4.2 - 0.12 * k, 0.1 + 0.4 * k
            a = 0.43 + 0.065 * k
            p.cutout("black_iron", visage, radius, [(s * a, z0), (s * (a + 0.035), z0), (s * (a + 0.03), z1), (s * (a - 0.005), z1)], 0.3, step=0.5, bevel=0.05)
        for a, z in ((1.45, 6.6), (1.48, 4.0), (1.20, 1.0)):
            p.bolt("gold", visage(s * a, z, 0.85), (math.sin(s * a), -math.cos(a), 0), 0.34)
        p.cyl("bronze", (s * 4.6, 0.5, 5.6), 1.6, 1.6, 0.9, segs=28, rot=(0, math.pi / 2, 0))
        p.torus_ring("gold", (s * 5.05, 0.5, 5.6), 1.35, 0.25, segs=32, rot=(0, math.pi / 2, 0))
        p.cyl("royal_steel", (s * 5.1, 0.5, 5.6), 1.0, 0.7, 0.7, segs=24, rot=(0, math.pi / 2 * s, 0))
        p.bolt("gold", (s * 5.4, 0.5, 5.6), (s, 0, 0), 0.6)
    crown(p)


def crown_shape(a, z, out=0.0):
    r = lerp([(8.6, 4.75), (12.0, 5.25), (15.0, 5.95), (20.0, 6.9)], z) + out
    return (math.sin(a) * r, -math.cos(a) * r * 1.04, z)


def crown(p):
    """A broad moulded band and seven tall tines; the front one stands behind a gem in a gilded rosette."""
    radius = 5.0
    p.lathe("royal_steel", (0, 0, 0), [(4.6, 11.2), (4.3, 12.4), (3.0, 13.5), (1.4, 14.0), (0, 14.1)], segs=36)
    for k in range(6):
        with p.at((0, 0, 0), (0, 0, TAU * k / 6)):
            p.tube("bronze", [(0, -4.55, 11.6), (0, -3.6, 13.1), (0, -1.6, 14.1), (0, 0, 14.25)], 0.2, 8)
    p.lathe("gold", (0, 0, 0), [(4.4, 8.5), (5.0, 8.4), (5.5, 8.6), (5.55, 9.0), (5.2, 9.25), (5.05, 9.4), (5.1, 10.9), (5.3, 11.1), (5.75, 11.3), (5.8, 11.7), (5.4, 11.95), (4.6, 11.9)], segs=48, smooth=False)
    count = 9
    for k in range(count):
        a = TAU * k / count
        half = math.pi / count
        tall = 7.6 if k == 0 else 6.4 if k in (1, count - 1) else 5.6 if k % 2 == 0 else 6.0
        base = [(a - half, 11.6), (a + half, 11.6), (a + half, 12.0), (a + half * 0.62, 12.35), (a + half * 0.34, 13.3)]
        tip = [(a + half * 0.2, 11.6 + tall * 0.82), (a + half * 0.28, 11.6 + tall * 0.86), (a, 11.6 + tall), (a - half * 0.28, 11.6 + tall * 0.86), (a - half * 0.2, 11.6 + tall * 0.82)]
        outline = base + tip + [(a - half * 0.34, 13.3), (a - half * 0.62, 12.35), (a - half, 12.0)]
        p.cutout("gold", crown_shape, radius, outline, 0.55, lift=-0.1, step=0.4, bevel=0.2)
        p.cutout("gold", lambda b, z, out=0.0: crown_shape(b, z, -0.35 - out), radius, outline, 0.05, step=0.6, bevel=0.05)
        p.cutout("bronze", crown_shape, radius, [(a - half * 0.12, 12.6), (a + half * 0.12, 12.6), (a + half * 0.07, 11.4 + tall * 0.78), (a - half * 0.07, 11.4 + tall * 0.78)], 0.14, lift=0.42, step=0.5, bevel=0.06)
        with p.at((0, 0, 0), (0, 0, a + half)):
            p.lathe("gold", (0, -5.35, 10.15), [(0, 0.55), (0.5, 0.2), (0.5, -0.2), (0, -0.55)], segs=12)
        for side in (-0.55, 0.55):
            p.bolt("bronze", crown_shape(a + half * side, 10.15, 0.0), (math.sin(a + half * side), -math.cos(a + half * side), 0), 0.42)
    with p.at((0, -5.55, 10.6), (math.pi / 2, 0, 0)):
        p.lathe("gold", (0, 0, 0), [(0, -0.4), (1.75, -0.4), (1.85, 0.1), (1.6, 0.45), (1.3, 0.3), (1.15, 0.55), (0.95, 0.4)], segs=36, smooth=False)
        p.lathe("amber", (0, 0, 0.3), [(0.95, 0), (0.8, 0.4), (0.45, 0.65), (0, 0.72)], segs=24)
        for k in range(8):
            q = Vector((math.cos(TAU * k / 8) * 1.7, math.sin(TAU * k / 8) * 1.7, 0.35))
            p.bolt("bronze", q, (0, 0, 1), 0.36)
    p.loft("gold", [[(-w, -5.35 - d * 0.3, z), (0, -5.35 - d, z), (w, -5.35 - d * 0.3, z), (0, -4.6, z)] for z, w, d in ((9.2, 0.95, 0.6), (8.4, 0.8, 0.85), (7.4, 0.42, 0.7), (6.5, 0.04, 0.2))], smooth=False)


def arm(p, s):
    """Massive arm that rests on the throne; the origin is the shoulder."""
    with p.side(s):
        e, w = Vector((8.6, -0.6, -8.8)), Vector((6.0, -7.4, -4.8))
        p.tube("royal_steel", [(0, 0, 1.0), (4.0, -0.8, -4.0), tuple(e), tuple(w)], [5.6, 6.0, 5.6, 4.8], 20)
        for t, r in ((0.15, 6.8), (0.45, 7.0), (0.75, 6.6)):
            with p.along((0, 0, 0), tuple(e)):
                p.lathe("bronze" if t == 0.45 else "royal_steel", (0, 0, e.length * t), [(r - 1.2, -2.0), (r - 0.2, -1.8), (r + 0.4, 1.4), (r - 0.4, 2.0), (r - 1.4, 2.0)], segs=24, smooth=False)
        with p.along(tuple(e), tuple(w)):
            n = (w - e).length
            p.lathe("royal_steel", (0, 0, 0), [(0, -5.4), (4.2, -4.6), (6.0, -1.4), (6.8, 2.6), (7.2, n * 0.7), (6.0, n + 0.6), (0, n + 0.6)], segs=24)
            for z, r in ((-1.0, 6.2), (3.6, 7.0), (n * 0.86, 7.0)):
                p.lathe("bronze", (0, 0, z), [(r - 0.5, -0.9), (r + 0.7, -0.7), (r + 0.7, 0.7), (r - 0.5, 0.9)], segs=24, smooth=False)
                p.rivets("gold", z, r + 0.7, 16, 0.6)
            for k in range(5):
                p.plate("royal_steel", "bronze", 0.4, 2.8, 7.0, 7.2, 0.46, TAU * k / 5, 0.1, 0.0, 4, 3, 0.4, 0.4)
        for k, (z, r) in enumerate(((2.6, 8.6), (-0.6, 8.8), (-3.8, 8.4))):
            def shell(u, v, z=z, r=r):
                a = -0.5 + (math.pi + 1.0) * u
                b = 1.35 - 1.2 * v
                return (-1.6 + math.sin(a) * math.cos(b) * r, -math.cos(a) * math.cos(b) * r, z - 3.0 + math.sin(b) * r * 0.86)

            p.sheet("royal_steel" if k == 0 else "royal_steel", shell, 18, 7, -0.8, None, "gold", 0.95)
            for t in (0.2, 0.4, 0.6, 0.8):
                q = Vector(shell(t, 0.88))
                p.bolt("gold", tuple(q), (q.x + 1.6, q.y, 0.4), 0.8)
            if k == 0:
                for t in (0.24, 0.5, 0.76):
                    p.filigree(shell, t, 0.6, 5.6, centre=(-1.6, 0), lift=1.5)

        def sleeve(u, v):
            return (2.0 + 5.4 * u + 0.4 * math.sin(v * 7), 5.2 + 1.4 * v, 2.0 - 16.0 * v - 1.4 * math.sin(u * 3.1) * v)

        sleeve = drape(sleeve, 4, 1.0, start=0.1, phase=0.7, centre=(4.6, 0.0, -6.0))
        p.sheet("cloth_crimson", sleeve, 24, 14, 0.45, None, "gold", 0.7)
        gauntlet(p, w)


def gauntlet(p, w):
    """The hand lies on the arm rest, fingers bent over its edge."""
    with p.at((w.x, w.y - 0.6, w.z + 0.9), scale=1.14):
        p.loft("royal_steel", [[(-5.4, y, z0), (5.4, y, z0), (5.0, y, z1 - 1.2), (3.2, y, z1), (-3.2, y, z1), (-5.0, y, z1 - 1.2)] for y, z0, z1 in ((1.0, -3.4, 4.2), (-3.4, -3.6, 4.4), (-6.8, -3.8, 3.4))], smooth=False)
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
                p.beam("royal_steel", tuple(q + d * 0.2), tuple(n), wide, wide)
                p.axle("bronze", tuple(q), 1.1, 2.4)
                up = Vector((0, d.z, -d.y))
                p.beam("black_iron", tuple(q + d * 0.9 + up * wide * 0.5), tuple(n - d * 0.5 + up * wide * 0.5), wide * 0.7, 0.4)
                q = n
        q = Vector((-5.4, -1.6, -0.4))
        for d, long, wide in ((Vector((-0.35, -0.9, -0.1)).normalized(), 4.6, 2.7), (Vector((0.1, -0.86, -0.5)).normalized(), 3.8, 2.4)):
            p.beam("royal_steel", tuple(q), tuple(q + d * long), wide, wide)
            q = q + d * long


# Spider legs: a short thigh that climbs away from the hull and a long armoured shin.

def thigh(p):
    p.axle("black_iron", (0, 0, 0), 3.2, 7.0)
    p.slab("black_iron", [(0, 2.2, 2.6), (-6, 2.4, 3.0), (-THIGH + 1, 1.9, 2.2)], 0.6, 14, False)
    p.piston((0, -3.4, -2.0), (0, -3.2, -THIGH + 1.0), 1.9, share=0.62)
    for s in (-1, 1):
        p.piston((s * 2.8, 1.2, -1.5), (s * 2.6, 1.0, -THIGH + 1.0), 1.1, share=0.5)
        patch(p, "royal_steel", [(s * 3.2, 2.8, -3), (s * 3.2, -2.0, -3), (s * 3.0, -2.0, -14), (s * 3.0, 2.8, -15)][:: s], 0.7, "bronze", 0.5)
    p.box("royal_steel", (0, 3.4, -9.0), (5.4, 1.6, 12.0), bevel=0.4)
    p.box("ivory_plate", (0, 4.3, -9.0), (3.8, 0.6, 9.0), bevel=0.2)
    for s in (-1, 1):
        p.cyl("royal_steel", (s * 3.8, 0, 0), 4.0, 4.0, 1.0, segs=28, rot=(0, math.pi / 2, 0))
        p.gear("gold", (s * 4.5, 0, 0), 3.4, 12, 0.7, (0, 0, math.pi / 2), 6)
    for z in (-5.4, -9.0, -12.6):
        for dx in (-2.1, 2.1):
            p.bolt("gold", (dx, 4.4, z), (0, 1, 0), 0.55)
    p.hose("copper_red", [(2.0, -1.8, -1.0), (3.6, -3.6, -7.0), (2.0, -2.6, -15.0)], 0.4, 4)


def knee_shell(p):
    """Engraved dome over the knee with the banner of the barony below it."""

    def dome(u, v):
        a = (u - 0.5) * 3.5
        b = 1.5 - 1.75 * v
        r = 7.0
        return (math.sin(a) * math.cos(b) * r, -math.cos(a) * math.cos(b) * r - 0.6, math.sin(b) * r * 0.94)

    p.sheet("royal_steel", dome, 22, 12, -0.8, None, "gold", 1.0)
    for u in (0.24, 0.5, 0.76):
        p.filigree(dome, u, 0.6, 6.4, lift=1.5)
    for s in (-1, 1):
        p.cyl("black_iron", (s * 6.2, -0.4, 0), 3.0, 3.0, 1.4, segs=24, rot=(0, math.pi / 2, 0))
        p.torus_ring("gold", (s * 7.0, -0.4, 0), 2.6, 0.45, segs=24, tube_segs=6, rot=(0, math.pi / 2, 0))
        p.lathe("amber", (s * 7.0, -0.4, 0), [(0, 1.0), (1.0, 0), (0, -1.0)], segs=12)

    def banner(u, v):
        return ((u - 0.5) * (6.4 - 0.8 * v), -7.8 - 0.8 * math.sin(math.pi * v), -1.4 - 14.0 * v - 2.0 * (1 - abs(2 * u - 1)) * v ** 3)

    banner = drape(banner, 3, 0.7, start=0.05, phase=1.5)
    p.sheet("cloth_crimson", banner, 20, 14, -0.4, None, "gold", 0.6)
    cog_emblem(p, banner, (0.5, 0.5), 0.3, 0.13)


def shin(p):
    knee_shell(p)
    p.axle("black_iron", (0, 0, 0), 3.4, 7.6)
    p.slab("black_iron", [(1.5, 2.2, 2.4), (-8, 2.3, 2.6), (-SHIN + 3, 1.6, 1.6), (-SHIN, 1.5, 1.5)], 0.6, 14, False)
    outer = [(4.0, -1.8, 2.9), (0.6, -5.4, 3.7), (-6.4, -5.8, 3.8), (-13.0, -4.6, 3.2), (-20.6, -3.0, 2.5)]
    for k, mat in enumerate(("royal_steel", "royal_steel", "bronze", "royal_steel")):
        (z0, y0, w0), (z1, y1, w1) = outer[k], outer[k + 1]
        lap = 0.9
        p.loft(mat, [[(-w0 - 0.3, y0 + 2.6, z0), (-w0 * 0.75, y0 - 0.3, z0 + 0.3), (w0 * 0.75, y0 - 0.3, z0 + 0.3), (w0 + 0.3, y0 + 2.6, z0)], [(-w1 - 0.5, y1 + 2.4, z1 - lap), (-w1 * 0.8, y1 - 0.7, z1 - lap), (w1 * 0.8, y1 - 0.7, z1 - lap), (w1 + 0.5, y1 + 2.4, z1 - lap)]], smooth=False)
        for s in (-1, 1):
            p.box("gold", (s * w1 * 0.6, y1 - 0.8, z1 + 0.6), (0.7, 0.6, 0.7), bevel=0.2)
    for s in (-1, 1):
        patch(p, "royal_steel", [(s * 3.9, -3.4, -1.0), (s * 3.9, 1.2, -0.6), (s * 3.5, 0.6, -10.4), (s * 3.7, -3.6, -9.0)][:: -s], 0.6, "bronze", 0.45)
    for k, (z, w) in enumerate(((-3.4, 2.4), (-9.8, 2.3), (-16.8, 1.8))):
        y = (-6.6, -6.3, -4.9)[k]
        p.box("royal_steel", (0, y, z), (w * 1.7, 0.6, 3.8), rot=((-0.06, 0.18, 0.2)[k], 0, 0), bevel=0.15)
        for dx in (-w * 0.6, w * 0.6):
            p.bolt("gold", (dx, y - 0.35, z + 1.3), (0, -1, 0), 0.5)
    for s in (-1, 1):
        p.hose("copper_red", [(s * 2.2, 2.4, 0.0), (s * 3.2, 4.0, -7.0), (s * 2.4, 3.0, -15.0), (s * 1.2, 1.8, -SHIN + 2.6)], 0.42, 5)
    p.piston((0, 3.0, -7.0), (0, 2.6, -SHIN + 4.6), 1.6, share=0.6)
    p.axle("black_iron", (0, 2.4, -SHIN + 4.4), 1.9, 3.4)
    p.axle("black_iron", (0, 3.0, -6.6), 1.9, 3.8)
    p.lathe("royal_steel", (0, 0, 0), [(1.4, -SHIN + 3.4), (2.2, -SHIN + 2.8), (2.2, -SHIN + 0.6), (1.4, -SHIN)], segs=12, smooth=False)


def foot(p):
    p.lathe("bronze", (0, 0, 0), [(0, 1.4), (2.6, 1.3), (4.2, 0.9), (4.4, -0.4), (3.6, -0.8), (0, -0.8)], segs=22, smooth=False)
    p.rivets("gold", 0.2, 4.3, 10, 0.6)
    p.lathe("black_iron", (0, 0, 0), [(3.4, -0.5), (4.0, -1.0), (4.0, -ANKLE + 0.3), (0, -ANKLE + 0.3)], segs=16, smooth=False)
    for k in range(6):
        with p.at((0, 0, 0), (0, 0, TAU * k / 6)):
            rings = [[(-w, y, -ANKLE), (w, y, -ANKLE), (w * 0.86, y, t), (-w * 0.86, y, t)] for y, w, t in ((-3.4, 1.7, -0.6), (-5.6, 1.8, -0.7), (-7.8, 1.9, -1.9), (-8.6, 1.6, -2.6))]
            p.loft("royal_steel", rings, smooth=False)
            p.box("bronze", (0, -5.0, -0.7), (3.4, 0.7, 0.6), bevel=0.1)
            p.box("royal_steel", (0, -6.9, -1.05), (2.2, 1.8, 0.5), rot=(0.5, 0, 0), bevel=0.1)
            p.box("bronze", (0, -6.2, -ANKLE + 0.35), (4.1, 5.4, 0.7), bevel=0.12)


if __name__ == "__main__":
    build({"baron_throne": throne, "baron_body": body, "baron_head": head, "baron_arm_left": lambda p: arm(p, 1), "baron_arm_right": lambda p: arm(p, -1), "baron_leg_thigh": thigh, "baron_leg_shin": shin,
           "baron_leg_foot": foot})
