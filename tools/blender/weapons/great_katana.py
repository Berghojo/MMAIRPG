import math
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))

from mm_kit import Model, arguments, blade, box, frame, new_scene, preview, ring, save_and_export, \
    sweep, translate, tube
from mm_steam import GRIP_Y, gear, grip_wrap, pommel, rivet, steam_cylinder

LODS = [
    {"along": 30, "round": 18, "fine": 8, "detail": True, "rich": True},
    {"along": 14, "round": 10, "fine": 5, "detail": True, "rich": False},
    {"along": 6, "round": 6, "fine": 4, "detail": False, "rich": False},
]

BLADE_START = 0.1
BLADE_LENGTH = 1.2
CURVE_RISE = 0.2
BASE_WIDTH = 0.058
BELLY = 0.026
TIP_SHARE = 0.13
EDGE_SHARE = 0.6
SPINE_HALF = 0.0062
EDGE_HALF = 0.0008
GUARD_Z = 0.082
GUARD_RADIUS = 0.062
GRIP_BACK = -0.33
BREATH_LAMPS = 3


def smoothstep(a, b, x):
    t = min(1.0, max(0.0, (x - a) / (b - a)))
    return t * t * (3 - 2 * t)


def centre(t):
    return GRIP_Y + CURVE_RISE * t * t


def width(t):
    return BASE_WIDTH + BELLY * smoothstep(0.1, 0.8, t)


def edge_y(t):
    return centre(t) - EDGE_SHARE * width(t)


def spine_y(t):
    return centre(t) + (1 - EDGE_SHARE) * width(t)


def station(t):
    return BLADE_START + BLADE_LENGTH * t


def outline(d):
    n = d["along"]
    body = 1.0 - TIP_SHARE
    edge = [(station(body * k / n), edge_y(body * k / n)) for k in range(n + 1)]
    point = (station(1.0), spine_y(1.0) + 0.006)
    tip = []
    for k in range(1, 5 if d["detail"] else 2):
        t = k / (5 if d["detail"] else 2)
        z = edge[-1][0] + (point[0] - edge[-1][0]) * t
        y = edge[-1][1] + (point[1] - edge[-1][1]) * t ** 1.7
        tip.append((z, y))
    spine = [(station(k / n), spine_y(k / n)) for k in range(n - 1, -1, -1)]
    return edge + tip + [point] + spine


def half_thickness(z, y):
    t = min(1.0, max(0.0, (z - BLADE_START) / BLADE_LENGTH))
    across = (y - edge_y(t)) / width(t)
    taper = 1.0 - 0.45 * smoothstep(0.8, 1.0, t)
    return EDGE_HALF + (SPINE_HALF - EDGE_HALF) * smoothstep(0.0, 0.7, across) * taper


def blade_iron(model, d):
    model.add("blade", "METAL", blade(outline(d), (), half_thickness))
    collar = [box((0, GRIP_Y, BLADE_START + 0.018), (0.0098, 0.034, 0.024), 0.003 if d["detail"] else 0.0, 1)]
    model.add("habaki", "TRIM", collar)


def inlay(model, d):
    if not d["detail"]:
        return
    n = 22 if d["rich"] else 8
    line, marks = [], []
    for side in (1, -1):
        for k in range(n):
            t0, t1 = 0.05 + 0.76 * k / n, 0.05 + 0.76 * (k + 1) / n
            tm = (t0 + t1) / 2
            y = edge_y(tm) + 0.74 * width(tm)
            slope = math.atan2(2 * CURVE_RISE * tm, BLADE_LENGTH)
            x = side * (half_thickness(station(tm), y) + 0.0005)
            place = frame((x, y, station(tm)), (0, math.sin(slope), math.cos(slope)))
            line.append(box((0, 0, 0), (0.0009, 0.0055, 0.52 * BLADE_LENGTH * (t1 - t0)), 0.0, 1, place))
            if d["rich"] and k % 2 == 0:
                spot = (x + side * 0.0008, y, station(tm))
                marks.append(rivet(spot, (side, 0, 0), 0.0042, 6))
    model.add("blade_line", "TRIM", line)
    if marks:
        model.add("blade_marks", "METAL", marks)


