"""What enemy factions put up in a place they have taken: a banner for house walls, a fixture that turns a facade into theirs
and a standard for the open square (fixed models). Wall pieces hang from their origin: the wall is the plane y = 0, the street lies towards -Y.
Written to assets/models/events/faction_<faction>_<piece>.glb. Run: python -I tools/blender/city/faction_signs.py [faction ...]; MM_PREVIEW=<dir> adds renders.
"""

import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.join(os.path.dirname(HERE), "structures")]
import bpy  # noqa: E402
import city_kit  # noqa: E402
from sector_kit import Sector  # noqa: E402

OUT_DIR = os.path.join(city_kit.ROOT, "assets", "models", "events")
UP = math.pi / 2
WIDTH, DROP = 1.7, 4.3

city_kit.hero.MAT_SPECS.update({
    "cloth_rust": city_kit._matte((0.46, 0.17, 0.07), None, 0.9, 0.0, True),
    "cloth_soot": city_kit._matte((0.075, 0.068, 0.07), None, 0.9, 0.0, True),
    "cloth_violet": city_kit._matte((0.17, 0.07, 0.30), None, 0.88, 0.0, True),
    "cloth_indigo": city_kit._matte((0.10, 0.11, 0.30), None, 0.85, 0.0, True),
    "cloth_moss": city_kit._matte((0.10, 0.23, 0.11), None, 0.95, 0.0, True),
    "cloth_sky": city_kit._matte((0.10, 0.24, 0.55), None, 0.85, 0.0, True),
    "dye_bone": city_kit._matte((0.80, 0.74, 0.60), None, 0.9, 0.0, True),
    "dye_ochre": city_kit._matte((0.86, 0.54, 0.14), None, 0.88, 0.0, True),
    "dye_ember": city_kit._glow((1.0, 0.42, 0.10), (1.0, 0.36, 0.06), 0.9),
    "dye_soul": city_kit._glow((0.35, 0.90, 1.0), (0.22, 0.85, 1.0), 0.9),
    "dye_hour": city_kit._glow((0.72, 0.64, 1.0), (0.55, 0.45, 1.0), 0.9),
    "dye_leaf": city_kit._matte((0.52, 0.74, 0.26), None, 0.9, 0.0, True),
    "dye_white": city_kit._matte((0.88, 0.90, 0.92), None, 0.88, 0.0, True),
})


class Hanging:
    """A cloth and the marks painted on it, both in cloth coordinates: across -1..1, down 0..1."""

    def __init__(self, piece, middle, width, drop, hem, sway=0.07, side=1):
        self.p, self.middle, self.width, self.drop, self.hem, self.sway, self.side = piece, middle, width, drop, hem, sway, side

    def at(self, across, down, lift=0.0):
        x, y, z = self.middle
        fold = self.sway * (math.sin(across * 4.2 + down * 2.0) + 0.4 * math.sin(down * 7.0 - across * 2.0)) * (0.25 + 0.75 * down)
        return (x + across * self.width / 2, y + fold - lift * self.side, z - down * self.drop)

    def cloth(self, mat, columns=16, rows=18):
        self.p.cloth(mat, [[self.at(2 * c / columns - 1, r / rows * self.hem(2 * c / columns - 1)) for c in range(columns + 1)] for r in range(rows + 1)])

    def stroke(self, mat, points, thick, closed=False):
        points = [*points, points[0]] if closed else points
        ratio = self.width / 2 / self.drop
        for (ax, ay), (bx, by) in zip(points, points[1:]):
            dx, dy = (bx - ax), (by - ay) / ratio
            length = math.hypot(dx, dy) or 1.0
            nx, ny = -dy / length * thick / 2, dx / length * thick / 2 * ratio
            ex, ey = dx / length * thick * 0.18, dy / length * thick * 0.18 * ratio
            quad = [(ax - ex + nx, ay - ey + ny), (ax - ex - nx, ay - ey - ny), (bx + ex - nx, by + ey - ny), (bx + ex + nx, by + ey + ny)]
            self.p.quad_sheet(mat, *[self.at(u, v, 0.022) for u, v in quad])

    def ring(self, mat, middle, radius, thick, start=0.0, end=1.0, steps=26, squash=1.0):
        self.stroke(mat, self.round(middle, radius, start, end, steps, squash), thick)

    def round(self, middle, radius, start=0.0, end=1.0, steps=26, squash=1.0):
        ratio = self.width / 2 / self.drop
        return [(middle[0] + math.sin(2 * math.pi * (start + (end - start) * k / steps)) * radius, middle[1] - math.cos(2 * math.pi * (start + (end - start) * k / steps)) * radius * ratio * squash)
                for k in range(steps + 1)]

    def disc(self, mat, middle, radius, steps=18, squash=1.0):
        rim = self.round(middle, radius, 0, 1, steps, squash)
        for a, b in zip(rim, rim[1:]):
            half = ((a[0] + b[0]) / 2, (a[1] + b[1]) / 2)
            self.p.quad_sheet(mat, self.at(*middle, 0.024), self.at(*a, 0.024), self.at(*half, 0.024), self.at(*b, 0.024))


