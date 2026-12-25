"""Zugtueren: brass-framed twin sliding passenger coach doors with recessed timber panels and lit upper windows."""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("transit_train_doors")
Y = -1.38
Z0 = 1.05
p.box("brass", (0.0, Y, Z0 + 1.08), (1.24, 0.08, 2.15))
for sx in (-0.30, 0.30):
    p.box("planks_dark", (sx, Y - 0.01, Z0 + 0.54), (0.50, 0.08, 0.96))
    p.box("glass_lit", (sx, Y - 0.03, Z0 + 1.56), (0.44, 0.05, 0.78))
    p.box("brass", (sx, Y - 0.05, Z0 + 1.56), (0.035, 0.03, 0.78))
    p.box("brass", (sx * 0.25, Y - 0.06, Z0 + 1.02), (0.04, 0.05, 0.28))
p.box("iron", (0.0, Y - 0.02, Z0 + 1.08), (0.04, 0.09, 2.15))
p.finish(260, glb_rel="../transit/train_doors.glb")
