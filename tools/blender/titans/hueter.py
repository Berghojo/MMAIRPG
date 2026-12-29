"""The warden of the mire, an overgrown copper boiler on two legs, after docs/concept/titan_hueter.png."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from titan_kit import TAU, Vector, build  # noqa: E402

THIGH, SHIN, ANKLE = 24.0, 23.0, 6.0
HULL = 15.5


def tuft(p, at, size, lean=0.0, turn=0.0, hang=1.0):
    """A cushion of moss with hanging fronds."""
    x, y, z = at
    with p.at(at, (lean, 0, turn)):
        p.lathe("moss", (0, 0, 0), [(0, size * 0.5), (size * 0.62, size * 0.36), (size, 0.02 * size), (size * 0.9, -size * 0.3), (0, -size * 0.45)], segs=11, smooth=False)
        for k in range(7):
            a = TAU * k / 7
            c, s = math.cos(a), math.sin(a)
            r = size * (0.72 + 0.14 * math.sin(k * 2.4))
            long = size * (0.75 + 0.55 * abs(math.sin(k * 1.9 + x))) * hang
            p.tube("moss" if k % 2 else "moss_dark", [(c * r, s * r, 0.12 * size), (c * r * 1.28, s * r * 1.28, -long * 0.45), (c * r * 1.26, s * r * 1.26, -long)], [size * 0.32, size * 0.25, 0.08], 5, smooth=False)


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
    p.axle("rust", (0, 0, 0), 4.0, 21.0, cap="bronze")
    p.slab("rust", [(-5.5, 3.6, 3.6), (-4, 5.4, 5.2), (3, 7.0, 6.6), (9, 9.0, 8.4)], 0.8, 20)
    for s in (-1, 1):
        p.curve("rust", [(s * 5.0, -5.0, 6), (s * 5.4, -7.2, 1), (s * 8.4, -5.6, -1.6), (s * 11.5, -3.0, -0.4)], 1.4, 10)
        p.curve("rust", [(s * 2.2, -5.8, 6), (s * 2.4, -7.0, -3), (s * 1.2, -5.2, -8.5), (s * 0.2, -3.4, -4)], 0.9, 8)
    with p.at((0, 0, 22.0)):
        r = HULL
        p.lathe("verdigris", (0, 0, 0), [(0, -r * 0.98), (r * 0.48, -r * 0.9), (r * 0.8, -r * 0.62), (r * 0.99, -r * 0.2), (r * 1.02, r * 0.12), (r * 0.94, r * 0.46), (r * 0.72, r * 0.76), (r * 0.5, r * 0.9), (0, r * 0.92)], segs=36)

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
                p.sheet("verdigris", lambda u, v, a=a: shell(a + (u - 0.5) * 0.42 + 0.3, 0.75 - 1.05 * v, 0.7), 4, 6, -0.6, None, "rust", 0.5)
        eye(p, r)
        maw(p, shell)
        for s in (-1, 1):
            rot = (0, math.pi / 2, 0)
            for x, rr, w in ((r - 2.5, 10.2, 6.0), (r + 2.0, 8.8, 3.6)):
                p.cyl("verdigris", (s * x if s > 0 else -x - w, 0, 2.6), rr, rr, w, segs=28, rot=rot)
                p.torus_ring("bronze", (s * (x + w), 0, 2.6), rr, 0.95, segs=32, tube_segs=6, rot=rot)
            p.cyl("rust", (s * (r + 4) if s > 0 else -r - 8.4, 0, 2.6), 6.6, 6.0, 4.4, segs=22, rot=rot)
        crown(p, r)
        roots(p, r, shell)


def maw(p, shell):
    """The boiler has burst open below the eye: torn plate edges like teeth around an amber gullet."""
    p.sheet("amber", lambda u, v: shell((u - 0.5) * 1.5, -0.44 - 0.42 * v * (1 - 0.7 * abs(2 * u - 1) ** 2) + 0.06, 0.35), 14, 5, -0.3)
    for k in range(9):
        a = (k - 4) * 0.185
        away = (abs(k - 4) / 4) ** 2
        for b, way, long in ((-0.36 - 0.02 * away, -1, 0.30 - 0.10 * away), (-0.90 + 0.26 * away, 1, 0.24 - 0.08 * away)):
            root, tip = Vector(shell(a, b, 0.7)), Vector(shell(a * 0.96, b + way * long, 2.0))
            p.spike("bone" if k % 3 else "rust", tuple(root), tuple(tip), 1.35 - 0.3 * away, None, 5)
    for b, bend in ((-0.35, -0.03), (-0.93, 0.28)):
        line = [shell((k / 14 - 0.5) * 1.62, b + bend * abs(2 * k / 14 - 1) ** 2, 1.1) for k in range(15)]
        p.tube("bark", line, [1.3 + 0.3 * math.sin(k * 1.9) for k in range(15)], 8)


def eye(p, r):
    """The lamp eye with its grating and heavy brow."""
    with p.at((0, -r * 0.86, 3.2), (-0.08, 0, 0)):
        rot = (math.pi / 2, 0, 0)
        p.cyl("verdigris", (0, 1.0, 0), 9.4, 8.6, 4.6, segs=32, rot=rot)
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

        p.sheet("verdigris", brow, 16, 5, 1.0, None, "bronze", 1.1)
        for s in (-1, 1):
            p.sheet("rust", lambda u, v, s=s: (s * (9.6 * u - 0.4), -6.6 + 3.0 * u * u - 1.4 * v, 2.2 + 5.6 * u + 4.4 * (1 - v) * (1 - 0.3 * u)), 7, 4, 1.0 * s, None, "bronze", 0.9)


def crown(p, r):
    """Lid, hand wheel and steam pipes on top of the boiler."""
    p.lathe("bronze", (0, 1, r * 0.86), [(8.6, 0), (8.8, 1.4), (7.8, 1.8), (7.6, 3.0), (0, 3.4)], segs=28, smooth=False)
    p.lathe("rust", (0, 1, r * 0.86 + 3), [(3.4, 0), (3.4, 2.8), (4.0, 3.0), (4.0, 4.0), (1.2, 4.4), (1.0, 8.4), (0, 8.4)], segs=18, smooth=False)
    z = r * 0.86 + 11
    p.torus_ring("bronze", (0, 1, z), 5.0, 0.75, segs=30, tube_segs=7)
    for k in range(5):
        a = TAU * k / 5
        p.beam("bronze", (0, 1, z), (math.cos(a) * 4.8, 1 + math.sin(a) * 4.8, z), 0.8, 0.6)
    p.lathe("gold", (0, 1, z), [(0, 0.9), (1.1, 0.7), (1.1, -0.7), (0, -0.9)], segs=12, smooth=False)
    for s, h, out in ((-1, 6.5, 6.5), (1, 9.0, 7.0)):
        x = s * 7.0
        p.curve("rust", [(x, 2, r * 0.78), (x, 2, r * 0.8 + h), (x + s * out * 0.55, 1.0, r * 0.8 + h + 2.4), (x + s * out, 0, r * 0.8 + h - 0.5), (x + s * out, -0.2, r * 0.42)], 1.7, 12)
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
        p.curve("bark", [(0, 0, 0), (7, -1, 5.0), (15, -2, 9.5), (23, -3, 11.5), (30, -4, 11.0)], [3.0, 2.6, 2.2, 1.8, 1.4], 10)
        p.curve("bark", [(17, -2.2, 10.2), (21, -3.0, 15.4), (27, -4.0, 17.4), (32.5, -4.6, 14.6), (34.0, -4.8, 9.6), (33.0, -4.8, 7.8)], [1.5, 1.4, 1.3, 1.2, 0.9, 0.3], 9)
        p.curve("bark", [(2, 0, 3), (9, -2.6, 8.4), (17, -1.0, 11.6), (24, -3.6, 13.6)], [1.2, 1.1, 0.9, 0.3], 7)
        for points, thick in (([(8, -1, 7), (6, -3, 13), (9, -4, 18), (7, -5, 23)], 1.5), ([(14, -2, 10), (15, -4, 16), (12.5, -6, 20)], 1.1), ([(22, -3, 12), (26, -5, 8), (27, -8, 4)], 1.1), ([(4, 0, 3), (8, 4, 9), (7, 8, 15)], 1.3), ([(27, -4, 17), (30, -4, 21), (28.6, -5, 25)], 0.9)):
            p.horn("bark", points, thick, None)
        for x, z, size in ((8, 7, 4.8), (4, 4, 5.2), (24, 13, 3.4), (13, 10, 3.4), (18.5, 12.4, 2.8), (26, 18.2, 2.0), (31, 11.8, 1.8)):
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
        p.axle("rust", (0, 0, 0), 5.0, 8.0, cap="bronze")
        with p.along((0, 0, 0), ELBOW):
            n = Vector(ELBOW).length
            p.lathe("verdigris", (0, 0, 0), [(0, -5.0), (5.4, -3.2), (6.6, 0), (6.8, 3.4), (6.0, 4.4), (0, 4.4)], segs=22)
            ring(p, 3.4, 6.6, 1.9, 0.8, 10)
            p.tube("steel", [(0, 0, 3), (0, 0, n)], 2.6, 14)
            for x, y in ((-3.2, -1.6), (3.2, -1.6), (0, 3.6)):
                p.tube("rust", [(x, y, 3), (x, y, n)], 1.0, 9)
            ring(p, n * 0.62, 4.2, 2.0, 0.9, 8)
        p.curve("bark", [(-3, -4, 5), (3.5, -6.5, -1), (7.5, -5.5, -8), (12, -6, -13), (13, -3, -18)], [1.4, 1.5, 1.3, 1.2, 0.8], 8)
        p.curve("bark", [(0, 4, 6), (7.5, 2.5, 0), (13.5, 1.5, -7), (17.5, -2, -13)], [1.3, 1.3, 1.1, 0.7], 8)
        for at, tip in (((3.0, -1.0, 5.6), (9.5, -3.0, 14.0)), ((-1.0, 3.0, 6.0), (2.0, 6.0, 15.0)), ((6.0, -3.0, 1.0), (15.0, -6.0, 5.0)), ((9.0, 0.0, -6.0), (18.0, 0.5, -2.0))):
            p.horn("bark", [at, tuple((Vector(at) + Vector(tip)) / 2 + Vector((1.2, 0, -0.8))), tip], 1.7, None)
        for at, size in (((8.0, 0.6, -2.4), 4.2), ((0, -1.5, 6.6), 6.0), ((4.5, -2.0, 4.0), 4.0), ((-3.4, -2.6, 5.0), 3.6), ((11.5, -1.5, -7.0), 3.0)):
            tuft(p, at, size, 0.3, at[0], 1.3)
        for at, long in (((3.0, -6.5, 1.0), 8), ((7.5, -5.0, -3.0), 9), ((-2, -6, 2), 7)):
            fronds(p, at, long, 5)


def forearm(p, s):
    """Flared forearm with a three-fingered hand; the origin is the elbow."""
    with p.side(s):
        p.lathe("verdigris", (0, 0, 0), [(0, 3.4), (4.6, 2.6), (6.0, 0), (6.8, -5.0), (6.2, -7.4), (0, -7.4)], segs=24)
        ring(p, -5.6, 6.6, 2.2, 0.9, 12)
        ring(p, 1.0, 5.6, 1.4, 0.7, 0)
        p.tube("steel", [(0, 0, -7), (0, 0, -14.5)], 3.0, 14)
        for k in range(4):
            a = TAU * (k + 0.5) / 4
            p.tube("rust", [(math.cos(a) * 4.0, math.sin(a) * 4.0, -7), (math.cos(a) * 4.0, math.sin(a) * 4.0, -14.5)], 1.0, 8)
        p.lathe("verdigris", (0, 0, 0), [(0, -13), (5.2, -13.2), (6.4, -16), (7.0, -22), (6.0, -23.4), (0, -23.4)], segs=24)
        ring(p, -14.4, 5.6, 2.0, 0.9, 10)
        ring(p, -21.8, 6.8, 1.6, 0.6, 10)
        p.slab("rust", [(-22, 4.6, 5.6), (-26, 4.4, 6.0), (-29, 3.4, 5.0)], 0.6, 14)
        for y, turn in ((-4.2, 0.18), (0.2, 0.0), (4.4, -0.18)):
            q, angle = Vector((1.2, y, -28.0)), -0.25
            for k, (long, wide) in enumerate(((6.4, 4.0), (5.2, 3.7), (3.8, 3.2))):
                d = Vector((math.sin(angle), turn, -math.cos(angle)))
                n = q + d * long
                p.axle("rust", tuple(q), 1.7, 3.6, "Y", "bronze")
                p.beam("verdigris", tuple(q + d * 1.0), tuple(n - d * 0.5), wide, wide * 0.92)
                p.beam("bronze", tuple(n - d * 1.4), tuple(n - d * 0.4), wide + 0.5, wide * 0.92 + 0.5)
                q, angle = n, angle - 0.55
            p.spike("bone", tuple(q - d * 0.4), tuple(q + d * 4.4 + Vector((-1.0, 0, 0))), 1.45, "bronze", 5)
        q, angle = Vector((-2.4, -6.4, -23.0)), -0.35
        for long, wide in ((5.4, 3.6), (5.0, 3.3), (3.4, 2.7)):
            d = Vector((-0.2 + math.sin(angle) * 0.4, -0.45 - 0.3 * math.cos(angle * 2), -0.85)).normalized() if angle > -0.6 else Vector((-0.35, 0.05, -0.95)).normalized()
            n = q + d * long
            p.axle("rust", tuple(q), 1.6, 3.2, "Y", "bronze")
            p.beam("verdigris", tuple(q + d), tuple(n - d * 0.4), wide, wide)
            p.beam("bronze", tuple(n - d * 1.3), tuple(n - d * 0.3), wide + 0.5, wide + 0.5)
            q, angle = n, angle - 0.35
        p.spike("bone", tuple(q - d * 0.4), tuple(q + d * 4.0), 1.3, "bronze", 5)
        for at, tip in (((6.4, 0, -3), (14.0, -1, -0.5)), ((6.6, 1, -16), (14.5, 1, -12.5)), ((6.6, -2, -21), (13.5, -4, -19))):
            p.horn("bark", [at, tuple((Vector(at) + Vector(tip)) / 2 + Vector((0, 0, -0.9))), tip], 1.5, None)
        p.curve("bark", [(4, -3, 5), (8.6, -3, -2), (8.0, -2, -10), (9.2, 0, -17), (8.0, 1.5, -26)], [1.3, 1.5, 1.2, 1.2, 0.4], 8)
        p.curve("bark", [(6, 3, 3), (10.0, 2, -5), (9.0, 3, -13), (8.8, 0, -21)], [1.1, 1.3, 1.0, 0.4], 8)
        p.curve("bark", [(-1, -6, 2), (4, -8.2, -5), (8, -5.6, -11), (6, -7.4, -19)], [1.0, 1.1, 1.0, 0.3], 7)
        for at, size in (((5.4, 1.0, -13.4), 4.2), ((2.0, 3.6, 2.4), 4.6), ((2.5, -2.4, 3.2), 5.4), ((6.5, -2.5, 0.4), 3.4), ((4.0, -6.0, -15.0), 2.6)):
            tuft(p, at, size, 0.4, at[0], 1.3)
        for at, long in (((9.6, -3.5, -3.0), 9), ((9.8, 0, -12), 8), ((5.5, -7.8, -4.0), 6)):
            fronds(p, at, long, 5)


def thigh(p):
    p.axle("rust", (0, 0, 0), 4.6, 9.0, cap="bronze")
    p.lathe("verdigris", (0, 0, 0), [(0, 6.4), (5.4, 5.4), (7.6, 2.4), (7.8, -5.6), (6.6, -7.2), (0, -7.2)], segs=22)
    ring(p, 3.4, 7.0, 2.0, 0.8, 12)
    ring(p, -5.4, 7.4, 2.4, 0.9, 12)
    p.tube("steel", [(0, 0, -7), (0, 0, -THIGH)], 3.2, 16)
    for x, y in ((-4.6, -2.4), (4.6, -2.4), (-3.6, 4.0), (3.6, 4.0)):
        p.tube("rust", [(x, y, -6), (x * 0.9, y * 0.9, -THIGH + 1)], 1.35, 9)
    p.curve("bark", [(-4, -5, 6), (-9.0, -4.4, 0), (-9.4, -3, -8), (-6.4, -5.4, -16), (-8.0, -2, -THIGH)], [1.4, 1.5, 1.3, 1.1, 0.6], 8)
    p.curve("bark", [(-6, 1, 6), (-10.4, 0, -4), (-8.6, 2, -14), (-8.8, 1, -THIGH + 2)], [1.1, 1.2, 1.0, 0.5], 7)
    for at, size in (((-4.6, -4.4, 4.6), 4.8), ((3.6, -5.4, 4.0), 4.4), ((-7.4, 1.0, 1.4), 4.2)):
        tuft(p, at, size, 0.5, at[0], 1.4)
    p.horn("bark", [(-6.8, -3.0, 2.0), (-11.0, -5.0, 4.6), (-13.0, -7.0, 10.0)], 1.5, None)
    for at, long in (((3.4, -7.4, 2.0), 9), ((-9.4, -5, -2), 8), ((-10.2, -1, -7), 9)):
        fronds(p, at, long, 5)


def shin(p):
    rot = (0, math.pi / 2, 0)
    p.cyl("verdigris", (-6.6, 0, 0), 5.6, 5.6, 13.2, segs=26, rot=rot)
    for x in (-6.8, -2.6, 2.6, 6.8):
        p.torus_ring("bronze", (x, 0, 0), 5.5, 0.75, segs=28, tube_segs=6, rot=rot)
    for s in (-1, 1):
        p.cyl("bronze", (6.6 if s > 0 else -8.0, 0, 0), 3.2, 3.2, 1.4, segs=20, rot=rot)
        p.cyl("rust", (8.0 if s > 0 else -9.0, 0, 0), 1.7, 1.7, 1.0, segs=14, rot=rot)
    p.box("bronze", (0, -5.6, -0.4), (5.6, 1.4, 6.4), bevel=0.4)
    p.slab("verdigris", [(-3.5, 5.4, 5.0), (-6.5, 5.2, 4.8), (-12, 5.6, 5.6), (-18, 7.8, 8.0), (-20.6, 8.8, 9.2)], 0.62, 22)
    p.slab("bronze", [(-4.6, 6.0, 5.6), (-6.6, 6.0, 5.6)], 0.62, 22, False)
    p.slab("bronze", [(-18.4, 8.8, 9.2), (-21.0, 9.8, 10.2)], 0.62, 22, False)
    for x in (-3.4, 3.4):
        p.beam("bronze", (x, -5.2, -6), (x * 1.5, -8.4, -19), 0.8, 0.8)
    for k in range(6):
        p.box("gold", ((k - 2.5) * 2.8, -10.0 + 0.2 * abs(k - 2.5), -19.7), (0.8, 0.8, 0.8), bevel=0.2)
    p.tube("rust", [(0, 0, -20), (0, 0, -SHIN - 1)], 5.0, 16)
    p.curve("bark", [(-7.6, -2, 2), (-6.6, -6.4, -6), (0.5, -8.0, -11), (6.6, -7.4, -9), (8.4, -3, -5)], [1.0, 1.4, 1.4, 1.1, 0.5], 8)
    p.curve("bark", [(-8.4, 1, 0), (-8.6, -3, -9), (-6.8, -8.6, -15), (-9.6, -7.4, -22), (-12.0, -5, -26)], [1.2, 1.5, 1.4, 1.2, 0.5], 8)
    p.curve("bark", [(7.6, 3, -3), (8.0, 0, -12), (9.8, -3, -18), (11.0, -1, -25)], [0.9, 1.2, 1.2, 0.5], 8)
    p.horn("bark", [(-3.4, -6.4, 1.0), (-4.4, -10.4, 3.4), (-3.8, -12.6, 8.4)], 1.4, None)
    p.horn("bark", [(3.4, -6.4, 0.0), (4.6, -10.0, 1.6), (4.4, -12.0, 5.8)], 1.2, None)
    for at, size in (((3.4, -5.0, 4.6), 3.8), ((-4.0, 1.0, 5.6), 3.8), ((5.4, -6.2, -15.0), 3.2), ((-3.5, -7.4, -9.5), 3.0), ((-6.8, -7.6, -14.5), 2.2)):
        tuft(p, at, size, 0.6, at[0], 1.1)
    for at, long in (((7.6, -5.4, -4), 7), ((-8.6, -4.8, -10), 6), ((2.4, -8.4, -11), 6)):
        fronds(p, at, long, 4)


def foot(p):
    p.tube("rust", [(0, 0, 1.5), (0, 0, -2.5)], 5.2, 18)
    ring(p, -1.6, 5.4, 1.6, 0.8, 0)
    p.slab("verdigris", [(-1.8, 6.4, 6.2, -0.4), (-3.4, 7.8, 7.6, -0.8), (-ANKLE, 8.0, 7.8, -0.8)], 0.6, 22)

    def instep(u, v):
        a = (u - 0.5) * 2.5
        r = 7.6 + 4.6 * v
        return (math.sin(a) * r, -0.6 - math.cos(a) * r, -1.3 - 1.7 * v)

    p.sheet("verdigris", instep, 12, 3, 1.0, None, "bronze", 1.1)
    for a, w, reach in ((-0.98, 5.0, 14.4), (-0.34, 5.6, 16.4), (0.34, 5.6, 16.4), (0.98, 5.0, 14.4)):
        with p.at((0, -0.6, 0), (0, 0, a)):
            rings = [[(-w / 2, y, -ANKLE), (w / 2, y, -ANKLE), (w / 2, y, t - 1.0), (w / 2 - 1.1, y, t), (-w / 2 + 1.1, y, t), (-w / 2, y, t - 1.0)] for y, t in ((-8.4, -1.7), (-11.4, -1.9), (-reach + 1.4, -2.9), (-reach, -4.2))]
            p.loft("verdigris", rings, smooth=False)
            for y, t in ((-9.6, -1.75), (-reach + 0.8, -3.3)):
                p.beam("bronze", (-w / 2 - 0.2, y, t - 0.8), (w / 2 + 0.2, y, t - 0.8), 0.9, 1.6)
            p.spike("bone", (0, -reach + 0.5, -4.2), (0, -reach - 4.2, -ANKLE + 0.1), 1.5, "bronze", 5)
            p.box("bronze", (0, (-reach - 8) / 2, -ANKLE + 0.7), (w + 0.6, reach - 7.4, 1.4), bevel=0.3)
    for s in (-1, 1):
        p.axle("rust", (s * 7.6, 3.2, -3.2), 2.8, 2.8, cap="bronze")
        p.box("verdigris", (s * 4.4, 8.4, -4.0), (5.4, 5.0, 4.0), rot=(0, 0, s * 0.35), bevel=0.9)
        p.box("bronze", (s * 4.4, 8.6, -ANKLE + 0.7), (5.9, 5.4, 1.4), rot=(0, 0, s * 0.35), bevel=0.3)
    p.curve("bark", [(-6, -4, 1), (-9.2, -2, -2.4), (-11.4, 2.4, -4.6), (-14.0, 4.4, -5.8)], [1.4, 1.4, 1.0, 0.3], 8)
    p.curve("bark", [(6, 2, 1), (9.0, 5, -2.4), (11.8, 7.4, -4.8), (13.4, 10, -5.8)], [1.2, 1.3, 0.9, 0.3], 8)
    tuft(p, (-3.0, -6.6, -1.0), 2.0, 0.3, 0.4, 0.7)


if __name__ == "__main__":
    build({"warden_body": body, "warden_bough_left": lambda p: branch(p, 1), "warden_bough_right": lambda p: branch(p, -1), "warden_lantern": lantern,
           "warden_arm_left": lambda p: upper_arm(p, 1), "warden_arm_right": lambda p: upper_arm(p, -1), "warden_hand_left": lambda p: forearm(p, 1), "warden_hand_right": lambda p: forearm(p, -1),
           "warden_leg_thigh": thigh, "warden_leg_shin": shin, "warden_leg_foot": foot})
