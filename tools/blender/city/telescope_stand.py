"""Sternrohr: brass refractor on a geared timber tripod with altitude quadrant, counterweight and finder tube."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from dressing_kit import Dressed  # noqa: E402

from mathutils import Vector  # noqa: E402

p = Dressed("telescope_stand")
HEAD_Z = 1.38

for k in range(3):
    a = -math.pi / 2 + k * 2 * math.pi / 3
    ca, sa = math.cos(a), math.sin(a)
    foot, top = Vector((ca * 0.82, sa * 0.82, 0.06)), Vector((ca * 0.14, sa * 0.14, HEAD_Z - 0.10))
    side = Vector((-sa, ca, 0.0))
    for s in (-1, 1):
        p.tube("timber", [tuple(foot + side * s * 0.035), tuple(top + side * s * 0.095)], 0.030, sides=8)
    for u in (0.0, 0.42, 0.93):
        at = foot.lerp(top, u)
        half = 0.035 + 0.06 * u
        p.tube("brass", [tuple(at - side * (half + 0.035)), tuple(at + side * (half + 0.035))], 0.022, sides=8)
    p.turned("iron", (foot.x, foot.y, 0.0), ((0.085, 0.0), (0.075, 0.035), (0.03, 0.08)), segs=12)
    mid = foot.lerp(top, 0.42)
    p.tube("iron", [tuple(mid), (ca * 0.05, sa * 0.05, mid.z)], 0.014, sides=6)
tray_z = 0.06 + 0.42 * (HEAD_Z - 0.16)
p.turned("timber", (0, 0, tray_z - 0.012), ((0.24, 0.0), (0.26, 0.01), (0.26, 0.035), (0.23, 0.035)), segs=20)
p.loop_rope("brass", (0, 0, tray_z + 0.028), 0.255, 0.011, segs=24)
for k, (x, y) in enumerate(((0.12, 0.03), (-0.09, 0.11), (-0.03, -0.13))):
    p.turned("brass" if k else "copper", (x, y, tray_z + 0.022), ((0.035, 0.0), (0.038, 0.09 - 0.02 * k), (0.026, 0.11 - 0.02 * k)), segs=10)

p.turned("brass", (0, 0, HEAD_Z - 0.14), ((0.17, 0.0), (0.19, 0.04), (0.15, 0.08), (0.09, 0.14), (0.09, 0.22), (0.13, 0.25)), segs=20)
for k in range(24):
    a = k * math.pi / 12
    p.box("copper", (math.cos(a) * 0.205, math.sin(a) * 0.205, HEAD_Z - 0.10), (0.035, 0.026, 0.035), rot=(0, 0, a))
for sx in (-1, 1):
    p.box("iron", (sx * 0.15, 0.0, HEAD_Z + 0.25), (0.045, 0.14, 0.30))
    p.turned("brass", (sx * 0.175, 0.0, HEAD_Z + 0.33), ((0.06, 0.0), (0.045, sx * 0.045), (0.015, sx * 0.07)), segs=12, lean=(0.0, math.pi / 2))
p.box("iron", (0, 0, HEAD_Z + 0.12), (0.34, 0.16, 0.06))

PIVOT = Vector((0.0, 0.0, HEAD_Z + 0.36))
AXIS = Vector((0.0, -0.80, 0.60)).normalized()


def along(d, lift=0.0, shift=0.0):
    up = Vector((0.0, 0.60, 0.80))
    return tuple(PIVOT + AXIS * d + up * lift + Vector((shift, 0, 0)))


def barrel(mat, a, b, ra, rb, sides=20):
    p.tube(mat, [along(a), along((a + b) / 2), along(b)], ra, sides=sides, taper=rb / ra)


def band(mat, d, r, thick, lift=0.0, shift=0.0):
    p.loop_rope(mat, along(d, lift, shift), r, thick, tilt=(math.atan2(0.80, 0.60), 0, 0), segs=24, sides=6)


barrel("brass", -0.55, 0.20, 0.095, 0.115)
barrel("copper", 0.20, 0.82, 0.115, 0.13)
barrel("brass", 0.82, 1.06, 0.145, 0.148)
barrel("glass_dark", 1.04, 1.065, 0.125, 0.125)
barrel("brass", -0.78, -0.55, 0.055, 0.06, 14)
barrel("copper", -0.90, -0.78, 0.038, 0.042, 14)
barrel("brass", -0.94, -0.90, 0.052, 0.046, 14)
barrel("glass_dark", -0.945, -0.935, 0.028, 0.028, 12)
for d, r, t in ((-0.54, 0.10, 0.018), (-0.14, 0.11, 0.022), (0.17, 0.118, 0.026), (0.50, 0.124, 0.012), (0.80, 0.138, 0.028),
                (1.06, 0.145, 0.018), (-0.76, 0.062, 0.012)):
    band("brass", d, r, t)
for k in range(8):
    a = k * math.pi / 4
    p.lump("iron", along(0.17, math.sin(a) * 0.14, math.cos(a) * 0.14), (0.028, 0.028, 0.028))
p.tube("copper", [along(-0.48, 0.19), along(0.08, 0.20)], 0.032, sides=12)
for d in (-0.47, 0.07):
    band("brass", d, 0.036, 0.008, 0.195)
for d in (-0.34, -0.06):
    p.tube("iron", [along(d, 0.09), along(d, 0.19)], 0.012, sides=6)
p.tube("iron", [along(-0.20, -0.09), along(-0.30, -0.34), along(-0.42, -0.52)], 0.016, sides=8)
p.ball("iron", along(-0.45, -0.57), (0.15, 0.15, 0.17))
p.loop_rope("brass", along(-0.45, -0.57), 0.076, 0.009, segs=18)

QX = 0.21
arc = [(QX, math.cos(a) * 0.30, HEAD_Z + 0.36 - math.sin(a) * 0.30) for a in (math.radians(20 + 140 * k / 14) for k in range(15))]
p.tube("brass", arc, 0.014, sides=6)
for point in (arc[0], arc[-1], arc[7]):
    p.tube("brass", [(QX, 0, HEAD_Z + 0.36), point], 0.009, sides=5)
for k, point in enumerate(arc):
    p.box("iron", point, (0.034, 0.008, 0.008), rot=(0, 0, 0))
for y, z, r in ((0.20, HEAD_Z + 0.05, 0.075), (-0.19, HEAD_Z + 0.04, 0.055)):
    p.valve_wheel((-0.22, y, z), r, axis="X", spokes=6)
    p.tube("iron", [(-0.22, y, z), (-0.12, y * 0.6, z)], 0.012, sides=6)

p.box("timber", (0.62, -0.02, 0.23), (0.34, 0.28, 0.46), rot=(0, 0, 0.2))
for z in (0.06, 0.40):
    p.box("iron", (0.62, -0.02, z), (0.355, 0.295, 0.035), rot=(0, 0, 0.2))
p.box("copper", (0.60, -0.02, 0.475), (0.38, 0.30, 0.012), rot=(0, 0, -0.25))
for k in range(3):
    p.tube("copper" if k == 1 else "brass", [(0.48 + 0.02 * k, -0.08 + 0.07 * k, 0.505), (0.78 + 0.02 * k, -0.12 + 0.07 * k, 0.505)], 0.024, sides=10)
p.loop_rope("iron", (0.62, -0.165, 0.27), 0.04, 0.009, tilt=(math.pi / 2, 0, 0.2), segs=10)
p.finish()
