"""Dampfzug: Victorian steampunk locomotive and two livery passenger carriages with lit clerestory windows and spoked wheels."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from city_kit import Piece  # noqa: E402

p = Piece("transit_train")
CAR_W = 2.70
HW = CAR_W * 0.5
CAR_FLOOR = 1.05


def bogie(cx, wheel_r=0.45):
    p.box("iron", (cx, 0.0, 0.50), (2.95, 1.66, 0.28))
    for dx in (-0.90, 0.90):
        p.beam("iron", (cx + dx, -0.82, wheel_r), (cx + dx, 0.82, wheel_r), 0.09, 0.09)
        for sy in (-1, 1):
            p.wheel((cx + dx, sy * 0.72, wheel_r), wheel_r, axle="Y", spokes=6, width=0.11)


def carriage(x0, x1, livery):
    cx = 0.5 * (x0 + x1)
    length = x1 - x0
    eave = CAR_FLOOR + 2.35
    roof = CAR_FLOOR + 2.95

    p.box("iron", (cx, 0.0, CAR_FLOOR - 0.14), (length, CAR_W - 0.12, 0.28))
    p.box(livery, (cx, 0.0, CAR_FLOOR + 0.48), (length, CAR_W, 0.96))
    p.box("brass", (cx, 0.0, CAR_FLOOR + 1.00), (length + 0.04, CAR_W + 0.05, 0.10))
    p.box(livery, (cx, 0.0, eave - 0.18), (length, CAR_W, 0.36))
    p.box("brass", (cx, 0.0, eave + 0.02), (length + 0.06, CAR_W + 0.08, 0.08))

    win_w, pier = 1.04, 0.42
    n = int((length - 1.2) // (win_w + pier))
    start = x0 + (length - n * (win_w + pier) + pier) * 0.5
    p.box(livery, (x0 + 0.32, 0.0, CAR_FLOOR + 1.52), (0.64, CAR_W, 0.96))
    p.box(livery, (x1 - 0.32, 0.0, CAR_FLOOR + 1.52), (0.64, CAR_W, 0.96))
    for k in range(n):
        wx = start + k * (win_w + pier) + win_w * 0.5
        if k < n - 1:
            px = wx + (win_w + pier) * 0.5
            p.box(livery, (px, 0.0, CAR_FLOOR + 1.52), (pier, CAR_W, 0.96))
            p.box("brass", (px, 0.0, CAR_FLOOR + 1.52), (0.06, CAR_W + 0.03, 0.96))
        for sy in (-1, 1):
            p.box("glass_lit", (wx, sy * (HW - 0.04), CAR_FLOOR + 1.52), (win_w, 0.04, 0.94))
            p.box("brass", (wx, sy * (HW + 0.01), CAR_FLOOR + 1.07), (win_w + 0.04, 0.05, 0.05))
            p.box("brass", (wx, sy * (HW + 0.01), CAR_FLOOR + 1.98), (win_w + 0.04, 0.05, 0.05))
            p.box("brass", (wx, sy * (HW - 0.01), CAR_FLOOR + 1.52), (0.04, 0.04, 0.92))

    for sy in (-1, 1):
        p.quad_block("copper", [
            (x0 - 0.14, sy * (HW + 0.12), eave), (x1 + 0.14, sy * (HW + 0.12), eave),
            (x1 + 0.14, 0.0, roof), (x0 - 0.14, 0.0, roof),
        ], 0.07)
    p.box("brass", (cx, 0.0, roof + 0.06), (length - 0.8, 0.18, 0.10))
    for vx in (x0 + 2.6, cx, x1 - 2.6):
        p.cyl("iron", (vx, 0.0, roof + 0.08), 0.12, 0.14, 0.20, segs=8)
        p.cone("brass", (vx, 0.0, roof + 0.28), 0.18, 0.10, segs=8)

    bogie(x0 + 2.4)
    bogie(x1 - 2.4)
    p.box("iron", (x1 + 0.18, 0.0, CAR_FLOOR + 0.02), (0.38, 0.50, 0.24))


x0, x1 = -22.0, -7.2
frame_z = 0.95
p.box("iron", (0.5 * (x0 + x1), 0.0, frame_z - 0.15), (x1 - x0, CAR_W - 0.20, 0.30))

boiler_x0, boiler_x1 = x0 + 1.2, x1 - 4.2
cz = frame_z + 1.05
p.cyl("iron", (boiler_x0, 0.0, cz), 1.00, 1.00, boiler_x1 - boiler_x0, segs=18, rot=(0, math.pi / 2, 0))
p.cyl("brass", (boiler_x0 - 0.06, 0.0, cz), 0.96, 0.86, 0.12, segs=18, rot=(0, math.pi / 2, 0))
for k in range(5):
    bx = boiler_x0 + 0.4 + k * ((boiler_x1 - boiler_x0 - 0.8) / 4.0)
    p.cyl("brass", (bx, 0.0, cz), 1.04, 1.04, 0.16, segs=18, rot=(0, math.pi / 2, 0))
for sy in (-1, 1):
    p.beam("brass", (boiler_x0 + 0.2, sy * 1.10, cz + 0.12), (boiler_x1, sy * 1.10, cz + 0.12), 0.055, 0.055)
    p.box("iron_rust", (0.5 * (boiler_x0 + boiler_x1), sy * 1.18, frame_z + 0.06), (boiler_x1 - boiler_x0, 0.32, 0.08))

stack_x = boiler_x0 + 1.0
p.cyl("iron", (stack_x, 0.0, cz + 0.90), 0.32, 0.42, 1.28, segs=12)
p.cyl("brass", (stack_x, 0.0, cz + 2.12), 0.50, 0.52, 0.18, segs=12)
p.dome("brass", (boiler_x0 + 3.2, 0.0, cz + 0.92), 0.40, 0.48, segs=12, rings=4)
p.dome("brass", (boiler_x0 + 4.7, 0.0, cz + 0.92), 0.32, 0.38, segs=12, rings=4)

p.cyl("brass", (boiler_x0 - 0.34, 0.0, cz + 0.22), 0.28, 0.24, 0.32, segs=12, rot=(0, math.pi / 2, 0))
p.cyl("lamp_glow", (boiler_x0 - 0.38, 0.0, cz + 0.22), 0.22, 0.22, 0.06, segs=12, rot=(0, math.pi / 2, 0))

p.box("iron", (boiler_x0 - 0.18, 0.0, frame_z + 0.10), (0.36, CAR_W, 0.65))
p.beam("brass", (boiler_x0 - 1.08, 0.0, 0.22), (boiler_x0 - 0.34, -HW, frame_z - 0.20), 0.10, 0.10)
p.beam("brass", (boiler_x0 - 1.08, 0.0, 0.22), (boiler_x0 - 0.34, HW, frame_z - 0.20), 0.10, 0.10)
for sy in (-1, 1):
    for k in range(5):
        t = k / 4.0
        bx = boiler_x0 - 1.05 + t * 0.70
        by = sy * t * HW
        p.beam("iron", (bx, by, 0.16), (boiler_x0 - 0.34, by * 0.92, frame_z - 0.22), 0.075, 0.075)

cab_x0, cab_x1 = boiler_x1, x1 - 0.55
p.box("planks_dark", (0.5 * (cab_x0 + cab_x1), 0.0, frame_z + 1.35), (cab_x1 - cab_x0, CAR_W, 2.70))
p.box("copper", (0.5 * (cab_x0 + cab_x1), 0.0, frame_z + 2.80), (cab_x1 - cab_x0 + 0.65, CAR_W + 0.34, 0.20))
p.box("brass", (0.5 * (cab_x0 + cab_x1), 0.0, frame_z + 2.92), (cab_x1 - cab_x0 + 0.30, 0.16, 0.08))
for sy in (-0.60, 0.60):
    p.box("glass_lit", (cab_x0 - 0.03, sy, frame_z + 1.85), (0.05, 0.56, 0.70))
for sy in (-1, 1):
    p.box("glass_lit", (0.5 * (cab_x0 + cab_x1), sy * (HW + 0.02), frame_z + 1.85), (1.35, 0.04, 0.75))
    p.box("brass", (0.5 * (cab_x0 + cab_x1), sy * (HW + 0.03), frame_z + 1.02), (cab_x1 - cab_x0 + 0.04, 0.05, 0.10))

for wx in (x0 + 2.2, x0 + 4.0, x0 + 5.8):
    p.beam("iron", (wx, -0.92, 0.78), (wx, 0.92, 0.78), 0.12, 0.12)
    for sy in (-1, 1):
        p.wheel((wx, sy * 0.80, 0.78), 0.78, axle="Y", spokes=8, width=0.14)
for sy in (-1, 1):
    p.beam("brass", (x0 + 2.2, sy * 0.94, 0.78), (x0 + 5.8, sy * 0.94, 0.78), 0.08, 0.12)
bogie(x1 - 1.6, 0.42)
p.box("iron", (x1 - 0.25, 0.0, frame_z + 0.02), (0.55, 0.50, 0.24))

carriage(-6.6, 6.6, "fabric_red")
carriage(7.2, 20.4, "fabric_green")
p.finish(11000, glb_rel="../transit/train.glb")
