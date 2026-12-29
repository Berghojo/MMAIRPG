"""The sky admiral on their hovering command barge, after docs/concept/titan_admiral.png."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from titan_kit import TAU, Vector, build, lerp  # noqa: E402

DECK = [(-39, 13.5), (-36, 16.0), (-26, 19.0), (-10, 21.6), (6, 22.4), (18, 20.4), (28, 15.0), (35, 7.8), (39, 1.8)]


def half_deck(y):
    """Half the deck's width; y runs from the stern (-39) to the bow (39)."""
    return lerp(DECK, y)


def sheer(y):
    """The deck line rises towards the bow."""
    return 0.0 if y < 14 else 7.0 * ((y - 14) / 25) ** 2.2


def barge(p):
    """Hull, deck, railing and wheelhouse; the origin lies on the deck, the bow points to -Y."""
    ys = [-39, -36, -31, -26, -18, -10, -2, 6, 12, 18, 23, 28, 32, 35, 37.5, 39]

    def hull(u, v):
        t = u * (len(ys) - 1)
        i = min(len(ys) - 2, int(t))
        y = ys[i] + (ys[i + 1] - ys[i]) * (t - i)
        a = (v * 2 - 1) * math.pi / 2
        w, top = half_deck(y), sheer(y) - 0.4
        deep = lerp([(-39, 5.5), (-34, 8.0), (-20, 10.5), (4, 11.5), (22, 10.0), (32, 8.5), (39, 6.5)], y)
        c = abs(math.cos(a)) ** 0.62
        x = math.copysign(abs(math.sin(a)) ** 0.62, a) * w * (1.0 - 0.10 * c)
        return (x, -y, top - deep * c)

    p.sheet("black_iron", hull, 40, 22, -0.8)
    for y in (-33, -24, -13, -2, 9, 19, 27):
        line = []
        u = next(i + (y - ys[i]) / (ys[i + 1] - ys[i]) for i in range(len(ys) - 1) if ys[i] <= y <= ys[i + 1]) / (len(ys) - 1)
        for k in range(21):
            q = Vector(hull(u, k / 20))
            line.append(q + Vector((q.x * 0.03, 0, -0.5 * (1 - abs(k / 10 - 1)))))
        p.tube("bronze", line, 0.75, 6)
    for level, thick in ((0.0, 1.15), (0.17, 0.6)):
        for s in (0, 1):
            v = level if s == 0 else 1 - level
            line = [Vector(hull(k / 40, v)) for k in range(41)]
            p.tube("gold" if level == 0 else "bronze", [q + Vector((math.copysign(0.5, q.x), 0, 0.3 if level == 0 else 0)) for q in line], thick, 7)
    p.tube("gold", [Vector(hull(0, k / 16)) + Vector((0, 0.5, 0)) for k in range(17)], 0.9, 6)
    for z_over, mat, inset in ((0.25, "planks_dark", 0.8),):
        p.sheet(mat, lambda u, v: ((2 * u - 1) * (half_deck(-39 + 75.5 * v) - inset), 39 - 75.5 * v, sheer(-39 + 75.5 * v) + z_over), 12, 30, 0.4)
    for r, w in ((13.0, 0.35), (11.6, 0.2), (5.4, 0.3)):
        p.lathe("bronze", (0, -3, 0.2), [(r - w, 0.3), (r - w, 0.62), (r + w, 0.62), (r + w, 0.3)], segs=44, smooth=False)
    for k in range(8):
        a = TAU * k / 8
        long, wide = (11.6, 1.5) if k % 2 == 0 else (8.0, 1.0)
        c, s = math.cos(a), math.sin(a)
        tip, l, r = (c * long, s * long - 3, 0.66), (c * 2.6 - s * wide, s * 2.6 + c * wide - 3, 0.66), (c * 2.6 + s * wide, s * 2.6 - c * wide - 3, 0.66)
        p.loft("gold", [[(0, -3, 0.95), r, tip], [(0, -3, 0.6), (r[0], r[1], 0.5), (tip[0], tip[1], 0.5)]], smooth=False)
        p.loft("black_iron", [[(0, -3, 0.95), tip, l], [(0, -3, 0.6), (tip[0], tip[1], 0.5), (l[0], l[1], 0.5)]], smooth=False)
    railing(p)
    cannons(p)
    bow(p, hull)
    wheelhouse(p)
    for s in (-1, 1):
        for y, z, w in ((14, -4.6, 5.4), (-3, -5.4, 7.6), (-19, -4.0, 4.2)):
            with p.at((s * (half_deck(y) - 0.5), -y, z), (0, 0, s * math.pi / 2)):
                p.box("bronze", (0, 0, 0), (w + 1.6, 1.6, 4.6), bevel=0.35)
                p.box("amber", (0, -0.75, 0), (w, 0.5, 3.0))
                for k in range(int(w / 1.3) + 1):
                    p.box("black_iron", (-w / 2 + k * w / int(w / 1.3), -1.05, 0), (0.42, 0.42, 3.2))
        for y in (-12, 4):
            line = [(s * half_deck(y) * 0.62, -y + d, -9.4) for d in (-5, -3, -1, 1, 3, 5)]
            for a, b in zip(line[::2], line[1::2]):
                p.tube("bronze", [a, b], 1.5, 10)


