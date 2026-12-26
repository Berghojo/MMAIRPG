"""Glockenturm: Venetian-Gothic brick bell campanile with stone quoins, open belfry arches, bronze bell and spire."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("bell_campanile")
p.hollow_room("ashlar_dark", "flagstone", "ashlar", (0, 0, 0.35), (7.50, 7.50, 5.80), wall_t=0.85,
              portals=("S",), portal_w=3.0, portal_h=4.2, frame_mat="ashlar", ramp_len=2.2, ramp_drop=1.6)
p.cyl("timber", (0.0, 0.6, 1.2), 0.055, 0.055, 5.0, segs=6)
p.cyl("brass", (0.0, 0.6, 1.2), 0.16, 0.12, 0.32, segs=8)
p.box("planks_dark", (-2.1, 1.2, 0.72), (0.85, 2.6, 0.72))
p.box("planks_dark", (2.1, 1.2, 0.72), (0.85, 2.6, 0.72))
p.hanging_lantern((0.0, -0.4, 4.6), scale=0.85)
p.box("ashlar", (0, 0, 6.25), (7.10, 7.10, 0.65))
p.box("brick_red", (0, 0, 14.80), (6.30, 6.30, 16.60))

for sx in (-1, 1):
    for sy in (-1, 1):
        p.box("ashlar", (sx * 3.12, sy * 3.12, 14.80), (0.72, 0.72, 16.80))

for z in (9.2, 16.0, 22.8):
    p.box("ashlar", (0, 0, z), (7.05, 7.05, 0.68))
    p.box("brass", (0, 0, z + 0.36), (7.15, 7.15, 0.14))

for wz in (11.8, 18.2):
    for yaw in (0.0, math.pi / 2, math.pi, -math.pi / 2):
        ca, sa = math.cos(yaw), math.sin(yaw)
        p.window(sa * 3.16, -ca * 3.16, wz, 1.45, 3.05, yaw, glass="amber_window", frame="ashlar", pointed=True)

p.box("ashlar_dark", (0, 0, 23.35), (6.80, 6.80, 0.65))
for sx in (-2.45, 2.45):
    for sy in (-2.45, 2.45):
        p.box("ashlar", (sx, sy, 26.20), (0.95, 0.95, 5.20))
        p.box("brass", (sx, sy, 28.75), (1.12, 1.12, 0.25))
for yaw in (0.0, math.pi / 2, math.pi, -math.pi / 2):
    ca, sa = math.cos(yaw), math.sin(yaw)
    p.arch("ashlar", (sa * 2.45, -ca * 2.45, 27.15), 4.80, 1.45, 0.85, 0.55, segs=8, rot_z=yaw, pointed=True)
    p.box("iron", (sa * 2.65, -ca * 2.65, 24.15), (4.20, 0.14, 0.95), rot=(0, 0, yaw))

p.beam("timber", (-2.40, 0.0, 27.60), (2.40, 0.0, 27.60), 0.32, 0.32)
p.lathe("brass", (0, 0, 24.85), [
    (1.38, 0.0), (1.26, 0.24), (0.92, 0.72), (0.76, 1.55), (0.58, 2.05), (0.0, 2.25),
], segs=16)
p.cyl("iron", (0, 0, 24.45), 0.22, 0.08, 0.65, segs=8)

p.box("ashlar_dark", (0, 0, 29.05), (7.15, 7.15, 0.75))
p.box("brass", (0, 0, 29.50), (7.35, 7.35, 0.22))
p.cone("copper", (0, 0, 29.60), 3.65, 8.20, segs=8, smooth=False)
for k in range(8):
    a = k * math.pi / 4.0
    p.beam("brass", (math.cos(a) * 3.62, math.sin(a) * 3.62, 29.60), (0.0, 0.0, 37.80), 0.14, 0.14)
p.cyl("brass", (0, 0, 37.60), 0.18, 0.04, 2.40, segs=8)
p.dome("brass", (0, 0, 38.20), 0.36, 0.36, segs=8, rings=3)
p.dome("brass", (0, 0, 38.20), 0.36, -0.36, segs=8, rings=3)
p.finish(3600)
