"""Aufzugschacht: Victorian wrought-iron transit elevator headframe with brick portal, lattice shaft and twin sheaves."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("transit_lift_shaft")
H = 1.85
TOP = 13.0

p.box("ashlar_dark", (0.0, 0.0, 0.03), (4.20, 4.20, 0.08))
p.box("brick_soot", (0.0, H + 0.40, 1.60), (4.85, 0.42, 3.20))
for sx in (-1, 1):
    p.box("brick_soot", (sx * (H + 0.40), 0.15, 1.60), (0.42, 4.15, 3.20))
    p.box("ashlar_dark", (sx * (H + 0.40), -H, 1.60), (0.52, 0.52, 3.25))
p.box("ashlar_dark", (0.0, 0.15, 3.30), (4.95, 4.75, 0.26))
p.box("brass", (0.0, 0.15, 3.46), (5.05, 4.85, 0.10))
p.arch("brass", (0.0, -H - 0.12, 2.45), 3.70, 0.88, 0.22, 0.20, segs=10)
p.hanging_lantern((0.0, -H - 0.24, 3.00), scale=0.85)

for sx in (-H, H):
    for sy in (-H, H):
        p.box("iron", (sx, sy, TOP * 0.5), (0.28, 0.28, TOP))
        p.box("brass", (sx, sy, 3.55), (0.34, 0.34, 0.16))
        p.box("brass", (sx, sy, TOP - 0.10), (0.36, 0.36, 0.20))

levels = (3.45, 6.65, 9.85, TOP)
for j in range(len(levels) - 1):
    z0, z1 = levels[j], levels[j + 1]
    for (ax, ay), (bx, by) in (((-H, H), (H, H)), ((-H, H), (-H, -H)), ((H, H), (H, -H))):
        p.beam("iron", (ax, ay, z1), (bx, by, z1), 0.18, 0.20)
        p.beam("iron_rust", (ax, ay, z0), (bx, by, z1), 0.09, 0.09)
        p.beam("iron_rust", (bx, by, z0), (ax, ay, z1), 0.09, 0.09)
    p.beam("iron", (-H, -H, z1), (H, -H, z1), 0.16, 0.18)

p.box("iron", (0.0, 0.0, TOP + 0.16), (4.35, 4.35, 0.30))
p.box("brass", (0.0, 0.0, TOP + 0.34), (4.48, 4.48, 0.10))
for sx in (-1, 1):
    p.beam("iron", (sx * 1.65, -1.65, TOP + 0.36), (sx * 1.65, 1.65, TOP + 0.36), 0.14, 0.14)
    p.beam("iron", (sx * 1.55, -1.55, TOP + 0.36), (sx * 0.72, 0.0, TOP + 2.35), 0.18, 0.18)
    p.beam("iron", (sx * 1.55, 1.55, TOP + 0.36), (sx * 0.72, 0.0, TOP + 2.35), 0.18, 0.18)
p.beam("iron", (-0.85, 0.0, TOP + 2.35), (0.85, 0.0, TOP + 2.35), 0.24, 0.24)
p.wheel((0.0, -0.25, TOP + 2.25), 1.35, axle="Y", rim="iron", spokes=8, width=0.14)
p.wheel((0.0, 0.25, TOP + 2.25), 1.35, axle="Y", rim="brass", spokes=8, width=0.14)
for sx in (-0.32, 0.32):
    p.beam("iron", (sx, 0.0, 0.0), (sx, 0.0, TOP + 2.25), 0.055, 0.055)
p.finish(2200, glb_rel="../transit/lift_shaft.glb")
