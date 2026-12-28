"""Eisenpflanzkuebel: riveted cast-iron Victorian street planter with scroll panels, brass guard rails and curling ferns."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from dressing_kit import Dressed  # noqa: E402

p = Dressed("planter_iron")
for sx in (-0.82, 0.82):
    for sy in (-0.46, 0.46):
        p.turned("iron", (sx, sy, 0.0), ((0.08, 0.0), (0.085, 0.04), (0.05, 0.08), (0.075, 0.14)), segs=12)
        p.box("iron", (sx, sy, 0.44), (0.12, 0.12, 0.62))
        for z in (0.18, 0.72):
            p.box("brass", (sx, sy, z), (0.135, 0.135, 0.035))
        p.turned("brass", (sx, sy, 0.75), ((0.04, 0.0), (0.03, 0.025), (0.055, 0.06), (0.04, 0.095), (0.012, 0.115), (0.022, 0.135)), segs=12)

p.box("iron", (0.0, 0.0, 0.44), (1.66, 0.94, 0.54))
for kx in (-0.54, 0.0, 0.54):
    for sy in (-1, 1):
        y = sy * 0.478
        for dx in (-0.23, 0.23):
            p.box("iron", (kx + dx, y, 0.44), (0.045, 0.04, 0.52))
            for z in (0.22, 0.44, 0.66):
                p.lump("brass", (kx + dx, sy * 0.502, z), (0.034, 0.026, 0.034))
        for flip in (-1, 1):
            curl = [(0.02, 0.0), (0.09, 0.02), (0.15, 0.08), (0.14, 0.15), (0.09, 0.16), (0.07, 0.12), (0.095, 0.095)]
            p.tube("iron", [(kx + u, sy * 0.488, 0.44 + flip * v) for u, v in curl], 0.016, sides=4, taper=0.6)
            p.tube("iron", [(kx - u, sy * 0.488, 0.44 + flip * v) for u, v in curl], 0.016, sides=4, taper=0.6)
        p.turned("brass", (kx, sy * 0.47, 0.44), ((0.055, 0.0), (0.045, 0.028), (0.015, 0.042)), segs=14, lean=(sy * -math.pi / 2, 0.0))
for sx in (-1, 1):
    for z in (0.24, 0.64):
        p.box("iron", (sx * 0.842, 0.0, z), (0.03, 0.78, 0.045))
    p.loop_rope("brass", (sx * 0.868, 0.0, 0.50), 0.085, 0.014, tilt=(0, math.pi / 2, 0), segs=18)
    p.lump("brass", (sx * 0.85, 0.0, 0.58), (0.06, 0.07, 0.06), detail=2)
p.box("iron", (0.0, 0.0, 0.74), (1.80, 1.10, 0.07))
for sy in (-0.50, 0.50):
    p.tube("brass", [(-0.82, sy, 0.84), (0.82, sy, 0.84)], 0.018, sides=8)
    for k in range(1, 6):
        x = -0.82 + k * 1.64 / 6
        p.tube("iron", [(x, sy, 0.76), (x, sy, 0.84)], 0.012, sides=6)
        p.lump("brass", (x, sy, 0.855), (0.036, 0.036, 0.04))
for sx in (-0.82, 0.82):
    p.tube("brass", [(sx, -0.50, 0.84), (sx, 0.50, 0.84)], 0.018, sides=8)
p.box("dirt", (0.0, 0.0, 0.76), (1.58, 0.88, 0.05))


def fern(x, y, reach, height, fronds, mat, start):
    for k in range(fronds):
        a = 2 * math.pi * k / fronds + start
        ca, sa = math.cos(a), math.sin(a)
        tall = height * (1.0 if k % 2 else 0.74)
        far = reach * (0.72 if k % 2 else 1.0)
        path = [(x, y, 0.78), (x + ca * far * 0.25, y + sa * far * 0.25, 0.78 + tall * 0.7), (x + ca * far * 0.62, y + sa * far * 0.62, 0.78 + tall),
                (x + ca * far * 0.95, y + sa * far * 0.95, 0.78 + tall * 0.62)]
        p.tube(mat, path, 0.010, sides=3, taper=0.4)
        for j in range(1, 6):
            t = j / 6 * 3
            i = min(2, int(t))
            at = tuple(path[i][c] + (path[i + 1][c] - path[i][c]) * (t - i) for c in range(3))
            size = 0.135 * (1.0 - 0.6 * j / 6) + 0.03
            for side in (-1, 1):
                p.leaf(mat, at, (-sa * side + ca * 0.5, ca * side + sa * 0.5, -0.12), size * 1.25, size * 0.85, 0.007)


for fx, fy, reach, height, mat in ((-0.50, 0.0, 0.40, 0.56, "foliage_pine"), (0.02, 0.06, 0.42, 0.67, "foliage"),
                                   (0.50, -0.04, 0.40, 0.54, "foliage_pine")):
    fern(fx, fy, reach, height, 7, mat, fx * 3)
    p.leaf_ball(mat, (fx, fy, 0.92), (0.21, 0.22, 0.18), 30, 0.15, 0.10, start=fx)
for x, y in ((-0.68, -0.28), (-0.28, -0.30), (0.20, -0.32), (0.66, -0.26), (-0.55, 0.30), (0.30, 0.30), (0.70, 0.24)):
    p.leaf_ball("foliage", (x, y, 0.83), (0.11, 0.10, 0.07), 12, 0.09, 0.065, start=x * 5)
    for k, (dx, dy, dz) in enumerate(((0.0, -0.03, 0.12), (0.07, 0.02, 0.09))):
        p.bloom("fabric_red", "brass", (x + dx, y + dy, 0.85 + dz), 0.07, count=5, start=x * 7 + k)
p.finish()
