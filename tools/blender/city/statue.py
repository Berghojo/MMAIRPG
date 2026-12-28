"""Koenigsstatue: the founder king in verdigris bronze, crowned and bearded, with sword and orb on an ashlar pedestal."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from dressing_kit import Dressed  # noqa: E402
from figure_kit import Figure  # noqa: E402

p = Dressed("statue")
p.box("ashlar_dark", (0, 0, 0.16), (2.80, 2.80, 0.32), bevel=0.05)
p.box("ashlar", (0, 0, 0.46), (2.50, 2.50, 0.28), bevel=0.05)
p.box("ashlar", (0, 0, 1.62), (2.02, 2.02, 2.05))
p.box("ashlar_dark", (0, 0, 0.72), (2.22, 2.22, 0.24), bevel=0.06)
for sx in (-1, 1):
    for sy in (-1, 1):
        p.box("ashlar_dark", (sx * 0.96, sy * 0.96, 1.66), (0.30, 0.30, 1.72))
p.box("ashlar_dark", (0, 0, 2.62), (2.26, 2.26, 0.20), bevel=0.05)
p.box("ashlar", (0, 0, 2.82), (2.50, 2.50, 0.20), bevel=0.06)
p.box("ashlar_dark", (0, 0, 3.06), (2.10, 2.10, 0.28), bevel=0.05)
for k in range(4):
    yaw = k * math.pi / 2
    out = (math.sin(yaw), -math.cos(yaw))
    p.box("brass", (out[0] * 1.02, out[1] * 1.02, 1.64), (1.30, 0.05, 1.10), rot=(0, 0, yaw))
    p.box("copper", (out[0] * 1.035, out[1] * 1.035, 1.64), (1.14, 0.05, 0.94), rot=(0, 0, yaw))
    p.cogwheel("brass", (out[0] * 1.07, out[1] * 1.07, 1.76), 0.24, teeth=12, thick=0.05, axis="Y" if k % 2 == 0 else "X")
    for row in range(2):
        p.box("brass", (out[0] * 1.065, out[1] * 1.065, 1.38 - 0.10 * row), (0.80 - 0.22 * row, 0.02, 0.035), rot=(0, 0, yaw))

f = Figure(p, "copper", (0, 0.05, 3.20), 2.36)
f.draped([(0.00, 0.30, 0.26, 0.00, 0.02, 0.075), (0.10, 0.29, 0.25, 0.00, 0.02, 0.075), (0.45, 0.255, 0.21, 0.01, 0.01, 0.065), (0.80, 0.22, 0.17, 0.01, 0.0, 0.045),
          (1.02, 0.175, 0.13, 0.0, 0.0, 0.025), (1.10, 0.170, 0.128, 0.0, 0.0, 0.012), (1.25, 0.195, 0.140, 0.0, -0.005, 0.012), (1.38, 0.215, 0.135, 0.0, 0.0, 0.008),
          (1.46, 0.175, 0.110, 0.0, 0.005, 0.0), (1.52, 0.080, 0.075, 0.0, 0.0, 0.0), (1.58, 0.062, 0.062, 0.0, 0.0, 0.0)])
cape = []
for z, wide, back, fold in ((1.48, 0.17, 0.115, 0.010), (1.36, 0.25, 0.165, 0.020), (1.05, 0.29, 0.215, 0.030), (0.60, 0.35, 0.275, 0.040), (0.15, 0.42, 0.340, 0.050), (0.02, 0.45, 0.375, 0.055)):
    outer, inner = [], []
    for k in range(33):
        a = -0.30 + (math.pi + 0.60) * k / 32
        r = 1.0 + fold * 2.2 * math.cos(9 * a + z)
        outer.append((math.cos(a) * wide * r, math.sin(a) * back * r, z))
        inner.append((math.cos(a) * (wide - 0.022) * r, math.sin(a) * (back - 0.022) * r, z))
    cape.append(outer + inner[::-1])
f.loft(cape[::-1])
for z, wide, deep in ((1.075, 0.178, 0.136), (1.045, 0.180, 0.138)):
    p.torus_ring("brass", tuple(f.at(0, 0, z)), 0.165 * f.scale, 0.014 * f.scale, segs=20, tube_segs=4)
p.box("brass", tuple(f.at(0, -0.150, 1.06)), (0.18, 0.08, 0.20))
f.draped([(1.505, 0.115, 0.098, 0, 0, 0.03), (1.475, 0.185, 0.135, 0, 0, 0.05), (1.43, 0.225, 0.158, 0, 0, 0.05), (1.40, 0.215, 0.150, 0, 0, 0.03)][::-1], folds=16, mat="brass")
f.head(1.555, 0.255)
f.eyes(1.555, 0.255)
f.locks([[(sx * 0.066, 0.02, 1.765), (sx * 0.092, 0.03, 1.66), (sx * 0.085, 0.035 + 0.012 * k, 1.57), (sx * (0.10 + 0.01 * k), 0.03, 1.49)] for sx in (-1, 1) for k in range(3)], 0.022)
f.locks([[(x * 0.4, 0.070, 1.765), (x * 0.7, 0.105, 1.64), (x, 0.108, 1.52), (x * 1.2, 0.125, 1.42)] for x in (-0.08, -0.045, -0.01, 0.03, 0.065)], 0.026)
f.locks([[(x * 0.7, -0.080, 1.605), (x, -0.112, 1.565), (x * 0.9, -0.125, 1.50), (x * 0.4 + 0.01, -0.130, 1.415 + abs(x) * 0.8)] for x in (-0.056, -0.038, -0.02, 0.0, 0.02, 0.038, 0.056)], 0.021)
f.locks([[(sx * 0.004, -0.118, 1.636), (sx * 0.030, -0.116, 1.628), (sx * 0.062, -0.096, 1.602)] for sx in (-1, 1)], 0.013)
crown = f.at(0, 0.0, 1.742)
p.turned("brass", tuple(crown), ((0.205, 0.0), (0.222, 0.012), (0.222, 0.075), (0.212, 0.090), (0.190, 0.090), (0.190, 0.0)), segs=28)
for k in range(8):
    a = k * math.tau / 8 + math.pi / 8
    ca, sa = math.cos(a) * 0.208, math.sin(a) * 0.208
    p.cone("brass", (crown.x + ca, crown.y + sa, crown.z + 0.085), 0.045, 0.17, segs=8)
    p.ball("brass", (crown.x + ca, crown.y + sa, crown.z + 0.265), (0.05, 0.05, 0.05), detail=2)

f.limb([(0.185, 0.0, 1.405), (0.275, -0.05, 1.27), (0.305, -0.13, 1.135)], [0.066, 0.070, 0.062], 14, rounds=4)
f.draped([(1.06, 0.075, 0.075, 0.300, -0.170, 0.10), (1.14, 0.070, 0.066, 0.300, -0.120, 0.06), (1.24, 0.060, 0.060, 0.285, -0.075, 0.03)], folds=7, segs=28)
f.limb([(0.305, -0.13, 1.135), (0.255, -0.255, 1.155)], [0.046, 0.034], 12)
f.hand((0.255, -0.255, 1.155), (-0.25, -0.9, 0.25), (0.0, 0.1, 1.0), 0.45)
orb = f.at(0.232, -0.335, 1.250)
p.ball("brass", tuple(orb), (0.36, 0.36, 0.36), detail=3)
p.torus_ring("copper", tuple(orb), 0.183, 0.016, segs=24, tube_segs=4)
p.beam("brass", (orb.x, orb.y, orb.z + 0.16), (orb.x, orb.y, orb.z + 0.38), 0.035, 0.035)
p.beam("brass", (orb.x - 0.075, orb.y, orb.z + 0.29), (orb.x + 0.075, orb.y, orb.z + 0.29), 0.035, 0.035)

f.limb([(-0.185, 0.0, 1.405), (-0.285, -0.03, 1.25), (-0.300, -0.12, 1.085)], [0.066, 0.070, 0.060], 14, rounds=4)
f.draped([(1.00, 0.078, 0.078, -0.292, -0.165, 0.10), (1.10, 0.070, 0.066, -0.297, -0.110, 0.06), (1.22, 0.060, 0.060, -0.285, -0.055, 0.03)], folds=7, segs=28)
f.limb([(-0.300, -0.12, 1.085), (-0.262, -0.235, 1.030)], [0.046, 0.034], 12)
f.hand((-0.262, -0.235, 1.030), (0.15, -0.9, -0.15), (0.0, 0.1, -1.0), 0.95)
hilt = f.at(-0.250, -0.315, 0.985)
p.beam("copper", (hilt.x, hilt.y, 3.24), (hilt.x, hilt.y, hilt.z - 0.20), 0.13, 0.035)
p.box("brass", (hilt.x, hilt.y, hilt.z - 0.18), (0.52, 0.075, 0.07))
p.cyl("copper", (hilt.x, hilt.y, hilt.z - 0.16), 0.034, 0.030, 0.32, segs=10)
p.ball("brass", (hilt.x, hilt.y, hilt.z + 0.20), (0.11, 0.11, 0.11), detail=2)
for sx in (-1, 1):
    f.limb([(sx * 0.10, -0.18, 0.030), (sx * 0.115, -0.29, 0.032), (sx * 0.12, -0.345, 0.025)], [0.055, 0.050, 0.026], 10)
p.finish()
