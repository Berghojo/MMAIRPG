"""Barockpflanzkuebel: carved ashlar stone Baroque street planter with fluted pilasters, brass medallions and blooms."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("planter_baroque")
p.box("ashlar_dark", (0.0, 0.0, 0.07), (1.64, 1.48, 0.14))
p.box("ashlar", (0.0, 0.0, 0.17), (1.52, 1.36, 0.08))
p.box("ashlar", (0.0, 0.0, 0.46), (1.42, 1.26, 0.52))
for sx in (-0.69, 0.69):
    for sy in (-0.61, 0.61):
        p.box("ashlar", (sx, sy, 0.46), (0.16, 0.16, 0.56))
        p.box("brass", (sx, sy, 0.75), (0.12, 0.12, 0.04))
for sy in (-0.64, 0.64):
    p.box("ashlar_dark", (0.0, sy, 0.46), (0.94, 0.04, 0.34))
    p.cyl("brass", (0.0, sy + (0.025 if sy > 0 else -0.025), 0.46), 0.12, 0.12, 0.03, segs=10, rot=(math.pi / 2, 0, 0))
for sx in (-0.72, 0.72):
    p.box("ashlar_dark", (sx, 0.0, 0.46), (0.04, 0.80, 0.34))
    p.cyl("brass", (sx + (0.025 if sx > 0 else -0.025), 0.0, 0.46), 0.12, 0.12, 0.03, segs=10, rot=(0, math.pi / 2, 0))
p.box("ashlar", (0.0, 0.0, 0.76), (1.62, 1.46, 0.10))
p.box("dirt", (0.0, 0.0, 0.79), (1.36, 1.20, 0.06))

p.dome("foliage", (0.0, 0.0, 0.82), 0.54, 0.80, segs=8, rings=3)
for k in range(6):
    a = k * math.pi / 3.0 + 0.25
    cx, cy = math.cos(a) * 0.44, math.sin(a) * 0.38
    p.dome("foliage", (cx, cy, 0.82), 0.32, 0.42, segs=6, rings=2)
    p.dome("foliage_blossom", (cx * 1.04, cy * 1.04, 1.18), 0.18, 0.17, segs=5, rings=2)
p.dome("foliage_blossom", (0.0, 0.0, 1.54), 0.22, 0.19, segs=6, rings=2)
p.finish(1200)
