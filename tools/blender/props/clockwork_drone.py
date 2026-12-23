import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from prop_kit import author
from mm_kit import blade, frame, lathe, ring, rotate, sweep, translate, tube
from mm_steam import gear, rivet

LODS = [{"round": 20, "feathers": 3, "detail": True}, {"round": 12, "feathers": 3, "detail": False}, {"round": 7, "feathers": 1, "detail": False}]

BODY = [(0, -0.12), (0.03, -0.115), (0.05, -0.08), (0.12, -0.045), (0.135, 0.0), (0.12, 0.045), (0.075, 0.085), (0.03, 0.1), (0, 0.1)]
FEATHERS = [
    [(-0.03, 0.10), (0.05, 0.11), (0.075, 0.30), (0.03, 0.44), (-0.005, 0.30)],
    [(-0.075, 0.10), (-0.02, 0.10), (0.0, 0.27), (-0.045, 0.36), (-0.065, 0.24)],
    [(-0.115, 0.09), (-0.065, 0.10), (-0.06, 0.20), (-0.105, 0.27), (-0.12, 0.18)],
]


def upright(x=0.0, y=0.0, z=0.0):
    return frame((x, y, z), (0, 1, 0))


def wing(side, feathers):
    lift = 14.0
    place = rotate(side * lift, "Z") @ (rotate(-90, "Z") if side > 0 else rotate(90, "Z"))
    return [blade(FEATHERS[k], half_thickness=0.007 - 0.0015 * k, matrix=place @ translate((k - 1) * 0.012, 0, 0)) for k in range(feathers)]


def build(model, lod):
    d = LODS[lod]
    n = d["round"]
    model.add("body", "METAL", lathe(BODY, n, upright()))
    model.add("belt", "TRIM", ring(0.146, 0.12, -0.016, 0.016, n, upright()))
    model.add("wings", "TRIM", wing(1, d["feathers"]) + wing(-1, d["feathers"]))
    eye = frame((0, -0.005, 0.1), (0, 0, 1))
    model.add("eye", "GLOW", lathe([(0, 0), (0.056, 0), (0.05, 0.036), (0.025, 0.055), (0, 0.06)], n, eye))
    model.add("eye_rim", "TRIM", ring(0.074, 0.054, -0.01, 0.045, n, eye))
    model.add("tail_light", "GLOW", lathe([(0, -0.17), (0.02, -0.14), (0.026, -0.115), (0, -0.1)], max(6, n // 2), upright()))
    gear(model, "rotor_hub", (0, 0.13, 0), (0, 1, 0), 0.05, 8 if lod < 2 else 0, 0.012, n, 1.0)
    halo = [(0.13 * math.cos(2 * math.pi * k / n), 0.165, 0.13 * math.sin(2 * math.pi * k / n)) for k in range(n)]
    model.add("halo", "GLOW", sweep(0.006, halo, 6 if d["detail"] else 4, closed=True))
    if not d["detail"]:
        return
    model.add("mast", "METAL", tube(0.011, 0.09, 0.19, 8, 0.002, upright()))
    model.add("rivets", "METAL", [rivet((0.146 * math.sin(a), 0, 0.146 * math.cos(a)), (math.sin(a), 0, math.cos(a)), 0.008)
                                  for a in (math.pi * (k + 0.5) / 5 for k in range(10))])
    model.add("wing_roots", "METAL", [tube(0.026, -0.02, 0.02, 10, 0.005, frame((s * 0.145, 0.03, 0), (s, 0.2, 0))) for s in (-1, 1)])
    model.add("legs", "METAL", [sweep(0.008, [(s * 0.05, -0.07, 0.03), (s * 0.085, -0.13, 0.045), (s * 0.07, -0.17, 0.03)], 6) for s in (-1, 1)])


if __name__ == "__main__":
    author("clockwork_drone", len(LODS), build, views=((0.5, 0.35, 1.1), (-0.9, 0.5, -0.7)), target=(0, 0, 0.0), lens=50)
