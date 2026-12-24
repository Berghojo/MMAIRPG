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

CORE_Y = 0.004


def pec_plate(side):
    def surface(u, v):
        a = side * (0.06 + 0.86 * u)
        y_top = 0.115 - 0.010 * (u ** 1.4)
        y_bot = -0.070 + 0.050 * (u ** 1.3)
        y = y_top + (y_bot - y_top) * v
        swell = 0.030 * math.sin(math.pi * u ** 0.8) * math.sin(math.pi * v) + 0.006 * (1.0 - u) * (1.0 - v)
        return torso_point(a, y, 0.006 + swell), torso_normal(a)
    return surface


def back_plate(u, v):
    a = math.pi + 0.85 * (2.0 * u - 1.0)
    y = 0.115 - 0.17 * v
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
        (0.019, -0.004), (0.036, -0.004), (0.040, 0.005), (0.038, 0.012),
        (0.030, 0.016), (0.023, 0.012), (0.019, 0.008)
    ], d["bezel"], at)
    trim.append(bezel)
    for k in range(d["rivets"]):
        b = k * 2 * math.pi / d["rivets"]
        trim.append(rivet((0, 0, 0), (0, 0, 1), 0.0042, 6))
        trim[-1].transform(at @ translate(0.033 * math.cos(b), 0.033 * math.sin(b), 0.014))
    keel = [torso_point(0.0, 0.05 + 0.055 * k / 4, 0.016) for k in range(5)]
    trim.append(sweep(0.005, keel, max(4, d["pipe"])))
    model.add("plates", "PRIMARY", plates)
    model.add("trim", "ACCENT", trim)
    model.add("core", "GLOW", [lathe([(0, 0.002), (0.021, 0.002), (0.021, 0.010), (0.011, 0.015), (0, 0.017)], d["bezel"], at)])


if __name__ == "__main__":
    finish("cuirass_boiler", LODS, build)
