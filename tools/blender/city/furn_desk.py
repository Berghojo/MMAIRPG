"""Schreibtisch: Victorian timber pedestal writing desk with drawers, brass pulls, green blotter and inkwell."""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("furn_desk")
for sx in (-0.43, 0.43):
    p.box("planks_dark", (sx, 0.0, 0.03), (0.38, 0.66, 0.06))
    p.box("planks_dark", (sx, 0.01, 0.39), (0.34, 0.62, 0.66))
    for k, z in enumerate((0.18, 0.39, 0.60)):
        p.box("timber", (sx, -0.31, z), (0.28, 0.03, 0.17))
        p.box("brass", (sx, -0.335, z), (0.09, 0.025, 0.024))
p.box("planks_dark", (0.0, 0.28, 0.39), (0.56, 0.06, 0.66))
p.box("planks_dark", (0.0, 0.0, 0.66), (0.56, 0.60, 0.12))
p.box("timber", (0.0, -0.31, 0.66), (0.48, 0.03, 0.10))
p.box("brass", (0.0, -0.335, 0.66), (0.11, 0.025, 0.024))
p.box("timber", (0.0, 0.0, 0.755), (1.26, 0.72, 0.07))
p.box("fabric_green", (0.0, -0.04, 0.794), (0.74, 0.44, 0.012))
p.box("plaster_cream", (-0.06, -0.04, 0.803), (0.26, 0.32, 0.008), rot=(0, 0, 0.09))
p.cyl("brass", (0.28, 0.08, 0.79), 0.042, 0.034, 0.055, segs=8)
p.cyl("planks_dark", (0.28, 0.08, 0.845), 0.018, 0.014, 0.025, segs=8)
p.box("planks_dark", (0.0, 0.32, 0.815), (1.24, 0.06, 0.05))
for sx in (-0.58, 0.58):
    p.box("planks_dark", (sx, 0.14, 0.815), (0.06, 0.36, 0.05))
p.finish(900, glb_rel="furniture/desk.glb")