def guard(model, d):
    brass = [ring(GUARD_RADIUS, GUARD_RADIUS * 0.62, GUARD_Z - 0.007, GUARD_Z + 0.007, d["round"] + 4, translate(0, GRIP_Y, 0))]
    spokes = 6 if d["detail"] else 4
    for k in range(spokes):
        a = 2 * math.pi * k / spokes
        middle = GUARD_RADIUS * 0.42
        along = frame((middle * math.cos(a), GRIP_Y + middle * math.sin(a), GUARD_Z), (math.cos(a), math.sin(a), 0))
        brass.append(box((0, 0, 0), (0.006, 0.006, GUARD_RADIUS * 0.3), 0.0, 1, along))
    if d["detail"]:
        teeth = 12
        for k in range(teeth):
            a = 2 * math.pi * k / teeth
            reach = GUARD_RADIUS + 0.005
            along = frame((reach * math.cos(a), GRIP_Y + reach * math.sin(a), GUARD_Z), (math.cos(a), math.sin(a), 0))
            brass.append(box((0, 0, 0), (0.0066, 0.0066, 0.008), 0.0015 if d["rich"] else 0.0, 1, along))
    model.add("guard", "TRIM", brass)
    model.add("guard_core", "METAL", tube(0.024, GUARD_Z - 0.012, GUARD_Z + 0.012, d["round"], 0.003 if d["detail"] else 0.0, translate(0, GRIP_Y, 0)))
    if d["detail"]:
        for side, name in ((1, "gear_right"), (-1, "gear_left")):
            hub = (side * 0.017, GRIP_Y + 0.024, GUARD_Z + 0.036)
            gear(model, name, hub, (side, 0, 0), 0.02, 9 if d["rich"] else 0, 0.005, d["round"], 1.0)


def grip(model, d):
    model.add("grip", "LEATHER", grip_wrap(GRIP_BACK, GUARD_Z - 0.012, 0.0162, d["round"], d["rich"], 0.024))
    brass = [pommel(GRIP_BACK - 0.012, 0.02, d["round"])]
    if d["detail"]:
        brass += [tube(0.0188, z - 0.006, z + 0.006, d["round"], 0.0015, translate(0, GRIP_Y, 0)) for z in (GRIP_BACK + 0.012, GUARD_Z - 0.022)]
    model.add("fittings", "TRIM", brass)
    if d["rich"]:
        cord = []
        turns, steps = 7, 84
        for phase in (0.0, math.pi):
            path = []
            for k in range(steps + 1):
                a = phase + 2 * math.pi * turns * k / steps
                z = GRIP_BACK + 0.024 + (GUARD_Z - 0.032 - GRIP_BACK - 0.024) * k / steps
                path.append((0.0168 * math.cos(a), GRIP_Y + 0.0168 * math.sin(a), z))
            cord.append(sweep(0.0016, path, 4))
        model.add("cord", "METAL", cord)


def aether(model, d):
    glow = []
    y = GRIP_Y + 0.052
    for k in range(BREATH_LAMPS):
        t = 0.055 + 0.052 * k
        for side in (1, -1):
            spot = edge_y(t) + 0.42 * width(t)
            glow.append(box((side * (half_thickness(station(t), spot) + 0.0012), spot, station(t)), (0.0014, 0.0065, 0.022), 0.0, 1))
    glow.append(tube(0.0105, BLADE_START + 0.012, BLADE_START + 0.082, d["round"], 0.002 if d["detail"] else 0.0, translate(0, y, 0)))
    model.add("aether", "GLOW", glow)
    caps = [tube(0.0135, z - 0.006, z + 0.006, d["round"], 0.0, translate(0, y, 0)) for z in (BLADE_START + 0.01, BLADE_START + 0.084)]
    caps.append(box((0, GRIP_Y + 0.034, BLADE_START + 0.012), (0.006, 0.014, 0.008), 0.0, 1))
    model.add("vial_caps", "TRIM", caps)
    if d["detail"]:
        steam_cylinder(model, "piston", 0.0, GRIP_Y - 0.047, 0.112, 0.17, 0.0075, 0.03, d["round"], d["rich"])
        model.vent("guard_vent", (0, GRIP_Y + 0.052, BLADE_START + 0.095), (0, 0.8, 0.6), 0.09)
        for side in (1, -1):
            model.vent(f"side_vent_{side}", (side * 0.03, GRIP_Y, GUARD_Z), (side, 0.2, -0.4), 0.05)


def build(lod):
    d = LODS[lod]
    model = Model(lod)
    blade_iron(model, d)
    inlay(model, d)
    guard(model, d)
    grip(model, d)
    aether(model, d)


def main():
    here = os.path.dirname(os.path.abspath(__file__))
    out_dir = arguments()[0] if arguments() else os.path.join(here, "..", "..", "..", "assets", "models", "weapons")
    new_scene(len(LODS))
    for lod in range(len(LODS)):
        build(lod)
    save_and_export(os.path.join(out_dir, "great_katana.blend"), os.path.join(out_dir, "great_katana.mmm"))
    preview_dir = os.environ.get("MM_PREVIEW")
    if preview_dir:
        for lod in range(len(LODS)):
            preview(os.path.join(preview_dir, "great_katana.png"), lod, views=((1.9, 0.1, 0.5), (0.45, 0.3, -0.2)),
                    target=(0, 0.0, 0.45), lens=40)


if __name__ == "__main__":
    main()
