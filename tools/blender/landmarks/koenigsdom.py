"""Koenigsdom (Innenstadt): the stepped gothic cathedral citadel that crowns the city hill.

Concept: docs/concept/city_aetherhaven.png, skyline of the title panel. 84 m wide, 58 m deep, 188 m to the finial.
Run: python -I tools/blender/landmarks/koenigsdom.py   (MM_PREVIEW=<dir> adds Cycles renders)
"""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))

from mm_landmark import Landmark  # noqa: E402

FLOOR = 3.0
NAVE_HALF, NAVE_FRONT, NAVE_BACK, NAVE_EAVE, NAVE_RIDGE = 10.0, -19.0, 26.0, 40.0, 54.0
AISLE_HALF, AISLE_TOP = 20.0, 19.0
CROSSING_Y = 6.0
WING_HALF, WING_FRONT, WING_BACK, WING_EAVE, WING_RIDGE = 36.0, -4.0, 16.0, 36.0, 48.0


def square_tower(m, x, y, half, z0, stages, spire_height, bays=1, opening=None, crockets=6, corner=1.2, tall=6.0, blind_base=False):
    """Tower of stacked window stages with corner buttresses, corner pinnacles and an octagonal spire."""
    opening = opening or half * 0.75
    z = z0
    for k, height in enumerate(stages):
        shrink = half - 0.35 * k
        if k == 0 and blind_base:
            m.rect_loft("ashlar", (x, y), [(shrink, shrink, z), (shrink, shrink, z + height)], cap=False)
        else:
            m.ring_facade((x, y), shrink, shrink, bays, bays, z, z + height, opening / (1.0 if bays == 1 else 1.4), z + height * 0.14,
                          z + height * 0.62, lights=2, depth=0.9)
        for sx in (-1, 1):
            for sy in (-1, 1):
                m.rect_loft("ashlar", (x + sx * shrink, y + sy * shrink), [(corner, corner, z), (corner, corner, z + height * 0.5),
                                                                          (corner * 0.8, corner * 0.8, z + height * 0.56), (corner * 0.8, corner * 0.8, z + height)])
        m.cornice((x, y), shrink, shrink, z + height - 0.2, 0.9, 1.3, band="brass" if k == len(stages) - 1 else None)
        z += height
    top = half - 0.35 * (len(stages) - 1)
    m.balustrade_ring((x, y), top + 0.4, top + 0.4, z + 1.1, 3.0)
    for sx in (-1, 1):
        for sy in (-1, 1):
            m.pinnacle(x + sx * top, y + sy * top, z + 1.0, corner * 1.5, tall)
    m.spire(x, y, z + 1.0, top * 0.92, spire_height, crockets=crockets)
    for k in range(4):
        a = k * math.pi / 2
        with m.push(x + math.sin(a) * top * 0.74, y - math.cos(a) * top * 0.74, 0.0, a):
            base = z + 1.0 + spire_height * 0.05
            m.face("amber_window", ((-top * 0.16, -0.25, base), (top * 0.16, -0.25, base), (top * 0.16, -0.25, base + top * 0.6), (0, -0.25, base + top * 0.85),
                                    (-top * 0.16, -0.25, base + top * 0.6)), (0, -1, 0))
            m.gable_roof(-top * 0.26, top * 0.26, -0.2, top * 0.5, base + top * 0.6, base + top * 1.1, along="y")
    return z


def terrace(m):
    m.rect_loft("ashlar_dark", (0, 0), [(42.0, 29.0, -9.0), (42.0, 29.0, FLOOR - 0.5), (41.4, 28.4, FLOOR)])
    m.stairs(11.0, -36.0, -28.4, 0.0, FLOOR)
    for a, b in (((-41.0, -28.0), (-13.0, -28.0)), ((13.0, -28.0), (41.0, -28.0)), ((41.0, -28.0), (41.0, 28.0)), ((-41.0, 28.0), (-41.0, -28.0)),
                 ((41.0, 28.0), (-41.0, 28.0))):
        m.balustrade(a, b, FLOOR, 5.6)


