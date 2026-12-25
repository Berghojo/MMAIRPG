"""Pilzgruppe: cluster of curved bioluminescent Atoxic mushrooms with ribbed caps and glowing gills on dark rock."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("fungus_cluster")
p.cyl("rock_dark", (0.0, 0.0, -0.08), 0.78, 0.62, 0.18, segs=7, smooth=False)
p.foliage_tuft((0.05, 0.05, 0.06), 0.56, 0.18, mat="foliage_soot", segs=6)

shrooms = (
    (0.0, 0.0, 0.10, 1.18, 0.60, 0.42, 0.08, 0.3),
    (0.54, -0.24, 0.04, 0.88, 0.44, 0.30, 0.24, -0.5),
    (-0.50, 0.22, 0.04, 0.80, 0.42, 0.28, -0.22, 0.9),
    (0.14, 0.48, 0.04, 0.62, 0.34, 0.24, 0.20, 1.4),
    (-0.34, -0.44, 0.04, 0.48, 0.26, 0.18, -0.22, -1.2),
)
for sx, sy, sz, h, cr, ch, lean, turn in shrooms:
    mx = sx + math.sin(lean) * math.cos(turn) * h * 0.45
    my = sy + math.sin(lean) * math.sin(turn) * h * 0.45
    mz = sz + h * 0.52
    tx = sx + math.sin(lean) * math.cos(turn) * h
    ty = sy + math.sin(lean) * math.sin(turn) * h
    tz = sz + math.cos(lean) * h
    p.beam("bark_soot", (sx, sy, sz), (mx, my, mz), cr * 0.30, cr * 0.30)
    p.beam("bark_soot", (mx, my, mz), (tx, ty, tz), cr * 0.22, cr * 0.22)
    p.dome("fungus_cap", (tx, ty, tz - 0.03), cr, ch, segs=8, rings=3)
    p.dome("fungus_glow", (tx, ty, tz - 0.02), cr * 0.90, -ch * 0.36, segs=8, rings=2)
    p.dome("fungus_glow", (tx, ty, tz + ch * 0.72), cr * 0.36, ch * 0.26, segs=6, rings=2)

p.finish(950)
