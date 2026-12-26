"""Senatspalast (Innenstadt): white stone palace with three ribbed copper domes, a columned portico and imperial banners."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("senate_palace")
p.steps("ashlar_dark", (0, 0, 0.9), (33.0, 24.0), 3)
p.box("ashlar_dark", (0, 0, -0.6), (34.8, 25.8, 1.6))
p.hall((0, 1.0, 0.9), (31.0, 18.0), 15.0, bays=(9, 5), storeys=2, door=True,
       open_portals=("S",), portal_w=3.6, portal_h=5.2, floor_mat="ashlar", ramp_len=2.0, ramp_drop=0.9)
p.hall((0, 1.0, 15.9), (17.0, 13.0), 8.0, bays=(5, 3))

p.box("fabric_red", (0, 1.0, 0.94), (3.8, 15.8, 0.06))
for k in range(3):
    p.box("ashlar", (0, 6.2 + k * 0.45, 1.08 + k * 0.22), (8.6 - k * 0.8, 4.2 - k * 0.8, 0.36))
p.box("timber", (0, 6.8, 2.25), (2.4, 1.1, 1.25))
p.box("brass", (0, 6.3, 2.55), (2.5, 0.18, 0.35))
for sx in (-1, 1):
    for row in range(3):
        bx = sx * (5.8 + row * 2.4)
        p.box("planks_dark", (bx, 1.2, 1.25 + row * 0.32), (1.1, 10.6, 0.70 + row * 0.64))
        p.box("fabric_red", (bx - sx * 0.15, 1.2, 1.64 + row * 0.64), (0.85, 10.4, 0.12))
p.chandelier((0, 0.5, 10.4), radius=2.4, drop=5.2, arms=8)
p.chandelier((-9.5, 1.0, 10.4), radius=1.5, drop=5.2, arms=6)
p.chandelier((9.5, 1.0, 10.4), radius=1.5, drop=5.2, arms=6)

for x in (-6.75, -4.45, -2.25, 2.25, 4.45, 6.75):
    p.cyl("ashlar", (x, -9.9, 0.9), 0.62, 0.52, 9.6, segs=14)
    p.box("ashlar_dark", (x, -9.9, 1.2), (1.5, 1.5, 0.6))
    p.box("brass", (x, -9.9, 10.6), (1.4, 1.4, 0.4))
p.box("ashlar", (0, -9.4, 11.3), (16.4, 3.6, 1.2), bevel=0.1)
p.gable("copper", (0, -9.4, 11.9), (16.4, 3.6), 3.4, along="Y", overhang=0.4)
p.torus_ring("brass", (0, -11.35, 13.1), 0.9, 0.16, segs=20, tube_segs=6, rot=(math.pi / 2, 0, 0))
p.portal(0, -8.2, 0.9, 3.6, 5.2, open_door=True)

p.cyl("ashlar", (0, 1.0, 24.2), 6.6, 6.3, 6.4, segs=24)
for k in range(12):
    a = 2 * math.pi * k / 12
    p.window(math.sin(a) * 6.35, 1.0 - math.cos(a) * 6.35, 25.4, 1.3, 4.2, a)
p.cyl("brass", (0, 1.0, 30.4), 7.1, 7.1, 0.6, segs=24)
p.dome("copper", (0, 1.0, 31.0), 6.6, 9.4, segs=28, rings=8, ribs=14)
p.cyl("ashlar", (0, 1.0, 39.6), 1.7, 1.5, 3.4, segs=10)
p.cyl("lamp_glow", (0, 1.0, 40.4), 1.76, 1.6, 1.7, segs=10)
p.dome("copper", (0, 1.0, 43.0), 1.9, 2.4, segs=14, rings=5)
p.cyl("brass", (0, 1.0, 45.2), 0.24, 0.05, 6.5, segs=8)

for sx in (-1, 1):
    x = sx * 12.0
    p.cyl("ashlar", (x, 1.0, 15.9), 3.6, 3.4, 4.4, segs=18)
    for k in range(8):
        a = 2 * math.pi * k / 8
        p.window(x + math.sin(a) * 3.44, 1.0 - math.cos(a) * 3.44, 16.7, 0.9, 2.8, a)
    p.cyl("brass", (x, 1.0, 20.2), 3.9, 3.9, 0.4, segs=18)
    p.dome("copper", (x, 1.0, 20.6), 3.6, 5.2, segs=20, rings=6, ribs=10)
    p.cyl("brass", (x, 1.0, 25.6), 0.2, 0.04, 3.6, segs=8)
    for sy in (-7.2, 9.2):
        p.turret((sx * 15.2, sy, 0.4), 1.5, 21.0, 7.0)
    for bx in (9.6, 13.0):
        p.banner((sx * bx, -8.65, 13.6), 1.7, 8.0)
for sx in (-1, 1):
    p.box("ashlar_dark", (sx * 10.6, -11.4, 1.4), (1.8, 1.8, 2.2), bevel=0.08)
    p.lamp(sx * 10.6, -11.4, 2.5, 2.6)
p.finish(20000)
