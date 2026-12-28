"""Kuehlturm: brick hyperboloid on a ring of raking iron legs over a water basin, open at the top, with ribs, galleries and a ladder."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

SHELL = ((7.65, 0.0), (6.55, 5.2), (5.55, 11.2), (4.95, 17.5), (4.85, 22.0), (5.25, 26.5), (6.05, 30.8))
FOOT, WALL, RIBS = 2.80, 0.55, 24


def radius_at(z):
    for (r0, z0), (r1, z1) in zip(SHELL[:-1], SHELL[1:]):
        if z <= z1:
            return r0 + (r1 - r0) * (z - z0) / (z1 - z0)
    return SHELL[-1][0]


def around(angle, r, z):
    return math.cos(angle) * r, math.sin(angle) * r, z


p = Piece("cooling_tower_hyper")
p.cyl("ashlar_dark", (0, 0, -1.50), 8.20, 8.00, 2.10, segs=18, smooth=False)
p.lathe("ashlar", (0, 0, 0.55), [(7.0, 0.0), (8.05, 0.0), (8.05, 0.55), (7.0, 0.55), (7.0, 0.0)], segs=36, smooth=False)
p.cyl("water", (0, 0, 0.60), 7.02, 7.02, 0.22, segs=24)
inside = [(r - WALL, z) for r, z in SHELL]
p.lathe("brick_soot", (0, 0, FOOT), [inside[0], *SHELL, (SHELL[-1][0] + 0.28, 31.0), (SHELL[-1][0] + 0.28, 31.7), (SHELL[-1][0] - WALL, 31.7)], segs=48)
p.lathe("iron", (0, 0, FOOT), [*inside[::-1][0:1], (inside[-1][0], 31.6), *inside[::-1][1:]], segs=36)
p.cyl("cavern_molten", (0, 0, 27.0), 4.55, 4.55, 0.30, segs=28)

for k in range(RIBS):
    a = math.tau * k / RIBS
    for (r0, z0), (r1, z1) in zip(SHELL[:-1], SHELL[1:]):
        p.beam("brick_red" if k % 3 == 0 else "ashlar_dark", around(a, r0 + 0.06, FOOT + z0), around(a, r1 + 0.06, FOOT + z1), 0.30, 0.34)
    b = math.tau / RIBS
    foot = around(a, 7.60, 1.05)
    for side in (-1, 1):
        p.beam("iron", foot, around(a + side * b / 2, 7.45, FOOT + 0.10), 0.26, 0.26)
    p.box("ashlar_dark", (foot[0], foot[1], 1.18), (0.62, 0.62, 0.34), rot=(0, 0, a))

for z, wide in ((0.05, 0.22), (7.70, 0.16), (15.60, 0.16), (23.60, 0.16)):
    r = radius_at(z)
    p.lathe("brass" if wide < 0.2 else "iron_rust", (0, 0, FOOT + z), [(r - 0.05, 0.0), (r + wide + 0.14, 0.0), (r + wide + 0.14, 0.42), (r - 0.05, 0.42), (r - 0.05, 0.0)], segs=48, smooth=False)
    for k in range(RIBS):
        a = math.tau * (k + 0.5) / RIBS
        p.dome("iron", around(a, r + wide + 0.13, FOOT + z + 0.12), 0.12, 0.16, segs=6, rings=2)

for z in (15.30, 31.72):
    r = radius_at(min(z, 30.8)) + (0.28 if z > 30 else 0.1)
    p.lathe("iron_rust", (0, 0, FOOT + z), [(r - 0.1, 0.0), (r + 1.05, 0.0), (r + 1.05, 0.12), (r - 0.1, 0.12), (r - 0.1, 0.0)], segs=48, smooth=False)
    for level in (0.62, 1.12):
        p.lathe("iron", (0, 0, FOOT + z + level), [(r + 0.94, 0.0), (r + 1.02, 0.0), (r + 1.02, 0.08), (r + 0.94, 0.08), (r + 0.94, 0.0)], segs=48, smooth=False)
    for k in range(RIBS):
        a = math.tau * k / RIBS
        p.beam("iron", around(a, r + 0.98, FOOT + z + 0.1), around(a, r + 0.98, FOOT + z + 1.14), 0.07, 0.07)
        p.beam("iron", around(a, r + 0.95, FOOT + z), around(a, r + 0.02, FOOT + z - 0.85), 0.11, 0.11)

for k in range(8):
    a = math.tau * (k + 0.5) / 8
    for z in (11.4, 27.2):
        r = radius_at(z)
        x, y, _ = around(a, r + 0.02, 0)
        p.window(x, y, FOOT + z, 0.78, 1.7, a + math.pi / 2, "amber_window", "iron")

LADDER = -math.pi / 2 + math.tau / RIBS * 0.5
heights = [0.4 + 1.55 * k for k in range(20)]
for side in (-0.045, 0.045):
    for z0, z1 in zip(heights[:-1], heights[1:]):
        p.beam("iron", around(LADDER + side, radius_at(z0) + 0.55, FOOT + z0), around(LADDER + side, radius_at(z1) + 0.55, FOOT + z1), 0.07, 0.07)
for k in range(58):
    z = 0.5 + 0.5 * k
    r = radius_at(z) + 0.55
    p.beam("iron", around(LADDER - 0.045, r, FOOT + z), around(LADDER + 0.045, r, FOOT + z), 0.045, 0.045)

PIPE = 0.13
points = [around(PIPE, 8.6, 0.0), around(PIPE, 8.6, 5.2), around(PIPE, 8.2, 6.4), around(PIPE, radius_at(5.4) - 0.1, 7.6)]
p.pipe("copper", points, 0.42)
p.valve_wheel(around(PIPE, 9.15, 3.0), 0.55, axis="X")
p.portal(*around(-math.pi / 2, 7.75, 0.60)[:2], 1.05, 2.0, 2.9, 0.0, leaf="iron", frame="ashlar")
p.finish()