def ragged(across):
    return 0.93 + 0.05 * math.sin(across * 17.0) + 0.04 * math.sin(across * 41.0 + 1.0)


def swallow_tail(across):
    return 0.80 + 0.20 * abs(across)


def pointed(across):
    return 1.0 - 0.24 * abs(across)


def burnt(across):
    return 0.86 + 0.10 * math.sin(across * 9.0 + 0.6) + 0.04 * math.sin(across * 27.0)


def stepped(across):
    return 1.0 if abs(across) < 0.34 else 0.88 if abs(across) < 0.7 else 0.78


def rustjack_mark(h):
    h.stroke("dye_bone", [(-0.95, 0.04), (0.95, 0.09)], 0.07)
    h.p.quad_sheet("cloth_soot", *[h.at(u, v, 0.045) for u, v in ((-0.86, 0.66), (-0.25, 0.64), (-0.3, 0.80), (-0.82, 0.79))])
    middle = (0.0, 0.36)
    h.ring("dye_ochre", middle, 0.52, 0.15)
    for k in range(9):
        a, b = h.round(middle, 0.56)[0], None
        a, b = h.round(middle, 0.56, k / 9, k / 9 + 0.001, 1)[0], h.round(middle, 0.76, k / 9, k / 9 + 0.001, 1)[0]
        h.stroke("dye_ochre", [a, b], 0.20)
    for side in (-1, 1):
        h.stroke("dye_bone", [(-0.62 * side, 0.55), (0.52 * side, 0.21)], 0.12)
        h.ring("dye_bone", (0.60 * side, 0.18), 0.16, 0.10, 0.10, 0.90)
    for k in range(5):
        h.stroke("dye_bone", [(-0.78 + 0.13 * k, 0.86), (-0.74 + 0.13 * k, 0.80)], 0.04)


def ashcoil_mark(h):
    middle = (0.0, 0.40)
    coil = [h.round(middle, 0.10 + 0.56 * k / 60, k / 60 * 3.0, k / 60 * 3.0 + 0.001, 1)[0] for k in range(61)]
    h.stroke("dye_ember", coil, 0.095)
    for side, top, bend in ((-1, 0.13, 0.34), (0, 0.05, 0.0), (1, 0.13, 0.34)):
        h.stroke("dye_ochre", [(side * 0.50, 0.25), (side * (0.50 + bend * 0.4), 0.20), (side * 0.40, top + 0.03), (side * 0.52, top)], 0.10)
    h.stroke("iron_rust", [(-0.93, 0.02), (-0.93, 0.76)], 0.08)
    h.stroke("iron_rust", [(0.93, 0.02), (0.93, 0.76)], 0.08)
    for k in range(4):
        h.stroke("dye_ember", [(-0.45 + 0.30 * k, 0.70), (-0.45 + 0.30 * k, 0.76 + 0.03 * (k % 2))], 0.07)


