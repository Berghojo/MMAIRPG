"""Schmelzkaskade (Atoxic, Die Schmelze): crucible furnace pouring a lava fall over three iron terraces into a casting basin."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("smelter_cascade")
p.box("rock_dark", (0, 1.0, -0.6), (30.0, 23.0, 2.0), bevel=0.3)
p.hollow_room("brick_soot", "iron", "iron", (0, 7.0, 0.4), (24.0, 10.0, 6.2), wall_t=1.0,
              portals=("W", "E", "N"), portal_w=4.0, portal_h=4.6, frame_mat="iron", ramp_len=2.4, ramp_drop=1.4)
p.box("brick_soot", (0, 7.0, 12.6), (24.0, 10.0, 11.4), bevel=0.3)
p.box("iron", (0, 4.4, 1.3), (8.0, 2.4, 1.8))
p.box("cavern_lava", (0, 4.4, 2.3), (6.4, 1.6, 0.25))
for sx in (-6.8, 6.8):
    p.box("iron", (sx, 8.6, 1.05), (2.4, 1.2, 1.3))
    p.chandelier((sx, 7.0, 5.2), radius=1.1, drop=1.4, arms=4, glow="cavern_lava", metal="iron")
p.chandelier((0.0, 7.0, 5.2), radius=1.3, drop=1.4, arms=4, glow="cavern_lava", metal="iron")
for h in (6.8, 12.2, 18.2):
    p.box("iron", (0, 7.0, h), (25.2, 11.2, 0.6))
for k in range(6):
    x = (k - 2.5) * 4.2
    if abs(x) > 3.0:
        for h in (1.6, 7.4, 13.2):
            p.window(x, 2.0, h, 1.8, 3.8, 0.0, "cavern_molten", "iron")
p.lathe("iron", (0, 4.0, 18.0), [(3.0, 0.0), (5.6, 2.4), (6.6, 6.0), (6.4, 9.0), (5.8, 9.4), (5.8, 8.2)], segs=24)
for h, r in ((21.0, 6.1), (24.2, 6.8), (27.0, 6.7)):
    p.torus_ring("brass", (0, 4.0, h), r, 0.32, segs=24, tube_segs=6)
p.cyl("cavern_lava", (0, 4.0, 26.0), 5.8, 5.8, 0.2, segs=24)
p.box("iron", (0, -2.6, 26.0), (4.0, 3.4, 0.7))
for sx in (-1, 1):
    p.box("iron", (sx * 1.9, -2.6, 26.8), (0.4, 3.4, 1.4))
p.box("cavern_lava", (0, -2.8, 26.5), (3.2, 4.0, 0.3))
FALL = ((-4.5, 26.4, 15.0, 3.0), (-6.4, 15.0, 8.0, 3.8), (-8.4, 8.0, 1.2, 4.6))
for y, top, low, w in FALL:
    p.quad_sheet("cavern_lava", (-w / 2, y, top), (w / 2, y, top), (w * 0.6, y - 0.5, low), (-w * 0.6, y - 0.5, low))
for y, h, w in ((-3.6, 14.6, 11.0), (-5.6, 7.6, 15.0)):
    p.box("iron", (0, y, h), (w, 5.0, 0.7))
    p.box("cavern_lava", (0, y - 0.6, h + 0.42), (3.6, 3.6, 0.2))
    for sx in (-1, 1):
        p.beam("iron", (sx * w * 0.42, y - 2.0, h), (sx * w * 0.42, 1.8, h - 4.0), 0.5, 0.5)
        for k in range(3):
            p.box("iron", (sx * (2.6 + k * (w / 2 - 2.8) / 2), y - 2.4, h + 0.9), (0.14, 0.14, 1.2))
        p.beam("brass", (sx * 2.6, y - 2.4, h + 1.5), (sx * w / 2, y - 2.4, h + 1.5), 0.16, 0.16)
p.lathe("ashlar_dark", (0, -7.0, 0.3), [(6.0, 0.0), (5.8, 1.6), (4.9, 1.6), (4.8, 0.8)], segs=20)
p.cyl("cavern_lava", (0, -7.0, 1.0), 4.9, 4.9, 0.2, segs=20)
for sx in (-1, 1):
    p.chimney((sx * 9.6, 8.4, 17.0), 1.7, 20.0)
    p.pipe("iron_rust", [(sx * 12.4, 4.0, 1.0), (sx * 12.4, 4.0, 22.0), (sx * 6.0, 4.0, 22.0)], 0.7)
    p.cogwheel("brass", (sx * 9.0, 1.7, 15.0), 1.5, teeth=12, thick=0.45)
p.finish(9500)
