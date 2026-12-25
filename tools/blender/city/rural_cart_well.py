"""Dorfbrunnen mit Karren: stone village well with pitched shingled roof, windlass crank and spoked farm cart."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("rural_cart_well")
p.cyl("ashlar_dark", (0, 0, -0.22), 1.12, 1.08, 0.28, segs=12, smooth=False)
p.lathe("ashlar", (0, 0, 0.06), [
    (1.02, 0.0), (1.00, 0.78), (1.10, 0.82), (1.10, 0.94),
    (0.80, 0.94), (0.78, 0.56), (0.0, 0.56),
], segs=12, smooth=False)
p.cyl("water", (0, 0, 0.72), 0.79, 0.79, 0.04, segs=12)

for sx in (-1, 1):
    p.box("timber", (sx * 0.90, 0.0, 1.72), (0.14, 0.14, 1.78), bevel=0.015)
    p.beam("timber", (sx * 0.90, 0.0, 2.02), (sx * 0.52, 0.0, 2.52), 0.09, 0.09)
    p.box("iron", (sx * 0.90, 0.0, 1.62), (0.18, 0.18, 0.12))

p.cyl("timber", (-0.88, 0.0, 1.62), 0.09, 0.09, 1.76, segs=10, rot=(0, math.pi / 2, 0))
p.cyl("field", (-0.36, 0.0, 1.62), 0.115, 0.115, 0.72, segs=10, rot=(0, math.pi / 2, 0))
p.pipe("iron", [(0.98, 0.0, 1.62), (1.18, 0.0, 1.62), (1.18, 0.24, 1.62), (1.36, 0.24, 1.62)], 0.028)
p.beam("field", (0.0, 0.0, 1.62), (0.0, 0.0, 1.18), 0.025, 0.025)
p.lathe("planks_dark", (0.0, 0.0, 0.88), [(0.0, 0.0), (0.13, 0.0), (0.17, 0.28), (0.15, 0.28), (0.11, 0.03), (0.0, 0.03)], segs=10, smooth=False)
p.cyl("iron", (0.0, 0.0, 0.95), 0.148, 0.152, 0.03, segs=10)
p.cyl("iron", (0.0, 0.0, 1.10), 0.168, 0.172, 0.03, segs=10)

for sy in (-1, 1):
    p.quad_block("roof_tile", [(-1.26, sy * 1.12, 2.38), (1.26, sy * 1.12, 2.38), (1.26, 0.0, 3.48), (-1.26, 0.0, 3.48)], 0.10)
p.beam("timber", (-1.30, 0.0, 3.55), (1.30, 0.0, 3.55), 0.12, 0.12)
for sx in (-1, 1):
    p.box("timber", (sx * 0.90, 0.0, 2.50), (0.14, 1.72, 0.12))
    p.beam("timber", (sx * 0.90, -0.86, 2.52), (sx * 0.90, 0.0, 3.42), 0.10, 0.10)
    p.beam("timber", (sx * 0.90, 0.86, 2.52), (sx * 0.90, 0.0, 3.42), 0.10, 0.10)
p.box("timber", (0.0, 0.0, 2.50), (2.10, 0.14, 0.14))

cx = 2.30
for sy in (-1, 1):
    p.wheel((cx, sy * 0.76, 0.48), 0.46, axle="Y", spokes=8, width=0.085)
    p.beam("timber", (cx + 0.56, sy * 0.42, 0.56), (cx + 1.02, sy * 0.36, 0.30), 0.07, 0.07)
    p.box("timber", (cx - 0.58, sy * 0.46, 0.28), (0.08, 0.08, 0.52))
p.beam("iron", (cx, -0.82, 0.48), (cx, 0.82, 0.48), 0.07, 0.07)
p.box("planks_dark", (cx, 0.0, 0.58), (1.36, 1.24, 0.09), bevel=0.015)
for sy in (-1, 1):
    for sz in (0.76, 0.98):
        p.box("timber", (cx, sy * 0.58, sz), (1.36, 0.06, 0.14), bevel=0.01)
for sx in (-1, 1):
    for sy in (-1, 1):
        p.box("timber", (cx + sx * 0.62, sy * 0.58, 0.84), (0.08, 0.08, 0.52))
    p.box("planks", (cx + sx * 0.64, 0.0, 0.82), (0.07, 1.16, 0.40))
p.box("straw", (cx - 0.10, 0.0, 0.84), (0.98, 0.92, 0.44), bevel=0.08)
p.box("field", (cx + 0.34, -0.18, 0.88), (0.34, 0.44, 0.36), rot=(0.1, 0.08, 0.3), bevel=0.07)
p.box("field", (cx + 0.28, 0.24, 0.84), (0.36, 0.38, 0.32), rot=(-0.08, -0.1, -0.2), bevel=0.07)
p.finish(2600)
