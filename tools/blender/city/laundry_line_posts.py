"""Waescheleinen: two braced timber posts with sagging lines full of patched washing and a wicker basket underneath."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from dressing_kit import Dressed  # noqa: E402

p = Dressed("laundry_line_posts")
POST_X, LINE_Z, SAG = 2.30, 2.26, 0.20

for sx in (-1, 1):
    x = sx * POST_X
    p.turned("timber", (x, 0, 0.0), ((0.11, 0.0), (0.095, 0.5), (0.085, 1.6), (0.07, 2.42), (0.03, 2.48)), segs=9, lean=(0.0, sx * 0.02), smooth=False)
    head = x + sx * 0.047
    p.box("timber", (head, 0, LINE_Z + 0.03), (0.09, 1.02, 0.09))
    for sy in (-1, 1):
        p.beam("timber", (head, sy * 0.38, LINE_Z), (x + sx * 0.035, 0, 1.78), 0.055, 0.055)
        p.lump("iron", (head, sy * 0.42, LINE_Z + 0.09), (0.06, 0.06, 0.06))
    p.beam("timber", (x, 0, 0.62), (x - sx * 0.38, 0.0, 0.02), 0.07, 0.07)
    p.beam("timber", (x, 0, 0.56), (x + sx * 0.14, 0.36, 0.02), 0.07, 0.07)
    p.loop_rope("iron", (x + sx * 0.008, 0, 0.56), 0.105, 0.016, segs=14)
    p.loop_rope("iron", (x + sx * 0.04, 0, 1.84), 0.088, 0.013, segs=14)
    for k, (dx, dy) in enumerate(((0.14, -0.08), (-0.12, -0.12), (0.02, 0.16), (-0.16, 0.08))):
        p.lump("iron", (x + dx, dy, 0.04), (0.17, 0.14, 0.11), turn=(k, 0, k * 1.3))


def line_z(x):
    return LINE_Z + 0.09 - SAG * (1.0 - (x / (POST_X + 0.05)) ** 2)


for y in (-0.42, 0.42):
    p.tube("iron", [(x, y, line_z(x)) for x in (-POST_X - 0.04 + k * (POST_X * 2 + 0.08) / 14 for k in range(15))], 0.008, sides=4)


def peg(x, y):
    p.box("timber", (x, y, line_z(x) + 0.01), (0.022, 0.035, 0.085))


def hang(mat, x0, x1, y, drop, flare=0.0, billow=0.05):
    rows = []
    for j, share in enumerate((0.0, 0.3, 0.65, 1.0)):
        row = []
        for k in range(7):
            u = k / 6
            x = x0 + (x1 - x0) * u + (u - 0.5) * 2 * flare * share
            fold = billow * share * math.sin(u * math.pi * 3 + j * 0.6)
            row.append((x, y + fold, line_z(x) - drop * share - (0.025 * math.sin(u * math.pi) if j == 0 else 0.0) - 0.02 * share * (k % 2)))
        rows.append(row)
    p.cloth(mat, rows)
    peg(x0 + 0.03, y)
    peg(x1 - 0.03, y)


def shirt(mat, x, y, width, drop):
    hang(mat, x - width / 2, x + width / 2, y, drop, flare=0.02, billow=0.035)
    for side in (-1, 1):
        a = x + side * width / 2
        top = line_z(a)
        p.cloth(mat, [[(a, y, top), (a + side * 0.20, y - 0.01, top - 0.14), (a + side * 0.27, y - 0.02, top - 0.34)],
                      [(a - side * 0.02, y, top - 0.22), (a + side * 0.09, y - 0.03, top - 0.30), (a + side * 0.17, y - 0.035, top - 0.42)]])
    p.box("iron", (x, y - 0.012, line_z(x) - drop * 0.34), (0.022, 0.008, 0.022))
    p.box("iron", (x, y - 0.012, line_z(x) - drop * 0.6), (0.022, 0.008, 0.022))


def trousers(mat, x, y, width, drop):
    hang(mat, x - width / 2, x + width / 2, y, drop * 0.34, billow=0.02)
    for side in (-1, 1):
        a = x + side * width * 0.27
        top = line_z(a) - drop * 0.34
        half = width * 0.23
        p.cloth(mat, [[(a - half, y, top), (a, y + 0.015, top), (a + half, y, top)],
                      [(a - half * 0.85 + side * 0.03, y - 0.03, top - drop * 0.36), (a + side * 0.03, y, top - drop * 0.36),
                       (a + half * 0.85 + side * 0.03, y - 0.02, top - drop * 0.36)],
                      [(a - half * 0.7 + side * 0.06, y, top - drop * 0.66), (a + side * 0.06, y + 0.02, top - drop * 0.66),
                       (a + half * 0.7 + side * 0.06, y, top - drop * 0.66)]])


hang("fabric_cream", -2.02, -0.86, -0.42, 1.28, flare=0.04, billow=0.09)
shirt("fabric_red", -0.32, -0.42, 0.52, 0.72)
trousers("fabric_blue", 0.62, -0.42, 0.50, 1.08)
hang("fabric_cream", 1.20, 1.46, -0.42, 0.42)
hang("fabric_red", 1.60, 2.02, -0.42, 0.66, billow=0.06)
p.box("fabric_blue", (1.72, -0.475, line_z(1.72) - 0.36), (0.13, 0.008, 0.14), rot=(0, 0.2, 0))
shirt("fabric_blue", -1.52, 0.42, 0.50, 0.68)
hang("fabric_red", -0.96, -0.22, 0.42, 0.96, flare=0.03, billow=0.08)
shirt("fabric_cream", 0.40, 0.42, 0.56, 0.76)
hang("fabric_blue", 1.02, 1.92, 0.42, 1.12, billow=0.09)
p.box("fabric_cream", (1.34, 0.36, line_z(1.34) - 0.55), (0.18, 0.008, 0.16), rot=(0, -0.15, 0))
for x in (-0.12, 0.02):
    hang("fabric_cream", x + 0.90, x + 1.00, -0.42, 0.30, billow=0.01)

BX, BY = -0.46, -0.10
for k in range(9):
    z = 0.02 + k * 0.042
    p.loop_rope("timber", (BX, BY, z), 0.27 + 0.013 * k, 0.022, squash=0.74, segs=22)
for k in range(14):
    a = 2 * math.pi * k / 14
    p.tube("timber", [(BX + math.cos(a) * 0.28, BY + math.sin(a) * 0.207, 0.02), (BX + math.cos(a) * 0.39, BY + math.sin(a) * 0.29, 0.40)], 0.016, sides=5)
p.loop_rope("timber", (BX, BY, 0.41), 0.385, 0.034, squash=0.74, segs=26, sides=8)
p.ball("fabric_cream", (BX - 0.08, BY + 0.02, 0.36), (0.46, 0.32, 0.22), turn=(0, 0.1, 0.3))
p.ball("fabric_blue", (BX + 0.15, BY - 0.03, 0.40), (0.34, 0.28, 0.18), turn=(0.1, -0.1, -0.4))
p.cloth("fabric_red", [[(BX + 0.02, BY - 0.10, 0.47), (BX + 0.26, BY - 0.14, 0.46)], [(BX + 0.02, BY - 0.31, 0.44), (BX + 0.28, BY - 0.33, 0.43)],
                       [(BX + 0.03, BY - 0.36, 0.20), (BX + 0.27, BY - 0.37, 0.24)]])

p.turned("timber", (1.10, -0.02, 0.06), ((0.25, 0.0), (0.33, 0.28)), segs=16, smooth=False)
for z, r in ((0.10, 0.27), (0.29, 0.335)):
    p.loop_rope("iron", (1.10, -0.02, z), r, 0.014, segs=22)
for a in (0.4, 2.5, 4.6):
    p.box("timber", (1.10 + 0.24 * math.cos(a), -0.02 + 0.24 * math.sin(a), 0.05), (0.07, 0.07, 0.1))
p.ball("fabric_cream", (1.10, -0.02, 0.33), (0.48, 0.48, 0.14))
p.box("timber", (1.16, -0.04, 0.55), (0.05, 0.42, 0.46), rot=(0, 0.45, 0.15))
for k in range(5):
    p.tube("iron", [(1.02 + 0.06 * k, -0.24, 0.40 + 0.03 * k), (1.08 + 0.06 * k, 0.18, 0.40 + 0.03 * k)], 0.011, sides=5)
p.finish()
