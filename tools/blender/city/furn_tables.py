"""Moebel mit Gebrauchsspuren: laid table, shop counter, workbench, laboratory bench, filled shelf and tall bookcase."""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from dressing_kit import Dressed  # noqa: E402
from mathutils import Euler, Matrix  # noqa: E402

FINE_FROM = 0.30


class Furniture(Dressed):
    """Stands by the hundred: only thick blocks get a chamfer."""

    def box(self, mat, center, size, rot=(0.0, 0.0, 0.0), bevel=0.0):
        if bevel or sorted(size)[1] > FINE_FROM and min(size) > 0.03:
            super().box(mat, center, size, rot, bevel)
            return
        self.block(mat, Matrix.Translation(center) @ Euler(rot, "XYZ").to_matrix().to_4x4(), size, 0.0, 1)


LEG = ((0.034, 0.0), (0.040, 0.02), (0.026, 0.06), (0.030, 0.16), (0.046, 0.26), (0.030, 0.34), (0.036, 0.40))


def jar(p, mat, x, y, z, r, h, lid="brass"):
    p.turned(mat, (x, y, z), ((r * 0.86, 0.0), (r, h * 0.12), (r, h * 0.70), (r * 0.66, h * 0.86), (r * 0.66, h * 0.92)), segs=9)
    p.turned(lid, (x, y, z + h * 0.92), ((r * 0.72, 0.0), (r * 0.72, h * 0.07), (r * 0.30, h * 0.12)), segs=9)


def gear(p, mat, x, y, z, radius, thick, teeth):
    """A flat toothed disc with a hub, for wheels lying about."""
    rim = [(x + math.cos(a) * r, y + math.sin(a) * r) for a, r in ((math.tau * (k + 0.5) / (4 * teeth), radius * (1.0 if k % 4 < 2 else 0.82)) for k in range(4 * teeth))]
    p.solid(mat, [(*q, z - thick / 2) for q in rim], [(*q, z + thick / 2) for q in rim])
    p.turned("iron", (x, y, z + thick / 2), ((radius * 0.62, 0.0), (radius * 0.62, 0.002), (radius * 0.30, 0.003), (radius * 0.26, 0.012)), segs=12, smooth=False)


def flask(p, x, y, z, r, liquid):
    p.turned("glass_teal", (x, y, z), ((r * 0.5, 0.0), (r, r * 0.6), (r * 0.95, r * 1.1), (r * 0.30, r * 1.9), (r * 0.26, r * 2.7), (r * 0.36, r * 2.8)), segs=10)
    p.turned(liquid, (x, y, z + 0.002), ((r * 0.54, 0.0), (r * 1.04, r * 0.55), (r * 1.02, r * 0.90), (0.004, r * 0.91)), segs=10)


def books(p, x, y, z, volumes, deep=0.19):
    for number, (thick, tall, mat, tilt) in enumerate(volumes):
        p.box(mat, (x + thick / 2, y, z + tall / 2), (thick - 0.003, deep, tall), rot=(0, tilt, 0))
        p.box("brass", (x + thick / 2, y - deep / 2 - 0.001, z + tall * 0.76), (thick - 0.004, 0.003, 0.012), rot=(0, tilt, 0))
        x += thick + 0.012 * bool(tilt)


def candle(p, x, y, z, tall=0.11):
    p.turned("brass", (x, y, z), ((0.050, 0.0), (0.055, 0.008), (0.018, 0.018), (0.018, 0.040), (0.024, 0.048)), segs=10)
    p.turned("fabric_cream", (x, y, z + 0.045), ((0.013, 0.0), (0.013, tall), (0.006, tall + 0.004)), segs=8)
    p.turned("lamp_glow", (x, y, z + 0.052 + tall), ((0.003, 0.0), (0.008, 0.010), (0.002, 0.032)), segs=6)


p = Furniture("furn_table")
for k in range(5):
    p.box("timber" if k % 2 else "planks", (0, -0.368 + 0.184 * k, 0.759), (1.65, 0.180, 0.042))