def blacksteam_mark(h):
    middle = (0.0, 0.40)
    for side in (-1, 1):
        h.stroke("dye_bone", [(-0.78, 0.40), (-0.42, 0.40 - side * 0.062), (0.0, 0.40 - side * 0.088), (0.42, 0.40 - side * 0.062), (0.78, 0.40)], 0.085)
    h.ring("dye_soul", middle, 0.25, 0.09)
    h.disc("dye_soul", middle, 0.10)
    for x, sway in ((-0.40, 0.17), (0.0, -0.20), (0.40, 0.17)):
        h.stroke("dye_bone", [(x + sway * math.sin(k * 0.75), 0.27 - 0.021 * k) for k in range(10)], 0.065)
    for k in range(7):
        a = -0.6 + 0.2 * k
        h.stroke("dye_soul", [(a, 0.56), (a * 1.12, 0.61 + 0.05 * (1 - abs(a)))], 0.045)
    h.ring("dye_bone", (0, 0.76), 0.16, 0.06)


def chronophage_mark(h):
    middle = (0.0, 0.38)
    h.ring("dye_hour", middle, 0.74, 0.075)
    for k in range(12):
        a, b = h.round(middle, 0.60 if k % 3 else 0.50, k / 12, k / 12 + 0.001, 1)[0], h.round(middle, 0.68, k / 12, k / 12 + 0.001, 1)[0]
        h.stroke("dye_white", [a, b], 0.06)
    h.stroke("dye_white", [(-0.30, 0.30), (0.30, 0.30), (-0.30, 0.46), (0.30, 0.46)], 0.075, closed=True)
    h.disc("dye_hour", (0.0, 0.425), 0.10)
    for row, half in ((0.62, 0.6), (0.68, 0.4), (0.74, 0.2)):
        h.stroke("dye_hour", [(-half, row), (half, row)], 0.05)


def mirebound_mark(h):
    middle = (0.0, 0.42)
    h.ring("dye_leaf", middle, 0.62, 0.09, 0.08, 0.92)
    h.stroke("dye_leaf", [(0.0, 0.70), (0.03, 0.52), (-0.02, 0.36), (0.0, 0.17)], 0.10)
    for k, (v, reach) in enumerate(((0.52, 0.34), (0.43, 0.42), (0.34, 0.34), (0.26, 0.22))):
        for side in (-1, 1):
            h.stroke("dye_leaf", [(0.0, v), (side * reach * 0.55, v - 0.028), (side * reach, v - 0.062)], 0.085 - 0.01 * k)
    for x in (-0.36, -0.12, 0.14, 0.38):
        h.stroke("bark", [(x * 0.3, 0.68), (x * 0.8, 0.74), (x, 0.82)], 0.06)


def skybrass_mark(h):
    for v in (0.055, 0.105):
        h.stroke("dye_white", [(-0.98, v), (0.98, v)], 0.09)
    h.ring("dye_ochre", (0.0, 0.25), 0.15, 0.08)
    h.stroke("dye_ochre", [(0.0, 0.30), (0.0, 0.57)], 0.11)
    h.stroke("dye_ochre", [(-0.28, 0.335), (0.28, 0.335)], 0.09)
    h.ring("dye_ochre", (0.0, 0.44), 0.46, 0.10, 0.30, 0.70)
    for side in (-1, 1):
        for k in range(4):
            h.stroke("dye_white", [(side * 0.30, 0.37 + 0.028 * k), (side * (0.88 - 0.13 * k), 0.29 + 0.042 * k)], 0.08)


def bracket(p, mat, knob, width=WIDTH):
    reach = -0.34
    p.cyl(mat, (-width / 2 - 0.16, reach, 0), 0.045, 0.045, width + 0.32, segs=12, rot=(0, UP, 0))
    for sx in (-1, 1):
        p.ball(knob, (sx * (width / 2 + 0.18), reach, 0), (0.16, 0.16, 0.16))
        p.box(mat, (sx * width * 0.36, -0.03, -0.12), (0.16, 0.06, 0.46), bevel=0.015)
        p.beam(mat, (sx * width * 0.36, 0, 0.0), (sx * width * 0.36, reach, 0.0), 0.06, 0.06)
        p.beam(mat, (sx * width * 0.36, 0, -0.30), (sx * width * 0.36, reach * 0.9, -0.03), 0.04, 0.04)
    for k in range(6):
        p.torus_ring(knob, (-width / 2 + 0.08 + (width - 0.16) * k / 5, reach, -0.01), 0.065, 0.014, segs=14, tube_segs=5, rot=(0, UP, 0))


