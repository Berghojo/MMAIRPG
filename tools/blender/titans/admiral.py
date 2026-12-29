"""The sky admiral on their hovering command barge, after docs/concept/titan_admiral.png and bosse_uebersicht.png."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from titan_kit import TAU, Vector, build, lerp  # noqa: E402
from titan_settle import hang  # noqa: E402
import titan_faces  # noqa: E402
import heads  # noqa: E402

DECK = 21.0
CORNER = 9.0


def octagon(r, z, cut=CORNER):
    c = r - cut
    return [(c, -r, z), (r, -c, z), (r, c, z), (c, r, z), (-c, r, z), (-r, c, z), (-r, -c, z), (-c, -r, z)]


def barge(p):
    """The hover platform: riveted octagonal deck with the compass star, girdle, clamps and the keel with its core."""
    p.loft("royal_steel", [octagon(r, z) for r, z in ((DECK - 2.6, -6.4), (DECK - 0.4, -4.4), (DECK, -2.2), (DECK - 0.6, -0.6))], smooth=False)
    p.loft("cloth_navy", [octagon(r, z) for r, z in ((DECK - 0.8, -0.6), (DECK - 0.8, 0.2))], smooth=False)
    for r, z, w in ((DECK - 0.2, -0.1, 0.8), (DECK - 0.2, -4.3, 0.7), (DECK - 4.4, 0.35, 0.32), (DECK - 2.4, -6.4, 0.7)):
        line = octagon(r, z)
        for q0, q1 in zip(line, line[1:] + line[:1]):
            p.beam("gold", q0, q1, w * 1.5, w)
            for k in range(1, 8):
                q = Vector(q0) + (Vector(q1) - Vector(q0)) * k / 8
                if w > 0.6:
                    p.bolt("bronze", tuple(q + Vector((q.x, q.y, 0)).normalized() * w * 0.75), (q.x, q.y, 0), 0.5)
    for r, w in ((10.4, 0.4), (9.2, 0.2), (12.6, 0.24)):
        p.torus_ring("gold", (0, 0, 0.35), r, w, segs=64, tube_segs=6)
    p.compass((0, 0, 0.3), 18.0, 0.5, (-math.pi / 2, 0, 0))
    for k in range(8):
        a = TAU * k / 8
        c, s = math.cos(a), math.sin(a)
        p.beam("gold", (c * 12.6, s * 12.6, 0.3), (c * 16.6, s * 16.6, 0.3), 0.34, 0.3)
        with p.at((math.cos(a + 0.39) * 14.4, math.sin(a + 0.39) * 14.4, 0.32), (0, 0, a + 0.39 + math.pi / 2)):
            for s in (-1, 1):
                p.curve("gold", [(0, 0, 0), (s * 1.6, 0.6, 0), (s * 2.6, -0.4, 0), (s * 1.8, -1.2, 0)], [0.2, 0.24, 0.18, 0.06], 6)
    for turn in range(4):
        with p.at((0, 0, 0), (0, 0, TAU * turn / 4)):
            for s in (-1, 1):
                p.box("bronze", (s * 7.4, -DECK - 0.3, -2.2), (2.4, 1.8, 5.4), bevel=0.4)
                p.torus_ring("gold", (s * 7.4, -DECK - 1.6, -4.6), 1.5, 0.36, segs=18, tube_segs=6, rot=(math.pi / 2, 0, 0))
                p.bolt("gold", (s * 7.4, -DECK - 1.2, -1.0), (0, -1, 0), 1.0)
            p.box("royal_steel", (0, -DECK, -2.3), (10.0, 1.2, 3.0), bevel=0.3)
            for x in (-3.2, 0, 3.2):
                p.box("azure", (x, -DECK - 0.55, -2.3), (1.6, 0.3, 1.2), bevel=0.1)
        d = TAU * (turn + 0.5) / 4
        c, s = math.cos(d), math.sin(d)
        p.beam("royal_steel", (c * 14.0, s * 14.0, -3.6), (c * 27.0, s * 27.0, -3.6), 5.4, 3.4)
        for z in (-1.8, -5.4):
            p.beam("gold", (c * 20.0, s * 20.0, z), (c * 27.0, s * 27.0, z), 6.2, 0.5)
        p.beam("bronze", (c * 8.0, s * 8.0, -9.6), (c * 22.0, s * 22.0, -6.2), 2.2, 1.8)
    p.lathe("royal_steel", (0, 0, 0), [(DECK - 3.4, -6.2), (15.0, -8.8), (10.0, -10.6), (9.0, -13.4), (6.0, -15.0), (0, -15.0)], segs=40, smooth=False)
    for r, z in ((15.0, -8.9), (9.8, -11.0), (6.2, -15.0)):
        p.torus_ring("gold", (0, 0, z), r, 0.6, segs=44, tube_segs=6)
    p.lathe("azure", (0, 0, 0), [(4.6, -14.8), (3.6, -16.6), (0, -17.4)], segs=24)
    for k in range(16):
        a = TAU * k / 16
        p.beam("bronze", (math.cos(a) * 15.4, math.sin(a) * 15.4, -8.4), (math.cos(a) * 9.8, math.sin(a) * 9.8, -11.6), 0.8, 0.8)


def engine(p):
    """A levitation pod: turned brass drum with a ribbed dome, ball finial and the blue thruster below; turns around its own axis."""
    p.lathe("gold", (0, 0, 0), [(8.0, -1.8), (9.6, -1.4), (10.2, -0.4), (10.2, 0.6), (9.4, 1.4), (7.8, 1.8)], segs=48, smooth=False)
    p.lathe("royal_steel", (0, 0, 0), [(8.8, 1.2), (8.2, 3.0), (6.2, 5.0), (3.4, 6.2), (2.0, 6.4)], segs=40)
    p.lathe("gold", (0, 0, 0), [(3.4, 5.8), (3.6, 6.8), (2.0, 7.6), (1.4, 8.6), (2.4, 9.4), (2.7, 10.8), (2.0, 12.2), (0, 13.0)], segs=28)
    p.lathe("royal_steel", (0, 0, 0), [(8.8, -1.4), (8.0, -3.4), (6.2, -5.4), (4.6, -6.6)], segs=40)
    for r, z, w in ((8.2, 3.0, 0.4), (8.0, -3.4, 0.45), (4.8, -6.6, 0.7)):
        p.torus_ring("gold", (0, 0, z), r, w, segs=44, tube_segs=6)
    for k in range(12):
        a = TAU * k / 12
        c, s = math.cos(a), math.sin(a)
        p.tube("gold", [(c * r, s * r, z) for r, z in ((8.9, 1.4), (8.3, 3.0), (6.3, 5.0), (3.4, 6.3))], 0.34, 6)
        p.tube("bronze", [(c * r, s * r, z) for r, z in ((8.9, -1.4), (8.1, -3.4), (6.3, -5.4), (4.8, -6.6))], 0.4, 6)
        p.bolt("bronze", (c * 10.2, s * 10.2, 0.1), (c, s, 0), 0.9)
        if k % 3 == 0:
            with p.at((c * 7.3, s * 7.3, -4.5), (0, 0, a + math.pi / 2)):
                p.box("azure", (0, 0, 0), (2.4, 1.0, 1.0), bevel=0.2)
    p.lathe("azure", (0, 0, 0), [(4.2, -6.4), (4.0, -7.6), (2.7, -10.0), (1.2, -13.0), (0, -15.4)], segs=24)


def outrigger(p):
    """Bearing block between platform and pod, towards +X."""
    for y in (-2.6, 2.6):
        p.box("gold", (-10.4, y, 0.6), (4.4, 1.2, 5.4), bevel=0.4)
        p.cyl("bronze", (-10.4, y, 2.2), 1.5, 1.5, 1.8, segs=20, rot=(math.pi / 2, 0, 0))
    p.cyl("azure", (-10.4, 0, -0.6), 1.2, 1.2, 3.0, segs=16)
    p.box("royal_steel", (-10.4, 0, -1.6), (4.0, 4.2, 2.6), bevel=0.4)
    for s in (-1, 1):
        p.hose("copper_red", [(-13.0, s * 3.4, 1.0), (-10.4, s * 4.4, 3.4), (-8.4, s * 3.0, 0.8)], 0.42, 3)


# The figure: 62 m from the soles to the hat, authored with the soles at z = 0.

def body(p):
    """Legs in black boots, segmented coat, kilt and chest; the origin is the deck between the boots."""
    for s in (-1, 1):
        x = s * 7.0
        with p.at((x, 0, 0), (0, 0, s * 0.42)):
            p.loft("leather_black", [[(w * c, y, lo + (hi - lo) * h) for c, h in ((-1, 0), (-1, 0.55), (-0.62, 1), (0.62, 1), (1, 0.55), (1, 0))] for y, w, lo, hi in ((4.0, 2.4, 0.9, 4.0), (1.0, 2.9, 0.9, 5.4), (-2.6, 2.9, 0.9, 4.6), (-6.0, 3.1, 0.9, 3.4), (-8.4, 2.6, 0.9, 2.8), (-9.6, 1.2, 0.9, 2.0))])
            p.box("leather_brown", (0, -2.6, 0.5), (6.2, 13.6, 1.0), bevel=0.35)
            p.slab("leather_black", [(3.0, 3.0, 3.2), (6, 3.3, 3.5), (12, 4.0, 4.2), (17, 4.2, 4.3), (18.4, 3.6, 3.8)], 0.85, 18)
            p.plate("leather_black", "bronze", 16.4, 5.4, 4.8, 3.9, 1.0, 0, 0.5, 1.8, 8, 5, 0.7, 0.7)
            for z, r in ((6.2, 3.6), (15.6, 4.6)):
                p.lathe("bronze", (0, 0, z), [(r - 0.4, -0.6), (r + 0.6, -0.5), (r + 0.6, 0.5), (r - 0.4, 0.6)], segs=20, smooth=False)
            p.loft("gold", [[(0, -5.6, 22.8), (3.4, -4.4, 19.2), (0, -5.6, 14.6), (-3.4, -4.4, 19.2)], [(0, -6.6, 20.2), (1.0, -6.9, 19.2), (0, -6.8, 18.2), (-1.0, -6.9, 19.2)]], smooth=False)
            p.lathe("bronze", (0, 0, 19.0), [(4.2, -1.8), (4.9, -1.4), (4.9, 1.4), (4.2, 1.8)], segs=20, smooth=False)
        with p.at((x, 0, 0)):
            p.slab("cloth_black", [(18.0, 4.2, 4.2), (20.5, 5.2, 5.2), (26, 5.8, 6.4), (31, 5.6, 6.6)], 0.85, 18)
    kilt(p)
    torso(p)
    coat(p)


def kilt(p):
    for row, (z, drop, r0, r1) in enumerate(((37.0, 9.0, 10.0, 12.4), (32.6, 9.6, 11.0, 13.6))):
        for k in range(12):
            a = TAU * (k + 0.5 * row) / 12
            p.plate("cloth_navy", "bronze", z, z - drop, r0, r1, 0.29, a, 0.3, 0.8, 4, 3, 0.6, 0.7, 0.8)
            for t in (0.3, 0.55, 0.8):
                r = r0 + (r1 - r0) * t + 1.05
                p.tube("bronze", [(math.sin(a + d) * r, -math.cos(a + d) * r * 0.8, z - drop * t) for d in (-0.24, -0.12, 0.0, 0.12, 0.24)], 0.16, 5)
            r = r1 + 0.9
            p.bolt("gold", (math.sin(a) * r, -math.cos(a) * r * 0.8, z - drop * 0.93), (math.sin(a), -math.cos(a), 0), 0.9)
    for s in (-1, 1):
        p.sheet("cloth_navy", lambda u, v, s=s: (s * (1.4 + 4.4 * u + 2.0 * v), -8.6 - 3.4 * v - 0.6 * math.sin(math.pi * u), 38 - 19.0 * v - 1.6 * (1 - u) * v), 8, 10, -0.6 * s, None, "gold", 1.0)
    p.sheet("leather_brown", lambda u, v: ((u - 0.5) * 3.4, -9.8 - 3.6 * v, 38.0 - 11.5 * v), 3, 6, -0.6, None, "gold", 0.8)
    p.box("gold", (0, -13.6, 27.2), (3.6, 1.0, 3.4), rot=(0.3, 0, 0), bevel=0.4)


def torso(p):
    p.slab("cloth_navy", [(34, 9.0, 7.4), (39, 9.4, 7.8), (44, 10.4, 8.8), (49, 11.2, 9.2), (53.5, 9.6, 7.6), (57, 4.6, 4.4)], 0.86, 28)
    p.lathe("leather_brown", (0, 0, 0), [(9.0, 36.4), (10.4, 36.6), (10.5, 39.8), (9.2, 40.0)], segs=30)
    with p.at((0, -8.6, 38.2)):
        p.box("gold", (0, 0, 0), (5.6, 1.6, 4.8), bevel=0.4)
        p.box("leather_brown", (0, -0.6, 0), (3.2, 0.9, 2.6), bevel=0.2)
        p.box("gold", (0.4, -1.1, 0), (3.6, 0.5, 0.6))
    for k, z in enumerate((42.4, 45.6, 48.8)):
        w = 7.0 + 0.6 * k
        for s in (-1, 1):
            p.sheet("cloth_navy", lambda u, v, s=s, z=z, w=w: (s * w * u, -9.0 - 0.25 * k - 1.0 * math.cos(u * 1.35), z + 2.6 - 3.6 * v + 1.2 * u), 6, 3, -0.6 * s, None, "bronze", 0.55)
    for s in (-1, 1):
        for z in (41.2, 44.4, 47.6):
            p.tube("gold", [(s * x, -9.7 - 1.0 * math.cos(x * 0.2), z + 0.12 * x) for x in (0.6, 2.4, 4.2, 6.0, 7.4)], 0.22, 5)
        for x, z in ((4.8, 43.4), (5.4, 46.8), (6.0, 50.0)):
            p.curve("gold", [(s * (x - 1.6), -10.7, z), (s * (x - 0.6), -10.8, z + 0.9), (s * (x + 0.8), -10.4, z + 0.5), (s * (x + 0.4), -10.5, z - 0.4), (s * (x - 0.3), -10.7, z)], 0.2, 5)
        for x in (3.6, 5.4, 7.2):
            p.box("bronze", (s * x, -9.0 + 0.12 * x, 38.2), (0.5, 1.2, 3.6), rot=(0, 0, s * 0.35), bevel=0.1)
        p.box("leather_brown", (s * 8.2, -5.6, 34.6), (3.4, 2.4, 4.4), rot=(0.1, 0, s * 0.8), bevel=0.4)
        p.box("gold", (s * 9.2, -6.6, 35.0), (1.0, 0.5, 1.2), rot=(0.1, 0, s * 0.8), bevel=0.1)
        for z in (42, 45, 48, 51):
            p.lathe("gold", (s * 2.6, -10.6 - (z - 42) * 0.02, z), [(0, 0.6), (0.6, 0.3), (0.6, -0.3), (0, -0.6)], segs=8)


def coat(p):
    """Open captain's coat: stiff lapels, long tails with anchors, plum lining."""

    def cape(u, v):
        a = 1.02 + (TAU - 2.04) * u
        side = abs(math.sin(a)) ** 1.4
        r = lerp([(0, 8.8), (0.18, 12.4), (0.45, 14.4), (0.75, 21.5), (1, 31.0)], v)
        z = 55.5 - (49.0 - 7.0 * side) * v + 1.8 * math.sin(a * 6) * v ** 3
        return (math.sin(a) * r * (0.92 + 0.08 * side), -math.cos(a) * r * (0.72 + 0.12 * v) + 1.0, z)

    cape = hang(cape, 3.8, held=0.1, held_edges=0.3)
    p.sheet("cloth_navy", cape, 88, 30, 0.25, "cloth_navy", "gold", 1.2)
    for v, w in ((0.83, 0.34), (0.86, 0.18)):
        p.trace("gold", cape, [(0.01 + 0.98 * k / 60, v) for k in range(61)], w)
    for k in range(17):
        u = 0.04 + 0.92 * k / 16
        for d in (-1, 1):
            p.trace("gold", cape, [(u, 0.93), (u + d * 0.012, 0.905), (u + d * 0.02, 0.925), (u + d * 0.012, 0.945), (u + d * 0.006, 0.93)], 0.2)
    for k in range(8):
        p.ornament(cape, 0.12 + 0.76 * k / 7, 0.5, 6.0)
        p.ornament(cape, 0.12 + 0.76 * k / 7, 0.28, 4.0)
    for u, size in ((0.5, 13.0), (0.2, 7.0), (0.8, 7.0), (0.34, 6.4), (0.66, 6.4)):
        q, ahead, down = Vector(cape(u, 0.62)), Vector(cape(u + 0.01, 0.62)), Vector(cape(u, 0.65))
        n = (ahead - q).cross(down - q).normalized()
        n = n if n.dot(Vector((q.x, q.y - 1, 0))) > 0 else -n
        p.compass(tuple(q + n * 0.9), size, 0.5, (-math.asin(max(-1, min(1, n.z))), 0, math.atan2(n.x, -n.y)))
    for s in (-1, 1):
        stem = [(0.5 + s * 0.085 * math.sin(math.pi * (0.08 + 0.7 * k / 12)), 0.8 - 0.3 * k / 12) for k in range(13)]
        p.trace("gold", cape, stem, 0.26, lift=0.5)
        for (u0, v0), (u1, v1) in zip(stem[1:-1:2], stem[2::2]):
            for d in (-1, 1):
                p.trace("gold", cape, [(u0, v0), (u0 + d * 0.012, v0 - 0.012), (u0 + d * 0.016, v0 - 0.035), (u0 + d * 0.003, v0 - 0.02)], 0.24, lift=0.5)
        cord = [Vector((s * x, 9.6 + 1.2 * math.sin(math.pi * t), 52.0 - 5.6 * math.sin(math.pi * t))) for t, x in ((k / 12, 10.5 * (1 - k / 12)) for k in range(13))]
        p.tube("gold", [tuple(q) for q in cord], 0.5, 8)
        p.tube("gold", [(s * 9.6, 9.8, 52.0), (s * 9.9, 11.6, 46.0), (s * 9.7, 12.2, 41.5)], [0.4, 0.4, 1.1], 8)
    for s in (-1, 1):
        def tail(u, v, s=s):
            return (s * lerp([(0, 7.2), (0.4, 8.6), (1, 13.0)], v) + s * (u - 0.5) * (4.6 + 4.2 * v), -8.0 - 6.4 * v ** 1.1 + 1.6 * u, 54.0 - 38.0 * v - 3.0 * (1 - abs(2 * u - 1)) * v ** 5)

        tail = hang(tail, 1.2, held=0.12, holds=0.06, centre=(0, 0, 30))
        p.sheet("cloth_ivory" if s > 0 else "cloth_navy", tail, 14, 22, 0.3 * s, "cloth_navy", "gold", 1.2)
        for v0, high in ((0.16, 5.0), (0.62, 6.0)):
            p.ornament(tail, 0.5, v0, high, lift=0.9)
        q = Vector(tail(0.5, 0.82))
        p.anchor("gold", (q.x, q.y - 0.7, q.z), 7.6, 0.7, (0.16, 0, s * 0.3))
        for v in (0.34, 0.5):
            q = Vector(tail(0.5, v))
            p.lathe("gold", (q.x, q.y - 0.6, q.z), [(0, 0.8), (0.9, 0), (0, -0.8)], segs=10)
        p.sheet("cloth_navy", lambda u, v, s=s: (s * (3.0 + 4.6 * u + 1.0 * v), -5.6 + 5.8 * u - 1.4 * v * (1 - u) - 0.6, 55.0 + 6.4 * v - 1.0 * u), 6, 4, 0.7 * s, "cloth_plum", "gold", 0.8, held=1.0)
        p.sheet("leather_brown", lambda u, v, s=s: (s * (8.6 - 14.5 * v) + u * 1.8, -8.6 - 2.2 * math.sin(math.pi * v) - 0.6, 53.4 - 14.0 * v + u * 1.0), 2, 10, -0.5, None, "bronze", 0.4) if s > 0 else None
    p.chain("gold", [(-8.6, -8.8, 52.6), (-7.6, -11.4, 46.0), (-3.6, -12.4, 43.0), (1.6, -12.2, 45.0), (4.4, -10.8, 50.6)], 2.5, 0.55)
    p.chain("gold", [(-8.8, -9.0, 53.4), (-5.0, -11.8, 49.0), (-0.4, -11.8, 48.6), (4.4, -10.8, 51.0)], 2.0, 0.42)
    with p.at((4.8, -10.8, 51.6), (0.35, 0, 0.3)):
        p.cyl("bronze", (0, 0.3, 0), 2.5, 2.5, 0.9, segs=22, rot=(math.pi / 2, 0, 0))
        p.gear("gold", (0, -0.6, 0), 2.7, 12, 0.6, (0, 0, 0), 0)
        p.compass((0, -0.9, 0), 4.6, 0.4)