for side in (-1, 1):
    p.box("timber", (side * 0.735, 0, 0.695), (0.05, 0.76, 0.09))
    p.box("timber", (0, side * 0.375, 0.695), (1.44, 0.035, 0.09))
    p.box("timber", (side * 0.72, 0, 0.14), (0.045, 0.72, 0.05))
    for end in (-1, 1):
        p.box("timber", (side * 0.72, end * 0.375, 0.665), (0.085, 0.085, 0.15))
        p.turned("timber", (side * 0.72, end * 0.375, 0.19), LEG, segs=10)
        p.box("timber", (side * 0.72, end * 0.375, 0.095), (0.075, 0.075, 0.19))
p.box("timber", (0, 0, 0.14), (1.42, 0.05, 0.045))
p.box("fabric_red", (0, 0, 0.7825), (0.42, 0.925, 0.005))
for side in (-1, 1):
    p.box("fabric_red", (0, side * 0.463, 0.715), (0.42, 0.005, 0.14))
    p.box("fabric_cream", (0, side * 0.466, 0.655), (0.42, 0.004, 0.022))
candle(p, 0.02, 0.04, 0.785)
for x, y in ((-0.48, -0.20), (0.50, 0.20)):
    p.turned("plaster_cream", (x, y, 0.780), ((0.060, 0.0), (0.115, 0.014), (0.118, 0.018), (0.070, 0.008)), segs=14)
    p.box("iron", (x + 0.155, y, 0.783), (0.014, 0.17, 0.004))
    p.turned("copper", (x - 0.19, y + 0.10, 0.780), ((0.036, 0.0), (0.040, 0.02), (0.036, 0.09), (0.030, 0.09), (0.030, 0.012)), segs=10)
p.turned("planks_dark", (0.14, -0.20, 0.785), ((0.060, 0.0), (0.110, 0.035), (0.125, 0.060), (0.112, 0.060), (0.060, 0.015)), segs=12)
for k in range(4):
    a = k * math.tau / 4 + 0.4
    p.ball("fabric_red" if k % 2 else "straw", (0.14 + math.cos(a) * 0.05, -0.20 + math.sin(a) * 0.05, 0.845), (0.075, 0.075, 0.07), detail=1)
p.finish("furniture/table.glb")

p = Furniture("furn_counter")
p.box("planks_dark", (0, 0.03, 0.45), (2.62, 0.62, 0.86))
p.box("timber", (0, 0.0, 0.05), (2.70, 0.74, 0.10))
p.box("timber", (0, 0, 0.895), (2.75, 0.82, 0.05), bevel=0.012)
for k in range(5):
    x = -1.04 + 0.52 * k
    p.box("timber", (x, -0.292, 0.48), (0.44, 0.024, 0.66))
    p.box("planks", (x, -0.308, 0.48), (0.32, 0.018, 0.52))
    p.ball("brass", (x, -0.322, 0.48), (0.05, 0.02, 0.05), detail=1)
for k in range(6):
    p.box("timber", (-1.30 + 0.52 * k, -0.31, 0.48), (0.07, 0.05, 0.76))
p.tube("brass", [(-1.26, -0.375, 0.20), (1.26, -0.375, 0.20)], 0.018, sides=7)
for x in (-1.04, 0.0, 1.04):
    p.tube("brass", [(x, -0.29, 0.16), (x, -0.375, 0.20)], 0.012, sides=5)
p.turned("brass", (0.70, 0.02, 0.92), ((0.095, 0.0), (0.095, 0.014), (0.020, 0.028), (0.014, 0.125)), segs=12)
p.tube("brass", [(0.53, 0.02, 1.040), (0.70, 0.02, 1.052), (0.87, 0.02, 1.040)], 0.007, sides=5)
for x in (0.53, 0.87):
    p.turned("brass", (x, 0.02, 0.955), ((0.030, 0.0), (0.075, 0.018), (0.070, 0.020), (0.030, 0.005)), segs=10)
    p.tube("iron", [(x, 0.02, 0.970), (x, 0.02, 1.040)], 0.003, sides=4)
for x, r, h, mat in ((-1.12, 0.055, 0.135, "glass_teal"), (-0.98, 0.050, 0.120, "fabric_red"), (-0.85, 0.058, 0.138, "straw")):
    jar(p, mat, x, 0.20, 0.92, r, h)
