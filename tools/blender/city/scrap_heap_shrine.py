"""Schrottschrein: a heap of boiler plates, pipes and dead gears with a plank niche, a cog halo, candles and prayer rags."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from dressing_kit import Dressed  # noqa: E402

p = Dressed("scrap_heap_shrine")


def gear(x, y, z, r, tilt, teeth, mat="iron_rust", thick=0.07):
    p.loop_rope(mat, (x, y, z), r * 0.82, thick * 0.55, tilt=tilt, segs=teeth * 2, sides=6)
    p.loop_rope(mat, (x, y, z), r * 0.22, thick * 0.45, tilt=tilt, segs=10, sides=6)
    from mathutils import Euler, Vector
    turn = Euler(tilt, "XYZ").to_matrix()
    centre = Vector((x, y, z))
    for k in range(teeth):
        a = 2 * math.pi * k / teeth
        p.beam(mat, tuple(centre + turn @ Vector((math.cos(a) * r * 0.86, math.sin(a) * r * 0.86, 0))),
               tuple(centre + turn @ Vector((math.cos(a) * r * 1.08, math.sin(a) * r * 1.08, 0))), r * 0.2, thick)
    for k in range(5):
        a = 2 * math.pi * k / 5 + 0.2
        p.beam(mat, (x, y, z), tuple(centre + turn @ Vector((math.cos(a) * r * 0.82, math.sin(a) * r * 0.82, 0))), r * 0.13, thick * 0.6)


p.turned("iron_rust", (0, 0.30, 0.0), ((1.02, 0.0), (0.86, 0.14), (0.62, 0.34), (0.38, 0.46)), segs=10, squash=0.66, smooth=False)
for k in range(30):
    a = k * 2.39996
    r = 0.28 + 0.024 * k
    x, y = math.cos(a) * r * 1.2, 0.34 + math.sin(a) * r * 0.62
    if y < -0.06 and abs(x) < 0.55:
        y += 0.44
    z = max(0.05, 0.52 - r * 0.45)
    w, d = 0.20 + 0.05 * (k % 3), 0.14 + 0.04 * (k % 4)
    p.box("planks_dark" if k % 5 == 0 else "iron_rust", (x, min(y, 0.9), z), (w, d, 0.035 + 0.012 * (k % 2)),
          rot=(0.35 * (k % 3 - 1), 0.3 * ((k + 1) % 3 - 1), a))
    if k % 4 == 1:
        p.lump("iron_rust", (x * 0.9, min(y, 0.85), z + 0.07), (0.16, 0.15, 0.13), turn=(k, k, k))
    for j in range(2):
        p.lump("brass" if k % 7 == 0 else "iron_rust", (x + math.cos(a + j * 2.6) * w * 0.34, min(y, 0.9) + math.sin(a + j * 2.6) * d * 0.3, z + 0.03),
               (0.03, 0.03, 0.03))

gear(-0.90, 0.20, 0.36, 0.36, (math.radians(74), 0, 0.35), 14)
gear(0.92, 0.36, 0.30, 0.30, (math.radians(62), 0.2, -0.5), 12)
gear(0.82, -0.28, 0.06, 0.22, (0.12, 0.08, 0.4), 10)
gear(-0.62, -0.30, 0.09, 0.15, (0.3, -0.1, 0), 9, "brass", 0.05)
for path, r in (([(-1.16, 0.55, 0.05), (-0.80, 0.62, 0.62), (-0.74, 0.64, 1.25), (-0.90, 0.60, 1.46)], 0.075),
                ([(1.18, 0.20, 0.08), (0.74, 0.55, 0.40), (0.68, 0.66, 1.00)], 0.06),
                ([(-0.20, 0.78, 0.30), (0.55, 0.82, 0.55), (1.05, 0.70, 0.16)], 0.05)):
    p.tube("iron_rust", path, r, sides=10)
    p.loop_rope("brass", path[-1], r * 1.08, 0.016, tilt=(1.1, 0.4, 0), segs=14, sides=5)
p.turned("iron_rust", (0.95, 0.66, 0.0), ((0.22, 0.0), (0.24, 0.06), (0.24, 0.60), (0.20, 0.66), (0.08, 0.70)), segs=12, lean=(0.06, 0.12))

p.box("iron_rust", (0, -0.02, 0.24), (0.94, 0.46, 0.48))
p.box("planks_dark", (0, -0.06, 0.50), (1.08, 0.60, 0.06))
for k in range(5):
    x = -0.38 + k * 0.19
    p.box("planks_dark", (x, 0.21, 0.98 + 0.025 * (k % 2)), (0.18, 0.05, 0.92), rot=(0, 0.015 * (k - 2), 0))
for sx in (-1, 1):
    p.tube("iron_rust", [(sx * 0.48, -0.26, 0.52), (sx * 0.49, -0.22, 1.42)], 0.035, sides=8)
    p.lump("brass", (sx * 0.49, -0.22, 1.46), (0.10, 0.10, 0.10), detail=2)
    for k in range(5):
        y0 = -0.30 + k * 0.012
        p.solid("iron_rust", [(sx * 0.58, y0 + k * 0.115, 1.36), (sx * 0.58, y0 + k * 0.115 + 0.10, 1.36),
                              (0.0, y0 + k * 0.115 + 0.10, 1.72), (0.0, y0 + k * 0.115, 1.72)],
                [(sx * 0.58, y0 + k * 0.115, 1.39 + 0.012 * (k % 2)), (sx * 0.58, y0 + k * 0.115 + 0.10, 1.39 + 0.012 * (k % 2)),
                 (0.0, y0 + k * 0.115 + 0.10, 1.75 + 0.012 * (k % 2)), (0.0, y0 + k * 0.115, 1.75 + 0.012 * (k % 2))])
p.tube("brass", [(-0.60, -0.31, 1.37), (0.0, -0.31, 1.75), (0.60, -0.31, 1.37)], 0.024, sides=6)

gear(0.0, 0.14, 1.06, 0.28, (math.pi / 2, 0, 0), 16, "brass", 0.045)
p.turned("iron_rust", (0, 0.06, 0.66), ((0.17, 0.0), (0.15, 0.20), (0.07, 0.34)), segs=10, squash=0.6)
p.ball("brass", (0, 0.05, 1.08), (0.24, 0.17, 0.30))
for sx in (-1, 1):
    p.lump("planks_dark", (sx * 0.048, -0.033, 1.11), (0.045, 0.025, 0.03), detail=2)
p.box("planks_dark", (0, -0.038, 1.01), (0.08, 0.012, 0.012))
p.tube("brass", [(-0.14, 0.0, 0.92), (0.0, -0.10, 0.82), (0.14, 0.0, 0.92)], 0.026, sides=8)


def candle(x, y, z, h, r):
    p.turned("brass", (x, y, z), ((r * 1.6, 0.0), (r * 1.7, 0.012), (r * 1.1, 0.022)), segs=10)
    p.turned("planks_dark" if r > 0.033 else "brass", (x, y, z + 0.02), ((r, 0.0), (r * 0.96, h), (r * 0.6, h + 0.006)), segs=8)
    p.turned("lamp_glow", (x, y, z + h + 0.035), ((0.008, 0.0), (0.021, 0.022), (0.014, 0.05), (0.002, 0.08)), segs=6)


for x, y, h, r in ((-0.40, -0.24, 0.20, 0.035), (-0.31, -0.29, 0.12, 0.028), (-0.22, -0.23, 0.07, 0.04), (0.30, -0.27, 0.15, 0.032),
                   (0.41, -0.21, 0.24, 0.03), (0.20, -0.30, 0.06, 0.038)):
    candle(x, y, 0.53, h, r)
for x, y, h in ((-0.78, -0.55, 0.10), (-0.66, -0.64, 0.06), (0.52, -0.56, 0.12)):
    candle(x, y, 0.0, h, 0.035)
p.turned("brass", (0.02, -0.24, 0.53), ((0.05, 0.0), (0.11, 0.05), (0.12, 0.08), (0.09, 0.07)), segs=14)

p.tube("brass", [(-0.90, 0.60, 1.44), (-0.70, 0.05, 1.20), (-0.49, -0.22, 1.40)], 0.008, sides=4)
p.tube("brass", [(0.49, -0.22, 1.40), (0.62, 0.25, 1.02), (0.68, 0.66, 1.02)], 0.008, sides=4)
for x, y, z, length in ((-0.82, 0.41, 1.33, 0.30), (-0.70, 0.05, 1.20, 0.38), (-0.59, -0.09, 1.30, 0.26), (0.55, 0.0, 1.22, 0.32),
                        (0.62, 0.25, 1.02, 0.28), (0.65, 0.45, 1.02, 0.22)):
    p.cloth("fabric_red", [[(x - 0.05, y, z), (x + 0.05, y, z)], [(x - 0.06, y - 0.03, z - length * 0.5), (x + 0.045, y - 0.01, z - length * 0.55)],
                           [(x - 0.035, y - 0.01, z - length), (x + 0.05, y - 0.045, z - length * 0.85)]])
p.cloth("fabric_red", [[(-0.50, -0.37, 0.535), (-0.18, -0.37, 0.535), (0.18, -0.37, 0.535), (0.50, -0.37, 0.535)],
                       [(-0.50, -0.375, 0.34), (-0.18, -0.38, 0.40), (0.18, -0.385, 0.30), (0.50, -0.375, 0.39)]])
for x, y, z, w, d, rx, ry, rz, mat in (
    (0.56, -0.22, 0.17, 0.34, 0.24, 0.62, 0.12, 0.3, "planks_dark"), (0.66, 0.02, 0.33, 0.30, 0.22, 0.40, 0.45, -0.4, "iron_rust"),
    (-0.58, -0.10, 0.25, 0.32, 0.26, 0.55, -0.30, -0.2, "iron_rust"), (-0.68, 0.14, 0.36, 0.26, 0.30, 0.20, -0.55, 0.5, "planks_dark"),
    (-0.34, -0.33, 0.14, 0.30, 0.20, 0.90, -0.10, 0.15, "iron_rust"), (0.22, -0.34, 0.16, 0.36, 0.18, 0.85, 0.05, -0.2, "iron_rust"),
    (-0.02, -0.33, 0.09, 0.22, 0.16, 1.15, 0.0, 0.4, "planks_dark")):
    p.box(mat, (x, y, z), (w, d, 0.028), rot=(rx, ry, rz))
    for sx in (-0.38, 0.38):
        p.lump("brass", (x + sx * w * math.cos(rz), y + sx * w * math.sin(rz), z - sx * w * math.sin(ry) + 0.022), (0.028, 0.028, 0.028))
for x, y, turn in ((-0.50, -0.45, 0.5), (0.70, -0.52, -0.9), (-1.05, -0.12, 1.9)):
    ca, sa = math.cos(turn) * 0.13, math.sin(turn) * 0.13
    p.tube("iron_rust", [(x - ca, y - sa, 0.035), (x + ca, y + sa, 0.035)], 0.038, sides=10)
    for end in (-1, 1):
        p.loop_rope("iron_rust", (x + end * ca, y + end * sa, 0.04), 0.038, 0.012, tilt=(math.pi / 2, 0, turn + math.pi / 2), segs=10, sides=5)
p.finish()
