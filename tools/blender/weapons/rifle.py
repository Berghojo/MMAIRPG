import math
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))

from mm_kit import Model, arguments, box, frame, lathe, new_scene, preview, rotate, save_and_export, slab, sweep, \
    translate, tube
from mm_steam import ribs, stud_row, valve_wheel

LODS = [
    {"round": 20, "fine": 12, "bevel": 2, "rivets": True, "small": True},
    {"round": 12, "fine": 8, "bevel": 1, "rivets": True, "small": True},
    {"round": 8, "fine": 5, "bevel": 0, "rivets": False, "small": False},
]

SCOPE_Y = 0.074
RECEIVER_CENTER = (0.0, -0.008, 0.08)
RECEIVER_HALF = (0.026, 0.034, 0.095)
STOCK_OUTLINE = [
    (0.012, -0.024), (-0.06, -0.028), (-0.14, -0.016), (-0.3, -0.004), (-0.356, -0.006), (-0.362, -0.145),
    (-0.33, -0.152), (-0.2, -0.114), (-0.105, -0.092), (-0.08, -0.116), (-0.052, -0.126), (-0.03, -0.116),
    (-0.022, -0.072), (0.012, -0.05),
]
FORE_END_OUTLINE = [(0.275, -0.026), (0.53, -0.024), (0.548, -0.036), (0.525, -0.054), (0.3, -0.06), (0.275, -0.054)]
SCOPE_PROFILE = [(0, -0.11), (0.019, -0.11), (0.023, -0.104), (0.023, -0.066), (0.014, -0.05), (0.014, 0.15),
                 (0.023, 0.178), (0.029, 0.184), (0.029, 0.25), (0, 0.25)]
SCOPE_PROFILE_FAR = [(0, -0.11), (0.022, -0.11), (0.022, -0.06), (0.014, -0.05), (0.014, 0.16), (0.029, 0.184),
                     (0.029, 0.25), (0, 0.25)]
MUZZLE_PROFILE = [(0, 0.74), (0.019, 0.74), (0.019, 1.06), (0.024, 1.072), (0.024, 1.1), (0.03, 1.13),
                  (0.038, 1.163), (0.038, 1.185), (0.016, 1.185), (0.014, 1.16), (0, 1.16)]
MUZZLE_PROFILE_FAR = [(0, 0.74), (0.019, 0.74), (0.019, 1.07), (0.038, 1.165), (0.038, 1.185), (0, 1.185)]
BAND_STATIONS = (0.31, 0.47, 0.63)


def along_z(x, y):
    return translate(x, y, 0)


def collar(radius, z, length, segments, x=0.0, y=0.0):
    return tube(radius, z - length / 2, z + length / 2, segments, 0.0, along_z(x, y))


def rivet(position, normal):
    return lathe([(0, 0), (0.0032, 0), (0.0022, 0.0022), (0, 0.0028)], 5, frame(position, normal), rounded=True)


def stock(model, d):
    bevel = 0.006 if d["bevel"] else 0.0
    model.add("stock", "LEATHER", [slab(STOCK_OUTLINE, 0.022, bevel, d["bevel"]),
                                   slab(FORE_END_OUTLINE, 0.021, bevel, d["bevel"])])
    if d["small"]:
        model.add("butt_plate", "TRIM", box((0, -0.075, -0.366), (0.023, 0.073, 0.006), 0.002 if d["bevel"] else 0.0, 1))


def receiver(model, d):
    bevel = 0.004 if d["bevel"] else 0.0
    iron = [box(RECEIVER_CENTER, RECEIVER_HALF, bevel, d["bevel"]),
            box((0, 0.032, 0.075), (0.009, 0.008, 0.085), bevel * 0.5, min(d["bevel"], 1)),
            box((0, -0.05, 0.17), (0.012, 0.01, 0.03), 0.0, 1)]
    if d["small"]:
        guard = [(0, -0.042 - 0.034 * math.sin(math.pi * k / 8), 0.0 + 0.08 * k / 8) for k in range(9)]
        iron.append(sweep(0.0035, guard, d["fine"]))
        iron.append(slab([(0.028, -0.042), (0.038, -0.042), (0.034, -0.064), (0.026, -0.07)], 0.003))
    model.add("receiver", "METAL", iron)
    brass = [tube(0.024, 0.11, 0.24, d["fine"] if d["small"] else 4, 0.006 if d["bevel"] else 0.0, along_z(0, -0.074))]
    for side in (1, -1):
        brass.append(box((side * 0.0272, -0.008, 0.08), (0.0015, 0.024, 0.075), 0.0008 if d["bevel"] else 0.0, 1))
        if d["rivets"]:
            for z in (0.015, 0.145):
                for y in (-0.025, 0.009):
                    brass.append(rivet((side * 0.0285, y, z), (side, 0, 0)))
    model.add("receiver_brass", "TRIM", brass)
    if d["small"]:
        model.add("canister_straps", "METAL", [collar(0.027, z, 0.01, d["fine"], y=-0.074) for z in (0.14, 0.21)])


