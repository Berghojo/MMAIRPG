import math
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))

from mm_kit import Model, arguments, blade, box, new_scene, preview, save_and_export, sweep, translate, tube
from mm_steam import GRIP_Y, gear, grip_wrap, pommel, ribs, rivet, stack, steam_cylinder, stud_row

LODS = [
    {"round": 18, "hole": 16, "ridges": True, "rivets": True, "detail": True, "belly": 20},
    {"round": 8, "hole": 8, "ridges": False, "rivets": False, "detail": True, "belly": 7},
    {"round": 5, "hole": 0, "ridges": False, "rivets": False, "detail": False, "belly": 3},
]

HEEL_Z = 0.075
SPINE_Y = -0.022
TIP = (0.94, 0.045)
EDGE_HEEL = (0.10, -0.215)
SPINE_HALF = 0.0072
EDGE_HALF = 0.0010
CUTOUTS = [(0.26, -0.145, 0.050, 0.020), (0.45, -0.152, 0.056, 0.019), (0.64, -0.118, 0.046, 0.015)]
HEEL_PLATE = [(0.080, -0.185), (0.185, -0.195), (0.225, -0.115), (0.185, -0.026), (0.080, -0.026)]
HEEL_RIVETS = [(0.105, -0.160), (0.105, -0.048), (0.175, -0.110)]
GEAR_CENTRE_ZY = (0.135, -0.110)


def smoothstep(a, b, x):
    t = min(1.0, max(0.0, (x - a) / (b - a)))
    return t * t * (3 - 2 * t)


def edge_y_at(t):
    base = EDGE_HEEL[1] * (1.0 - t) + TIP[1] * t
    return base - 0.175 * math.sin(math.pi * (t ** 0.72)) + 0.035 * (t ** 2.6)


def spine_y_at(t):
    base = SPINE_Y * (1.0 - t) + (TIP[1] + 0.012) * t
    return base - 0.085 * math.sin(math.pi * (t ** 0.80)) + 0.028 * math.exp(-((t - 0.68) / 0.14) ** 2)


def half_thickness(z, y):
    t = max(0.0, min(1.0, (z - HEEL_Z) / (TIP[0] - HEEL_Z)))
    sy = spine_y_at(t)
    ey = edge_y_at(t)
    frac = max(0.0, min(1.0, (y - ey) / max(sy - ey, 0.02)))
    return EDGE_HALF + (SPINE_HALF - EDGE_HALF) * smoothstep(0.05, 0.85, frac)


def edge_line(samples):
    return [(EDGE_HEEL[0] + (TIP[0] - EDGE_HEEL[0]) * (k / samples), edge_y_at(k / samples)) for k in range(1, samples + 1)]


def spine_line(samples):
    pts = []
    for k in range(1, samples):
        t = 1.0 - k / samples
        z = HEEL_Z + 0.025 + (TIP[0] - HEEL_Z - 0.05) * t
        pts.append((z, spine_y_at(t)))
    return pts


