"""Webstuhl: timber weaver's handloom with braced uprights, warp rollers, treadles, heddle frame and woven cloth."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("furn_loom")
for sx in (-0.94, 0.94):
    p.box("timber", (sx, 0.0, 0.06), (0.12, 0.98, 0.12))
    p.box("timber", (sx, 0.0, 0.92), (0.11, 0.11, 1.72))
    p.beam("timber", (sx, -0.42, 0.10), (sx, 0.0, 0.96), 0.08, 0.08)
    p.beam("timber", (sx, 0.42, 0.10), (sx, 0.0, 0.96), 0.08, 0.08)

p.box("timber", (0.0, 0.0, 1.74), (2.00, 0.14, 0.12))
p.box("timber", (0.0, 0.0, 0.06), (1.92, 0.12, 0.10))
for z in (0.58, 1.56):
    p.cyl("planks", (-0.92, 0.0, z), 0.075, 0.075, 1.84, segs=10, rot=(0, math.pi / 2, 0))
    p.cyl("iron", (-0.96, 0.0, z), 0.095, 0.095, 0.06, segs=8, rot=(0, math.pi / 2, 0))
    p.cyl("iron", (0.90, 0.0, z), 0.095, 0.095, 0.06, segs=8, rot=(0, math.pi / 2, 0))

p.quad_sheet("fabric_blue", (-0.82, -0.02, 0.62), (0.82, -0.02, 0.62), (0.82, -0.02, 1.54), (-0.82, -0.02, 1.54))
p.box("planks_dark", (0.0, -0.06, 1.12), (1.76, 0.07, 0.09))
for k in range(-3, 4):
    p.beam("field", (k * 0.24, 0.02, 0.62), (k * 0.24, 0.02, 1.54), 0.018, 0.018)
for sx in (-0.24, 0.24):
    p.box("planks_dark", (sx, -0.18, 0.14), (0.14, 0.56, 0.05))
p.box("brass", (0.34, -0.08, 1.02), (0.28, 0.05, 0.05), rot=(0, 0.18, 0))
p.finish(550, glb_rel="furniture/loom.glb")
