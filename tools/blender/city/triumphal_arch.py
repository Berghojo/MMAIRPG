"""Triumphbogen: Imperial Baroque triumphal arch with paired Corinthian columns, coffered vault, banners and dome."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("triumphal_arch")
for sx in (-1, 1):
    px = sx * 5.20
    p.box("ashlar_dark", (px, 0, 0.35), (4.80, 5.20, 3.70))
    p.box("ashlar", (px, 0, 2.35), (4.45, 4.85, 0.55))
    p.box("ashlar", (px, 0, 7.95), (4.20, 4.60, 10.90))
    for cx in (-1.45, 1.45):
        for cy in (-2.38, 2.38):
            p.box("ashlar_dark", (px + cx, cy, 2.65), (0.95, 0.95, 0.75))
            p.cyl("ashlar", (px + cx, cy, 3.00), 0.38, 0.33, 9.60, segs=10)
            p.cyl("brass", (px + cx, cy, 12.50), 0.48, 0.54, 0.45, segs=10)
    for sy in (-2.42, 2.42):
        p.banner((px, sy, 11.80), 1.65, 5.60, rot_z=0.0 if sy < 0 else math.pi)
        p.box("ashlar_dark", (px, sy * 0.96, 5.20), (1.35, 0.16, 2.60))

p.box("ashlar", (0, 0, 14.30), (15.20, 4.85, 4.50))
p.box("ashlar_dark", (0, 0, 16.70), (16.00, 5.55, 0.65))
p.box("brass", (0, 0, 17.15), (16.10, 5.65, 0.30))
p.box("ashlar_dark", (0, 0, 18.55), (12.80, 4.10, 2.60))
p.box("brass", (0, 0, 19.95), (13.20, 4.45, 0.28))

for sy in (-2.35, 2.35):
    p.arch("ashlar_dark", (0, sy, 8.20), 6.50, 3.45, 0.75, 0.72, segs=12)
    p.arch("brass", (0, sy * 1.03, 8.20), 6.20, 3.25, 0.32, 0.28, segs=12)
    p.box("brass", (0, sy * 1.06, 11.65), (0.72, 0.42, 1.05))
    p.box("brass", (0, sy * 1.03, 14.65), (7.20, 0.16, 1.65))
    p.box("ashlar_dark", (0, sy * 1.05, 14.65), (6.60, 0.12, 1.20))

for k in range(11):
    a = math.pi * k / 10.0
    p.box("ashlar_dark", (-math.cos(a) * 3.12, 0.0, 8.20 + math.sin(a) * 3.12), (0.35, 4.65, 0.42), rot=(0, a, 0))

p.cyl("ashlar", (0, 0, 20.05), 3.05, 2.95, 1.05, segs=16)
p.dome("copper", (0, 0, 21.05), 2.95, 3.10, segs=16, rings=5, ribs=8, rib_mat="brass")
p.cyl("brass", (0, 0, 24.05), 0.24, 0.05, 2.40, segs=8)

for sx in (-4.80, 4.80):
    p.cyl("ashlar_dark", (sx, 0, 20.05), 0.88, 0.78, 0.55, segs=8, smooth=False)
    p.cyl("lamp_glow", (sx, 0, 20.60), 0.56, 0.56, 1.35, segs=8, smooth=False)
    p.cone("copper", (sx, 0, 21.95), 0.78, 0.72, segs=8, smooth=False)
    for k in range(4):
        a = k * math.pi / 2.0 + math.pi / 4.0
        p.beam("brass", (sx + math.cos(a) * 0.62, math.sin(a) * 0.62, 20.55),
               (sx + math.cos(a) * 0.62, math.sin(a) * 0.62, 21.98), 0.08, 0.08)

p.finish(2800)
