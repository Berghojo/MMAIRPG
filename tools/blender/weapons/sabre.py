import math
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))

from mm_kit import Model, arguments, blade, box, frame, lathe, new_scene, preview, save_and_export, scale, \
    sweep, translate, tube
from mm_steam import GRIP_Y, gauge, grip_wrap, pommel, ribs, stack, steam_cylinder, stud_row, valve_wheel

LODS = [
    {"along": 28, "round": 20, "fine": 10, "ridges": True, "detail": True, "rich": True},
    {"along": 14, "round": 10, "fine": 5, "ridges": False, "detail": True, "rich": False},
    {"along": 6, "round": 5, "fine": 0, "ridges": False, "detail": False, "rich": False},
]

BLADE_START = 0.074
BLADE_LENGTH = 1.11
CURVE_RISE = 0.15
BASE_WIDTH = 0.066
TIP_WIDENING = 0.088
EDGE_SHARE = 0.62
CLIP_BACK = 0.085
SPINE_HALF = 0.0046
EDGE_HALF = 0.0008
GUARD_Z = 0.066
WIRE_STATIONS = (-0.062, -0.012, 0.036)


def smoothstep(a, b, x):
    t = min(1.0, max(0.0, (x - a) / (b - a)))
    return t * t * (3 - 2 * t)


def centre(t):
    return GRIP_Y + CURVE_RISE * t * t


def width(t):
    return BASE_WIDTH + TIP_WIDENING * t * t


def edge_y(t):
    return centre(t) - EDGE_SHARE * width(t)


def spine_y(t):
    return centre(t) + (1 - EDGE_SHARE) * width(t)


def station(t):
    return BLADE_START + BLADE_LENGTH * t


def outline(d):
    n = d["along"]
    edge = [(station(k / n), edge_y(k / n)) for k in range(n + 1)]
    point = (station(1.0) + 0.03, edge_y(1.0) + 0.35 * width(1.0))
    clip_start = 1.0 - CLIP_BACK / BLADE_LENGTH
    spine = [(station(1.0) - CLIP_BACK, spine_y(clip_start))]
    spine += [(station(k / n), spine_y(k / n)) for k in range(n, -1, -1) if station(k / n) < station(1.0) - CLIP_BACK - 0.01]
    return edge + [point] + spine


def half_thickness(z, y):
    t = min(1.0, max(0.0, (z - BLADE_START) / BLADE_LENGTH))
    across = (y - edge_y(t)) / width(t)
    return EDGE_HALF + (SPINE_HALF - EDGE_HALF) * smoothstep(0.0, 0.75, across)


def blade_iron(model, d):
    model.add("blade", "METAL", blade(outline(d), (), half_thickness))


def knuckle_bow(samples):
    points = []
    for k in range(samples + 1):
        t = k / samples
        points.append((0.0, GRIP_Y - 0.052 - 0.026 * math.sin(math.pi * t), GUARD_Z - 0.152 * t))
    return points


def guard(model, d):
    bevel = 0.003 if d["detail"] else 0.0
    brass = [box((0, GRIP_Y - 0.004, GUARD_Z), (0.012, 0.052, 0.008), bevel, 1)]
    dish = scale(1.0, 1.4, 1.0)
    brass.append(lathe([(0, 0), (0.036, 0), (0.04, 0.004), (0.028, 0.011), (0, 0.013)], d["round"] + 2,
                       translate(0, GRIP_Y - 0.012, GUARD_Z - 0.016) @ dish))
    brass.append(sweep(0.0048, knuckle_bow(8 if d["detail"] else 3), max(4, d["fine"])))
    if d["detail"]:
        curl = [(0.0, GRIP_Y + 0.048 + 0.018 * math.sin(a), GUARD_Z + 0.018 * (1 - math.cos(a)))
                for a in (k * math.pi / 6 for k in range(7))]
        brass.append(sweep(0.0042, curl, d["fine"]))
        for z in WIRE_STATIONS:
            ring = [(0.0152 * math.cos(2 * math.pi * k / 10), GRIP_Y + 0.0152 * math.sin(2 * math.pi * k / 10), z)
                    for k in range(10)]
            brass.append(sweep(0.0018, ring, 4, closed=True))
        brass.append(pommel(-0.092, 0.016, d["round"]))
    else:
        brass.append(tube(0.017, -0.104, -0.08, d["round"], 0.0, translate(0, GRIP_Y, 0)))
    model.add("guard", "TRIM", brass)
    model.add("grip", "LEATHER", grip_wrap(-0.085, 0.056, 0.014, d["round"], d["ridges"]))