def nave(m):
    length = NAVE_BACK - NAVE_FRONT
    bays = 8
    for side in (-1, 1):
        inner, outer = side * NAVE_HALF, side * AISLE_HALF
        ends = [(outer, NAVE_FRONT + 5.0), (outer, NAVE_BACK)]
        upper = [(inner, NAVE_FRONT), (inner, NAVE_BACK)]
        m.facade(*(ends if side > 0 else ends[::-1]), bays, FLOOR, AISLE_TOP, 2.6, FLOOR + 3.0, FLOOR + 9.6, lights=2, depth=0.9)
        m.facade(*(upper if side > 0 else upper[::-1]), bays, AISLE_TOP + 4.0, NAVE_EAVE, 2.8, AISLE_TOP + 6.0, NAVE_EAVE - 5.0, lights=2, depth=0.8)
        m.face("slate", ((outer, NAVE_FRONT + 5.0, AISLE_TOP + 0.4), (outer, NAVE_BACK, AISLE_TOP + 0.4), (inner, NAVE_BACK, AISLE_TOP + 4.6),
                         (inner, NAVE_FRONT + 5.0, AISLE_TOP + 4.6)), (side, 0, 2))
        step = (length - 5.0) / bays
        for k in range(bays + 1):
            y = NAVE_FRONT + 5.0 + step * k
            x = side * (AISLE_HALF + 1.4)
            m.rect_loft("ashlar", (x, y), [(1.9, 0.75, FLOOR), (1.9, 0.75, 11.0), (1.4, 0.7, 12.4), (1.4, 0.7, AISLE_TOP + 3.0)])
            m.pinnacle(x, y, AISLE_TOP + 3.0, 1.5, 8.0)
            m.flying_buttress((side * AISLE_HALF, y, AISLE_TOP + 1.0), (inner, y, NAVE_EAVE - 7.0))
            m.pinnacle(inner, y, NAVE_EAVE, 0.8, 4.4)
    m.gable_roof(-NAVE_HALF - 0.4, NAVE_HALF + 0.4, NAVE_FRONT, NAVE_BACK, NAVE_EAVE, NAVE_RIDGE, along="y")
    m.facade((AISLE_HALF, NAVE_BACK), (-AISLE_HALF, NAVE_BACK), 5, FLOOR, AISLE_TOP + 0.4, 3.4, FLOOR + 3.0, FLOOR + 9.0, lights=3)
    m.facade((NAVE_HALF, NAVE_BACK), (-NAVE_HALF, NAVE_BACK), 3, AISLE_TOP + 0.4, NAVE_EAVE, 3.6, AISLE_TOP + 4.0, NAVE_EAVE - 6.0, lights=3)


def portal(m, x, width, spring, open_door=False):
    for k in range(5):
        w = width - k * 0.75
        y = -1.6 + k * 0.55
        curve = m.arch_curve(w, FLOOR + spring, True, 10)
        for (ax, az), (bx, bz) in zip(curve, curve[1:]):
            m.beam("ashlar" if k % 2 == 0 else "brass", (x + ax, y, az), (x + bx, y, bz), 0.6, 0.42)
        for s in (-1, 1):
            m.column(x + s * w * 0.5, y, FLOOR, FLOOR + spring, 0.2, sides=8)
    inner = m.arch_curve(width - 3.4, FLOOR + spring, True, 10)
    half = width * 0.5 - 1.7
    m.face("amber_window", [(x + px, 0.86, pz) for px, pz in inner], (0, -1, 0))
    if not open_door:
        m.box("timber", (x, 0.8, FLOOR + spring * 0.5), (half * 2, 0.3, spring))
        for s in (-1, 1):
            for z in (0.2, 0.5, 0.8):
                m.box("brass", (x + s * half * 0.5, 0.6, FLOOR + spring * z), (half * 0.85, 0.14, 0.22))
        m.box("brass", (x, 0.58, FLOOR + spring * 0.5), (0.18, 0.18, spring))
    else:
        for s in (-1, 1):
            m.box("timber", (x + s * (half + 0.2), 1.4, FLOOR + spring * 0.5), (0.28, 1.8, spring))
            m.box("brass", (x + s * (half + 0.04), 1.4, FLOOR + spring * 0.5), (0.08, 1.5, 0.24))
    apex = FLOOR + spring + width * 0.87
    for s in (-1, 1):
        m.beam("ashlar", (x + s * width * 0.62, -1.7, FLOOR + spring), (x, -1.7, apex + 2.4), 0.8, 0.6)
        m.pinnacle(x + s * width * 0.64, -1.6, FLOOR + spring - 1.0, 0.9, 6.0)
    m.loft("brass", (x, -1.7, apex + 2.4), [(0.0, 0.0), (0.4, 0.5), (0.0, 1.8)], 6)


