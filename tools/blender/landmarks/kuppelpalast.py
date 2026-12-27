"""Kuppelpalast (Innenstadt): pale domed government palace with arcades and red banners.

Concept: docs/concept/city_aetherhaven.png, panel "Innenstadt". 60 m wide, 26 m deep, 61 m to the finial.
Run: python -I tools/blender/landmarks/kuppelpalast.py   (MM_PREVIEW=<dir> adds Cycles renders)
"""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))

from mm_landmark import Landmark  # noqa: E402

HALF_WIDTH, HALF_DEPTH = 30.0, 13.0
FLOOR, NOBILE, ATTIC, ROOF = 1.7, 8.2, 19.4, 24.0
PORTICO_FRONT = -17.5
PORTICO_HALF = 11.0


def wing(m, side):
    x0, x1 = (-HALF_WIDTH, -PORTICO_HALF) if side < 0 else (PORTICO_HALF, HALF_WIDTH)
    front = -HALF_DEPTH
    m.facade((x0, front), (x1, front), 4, FLOOR, NOBILE - 0.8, 2.9, FLOOR, 5.0, pilaster=1.0, wall="ashlar", pointed=False, depth=1.4, lights=1)
    m.facade((x0, front), (x1, front), 4, NOBILE, ATTIC, 2.6, NOBILE + 1.4, NOBILE + 7.6, pilaster=0.8, wall="plaster_cream", pointed=False, lights=2)
    m.facade((x0, front), (x1, front), 4, ATTIC + 1.0, ROOF, 1.5, ATTIC + 1.7, ATTIC + 3.0, wall="plaster_cream", pointed=False, lights=2, hood=False, steps=12)
    width = (x1 - x0) / 4
    with m.push(0, front, 0):
        for k in (1, 2, 3):
            m.banner(x0 + width * k, ATTIC - 0.6, 1.7, 8.2, reach=1.0)


def sides_and_rear(m):
    corners = [(HALF_WIDTH, -HALF_DEPTH), (HALF_WIDTH, HALF_DEPTH), (-HALF_WIDTH, HALF_DEPTH), (-HALF_WIDTH, -HALF_DEPTH)]
    for a, b, bays in ((corners[0], corners[1], 5), (corners[1], corners[2], 12), (corners[2], corners[3], 5)):
        m.facade(a, b, bays, FLOOR, NOBILE - 0.8, 2.4, FLOOR + 1.0, 5.0, pilaster=0.9, wall="ashlar", pointed=False, depth=0.9)
        m.facade(a, b, bays, NOBILE, ATTIC, 2.4, NOBILE + 1.4, NOBILE + 7.6, pilaster=0.7, wall="plaster_cream", pointed=False)
        m.facade(a, b, bays, ATTIC + 1.0, ROOF, 1.5, ATTIC + 1.7, ATTIC + 3.0, wall="plaster_cream", pointed=False, hood=False, steps=12)


