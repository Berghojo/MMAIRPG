import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from plate_kit import Model, box, finish, frame, lathe, rivet, rotate, sweep, translate, tube

LODS = [
    {"round": 24, "pipe": 8, "bolts": 12},
    {"round": 14, "pipe": 5, "bolts": 6},
    {"round": 8, "pipe": 0, "bolts": 0},
]

TANK_RADIUS = 0.105
TANK_LENGTH = 0.46
CENTRE = (0.0, 0.1, -0.21)


def build(lod):
    d = LODS[lod]
    model = Model(lod)
    at = translate(*CENTRE) @ rotate(-90, "X")
    shell = [lathe([(0, -TANK_LENGTH / 2), (0.07, -TANK_LENGTH / 2), (0.098, -TANK_LENGTH / 2 + 0.03), (TANK_RADIUS, -TANK_LENGTH / 2 + 0.07),
                    (TANK_RADIUS, TANK_LENGTH / 2 - 0.07), (0.098, TANK_LENGTH / 2 - 0.03), (0.07, TANK_LENGTH / 2), (0, TANK_LENGTH / 2)],
                   d["round"], at)]
    shell.append(box((0.0, 0.0, -0.17), (0.17, 0.2, 0.025), 0.01, 1 if d["bolts"] else 0, translate(CENTRE[0], 0.1, -0.06)))
    model.add("tank", "PRIMARY", shell)
    trim = []
    for z in (-0.17, -0.06, 0.06, 0.17):
        trim.append(tube(TANK_RADIUS + 0.007, z - 0.012, z + 0.012, d["round"], 0.003, at))
    for k in range(d["bolts"]):
        a = 2 * math.pi * k / d["bolts"]
        for z in (-0.17, 0.17):
            point = (CENTRE[0] + (TANK_RADIUS + 0.01) * math.cos(a), CENTRE[1] + z, CENTRE[2] + (TANK_RADIUS + 0.01) * math.sin(a))
            bolt = rivet((0, 0, 0), (0, 0, 1), 0.007, 6)
            bolt.transform(frame(point, (math.cos(a), 0, math.sin(a))))
            trim.append(bolt)
    if d["pipe"]:
        trim.append(sweep(0.011, [(0.07, 0.28, -0.17), (0.09, 0.36, -0.14), (0.1, 0.42, -0.05), (0.08, 0.46, 0.0)], d["pipe"]))
        trim.append(sweep(0.011, [(-0.07, 0.28, -0.17), (-0.09, 0.36, -0.14), (-0.1, 0.42, -0.05), (-0.08, 0.46, 0.0)], d["pipe"]))
        trim.append(lathe([(0, 0), (0.03, 0), (0.03, 0.01), (0.02, 0.02), (0.02, 0.05), (0.035, 0.055), (0, 0.06)], d["round"],
                          translate(0.0, 0.34, -0.21) @ rotate(-90, "X")))
    model.add("trim", "ACCENT", trim)
    model.add("gauge", "GLOW", [lathe([(0, 0), (0.035, 0), (0.035, 0.006), (0, 0.006)], d["round"], translate(0.0, 0.12, -0.318) @ rotate(180, "X"))])
    straps = []
    for x in (-0.13, 0.13):
        straps.append(box((x, 0.12, -0.12), (0.014, 0.24, 0.004), 0.0, 1))
    model.add("straps", "STRAP", straps)


if __name__ == "__main__":
    finish("boiler_pack", LODS, build)
