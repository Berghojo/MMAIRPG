"""Stadtbanner: ceremonial street standard with stone collar, brass spearhead, crossbar and draped crimson cloth."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("banner")
p.cyl("ashlar_dark", (0.0, 0.0, -0.16), 0.22, 0.18, 0.42, segs=8, smooth=False)
p.cyl("brass", (0.0, 0.0, 0.26), 0.15, 0.11, 0.16, segs=8)
p.cyl("iron", (0.0, 0.0, 0.40), 0.08, 0.055, 6.80, segs=8)
for z in (1.6, 3.6, 5.6, 6.85):
    p.cyl("brass", (0.0, 0.0, z), 0.095, 0.095, 0.10, segs=8)
p.cone("brass", (0.0, 0.0, 7.20), 0.11, 0.46, segs=8)

p.beam("brass", (-0.10, 0.0, 6.90), (1.48, 0.0, 6.90), 0.075, 0.075)
p.dome("brass", (1.48, 0.0, 6.90), 0.08, 0.08, segs=8, rings=3)
p.dome("brass", (1.48, 0.0, 6.90), 0.08, -0.08, segs=8, rings=3)
p.beam("iron", (0.0, 0.0, 6.20), (0.62, 0.0, 6.90), 0.045, 0.045)
for x in (0.20, 0.56, 0.92, 1.28):
    p.torus_ring("brass", (x, 0.0, 6.86), 0.055, 0.016, segs=10, tube_segs=4, rot=(0, math.pi / 2, 0))

COLS = 6
ROWS = 7
X0, X1 = 0.14, 1.38
Z_TOP = 6.82
Z_HEM = 3.45
Z_TIP = 2.68


def cloth_pt(i, j):
    u = i / COLS
    v = j / ROWS
    x = X0 + (X1 - X0) * u
    z_bot = Z_HEM - (Z_HEM - Z_TIP) * (1.0 - abs(2.0 * u - 1.0))
    z = Z_TOP - (Z_TOP - z_bot) * v
    wave = (0.065 * math.sin(v * math.pi * 1.4 + u * 2.2) + 0.025 * math.sin(u * math.pi * 3.0)) * (v ** 0.8)
    return (x, wave, z)


for i in range(COLS):
    for j in range(ROWS):
        q00 = cloth_pt(i, j)
        q10 = cloth_pt(i + 1, j)
        q11 = cloth_pt(i + 1, j + 1)
        q01 = cloth_pt(i, j + 1)
        p.quad_sheet("fabric_red", q00, q10, q11, q01)

for j in range(ROWS - 2):
    u0, u1 = 0.42, 0.58
    v0, v1 = (j + 0.6) / ROWS, (j + 1.6) / ROWS
    for sgn in (-1, 1):
        pts = []
        for u, v in ((u0, v0), (u1, v0), (u1, v1), (u0, v1)):
            x = X0 + (X1 - X0) * u
            z_bot = Z_HEM - (Z_HEM - Z_TIP) * (1.0 - abs(2.0 * u - 1.0))
            z = Z_TOP - (Z_TOP - z_bot) * v
            wave = (0.065 * math.sin(v * math.pi * 1.4 + u * 2.2) + 0.025 * math.sin(u * math.pi * 3.0)) * (v ** 0.8)
            pts.append((x, wave + sgn * 0.015, z))
        p.quad_sheet("brass", *(pts if sgn > 0 else pts[::-1]))

p.finish(1200)
