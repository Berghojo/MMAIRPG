import math
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))

from mm_kit import Model, arguments, box, new_scene, preview, save_and_export, shell, sweep
from mm_steam import bolt_circle, gear, hex_bolt, rivet, stack, stud_row

LODS = [
    {"grid": 18, "rim": 9, "rivets": True, "detail": True},
    {"grid": 7, "rim": 5, "rivets": False, "detail": True},
    {"grid": 4, "rim": 3, "rivets": False, "detail": False},
]

CENTRE_Y = -0.12
HALF_HEIGHT = 0.35
HALF_WIDTH = 0.23
BOARD_X = 0.088
DOME = 0.05
ARC_ACROSS = 0.6
ARC_ALONG = 0.45
THICKNESS = 0.01
RIM_RADIUS = 0.009


def board_point(u, v, lift=0.0):
    a = (u - 0.5) * 2 * ARC_ACROSS
    b = (v - 0.5) * 2 * ARC_ALONG
    normal = (math.cos(a) * math.cos(b), math.sin(b) * 0.6, math.sin(a))
    length = math.sqrt(sum(c * c for c in normal))
    normal = tuple(c / length for c in normal)
    point = (BOARD_X + DOME * (math.cos(a) * math.cos(b) - 0.8), CENTRE_Y + math.sin(b) / math.sin(ARC_ALONG) * HALF_HEIGHT,
             math.sin(a) / math.sin(ARC_ACROSS) * HALF_WIDTH)
    return tuple(p + n * lift for p, n in zip(point, normal)), normal


def board_surface(u, v):
    return board_point(u, v)


def border(samples, lift):
    ring = [board_point(k / samples, 0.0, lift)[0] for k in range(samples)]
    ring += [board_point(1.0, k / samples, lift)[0] for k in range(samples)]
    ring += [board_point(1 - k / samples, 1.0, lift)[0] for k in range(samples)]
    ring += [board_point(0.0, 1 - k / samples, lift)[0] for k in range(samples)]
    return ring


def ornament(model, d):
    if not d["rivets"]:
        return
    seams, bolts = [], []
    for v in (0.3, 0.62):
        seams.append(sweep(0.004, [board_point(k / 10, v, THICKNESS * 0.6)[0] for k in range(11)], 5))
    for u in (0.3, 0.7):
        seams.append(sweep(0.004, [board_point(u, k / 8, THICKNESS * 0.6)[0] for k in range(9)], 5))
    model.add("plate_seams", "METAL", seams)
    centre, normal = board_point(0.5, 0.42, THICKNESS + 0.012)
    bolts += bolt_circle(centre, normal, 0.045, 8, 0.0065, hexagonal=True)
    for k in range(7):
        p, n = board_point(0.08 + 0.84 * k / 6, 0.9, THICKNESS)
        bolts += hex_bolt(p, n, 0.0065, 0.005)
        p, n = board_point(0.08 + 0.84 * k / 6, 0.1, THICKNESS)
        bolts += hex_bolt(p, n, 0.0065, 0.005)
    model.add("seam_bolts", "TRIM", bolts)
    model.add("grip_brace", "METAL", [box((BOARD_X - 0.012, CENTRE_Y + dy, 0.0), (0.007, 0.006, 0.09), 0.002, 1)
                                      for dy in (-0.045, 0.045)])


def build(lod):
    d = LODS[lod]
    model = Model(lod)
    model.add("board", "METAL", shell(board_surface, d["grid"], d["grid"], THICKNESS))
    brass = [sweep(RIM_RADIUS, border(d["grid"], THICKNESS * 0.5), d["rim"], closed=True)]
    if d["rivets"]:
        for u, v in ((0.12, 0.12), (0.88, 0.12), (0.12, 0.88), (0.88, 0.88), (0.5, 0.06), (0.5, 0.94)):
            point, normal = board_point(u, v, THICKNESS)
            brass.append(rivet(point, normal, 0.009, 6))
    model.add("rim", "TRIM", brass)
    slot, normal = board_point(0.5, 0.82, THICKNESS + 0.002)
    model.add("slot", "GLOW", box(slot, (0.004, 0.014, 0.09), 0.0, 1))
    if not d["detail"]:
        return
    centre, normal = board_point(0.5, 0.42, THICKNESS + 0.006)
    gear(model, "boss_gear", centre, normal, 0.06, 10 if d["rivets"] else 0, 0.007, 14 if d["rivets"] else 10, 0.5)
    model.add("grip", "LEATHER", box((BOARD_X - 0.01, CENTRE_Y, 0.0), (0.008, 0.016, 0.07), 0.003, 1))
    tip, normal = board_point(0.8, 0.95, THICKNESS)
    iron, lip, mouth, direction = stack(tip, (0.3, 1.0, 0.2), 0.04, 0.008, 8)
    model.add("stack", "METAL", iron)
    model.add("stack_lip", "TRIM", lip)
    model.vent("stack_vent", mouth, direction, 0.1)
    ornament(model, d)


def main():
    here = os.path.dirname(os.path.abspath(__file__))
    out_dir = arguments()[0] if arguments() else os.path.join(here, "..", "..", "..", "assets", "models", "weapons")
    new_scene(len(LODS))
    for lod in range(len(LODS)):
        build(lod)
    save_and_export(os.path.join(out_dir, "riot_shield.blend"), os.path.join(out_dir, "riot_shield.mmm"))
    preview_dir = os.environ.get("MM_PREVIEW")
    if preview_dir:
        for lod in range(len(LODS)):
            preview(os.path.join(preview_dir, "riot_shield.png"), lod, views=((2.6, 0.3, 0.5), (-1.8, 0.5, -1.8)),
                    target=(0.1, -0.12, 0.0), lens=45)


if __name__ == "__main__":
    main()