def west_front(m):
    y = NAVE_FRONT
    with m.push(0.0, y, 0.0):
        ph = 7.2
        pw = 2.4
        m.face("ashlar", ((-NAVE_HALF, 1.0, FLOOR), (-pw, 1.0, FLOOR), (-pw, 1.0, FLOOR + ph), (-NAVE_HALF, 1.0, FLOOR + ph)), (0, -1, 0))
        m.face("ashlar", ((pw, 1.0, FLOOR), (NAVE_HALF, 1.0, FLOOR), (NAVE_HALF, 1.0, FLOOR + ph), (pw, 1.0, FLOOR + ph)), (0, -1, 0))
        m.face("ashlar", ((-NAVE_HALF, 1.0, FLOOR + ph), (NAVE_HALF, 1.0, FLOOR + ph), (NAVE_HALF, 1.0, 20.0), (-NAVE_HALF, 1.0, 20.0)), (0, -1, 0))
        m.face("ashlar", ((-NAVE_HALF, 0.0, 20.0), (NAVE_HALF, 0.0, 20.0), (NAVE_HALF, 0.0, NAVE_EAVE), (-NAVE_HALF, 0.0, NAVE_EAVE)), (0, -1, 0))
        m.box("ashlar", (0, 0.2, 19.6), (NAVE_HALF * 2, 1.8, 1.2))
        portal(m, 0.0, 8.0, 7.2, open_door=True)
        m.rose_window(6.2, 30.5)
        for k in range(9):
            x = -8.0 + 2.0 * k
            m.column(x, -0.5, 20.2, 23.6, 0.2, sides=8)
        m.box("ashlar", (0, -0.4, 23.8), (NAVE_HALF * 2, 1.0, 0.5))
        m.balustrade((-NAVE_HALF, -0.6), (NAVE_HALF, -0.6), NAVE_EAVE, 2.6)
        for x in (-7.4, 7.4):
            m.banner(x, 19.0, 1.9, 10.0, reach=1.9)
    for x in (-16.5, 16.5):
        square_tower(m, x, y + 1.5, 6.4, FLOOR, (17.0, 20.0, 24.0, 18.0), 38.0, opening=4.6, corner=1.5, tall=9.0, blind_base=True)
        with m.push(x, y - 4.9, 0.0):
            portal(m, 0.0, 5.0, 5.0)
            m.banner(0.0, 37.0, 2.6, 13.0, reach=1.0)


def wings(m):
    mid = (WING_FRONT + WING_BACK) * 0.5
    for side in (-1, 1):
        near, far = side * AISLE_HALF, side * WING_HALF
        front = [(near, WING_FRONT), (far, WING_FRONT)]
        back = [(far, WING_BACK), (near, WING_BACK)]
        end = [(far, WING_FRONT), (far, WING_BACK)]
        for run, bays in ((front, 3), (back, 3), (end, 4)):
            path = run if side > 0 else run[::-1]
            m.facade(*path, bays, FLOOR, 17.0, 2.6, FLOOR + 2.6, FLOOR + 8.4, pilaster=0.9, lights=2)
            m.facade(*path, bays, 17.0, WING_EAVE, 2.6, 19.5, WING_EAVE - 6.0, pilaster=0.8, lights=2)
        x0, x1 = sorted((side * NAVE_HALF, far))
        m.gable_roof(x0, x1, WING_FRONT, WING_BACK, WING_EAVE, WING_RIDGE, along="x")
        with m.push(far, mid, 0.0, side * math.pi / 2):
            m.rose_window(2.6, WING_EAVE + 4.0, petals=8)
        for y in (WING_FRONT, WING_BACK):
            square_tower(m, far, y, 3.4, FLOOR, (15.0, 19.0, 15.0), 24.0, opening=2.4, corner=0.8, tall=5.0, crockets=4)
        square_tower(m, side * 25.0, WING_FRONT - 7.0, 3.8, FLOOR, (13.0, 14.0), 20.0, opening=2.6, corner=0.8, tall=4.4, crockets=4)


def chapels(m):
    for side in (-1, 1):
        for y, radius, height in ((-18.5, 5.4, 15.0), (23.0, 4.6, 13.0)):
            x = side * 35.0
            sides = 8
            apothem, width = radius * math.cos(math.pi / sides), 2 * radius * math.sin(math.pi / sides)
            for k in range(sides):
                a = 2 * math.pi * k / sides
                with m.push(x + math.sin(a) * apothem, y - math.cos(a) * apothem, 0.0, a):
                    m.bay(width, FLOOR, FLOOR + height, 1.9, FLOOR + 2.6, FLOOR + height * 0.62, lights=2)
                b = a + math.pi / sides
                m.pinnacle(x + math.sin(b) * (radius + 0.3), y - math.cos(b) * (radius + 0.3), FLOOR + height - 1.0, 0.8, 5.0)
                m.beam("ashlar", (x + math.sin(b) * (radius + 0.4), y - math.cos(b) * (radius + 0.4), FLOOR),
                       (x + math.sin(b) * (radius + 0.2), y - math.cos(b) * (radius + 0.2), FLOOR + height - 1.0), 0.8, 0.8)
            m.loft("ashlar", (x, y, FLOOR + height - 0.4), [(radius, 0.0), (radius + 0.7, 0.6), (radius + 0.7, 1.1)], sides, math.pi / 8 + math.pi / 2)
            m.dome(x, y, FLOOR + height + 0.7, radius * 0.95, radius * 1.25, "slate", ribs=8, rings=7)
            m.lantern(x, y, FLOOR + height + radius * 1.25 + 0.4, 0.9, 6.5)


