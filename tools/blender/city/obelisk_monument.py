"""Obelisk: imperial stepped ashlar obelisk with brass bands, gilded pyramidion and four corner street braziers."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("obelisk_monument")
p.steps("ashlar_dark", (0, 0, 1.45), (7.60, 7.60), 2, rise=1.48, tread=0.60)
p.box("ashlar", (0, 0, 3.15), (6.30, 6.30, 3.40))
for yaw in (0.0, math.pi / 2, math.pi, -math.pi / 2):
    ca, sa = math.cos(yaw), math.sin(yaw)
    p.box("brass", (sa * 3.18, -ca * 3.18, 3.15), (3.60, 0.16, 1.90), rot=(0, 0, yaw))
    p.box("ashlar_dark", (sa * 3.22, -ca * 3.22, 3.15), (3.10, 0.12, 1.45), rot=(0, 0, yaw))
p.box("ashlar_dark", (0, 0, 4.95), (6.90, 6.90, 0.45))
p.box("brass", (0, 0, 5.28), (7.10, 7.10, 0.26))

p.cyl("ashlar", (0, 0, 5.40), 2.15, 0.96, 17.80, segs=4, rot=(0, 0, math.pi / 4), smooth=False)
for z in (9.6, 14.4, 19.2, 22.8):
    r = 2.15 - (z - 5.40) * (1.19 / 17.80)
    p.cyl("brass", (0, 0, z), r + 0.14, r + 0.14, 0.36, segs=4, rot=(0, 0, math.pi / 4), smooth=False)
p.cyl("brass", (0, 0, 23.20), 1.08, 0.03, 3.60, segs=4, rot=(0, 0, math.pi / 4), smooth=False)

for sx in (-3.25, 3.25):
    for sy in (-3.25, 3.25):
        p.cyl("ashlar_dark", (sx, sy, 1.45), 0.56, 0.48, 0.65, segs=8, smooth=False)
        p.cyl("iron", (sx, sy, 2.05), 0.32, 0.24, 1.85, segs=8)
        p.cyl("brass", (sx, sy, 3.85), 0.42, 0.52, 0.24, segs=8)
        p.hanging_lantern((sx, sy, 4.35), scale=1.35)

p.finish(1800)
