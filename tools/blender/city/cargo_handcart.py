"""Lastkarren: wooden merchant handcart with spoked iron wheels, slatted rails, framed crate and oak barrels."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("cargo_handcart")
for sy in (-1, 1):
    p.wheel((0.16, sy * 0.72, 0.46), 0.44, axle="Y", spokes=8, width=0.085)
    p.box("timber", (-0.86, sy * 0.50, 0.28), (0.08, 0.08, 0.56))
    p.pipe("iron", [(-1.05, sy * 0.42, 0.62), (-1.42, sy * 0.42, 0.72), (-1.72, sy * 0.42, 0.74)], 0.036)
    p.cyl("timber", (-1.74, sy * 0.42, 0.74), 0.044, 0.044, 0.22, segs=8, rot=(0, math.pi / 2, 0))
p.beam("iron", (0.16, -0.78, 0.46), (0.16, 0.78, 0.46), 0.07, 0.07)
p.beam("timber", (-0.86, -0.50, 0.24), (-0.86, 0.50, 0.24), 0.06, 0.06)

p.box("planks_dark", (0.0, 0.0, 0.56), (2.16, 1.26, 0.09))
for sy in (-1, 1):
    for sz in (0.72, 0.90):
        p.box("timber", (0.0, sy * 0.61, sz), (2.16, 0.06, 0.11))
    for sx in (-1.02, -0.34, 0.34, 1.02):
        p.box("timber", (sx, sy * 0.60, 0.78), (0.07, 0.07, 0.42))
for sx in (-1.04, 1.04):
    p.box("planks", (sx, 0.0, 0.78), (0.06, 1.22, 0.36))
    p.box("iron", (sx, 0.0, 0.95), (0.08, 1.26, 0.04))

p.crate((-0.44, 0.0, 0.98), (0.82, 0.96, 0.74), planks="planks", frame="timber")
p.crate((-0.46, 0.04, 1.50), (0.56, 0.58, 0.34), rot=(0, 0, 0.18), planks="planks_dark", frame="timber")
p.barrel((0.46, -0.26, 0.60), radius=0.29, height=0.78)
p.barrel((0.50, 0.28, 0.60), radius=0.27, height=0.74)
p.beam("field", (-0.85, -0.58, 0.92), (-0.02, 0.58, 1.32), 0.025, 0.025)
p.beam("field", (-0.02, -0.58, 1.32), (-0.85, 0.58, 0.92), 0.025, 0.025)
p.finish(2200)