def crossing_tower(m):
    y, half = CROSSING_Y, 8.6
    base = 44.0
    z = base
    m.rect_loft("ashlar", (0, y), [(half, half, 36.0), (half, half, base)], cap=False)
    for k, height in enumerate((20.0, 22.0)):
        h = half - 0.5 * k
        m.ring_facade((0, y), h, h, 3, 3, z, z + height, 2.7, z + 3.0, z + height * 0.68, lights=2, depth=1.1, pilaster=1.0)
        for sx in (-1, 1):
            for sy in (-1, 1):
                m.loft("ashlar", (sx * h, y + sy * h, z), [(2.0, 0.0), (2.0, height * 0.55), (1.65, height * 0.6), (1.65, height)], 8, math.pi / 8)
        m.cornice((0, y), h, h, z + height - 0.2, 1.1, 1.5, band="brass")
        z += height
    clock_half = half - 0.7
    m.ring_facade((0, y), clock_half, clock_half, 1, 1, z, z + 15.0, 0.4, z + 1.0, z + 1.6, lights=1, hood=False)
    for k in range(4):
        a = k * math.pi / 2
        with m.push(math.sin(a) * clock_half, y - math.cos(a) * clock_half, 0.0, a):
            m.clock(5.0, z + 7.5)
            m.gable_roof(-clock_half, clock_half, -0.3, clock_half, z + 15.0, z + 24.0, along="y")
            m.rose_window(1.6, z + 18.2, petals=6)
    for sx in (-1, 1):
        for sy in (-1, 1):
            cx, cy = sx * clock_half, y + sy * clock_half
            m.loft("ashlar", (cx, cy, z), [(1.9, 0.0), (1.9, 19.0), (2.3, 19.6), (2.3, 20.4)], 8, math.pi / 8)
            m.spire(cx, cy, z + 20.4, 2.0, 15.0, crockets=4)
    lantern = z + 18.0
    sides, radius = 8, 5.6
    apothem, width = radius * math.cos(math.pi / sides), 2 * radius * math.sin(math.pi / sides)
    m.loft("ashlar", (0, y, z + 14.0), [(radius + 0.6, 0.0), (radius + 0.6, 4.4)], sides, math.pi / 8)
    for k in range(sides):
        a = 2 * math.pi * k / sides
        with m.push(math.sin(a) * apothem, y - math.cos(a) * apothem, 0.0, a):
            m.bay(width, lantern, lantern + 14.0, 2.3, lantern + 1.4, lantern + 9.4, lights=2, depth=0.9, glass="lamp_glow")
        b = a + math.pi / sides
        m.pinnacle(math.sin(b) * (radius + 0.4), y - math.cos(b) * (radius + 0.4), lantern + 8.0, 1.0, 11.0)
    m.loft("ashlar", (0, y, lantern + 13.6), [(radius, 0.0), (radius + 0.9, 0.8), (radius + 0.9, 1.6)], sides, math.pi / 8)
    m.spire(0, y, lantern + 15.0, radius * 0.95, 188.0 - lantern - 15.0 - 7.0, crockets=11)