def rustjack_fixture(p):
    for k, (x, z, w, h, turn, mat) in enumerate(((-0.62, 0.35, 1.1, 0.8, 0.10, "iron_rust"), (0.45, 0.50, 1.3, 0.7, -0.07, "iron_rust"), (-0.1, -0.35, 1.5, 0.75, 0.04, "copper"), (0.72, -0.30, 0.7, 0.95, 0.12, "iron_rust"))):
        y = -0.05 - 0.035 * k
        p.box(mat, (x, y, z), (w, 0.035, h), rot=(0, turn, 0), bevel=0.01)
        for sx in (-1, 1):
            for sz in (-1, 1):
                p.cyl("iron", (x + sx * (w / 2 - 0.08), y - 0.01, z + sz * (h / 2 - 0.08)), 0.035, 0.025, 0.035, segs=7, rot=(UP, 0, 0))
    p.cogwheel("iron_rust", (0.05, -0.26, 0.12), 0.52, teeth=11, thick=0.12, axis="Y")
    p.torus_ring("brass", (0.05, -0.34, 0.12), 0.26, 0.05, segs=24, tube_segs=7, rot=(UP, 0, 0))
    p.beam("iron", (-0.75, -0.30, -0.55), (0.85, -0.36, 0.80), 0.11, 0.05)
    p.beam("iron", (0.85, -0.30, -0.55), (-0.75, -0.36, 0.80), 0.11, 0.05)
    p.tube("iron", [(-1.1, -0.12, 0.75), (-0.5, -0.28, 0.45), (0.2, -0.22, 0.62), (1.05, -0.12, 0.92)], 0.03)
    p.hanging_lantern((1.05, -0.32, 0.42), 0.7, cage="iron_rust")


def ashcoil_fixture(p):
    p.box("iron", (0, -0.06, 0), (1.5, 0.12, 1.3), bevel=0.04)
    p.torus_ring("brick_soot", (0, -0.18, 0), 0.56, 0.13, segs=30, tube_segs=8, rot=(UP, 0, 0))
    p.ball("molten", (0, -0.16, 0), (0.94, 0.16, 0.94), detail=3)
    for k in range(-2, 3):
        p.beam("iron", (k * 0.2, -0.30, -0.56), (k * 0.2, -0.30, 0.56), 0.05, 0.05)
    for sx in (-1, 1):
        p.pipe("iron_rust", [(sx * 0.62, -0.22, -0.7), (sx * 0.86, -0.24, -0.2), (sx * 0.86, -0.24, 0.7), (sx * 0.70, -0.22, 1.45)], 0.10)
        p.torus_ring("brass", (sx * 0.86, -0.24, 0.3), 0.115, 0.03, segs=18, tube_segs=6)
        p.cyl("iron", (sx * 0.70, -0.22, 1.42), 0.12, 0.17, 0.2, segs=14)
        p.ball("dye_ember", (sx * 0.70, -0.22, 1.60), (0.22, 0.22, 0.08))
    p.coil("copper", (0, -0.22, -0.95), 0.18, 0.035, 4)


def blacksteam_fixture(p):
    for angle in (0.25, 0.5, 0.75):
        a = math.pi * angle
        p.beam("iron", (0, -0.08, 0.1), (math.cos(a) * 1.1, -0.10, 0.1 + math.sin(a) * 1.1), 0.05, 0.05)
    p.arch("ashlar_dark", (0, -0.12, 0.0), 1.2, 0.8, 0.24, 0.16, segs=16, pointed=True)
    p.box("ashlar_dark", (0, -0.18, -0.08), (1.6, 0.36, 0.16), bevel=0.03)
    p.torus_ring("brass", (0, -0.20, 0.36), 0.33, 0.035, segs=28, tube_segs=7, rot=(UP, 0, 0))
    p.ball("dye_soul", (0, -0.20, 0.36), (0.30, 0.18, 0.42))
    for k, (x, tall) in enumerate(((-0.62, 0.30), (-0.44, 0.18), (0.42, 0.22), (0.60, 0.34), (0.26, 0.14), (-0.26, 0.12))):
        p.cyl("dye_bone", (x, -0.24, 0), 0.05, 0.042, tall, segs=10)
        p.ball("dye_soul", (x, -0.24, tall + 0.05), (0.045, 0.045, 0.11))
    for x in (-0.6, 0.0, 0.6):
        p.tube("iron", [(x, -0.28, -0.16), (x * 1.05, -0.30, -0.5), (x * 0.95, -0.27, -0.85 - 0.25 * (x == 0))], 0.018)
        p.ball("dye_soul", (x * 0.95, -0.27, -0.95 - 0.25 * (x == 0)), (0.11, 0.11, 0.18))