def cannons(p):
    """Broadside guns under the rail and the harpoon racks beside the wheelhouse."""
    for s in (-1, 1):
        for y in (-29, -12, 5, 21):
            x = s * (half_deck(y) + 0.4)
            with p.at((x, -y, sheer(y) - 2.2), (0, 0, s * math.pi / 2)):
                p.box("black_iron", (0, 0.6, 0), (5.0, 1.6, 4.6), bevel=0.35)
                p.torus_ring("gold", (0, -0.4, 0), 2.0, 0.4, segs=18, tube_segs=5, rot=(math.pi / 2, 0, 0))
                p.tube("black_iron", [(0, 0.5, 0), (0, -3.0, 0.1), (0, -6.6, 0.3), (0, -8.0, 0.35)], [1.9, 1.7, 1.35, 1.75], 14)
                p.cyl("ember", (0, -7.95, 0.35), 1.05, 1.05, 0.25, segs=14, rot=(math.pi / 2, 0, 0))
                for d in (-1.6, -4.4):
                    p.tube("bronze", [(0, d - 0.35, 0.1), (0, d + 0.35, 0.1)], 2.0, 14)
        for k in range(3):
            foot = Vector((s * (9.6 + 2.6 * k), 24.0 + 2.0 * k, 0.4))
            tip = foot + Vector((s * (3.0 + 2.5 * k), 4.0, 46.0 - 6.0 * k))
            p.tube("bronze", [foot, tip], 0.6, 8)
            p.spike("steel", tuple(tip), tuple(tip + (tip - foot).normalized() * 8.0), 1.7, "gold")
            for w in (-1, 1):
                p.spike("steel", tuple(tip + Vector((0, 0, 2.0))), tuple(tip + Vector((w * 2.6, 0, -2.4))), 0.6, None)


def railing(p):
    posts = (-24, -15, -6, 3, 12, 20, 27)
    for s in (-1, 1):
        tops = []
        for k, y in enumerate(posts):
            x, z = s * (half_deck(y) - 1.0), sheer(y)
            p.box("black_iron", (x, -y, z + 2.2), (1.9, 1.9, 4.4), bevel=0.2)
            for h in (0.5, 4.3):
                p.box("bronze", (x, -y, z + h), (2.4, 2.4, 0.7), bevel=0.15)
            p.lathe("gold", (x, -y, z + 5.7), [(0, 1.3), (0.9, 0.9), (1.25, 0), (0.9, -0.9), (0.5, -1.2), (0, -1.2)], segs=12)
            tops.append((x, -y, z))
        for (x0, y0, z0), (x1, y1, z1) in zip(tops[:-1], tops[1:]):
            for h, w in ((3.5, 0.75), (1.1, 0.45)):
                p.beam("bronze", (x0, y0, z0 + h), (x1, y1, z1 + h), w, w)
            for k in range(1, 5):
                t = k / 5
                q = [a + (b - a) * t for a, b in zip((x0, y0, z0), (x1, y1, z1))]
                p.cyl("bronze", (q[0], q[1], q[2] + 1.1), 0.26, 0.26, 2.4, segs=6)


