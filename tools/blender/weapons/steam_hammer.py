import math
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))

from mm_kit import Model, arguments, box, frame, lathe, new_scene, preview, rotate, save_and_export, tube
from mm_steam import GRIP_Y, bolt_circle, collar, gauge, gear, grip_wrap, pommel, ribs, rivet, stack, steam_cylinder, valve_wheel

LODS = [
    {"round": 18, "fine": 12, "ridges": True, "detail": True, "rivets": True},
    {"round": 12, "fine": 6, "ridges": False, "detail": True, "rivets": False},
    {"round": 7, "fine": 4, "ridges": False, "detail": False, "rivets": False},
]

HAFT_RADIUS = 0.019
HAFT_BOTTOM, HAFT_TOP = -0.235, 0.86
HEAD_Z = 0.93
HEAD = (0.0, GRIP_Y, HEAD_Z)
DRUM_RADIUS = 0.125
DRUM_HALF = 0.21
RAM_STROKE = 0.05
BAND_STATIONS = (0.07, 0.33, 0.68)
CHAMBERS = ((0.14, 0.72),)
CHAMBER_RADIUS = 0.033
RIVETS_PER_ROW = 8


def head_frame(direction=(0, 1, 0)):
    return frame(HEAD, direction)


def haft(model, d):
    model.add("haft", "METAL", tube(HAFT_RADIUS, HAFT_BOTTOM, HAFT_TOP, d["fine"], 0.003, frame((0, GRIP_Y, 0), (0, 0, 1))))
    model.add("grip", "CLOTH2", grip_wrap(-0.215, 0.035, 0.023, d["fine"], d["ridges"], 0.03))
    brass = [collar(0.027, z, 0.022, d["fine"] + 2) for z in BAND_STATIONS] if d["detail"] else []
    brass.append(lathe([(0, 0.0), (0.032, 0.0), (0.056, 0.05), (0.056, 0.082), (0, 0.082)], 8,
                       frame((0, GRIP_Y, HAFT_TOP - 0.06), (0, 0, 1))))
    brass.append(pommel(-0.245, 0.026, d["fine"] + 2) if d["detail"] else
                 tube(0.025, -0.265, -0.225, d["fine"], 0.0, frame((0, GRIP_Y, 0), (0, 0, 1))))
    model.add("haft_brass", "TRIM", brass)


def chambers(model, d):
    glow, brass, iron = [], [], []
    for z0, z1 in CHAMBERS:
        glow.append(tube(CHAMBER_RADIUS, z0, z1, d["fine"] + 2, 0.006 if d["detail"] else 0.0, frame((0, GRIP_Y, 0), (0, 0, 1))))
        if d["detail"]:
            brass += [collar(CHAMBER_RADIUS * 1.32, z, 0.016, 8) for z in (z0, (z0 + z1) * 0.5, z1)]
            for k in range(4):
                a = (k + 0.5) * math.pi / 2
                x, y = CHAMBER_RADIUS * 1.15 * math.cos(a), GRIP_Y + CHAMBER_RADIUS * 1.15 * math.sin(a)
                iron.append(box((x, y, (z0 + z1) / 2), (0.0045, 0.0045, (z1 - z0) / 2), 0.0, 1))
    model.add("chambers", "GLOW", glow)
    if d["detail"]:
        model.add("chamber_collars", "TRIM", brass)
        model.add("chamber_cage", "METAL", iron)


def drum(model, d):
    facets = 8 if d["detail"] else 6
    profile = [(0, -DRUM_HALF), (DRUM_RADIUS - 0.024, -DRUM_HALF), (DRUM_RADIUS + 0.006, -DRUM_HALF + 0.024),
               (DRUM_RADIUS - 0.006, -0.09), (DRUM_RADIUS + 0.012, 0.0), (DRUM_RADIUS - 0.006, 0.09),
               (DRUM_RADIUS + 0.006, DRUM_HALF - 0.024), (DRUM_RADIUS - 0.024, DRUM_HALF), (0, DRUM_HALF)]
    iron = [lathe(profile, facets, head_frame())]
    if d["detail"]:
        iron.append(tube(0.036, DRUM_HALF - 0.005, DRUM_HALF + 0.055, facets, 0.004, head_frame()))
    model.add("drum", "METAL", iron)
    brass = [tube(DRUM_RADIUS + 0.012, y - 0.022, y + 0.022, facets, 0.0, head_frame())
             for y in (-0.165, 0.0, 0.165)]
    if d["detail"]:
        brass.append(lathe([(0, 0), (0.048, 0), (0.054, 0.014), (0.032, 0.028), (0, 0.034)], facets,
                           frame((HEAD[0], HEAD[1] + DRUM_HALF + 0.045, HEAD[2]), (0, 1, 0))))
    if d["rivets"]:
        for k in range(RIVETS_PER_ROW):
            a = 2 * math.pi * (k + 0.5) / RIVETS_PER_ROW
            normal = (math.sin(a), 0.0, math.cos(a))
            for y in (-0.165, 0.165):
                position = (HEAD[0] + normal[0] * (DRUM_RADIUS + 0.012), HEAD[1] + y, HEAD[2] + normal[2] * (DRUM_RADIUS + 0.012))
                brass.append(rivet(position, normal, 0.0085, 6))
    model.add("drum_brass", "TRIM", brass)
    windows = [
        box((-DRUM_RADIUS + 0.001, GRIP_Y - 0.075, HEAD_Z), (0.005, 0.036, 0.013), 0.0, 1),
        box((DRUM_RADIUS - 0.001, GRIP_Y - 0.075, HEAD_Z), (0.005, 0.036, 0.013), 0.0, 1),
        box((0.0, GRIP_Y - 0.075, HEAD_Z + DRUM_RADIUS - 0.001), (0.013, 0.036, 0.005), 0.0, 1),
        box((0.0, GRIP_Y + 0.075, HEAD_Z + DRUM_RADIUS - 0.001), (0.013, 0.036, 0.005), 0.0, 1),
    ]
    model.add("window", "GLOW", windows)


