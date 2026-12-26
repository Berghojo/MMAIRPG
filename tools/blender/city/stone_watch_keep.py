"""Wachturm: rural stone watch keep with battered base, timber hoarding gallery, arrow slits and steep slate roof."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("stone_watch_keep")
p.hollow_room("ashlar_dark", "flagstone", "timber", (0, 0, 0.35), (8.40, 8.40, 5.75), wall_t=0.85,
              portals=("S",), portal_w=2.8, portal_h=3.8, frame_mat="ashlar", ramp_len=2.2, ramp_drop=1.8)
p.box("ashlar", (0, 0, 6.20), (7.90, 7.90, 0.65))
p.box("ashlar", (0, 0, 12.10), (7.15, 7.15, 11.40))
for sx in (-1, 1):
    for sy in (-1, 1):
        p.box("ashlar_dark", (sx * 3.55, sy * 3.55, 12.10), (0.78, 0.78, 11.60))

p.portal(0.0, -4.20, 0.35, 2.8, 3.8, yaw=0.0, frame="ashlar_dark", open_door=True)
p.box("ashlar", (0.0, 2.9, 1.65), (2.6, 1.1, 2.6))
p.box("lava", (0.0, 2.38, 1.05), (1.3, 0.25, 1.1))
p.box("planks_dark", (0.0, 0.1, 0.82), (2.8, 1.2, 0.92))
p.barrel((-2.6, 1.8, 0.35), radius=0.35, height=0.88)
p.barrel((2.6, 1.8, 0.35), radius=0.35, height=0.88)
p.chandelier((0.0, 0.0, 4.6), radius=1.1, drop=1.4, arms=4)
for wz in (8.6, 13.6):
    for yaw in (0.0, math.pi / 2, math.pi, -math.pi / 2):
        ca, sa = math.cos(yaw), math.sin(yaw)
        p.window(sa * 3.60, -ca * 3.60, wz, 1.05, 2.35, yaw, glass="amber_window", frame="ashlar_dark", pointed=False)

for yaw in (0.0, math.pi / 2, math.pi, -math.pi / 2):
    ca, sa = math.cos(yaw), math.sin(yaw)
    tx, ty = ca, sa
    for k in (-2.5, -1.25, 0.0, 1.25, 2.5):
        p.beam("timber", (sa * 3.50 + tx * k, -ca * 3.50 + ty * k, 16.00),
               (sa * 4.35 + tx * k, -ca * 4.35 + ty * k, 17.85), 0.24, 0.28)

p.box("planks_dark", (0, 0, 19.65), (8.65, 8.65, 3.55))
p.box("timber", (0, 0, 17.90), (8.95, 8.95, 0.35))
p.box("timber", (0, 0, 21.35), (8.95, 8.95, 0.35))
for yaw in (0.0, math.pi / 2, math.pi, -math.pi / 2):
    ca, sa = math.cos(yaw), math.sin(yaw)
    p.box("amber_window", (sa * 4.36, -ca * 4.36, 19.65), (2.40, 0.12, 1.45), rot=(0, 0, yaw))
    for ox in (-3.2, -1.35, 1.35, 3.2):
        p.box("timber", (sa * 4.36 + ca * ox, -ca * 4.36 + sa * ox, 19.65), (0.26, 0.16, 3.45), rot=(0, 0, yaw))

p.cyl("slate", (0, 0, 21.45), 6.20, 0.12, 6.80, segs=4, rot=(0, 0, math.pi / 4), smooth=False)
for k in range(4):
    a = k * math.pi / 2.0 + math.pi / 4.0
    p.beam("brass", (math.cos(a) * 6.18, math.sin(a) * 6.18, 21.45), (0.0, 0.0, 28.25), 0.16, 0.16)
p.cyl("brass", (0, 0, 28.10), 0.20, 0.04, 2.35, segs=6)
p.finish(3800)
