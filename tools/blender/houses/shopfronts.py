"""Shop bays and house door bays of the styles without hand-modelled town fronts (wall_shop_40, wall_door_40, wall_door_34).

Shop: panelled stall riser, sill, three-light window with glazed top lights, jamb pilasters, console brackets, fascia and
hood. Door: stepped architrave on plinth blocks, stone step, transom, barred fanlight, lantern, bell plate and an overdoor in
the style's own character. The clear openings are those of the generated kit (door 1.60 x 2.85 m, shop 2.40 x 2.43 m), the
leaf itself is the game's door_leaf_l/r; cornice and bay pilasters are the kit's, so the bays line up with their neighbours.

Run: python -I tools/blender/houses/shopfronts.py [style ...]   (MM_PREVIEW=<dir> adds renders)
"""

import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

from house_kit import (BACK, DOWN, FRONT, LEFT, RIGHT, UP, Mesh, arc, band, bar, box, face, frustum, kit, moulding, prism,  # noqa: E402
                       side_prism, triangulate, turned, write_pieces)

BAY, WALL = kit.BAY, kit.WALL
SHOP = (0.30, 2.70, 0.62, 3.05)
DOOR = (0.70, 2.30, 0.0, 2.85)
SHOP_GLASS_Z = -WALL * 0.55
FAN_GLASS_Z = -WALL * 0.45
MULLIONS = (0.96, 2.04)
TRANSOM_Y = 2.50
STEP_HEIGHT = kit.THRESHOLD_HEIGHT

STYLES = {
    "baroque": {"joint": "planks_dark", "bars": "brass", "head": "round", "overdoor": "pediment"},
    "civic": {"joint": "planks_dark", "bars": "brass", "head": "pointed", "overdoor": "gothic"},
    "science": {"joint": "planks_dark", "bars": "brass", "head": "pointed", "overdoor": "gothic"},
    "atoxic": {"joint": "planks_dark", "bars": "brass", "head": "pointed", "overdoor": "gothic"},
    "brick": {"joint": "timber", "bars": "timber", "head": "segmental", "overdoor": "voussoirs"},
    "soot": {"joint": "iron", "bars": "iron", "head": "segmental", "overdoor": "voussoirs"},
    "harbor": {"joint": "timber", "bars": "timber", "head": "segmental", "overdoor": "gablet"},
    "rural": {"joint": "timber", "bars": "timber", "head": "flat", "overdoor": "pent"},
    "slum": {"joint": "planks_dark", "bars": "iron_rust", "head": "flat", "overdoor": "sheet"},
}


def dress(style, height):
    spec = kit.STYLES[style]
    ground = height >= kit.GROUND - 0.1
    return dict(STYLES[style], wall=spec["ground"] if ground else spec["wall"], inner=spec["inner"], trim=spec["trim"],
                frame=spec["frame"], glass=spec.get("glass", "glass_lit"), ground=ground,
                accent=spec["frame"] if style in ("civic", "science", "atoxic") else spec["trim"])


def pierced_wall(m, d, height, opening):
    x0, x1, y0, y1 = opening
    for mat, z, way in ((d["wall"], 0.0, FRONT), (d["inner"], -WALL, BACK)):
        spans = [(0.0, x0, 0.0, height), (x1, BAY, 0.0, height), (x0, x1, y1, height)] + ([(x0, x1, 0.0, y0)] if y0 > 0 else [])
        for a, b, c, e in spans:
            face(m, mat, ((a, c, z), (b, c, z), (b, e, z), (a, e, z)), way)
    trim = d["trim"]
    for x, way in ((x0, RIGHT), (x1, LEFT)):
        face(m, trim, ((x, y0, 0), (x, y1, 0), (x, y1, -WALL), (x, y0, -WALL)), way)
    face(m, trim, ((x0, y1, 0), (x1, y1, 0), (x1, y1, -WALL), (x0, y1, -WALL)), DOWN)
    if y0 > 0:
        face(m, trim, ((x0, y0, 0), (x1, y0, 0), (x1, y0, -WALL), (x0, y0, -WALL)), UP)


def plinth(m, mat, x0, x1):
    moulding(m, mat, [(0.09, 0.0), (0.09, 0.34), (0.06, 0.36), (0.06, 0.41), (0.02, 0.45)], x0, x1)


