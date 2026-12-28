"""The roof dormer of every house style (dormer.glb): a little house front with glazed window, gable and coursed roof.

Window heads follow the style (round, pointed, segmental, flat). Masonry styles carry a moulded entablature and finial,
timber styles bargeboards and a truss, the slum a patched sheet roof. Atoxic and soot keep their smaller footprint.

Run: python -I tools/blender/houses/dormers.py   (MM_PREVIEW=<dir> adds renders)
"""

import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

from house_kit import (DOWN, FRONT, LEFT, RIGHT, UP, Mesh, arc, band, bar, box, face, kit, moulding, prism, triangulate,  # noqa: E402
                       turned, write_pieces)

CENTRE = 1.5
SILL, HEAD = 0.25, 1.38
WINDOW_HALF = 0.52
FACE_Z, GLASS_Z, ROOM_BACK = 0.12, 0.05, -1.40
ROOF_THICK = 0.07
COURSES = 4
COURSE_LIFT = 0.028

FULL = {"eave": 1.02, "eave_y": 1.54, "ridge_y": 2.30, "wall_half": 0.82, "wall_top": 1.65, "front": 0.38, "back": -1.45, "tip": 2.83}
SMALL = {"eave": 1.00, "eave_y": 1.40, "ridge_y": 2.08, "wall_half": 0.80, "wall_top": 1.50, "front": 0.35, "back": -1.40, "tip": 2.20}

HEADS = {"baroque": "round", "palace": "round", "residence": "round", "minster": "pointed", "civic": "pointed", "science": "pointed",
         "atoxic": "pointed", "brick": "segmental", "soot": "segmental", "harbor": "segmental", "rural": "flat", "slum": "flat"}
RISES = {"round": 0.40, "pointed": 0.46, "segmental": 0.18, "flat": 0.0}
TIMBERED = ("harbor", "rural")
DRESS = {
    "atoxic": {"wall": "iron", "trim": "brass", "roof": "copper", "inner": "plaster_grey", "floor": "planks_dark", "bars": "brass",
               "glass": "glass_lit"},
    "soot": {"wall": "brick_soot", "trim": "iron", "roof": "slate", "inner": "plaster_grey", "floor": "planks_dark", "bars": "iron",
             "glass": "glass_lit"},
}
COMPACT = ("atoxic", "soot")


def dress(style):
    if style in DRESS:
        return DRESS[style]
    spec = kit.STYLES[style]
    return {"wall": spec["wall"], "trim": spec["trim"], "roof": spec["roof"], "inner": spec["inner"], "floor": spec["floor"],
            "bars": spec["trim"] if style == "slum" else "brass", "glass": spec.get("glass", "glass_lit")}


def window_head(style, grow=0.0, steps=8):
    """Curve over the opening, `grow` metres outside it."""
    rise = RISES[HEADS[style]]
    spring = HEAD - rise
    if HEADS[style] == "flat":
        return [(CENTRE - WINDOW_HALF - grow, spring + grow), (CENTRE + WINDOW_HALF + grow, spring + grow)]
    return arc(CENTRE, 2 * (WINDOW_HALF + grow), spring, rise + grow, steps, HEADS[style] == "pointed")


def front_wall(m, d, style, size):
    left, right = CENTRE - size["wall_half"], CENTRE + size["wall_half"]
    x0, x1 = CENTRE - WINDOW_HALF, CENTRE + WINDOW_HALF
    curve = window_head(style)
    top = size["wall_top"]
    for a, b in ((left, x0), (x1, right)):
        face(m, d["wall"], ((a, 0, FACE_Z), (b, 0, FACE_Z), (b, top, FACE_Z), (a, top, FACE_Z)), FRONT)
    face(m, d["wall"], ((x0, 0, FACE_Z), (x1, 0, FACE_Z), (x1, SILL, FACE_Z), (x0, SILL, FACE_Z)), FRONT)
    for (ax, ay), (bx, by) in zip(curve, curve[1:]):
        face(m, d["wall"], ((ax, ay, FACE_Z), (bx, by, FACE_Z), (bx, top, FACE_Z), (ax, top, FACE_Z)), FRONT)
        face(m, d["trim"], ((ax, ay, GLASS_Z), (bx, by, GLASS_Z), (bx, by, FACE_Z), (ax, ay, FACE_Z)), DOWN)
    for x, way, spring in ((x0, RIGHT, curve[0][1]), (x1, LEFT, curve[-1][1])):
        face(m, d["trim"], ((x, SILL, GLASS_Z), (x, spring, GLASS_Z), (x, spring, FACE_Z), (x, SILL, FACE_Z)), way)
    pane = [(x0, SILL), (x1, SILL)] + curve[::-1]
    for tri in triangulate(pane):
        face(m, d["glass"], [(pane[i][0], pane[i][1], GLASS_Z) for i in tri], FRONT)


