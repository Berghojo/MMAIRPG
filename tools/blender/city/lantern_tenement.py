"""Laternenhaus (Die Tiefe): crooked stack of overhanging shacks around a brick core, balconies, washing lines and red neon signs."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("lantern_tenement")
p.box("ashlar_dark", (0, 0, -0.6), (17.0, 15.0, 2.0))
FLOORS = (
    (0.0, 0.0, 13.0, 11.0, "brick_soot"), (0.8, -0.5, 13.8, 11.4, "planks_dark"), (-0.9, 0.4, 13.2, 12.0, "plaster_grey"),
    (0.6, 0.6, 14.2, 11.2, "planks"), (-0.5, -0.7, 12.6, 11.8, "planks_dark"), (0.9, 0.2, 11.4, 10.2, "brick"),
    (-0.6, 0.5, 11.8, 9.0, "planks_dark"), (0.4, -0.2, 9.0, 8.0, "plaster_ochre"),
)
z = 0.4
for f, (x, y, w, d, wall) in enumerate(FLOORS):
    fh = 4.4 if f == 0 else 3.5
    if f == 0:
        p.hollow_room(wall, "planks_dark", "timber", (x, y, z), (w, d, fh), wall_t=0.65,
                      portals=("S", "N"), portal_w=3.2, portal_h=3.6, frame_mat="timber", ramp_len=2.0, ramp_drop=1.4)
        p.box("planks_dark", (-4.4, 0.2, z + 0.55), (1.2, 6.2, 1.1))
        p.box("planks", (-4.4, 0.2, z + 1.12), (1.4, 6.4, 0.10))
        for sy in (-2.0, 2.0):
            p.box("timber", (3.4, sy, z + 0.42), (2.0, 1.1, 0.84))
            p.hanging_lantern((3.4, sy, z + 3.2), scale=0.65)
        p.hanging_lantern((-2.2, 0.0, z + 3.2), scale=0.75)
        p.box("timber", (x, y, z + fh + 0.05), (w + 0.7, d + 0.7, 0.3))
    else:
        p.box(wall, (x, y, z + 1.75), (w, d, 3.5))
        p.box("timber", (x, y, z + 3.55), (w + 0.7, d + 0.7, 0.3))
    for sx in (-1, 1):
        for sy in (-1, 1):
            p.box("timber", (x + sx * w / 2, y + sy * d / 2, z + fh * 0.5), (0.4, 0.4, fh))
    for k in range(4):
        wx = x + (k - 1.5) * w * 0.24
        if f == 0 and abs(wx - x) < 2.2:
            continue
        if (k + f) % 4:
            p.box("amber_window", (wx, y - d / 2 - 0.03, z + 1.9), (1.2, 0.12, 1.5))
            p.box("timber", (wx, y - d / 2 - 0.1, z + 1.05), (1.6, 0.3, 0.16))
        if (k + f) % 3:
            p.box("amber_window", (wx, y + d / 2 + 0.03, z + 1.9), (1.2, 0.12, 1.5))
    for k in range(3):
        wy = y + (k - 1) * d * 0.3
        for sx in (-1, 1):
            if (k + f + sx) % 3:
                p.box("amber_window", (x + sx * (w / 2 + 0.03), wy, z + 1.9), (0.12, 1.1, 1.5))
    if f % 2 == 1:
        side = -1 if f % 4 == 1 else 1
        bx = x + side * w * 0.2
        p.box("planks", (bx, y - d / 2 - 0.9, z + 0.1), (6.0, 1.9, 0.2))
        for k in range(5):
            p.box("iron", (bx + (k - 2) * 1.45, y - d / 2 - 1.8, z + 0.65), (0.1, 0.1, 1.1))
        p.beam("timber", (bx - 3.0, y - d / 2 - 1.8, z + 1.2), (bx + 3.0, y - d / 2 - 1.8, z + 1.2), 0.14, 0.14)
        p.quad_block("iron_rust", [(bx - 3.2, y - d / 2 - 2.2, z + 2.9), (bx + 3.2, y - d / 2 - 2.2, z + 2.9),
                                   (bx + 3.2, y - d / 2, z + 3.4), (bx - 3.2, y - d / 2, z + 3.4)], 0.1)
        for k, cloth in enumerate(("fabric_red", "fabric_cream", "fabric_blue", "fabric_green")):
            cx = bx + (k - 1.5) * 1.4
            p.quad_sheet(cloth, (cx - 0.5, y - d / 2 - 1.9, z + 2.5), (cx + 0.5, y - d / 2 - 1.9, z + 2.5),
                         (cx + 0.5, y - d / 2 - 1.95, z + 1.35), (cx - 0.5, y - d / 2 - 1.95, z + 1.35))
    z += fh + 0.2
for x, h0, h1, mat in ((-5.4, 6.0, 14.5, "neon_red"), (5.6, 12.0, 21.0, "neon_red"), (-3.8, 19.0, 25.0, "neon_teal")):
    p.box("iron", (x, -7.5, (h0 + h1) / 2), (1.9, 0.5, h1 - h0 + 0.5))
    for k in range(int((h1 - h0) / 1.7)):
        h = h1 - 0.9 - k * 1.7
        p.box(mat, (x, -7.8, h), (1.2, 0.14, 0.2))
        p.box(mat, (x + (0.35 if k % 2 else -0.35), -7.8, h - 0.4), (0.2, 0.14, 0.9))
        p.box(mat, (x, -7.8, h - 0.75), (0.9, 0.14, 0.18))
    p.beam("iron", (x, -7.4, h1), (x, -5.0, h1), 0.2, 0.2)
p.gable("roof_tile", (0.4, -0.2, z), (9.0, 8.0), 3.4, along="X", ends="planks_dark")
p.chimney((3.6, 2.2, z - 1.0), 0.6, 6.5)
p.cyl("planks_dark", (-5.0, 3.0, 26.6), 1.4, 1.4, 2.4, segs=10)
p.cone("copper", (-5.0, 3.0, 29.0), 1.7, 1.2, segs=10)
p.portal(0, -5.5, 0.4, 3.2, 3.6, frame="timber", open_door=True)
p.pipe("iron_rust", [(7.4, 3.5, 0.4), (7.4, 3.5, 17.0), (5.4, 3.5, 17.0)], 0.35)
p.finish(6500)
