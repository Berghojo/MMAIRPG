"""Atoxic-Pilztrog: riveted octagonal cast-iron trough with brass pipes and bioluminescent mushroom cluster."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("planter_atoxic")
p.cyl("rock_dark", (0, 0, -0.06), 0.86, 0.82, 0.16, segs=8, smooth=False)
p.lathe("iron", (0, 0, 0.10), [
    (0.78, 0.0), (0.86, 0.48), (0.93, 0.56), (0.93, 0.64),
    (0.78, 0.64), (0.74, 0.48), (0.0, 0.48),
], segs=8, smooth=False)
p.cyl("brass", (0, 0, 0.62), 0.94, 0.94, 0.08, segs=8, smooth=False)
for k in range(8):
    a = k * math.pi / 4.0 + math.pi / 8.0
    ca, sa = math.cos(a), math.sin(a)
    p.beam("iron_rust", (ca * 0.80, sa * 0.80, 0.12), (ca * 0.90, sa * 0.90, 0.62), 0.075, 0.075)
    if k % 2 == 0:
        p.cyl("brass", (ca * 0.87, sa * 0.87, 0.36), 0.04, 0.04, 0.05, segs=6, rot=(0, math.pi / 2, a))
p.cyl("dirt", (0, 0, 0.58), 0.76, 0.76, 0.05, segs=8)
p.foliage_tuft((0.0, 0.0, 0.60), 0.64, 0.24, mat="foliage_soot", segs=6)

shrooms = (
    (0.0, 0.0, 0.62, 0.68, 0.56, 0.36, 0.0, 0.0),
    (0.42, 0.22, 0.62, 0.50, 0.30, 0.22, 0.18, 0.4),
    (-0.40, 0.26, 0.62, 0.46, 0.28, 0.20, -0.20, 1.1),
    (0.08, -0.44, 0.62, 0.42, 0.26, 0.19, 0.16, -1.5),
    (-0.34, -0.30, 0.62, 0.34, 0.20, 0.15, -0.18, -0.8),
)
for sx, sy, sz, h, cap_r, cap_h, lean, turn in shrooms:
    tx = sx + math.sin(lean) * math.cos(turn) * h
    ty = sy + math.sin(lean) * math.sin(turn) * h
    tz = sz + math.cos(lean) * h
    p.beam("bark_soot", (sx, sy, sz), (tx, ty, tz), cap_r * 0.30, cap_r * 0.30)
    p.dome("fungus_cap", (tx, ty, tz - 0.03), cap_r, cap_h, segs=8, rings=3)
    p.dome("fungus_glow", (tx, ty, tz - 0.02), cap_r * 0.90, -cap_h * 0.34, segs=8, rings=2)
    p.dome("fungus_glow", (tx, ty, tz + cap_h * 0.68), cap_r * 0.38, cap_h * 0.28, segs=6, rings=2)

p.finish(1700)
