"""Schachtaufzug: industrial iron headframe lift tower with braced shaft, illuminated cage, twin head sheaves and beacon."""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("canyon_lift_tower")
p.box("ashlar_dark", (0, 0, -0.75), (7.20, 7.20, 2.50))
for sx in (-3.15, 3.15):
    for sy in (-3.15, 3.15):
        p.cyl("iron", (sx, sy, 0.40), 0.36, 0.32, 31.20, segs=8)

levels = (0.6, 6.8, 13.0, 19.2, 25.4, 31.4)
for j in range(len(levels) - 1):
    z0, z1 = levels[j], levels[j + 1]
    for sx in (-3.15, 3.15):
        p.beam("iron", (sx, -3.15, z1), (sx, 3.15, z1), 0.34, 0.38)
        p.beam("iron_rust", (sx, -3.15, z0), (sx, 3.15, z1), 0.18, 0.18)
        p.beam("iron_rust", (sx, 3.15, z0), (sx, -3.15, z1), 0.18, 0.18)
    for sy in (-3.15, 3.15):
        p.beam("iron", (-3.15, sy, z1), (3.15, sy, z1), 0.34, 0.38)
        p.beam("iron_rust", (-3.15, sy, z0), (3.15, sy, z1), 0.18, 0.18)
        p.beam("iron_rust", (3.15, sy, z0), (-3.15, sy, z1), 0.18, 0.18)

p.box("planks_dark", (0, 0, 16.00), (4.60, 4.60, 4.20))
p.box("iron", (0, 0, 13.90), (4.90, 4.90, 0.32))
p.box("iron", (0, 0, 18.15), (4.90, 4.90, 0.32))
for sx in (-2.34, 2.34):
    p.box("amber_window", (sx, 0, 16.20), (0.10, 2.60, 1.95))
for sy in (-2.34, 2.34):
    p.box("amber_window", (0, sy, 16.20), (2.60, 0.10, 1.95))
for sx in (-1.75, 1.75):
    p.beam("iron", (sx, 0, 18.25), (sx, 0, 32.80), 0.12, 0.12)

p.box("iron", (0, 0, 31.45), (7.10, 7.10, 0.65))
p.cogwheel("brass", (-1.80, 0.0, 33.40), 3.10, teeth=12, thick=0.38, axis="X")
p.cogwheel("brass", (1.80, 0.0, 33.40), 3.10, teeth=12, thick=0.38, axis="X")
p.beam("iron", (-3.20, 0.0, 33.40), (3.20, 0.0, 33.40), 0.42, 0.42)
p.box("iron", (0, 0, 35.80), (2.50, 2.50, 0.45))
p.box("neon_red", (0, 0, 36.60), (2.10, 2.10, 1.25))
p.finish(3600)
