"""Bahnhofbahnsteig: Victorian railway station platform with iron arched trusses, skylight, lanterns, clock and benches."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("transit_station_platform")
length = 46.0
depth = 6.0
track_half = 95.0
track_y = 2.6
rail_top = -0.95
front_y = 1.13
back_y = front_y - depth

p.box("flagstone", (0.0, (front_y + back_y) * 0.5, -0.625), (length, depth, 1.25))
p.box("ashlar", (0.0, front_y + 0.01, -0.65), (length, 0.16, 1.20))
p.box("brass", (0.0, front_y - 0.175, -0.015), (length, 0.35, 0.07))

p.box("ballast", (0.0, track_y, rail_top - 0.525), (track_half * 2.0, 3.2, 0.45))
x = -track_half + 0.5
while x < track_half:
    p.box("planks_dark", (x, track_y, rail_top - 0.24), (0.24, 2.48, 0.16))
    x += 1.65
for dy in (-0.72, 0.72):
    p.box("rail", (0.0, track_y + dy, rail_top - 0.08), (track_half * 2.0, 0.08, 0.16))

col_xs = [-21.0 + k * 7.0 for k in range(7)]
col_ys = (front_y - 1.4, back_y + 0.8)
for cx in col_xs:
    for cy in col_ys:
        p.cyl("ashlar", (cx, cy, 0.0), 0.24, 0.20, 0.55, segs=8, smooth=False)
        p.cyl("iron", (cx, cy, 0.55), 0.14, 0.12, 3.95, segs=8)
        p.cyl("brass", (cx, cy, 0.54), 0.19, 0.19, 0.08, segs=8)
        p.cyl("brass", (cx, cy, 4.38), 0.21, 0.23, 0.22, segs=8)
        for sx in (-1, 1):
            if abs(cx + sx * 1.1) <= length * 0.5:
                p.beam("iron", (cx, cy, 3.55), (cx + sx * 1.15, cy, 4.55), 0.08, 0.08)
    p.arch("iron", (cx, (col_ys[0] + col_ys[1]) * 0.5, 4.52), col_ys[0] - col_ys[1], 0.95, 0.12, 0.12, segs=6, rot_z=math.pi / 2)
    p.beam("iron", (cx, col_ys[1] - 0.7, 4.62), (cx, col_ys[0] + 1.4, 4.62), 0.12, 0.14)
    p.beam("iron", (cx, (col_ys[0] + col_ys[1]) * 0.5, 4.62), (cx, (col_ys[0] + col_ys[1]) * 0.5, 5.75), 0.10, 0.10)

for cy in col_ys:
    p.box("iron", (0.0, cy, 4.62), (length, 0.16, 0.20))

y_front_eave = front_y + 0.60
y_back_eave = back_y - 0.20
y_mid = (y_front_eave + y_back_eave) * 0.5
p.quad_block("slate", [(-length / 2, y_front_eave, 4.70), (length / 2, y_front_eave, 4.70),
                       (length / 2, y_mid, 5.88), (-length / 2, y_mid, 5.88)], 0.08)
p.quad_block("slate", [(-length / 2, y_mid, 5.88), (length / 2, y_mid, 5.88),
                       (length / 2, y_back_eave, 4.70), (-length / 2, y_back_eave, 4.70)], 0.08)
for ye in (y_front_eave, y_back_eave):
    p.box("iron", (0.0, ye, 4.62), (length, 0.08, 0.24))
    p.box("brass", (0.0, ye, 4.50), (length, 0.10, 0.05))

p.box("iron", (0.0, y_mid, 5.90), (38.0, 1.56, 0.18))
p.quad_block("glass_teal", [(-19.0, y_mid + 0.74, 5.96), (19.0, y_mid + 0.74, 5.96),
                            (19.0, y_mid, 6.26), (-19.0, y_mid, 6.26)], 0.05)
p.quad_block("glass_teal", [(-19.0, y_mid, 6.26), (19.0, y_mid, 6.26),
                            (19.0, y_mid - 0.74, 5.96), (-19.0, y_mid - 0.74, 5.96)], 0.05)
p.box("brass", (0.0, y_mid, 6.32), (38.4, 0.12, 0.10))

for lx in (-17.5, -10.5, -3.5, 3.5, 10.5, 17.5):
    p.cyl("iron", (lx, y_mid, 4.10), 0.03, 0.03, 1.55, segs=6)
    p.hanging_lantern((lx, y_mid, 3.82), scale=0.85, cap="brass")

p.cyl("iron", (0.0, col_ys[0], 3.95), 0.04, 0.04, 0.65, segs=6)
p.cyl("brass", (0.0, col_ys[0], 3.55), 0.48, 0.48, 0.22, segs=16, rot=(math.pi / 2, 0, 0))
p.cyl("plaster_cream", (0.0, col_ys[0] + 0.02, 3.55), 0.40, 0.40, 0.25, segs=16, rot=(math.pi / 2, 0, 0))

for sx in (-11.5, 11.5):
    for dx in (-1.2, 1.2):
        p.cyl("iron", (sx + dx, col_ys[0], 3.22), 0.035, 0.035, 1.35, segs=6)
    p.box("planks_dark", (sx, col_ys[0], 2.95), (3.20, 0.12, 0.60))
    p.box("brass", (sx, col_ys[0], 3.27), (3.28, 0.16, 0.06))
    p.box("brass", (sx, col_ys[0], 2.63), (3.28, 0.16, 0.06))

by = back_y + 1.05
for bx in (-17.0, -5.6, 5.6, 17.0):
    p.box("planks", (bx, by, 0.46), (2.20, 0.48, 0.07))
    p.box("planks", (bx, by - 0.22, 0.80), (2.20, 0.06, 0.34), rot=(0.14, 0, 0))
    for dx in (-0.96, 0.0, 0.96):
        p.box("iron", (bx + dx, by, 0.22), (0.08, 0.44, 0.44))
        p.box("iron", (bx + dx, by - 0.24, 0.68), (0.07, 0.07, 0.56))
    for dx in (-1.06, 1.06):
        p.box("brass", (bx + dx, by - 0.02, 0.62), (0.06, 0.46, 0.05))

p.finish(6800, glb_rel="../transit/station_platform.glb")
