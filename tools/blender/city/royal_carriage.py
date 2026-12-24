"""Kaiserkutsche (Innenstadt): parked steam landau with a brass boiler, lacquered cabin and carriage lamps."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("royal_carriage")
for y, r in ((-1.75, 0.55), (1.45, 0.72)):
    for sx in (-1, 1):
        p.wheel((sx * 0.92, y, r), r - 0.05, axle="X", spokes=10, width=0.1)
    p.beam("iron", (-0.9, y, r), (0.9, y, r), 0.1, 0.1)
p.box("planks_dark", (0, -0.1, 0.78), (1.1, 4.4, 0.16), bevel=0.03)
p.box("fabric_red", (0, 0.35, 1.2), (1.5, 1.9, 0.75), bevel=0.12)
p.box("planks_dark", (0, 0.35, 2.05), (1.5, 1.8, 0.95), bevel=0.08)
p.box("copper", (0, 0.35, 2.6), (1.72, 2.05, 0.16), bevel=0.05)
for sx in (-1, 1):
    p.box("amber_window", (sx * 0.77, 0.35, 2.05), (0.04, 0.8, 0.6))
    p.box("brass", (sx * 0.8, 0.35, 1.62), (0.05, 1.9, 0.07))
    p.cyl("brass", (sx * 0.82, -0.48, 1.9), 0.1, 0.1, 0.16, segs=8)
    p.box("lamp_glow", (sx * 0.82, -0.48, 2.16), (0.16, 0.16, 0.22))
p.box("amber_window", (0, -0.57, 2.1), (1.0, 0.04, 0.55))
p.box("fabric_red", (0, -1.0, 1.35), (1.2, 0.5, 0.25), bevel=0.08)
p.cyl("brass", (0, 2.0, 0.9), 0.42, 0.42, 1.3, segs=14)
p.dome("copper", (0, 2.0, 2.2), 0.42, 0.3, segs=14, rings=4)
p.cyl("iron", (0.0, 2.0, 2.4), 0.1, 0.13, 0.7, segs=8)
p.pipe("copper", [(0.3, 2.0, 1.2), (0.62, 2.0, 1.2), (0.62, 1.2, 0.8)], 0.06)
p.beam("brass", (0, -1.4, 0.85), (0, -2.1, 1.7), 0.07, 0.07)
p.torus_ring("brass", (0, -1.75, 1.72), 0.26, 0.03, segs=14, tube_segs=4, rot=(0.9, 0, 0))
p.finish(2200)
