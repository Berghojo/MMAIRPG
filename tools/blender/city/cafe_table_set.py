"""Strassencafe: Parisian bistro table with striped market parasol, brass cups and three hoop-back iron chairs."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("cafe_table_set")
p.cyl("iron", (0, 0, 0.0), 0.30, 0.22, 0.08, segs=12)
p.cyl("iron", (0, 0, 0.08), 0.065, 0.055, 0.74, segs=10)
p.cyl("brass", (0, 0, 0.44), 0.085, 0.085, 0.06, segs=10)
for k in range(3):
    a = k * 2.0 * math.pi / 3.0
    ca, sa = math.cos(a), math.sin(a)
    p.beam("iron", (ca * 0.06, sa * 0.06, 0.24), (ca * 0.34, sa * 0.34, 0.02), 0.045, 0.05)
    p.beam("iron", (ca * 0.06, sa * 0.06, 0.66), (ca * 0.44, sa * 0.44, 0.80), 0.035, 0.035)

p.cyl("planks", (0, 0, 0.81), 0.72, 0.72, 0.055, segs=16)
p.torus_ring("brass", (0, 0, 0.838), 0.72, 0.026, segs=16, tube_segs=5)
for cx, cy in ((0.30, -0.22), (-0.28, 0.24)):
    p.cyl("plaster_cream", (cx, cy, 0.865), 0.085, 0.095, 0.014, segs=8)
    p.cyl("plaster_cream", (cx, cy, 0.878), 0.045, 0.055, 0.065, segs=8)

p.cyl("brass", (0, 0, 0.86), 0.042, 0.038, 2.26, segs=8)
p.cyl("brass", (0, 0, 2.48), 0.075, 0.075, 0.08, segs=8)
PANELS = 8
R_OUT = 1.44
Z_EAVE = 2.48
Z_PEAK = 3.12
for k in range(PANELS):
    a0 = 2.0 * math.pi * k / PANELS
    a1 = 2.0 * math.pi * (k + 1) / PANELS
    p0 = (math.cos(a0) * R_OUT, math.sin(a0) * R_OUT, Z_EAVE)
    p1 = (math.cos(a1) * R_OUT, math.sin(a1) * R_OUT, Z_EAVE)
    apex = (0.0, 0.0, Z_PEAK)
    mat = "fabric_cream" if k % 2 else "fabric_red"
    p.quad_sheet(mat, p0, p1, (p1[0] * 0.04, p1[1] * 0.04, Z_PEAK), (p0[0] * 0.04, p0[1] * 0.04, Z_PEAK))
    p.quad_sheet(mat, p0, p1, (p1[0] * 1.01, p1[1] * 1.01, Z_EAVE - 0.16), (p0[0] * 1.01, p0[1] * 1.01, Z_EAVE - 0.16))
    p.beam("timber", (0.0, 0.0, Z_EAVE + 0.02), (p0[0] * 0.96, p0[1] * 0.96, Z_EAVE), 0.028, 0.028)
p.cone("brass", (0, 0, Z_PEAK), 0.07, 0.16, segs=8)

for k in range(3):
    a = k * 2.0 * math.pi / 3.0 + 0.35
    ca, sa = math.cos(a), math.sin(a)
    tx, ty = -sa, ca
    cx, cy = ca * 1.04, sa * 1.04
    p.cyl("timber", (cx, cy, 0.45), 0.25, 0.25, 0.045, segs=12)
    p.torus_ring("iron", (cx, cy, 0.18), 0.19, 0.014, segs=12, tube_segs=4)
    for leg in range(4):
        la = a + leg * math.pi / 2.0 + math.pi / 4.0
        lx, ly = math.cos(la), math.sin(la)
        p.beam("iron", (cx + lx * 0.21, cy + ly * 0.21, 0.0), (cx + lx * 0.18, cy + ly * 0.18, 0.46), 0.026, 0.026)
    hoop = []
    for s in range(7):
        u = s / 6.0
        ang = math.pi * u
        hx = cx + ca * 0.24 + tx * math.cos(ang) * 0.22
        hy = cy + sa * 0.24 + ty * math.cos(ang) * 0.22
        hz = 0.47 + math.sin(ang) * 0.45
        hoop.append((hx, hy, hz))
    for q0, q1 in zip(hoop[:-1], hoop[1:]):
        p.beam("iron", q0, q1, 0.028, 0.028)
    for ox in (-0.11, 0.0, 0.11):
        top_z = 0.47 + math.sqrt(max(0.0, 1.0 - (ox / 0.22) ** 2)) * 0.44
        p.beam("brass", (cx + ca * 0.24 + tx * ox, cy + sa * 0.24 + ty * ox, 0.48),
               (cx + ca * 0.24 + tx * ox, cy + sa * 0.24 + ty * ox, top_z), 0.018, 0.018)

p.finish(2200)