def scope(model, d):
    profile = SCOPE_PROFILE if d["small"] else SCOPE_PROFILE_FAR
    model.add("scope", "TRIM", lathe(profile, d["round"], along_z(0, SCOPE_Y)))
    iron = [box((0, 0.05, z), (0.006, 0.014, 0.007), 0.0012 if d["bevel"] else 0.0, 1) for z in (-0.01, 0.13)]
    if d["rivets"]:
        iron += [collar(0.018, z, 0.014, d["fine"] + 2, y=SCOPE_Y) for z in (-0.01, 0.13)]
        iron.append(collar(0.031, 0.245, 0.012, d["round"], y=SCOPE_Y))
        iron.append(collar(0.02, -0.11, 0.008, d["round"], y=SCOPE_Y))
    model.add("scope_iron", "METAL", iron)
    if d["rivets"]:
        model.add("scope_turrets", "TRIM", [
            tube(0.008, 0.0, 0.017, d["fine"], 0.0015 if d["bevel"] else 0.0, frame((0, SCOPE_Y + 0.012, 0.05), (0, 1, 0))),
            tube(0.007, 0.0, 0.015, d["fine"], 0.0015 if d["bevel"] else 0.0, frame((0.012, SCOPE_Y, 0.05), (1, 0, 0))),
        ])


VIAL_LOW, VIAL_HIGH = 0.20, 0.33


def chamber(model, d):
    """A short aether vial in front of the breech; everything ahead of it is an iron barrel."""
    model.add("chamber_core", "GLOW", tube(0.022, VIAL_LOW, VIAL_HIGH, d["round"], 0.0, along_z(0, 0)))
    model.add("chamber_barrel", "METAL", lathe([(0, VIAL_HIGH), (0.030, VIAL_HIGH), (0.030, 0.56), (0.025, 0.58), (0.025, 0.80), (0, 0.80)], d["round"], along_z(0, 0)))
    model.add("chamber_collars", "TRIM", [collar(0.034, z, 0.018, d["round"]) for z in ((0.19, 0.335, 0.57, 0.81) if d["small"] else (0.19, 0.335))])
    if d["small"]:
        bars = [(0.026 * math.cos(math.pi * k / 3), 0.026 * math.sin(math.pi * k / 3)) for k in range(6)]
        model.add("chamber_cage", "METAL", [box((x, y, (VIAL_LOW + VIAL_HIGH) / 2), (0.0036, 0.0036, (VIAL_HIGH - VIAL_LOW) / 2), 0.0, 1) for x, y in bars])


def barrel(model, d):
    model.add("shroud", "METAL", [
        tube(0.020, 0.80, 1.07, d["round"], 0.002 if d["bevel"] else 0.0, along_z(0, 0)),
        lathe(MUZZLE_PROFILE if d["small"] else MUZZLE_PROFILE_FAR, d["round"], along_z(0, 0)),
    ])
    brass = [collar(0.032, 0.82, 0.026, d["round"]), collar(0.027, 0.94, 0.018, d["round"]), collar(0.040, 1.155, 0.020, d["round"])] if d["small"] else [collar(0.038, 1.15, 0.022, d["round"])]
    model.add("barrel", "TRIM", brass)
    if d["small"]:
        model.add("muzzle_iron", "METAL", [
            collar(0.043, 1.172, 0.014, d["round"]),
            slab([(1.12, 0.02), (1.142, 0.02), (1.14, 0.048), (1.128, 0.048)], 0.003),
            slab([(0.85, 0.018), (0.895, 0.018), (0.89, 0.034), (0.858, 0.034)], 0.0045),
        ])


