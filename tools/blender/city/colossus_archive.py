"""Archiv der Kaverne (Atoxic, Die Kaverne): dark library terraces below a robed stone colossus and an armillary sphere."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("colossus_archive")
p.box("ashlar_dark", (0, 0, -0.6), (28.0, 22.0, 2.0), bevel=0.2)
p.hall((0, 1.0, 0.4), (25.0, 17.0), 9.0, wall="ashlar_dark", trim="iron", glass="cavern_sapphire", bays=(7, 5), door=True,
       open_portals=("S", "N"), portal_w=3.8, portal_h=4.8, floor_mat="ashlar_dark", ramp_len=2.4, ramp_drop=1.4)
p.portal(0, -7.6, 0.4, 3.8, 4.8, frame="iron", open_door=True)
p.portal(0, 9.6, 0.4, 3.8, 4.8, yaw=math.pi, frame="iron", open_door=True)
p.cyl("iron", (0, 1.0, 0.4), 2.4, 2.0, 1.0, segs=12)
p.cyl("cavern_sapphire", (0, 1.0, 1.4), 1.05, 0.95, 5.2, segs=10)
for z in (2.2, 4.4, 6.2):
    p.torus_ring("brass", (0, 1.0, z), 1.65, 0.12, segs=18, tube_segs=5)
for sx in (-8.5, -5.0, 5.0, 8.5):
    p.box("planks_dark", (sx, 1.0, 3.4), (0.95, 10.6, 6.0))
    p.box("brass", (sx, 1.0, 6.45), (1.05, 10.8, 0.16))
p.chandelier((-6.8, 1.0, 7.2), radius=1.2, drop=2.0, arms=4, glow="cavern_sapphire")
p.chandelier((6.8, 1.0, 7.2), radius=1.2, drop=2.0, arms=4, glow="cavern_sapphire")
p.hall((0, 2.0, 9.4), (18.0, 12.0), 7.0, wall="ashlar_dark", trim="iron", bays=(6, 4))
p.box("ashlar", (-4.6, 2.0, 18.6), (6.0, 6.0, 4.4), bevel=0.15)
p.box("brass", (-4.6, 2.0, 20.9), (6.6, 6.6, 0.4))
p.lathe("ashlar", (-4.6, 2.0, 21.0), [(2.5, 0.0), (2.2, 3.0), (1.7, 7.0), (1.9, 10.0), (2.1, 12.4), (1.5, 13.8), (0.6, 14.4)], segs=16)
for k in range(9):
    a = 2 * math.pi * k / 9
    p.beam("ashlar", (-4.6 + math.sin(a) * 2.5, 2.0 - math.cos(a) * 2.5, 21.0), (-4.6 + math.sin(a) * 1.8, 2.0 - math.cos(a) * 1.8, 30.4), 0.45, 0.3)
p.dome("ashlar", (-4.6, 2.0, 36.0), 1.05, 1.4, segs=14, rings=5)
p.dome("ashlar", (-4.6, 2.0, 36.0), 1.05, -1.1, segs=14, rings=4)
p.lathe("ashlar_dark", (-4.6, 2.3, 34.2), [(1.7, 0.0), (1.55, 1.8), (1.2, 3.2), (0.0, 3.8)], segs=12)
for sx in (-1, 1):
    p.beam("ashlar", (-4.6 + sx * 1.9, 2.0, 32.8), (-4.6 + sx * 2.2, 0.8, 29.0), 0.95, 0.95)
    p.beam("ashlar", (-4.6 + sx * 2.2, 0.8, 29.0), (-4.6 + sx * 0.4, -0.7, 29.6), 0.8, 0.8)
p.box("fabric_red", (-4.6, -0.9, 30.0), (1.9, 0.5, 1.4), rot=(0.4, 0, 0))
p.cyl("iron", (5.4, 2.0, 16.4), 2.4, 1.2, 3.0, segs=12)
p.cyl("brass", (5.4, 2.0, 19.2), 0.4, 0.3, 3.4, segs=8)
for tilt in (0.0, 0.9, -0.9, math.pi / 2):
    p.torus_ring("brass", (5.4, 2.0, 27.0), 4.8, 0.2, segs=36, tube_segs=6, rot=(tilt, 0.3, 0))
p.dome("cavern_sapphire", (5.4, 2.0, 27.0), 1.3, 1.3, segs=14, rings=5)
p.dome("cavern_sapphire", (5.4, 2.0, 27.0), 1.3, -1.3, segs=14, rings=5)
for sx in (-1, 1):
    p.turret((sx * 12.4, -7.0, 0.0), 1.5, 17.0, 6.0, wall="ashlar_dark", glass="cavern_sapphire")
    p.banner((sx * 5.6, -7.9, 8.8), 1.9, 6.4)
p.finish(16000)
