"""Seewachtbastion: fortified octagonal harbor watch bastion with battered stone plinth, buttresses, gallery and lantern."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("sea_watch_bastion")
p.hollow_rotunda("ashlar_dark", "flagstone", "timber", (0.0, 0.0, 0.35), 6.2, 5.1, 6.8, segs=8,
                 portal_angles=(-math.pi * 0.5,), portal_half_ang=0.38, portal_h=4.2,
                 frame_mat="ashlar", ramp_len=2.6, ramp_drop=2.4, floor_depth=2.4)
p.box("timber", (0.0, 1.8, 0.82), (2.4, 1.2, 0.92))
p.barrel((-2.6, 1.2, 0.35), radius=0.36, height=0.88)
p.barrel((2.6, 1.2, 0.35), radius=0.36, height=0.88)
p.hanging_lantern((0.0, 0.0, 5.4), scale=0.85)
for k in range(8):
    a = k * math.pi / 4.0
    if abs(math.atan2(math.sin(a + math.pi * 0.5), math.cos(a + math.pi * 0.5))) < 0.45:
        continue
    ca, sa = math.cos(a), math.sin(a)
    p.box("ashlar_dark", (ca * 6.0, sa * 6.0, 2.2), (1.15, 1.55, 8.2), rot=(0, 0, a + math.pi / 2))
    p.box("ashlar", (ca * 5.65, sa * 5.65, 6.4), (1.05, 1.15, 0.65), rot=(0, 0, a + math.pi / 2))

p.cyl("ashlar", (0.0, 0.0, 7.0), 5.6, 4.85, 11.8, segs=8, smooth=False)
p.cyl("ashlar_dark", (0.0, 0.0, 12.6), 5.38, 5.32, 0.48, segs=8, smooth=False)
p.cyl("brass", (0.0, 0.0, 12.95), 5.42, 5.42, 0.16, segs=8, smooth=False)

for z_win in (9.6, 15.2):
    for k in range(4):
        a = k * math.pi / 2.0 + math.pi / 4.0
        ca, sa = math.cos(a), math.sin(a)
        rad = 5.32 if z_win < 12 else 5.00
        p.window(ca * rad, sa * rad, z_win, 1.15, 2.2, a + math.pi / 2, "amber_window", "ashlar_dark")

p.cyl("ashlar_dark", (0.0, 0.0, 18.2), 4.90, 5.48, 0.85, segs=8, smooth=False)
p.cyl("ashlar", (0.0, 0.0, 19.0), 5.52, 5.52, 0.55, segs=8, smooth=False)
p.cyl("brass", (0.0, 0.0, 19.50), 5.60, 5.60, 0.18, segs=8, smooth=False)

for k in range(8):
    a = k * math.pi / 4.0 + math.pi / 8.0
    ca, sa = math.cos(a), math.sin(a)
    p.box("ashlar", (ca * 5.15, sa * 5.15, 20.15), (2.2, 0.55, 1.15), rot=(0, 0, a + math.pi / 2))
    a_cor = k * math.pi / 4.0
    cc, sc = math.cos(a_cor), math.sin(a_cor)
    p.box("ashlar_dark", (cc * 5.05, sc * 5.05, 18.35), (0.65, 0.90, 1.20), rot=(0, 0, a_cor + math.pi / 2))
    p.cyl("brass", (cc * 5.15, sc * 5.15, 20.65), 0.22, 0.14, 0.45, segs=8)

p.cyl("ashlar", (0.0, 0.0, 19.4), 3.75, 3.65, 0.70, segs=8, smooth=False)
p.cyl("lamp_glow", (0.0, 0.0, 20.0), 3.05, 3.05, 3.35, segs=12)
for k in range(8):
    a = k * math.pi / 4.0
    ca, sa = math.cos(a), math.sin(a)
    p.cyl("iron", (ca * 3.35, sa * 3.35, 19.8), 0.22, 0.20, 3.8, segs=8)
for z_ring in (20.1, 21.65, 23.25):
    p.torus_ring("brass", (0.0, 0.0, z_ring), 3.40, 0.14, segs=16, tube_segs=6)

p.cyl("brass", (0.0, 0.0, 23.35), 4.05, 4.18, 0.38, segs=12, smooth=False)
p.dome("copper", (0.0, 0.0, 23.65), 4.12, 3.95, segs=16, rings=6)
for k in range(4):
    a = k * math.pi / 4.0
    p.arch("brass", (0.0, 0.0, 23.65), 8.20, 3.98, 0.16, 0.16, segs=8, rot_z=a)
p.cyl("brass", (0.0, 0.0, 27.5), 0.48, 0.34, 0.75, segs=10)
p.dome("brass", (0.0, 0.0, 28.2), 0.42, 0.42, segs=10, rings=3)
p.cyl("brass", (0.0, 0.0, 28.5), 0.14, 0.03, 1.75, segs=8)
p.finish(4400)