def steam_drive(model, d):
    for side, name in ((1, "piston_right"), (-1, "piston_left")):
        x = side * 0.038
        if d["small"]:
            model.add(f"cylinder_{name}", "TRIM", [
                tube(0.011, 0.29, 0.4, d["fine"], 0.002 if d["bevel"] else 0.0, along_z(x, -0.008)),
                collar(0.0135, 0.305, 0.01, d["fine"], x=x, y=-0.008),
            ])
            rod = [tube(0.0048, 0.395, 0.465, d["fine"], 0.0, along_z(x, -0.008)),
                   collar(0.008, 0.465, 0.01, d["fine"], x=x, y=-0.008)]
            model.add(name, "METAL", rod, motion="piston", pivot=(x, -0.008, 0.4), axis=(0, 0, 1), amount=0.035)
    if not d["rivets"]:
        return
    knob = lathe([(0, -0.008), (0.006, -0.007), (0.0075, 0), (0.006, 0.007), (0, 0.008)], d["fine"],
                 frame((0.06, 0.008, 0.1), (1, 0, 0)))
    handle = tube(0.0042, 0.0, 0.034, d["fine"], 0.0, frame((0.026, 0.008, 0.1), (1, 0, 0)))
    model.add("bolt", "METAL", [handle, knob], motion="piston", pivot=(0.026, 0.008, 0.1), axis=(0, 0, -1),
              amount=0.045)
    model.add("gear", "TRIM", gear(d), motion="spin", pivot=(-0.0275, -0.016, 0.055), axis=(-1, 0, 0), amount=1.0)


def gear(d):
    place = frame((-0.0275, -0.016, 0.055), (-1, 0, 0))
    pieces = [tube(0.015, 0.0, 0.006, d["fine"], 0.001 if d["bevel"] else 0.0, place)]
    teeth = 10 if d["rivets"] else 0
    for k in range(teeth):
        tooth = box((0.0175, 0, 0.003), (0.003, 0.0022, 0.0028), 0.0, 1)
        tooth.transform(place @ rotate(360.0 * k / teeth, "Z"))
        pieces.append(tooth)
    if d["rivets"]:
        pieces.append(tube(0.004, 0.006, 0.01, 8, 0.0, place))
    return pieces


def vents(model):
    for side in (1, -1):
        model.vent(f"muzzle_vent_{side}", (side * 0.036, 0.0, 1.15), (side, 0.2, 0.15), 0.11)
        model.vent(f"chamber_vent_{side}", (side * 0.034, 0.01, 0.2), (side, 0.6, -0.3), 0.06)


def ornament(model, d):
    if not (d["rivets"] and d["bevel"] > 1):
        return
    bolts = []
    for side in (1, -1):
        bolts += stud_row((side * 0.0275, -0.03, 0.0), (side * 0.0275, -0.03, 0.15), (side, 0, 0), 4, 0.0042, True)
        bolts += stud_row((side * 0.011, -0.0245, -0.34), (side * 0.011, -0.0245, -0.1), (side, 0, 0), 4, 0.0038)
    model.add("receiver_bolts", "METAL", bolts)
    fins = ribs(0.0, 0.0, 0.61, 0.77, 0.0290, 7, 0.007, d["fine"])
    model.add("barrel_fins", "METAL", fins)
    model.add("scope_hoods", "METAL", [tube(0.0265, 0.178, 0.186, d["round"], 0.0, along_z(0, SCOPE_Y))]
              + [collar(0.0305, 0.215 + 0.012 * k, 0.004, d["round"], y=SCOPE_Y) for k in range(3)])
    path = [(0.0335, 0.012, 0.11), (0.05, 0.02, 0.2), (0.05, 0.02, 0.4), (0.036, 0.0, 0.48)]
    model.add("steam_pipe", "TRIM", sweep(0.0042, path, d["fine"]))
    hub = (-0.0285, -0.016, 0.1)
    model.add("chamber_wheel", "TRIM", valve_wheel(hub, (-1, 0, 0), 0.02, 5, 12), motion="spin", pivot=hub,
              axis=(-1, 0, 0), amount=0.5)


def build(lod):
    d = LODS[lod]
    model = Model(lod)
    stock(model, d)
    receiver(model, d)
    scope(model, d)
    chamber(model, d)
    barrel(model, d)
    steam_drive(model, d)
    ornament(model, d)
    vents(model)


def main():
    here = os.path.dirname(os.path.abspath(__file__))
    out_dir = arguments()[0] if arguments() else os.path.join(here, "..", "..", "..", "assets", "models", "weapons")
    new_scene(len(LODS))
    for lod in range(len(LODS)):
        build(lod)
    save_and_export(os.path.join(out_dir, "rifle.blend"), os.path.join(out_dir, "rifle.mmm"))
    preview_dir = os.environ.get("MM_PREVIEW")
    if preview_dir:
        for lod in range(len(LODS)):
            preview(os.path.join(preview_dir, "rifle.png"), lod, views=((1.9, 0.12, 0.4), (1.0, 0.55, -0.5)),
                    target=(0, 0, 0.4), lens=40)


if __name__ == "__main__":
    main()
