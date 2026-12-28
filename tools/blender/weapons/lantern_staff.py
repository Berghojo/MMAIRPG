import math
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))

from mm_blade import MIDDLE_SECTION, forged
from mm_kit import Model, arguments, box, frame, lathe, new_scene, preview, ring, rotate, save_and_export, sweep, tube
from mm_steam import GRIP_Y, bolt_circle, gauge, grip_wrap, ribs, stack, steam_cylinder, valve_wheel

LODS = [
    {"round": 16, "fine": 10, "scroll": 28, "detail": True, "ridges": True},
    {"round": 8, "fine": 6, "scroll": 14, "detail": True, "ridges": False},
    {"round": 6, "fine": 4, "scroll": 9, "detail": False, "ridges": False},
]

SHAFT_RADIUS = 0.018
LANTERN_FLOOR = 0.94
LANTERN_SCALE = 1.14
SHAFT_BOTTOM, SHAFT_TOP = -0.47, LANTERN_FLOOR + 0.01
IRON_BANDS = (-0.42, -0.13, 0.12, 0.46, 0.72, 0.92)
LANTERN_BASE = [(0, 0.0), (0.036, 0.0), (0.056, 0.022), (0.052, 0.040), (0, 0.040)]
LANTERN_GLASS = [(0, 0.038), (0.034, 0.046), (0.042, 0.115), (0.034, 0.182), (0, 0.192)]
LANTERN_ROOF = [(0, 0.178), (0.058, 0.178), (0.062, 0.192), (0.040, 0.224), (0.018, 0.246), (0.010, 0.270), (0, 0.285)]
LANTERN_MIDDLE = 0.115
LANTERN_CENTRE = (0.0, GRIP_Y, LANTERN_FLOOR + LANTERN_MIDDLE * LANTERN_SCALE)
LANTERN_TOP = LANTERN_FLOOR + 0.278 * LANTERN_SCALE
CAGE_BARS = 8
FERRULE = [(0, -0.50), (0.006, -0.50), (0.020, -0.47), (0.021, -0.45), (0, -0.45)]


def along_staff(z=0.0):
    return frame((0, GRIP_Y, z), (0, 0, 1))


def lantern_profile(profile):
    return [(r * LANTERN_SCALE, LANTERN_FLOOR + z * LANTERN_SCALE) for r, z in profile]


def lantern_point(radius, height, angle):
    return (radius * LANTERN_SCALE * math.cos(angle), GRIP_Y + radius * LANTERN_SCALE * math.sin(angle),
            LANTERN_FLOOR + height * LANTERN_SCALE)


def scroll(centre_y, centre_z, start_radius, end_radius, turns, side, samples):
    points = []
    for k in range(samples + 1):
        t = k / samples
        a = 2 * math.pi * turns * t
        r = start_radius + (end_radius - start_radius) * t
        points.append((0.0, centre_y + side * r * math.cos(a), centre_z + r * math.sin(a)))
    return points


def shaft(model, d):
    model.add("shaft", "METAL", [tube(SHAFT_RADIUS, SHAFT_BOTTOM, SHAFT_TOP, d["fine"], 0.0, along_staff()),
                                 lathe(FERRULE, d["fine"], along_staff())])
    model.add("grip", "CLOTH2", grip_wrap(-0.1, 0.09, 0.021, d["fine"] + 2, d["ridges"]))
    bands = IRON_BANDS if d["detail"] else IRON_BANDS[::2]
    trim = [lathe([(0, -0.014), (0.021, -0.014), (0.026, -0.004), (0.026, 0.004), (0.021, 0.014), (0, 0.014)],
                  d["fine"] + 2, along_staff(z)) for z in bands]
    model.add("bands", "TRIM", trim)


CROOK = [(0.70, 0.016), (0.80, 0.030), (0.90, 0.066), (1.02, 0.108), (1.16, 0.118), (1.28, 0.090), (1.345, 0.034)]


