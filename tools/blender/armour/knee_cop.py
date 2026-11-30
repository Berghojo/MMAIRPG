import math
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))

from mm_kit import Model, arguments, box, frame, lathe, limb_normal, limb_point, new_scene, preview, \
    reference_body, rotate, save_and_export, shell, sweep, tube

LODS = [
    {"across": 14, "along": 8, "rim": 6, "wing": 5, "strap": 20, "detail": True},
    {"across": 8, "along": 4, "rim": 4, "wing": 3, "strap": 12, "detail": True},
    {"across": 5, "along": 2, "rim": 0, "wing": 2, "strap": 0, "detail": False},
]

COP_TOP, COP_BOTTOM = 0.045, -0.05
COP_SPAN = 1.0
DOME = 0.024
PLATE = 0.005
WING_FROM, WING_TO = 1.05, 1.8
STRAP_STATIONS = (0.062, -0.068)
RIM_RADIUS = 0.0035
STRAP_GAP_AT_BACK = math.pi * 0.975


def cop_height(a, v):
    bulge = math.sin(math.pi * v) * math.cos(0.75 * a)
    return 0.004 + DOME * bulge * bulge


def cop_surface(u, v):
    a = (2 * u - 1) * COP_SPAN
    y = COP_TOP + (COP_BOTTOM - COP_TOP) * v
    return limb_point(a, y, cop_height(a, v)), limb_normal(a)


def wing_surface(u, v):
    a = WING_FROM + (WING_TO - WING_FROM) * u
    y = 0.035 - 0.08 * v
    return limb_point(a, y, 0.012 + 0.01 * math.sin(math.pi * v)), limb_normal(a)


def edge(surface, v, samples, lift):
    points = []
    for k in range(samples + 1):
        point, normal = surface(k / samples, v)
        points.append(tuple(p + n * lift for p, n in zip(point, normal)))
    return points


def strap_surface(y):
    def surface(u, v):
        a = STRAP_GAP_AT_BACK * (2 * u - 1)
        return limb_point(a, y + 0.007 - 0.014 * v, 0.002), limb_normal(a)
    return surface


def boss_gear(position, normal):
    place = frame(position, normal)
    pieces = [tube(0.017, 0.0, 0.003, 12, 0.0, place)]
    for k in range(10):
        tooth = box((0.019, 0, 0.0015), (0.003, 0.0028, 0.0015), 0.0, 1)
        tooth.transform(place @ rotate(36.0 * k, "Z"))
        pieces.append(tooth)
    pieces.append(lathe([(0, 0), (0.0065, 0), (0.005, 0.004), (0, 0.0055)], 8, place))
    return pieces


def build(lod, gear):
    d = LODS[lod]
    model = Model(lod)
    model.add("cop", "PRIMARY", [shell(cop_surface, d["across"], d["along"], PLATE),
                                 shell(wing_surface, d["wing"], 2, 0.004)])
    if not d["rim"]:
        return
    brass = [sweep(RIM_RADIUS, edge(cop_surface, v, d["across"], PLATE * 0.7), d["rim"]) for v in (0.0, 1.0)]
    brass.append(sweep(RIM_RADIUS * 0.8, edge(lambda u, v: wing_surface(v, u), 1.0, 4, 0.003), d["rim"]))
    front, normal = cop_surface(0.5, 0.5)
    lifted = tuple(p + n * PLATE for p, n in zip(front, normal))
    if gear:
        brass += boss_gear(lifted, normal)
    else:
        brass.append(lathe([(0, 0), (0.009, 0), (0.007, 0.005), (0, 0.007)], 8, frame(lifted, normal)))
    model.add("trim", "ACCENT", brass)
    model.add("straps", "STRAP", [shell(strap_surface(y), d["strap"], 1, 0.003) for y in STRAP_STATIONS])


def write(name, gear, out_dir):
    new_scene(len(LODS))
    for lod in range(len(LODS)):
        build(lod, gear)
    save_and_export(os.path.join(out_dir, f"{name}.blend"), os.path.join(out_dir, f"{name}.mmm"))
    preview_dir = os.environ.get("MM_PREVIEW")
    if preview_dir:
        body = os.environ.get("MM_REFERENCE_BODY")
        if body:
            reference_body(body, "shin_l")
        for lod in range(len(LODS)):
            preview(os.path.join(preview_dir, f"{name}.png"), lod, views=((0.35, 0.08, 0.5), (0.6, 0.1, 0.0)),
                    target=(0.0, -0.01, 0.0), lens=50)


def main():
    here = os.path.dirname(os.path.abspath(__file__))
    out_dir = arguments()[0] if arguments() else os.path.join(here, "..", "..", "..", "assets", "models", "armour")
    write("knee_cop", False, out_dir)
    write("knee_cop_gear", True, out_dir)


if __name__ == "__main__":
    main()
