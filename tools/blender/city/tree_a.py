"""Parkbaum A: broad park oak with flared roots, four heavy boughs and leafy crowns that let the limbs show."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402
import foliage_kit as fk  # noqa: E402

p = Piece("tree_a")
for k in range(5):
    a = k * math.tau / 5.0 + 0.3
    ca, sa = math.cos(a), math.sin(a)
    fk.limb(p, "bark", [(ca * 0.72, sa * 0.72, -0.10), (ca * 0.40, sa * 0.40, 0.12), (ca * 0.16, sa * 0.16, 0.95)], [0.05, 0.13, 0.15], segs=5)
fk.limb(p, "bark", [(0, 0, -0.08), (0.03, -0.02, 0.8), (-0.02, 0.03, 1.7), (0.05, -0.04, 2.6), (0.08, -0.06, 3.6), (0.02, 0.10, 5.2)],
        [0.40, 0.29, 0.26, 0.22, 0.15, 0.05], segs=9)

BOUGHS = (
    ((0.00, 0.00, 1.95), (0.52, -0.22, 2.75), (1.10, -0.50, 3.25), (1.75, -0.78, 3.95)),
    ((0.00, 0.02, 2.20), (-0.50, 0.26, 2.95), (-1.05, 0.60, 3.45), (-1.62, 0.86, 4.05)),
    ((0.05, 0.00, 2.70), (0.16, 0.46, 3.50), (0.24, 0.92, 4.10), (0.46, 1.36, 4.75)),
    ((0.05, 0.00, 2.85), (-0.16, -0.46, 3.65), (-0.42, -0.94, 4.15), (-0.62, -1.38, 4.70)),
)
for points in BOUGHS:
    fk.limb(p, "bark", points, [0.16, 0.12, 0.08, 0.025], segs=6)
    x, y, z = points[2]
    for side in (-1.0, 1.0):
        fk.limb(p, "bark", [(x, y, z), (x - side * y * 0.5, y + side * x * 0.5, z + 0.62)], [0.055, 0.012], segs=4)

CROWNS = (
    ((0.05, 0.00, 4.60), (1.95, 1.90, 1.25), 66),
    ((1.62, -0.72, 3.95), (1.25, 1.20, 0.86), 44),
    ((-1.55, 0.82, 4.10), (1.25, 1.20, 0.88), 44),
    ((0.45, 1.45, 4.85), (1.15, 1.10, 0.85), 38),
    ((-0.62, -1.42, 4.80), (1.15, 1.10, 0.85), 38),
    ((0.80, 0.35, 5.35), (1.40, 1.30, 0.92), 42),
    ((-0.55, -0.15, 5.60), (1.50, 1.42, 0.98), 48),
)
for number, (center, radii, count) in enumerate(CROWNS):
    fk.crown(p, "foliage", center, radii, count, 0.62, phase=number * 1.7)
p.finish()
