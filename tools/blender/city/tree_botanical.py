"""Botanikbaum: ornamental birch specimen with full leaf crowns, hanging glow pods and an ashlar-and-brass curb."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402
import foliage_kit as fk  # noqa: E402

p = Piece("tree_botanical")
p.cyl("ashlar_dark", (0.0, 0.0, -0.06), 0.80, 0.76, 0.18, segs=10, smooth=False)
p.cyl("ashlar", (0.0, 0.0, 0.12), 0.74, 0.72, 0.26, segs=10, smooth=False)
p.torus_ring("brass", (0.0, 0.0, 0.40), 0.72, 0.055, segs=20, tube_segs=4)
p.cyl("dirt", (0.0, 0.0, 0.34), 0.66, 0.66, 0.05, segs=10)
for k in range(10):
    a = k * math.tau / 10.0
    p.dome("brass", (math.cos(a) * 0.74, math.sin(a) * 0.74, 0.24), 0.05, 0.05, segs=6, rings=2)

for k in range(5):
    a = k * math.tau / 5.0 + 0.2
    ca, sa = math.cos(a), math.sin(a)
    fk.limb(p, "bark_birch", [(ca * 0.52, sa * 0.52, 0.36), (ca * 0.28, sa * 0.28, 0.52), (ca * 0.12, sa * 0.12, 1.10)],
            [0.03, 0.09, 0.11], segs=5)
fk.limb(p, "bark_birch", [(0, 0, 0.34), (0.04, 0.02, 1.2), (-0.03, 0.01, 2.3), (0.02, -0.03, 3.3), (0, 0, 4.4), (0.08, 0.05, 6.1)],
        [0.27, 0.20, 0.17, 0.13, 0.09, 0.04], segs=9)

limbs = (
    ((0.0, 0.0, 2.55), (0.52, -0.22, 3.30), (1.10, -0.52, 3.75), (1.55, -0.66, 4.20)),
    ((0.0, 0.0, 2.85), (-0.50, 0.20, 3.55), (-1.06, 0.46, 4.00), (-1.50, 0.56, 4.45)),
    ((0.0, 0.0, 3.55), (0.24, 0.44, 4.25), (0.26, 0.82, 4.70), (0.40, 1.05, 5.15)),
    ((0.0, 0.0, 3.75), (-0.20, -0.44, 4.45), (-0.34, -0.76, 4.85), (-0.62, -0.92, 5.30)),
    ((0.0, 0.0, 4.25), (0.40, -0.08, 4.95), (0.80, 0.10, 5.30), (1.02, 0.24, 5.75)),
)
for points in limbs:
    fk.limb(p, "bark_birch", points, [0.10, 0.075, 0.05, 0.015], segs=6)
    elbow = points[2]
    for side in (-1.0, 1.0):
        fk.limb(p, "bark_birch", [elbow, (elbow[0] + side * 0.36, elbow[1] + side * 0.30, elbow[2] + 0.52)], [0.04, 0.01], segs=4)

crowns = (
    ((0.00, 0.02, 4.55), (1.45, 1.40, 1.00), 46),
    ((1.56, -0.60, 4.18), (1.06, 1.06, 0.82), 40),
    ((-1.54, 0.54, 4.42), (1.04, 1.04, 0.84), 40),
    ((0.34, 1.04, 5.20), (0.98, 0.92, 0.86), 34),
    ((-0.52, -1.14, 5.22), (1.00, 0.86, 0.84), 34),
    ((0.90, 0.22, 5.62), (1.00, 0.96, 0.82), 34),
    ((-0.16, 0.06, 6.42), (1.16, 1.12, 0.94), 46),
)
for idx, (center, radii, count) in enumerate(crowns):
    fk.cluster(p, "foliage", center, radii, count, 0.50, phase=idx * 1.7, lowest=-0.65)

pods = ((1.56, -0.74, 3.58), (-1.62, 0.56, 3.78), (0.46, -1.06, 4.60), (-0.64, 1.02, 4.50), (1.50, 0.56, 4.85))
for px, py, pz in pods:
    p.beam("brass", (px, py, pz + 0.06), (px * 0.92, py * 0.92, pz + 0.62), 0.022, 0.022)
    p.cyl("fungus_glow", (px, py, pz - 0.20), 0.07, 0.13, 0.16, segs=6, smooth=False)
    p.cyl("sapphire_glow", (px, py, pz - 0.04), 0.13, 0.03, 0.14, segs=6, smooth=False)
    p.cone("brass", (px, py, pz + 0.08), 0.06, 0.08, segs=6, smooth=False)

p.finish()