p.box("fabric_cream", (0.02, -0.05, 0.927), (0.40, 0.28, 0.012), rot=(0, 0, 0.08))
p.box("fabric_green", (0.02, -0.05, 0.921), (0.44, 0.31, 0.010), rot=(0, 0, 0.08))
p.turned("brass", (-0.36, -0.12, 0.92), ((0.055, 0.0), (0.050, 0.030), (0.020, 0.050), (0.006, 0.062)), segs=10)
p.finish("furniture/counter.glb")

p = Furniture("furn_workbench")
for k in range(4):
    p.box("planks" if k % 2 else "timber", (0, -0.330 + 0.220 * k, 0.845), (2.14, 0.216, 0.07))
for side in (-1, 1):
    for end in (-1, 1):
        p.box("timber", (side * 0.92, end * 0.34, 0.41), (0.11, 0.11, 0.80))
    p.box("timber", (side * 0.92, 0, 0.24), (0.07, 0.60, 0.09))
p.box("timber", (0, 0.36, 0.72), (1.76, 0.05, 0.16))
p.box("planks_dark", (0, 0, 0.27), (1.80, 0.66, 0.035))
for x in (-0.55, 0.0):
    p.box("planks_dark", (x, -0.02, 0.715), (0.50, 0.70, 0.19))
    p.box("timber", (x, -0.38, 0.715), (0.46, 0.022, 0.15))
    p.tube("brass", [(x - 0.06, -0.39, 0.725), (x - 0.045, -0.415, 0.705), (x + 0.045, -0.415, 0.705), (x + 0.06, -0.39, 0.725)], 0.007, sides=5)
p.box("iron", (0.56, -0.18, 0.905), (0.16, 0.26, 0.05))
p.box("iron", (0.56, -0.26, 0.985), (0.21, 0.060, 0.13))
p.box("iron", (0.56, -0.355, 0.985), (0.21, 0.055, 0.13))
p.box("ashlar_dark", (0.56, -0.306, 1.015), (0.19, 0.030, 0.06))
p.tube("iron", [(0.56, -0.20, 0.945), (0.56, -0.425, 0.945)], 0.020, sides=7)
p.tube("brass", [(0.47, -0.425, 0.945), (0.65, -0.425, 0.945)], 0.009, sides=5)
p.box("timber", (-0.62, -0.10, 0.900), (0.32, 0.034, 0.030), rot=(0, 0, 0.35))
p.box("iron", (-0.475, -0.048, 0.905), (0.055, 0.125, 0.050), rot=(0, 0, 0.35))
p.box("ashlar_dark", (-0.10, -0.14, 0.883), (0.36, 0.085, 0.004), rot=(0, 0, -0.22))
p.box("timber", (0.12, -0.19, 0.893), (0.11, 0.045, 0.024), rot=(0, 0, -0.22))
gear(p, "brass", -0.22, 0.20, 0.895, 0.095, 0.026, 10)
gear(p, "copper", -0.05, 0.25, 0.893, 0.062, 0.022, 8)
p.turned("copper", (0.92, 0.18, 0.88), ((0.060, 0.0), (0.066, 0.07), (0.020, 0.115), (0.012, 0.150)), segs=10)
p.tube("copper", [(0.92, 0.18, 1.00), (0.86, 0.12, 1.06), (0.80, 0.06, 1.05)], 0.007, sides=5)
p.box("planks", (-0.90, 0.22, 0.965), (0.28, 0.20, 0.17))
for k in range(4):
    p.tube("timber" if k % 2 else "iron", [(-0.99 + 0.06 * k, 0.22, 1.03), (-1.00 + 0.07 * k, 0.24 - 0.02 * k, 1.17 + 0.012 * k)], 0.012, sides=5)
for x, turn in ((-0.55, 0.2), (0.35, -0.3)):
    p.box("planks", (x, 0.02, 0.37), (0.38, 0.32, 0.17), rot=(0, 0, turn))
p.turned("iron", (0.80, 0.06, 0.29), ((0.10, 0.0), (0.125, 0.22), (0.115, 0.22), (0.095, 0.02)), segs=12)
p.finish("furniture/workbench.glb")

