"""Teppich: woven crimson parlor rug with gilded brass and cream borders, central medallion and end fringes."""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("furn_rug")
p.quad_sheet("fabric_red", (-1.16, -0.78, 0.015), (1.16, -0.78, 0.015), (1.16, 0.78, 0.015), (-1.16, 0.78, 0.015))
for sy in (-0.68, 0.68):
    p.quad_sheet("brass", (-1.06, sy - 0.035, 0.018), (1.06, sy - 0.035, 0.018),
                 (1.06, sy + 0.035, 0.018), (-1.06, sy + 0.035, 0.018))
for sx in (-1.06, 1.06):
    p.quad_sheet("brass", (sx - 0.035, -0.645, 0.018), (sx + 0.035, -0.645, 0.018),
                 (sx + 0.035, 0.645, 0.018), (sx - 0.035, 0.645, 0.018))
p.quad_sheet("fabric_cream", (-0.42, 0.0, 0.020), (0.0, -0.28, 0.020), (0.42, 0.0, 0.020), (0.0, 0.28, 0.020))
p.quad_sheet("brass", (-0.22, 0.0, 0.022), (0.0, -0.14, 0.022), (0.22, 0.0, 0.022), (0.0, 0.14, 0.022))
for sx in (-1, 1):
    x0 = sx * 1.16
    x1 = sx * 1.24
    xa, xb = min(x0, x1), max(x0, x1)
    p.quad_sheet("fabric_cream", (xa, -0.74, 0.013), (xb, -0.74, 0.013), (xb, 0.74, 0.013), (xa, 0.74, 0.013))
p.finish(40, glb_rel="furniture/rug.glb")
