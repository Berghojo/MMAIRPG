import math
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))

from mm_kit import Model, arguments, box, frame, new_scene, preview, save_and_export, shell, sweep, tube
from mm_steam import bolt_circle, gear, hex_bolt, rivet, stack, steam_cylinder, stud_row

LODS = [
    {"across": 26, "rim": 10, "rivets": 9, "frame": True, "detail": True},
    {"across": 12, "rim": 5, "rivets": 0, "frame": True, "detail": True},
    {"across": 6, "rim": 3, "rivets": 0, "frame": False, "detail": False},
]

BOTTOM, TOP = -0.66, 0.37
HALF_WIDTH = 0.27
BOARD_X = 0.088
BULGE = 0.05
ARC = 0.55
BOARD_THICKNESS = 0.014
TOP_ARCH = 0.035
CORNER_CLIP = 0.06
FOOT_POINT = 0.045
RIM_RADIUS = 0.016
INNER_FRAME = 0.8


def across(u):
    return (2 * u - 1) * ARC


def top_edge(s):
    return TOP + TOP_ARCH * (1 - s * s) - CORNER_CLIP * max(0.0, abs(s) - 0.82) / 0.18


def bottom_edge(s):
    return BOTTOM + FOOT_POINT * (1 - abs(s)) + CORNER_CLIP * 0.6 * max(0.0, abs(s) - 0.85) / 0.15


def board_point(u, v, lift=0.0, inset=1.0):
    """Point on the outer face over the outline: u across the width, v from foot to top; `inset` shrinks towards the
    middle for the inner frame and rivet rows."""
    s = (2 * u - 1) * inset
    a = s * ARC
    y_mid = (top_edge(0) + bottom_edge(0)) / 2
    y = bottom_edge(s) + (top_edge(s) - bottom_edge(s)) * v
    y = y_mid + (y - y_mid) * inset
    normal = (math.cos(a), 0.0, math.sin(a) * 0.35)
    length = math.sqrt(sum(c * c for c in normal))
    normal = tuple(c / length for c in normal)
    x = BOARD_X + BULGE * (math.cos(a) - math.cos(ARC)) / (1 - math.cos(ARC)) + BOARD_THICKNESS
    z = math.sin(a) / math.sin(ARC) * HALF_WIDTH
    return (x + normal[0] * lift, y, z + normal[2] * lift), normal


def board_surface(u, v):
    point, normal = board_point(u, v)
    inner = tuple(p - n * BOARD_THICKNESS for p, n in zip(point, normal))
    return inner, normal


def border(samples, inset=1.0, lift=0.0):
    ring = [board_point(k / samples, 0.0, lift, inset)[0] for k in range(samples)]
    ring += [board_point(1.0, 0.0, lift, inset)[0], board_point(1.0, 1.0, lift, inset)[0]]
    ring += [board_point(1 - k / samples, 1.0, lift, inset)[0] for k in range(1, samples)]
    ring += [board_point(0.0, 1.0, lift, inset)[0], board_point(0.0, 0.0, lift, inset)[0]]
    return ring


def board(model, d):
    model.add("board", "METAL", shell(board_surface, d["across"], 2, BOARD_THICKNESS))


