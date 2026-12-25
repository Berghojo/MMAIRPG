"""Strassenschrein: Gothic wayside stone shrine with brass colonnettes, glowing lantern core and ribbed copper spire."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("street_shrine")
p.steps("ashlar_dark", (0, 0, 0.44), (1.42, 1.42), 2, rise=0.24, tread=0.22)
p.box("ashlar", (0, 0, 1.28), (1.16, 1.16, 1.68))
for sx in (-1, 1):
    for sy in (-1, 1):
        p.box("ashlar_dark", (sx * 0.56, sy * 0.56, 1.28), (0.20, 0.20, 1.70))
for a in (0.0, math.pi / 2, math.pi, -math.pi / 2):
    ca, sa = math.cos(a), math.sin(a)
    p.box("ashlar_dark", (ca * 0.58, sa * 0.58, 1.28), (0.06, 0.64, 1.12), rot=(0, 0, a))
    p.box("brass", (ca * 0.60, sa * 0.60, 1.28), (0.04, 0.36, 0.68), rot=(0, 0, a))

p.box("ashlar_dark", (0, 0, 2.18), (1.44, 1.44, 0.16))
p.box("brass", (0, 0, 2.30), (1.50, 1.50, 0.10))

for sx in (-1, 1):
    for sy in (-1, 1):
        cx, cy = sx * 0.48, sy * 0.48
        p.cyl("brass", (cx, cy, 2.34), 0.085, 0.075, 0.12, segs=8)
        p.cyl("iron", (cx, cy, 2.46), 0.062, 0.056, 1.06, segs=8)
        p.cyl("brass", (cx, cy, 2.95), 0.08, 0.08, 0.06, segs=8)
        p.cyl("brass", (cx, cy, 3.48), 0.095, 0.105, 0.10, segs=8)

for yaw in (0.0, math.pi / 2, math.pi, -math.pi / 2):
    ca, sa = math.cos(yaw), math.sin(yaw)
    p.arch("brass", (sa * 0.48, -ca * 0.48, 3.22), 0.96, 0.34, 0.09, 0.08, segs=6, rot_z=yaw, pointed=True)

p.cyl("brass", (0, 0, 2.35), 0.34, 0.28, 0.18, segs=8)
p.cyl("amber_window", (0, 0, 2.52), 0.26, 0.26, 0.86, segs=8, smooth=False)
for k in range(4):
    a = k * math.pi / 2.0 + math.pi / 4.0
    p.beam("brass", (math.cos(a) * 0.28, math.sin(a) * 0.28, 2.50),
           (math.cos(a) * 0.28, math.sin(a) * 0.28, 3.42), 0.04, 0.04)
p.cyl("brass", (0, 0, 3.38), 0.30, 0.20, 0.14, segs=8)

p.box("ashlar_dark", (0, 0, 3.60), (1.36, 1.36, 0.14))
p.cone("copper", (0, 0, 3.66), 0.96, 1.08, segs=8, smooth=False)
for k in range(8):
    a = k * math.pi / 4.0
    p.beam("brass", (math.cos(a) * 0.94, math.sin(a) * 0.94, 3.66), (0.0, 0.0, 4.74), 0.042, 0.042)
p.cyl("brass", (0, 0, 4.72), 0.06, 0.02, 0.38, segs=6)
p.dome("brass", (0, 0, 4.86), 0.08, 0.08, segs=8, rings=3)
p.dome("brass", (0, 0, 4.86), 0.08, -0.08, segs=8, rings=3)
p.finish(1900)
