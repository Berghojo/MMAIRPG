"""The Klinge's curved dagger after docs/concept/rassen_klassen_uebersicht.png: a broad, heavy steel blade with a ground
bevel, a fuller and a notched back, held by a brass collar and a stepped guard, leather grip with brass rings. Edge towards -Y, grip along +Z."""
import math
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))

from mm_blade import FAR_SECTION, MIDDLE_SECTION, NEAR_SECTION, forged
from mm_kit import Model, arguments, box, new_scene, preview, save_and_export, sweep, translate, tube
from mm_steam import GRIP_Y, grip_wrap, pommel, rivet

LODS = [{"round": 16, "steps": 30, "detail": True, "section": NEAR_SECTION}, {"round": 8, "steps": 12, "detail": True, "section": MIDDLE_SECTION}, {"round": 5, "steps": 6, "detail": False, "section": FAR_SECTION}]
HEEL_Z, LENGTH = 0.085, 0.52
SWEEP = 0.105
HALF_THICKNESS = 0.0092
MIDDLE = GRIP_Y - 0.004


def middle_y(t):
    return MIDDLE - 0.045 * math.sin(math.pi * t) + SWEEP * t ** 2.3


def half_width(t):
    return (0.031 + 0.021 * math.sin(math.pi * min(t / 0.90, 1.0)) ** 1.3) * (1.0 - t ** 4.0) + 0.0008


def point(t, side):
    slope = (middle_y(min(t + 0.01, 1.0)) - middle_y(max(t - 0.01, 0.0))) / (LENGTH * (min(t + 0.01, 1.0) - max(t - 0.01, 0.0)))
    length = math.hypot(1.0, slope)
    w = half_width(t) * side
    return HEEL_Z + LENGTH * t - w * slope / length, middle_y(t) + w / length


def build(lod):
    d = LODS[lod]
    model = Model(lod)
    n = d["steps"]
    model.add("blade", "METAL", forged([point(k / n, -1.0) for k in range(n + 1)], [point(k / n, 1.0) for k in range(n + 1)], HALF_THICKNESS, d["section"]))
    brass = [box((0, GRIP_Y - 0.002, 0.074), (0.011, 0.050, 0.011), 0.003 if d["detail"] else 0.0, 1),
             box((0, GRIP_Y - 0.002, 0.092), (0.009, 0.034, 0.012), 0.003 if d["detail"] else 0.0, 1)]
    if d["detail"]:
        brass.append(sweep(0.0075, [(0.0, *reversed(p)) for p in [(HEEL_Z + 0.004, GRIP_Y - 0.040), (HEEL_Z + 0.030, GRIP_Y - 0.052), (HEEL_Z + 0.058, GRIP_Y - 0.046)]], 5))
        brass.append(sweep(0.0070, [(0.0, *reversed(point(t, 1.0))) for t in (0.0, 0.07, 0.14, 0.21, 0.28)], 5))
        for z in (-0.050, -0.005, 0.040):
            brass.append(tube(0.0185, z - 0.005, z + 0.005, d["round"], 0.0, translate(0, GRIP_Y, 0)))
        for side in (-1, 1):
            brass.append(rivet((side * 0.009, GRIP_Y - 0.002, 0.092), (side, 0, 0), 0.007, 6))
        model.add("pommel", "TRIM", pommel(-0.085, 0.019, d["round"]))
    model.add("guard", "TRIM", brass)
    model.add("grip", "LEATHER", grip_wrap(-0.078, 0.066, 0.0155, d["round"], lod == 0))


def main():
    here = os.path.dirname(os.path.abspath(__file__))
    out_dir = arguments()[0] if arguments() else os.path.join(here, "..", "..", "..", "assets", "models", "weapons")
    new_scene(len(LODS))
    for lod in range(len(LODS)):
        build(lod)
    save_and_export(os.path.join(out_dir, "messing_cleaver.blend"), os.path.join(out_dir, "messing_cleaver.mmm"))


if __name__ == "__main__":
    main()
