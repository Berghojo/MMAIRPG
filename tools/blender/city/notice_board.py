"""Aushangtafel: timber town notice board with stone footings, shingled copper hood, lantern, seals and layered flyers."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from dressing_kit import Dressed  # noqa: E402

p = Dressed("notice_board")
for sx in (-1, 1):
    x = sx * 1.12
    p.box("ashlar_dark", (x, 0.0, 0.05), (0.30, 0.30, 0.50))
    p.box("ashlar", (x, 0.0, 0.34), (0.24, 0.24, 0.10))
    p.box("timber", (x, 0.0, 1.44), (0.16, 0.16, 2.16))
    for z in (0.42, 2.40):
        p.box("iron", (x, 0.0, z), (0.19, 0.19, 0.06))
        for sy in (-1, 1):
            p.lump("brass", (x, sy * 0.10, z), (0.035, 0.03, 0.035))
    p.beam("timber", (x, 0.0, 0.72), (sx * 0.72, 0.0, 1.04), 0.09, 0.09)
    p.beam("timber", (x, 0.0, 2.08), (sx * 0.76, 0.0, 2.44), 0.08, 0.08)
    for k, (dx, dy, s) in enumerate(((0.17, -0.10, 0.17), (-0.12, 0.17, 0.14), (0.05, -0.20, 0.11), (-0.17, -0.08, 0.13))):
        p.lump("ashlar_dark", (x + dx, dy, s * 0.22), (s, s * 0.85, s * 0.65), turn=(k * sx, k, k * 2))

for k in range(11):
    x = -0.97 + k * 0.194
    p.box("planks_dark" if k % 4 != 2 else "planks", (x, 0.0, 1.72), (0.186, 0.09 + 0.008 * (k % 2), 1.32))
for z in (1.04, 2.40):
    p.box("timber", (0.0, 0.0, z), (2.22, 0.16, 0.10))
    for k in range(9):
        for sy in (-1, 1):
            p.lump("iron", (-0.96 + k * 0.24, sy * 0.084, z), (0.035, 0.02, 0.035))
for sx in (-1.045, 1.045):
    p.box("timber", (sx, 0.0, 1.72), (0.07, 0.14, 1.28))
p.box("brass", (0.0, 0.0, 2.46), (2.18, 0.18, 0.04))


def flyer(x, z, w, h, tilt, mat, sy, layer, style):
    y = sy * (0.058 + layer * 0.008)
    ca, sa = math.cos(tilt), math.sin(tilt)

    def at(u, v, out=0.0):
        return (x + u * ca + v * sa, y + sy * out, z - u * sa + v * ca)

    p.box(mat, (x, y, z), (w, 0.010, h), rot=(0, tilt, 0))
    p.box("planks_dark", at(0, h * 0.30, 0.007), (w * 0.72, 0.005, h * 0.075), rot=(0, tilt, 0))
    if style == 1:
        p.turned("planks_dark", at(0, -h * 0.02, 0.005), ((w * 0.16, 0.0), (w * 0.15, 0.004)), segs=12, lean=(-sy * math.pi / 2, 0.0))
        p.box("planks_dark", at(0, -h * 0.19, 0.007), (w * 0.44, 0.005, h * 0.12), rot=(0, tilt, 0))
        lines = (-0.34, -0.41)
    elif style == 2:
        p.loop_rope("planks_dark", at(-w * 0.14, -h * 0.05, 0.008), w * 0.15, 0.008, tilt=(math.pi / 2, 0, 0), segs=14, sides=4)
        for k in range(6):
            a = k * math.pi / 3
            p.beam("planks_dark", at(-w * 0.14, -h * 0.05, 0.007), at(-w * 0.14 + math.cos(a) * w * 0.2, -h * 0.05 + math.sin(a) * w * 0.2, 0.007), 0.012, 0.005)
        lines = (-0.30, -0.39)
    else:
        lines = (0.14, 0.03, -0.08, -0.19, -0.30)
    for k, v in enumerate(lines):
        width = w * (0.76 - 0.13 * ((k + style) % 3))
        p.box("timber", at(-(w * 0.76 - width) / 2, h * v, 0.007), (width, 0.004, h * 0.028), rot=(0, tilt, 0))
    pin = at(0, h * 0.43, 0.012)
    p.lump("fabric_red" if style != 1 else "brass", pin, (0.045, 0.03, 0.045), detail=2)


flyers = (
    (-0.72, 1.96, 0.36, 0.42, 0.06, "plaster_cream", 1),
    (-0.18, 1.88, 0.40, 0.46, -0.04, "plaster_ochre", 2),
    (0.46, 1.98, 0.38, 0.40, 0.05, "plaster_cream", 0),
    (0.84, 1.72, 0.26, 0.34, -0.07, "plaster_ochre", 0),
    (-0.62, 1.40, 0.42, 0.36, -0.05, "plaster_ochre", 0),
    (0.06, 1.38, 0.34, 0.42, 0.04, "plaster_cream", 1),
    (0.56, 1.42, 0.32, 0.34, -0.03, "plaster_cream", 2),
)
for sy in (-1, 1):
    for k, (fx, fz, fw, fh, rot, mat, style) in enumerate(flyers):
        flyer(fx * sy * -1 if sy > 0 else fx, fz, fw, fh, rot * sy * -1, mat, sy, k % 2, (style + (sy > 0)) % 3)
    flyer(-0.42, 1.60, 0.22, 0.26, 0.14 * sy, "plaster_cream", sy, 2, 0)
    flyer(0.30, 1.70, 0.18, 0.20, -0.12 * sy, "plaster_ochre", sy, 2, 0)
    for x, z in ((-0.30, 1.66), (0.72, 1.55)):
        p.turned("fabric_red", (x, sy * 0.075, z - 0.08), ((0.045, 0.0), (0.038, 0.012), (0.018, 0.016)), segs=14, lean=(-sy * math.pi / 2, 0.0))
        for dx in (-0.025, 0.025):
            p.box("fabric_red", (x + dx, sy * 0.076, z - 0.16), (0.032, 0.006, 0.13), rot=(0, dx * 6, 0))

for sy in (-1, 1):
    p.quad_block("planks", [(-1.32, sy * 0.36, 2.425), (1.32, sy * 0.36, 2.425), (1.32, 0.0, 2.725), (-1.32, 0.0, 2.725)], 0.025)
    for row, (near, far) in enumerate(((0.385, 0.24), (0.265, 0.12), (0.145, 0.0))):
        for k in range(12):
            x0 = -1.345 + k * 0.224 + (0.03 if row == 1 else 0.0)
            x1 = min(1.36, x0 + 0.214)
            z0, z1 = 2.748 - near * 0.833 + 0.012, 2.748 - far * 0.833
            tip = (x0 + x1) / 2
            low = [(x0, sy * far, z1), (x1, sy * far, z1), (x1, sy * (near - 0.035), z0 + 0.029), (tip, sy * near, z0), (x0, sy * (near - 0.035), z0 + 0.029)]
            p.solid("copper", low, [(a, b, c + 0.016) for a, b, c in low])
p.tube("brass", [(-1.36, 0.0, 2.785), (1.36, 0.0, 2.785)], 0.042, sides=10)
for sx in (-1, 1):
    p.lump("brass", (sx * 1.315, 0.0, 2.785), (0.08, 0.085, 0.085), detail=2)
    for sy in (-1, 1):
        p.beam("brass", (sx * 1.33, sy * 0.37, 2.44), (sx * 1.33, 0.0, 2.75), 0.035, 0.045)
p.box("timber", (0.0, 0.0, 2.52), (2.40, 0.30, 0.08))
p.box("planks", (0.0, -0.165, 2.52), (0.80, 0.03, 0.11))
for k, w in enumerate((0.06, 0.09, 0.05, 0.08, 0.06, 0.09, 0.05)):
    p.box("brass", (-0.30 + k * 0.10, -0.184, 2.52), (w * 0.75, 0.012, 0.06 if k else 0.08))

p.tube("iron", [(1.12, -0.08, 2.34), (1.12, -0.22, 2.38), (1.12, -0.34, 2.34)], 0.018, sides=6)
p.tube("iron", [(1.12, -0.08, 2.14), (1.12, -0.20, 2.25), (1.12, -0.28, 2.34)], 0.011, sides=5)
p.hanging_lantern((1.12, -0.34, 2.08), scale=0.46)

p.turned("iron", (-0.82, -0.27, 0.0), ((0.07, 0.0), (0.085, 0.14), (0.09, 0.15)), segs=14)
p.loop_rope("iron", (-0.82, -0.27, 0.15), 0.09, 0.008, segs=18, sides=4)
p.tube("timber", [(-0.82, -0.27, 0.05), (-0.74, -0.33, 0.36)], 0.014, sides=8)
p.lump("plaster_cream", (-0.82, -0.27, 0.14), (0.11, 0.11, 0.035), detail=2)
for k, (x, y, turn) in enumerate(((0.62, -0.26, 0.4), (0.70, -0.21, -0.5), (0.20, -0.27, 1.2))):
    p.box("plaster_cream" if k % 2 else "plaster_ochre", (x, y, 0.006 + 0.008 * k), (0.20, 0.26, 0.006), rot=(0, 0, turn))
for k in range(3):
    p.tube("plaster_cream", [(0.90, -0.16 - 0.07 * k, 0.035), (0.62, -0.20 - 0.07 * k, 0.035)], 0.033, sides=10)
    p.loop_rope("fabric_red", (0.76, -0.18 - 0.07 * k, 0.035), 0.035, 0.007, tilt=(0, math.pi / 2, 0.14), segs=12, sides=4)
p.finish()