HEAD_SCALE = 0.056


def head(p):
    """The bearded old captain with the peaked cap; the origin is the neck."""
    place = lambda q: (q[0] * HEAD_SCALE, -(q[2] + 105) * HEAD_SCALE, q[1] * HEAD_SCALE + 3.6)
    painting = titan_faces.paint_face(os.path.join(titan_faces.ROOT, "assets/models/env/tex/titan_aetherion_face_bc.png"))
    points, faces = heads.thinned(*heads.whole(titan_faces.old_face()), 52000)
    p.solid("face_aetherion", [place(q) for q in points], faces, painting.uv(points))
    for clay, triangles in ((titan_faces.beard(), 90000), (titan_faces.brows(), 9000), (titan_faces.side_hair(), 42000)):
        points, faces = heads.thinned(*heads.without_crumbs(*clay.cast()), triangles)
        p.solid("hair_white", [place(q) for q in points], faces)
    (ex, ey, ez), er = titan_faces.EYE
    for s in (-1, 1):
        with p.at(place((s * ex, ey, ez)), (0.06, 0, -0.05), HEAD_SCALE):
            p.lathe("eye_white", (0, 0, 0), [(er * math.sin(math.pi * k / 16), er * math.cos(math.pi * k / 16)) for k in range(17)], segs=28)
            for mat, wide, out in (("eye_dark", 7.6, 0.10), ("iris_storm", 6.9, 0.22), ("eye_dark", 3.1, 0.36)):
                r = er + out
                with p.at((0, 0, 0), (math.pi / 2, 0, 0)):
                    p.lathe(mat, (0, 0, 0), [(wide * k / 4, math.sqrt(r * r - (wide * k / 4) ** 2)) for k in range(5)], segs=24)
    hat(p)


