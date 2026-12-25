"""Altar: stepped stone cathedral altar with recessed relief panels, crimson cloth, candelabras and brass reliquary cross."""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("furn_altar")
p.box("ashlar_dark", (0.0, 0.0, 0.08), (2.48, 1.08, 0.16))
p.box("ashlar", (0.0, 0.0, 0.60), (2.32, 0.96, 0.92))
for dx in (-0.72, 0.0, 0.72):
    p.box("ashlar_dark", (dx, -0.49, 0.60), (0.52, 0.05, 0.64))
    p.box("brass", (dx, -0.51, 0.60), (0.30, 0.04, 0.42))
p.box("ashlar", (0.0, 0.0, 1.08), (2.44, 1.06, 0.09))
p.box("fabric_red", (0.0, 0.0, 1.135), (2.50, 1.10, 0.04))
p.box("fabric_red", (0.0, -0.54, 0.96), (1.42, 0.04, 0.34))
p.box("brass", (0.0, -0.56, 0.81), (1.42, 0.03, 0.05))

for sx in (-0.82, 0.82):
    p.cyl("brass", (sx, 0.08, 1.16), 0.14, 0.06, 0.54, segs=8)
    p.cyl("brass", (sx, 0.08, 1.66), 0.12, 0.12, 0.05, segs=8)
    p.cyl("plaster_cream", (sx, 0.08, 1.70), 0.035, 0.035, 0.24, segs=6)
    p.dome("lamp_glow", (sx, 0.08, 1.94), 0.04, 0.08, segs=6, rings=2)

p.box("brass", (0.0, 0.24, 1.24), (0.36, 0.24, 0.16))
p.box("brass", (0.0, 0.24, 1.72), (0.11, 0.08, 0.96))
p.box("brass", (0.0, 0.24, 1.88), (0.72, 0.08, 0.11))
p.dome("lamp_glow", (0.0, 0.19, 1.88), 0.08, 0.08, segs=8, rings=2)
p.finish(650, glb_rel="furniture/altar.glb")
