"""Gewaechshaus: walkable Victorian domed glass conservatory with brass rib cage, central garden bed, indoor tree and cupola."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("glass_conservatory")
p.hollow_rotunda("ashlar", "flagstone", None, (0, 0, 0.35), 7.50, 6.75, 1.65, segs=16,
                 portal_angles=(-math.pi * 0.5, math.pi * 0.5), portal_half_ang=0.25, portal_h=1.65,
                 frame_mat="ashlar_dark", ramp_len=2.2, ramp_drop=1.6, floor_depth=1.85)
p.hollow_rotunda("glass_teal", None, None, (0, 0, 2.00), 7.22, 6.95, 8.35, segs=16,
                 portal_angles=(-math.pi * 0.5, math.pi * 0.5), portal_half_ang=0.25, portal_h=3.10,
                 frame_mat="brass", ramp_len=0.0, ramp_drop=0.0, floor_depth=0.0)
p.dome("glass_teal", (0, 0, 10.35), 7.15, 7.20, segs=16, rings=6, ribs=12, rib_mat="brass")
p.torus_ring("brass", (0, 0, 6.20), 7.30, 0.14, segs=24, tube_segs=5)
p.torus_ring("brass", (0, 0, 10.25), 7.38, 0.22, segs=24, tube_segs=5)

for k in range(12):
    a = 2.0 * math.pi * k / 12.0
    if abs(math.cos(a)) < 0.22:
        continue
    ca, sa = math.cos(a), math.sin(a)
    p.cyl("brass", (ca * 7.32, sa * 7.32, 1.95), 0.24, 0.22, 8.45, segs=8)
    p.box("ashlar_dark", (ca * 7.48, sa * 7.48, 0.95), (0.65, 0.65, 2.10), rot=(0, 0, a))

p.portal(0.0, -7.25, 0.35, 3.2, 4.6, yaw=0.0, frame="brass", open_door=True)
p.portal(0.0, 7.25, 0.35, 3.2, 4.6, yaw=math.pi, frame="brass", open_door=True)

p.cyl("ashlar", (0, 0, 0.35), 2.25, 2.15, 0.65, segs=14, smooth=False)
p.cyl("dirt", (0, 0, 0.92), 1.90, 1.90, 0.14, segs=14)
p.cyl("bark", (0, 0, 0.98), 0.56, 0.34, 7.0, segs=8)
p.foliage_tuft((0, 0, 8.0), 4.10, 3.40, mat="foliage", segs=8)
p.foliage_tuft((1.8, -1.2, 6.80), 2.40, 2.10, mat="foliage", segs=6)
p.foliage_tuft((-1.8, 1.4, 7.20), 2.30, 2.00, mat="foliage_blossom", segs=6)
for k in range(6):
    a = k * math.pi / 3.0
    p.foliage_tuft((math.cos(a) * 1.15, math.sin(a) * 1.15, 1.05), 0.72, 0.78, mat="foliage_blossom" if k % 2 else "foliage", segs=6)
for sx in (-4.8, 4.8):
    p.box("ashlar", (sx, 0.0, 0.72), (1.35, 4.40, 0.74))
    p.foliage_tuft((sx, -1.2, 1.12), 0.85, 0.85, mat="foliage", segs=6)
    p.foliage_tuft((sx, 1.2, 1.12), 0.85, 0.90, mat="foliage_blossom", segs=6)
p.dome("fungus_glow", (0, 0, 12.10), 1.35, 1.25, segs=10, rings=4)
for sx in (-3.2, 3.2):
    p.hanging_lantern((sx, 0.0, 5.4), scale=0.85)

p.cyl("brass", (0, 0, 17.40), 1.85, 1.85, 0.38, segs=12)
p.cyl("glass_lit", (0, 0, 17.75), 1.45, 1.45, 1.55, segs=12)
p.cone("copper", (0, 0, 19.25), 1.95, 2.10, segs=12, smooth=False)
p.cyl("brass", (0, 0, 21.25), 0.14, 0.03, 1.15, segs=6)
p.finish(5200)
