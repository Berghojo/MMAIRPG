"""Moosbusch: ferns arching out of a low moss hummock with weathered stones."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402
import foliage_kit as fk  # noqa: E402

p = Piece("bush_moss")
for x, y, r, h, mat in ((0.00, 0.00, 0.62, 0.20, "foliage_pine"), (-0.66, -0.20, 0.44, 0.15, "foliage"), (0.66, -0.16, 0.42, 0.15, "foliage"),
                        (-0.34, 0.52, 0.40, 0.13, "foliage_pine"), (0.46, 0.48, 0.38, 0.13, "foliage")):
    p.dome(mat, (x, y, -0.02), r, h, segs=9, rings=3)

FERNS = (((0.05, 0.04, 0.12), 9, 0.92, 0.0), ((-0.70, -0.18, 0.08), 7, 0.66, 0.5), ((0.72, -0.20, 0.08), 7, 0.68, 1.1),
         ((-0.30, 0.56, 0.06), 6, 0.58, 0.8), ((0.50, 0.50, 0.06), 6, 0.56, 0.2))
for number, (root, fronds, length, phase) in enumerate(FERNS):
    for k in range(fronds):
        reach = length * (0.82 + 0.18 * ((k * 2 + number) % 3) / 2)
        fk.bough(p, "foliage" if (k + number) % 3 else "foliage_pine", root, phase + k * math.tau / fronds, reach, reach * 0.19, reach * 1.05, reach * 1.05, 0.0,
                 segments=6, fold=0.25)
for x, y, turn, size in ((-0.50, -0.62, 0.4, 0.40), (0.62, -0.60, 1.3, 0.32), (-0.08, 0.86, 2.2, 0.34), (1.02, 0.22, 0.9, 0.26)):
    p.box("rock", (x, y, size * 0.18), (size, size * 0.72, size * 0.55), rot=(0.12, 0.10, turn), bevel=size * 0.12)
p.finish()
