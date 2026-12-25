"""Dachschuppen: timber rooftop storage shed with corner battens, sloped corrugated roof, strapped door and louver."""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

CX, CY = 1.50, 1.50
p = Piece("roofprop_shed")
p.box("planks_dark", (CX, CY, 1.02), (2.16, 1.76, 2.04))
for sx in (-1, 1):
    for sy in (-1, 1):
        p.box("timber", (CX + sx * 1.06, CY + sy * 0.86, 1.04), (0.12, 0.12, 2.08))
p.box("timber", (CX, CY - 0.88, 0.90), (0.86, 0.08, 1.80))
p.box("planks", (CX, CY - 0.91, 0.90), (0.72, 0.04, 1.66))
for z in (0.42, 1.42):
    p.box("iron", (CX - 0.14, CY - 0.94, z), (0.44, 0.03, 0.07))
p.cyl("brass", (CX + 0.24, CY - 0.95, 0.88), 0.04, 0.04, 0.06, segs=6, rot=(1.5708, 0, 0))
p.box("iron", (CX + 1.09, CY, 1.48), (0.06, 0.62, 0.42))
p.quad_block("iron_rust", [
    (CX - 1.30, CY - 1.08, 2.28), (CX + 1.30, CY - 1.08, 2.28),
    (CX + 1.30, CY + 1.08, 1.98), (CX - 1.30, CY + 1.08, 1.98),
], 0.08)
p.finish(420, glb_rel="any/roofprop_shed.glb")
