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

HEEL_Z = 0.075
SPINE_Y = -0.008
SPINE_END_Z = 0.72
TIP = (0.835, -0.055)
EDGE_HEEL = (0.105, -0.245)
EDGE_DEPTH = -0.310
EDGE_BELLY = 0.150
HOLES = [(0.23, -0.105, 0.032), (0.34, -0.112, 0.029), (0.45, -0.106, 0.025), (0.555, -0.092, 0.019)]
SPINE_HALF = 0.0062
EDGE_HALF = 0.0011
HEEL_PLATE = [(0.082, -0.195), (0.16, -0.195), (0.19, -0.11), (0.165, -0.022), (0.082, -0.022)]
HEEL_RIVETS = [(0.102, -0.17), (0.102, -0.05), (0.155, -0.11)]
GEAR_CENTRE_ZY = (0.125, -0.108)


def smoothstep(a, b, x):
    t = min(1.0, max(0.0, (x - a) / (b - a)))
    return t * t * (3 - 2 * t)


def half_thickness(z, y):
    return EDGE_HALF + (SPINE_HALF - EDGE_HALF) * smoothstep(-0.29, -0.06, y)


def edge_line(samples):
    points = []
    for k in range(1, samples + 1):
        t = k / samples
        z = EDGE_HEEL[0] + (TIP[0] - EDGE_HEEL[0]) * t
        curve = EDGE_HEEL[1] * (1.0 - t) + TIP[1] * t - EDGE_BELLY * math.sin(math.pi * (t ** 0.82))
        points.append((z, curve))
    return points


def spine_line(samples):
    points = []
    for k in range(1, samples):
        t = k / samples
        z = SPINE_END_Z + (HEEL_Z + 0.03 - SPINE_END_Z) * t
        arch = 0.026 * math.sin(math.pi * t) - 0.018 * (1.0 - t)
        points.append((z, SPINE_Y + arch))
    return points


def outline(d):
    heel = [(HEEL_Z, SPINE_Y - 0.035), (HEEL_Z + 0.015, -0.155), EDGE_HEEL]
    return heel + edge_line(d["belly"]) + [TIP, (SPINE_END_Z, SPINE_Y - 0.018)] + spine_line(max(4, d["belly"] // 2)) + [(HEEL_Z + 0.03, SPINE_Y)]


def circle(centre, radius, segments):
    z, y = centre
    return [(z + radius * math.cos(2 * math.pi * k / segments), y - radius * math.sin(2 * math.pi * k / segments))
            for k in range(segments)]


def blade_iron(model, d):
    holes = [circle((z, y), r, d["hole"]) for z, y, r in HOLES] if d["hole"] else []
    model.add("blade", "METAL", blade(outline(d), holes, half_thickness))


def heel_brass(model, d):
    plate_x = half_thickness(0, -0.108) + 0.0018
    spine_pts = [(0.0, SPINE_Y + 0.004 + 0.026 * math.sin(math.pi * (1.0 - t)) - 0.018 * t, HEEL_Z + 0.03 + (SPINE_END_Z - HEEL_Z - 0.03) * t)
                 for t in [k / 10.0 for k in range(11)]]
    brass = [sweep(0.0068, spine_pts, 6 if d["detail"] else 4)]
    for side in (1, -1):
        brass.append(blade(HEEL_PLATE, (), 0.0020, translate(side * plate_x, 0, 0)))
        if d["rivets"]:
            for z, y in HEEL_RIVETS:
                brass.append(rivet((side * (plate_x + 0.0020), y, z), (side, 0, 0), 0.0058, 6))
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
