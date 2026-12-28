import math
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))

from mm_kit import Model, arguments, box, frame, lathe, new_scene, preview, rotate, save_and_export, tube
from mm_steam import GRIP_Y, bolt_circle, collar, gear, grip_wrap, pommel, rivet, stack, steam_cylinder

LODS = [
    {"round": 18, "fine": 12, "ridges": True, "detail": True, "rivets": True},
    {"round": 12, "fine": 6, "ridges": False, "detail": True, "rivets": False},
    {"round": 7, "fine": 4, "ridges": False, "detail": False, "rivets": False},
]

HAFT_RADIUS = 0.019
HAFT_BOTTOM, HAFT_TOP = -0.235, 0.86
HEAD_Z = 0.93
HEAD = (0.0, GRIP_Y, HEAD_Z)
WAIST_RADIUS = 0.078
DRUM_RADIUS = 0.118
DRUM_HALF = 0.205
RAM_STROKE = 0.05
BAND_STATIONS = (0.07, 0.40)
CHAMBER_LOW, CHAMBER_HIGH, CHAMBER_RADIUS = 0.60, 0.74, 0.026
RIVETS_PER_ROW = 8


def head_frame(direction=(0, 1, 0)):
    return frame(HEAD, direction)


def haft(model, d):
    model.add("haft", "METAL", tube(HAFT_RADIUS, HAFT_BOTTOM, HAFT_TOP, 8, 0.003, frame((0, GRIP_Y, 0), (0, 0, 1))))
    model.add("grip", "CLOTH2", grip_wrap(-0.215, 0.035, 0.023, d["fine"], d["ridges"], 0.03))
    brass = [collar(0.027, z, 0.022, d["fine"] + 2) for z in BAND_STATIONS] if d["detail"] else []
    brass.append(lathe([(0, 0.0), (0.032, 0.0), (0.056, 0.05), (0.056, 0.082), (0, 0.082)], 8,
                       frame((0, GRIP_Y, HAFT_TOP - 0.06), (0, 0, 1))))
    brass.append(pommel(-0.245, 0.026, d["fine"] + 2) if d["detail"] else
                 tube(0.025, -0.265, -0.225, d["fine"], 0.0, frame((0, GRIP_Y, 0), (0, 0, 1))))
    model.add("haft_brass", "TRIM", brass)


def chamber(model, d):
    """One short pressure vial below the head, behind six iron bars between two brass collars."""
    low, high = CHAMBER_LOW, CHAMBER_HIGH
    model.add("chamber", "GLOW", tube(CHAMBER_RADIUS * 0.86, low, high, d["fine"] + 2, 0.0, frame((0, GRIP_Y, 0), (0, 0, 1))))
    model.add("chamber_collars", "TRIM", [lathe([(0, z - 0.020), (0.026, z - 0.020), (0.036, z - 0.008), (0.036, z + 0.008), (0.026, z + 0.020), (0, z + 0.020)], 8,
                                                frame((0, GRIP_Y, 0), (0, 0, 1))) for z in (low, high)])
    if d["detail"]:
        bars = [(CHAMBER_RADIUS * 1.12 * math.cos(math.pi * k / 3), GRIP_Y + CHAMBER_RADIUS * 1.12 * math.sin(math.pi * k / 3)) for k in range(6)]
        model.add("chamber_cage", "METAL", [box((x, y, (low + high) / 2), (0.0055, 0.0055, (high - low) / 2), 0.0, 1) for x, y in bars])


