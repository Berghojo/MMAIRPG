"""Zwillingsmuenster (skyline): a parish minster with two unequal gothic spires over the roofs of the city.

Concept: docs/concept/city_aetherhaven.png, the spires left and right of the cathedral hill. 40 m wide, 62 m deep, 124 m high.
Run: python -I tools/blender/landmarks/twin_minster.py   (MM_PREVIEW=<dir> adds Cycles renders)
"""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from koenigsdom import square_tower  # noqa: E402
from mm_landmark import Landmark  # noqa: E402

FLOOR = 1.6
FRONT, BACK = -20.0, 30.0
NAVE_HALF, EAVE, RIDGE = 8.0, 27.0, 40.0
AISLE_HALF, AISLE_TOP = 15.0, 13.0


def base(m):
    m.rect_loft("ashlar_dark", (0, 2), [(20.0, 31.0, -6.0), (20.0, 31.0, FLOOR - 0.4), (19.5, 30.5, FLOOR)])
    m.stairs(6.0, -32.4, -28.5, 0.0, FLOOR)


def nave(m):
    bays = 6
    for side in (-1, 1):
        for x, z0, z1, sill, spring in ((AISLE_HALF, FLOOR, AISLE_TOP, FLOOR + 2.4, FLOOR + 6.8), (NAVE_HALF, AISLE_TOP + 3.0, EAVE, AISLE_TOP + 4.6, EAVE - 4.2)):
            run = [(side * x, FRONT), (side * x, BACK)]
            m.facade(*(run if side > 0 else run[::-1]), bays, z0, z1, 2.6, sill, spring, lights=2, steps=8)
        m.face("slate", ((side * (AISLE_HALF + 0.4), FRONT, AISLE_TOP), (side * (AISLE_HALF + 0.4), BACK, AISLE_TOP), (side * NAVE_HALF, BACK, AISLE_TOP + 4.0),
                         (side * NAVE_HALF, FRONT, AISLE_TOP + 4.0)), (side, 0, 2))
        for k in range(1, bays + 1):
            y = FRONT + (BACK - FRONT) * k / bays
            m.rect_loft("ashlar", (side * (AISLE_HALF + 0.9), y), [(1.3, 0.6, FLOOR), (1.3, 0.6, 8.0), (0.9, 0.5, 9.2), (0.9, 0.5, AISLE_TOP + 2.0)])
            m.pinnacle(side * (AISLE_HALF + 0.9), y, AISLE_TOP + 2.0, 1.1, 6.0)
            m.flying_buttress((side * AISLE_HALF, y, AISLE_TOP + 0.6), (side * NAVE_HALF, y, EAVE - 5.0), 0.7, 7)
    m.gable_roof(-NAVE_HALF - 0.4, NAVE_HALF + 0.4, FRONT, BACK, EAVE, RIDGE)
    m.facade((AISLE_HALF, BACK), (-AISLE_HALF, BACK), 5, FLOOR, EAVE, 3.0, FLOOR + 4.0, EAVE - 7.0, lights=2, steps=8)
    m.spire(0.0, 14.0, RIDGE - 1.5, 2.2, 25.0, crockets=4)


def west_front(m):
    with m.push(0.0, FRONT - 1.0, 0.0):
        m.bay(NAVE_HALF * 2, FLOOR, 15.0, 5.2, FLOOR + 0.1, FLOOR + 5.0, glass="timber", depth=2.0, lights=2)
        m.face("ashlar", ((-NAVE_HALF, 0, 15.0), (NAVE_HALF, 0, 15.0), (NAVE_HALF, 0, EAVE + 3.0), (-NAVE_HALF, 0, EAVE + 3.0)), (0, -1, 0))
        m.rose_window(4.6, 22.0, petals=10)
        m.box("ashlar", (0, -0.3, 15.2), (NAVE_HALF * 2, 1.2, 0.8))
        m.balustrade((-NAVE_HALF, -0.4), (NAVE_HALF, -0.4), EAVE + 3.0, 4.0)
    square_tower(m, -13.0, FRONT - 2.0, 5.6, FLOOR, (15.0, 17.0, 19.0, 13.0), 58.0, opening=3.6, corner=1.3, tall=8.0, crockets=8)
    square_tower(m, 13.0, FRONT - 2.0, 5.6, FLOOR, (15.0, 17.0, 16.0), 46.0, opening=3.6, corner=1.3, tall=7.0, crockets=7)
    for k in range(4):
        a = k * math.pi / 2
        with m.push(13.0 + math.sin(a) * 5.3, FRONT - 2.0 - math.cos(a) * 5.3, 0.0, a):
            m.clock(2.5, 44.5)


def main():
    m = Landmark("twin_minster")
    base(m)
    nave(m)
    west_front(m)
    m.export()


if __name__ == "__main__":
    main()
