"""Dampfmaschine: workshop brass-and-iron vertical steam dynamo with pipes, pressure gauge, firebox and exhaust flue."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("furn_machine")
p.box("iron", (0, 0, 0.16), (2.16, 2.16, 0.32))
p.cyl("iron_rust", (0, 0, 0.32), 0.90, 0.88, 2.18, segs=14)
for z in (0.55, 1.40, 2.30):
    p.cyl("brass", (0, 0, z), 0.93, 0.93, 0.09, segs=14)
p.dome("brass", (0, 0, 2.48), 0.90, 0.56, segs=14, rings=4, ribs=6, rib_mat="iron")
for k in range(4):
    a = k * math.pi / 2.0 + math.pi / 4.0
    ca, sa = math.cos(a), math.sin(a)
    p.cyl("copper", (ca * 0.96, sa * 0.96, 0.32), 0.12, 0.12, 1.95, segs=8)
    p.cyl("brass", (ca * 0.96, sa * 0.96, 1.25), 0.16, 0.16, 0.10, segs=8)

p.box("iron", (0.0, -0.90, 1.42), (0.80, 0.14, 0.62))
p.box("molten", (0.0, -0.96, 1.42), (0.62, 0.04, 0.44))
p.cyl("brass", (0.48, -0.82, 2.08), 0.16, 0.16, 0.08, segs=10, rot=(math.pi / 2, 0, 0))
p.cyl("lamp_glow", (0.48, -0.87, 2.08), 0.12, 0.12, 0.02, segs=10, rot=(math.pi / 2, 0, 0))
p.valve_wheel((-0.68, -0.88, 1.95), 0.24, axis="Y", rim="brass", spokes=6)

p.cyl("iron", (0.38, -0.20, 2.86), 0.20, 0.18, 2.52, segs=10)
p.cyl("brass", (0.38, -0.20, 4.10), 0.23, 0.23, 0.12, segs=10)
p.finish(1400, glb_rel="furniture/machine.glb")
