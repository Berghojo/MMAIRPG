"""Kanalisationssiphon: heavy subterranean stone and rusted-iron siphon dome with brass pressure pipes and reactor vent."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("sewer_siphon_dome")
p.cyl("ashlar_dark", (0, 0, -2.00), 6.45, 6.20, 7.60, segs=16, smooth=False)
p.cyl("brass", (0, 0, 5.45), 6.45, 6.45, 0.45, segs=16)
p.dome("iron_rust", (0, 0, 5.80), 6.15, 6.10, segs=16, rings=5, ribs=8, rib_mat="iron")

for k in range(6):
    a = k * math.pi / 3.0
    ca, sa = math.cos(a), math.sin(a)
    p.pipe("brass", [
        (ca * 6.55, sa * 6.55, 1.50),
        (ca * 6.55, sa * 6.55, 5.80),
        (ca * 4.40, sa * 4.40, 10.60),
        (ca * 2.15, sa * 2.15, 12.60),
    ], 0.34)
    p.box("iron", (ca * 6.55, sa * 6.55, 1.85), (1.15, 1.15, 1.45), rot=(0, 0, a))
    p.valve_wheel((ca * 6.95, sa * 6.95, 3.60), 0.72, axis="X" if abs(ca) > 0.5 else "Y", rim="brass", spokes=6)

p.cyl("iron", (0, 0, 11.40), 2.25, 2.05, 6.60, segs=14)
p.cyl("brass", (0, 0, 15.65), 2.35, 2.35, 0.35, segs=14)
p.cyl("reactor", (0, 0, 15.95), 1.85, 1.85, 2.35, segs=12)
for k in range(6):
    a = k * math.pi / 3.0
    p.cyl("iron", (math.cos(a) * 2.02, math.sin(a) * 2.02, 15.90), 0.14, 0.14, 2.45, segs=6)
p.cone("brass", (0, 0, 18.25), 2.45, 2.25, segs=12, smooth=False)
p.finish(4800)