def fielded(m, mat, x0, x1, y0, y1, z0, z1, inset=0.05):
    """Raised and fielded panel: bevelled flanks around a flat middle."""
    low = [(x0, y0), (x1, y0), (x1, y1), (x0, y1)]
    high = [(x0 + inset, y0 + inset), (x1 - inset, y0 + inset), (x1 - inset, y1 - inset), (x0 + inset, y1 - inset)]
    face(m, mat, [(x, y, z1) for x, y in high], FRONT)
    for k, way in enumerate(((0, -1, 1), (1, 0, 1), (0, 1, 1), (-1, 0, 1))):
        n = (k + 1) % 4
        face(m, mat, ((*low[k], z0), (*low[n], z0), (*high[n], z1), (*high[k], z1)), way)


def stall_riser(m, d):
    x0, x1 = SHOP[0], SHOP[1]
    moulding(m, d["trim"], [(0.14, 0.0), (0.14, 0.11), (0.09, 0.15)], x0, x1)
    face(m, d["joint"], ((x0, 0.14, 0.04), (x1, 0.14, 0.04), (x1, 0.57, 0.04), (x0, 0.57, 0.04)), FRONT)
    width = (x1 - x0) / 3
    for k in range(3):
        a = x0 + k * width
        fielded(m, d["joint"], a + 0.09, a + width - 0.09, 0.21, 0.50, 0.04, 0.085)
        for x in (a, a + width - 0.035):
            box(m, d["joint"], x, x + 0.035, 0.15, 0.55, 0.04, 0.07, "xXZ")
    moulding(m, d["trim"], [(0.10, 0.54), (0.18, 0.59), (0.18, 0.64), (0.14, 0.665)], x0 - 0.02, x1 + 0.02)


def top_light(m, d, x0, x1, y0, y1):
    """Glazing of one light above the transom, shaped like the style's window head."""
    bars, z0, z1 = d["bars"], SHOP_GLASS_Z, SHOP_GLASS_Z + 0.035
    cx = (x0 + x1) / 2
    if d["head"] == "flat":
        for k in (1, 2):
            x = x0 + (x1 - x0) * k / 3
            box(m, bars, x - 0.016, x + 0.016, y0, y1, z0, z1, "xXZ")
        return
    rise = {"round": 0.30, "pointed": 0.36, "segmental": 0.17}[d["head"]]
    spring = y1 - rise - 0.05
    pointed = d["head"] == "pointed"
    inner = arc(cx, x1 - x0, spring, rise, 8, pointed)
    outer = arc(cx, x1 - x0, spring + 0.035, rise, 8, pointed)
    for (ax, ay), (bx, by) in zip(inner, inner[1:]):
        face(m, bars, ((ax, ay, z1), (bx, by, z1), (bx, by + 0.035, z1), (ax, ay + 0.035, z1)), FRONT)
        face(m, d["joint"], ((ax, ay + 0.035, z0 + 0.02), (bx, by + 0.035, z0 + 0.02), (bx, y1, z0 + 0.02), (ax, y1, z0 + 0.02)), FRONT)
        face(m, d["joint"], ((ax, ay + 0.035, z0 + 0.02), (bx, by + 0.035, z0 + 0.02), (bx, y1, z0 + 0.02), (ax, y1, z0 + 0.02)), BACK)
    box(m, bars, cx - 0.016, cx + 0.016, y0, max(p[1] for p in outer) - 0.03, z0, z1 - 0.004, "xXZz")


