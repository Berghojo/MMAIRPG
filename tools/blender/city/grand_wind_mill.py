"""Grosse Windmuehle: monumental countryside smock windmill with timber gallery, copper cupola and four lattice sails."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("grand_wind_mill")
p.hollow_rotunda("ashlar", "planks_dark", "timber", (0, 0, 0.35), 7.25, 6.05, 7.20, segs=12,
                 portal_angles=(-math.pi * 0.5,), portal_half_ang=0.28, portal_h=4.30,
                 frame_mat="ashlar_dark", ramp_len=2.8, ramp_drop=2.2)
p.cyl("timber", (0, 0, 7.45), 6.75, 6.75, 0.65, segs=12)
p.cyl("timber", (0, 0, 0.35), 0.45, 0.42, 7.20, segs=10)
p.cogwheel("brass", (0, 0, 6.20), 1.65, teeth=12, thick=0.35, axis="Z")
p.cyl("ashlar", (0, 1.75, 0.35), 1.10, 1.10, 0.85, segs=12, smooth=False)
p.cone("timber", (0, 1.75, 2.35), 0.78, -1.15, segs=8)
for bx, by in ((-3.4, 1.8), (-2.5, 2.6), (3.4, 1.6)):
    p.barrel((bx, by, 0.35), radius=0.36, height=0.92)
for sx, sy in ((2.6, -1.8), (3.4, -1.2), (-3.2, -1.6)):
    p.cyl("fabric_cream", (sx, sy, 0.35), 0.34, 0.24, 0.82, segs=8)
p.hanging_lantern((0.0, -2.2, 5.4), scale=0.95)
p.hanging_lantern((-2.4, 0.6, 5.4), scale=0.85)
p.hanging_lantern((2.4, 0.6, 5.4), scale=0.85)

p.cyl("plaster_cream", (0, 0, 8.00), 6.20, 4.15, 20.20, segs=12, smooth=False)
for k in range(8):
    a = k * math.pi / 4.0
    ca, sa = math.cos(a), math.sin(a)
    p.beam("timber", (ca * 6.28, sa * 6.28, 7.80), (ca * 4.25, sa * 4.25, 28.40), 0.42, 0.42)
for z in (14.2, 20.8, 27.6):
    r = 6.20 - (z - 8.00) * (2.05 / 20.20)
    p.cyl("timber", (0, 0, z), r + 0.28, r + 0.28, 0.48, segs=12)

for wz in (12.0, 17.6, 23.4):
    r = 6.20 - (wz - 8.00) * (2.05 / 20.20)
    for k in range(4):
        a = k * math.pi / 2.0 + math.pi / 4.0
        p.window(math.sin(a) * r, -math.cos(a) * r, wz, 1.25, 2.15, a, glass="amber_window", frame="timber", pointed=False)

p.cyl("planks_dark", (0, 0, 11.20), 7.75, 7.75, 0.42, segs=16)
p.torus_ring("timber", (0, 0, 12.55), 7.60, 0.11, segs=20, tube_segs=5)
for k in range(16):
    a = 2.0 * math.pi * k / 16.0
    ca, sa = math.cos(a), math.sin(a)
    p.beam("timber", (ca * 5.90, sa * 5.90, 9.20), (ca * 7.55, sa * 7.55, 11.25), 0.24, 0.24)
    p.cyl("timber", (ca * 7.55, sa * 7.55, 11.55), 0.11, 0.11, 1.05, segs=6)

p.dome("copper", (0, 0, 28.05), 4.65, 6.85, segs=16, rings=6, ribs=8, rib_mat="brass")
p.cyl("brass", (0, 0, 34.70), 1.55, 1.55, 0.40, segs=12)
p.cyl("lamp_glow", (0, 0, 35.10), 1.15, 1.15, 2.35, segs=12)
for k in range(6):
    a = k * math.pi / 3.0
    p.cyl("brass", (math.cos(a) * 1.32, math.sin(a) * 1.32, 35.05), 0.12, 0.12, 2.45, segs=6)
p.cone("copper", (0, 0, 37.40), 1.85, 4.90, segs=12, smooth=False)
p.cyl("brass", (0, 0, 42.10), 0.20, 0.04, 3.60, segs=8)

HZ = 26.80
HY = -5.10
p.beam("iron", (0.0, -2.80, HZ), (0.0, HY - 0.85, HZ), 0.78, 0.78)
p.cyl("brass", (0.0, HY - 0.95, HZ), 1.18, 0.55, 1.10, segs=12, rot=(math.pi / 2, 0, 0))

for k in range(4):
    ang = k * math.pi / 2.0 + math.pi / 4.0
    dx, dz = math.cos(ang), math.sin(ang)
    sx, sz = -dz, dx
    p.beam("timber", (0.0, HY, HZ), (dx * 16.0, HY, HZ + dz * 16.0), 0.40, 0.32)
    p.beam("brass", (dx * 2.4, HY - 0.08, HZ + dz * 2.4), (dx * 15.8, HY - 0.08, HZ + dz * 15.8), 0.16, 0.24)
    p.beam("timber", (dx * 3.0 + sx * 2.2, HY, HZ + dz * 3.0 + sz * 2.2),
           (dx * 15.8 + sx * 2.8, HY, HZ + dz * 15.8 + sz * 2.8), 0.14, 0.14)
    sail = "fabric_red" if k % 2 == 0 else "fabric_cream"
    p.quad_sheet(sail,
                 (dx * 3.0, HY - 0.14, HZ + dz * 3.0),
                 (dx * 15.6, HY - 0.14, HZ + dz * 15.6),
                 (dx * 15.6 + sx * 2.75, HY - 0.14, HZ + dz * 15.6 + sz * 2.75),
                 (dx * 3.0 + sx * 2.15, HY - 0.14, HZ + dz * 3.0 + sz * 2.15))
    for j in range(3, 16, 2):
        w = 2.15 + 0.60 * ((j - 3) / 13.0)
        p.beam("timber", (dx * j, HY, HZ + dz * j), (dx * j + sx * w, HY, HZ + dz * j + sz * w), 0.13, 0.13)

p.finish(6800)
