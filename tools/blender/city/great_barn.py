"""Zehntscheune (Aussenbezirk): timber-framed tithe barn with a tall tiled roof, open hay loft and a small bell lantern."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("great_barn")
p.box("rock", (0, 0, -0.35), (25.0, 13.4, 2.2), bevel=0.15)
p.hollow_room("plaster_cream", "planks_dark", "timber", (0, 0, 0.75), (24.0, 12.4, 7.25), wall_t=0.65,
              portals=("S", "N"), portal_w=4.4, portal_h=4.8, frame_mat="timber", ramp_len=2.2, ramp_drop=1.6)
for sx in (-6.5, 6.5):
    for sy in (-2.8, 2.8):
        p.box("timber", (sx, sy, 4.35), (0.42, 0.42, 7.2))
    p.box("straw", (sx * 1.32, 2.8, 1.75), (4.6, 3.8, 2.0), bevel=0.14)
    p.box("straw", (sx * 1.32, -2.8, 1.55), (4.2, 3.4, 1.6), bevel=0.14)
for bx, by in ((-3.8, 4.2), (-2.9, 4.4), (3.8, 4.2)):
    p.barrel((bx, by, 0.75), radius=0.38, height=0.92)
for lx in (-6.0, 0.0, 6.0):
    p.hanging_lantern((lx, 0.0, 6.2), scale=0.9)
for sy in (-1, 1):
    y = sy * 6.28
    for k in range(9):
        x = (k - 4) * 2.96
        if abs(x) < 2.4:
            continue
        p.box("timber", (x, y, 4.4), (0.36, 0.3, 7.4))
    for h in (0.9, 4.4, 7.9):
        if h < 5.6:
            p.box("timber", (-7.15, y, h), (9.9, 0.3, 0.36))
            p.box("timber", (7.15, y, h), (9.9, 0.3, 0.36))
        else:
            p.box("timber", (0, y, h), (24.2, 0.3, 0.36))
    for k in (0, 7):
        x = (k - 3.5) * 2.96
        p.beam("timber", (x - 1.3, y, 1.0), (x + 1.3, y, 4.3), 0.28, 0.28)
        p.beam("timber", (x + 1.3, y, 4.6), (x - 1.3, y, 7.8), 0.28, 0.28)
    for k in (1, 2, 5, 6):
        p.box("amber_window", ((k - 3.5) * 2.96, y, 6.1), (1.1, 0.24, 1.3))
for sx in (-1, 1):
    x = sx * 12.1
    for k in range(5):
        p.box("timber", (x, (k - 2) * 3.0, 4.4), (0.3, 0.36, 7.4))
    p.beam("timber", (x, -5.8, 1.0), (x, -0.2, 7.6), 0.28, 0.28)
    p.beam("timber", (x, 5.8, 1.0), (x, 0.2, 7.6), 0.28, 0.28)
p.gable("roof_tile", (0, 0, 8.1), (24.0, 12.4), 8.6, along="X", overhang=1.0, ends="planks_dark")
for sgn in (-1, 1):
    p.box("planks_dark", (sgn * 3.1, -6.4, 3.1), (1.4, 0.25, 4.8))
p.box("timber", (0, -6.6, 5.7), (5.2, 0.5, 0.5))
p.hall((0, -4.6, 8.0), (4.6, 4.6), 3.6, wall="planks_dark", trim="timber", bays=(1, 1), frame="timber")
p.gable("roof_tile", (0, -4.6, 11.8), (4.6, 4.6), 2.6, along="Y", ends="planks_dark")
p.beam("timber", (0, -5.0, 12.6), (0, -9.0, 12.6), 0.3, 0.3)
p.beam("iron", (0, -8.8, 12.5), (0.01, -8.8, 8.6), 0.08, 0.08)
p.box("straw", (0, -8.8, 8.0), (1.6, 1.2, 1.2), bevel=0.12)
for x, y, r in ((9.0, -8.2, 1.3), (10.8, -7.8, 1.0), (-9.6, -8.0, 1.2)):
    p.cyl("straw", (x - 0.8, y, r + 0.6), r, r, 1.6, segs=14, rot=(0, math.pi / 2, 0))
p.box("planks", (0, 0, 17.6), (2.2, 2.2, 2.4))
p.cyl("copper", (0, 0, 18.8), 2.1, 0.05, 2.8, segs=4, rot=(0, 0, math.pi / 4), smooth=False)
p.box("lamp_glow", (0, 0, 17.7), (1.4, 2.3, 1.2))
p.finish(5800)