def bow(p, hull):
    """The raised stem with the anchor medal and acanthus scrolls."""
    p.spike("black_iron", (0, -36.0, -4.0), (0, -56.0, 1.0), 3.0, "gold")
    for s in (-1, 1):
        p.spike("black_iron", (s * 4.6, -33.0, -3.6), (s * 7.4, -47.0, -1.4), 1.9, "gold")
        p.chain("rust", [(s * 7.6, -30.6, 1.0), (s * 10.0, -31.6, -5.0), (s * 10.0, -31.4, -11.0)], 2.2, 0.42)
        p.anchor("rust", (s * 10.0, -31.4, -15.0), 9.0, 1.2, (0, 0, s * 0.5))
    p.curve("gold", [(0, -30, -8.6), (0, -36.5, -5.6), (0, -40.0, -0.4), (0, -41.8, 4.6), (0, -44.5, 8.6)], [1.4, 1.5, 1.5, 1.4, 0.4], 9)
    for s in (-1, 1):
        y = 29.5
        q = Vector((s * half_deck(y) * 0.98, -y, -1.6))
        with p.at(tuple(q + Vector((s * 0.6, -0.3, 0))), (0.16, 0, s * 1.02)):
            p.cyl("black_iron", (0, 0.6, 0), 4.0, 4.0, 1.2, segs=28, rot=(math.pi / 2, 0, 0))
            p.gear("gold", (0, 0, 0), 5.4, 14, 1.3, (0, 0, 0), 0)
            p.anchor("gold", (0, -0.9, 0), 5.6, 0.8)
        for k, (dy, dz, size) in enumerate(((-6.4, -1.6, 5.0), (-9.4, 0.8, 4.4), (-8.8, -4.0, 4.2), (-12.6, -1.4, 3.6), (-4.4, -4.6, 3.6))):
            y1 = y + dy
            at = Vector((s * (half_deck(y1) + 0.1), -y1, -1.4 + dz))
            tip = Vector((s * (half_deck(y1 - size) + 0.3), -(y1 - size), -1.4 + dz + (1.8 if k % 2 == 0 else -1.4)))
            mid = (at + tip) / 2 + Vector((s * 0.5, 0, 1.3 if k % 2 == 0 else -1.0))
            p.curve("gold", [at, mid, tip], [0.95, 0.75, 0.15], 6)


