"""Aetherrad-Halle (Wissenschaftsbezirk): domed research hall under a giant spoked aether wheel that throws lightning."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("aether_wheel_hall")
p.steps("ashlar_dark", (0, 0, 0.8), (33.0, 23.0), 2)
p.box("ashlar_dark", (0, 0, -0.6), (34.0, 24.0, 1.8))
p.hall((0, 0, 0.8), (31.0, 18.0), 14.0, glass="sapphire_glow", bays=(9, 5), storeys=2, door=True,
       open_portals=("S", "N"), portal_w=3.8, portal_h=5.2, floor_mat="iron", ramp_len=2.4, ramp_drop=1.2)
p.portal(0, -9.1, 0.8, 3.8, 5.2, open_door=True)
p.portal(0, 9.1, 0.8, 3.8, 5.2, yaw=math.pi, open_door=True)
p.cyl("iron", (0, 0, 0.8), 3.6, 3.3, 0.8, segs=16)
p.cogwheel("brass", (0, 0, 5.6), 3.8, teeth=14, thick=0.55, axis="Y")
p.cyl("sapphire_glow", (0, -0.8, 5.6), 1.1, 1.1, 1.6, segs=12, rot=(math.pi / 2, 0, 0))
for sx in (-9.6, 9.6):
    p.box("iron", (sx, 0.0, 1.45), (2.2, 6.4, 1.3))
    p.box("sapphire_glow", (sx, 0.0, 2.2), (1.4, 5.4, 0.25))
    p.chandelier((sx, 0.0, 10.6), radius=1.5, drop=4.0, arms=6, glow="sapphire_glow")
p.cyl("ashlar", (0, 0, 14.8), 8.4, 8.0, 7.0, segs=24)
for k in range(12):
    a = 2 * math.pi * k / 12
    p.window(math.sin(a) * 8.1, -math.cos(a) * 8.1, 16.0, 1.6, 4.8, a, "sapphire_glow")
p.cyl("brass", (0, 0, 21.7), 8.9, 8.9, 0.6, segs=24)
p.dome("copper", (0, 0, 22.2), 8.3, 8.0, segs=28, rings=7, ribs=14)
p.cyl("iron", (0, 0, 29.4), 2.4, 1.8, 3.0, segs=14)
HUB = 42.0
R = 11.0
for sy in (-1, 1):
    p.beam("iron", (-4.6, sy * 2.2, 27.0), (0, sy * 1.3, HUB), 0.8, 0.8)
    p.beam("iron", (4.6, sy * 2.2, 27.0), (0, sy * 1.3, HUB), 0.8, 0.8)
    p.torus_ring("brass", (0, sy * 0.9, HUB), R, 0.42, segs=48, tube_segs=6, rot=(math.pi / 2, 0, 0))
    p.torus_ring("brass", (0, sy * 0.9, HUB), R * 0.66, 0.26, segs=36, tube_segs=6, rot=(math.pi / 2, 0, 0))
for k in range(16):
    a = 2 * math.pi * k / 16
    ca, sa = math.cos(a), math.sin(a)
    p.beam("brass" if k % 2 else "iron", (ca * 1.4, 0, HUB + sa * 1.4), (ca * R, 0, HUB + sa * R), 0.3, 0.42)
    p.box("sapphire_glow" if k % 2 else "copper", (ca * (R + 0.7), 0, HUB + sa * (R + 0.7)), (1.0, 2.0, 1.0), rot=(0, -a, 0))
p.cyl("sapphire_glow", (0, 1.7, HUB), 1.7, 1.7, 3.4, segs=16, rot=(math.pi / 2, 0, 0))
BOLT = ((8.6, 0, HUB + 7.8), (11.0, 0.6, HUB + 9.6), (10.6, 0.2, HUB + 11.4), (13.6, -0.6, HUB + 13.6), (13.0, 0, HUB + 15.4), (15.4, 0.4, HUB + 18.0))
for a, b in zip(BOLT[:-1], BOLT[1:]):
    p.beam("lightning", a, b, 0.22, 0.22)
p.beam("lightning", BOLT[2], (8.6, 0.8, HUB + 13.6), 0.14, 0.14)
for sx in (-1, 1):
    for sy in (-1, 1):
        x, y = sx * 15.0, sy * 8.4
        p.turret((x, y, 0.0), 1.9, 22.0, 3.0, glass="sapphire_glow", segs=12)
        p.dome("copper", (x, y, 22.2), 2.2, 3.2, segs=14, rings=5)
        p.torus_ring("brass", (x, y, 28.2), 1.3, 0.12, segs=16, tube_segs=5, rot=(math.pi / 2, 0, 0.4))
p.finish(20000)