def chronophage_fixture(p):
    p.cyl("dye_white", (0, -0.05, 0), 0.72, 0.72, 0.07, segs=40, rot=(UP, 0, 0))
    p.torus_ring("brass", (0, -0.12, 0), 0.76, 0.07, segs=44, tube_segs=8, rot=(UP, 0, 0))
    p.torus_ring("dye_hour", (0, -0.15, 0), 0.62, 0.02, segs=40, tube_segs=6, rot=(UP, 0, 0))
    for k in range(12):
        a = 2 * math.pi * k / 12
        p.beam("cloth_indigo", (math.sin(a) * 0.46, -0.14, math.cos(a) * 0.46), (math.sin(a) * 0.56, -0.14, math.cos(a) * 0.56), 0.045, 0.02)
    p.beam("iron", (0.05, -0.17, -0.08), (-0.27, -0.17, 0.42), 0.05, 0.02)
    p.beam("iron", (-0.05, -0.18, 0.0), (0.33, -0.18, 0.10), 0.06, 0.02)
    p.ball("brass", (0, -0.18, 0), (0.13, 0.08, 0.13))
    for x, z, tall, lean in ((-0.85, -0.55, 0.9, -0.35), (-0.62, -0.75, 0.6, -0.1), (0.80, -0.60, 0.8, 0.30), (0.98, -0.38, 0.5, 0.5), (0.72, 0.62, 0.45, 0.7), (-0.80, 0.55, 0.5, -0.7)):
        tip = (x + math.sin(lean) * tall, -0.40, z + math.cos(lean) * tall * (1 if z > 0 else 0.8))
        p.tube("dye_hour", [(x, -0.06, z), ((x + tip[0]) / 2, -0.24, (z + tip[2]) / 2), tip], 0.10, sides=6, taper=0.15)


def mirebound_fixture(p):
    for points, thick in (([(-1.3, -0.05, -1.5), (-0.9, -0.18, -0.8), (-0.95, -0.14, 0.0), (-0.35, -0.2, 0.6), (-0.2, -0.1, 1.5)], 0.13),
                          ([(1.2, -0.05, -1.6), (0.7, -0.2, -0.9), (0.85, -0.16, -0.1), (0.3, -0.2, 0.5), (0.7, -0.08, 1.3)], 0.12),
                          ([(-0.9, -0.18, -0.8), (-0.2, -0.24, -0.5), (0.4, -0.2, -0.7), (0.85, -0.14, -0.1)], 0.08),
                          ([(-0.95, -0.14, 0.0), (-1.45, -0.12, 0.5), (-1.5, -0.05, 1.1)], 0.07), ([(0.3, -0.2, 0.5), (-0.35, -0.2, 0.6), (-0.8, -0.12, 1.2)], 0.06)):
        p.tube("bark", points, thick, sides=8, taper=0.45)
    for k, (x, z, size) in enumerate(((-0.95, -0.35, 0.42), (-0.5, 0.55, 0.5), (0.75, -0.45, 0.46), (0.45, 0.75, 0.40), (0.0, -0.45, 0.36), (-1.35, 0.6, 0.34), (0.65, 1.2, 0.3), (-0.25, 1.35, 0.3))):
        p.leaf_ball("foliage", (x, -0.22, z), (size, size * 0.5, size), 26, 0.22, 0.10, start=k * 0.8)
    for x, z, size in ((-0.7, -0.75, 0.17), (0.35, 0.15, 0.22), (0.95, -0.05, 0.15), (-0.15, 0.95, 0.16)):
        p.cyl("dye_bone", (x, -0.16, z - 0.12), 0.035, 0.05, 0.16, segs=9)
        p.ball("fungus_glow", (x, -0.18, z + 0.05), (size * 1.5, size * 1.4, size * 0.9))


