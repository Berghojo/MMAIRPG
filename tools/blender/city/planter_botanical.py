"""Botanikpflanzkuebel: ribbed copper urn with brass ring handles and a specimen label, broad leaves and luminous crystal buds."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from dressing_kit import Dressed  # noqa: E402

p = Dressed("planter_botanical")
p.cyl("ashlar_dark", (0, 0, -0.06), 0.74, 0.70, 0.18, segs=8, smooth=False)
p.lathe("copper", (0, 0, 0.12), [
    (0.62, 0.0), (0.68, 0.18), (0.78, 0.56), (0.85, 0.66),
    (0.86, 0.74), (0.72, 0.74), (0.68, 0.58), (0.0, 0.58),
], segs=8, smooth=False)
p.cyl("brass", (0, 0, 0.76), 0.87, 0.87, 0.09, segs=8, smooth=False)
for k in range(8):
    a = k * math.pi / 4.0 + math.pi / 8.0
    ca, sa = math.cos(a), math.sin(a)
    p.tube("brass", [(ca * 0.62, sa * 0.62, 0.13), (ca * 0.70, sa * 0.70, 0.32), (ca * 0.80, sa * 0.80, 0.68), (ca * 0.85, sa * 0.85, 0.80)], 0.028, sides=8)
    p.loop_rope("brass", (ca * 0.66, sa * 0.66, 0.15), 0.03, 0.012, tilt=(math.pi / 2, 0, a + math.pi / 2), segs=10)
    mid = a + math.pi / 8
    cm, sm = math.cos(mid), math.sin(mid)
    for u in (-0.2, 0.0, 0.2):
        p.lump("brass", (math.cos(mid + u) * 0.79, math.sin(mid + u) * 0.79, 0.72), (0.035, 0.035, 0.035))
    if k % 2 == 0:
        p.loop_rope("brass", (cm * 0.725, sm * 0.725, 0.47), 0.10, 0.018, tilt=(math.pi / 2 - 0.2, 0, mid + math.pi / 2), segs=20)
        p.lump("brass", (cm * 0.70, sm * 0.70, 0.565), (0.09, 0.09, 0.08), detail=2)
p.box("brass", (0.0, -0.722, 0.42), (0.30, 0.025, 0.17), rot=(-0.22, 0, 0))
for k, w in enumerate((0.22, 0.17, 0.20)):
    p.box("ashlar_dark", (0.0, -0.738 - 0.006 * (1 - k), 0.465 - k * 0.045), (w, 0.008, 0.014), rot=(-0.22, 0, 0))
p.loop_rope("brass", (0, 0, 0.13), 0.66, 0.022, segs=36)
p.cyl("dirt", (0, 0, 0.72), 0.70, 0.70, 0.06, segs=8)

p.leaf_ball("foliage", (0.0, 0.0, 0.99), (0.40, 0.40, 0.30), 110, 0.17, 0.10)
for k in range(5):
    a = 2.0 * math.pi * k / 5.0
    p.leaf_ball("foliage", (math.cos(a) * 0.45, math.sin(a) * 0.45, 0.92), (0.21, 0.21, 0.17), 40, 0.14, 0.09, start=k)
for k in range(13):
    a = k * 2.39996
    ca, sa = math.cos(a), math.sin(a)
    path = [(ca * 0.30, sa * 0.30, 0.86), (ca * 0.62, sa * 0.62, 1.20 + 0.06 * (k % 3)), (ca * 0.82, sa * 0.82, 1.06 + 0.05 * (k % 3))]
    p.tube("bark", path, 0.014, sides=4, taper=0.5)
    for j, t in enumerate((0.45, 0.7, 0.95)):
        at = tuple(path[0][i] + (path[1][i] - path[0][i]) * t for i in range(3))
        for side in (-1, 1):
            p.leaf("foliage", at, (ca * 0.6 - sa * side, sa * 0.6 + ca * side, -0.1), 0.15 - 0.02 * j, 0.075, 0.01)
    p.leaf("foliage", path[1], (ca, sa, -0.45), 0.17, 0.09, 0.012)

stems = ((0.0, 0.0, 1.98, 0.24, 0.0, 0.0), (0.40, 0.26, 1.62, 0.15, 0.28, 0.5),
         (-0.38, 0.28, 1.56, 0.14, -0.26, 1.3), (0.08, -0.44, 1.52, 0.14, 0.24, -1.5))
for bx, by, bz, br, lean, turn in stems:
    root = (bx * 0.25, by * 0.25, 0.82)
    bend = (bx * 0.85 - by * 0.12, by * 0.85 + bx * 0.12, (0.82 + bz) / 2)
    p.tube("bark", [root, bend, (bx, by, bz - 0.12)], 0.034, sides=8, taper=0.65)
    p.cyl("fungus_glow", (bx, by, bz - 0.16), br * 0.72, br, 0.18, segs=6, rot=(0, lean, turn), smooth=False)
    p.cone("sapphire_glow", (bx, by, bz + 0.02), br, br * 1.15, segs=6, smooth=False)
    for k in range(6):
        a = k * math.pi / 3 + turn
        ca, sa = math.cos(a), math.sin(a)
        p.leaf("copper", (bx, by, bz - 0.17), (ca, sa, 0.75), br * 1.45, br * 0.68, 0.014)
        p.leaf("sapphire_glow", (bx + ca * br * 0.6, by + sa * br * 0.6, bz - 0.02), (ca * 0.5, sa * 0.5, 1.0), br * 0.75, br * 0.26, br * 0.10)
    p.loop_rope("brass", (bx, by, bz - 0.17), br * 0.34, br * 0.09, segs=14)
p.finish()
