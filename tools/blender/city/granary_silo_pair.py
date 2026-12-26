"""Kornspeicher-Zwilling: twin cylindrical stone grain silos with iron bands, conical tiled roofs and overhead bridge."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("granary_silo_pair")
for sx in (-4.40, 4.40):
    p.hollow_rotunda("ashlar", "planks_dark", "timber", (sx, 0, 0.35), 3.65, 3.05, 5.8, segs=12,
                     portal_angles=(-math.pi * 0.5,), portal_half_ang=0.44, portal_h=3.6,
                     frame_mat="timber", ramp_len=2.0, ramp_drop=1.8, floor_depth=2.4)
    p.cyl("ashlar", (sx, 0, 6.20), 3.60, 3.50, 7.80, segs=16, smooth=False)
    p.dome("straw", (sx, 1.0, 0.35), 1.65, 1.45, segs=8, rings=3)
    p.barrel((sx + (1.2 if sx < 0 else -1.2), -0.6, 0.35), radius=0.34, height=0.86)
    p.hanging_lantern((sx, -0.4, 4.6), scale=0.75)
    for z in (6.4, 9.8, 12.8):
        p.cyl("iron", (sx, 0, z), 3.66, 3.66, 0.24, segs=16)
    p.cyl("timber", (sx, 0, 13.95), 3.88, 3.88, 0.55, segs=16)
    p.cone("roof_tile", (sx, 0, 14.45), 4.18, 5.25, segs=16, smooth=False)
    p.cyl("brass", (sx, 0, 19.60), 0.14, 0.04, 0.95, segs=6)
    for k in range(4):
        a = k * math.pi / 2.0 + math.pi / 4.0
        p.box("timber", (sx + math.cos(a) * 3.58, math.sin(a) * 3.58, 9.60), (0.18, 0.95, 1.45), rot=(0, 0, a))
        p.box("amber_window", (sx + math.cos(a) * 3.64, math.sin(a) * 3.64, 9.60), (0.08, 0.68, 1.15), rot=(0, 0, a))

p.box("planks_dark", (0, 0, 12.50), (8.60, 2.55, 2.55))
p.box("timber", (0, 0, 11.15), (8.90, 2.85, 0.35))
p.box("timber", (0, 0, 13.85), (8.90, 2.85, 0.32))
for sx in (-2.4, 0.0, 2.4):
    p.beam("timber", (sx, -1.28, 11.20), (sx, -1.28, 13.85), 0.18, 0.18)
    p.beam("timber", (sx, 1.28, 11.20), (sx, 1.28, 13.85), 0.18, 0.18)
for sy in (-1.30, 1.30):
    p.box("amber_window", (0, sy, 12.55), (1.85, 0.10, 1.15))
for sy in (-1, 1):
    p.quad_block("roof_tile", [(-4.4, sy * 1.65, 13.85), (4.4, sy * 1.65, 13.85), (4.4, 0.0, 15.10), (-4.4, 0.0, 15.10)], 0.16)
p.finish(4400)
