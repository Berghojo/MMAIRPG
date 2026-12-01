import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from plate_kit import Model, box, finish, frame, lathe, rivet, rotate, sweep, torso_normal, torso_point, translate

LODS = [{"ring": 16, "chain": 6, "links": 6}, {"ring": 10, "chain": 4, "links": 3}, {"ring": 6, "chain": 0, "links": 0}]

ANGLE, Y = 1.05, -0.17


def build(lod):
    d = LODS[lod]
    model = Model(lod)
    at = frame(torso_point(ANGLE, Y, 0.012), torso_normal(ANGLE))
    ring = lathe([(0.03, 0.0), (0.03, 0.008), (0.021, 0.008), (0.021, 0.0)], d["ring"], at)
    plate = box((0.0, 0.0, 0.003), (0.032, 0.03, 0.003), 0.002, 1, at)
    trim = [ring, plate]
    for k in range(d["links"]):
        link = lathe([(0.008, 0.0), (0.008, 0.006), (0.004, 0.006), (0.004, 0.0)], 6, at @ translate(0.0, -0.034 - 0.014 * k, 0.012) @ rotate(90 * (k % 2), "Y"))
        trim.append(link)
    if d["chain"]:
        trim.append(sweep(0.005, [(0, 0.0, 0.0), (0, -0.04, 0.012), (0, -0.09, 0.016)], d["chain"], at))
    model.add("hook", "ACCENT", trim)
    model.add("strap", "STRAP", [box((0.0, 0.07, 0.0), (0.014, 0.1, 0.004), 0.0, 1, at)])


if __name__ == "__main__":
    finish("lantern_hook", LODS, build)