def skybrass_fixture(p):
    p.cyl("brass", (0, -0.0, 0), 0.24, 0.18, 0.42, segs=22, rot=(UP, 0, 0))
    p.ball("dye_ochre", (0, -0.46, 0), (0.30, 0.26, 0.30))
    for k in range(3):
        a = 2 * math.pi * k / 3 + 0.35
        out, aside = (math.cos(a), math.sin(a)), (-math.sin(a), math.cos(a))
        rim = [(0.10, -0.08), (0.45, -0.17), (0.95, -0.15), (1.12, 0.0), (0.92, 0.11), (0.45, 0.08), (0.10, 0.06)]
        spot = [(out[0] * r + aside[0] * w, -0.36 + 0.28 * w, out[1] * r + aside[1] * w) for r, w in rim]
        heart = (out[0] * 0.6, -0.37, out[1] * 0.6)
        for m, n in zip(spot, spot[1:] + spot[:1]):
            half = tuple((i + j) / 2 for i, j in zip(m, n))
            p.quad_sheet("planks", heart, m, half, n)
            p.quad_sheet("planks", tuple(c + (0.03 if i == 1 else 0) for i, c in enumerate(heart)), n, half, m)
    way = [(-1.6, -0.1, 0.95), (-0.8, -0.34, 0.66), (0.0, -0.40, 0.58), (0.8, -0.34, 0.66), (1.6, -0.1, 0.95)]
    p.tube("straw", way, 0.025)
    for k in range(9):
        t = -1.35 + 2.7 * k / 8
        z = 0.58 + 0.145 * t * t
        p.cloth(("cloth_sky", "dye_white", "dye_ochre")[k % 3], [[(t - 0.13, -0.33, z), (t + 0.13, -0.33, z)], [(t - 0.05, -0.36, z - 0.26), (t + 0.06, -0.36, z - 0.26)], [(t, -0.35, z - 0.40), (t + 0.01, -0.35, z - 0.40)]])


def city_mark(h):
    h.stroke("dye_ochre", [(-0.88, 0.03), (-0.88, 0.80)], 0.06)
    h.stroke("dye_ochre", [(0.88, 0.03), (0.88, 0.80)], 0.06)
    middle = (0.0, 0.38)
    h.ring("dye_ochre", middle, 0.50, 0.11)
    for k in range(12):
        a, b = h.round(middle, 0.54, k / 12, k / 12 + 0.001, 1)[0], h.round(middle, 0.68, k / 12, k / 12 + 0.001, 1)[0]
        h.stroke("dye_ochre", [a, b], 0.12)
    h.stroke("dye_white", [(-0.24, 0.45), (-0.24, 0.36), (-0.12, 0.36), (-0.12, 0.32), (0.0, 0.27), (0.12, 0.32), (0.12, 0.36), (0.24, 0.36), (0.24, 0.45)], 0.07, closed=True)
    for v in (0.60, 0.64):
        h.stroke("dye_ochre", [(-0.6, v), (0.6, v)], 0.05)


def city_fixture(p):
    for low, mats in ((0.62, ("fabric_red", "dye_ochre", "dye_white")), (0.18, ("dye_white", "fabric_red", "dye_ochre"))):
        way = [(-1.7, -0.1, low + 0.42), (-0.85, -0.26, low + 0.10), (0.0, -0.32, low), (0.85, -0.26, low + 0.10), (1.7, -0.1, low + 0.42)]
        p.tube("straw", way, 0.022)
        for k in range(10):
            t = -1.45 + 2.9 * k / 9
            z = low + 0.145 * t * t
            p.cloth(mats[k % 3], [[(t - 0.13, -0.27, z), (t + 0.13, -0.27, z)], [(t - 0.05, -0.30, z - 0.24), (t + 0.06, -0.30, z - 0.24)], [(t, -0.29, z - 0.36), (t + 0.01, -0.29, z - 0.36)]])
    for sx in (-1, 1):
        p.hanging_lantern((sx * 1.7, -0.24, 0.72), 0.7)
        p.beam("iron", (sx * 1.7, 0, 1.12), (sx * 1.7, -0.26, 1.12), 0.04, 0.04)
        p.leaf_ball("foliage", (sx * 0.9, -0.2, 1.0), (0.42, 0.24, 0.28), 30, 0.2, 0.1, start=sx)