def ram(model, d):
    down = (0, -1, 0)
    profile = [(0, DRUM_HALF - 0.01), (0.088, DRUM_HALF - 0.01), (0.1, DRUM_HALF + 0.018), (0.1, DRUM_HALF + 0.045),
               (0.086, DRUM_HALF + 0.062), (0, DRUM_HALF + 0.062)]
    pivot = (HEAD[0], HEAD[1] - DRUM_HALF, HEAD[2])
    if d["detail"]:
        model.add("ram", "TRIM", lathe(profile, d["round"], head_frame(down)), motion="piston", pivot=pivot, axis=down,
                  amount=RAM_STROKE)
    else:
        model.add("ram", "TRIM", lathe(profile, d["round"], head_frame(down)))


def steam_drive(model, d):
    if not d["detail"]:
        return
    for side, name in ((1, "piston_right"), (-1, "piston_left")):
        x = side * 0.056
        steam_cylinder(model, name, x, GRIP_Y, 0.42, 0.64, 0.0145, 0.06, d["fine"], d["rivets"])
        model.add(f"{name}_clamps", "METAL", [box((side * 0.038, GRIP_Y, z), (0.016, 0.0065, 0.007), 0.0, 1)
                                                for z in (0.46, 0.6)])
    flywheel_x = DRUM_RADIUS + 0.012
    gear(model, "flywheel", (flywheel_x, GRIP_Y, HEAD_Z), (1, 0, 0), 0.085, 14 if d["rivets"] else 0, 0.008,
         d["round"], 2.0)
    model.add("axle", "METAL", tube(0.016, -0.014, 0.012, d["fine"], 0.002, frame((flywheel_x, GRIP_Y, HEAD_Z), (1, 0, 0))))
    gauge(model, "drum_gauge", (-DRUM_RADIUS - 0.004, GRIP_Y + 0.07, HEAD_Z), (-1, 0, 0), 0.026, 2.6, d["fine"] + 4,
          d["rivets"])
    for side in (1, -1):
        base = (0, HEAD[1] + DRUM_HALF - 0.01, HEAD_Z + side * 0.07)
        iron, lip, mouth, direction = stack(base, (0, 1, side * 0.45), 0.055, 0.011, d["fine"])
        model.add(f"stack_{side}", "METAL", iron)
        model.add(f"stack_lip_{side}", "TRIM", lip)
        model.vent(f"stack_vent_{side}", mouth, direction, 0.14)


def ornament(model, d):
    if not d["rivets"]:
        return
    bolts = []
    for sign in (1, -1):
        centre = (HEAD[0], HEAD[1] + sign * (DRUM_HALF - 0.004), HEAD[2])
        bolts += bolt_circle(centre, (0, sign, 0), DRUM_RADIUS * 0.8, 8, 0.009, hexagonal=True)
    model.add("drum_bolts", "METAL", bolts)
    fins = ribs(0.0, GRIP_Y, 0.12, 0.29, 0.037, 5, 0.006, d["fine"]) + ribs(0.0, GRIP_Y, 0.37, 0.59, 0.037, 5, 0.006, d["fine"])
    model.add("chamber_fins", "TRIM", fins)
    hub = (HEAD[0] - DRUM_RADIUS - 0.004, HEAD[1] - 0.075, HEAD[2] - 0.05)
    model.add("drum_wheel", "TRIM", valve_wheel(hub, (-1, 0, 0), 0.04, 5, 14), motion="spin", pivot=hub, axis=(-1, 0, 0),
              amount=0.5)
    model.add("haft_ties", "METAL", [collar(0.0215, z, 0.006, d["fine"]) for z in (-0.12, -0.04, 0.2, 0.48, 0.77, 0.82)])


def build(lod):
    d = LODS[lod]
    model = Model(lod)
    haft(model, d)
    chambers(model, d)
    drum(model, d)
    ram(model, d)
    steam_drive(model, d)
    ornament(model, d)


def main():
    here = os.path.dirname(os.path.abspath(__file__))
    out_dir = arguments()[0] if arguments() else os.path.join(here, "..", "..", "..", "assets", "models", "weapons")
    new_scene(len(LODS))
    for lod in range(len(LODS)):
        build(lod)
    save_and_export(os.path.join(out_dir, "steam_hammer.blend"), os.path.join(out_dir, "steam_hammer.mmm"))
    preview_dir = os.environ.get("MM_PREVIEW")
    if preview_dir:
        for lod in range(len(LODS)):
            preview(os.path.join(preview_dir, "steam_hammer.png"), lod, views=((1.9, 0.3, 0.45), (-1.0, 0.8, 1.6)),
                    target=(0, -0.06, 0.4), lens=40)


if __name__ == "__main__":
    main()
