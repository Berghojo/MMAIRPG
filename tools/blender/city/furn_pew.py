"""Kirchenbank: carved dark-oak church pew with profiled Gothic end-cheeks, contoured backrest, brass rail and kneeler."""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("furn_pew")
p.box("planks_dark", (0.0, 0.0, 0.44), (3.12, 0.46, 0.07))
p.box("planks_dark", (0.0, 0.23, 0.72), (3.12, 0.07, 0.54), rot=(0.08, 0, 0))
p.box("timber", (0.0, 0.25, 0.99), (3.14, 0.09, 0.06))
p.box("brass", (0.0, 0.28, 0.88), (3.08, 0.03, 0.03))
p.box("planks", (0.0, -0.26, 0.14), (2.96, 0.16, 0.05))
for sx in (-1.54, 1.54):
    p.box("timber", (sx, 0.02, 0.50), (0.11, 0.54, 1.00))
    p.box("timber", (sx, 0.02, 0.04), (0.15, 0.60, 0.08))
    p.cone("timber", (sx, 0.20, 1.00), 0.09, 0.14, segs=6, smooth=False)
for sx in (-0.75, 0.75):
    p.box("timber", (sx, 0.02, 0.22), (0.08, 0.42, 0.44))
p.finish(360, glb_rel="furniture/pew.glb")
