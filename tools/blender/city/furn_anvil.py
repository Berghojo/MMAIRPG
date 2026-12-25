"""Amboss: blacksmith's forged iron anvil on a banded oak stump with tapered horn, heel and resting smithing hammer."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("furn_anvil")
p.cyl("bark", (0.0, 0.0, 0.0), 0.24, 0.22, 0.44, segs=10, smooth=False)
for z in (0.10, 0.36):
    p.cyl("iron", (0.0, 0.0, z), 0.245, 0.245, 0.04, segs=10)
p.box("iron", (-0.02, 0.0, 0.48), (0.48, 0.30, 0.09))
p.box("iron", (-0.02, 0.0, 0.57), (0.32, 0.20, 0.12))
p.box("iron", (-0.04, 0.0, 0.71), (0.76, 0.28, 0.18))
p.cyl("iron", (0.34, 0.0, 0.72), 0.11, 0.02, 0.36, segs=8, rot=(0, math.pi / 2, 0))
p.box("timber", (-0.12, -0.04, 0.82), (0.44, 0.04, 0.04), rot=(0, 0, 0.28))
p.box("iron", (0.08, 0.02, 0.83), (0.09, 0.16, 0.08), rot=(0, 0, 0.28))
p.finish(360, glb_rel="furniture/anvil.glb")
