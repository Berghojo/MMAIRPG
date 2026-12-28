"""Alleenbaum B: slender boulevard elm whose limbs rise steeply into a tall, tiered crown."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402
import foliage_kit as fk  # noqa: E402

p = Piece("tree_b")
for k in range(4):
    a = k * math.tau / 4.0 + 0.6
    ca, sa = math.cos(a), math.sin(a)
    fk.limb(p, "bark", [(ca * 0.58, sa * 0.58, -0.10), (ca * 0.32, sa * 0.32, 0.12), (ca * 0.13, sa * 0.13, 0.85)], [0.04, 0.11, 0.12], segs=5)
fk.limb(p, "bark", [(0, 0, -0.08), (-0.03, 0.02, 1.1), (0.03, -0.01, 2.3), (-0.05, 0.04, 3.5), (-0.02, 0.05, 4.8), (0.06, 0.10, 6.4)],
        [0.33, 0.23, 0.20, 0.16, 0.10, 0.03], segs=9)

BOUGHS = (
    ((0.02, 0.00, 2.55), (0.36, -0.30, 3.40), (0.72, -0.58, 4.05), (1.02, -0.84, 4.90)),
    ((0.00, 0.02, 2.90), (-0.42, -0.10, 3.75), (-0.80, -0.20, 4.40), (-1.12, -0.30, 5.15)),
    ((-0.04, 0.04, 3.40), (0.14, 0.40, 4.25), (0.36, 0.74, 4.90), (0.56, 1.02, 5.60)),
    ((-0.03, 0.04, 4.10), (-0.18, 0.34, 4.85), (-0.34, 0.60, 5.45), (-0.50, 0.80, 6.10)),
)
for points in BOUGHS:
    fk.limb(p, "bark", points, [0.12, 0.09, 0.06, 0.02], segs=6)
    x, y, z = points[2]
    for side in (-1.0, 1.0):
        fk.limb(p, "bark", [(x, y, z), (x - side * y * 0.5, y + side * x * 0.5, z + 0.66)], [0.045, 0.01], segs=4)

CROWNS = (
    ((0.88, -0.72, 4.45), (1.08, 1.02, 0.92), 40),
    ((-0.98, -0.24, 4.70), (1.06, 1.02, 0.92), 40),
    ((0.42, 0.90, 5.20), (1.02, 0.98, 0.88), 36),
    ((0.05, -0.05, 5.45), (1.35, 1.30, 1.10), 48),
    ((-0.45, 0.62, 6.05), (0.98, 0.94, 0.84), 32),
    ((0.38, -0.30, 6.45), (0.98, 0.94, 0.86), 32),
    ((0.00, 0.12, 7.05), (0.86, 0.84, 0.80), 30),
)
for number, (center, radii, count) in enumerate(CROWNS):
    fk.crown(p, "foliage", center, radii, count, 0.56, phase=number * 2.1)
p.finish()