def steam_drive(model, d):
    if not d["detail"]:
        return
    for side, name in ((1, "piston_right"), (-1, "piston_left")):
        steam_cylinder(model, name, side * 0.0128, GRIP_Y - 0.016, 0.1, 0.235, 0.0085, 0.05, d["round"], d["ridges"])
    gauge(model, "guard_gauge", (0.0135, GRIP_Y + 0.03, GUARD_Z), (1, 0, 0), 0.0135, 2.4, d["round"] + 2, d["ridges"])
    iron, lip, mouth, direction = stack((0, GRIP_Y + 0.05, GUARD_Z - 0.004), (0, 1, -0.6), 0.034, 0.0055, max(5, d["round"] - 4))
    model.add("stack", "METAL", iron)
    model.add("stack_lip", "TRIM", lip)
    model.vent("stack_vent", mouth, direction, 0.08)
    for side in (1, -1):
        model.vent(f"piston_vent_{side}", (side * 0.0128, GRIP_Y - 0.016, 0.094), (side * 0.5, 0.5, -0.7), 0.04)


def inlay(model, d):
    if not d["rich"]:
        return
    brass, marks = [], []
    n = 14
    for side in (1, -1):
        for lane, share in ((0, 0.78), (1, 0.42)):
            for k in range(n):
                if lane == 1 and k % 2:
                    continue
                t0, t1 = 0.05 + 0.82 * k / n, 0.05 + 0.82 * (k + 0.62) / n
                tm = (t0 + t1) / 2
                zc, yc = station(tm), edge_y(tm) + share * width(tm)
                x = half_thickness(zc, yc) + 0.0004
                piece = box((side * x, yc, zc), (0.0007, 0.0035 if lane == 0 else 0.0022, BLADE_LENGTH * (t1 - t0) / 2), 0.0, 1)
                (brass if lane == 0 else marks).append(piece)
    model.add("blade_inlay", "TRIM", brass)
    model.add("blade_ticks", "METAL", marks)
    studs = [box((0, spine_y(0.1 + 0.09 * k) + 0.0025, station(0.1 + 0.09 * k)), (SPINE_HALF + 0.0012, 0.0028, 0.036), 0.0006, 1)
             for k in range(9)]
    model.add("spine_studs", "TRIM", studs)


def guard_detail(model, d):
    if not d["rich"]:
        return
    studs = []
    for side in (1, -1):
        studs += stud_row((side * 0.0125, GRIP_Y - 0.048, GUARD_Z + 0.009), (side * 0.0125, GRIP_Y + 0.044, GUARD_Z + 0.009),
                          (side, 0, 0), 5, 0.0038)
    model.add("guard_studs", "TRIM", studs)
    rings = [tube(0.0158, z - 0.0015, z + 0.0015, d["round"], 0.0, translate(0, GRIP_Y, 0)) for z in (-0.074, -0.066, -0.058)]
    rings += ribs(0.0, GRIP_Y, 0.046, 0.058, 0.0165, 3, 0.003, d["round"])
    model.add("grip_rings", "METAL", rings)
    hub = (-0.0175, GRIP_Y + 0.03, GUARD_Z - 0.004)
    model.add("valve_wheel", "TRIM", valve_wheel(hub, (-1, 0, 0), 0.0125, 4, 10), motion="spin", pivot=hub,
              axis=(-1, 0, 0), amount=0.75)


def build(lod):
    d = LODS[lod]
    model = Model(lod)
    blade_iron(model, d)
    guard(model, d)
    steam_drive(model, d)
    inlay(model, d)
    guard_detail(model, d)


def main():
    here = os.path.dirname(os.path.abspath(__file__))
    out_dir = arguments()[0] if arguments() else os.path.join(here, "..", "..", "..", "assets", "models", "weapons")
    new_scene(len(LODS))
    for lod in range(len(LODS)):
        build(lod)
    save_and_export(os.path.join(out_dir, "sabre.blend"), os.path.join(out_dir, "sabre.mmm"))
    preview_dir = os.environ.get("MM_PREVIEW")
    if preview_dir:
        for lod in range(len(LODS)):
            preview(os.path.join(preview_dir, "sabre.png"), lod, views=((1.8, 0.1, 0.55), (0.5, 0.4, -0.35)),
                    target=(0, 0.0, 0.55), lens=40)


if __name__ == "__main__":
    main()
