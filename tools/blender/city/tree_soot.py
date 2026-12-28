"""Russbaum: gnarled soot-dark street tree with sparse ragged leaf crowns, rooted in a bolted cast-iron grate."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402
import foliage_kit as fk  # noqa: E402

p = Piece("tree_soot")
p.box("iron", (0.0, 0.0, 0.04), (1.72, 1.72, 0.08))
p.box("dirt", (0.0, 0.0, 0.06), (1.36, 1.36, 0.06))
for k in (-0.45, -0.15, 0.15, 0.45):
    p.box("iron_rust", (k, 0.0, 0.09), (0.06, 1.66, 0.03))
for k in (-0.62, 0.62):
    p.box("iron_rust", (0.0, k, 0.10), (1.66, 0.08, 0.03))
for sx in (-0.76, 0.76):
    for sy in (-0.76, 0.76):
        p.cyl("iron_rust", (sx, sy, 0.08), 0.05, 0.04, 0.04, segs=6, smooth=False)

for k in range(5):
    a = k * math.tau / 5.0 + 0.5
    ca, sa = math.cos(a), math.sin(a)
    fk.limb(p, "bark_soot", [(ca * 0.55, sa * 0.55, 0.06), (ca * 0.28, sa * 0.28, 0.20), (ca * 0.08, sa * 0.08, 0.75)],
            [0.04, 0.10, 0.12], segs=5)
fk.limb(p, "bark_soot", [(0, 0, 0.04), (0.05, 0.03, 0.8), (-0.04, -0.02, 1.6), (0.06, -0.04, 2.35), (0.02, 0.02, 3.1),
                         (0.10, -0.06, 4.75)], [0.31, 0.23, 0.21, 0.18, 0.12, 0.03], segs=9)

limbs = (
    ((0.02, -0.02, 1.9), (0.50, -0.14, 2.75), (0.82, -0.42, 2.95), (1.30, -0.44, 3.65)),
    ((0.00, 0.00, 2.2), (-0.46, 0.10, 2.80), (-0.66, 0.38, 3.35), (-1.18, 0.42, 3.55)),
    ((0.06, -0.02, 2.7), (0.10, 0.36, 3.45), (0.04, 0.44, 3.90), (0.22, 0.72, 4.45)),
    ((0.02, 0.00, 2.5), (-0.20, -0.36, 3.20), (-0.14, -0.62, 3.55), (-0.34, -0.80, 4.15)),
    ((0.04, 0.00, 3.3), (0.44, 0.14, 3.95), (0.66, 0.20, 4.45), (0.90, 0.46, 4.60)),
    ((0.04, -0.02, 3.5), (-0.34, 0.06, 4.20), (-0.50, -0.06, 4.60), (-0.86, 0.06, 4.80)),
)
for points in limbs:
    fk.limb(p, "bark_soot", points, [0.11, 0.08, 0.06, 0.025], segs=6)
    elbow, end = points[2], points[3]
    for side in (-1.0, 1.0):
        twig = (elbow[0] + side * 0.34, elbow[1] - side * 0.28, elbow[2] + 0.45)
        fk.limb(p, "bark_soot", [elbow, twig], [0.04, 0.012], segs=4)
    fk.limb(p, "bark_soot", [end, (end[0] * 1.28, end[1] * 1.28, end[2] + 0.22)], [0.025, 0.008], segs=4)

crowns = (
    ((1.50, -0.46, 3.85), (0.85, 0.82, 0.62), 56),
    ((-1.44, 0.44, 3.72), (0.84, 0.80, 0.60), 52),
    ((0.22, 0.90, 4.56), (0.82, 0.82, 0.62), 50),
    ((-0.34, -1.12, 4.30), (0.78, 0.70, 0.60), 46),
    ((0.98, 0.48, 4.66), (0.74, 0.72, 0.56), 40),
    ((-0.92, 0.06, 4.82), (0.74, 0.72, 0.56), 40),
    ((0.12, -0.06, 5.10), (0.85, 0.85, 0.60), 56),
)
for idx, (center, radii, count) in enumerate(crowns):
    fk.cluster(p, "foliage_soot", center, radii, count, 0.38, phase=idx * 1.3, lowest=-0.7)

p.finish()
