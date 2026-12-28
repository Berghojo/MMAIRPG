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

BOTTOM, TOP = -0.72, 0.32
HALF_WIDTH = 0.315
BOARD_X = 0.115
BULGE = 0.062
ARC = 0.56
BOARD_THICKNESS = 0.014
TOP_ARCH = 0.068
CORNER_CLIP = 0.072
FOOT_POINT = 0.185
RIM_RADIUS = 0.0165
INNER_FRAME = 0.82


def across(u):
    return (2 * u - 1) * ARC


def top_edge(s):
    return TOP + TOP_ARCH * (1 - s * s) - CORNER_CLIP * max(0.0, abs(s) - 0.78) / 0.22


def bottom_edge(s):
    return BOTTOM - FOOT_POINT * (1 - abs(s) ** 1.15) + 0.16 * abs(s) ** 1.4


def board_point(u, v, lift=0.0, inset=1.0):
    s = (2 * u - 1) * inset
    taper = 0.62 + 0.38 * (v ** 0.72)
    a = s * ARC * taper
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
    model.add("board", "METAL", shell(board_surface, d["across"], 4, BOARD_THICKNESS))


def brass_frame(model, d):
    if not d["rim"]:
        return
    brass = [sweep(RIM_RADIUS, border(d["across"], 1.0, -0.002), d["rim"], closed=True)]
    if d["frame"]:
        brass.append(sweep(0.0085, border(max(6, d["across"] // 2), INNER_FRAME, 0.004), max(4, d["rim"] - 2), closed=True))
    for k in range(d["rivets"]):
        for v in (0.0, 1.0):
            point, normal = board_point((k + 0.5) / d["rivets"], v, 0.0, 0.91)
            brass.append(rivet(point, normal, 0.011, 5))
        for u in (0.0, 1.0):
            point, normal = board_point(u, (k + 0.5) / d["rivets"], 0.0, 0.91)
            brass.append(rivet(point, normal, 0.011, 5))
    model.add("rim", "TRIM", brass)


def emblem(model, d):
    point, normal = board_point(0.5, 0.52, 0.016)
    hub = frame(point, normal)
    model.add("emblem_disc", "METAL", tube(0.082, -0.002, 0.016, 16 if d["detail"] else 8, 0.003 if d["detail"] else 0.0, hub))
    if not d["detail"]:
        return
    model.add("emblem_core", "GLOW", tube(0.044, 0.015, 0.022, 16, 0.0, hub))
    spokes = [tube(0.026, 0.014, 0.032, 10, 0.004, hub)]
    centre = tuple(p + n * 0.018 for p, n in zip(point, normal))
    gear(model, "emblem_gear", centre, normal, 0.128, 12 if d["rivets"] else 0, 0.020, 24 if d["rivets"] else 12, 0.5)
    for k in range(6):
        ang = 2 * math.pi * k / 6
        p1 = tuple(p + n * 0.020 for p, n in zip(point, normal))
        dy = 0.118 * math.cos(ang)
        dz = 0.118 * math.sin(ang)
        p2 = (p1[0] - 0.010 * (math.sin(ang) ** 2), p1[1] + dy, p1[2] + dz)
        spokes.append(sweep(0.0075, [p1, p2], 5))
    model.add("emblem_spokes", "TRIM", spokes)


def straps_and_vents(model, d):
    if not d["detail"]:
        return
    for u in (0.30, 0.70):
        tip, normal = board_point(u, 0.85, -0.012)
        model.vent(f"vent_{u}", tip, (-0.3, 0.6, 0.0), 0.12)
    model.add("arm_straps", "LEATHER", [box((BOARD_X - 0.004, y, 0.0), (0.006, 0.022, 0.09), 0.002, 1) for y in (-0.16, 0.08)])


PANELS = ((0.055, 0.455, 0.075, 0.445), (0.545, 0.945, 0.075, 0.445), (0.055, 0.455, 0.555, 0.925), (0.545, 0.945, 0.555, 0.925))
PANEL_LIFT, KEEL_LIFT = 0.013, 0.026


def panel_surface(u0, u1, v0, v1):
    """A raised plate with chamfered borders, laid on the board inside the inner frame."""
    def surface(u, v):
        rim = min(u, 1 - u, v, 1 - v)
        point, normal = board_point(u0 + (u1 - u0) * u, v0 + (v1 - v0) * v, 0.002 + PANEL_LIFT * min(1.0, rim / 0.10), INNER_FRAME)
        return point, normal
    return surface


def plating(model, d):
    """Four raised iron plates, a sharp keel down the middle and a cross band: the face is armour, not a flat board."""
    if not d["frame"]:
        return
    steps = (10, 10) if d["rivets"] else (4, 4)
    model.add("plates", "METAL", [shell(panel_surface(*panel), *steps, 0.004) for panel in PANELS])
    keel = []
    for k in range(9):
        v = 0.02 + 0.96 * k / 8
        ridge, _ = board_point(0.5, v, KEEL_LIFT, INNER_FRAME)
        left, _ = board_point(0.466, v, 0.0, INNER_FRAME)
        right, _ = board_point(0.534, v, 0.0, INNER_FRAME)
        keel.append((left, ridge, right))

    def keel_surface(u, v):
        at = min(int(v * 8), 7)
        t = v * 8 - at
        a, b, c = (tuple(p + (q - p) * t for p, q in zip(keel[at][n], keel[at + 1][n])) for n in range(3))
        near, far, share = (a, b, u * 2) if u <= 0.5 else (b, c, u * 2 - 1)
        return tuple(p + (q - p) * share for p, q in zip(near, far)), (1.0, 0.0, 0.0)
    model.add("keel", "TRIM", shell(keel_surface, 2, 8, 0.003))


def ornament(model, d):
    if not d["rivets"]:
        return
    bolts = []
    for u0, u1, v0, v1 in PANELS:
        for u, v in ((0.10, 0.10), (0.90, 0.10), (0.10, 0.90), (0.90, 0.90)):
            point, normal = board_point(u0 + (u1 - u0) * u, v0 + (v1 - v0) * v, PANEL_LIFT + 0.002, INNER_FRAME)
            bolts += hex_bolt(point, normal, 0.010)
    point, normal = board_point(0.5, 0.52, 0.020)
    bolts += bolt_circle(point, normal, 0.088, 8, 0.008, hexagonal=True)
    model.add("seam_bolts", "TRIM", bolts)


def build(lod):
    d = LODS[lod]
    model = Model(lod)
    board(model, d)
    brass_frame(model, d)
    plating(model, d)
    emblem(model, d)
    straps_and_vents(model, d)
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
