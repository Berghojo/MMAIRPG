import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from plate_kit import Model, box, finish, rivet, rotate, translate

LODS = [{"bevel": 2, "studs": True}, {"bevel": 1, "studs": True}, {"bevel": 0, "studs": False}]


def build(lod):
    d = LODS[lod]
    model = Model(lod)
    bag = [box((0.0, 0.02, -0.14), (0.15, 0.13, 0.065), 0.015, d["bevel"]),
           box((0.0, 0.1, -0.14), (0.16, 0.05, 0.07), 0.01, d["bevel"], translate(0, 0, 0) @ rotate(0, "X"))]
    model.add("bag", "LEATHER", bag)
    trim = []
    if d["studs"]:
        for x in (-0.07, 0.07):
            stud = rivet((0, 0, 0), (0, 0, -1), 0.011, 8)
            stud.transform(translate(x, 0.075, -0.213))
            trim.append(stud)
        trim.append(box((0.0, 0.0, -0.242), (0.045, 0.012, 0.004), 0.002, 1))
    model.add("studs", "TRIM", trim)
    model.add("straps", "STRAP", [box((x, 0.12, -0.1), (0.015, 0.2, 0.006), 0.0, 1) for x in (-0.12, 0.12)])


if __name__ == "__main__":
    finish("satchel", LODS, build)
