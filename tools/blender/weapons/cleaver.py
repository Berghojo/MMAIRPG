import math
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))

from mm_kit import Model, arguments, blade, box, new_scene, preview, save_and_export, sweep, translate, tube
from mm_steam import GRIP_Y, bolt_circle, gear, grip_wrap, hex_bolt, pommel, ribs, rivet, stack, steam_cylinder, stud_row

LODS = [
    {"round": 20, "hole": 20, "ridges": True, "rivets": True, "detail": True, "belly": 18},
    {"round": 8, "hole": 7, "ridges": False, "rivets": False, "detail": True, "belly": 5},
    {"round": 5, "hole": 0, "ridges": False, "rivets": False, "detail": False, "belly": 2},
]

HEEL_Z = 0.078
SPINE_Y = -0.012
SPINE_END_Z = 0.69
TIP = (0.785, -0.305)
EDGE_HEEL = (0.095, -0.275)
EDGE_DEPTH = -0.29
EDGE_BELLY = 0.032
HOLES = [(0.22, -0.105, 0.028), (0.32, -0.107, 0.028), (0.42, -0.108, 0.027), (0.515, -0.107, 0.024),
         (0.6, -0.104, 0.017)]
SPINE_HALF = 0.0058
EDGE_HALF = 0.0011
HEEL_PLATE = [(0.082, -0.205), (0.15, -0.205), (0.172, -0.13), (0.152, -0.032), (0.082, -0.032)]
HEEL_RIVETS = [(0.1, -0.18), (0.1, -0.06), (0.145, -0.12)]
GEAR_CENTRE_ZY = (0.118, -0.118)


def smoothstep(a, b, x):
    t = min(1.0, max(0.0, (x - a) / (b - a)))
    return t * t * (3 - 2 * t)


def half_thickness(z, y):
    return EDGE_HALF + (SPINE_HALF - EDGE_HALF) * smoothstep(-0.29, -0.1, y)


def edge_line(samples):
    points = []
    for k in range(1, samples + 1):
        t = k / samples
        z = EDGE_HEEL[0] + (TIP[0] - 0.02 - EDGE_HEEL[0]) * t
        points.append((z, EDGE_DEPTH - EDGE_BELLY * math.sin(math.pi * t) * (1 - 0.4 * t)))
    return points


def outline(d):
    heel = [(HEEL_Z, SPINE_Y - 0.045), (HEEL_Z + 0.004, -0.2), EDGE_HEEL]
    return heel + edge_line(d["belly"]) + [TIP, (SPINE_END_Z, SPINE_Y), (HEEL_Z + 0.03, SPINE_Y)]


def circle(centre, radius, segments):
    z, y = centre
    return [(z + radius * math.cos(2 * math.pi * k / segments), y - radius * math.sin(2 * math.pi * k / segments))
            for k in range(segments)]


def blade_iron(model, d):
    holes = [circle((z, y), r, d["hole"]) for z, y, r in HOLES] if d["hole"] else []
    model.add("blade", "METAL", blade(outline(d), holes, half_thickness))


def heel_brass(model, d):
    plate_x = half_thickness(0, -0.118) + 0.0018
    brass = [box((0, SPINE_Y + 0.003, (HEEL_Z + 0.03 + SPINE_END_Z) / 2),
                 (SPINE_HALF + 0.0016, 0.0055, (SPINE_END_Z - HEEL_Z - 0.03) / 2), 0.0015 if d["detail"] else 0.0, 1)]
    for side in (1, -1):
        brass.append(blade(HEEL_PLATE, (), 0.0018, translate(side * plate_x, 0, 0)))
        if d["rivets"]:
            for z, y in HEEL_RIVETS:
                brass.append(rivet((side * (plate_x + 0.0018), y, z), (side, 0, 0), 0.0055, 6))
    model.add("heel_brass", "TRIM", brass)


def hilt(model, d):
    model.add("bolster", "TRIM", box((0, GRIP_Y + 0.006, 0.066), (0.011, 0.027, 0.013), 0.003 if d["detail"] else 0.0, 1))
    model.add("grip", "LEATHER", grip_wrap(-0.075, 0.053, 0.0155, d["round"], d["ridges"]))
    if d["detail"]:
        model.add("pommel", "TRIM", pommel(-0.082, 0.017, d["round"]))
    else:
        model.add("pommel", "TRIM", tube(0.018, -0.095, -0.072, d["round"], 0.0, translate(0, GRIP_Y, 0)))


