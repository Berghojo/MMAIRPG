"""Herbstbirke: silver-barked birch with fine upright limbs, airy amber crowns and a few fallen leaves."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402
import foliage_kit as fk  # noqa: E402

p = Piece("tree_autumn")
for k in range(4):
    a = k * math.tau / 4.0 + 0.4
    ca, sa = math.cos(a), math.sin(a)
    fk.limb(p, "bark_birch", [(ca * 0.52, sa * 0.52, -0.10), (ca * 0.28, sa * 0.28, 0.10), (ca * 0.12, sa * 0.12, 0.75)], [0.04, 0.09, 0.11], segs=5)
fk.limb(p, "bark_birch", [(0, 0, -0.08), (0.05, 0.02, 1.1), (-0.03, -0.03, 2.2), (0.06, -0.04, 3.3), (0.02, 0.03, 4.6), (0.10, 0.02, 6.1)],
        [0.29, 0.20, 0.17, 0.13, 0.08, 0.025], segs=9)

BOUGHS = (
    ((0.00, -0.02, 2.30), (0.50, -0.18, 3.15), (0.98, -0.40, 3.70), (1.45, -0.58, 4.35)),
    ((0.00, -0.02, 2.55), (-0.46, 0.18, 3.35), (-0.92, 0.40, 3.90), (-1.40, 0.58, 4.50)),
    ((0.05, -0.03, 3.10), (0.20, 0.42, 3.95), (0.34, 0.82, 4.50), (0.52, 1.14, 5.15)),
    ((0.05, -0.03, 3.30), (-0.20, -0.42, 4.15), (-0.44, -0.80, 4.70), (-0.66, -1.10, 5.30)),
)
for points in BOUGHS:
    fk.limb(p, "bark_birch", points, [0.105, 0.08, 0.05, 0.015], segs=6)
    x, y, z = points[2]
    for side in (-1.0, 1.0):
        fk.limb(p, "bark_birch", [(x, y, z), (x - side * y * 0.5, y + side * x * 0.5, z + 0.62)], [0.04, 0.01], segs=4)

CROWNS = (
    ((0.02, 0.00, 4.70), (1.50, 1.45, 1.10), 48),
    ((1.40, -0.54, 4.20), (1.10, 1.05, 0.84), 40),
    ((-1.36, 0.54, 4.40), (1.10, 1.05, 0.84), 40),
    ((0.50, 1.10, 5.05), (1.02, 0.98, 0.80), 34),
    ((-0.62, -1.08, 5.20), (1.02, 0.98, 0.80), 34),
    ((0.10, 0.00, 5.95), (1.15, 1.10, 0.92), 42),
)
for number, (center, radii, count) in enumerate(CROWNS):
    fk.crown(p, "foliage_autumn", center, radii, count, 0.54, phase=number * 1.9)
for x, y, turn in ((0.9, 0.3, 0.4), (-0.6, 0.9, 2.2), (0.2, -1.1, 4.0), (-1.2, -0.4, 5.1), (1.3, -0.8, 1.3), (-0.2, 1.5, 3.1), (1.6, 0.7, 5.7)):
    fk.blade(p, "foliage_autumn", (x, y, 0.03), (math.cos(turn), math.sin(turn), 0.06), (0.1, 0.0, 1.0), 0.17, 0.34)
p.finish()
