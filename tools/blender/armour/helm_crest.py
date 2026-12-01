import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from plate_kit import Model, blade, finish, lathe, rotate, translate, tube

LODS = [{"sides": 12, "rim": True}, {"sides": 8, "rim": True}, {"sides": 5, "rim": False}]

FIN = [(-0.03, 0.22), (0.095, 0.21), (0.115, 0.275), (0.02, 0.355), (-0.125, 0.34), (-0.14, 0.24)]
FIN_TRIM = [(-0.034, 0.222), (0.099, 0.212), (0.121, 0.277), (0.02, 0.364), (-0.131, 0.346), (-0.146, 0.24)]


def build(lod):
    d = LODS[lod]
    model = Model(lod)
    outline = [(-x, y) for x, y in FIN]
    pieces = [blade(outline, half_thickness=0.0045, matrix=rotate(-90, "Y"))]
    for sx in (1.0, -1.0):
        stack = translate(sx * 0.095, 0.21, -0.045) @ rotate(-sx * math.degrees(0.32), "Z") @ rotate(-90, "X")
        pieces.append(tube(0.017, 0.0, 0.095, d["sides"], 0.003, stack))
    model.add("fin", "PRIMARY", pieces)
    if d["rim"]:
        trim = [blade([(-x, y) for x, y in FIN_TRIM], half_thickness=0.0062, matrix=rotate(-90, "Y"))]
        for sx in (1.0, -1.0):
            stack = translate(sx * 0.095, 0.21, -0.045) @ rotate(-sx * math.degrees(0.32), "Z") @ rotate(-90, "X")
            trim.append(tube(0.021, 0.082, 0.102, d["sides"], 0.002, stack))
        model.add("trim", "ACCENT", trim)


if __name__ == "__main__":
    finish("helm_crest", LODS, build)
