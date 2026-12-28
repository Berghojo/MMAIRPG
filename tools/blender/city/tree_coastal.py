"""Kuestenkiefer: harbour stone pine bent by the wind, exposed roots, flat needle pads on bare twisted limbs."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402
import foliage_kit as fk  # noqa: E402

p = Piece("tree_coastal")
for k in range(5):
    a = k * math.tau / 5.0 + 0.2
    ca, sa = math.cos(a), math.sin(a)
    fk.limb(p, "bark", [(ca * 0.86, sa * 0.86, -0.08), (ca * 0.48, sa * 0.48, 0.12), (ca * 0.14, sa * 0.14, 0.65)], [0.04, 0.10, 0.13], segs=5)
fk.limb(p, "bark", [(0, 0, -0.06), (0.10, -0.03, 0.8), (0.34, -0.10, 1.7), (0.50, -0.16, 2.6), (0.86, -0.28, 3.5), (1.20, -0.38, 4.5)],
        [0.36, 0.26, 0.22, 0.18, 0.13, 0.05], segs=9)

LIMBS = (
    ((0.42, -0.13, 2.20), (0.05, 0.10, 2.95), (-0.34, 0.26, 3.55), (-0.95, 0.42, 4.05)),
    ((0.58, -0.18, 2.80), (0.66, 0.26, 3.60), (0.60, 0.58, 4.25), (0.72, 0.95, 4.75)),
    ((0.80, -0.26, 3.35), (1.25, -0.52, 3.80), (1.72, -0.62, 3.95), (2.25, -0.70, 4.20)),
    ((0.70, -0.22, 3.10), (0.62, -0.72, 3.70), (0.44, -1.06, 4.10), (0.34, -1.42, 4.35)),
)
for points in LIMBS:
    fk.limb(p, "bark", points, [0.12, 0.09, 0.07, 0.02], segs=6)
    x, y, z = points[2]
    fk.limb(p, "bark", [(x, y, z), (x + 0.36, y - 0.22, z + 0.42)], [0.045, 0.01], segs=4)
fk.limb(p, "bark", [(0.30, -0.08, 1.55), (-0.10, -0.24, 1.80), (-0.30, -0.28, 1.72)], [0.07, 0.04, 0.012], segs=5)

PADS = (
    ((1.15, -0.36, 4.85), (1.70, 1.55, 0.52), 62),
    ((-0.80, 0.38, 4.25), (1.20, 1.05, 0.42), 42),
    ((0.72, 0.92, 4.98), (1.15, 1.00, 0.42), 40),
    ((2.20, -0.66, 4.32), (1.05, 0.95, 0.38), 36),
    ((0.36, -1.32, 4.52), (1.05, 0.92, 0.38), 36),
)
for number, (center, radii, count) in enumerate(PADS):
    fk.crown(p, "foliage_pine", center, radii, count, 0.52, phase=number * 1.6, lowest=-0.35)
p.finish()