def portico(m):
    y, half = PORTICO_FRONT, PORTICO_HALF
    pw = 3.2
    ph = 5.0
    m.facade((-half, y + 2.6), (-pw, y + 2.6), 1, FLOOR, NOBILE - 0.8, 3.6, FLOOR, 4.6, wall="ashlar", pointed=False, depth=1.8, lights=2)
    m.facade((pw, y + 2.6), (half, y + 2.6), 1, FLOOR, NOBILE - 0.8, 3.6, FLOOR, 4.6, wall="ashlar", pointed=False, depth=1.8, lights=2)
    m.box("ashlar", (0.0, y + 2.6, FLOOR + ph + (NOBILE - 0.8 - FLOOR - ph) * 0.5), (pw * 2.0 + 0.2, 1.4, max(0.4, NOBILE - 0.8 - FLOOR - ph)))
    for s in (-1, 1):
        m.box("brass", (s * (pw + 0.16), y + 2.6, FLOOR + ph * 0.5), (0.34, 1.65, ph))
    m.box("brass", (0.0, y + 2.6, FLOOR + ph + 0.2), (pw * 2.0 + 0.7, 1.75, 0.4))
    m.facade((-half, y + 2.6), (half, y + 2.6), 3, NOBILE, ATTIC, 3.8, NOBILE + 0.8, NOBILE + 7.4, wall="plaster_cream", pointed=False, lights=3)
    for x in (-half, half):
        inner = (x, y + 2.6)
        outer = (x, -HALF_DEPTH)
        m.facade(*((outer, inner) if x < 0 else (inner, outer)), 1, FLOOR, ATTIC, 0.8, FLOOR + 3, FLOOR + 6, pointed=False, wall="ashlar")
    m.box("ashlar", (0, y + 1.3, NOBILE - 0.4), (half * 2 + 1.0, 3.4, 0.8))
    for x in (-10.2, -7.0, -3.6, 3.6, 7.0, 10.2):
        m.box("ashlar", (x, y + 1.0, (FLOOR + NOBILE) * 0.5 - 0.4), (1.7, 1.9, NOBILE - FLOOR - 0.8))
        m.column(x, y + 1.0, NOBILE, ATTIC, 0.72, sides=14)
    m.balustrade((-half, y + 0.1), (half, y + 0.1), NOBILE, 3.4)
    m.box("ashlar", (0, y + 1.6, ATTIC + 0.9), (half * 2 + 1.6, 4.0, 1.8))
    m.box("brass", (0, y - 0.45, ATTIC + 0.9), (half * 2 + 0.6, 0.12, 0.5))
    m.gable_roof(-half - 1.2, half + 1.2, y - 0.9, 0.0, ATTIC + 1.8, ATTIC + 7.0, along="y", wall="plaster_cream")
    with m.push(0, y - 0.9, 0):
        m.clock(1.55, ATTIC + 4.0)
    for x in (-half - 1.2, 0.0, half + 1.2):
        statue(m, x, y - 0.4, ATTIC + (7.2 if x == 0.0 else 2.2), 2.9)
    for x in (-5.3, 5.3):
        with m.push(0, y + 2.6, 0):
            m.banner(x * 0.7, ATTIC - 0.4, 1.5, 7.0, reach=0.6)


def statue(m, x, y, z, height):
    h = height
    m.box("ashlar", (x, y, z + h * 0.09), (h * 0.36, h * 0.36, h * 0.18))
    m.loft("ashlar", (x, y, z + h * 0.18), [(h * 0.15, 0.0), (h * 0.11, h * 0.3), (h * 0.13, h * 0.5), (h * 0.05, h * 0.6)], 8, smooth=True)
    m.loft("ashlar", (x, y, z + h * 0.77), [(0.0, 0.0), (h * 0.06, h * 0.06), (0.0, h * 0.15)], 8, smooth=True)
    m.beam("ashlar", (x + h * 0.1, y, z + h * 0.64), (x + h * 0.22, y - h * 0.08, z + h * 0.56), h * 0.06, h * 0.06)
    m.beam("brass", (x + h * 0.22, y - h * 0.08, z + h * 0.18), (x + h * 0.22, y - h * 0.08, z + h * 1.08), h * 0.025, h * 0.025)