def wheelhouse(p):
    """Stern cabin with the lit arched window, lantern, funnel and flag mast."""
    with p.at((0, 28.5, 0)):
        p.box("black_iron", (0, 0.5, 6.0), (15.0, 13.0, 12.0), bevel=0.5)
        p.box("bronze", (0, 0.5, 0.8), (16.2, 14.2, 1.6), bevel=0.3)
        roof = [(math.cos(math.pi * k / 12) * 8.4, 12.0 + math.sin(math.pi * k / 12) * 6.4) for k in range(13)]
        p.loft("black_iron", [[(x, y, z) for x, z in roof] for y in (-6.4, 7.4)], smooth=False)
        for y in (-6.6, 0.5, 7.6):
            p.tube("bronze", [(x * 1.02, y, z + 0.2) for x, z in roof], 0.85, 6)
        for s in (-1, 1):
            p.box("bronze", (s * 7.6, -6.2, 6.0), (1.5, 1.5, 12.0), bevel=0.2)
            p.box("bronze", (s * 8.6, 0.5, 11.8), (1.4, 14.4, 1.1), bevel=0.2)
            for z in (3, 5, 7, 9):
                p.box("bronze", (s * 7.7, 1.0, z), (0.8, 6.4, 0.7), rot=(0, s * 0.4, 0))
            p.curve("bronze", [(s * 9.0, 5.0, 0.4), (s * 10.6, 5.0, 3.0), (s * 10.0, 4.6, 8.0), (s * 7.4, 4.0, 10.0)], 1.1, 9)
            p.curve("bronze", [(s * 7.0, -7.4, 1.6), (s * 10.2, -8.0, 1.8), (s * 11.6, -5.4, 2.4), (s * 10.8, -1.4, 1.0)], 0.9, 8)
        arch = [(-4.0, 2.2), (4.0, 2.2)] + [(math.cos(math.pi * k / 12) * 4.0, 7.6 + math.sin(math.pi * k / 12) * 4.0) for k in range(13)]
        p.loft("amber", [[(x, y, z) for x, z in arch] for y in (-6.3, -6.75)], smooth=False)
        p.tube("gold", [(x * 1.1, -6.9, 7.0 + (z - 7.0) * 1.08) for x, z in arch[1:] + arch[:2]], 0.7, 7)
        for x in (-2, 0, 2):
            p.beam("bronze", (x, -6.95, 2.2), (x, -6.95, 7.6 + math.sqrt(16 - x * x)), 0.35, 0.35)
        for z in (4.4, 6.8, 9.2):
            p.beam("bronze", (-3.8, -6.95, z), (3.8, -6.95, z), 0.35, 0.35)
        p.gear("gold", (0, -7.2, 14.6), 2.7, 10, 0.8, (0, 0, 0), 6)
        p.lathe("black_iron", (0, 1.5, 17.0), [(5.0, 0), (5.0, 2.6), (3.6, 3.6), (3.4, 6.4), (0, 6.4)], segs=18, smooth=False)
        p.lathe("bronze", (0, 1.5, 17.0), [(3.3, 6.0), (4.3, 6.1), (4.3, 7.2), (0, 7.4)], segs=18, smooth=False)
        p.lathe("bronze", (0, 1.5, 24.0), [(0.9, 0), (0.8, 19), (1.5, 19.4), (1.5, 20.4), (0.6, 20.8), (0.6, 22.4), (1.1, 23.2), (0, 25.2)], segs=12, smooth=False)
        p.lathe("bronze", (-6.4, 4.0, 13.0), [(1.2, 0), (1.2, 11.4), (1.8, 11.6), (1.8, 12.8), (1.0, 13.2), (0, 14.2)], segs=12, smooth=False)

        def flag(u, v):
            wave = math.sin(u * 6.5 + v * 1.2) * 1.5 * u
            return (0.7 + 13.5 * u, 1.5 + wave, 42.0 - 9.5 * v * (1 - 0.35 * u) - 5.0 * u + 0.8 * math.sin(u * 5))

        p.sheet("cloth_navy", flag, 16, 8, 0.35, None, "gold", 0.45)
        for s in (-1, 1):
            with p.at((6.6, 1.5 + math.sin(0.44 * 6.5 + 0.6) * 0.66 + s * 0.45, 35.6), (0, 0.32, 0)):
                p.anchor("gold", (0, 0, 0), 6.0, 0.4)
        p.curve("bronze", [(-7.4, -3, 10.5), (-10.0, -3, 14.0), (-12.6, -3, 14.2), (-12.8, -3, 12.6)], 0.75, 8)
        with p.at((-12.8, -3, 12.8)):
            p.lantern("amber", 9.5)


def engine(p):
    """A rotor drum with a glowing lantern underneath; turns around its own axis."""
    p.lathe("bronze", (0, 0, 0), [(8.0, -1.6), (9.0, -1.3), (9.4, 0), (9.0, 1.4), (8.0, 1.8), (7.6, 1.2), (7.6, -1.0)], segs=36, smooth=False)
    p.lathe("bronze", (0, 0, 0), [(8.1, -1.4), (7.6, -3.4), (5.4, -5.4), (4.4, -6.0), (4.2, -5.2), (6.8, -3.0), (7.4, -1.4)], segs=32, smooth=False)
    for k in range(10):
        a = TAU * k / 10
        c, s = math.cos(a), math.sin(a)
        p.loft("black_iron", [[(c * r - s * w, s * r + c * w, z - 0.2), (c * r + s * w, s * r - c * w, z + d), (c * r + s * w, s * r - c * w, z + d + 0.5), (c * r - s * w, s * r + c * w, z + 0.3)] for r, w, z, d in ((2.4, 0.8, 0.8, 0.8), (7.7, 1.8, 0.4, 1.0))], smooth=False)
    for k in range(4):
        a = TAU * k / 4 + 0.4
        p.box("gold", (math.cos(a) * 9.3, math.sin(a) * 9.3, 0), (1.6, 1.6, 3.8), rot=(0, 0, a), bevel=0.25)
    p.lathe("bronze", (0, 0, 0), [(3.4, 1.6), (3.4, 2.4), (2.6, 3.2), (0, 3.4)], segs=20, smooth=False)
    p.cyl("amber", (0, 0, -0.4), 2.5, 2.7, 2.2, segs=16)
    p.lathe("amber", (0, 0, 0), [(3.9, -5.6), (3.2, -8.6), (0, -8.8)], segs=16)
    for k in range(10):
        a = TAU * k / 10
        p.beam("bronze", (math.cos(a) * 4.1, math.sin(a) * 4.1, -5.6), (math.cos(a) * 3.3, math.sin(a) * 3.3, -8.8), 0.55, 0.55)
    p.lathe("bronze", (0, 0, 0), [(3.0, -8.4), (3.8, -8.6), (3.6, -9.8), (1.6, -10.6), (0.7, -11.2), (0, -12.0)], segs=20, smooth=False)