def brass_frame(model, d):
    if not d["rim"]:
        return
    brass = [sweep(RIM_RADIUS, border(d["across"], 1.0, -0.002), d["rim"], closed=True)]
    if d["frame"]:
        brass.append(sweep(0.0065, border(max(6, d["across"] // 2), INNER_FRAME, 0.003), max(4, d["rim"] - 2), closed=True))
    for k in range(d["rivets"]):
        for v in (0.0, 1.0):
            point, normal = board_point((k + 0.5) / d["rivets"], v, 0.0, 0.9)
            brass.append(rivet(point, normal, 0.0095, 5))
        for u in (0.0, 1.0):
            point, normal = board_point(u, (k + 0.5) / d["rivets"], 0.0, 0.9)
            brass.append(rivet(point, normal, 0.0095, 5))
    model.add("rim", "TRIM", brass)


def viewing_slot(model, d):
    point, _ = board_point(0.5, 0.86)
    model.add("slot", "GLOW", box((point[0] + 0.002, point[1], point[2]), (0.004, 0.012, 0.1), 0.0, 1))
    if d["detail"]:
        model.add("hood", "TRIM", [box((point[0] + 0.012, point[1] + 0.024, point[2]), (0.012, 0.006, 0.12), 0.003, 1),
                                   box((point[0] + 0.008, point[1] - 0.022, point[2]), (0.008, 0.005, 0.12), 0.002, 1)])


def emblem(model, d):
    point, normal = board_point(0.5, 0.42)
    hub = frame(point, normal)
    model.add("emblem_disc", "METAL", tube(0.05, -0.002, 0.012, 16 if d["detail"] else 8, 0.003 if d["detail"] else 0.0, hub))
    if not d["detail"]:
        return
    model.add("emblem_core", "GLOW", tube(0.038, 0.012, 0.016, 16, 0.0, hub))
    model.add("emblem_hub", "TRIM", tube(0.016, 0.008, 0.024, 10, 0.003, hub))
    centre = tuple(p + n * 0.016 for p, n in zip(point, normal))
    gear(model, "emblem_gear", centre, normal, 0.125, 10 if d["rivets"] else 0, 0.008, 18 if d["rivets"] else 12, 0.5)


def steam_drive(model, d):
    if not d["detail"]:
        return
    point, _ = board_point(0.5, 0.2)
    steam_cylinder(model, "board_piston", point[0] + 0.03, point[1], -0.13, 0.09, 0.017, 0.05, 10, d["rivets"] > 0)
    for u in (0.25, 0.75):
        tip, normal = board_point(u, 0.93)
        base = tuple(p + n * 0.02 for p, n in zip(tip, normal))
        iron, lip, mouth, direction = stack(base, (0.3, 1.0, 0.0), 0.06, 0.011, 8)
        model.add(f"stack_{u}", "METAL", iron)
        model.add(f"stack_lip_{u}", "TRIM", lip)
        model.vent(f"stack_vent_{u}", mouth, direction, 0.16)
    model.add("arm_straps", "LEATHER", [box((BOARD_X - 0.004, y, 0.0), (0.006, 0.022, 0.09), 0.002, 1) for y in (-0.12, 0.12)])


def ornament(model, d):
    if not d["rivets"]:
        return
    seams, bolts = [], []
    for u in (0.3, 0.7):
        path = [board_point(u, k / 8, 0.004)[0] for k in range(9)]
        seams.append(sweep(0.0045, path, 5))
    for v in (0.22, 0.64):
        path = [board_point(k / 10, v, 0.004)[0] for k in range(11)]
        seams.append(sweep(0.0045, path, 5))
    model.add("plate_seams", "METAL", seams)
    point, normal = board_point(0.5, 0.42, 0.02)
    bolts += bolt_circle(point, normal, 0.075, 12, 0.0085, hexagonal=True)
    bolts += bolt_circle(point, normal, 0.03, 6, 0.006, hexagonal=True)
    for v in (0.22, 0.64):
        for u in (0.3, 0.7):
            p, n = board_point(u, v, 0.004)
            bolts += hex_bolt(p, n, 0.0075, 0.006)
    model.add("seam_bolts", "TRIM", bolts)
    straps = [box((BOARD_X + 0.002, y, z), (0.004, 0.012, 0.05), 0.0015, 1) for y in (-0.22, 0.0, 0.2) for z in (-0.12, 0.12)]
    model.add("brace_plates", "METAL", straps)


def build(lod):
    d = LODS[lod]
    model = Model(lod)
    board(model, d)
    brass_frame(model, d)
    viewing_slot(model, d)
    emblem(model, d)
    steam_drive(model, d)
    ornament(model, d)


def main():
    here = os.path.dirname(os.path.abspath(__file__))
    out_dir = arguments()[0] if arguments() else os.path.join(here, "..", "..", "..", "assets", "models", "weapons")
    new_scene(len(LODS))
    for lod in range(len(LODS)):
        build(lod)
    save_and_export(os.path.join(out_dir, "tower_shield.blend"), os.path.join(out_dir, "tower_shield.mmm"))
    preview_dir = os.environ.get("MM_PREVIEW")
    if preview_dir:
        for lod in range(len(LODS)):
            preview(os.path.join(preview_dir, "tower_shield.png"), lod, views=((3.2, 0.3, 0.6), (-2.0, 0.6, -2.2)),
                    target=(0.1, -0.15, 0.0), lens=45)


if __name__ == "__main__":
    main()