def central_dome(m):
    y = -1.0
    m.rect_loft("ashlar", (0, y), [(12.6, 11.4, ROOF), (12.6, 11.4, ROOF + 3.4), (13.1, 11.9, ROOF + 3.8), (13.1, 11.9, ROOF + 4.4)])
    base = ROOF + 4.4
    m.loft("ashlar", (0, y, base), [(11.2, 0.0), (11.2, 0.8), (10.6, 1.0)], 32)
    radius, drum = 9.2, 9.6
    sides = 16
    apothem = radius * math.cos(math.pi / sides)
    width = 2 * radius * math.sin(math.pi / sides)
    for k in range(sides):
        a = 2 * math.pi * k / sides
        with m.push(math.sin(a) * apothem, y - math.cos(a) * apothem, 0.0, a):
            m.bay(width, base + 1.0, base + drum, 1.7, base + 2.4, base + 6.6, pointed=False, wall="plaster_cream", steps=12)
        b = a + math.pi / sides
        m.column(math.sin(b) * (radius + 0.9), y - math.cos(b) * (radius + 0.9), base + 1.0, base + drum - 0.4, 0.42, sides=8)
    top = base + drum
    m.loft("ashlar", (0, y, top - 0.4), [(10.6, 0.0), (10.9, 0.5), (11.4, 0.9), (11.4, 1.4), (9.6, 1.6)], 32)
    for k in range(sides):
        b = 2 * math.pi * (k + 0.5) / sides
        m.loft("ashlar", (math.sin(b) * 10.7, y - math.cos(b) * 10.7, top + 1.0), [(0.3, 0.0), (0.42, 0.5), (0.16, 1.0), (0.3, 1.3), (0.0, 1.9)], 8)
    m.dome(0, y, top + 1.2, 9.4, 11.6, "slate", ribs=16, rings=10)
    for k in range(8):
        a = 2 * math.pi * (k + 0.5) / 8
        with m.push(math.sin(a) * 8.6, y - math.cos(a) * 8.6, top + 1.2, a):
            m.box("ashlar", (0, 0.6, 2.2), (1.7, 1.8, 2.6))
            m.face("amber_window", [(math.cos(t) * 0.55, -0.32, 2.3 + math.sin(t) * 0.8) for t in (2 * math.pi * i / 12 for i in range(12))], (0, -1, 0))
            m.gable_roof(-1.05, 1.05, -0.4, 2.2, 3.5, 4.4, along="y")
    m.lantern(0, y, top + 12.4, 1.9, 9.0)


def corner_pavilion(m, x):
    y = -HALF_DEPTH + 4.0
    m.rect_loft("ashlar", (x, y), [(4.7, 4.7, ROOF), (4.7, 4.7, ROOF + 1.4)])
    m.ring_facade((x, y), 4.2, 4.2, 2, 2, ROOF + 1.4, ROOF + 7.4, 1.6, ROOF + 2.4, ROOF + 5.0, pilaster=0.6, wall="plaster_cream", pointed=False, steps=12)
    m.cornice((x, y), 4.2, 4.2, ROOF + 7.4, 0.6, 1.0, band="brass")
    m.dome(x, y, ROOF + 8.4, 4.1, 5.2, "slate", ribs=12, rings=7)
    m.lantern(x, y, ROOF + 13.4, 0.85, 5.0)
    for sx in (-1, 1):
        for sy in (-1, 1):
            m.pinnacle(x + sx * 4.3, y + sy * 4.3, ROOF + 8.4, 0.7, 3.4)


