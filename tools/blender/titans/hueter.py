"""The warden of the mire, an overgrown copper boiler on two legs, after docs/concept/titan_hueter.png."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from titan_kit import TAU, Vector, build, lerp  # noqa: E402

THIGH, SHIN, ANKLE = 24.0, 23.0, 6.0
HULL = 15.5


def tuft(p, at, size, lean=0.0, turn=0.0, hang=1.0):
    """A shaggy cushion of moss: overlapping leafy strands combed over its edge."""
    x, y, z = at
    with p.at(at, (lean, 0, turn)):
        p.lathe("moss_dark", (0, 0, 0), [(0, size * 0.42), (size * 0.62, size * 0.28), (size * 0.94, 0.0), (size * 0.84, -size * 0.3), (0, -size * 0.45)], segs=14)
        for tier, (inner, count, high, drop) in enumerate(((0.05, 7, 0.52, 0.10), (0.36, 11, 0.46, 0.34), (0.66, 15, 0.28, 0.72), (0.86, 17, 0.04, 1.05))):
            for k in range(count):
                a = TAU * (k + 0.5 * (tier % 2)) / count + 0.17 * math.sin(k * 2.7 + x)
                long = size * (0.55 + 0.2 * math.sin(k * 1.9 + tier + x)) * (hang if tier > 1 else 1.0)
                c, s = math.cos(a), math.sin(a)
                root = Vector((c * size * inner, s * size * inner, size * high))
                middle = root + Vector((c * long * 0.62, s * long * 0.62, -long * drop * 0.35))
                tip = root + Vector((c * long * 0.86, s * long * 0.86, -long * drop * 1.5))
                strand(p, "moss" if (k + tier) % 3 else "moss_dark", [root, middle, tip], size * 0.2)
        if size >= 3.6:
            blossoms(p, (size * 0.15, -size * 0.5, size * 0.55), size * 1.0, 4)


def strand(p, mat, line, wide):
    """A tapering sprig with small leaves to both sides."""
    root, middle, tip = line
    way = (tip - root).normalized()
    side = way.cross(Vector((0, 0, 1)))
    side = side.normalized() if side.length > 1e-3 else Vector((1, 0, 0))
    up = side.cross(way).normalized()
    bm = p._bm(mat)
    for foot, end, share in ((root, middle, 1.0), (middle, tip, 0.8)):
        for s in (-1, 1):
            for t in (0.25, 0.75):
                q = foot + (end - foot) * t
                peak = q + (end - foot) * 0.42 + side * (s * wide * 1.5 * share) - up * wide * 0.2
                ring = [bm.verts.new(v) for v in (q, q + (end - foot) * 0.22 + side * (s * wide * 0.35) + up * wide * 0.3, peak, q + (end - foot) * 0.05 + side * (s * wide * 0.95 * share))]
                bm.faces.new(ring[:3])
                bm.faces.new((ring[0], ring[2], ring[3]))
    ridge = [bm.verts.new(v) for v in (root + side * wide * 0.5, middle + up * wide * 0.35 + side * wide * 0.5, tip, middle + up * wide * 0.35 - side * wide * 0.5, root - side * wide * 0.5)]
    bm.faces.new((ridge[0], ridge[1], ridge[3], ridge[4]))
    bm.faces.new((ridge[1], ridge[2], ridge[3]))


def blossoms(p, at, size, count=3):
    """A small group of violet moor flowers that rises out of the moss."""
    x, y, z = at
    for k in range(count):
        a = 2.4 * k + x
        foot = Vector((x + math.cos(a) * size * 0.45 * (k > 0), y + math.sin(a) * size * 0.45 * (k > 0), z))
        head = foot + Vector((math.cos(a) * size * 0.2, math.sin(a) * size * 0.2 - size * 0.12, size * (0.55 - 0.1 * k)))
        p.tube("moss_dark", [tuple(foot), tuple(head)], size * 0.035, 5)
        with p.at(tuple(head), (0.5, 0.2 * math.sin(a), a)):
            for j in range(5):
                b = TAU * j / 5
                c, s = math.cos(b), math.sin(b)
                rows = [[(c * r - s * w, s * r + c * w, h), (c * r, s * r, h + 0.05 * size), (c * r + s * w, s * r - c * w, h), (c * r, s * r, h - 0.03 * size)] for r, w, h in ((size * 0.04, size * 0.03, 0), (size * 0.2, size * 0.12, size * 0.08), (size * 0.34, size * 0.02, size * 0.02))]
                p.loft("blossom" if j % 2 else "blossom_light", rows)
            p.lathe("gold", (0, 0, 0), [(0, size * 0.12), (size * 0.07, size * 0.05), (0, 0)], segs=8)


def vine(p, points, radii, segs=8):
    """A thick root with two thinner ones winding around it and knots in the bark."""
    p.curve("bark", points, radii, segs)
    pts = [Vector(q) for q in points]
    count = (len(pts) - 1) * 7
    for turn, share in ((0.0, 0.42), (2.4, 0.32)):
        line, sizes = [], []
        for k in range(count + 1):
            t = k / count * (len(pts) - 1)
            i = min(int(t), len(pts) - 2)
            f = t - i
            p0, p1, p2, p3 = pts[max(i - 1, 0)], pts[i], pts[i + 1], pts[min(i + 2, len(pts) - 1)]
            q = 0.5 * (2 * p1 + (p2 - p0) * f + (2 * p0 - 5 * p1 + 4 * p2 - p3) * f * f + (3 * p1 - p0 - 3 * p2 + p3) * f ** 3)
            way = (p2 - p1).normalized()
            x = way.cross(Vector((0.3, 0.2, 1))).normalized()
            y = way.cross(x)
            r = radii[i] + (radii[i + 1] - radii[i]) * f
            a = turn + k * 0.62
            line.append(q + (x * math.cos(a) + y * math.sin(a)) * r * 0.86)
            sizes.append(max(0.05, r * share))
        p.tube("bark", line, sizes, 6)


def clad(p, z0, z1, r0, r1, count, turn=0.0, mat="royal_steel", bulge=0.2):
    """Riveted plates all around a drum."""
    for k in range(count):
        p.plate(mat, "bronze", z0, z1, r0, r1, math.pi / count * 0.86, turn + TAU * k / count, bulge, 0.0, 5, 4, 0.6, 0.7)


def fronds(p, at, length, leaves=6, size=1.0):
    """A hanging vine with leaves."""
    x, y, z = at
    line = [(x + 0.35 * math.sin(k * 1.4 + x), y - 0.2 * k * 0.3, z - length * k / 5) for k in range(6)]
    p.tube("moss_dark", line, [0.3 * size, 0.28 * size, 0.24 * size, 0.2 * size, 0.16 * size, 0.06], 5)
    for k in range(leaves):
        t = (k + 0.6) / leaves * 5
        i = min(4, int(t))
        q = Vector(line[i]) + (Vector(line[i + 1]) - Vector(line[i])) * (t - i)
        for s in (-1, 1):
            w = size * (1.25 - 0.1 * k)
            tip = q + Vector((s * w * 1.25, -0.5 * w, -w * 0.8))
            p.loft("moss" if (k + s) % 3 else "moss_dark", [[tuple(q + Vector((0, 0, 0.3 * w))), tuple(q + Vector((0, 0.12, 0))), tuple(q + Vector((0, 0, -0.35 * w)))],
                                                               [tuple((q + tip) / 2 + Vector((0, -0.1, 0.42 * w))), tuple((q + tip) / 2 + Vector((0, 0.16, 0))), tuple((q + tip) / 2 + Vector((0, 0, -0.42 * w)))],
                                                               [tuple(tip + Vector((0, 0, 0.05))), tuple(tip + Vector((0, 0.05, 0))), tuple(tip + Vector((0, 0, -0.05)))]], smooth=False)


def ring(p, z, r, height=1.8, thick=1.0, studs=14, mat="bronze"):
    p.lathe(mat, (0, 0, z), [(r - 0.6, -height / 2), (r + thick, -height * 0.42), (r + thick, height * 0.42), (r - 0.6, height / 2)], segs=26, smooth=False)
    if studs:
        p.rivets("gold", z, r + thick, studs, 0.75)


def body(p):
    """Round boiler with the great amber eye; the origin is between the hip joints."""
    p.axle("black_iron", (0, 0, 0), 4.0, 21.0, cap="bronze")
    p.slab("black_iron", [(-5.5, 3.6, 3.6), (-4, 5.4, 5.2), (3, 7.0, 6.6), (9, 9.0, 8.4)], 0.8, 20)
    for s in (-1, 1):
        p.curve("black_iron", [(s * 5.0, -5.0, 6), (s * 5.4, -7.2, 1), (s * 8.4, -5.6, -1.6), (s * 11.5, -3.0, -0.4)], 1.4, 10)
        p.curve("black_iron", [(s * 2.2, -5.8, 6), (s * 2.4, -7.0, -3), (s * 1.2, -5.2, -8.5), (s * 0.2, -3.4, -4)], 0.9, 8)
    with p.at((0, 0, 22.0)):
        r = HULL
        p.lathe("royal_steel", (0, 0, 0), [(0, -r * 0.98), (r * 0.48, -r * 0.9), (r * 0.8, -r * 0.62), (r * 0.99, -r * 0.2), (r * 1.02, r * 0.12), (r * 0.94, r * 0.46), (r * 0.72, r * 0.76), (r * 0.5, r * 0.9), (0, r * 0.92)], segs=36)

        def shell(a, b, out):
            return (math.sin(a) * math.cos(b) * (r + out), -math.cos(a) * math.cos(b) * (r + out), math.sin(b) * (r + out))

        for b in (-0.42, 0.86):
            p.tube("bronze", [shell(TAU * k / 40, b, 0.9) for k in range(41)], 1.0, 7)
            for k in range(24):
                p.box("gold", shell(TAU * k / 24, b, 1.9), (0.8, 0.8, 0.8), rot=(0, 0, TAU * k / 24), bevel=0.2)
        for k in range(10):
            a = TAU * (k + 0.5) / 10
            if 0.6 < a < TAU - 0.6 and abs(a - math.pi / 2) > 0.5 and abs(a - 3 * math.pi / 2) > 0.5:
                p.tube("bronze", [shell(a, -0.42 + 1.28 * j / 8, 0.5) for j in range(9)], 0.7, 6)
                p.sheet("royal_steel", lambda u, v, a=a: shell(a + (u - 0.5) * 0.42 + 0.3, 0.75 - 1.05 * v, 0.7), 4, 6, -0.6, None, "black_iron", 0.5)
        for k in range(9):
            a = TAU * (k + 0.5) / 9
            p.sheet("royal_steel", lambda u, v, a=a: shell(a + (u - 0.5) * 0.6, -0.52 - 0.42 * v, 0.8), 5, 5, -0.6, None, "bronze", 0.6)
        for s in (-1, 1):
            p.gauge(shell(s * 0.72, -0.62, 1.9), (0.62, 0, s * 0.72), 1.7)
            p.hatch(shell(math.pi + s * 0.5, 0.1, 2.2), (0, 0, math.pi + s * 0.5), 2.8, 4.4, "royal_steel")
        p.ladder(shell(math.pi, -0.5, 2.6), shell(math.pi, 0.75, 2.6), (1, 0, 0), 1.6)
        p.louvres(shell(math.pi, -0.72, 1.6), (-0.7, 0, math.pi), 5.0, 3.6, 4)
        eye(p, r)
        with p.at((0, -r * 0.92 - 0.2, -r * 0.56), (0.62, 0, 0)):
            p.gear("gold", (0, 0, 0), 4.0, 9, 1.0, (0, 0, 0), 0)
            p.cyl("black_iron", (0, 0.5, 0), 2.0, 2.0, 0.8, segs=18, rot=(math.pi / 2, 0, 0))
        for s in (-1, 1):
            rot = (0, math.pi / 2, 0)
            for x, rr, w in ((r - 2.5, 10.2, 6.0), (r + 2.0, 8.8, 3.6)):
                p.cyl("royal_steel", (s * x if s > 0 else -x - w, 0, 2.6), rr, rr, w, segs=28, rot=rot)
                p.torus_ring("bronze", (s * (x + w), 0, 2.6), rr, 0.95, segs=32, tube_segs=6, rot=rot)
            for k in range(9):
                a = TAU * k / 9
                c, d = math.cos(a), math.sin(a)
                p.beam("bronze", (s * (r - 2.0), c * 10.3, 2.6 + d * 10.3), (s * (r + 3.4), c * 10.3, 2.6 + d * 10.3), 0.8, 0.5)
                p.box("gold", (s * (r + 3.6), c * 9.6, 2.6 + d * 9.6), (0.6, 0.9, 0.9), bevel=0.2)
                p.beam("black_iron", (s * (r + 5.8), c * 2.0, 2.6 + d * 2.0), (s * (r + 5.8), c * 8.2, 2.6 + d * 8.2), 1.0, 0.8)
            p.cyl("black_iron", (s * (r + 4) if s > 0 else -r - 8.4, 0, 2.6), 6.6, 6.0, 4.4, segs=22, rot=rot)
        crown(p, r)
        roots(p, r, shell)


def eye(p, r):
    """The lamp eye with its grating and heavy brow."""
    with p.at((0, -r * 0.86, 3.2), (-0.08, 0, 0)):
        rot = (math.pi / 2, 0, 0)
        p.cyl("royal_steel", (0, 1.0, 0), 9.4, 8.6, 4.6, segs=32, rot=rot)
        p.torus_ring("bronze", (0, -3.4, 0), 8.0, 1.25, segs=36, tube_segs=8, rot=rot)
        p.sheet("amber", lambda u, v: (math.sin(TAU * u) * 6.9 * math.sin(v * math.pi / 2), -3.4 - 2.4 * math.cos(v * math.pi / 2), math.cos(TAU * u) * 6.9 * math.sin(v * math.pi / 2)), 28, 6, 0.3, closed=True)
        for k in range(5):
            c = (k - 2) * 2.5
            half = math.sqrt(max(0.1, 7.0 ** 2 - c * c))
            bow = lambda t, c=c: -3.9 - 2.5 * math.sqrt(max(0.0, 1 - (c * c + t * t) / 50.5))
            for line in ([(c, bow(t * half), t * half) for t in [-1 + k2 / 4 for k2 in range(9)]], [(t * half, bow(t * half), c) for t in [-1 + k2 / 4 for k2 in range(9)]]):
                p.tube("bronze", line, 0.38, 5)
        for k in range(16):
            a = TAU * k / 16
            p.box("gold", (math.sin(a) * 8.2, -4.7, math.cos(a) * 8.2), (0.8, 0.7, 0.8), bevel=0.2)

        def brow(u, v):
            a = (u - 0.5) * 3.3
            return (math.sin(a) * (9.4 + 0.5 * v), 1.6 - 8.0 * v, math.cos(a) * (9.4 + 0.5 * v) + 0.6 * v)

        p.sheet("royal_steel", brow, 16, 5, 1.0, None, "bronze", 1.1)


def crown(p, r):
    """Lid, hand wheel and steam pipes on top of the boiler."""
    p.lathe("bronze", (0, 1, r * 0.86), [(8.6, 0), (8.8, 1.4), (7.8, 1.8), (7.6, 3.0), (0, 3.4)], segs=28, smooth=False)
    p.lathe("black_iron", (0, 1, r * 0.86 + 3), [(3.4, 0), (3.4, 2.8), (4.0, 3.0), (4.0, 4.0), (1.2, 4.4), (1.0, 8.4), (0, 8.4)], segs=18, smooth=False)
    z = r * 0.86 + 11
    p.torus_ring("bronze", (0, 1, z), 5.0, 0.75, segs=30, tube_segs=7)
    for k in range(5):
        a = TAU * k / 5
        p.beam("bronze", (0, 1, z), (math.cos(a) * 4.8, 1 + math.sin(a) * 4.8, z), 0.8, 0.6)
    p.lathe("gold", (0, 1, z), [(0, 0.9), (1.1, 0.7), (1.1, -0.7), (0, -0.9)], segs=12, smooth=False)
    p.rivets("gold", r * 0.86 + 2.4, 7.8, 22, 0.55)
    walk = [(math.cos(a) * 8.4, 1 + math.sin(a) * 8.4, r * 0.86 + 1.2) for a in [0.25 + (math.pi - 0.5) * k / 9 for k in range(10)]]
    p.railing(walk, 2.2)
    for x, y, h in ((-2.0, 6.0, 4.6), (2.4, 5.6, 3.6), (5.2, 3.0, 3.0)):
        p.lathe("black_iron", (x, y, r * 0.86 + 1.6), [(1.0, 0), (1.0, h), (1.4, h + 0.2), (1.4, h + 1.0), (0.7, h + 1.0)], segs=12, smooth=False)
        p.lathe("bronze", (x, y, r * 0.86 + 1.6 + h * 0.5), [(0.9, -0.3), (1.35, -0.25), (1.35, 0.25), (0.9, 0.3)], segs=12, smooth=False)
    for s, h, out in ((-1, 6.5, 6.5), (1, 9.0, 7.0)):
        x = s * 7.0
        p.curve("black_iron", [(x, 2, r * 0.78), (x, 2, r * 0.8 + h), (x + s * out * 0.55, 1.0, r * 0.8 + h + 2.4), (x + s * out, 0, r * 0.8 + h - 0.5), (x + s * out, -0.2, r * 0.42)], 1.7, 12)
        p.lathe("bronze", (x, 2, r * 0.8 + h * 0.6), [(1.6, -0.7), (2.4, -0.6), (2.4, 0.6), (1.6, 0.7)], segs=16, smooth=False)
        p.cyl("bronze", (s * 3.6, -3.4, r * 0.86 + 1.4), 0.9, 0.9, 3.6, segs=12)


def roots(p, r, shell):
    """Vines that hold the boiler, and the moss mantle over the shoulders."""
    for a0, a1, b0, b1, thick in ((-1.15, -0.62, 0.9, -1.0, 0.95), (1.05, 0.66, 0.85, -0.9, 1.05), (-0.75, 0.55, -0.75, -1.05, 0.8), (-1.5, -0.8, 0.5, -1.2, 0.8), (1.45, 0.95, 0.4, -1.1, 0.8)):
        line = [shell(a0 + (a1 - a0) * k / 10 + 0.09 * math.sin(k * 1.3 + a0), b0 + (b1 - b0) * k / 10, 1.7 + 0.5 * math.sin(k * 0.9)) for k in range(11)]
        p.tube("bark", line, [thick * (0.8 + 0.25 * math.sin(k * 1.7)) for k in range(11)], 8)
    for a, b, size in ((-1.25, 0.86, 4.6), (-0.95, 0.98, 4.4), (-0.6, 1.08, 4.2), (-0.2, 1.02, 3.6), (0.1, 0.95, 3.2), (0.45, 1.0, 3.8), (0.85, 1.0, 4.2), (1.2, 0.88, 4.4), (-1.05, 0.6, 3.6), (-0.8, 0.72, 3.2), (1.02, 0.66, 3.4),
                       (-0.86, 0.36, 2.6), (1.02, 0.36, 2.6), (2.2, 0.9, 4.6), (2.9, 0.95, 4.8), (-2.2, 0.9, 4.6), (-2.8, 0.7, 4.0)):
        tuft(p, shell(a, b, 1.0), size, 0.5 * math.cos(a), a, 1.25)
    for a, b, long in ((-0.95, 0.3, 11), (-0.82, 0.05, 13), (-1.2, 0.2, 9), (0.98, 0.25, 12), (0.86, -0.05, 9), (1.25, 0.1, 10), (-0.5, 0.92, 4.5), (0.62, 0.85, 4), (-0.5, -0.6, 9), (0.55, -0.7, 8)):
        fronds(p, shell(a, b, 1.6), long, int(long / 1.7), 1.0)


def branch(p, s):
    """A bough that grows out of the shoulder and carries a lantern; the origin is where it leaves the boiler."""
    with p.side(s):
        vine(p, [(0, 0, 0), (7, -1, 5.0), (15, -2, 9.5), (23, -3, 11.5), (30, -4, 11.0)], [3.0, 2.6, 2.2, 1.8, 1.4], 10)
        vine(p, [(17, -2.2, 10.2), (21, -3.0, 15.4), (27, -4.0, 17.4), (32.5, -4.6, 14.6), (34.0, -4.8, 9.6), (33.0, -4.8, 7.8)], [1.5, 1.4, 1.3, 1.2, 0.9, 0.3], 9)
        vine(p, [(2, 0, 3), (9, -2.6, 8.4), (17, -1.0, 11.6), (24, -3.6, 13.6)], [1.2, 1.1, 0.9, 0.3], 7)
        for x, z, size in ((8, 7, 3.6), (13, 10, 3.4), (18.5, 12.4, 2.8), (26, 18.2, 2.0), (31, 11.8, 1.8)):
            tuft(p, (x, -1.6, z), size, 0.2, x, 1.2)
        for x, z, long in ((9, 5, 7), (14, 8, 6), (19, 9.5, 7.5), (28, 9.8, 6), (31.5, 16, 5)):
            fronds(p, (x, -3.4, z), long, int(long / 1.4), 0.95)


def lantern(p):
    p.chain("bronze", [(0, 0, 0.6), (0, 0, -3.8)], 1.7, 0.32)
    with p.at((0, 0, -3.4)):
        p.lantern("amber", 13.0, "bronze", 8)


ELBOW = (12.5, -2.5, -15.5)


def upper_arm(p, s):
    """Shoulder drum and piston arm; the origin is the shoulder joint."""
    with p.side(s):
        p.axle("black_iron", (0, 0, 0), 5.0, 8.0, cap="bronze")
        with p.along((0, 0, 0), ELBOW):
            n = Vector(ELBOW).length
            p.lathe("royal_steel", (0, 0, 0), [(0, -5.0), (5.4, -3.2), (6.6, 0), (6.8, 3.4), (6.0, 4.4), (0, 4.4)], segs=22)
            clad(p, -2.4, 2.4, 6.5, 7.1, 6, 0.3)
            ring(p, 3.4, 6.6, 1.9, 0.8, 16)
            p.hose("copper_red", [(-2.2, 2.6, 3), (-4.8, 3.4, n * 0.4), (-2.6, 3.0, n)], 0.5, 4)
            p.tube("steel", [(0, 0, 3), (0, 0, n)], 2.6, 14)
            for x, y in ((-3.2, -1.6), (3.2, -1.6), (0, 3.6)):
                p.tube("black_iron", [(x, y, 3), (x, y, n)], 1.0, 9)
            ring(p, n * 0.62, 4.2, 2.0, 0.9, 8)
        vine(p, [(-3, -4, 5), (3.5, -6.5, -1), (7.5, -5.5, -8), (12, -6, -13), (13, -3, -18)], [1.4, 1.5, 1.3, 1.2, 0.8], 8)
        vine(p, [(0, 4, 6), (7.5, 2.5, 0), (13.5, 1.5, -7), (17.5, -2, -13)], [1.3, 1.3, 1.1, 0.7], 8)
        for at, size in (((0, -1.5, 6.6), 4.6), ((4.5, -2.0, 4.0), 4.0), ((-3.4, -2.6, 5.0), 3.6), ((11.5, -1.5, -7.0), 3.0)):
            tuft(p, at, size, 0.3, at[0], 1.3)
        for at, long in (((3.0, -6.5, 1.0), 8), ((7.5, -5.0, -3.0), 9), ((-2, -6, 2), 7)):
            fronds(p, at, long, 5)


def forearm(p, s):
    """Flared forearm with a three-fingered hand; the origin is the elbow."""
    with p.side(s):
        p.lathe("royal_steel", (0, 0, 0), [(0, 3.4), (4.6, 2.6), (6.0, 0), (6.8, -5.0), (6.2, -7.4), (0, -7.4)], segs=24)
        clad(p, 1.6, -4.6, 5.6, 7.0, 6, 0.5)
        clad(p, -15.4, -20.8, 6.5, 7.2, 6, 0.0)
        p.gauge((0, -7.9, -18.2), (0, 0, 0), 1.3)
        for x in (-4.4, 4.4):
            p.piston((x, 0, -7.4), (x, 0, -14.0), 0.7, share=0.5)
        ring(p, -5.6, 6.6, 2.2, 0.9, 18)
        ring(p, 1.0, 5.6, 1.4, 0.7, 0)
        p.tube("steel", [(0, 0, -7), (0, 0, -14.5)], 3.0, 14)
        for k in range(4):
            a = TAU * (k + 0.5) / 4
            p.tube("black_iron", [(math.cos(a) * 4.0, math.sin(a) * 4.0, -7), (math.cos(a) * 4.0, math.sin(a) * 4.0, -14.5)], 1.0, 8)
        p.lathe("royal_steel", (0, 0, 0), [(0, -13), (5.2, -13.2), (6.4, -16), (7.0, -22), (6.0, -23.4), (0, -23.4)], segs=24)
        ring(p, -14.4, 5.6, 2.0, 0.9, 10)
        ring(p, -21.8, 6.8, 1.6, 0.6, 10)
        p.slab("black_iron", [(-22, 4.6, 5.6), (-26, 4.4, 6.0), (-29, 3.4, 5.0)], 0.6, 14)
        for y, turn in ((-4.2, 0.18), (0.2, 0.0), (4.4, -0.18)):
            q, angle = Vector((1.2, y, -28.0)), -0.25
            for k, (long, wide) in enumerate(((6.4, 4.0), (5.2, 3.7), (3.8, 3.2))):
                d = Vector((math.sin(angle), turn, -math.cos(angle)))
                n = q + d * long
                p.axle("black_iron", tuple(q), 1.7, 3.6, "Y", "bronze")
                p.beam("royal_steel", tuple(q + d * 1.0), tuple(n - d * 0.5), wide, wide * 0.92)
                p.beam("bronze", tuple(n - d * 1.4), tuple(n - d * 0.4), wide + 0.5, wide * 0.92 + 0.5)
                p.beam("bronze", tuple(q + d * 1.1), tuple(q + d * 1.9), wide + 0.4, wide * 0.92 + 0.4)
                out = Vector((math.cos(angle), 0, math.sin(angle)))
                p.beam("black_iron", tuple(q + d * 2.2 + out * wide * 0.5), tuple(n - d * 1.7 + out * wide * 0.5), wide * 0.6, 0.5)
                q, angle = n, angle - 0.55
        q, angle = Vector((-2.4, -6.4, -23.0)), -0.35
        for long, wide in ((5.4, 3.6), (5.0, 3.3), (3.4, 2.7)):
            d = Vector((-0.2 + math.sin(angle) * 0.4, -0.45 - 0.3 * math.cos(angle * 2), -0.85)).normalized() if angle > -0.6 else Vector((-0.35, 0.05, -0.95)).normalized()
            n = q + d * long
            p.axle("black_iron", tuple(q), 1.6, 3.2, "Y", "bronze")
            p.beam("royal_steel", tuple(q + d), tuple(n - d * 0.4), wide, wide)
            p.beam("bronze", tuple(n - d * 1.3), tuple(n - d * 0.3), wide + 0.5, wide + 0.5)
            q, angle = n, angle - 0.35
        vine(p, [(4, -3, 5), (8.6, -3, -2), (8.0, -2, -10), (9.2, 0, -17), (8.0, 1.5, -26)], [1.3, 1.5, 1.2, 1.2, 0.4], 8)
        vine(p, [(6, 3, 3), (10.0, 2, -5), (9.0, 3, -13), (8.8, 0, -21)], [1.1, 1.3, 1.0, 0.4], 8)
        vine(p, [(-1, -6, 2), (4, -8.2, -5), (8, -5.6, -11), (6, -7.4, -19)], [1.0, 1.1, 1.0, 0.3], 7)
        for at, size in (((2.5, -2.4, 3.2), 4.4), ((6.5, -2.5, 0.4), 3.4), ((4.0, -6.0, -15.0), 2.6)):
            tuft(p, at, size, 0.4, at[0], 1.3)
        for at, long in (((9.6, -3.5, -3.0), 9), ((9.8, 0, -12), 8), ((5.5, -7.8, -4.0), 6)):
            fronds(p, at, long, 5)


def thigh(p):
    p.axle("black_iron", (0, 0, 0), 4.6, 9.0, cap="bronze")
    p.lathe("royal_steel", (0, 0, 0), [(0, 6.4), (5.4, 5.4), (7.6, 2.4), (7.8, -5.6), (6.6, -7.2), (0, -7.2)], segs=22)
    clad(p, 2.4, -4.4, 7.7, 7.9, 7, 0.0)
    for s in (-1, 1):
        p.piston((s * 2.2, -4.6, -6.8), (s * 2.2, -4.2, -THIGH + 3), 0.8, share=0.45)
    for z in (-11.5, -16.5):
        ring(p, z, 3.6, 0.9, 0.5, 0)
    ring(p, 3.4, 7.0, 2.0, 0.8, 18)
    ring(p, -5.4, 7.4, 2.4, 0.9, 12)
    p.tube("steel", [(0, 0, -7), (0, 0, -THIGH)], 3.2, 16)
    for x, y in ((-4.6, -2.4), (4.6, -2.4), (-3.6, 4.0), (3.6, 4.0)):
        p.tube("black_iron", [(x, y, -6), (x * 0.9, y * 0.9, -THIGH + 1)], 1.35, 9)
    vine(p, [(-4, -5, 6), (-9.0, -4.4, 0), (-9.4, -3, -8), (-6.4, -5.4, -16), (-8.0, -2, -THIGH)], [1.4, 1.5, 1.3, 1.1, 0.6], 8)
    vine(p, [(-6, 1, 6), (-10.4, 0, -4), (-8.6, 2, -14), (-8.8, 1, -THIGH + 2)], [1.1, 1.2, 1.0, 0.5], 7)
    for at, long in (((-9.4, -5, -2), 8), ((-10.2, -1, -7), 9)):
        fronds(p, at, long, 5)


def shin(p):
    rot = (0, math.pi / 2, 0)
    p.cyl("royal_steel", (-6.6, 0, 0), 5.6, 5.6, 13.2, segs=26, rot=rot)
    for x in (-6.8, -2.6, 2.6, 6.8):
        p.torus_ring("bronze", (x, 0, 0), 5.5, 0.75, segs=28, tube_segs=6, rot=rot)
    for s in (-1, 1):
        p.cyl("bronze", (6.6 if s > 0 else -8.0, 0, 0), 3.2, 3.2, 1.4, segs=20, rot=rot)
        p.cyl("black_iron", (8.0 if s > 0 else -9.0, 0, 0), 1.7, 1.7, 1.0, segs=14, rot=rot)
    p.box("bronze", (0, -5.6, -0.4), (5.6, 1.4, 6.4), bevel=0.4)
    p.slab("royal_steel", [(-3.5, 5.4, 5.0), (-6.5, 5.2, 4.8), (-12, 5.6, 5.6), (-18, 7.8, 8.0), (-20.6, 8.8, 9.2)], 0.62, 22)
    p.slab("bronze", [(-4.6, 6.0, 5.6), (-6.6, 6.0, 5.6)], 0.62, 22, False)
    p.slab("bronze", [(-18.4, 8.8, 9.2), (-21.0, 9.8, 10.2)], 0.62, 22, False)
    def greave(u, v, turn, half):
        a = turn + (u * 2 - 1) * half
        r = lerp([(0, 5.9), (0.45, 6.0), (0.8, 8.0), (1, 9.0)], v)
        return (math.sin(a) * r, -math.cos(a) * r, -7.0 - 11.0 * v)

    for turn, half in ((0.0, 0.42), (1.05, 0.5), (-1.05, 0.5), (2.2, 0.5), (-2.2, 0.5), (math.pi, 0.36)):
        p.sheet("royal_steel", lambda u, v, turn=turn, half=half: greave(u, v, turn, half), 5, 7, -0.8, None, "bronze", 0.6)
    for x in (-4.7, 0.0, 4.7):
        for k in range(10):
            a = TAU * k / 10
            p.box("gold", (x, math.sin(a) * 5.7, math.cos(a) * 5.7), (0.6, 0.6, 0.6), rot=(-a, 0, 0), bevel=0.15)
    p.gauge((0, -9.3, -12.6), (-0.12, 0, 0), 1.1)
    for x in (-3.4, 3.4):
        p.beam("bronze", (x, -5.2, -6), (x * 1.5, -8.4, -19), 0.8, 0.8)
    for k in range(6):
        p.box("gold", ((k - 2.5) * 2.8, -10.0 + 0.2 * abs(k - 2.5), -19.7), (0.8, 0.8, 0.8), bevel=0.2)
    p.tube("black_iron", [(0, 0, -20), (0, 0, -SHIN - 1)], 5.0, 16)
    vine(p, [(-7.6, -2, 2), (-6.6, -6.4, -6), (0.5, -8.0, -11), (6.6, -7.4, -9), (8.4, -3, -5)], [1.0, 1.4, 1.4, 1.1, 0.5], 8)
    vine(p, [(-8.4, 1, 0), (-8.6, -3, -9), (-6.8, -8.6, -15), (-9.6, -7.4, -22), (-12.0, -5, -26)], [1.2, 1.5, 1.4, 1.2, 0.5], 8)
    vine(p, [(7.6, 3, -3), (8.0, 0, -12), (9.8, -3, -18), (11.0, -1, -25)], [0.9, 1.2, 1.2, 0.5], 8)
    for at, size in (((-3.5, -7.4, -9.5), 2.2), ((-6.8, -7.6, -14.5), 2.2)):
        tuft(p, at, size, 0.6, at[0], 1.1)
    for at, long in (((7.6, -5.4, -4), 7), ((-8.6, -4.8, -10), 6), ((2.4, -8.4, -11), 6)):
        fronds(p, at, long, 4)


def foot(p):
    p.tube("black_iron", [(0, 0, 1.5), (0, 0, -2.5)], 5.2, 18)
    ring(p, -1.6, 5.4, 1.6, 0.8, 0)
    p.slab("royal_steel", [(0.8, 6.0, 6.0, -0.4), (-1.6, 7.6, 7.4, -0.8), (-ANKLE, 8.0, 7.8, -0.8)], 0.6, 22)

    def instep(u, v):
        a = (u - 0.5) * 2.5
        r = 7.6 + 4.6 * v
        return (math.sin(a) * (r - 1.6), -0.6 - math.cos(a) * (r - 1.6), 1.5 - 1.0 * v - 0.9 * abs(2 * u - 1) ** 2)

    p.sheet("royal_steel", instep, 12, 3, 1.0, None, "bronze", 1.1)
    for a, w, reach in ((-0.98, 5.0, 14.4), (-0.34, 5.6, 16.4), (0.34, 5.6, 16.4), (0.98, 5.0, 14.4)):
        with p.at((0, -0.6, 0), (0, 0, a)):
            rings = [[(-w / 2, y, -ANKLE), (w / 2, y, -ANKLE), (w / 2, y, t - 1.0), (w / 2 - 1.1, y, t), (-w / 2 + 1.1, y, t), (-w / 2, y, t - 1.0)] for y, t in ((-7.6, 0.4), (-11.4, 0.1), (-reach + 1.6, -1.3), (-reach, -3.2))]
            p.loft("royal_steel", rings, smooth=False)
            for y, t in ((-9.6, 0.35), (-reach + 1.5, -1.2)):
                p.beam("bronze", (-w / 2 - 0.2, y, t - 0.8), (w / 2 + 0.2, y, t - 0.8), 0.9, 1.6)
            for x in (-w * 0.27, w * 0.27):
                p.bolt("gold", (x, -11.2, 0.15), (0, 0, 1), 0.6)
            p.beam("black_iron", (0, -10.4, 0.2), (0, -reach + 2.4, -0.55), w * 0.42, 0.5)
            p.box("bronze", (0, (-reach - 8) / 2, -ANKLE + 0.7), (w + 0.6, reach - 7.4, 1.4), bevel=0.3)
    for s in (-1, 1):
        p.axle("black_iron", (s * 7.6, 3.2, -3.2), 2.8, 2.8, cap="bronze")
        p.box("royal_steel", (s * 4.4, 8.4, -4.0), (5.4, 5.0, 4.0), rot=(0, 0, s * 0.35), bevel=0.9)
        p.box("bronze", (s * 4.4, 8.6, -ANKLE + 0.7), (5.9, 5.4, 1.4), rot=(0, 0, s * 0.35), bevel=0.3)
    vine(p, [(-6, -4, 1), (-9.2, -2, -2.4), (-11.4, 2.4, -4.6), (-14.0, 4.4, -5.8)], [1.4, 1.4, 1.0, 0.3], 8)
    vine(p, [(6, 2, 1), (9.0, 5, -2.4), (11.8, 7.4, -4.8), (13.4, 10, -5.8)], [1.2, 1.3, 0.9, 0.3], 8)
    tuft(p, (-3.0, -5.4, 1.4), 2.4, 0.3, 0.4, 0.7)


if __name__ == "__main__":
    build({"warden_body": body, "warden_bough_left": lambda p: branch(p, 1), "warden_bough_right": lambda p: branch(p, -1), "warden_lantern": lantern,
           "warden_arm_left": lambda p: upper_arm(p, 1), "warden_arm_right": lambda p: upper_arm(p, -1), "warden_hand_left": lambda p: forearm(p, 1), "warden_hand_right": lambda p: forearm(p, -1),
           "warden_leg_thigh": thigh, "warden_leg_shin": shin, "warden_leg_foot": foot}, worn=True)
