"""Hafenportalkran: tall steel portal gantry crane with lattice legs, machinery house, luffing jib and cargo sling."""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("harbor_gantry_crane")
for sx in (-1, 1):
    for sy in (-1, 1):
        bx, by = sx * 4.20, sy * 4.20
        tx, ty = sx * 1.95, sy * 1.95
        p.box("ashlar_dark", (bx, by, -0.35), (1.40, 1.40, 2.40))
        p.box("iron", (bx, by, 1.05), (1.10, 1.10, 0.45))
        p.beam("iron", (bx, by, 1.20), (tx, ty, 15.80), 0.46, 0.46)
    p.beam("iron", (sx * 3.15, -3.15, 8.20), (sx * 3.15, 3.15, 8.20), 0.34, 0.34)
    p.beam("iron", (sx * 3.60, -3.60, 5.00), (sx * 2.50, 2.50, 12.20), 0.22, 0.22)
    p.beam("iron", (sx * 3.60, 3.60, 5.00), (sx * 2.50, -2.50, 12.20), 0.22, 0.22)
for sy in (-1, 1):
    p.beam("iron", (-2.60, sy * 2.60, 12.00), (2.60, sy * 2.60, 12.00), 0.36, 0.36)
    p.beam("iron", (-2.05, sy * 2.05, 15.40), (2.05, sy * 2.05, 15.40), 0.42, 0.42)

p.box("iron", (0, 0, 15.95), (4.80, 4.80, 0.65))
p.cyl("brass", (0, 0, 16.25), 1.95, 1.95, 0.45, segs=14)

p.box("iron_rust", (0, 0.55, 18.70), (4.60, 5.60, 4.10))
p.box("copper", (0, 0.55, 20.88), (4.90, 5.90, 0.32))
p.box("amber_window", (0, -2.28, 18.85), (3.40, 0.08, 1.75))
for sx in (-1, 1):
    p.box("amber_window", (sx * 2.33, -0.35, 18.85), (0.08, 2.20, 1.75))
p.cyl("iron", (1.45, 2.10, 20.95), 0.32, 0.26, 2.60, segs=10)
p.box("brick_soot", (0, 3.80, 18.00), (3.90, 1.65, 2.20))

for sx in (-0.95, 0.95):
    p.beam("iron", (sx, 0.20, 20.90), (sx * 0.45, 0.20, 29.40), 0.30, 0.30)
p.beam("iron", (-0.65, 0.20, 25.00), (0.65, 0.20, 25.00), 0.22, 0.22)
p.cyl("brass", (0, 0.20, 29.40), 0.48, 0.48, 1.15, segs=10, rot=(0, 1.5708, 0))

for sx in (-0.75, 0.75):
    p.beam("iron", (sx, 8.60, 22.80), (sx, -13.90, 25.80), 0.28, 0.28)
    p.beam("iron", (sx * 0.68, 8.40, 23.90), (sx * 0.68, -13.60, 26.80), 0.22, 0.22)
for k in range(9):
    y0 = 8.20 - k * 2.40
    y1 = y0 - 2.40
    z0 = 22.85 + k * 0.33
    z1 = z0 + 0.33
    p.beam("iron_rust", (-0.70, y0, z0), (0.70, y1, z1), 0.14, 0.14)
    for sx in (-0.70, 0.70):
        p.beam("iron", (sx, y0, z0), (sx * 0.68, y1, z1 + 1.05), 0.13, 0.13)

for sx in (-0.42, 0.42):
    p.beam("iron", (sx, 0.20, 29.40), (sx, -13.40, 26.60), 0.12, 0.12)
    p.beam("iron", (sx, 0.20, 29.40), (sx, 8.30, 23.60), 0.12, 0.12)

p.cyl("brass", (0, -13.20, 25.30), 0.56, 0.56, 0.40, segs=12, rot=(0, 1.5708, 0))
for sx in (-0.22, 0.22):
    p.beam("iron", (sx, -13.20, 25.30), (sx, -13.20, 10.60), 0.08, 0.08)
p.box("iron", (0, -13.20, 10.35), (0.92, 0.72, 0.85))
for sx in (-1.35, 1.35):
    for sy in (-1.35, 1.35):
        p.beam("field", (0, -13.20, 9.95), (sx, -13.20 + sy, 9.20), 0.075, 0.075)
p.crate((0, -13.20, 7.95), (2.90, 2.90, 2.45), planks="planks", frame="timber")
p.finish(2600)