def scrollwork(model, d):
    """Two wrought arms that rise from the shaft, embrace the lantern and carry it from above."""
    steps = d["scroll"] // 4
    brass = []
    for side, reach in ((1, 1.0), (-1, 1.0)):
        path = [(0.0, GRIP_Y + side * y * reach, z) for z, y in smoothed_arm(CROOK, steps if d["detail"] else 1)]
        brass.append(sweep(0.0085, path, max(4, d["fine"] - 3)))
        if d["detail"]:
            brass.append(sweep(0.0060, scroll(GRIP_Y + side * 0.050, 0.775, 0.034, 0.012, 0.9, -side, d["scroll"] // 2), max(4, d["fine"] - 4)))
    model.add("scrollwork", "TRIM", brass)
    if d["detail"]:
        model.add("arm_blades", "METAL", [forged([(1.00, -0.130 * side + GRIP_Y), (1.10, -0.150 * side + GRIP_Y), (1.24, -0.150 * side + GRIP_Y), (1.40, -0.118 * side + GRIP_Y)],
                                                 [(1.00, -0.110 * side + GRIP_Y), (1.14, -0.114 * side + GRIP_Y), (1.27, -0.098 * side + GRIP_Y), (1.40, -0.118 * side + GRIP_Y)], 0.0075, MIDDLE_SECTION) for side in (1, -1)])


def smoothed_arm(points, steps):
    line = []
    for k in range(len(points) - 1):
        before, a, b, after = points[max(k - 1, 0)], points[k], points[k + 1], points[min(k + 2, len(points) - 1)]
        for s in range(steps):
            t = s / steps
            line.append(tuple(0.5 * (2 * q + (r - p) * t + (2 * p - 5 * q + 4 * r - w) * t * t + (3 * q - p - 3 * r + w) * t ** 3) for p, q, r, w in zip(before, a, b, after)))
    return line + [points[-1]]


def lantern(model, d):
    model.add("lantern_glass", "GLOW", lathe(lantern_profile(LANTERN_GLASS), 8, along_staff()))
    model.add("lantern_brass", "TRIM", [lathe(lantern_profile(LANTERN_BASE), 8, along_staff()),
                                        lathe(lantern_profile(LANTERN_ROOF), 8, along_staff())])
    if not d["detail"]:
        return
    bars = []
    for k in range(CAGE_BARS):
        a = 2 * math.pi * (k + 0.5) / CAGE_BARS
        bars.append(sweep(0.0042, [lantern_point(0.052, 0.036, a), lantern_point(0.056, LANTERN_MIDDLE, a),
                                   lantern_point(0.054, 0.188, a)], 4))
    bars.append(tube(0.022, LANTERN_FLOOR - 0.045, LANTERN_FLOOR, d["fine"], 0.003, along_staff()))
    model.add("lantern_cage", "TRIM", bars)


def ring_path(radius, segments):
    return [(radius * math.cos(2 * math.pi * k / segments), radius * math.sin(2 * math.pi * k / segments), 0.0)
            for k in range(segments)]


def steam_drive(model, d):
    if not d["detail"]:
        return
    segments = 20 if d["ridges"] else 12
    model.add("ring_level", "TRIM", sweep(0.005, ring_path(0.078, segments), 5, frame(LANTERN_CENTRE, (0, 0, 1)), closed=True),
              motion="spin", pivot=LANTERN_CENTRE, axis=(0, 0, 1), amount=1.5)
    tilt = (0.0, -0.94, -0.33)
    model.add("ring_tilted", "TRIM", sweep(0.0045, ring_path(0.090, segments), 5, frame(LANTERN_CENTRE, tilt), closed=True),
              motion="spin", pivot=LANTERN_CENTRE, axis=tilt, amount=1.0)
    steam_cylinder(model, "shaft_piston", 0.027, GRIP_Y, 0.56, 0.76, 0.0095, 0.04, d["fine"], d["ridges"])
    model.add("piston_clamps", "METAL", [box((0.018, GRIP_Y, z), (0.0045, 0.006, 0.006), 0.0, 1) for z in (0.6, 0.72)])
    gauge(model, "shaft_gauge", (0.021, GRIP_Y, 0.32), (1, 0, 0), 0.017, 2.4, d["fine"] + 4, d["ridges"])
    iron, lip, mouth, direction = stack((0, GRIP_Y, LANTERN_TOP), (0, 0.25, 1), 0.024, 0.0065, d["fine"])
    model.add("chimney", "METAL", iron)
    model.add("chimney_lip", "TRIM", lip)
    model.vent("chimney_vent", mouth, direction, 0.1)
    model.vent("piston_vent", (0.027, GRIP_Y, 0.554), (0.5, 0.5, -1), 0.04)


def ornament(model, d):
    if not d["ridges"]:
        return
    fins = ribs(0.0, GRIP_Y, 0.2, 0.46, 0.0185, 6, 0.006, d["fine"])
    fins += ribs(0.0, GRIP_Y, -0.38, -0.2, 0.0185, 4, 0.006, d["fine"])
    model.add("shaft_fins", "METAL", fins)
    bolts = []
    for z in (0.85, 0.99):
        bolts += bolt_circle((0, GRIP_Y, z), (0, 0, 1), 0.024, 6, 0.0045)
    model.add("band_studs", "TRIM", bolts)
    ribs_top = []
    for k in range(CAGE_BARS):
        a = 2 * math.pi * (k + 0.5) / CAGE_BARS
        ribs_top.append(sweep(0.0035, [lantern_point(0.05, 0.19, a), lantern_point(0.038, 0.225, a),
                                       lantern_point(0.014, 0.25, a)], 4))
    model.add("roof_ribs", "TRIM", ribs_top)
    model.add("lantern_hoops", "METAL",
              [ring(0.066, 0.058, LANTERN_FLOOR + z * LANTERN_SCALE - 0.004, LANTERN_FLOOR + z * LANTERN_SCALE + 0.004,
                    d["round"], along_staff()) for z in (0.045, 0.175)])
    hub = (-0.024, GRIP_Y, 0.4)
    model.add("shaft_wheel", "TRIM", valve_wheel(hub, (-1, 0, 0), 0.03, 6, 14), motion="spin", pivot=hub, axis=(-1, 0, 0),
              amount=0.5)


def build(lod):
    d = LODS[lod]
    model = Model(lod)
    shaft(model, d)
    scrollwork(model, d)
    lantern(model, d)
    steam_drive(model, d)
    ornament(model, d)


def main():
    here = os.path.dirname(os.path.abspath(__file__))
    out_dir = arguments()[0] if arguments() else os.path.join(here, "..", "..", "..", "assets", "models", "weapons")
    new_scene(len(LODS))
    for lod in range(len(LODS)):
        build(lod)
    save_and_export(os.path.join(out_dir, "lantern_staff.blend"), os.path.join(out_dir, "lantern_staff.mmm"))
    preview_dir = os.environ.get("MM_PREVIEW")
    if preview_dir:
        for lod in range(len(LODS)):
            preview(os.path.join(preview_dir, "lantern_staff.png"), lod, views=((2.4, 0.0, 0.45), (1.4, 0.9, 1.9)),
                    target=(0, -0.06, 0.45), lens=40)


if __name__ == "__main__":
    main()