def cathedral_interior(m):
    z0 = FLOOR
    h_aisle = AISLE_TOP - 1.0
    h_nave = NAVE_EAVE - 2.0
    for s in (-1, 1):
        ix = s * (AISLE_HALF - 0.6)
        m.face("ashlar", ((ix, NAVE_FRONT + 2.0, z0), (ix, NAVE_BACK - 0.6, z0), (ix, NAVE_BACK - 0.6, h_aisle), (ix, NAVE_FRONT + 2.0, h_aisle)), (-s, 0, 0))
        m.face("ashlar_dark", ((ix, NAVE_FRONT + 2.0, h_aisle), (ix, NAVE_BACK - 0.6, h_aisle), (s * NAVE_HALF, NAVE_BACK - 0.6, h_aisle), (s * NAVE_HALF, NAVE_FRONT + 2.0, h_aisle)), (0, 0, -1))
    m.face("ashlar", ((-AISLE_HALF + 0.6, NAVE_BACK - 0.6, z0), (AISLE_HALF - 0.6, NAVE_BACK - 0.6, z0), (AISLE_HALF - 0.6, NAVE_BACK - 0.6, h_nave), (-AISLE_HALF + 0.6, NAVE_BACK - 0.6, h_nave)), (0, -1, 0))
    m.face("ashlar_dark", ((-NAVE_HALF, NAVE_FRONT + 1.4, h_nave), (NAVE_HALF, NAVE_FRONT + 1.4, h_nave), (NAVE_HALF, NAVE_BACK - 0.6, h_nave), (-NAVE_HALF, NAVE_BACK - 0.6, h_nave)), (0, 0, -1))
    for s in (-1, 1):
        m.face("ashlar", ((s * 2.4, NAVE_FRONT + 1.5, z0), (s * AISLE_HALF, NAVE_FRONT + 1.5, z0), (s * AISLE_HALF, NAVE_FRONT + 1.5, h_aisle), (s * 2.4, NAVE_FRONT + 1.5, h_aisle)), (0, 1, 0))
    m.face("ashlar", ((-2.4, NAVE_FRONT + 1.5, z0 + 7.2), (2.4, NAVE_FRONT + 1.5, z0 + 7.2), (2.4, NAVE_FRONT + 1.5, h_nave), (-2.4, NAVE_FRONT + 1.5, h_nave)), (0, 1, 0))

    m.box("fabric_red", (0.0, 0.5, z0 + 0.03), (4.2, 34.0, 0.06))
    for sx in (-2.2, 2.2):
        m.box("brass", (sx, 0.5, z0 + 0.035), (0.14, 34.0, 0.06))
    for k in range(6):
        py = -13.0 + k * 6.0
        for s in (-1, 1):
            m.column(s * 9.2, py, z0, h_aisle, 0.85, sides=10)
            m.box("brass", (s * 9.2, py, h_aisle - 0.3), (2.0, 2.0, 0.45))
            if k < 5:
                m.beam("ashlar", (s * 9.2, py, h_aisle), (s * 9.2, py + 6.0, h_aisle), 1.0, 1.2)
            m.box("planks_dark", (s * 5.2, py, z0 + 0.48), (4.6, 0.65, 0.96))
            m.box("timber", (s * 5.2, py + 0.28, z0 + 0.92), (4.6, 0.14, 0.65))
        if k in (1, 3, 5):
            m.beam("ashlar", (-9.2, py, h_nave - 1.0), (9.2, py, h_nave - 1.0), 1.1, 1.4)
            m.column(0.0, py, z0 + 13.5, h_nave - 1.0, 0.08, sides=6)
            for j in range(8):
                a = 2 * math.pi * j / 8
                m.box("brass", (math.cos(a) * 2.6, py + math.sin(a) * 2.6, z0 + 13.4), (0.8, 0.18, 0.25))
                m.box("lamp_glow", (math.cos(a) * 2.6, py + math.sin(a) * 2.6, z0 + 13.85), (0.28, 0.28, 0.55))

    for step_i in range(3):
        m.box("ashlar", (0.0, 20.5 + step_i * 0.6, z0 + 0.18 + step_i * 0.22), (14.0 - step_i * 0.8, 7.2 - step_i * 1.2, 0.36))
    m.box("ashlar", (0.0, 21.8, z0 + 1.45), (5.2, 2.0, 1.4))
    m.box("fabric_red", (0.0, 21.8, z0 + 2.18), (5.3, 2.08, 0.12))
    m.box("brass", (0.0, 22.4, z0 + 4.4), (3.8, 0.45, 4.4))
    for sx in (-4.2, 4.2):
        m.column(sx, 21.8, z0 + 0.8, z0 + 4.6, 0.24, sides=8)
        m.box("lamp_glow", (sx, 21.8, z0 + 5.0), (0.55, 0.55, 0.85))
    for lx in (-4.4, 0.0, 4.4):
        m.face("amber_window", ((lx - 1.3, NAVE_BACK - 0.8, z0 + 4.5), (lx + 1.3, NAVE_BACK - 0.8, z0 + 4.5), (lx + 1.3, NAVE_BACK - 0.8, z0 + 16.5), (lx - 1.3, NAVE_BACK - 0.8, z0 + 16.5)), (0, -1, 0))


def build():
    m = Landmark("koenigsdom")
    terrace(m)
    nave(m)
    west_front(m)
    wings(m)
    chapels(m)
    crossing_tower(m)
    cathedral_interior(m)
    m.export()


if __name__ == "__main__":
    build()