def outrigger(p):
    """Elbow pipe between hull and rotor drum, towards +X."""
    p.curve("bronze", [(-9.5, 0, 1.0), (-5.5, 0, 6.2), (-1.6, 0, 6.8), (0, 0, 5.4), (0, 0, 2.6)], 2.1, 14)
    for q in ((-6.6, 0, 5.0), (-1.4, 0, 6.8)):
        with p.at(q, (0, 0.9 if q[0] < -3 else 1.6, 0)):
            p.lathe("gold", (0, 0, 0), [(2.0, -0.8), (2.8, -0.7), (2.8, 0.7), (2.0, 0.8)], segs=18, smooth=False)
    p.box("bronze", (-9.6, 0, -1.4), (3.4, 6.0, 5.4), bevel=0.6)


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
    for s in (-1, 1):
        p.sheet("cloth_navy", lambda u, v, s=s: (s * (1.4 + 4.4 * u + 2.0 * v), -8.6 - 3.4 * v - 0.6 * math.sin(math.pi * u), 38 - 19.0 * v - 1.6 * (1 - u) * v), 5, 8, -0.6 * s, None, "gold", 1.0)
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
        for z in (42, 45, 48, 51):
            p.lathe("gold", (s * 2.6, -10.6 - (z - 42) * 0.02, z), [(0, 0.6), (0.6, 0.3), (0.6, -0.3), (0, -0.6)], segs=8)


def coat(p):
    """Open captain's coat: stiff lapels, long tails with anchors, plum lining."""

    def cape(u, v):
        a = 1.02 + (TAU - 2.04) * u
        side = abs(math.sin(a)) ** 1.4
        r = lerp([(0, 8.8), (0.18, 12.4), (0.45, 16.4), (0.75, 24.0), (1, 33.0)], v)
        wave = 1 + 0.085 * v * math.sin(a * 8 + 0.6) + 0.04 * v * math.sin(a * 17)
        z = 55.5 - (49.0 - 7.0 * side) * v + 1.8 * math.sin(a * 6) * v ** 3
        if v > 0.88:
            z += (v - 0.88) / 0.12 * max(0.0, 2.0 * math.sin(a * 17) + 1.8 * math.sin(a * 37 + 2))
        return (math.sin(a) * r * wave * (0.92 + 0.08 * side), -math.cos(a) * r * wave * (0.72 + 0.12 * v) + 1.0, z)

    p.sheet("cloth_navy", cape, 64, 16, 0.6, "cloth_plum", "gold", 1.2)
    p.tube("gold", [Vector(cape(k / 60, 0.9)) * 1.012 for k in range(61)], 0.5, 5)
    for u, size in ((0.055, 8.4), (0.945, 8.4), (0.2, 7.4), (0.8, 7.4), (0.36, 7.4), (0.64, 7.4)):
        q, ahead, down = Vector(cape(u, 0.76)), Vector(cape(u + 0.01, 0.76)), Vector(cape(u, 0.79))
        n = (ahead - q).cross(down - q).normalized()
        n = n if n.dot(Vector((q.x, q.y - 1, 0))) > 0 else -n
        p.anchor("gold", tuple(q + n * 0.6), size, 0.6, (-math.asin(max(-1, min(1, n.z))), 0, math.atan2(n.x, -n.y)))
    for s in (-1, 1):
        def tail(u, v, s=s):
            return (s * lerp([(0, 7.2), (0.4, 8.6), (1, 13.0)], v) + s * (u - 0.5) * (4.6 + 4.2 * v), -8.0 - 6.4 * v ** 1.1 + 1.6 * u, 54.0 - 38.0 * v - 3.0 * (1 - abs(2 * u - 1)) * v ** 5)

        p.sheet("cloth_navy", tail, 6, 14, 0.7 * s, "cloth_plum", "gold", 1.2)
        q = Vector(tail(0.5, 0.82))
        p.anchor("gold", (q.x, q.y - 0.7, q.z), 7.6, 0.7, (0.16, 0, s * 0.3))
        for v in (0.34, 0.5):
            q = Vector(tail(0.5, v))
            p.lathe("gold", (q.x, q.y - 0.6, q.z), [(0, 0.8), (0.9, 0), (0, -0.8)], segs=10)
        p.sheet("cloth_navy", lambda u, v, s=s: (s * (3.0 + 4.6 * u + 1.0 * v), -5.6 + 5.8 * u - 1.4 * v * (1 - u) - 0.6, 55.0 + 6.4 * v - 1.0 * u), 6, 4, 0.7 * s, "cloth_plum", "gold", 0.8)
        p.sheet("leather_brown", lambda u, v, s=s: (s * (8.6 - 14.5 * v) + u * 1.8, -8.6 - 2.2 * math.sin(math.pi * v) - 0.6, 53.4 - 14.0 * v + u * 1.0), 2, 10, -0.5, None, "bronze", 0.4) if s > 0 else None
    p.chain("gold", [(-8.6, -8.8, 52.6), (-7.6, -11.4, 46.0), (-3.6, -12.4, 43.0), (1.6, -12.2, 45.0), (4.4, -10.8, 50.6)], 2.5, 0.55)
    p.chain("gold", [(-8.8, -9.0, 53.4), (-5.0, -11.8, 49.0), (-0.4, -11.8, 48.6), (4.4, -10.8, 51.0)], 2.0, 0.42)
    with p.at((4.8, -10.8, 51.6), (0.35, 0, 0.3)):
        p.cyl("bronze", (0, 0.3, 0), 2.5, 2.5, 0.9, segs=22, rot=(math.pi / 2, 0, 0))
        p.gear("gold", (0, -0.6, 0), 2.7, 12, 0.6, (0, 0, 0), 0)
        p.anchor("gold", (0, -0.8, 0), 2.8, 0.5)


