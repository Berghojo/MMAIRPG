"""Gaslaterne: fluted cast-iron street lamp with a ladder bar, brass collars and a four-sided glazed lantern."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from dressing_kit import Dressed  # noqa: E402

FLUTES = 10
p = Dressed("lamp_post")
p.box("ashlar_dark", (0.0, 0.0, 0.03), (0.40, 0.38, 0.06))
p.turned("iron", (0, 0, 0.06), ((0.165, 0.0), (0.165, 0.05), (0.135, 0.09), (0.125, 0.30), (0.140, 0.36), (0.120, 0.42), (0.085, 0.50), (0.070, 0.62)), segs=16)
for k in range(4):
    a = k * math.pi / 2 + math.pi / 4
    p.box("brass", (math.cos(a) * 0.128, math.sin(a) * 0.128, 0.21), (0.012, 0.055, 0.13), rot=(0, 0, a))
p.turned("brass", (0, 0, 0.66), ((0.074, 0.0), (0.086, 0.02), (0.074, 0.045)), segs=16)
bm = p._bm("iron")
rings = []
for z, r in ((0.60, 0.058), (1.60, 0.050), (2.72, 0.040)):
    rings.append([bm.verts.new((math.cos(a) * q, math.sin(a) * q, z)) for a, q in ((math.tau * k / (2 * FLUTES), r * (1.0 if k % 2 else 0.80)) for k in range(2 * FLUTES))])
for low, high in zip(rings[:-1], rings[1:]):
    for k in range(2 * FLUTES):
        n = (k + 1) % (2 * FLUTES)
        bm.faces.new((low[k], low[n], high[n], high[k])).smooth = True
p.turned("brass", (0, 0, 1.58), ((0.052, 0.0), (0.066, 0.02), (0.052, 0.045)), segs=16)
p.turned("iron", (0, 0, 2.66), ((0.045, 0.0), (0.075, 0.03), (0.078, 0.07), (0.048, 0.12), (0.034, 0.24), (0.034, 0.40)), segs=14)
p.tube("iron", [(-0.345, 0, 2.735), (0.345, 0, 2.735)], 0.014, sides=6)
for side in (-1, 1):
    p.ball("brass", (side * 0.335, 0, 2.735), (0.044, 0.044, 0.044), detail=1)
    p.tube("iron", [(side * 0.04, 0, 2.58), (side * 0.15, 0, 2.60), (side * 0.20, 0, 2.70)], 0.010, sides=5)

LOW, HIGH, NARROW, WIDE = 3.16, 3.56, 0.105, 0.172
p.turned("iron", (0, 0, 3.04), ((0.034, 0.0), (0.060, 0.03), (0.105, 0.09), (0.150, 0.115), (0.150, 0.130)), segs=8, yaw=math.pi / 8, smooth=False)
for side in (-1, 1):
    p.tube("iron", [(0, side * 0.03, 2.92), (0, side * 0.12, 2.98), (0, side * 0.115, 3.13)], 0.010, sides=5)
CORNERS = ((-1, -1), (1, -1), (1, 1), (-1, 1))
glass = p._bm("lamp_glow")
for k in range(4):
    (ax, ay), (bx, by) = CORNERS[k], CORNERS[(k + 1) % 4]
    inset = 0.93
    glass.faces.new([glass.verts.new(q) for q in ((ax * NARROW * inset, ay * NARROW * inset, LOW), (bx * NARROW * inset, by * NARROW * inset, LOW),
                                                  (bx * WIDE * inset, by * WIDE * inset, HIGH), (ax * WIDE * inset, ay * WIDE * inset, HIGH))])
    p.beam("iron", (ax * NARROW, ay * NARROW, LOW - 0.01), (ax * WIDE, ay * WIDE, HIGH), 0.020, 0.020)
    p.beam("iron", ((ax + bx) * NARROW / 2, (ay + by) * NARROW / 2, LOW), ((ax + bx) * WIDE / 2, (ay + by) * WIDE / 2, HIGH), 0.010, 0.010)
    share = 0.62
    wide = NARROW + (WIDE - NARROW) * share
    z = LOW + (HIGH - LOW) * share
    p.beam("iron", (ax * wide, ay * wide, z), (bx * wide, by * wide, z), 0.010, 0.010)
p.box("iron", (0, 0, LOW - 0.005), (0.235, 0.235, 0.025))
p.box("brass", (0, 0, HIGH + 0.008), (0.385, 0.385, 0.024))
roof = p._bm("copper")
eaves = [roof.verts.new((x * 0.190, y * 0.190, HIGH + 0.02)) for x, y in CORNERS]
bend = [roof.verts.new((x * 0.112, y * 0.112, HIGH + 0.115)) for x, y in CORNERS]
neck = [roof.verts.new((x * 0.050, y * 0.050, HIGH + 0.165)) for x, y in CORNERS]
for low, high in ((eaves, bend), (bend, neck)):
    for k in range(4):
        roof.faces.new((low[k], low[(k + 1) % 4], high[(k + 1) % 4], high[k]))
roof.faces.new(eaves[::-1])
p.turned("iron", (0, 0, HIGH + 0.155), ((0.050, 0.0), (0.050, 0.05), (0.075, 0.062), (0.030, 0.10)), segs=10)
p.turned("brass", (0, 0, HIGH + 0.25), ((0.022, 0.0), (0.032, 0.025), (0.012, 0.055), (0.004, 0.115)), segs=8)
p.finish()
