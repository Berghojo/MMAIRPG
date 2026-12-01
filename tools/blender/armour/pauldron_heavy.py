import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from plate_kit import Dome, Model, finish, lathe, lifted, frame, rivet, shell, surface_rim, sweep, preview, reference_body

LODS = [
    {"across": 20, "along": 4, "rim": 5, "rivets": 7, "stack": 3},
    {"across": 12, "along": 2, "rim": 4, "rivets": 3, "stack": 2},
    {"across": 6, "along": 1, "rim": 0, "rivets": 0, "stack": 2},
]

LAMES = 4
PLATE = 0.0072
RIM_RADIUS = 0.0045
RIVET_RADIUS = 0.0056


def lame_dome(index):
    return Dome((0.012, 0.032 - 0.048 * index, 0.0), 1.0,
                (0.106 + 0.007 * index, 0.096 if index == 0 else 0.076, 0.112 + 0.007 * index))


def lame_surface(index):
    d = lame_dome(index)
    th0, th1 = (0.0, 1.44) if index == 0 else (1.12, 1.76)
    span = 1.88 if index == 0 else 1.78

    def surface(u, v):
        gothic = 0.26 * (1.0 - abs(2.0 * u - 1.0))
        ridge = 0.004 * math.sin(math.pi * v) if index else 0.0
        point, normal = d.at(th0 + (th1 + gothic - th0) * v, (u - 0.5) * 2 * span)
        return lifted(point, normal, ridge), normal
    return surface


def cap_dome():
    return Dome((0.012, 0.032, 0.0), 1.0, (0.106, 0.096, 0.112))


def build(lod):
    d = LODS[lod]
    model = Model(lod)
    plates, trim = [], []
    for i in range(LAMES):
        surface = lame_surface(i)
        plates.append(shell(surface, d["across"], d["along"] + (2 if i == 0 else 0), PLATE))
        if not d["rim"]:
            continue
        trim.append(surface_rim(surface, 1.0, d["across"], 0.0045, RIM_RADIUS, d["rim"]))
        if i:
            trim.append(surface_rim(surface, 0.12, d["across"], 0.0045, RIM_RADIUS * 0.8, d["rim"]))
        for k in range(1, d["rivets"] + 1):
            point, normal = surface(k / (d["rivets"] + 1), 0.8)
            trim.append(rivet(lifted(point, normal, PLATE), normal, RIVET_RADIUS))
    model.add("plates", "PRIMARY", plates)
    if not d["rim"]:
        return
    cap = cap_dome()
    ridge = []
    for k in range(d["across"] // 2 + 1):
        point, normal = cap.at(0.55, -1.6 + 3.2 * k / (d["across"] // 2))
        ridge.append(lifted(point, normal, 0.0095))
    trim.append(sweep(0.0062, ridge, 6))
    keel = []
    for k in range(d["along"] + 6):
        point, normal = cap.at(0.25 + 1.43 * k / (d["along"] + 5), 0.0)
        keel.append(lifted(point, normal, 0.010))
    trim.append(sweep(0.0062, keel, 6))
    point, normal = cap.at(0.0, 0.0)
    boss = lifted(point, normal, 0.009)
    trim.append(rivet(boss, normal, 0.016, 12))
    for k in range(d["stack"]):
        a = 2 * math.pi * k / d["stack"]
        point, normal = cap.at(0.34, a)
        trim.append(rivet(lifted(point, normal, 0.007), normal, 0.0045))
    model.add("trim", "ACCENT", trim)


def main():
    arguments_ = os.environ
    finish("pauldron_heavy", LODS, build)
    if arguments_.get("MM_PREVIEW"):
        body = arguments_.get("MM_REFERENCE_BODY")
        if body:
            reference_body(body, "upperarm_l")
        for lod in range(len(LODS)):
            preview(os.path.join(arguments_["MM_PREVIEW"], "pauldron_heavy.png"), lod,
                    views=((0.55, 0.2, 0.35), (0.6, 0.15, -0.25)), target=(0.0, 0.0, 0.0), lens=50)


if __name__ == "__main__":
    main()
