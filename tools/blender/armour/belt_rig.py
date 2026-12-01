import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from plate_kit import Model, box, finish, frame, rivet, torso_normal, torso_point, translate

LODS = [
    {"bevel": 2, "studs": True, "strap": True, "sides": 10},
    {"bevel": 1, "studs": True, "strap": False, "sides": 6},
    {"bevel": 0, "studs": False, "strap": False, "sides": 4},
]

POUCHES = (-1.42, 1.42, 0.78)


def pouch_frame(angle, lift):
    return frame(torso_point(angle, 0.0, lift), torso_normal(angle))


def build(lod):
    d = LODS[lod]
    model = Model(lod)
    leather, trim, strap = [], [], []
    for angle in POUCHES:
        at = pouch_frame(angle, 0.015)
        leather.append(box((0, -0.005, 0), (0.032, 0.038, 0.016), 0.005, d["bevel"], at))
        flap = box((0, 0.012, 0.016), (0.035, 0.026, 0.003), 0.002, d["bevel"], at)
        leather.append(flap)
        if d["studs"]:
            trim.append(rivet((0, 0, 0), (0, 0, 1), 0.0048, d["sides"]))
            trim[-1].transform(at @ translate(0, -0.01, 0.0195))
        if d["strap"]:
            for x in (-0.02, 0.02):
                strap.append(box((x, 0.045, 0.0), (0.004, 0.03, 0.019), 0.0, 1, at))
    model.add("pouches", "LEATHER", leather)
    if trim:
        model.add("studs", "TRIM", trim)
    if strap:
        model.add("loops", "STRAP", strap)


if __name__ == "__main__":
    finish("belt_rig", LODS, build)