def room(m, d, size):
    """Cheeks seen from the roof and the little niche seen through the glass."""
    top = size["wall_top"]
    for x, way in ((CENTRE - size["wall_half"], LEFT), (CENTRE + size["wall_half"], RIGHT)):
        face(m, d["wall"], ((x, 0, size["back"]), (x, 0, FACE_Z), (x, top, FACE_Z), (x, top, size["back"])), way)
    x0, x1, back = CENTRE - WINDOW_HALF, CENTRE + WINDOW_HALF, max(size["back"], ROOM_BACK)
    face(m, d["inner"], ((x0, SILL, back), (x1, SILL, back), (x1, HEAD, back), (x0, HEAD, back)), FRONT)
    face(m, d["inner"], ((x0, SILL, back), (x0, HEAD, back), (x0, HEAD, GLASS_Z), (x0, SILL, GLASS_Z)), RIGHT)
    face(m, d["inner"], ((x1, SILL, back), (x1, HEAD, back), (x1, HEAD, GLASS_Z), (x1, SILL, GLASS_Z)), LEFT)
    face(m, d["floor"], ((x0, SILL, back), (x1, SILL, back), (x1, SILL, GLASS_Z), (x0, SILL, GLASS_Z)), UP)
    face(m, d["inner"], ((x0, HEAD, back), (x1, HEAD, back), (x1, HEAD, GLASS_Z), (x0, HEAD, GLASS_Z)), DOWN)


def glazing(m, d, style):
    bars = d["bars"]
    x0, x1 = CENTRE - WINDOW_HALF, CENTRE + WINDOW_HALF
    spring = HEAD - RISES[HEADS[style]]
    z0, z1 = GLASS_Z, GLASS_Z + 0.03
    faces = "xXyYZ"
    for x in (x0, x1 - 0.055):
        box(m, bars, x, x + 0.055, SILL, spring, z0, z1, faces)
    box(m, bars, CENTRE - 0.028, CENTRE + 0.028, SILL, HEAD - 0.02, z0, z1 + 0.012, faces)
    box(m, bars, x0, x1, SILL, SILL + 0.06, z0, z1, faces)
    box(m, bars, x0, x1, spring - 0.05 if spring < HEAD else HEAD - 0.06, spring if spring < HEAD else HEAD, z0, z1, faces)
    lower = SILL + (spring - SILL) * 0.52
    box(m, bars, x0, x1, lower - 0.018, lower + 0.018, z0, z1 - 0.006, faces)


def surround(m, d, style):
    trim = d["trim"]
    if HEADS[style] == "flat":
        box(m, trim, CENTRE - 0.66, CENTRE + 0.66, HEAD, HEAD + 0.14, FACE_Z, FACE_Z + 0.08, "xXyYZ")
    else:
        band(m, trim, window_head(style), window_head(style, 0.11), FACE_Z, FACE_Z + 0.065)
        box(m, trim, CENTRE - 0.065, CENTRE + 0.065, HEAD - 0.03, HEAD + 0.17, FACE_Z, FACE_Z + 0.105, "xXyYZ")
    spring = HEAD - RISES[HEADS[style]]
    for x in (CENTRE - WINDOW_HALF - 0.09, CENTRE + WINDOW_HALF):
        box(m, trim, x, x + 0.09, SILL, spring, FACE_Z, FACE_Z + 0.045, "xXZ")
    moulding(m, trim, [(FACE_Z + 0.07, SILL - 0.11), (FACE_Z + 0.14, SILL - 0.04), (FACE_Z + 0.14, SILL)],
             CENTRE - 0.66, CENTRE + 0.66, FACE_Z)
    for x in (CENTRE - 0.56, CENTRE + 0.44):
        box(m, trim, x, x + 0.12, 0.0, SILL - 0.11, FACE_Z, FACE_Z + 0.07, "xXZ")


def posts(m, d, size):
    trim, top = d["trim"], size["wall_top"]
    for side in (-1, 1):
        x = CENTRE + side * (size["wall_half"] - 0.01)
        box(m, trim, x - 0.09, x + 0.09, 0.0, 0.18, 0.09, 0.22, "xXYZ")
        box(m, trim, x - 0.07, x + 0.07, 0.18, top - 0.20, 0.09, 0.19, "xXZ")
        box(m, trim, x - 0.09, x + 0.09, top - 0.20, top - 0.13, 0.09, 0.22, "xXyYZ")


def entablature(m, d, size):
    top = size["wall_top"]
    half = size["wall_half"] + 0.10
    moulding(m, d["trim"], [(0.17, top - 0.13), (0.22, top - 0.08), (0.22, top - 0.05), (0.27, top), (0.27, top + 0.04)],
             CENTRE - half, CENTRE + half, FACE_Z)