def head(p):
    """The bearded old captain with the bicorne; the origin is the neck."""
    with p.at((0, -1.0, -0.6), (0.10, 0, 0), 1.18):
        captain(p)


def captain(p):
    p.tube("skin_old", [(0, 0.6, -2.5), (0, 0, 2.6)], [2.7, 2.5], 14)
    with p.at((0, -0.2, 5.0)):
        z = 9.6
        p.head_form("skin_old", z, [(0, -0.03, 0.045, 0.1, 0.10), (0, -0.085, 0.07, 0.035, 0.045), (0, 0.075, 0.24, 0.035, 0.035), (-0.12, 0.02, 0.06, 0.035, -0.055), (0.12, 0.02, 0.06, 0.035, -0.055),
                                    (-0.17, -0.07, 0.07, 0.06, 0.03), (0.17, -0.07, 0.07, 0.06, 0.03), (0, -0.2, 0.1, 0.03, 0.02), (0, 0.2, 0.28, 0.1, 0.02)], 44, 34)
        for s in (-1, 1):
            p.lathe("amber", (s * 1.25, -3.62, 0.16), [(0, 0.42), (0.66, 0), (0, -0.42)], segs=10)
            p.sheet("skin_old", lambda u, v, s=s: (s * (0.15 + 3.1 * u), -4.7 + 1.5 * u * u - 0.35 * v, 0.55 + 0.75 * u + 1.0 * (1 - v)), 5, 2, 0.5 * s)
            p.curve("hair_white", [(s * 0.35, -5.1, 0.75), (s * 1.3, -5.0, 1.35), (s * 2.6, -4.1, 1.9), (s * 3.9, -3.0, 2.6)], [0.42, 0.62, 0.5, 0.08], 6)
            p.curve("hair_white", [(s * 0.1, -5.0, -1.5), (s * 1.2, -4.9, -1.9), (s * 2.6, -4.3, -3.0), (s * 3.6, -4.2, -4.8)], [0.4, 0.62, 0.5, 0.12], 7)
            p.lathe("skin_old", (s * 3.5, 0.2, -0.2), [(0, 1.2), (0.6, 0.6), (0.6, -0.5), (0, -1.1)], segs=8)
        for row, (y0, z0, n, spread, long, thick) in enumerate(((-2.7, -2.4, 9, 3.4, 8.6, 1.15), (-3.6, -2.9, 7, 2.6, 10.6, 1.1), (-4.2, -3.2, 5, 1.7, 12.0, 0.95))):
            for k in range(n):
                u = (k / (n - 1)) * 2 - 1
                x = u * spread
                back = 1.8 * u * u
                bend = 0.55 * math.sin(k * 2.1 + row)
                l = long * (1 - 0.34 * u * u) + 0.8 * math.sin(k * 1.7 + row * 2)
                p.curve("hair_white", [(x, y0 + back, z0 + 1.4 * u * u), (x * 1.12 + bend, y0 + back - 1.1, z0 - l * 0.35), (x * 0.9 - bend, y0 + back - 1.4, z0 - l * 0.7), (x * 0.5 + bend * 0.6, y0 + back - 1.0, z0 - l)], [thick * 0.8, thick, thick * 0.75, 0.12], 7, 3)
        for k in range(9):
            a = 1.35 + (TAU - 2.7) * k / 8
            q = (math.sin(a) * 3.7, -math.cos(a) * 4.0)
            p.curve("hair_white", [(q[0] * 0.95, q[1] * 0.95, 2.4), (q[0] * 1.08, q[1] * 1.08, -0.6), (q[0] * 1.2, q[1] * 1.16, -4.0), (q[0] * 1.05, q[1] * 1.1, -6.4)], [1.0, 1.15, 0.9, 0.15], 7, 3)
        hat(p)


