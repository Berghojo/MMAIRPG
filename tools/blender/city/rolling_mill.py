"""Walzwerk (Industriebezirk): brick mill with a glowing open pour hall, saw-tooth roofs, two clock towers and tall stacks."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("rolling_mill")
p.box("ashlar_dark", (0, 0, -0.5), (36.0, 25.0, 1.8))
p.hall((0, 2.0, 0.4), (32.0, 19.0), 12.0, wall="brick", trim="brick_soot", glass="molten", bays=(8, 5), frame="iron",
       open_portals=("S", "N"), portal_w=4.4, portal_h=5.6, floor_mat="iron", ramp_len=2.6, ramp_drop=1.2)
for my in (-2.5, 2.0, 6.5):
    p.box("iron", (0.0, my, 1.0), (3.2, 2.4, 1.2))
    p.box("molten", (0.0, my, 1.68), (2.4, 1.8, 0.24))
for sx in (-10.5, 10.5):
    p.box("iron", (sx, 2.0, 1.0), (2.6, 8.6, 1.2))
    p.box("molten", (sx, 2.0, 2.2), (1.4, 6.4, 1.6))
    p.chandelier((sx * 0.65, 2.0, 9.2), radius=1.4, drop=2.8, arms=4, glow="molten", metal="iron")
for k in range(4):
    x = (k - 1.5) * 7.8
    p.quad_block("slate", [(x - 3.9, -7.0, 12.6), (x + 3.4, -7.0, 17.4), (x + 3.4, 11.0, 17.4), (x - 3.9, 11.0, 12.6)], 0.3)
    p.quad_block("molten", [(x + 3.5, -7.0, 12.6), (x + 3.5, 11.0, 12.6), (x + 3.5, 11.0, 17.2), (x + 3.5, -7.0, 17.2)], 0.05)
    for y in (-7.0, 11.0):
        bm = p._bm("brick_soot")
        bm.faces.new([bm.verts.new(q) for q in ((x - 3.9, y, 12.4), (x + 3.5, y, 12.4), (x + 3.5, y, 17.4))])
    for y in (-7.0, 2.0, 11.0):
        p.beam("iron", (x + 3.6, y, 12.6), (x + 3.6, y, 17.6), 0.35, 0.35)
for sx in (-1, 1):
    x = sx * 12.6
    p.hall((x, -8.6, 0.4), (6.4, 6.4), 23.0, wall="brick_soot", trim="ashlar_dark", glass="amber_window", bays=(2, 2), storeys=3, frame="iron")
    for face in range(4):
        a = face * math.pi / 2
        nx, ny = math.sin(a), -math.cos(a)
        p.cyl("lamp_glow", (x + nx * 3.3, -8.6 + ny * 3.3, 26.4), 1.5, 1.5, 0.2, segs=16, rot=(math.pi / 2, 0, a))
        p.torus_ring("brass", (x + nx * 3.4, -8.6 + ny * 3.4, 26.4), 1.6, 0.18, segs=16, tube_segs=5, rot=(math.pi / 2, 0, a))
    p.box("brick_soot", (x, -8.6, 26.4), (6.3, 6.3, 5.0))
    p.box("iron", (x, -8.6, 29.1), (7.2, 7.2, 0.5))
    p.cyl("copper", (x, -8.6, 29.3), 4.6, 1.4, 4.6, segs=4, rot=(0, 0, math.pi / 4), smooth=False)
    p.cyl("brass", (x, -8.6, 33.8), 0.3, 0.05, 4.0, segs=6)
for x in (-5.4, 5.4):
    p.box("molten", (x, -7.6, 3.2), (3.4, 0.4, 5.4))
    p.arch("iron", (x, -7.8, 5.9), 4.2, 2.2, 0.9, 0.5, segs=8)
    for sgn in (-1, 1):
        p.box("iron", (x + sgn * 2.0, -7.8, 3.1), (0.5, 0.9, 5.6))
    p.box("lava", (x, -10.4, 0.44), (1.1, 5.4, 0.12))
    for sgn in (-1, 1):
        p.box("iron", (x + sgn * 0.75, -10.4, 0.5), (0.3, 5.6, 0.5))
p.arch("iron", (0.0, -7.8, 6.0), 5.0, 2.2, 0.9, 0.5, segs=8)
for x, y, h in ((-10.0, 7.5, 36.0), (-3.4, 9.0, 42.0), (3.6, 9.0, 40.0), (10.4, 7.5, 34.0)):
    p.chimney((x, y, 10.0), 1.9, h)
p.pipe("iron_rust", [(-16.6, -3.0, 6.0), (-18.0, -3.0, 6.0), (-18.0, 8.0, 6.0), (-18.0, 8.0, 0.4)], 0.6)
p.pipe("iron_rust", [(16.6, 0.0, 8.0), (18.0, 0.0, 8.0), (18.0, 9.0, 8.0), (18.0, 9.0, 0.4)], 0.7)
p.cogwheel("brass", (0, -8.3, 9.6), 1.7, teeth=12, thick=0.5)
p.finish(17000)
