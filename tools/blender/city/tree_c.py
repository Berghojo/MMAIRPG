"""Hoflinde C: low, spreading courtyard linden with long level boughs."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402
import foliage_kit as fk  # noqa: E402

p = Piece("tree_c")
for k in range(6):
    a = k * math.tau / 6.0
    ca, sa = math.cos(a), math.sin(a)
    fk.limb(p, "bark", [(ca * 0.76, sa * 0.76, -0.10), (ca * 0.42, sa * 0.42, 0.12), (ca * 0.18, sa * 0.18, 0.95)], [0.05, 0.12, 0.15], segs=5)
fk.limb(p, "bark", [(0, 0, -0.08), (-0.04, 0.02, 0.9), (0.04, -0.03, 1.9), (0.0, 0.02, 2.9), (0.06, -0.05, 4.7)], [0.44, 0.32, 0.28, 0.21, 0.05], segs=9)

BOUGHS = (
    ((0.02, 0.00, 1.80), (0.70, 0.12, 2.45), (1.35, 0.30, 2.85), (2.05, 0.44, 3.30)),
    ((0.02, -0.02, 1.95), (-0.68, -0.20, 2.60), (-1.30, -0.42, 2.95), (-1.98, -0.60, 3.45)),
    ((0.00, 0.00, 2.30), (0.14, -0.62, 3.00), (0.10, -1.18, 3.45), (0.30, -1.75, 3.95)),
    ((0.00, 0.00, 2.45), (-0.16, 0.64, 3.15), (-0.22, 1.20, 3.60), (-0.44, 1.76, 4.10)),
)
for points in BOUGHS:
    fk.limb(p, "bark", points, [0.17, 0.13, 0.09, 0.025], segs=6)
    x, y, z = points[2]
    for side in (-1.0, 1.0):
        fk.limb(p, "bark", [(x, y, z), (x - side * y * 0.5, y + side * x * 0.5, z + 0.55)], [0.055, 0.012], segs=4)

CROWNS = (
    ((0.00, 0.00, 4.25), (1.95, 1.85, 1.05), 60),
    ((1.80, 0.40, 3.35), (1.30, 1.22, 0.80), 44),
    ((-1.75, -0.52, 3.50), (1.30, 1.22, 0.82), 44),
    ((0.22, -1.62, 3.98), (1.22, 1.12, 0.80), 40),
    ((-0.36, 1.62, 4.12), (1.22, 1.12, 0.80), 40),
    ((0.10, 0.05, 5.10), (1.30, 1.25, 0.82), 42),
)
for number, (center, radii, count) in enumerate(CROWNS):
    fk.crown(p, "foliage", center, radii, count, 0.62, phase=number * 1.4)
p.finish()