def shop_window(m, d):
    x0, x1, y0, y1 = SHOP
    glass = ((x0, y0, SHOP_GLASS_Z), (x1, y0, SHOP_GLASS_Z), (x1, y1, SHOP_GLASS_Z), (x0, y1, SHOP_GLASS_Z))
    face(m, d["glass"], glass, FRONT)
    joint, z0, z1 = d["joint"], SHOP_GLASS_Z - 0.04, SHOP_GLASS_Z + 0.07
    box(m, joint, x0, x0 + 0.08, y0, y1, z0, z1, "XzZ")
    box(m, joint, x1 - 0.08, x1, y0, y1, z0, z1, "xzZ")
    box(m, joint, x0 + 0.08, x1 - 0.08, y1 - 0.08, y1, z0, z1, "yzZ")
    box(m, joint, x0 + 0.08, x1 - 0.08, y0, y0 + 0.11, z0, z1, "YzZ")
    for x in MULLIONS:
        box(m, joint, x - 0.045, x + 0.045, y0 + 0.11, y1 - 0.08, z0, z1 - 0.01, "xXzZ")
    box(m, joint, x0 + 0.08, x1 - 0.08, TRANSOM_Y - 0.05, TRANSOM_Y + 0.05, z0, z1 + 0.02, "yYzZ")
    edges = (x0 + 0.08,) + MULLIONS + (x1 - 0.08,)
    for k, (a, b) in enumerate(zip(edges, edges[1:])):
        a, b = a + (0.045 if k else 0.0), b - (0.045 if k < 2 else 0.0)
        top_light(m, d, a, b, TRANSOM_Y + 0.05, y1 - 0.08)
    for x in (edges[0] + 0.31, edges[-1] - 0.31):
        box(m, d["bars"], x - 0.015, x + 0.015, y0 + 0.11, TRANSOM_Y - 0.05, SHOP_GLASS_Z, SHOP_GLASS_Z + 0.03, "xXZz")
    for a, b in ((edges[0], MULLIONS[0] - 0.045), (MULLIONS[1] + 0.045, edges[-1])):
        box(m, d["bars"], a, b, 1.16, 1.19, SHOP_GLASS_Z, SHOP_GLASS_Z + 0.025, "yYZz")


def shop_frame(m, d):
    """Pilasters on both jambs, scrolled consoles above them, the fascia board between and its hood."""
    trim, joint = d["trim"], d["joint"]
    for x0 in (0.13, 2.69):
        x1 = x0 + 0.18
        box(m, trim, x0 - 0.01, x1 + 0.01, 0.0, 0.66, 0.0, 0.135, "xXYZ")
        fielded(m, trim, x0 + 0.02, x1 - 0.02, 0.18, 0.54, 0.135, 0.155, 0.025)
        box(m, trim, x0 + 0.01, x1 - 0.01, 0.66, 2.92, 0.0, 0.065, "xXZ")
        for x in (x0 + 0.045, x1 - 0.075):
            box(m, trim, x, x + 0.03, 0.80, 2.80, 0.065, 0.085, "xXyYZ")
        moulding(m, trim, [(0.07, 2.92), (0.12, 2.98), (0.12, 3.04), (0.09, 3.06)], x0 - 0.01, x1 + 0.01)
        console = [(0.0, 3.06), (0.07, 3.06), (0.11, 3.12), (0.09, 3.22), (0.13, 3.34), (0.21, 3.42), (0.24, 3.50), (0.0, 3.50)]
        side_prism(m, trim, console, x0 + 0.02, x1 - 0.02, skip=(len(console) - 1,))
    box(m, joint, 0.29, 2.71, 3.05, 3.50, 0.0, 0.06, "yZ")
    for a, b, c, e in ((0.40, 2.60, 3.11, 3.145), (0.40, 2.60, 3.40, 3.435), (0.40, 0.435, 3.145, 3.40), (2.565, 2.60, 3.145, 3.40)):
        box(m, d["accent"], a, b, c, e, 0.06, 0.085, "xXyYZ")
    diamond = [(1.5, 3.17), (1.66, 3.272), (1.5, 3.375), (1.34, 3.272)]
    prism(m, d["accent"], diamond, 0.06, 0.095)
    moulding(m, trim, [(0.10, 3.50), (0.21, 3.54), (0.26, 3.55), (0.26, 3.60), (0.14, 3.63)], 0.10, 2.90)


def shop_bay(style, height=kit.GROUND):
    d = dress(style, height)
    m = Mesh()
    pierced_wall(m, d, height, SHOP)
    for x0, x1 in ((0.0, SHOP[0]), (SHOP[1], BAY)):
        plinth(m, d["trim"], x0, x1)
    stall_riser(m, d)
    shop_window(m, d)
    shop_frame(m, d)
    kit._molded_cornice(m, d["trim"], d["accent"], height)
    for x in (0.0, BAY - 0.14):
        box(m, d["trim"], x, x + 0.14, 0.45, height - 0.30, 0.0, 0.09, "xXZ")
    return m