def drum(model, d):
    """Two heavy eight-sided striking blocks on a narrow waist; the fire shows only through the slits of the waist."""
    block = [(0, 0.072), (WAIST_RADIUS + 0.008, 0.072), (DRUM_RADIUS, 0.100), (DRUM_RADIUS, 0.158), (DRUM_RADIUS - 0.022, DRUM_HALF), (0, DRUM_HALF)]
    turn = rotate(22.5, "Z")
    model.add("blocks", "METAL", [lathe(block, 8, head_frame((0, side, 0)) @ turn) for side in (1, -1)])
    model.add("waist", "METAL", tube(WAIST_RADIUS, -0.080, 0.080, 8, 0.0, head_frame() @ turn))
    brass = [tube(DRUM_RADIUS + 0.007, side * 0.129 - 0.013, side * 0.129 + 0.013, 8, 0.0, head_frame() @ turn) for side in (1, -1)]
    if d["rivets"]:
        for k in range(RIVETS_PER_ROW):
            a = 2 * math.pi * k / RIVETS_PER_ROW
            reach = (DRUM_RADIUS + 0.007) * math.cos(math.pi / 8)
            normal = (math.sin(a), 0.0, math.cos(a))
            brass += [rivet((normal[0] * reach, HEAD[1] + y, HEAD[2] + normal[2] * reach), normal, 0.0085, 6) for y in (-0.129, 0.129)]
    if d["detail"]:
        brass += [tube(WAIST_RADIUS + 0.007, y - 0.007, y + 0.007, 8, 0.0, head_frame() @ turn) for y in (-0.055, 0.055)]
    model.add("drum_brass", "TRIM", brass)
    face = WAIST_RADIUS * math.cos(math.pi / 8)
    model.add("window", "GLOW", [box((side * (face - 0.001), GRIP_Y + y, HEAD_Z), (0.004, 0.0055, 0.022), 0.0, 1) for side in (1, -1) for y in (-0.030, -0.010, 0.010, 0.030)])


def ram(model, d):
    down = (0, -1, 0)
    profile = [(0, DRUM_HALF - 0.01), (0.076, DRUM_HALF - 0.01), (0.076, DRUM_HALF + 0.022), (0.066, DRUM_HALF + 0.036), (0, DRUM_HALF + 0.036)]
    pivot = (HEAD[0], HEAD[1] - DRUM_HALF, HEAD[2])
    if d["detail"]:
        model.add("ram", "METAL", lathe(profile, d["round"], head_frame(down)), motion="piston", pivot=pivot, axis=down,
                  amount=RAM_STROKE)
    else:
        model.add("ram", "METAL", lathe(profile, d["round"], head_frame(down)))


def steam_drive(model, d):
    if not d["detail"]:
        return
    for side, name in ((1, "piston_right"), (-1, "piston_left")):
        x = side * 0.036
        steam_cylinder(model, name, x, GRIP_Y, 0.44, 0.56, 0.0105, 0.05, d["fine"], d["rivets"])
        model.add(f"{name}_clamps", "METAL", [box((side * 0.026, GRIP_Y, z), (0.010, 0.0065, 0.006), 0.0, 1) for z in (0.46, 0.54)])
    hub = (0.0, GRIP_Y, HEAD_Z + WAIST_RADIUS + 0.004)
    gear(model, "flywheel", hub, (0, 0, 1), 0.044, 10 if d["rivets"] else 0, 0.010, d["fine"], 2.0)
    base = (0, HEAD[1] + 0.045, HEAD_Z + WAIST_RADIUS - 0.012)
    iron, lip, mouth, direction = stack(base, (0, 0.45, 1), 0.070, 0.012, d["fine"])
    model.add("stack", "METAL", iron)
    model.add("stack_lip", "TRIM", lip)
    model.vent("stack_vent", mouth, direction, 0.14)
    model.vent("ram_vent", (0, HEAD[1] - DRUM_HALF, HEAD_Z + 0.07), (0, -0.4, 1), 0.10)


def ornament(model, d):
    if not d["rivets"]:
        return
    centre = (HEAD[0], HEAD[1] + DRUM_HALF - 0.004, HEAD[2])
    model.add("drum_bolts", "METAL", bolt_circle(centre, (0, 1, 0), DRUM_RADIUS * 0.60, 8, 0.009, hexagonal=True))
    model.add("back_plate", "TRIM", tube(0.036, DRUM_HALF - 0.004, DRUM_HALF + 0.012, 8, 0.004, head_frame()))
    model.add("haft_wrap", "LEATHER", grip_wrap(0.13, 0.33, 0.0225, d["fine"], True, 0.03))
    model.add("haft_ties", "METAL", [collar(0.0235, z, 0.008, d["fine"]) for z in (-0.12, 0.12, 0.34)])


def build(lod):
    d = LODS[lod]
    model = Model(lod)
    haft(model, d)
    chamber(model, d)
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
