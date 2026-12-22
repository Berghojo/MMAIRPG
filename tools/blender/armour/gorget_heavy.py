"""The Bollwerk's shoulder yoke and standing collar (docs/concept/classes_turnaround_all.png). Authored round the nominal
torso radius on an unrolled height scale: 0 is the breastplate's upper ring, SHOULDER the base of the neck, RIM the jaw.
The engine (heavyYoke) domes the yoke from the chest ring to the neck ring and stands the collar on it."""
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from plate_kit import Model, finish, frame, lathe, lifted, rivet, shell, surface_rim, sweep, torso_normal, torso_point

LODS = [
    {"across": 40, "along": 7, "rim": 6, "rivets": 10},
    {"across": 24, "along": 4, "rim": 4, "rivets": 0},
    {"across": 12, "along": 2, "rim": 0, "rivets": 0},
]
SHOULDER, RIM = 0.20, 0.32
PLATE = 0.0045
RIM_RADIUS = 0.0046
THROAT_GAP = 0.55
COLLAR_FOOT, COLLAR_FRONT, COLLAR_BACK = 0.192, 0.262, RIM
COLLAR_LEAN = 0.030
YOKE = ((0.004, 0.125, 0.055, 0.028), (0.100, 0.205, 0.075, 0.012))


def yoke_surface(index):
    low, high, point, lift = YOKE[index]

    def surface(u, v):
        a = math.pi * (2 * u - 1)
        lower = low - point * max(0.0, 1 - abs(a) / 0.9) ** 1.2
        y = lower + (high - lower) * v
        return torso_point(a, y, lift + 0.005 * math.sin(math.pi * v)), torso_normal(a)
    return surface


def collar_surface(u, v):
    a = THROAT_GAP + (2 * math.pi - 2 * THROAT_GAP) * u
    towards_back = 0.5 - 0.5 * math.cos((a - THROAT_GAP) / (2 * math.pi - 2 * THROAT_GAP) * 2 * math.pi)
    top = COLLAR_FRONT + (COLLAR_BACK - COLLAR_FRONT) * towards_back ** 0.7
    y = COLLAR_FOOT + (top - COLLAR_FOOT) * v
    return torso_point(a, y, 0.004 + COLLAR_LEAN * v ** 1.4), torso_normal(a)


def build_yoke(lod):
    d = LODS[lod]
    model = Model(lod)
    model.add("plates", "PRIMARY", [shell(yoke_surface(i), d["across"], d["along"], PLATE) for i in range(len(YOKE))])
    if not d["rim"]:
        return
    trim = [surface_rim(yoke_surface(i), 0.0, d["across"], PLATE * 0.6, RIM_RADIUS, d["rim"]) for i in range(len(YOKE))]
    clasp = frame(torso_point(0.0, 0.050, 0.030), torso_normal(0.0))
    trim.append(lathe([(0, 0), (0.021, 0), (0.021, 0.004), (0.014, 0.007), (0.010, 0.004), (0, 0.009)], 4 * d["rim"], clasp))
    for k in range(d["rivets"]):
        point, normal = yoke_surface(0)((k + 0.5) / d["rivets"], 0.4)
        trim.append(rivet(lifted(point, normal, PLATE), normal, 0.0046))
    model.add("trim", "ACCENT", trim)


def build_collar(lod):
    d = LODS[lod]
    model = Model(lod)
    model.add("collar", "PRIMARY", [shell(collar_surface, d["across"], d["along"], PLATE)])
    if not d["rim"]:
        return
    rows = d["along"]
    border = [lifted(*collar_surface(0.0, k / rows), PLATE * 0.5) for k in range(rows)]
    border += [lifted(*collar_surface(k / d["across"], 1.0), PLATE * 0.5) for k in range(d["across"] + 1)]
    border += [lifted(*collar_surface(1.0, 1 - k / rows), PLATE * 0.5) for k in range(1, rows + 1)]
    model.add("trim", "ACCENT", [sweep(RIM_RADIUS, border, d["rim"]),
                                 surface_rim(collar_surface, 0.0, d["across"], PLATE * 0.6, RIM_RADIUS, d["rim"])])


if __name__ == "__main__":
    finish("gorget_yoke", LODS, build_yoke)
    finish("gorget_collar", LODS, build_collar)
