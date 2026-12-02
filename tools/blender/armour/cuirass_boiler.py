import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from plate_kit import Model, box, finish, frame, lathe, lifted, rivet, rotate, shell, surface_rim, sweep, torso_normal, torso_point, translate, tube

LODS = [
    {"bezel": 24, "rivets": 10, "pipe": 6, "teeth": 12, "rib": 11, "across": 14, "along": 6},
    {"bezel": 14, "rivets": 6, "pipe": 4, "teeth": 8, "rib": 7, "across": 8, "along": 4},
    {"bezel": 8, "rivets": 0, "pipe": 0, "teeth": 6, "rib": 4, "across": 5, "along": 2},
]

CORE_Y = 0.075


def pec_plate(side):
    def surface(u, v):
        a = side * (0.06 + 0.86 * u)
        y_top = 0.165 - 0.045 * (u ** 1.4)
        y_bot = -0.055 + 0.028 * (u ** 1.6)
        y = y_top + (y_bot - y_top) * v
        swell = 0.016 * math.sin(math.pi * u) * math.sin(math.pi * v) + 0.006 * (1.0 - u) * (1.0 - v)
        return torso_point(a, y, 0.010 + swell), torso_normal(a)
    return surface


def back_plate(u, v):
    a = math.pi + 0.85 * (2.0 * u - 1.0)
    y = 0.16 - 0.22 * v
    swell = 0.012 * math.sin(math.pi * u) * math.sin(math.pi * v)
    return torso_point(a, y, 0.012 + swell), torso_normal(a)


def build(lod):
    d = LODS[lod]
    model = Model(lod)
    plates, trim = [], []
    for side in (1.0, -1.0):
        surf = pec_plate(side)
        plates.append(shell(surf, d["across"], d["along"], 0.006))
        if d["pipe"]:
            trim.append(surface_rim(surf, 0.0, d["across"], 0.007, 0.0055, d["pipe"]))
            trim.append(surface_rim(surf, 1.0, d["across"], 0.007, 0.005, d["pipe"]))
            for k in range(1, 5):
                pt, nrm = surf(k / 5.0, 0.84)
                trim.append(rivet(lifted(pt, nrm, 0.0065), nrm, 0.0048))
    plates.append(shell(back_plate, d["across"], d["along"], 0.006))
    if d["pipe"]:
        trim.append(surface_rim(back_plate, 0.0, d["across"], 0.007, 0.005, d["pipe"]))
    at = frame(torso_point(0.0, CORE_Y, 0.016), torso_normal(0.0))
    bezel = lathe([
        (0.028, -0.004), (0.048, -0.004), (0.054, 0.006), (0.052, 0.018),
        (0.040, 0.023), (0.032, 0.016), (0.028, 0.010)
    ], d["bezel"], at)
    trim.append(bezel)
    for k in range(d["rivets"]):
        b = k * 2 * math.pi / d["rivets"]
        trim.append(rivet((0, 0, 0), (0, 0, 1), 0.0042, 6))
        trim[-1].transform(at @ translate(0.045 * math.cos(b), 0.045 * math.sin(b), 0.021))
    for sx in (-1.0, 1.0):
        surf = pec_plate(sx)
        upper_rib = [lifted(*surf(0.10 + 0.78 * k / (d["rib"] - 1), 0.34 - 0.14 * (k / (d["rib"] - 1))), 0.008) for k in range(d["rib"])]
        lower_rib = [lifted(*surf(0.08 + 0.80 * k / (d["rib"] - 1), 0.62 + 0.22 * (k / (d["rib"] - 1))), 0.0075) for k in range(d["rib"])]
        trim.append(sweep(0.0055, upper_rib, max(4, d["pipe"])))
        trim.append(sweep(0.005, lower_rib, max(4, d["pipe"])))
    keel = [torso_point(0.0, -0.08 + 0.13 * k / 5, 0.022) for k in range(6)]
    trim.append(sweep(0.006, keel, max(4, d["pipe"])))
    if d["pipe"]:
        for sx in (-1.0, 1.0):
            pipe = [torso_point(sx * 0.52, 0.14, 0.018), torso_point(sx * 0.68, 0.17, 0.024), torso_point(sx * 0.82, 0.19, 0.022)]
            trim.append(sweep(0.007, pipe, d["pipe"]))
    model.add("plates", "PRIMARY", plates)
    model.add("trim", "ACCENT", trim)
    model.add("core", "GLOW", [lathe([(0, 0.004), (0.031, 0.004), (0.031, 0.015), (0.016, 0.022), (0, 0.024)], d["bezel"], at)])


if __name__ == "__main__":
    finish("cuirass_boiler", LODS, build)
