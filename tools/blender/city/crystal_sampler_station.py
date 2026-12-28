"""Kristallprobenstation: a sapphire vein in its rock, a braced brass drill arm and a bench of cut samples."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from dressing_kit import Dressed  # noqa: E402

from mathutils import Vector  # noqa: E402

p = Dressed("crystal_sampler_station")


def crystal(base, tip, r, segs=6):
    base, tip = Vector(base), Vector(tip)
    way = tip - base
    side = way.normalized().orthogonal().normalized()
    other = way.normalized().cross(side)

    def ring(t, scale):
        return [tuple(base + way * t + (side * math.cos(2 * math.pi * k / segs) + other * math.sin(2 * math.pi * k / segs)) * r * scale)
                for k in range(segs)]

    p.solid("sapphire_glow", ring(0.0, 0.8), ring(0.74, 1.0))
    p.solid("sapphire_glow", ring(0.74, 1.0), ring(1.0, 0.03))


for x, y, z, sx, sy, sz, turn in ((-0.66, 0.20, 0.18, 0.95, 0.80, 0.52, 0.2), (-0.98, -0.12, 0.10, 0.50, 0.55, 0.32, 1.3),
                                   (-0.30, 0.46, 0.12, 0.60, 0.50, 0.36, 2.4), (-0.70, 0.40, 0.42, 0.56, 0.50, 0.40, 0.9),
                                   (-0.34, -0.06, 0.07, 0.40, 0.36, 0.22, 0.5)):
    p.lump("rock_dark", (x, y, z), (sx, sy, sz), turn=(0.2 * turn, 0.1, turn), detail=2)
for base, tip, r in (((-0.70, 0.22, 0.34), (-0.82, 0.24, 1.36), 0.14), ((-0.62, 0.16, 0.34), (-0.30, 0.04, 1.04), 0.095),
                     ((-0.80, 0.14, 0.30), (-1.16, -0.08, 0.86), 0.085), ((-0.66, 0.36, 0.45), (-0.52, 0.58, 1.10), 0.08),
                     ((-0.56, 0.08, 0.30), (-0.42, -0.24, 0.66), 0.06), ((-0.90, 0.26, 0.36), (-1.10, 0.40, 0.82), 0.06),
                     ((-0.74, 0.04, 0.32), (-0.80, -0.18, 0.72), 0.05), ((-0.28, 0.44, 0.22), (-0.10, 0.56, 0.58), 0.05)):
    crystal(base, tip, r)
for k in range(16):
    a = k * 2.39996
    r = 0.48 + 0.02 * k
    x, y = -0.66 + math.cos(a) * r, 0.14 + math.sin(a) * r * 0.85
    s = 0.07 + 0.015 * (k % 4)
    if k % 4 == 0:
        crystal((x, y, 0.02), (x + 0.11 * math.cos(a * 2), y + 0.11 * math.sin(a * 2), 0.06), 0.025)
    else:
        p.lump("rock_dark", (x, y, s * 0.3), (s, s * 0.9, s * 0.7), turn=(k, k * 2, a))

p.box("iron", (0.22, 0.34, 0.05), (0.52, 0.52, 0.10))
for sx in (-1, 1):
    for sy in (-1, 1):
        p.lump("brass", (0.22 + sx * 0.20, 0.34 + sy * 0.20, 0.11), (0.07, 0.07, 0.06), detail=2)
p.turned("brass", (0.22, 0.34, 0.10), ((0.15, 0.0), (0.10, 0.06), (0.08, 1.38), (0.11, 1.44)), segs=16)
for z in (0.42, 0.90, 1.38):
    p.loop_rope("iron", (0.22, 0.34, z), 0.098, 0.022, segs=18)
p.tube("iron", [(0.22, 0.34, 1.52), (-0.10, 0.28, 1.86), (-0.36, 0.20, 1.80)], 0.050, sides=10)
p.lump("brass", (0.22, 0.34, 1.54), (0.19, 0.19, 0.19), detail=2)
p.lump("brass", (-0.36, 0.20, 1.80), (0.17, 0.17, 0.17), detail=2)
p.turned("brass", (-0.45, 0.18, 1.54), ((0.075, 0.0), (0.12, 0.04), (0.12, 0.24), (0.075, 0.29)), segs=14, lean=(0.0, 0.32))
p.turned("iron", (-0.425, 0.18, 1.47), ((0.04, 0.0), (0.075, 0.08)), segs=12, lean=(0.0, 0.32))
for k in range(4):
    p.loop_rope("iron", (-0.42 + 0.02 * k, 0.18, 1.475 - 0.055 * k), 0.038 - 0.007 * k, 0.010, tilt=(0, 0.32, 0), segs=12)
p.tube("iron", [(0.20, 0.34, 1.10), (-0.14, 0.26, 1.70)], 0.022, sides=8)
p.tube("iron", [(0.30, 0.36, 0.90), (0.52, 0.38, 1.30), (0.34, 0.34, 1.90), (-0.20, 0.22, 1.98), (-0.44, 0.18, 1.83)], 0.022, sides=8)
p.valve_wheel((0.22, 0.20, 0.86), 0.14, axis="Y")

p.box("planks_dark", (0.82, -0.14, 0.74), (0.84, 0.62, 0.07))
for sx in (-1, 1):
    for sy in (-1, 1):
        p.box("iron", (0.82 + sx * 0.37, -0.14 + sy * 0.26, 0.355), (0.06, 0.06, 0.71))
    p.tube("iron", [(0.82 + sx * 0.37, -0.40, 0.14), (0.82 + sx * 0.37, 0.12, 0.66)], 0.015, sides=6)
p.box("planks_dark", (0.82, -0.14, 0.24), (0.78, 0.56, 0.04))
for k in range(5):
    x = 0.50 + k * 0.085
    p.turned("brass", (x, 0.06, 0.775), ((0.03, 0.0), (0.03, 0.02)), segs=10)
    p.turned("sapphire_glow", (x, 0.06, 0.795), ((0.022, 0.0), (0.024, 0.09 + 0.02 * (k % 3)), (0.008, 0.14 + 0.02 * (k % 3))), segs=8)
    p.turned("brass", (x, 0.06, 0.93 + 0.02 * (k % 3)), ((0.018, 0.0), (0.012, 0.025)), segs=8)
p.box("planks_dark", (0.67, 0.06, 0.845), (0.44, 0.09, 0.022))
p.turned("brass", (1.08, -0.02, 0.775), ((0.09, 0.0), (0.03, 0.04), (0.02, 0.20), (0.035, 0.22)), segs=12)
p.tube("brass", [(0.94, -0.02, 0.985), (1.22, -0.02, 0.985)], 0.012, sides=6)
for side, drop in ((-1, 0.12), (1, 0.15)):
    x = 1.08 + side * 0.13
    p.tube("iron", [(x, -0.02, 0.98), (x, -0.02, 0.985 - drop)], 0.004, sides=4)
    p.turned("brass", (x, -0.02, 0.965 - drop), ((0.02, 0.0), (0.055, 0.018), (0.058, 0.026)), segs=14)
crystal((0.95, -0.04, 0.83), (0.96, -0.04, 0.88), 0.022)
for x, y in ((0.58, -0.30), (0.70, -0.24), (0.66, -0.36)):
    crystal((x, y, 0.80), (x + 0.09, y + 0.03, 0.82), 0.028)
p.loop_rope("brass", (0.92, -0.31, 0.792), 0.09, 0.014, segs=20)
p.tube("iron", [(1.00, -0.33, 0.792), (1.16, -0.38, 0.792)], 0.018, sides=8)
for x, y in ((0.66, -0.16), (0.98, -0.10)):
    p.box("iron", (x, y, 0.34), (0.26, 0.24, 0.16))
    for k in range(3):
        crystal((x - 0.07 + k * 0.07, y, 0.40), (x - 0.09 + k * 0.09, y + 0.03 * (k - 1), 0.56 + 0.03 * k), 0.028)
p.hanging_lantern((0.52, 0.34, 1.20), scale=0.45, glow="sapphire_glow", cap="brass")
p.tube("brass", [(0.28, 0.34, 1.36), (0.45, 0.34, 1.48), (0.52, 0.34, 1.41)], 0.014, sides=6)
p.finish()
