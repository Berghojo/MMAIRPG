"""Industriekran: riveted lattice iron jib crane with operator cab, counterweight block, hoist sheaves and cargo."""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("crane")
p.box("ashlar_dark", (0, 0, 0.45), (2.20, 2.20, 1.10))
p.cyl("iron", (0, 0, 1.00), 0.96, 0.88, 0.32, segs=12)
p.cyl("brass", (0, 0, 1.30), 0.82, 0.82, 0.12, segs=12)

for sx in (-0.54, 0.54):
    for sy in (-0.54, 0.54):
        p.beam("iron", (sx, sy, 1.36), (sx * 0.72, sy * 0.72, 13.8), 0.14, 0.14)
for k in range(6):
    z0 = 1.4 + k * 2.05
    z1 = z0 + 2.05
    f0 = 1.0 - 0.28 * (k / 6.0)
    f1 = 1.0 - 0.28 * ((k + 1) / 6.0)
    for sx in (-1, 1):
        p.beam("iron", (sx * 0.54 * f0, -0.54 * f0, z0), (sx * 0.54 * f1, 0.54 * f1, z1), 0.08, 0.08)
        p.beam("iron", (sx * 0.54 * f0, 0.54 * f0, z0), (sx * 0.54 * f1, -0.54 * f1, z1), 0.08, 0.08)
    for sy in (-1, 1):
        p.beam("iron", (-0.54 * f0, sy * 0.54 * f0, z0), (0.54 * f1, sy * 0.54 * f1, z1), 0.08, 0.08)

p.box("iron_rust", (0.0, 0.10, 12.10), (1.72, 2.20, 1.85))
p.box("amber_window", (0.0, -1.01, 12.25), (1.28, 0.05, 0.92))
for sx in (-1, 1):
    p.box("amber_window", (sx * 0.87, -0.15, 12.25), (0.05, 1.05, 0.92))
p.box("copper", (0.0, 0.10, 13.08), (1.88, 2.38, 0.14))
p.cyl("iron", (0.48, 0.78, 13.14), 0.14, 0.11, 1.35, segs=8)

for sx in (-0.38, 0.38):
    p.beam("iron", (sx, 4.40, 13.70), (sx, -11.60, 14.00), 0.15, 0.15)
    p.beam("iron", (sx * 0.7, 4.20, 14.25), (sx * 0.7, -11.40, 14.55), 0.12, 0.12)
for k in range(8):
    y0 = 4.20 - k * 1.95
    y1 = y0 - 1.95
    p.beam("iron_rust", (-0.36, y0, 13.72), (0.36, y1, 13.76), 0.08, 0.08)
    for sx in (-0.36, 0.36):
        p.beam("iron", (sx, y0, 13.72), (sx * 0.7, y1, 14.42), 0.075, 0.075)

p.beam("iron", (0.0, 0.0, 15.80), (0.0, -11.20, 14.40), 0.10, 0.10)
p.beam("iron", (0.0, 0.0, 15.80), (0.0, 4.30, 13.90), 0.10, 0.10)
p.cyl("iron", (0.0, 0.0, 13.80), 0.24, 0.14, 2.10, segs=8)
p.cyl("brass", (0.0, 0.0, 15.85), 0.18, 0.18, 0.14, segs=8)

p.box("brick_soot", (0.0, 4.25, 12.60), (2.20, 1.55, 1.65))
p.box("iron", (0.0, 4.25, 13.48), (2.32, 1.68, 0.14))

p.cyl("brass", (0.0, -10.90, 13.65), 0.34, 0.34, 0.22, segs=12, rot=(0, 1.5708, 0))
for sx in (-0.14, 0.14):
    p.beam("iron", (sx, -10.90, 13.65), (sx, -10.90, 6.65), 0.05, 0.05)
p.box("iron", (0.0, -10.90, 6.55), (0.52, 0.42, 0.48))
for sx in (-0.70, 0.70):
    for sy in (-0.70, 0.70):
        p.beam("field", (0.0, -10.90, 6.32), (sx, -10.90 + sy, 5.95), 0.045, 0.045)
p.crate((0.0, -10.90, 5.36), (1.58, 1.58, 1.18), planks="planks", frame="timber")
p.finish(2200)