def hat(p):
    """Officer's cap: navy band between gold welts, crown that rises to the front, corded rope, compass badge and a black peak."""
    with p.at((0, 0.55, 8.75), (-0.10, 0, 0)):
        def band(u, v):
            a = TAU * u
            return (math.sin(a) * 4.35, -math.cos(a) * 5.75, -0.7 + 2.0 * v)

        def crown(u, v):
            a = TAU * u
            front = 0.5 + 0.5 * math.cos(a)
            r = lerp([(0, 1.0), (0.4, 1.2), (0.62, 1.32), (0.72, 1.31), (0.8, 1.18), (1, 0.01)], v)
            z = lerp([(0, 1.2), (0.4, 2.1), (0.62, 3.0), (0.72, 3.4), (0.8, 3.5), (1, 3.2)], v)
            pinch = 0.05 * math.sin(a * 7 + 1.0) * math.sin(math.pi * min(1, v / 0.62))
            return (math.sin(a) * 4.35 * r, -math.cos(a) * 5.75 * (r - 0.05 * (r - 1)), z + 1.7 * front ** 1.5 * min(1.0, v * 1.5) + pinch)

        p.sheet("felt_navy", band, 40, 3, -0.3, closed=True, held=1.0)
        p.sheet("felt_navy", crown, 48, 18, -0.3, closed=True, held=1.0)
        for v, shape, r in ((0.0, band, 0.17), (0.97, band, 0.17), (0.66, crown, 0.20)):
            p.tube("gold", [shape(k / 56, v) for k in range(57)], r, 8)

        def peak(u, v):
            a = (u - 0.5) * 2.2
            r = 1.0 + 0.40 * v * math.cos(a * 0.75)
            return (math.sin(a) * 4.4 * r, -math.cos(a) * 5.8 * r, -0.55 - 1.7 * v * math.cos(a * 0.7) + 0.35 * math.cos(a) * math.sin(math.pi * v))

        p.sheet("leather_black", peak, 26, 8, -0.22, None, "gold", 0.24)
        rope = [(math.sin(a) * 4.62, -math.cos(a) * 6.02, 0.05 + 0.25 * abs(math.sin(a))) for a in (-1.25 + 2.5 * k / 72 for k in range(73))]
        for turn in (0, math.pi):
            p.tube("gold", [(x + 0.13 * math.cos(k * 0.75 + turn) * x / 5, y + 0.13 * math.cos(k * 0.75 + turn) * y / 5, z + 0.15 * math.sin(k * 0.75 + turn)) for k, (x, y, z) in enumerate(rope)], 0.15, 6)
        for s in (-1, 1):
            p.bolt("gold", (s * 4.35, -1.7, 0.3), (s, -0.36, 0), 0.75)
        q = crown(0, 0.34)
        with p.at((0, q[1] - 0.15, q[2] + 0.15), (0.22, 0, 0)):
            p.cyl("bronze", (0, 0.1, 0), 1.0, 1.0, 0.3, segs=28, rot=(math.pi / 2, 0, 0))
            p.torus_ring("gold", (0, -0.05, 0), 1.0, 0.13, segs=32, tube_segs=8, rot=(math.pi / 2, 0, 0))
            p.compass((0, -0.25, 0), 3.2, 0.24)
            for s in (-1, 1):
                for k in range(5):
                    a = 0.35 + 0.42 * k
                    x, z = s * math.sin(a) * 1.45, -math.cos(a) * 1.45
                    p.curve("gold", [(x * 0.94, 0.05, z), (x * 1.12 + s * 0.1, -0.12, z + 0.4), (x * 1.16, 0.0, z + 0.95)], [0.08, 0.24, 0.03], 6)


