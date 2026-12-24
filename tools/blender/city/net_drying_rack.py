"""Netztrockengestell (Hafenviertel): fishing nets, floats and lobster pots on salt-worn poles."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("net_drying_rack")
for x in (-3.0, 0.0, 3.0):
    p.beam("timber", (x, -0.9, -0.1), (x, 0.05, 3.2), 0.16, 0.16)
    p.beam("timber", (x, 0.9, -0.1), (x, -0.05, 3.2), 0.16, 0.16)
p.beam("timber", (-3.6, 0, 3.1), (3.6, 0, 3.1), 0.18, 0.18)
for x0, x1, mat in ((-2.9, -0.2, "fabric_cream"), (0.3, 2.8, "fabric_green")):
    n = 9
    for k in range(n):
        u = k / (n - 1)
        x = x0 + (x1 - x0) * u
        p.beam(mat, (x, 0.0, 3.0), (x + 0.1, -0.75, 0.75 + 0.5 * math.sin(u * math.pi * 3) ** 2), 0.035, 0.035)
    for k in range(6):
        v = (k + 1) / 7
        for i in range(4):
            u0, u1 = i / 4, (i + 1) / 4
            sag = 0.12 * math.sin(math.pi * v)
            p.beam(mat, (x0 + (x1 - x0) * u0, -0.75 * v, 3.0 - 2.1 * v - sag * (i % 2)),
                   (x0 + (x1 - x0) * u1, -0.75 * v, 3.0 - 2.1 * v - sag * ((i + 1) % 2)), 0.035, 0.035)
for x, z, mat in ((-3.3, 2.6, "neon_teal"), (0.05, 2.5, "copper"), (3.3, 2.7, "neon_teal")):
    p.dome(mat, (x, -0.2, z), 0.2, 0.2, segs=8, rings=3)
    p.dome(mat, (x, -0.2, z), 0.2, -0.2, segs=8, rings=3)
for x, y, z in ((-1.9, 1.3, 0.0), (-1.0, 1.4, 0.0), (-1.45, 1.35, 0.55)):
    p.box("planks_dark", (x, y, z + 0.06), (0.8, 0.6, 0.08))
    for k in range(3):
        p.arch("timber", (x + (k - 1) * 0.36, y, z + 0.08), 0.5, 0.42, 0.05, 0.05, segs=6, rot_z=math.pi / 2)
p.cyl("planks", (2.2, 1.3, -0.05), 0.36, 0.36, 0.95, segs=10)
p.finish(1900)
