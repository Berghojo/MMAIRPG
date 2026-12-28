"""Vogelscheuche am Heuhaufen: patched coat on a cross pole, straw hat, a crow, and a banded haystack with a pitchfork."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from dressing_kit import Dressed  # noqa: E402

p = Dressed("scarecrow_haystack")
HX, HY = 0.29, 0.14

PROFILE = ((0.72, 0.0), (0.80, 0.22), (0.77, 0.55), (0.64, 0.86), (0.46, 1.14), (0.27, 1.36), (0.10, 1.52), (0.03, 1.58))
p.turned("straw", (HX, HY, 0.0), PROFILE, segs=18, squash=0.90, smooth=True)


def radius_at(z):
    for (r0, z0), (r1, z1) in zip(PROFILE[:-1], PROFILE[1:]):
        if z0 <= z <= z1:
            return r0 + (r1 - r0) * (z - z0) / (z1 - z0)
    return PROFILE[-1][0]


for row, z in enumerate((0.14, 0.30, 0.46, 0.62, 0.78, 0.94, 1.09, 1.23, 1.36, 1.47)):
    r = radius_at(z)
    count = max(9, int(r * 46))
    for k in range(count):
        a = 2 * math.pi * k / count + row * 0.5
        ca, sa = math.cos(a), math.sin(a) * 0.90
        drop = 0.19 + 0.05 * ((k * 3 + row) % 4)
        low = max(0.015, z - drop)
        flare = radius_at(low) + 0.045 + 0.025 * ((k + row) % 3)
        p.leaf("straw", (HX + ca * r * 0.96, HY + sa * r * 0.96, z + 0.05), (ca * (flare - r), sa * (flare - r), low - z - 0.05),
               math.hypot(flare - r, z + 0.05 - low), 0.075, 0.018)
for k in range(9):
    a = k * 0.7
    p.leaf("straw", (HX, HY, 1.50), (math.cos(a) * 0.5, math.sin(a) * 0.5, 1.0), 0.28 + 0.03 * (k % 3), 0.05, 0.012)
for z in (0.50, 1.10):
    r = radius_at(z) + 0.055
    p.loop_rope("timber", (HX, HY, z), r, 0.016, squash=0.90, segs=34)
for k in range(46):
    a = k * 2.39996
    r = 0.84 + 0.24 * ((k * 7) % 11) / 11
    x, y = HX + math.cos(a) * r, HY + math.sin(a) * r * 0.8
    if abs(x) < 1.22:
        p.leaf("straw", (x, max(-0.88, min(0.96, y)), 0.012), (math.cos(a * 3.1), math.sin(a * 3.1), 0.02), 0.20, 0.045, 0.01)

for k, (dx, dz) in enumerate(((-0.07, 0.0), (0.0, 0.02), (0.07, 0.0))):
    p.tube("iron", [(0.98 + dx * 0.2, -0.45, 0.34), (0.98 + dx, -0.48, 0.22), (0.98 + dx, -0.50, 0.0 + dz)], 0.012, sides=6, taper=0.4)
p.tube("iron", [(0.96, -0.45, 0.34), (1.00, -0.45, 0.34)], 0.022, sides=6)
p.tube("timber", [(0.98, -0.45, 0.34), (0.86, -0.30, 0.95), (0.70, -0.16, 1.45)], 0.026, sides=10)

SX, SY = -0.54, -0.14
p.tube("timber", [(SX + 0.02, SY + 0.03, 0.0), (SX, SY + 0.03, 1.0), (SX - 0.01, SY + 0.03, 1.80)], 0.042, sides=10)
p.tube("timber", [(SX - 0.62, SY + 0.03, 1.52), (SX, SY + 0.03, 1.57), (SX + 0.62, SY + 0.03, 1.49)], 0.032, sides=10)
for k in range(4):
    p.lump("timber", (SX + 0.12 * math.cos(k * 1.7), SY + 0.12 * math.sin(k * 1.7), 0.03), (0.14, 0.11, 0.09), turn=(k, k, k))

p.turned("fabric_blue", (SX, SY, 0.92), ((0.26, 0.0), (0.21, 0.16), (0.18, 0.34), (0.23, 0.55), (0.24, 0.66), (0.10, 0.74)), segs=14, squash=0.62)
for side in (-1, 1):
    end = 1.52 - (0.03 if side > 0 else -0.0)
    p.tube("fabric_blue", [(SX + side * 0.16, SY, 1.55), (SX + side * 0.36, SY + 0.01, 1.53), (SX + side * 0.55, SY + 0.02, end - 0.01)],
           0.095, sides=10, taper=0.72)
    for k in range(9):
        a = k * 0.7
        p.leaf("straw", (SX + side * 0.52, SY + 0.02, end - 0.01), (side * 1.0, math.cos(a) * 0.45, math.sin(a) * 0.55 - 0.25), 0.19, 0.032, 0.008)
    p.loop_rope("timber", (SX + side * 0.53, SY + 0.02, end), 0.072, 0.014, tilt=(0, math.pi / 2, 0), segs=12)
for k in range(16):
    a = 2 * math.pi * k / 16
    p.leaf("straw", (SX + math.cos(a) * 0.20, SY + math.sin(a) * 0.12, 0.96), (math.cos(a) * 0.3, math.sin(a) * 0.2, -1.0), 0.22 + 0.04 * (k % 3), 0.045, 0.01)
p.loop_rope("timber", (SX, SY, 1.21), 0.195, 0.018, squash=0.66, segs=18)
p.box("fabric_red", (SX - 0.09, SY - 0.135, 1.10), (0.13, 0.015, 0.14), rot=(0, 0.25, 0.1))
p.box("fabric_red", (SX + 0.36, SY - 0.085, 1.54), (0.11, 0.015, 0.11), rot=(0, -0.3, 0))
for z in (1.34, 1.44, 1.55):
    p.lump("timber", (SX + 0.01, SY - 0.148, z), (0.045, 0.028, 0.045), detail=2)

p.ball("straw", (SX, SY, 1.86), (0.30, 0.27, 0.32))
for side in (-1, 1):
    for tilt in (-1, 1):
        p.box("iron", (SX + side * 0.058, SY - 0.133, 1.89), (0.05, 0.008, 0.011), rot=(0, tilt * 0.75, 0))
p.tube("iron", [(SX - 0.075, SY - 0.128, 1.815), (SX - 0.03, SY - 0.136, 1.80), (SX + 0.02, SY - 0.136, 1.812), (SX + 0.075, SY - 0.128, 1.80)], 0.005, sides=4)
p.loop_rope("fabric_red", (SX, SY, 1.71), 0.11, 0.036, squash=0.9, segs=16, sides=7)
p.cloth("fabric_red", [[(SX + 0.02, SY - 0.135, 1.70), (SX + 0.12, SY - 0.11, 1.70)], [(SX + 0.06, SY - 0.19, 1.54), (SX + 0.17, SY - 0.17, 1.55)],
                       [(SX + 0.13, SY - 0.19, 1.37), (SX + 0.23, SY - 0.17, 1.42)]])
p.turned("straw", (SX, SY, 1.955), ((0.34, 0.0), (0.33, 0.016), (0.17, 0.035), (0.15, 0.17), (0.11, 0.23), (0.03, 0.245)), segs=20, lean=(-0.08, 0.14))
p.loop_rope("fabric_red", (SX + 0.006, SY + 0.004, 2.01), 0.162, 0.02, tilt=(-0.08, 0.14, 0), segs=20)

cx, cy, cz = SX + 0.50, SY + 0.02, 1.60
p.ball("iron", (cx, cy, cz + 0.04), (0.20, 0.12, 0.13), turn=(0, -0.35, 0))
p.ball("iron", (cx - 0.09, cy, cz + 0.13), (0.09, 0.08, 0.085))
p.turned("timber", (cx - 0.125, cy, cz + 0.13), ((0.024, 0.0), (0.003, 0.075)), segs=8, lean=(0, -math.pi / 2 - 0.2))
p.solid("iron", [(cx + 0.07, cy - 0.035, cz + 0.05), (cx + 0.07, cy + 0.035, cz + 0.05), (cx + 0.24, cy + 0.055, cz - 0.015), (cx + 0.24, cy - 0.055, cz - 0.015)],
        [(cx + 0.07, cy - 0.03, cz + 0.08), (cx + 0.07, cy + 0.03, cz + 0.08), (cx + 0.24, cy + 0.05, cz), (cx + 0.24, cy - 0.05, cz)])
for side in (-1, 1):
    p.ball("iron", (cx + 0.02, cy + side * 0.055, cz + 0.055), (0.16, 0.035, 0.08), turn=(0, -0.35, 0))
    p.tube("timber", [(cx, cy + side * 0.025, cz), (cx - 0.005, cy + side * 0.028, cz - 0.075)], 0.008, sides=4)
p.finish()
