"""Kuestenbusch: windswept coastal pine and heather shrub with gnarled woody basal stems and layered foliage tufts."""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("bush_coastal")
p.beam("bark", (-0.10, 0.0, -0.05), (0.28, 0.12, 0.56), 0.12, 0.12)
p.beam("bark", (0.08, -0.08, -0.05), (-0.42, -0.18, 0.48), 0.10, 0.10)
p.beam("bark", (0.0, 0.10, -0.05), (0.64, -0.22, 0.42), 0.09, 0.09)

tufts = (
    (0.04, 0.0, 0.32, 0.88, 0.72, "foliage_pine"),
    (0.76, -0.24, 0.22, 0.64, 0.52, "foliage_soot"),
    (-0.68, 0.22, 0.24, 0.62, 0.54, "foliage_pine"),
    (0.24, 0.42, 0.20, 0.54, 0.46, "foliage_soot"),
    (-0.22, -0.44, 0.20, 0.52, 0.44, "foliage_pine"),
)
for tx, ty, tz, r, h, mat in tufts:
    p.foliage_tuft((tx, ty, tz), r, h, mat=mat, segs=6)

p.finish(650)
