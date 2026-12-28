"""Platzkandelaber: stepped stone foot, fluted iron column with brass rings, four scrolled arms with glass lanterns and a taller one on top."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

ARM_REACH, ARM_HEIGHT = 0.92, 3.55
LANTERN = ((0.105, 0.0), (0.175, 0.10), (0.195, 0.30), (0.150, 0.44), (0.0, 0.46))

p = Piece("square_candelabra")
p.cyl("ashlar_dark", (0, 0, -0.45), 0.86, 0.86, 0.60, segs=8, smooth=False)
p.cyl("ashlar", (0, 0, 0.15), 0.66, 0.62, 0.20, segs=8, smooth=False)
p.lathe("iron", (0, 0, 0.35), [(0.0, 0.0), (0.44, 0.0), (0.44, 0.10), (0.34, 0.18), (0.27, 0.42), (0.31, 0.62), (0.20, 0.82), (0.14, 0.98), (0.0, 0.98)], segs=16)
p.cyl("iron", (0, 0, 1.25), 0.115, 0.080, 2.95, segs=12)
for k in range(8):
    a = k * math.pi / 4.0
    p.beam("iron", (math.cos(a) * 0.112, math.sin(a) * 0.112, 1.42), (math.cos(a) * 0.086, math.sin(a) * 0.086, 3.05), 0.030, 0.030)
for z, r in ((0.98, 0.33), (1.34, 0.165), (3.10, 0.135), (3.42, 0.150), (4.14, 0.130)):
    p.torus_ring("brass", (0, 0, z), r, 0.030, segs=20, tube_segs=8)


def lantern(x, y, z, scale):
    p.lathe("brass", (x, y, z - 0.07 * scale), [(0.0, 0.0), (0.05 * scale, 0.0), (0.13 * scale, 0.06 * scale), (0.0, 0.07 * scale)], segs=12)
    p.lathe("lamp_glow", (x, y, z), [(r * scale, h * scale) for r, h in LANTERN], segs=12)
    for k in range(4):
        a = k * math.pi / 2.0 + math.pi / 4.0
        ca, sa = math.cos(a), math.sin(a)
        for (r0, h0), (r1, h1) in zip(LANTERN[:3], LANTERN[1:4]):
            p.beam("iron", (x + ca * (r0 + 0.008) * scale, y + sa * (r0 + 0.008) * scale, z + h0 * scale),
                   (x + ca * (r1 + 0.008) * scale, y + sa * (r1 + 0.008) * scale, z + h1 * scale), 0.018, 0.018)
    p.lathe("iron", (x, y, z + 0.43 * scale), [(0.0, 0.0), (0.215 * scale, 0.0), (0.18 * scale, 0.05 * scale), (0.07 * scale, 0.16 * scale), (0.0, 0.16 * scale)], segs=12)
    p.lathe("brass", (x, y, z + 0.58 * scale), [(0.03 * scale, 0.0), (0.045 * scale, 0.05 * scale), (0.0, 0.16 * scale)], segs=8)


for k in range(4):
    a = k * math.pi / 2.0
    ca, sa = math.cos(a), math.sin(a)
    sweep = ((0.09, 3.16), (0.34, 3.06), (0.62, 3.12), (0.84, 3.30), (ARM_REACH, ARM_HEIGHT - 0.06))
    p.pipe("iron", [(ca * r, sa * r, z) for r, z in sweep], 0.032)
    scroll = [(ca * (0.42 + 0.13 * math.cos(t)), sa * (0.42 + 0.13 * math.cos(t)), 3.27 + 0.13 * math.sin(t)) for t in (-1.9, -1.0, 0.0, 1.0, 2.0, 3.0)]
    p.pipe("brass", scroll, 0.016)
    lantern(ca * ARM_REACH, sa * ARM_REACH, ARM_HEIGHT, 1.0)
lantern(0, 0, 4.26, 1.35)
p.finish()
