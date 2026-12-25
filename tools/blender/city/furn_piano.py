"""Klavier: upright parlor piano in dark wood with ivory and ebony keys, brass pedals, sheet music and candlesticks."""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("furn_piano")
p.box("planks_dark", (0.0, 0.14, 0.64), (1.48, 0.36, 1.28))
p.box("planks_dark", (0.0, 0.14, 1.30), (1.54, 0.42, 0.06))
p.box("planks_dark", (0.0, -0.06, 0.36), (1.42, 0.14, 0.72))
for sx in (-0.64, 0.64):
    p.box("planks_dark", (sx, -0.18, 0.36), (0.10, 0.12, 0.72))
p.box("planks_dark", (0.0, -0.12, 0.72), (1.48, 0.28, 0.08))
p.box("plaster_cream", (0.0, -0.14, 0.775), (1.32, 0.18, 0.035))
for k in range(-6, 7):
    if k % 7 not in (0, 3):
        p.box("planks_dark", (k * 0.092, -0.10, 0.80), (0.045, 0.11, 0.024))
p.box("plaster_cream", (0.0, -0.05, 1.00), (0.56, 0.02, 0.30), rot=(-0.22, 0, 0))
p.box("brass", (0.0, -0.06, 0.85), (0.64, 0.04, 0.03))
for sx in (-0.54, 0.54):
    p.cyl("brass", (sx, -0.08, 1.04), 0.045, 0.035, 0.09, segs=6)
    p.cyl("plaster_cream", (sx, -0.08, 1.13), 0.022, 0.022, 0.12, segs=6)
    p.dome("lamp_glow", (sx, -0.08, 1.25), 0.025, 0.045, segs=6, rings=2)
for sx in (-0.12, 0.0, 0.12):
    p.box("brass", (sx, -0.14, 0.05), (0.045, 0.12, 0.03))
p.finish(550, glb_rel="furniture/piano.glb")