def palace_interior(m):
    z0 = FLOOR
    h_hall = 17.5
    iw, id_ = HALF_WIDTH - 1.2, HALF_DEPTH - 1.0
    m.face("plaster_cream", ((-iw, id_, z0), (iw, id_, z0), (iw, id_, z0 + h_hall), (-iw, id_, z0 + h_hall)), (0, -1, 0))
    for s in (-1, 1):
        m.face("plaster_cream", ((s * iw, -id_, z0), (s * iw, id_, z0), (s * iw, id_, z0 + h_hall), (s * iw, -id_, z0 + h_hall)), (-s, 0, 0))
        m.face("plaster_cream", ((s * 3.2, -id_, z0), (s * iw, -id_, z0), (s * iw, -id_, z0 + h_hall), (s * 3.2, -id_, z0 + h_hall)), (0, 1, 0))
    m.face("plaster_cream", ((-3.2, -id_, z0 + 5.0), (3.2, -id_, z0 + 5.0), (3.2, -id_, z0 + h_hall), (-3.2, -id_, z0 + h_hall)), (0, 1, 0))
    m.face("ashlar", ((-iw, -id_, z0 + h_hall), (iw, -id_, z0 + h_hall), (iw, id_, z0 + h_hall), (-iw, id_, z0 + h_hall)), (0, 0, -1))
    m.box("lamp_glow", (0.0, -1.0, z0 + h_hall - 0.25), (10.5, 10.5, 0.35))
    m.box("brass", (0.0, -1.0, z0 + h_hall - 0.5), (11.6, 11.6, 0.45))

    m.box("fabric_red", (0.0, -2.5, z0 + 0.03), (5.0, 24.0, 0.06))
    for sx in (-2.6, 2.6):
        m.box("brass", (sx, -2.5, z0 + 0.035), (0.16, 24.0, 0.06))
    for sx in (-12.0, -6.0, 6.0, 12.0):
        for sy in (-7.5, 0.0, 7.5):
            m.column(sx, sy, z0, z0 + h_hall, 0.72, sides=12)
            m.box("brass", (sx, sy, z0 + h_hall - 0.4), (1.7, 1.7, 0.45))
    for cx in (-16.0, 0.0, 16.0):
        m.column(cx, -1.0, z0 + 11.2, z0 + h_hall, 0.08, sides=6)
        for j in range(8):
            a = 2 * math.pi * j / 8
            m.box("brass", (cx + math.cos(a) * 2.2, -1.0 + math.sin(a) * 2.2, z0 + 11.1), (0.7, 0.16, 0.22))
            m.box("lamp_glow", (cx + math.cos(a) * 2.2, -1.0 + math.sin(a) * 2.2, z0 + 11.5), (0.26, 0.26, 0.48))

    for step_i in range(3):
        m.box("ashlar", (0.0, 9.2 + step_i * 0.45, z0 + 0.16 + step_i * 0.20), (10.0 - step_i * 1.0, 5.4 - step_i * 0.9, 0.32))
    m.box("brass", (0.0, 10.4, z0 + 1.85), (2.2, 1.5, 2.4))
    m.box("fabric_red", (0.0, 10.2, z0 + 1.95), (1.6, 1.2, 2.1))
    for sx in (-3.6, 3.6):
        m.column(sx, 9.8, z0 + 0.6, z0 + 4.4, 0.22, sides=8)
        m.box("lamp_glow", (sx, 9.8, z0 + 4.75), (0.50, 0.50, 0.75))
    for sx in (-20.0, 20.0):
        m.box("planks_dark", (sx, 0.0, z0 + 0.55), (5.5, 2.2, 1.1))
        m.box("fabric_red", (sx, 0.0, z0 + 1.12), (4.8, 1.6, 0.08))


def build():
    m = Landmark("kuppelpalast")
    m.rect_loft("ashlar_dark", (0, 0), [(HALF_WIDTH + 1.2, HALF_DEPTH + 1.2, -7.0), (HALF_WIDTH + 1.2, HALF_DEPTH + 1.2, FLOOR - 0.3),
                                        (HALF_WIDTH + 0.8, HALF_DEPTH + 0.8, FLOOR)])
    m.box("ashlar_dark", (0, PORTICO_FRONT + 2.0, (FLOOR - 7.0) * 0.5), (PORTICO_HALF * 2 + 2.4, 6.0, FLOOR + 7.0))
    m.stairs(8.2, PORTICO_FRONT - 5.2, PORTICO_FRONT - 1.0, 0.0, FLOOR)
    for side in (-1, 1):
        wing(m, side)
    sides_and_rear(m)
    portico(m)
    palace_interior(m)
    m.cornice((0, 0), HALF_WIDTH, HALF_DEPTH, NOBILE - 0.8, 0.5, 0.8)
    m.cornice((0, 0), HALF_WIDTH, HALF_DEPTH, ATTIC, 0.8, 1.0, band="brass")
    m.cornice((0, 0), HALF_WIDTH, HALF_DEPTH, ROOF - 0.9, 0.8, 0.9)
    m.balustrade_ring((0, 0), HALF_WIDTH + 0.3, HALF_DEPTH + 0.3, ROOF, 4.75)
    m.rect_loft("slate", (0, 0), [(HALF_WIDTH - 1.5, HALF_DEPTH - 1.5, ROOF), (HALF_WIDTH - 5.0, HALF_DEPTH - 5.0, ROOF + 3.2)])
    central_dome(m)
    for x in (-HALF_WIDTH + 4.0, HALF_WIDTH - 4.0):
        corner_pavilion(m, x)
    for x in (-18.0, 18.0):
        for y in (-HALF_DEPTH + 0.2, HALF_DEPTH - 0.2):
            statue(m, x, y, ROOF + 1.2, 2.6)
    m.export()


if __name__ == "__main__":
    build()