def outline(d):
    heel = [(HEEL_Z, SPINE_Y - 0.025), (HEEL_Z + 0.012, -0.125), EDGE_HEEL]
    return heel + edge_line(d["belly"]) + spine_line(max(6, d["belly"] * 2 // 3)) + [(HEEL_Z + 0.025, SPINE_Y)]


def oval_cutout(centre, rz, ry, segments):
    z, y = centre
    return [(z + rz * math.cos(2 * math.pi * k / segments), y - ry * math.sin(2 * math.pi * k / segments))
            for k in range(segments)]


def blade_iron(model, d):
    holes = [oval_cutout((z, y), rz, ry, d["hole"]) for z, y, rz, ry in CUTOUTS] if d["hole"] else []
    model.add("blade", "METAL", blade(outline(d), holes, half_thickness))


def heel_brass(model, d):
    plate_x = SPINE_HALF + 0.0018
    spine_pts = []
    steps = 14 if d["detail"] else 6
    for k in range(steps + 1):
        t = k / steps
        z = HEEL_Z + 0.025 + (TIP[0] - HEEL_Z - 0.04) * t
        spine_pts.append((0.0, spine_y_at(t) + 0.005, z))
    brass = [sweep(0.0085, spine_pts, 6 if d["detail"] else 4)]
    bow = [(0.0, GRIP_Y - 0.015 - 0.052 * math.sin(math.pi * k / 10.0), -0.075 + 0.165 * k / 10.0) for k in range(11)]
    brass.append(sweep(0.0062, bow, 6 if d["detail"] else 4))
    for side in (1, -1):
        brass.append(blade(HEEL_PLATE, (), 0.0022, translate(side * plate_x, 0, 0)))
        if d["rivets"]:
            for z, y in HEEL_RIVETS:
                brass.append(rivet((side * (plate_x + 0.0022), y, z), (side, 0, 0), 0.0058, 6))
    model.add("heel_brass", "TRIM", brass)


def hilt(model, d):
    model.add("bolster", "TRIM", box((0, GRIP_Y + 0.006, 0.068), (0.012, 0.032, 0.014), 0.003 if d["detail"] else 0.0, 1))
    model.add("grip", "LEATHER", grip_wrap(-0.078, 0.055, 0.0155, d["round"], d["ridges"]))
    if d["detail"]:
        model.add("pommel", "TRIM", pommel(-0.085, 0.018, d["round"]))
    else:
        model.add("pommel", "TRIM", tube(0.018, -0.095, -0.072, d["round"], 0.0, translate(0, GRIP_Y, 0)))


def steam_drive(model, d):
    if not d["detail"]:
        return
    cylinder_y = spine_y_at(0.12) + 0.020
    steam_cylinder(model, "spine_piston", 0.0, cylinder_y, 0.10, 0.22, 0.010, 0.035, d["round"], d["rivets"])
    model.add("saddles", "METAL", [box((0, cylinder_y - 0.009, z), (0.006, 0.005, 0.005), 0.0, 1) for z in (0.12, 0.19)])
    plate_x = SPINE_HALF + 0.0036
    gear(model, "heel_gear", (plate_x + 0.003, GEAR_CENTRE_ZY[1], GEAR_CENTRE_ZY[0]), (1, 0, 0), 0.028,
         12 if d["rivets"] else 0, 0.004, d["round"] + 2, 2.0)
    iron, lip, mouth, direction = stack((0, spine_y_at(0.24) + 0.008, 0.26), (0, 1, 0.35), 0.036, 0.0055, max(5, d["round"] - 4))
    model.add("stack", "METAL", iron)
    model.add("stack_lip", "TRIM", lip)
    model.vent("stack_vent", mouth, direction, 0.1)
    model.vent("cylinder_vent", (0, cylinder_y, 0.094), (0, 0.45, -0.9), 0.05)


def ornament(model, d):
    if not d["rivets"]:
        return
    rims, bolts = [], []
    for z, y, rz, ry in CUTOUTS:
        x = half_thickness(z, y) + 0.0018
        for side in (1, -1):
            ring = [(side * x, y - (ry + 0.004) * math.sin(2 * math.pi * k / 14), z + (rz + 0.004) * math.cos(2 * math.pi * k / 14))
                    for k in range(14)]
            rims.append(sweep(0.0032, ring, 4, closed=True))
    model.add("hole_rims", "TRIM", rims)
    for side in (1, -1):
        bolts += stud_row((side * (SPINE_HALF + 0.0038), -0.14, 0.095),
                          (side * (SPINE_HALF + 0.0038), -0.14, 0.155), (side, 0, 0), 3, 0.005, True)
    model.add("heel_bolts", "TRIM", bolts)
    model.add("guard_ribs", "METAL", ribs(0.0, GRIP_Y, -0.06, 0.04, 0.0168, 4, 0.004, d["round"]))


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