p = Furniture("furn_shelf")
WIDE, TALL, DEEP = 1.70, 2.04, 0.40
LEVELS = (0.10, 0.52, 0.94, 1.36, 1.74)
for side in (-1, 1):
    p.box("timber", (side * (WIDE / 2 - 0.025), 0.005, TALL / 2 - 0.02), (0.05, DEEP - 0.03, TALL - 0.06))
p.box("planks_dark", (0, DEEP / 2 - 0.012, TALL / 2), (WIDE - 0.08, 0.020, TALL - 0.10))
p.box("timber", (0, 0, TALL - 0.03), (WIDE, DEEP, 0.06))
p.box("timber", (0, 0.005, 0.045), (WIDE - 0.08, DEEP - 0.04, 0.09))
for z in LEVELS[:-1]:
    p.box("planks", (0, 0.0, z), (WIDE - 0.09, DEEP - 0.05, 0.032))
p.box("planks", (0, 0.0, LEVELS[-1]), (WIDE - 0.09, DEEP - 0.05, 0.032))
top = 0.016
books(p, -0.78, 0.03, LEVELS[3] + top, ((0.045, 0.25, "fabric_red", 0), (0.035, 0.22, "fabric_green", 0), (0.055, 0.27, "fabric_blue", 0), (0.040, 0.24, "planks_dark", 0),
                                        (0.035, 0.25, "fabric_red", 0), (0.050, 0.21, "fabric_cream", 0), (0.040, 0.26, "fabric_green", 0.14)))
books(p, 0.28, 0.03, LEVELS[2] + top, ((0.050, 0.28, "fabric_blue", 0), (0.040, 0.25, "fabric_blue", 0), (0.045, 0.29, "planks_dark", 0), (0.035, 0.24, "fabric_red", 0),
                                       (0.055, 0.27, "fabric_green", 0), (0.040, 0.23, "fabric_cream", 0), (0.045, 0.28, "fabric_red", 0), (0.050, 0.26, "planks_dark", 0.12)))
for x, r, h, mat in ((-0.74, 0.060, 0.20, "glass_teal"), (-0.59, 0.052, 0.17, "straw"), (-0.45, 0.060, 0.22, "fabric_red"), (-0.30, 0.050, 0.16, "glass_teal")):
    jar(p, mat, x, -0.02, LEVELS[2] + top, r, h)
for x, r, h, mat in ((0.02, 0.055, 0.19, "copper"), (0.16, 0.050, 0.15, "plaster_cream")):
    jar(p, mat, x, -0.03, LEVELS[3] + top, r, h, "timber")
p.box("planks", (0.52, 0.0, LEVELS[3] + top + 0.10), (0.42, 0.28, 0.20))
p.box("brass", (0.52, -0.145, LEVELS[3] + top + 0.12), (0.10, 0.010, 0.05))
p.box("planks", (-0.52, 0.0, LEVELS[1] + top + 0.13), (0.50, 0.30, 0.26))
p.box("fabric_cream", (-0.52, -0.155, LEVELS[1] + top + 0.15), (0.18, 0.008, 0.10))
p.turned("copper", (0.02, -0.01, LEVELS[1] + top), ((0.11, 0.0), (0.14, 0.06), (0.13, 0.20), (0.07, 0.25), (0.08, 0.28)), segs=12)
for k, (x, mat) in enumerate(((0.42, "fabric_blue"), (0.42, "fabric_cream"), (0.42, "fabric_red"))):
    p.box(mat, (x + 0.008 * k, 0.0, LEVELS[1] + top + 0.035 + 0.068 * k), (0.38 - 0.02 * k, 0.27, 0.064), bevel=0.02)
p.sack("fabric_cream", (-0.56, 0.0, LEVELS[0] + top), 0.15, 0.35)
p.sack("straw", (-0.20, 0.01, LEVELS[0] + top), 0.14, 0.32, yaw=0.4)
p.box("planks_dark", (0.44, 0.0, LEVELS[0] + top + 0.15), (0.62, 0.30, 0.30))
p.box("iron", (0.44, -0.152, LEVELS[0] + top + 0.17), (0.09, 0.012, 0.09))
for x in (0.20, 0.68):
    p.box("iron", (x, 0.0, LEVELS[0] + top + 0.152), (0.035, 0.312, 0.308))
