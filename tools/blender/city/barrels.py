"""Fassgruppe: dockside cluster of three coopered oak barrels with iron hoops, brass bungs and timber chocks."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("barrels")


def oak_barrel(x, y, z, r, h):
    prof = [
        (0.0, 0.025),
        (r * 0.78, 0.025),
        (r * 0.80, 0.0),
        (r * 0.85, 0.0),
        (r * 0.96, h * 0.22),
        (r, h * 0.50),
        (r * 0.96, h * 0.78),
        (r * 0.85, h),
        (r * 0.80, h),
        (r * 0.78, h - 0.03),
        (0.0, h - 0.03),
    ]
    p.lathe("planks_dark", (x, y, z), prof, segs=10, smooth=False)
    p.cyl("timber", (x, y, z + h - 0.036), r * 0.77, r * 0.77, 0.012, segs=10, smooth=False)
    for frac, rf in ((0.12, 0.96), (0.36, 1.035), (0.64, 1.035), (0.88, 0.96)):
        p.cyl("iron", (x, y, z + h * frac - 0.02), r * rf, r * rf, 0.04, segs=10, smooth=False)
    p.cyl("brass", (x + 0.11, y - 0.05, z + h - 0.03), 0.026, 0.022, 0.024, segs=6)


oak_barrel(-0.36, 0.22, 0.0, 0.37, 0.98)
oak_barrel(0.38, 0.18, 0.0, 0.35, 0.92)
oak_barrel(-0.02, -0.36, 0.0, 0.34, 0.88)
p.cyl("brass", (-0.02, -0.70, 0.44), 0.024, 0.020, 0.04, segs=8, rot=(math.pi / 2, 0, 0))
p.finish(1200)
