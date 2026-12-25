"""Kamin: cozy red-brick hearth fireplace with arched firebox, glowing logs, iron grate, ashlar mantel and candlesticks."""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("furn_hearth")
p.box("ashlar_dark", (0.0, 0.22, 0.06), (2.46, 0.82, 0.12))
for sx in (-0.84, 0.84):
    p.box("brick_red", (sx, 0.30, 0.58), (0.54, 0.58, 0.92))
p.box("brick_red", (0.0, 0.48, 0.58), (1.16, 0.22, 0.92))
p.box("brick_red", (0.0, 0.30, 1.32), (2.22, 0.58, 0.56))
p.box("ashlar", (0.0, 0.28, 1.66), (2.48, 0.78, 0.18))
p.box("ashlar_dark", (0.0, 0.26, 1.56), (2.34, 0.70, 0.08))

p.box("molten", (0.0, 0.26, 0.26), (1.02, 0.34, 0.22))
for ang, dx in ((0.22, -0.18), (-0.18, 0.18)):
    p.cyl("bark_soot", (dx, 0.26, 0.34), 0.09, 0.08, 0.62, segs=6, rot=(0, 1.5708, ang))
for k in range(-2, 3):
    p.box("iron", (k * 0.22, 0.04, 0.32), (0.04, 0.04, 0.42))
p.box("iron", (0.0, 0.04, 0.24), (1.04, 0.04, 0.05))
p.box("iron", (0.0, 0.04, 0.46), (1.04, 0.04, 0.05))

for sx in (-0.86, 0.86):
    p.cyl("brass", (sx, 0.14, 1.75), 0.07, 0.04, 0.22, segs=8)
    p.cyl("plaster_cream", (sx, 0.14, 1.97), 0.03, 0.03, 0.14, segs=6)
    p.dome("lamp_glow", (sx, 0.14, 2.11), 0.032, 0.055, segs=6, rings=2)
p.finish(650, glb_rel="furniture/hearth.glb")