def architrave(m, d, top):
    x0, x1, _, y1 = DOOR
    trim = d["trim"]
    for side, x in ((-1, x0), (1, x1)):
        def span(a, b):
            return (x - b, x - a) if side < 0 else (x + a, x + b)
        box(m, trim, *span(0.0, 0.05), 0.40, y1, 0.0, 0.135, "xXZ")
        box(m, trim, *span(0.05, 0.12), 0.40, y1 + 0.05, 0.0, 0.085, "xXZ")
        box(m, trim, *span(0.12, 0.17), 0.40, top, 0.0, 0.12, "xXZ")
        box(m, trim, *span(0.0, 0.19), 0.0, 0.34, 0.0, 0.165, "xXYZ")
        frustum(m, trim, (*span(0.0, 0.19), 0.34, 0.0, 0.165), (*span(0.01, 0.17), 0.40, 0.0, 0.135), cap=False)
    box(m, trim, x0 - 0.05, x1 + 0.05, y1, y1 + 0.05, 0.0, 0.135, "yZ")
    box(m, trim, x0 - 0.12, x1 + 0.12, y1 + 0.05, top, 0.0, 0.10, "yZ")


def threshold(m, d):
    x0, x1 = DOOR[0], DOOR[1]
    box(m, d["trim"], x0, x1, 0.0, STEP_HEIGHT, -WALL, 0.20, "xXYz")
    frustum(m, d["trim"], (x0 - 0.16, x1 + 0.16, 0.0, 0.16, 0.38), (x0 - 0.14, x1 + 0.14, STEP_HEIGHT, 0.18, 0.355))
    face(m, d["trim"], ((x0, STEP_HEIGHT, 0.0), (x1, STEP_HEIGHT, 0.0), (x1, STEP_HEIGHT, 0.20), (x0, STEP_HEIGHT, 0.20)), UP)


def fanlight(m, d):
    x0, x1, _, y1 = DOOR
    top = kit.DOOR_LEAF_HEIGHT
    frame, bars = d["frame"], d["bars"]
    box(m, frame, x0, x1, top, top + 0.10, -WALL * 0.6, -WALL * 0.3, "yYzZ")
    box(m, frame, x0, x1, top + 0.065, top + 0.10, -WALL * 0.3, -WALL * 0.24, "yYZ")
    face(m, d["glass"], ((x0, top + 0.10, FAN_GLASS_Z), (x1, top + 0.10, FAN_GLASS_Z), (x1, y1, FAN_GLASS_Z), (x0, y1, FAN_GLASS_Z)), FRONT)
    z0, z1 = FAN_GLASS_Z, FAN_GLASS_Z + 0.03
    low, cx = top + 0.10, (x0 + x1) / 2
    for a in (x0, x1 - 0.04):
        box(m, bars, a, a + 0.04, low, y1, z0, z1, "xXZ")
    box(m, bars, x0, x1, y1 - 0.04, y1, z0, z1, "yZ")
    if d["head"] == "flat":
        for k in range(1, 5):
            x = x0 + (x1 - x0) * k / 5
            box(m, bars, x - 0.016, x + 0.016, low, y1 - 0.04, z0, z1, "xXZ")
        return
    hub = arc(cx, 0.44, low, 0.15, 6)
    for (ax, ay), (bx, by) in zip(hub, hub[1:]):
        bar(m, bars, (ax, ay), (bx, by), 0.03, z0, z1)
    for degrees in (25, 55, 90, 125, 155):
        a = math.radians(degrees)
        dx, dy = math.cos(a), math.sin(a)
        reach = min((y1 - 0.04 - low) / dy, 0.74 / abs(dx) if abs(dx) > 1e-6 else 9.0)
        bar(m, bars, (cx + dx * 0.20, low + dy * 0.14), (cx + dx * reach, low + dy * reach), 0.026, z0, z1)


def lantern(m, d):
    frame = d["frame"]
    box(m, frame, 0.49, 0.57, 2.56, 2.80, 0.135, 0.155, "xXyYZ")
    box(m, frame, 0.512, 0.548, 2.73, 2.765, 0.155, 0.34, "xXyY")
    turned(m, frame, 0.53, 0.33, [(0.085, 2.665), (0.07, 2.70), (0.0, 2.775)], 4, cap=False)
    turned(m, "lamp_glow", 0.53, 0.33, [(0.050, 2.475), (0.075, 2.665)], 4, cap=False)
    turned(m, frame, 0.53, 0.33, [(0.0, 2.42), (0.062, 2.475), (0.062, 2.49)], 4, cap=False)
    for dx, dz in ((-1, 0), (1, 0), (0, -1), (0, 1)):
        m.segment_box(frame, (0.53 + dx * 0.052, 2.485, 0.33 + dz * 0.052), (0.53 + dx * 0.076, 2.665, 0.33 + dz * 0.076), 0.014, 0.014)


