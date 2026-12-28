"""Barockpflanzkuebel: carved ashlar Baroque planter with fluted pilasters, brass mascarons, a clipped crown and trailing ivy."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from dressing_kit import Dressed  # noqa: E402

p = Dressed("planter_baroque")
p.box("ashlar_dark", (0.0, 0.0, 0.07), (1.64, 1.48, 0.14), bevel=0.025)
p.box("ashlar", (0.0, 0.0, 0.17), (1.52, 1.36, 0.08), bevel=0.02)
p.box("ashlar", (0.0, 0.0, 0.46), (1.38, 1.22, 0.52))
for sx in (-0.69, 0.69):
    for sy in (-0.61, 0.61):
        p.box("ashlar", (sx, sy, 0.46), (0.17, 0.17, 0.52))
        for z in (0.245, 0.675):
            p.box("ashlar_dark", (sx, sy, z), (0.20, 0.20, 0.05))
        for dx in (-0.04, 0.04):
            p.tube("ashlar_dark", [(sx + dx, sy + math.copysign(0.087, sy), 0.30), (sx + dx, sy + math.copysign(0.087, sy), 0.62)], 0.012, sides=4)
            p.tube("ashlar_dark", [(sx + math.copysign(0.087, sx), sy + dx, 0.30), (sx + math.copysign(0.087, sx), sy + dx, 0.62)], 0.012, sides=4)
        p.lump("brass", (sx, sy, 0.83), (0.09, 0.09, 0.09), detail=2)


def face(px, py, yaw, half):
    ca, sa = math.cos(yaw), math.sin(yaw)

    def at(u, out, z):
        return (px + u * ca + out * sa, py + u * sa - out * ca, z)

    p.box("ashlar_dark", at(0, 0.008, 0.46), (half * 2, 0.02, 0.34), rot=(0, 0, yaw))
    for z in (0.285, 0.635):
        p.tube("ashlar", [at(-half, 0.025, z), at(half, 0.025, z)], 0.018, sides=5)
    for u in (-half, half):
        p.tube("ashlar", [at(u, 0.025, 0.285), at(u, 0.025, 0.635)], 0.018, sides=5)
    for side in (-1, 1):
        p.tube("ashlar", [at(side * 0.13, 0.03, 0.46), at(side * 0.22, 0.032, 0.53), at(side * 0.31, 0.03, 0.50), at(side * 0.33, 0.028, 0.43),
                          at(side * 0.28, 0.03, 0.40), at(side * 0.25, 0.032, 0.44)], 0.017, sides=6, taper=0.55)
        p.tube("ashlar", [at(side * 0.12, 0.028, 0.40), at(side * 0.22, 0.03, 0.34), at(side * 0.35, 0.028, 0.34)], 0.013, sides=6, taper=0.4)
    p.ball("brass", at(0, 0.02, 0.47), (0.19, 0.07, 0.21) if abs(sa) < 0.5 else (0.07, 0.19, 0.21), detail=2)
    for k in range(8):
        a = k * math.pi / 4
        p.lump("brass", at(math.cos(a) * 0.10, 0.018, 0.47 + math.sin(a) * 0.105), (0.065, 0.065, 0.065), turn=(k, a, 0))
    for side in (-1, 1):
        p.lump("ashlar_dark", at(side * 0.033, 0.055, 0.50), (0.028, 0.028, 0.024))
    p.lump("brass", at(0, 0.062, 0.455), (0.04, 0.04, 0.05), detail=2)
    ring = [at(math.cos(a) * 0.055, 0.075, 0.385 + math.sin(a) * 0.055) for a in (2 * math.pi * k / 16 for k in range(16))]
    p.tube("brass", ring, 0.011, sides=4, closed=True)


for yaw, px, py, half in ((0.0, 0.0, -0.61, 0.44), (math.pi, 0.0, 0.61, 0.44), (math.pi / 2, 0.69, 0.0, 0.40), (-math.pi / 2, -0.69, 0.0, 0.40)):
    face(px, py, yaw, half)

p.box("ashlar", (0.0, 0.0, 0.73), (1.48, 1.32, 0.04))
for k in range(14):
    u = -0.70 + 0.108 * k
    for sy in (-0.665, 0.665):
        p.box("ashlar_dark", (u, sy, 0.725), (0.055, 0.03, 0.035))
p.box("ashlar", (0.0, 0.0, 0.77), (1.60, 1.44, 0.07), bevel=0.025)
p.box("dirt", (0.0, 0.0, 0.80), (1.36, 1.20, 0.025))

p.leaf_ball("foliage", (0.0, 0.0, 1.04), (0.36, 0.34, 0.27), 84, 0.14, 0.095)
p.leaf_ball("foliage", (0.0, 0.0, 1.43), (0.24, 0.24, 0.21), 60, 0.12, 0.085, start=1.0)
for k in range(6):
    a = k * math.pi / 3.0 + 0.25
    cx, cy = math.cos(a) * 0.46, math.sin(a) * 0.40
    p.leaf_ball("foliage", (cx, cy, 0.90), (0.19, 0.18, 0.14), 24, 0.13, 0.09, start=k)
    for j, (dx, dy, dz) in enumerate(((0.0, 0.0, 0.21), (0.10, 0.04, 0.14), (-0.06, 0.09, 0.15))):
        p.bloom("fabric_red", "brass", (cx * 1.05 + dx, cy * 1.05 + dy, 0.92 + dz), 0.09, count=5, start=k + j)
for k in range(5):
    a = k * 2 * math.pi / 5 + 0.9
    p.bloom("fabric_red", "brass", (math.cos(a) * 0.17, math.sin(a) * 0.17, 1.60), 0.07, start=k)
p.bloom("fabric_red", "brass", (0.0, 0.0, 1.68), 0.085, count=7)

for x0, y0, out_x, out_y, length in ((-0.48, -0.56, 0.0, -1.0, 0.46), (0.36, -0.56, 0.0, -1.0, 0.28), (0.64, 0.28, 1.0, 0.0, 0.52),
                                     (-0.64, -0.20, -1.0, 0.0, 0.34), (0.20, 0.57, 0.0, 1.0, 0.40)):
    path = [(x0, y0, 0.83), (x0 + out_x * 0.11, y0 + out_y * 0.11, 0.825), (x0 + out_x * 0.135 + 0.03, y0 + out_y * 0.135, 0.73),
            (x0 + out_x * 0.12 - 0.02, y0 + out_y * 0.12, 0.83 - length * 0.65), (x0 + out_x * 0.11 + 0.02, y0 + out_y * 0.11, 0.83 - length)]
    p.tube("dirt", path, 0.008, sides=4)
    for k in range(1, 13):
        t = k / 13 * 4
        i = min(3, int(t))
        at = tuple(path[i][j] + (path[i + 1][j] - path[i][j]) * (t - i) for j in range(3))
        side = 1 if k % 2 else -1
        p.leaf("foliage", at, (abs(out_y) * side + out_x * 0.1, abs(out_x) * side + out_y * 0.1, -0.6), 0.085, 0.065, 0.008)
p.finish()