FACTIONS = {
    "city": ("fabric_red", swallow_tail, city_mark, city_fixture, "brass", "brass", "timber"),
    "rustjack": ("cloth_rust", ragged, rustjack_mark, rustjack_fixture, "iron_rust", "iron", "timber"),
    "ashcoil": ("cloth_soot", burnt, ashcoil_mark, ashcoil_fixture, "iron", "copper", "iron"),
    "blacksteam": ("cloth_violet", pointed, blacksteam_mark, blacksteam_fixture, "iron", "brass", "iron"),
    "chronophage": ("cloth_indigo", stepped, chronophage_mark, chronophage_fixture, "brass", "dye_hour", "brass"),
    "mirebound": ("cloth_moss", ragged, mirebound_mark, mirebound_fixture, "bark", "fungus_glow", "bark"),
    "skybrass": ("cloth_sky", swallow_tail, skybrass_mark, skybrass_fixture, "brass", "brass", "timber"),
}


def standard(p, cloth, hem, mark, metal, knob, pole):
    p.cyl("ashlar_dark", (0, 0, 0), 0.42, 0.30, 0.34, segs=10, smooth=False)
    for k in range(3):
        a = 2 * math.pi * k / 3
        p.beam(pole, (math.cos(a) * 0.62, math.sin(a) * 0.62, 0.02), (0, 0, 1.15), 0.09, 0.09)
    p.cyl(pole, (0, 0, 0.2), 0.085, 0.06, 5.5, segs=12)
    p.cyl(metal, (-1.05, 0, 5.2), 0.05, 0.05, 2.1, segs=12, rot=(0, UP, 0))
    for x in (-1.08, 1.08):
        p.ball(knob, (x, 0, 5.2), (0.18, 0.18, 0.18))
    p.lathe(metal, (0, 0, 5.62), [(0.0, 0.0), (0.12, 0.02), (0.09, 0.12), (0.15, 0.24), (0.06, 0.42), (0.0, 0.66)], segs=14)
    for k in range(6):
        p.torus_ring(metal, (-0.8 + 0.32 * k, -0.02, 5.2), 0.075, 0.015, segs=14, tube_segs=5, rot=(0, UP, 0))
    hanging = Hanging(p, (0, -0.12, 5.14), WIDTH * 1.08, 3.6, hem)
    hanging.cloth(cloth)
    for side in (1, -1):
        hanging.side = side
        mark(hanging)


def save(p):
    city_kit.hero.OUT_DIR = OUT_DIR
    p.export(f"{p.name}.glb")
    print(f"{p.name}: {sum(len(o.data.polygons) for o in bpy.context.scene.objects if o.type == 'MESH')} Dreiecke")
    if os.environ.get("MM_PREVIEW"):
        city_kit._preview(p.name, os.environ["MM_PREVIEW"])


def begin(faction, part):
    p = Sector(f"faction_{faction}_{part}", "intact")
    p.name = f"faction_{faction}_{part}"
    return p


def main():
    for faction in sys.argv[1:] or FACTIONS:
        cloth, hem, mark, fixture, metal, knob, pole = FACTIONS[faction]
        p = begin(faction, "banner")
        bracket(p, metal, knob)
        hanging = Hanging(p, (0, -0.36, -0.06), WIDTH, DROP, hem)
        hanging.cloth(cloth)
        mark(hanging)
        save(p)
        p = begin(faction, "fixture")
        fixture(p)
        save(p)
        p = begin(faction, "standard")
        standard(p, cloth, hem, mark, metal, knob, pole)
        save(p)


main()
