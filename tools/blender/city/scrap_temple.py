"""Schrotttempel (Die Tiefe): shrine to the machine, tiered rust roofs on salvaged pipes around a giant cog and an ember bowl."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("scrap_temple")
p.steps("ashlar_dark", (0, 0, 1.2), (13.0, 11.0), 4)
p.box("ashlar_dark", (0, 0, -0.7), (16.0, 14.0, 1.6))
for k in range(4):
    for sy in (-1, 1):
        x = (k - 1.5) * 3.6
        p.cyl("iron_rust", (x, sy * 4.4, 1.2), 0.5, 0.5, 7.0, segs=10)
        for h in (1.5, 4.4, 7.6):
            p.cyl("brass", (x, sy * 4.4, h), 0.72, 0.72, 0.35, segs=10)
p.hollow_room("planks_dark", "iron", "timber", (0, 2.4, 1.2), (10.6, 4.6, 6.6), wall_t=0.55,
              portals=("S",), portal_w=3.4, portal_h=4.4, frame_mat="iron_rust", ramp_len=0.0, ramp_drop=0.0, floor_depth=0.4)
p.box("iron", (0, 3.6, 1.85), (2.8, 1.1, 1.3))
p.box("molten", (0, 3.6, 2.65), (1.8, 0.55, 0.35))
p.hanging_lantern((0, 2.2, 6.2), scale=0.8)
for level, (w, d, h) in enumerate(((16.0, 13.6, 8.4), (11.6, 9.8, 13.0), (7.4, 6.4, 17.2))):
    p.box("timber", (0, 0, h - 0.1), (w * 0.82, d * 0.82, 0.5))
    ring = [(-w / 2, -d / 2), (w / 2, -d / 2), (w / 2, d / 2), (-w / 2, d / 2)]
    inner = [(q[0] * 0.55, q[1] * 0.55) for q in ring]
    for k in range(4):
        n = (k + 1) % 4
        p.quad_block("iron_rust", [(*ring[k], h), (*ring[n], h), (*inner[n], h + 2.6), (*inner[k], h + 2.6)], 0.22)
        p.beam("brass", (*ring[k], h + 0.3), (ring[k][0] * 1.1, ring[k][1] * 1.1, h + 1.5), 0.3, 0.3)
        p.box("neon_red", (ring[k][0] * 0.96, ring[k][1] * 0.96, h - 0.9), (0.6, 0.6, 0.9))
    if level < 2:
        p.box("planks_dark", (0, 0, h + 3.2), (w * 0.52, d * 0.52, 2.4))
        for sx in (-1, 1):
            p.box("amber_window", (sx * w * 0.13, -d * 0.265, h + 3.2), (1.0, 0.14, 1.4))
p.cogwheel("brass", (0, -0.4, 5.2), 2.3, teeth=14, thick=0.6)
p.cyl("molten", (0, -0.2, 5.2), 0.8, 0.8, 0.8, segs=12, rot=(math.pi / 2, 0, 0))
p.lathe("iron", (-2.8, -3.6, 1.2), [(0.5, 0.0), (0.3, 0.5), (0.4, 1.0), (1.1, 1.6), (1.2, 2.0), (0.95, 1.9)], segs=14)
p.cyl("lava", (-2.8, -3.6, 2.95), 0.95, 0.95, 0.1, segs=14)
p.lathe("iron", (2.8, -3.6, 1.2), [(0.5, 0.0), (0.3, 0.5), (0.4, 1.0), (1.1, 1.6), (1.2, 2.0), (0.95, 1.9)], segs=14)
p.cyl("lava", (2.8, -3.6, 2.95), 0.95, 0.95, 0.1, segs=14)
p.cyl("brass", (0, 0, 19.6), 0.4, 0.06, 5.0, segs=8)
for k in range(3):
    p.torus_ring("brass", (0, 0, 20.4 + k * 1.1), 0.8 - k * 0.2, 0.1, segs=14, tube_segs=5)
p.finish(6000)
