"""Dampfgitter: heavy cast-iron city steam vent with ashlar curb, louvered slats, pressure gauge and brass valve."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("steam_grate_vent")
p.box("ashlar_dark", (0, 0, -0.02), (2.28, 2.28, 0.36))
p.box("ashlar", (0, 0, 0.14), (2.14, 2.14, 0.06))
p.box("rock_dark", (0, 0, 0.14), (1.72, 1.72, 0.08))

for sy in (-1, 1):
    p.box("iron", (0.0, sy * 0.90, 0.20), (1.94, 0.16, 0.10))
for sx in (-1, 1):
    p.box("iron", (sx * 0.90, 0.0, 0.20), (0.16, 1.64, 0.10))
for sx in (-0.88, -0.32, 0.32, 0.88):
    for sy in (-0.88, 0.88):
        p.cyl("brass", (sx, sy, 0.24), 0.032, 0.032, 0.03, segs=6)

p.box("iron", (0.0, 0.0, 0.22), (1.76, 0.10, 0.07))
for k in range(-4, 5):
    x = k * 0.19
    p.box("iron_rust", (x, 0.0, 0.21), (0.065, 1.64, 0.065), rot=(0, 0.28, 0))

px, py = 0.84, -0.84
p.cyl("iron", (px, py, 0.14), 0.19, 0.19, 0.10, segs=10)
p.cyl("copper", (px, py, 0.24), 0.11, 0.11, 0.64, segs=10)
p.cyl("brass", (px, py, 0.56), 0.15, 0.15, 0.08, segs=10)
p.cyl("iron", (px, py, 0.84), 0.14, 0.14, 0.12, segs=10)
p.valve_wheel((px, py, 1.08), 0.27, axis="Z", rim="brass", spokes=6)
p.cyl("iron", (px, py, 0.92), 0.04, 0.04, 0.18, segs=8)

p.pipe("brass", [(px, py, 0.66), (px - 0.22, py, 0.66), (px - 0.22, py, 0.80)], 0.032)
p.cyl("brass", (px - 0.22, py, 0.86), 0.11, 0.11, 0.08, segs=10, rot=(math.pi / 2, 0, 0))
p.cyl("lamp_glow", (px - 0.22, py - 0.045, 0.86), 0.08, 0.08, 0.02, segs=10, rot=(math.pi / 2, 0, 0))
p.finish(1600)