def arm(p, s, elbow, wrist):
    """Upper arm with layered pauldron, sleeve and ringed cuff; the origin is the shoulder."""
    e, w = Vector(elbow), Vector(wrist)
    p.tube("cloth_navy", [(0, 0, 1.0), tuple(e * 0.5 + Vector((0, 0, 0.6))), tuple(e), tuple(e + (w - e) * 0.5), tuple(w)], [4.4, 5.0, 4.8, 4.4, 3.4], 18)
    for k, (out, z, r) in enumerate(((0.6, 3.4, 9.0), (3.0, 0.8, 8.6), (5.2, -2.2, 8.0))):
        def cap(u, v, out=out, z=z, r=r):
            a = (u - 0.5) * 2.7
            b = 1.25 - 1.15 * v
            return (s * (out - 2.0 + math.cos(a) * math.cos(b) * r), math.sin(a) * math.cos(b) * r * 1.02 * s, z - 3.2 + math.sin(b) * r * 0.92)

        p.sheet("cloth_navy", cap, 14, 6, -0.8, None, "gold", 1.0, held=1.0)
        for t in (0.25, 0.5, 0.75):
            p.ornament(cap, t, 0.72, 3.4, 3.8, centre=(s * (out - 2.0), 0), lift=0.95)
        if k == 0:
            epaulette(p, s, cap)
            for t in (0.3, 0.7):
                q = Vector(cap(t, 0.55))
                p.curve("gold", [q + Vector((s * 0.3, -2.6, 0.2)), q + Vector((s * 0.9, 0, 0.9)), q + Vector((s * 0.4, 2.6, 0.1))], [0.25, 0.55, 0.25], 6)
    with p.along(tuple(e), tuple(w)):
        n = (w - e).length
        for t, r in ((0.42, 5.0), (0.6, 5.2), (0.78, 5.3)):
            p.lathe("bronze" if t == 0.6 else "gold", (0, 0, n * t), [(r - 1.4, -1.0), (r, -0.9), (r + 0.3, 0), (r, 0.9), (r - 1.4, 1.0)], segs=26, smooth=False)
        p.rivets("gold", n * 0.6, 5.4, 16, 0.5)
        for a in (0.4, 1.6, 2.8, 4.0, 5.2):
            p.beam("leather_brown", (math.cos(a) * 5.4, math.sin(a) * 5.4, n * 0.36), (math.cos(a) * 5.6, math.sin(a) * 5.6, n * 0.84), 0.9, 0.3)
        p.lathe("leather_brown", (0, 0, n * 0.6), [(4.4, -3.4), (4.8, -3.2), (4.9, 3.2), (4.4, 3.4)], segs=24)
        p.lathe("leather_black", (0, 0, n), [(3.6, -2.0), (4.2, -1.0), (3.0, 0.8), (0, 1.2)], segs=20)


