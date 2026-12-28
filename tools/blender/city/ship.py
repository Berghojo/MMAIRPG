"""Dampfklipper: three-masted steam clipper with a planked and coppered hull, gilded stern castle, funnel, boats,
rigging with ratlines and billowing square sails."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece, Vector, hero  # noqa: E402

SECTIONS = (
    (-17.0, 2.30, 0.40, 3.90),
    (-15.4, 3.02, -0.40, 3.70),
    (-13.2, 3.60, -1.20, 3.50),
    (-9.8, 4.02, -1.42, 3.18),
    (-6.0, 4.25, -1.50, 3.00),
    (-1.0, 4.30, -1.50, 3.00),
    (4.0, 4.25, -1.50, 3.00),
    (9.0, 3.86, -1.40, 3.10),
    (13.0, 3.25, -1.20, 3.30),
    (16.2, 2.28, -0.88, 3.60),
    (19.0, 1.15, -0.40, 3.90),
    (21.0, 0.52, 0.30, 4.12),
    (22.5, 0.12, 1.00, 4.30),
)
GIRTH = ((0.0, 0.0), (0.36, 0.05), (0.66, 0.15), (0.86, 0.30), (0.97, 0.48), (1.0, 0.66), (0.98, 0.84), (0.95, 1.0))
COPPERED_PLATES = 3
MASTS = ((-7.8, 20.5, 4.2), (1.8, 23.6, 5.2), (11.6, 19.8, 4.4))
DECK = 3.16

p = Piece("ship")


def line(mat, p0, p1, w, h=None):
    hero.Builder.beam(p, mat, p0, p1, w, h)


def chain(mat, points, w, h=None):
    for p0, p1 in zip(points[:-1], points[1:]):
        line(mat, p0, p1, w, h)


def torus(mat, center, major, minor, segs, tube_segs, rot=(0.0, 0.0, 0.0)):
    hero.Builder.torus_ring(p, mat, center, major, minor, segs, tube_segs, rot)


def plate(mat, center, size):
    hero.Builder.box(p, mat, center, size)


def rod(mat, base, r_bot, r_top, h, segs, rot=(0.0, 0.0, 0.0)):
    hero.Builder.cyl(p, mat, base, r_bot, r_top, h, segs, rot)


def hull_at(y):
    for (y0, *a), (y1, *b) in zip(SECTIONS[:-1], SECTIONS[1:]):
        if y <= y1:
            t = max(0.0, (y - y0) / (y1 - y0))
            return [u + (v - u) * t for u, v in zip(a, b)]
    return list(SECTIONS[-1][1:])


def flank(section, side, step, lift=0.0):
    y, half, keel, top = section
    share, height = GIRTH[step]
    return (side * (half * share + lift), y, keel + (top - keel) * height)


def shell(mat, rings, smooth):
    bm = p._bm(mat)
    made = [[bm.verts.new(q) for q in ring] for ring in rings]
    for a, b in zip(made[:-1], made[1:]):
        for k in range(len(a)):
            n = (k + 1) % len(a)
            face = bm.faces.new((a[k], a[n], b[n], b[k]))
            face.smooth = smooth and k != len(a) - 1
    bm.faces.new(made[0][::-1])
    bm.faces.new(made[-1])


def hull():
    top = len(GIRTH) - 1
    shell("copper", [[flank(s, 1.0, k) for k in range(COPPERED_PLATES + 1)]
                     + [flank(s, -1.0, k) for k in range(COPPERED_PLATES, 0, -1)] for s in SECTIONS], True)
    shell("planks_dark", [[flank(s, 1.0, k) for k in range(COPPERED_PLATES, top + 1)]
                          + [flank(s, -1.0, k) for k in range(top, COPPERED_PLATES - 1, -1)] for s in SECTIONS], True)
    shell("planks", [[(x, y, z + lift) for (x, y, z), lift in ((flank(s, 1.0, top, -0.06), -0.08), (flank(s, 1.0, top, -0.06), 0.04),
                                                              (flank(s, -1.0, top, -0.06), 0.04), (flank(s, -1.0, top, -0.06), -0.08))]
                     for s in SECTIONS], False)

    for side in (-1.0, 1.0):
        for step, mat, w, h, lift in ((COPPERED_PLATES, "brass", 0.10, 0.16, 0.05), (5, "timber", 0.14, 0.20, 0.07),
                                      (7, "brass", 0.20, 0.24, 0.02)):
            chain(mat, [flank(s, side, step, lift) for s in SECTIONS], w, h)
        for step in (4, 6):
            chain("planks_dark", [flank(s, side, step, 0.04) for s in SECTIONS], 0.07, 0.07)
    chain("timber", [(0.0, s[0], s[2] + 0.10) for s in SECTIONS], 0.24, 0.20)
    chain("timber", [(0.0, 22.5, 1.0), (0.0, 23.2, 2.8), (0.0, 22.9, 4.3)], 0.26, 0.30)


def porthole(x, y, z, side, radius=0.30):
    torus("brass", (x, y, z), radius, 0.07, segs=10, tube_segs=4, rot=(0.0, math.pi / 2, 0.0))
    rod("amber_window", (x - side * 0.14, y, z), radius * 0.9, radius * 0.9, 0.16, segs=10, rot=(0.0, side * math.pi / 2, 0.0))


def bulwarks():
    stations = [-8.6 + k * 1.3 for k in range(18)]
    for side in (-1.0, 1.0):
        rail = []
        for y in stations:
            half, _, top = hull_at(y)
            foot = (side * half * 0.93, y, max(top, DECK))
            head = (foot[0], y, foot[2] + 0.92)
            p.cyl("timber", foot, 0.07, 0.05, 0.92, segs=6, smooth=False)
            rail.append(head)
        chain("timber", rail, 0.18, 0.12)
        chain("brass", [(x, y, z - 0.40) for x, y, z in rail], 0.05)
    for y in (-10.0, -6.8, -3.6, -0.4, 2.8, 6.0, 9.2, 12.4):
        half, keel, top = hull_at(y)
        for side in (-1.0, 1.0):
            porthole(side * (half * 0.985 + 0.02), y, keel + (top - keel) * 0.83, side)


def stern_castle():
    p.box("planks_dark", (0.0, -12.6, 4.75), (6.10, 7.60, 2.85))
    for z, grow, mat in ((3.45, 0.30, "timber"), (6.22, 0.35, "brass")):
        p.box(mat, (0.0, -12.6, z), (6.10 + grow, 7.60 + grow, 0.26))
    p.box("planks", (0.0, -12.6, 6.40), (5.80, 7.20, 0.14))
    for sx in (-3.05, 3.05):
        for y in (-16.4, -12.8, -8.8):
            p.box("timber", (sx, y, 4.80), (0.24, 0.30, 2.70))
    for sx in (-2.95, 2.95):
        line("timber", (sx, -16.2, 7.28), (sx, -9.0, 7.28), 0.18, 0.12)
        for k in range(10):
            p.cyl("brass", (sx, -16.2 + k * 0.8, 6.46), 0.09, 0.05, 0.80, segs=6, smooth=False)
    line("timber", (-2.95, -16.2, 7.28), (2.95, -16.2, 7.28), 0.18, 0.12)
    for k in range(1, 8):
        p.cyl("brass", (-2.95 + k * 0.7375, -16.2, 6.46), 0.09, 0.05, 0.80, segs=6, smooth=False)
    p.wheel((0.0, -10.8, 7.15), 0.65, axle="Y", rim="brass", spokes=8, width=0.08)
    p.cyl("timber", (0.0, -10.55, 6.45), 0.16, 0.12, 0.70, segs=8)

    for wx in (-1.9, 0.0, 1.9):
        p.box("amber_window", (wx, -16.45, 4.75), (1.15, 0.14, 1.45))
        for dx in (-0.62, 0.0, 0.62):
            plate("brass", (wx + dx, -16.52, 4.75), (0.09 if dx == 0.0 else 0.15, 0.10, 1.55))
        for dz, tall in ((-0.82, 0.16), (0.15, 0.08), (0.84, 0.18)):
            plate("brass", (wx, -16.53, 4.75 + dz), (1.45, 0.14, tall))
        p.arch("brass", (wx, -16.50, 5.62), 1.30, 0.34, 0.14, 0.12, segs=4)
    p.box("brass", (0.0, -16.75, 3.70), (6.0, 0.70, 0.18))
    for k in range(9):
        p.cyl("brass", (-2.8 + k * 0.70, -17.02, 3.78), 0.05, 0.05, 0.55, segs=6, smooth=False)
    line("brass", (-2.95, -17.02, 4.36), (2.95, -17.02, 4.36), 0.10)
    for side in (-1.0, 1.0):
        x = side * 3.08
        for wy in (-14.6, -13.0, -11.0):
            p.box("amber_window", (x, wy, 4.85), (0.14, 0.95, 1.15))
            for dy in (-0.52, 0.0, 0.52):
                plate("brass", (x + side * 0.07, wy + dy, 4.85), (0.08, 0.08 if dy == 0.0 else 0.12, 1.25))
            plate("brass", (x + side * 0.08, wy, 4.20), (0.14, 1.22, 0.12))
            plate("brass", (x + side * 0.08, wy, 5.50), (0.14, 1.22, 0.14))
        for step in range(7):
            plate("planks", (side * 2.2, -8.65 + step * 0.34, 6.2 - step * 0.46), (1.1, 0.38, 0.12))
    p.hanging_lantern((-2.95, -16.75, 7.05), scale=1.05)
    p.hanging_lantern((2.95, -16.75, 7.05), scale=1.05)
    p.hanging_lantern((0.0, -16.60, 6.75), scale=1.3)
    p.box("iron", (0.0, -16.85, 0.95), (0.26, 0.50, 3.00))


def engine_house():
    p.box("iron_rust", (0.0, -3.2, 4.20), (3.40, 4.80, 2.25))
    p.box("brass", (0.0, -3.2, 5.36), (3.65, 5.05, 0.22))
    for side in (-1.0, 1.0):
        for dy in (-1.6, 0.0, 1.6):
            porthole(side * 1.74, -3.2 + dy, 4.35, side, 0.36)
        for dy in (-2.35, -0.8, 0.8, 2.35):
            plate("iron", (side * 1.72, -3.2 + dy, 4.20), (0.10, 0.14, 2.20))
    p.cyl("iron", (0.0, -3.2, 5.40), 0.92, 0.84, 7.40, segs=14)
    for z in (7.4, 10.2, 12.4):
        p.cyl("brass", (0.0, -3.2, z), 0.98, 0.98, 0.28, segs=14)
    p.cyl("iron", (0.0, -3.2, 12.75), 1.02, 1.14, 0.45, segs=14)
    for side in (-1.0, 1.0):
        line("iron", (side * 0.9, -3.2, 10.3), (side * 3.4, -3.2, 3.3), 0.05)
        rod("copper", (side * 1.25, -1.3, 5.45), 0.22, 0.22, 1.10, segs=8)
        p.cyl("copper", (side * 1.25, -1.3, 6.45), 0.24, 0.46, 0.34, segs=8)
    p.pipe("copper", [(1.05, -3.2, 5.45), (1.05, -3.2, 11.40)], 0.16)


def boat(x, y, z):
    keel = ((-2.2, 0.06, 0.55), (-1.4, 0.48, 0.10), (0.0, 0.62, 0.0), (1.4, 0.48, 0.10), (2.3, 0.06, 0.60))
    bm = p._bm("planks")
    rings = [[bm.verts.new((x + dx, y + dy, z + h)) for dx, h in ((-w, 0.72), (-w * 0.7, low + 0.15), (0.0, low),
                                                                    (w * 0.7, low + 0.15), (w, 0.72))]
             for dy, w, low in keel]
    for a, b in zip(rings[:-1], rings[1:]):
        for k in range(5):
            n = (k + 1) % 5
            bm.faces.new((a[k], a[n], b[n], b[k]))
    bm.faces.new(rings[0][::-1])
    bm.faces.new(rings[-1])
    for side in (-1.0, 1.0):
        chain("brass", [(x + side * w, y + dy, z + 0.74) for dy, w, _ in keel], 0.09)
    for dy in (-1.0, 0.2, 1.3):
        p.box("timber", (x, y + dy, z + 0.76), (1.05, 0.24, 0.07))


def deck_fittings():
    for side in (-1.0, 1.0):
        boat(side * 3.55, 3.8, 3.95)
        for dy in (-1.5, 1.5):
            chain("iron", [(side * 3.3, 3.8 + dy, 3.15), (side * 3.0, 3.8 + dy, 5.3), (side * 3.6, 3.8 + dy, 5.6)], 0.12)
            line("timber", (side * 3.6, 3.8 + dy, 5.6), (side * 3.55, 3.8 + dy, 4.7), 0.04)
        torus("iron", (side * 1.95, 18.0, 2.90), 0.22, 0.06, segs=10, tube_segs=4, rot=(0.0, math.pi / 2, 0.0))
        line("iron", (side * 1.95, 18.0, 2.75), (side * 2.05, 18.0, 1.15), 0.16)
        chain("iron", [(side * 2.30, 17.35, 1.55), (side * 2.05, 18.0, 1.10), (side * 1.75, 18.65, 1.55)], 0.18)
        line("timber", (side * 1.65, 18.0, 2.45), (side * 2.45, 18.0, 2.45), 0.12)
        line("iron", (side * 1.95, 18.0, 3.10), (side * 1.3, 18.3, 3.95), 0.07)

    p.crate((0.0, 6.4, 3.72), (2.40, 3.20, 1.15), planks="planks_dark", frame="timber")
    p.crate((-1.9, 4.7, 3.55), (0.90, 0.90, 0.80))
    for x, y in ((-1.8, 8.6), (-1.0, 9.1), (1.8, 7.0), (2.2, 8.0)):
        p.barrel((x, y, 3.15), radius=0.42, height=1.05)
    p.box("timber", (0.0, -0.6, 3.32), (2.2, 1.9, 0.34))
    for k in range(5):
        plate("iron", (-0.8 + k * 0.4, -0.6, 3.52), (0.08, 1.7, 0.07))
    p.cyl("iron", (0.0, 15.2, DECK), 0.55, 0.42, 0.85, segs=12)
    p.cyl("brass", (0.0, 15.2, 4.0), 0.60, 0.60, 0.16, segs=12)
    for k in range(6):
        a = k * math.pi / 3.0
        line("timber", (0.0, 15.2, 3.85), (math.cos(a) * 1.25, 15.2 + math.sin(a) * 1.25, 3.85), 0.10)
    for x, y in ((-2.3, -5.6), (2.3, 0.4), (-2.3, 9.8), (2.3, 13.6)):
        rod("copper", (x, y, DECK), 0.18, 0.18, 0.75, segs=8)
        p.dome("copper", (x, y, 3.9), 0.34, 0.24, segs=8, rings=2)


def sail(y, z, half, drop, belly):
    bm = p._bm("fabric_cream")
    across, down = 8, 6
    grid = []
    for j in range(down + 1):
        v = j / down
        row = []
        for i in range(across + 1):
            u = i / across * 2.0 - 1.0
            swell = belly * (1.0 - u * u * 0.75) * math.sin(math.pi * min(v * 0.92, 1.0))
            hem = drop * 0.09 * (1.0 - u * u) * v ** 3
            row.append(bm.verts.new((u * half * (0.94 - 0.06 * v), y + 0.20 + swell, z - 0.14 - drop * v + hem)))
        grid.append(row)
    for a, b in zip(grid[:-1], grid[1:]):
        for i in range(across):
            face = bm.faces.new((a[i], a[i + 1], b[i + 1], b[i]))
            face.smooth = True
    for i in (2, 6):
        chain("timber", [tuple(Vector(row[i].co) + Vector((0.0, 0.04, 0.0))) for row in grid], 0.045)


def masts():
    for my, mh, span in MASTS:
        top = 3.05 + mh
        platform = 3.05 + mh * 0.58
        p.cyl("timber", (0.0, my, 3.05), 0.36, 0.16, mh, segs=10)
        p.cyl("brass", (0.0, my, 3.10), 0.48, 0.44, 0.36, segs=10)
        for share in (0.2, 0.45, 0.8):
            r = 0.36 - 0.20 * share + 0.03
            rod("iron", (0.0, my, 3.05 + mh * share), r, r, 0.14, segs=10)
        p.cyl("planks_dark", (0.0, my, platform), 1.05, 1.15, 0.28, segs=10)
        torus("brass", (0.0, my, platform + 0.93), 1.08, 0.07, segs=12, tube_segs=4)
        for k in range(8):
            a = k * math.pi / 4.0
            at = (math.cos(a) * 1.08, my + math.sin(a) * 1.08)
            line("brass", (at[0], at[1], platform + 0.26), (at[0], at[1], platform + 0.93), 0.06)
        p.dome("brass", (0.0, my, top - 0.12), 0.22, 0.14, segs=6, rings=2)

        for side in (-1.0, 1.0):
            half = hull_at(my)[0]
            feet = [(side * half * 0.95, my + dy, DECK + 0.6) for dy in (-1.5, -0.5, 0.5)]
            heads = [(side * 0.55, my + dy * 0.2, platform) for dy in (-1.5, -0.5, 0.5)]
            for a, b in zip(feet, heads):
                line("iron", a, b, 0.07)
            for k in range(1, 18):
                t = k / 18.0
                low = Vector(feet[0]).lerp(Vector(heads[0]), t)
                high = Vector(feet[2]).lerp(Vector(heads[2]), t)
                line("timber", tuple(low), tuple(high), 0.045)
            line("iron", (side * 0.9, my, platform + 0.3), (side * 0.12, my, top - 0.4), 0.05)

        for frac, sw, sh in ((0.42, span, 4.4), (0.72, span * 0.72, 3.4), (0.93, span * 0.46, 2.1)):
            yz = 3.05 + mh * frac
            chain("timber", [(-sw, my + 0.38, yz), (0.0, my + 0.38, yz), (sw, my + 0.38, yz)], 0.18)
            for side in (-1.0, 1.0):
                line("brass", (side * sw, my + 0.38, yz), (side * (sw - 0.3), my + 0.38, yz), 0.24)
                line("iron", (side * sw, my + 0.38, yz), (0.0, my, min(yz + sh * 0.55, top - 0.1)), 0.04)
            sail(my + 0.38, yz, sw, sh, 0.55 + sh * 0.12)
        p.quad_sheet("fabric_red", (0.0, my, top - 0.2), (0.0, my - 2.8, top - 0.5),
                     (0.0, my - 2.2, top - 0.7), (0.0, my, top - 1.1))


def bow():
    chain("timber", [(0.0, 19.2, 3.85), (0.0, 29.0, 7.05)], 0.38)
    line("iron", (0.0, 22.6, 2.20), (0.0, 28.6, 6.90), 0.10)
    for y in (23.5, 26.0, 28.4):
        t = (y - 19.2) / 9.8
        torus("brass", (0.0, y, 3.85 + 3.2 * t), 0.24, 0.07, segs=10, tube_segs=4, rot=(math.radians(72), 0.0, 0.0))
    for foot_y, head_y, head_z in ((25.6, 11.9, 19.0), (28.8, 12.0, 21.4)):
        t = (foot_y - 19.2) / 9.8
        foot = (0.0, foot_y, 3.85 + 3.2 * t)
        head = (0.0, head_y, head_z)
        line("iron", foot, head, 0.06)
        bm = p._bm("fabric_cream")
        clew = (0.55, head_y + 4.5, 7.2)
        points = (tuple(Vector(foot).lerp(Vector(head), 0.06)), tuple(Vector(foot).lerp(Vector(head), 0.72)), clew)
        bm.faces.new([bm.verts.new(q) for q in points])
    p.dome("brass", (0.0, 23.25, 3.45), 0.34, 0.55, segs=10, rings=3)
    p.cyl("brass", (0.0, 22.95, 2.55), 0.18, 0.34, 0.95, segs=10)
    for side in (-1.0, 1.0):
        chain("brass", [(side * 0.30, 23.0, 3.25), (side * 1.25, 22.2, 3.85), (side * 1.85, 20.9, 3.55)], 0.16, 0.08)
        chain("brass", [(side * 0.30, 23.0, 2.95), (side * 1.05, 22.0, 3.05), (side * 1.55, 20.8, 2.75)], 0.12, 0.07)


hull()
bulwarks()
stern_castle()
engine_house()
deck_fittings()
masts()
bow()
chain("iron", [(0.0, -7.8, 22.8), (0.0, 1.8, 26.0), (0.0, 11.6, 22.2), (0.0, 28.6, 7.0)], 0.08)
line("iron", (0.0, -16.2, 7.3), (0.0, -7.8, 21.0), 0.06)
p.finish()