def bell_plate(m, d):
    """Name plate and bell pull beside the door."""
    mat = d["frame"]
    box(m, mat, 2.52, 2.70, 1.42, 1.66, 0.0, 0.025, "xXyYZ")
    box(m, d["joint"], 2.545, 2.675, 1.55, 1.63, 0.025, 0.033, "xXyYZ")
    turned(m, mat, 2.61, 0.045, [(0.0, 1.45), (0.032, 1.48), (0.0, 1.515)], 6, cap=False)


def keystone(m, mat, y0, y1, reach):
    prism(m, mat, [(1.42, y0), (1.58, y0), (1.63, y1), (1.37, y1)], 0.0, reach)


def scroll_brackets(m, mat, y0, y1, reach):
    profile = [(0.0, y0), (0.04, y0), (0.08, y0 + 0.3 * (y1 - y0)), (reach * 0.6, y0 + 0.65 * (y1 - y0)), (reach, y1), (0.0, y1)]
    for x in (0.54, 2.34):
        side_prism(m, mat, profile, x, x + 0.12, skip=(len(profile) - 1,))


def overdoor_low(m, d):
    """Upper storeys have a quarter metre under the cornice: a head mould and a keystone."""
    moulding(m, d["trim"], [(0.11, 2.98), (0.18, 3.02), (0.18, 3.055), (0.12, 3.075)], 0.46, 2.54)
    keystone(m, d["accent"], 2.86, 3.09, 0.20)


def pediment(m, d):
    trim = d["trim"]
    scroll_brackets(m, trim, 3.01, 3.20, 0.20)
    moulding(m, trim, [(0.20, 3.20), (0.26, 3.24), (0.26, 3.28)], 0.42, 2.58)
    inner, outer = arc(1.5, 1.90, 3.28, 0.24, 10), arc(1.5, 2.16, 3.28, 0.36, 10)
    band(m, trim, inner, outer, 0.0, 0.20)
    tympanum = inner
    for tri in triangulate(tympanum):
        face(m, trim, [(tympanum[i][0], tympanum[i][1], 0.06) for i in tri], FRONT)
    medal = [(1.5 + 0.12 * math.cos(k * math.pi / 4), 3.38 + 0.085 * math.sin(k * math.pi / 4)) for k in range(8)]
    prism(m, d["frame"], medal, 0.06, 0.13)


def gothic(m, d):
    trim = d["trim"]
    inner, outer = arc(1.5, 1.66, 3.01, 0.42, 12, True), arc(1.5, 1.98, 3.01, 0.57, 12, True)
    band(m, trim, inner, outer, 0.0, 0.17)
    band(m, d["frame"], arc(1.5, 1.54, 3.01, 0.36, 12, True), inner, 0.0, 0.115)
    for x in (0.47, 2.37):
        box(m, trim, x, x + 0.16, 2.93, 3.03, 0.0, 0.19, "xXyYZ")
    ring = arc(1.5, 0.30, 3.19, 0.15, 6), arc(1.5, 0.40, 3.19, 0.20, 6)
    band(m, d["frame"], *ring, 0.0, 0.07, ends=False)
    turned(m, d["frame"], 1.5, 0.10, [(0.04, 3.55), (0.075, 3.62), (0.03, 3.65), (0.0, 3.69)], 6, cap=False)


def voussoirs(m, d):
    """Segmental arch of single wedge stones, alternately dressed and brick, under a drip mould."""
    inner, outer = arc(1.5, 1.90, 3.04, 0.16, 11), arc(1.5, 2.24, 3.10, 0.30, 11)
    for k in range(11):
        stone = d["trim"] if k % 2 == 0 else ("brick_red" if d["wall"] == "brick_red" else d["wall"])
        reach = 0.085 if k % 2 == 0 else 0.055
        a, b = k, k + 1
        band(m, stone, [inner[a], inner[b]], [outer[a], outer[b]], 0.0, reach)
    band(m, d["trim"], outer, arc(1.5, 2.34, 3.12, 0.36, 11), 0.0, 0.13)
    keystone(m, d["accent"], 3.14, 3.50, 0.15)


