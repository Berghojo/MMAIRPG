"""Kohlenhaufen mit Schubkarre: coal banked against a plank bay, a riveted barrow, the shovel left standing in the heap."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from dressing_kit import Dressed  # noqa: E402

p = Dressed("coal_heap_barrow")

for x, z0, h in ((-1.24, 0.0, 1.05), (0.20, 0.0, 1.10)):
    p.box("iron_rust", (x, 0.88, z0 + h / 2), (0.10, 0.10, h))
p.box("iron_rust", (-1.24, -0.20, 0.40), (0.10, 0.10, 0.80))
for k, mat in enumerate(("planks_dark", "planks_dark", "timber", "planks_dark")):
    p.box(mat, (-0.52, 0.81, 0.13 + k * 0.255), (1.52 - 0.04 * (k % 2), 0.07, 0.235), rot=(0, 0.01 * (k - 1), 0))
for k in range(3):
    p.box("planks_dark", (-1.18, 0.34, 0.12 + k * 0.24), (0.07, 1.02, 0.22), rot=(0.012 * k, 0, 0))
p.box("iron_rust", (-0.52, 0.765, 0.98), (0.5, 0.02, 0.09))

p.turned("bark_soot", (-0.42, 0.22, 0.0), ((0.74, 0.0), (0.64, 0.16), (0.44, 0.34), (0.22, 0.48), (0.08, 0.54)), segs=12, squash=0.8, smooth=False)


def heap(cx, cy, rings):
    for i, (radius, count, z, size) in enumerate(rings):
        for k in range(count):
            a = 2 * math.pi * k / count + i * 0.7
            r = radius * (1.0 + 0.10 * ((k * 7 + i) % 3 - 1))
            x = max(-1.08, cx + math.cos(a) * r)
            y = min(0.70, cy + math.sin(a) * r * 0.8)
            s = size * (0.8 + 0.18 * ((k * 5 + i) % 4))
            p.lump("bark_soot", (x, y, z + s * 0.28), (s, s * 0.82, s * 0.7), turn=(k * 0.9, i + k * 0.4, a), detail=1 + (k % 4 == 0))


heap(-0.42, 0.22, ((0.82, 24, 0.0, 0.15), (0.64, 19, 0.11, 0.17), (0.47, 15, 0.26, 0.17), (0.30, 10, 0.38, 0.18), (0.13, 6, 0.48, 0.18)))
p.lump("bark_soot", (-0.42, 0.24, 0.66), (0.22, 0.2, 0.17), turn=(0.4, 0.2, 1.0))
for x, y, s in ((-1.0, -0.62, 0.12), (-0.78, -0.86, 0.09), (0.08, -0.66, 0.10), (-0.32, -0.70, 0.13), (0.30, -0.20, 0.08),
                (-0.55, -0.92, 0.07), (0.02, -0.92, 0.075)):
    p.lump("bark_soot", (x, y, s * 0.3), (s, s * 0.85, s * 0.68), turn=(s * 30, x, y))

p.tube("timber", [(-0.30, -0.06, 0.52), (-0.20, -0.40, 0.92), (-0.12, -0.62, 1.22)], 0.028, sides=8)
p.loop_rope("timber", (-0.10, -0.68, 1.29), 0.085, 0.022, tilt=(math.radians(52), 0, 0.3), squash=0.85, segs=12, sides=6)
p.solid("iron", [(-0.46, 0.08, 0.36), (-0.20, 0.10, 0.38), (-0.20, -0.08, 0.53), (-0.42, -0.10, 0.52)],
        [(-0.47, 0.10, 0.39), (-0.19, 0.12, 0.41), (-0.20, -0.06, 0.56), (-0.42, -0.08, 0.55)])
p.tube("iron", [(-0.31, -0.02, 0.50), (-0.27, -0.16, 0.66)], 0.04, sides=8, taper=0.75)

BX = 0.82
low = [(BX - 0.25, -0.34, 0.34), (BX + 0.25, -0.34, 0.34), (BX + 0.25, 0.30, 0.34), (BX - 0.25, 0.30, 0.34)]
high = [(BX - 0.42, -0.60, 0.72), (BX + 0.42, -0.60, 0.72), (BX + 0.40, 0.46, 0.72), (BX - 0.40, 0.46, 0.72)]
p.solid("iron_rust", low, [(BX - 0.25, -0.34, 0.375), (BX + 0.25, -0.34, 0.375), (BX + 0.25, 0.30, 0.375), (BX - 0.25, 0.30, 0.375)])
for k in range(4):
    a, b = low[k], low[(k + 1) % 4]
    c, d = high[(k + 1) % 4], high[k]

    def inward(q):
        return (q[0] + (BX - q[0]) * 0.09, q[1] + (-0.02 - q[1]) * 0.07, q[2])

    p.solid("iron_rust", [a, b, c, d], [inward(a), inward(b), inward(c), inward(d)])
    p.tube("iron", [d, c], 0.024, sides=8)
    p.lump("iron", d, (0.07, 0.07, 0.07))
    for j in range(1, 5):
        u = j / 5
        q = [d[i] + (c[i] - d[i]) * u for i in range(3)]
        out = 1.0 if k in (1, 2) else -1.0
        p.lump("iron", (q[0] + (out * 0.008 if k in (1, 3) else 0.0), q[1] + (out * 0.008 if k in (0, 2) else 0.0), q[2] - 0.055), (0.028, 0.028, 0.028))
for k, (dx, dy, s) in enumerate(((-0.2, -0.3, 0.2), (0.05, -0.34, 0.17), (0.22, -0.18, 0.21), (-0.08, -0.08, 0.23), (0.14, 0.08, 0.19),
                                 (-0.22, 0.10, 0.18), (0.0, 0.25, 0.21), (0.22, 0.28, 0.16), (-0.18, 0.28, 0.15), (-0.02, -0.18, 0.2),
                                 (0.10, -0.06, 0.17), (-0.26, -0.12, 0.15))):
    p.lump("bark_soot", (BX + dx, dy, 0.66 + 0.09 * (k in (3, 9, 10)) + s * 0.1), (s, s * 0.9, s * 0.75), turn=(k, k * 0.5, k * 1.3))

p.loop_rope("iron", (BX, -0.72, 0.228), 0.19, 0.036, tilt=(0, math.pi / 2, 0), segs=20, sides=8)
p.loop_rope("iron_rust", (BX, -0.72, 0.228), 0.155, 0.02, tilt=(0, math.pi / 2, 0), segs=20, sides=6)
for k in range(8):
    a = k * math.pi / 4
    p.beam("timber", (BX, -0.72, 0.228), (BX, -0.72 + math.cos(a) * 0.16, 0.23 + math.sin(a) * 0.16), 0.028, 0.028)
p.cyl("iron", (BX - 0.14, -0.72, 0.228), 0.028, 0.028, 0.28, segs=8, rot=(0, math.pi / 2, 0))
p.cyl("iron", (BX - 0.06, -0.72, 0.228), 0.06, 0.06, 0.12, segs=10, rot=(0, math.pi / 2, 0))
for side in (-1, 1):
    x = BX + side * 0.16
    p.tube("timber", [(BX + side * 0.11, -0.72, 0.228), (x, -0.36, 0.34), (x + side * 0.08, 0.34, 0.38), (x + side * 0.14, 0.86, 0.55)],
           0.033, sides=8)
    p.tube("iron", [(x + side * 0.13, 0.78, 0.52), (x + side * 0.155, 0.96, 0.585)], 0.042, sides=8)
    p.tube("iron", [(x + side * 0.07, 0.22, 0.36), (x + side * 0.12, 0.30, 0.02)], 0.026, sides=6)
    p.box("iron", (x + side * 0.12, 0.30, 0.02), (0.1, 0.14, 0.04))
p.tube("iron", [(BX - 0.26, 0.27, 0.14), (BX + 0.26, 0.27, 0.14)], 0.016, sides=6)
for k in range(26):
    a = k * 2.39996
    r = 0.10 + 0.03 * k
    s = 0.05 + 0.012 * (k % 4)
    p.lump("bark_soot", (max(-1.08, -0.42 + math.cos(a) * r), min(0.66, 0.12 + math.sin(a) * r * 0.8), max(0.02, 0.60 - r * 0.72) + s * 0.3),
           (s, s * 0.9, s * 0.7), turn=(k, k * 0.7, a))
p.turned("iron_rust", (0.24, 0.52, 0.0), ((0.13, 0.0), (0.18, 0.30), (0.19, 0.32)), segs=14)
for z, r in ((0.05, 0.145), (0.24, 0.175)):
    p.loop_rope("iron", (0.24, 0.52, z), r, 0.011, segs=18)
p.loop_rope("iron", (0.24, 0.52, 0.34), 0.19, 0.01, tilt=(0.5, 0, 0.3), squash=0.95, segs=18, sides=4)
for k, (dx, dy) in enumerate(((0, 0), (0.08, 0.04), (-0.07, 0.05), (0.02, -0.08), (-0.05, -0.05), (0.07, -0.05))):
    p.lump("bark_soot", (0.24 + dx, 0.52 + dy, 0.31 + 0.04 * (k == 0)), (0.11, 0.1, 0.085), turn=(k, k, k))
for x in (-1.24, 0.20):
    for z in (0.16, 0.42, 0.68, 0.92):
        p.lump("iron", (x, 0.825, z), (0.04, 0.04, 0.04), detail=2)
p.finish()
