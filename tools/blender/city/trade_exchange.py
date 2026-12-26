"""Handelskontor (Hafenviertel): stone exchange hall carrying two cargo-crane decks on its shoulders, with a lantern spire."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("trade_exchange")
p.steps("ashlar_dark", (0, 0, 0.6), (31.0, 21.0), 2)
p.box("ashlar_dark", (0, 0, -0.7), (32.0, 22.0, 1.8))
p.hall((0, 0, 0.6), (29.0, 17.0), 13.0, bays=(8, 5), storeys=2, door=True, trim="planks_dark",
       open_portals=("S", "N"), portal_w=3.8, portal_h=4.8, floor_mat="flagstone", ramp_len=2.2, ramp_drop=1.2)
p.portal(0, -8.6, 0.6, 3.8, 4.8, open_door=True)
p.portal(0, 8.6, 0.6, 3.8, 4.8, yaw=math.pi, open_door=True)
p.box("fabric_red", (0, 0, 0.64), (3.4, 15.0, 0.05))
p.cyl("ashlar_dark", (0, 0, 0.6), 2.4, 2.2, 0.6, segs=12)
p.cyl("timber", (0, 0, 1.2), 1.4, 1.3, 1.1, segs=12)
p.torus_ring("brass", (0, 0, 2.3), 1.4, 0.12, segs=16, tube_segs=5)
for sx in (-10.2, 10.2):
    p.box("planks_dark", (sx, 0.0, 1.2), (1.4, 10.8, 1.2))
    p.box("brass", (sx - (0.55 if sx > 0 else -0.55), 0.0, 2.2), (0.14, 10.6, 0.9))
    p.chandelier((sx * 0.6, 0.0, 9.6), radius=1.5, drop=3.6, arms=6)
p.chandelier((0, 0, 9.6), radius=2.1, drop=3.6, arms=8)
p.hall((0, 0, 13.6), (15.0, 13.0), 9.0, wall="plaster_ochre", trim="timber", bays=(5, 4))
p.gable("copper", (0, 0, 22.9), (15.0, 13.0), 5.0, along="X", ends="plaster_ochre")
p.turret((0, 0, 22.0), 2.6, 15.0, 13.0, segs=12)
for sx in (-1, 1):
    x = sx * 11.6
    for sy in (-1, 1):
        p.beam("timber", (x, sy * 5.0, 13.6), (x, sy * 4.0, 23.0), 0.7, 0.7)
        p.beam("timber", (x, sy * 5.0, 14.0), (x, -sy * 4.0, 22.0), 0.35, 0.35)
    p.box("planks", (x + sx * 2.6, 0, 23.2), (11.0, 11.0, 0.5))
    for k in range(5):
        for sy in (-1, 1):
            p.box("iron", (x + sx * 2.6 + (k - 2) * 2.6, sy * 5.4, 24.0), (0.14, 0.14, 1.2))
    for sy in (-1, 1):
        p.beam("brass", (x + sx * 2.6 - 5.4, sy * 5.4, 24.6), (x + sx * 2.6 + 5.4, sy * 5.4, 24.6), 0.16, 0.16)
        p.beam("timber", (sx * 14.5, sy * 4.6, 13.0), (sx * 18.6, sy * 4.6, 23.0), 0.5, 0.5)
    p.cyl("iron", (x + sx * 2.0, 0, 23.4), 0.9, 0.6, 5.0, segs=10)
    p.beam("iron", (x + sx * 2.0, 0, 28.0), (x + sx * 13.0, 0, 34.0), 0.55, 0.8)
    p.beam("iron", (x + sx * 2.0, 0, 33.0), (x + sx * 13.0, 0, 34.0), 0.14, 0.14)
    p.beam("iron", (x + sx * 2.0, 0, 28.0), (x + sx * 2.0 + 0.01, 0, 33.2), 0.4, 0.4)
    p.beam("iron", (x + sx * 12.6, 0, 33.8), (x + sx * 12.6 + 0.01, 0, 27.4), 0.1, 0.1)
    p.box("planks", (x + sx * 12.6, 0, 26.4), (2.2, 1.8, 1.8), bevel=0.06)
    p.box("planks_dark", (x + sx * 1.0, -2.8, 24.4), (2.2, 2.0, 1.8), bevel=0.06)
    p.banner((sx * 9.0, -8.9, 12.6), 1.8, 7.0)
p.finish(16000)
