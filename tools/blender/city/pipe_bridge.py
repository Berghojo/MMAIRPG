"""Rohrbruecke (Industriebezirk): trestle carrying four steam pipes with valves and gauges."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("pipe_bridge")
for y in (-6.0, 0.0, 6.0):
    for sx in (-1, 1):
        p.beam("iron", (sx * 2.0, y, -0.3), (sx * 1.6, y, 5.6), 0.35, 0.35)
        p.box("ashlar_dark", (sx * 2.0, y, 0.1), (0.9, 0.9, 0.8))
    p.beam("iron", (-1.9, y, 1.2), (1.7, y, 4.8), 0.16, 0.16)
    p.beam("iron", (1.9, y, 1.2), (-1.7, y, 4.8), 0.16, 0.16)
    p.beam("iron", (-2.2, y, 5.6), (2.2, y, 5.6), 0.3, 0.3)
for x, r, mat in ((-1.5, 0.36, "copper"), (-0.6, 0.28, "iron_rust"), (0.2, 0.34, "brass"), (1.3, 0.45, "iron_rust")):
    p.cyl(mat, (x, 7.4, 5.8 + r), r, r, 14.8, segs=10, rot=(math.pi / 2, 0, 0))
    for y in (-7.0, -3.0, 3.0, 7.0):
        p.cyl("iron", (x, y + 0.12, 5.8 + r), r * 1.35, r * 1.35, 0.24, segs=10, rot=(math.pi / 2, 0, 0))
for x, y in ((-1.5, -1.5), (1.3, 1.8)):
    p.cyl("iron", (x, y, 6.5), 0.1, 0.1, 0.7, segs=6)
    p.torus_ring("fabric_red", (x, y, 7.2), 0.45, 0.06, segs=14, tube_segs=4)
p.pipe("copper", [(-1.5, -7.2, 6.16), (-2.8, -7.2, 6.16), (-2.8, -7.2, 0.0)], 0.3)
p.cyl("amber_window", (-3.12, -7.2, 1.7), 0.32, 0.32, 0.1, segs=12, rot=(0, math.pi / 2, 0))
p.box("lamp_glow", (0, -6.3, 5.1), (0.35, 0.35, 0.5))
p.finish(2000)