def steam_drive(model, d):
    if not d["detail"]:
        return
    cylinder_y = SPINE_Y + 0.02
    steam_cylinder(model, "spine_piston", 0.0, cylinder_y, 0.1, 0.23, 0.0105, 0.04, d["round"], d["rivets"])
    model.add("saddles", "METAL", [box((0, cylinder_y - 0.009, z), (0.006, 0.005, 0.005), 0.0, 1) for z in (0.13, 0.2)])
    plate_x = half_thickness(0, -0.118) + 0.0036
    gear(model, "heel_gear", (plate_x + 0.003, GEAR_CENTRE_ZY[1], GEAR_CENTRE_ZY[0]), (1, 0, 0), 0.03,
         12 if d["rivets"] else 0, 0.004, d["round"] + 4, 2.0)
    iron, lip, mouth, direction = stack((0, SPINE_Y + 0.005, 0.27), (0, 1, 0.35), 0.04, 0.006, max(5, d["round"] - 4))
    model.add("stack", "METAL", iron)
    model.add("stack_lip", "TRIM", lip)
    model.vent("stack_vent", mouth, direction, 0.1)
    model.vent("cylinder_vent", (0, cylinder_y, 0.094), (0, 0.45, -0.9), 0.05)


def ornament(model, d):
    if not d["rivets"]:
        return
    rims, bolts, ticks = [], [], []
    for z, y, r in HOLES:
        x = half_thickness(z, y) + 0.0016
        for side in (1, -1):
            ring = [(side * x, y - (r + 0.004) * math.sin(2 * math.pi * k / 16), z + (r + 0.004) * math.cos(2 * math.pi * k / 16))
                    for k in range(16)]
            rims.append(sweep(0.0028, ring, 4, closed=True))
    model.add("hole_rims", "TRIM", rims)
    for side in (1, -1):
        for k in range(9):
            z = 0.2 + 0.055 * k
            x = half_thickness(z, -0.2) + 0.0004
            ticks.append(box((side * x, -0.2, z), (0.0007, 0.0024, 0.015), 0.0, 1))
            ticks.append(box((side * x, -0.235, z + 0.02), (0.0007, 0.0016, 0.01), 0.0, 1))
        bolts += stud_row((side * (half_thickness(0, -0.118) + 0.0036), -0.2, 0.095),
                          (side * (half_thickness(0, -0.118) + 0.0036), -0.2, 0.15), (side, 0, 0), 3, 0.005, True)
    model.add("blade_ticks", "METAL", ticks)
    model.add("heel_bolts", "TRIM", bolts)
    model.add("guard_ribs", "METAL", ribs(0.0, GRIP_Y, -0.06, 0.04, 0.0168, 4, 0.004, d["round"]))
    model.add("spine_ribs", "METAL", [box((0, SPINE_Y + 0.004, 0.3 + 0.07 * k), (SPINE_HALF + 0.002, 0.004, 0.012), 0.001, 1)
                                     for k in range(5)])


def build(lod):
    d = LODS[lod]
    model = Model(lod)
    blade_iron(model, d)
    heel_brass(model, d)
    hilt(model, d)
    steam_drive(model, d)
    ornament(model, d)


def main():
    here = os.path.dirname(os.path.abspath(__file__))
    out_dir = arguments()[0] if arguments() else os.path.join(here, "..", "..", "..", "assets", "models", "weapons")
    new_scene(len(LODS))
    for lod in range(len(LODS)):
        build(lod)
    save_and_export(os.path.join(out_dir, "cleaver.blend"), os.path.join(out_dir, "cleaver.mmm"))
    preview_dir = os.environ.get("MM_PREVIEW")
    if preview_dir:
        for lod in range(len(LODS)):
            preview(os.path.join(preview_dir, "cleaver.png"), lod, views=((1.3, 0.1, 0.35), (0.6, 0.5, -0.4)),
                    target=(0, -0.13, 0.33), lens=45)


if __name__ == "__main__":
    main()