def gablet(m, d):
    """Boarded porch gable on two braced brackets."""
    joint = d["joint"]
    scroll_brackets(m, joint, 2.90, 3.18, 0.30)
    box(m, joint, 0.46, 2.54, 3.18, 3.25, 0.0, 0.34, "xXyYZ")
    face(m, joint, ((0.58, 3.25, 0.05), (2.42, 3.25, 0.05), (1.5, 3.57, 0.05)), FRONT)
    for x in (1.02, 1.5, 1.98):
        box(m, joint, x - 0.025, x + 0.025, 3.25, 3.54 - abs(x - 1.5) * 0.34, 0.05, 0.08, "xXZ")
    for side in (-1, 1):
        outline = [(1.5 + side * 1.12, 3.23), (1.5, 3.62), (1.5, 3.69), (1.5 + side * 1.12, 3.30)]
        prism(m, joint, outline, 0.0, 0.38)


def lean_to(m, mat, x0, x1, y_wall, y_front, reach, thick):
    outline = [(0.0, y_wall - thick), (reach, y_front - thick), (reach, y_front), (0.0, y_wall)]
    side_prism(m, mat, outline, x0, x1, skip=(3,))


def pent(m, d):
    """Plank pent roof on wooden brackets."""
    joint = d["joint"]
    scroll_brackets(m, joint, 2.90, 3.24, 0.28)
    for k in range(9):
        x = 0.44 + k * 0.236
        lift = 0.018 if k % 2 == 0 else 0.0
        lean_to(m, joint, x, x + 0.225, 3.50 + lift, 3.28 + lift, 0.39, 0.045)
    box(m, joint, 0.42, 2.58, 3.47, 3.55, 0.0, 0.06, "xXyYZ")


def sheet(m, d):
    """Patched corrugated canopy hung on two stays."""
    iron = d["trim"]
    lean_to(m, iron, 0.44, 2.56, 3.36, 3.14, 0.39, 0.03)
    for k in range(10):
        x = 0.50 + k * 0.215
        lean_to(m, iron, x, x + 0.07, 3.385, 3.165, 0.39, 0.025)
    for x in (0.56, 2.42):
        m.segment_box(iron, (x, 3.52, 0.01), (x, 3.19, 0.34), 0.022, 0.022)
        box(m, iron, x - 0.04, x + 0.04, 3.47, 3.58, 0.0, 0.02, "xXyYZ")
    box(m, d["joint"], 1.02, 1.98, 2.96, 3.17, 0.10, 0.125, "xXyYZ")


OVERDOORS = {"pediment": pediment, "gothic": gothic, "voussoirs": voussoirs, "gablet": gablet, "pent": pent, "sheet": sheet}


def door_bay(style, height):
    d = dress(style, height)
    m = Mesh()
    pierced_wall(m, d, height, DOOR)
    threshold(m, d)
    if d["ground"]:
        for x0, x1 in ((0.22, DOOR[0] - 0.18), (DOOR[1] + 0.18, BAY - 0.22)):
            plinth(m, d["trim"], x0, x1)
        OVERDOORS[d["overdoor"]](m, d)
        architrave(m, d, 3.01)
    else:
        architrave(m, d, 2.98)
        overdoor_low(m, d)
    fanlight(m, d)
    lantern(m, d)
    bell_plate(m, d)
    kit._molded_cornice(m, d["trim"], d["accent"], height)
    kit._fluted_pilaster(m, d["trim"], 0.0, 0.22, 0.0, height - 0.30)
    kit._fluted_pilaster(m, d["trim"], BAY - 0.22, BAY, 0.0, height - 0.30)
    return m


def main():
    pieces = {}
    for style in sys.argv[1:] or STYLES:
        pieces[(style, "wall_shop_40")] = shop_bay(style)
        pieces[(style, "wall_door_40")] = door_bay(style, kit.GROUND)
        pieces[(style, "wall_door_34")] = door_bay(style, kit.UPPER)
    write_pieces(pieces)


if __name__ == "__main__":
    main()
