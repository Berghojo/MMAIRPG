"""Schmelztiegel: heavy riveted cast-iron foundry crucible vat on feet with trunnions and glowing molten metal."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("furn_vat")
for k in range(4):
    a = k * math.pi / 2.0 + math.pi / 4.0
    p.box("iron", (math.cos(a) * 0.96, math.sin(a) * 0.96, 0.14), (0.34, 0.34, 0.28), rot=(0, 0, a))
p.lathe("iron_rust", (0, 0, 0.22), [
    (0.0, 0.0), (1.06, 0.0), (1.18, 0.36), (1.18, 1.24), (1.24, 1.32), (1.24, 1.40),
    (1.04, 1.40), (1.02, 1.18), (0.0, 1.18),
], segs=16, smooth=False)
for z in (0.48, 1.05):
    p.cyl("iron", (0, 0, z), 1.21, 1.21, 0.10, segs=16)
for sx in (-1.22, 1.22):
    p.cyl("brass", (sx, 0.0, 1.05), 0.16, 0.16, 0.22, segs=8, rot=(0, math.pi / 2, 0))
p.cyl("molten", (0, 0, 1.46), 1.04, 1.04, 0.06, segs=16)
p.finish(750, glb_rel="furniture/vat.glb")