def gable(m, d, style, size):
    top, ridge = size["wall_top"], size["ridge_y"]
    left, right = CENTRE - size["wall_half"], CENTRE + size["wall_half"]
    face(m, d["wall"], ((left, top, FACE_Z), (right, top, FACE_Z), (CENTRE, ridge - 0.05, FACE_Z)), FRONT)
    mid = top + (ridge - top) * 0.40
    if style in TIMBERED:
        box(m, d["trim"], CENTRE - 0.045, CENTRE + 0.045, top, ridge - 0.08, FACE_Z, FACE_Z + 0.05, "xXZ")
        for side in (-1, 1):
            bar(m, d["trim"], (CENTRE + side * 0.45, top + 0.02), (CENTRE, mid + 0.08), 0.075, FACE_Z, FACE_Z + 0.04)
    elif style != "slum":
        ring = [(CENTRE + 0.14 * a, mid + 0.14 * b) for a, b in ((1, 0), (0.71, 0.71), (0, 1), (-0.71, 0.71), (-1, 0), (-0.71, -0.71),
                                                                (0, -1), (0.71, -0.71))]
        prism(m, d["trim"], ring, FACE_Z, FACE_Z + 0.045)
        boss = [(CENTRE + 0.07 * a, mid + 0.07 * b) for a, b in ((1, 0), (0, 1), (-1, 0), (0, -1))]
        prism(m, d["bars"], boss, FACE_Z + 0.045, FACE_Z + 0.07)
    else:
        for k, x in enumerate((-0.34, -0.11, 0.12)):
            box(m, d["floor"], CENTRE + x, CENTRE + x + 0.2, top, top + 0.18 + 0.05 * (k % 2), FACE_Z, FACE_Z + 0.025, "xXYZ")


def roof(m, d, size):
    """Both slopes as one stepped outline each, so every course throws a shadow line."""
    eave, eave_y, ridge = size["eave"], size["eave_y"], size["ridge_y"]
    for side in (-1, 1):
        def at(t, lift):
            return (CENTRE + side * eave * (1 - t), eave_y + (ridge - eave_y) * t + lift)
        top = []
        for k in range(COURSES):
            top += [at(k / COURSES, COURSE_LIFT if k else 0.0), at((k + 1) / COURSES, 0.0)]
        outline = [at(0.0, -ROOF_THICK)] + top + [at(1.0, -ROOF_THICK)]
        prism(m, d["roof"], outline, size["back"], size["front"] - 0.07, skip=(len(outline) - 2,))


def bargeboards(m, d, size):
    eave, eave_y, ridge = size["eave"], size["eave_y"], size["ridge_y"]
    z0, z1 = size["front"] - 0.09, size["front"]
    for side in (-1, 1):
        x = CENTRE + side * eave
        outline = [(x, eave_y - 0.11), (CENTRE, ridge - 0.11), (CENTRE, ridge + 0.02), (x, eave_y + 0.02)]
        prism(m, d["trim"], outline, z0, z1, back=True)
        box(m, d["trim"], x - 0.09 if side > 0 else x, x if side > 0 else x + 0.09, eave_y - 0.17, eave_y - 0.09, FACE_Z, z1)


def crest(m, d, style, size):
    ridge, back, front = size["ridge_y"], size["back"], size["front"]
    box(m, d["bars"] if style != "slum" else d["trim"], CENTRE - 0.035, CENTRE + 0.035, ridge - 0.02, ridge + 0.055, back, front - 0.05,
        "xXYzZ")
    tip = size["tip"] if size["tip"] > ridge + 0.2 else ridge + 0.12
    z = front - 0.07
    if style == "slum":
        turned(m, d["trim"], CENTRE, z, [(0.05, ridge), (0.035, tip - 0.2), (0.0, tip)], 4, cap=False)
        return
    span = tip - ridge
    turned(m, d["bars"], CENTRE, z, [(0.065, ridge - 0.02), (0.03, ridge + 0.2 * span), (0.075, ridge + 0.42 * span),
                                     (0.022, ridge + 0.62 * span), (0.0, tip)], 6, cap=False)


def patches(m, d, size):
    """Sheet roof: standing ribs and a nailed board across a broken pane."""
    eave, eave_y, ridge = size["eave"], size["eave_y"], size["ridge_y"]
    for side in (-1, 1):
        for z in (size["back"] + 0.35, size["back"] + 0.85, size["back"] + 1.35):
            low = (CENTRE + side * (eave - 0.02), eave_y + 0.05, z)
            high = (CENTRE + side * 0.04, ridge + 0.03, z)
            m.segment_box(d["trim"], low, high, 0.05, 0.045)
    bar(m, d["floor"], (CENTRE - 0.5, 0.52), (CENTRE + 0.42, 0.92), 0.12, GLASS_Z + 0.04, GLASS_Z + 0.065)


def dormer(style):
    d = dress(style)
    size = SMALL if style in COMPACT else FULL
    m = Mesh()
    front_wall(m, d, style, size)
    room(m, d, size)
    glazing(m, d, style)
    surround(m, d, style)
    posts(m, d, size)
    if style != "slum":
        entablature(m, d, size)
    gable(m, d, style, size)
    roof(m, d, size)
    bargeboards(m, d, size)
    crest(m, d, style, size)
    if style == "slum":
        patches(m, d, size)
    return m


def main():
    write_pieces({(style, "dormer"): dormer(style) for style in (sys.argv[1:] or HEADS)})


if __name__ == "__main__":
    main()