p.tube("fabric_cream", [(-0.50, 0.0, LEVELS[4] + top + 0.045), (0.05, 0.02, LEVELS[4] + top + 0.045)], 0.040, sides=8)
p.tube("plaster_cream", [(-0.42, -0.08, LEVELS[4] + top + 0.035), (0.12, -0.10, LEVELS[4] + top + 0.035)], 0.030, sides=8)
p.box("fabric_green", (0.50, 0.0, LEVELS[4] + top + 0.04), (0.30, 0.24, 0.07), rot=(0, 0, 0.1))
p.box("fabric_red", (0.49, 0.0, LEVELS[4] + top + 0.105), (0.25, 0.20, 0.055), rot=(0, 0, -0.08))
p.finish("furniture/shelf.glb")

p = Furniture("furn_lab_bench")
p.box("ashlar_dark", (0, 0, 0.835), (2.29, 0.894, 0.05), bevel=0.01)
for side in (-1, 1):
    p.box("timber", (side * 0.78, 0.02, 0.44), (0.62, 0.74, 0.76))
    p.box("planks_dark", (side * 0.78, 0.02, 0.035), (0.66, 0.70, 0.07))
    for z, tall in ((0.69, 0.20), (0.44, 0.24), (0.19, 0.20)):
        p.box("planks", (side * 0.78, -0.358, z), (0.54, 0.020, tall))
        p.tube("brass", [(side * 0.78 - 0.07, -0.365, z + 0.01), (side * 0.78, -0.392, z), (side * 0.78 + 0.07, -0.365, z + 0.01)], 0.008, sides=5)
        p.box("brass", (side * 0.78, -0.370, z + tall * 0.33), (0.10, 0.006, 0.030))
p.box("planks_dark", (0, 0.34, 0.46), (0.98, 0.03, 0.70))
p.box("timber", (0, 0.0, 0.16), (0.98, 0.56, 0.03))
for k, mat in enumerate(("fabric_red", "fabric_blue", "planks_dark")):
    p.box(mat, (-0.20 + 0.02 * k, 0.0, 0.205 + 0.055 * k), (0.34 - 0.03 * k, 0.24, 0.05), rot=(0, 0, 0.15 * k))
for x in (-1.06, 1.06):
    p.box("brass", (x, 0.30, 1.07), (0.026, 0.026, 0.42))
for z in (1.04, 1.26):
    p.box("timber", (0, 0.30, z), (2.16, 0.17, 0.022))
for k, (mat, r, h) in enumerate((("glass_teal", 0.040, 0.14), ("fabric_red", 0.034, 0.11), ("straw", 0.040, 0.15), ("glass_teal", 0.032, 0.12), ("copper", 0.042, 0.13), ("fabric_blue", 0.034, 0.12), ("glass_teal", 0.040, 0.15), ("straw", 0.032, 0.11))):
    jar(p, mat, -0.94 + 0.268 * k, 0.30, 1.051, r, h, "timber")
flask(p, -0.62, -0.02, 0.86, 0.105, "sapphire_glow")
flask(p, 0.72, -0.10, 0.86, 0.085, "molten")
p.turned("iron", (-0.22, -0.02, 0.86), ((0.085, 0.0), (0.085, 0.012), (0.024, 0.025), (0.020, 0.10), (0.030, 0.11)), segs=10)
p.box("iron", (0.10, 0.08, 0.868), (0.20, 0.13, 0.016))
p.box("brass", (0.18, 0.08, 1.00), (0.016, 0.016, 0.27))
p.box("brass", (0.10, 0.08, 1.02), (0.17, 0.012, 0.012))
p.turned("copper", (0.03, 0.08, 0.95), ((0.030, 0.0), (0.070, 0.05), (0.066, 0.10), (0.022, 0.16), (0.018, 0.20)), segs=12)
p.tube("copper", [(0.03, 0.08, 1.14), (-0.08, 0.06, 1.20), (-0.36, 0.0, 1.21), (-0.60, -0.02, 1.13)], 0.009, sides=5)
p.box("fabric_cream", (0.36, -0.20, 0.863), (0.24, 0.30, 0.006), rot=(0, 0, 0.2))
p.box("fabric_cream", (0.40, -0.16, 0.868), (0.22, 0.28, 0.005), rot=(0, 0, -0.15))
p.box("iron", (0.98, -0.16, 0.870), (0.15, 0.19, 0.020))
p.tube("iron", [(0.98, -0.10, 0.88), (0.98, -0.07, 0.99), (0.98, -0.12, 1.08)], 0.013, sides=6)
p.tube("brass", [(0.98, -0.20, 0.95), (0.98, -0.125, 1.16)], 0.021, sides=8)
p.finish("furniture/lab_bench.glb")