def hat(p):
    with p.at((0, 0, 3.0), (-0.10, 0, 0)):
        p.lathe("cloth_navy", (0, 0.2, 0), [(4.5, -0.6), (4.7, 1.0), (4.4, 3.2), (2.8, 4.6), (0, 5.0)], segs=26)

        def brim(u, v, front):
            a = (u - 0.5) * math.pi
            tip = abs(math.sin(a)) ** 1.8
            x = math.sin(a) * (4.8 + 5.6 * v * (0.35 + 0.65 * tip))
            y = -math.cos(a) * (4.4 + 2.2 * v)
            z = -0.4 + v * (6.4 - 3.6 * tip) * (1.0 if front else 0.86) + 2.4 * tip * v ** 3
            return (x, y if front else -y, z)

        p.sheet("cloth_navy", lambda u, v: brim(u, v, True), 22, 6, -0.5, None, "gold", 0.8, edges="b")
        p.sheet("cloth_navy", lambda u, v: brim(u, v, False), 22, 6, 0.5, None, "gold", 0.8, edges="b")
        p.tube("bronze", [Vector(brim(k / 22, 0.72, True)) + Vector((0, -0.4, 0)) for k in range(23)], 0.28, 5)
        with p.at((0, -7.0, 3.3), (0.36, 0, 0)):
            p.cyl("bronze", (0, 0.4, 0), 1.9, 1.9, 0.8, segs=20, rot=(math.pi / 2, 0, 0))
            p.gear("gold", (0, -0.3, 0), 2.3, 10, 0.7, (0, 0, 0), 6)


