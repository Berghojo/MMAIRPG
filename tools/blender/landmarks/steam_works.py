"""Dampfwerk (skyline): the city's boiler hall under a glazed iron vault, with four great stacks.

Concept: docs/concept/city_aetherhaven.png, title panel, the works right of the cathedral hill. 66 m wide, 44 m deep, 96 m high.
The stack mouths are mirrored in STEAM_WORKS_STACKS (game/atmosphere.cpp).
Run: python -I tools/blender/landmarks/steam_works.py   (MM_PREVIEW=<dir> adds Cycles renders)
"""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))

from mm_landmark import Landmark  # noqa: E402

FLOOR = 1.0
HALL_X, HALL_FRONT, HALL_BACK, EAVE = 24.0, -18.0, 8.0, 18.0
STACKS = ((-25.0, 14.0, 96.0), (-9.0, 16.0, 84.0), (9.0, 16.0, 90.0), (25.0, 14.0, 74.0))


def hall(m):
    m.rect_loft("ashlar_dark", (0, 0), [(33.0, 22.0, -6.0), (33.0, 22.0, FLOOR - 0.3), (32.6, 21.6, FLOOR)])
    corners = [(-HALL_X, HALL_FRONT), (HALL_X, HALL_FRONT), (HALL_X, HALL_BACK), (-HALL_X, HALL_BACK)]
    for k, bays in enumerate((7, 4, 7, 4)):
        m.facade(corners[k], corners[(k + 1) % 4], bays, FLOOR, EAVE, 4.0, FLOOR + 1.4, FLOOR + 9.0, pilaster=1.2, wall="brick_soot", glass="amber_window",
                 pointed=False, lights=3, steps=10)
    middle, half = (HALL_FRONT + HALL_BACK) * 0.5, (HALL_BACK - HALL_FRONT) * 0.5
    m.cornice((0, middle), HALL_X, half, EAVE - 0.4, 1.2, 1.8, band="brass")
    steps, rise = 12, 11.0
    arc = [(middle - math.cos(math.pi * k / steps) * (half - 0.4), EAVE + 1.2 + math.sin(math.pi * k / steps) * rise) for k in range(steps + 1)]
    for k, ((y0, z0), (y1, z1)) in enumerate(zip(arc, arc[1:])):
        mat = "amber_window" if k in (3, 4, 7, 8) else "copper"
        m.face(mat, ((-HALL_X, y0, z0), (HALL_X, y0, z0), (HALL_X, y1, z1), (-HALL_X, y1, z1)), (0, y0 + y1 - 2 * middle, z0 + z1 - 2 * EAVE))
        for j in range(13):
            x = -HALL_X + 4.0 * j
            m.beam("iron", (x, y0, z0 + 0.1), (x, y1, z1 + 0.1), 0.45, 0.6)
    for x, out in ((-HALL_X, -1), (HALL_X, 1)):
        m.face("amber_window", [(x, y, z) for y, z in arc], (out, 0, 0))
        for k in range(1, steps):
            m.beam("iron", (x + out * 0.1, middle, EAVE + 1.4), (x + out * 0.1, *arc[k]), 0.25, 0.25)
    m.box("copper", (0, middle, EAVE + rise + 2.0), (HALL_X * 1.6, 3.0, 2.4))


def gatehouse(m):
    with m.push(0.0, HALL_FRONT - 2.0, 0.0):
        m.bay(16.0, FLOOR, 24.0, 8.0, FLOOR + 0.1, FLOOR + 9.0, wall="ashlar", glass="lamp_glow", pointed=False, depth=1.8, lights=3)
        m.gable_roof(-8.0, 8.0, -0.4, 12.0, 24.0, 31.0)
        m.clock(1.9, 26.4)
    for x in (-10.4, 10.4):
        m.ring_facade((x, HALL_FRONT - 1.0), 2.8, 2.8, 1, 1, FLOOR, 26.0, 1.8, 6.0, 19.0, steps=6)
        m.cornice((x, HALL_FRONT - 1.0), 2.8, 2.8, 25.6, 0.7, 1.2, band="brass")
        m.dome(x, HALL_FRONT - 1.0, 26.8, 2.9, 4.2, "copper", ribs=8, rings=5)
        m.lantern(x, HALL_FRONT - 1.0, 30.6, 0.8, 5.5, "copper")


def stack(m, x, y, top):
    m.rect_loft("ashlar", (x, y), [(4.2, 4.2, FLOOR), (4.2, 4.2, 13.0), (3.6, 3.6, 14.4)])
    m.cornice((x, y), 3.9, 3.9, 12.0, 0.6, 1.0)
    shaft = top - 14.4
    m.loft("brick_soot", (x, y, 14.4), [(3.3, 0.0), (2.75, shaft * 0.5), (2.35, shaft * 0.9)], 16, cap=False)
    m.loft("ashlar", (x, y, 14.4 + shaft * 0.9), [(2.35, 0.0), (3.3, shaft * 0.03), (3.3, shaft * 0.05), (2.8, shaft * 0.065), (2.9, shaft * 0.1)], 16, cap=False)
    m.loft("iron", (x, y, top - 1.0), [(2.6, 0.0), (0.0, 0.01)], 16)
    for share in (0.12, 0.32, 0.52, 0.72):
        r = 3.3 - (3.3 - 2.35) * share / 0.9 + 0.14
        m.loft("brass", (x, y, 14.4 + shaft * share), [(r - 0.1, 0.0), (r + 0.1, 0.2), (r + 0.1, 0.8), (r - 0.1, 1.0)], 16, cap=False)
    for k in range(8):
        a = 2 * math.pi * k / 8
        m.beam("ashlar", (x + math.cos(a) * 2.5, y + math.sin(a) * 2.5, 14.4 + shaft * 0.86),
               (x + math.cos(a) * 3.2, y + math.sin(a) * 3.2, 14.4 + shaft * 0.93), 0.4, 0.4)


def boilers(m):
    for x in (-17.0, 0.0, 17.0):
        for k in range(12):
            a0, a1 = math.pi * k / 12, math.pi * (k + 1) / 12
            m.face("copper", ((x + math.cos(a0) * 4.0, 8.0, 5.0 + math.sin(a0) * 4.0), (x + math.cos(a1) * 4.0, 8.0, 5.0 + math.sin(a1) * 4.0),
                              (x + math.cos(a1) * 4.0, 20.0, 5.0 + math.sin(a1) * 4.0), (x + math.cos(a0) * 4.0, 20.0, 5.0 + math.sin(a0) * 4.0)),
                   (math.cos(a0) + math.cos(a1), 0, math.sin(a0) + math.sin(a1)))
            m.face("iron", ((x, 20.0, 5.0), (x + math.cos(a0) * 4.0, 20.0, 5.0 + math.sin(a0) * 4.0), (x + math.cos(a1) * 4.0, 20.0, 5.0 + math.sin(a1) * 4.0)), (0, 1, 0))
        m.box("iron", (x, 14.0, 3.0), (8.2, 12.0, 4.0))
        m.beam("brass", (x, 18.0, 9.2), (x, 18.0, 13.0), 1.2, 1.2)
    m.beam("brass", (-25.0, 18.0, 13.0), (25.0, 18.0, 13.0), 1.6, 1.6)


def main():
    m = Landmark("steam_works")
    hall(m)
    gatehouse(m)
    boilers(m)
    for spot in STACKS:
        stack(m, *spot)
    m.export()


if __name__ == "__main__":
    main()
