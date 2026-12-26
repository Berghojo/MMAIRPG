"""Kohlenkipper (Industriebezirk): timber and iron sorting tower with an inclined conveyor bridge, hoppers and a winding wheel."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("coal_tipple")
p.box("ashlar_dark", (0, 0, -0.5), (15.0, 13.0, 1.8))
for sx in (-1, 1):
    for sy in (-1, 1):
        p.beam("iron", (sx * 5.4, sy * 4.6, 0.3), (sx * 4.4, sy * 3.8, 20.0), 0.7, 0.7)
        p.box("ashlar", (sx * 5.4, sy * 4.6, 0.8), (1.8, 1.8, 1.4), bevel=0.1)
for h0, h1 in ((1.5, 9.5), (9.5, 17.5)):
    for sx in (-1, 1):
        p.beam("iron", (sx * 5.2, -4.5, h0), (sx * 4.7, 4.0, h1), 0.32, 0.32)
        p.beam("iron", (sx * 5.2, 4.5, h0), (sx * 4.7, -4.0, h1), 0.32, 0.32)
    for sy in (-1, 1):
        p.beam("iron", (-5.2, sy * 4.5, h0), (4.7, sy * 4.0, h1), 0.32, 0.32)
        p.beam("iron", (5.2, sy * 4.5, h0), (-4.7, sy * 4.0, h1), 0.32, 0.32)
p.hall((0, 0, 17.0), (11.0, 9.6), 8.0, wall="planks_dark", trim="iron", bays=(4, 3), frame="iron")
p.gable("slate", (0, 0, 25.3), (11.0, 9.6), 4.2, along="X", ends="planks_dark")
for x in (-3.0, 3.0):
    p.cyl("iron_rust", (x, 0, 9.5), 0.8, 2.6, 6.0, segs=8)
    p.cyl("iron_rust", (x, 0, 15.5), 2.6, 2.6, 1.8, segs=8)
    p.cone("rock_dark", (x, 0, 0.4), 2.8, 2.6, segs=9)
p.beam("planks_dark", (6.0, 0, 20.0), (25.0, 0, 5.0), 3.2, 3.0)
p.beam("slate", (6.0, 0, 21.9), (25.0, 0, 6.9), 0.4, 3.9)
for x, h in ((12.5, 13.0), (19.0, 8.0)):
    for sy in (-1, 1):
        p.beam("iron", (x, sy * 2.4, 0), (x, sy * 1.2, h), 0.4, 0.4)
    p.beam("iron", (x, -2.2, h * 0.5), (x, 2.2, h * 0.5), 0.3, 0.3)
p.hall((26.0, 0, 0.35), (5.6, 5.8), 6.8, wall="brick_soot", trim="iron", bays=(2, 2), frame="iron",
       open_portals=("S",), portal_w=2.6, portal_h=3.8, floor_mat="iron", ramp_len=1.8, ramp_drop=1.2)
p.box("iron", (26.0, 1.6, 1.0), (3.0, 1.0, 1.2))
p.box("lava", (26.0, 1.4, 1.7), (1.2, 0.4, 0.45))
p.hanging_lantern((26.0, 0.0, 5.2), scale=0.75)
p.box("slate", (26.0, 0, 7.6), (6.4, 6.6, 0.5))
for sx in (-1, 1):
    p.beam("iron", (sx * 2.2, 0, 27.0), (0, 0, 35.0), 0.4, 0.4)
p.wheel((0, 0, 34.4), 2.6, axle="Y", spokes=8, width=0.3)
p.box("lamp_glow", (0, -5.3, 16.2), (0.8, 0.5, 0.8))
p.finish(7200)
