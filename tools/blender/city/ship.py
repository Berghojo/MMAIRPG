"""Dampfklipper: three-masted steampunk harbor clipper with lofted hull, lit stern castle, funnel, lifeboats and sails."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("ship")
sections = [
    (-17.0, 2.3, 0.4, 3.9),
    (-13.2, 3.6, -1.2, 3.5),
    (-6.0, 4.25, -1.5, 3.0),
    (4.0, 4.25, -1.5, 3.0),
    (13.0, 3.25, -1.2, 3.3),
    (19.0, 1.15, -0.4, 3.9),
    (22.5, 0.12, 1.0, 4.3),
]
bm = p._bm("planks_dark")
rings = []
for y, hw, zbot, ztop in sections:
    pts = [
        (0.0, y, zbot),
        (hw * 0.72, y, zbot + 0.55),
        (hw, y, (zbot + ztop) * 0.52),
        (hw * 0.96, y, ztop),
        (-hw * 0.96, y, ztop),
        (-hw, y, (zbot + ztop) * 0.52),
        (-hw * 0.72, y, zbot + 0.55),
    ]
    rings.append([bm.verts.new(pt) for pt in pts])
n = len(rings[0])
for r0, r1 in zip(rings[:-1], rings[1:]):
    for k in range(n):
        kn = (k + 1) % n
        f = bm.faces.new((r0[k], r0[kn], r1[kn], r1[k]))
        f.smooth = (k != 3)
bm.faces.new(rings[0][::-1])
bm.faces.new(rings[-1])

for k in range(len(sections) - 1):
    y0, hw0, _, zt0 = sections[k]
    y1, hw1, _, zt1 = sections[k + 1]
    for sx in (-1, 1):
        p.beam("brass", (sx * hw0 * 0.98, y0, zt0 + 0.05), (sx * hw1 * 0.98, y1, zt1 + 0.05), 0.18, 0.22)
        p.beam("timber", (sx * hw0 * 0.95, y0, zt0 + 0.55), (sx * hw1 * 0.95, y1, zt1 + 0.55), 0.14, 0.14)

p.box("planks", (0.0, 0.0, 3.05), (7.20, 26.0, 0.22))
p.box("planks_dark", (0.0, -12.6, 4.75), (6.10, 7.60, 2.85))
p.box("brass", (0.0, -12.6, 6.22), (6.45, 7.95, 0.28))
p.box("planks", (0.0, -12.6, 6.40), (5.80, 7.20, 0.14))
for sx in (-2.95, 2.95):
    p.beam("timber", (sx, -16.2, 7.15), (sx, -9.0, 7.15), 0.14, 0.14)
    for y in (-16.0, -13.6, -11.2, -9.0):
        p.cyl("brass", (sx, y, 6.40), 0.07, 0.07, 0.78, segs=6)
p.beam("timber", (-2.95, -16.2, 7.15), (2.95, -16.2, 7.15), 0.14, 0.14)
p.wheel((0.0, -10.8, 7.15), 0.65, axle="Y", rim="brass", spokes=8, width=0.08)

for wx in (-1.9, 0.0, 1.9):
    p.box("amber_window", (wx, -16.46, 4.80), (1.15, 0.14, 1.35))
    p.box("brass", (wx, -16.50, 4.80), (0.08, 0.10, 1.38))
for sx in (-3.08, 3.08):
    for wy in (-14.2, -11.4):
        p.box("amber_window", (sx, wy, 4.80), (0.14, 1.25, 1.15))
p.hanging_lantern((-2.95, -16.55, 6.75), scale=1.05)
p.hanging_lantern((2.95, -16.55, 6.75), scale=1.05)

p.box("iron_rust", (0.0, -3.2, 4.20), (3.40, 4.80, 2.25))
p.box("brass", (0.0, -3.2, 5.36), (3.65, 5.05, 0.22))
p.cyl("iron", (0.0, -3.2, 5.40), 0.92, 0.84, 7.40, segs=14)
for z in (7.4, 10.2, 12.4):
    p.cyl("brass", (0.0, -3.2, z), 0.98, 0.98, 0.28, segs=14)
p.pipe("copper", [(1.05, -3.2, 5.45), (1.05, -3.2, 11.40)], 0.16)

for sx in (-1, 1):
    p.box("planks", (sx * 3.85, 3.8, 4.05), (1.10, 4.40, 0.72), bevel=0.12)
    for dy in (-1.8, 1.8):
        p.beam("iron", (sx * 3.85, 3.8 + dy, 3.15), (sx * 4.35, 3.8 + dy, 5.10), 0.12, 0.12)
    p.box("iron", (sx * 2.15, 18.2, 2.25), (0.28, 0.95, 1.35))

p.crate((0.0, 6.4, 3.72), (2.40, 3.20, 1.15), planks="planks_dark", frame="timber")
p.barrel((-1.8, 7.0, 3.15), radius=0.42, height=1.05)
p.barrel((1.8, 7.0, 3.15), radius=0.42, height=1.05)

p.beam("timber", (0.0, 19.2, 3.85), (0.0, 29.0, 7.05), 0.38, 0.38)
p.beam("iron", (0.0, 22.0, 2.60), (0.0, 28.6, 6.90), 0.10, 0.10)

masts = ((-7.8, 20.5, 4.2), (1.8, 23.6, 5.2), (11.6, 19.8, 4.4))
for my, mh, span in masts:
    p.cyl("timber", (0.0, my, 3.05), 0.36, 0.16, mh, segs=10)
    p.cyl("planks_dark", (0.0, my, 3.05 + mh * 0.58), 1.05, 1.15, 0.28, segs=10)
    p.torus_ring("brass", (0.0, my, 3.05 + mh * 0.58 + 0.65), 1.08, 0.07, segs=12, tube_segs=4)
    for sx in (-1, 1):
        p.beam("iron", (sx * 3.60, my - 1.2, 3.20), (sx * 0.45, my, 3.05 + mh * 0.58), 0.08, 0.08)
        p.beam("iron", (sx * 3.60, my + 1.2, 3.20), (sx * 0.45, my, 3.05 + mh * 0.58), 0.08, 0.08)
    for frac, sw, sh in ((0.42, span, 4.4), (0.72, span * 0.72, 3.4)):
        yz = 3.05 + mh * frac
        p.beam("timber", (-sw, my + 0.38, yz), (sw, my + 0.38, yz), 0.18, 0.18)
        p.quad_sheet("fabric_cream", (-sw * 0.94, my + 0.44, yz - 0.12), (sw * 0.94, my + 0.44, yz - 0.12),
                     (sw * 0.88, my + 1.35, yz - sh * 0.52), (-sw * 0.88, my + 1.35, yz - sh * 0.52))
        p.quad_sheet("fabric_cream", (-sw * 0.88, my + 1.35, yz - sh * 0.52), (sw * 0.88, my + 1.35, yz - sh * 0.52),
                     (sw * 0.92, my + 0.65, yz - sh), (-sw * 0.92, my + 0.65, yz - sh))
    p.quad_sheet("fabric_red", (0.0, my, 3.05 + mh - 0.2), (0.0, my - 2.8, 3.05 + mh - 0.5),
                 (0.0, my - 2.8, 3.05 + mh - 0.9), (0.0, my, 3.05 + mh - 1.1))

p.beam("iron", (0.0, -7.8, 22.8), (0.0, 1.8, 26.0), 0.08, 0.08)
p.beam("iron", (0.0, 1.8, 26.0), (0.0, 11.6, 22.2), 0.08, 0.08)
p.beam("iron", (0.0, 11.6, 22.2), (0.0, 28.6, 7.0), 0.08, 0.08)
p.finish(3800)