def arm(p, s, elbow, wrist):
    """Upper arm with layered pauldron, sleeve and ringed cuff; the origin is the shoulder."""
    e, w = Vector(elbow), Vector(wrist)
    p.tube("cloth_navy", [(0, 0, 1.0), tuple(e * 0.5 + Vector((0, 0, 0.6))), tuple(e), tuple(e + (w - e) * 0.5), tuple(w)], [4.4, 5.0, 4.8, 4.4, 3.4], 18)
    for k, (out, z, r) in enumerate(((0.6, 3.4, 9.0), (3.0, 0.8, 8.6), (5.2, -2.2, 8.0))):
        def cap(u, v, out=out, z=z, r=r):
            a = (u - 0.5) * 2.7
            b = 1.25 - 1.15 * v
            return (s * (out - 2.0 + math.cos(a) * math.cos(b) * r), math.sin(a) * math.cos(b) * r * 1.02 * s, z - 3.2 + math.sin(b) * r * 0.92)

        p.sheet("cloth_navy", cap, 14, 6, -0.8, None, "gold", 1.0)
        if k < 2:
            for t in (0.22, 0.5, 0.78):
                q = Vector(cap(t, 0.42))
                n = (q - Vector((s * (out - 2.0), 0, z - 7.0))).normalized()
                p.spike("black_iron", tuple(q - n * 0.3), tuple(q + n * (8.6 - 2.4 * k)), 1.5, "gold")
        if k == 0:
            for t in (0.3, 0.7):
                q = Vector(cap(t, 0.55))
                p.curve("gold", [q + Vector((s * 0.3, -2.6, 0.2)), q + Vector((s * 0.9, 0, 0.9)), q + Vector((s * 0.4, 2.6, 0.1))], [0.25, 0.55, 0.25], 6)
    with p.along(tuple(e), tuple(w)):
        n = (w - e).length
        for t, r in ((0.42, 5.0), (0.6, 5.2), (0.78, 5.3)):
            p.lathe("bronze" if t == 0.6 else "gold", (0, 0, n * t), [(r - 1.4, -1.0), (r, -0.9), (r + 0.3, 0), (r, 0.9), (r - 1.4, 1.0)], segs=26, smooth=False)
        p.lathe("leather_brown", (0, 0, n * 0.6), [(4.4, -3.4), (4.8, -3.2), (4.9, 3.2), (4.4, 3.4)], segs=24)
        p.lathe("leather_black", (0, 0, n), [(3.6, -2.0), (4.2, -1.0), (3.0, 0.8), (0, 1.2)], segs=20)


def arm_sphere(p):
    """The right arm lifts the armillary sphere."""
    elbow, wrist = (-10.5, -3.0, -7.0), (-19.0, -9.0, -0.5)
    arm(p, -1, elbow, wrist)
    with p.at((-20.4, -10.0, 1.4), (0.35, 2.75, 0.2)):
        p.hand("glove_plum", 9.8, [0.42, 0.34, 0.34, 0.42], 0.34, 0.2)


def arm_open(p):
    elbow, wrist = (9.5, -3.0, -9.0), (18.0, -10.5, -9.0)
    arm(p, 1, elbow, wrist)
    with p.at((19.6, -11.8, -8.4), (0.1, -1.95, 0.45), (1, -1, 1)):
        p.hand("glove_plum", 10.2, [0.16, 0.14, 0.2, 0.3], 0.34, 0.1)


def armillary(p):
    """Brass rings around the golden core; turns above the open hand. The origin is its centre."""
    p.lathe("gold", (0, 0, 0), [(0, 3.4), (1.6, 3.0), (3.0, 1.6), (3.4, 0), (3.0, -1.6), (1.6, -3.0), (0, -3.4)], segs=22)
    p.cyl("gold", (0, 0, -11.4), 0.5, 0.5, 22.8, segs=8)
    for r, w, rot in ((10.4, 0.7, (math.pi / 2, 0, 0)), (9.6, 0.6, (math.pi / 2, 0, math.pi / 2)), (8.6, 0.55, (0.5, 0.2, 0)), (7.4, 0.5, (1.2, 0.6, 0))):
        p.torus_ring("gold", (0, 0, 0), r, w, segs=40, tube_segs=6, rot=rot)
    with p.at((0, 0, 0), (0.18, -0.24, 0)):
        p.lathe("gold", (0, 0, 0), [(10.4, -1.0), (11.8, -1.0), (11.8, 1.0), (10.4, 1.0), (10.4, -1.0)], segs=40, smooth=False)
        for k in range(12):
            a = TAU * k / 12
            p.box("bronze", (math.cos(a) * 11.9, math.sin(a) * 11.9, 0), (0.6, 0.8, 1.6), rot=(0, 0, a))
    for z, h in ((11.0, 1), (-11.0, -1)):
        p.lathe("gold", (0, 0, z), [(0, 4.2 * h), (0.5, 2.6 * h), (1.3, 1.8 * h), (0.8, 0.8 * h), (1.2, 0), (0, -0.6 * h)], segs=10, smooth=False)


if __name__ == "__main__":
    build({"admiral_barge": barge, "admiral_engine": engine, "admiral_outrigger": outrigger, "admiral_body": body, "admiral_head": head, "admiral_arm_sphere": arm_sphere, "admiral_arm_open": arm_open,
           "admiral_armillary": armillary})
