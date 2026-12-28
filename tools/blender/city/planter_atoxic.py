"""Atoxic-Pilztrog: riveted octagonal cast-iron trough with a brass feed pipe, valve and gilled bioluminescent mushrooms."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from dressing_kit import Dressed  # noqa: E402

p = Dressed("planter_atoxic")
p.cyl("rock_dark", (0, 0, -0.06), 0.86, 0.82, 0.16, segs=8, smooth=False)
p.lathe("iron", (0, 0, 0.10), [
    (0.78, 0.0), (0.86, 0.48), (0.93, 0.56), (0.93, 0.64),
    (0.78, 0.64), (0.74, 0.48), (0.0, 0.48),
], segs=8, smooth=False)
p.cyl("brass", (0, 0, 0.62), 0.94, 0.94, 0.08, segs=8, smooth=False)
for k in range(8):
    a = k * math.pi / 4.0 + math.pi / 8.0
    ca, sa = math.cos(a), math.sin(a)
    p.beam("iron_rust", (ca * 0.80, sa * 0.80, 0.12), (ca * 0.90, sa * 0.90, 0.62), 0.075, 0.075)
    for u in (0.12, 0.5, 0.88):
        r = 0.838 + 0.10 * u
        p.lump("brass", (ca * r, sa * r, 0.12 + 0.50 * u), (0.04, 0.04, 0.04))
    mid = a + math.pi / 8
    if k % 2 == 0:
        p.loop_rope("brass", (math.cos(mid) * 0.79, math.sin(mid) * 0.79, 0.37), 0.11, 0.018, tilt=(math.pi / 2, 0, mid + math.pi / 2), segs=18)
        p.turned("fungus_glow", (math.cos(mid) * 0.775, math.sin(mid) * 0.775, 0.37), ((0.095, 0.0), (0.07, 0.025), (0.02, 0.038)), segs=16,
                 yaw=mid + math.pi / 2, lean=(math.pi / 2, 0.0))
    else:
        for z in (0.28, 0.45):
            p.beam("iron_rust", (math.cos(mid - 0.22) * 0.80, math.sin(mid - 0.22) * 0.80, z), (math.cos(mid + 0.22) * 0.80, math.sin(mid + 0.22) * 0.80, z), 0.04, 0.03)
p.cyl("dirt", (0, 0, 0.58), 0.76, 0.76, 0.05, segs=8)
for k in range(48):
    a = k * 2.39996
    r = 0.70 * math.sqrt((k + 0.5) / 48)
    x, y = math.cos(a) * r, math.sin(a) * r
    if k % 3 == 0:
        p.lump("rock_dark", (x, y, 0.645), (0.10, 0.08, 0.06), turn=(k, k * 2, a))
    else:
        for j in range(4):
            b = a + j * math.pi / 2
            p.leaf("foliage_soot", (x, y, 0.625), (math.cos(b), math.sin(b), 0.7 + 0.3 * (k % 2)), 0.13 + 0.02 * (k % 3), 0.05, 0.008)


def mushroom(sx, sy, sz, h, cap_r, cap_h, lean, turn, gills, spots):
    tx = sx + math.sin(lean) * math.cos(turn) * h
    ty = sy + math.sin(lean) * math.sin(turn) * h
    tz = sz + math.cos(lean) * h
    mid = ((sx + tx) / 2 - 0.02 * math.cos(turn), (sy + ty) / 2 - 0.02 * math.sin(turn), (sz + tz) / 2)
    p.tube("bark_soot", [(sx, sy, sz), mid, (tx, ty, tz)], cap_r * 0.17, sides=8, taper=0.7)
    p.loop_rope("bark_soot", (mid[0] * 0.3 + tx * 0.7, mid[1] * 0.3 + ty * 0.7, mid[2] * 0.3 + tz * 0.7), cap_r * 0.15, cap_r * 0.045, segs=12, sides=4)
    p.turned("fungus_cap", (tx, ty, tz), ((cap_r * 0.96, -0.02), (cap_r, 0.015), (cap_r * 0.90, cap_h * 0.38), (cap_r * 0.68, cap_h * 0.70),
                                          (cap_r * 0.38, cap_h * 0.91), (cap_r * 0.08, cap_h)), segs=14)
    p.turned("fungus_glow", (tx, ty, tz - 0.045), ((cap_r * 0.18, 0.0), (cap_r * 0.82, 0.02)), segs=14, smooth=False)
    for k in range(gills):
        a = 2 * math.pi * k / gills
        p.leaf("fungus_cap", (tx + math.cos(a) * cap_r * 0.18, ty + math.sin(a) * cap_r * 0.18, tz - 0.046), (math.cos(a), math.sin(a), 0.05),
               cap_r * 0.74, cap_r * 0.07, 0.012)
    for k in range(spots):
        a = k * 2.39996
        u = 0.28 + 0.55 * k / spots
        r = cap_r * math.cos(u * 1.35)
        p.lump("fungus_glow", (tx + math.cos(a) * r * 0.99, ty + math.sin(a) * r * 0.99, tz + cap_h * math.sin(u * 1.35) * 0.96),
               (cap_r * 0.16, cap_r * 0.16, cap_r * 0.09))


mushroom(0.0, 0.0, 0.62, 0.68, 0.56, 0.36, 0.0, 0.0, 20, 11)
mushroom(0.42, 0.22, 0.62, 0.50, 0.30, 0.22, 0.18, 0.4, 13, 7)
mushroom(-0.40, 0.26, 0.62, 0.46, 0.28, 0.20, -0.20, 1.1, 13, 6)
mushroom(0.08, -0.44, 0.62, 0.42, 0.26, 0.19, 0.16, -1.5, 12, 6)
mushroom(-0.34, -0.30, 0.62, 0.34, 0.20, 0.15, -0.18, -0.8, 10, 4)
for x, y, h, r in ((0.52, -0.30, 0.16, 0.07), (0.60, -0.18, 0.11, 0.05), (-0.56, -0.02, 0.20, 0.075), (-0.20, 0.54, 0.13, 0.06), (0.24, 0.52, 0.18, 0.065)):
    p.tube("bark_soot", [(x, y, 0.62), (x * 1.04, y * 1.04, 0.62 + h)], r * 0.22, sides=6)
    p.turned("fungus_glow", (x * 1.04, y * 1.04, 0.60 + h), ((r, 0.0), (r * 0.8, r * 0.6), (r * 0.1, r)), segs=12)

p.tube("brass", [(0.62, -0.62, 0.06), (0.74, -0.74, 0.20), (0.71, -0.71, 0.78), (0.54, -0.54, 0.83), (0.48, -0.48, 0.74)], 0.035, sides=10)
p.loop_rope("iron_rust", (0.72, -0.72, 0.52), 0.042, 0.014, segs=14)
p.valve_wheel((0.76, -0.76, 0.46), 0.08, axis="Y", spokes=6)
p.tube("iron", [(0.72, -0.72, 0.46), (0.76, -0.76, 0.46)], 0.016, sides=6)
p.finish()
