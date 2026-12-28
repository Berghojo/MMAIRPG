import math
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))

from mm_blade import FAR_SECTION, MIDDLE_SECTION, NEAR_SECTION, forged
from mm_kit import Model, arguments, box, frame, new_scene, preview, ring, save_and_export, \
    sweep, translate, tube
from mm_steam import GRIP_Y, gear, grip_wrap, pommel, rivet, steam_cylinder

LODS = [
    {"along": 30, "round": 18, "fine": 8, "detail": True, "rich": True, "section": NEAR_SECTION},
    {"along": 14, "round": 10, "fine": 5, "detail": True, "rich": False, "section": MIDDLE_SECTION},
    {"along": 6, "round": 6, "fine": 4, "detail": False, "rich": False, "section": FAR_SECTION},
]

BLADE_START = 0.1
BLADE_LENGTH = 1.2
CURVE_RISE = 0.2
BASE_WIDTH = 0.060
BELLY = 0.016
TIP_SHARE = 0.13
EDGE_SHARE = 0.6
BLADE_HALF = 0.0092
GUARD_Z = 0.082
GUARD_RADIUS = 0.062
GRIP_BACK = -0.33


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
    rounds = 6 if d["detail"] else 2
    for k in range(1, rounds):
        t = k / rounds
        edge.append((edge[n][0] + (point[0] - edge[n][0]) * t, edge[n][1] + (point[1] - edge[n][1]) * t ** 1.7))
    return edge + [point], [(station(k / n), spine_y(k / n)) for k in range(n)]


def blade_iron(model, d):
    edge, spine = outline(d)
    model.add("blade", "METAL", forged(edge, spine, BLADE_HALF, d["section"]))
    collar = [box((0, GRIP_Y, BLADE_START + 0.018), (0.0098, 0.034, 0.024), 0.003 if d["detail"] else 0.0, 1)]
    model.add("habaki", "TRIM", collar)


def inlay(model, d):
    """Three brass studs in the fuller close to the guard; the rest of the blade is bare steel."""
    if not d["rich"]:
        return
    marks = []
    for side in (1, -1):
        for k in range(3):
            t = 0.10 + 0.045 * k
            marks.append(rivet((side * BLADE_HALF * 0.55, edge_y(t) + 0.59 * width(t), station(t)), (side, 0, 0), 0.0055, 6))
    model.add("blade_marks", "TRIM", marks)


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
    y = GRIP_Y + 0.052
    glow = tube(0.0085, BLADE_START + 0.012, BLADE_START + 0.062, d["round"], 0.002 if d["detail"] else 0.0, translate(0, y, 0))
    model.add("aether", "GLOW", glow)
    caps = [tube(0.0135, z - 0.006, z + 0.006, d["round"], 0.0, translate(0, y, 0)) for z in (BLADE_START + 0.01, BLADE_START + 0.064)]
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