def epaulette(p, s, cap):
    """Gilded board with the compass star and a fringe of bullion around its edge."""
    board = lambda u, v: tuple(Vector(cap(0.12 + 0.76 * u, 0.05 + 0.62 * v)) + Vector((s * 0.5, 0, 1.1)))
    p.sheet("cloth_navy", board, 14, 7, -0.6, None, "gold", 1.1, held=1.0)
    q = Vector(board(0.5, 0.62))
    p.compass(tuple(q + Vector((s * 0.7, 0, 0.7))), 5.0, 0.4, (0, -s * 0.8, s * math.pi / 2))
    for row in range(2):
        for k in range(25):
            t = (k + 0.5 * row) / 25
            root = Vector(board(min(1.0, t), 1.0))
            out = Vector((s, (t - 0.5) * 1.2 * s, 0)).normalized()
            p.tube("gold", [tuple(root + out * 0.3 * row), tuple(root + out * (0.9 + 0.3 * row) + Vector((0, 0, -1.6))), tuple(root + out * (0.9 + 0.3 * row) + Vector((0, 0, -4.6 - 0.4 * math.sin(k * 2.1))))], [0.34, 0.42, 0.34], 6)


def arm_sphere(p):
    """The right arm holds the celestial staff; the armillary sphere turns on its tip."""
    x, y = -21.0, -11.0
    size, reach = 11.0, (-0.75, -0.66)
    arm(p, -1, (-10.5, -3.0, -8.0), tuple(p.grip_wrist((x, y, -1.4), reach, size, -1)))
    with p.gripping((x, y, -1.4), reach, size, -1):
        p.sculpted_hand("glove_plum", size, 1.0, 0.0, 0.9)
        p.glove_cuff("glove_plum", "gold", size)
    p.lathe("gold", (x, y, 0), [(0, -45.0), (1.4, -44.4), (1.4, -41.0), (2.0, -40.4), (2.0, -39.4), (1.0, -38.6), (0.95, -22.0), (1.6, -21.6), (1.6, -20.4), (0.95, -20.0), (0.95, -7.0), (1.5, -6.6), (1.5, -5.6), (0.95, -5.2),
                                 (0.95, 1.8), (1.6, 2.2), (1.6, 3.2), (1.0, 3.8), (1.4, 5.0), (2.3, 6.0), (1.2, 7.0), (0, 7.4)], segs=18, smooth=False)
    for start in (0.0, math.pi):
        p.tube("bronze", [(x + math.cos(start + k * 0.4) * 1.05, y + math.sin(start + k * 0.4) * 1.05, -36.0 + 12.0 * k / 28) for k in range(29)], 0.16, 5)


