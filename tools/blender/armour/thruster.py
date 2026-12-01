import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from plate_kit import Model, box, finish, lathe, rotate, sweep, translate

LODS = [{"round": 18, "pipe": 7}, {"round": 10, "pipe": 4}, {"round": 6, "pipe": 0}]


def build(lod):
    d = LODS[lod]
    model = Model(lod)
    plates = [box((0.0, 0.08, -0.17), (0.16, 0.17, 0.03), 0.01, 1 if d["pipe"] else 0)]
    trim = []
    for x in (-0.09, 0.09):
        at = translate(x, -0.12, -0.2) @ rotate(90, "X") @ rotate(0, "Z")
        plates.append(lathe([(0, -0.06), (0.04, -0.06), (0.05, 0.0), (0.04, 0.06), (0.032, 0.11), (0.05, 0.16), (0.07, 0.2), (0.058, 0.2), (0.042, 0.16),
                             (0.026, 0.11), (0.0, 0.11)], d["round"], translate(x, 0.05, -0.2) @ rotate(90, "X")))
        if d["pipe"]:
            trim.append(sweep(0.01, [(x * 0.6, 0.2, -0.17), (x * 0.8, 0.16, -0.2), (x, 0.12, -0.2)], d["pipe"]))
    model.add("plates", "PRIMARY", plates)
    model.add("glow", "GLOW", [lathe([(0, 0), (0.03, 0), (0.03, 0.004), (0, 0.008)], d["round"], translate(x, 0.05 - 0.2 + 0.0, -0.2) @ rotate(90, "X")) for x in (-0.09, 0.09)])
    if trim:
        model.add("pipes", "ACCENT", trim)


if __name__ == "__main__":
    finish("thruster", LODS, build)
