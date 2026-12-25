"""Trockendockbogen: heavy riveted iron drydock gantry arch with cross-braced piers, arch ribs and hanging lamps."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("drydock_arch")
for sx in (-1, 1):
    px = sx * 6.80
    p.box("ashlar_dark", (px, 0, 0.25), (3.10, 4.40, 3.50))
    for lx in (-0.95, 0.95):
        for ly in (-1.55, 1.55):
            p.beam("iron", (px + lx, ly, 1.90), (px + lx, ly, 21.00), 0.36, 0.36)
    for k in range(5):
        z0 = 2.0 + k * 3.70
        z1 = z0 + 3.70
        for ly in (-1.55, 1.55):
            p.beam("iron_rust", (px - 0.95, ly, z0), (px + 0.95, ly, z1), 0.16, 0.16)
            p.beam("iron_rust", (px + 0.95, ly, z0), (px - 0.95, ly, z1), 0.16, 0.16)
        for lx in (-0.95, 0.95):
            p.beam("iron", (px + lx, -1.55, z0), (px + lx, 1.55, z1), 0.18, 0.18)
            p.beam("iron", (px + lx, 1.55, z0), (px + lx, -1.55, z1), 0.18, 0.18)
    p.box("brass", (px, 0, 21.00), (3.10, 4.30, 0.65))

p.box("iron", (0, 0, 22.65), (16.40, 4.30, 2.65))
p.box("brass", (0, 0, 24.05), (16.60, 4.45, 0.32))
for sx in (-6.8, -3.4, 0.0, 3.4, 6.8):
    for sy in (-2.18, 2.18):
        p.box("iron_rust", (sx, sy, 22.65), (0.45, 0.14, 2.50))

for sy in (-1.45, 1.45):
    p.arch("iron", (0, sy, 14.80), 12.20, 6.20, 0.55, 0.65, segs=12)
    p.arch("brass", (0, sy, 14.40), 11.40, 5.80, 0.24, 0.24, segs=12)

for sx in (-3.60, 3.60):
    p.beam("iron", (sx, 0, 21.40), (sx, 0, 15.20), 0.14, 0.14)
    p.hanging_lantern((sx, 0, 14.30), scale=2.20)
p.finish(2600)
