"""Moosbusch: lush sculpted woodland moss and low fern hummock with weathered stones."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("bush_moss")
mounds = (
    (0.00, 0.00, 0.00, 0.82, 0.46, "foliage"),
    (-0.74, -0.26, 0.00, 0.64, 0.36, "foliage_pine"),
    (0.76, -0.18, 0.00, 0.62, 0.38, "foliage"),
    (-0.46, 0.56, 0.00, 0.58, 0.34, "foliage"),
    (0.52, 0.52, 0.00, 0.56, 0.32, "foliage_pine"),
    (0.06, -0.64, 0.00, 0.54, 0.30, "foliage_pine"),
    (-1.02, 0.22, 0.00, 0.40, 0.24, "foliage"),
    (1.04, 0.24, 0.00, 0.38, 0.24, "foliage_pine"),
)
for mx, my, mz, r, h, mat in mounds:
    p.dome(mat, (mx, my, mz), r, h, segs=7, rings=2)

for k in range(10):
    a = k * (2.0 * math.pi / 10.0) + 0.25
    rad = 0.45 + (k % 3) * 0.28
    fx, fy = math.cos(a) * rad, math.sin(a) * rad * 0.82
    p.quad_block(
        "foliage" if k % 2 == 0 else "foliage_pine",
        [
            (fx - math.sin(a) * 0.07, fy + math.cos(a) * 0.07, 0.16),
            (fx + math.sin(a) * 0.07, fy - math.cos(a) * 0.07, 0.16),
            (fx + math.cos(a) * 0.46 + math.sin(a) * 0.03, fy + math.sin(a) * 0.46 - math.cos(a) * 0.03, 0.44),
            (fx + math.cos(a) * 0.46 - math.sin(a) * 0.03, fy + math.sin(a) * 0.46 + math.cos(a) * 0.03, 0.44),
        ],
        0.02,
    )

for sx, sy, sr, sh in ((-0.52, -0.68, 0.24, 0.18), (0.64, -0.58, 0.20, 0.16), (-0.12, 0.78, 0.22, 0.17)):
    p.dome("ashlar_dark", (sx, sy, 0.0), sr, sh, segs=6, rings=2)
p.finish(950)
