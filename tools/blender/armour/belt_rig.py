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

POUCHES = (-1.45, 1.45, 0.72, -0.72)


def pouch_frame(angle, y, lift):
    return frame(torso_point(angle, y, lift), torso_normal(angle))


def build(lod):
    d = LODS[lod]
    model = Model(lod)
    leather, trim, strap = [], [], []
    for i, angle in enumerate(POUCHES):
        front = abs(angle) < 1.0
        w = 0.025 if front else 0.032
        h = 0.032 if front else 0.038
        depth = 0.013 if front else 0.016
        at = pouch_frame(angle, -0.028, 0.012)
        leather.append(box((0, -0.004, 0), (w, h, depth), 0.005, d["bevel"], at))
        leather.append(box((0, h * 0.28, depth + 0.001), (w + 0.0025, h * 0.62, 0.003), 0.002, d["bevel"], at))
        leather.append(box((0, h * 0.92, 0.0), (w + 0.0025, 0.004, depth + 0.002), 0.002, d["bevel"], at))
        if d["studs"]:
            trim.append(box((0, -h * 0.22, depth + 0.0035), (0.009, 0.011, 0.0025), 0.0015, 1, at))
            trim.append(rivet((0, 0, 0), (0, 0, 1), 0.0042, d["sides"]))
            trim[-1].transform(at @ translate(0, -h * 0.22, depth + 0.0055))
            for sx in (-1.0, 1.0):
                trim.append(rivet((0, 0, 0), (0, 0, 1), 0.0028, 6))
                trim[-1].transform(at @ translate(sx * (w - 0.006), h * 0.72, depth + 0.004))
        if d["strap"]:
            for sx in (-1.0, 1.0):
                strap.append(box((sx * (w * 0.56), h * 0.70, -depth * 0.45), (0.0045, 0.007, 0.007), 0.001, 1, at))
    model.add("pouches", "LEATHER", leather)
    if trim:
        model.add("studs", "TRIM", trim)
    if strap:
        model.add("loops", "STRAP", strap)


if __name__ == "__main__":
    finish("belt_rig", LODS, build)
