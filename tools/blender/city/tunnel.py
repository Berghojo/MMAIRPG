"""Tunnelportal: vaulted dressed-stone road tunnel portal with voussoir arch, keystone, side lanterns and dark bore."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("tunnel")
for sx in (-1, 1):
    p.box("ashlar_dark", (sx * 5.30, 0.0, 3.10), (3.40, 1.75, 6.20))
    p.box("ashlar", (sx * 5.30, -0.88, 1.40), (3.60, 0.28, 2.80))
    p.box("ashlar", (sx * 6.80, -0.90, 4.40), (0.55, 0.30, 8.60))
    p.box("ashlar_dark", (sx * 3.85, -0.88, 2.00), (0.55, 0.30, 4.00))
    p.beam("iron", (sx * 4.45, -0.88, 5.40), (sx * 4.45, -1.45, 5.40), 0.12, 0.12)
    p.hanging_lantern((sx * 4.45, -1.45, 4.75), scale=1.25)

p.box("ashlar_dark", (0.0, 0.0, 7.85), (14.00, 1.75, 3.30))
p.box("ashlar", (0.0, -0.05, 9.52), (14.50, 2.15, 0.45))
p.box("brass", (0.0, -0.88, 8.20), (4.80, 0.18, 0.95))
p.box("ashlar", (0.0, -0.92, 6.45), (0.85, 0.45, 1.25))

SEGS = 12
for k in range(SEGS):
    a0 = math.pi * k / SEGS
    a1 = math.pi * (k + 1) / SEGS
    am = 0.5 * (a0 + a1)
    x0, z0 = math.cos(a0) * 3.60, 3.60 + math.sin(a0) * 2.60
    x1, z1 = math.cos(a1) * 3.60, 3.60 + math.sin(a1) * 2.60
    p.quad_sheet("ashlar", (x0, -0.85, z0), (x1, -0.85, z1), (x1, 0.85, z1), (x0, 0.85, z0))
    p.box("ashlar", (math.cos(am) * 3.92, -0.88, 3.60 + math.sin(am) * 2.92),
          (0.68, 0.30, 0.82), rot=(0, am - math.pi / 2, 0))

p.box("rock_dark", (0.0, 20.40, -0.49), (7.20, 39.20, 1.02))
p.box("rock_dark", (-3.55, 20.40, 3.10), (0.14, 39.20, 6.20))
p.box("rock_dark", (3.55, 20.40, 3.10), (0.14, 39.20, 6.20))
p.box("rock_dark", (0.0, 20.40, 6.15), (7.20, 39.20, 0.14))
p.box("iron", (0.0, 40.00, 3.10), (7.20, 0.24, 6.20))
p.finish(1600)
