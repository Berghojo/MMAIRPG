"""Rotunde: classical domed stone pavilion with stepped podium, ringed columns, ribbed copper dome and lantern."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("rotunda_pavilion")
p.cyl("ashlar_dark", (0, 0, -1.50), 7.20, 7.10, 2.45, segs=16, smooth=False)
p.cyl("ashlar", (0, 0, 0.95), 6.55, 6.45, 0.45, segs=16, smooth=False)
p.cyl("ashlar", (0, 0, 1.40), 6.05, 5.95, 0.45, segs=16, smooth=False)

for k in range(8):
    a = k * math.pi / 4.0
    ca, sa = math.cos(a), math.sin(a)
    cx, cy = ca * 5.20, sa * 5.20
    p.cyl("ashlar_dark", (cx, cy, 1.80), 0.68, 0.62, 0.55, segs=10)
    p.cyl("brass", (cx, cy, 2.35), 0.58, 0.52, 0.18, segs=10)
    p.cyl("ashlar", (cx, cy, 2.50), 0.48, 0.42, 7.30, segs=12)
    p.cyl("brass", (cx, cy, 9.75), 0.58, 0.68, 0.45, segs=10)
    an = (k + 1) * math.pi / 4.0
    mx, my = math.cos(a + math.pi / 8) * 5.20, math.sin(a + math.pi / 8) * 5.20
    p.arch("ashlar", (mx, my, 8.75), 3.95, 1.15, 0.58, 0.45, segs=6, rot_z=a + 5 * math.pi / 8)

p.cyl("ashlar", (0, 0, 10.15), 6.05, 6.15, 1.35, segs=16, smooth=False)
p.cyl("brass", (0, 0, 11.45), 6.38, 6.38, 0.45, segs=16)
p.cyl("ashlar_dark", (0, 0, 11.85), 5.75, 5.65, 0.65, segs=16)
p.dome("copper", (0, 0, 12.40), 5.65, 6.20, segs=16, rings=6, ribs=8, rib_mat="brass")

p.cyl("brass", (0, 0, 18.40), 1.45, 1.45, 0.35, segs=12)
p.cyl("lamp_glow", (0, 0, 18.75), 1.05, 1.05, 1.95, segs=12)
for k in range(6):
    a = k * math.pi / 3.0
    p.cyl("brass", (math.cos(a) * 1.18, math.sin(a) * 1.18, 18.70), 0.10, 0.10, 2.05, segs=6)
p.cone("copper", (0, 0, 20.65), 1.45, 2.35, segs=12, smooth=False)
p.cyl("brass", (0, 0, 22.90), 0.14, 0.03, 1.10, segs=6)

p.cyl("ashlar_dark", (0, 0, 1.80), 1.15, 0.92, 0.85, segs=12)
p.cyl("brass", (0, 0, 2.65), 0.75, 0.58, 1.55, segs=12)
p.dome("lamp_glow", (0, 0, 4.45), 0.72, 0.82, segs=12, rings=4)
p.dome("lamp_glow", (0, 0, 4.45), 0.72, -0.52, segs=12, rings=3)
p.torus_ring("brass", (0, 0, 4.45), 0.92, 0.06, segs=18, tube_segs=5, rot=(0.45, 0.25, 0))
p.finish(3800)