def arm_open(p):
    elbow, wrist = (9.5, -3.0, -9.0), (18.0, -10.5, -9.0)
    arm(p, 1, elbow, wrist)
    with p.at((19.6, -11.8, -8.4), (0.1, -1.95, 0.45), (1, -1, 1)):
        p.sculpted_hand("glove_plum", 12.5, [0.16, 0.14, 0.2, 0.3], 0.1, 0.05)
        p.glove_cuff("glove_plum", "gold", 12.5, 0.5)


def armillary(p):
    """Brass rings around the golden core; turns above the open hand. The origin is its centre."""
    p.cyl("gold", (0, 0, -11.4), 0.5, 0.5, 22.8, segs=8)
    p.lathe("azure", (0, 0, 0), [(0, 5.2), (2.6, 4.5), (4.5, 2.6), (5.2, 0), (4.5, -2.6), (2.6, -4.5), (0, -5.2)], segs=24)
    for r, w, rot in ((10.4, 0.7, (math.pi / 2, 0, 0)), (9.6, 0.6, (math.pi / 2, 0, math.pi / 2)), (8.6, 0.55, (0.5, 0.2, 0)), (7.4, 0.5, (1.2, 0.6, 0))):
        p.torus_ring("gold", (0, 0, 0), r, w, segs=40, tube_segs=6, rot=rot)
    with p.at((0, 0, 0), (0.18, -0.24, 0)):
        p.lathe("gold", (0, 0, 0), [(10.4, -1.0), (11.8, -1.0), (11.8, 1.0), (10.4, 1.0), (10.4, -1.0)], segs=40, smooth=False)
        for k in range(12):
            a = TAU * k / 12
            p.box("bronze", (math.cos(a) * 11.9, math.sin(a) * 11.9, 0), (0.6, 0.8, 1.6), rot=(0, 0, a))
        for k in range(60):
            a = TAU * (k + 0.5) / 60
            p.box("bronze", (math.cos(a) * 11.85, math.sin(a) * 11.85, 0.3), (0.3, 0.2, 0.9), rot=(0, 0, a))
    for a, r in ((0.6, 6.4), (2.5, 7.8), (4.4, 9.0)):
        p.lathe("gold", (math.cos(a) * r, math.sin(a) * r, 0.8 * math.sin(a)), [(0, 0.7), (0.6, 0.35), (0.7, 0), (0.6, -0.35), (0, -0.7)], segs=10)
    for z, h in ((11.0, 1), (-11.0, -1)):
        p.lathe("gold", (0, 0, z), [(0, 4.2 * h), (0.5, 2.6 * h), (1.3, 1.8 * h), (0.8, 0.8 * h), (1.2, 0), (0, -0.6 * h)], segs=10, smooth=False)


if __name__ == "__main__":
    build({"admiral_barge": barge, "admiral_engine": engine, "admiral_outrigger": outrigger, "admiral_body": body, "admiral_head": head, "admiral_arm_sphere": arm_sphere, "admiral_arm_open": arm_open,
           "admiral_armillary": armillary})
