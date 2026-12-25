"""Gewaechshaus: Victorian domed glass conservatory with brass rib cage, stone drum, indoor tree and copper cupola."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("glass_conservatory")
p.cyl("ashlar_dark", (0, 0, -1.50), 7.60, 7.50, 2.20, segs=16, smooth=False)
p.cyl("ashlar", (0, 0, 0.70), 7.45, 7.35, 1.25, segs=16, smooth=False)
p.cyl("brass", (0, 0, 1.90), 7.75, 7.75, 0.42, segs=16)

p.cyl("glass_teal", (0, 0, 2.25), 7.15, 7.15, 8.10, segs=16)
p.dome("glass_teal", (0, 0, 10.35), 7.15, 7.20, segs=16, rings=6, ribs=12, rib_mat="brass")
p.cyl("brass", (0, 0, 6.20), 7.38, 7.38, 0.28, segs=16)
p.cyl("brass", (0, 0, 10.25), 7.52, 7.52, 0.44, segs=16)

for k in range(12):
    a = 2.0 * math.pi * k / 12.0
    ca, sa = math.cos(a), math.sin(a)
    p.cyl("brass", (ca * 7.32, sa * 7.32, 1.95), 0.24, 0.22, 8.45, segs=8)
    p.box("ashlar_dark", (ca * 7.48, sa * 7.48, 0.95), (0.65, 0.65, 2.10), rot=(0, 0, a))

p.portal(0.0, -7.25, 0.0, 2.8, 4.4, yaw=0.0, leaf="glass_lit", frame="brass")
p.box("ashlar_dark", (0.0, -7.50, 0.15), (4.60, 1.40, 0.55))

p.cyl("bark", (0, 0, 1.80), 0.62, 0.34, 6.20, segs=8)
p.foliage_tuft((0, 0, 8.10), 4.10, 3.40, mat="foliage", segs=8)
p.foliage_tuft((1.8, -1.2, 6.80), 2.40, 2.10, mat="foliage", segs=6)
p.foliage_tuft((-1.8, 1.4, 7.20), 2.30, 2.00, mat="foliage_blossom", segs=6)
p.dome("fungus_glow", (0, 0, 12.10), 1.35, 1.25, segs=10, rings=4)

p.cyl("brass", (0, 0, 17.40), 1.85, 1.85, 0.38, segs=12)
p.cyl("glass_lit", (0, 0, 17.75), 1.45, 1.45, 1.55, segs=12)
p.cone("copper", (0, 0, 19.25), 1.95, 2.10, segs=12, smooth=False)
p.cyl("brass", (0, 0, 21.25), 0.14, 0.03, 1.15, segs=6)
p.finish(2800)
