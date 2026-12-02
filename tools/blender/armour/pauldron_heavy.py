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

LAMES = 3
PLATE = 0.0068
RIM_RADIUS = 0.0052
RIVET_RADIUS = 0.0052


def lame_dome(index):
    return Dome((0.014, 0.036 - 0.048 * index, 0.0), 1.0,
                (0.106 + 0.006 * index, 0.102 if index == 0 else 0.072, 0.114 + 0.006 * index))


def lame_surface(index):
    d = lame_dome(index)
    th0, th1 = (0.0, 1.48) if index == 0 else (1.14, 1.72)
    span = 1.82 if index == 0 else 1.72

    def surface(u, v):
        center = 1.0 - abs(2.0 * u - 1.0)
        gothic = (0.38 if index == 0 else 0.30) * (center ** 1.3)
        flange = 0.016 * (1.0 - v) ** 2.2 * (0.4 + 0.6 * center) if index == 0 else 0.0
        flare = 0.012 * (v ** 2.0) * (0.3 + 0.7 * center)
        keel = 0.012 * (center ** 2.2) * math.sin(math.pi * v * 0.85)
        point, normal = d.at(th0 + (th1 + gothic - th0) * v, (u - 0.5) * 2 * span)
        pt = lifted(point, normal, keel + flare)
        return (pt[0], pt[1] + flange, pt[2]), normal
    return surface


def cap_dome():
    return Dome((0.014, 0.036, 0.0), 1.0, (0.106, 0.102, 0.114))


def build(lod):
    d = LODS[lod]
    model = Model(lod)
    plates, trim = [], []
    for i in range(LAMES):
        surface = lame_surface(i)
        plates.append(shell(surface, d["across"], d["along"] + (3 if i == 0 else 1), PLATE))
        if not d["rim"]:
            continue
        trim.append(surface_rim(surface, 1.0, d["across"], 0.005, RIM_RADIUS, d["rim"]))
        if i == 0:
            trim.append(surface_rim(surface, 0.08, d["across"], 0.005, RIM_RADIUS * 0.9, d["rim"]))
        else:
            trim.append(surface_rim(surface, 0.12, d["across"], 0.0045, RIM_RADIUS * 0.78, d["rim"]))
        for k in range(1, d["rivets"] + 1):
            point, normal = surface(k / (d["rivets"] + 1), 0.78)
            trim.append(rivet(lifted(point, normal, PLATE), normal, RIVET_RADIUS))
    model.add("plates", "PRIMARY", plates)
    if not d["rim"]:
        return
    cap = lame_surface(0)
    for u_rib in (0.28, 0.5, 0.72):
        rib = [lifted(*cap(u_rib, 0.10 + 0.88 * k / (d["along"] + 5)), 0.010) for k in range(d["along"] + 6)]
        trim.append(sweep(0.0065 if u_rib == 0.5 else 0.0045, rib, 6))
    arch = [lifted(*cap(0.08 + 0.84 * k / (d["across"] // 2), 0.42), 0.0095) for k in range(d["across"] // 2 + 1)]
    trim.append(sweep(0.0058, arch, 6))
    pt, nrm = cap(0.5, 0.32)
    trim.append(rivet(lifted(pt, nrm, 0.010), nrm, 0.016, 12))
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
