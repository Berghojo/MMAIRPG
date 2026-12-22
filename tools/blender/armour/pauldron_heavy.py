import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from plate_kit import Dome, Model, finish, lifted, rivet, shell, surface_rim, sweep, preview, reference_body

LODS = [
    {"across": 20, "along": 4, "rim": 5, "rivets": 7, "stack": 3},
    {"across": 12, "along": 2, "rim": 4, "rivets": 3, "stack": 2},
    {"across": 6, "along": 1, "rim": 0, "rivets": 0, "stack": 2},
]

LAMES = 3
PLATE = 0.0074
RIM_RADIUS = 0.0058
RIVET_RADIUS = 0.0055


def lame_dome(index):
    return Dome((0.018, 0.022 - 0.048 * index, 0.0), 1.0,
                (0.124 + 0.006 * index, 0.070 if index == 0 else 0.062, 0.128 + 0.006 * index))


def lame_surface(index):
    d = lame_dome(index)
    th0, th1 = (0.0, 1.54) if index == 0 else (1.12, 1.78)
    span = 1.90 if index == 0 else 1.76

    def surface(u, v):
        center = 1.0 - abs(2.0 * u - 1.0)
        gothic = (0.50 if index == 0 else 0.36) * (center ** 1.25)
        haute = 0.010 * ((1.0 - v) ** 2.0) * (0.35 + 0.65 * center) if index == 0 else 0.0
        wing_flare = 0.046 * (v ** 1.8) * (0.15 + 0.85 * center ** 1.5) + 0.014 * ((1.0 - center) ** 2.0) * v
        keel = 0.020 * (center ** 2.0) * math.sin(math.pi * v * 0.88)
        flutes = 0.003 * math.cos((2.0 * u - 1.0) * math.pi * 2.0) * math.sin(math.pi * v)
        point, normal = d.at(th0 + (th1 + gothic - th0) * v, (u - 0.5) * 2 * span)
        pt = lifted(point, normal, keel + wing_flare + flutes)
        return (pt[0] + haute * 0.12, pt[1] + haute, pt[2]), normal
    return surface


def build(lod):
    d = LODS[lod]
    model = Model(lod)
    plates, trim = [], []
    for i in range(LAMES):
        surface = lame_surface(i)
        plates.append(shell(surface, d["across"], d["along"] + (3 if i == 0 else 1), PLATE))
        if not d["rim"]:
            continue
        trim.append(surface_rim(surface, 1.0, d["across"], 0.0055, RIM_RADIUS, d["rim"]))
        if i == 0:
            trim.append(surface_rim(surface, 0.06, d["across"], 0.006, RIM_RADIUS * 1.05, d["rim"]))
        else:
            trim.append(surface_rim(surface, 0.12, d["across"], 0.005, RIM_RADIUS * 0.82, d["rim"]))
        for k in range(1, d["rivets"] + 1):
            point, normal = surface(k / (d["rivets"] + 1), 0.78)
            trim.append(rivet(lifted(point, normal, PLATE), normal, RIVET_RADIUS))
    model.add("plates", "PRIMARY", plates)
    if not d["rim"]:
        return
    cap = lame_surface(0)
    for u_rib in (0.24, 0.5, 0.76):
        rib = [lifted(*cap(u_rib, 0.08 + 0.90 * k / (d["along"] + 5)), 0.0115) for k in range(d["along"] + 6)]
        trim.append(sweep(0.0078 if u_rib == 0.5 else 0.0052, rib, 6))
    arch = [lifted(*cap(0.06 + 0.88 * k / (d["across"] // 2), 0.44), 0.0105) for k in range(d["across"] // 2 + 1)]
    trim.append(sweep(0.0062, arch, 6))
    pt, nrm = cap(0.5, 0.30)
    trim.append(rivet(lifted(pt, nrm, 0.012), nrm, 0.015, 12))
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
