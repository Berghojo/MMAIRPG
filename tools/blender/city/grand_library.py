"""Rotunde des Wissens (Wissenschaftsbezirk): round library with a two-storey colonnade, glass oculus and book-scroll buttresses."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("grand_library")
p.cyl("ashlar_dark", (0, 0, -1.4), 14.0, 13.6, 2.0, segs=32)
p.cyl("ashlar_dark", (0, 0, 0.5), 12.9, 12.6, 0.5, segs=32)
p.cyl("ashlar", (0, 0, 0.9), 9.4, 9.4, 17.0, segs=32)
for level, (z, h, r) in enumerate(((1.0, 7.4, 11.8), (9.4, 6.4, 11.2))):
    for k in range(20):
        a = 2 * math.pi * (k + 0.5) / 20
        x, y = math.sin(a) * r, -math.cos(a) * r
        p.cyl("ashlar", (x, y, z), 0.46, 0.38, h, segs=8)
        p.box("brass", (x, y, z + h), (1.0, 1.0, 0.3), rot=(0, 0, a))
    for k in range(20):
        a = 2 * math.pi * k / 20
        if level == 0 and k == 0:
            continue
        p.window(math.sin(a) * 9.35, -math.cos(a) * 9.35, z + 1.0, 1.5, h - 2.0, a)
    p.lathe("ashlar_dark", (0, 0, z + h + 0.2), [(9.3, 0.0), (r + 0.9, 0.0), (r + 0.9, 0.7), (9.3, 0.9)], segs=40)
p.portal(0, -9.4, 0.9, 2.6, 4.2)
p.cyl("ashlar", (0, 0, 17.4), 8.6, 8.4, 3.0, segs=32)
p.dome("copper", (0, 0, 20.4), 8.8, 6.8, segs=32, rings=7, ribs=16)
p.cyl("brass", (0, 0, 26.4), 3.2, 3.0, 0.8, segs=16)
p.cyl("sapphire_glow", (0, 0, 27.0), 2.6, 2.4, 3.4, segs=12)
p.cone("copper", (0, 0, 30.4), 3.2, 4.2, segs=12)
p.torus_ring("brass", (0, 0, 36.4), 1.5, 0.14, segs=20, tube_segs=5, rot=(math.pi / 2, 0, 0))
p.torus_ring("brass", (0, 0, 36.4), 1.5, 0.14, segs=20, tube_segs=5, rot=(math.pi / 2, 0, math.pi / 2))
p.cyl("brass", (0, 0, 34.0), 0.14, 0.06, 5.0, segs=6)
for k in range(8):
    a = 2 * math.pi * (k + 0.5) / 8
    x, y = math.sin(a) * 12.9, -math.cos(a) * 12.9
    p.box("ashlar_dark", (x, y, 1.6), (1.7, 1.7, 2.4), rot=(0, 0, a), bevel=0.08)
    p.box("fabric_blue" if k % 2 else "fabric_red", (x, y, 3.2), (1.5, 1.1, 0.35), rot=(0, 0, a))
    p.box("fabric_cream", (x, y, 3.5), (1.3, 1.0, 0.25), rot=(0, 0, a + 0.3))
p.finish(12000)