p = Furniture("furn_bookcase")
for side in (-1, 1):
    p.box("timber", (side * 0.815, 0.02, 1.20), (0.07, 0.62, 2.24))
    p.box("timber", (side * 0.815, -0.315, 1.24), (0.10, 0.05, 2.14))
p.box("planks_dark", (0, 0.32, 1.20), (1.60, 0.025, 2.24))
p.box("timber", (0, 0.0, 0.06), (1.762, 0.72, 0.12), bevel=0.012)
p.box("timber", (0, 0.0, 2.33), (1.72, 0.68, 0.07))
p.box("timber", (0, 0.0, 2.408), (1.762, 0.72, 0.088), bevel=0.02)
p.cogwheel("brass", (0, -0.35, 2.33), 0.06, teeth=8, thick=0.018, axis="Y")
p.box("timber", (0, 0.0, 0.42), (1.57, 0.62, 0.60))
for side in (-1, 1):
    p.box("planks", (side * 0.385, -0.318, 0.42), (0.66, 0.022, 0.50))
    p.box("timber", (side * 0.385, -0.332, 0.42), (0.46, 0.014, 0.32))
    p.ball("brass", (side * 0.09, -0.340, 0.44), (0.036, 0.030, 0.036), detail=1)
FLOORS = (0.74, 1.13, 1.52, 1.91)
for z in FLOORS:
    p.box("planks", (0, 0.0, z), (1.57, 0.60, 0.034))
SPINES = ((0.050, 0.29, "fabric_red", 0), (0.040, 0.25, "planks_dark", 0), (0.060, 0.31, "fabric_green", 0), (0.045, 0.27, "fabric_blue", 0), (0.055, 0.30, "fabric_red", 0), (0.040, 0.24, "fabric_cream", 0),
          (0.050, 0.28, "planks_dark", 0), (0.065, 0.32, "fabric_blue", 0), (0.045, 0.26, "fabric_green", 0), (0.050, 0.29, "fabric_red", 0.13))
books(p, -0.76, -0.12, FLOORS[0] + 0.017, SPINES, 0.24)
books(p, 0.16, -0.12, FLOORS[0] + 0.017, SPINES[3:], 0.24)
books(p, -0.76, -0.12, FLOORS[1] + 0.017, SPINES[4:], 0.24)
books(p, 0.06, -0.12, FLOORS[1] + 0.017, SPINES, 0.24)
books(p, -0.30, -0.12, FLOORS[2] + 0.017, SPINES[1:], 0.24)
books(p, 0.38, -0.12, FLOORS[3] + 0.017, SPINES[4:], 0.24)
books(p, -0.76, -0.12, FLOORS[3] + 0.017, SPINES[:7], 0.24)
p.turned("brass", (-0.58, -0.08, FLOORS[2] + 0.017), ((0.085, 0.0), (0.080, 0.02), (0.018, 0.04), (0.018, 0.08)), segs=10)
p.ball("fabric_blue", (-0.58, -0.08, FLOORS[2] + 0.205), (0.22, 0.22, 0.22), detail=2)
p.loop_rope("brass", (-0.58, -0.08, FLOORS[2] + 0.205), 0.122, 0.007, tilt=(math.pi / 2, 0.3, 0.0), segs=16, sides=4)
for k, mat in enumerate(("fabric_green", "fabric_red", "planks_dark")):
    p.box(mat, (0.57 + 0.01 * k, -0.06, FLOORS[2] + 0.045 + 0.056 * k), (0.30 - 0.02 * k, 0.24, 0.054), rot=(0, 0, 0.1 * k))
jar(p, "glass_teal", 0.02, -0.10, FLOORS[3] + 0.017, 0.065, 0.24)
p.finish("furniture/bookcase.glb")
