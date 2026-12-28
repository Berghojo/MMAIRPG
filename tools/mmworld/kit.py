"""Deeply modelled Gothic, Baroque and Steampunk architectural kit for Aetherhaven and Atoxic.

Frames (metres): a wall bay spans x 0..BAY, y 0..storey height, outer face on z = 0 facing +Z, inner face at
z = -WALL. Floors span x 0..BAY, z -BAY..0 with the walking surface at y = 0. Roofs span one bay along x, eaves at
z = 0 and z = -depth (y = 0), ridge at z = -depth/2. Furniture stands on y = 0 facing +Z.
"""

import math

import numpy as np

from .mesh import Mesh

BAY = 3.0
WALL = 0.42
GROUND = 4.0
UPPER = 3.4
HALL = 8.0
SLAB = 0.26
ROOF_DEPTHS = (6, 9, 12, 15, 18)
ROOF_PITCH = 0.78
STAIR_STRIP = 1.2
STAIR_RUN = 2.6
STAIR_RISER_MAX = 0.225
DOOR_LEAF_THICK = 0.06
DOOR_LEAF_HEIGHT = 2.35
DOOR_LEAF_FRONT = 0.17
GATE_LEAF_HEIGHT = 3.0
HALL_GATE_LEAF_HEIGHT = 3.6
THRESHOLD_HEIGHT = 0.035

STYLES = {
    "baroque": {"wall": "ashlar", "ground": "ashlar_dark", "trim": "ashlar", "roof": "slate", "inner": "wallpaper_green", "floor": "planks",
                "frame": "brass", "lit": 0.7, "arch": "baroque"},
    "civic": {"wall": "plaster_cream", "ground": "ashlar", "trim": "ashlar", "roof": "copper", "inner": "wallpaper_red", "floor": "planks",
              "frame": "brass", "lit": 0.75, "arch": "gothic"},
    "palace": {"wall": "ashlar", "ground": "ashlar", "trim": "ashlar", "roof": "slate", "inner": "wallpaper_green", "floor": "planks",
               "frame": "brass", "lit": 0.8, "arch": "baroque"},
    "residence": {"wall": "plaster_cream", "ground": "ashlar", "trim": "ashlar", "roof": "copper", "inner": "wallpaper_red", "floor": "planks",
                  "frame": "brass", "lit": 0.8, "arch": "baroque"},
    "minster": {"wall": "ashlar", "ground": "ashlar_dark", "trim": "ashlar", "roof": "slate", "inner": "wallpaper_green", "floor": "planks",
                "frame": "brass", "lit": 0.8, "arch": "gothic"},
    "brick": {"wall": "brick_red", "ground": "ashlar_dark", "trim": "ashlar", "roof": "slate", "inner": "plaster_cream", "floor": "planks",
              "frame": "timber", "lit": 0.6, "arch": "segmental"},
    "soot": {"wall": "brick_soot", "ground": "brick_soot", "trim": "iron", "roof": "slate", "inner": "plaster_grey", "floor": "planks_dark",
             "frame": "iron", "lit": 0.65, "arch": "segmental"},
    "harbor": {"wall": "plaster_ochre", "ground": "ashlar_dark", "trim": "timber", "roof": "roof_tile", "inner": "plaster_cream",
               "floor": "planks", "frame": "timber", "lit": 0.6, "arch": "segmental"},
    "slum": {"wall": "planks_dark", "ground": "brick_soot", "trim": "iron_rust", "roof": "iron_rust", "inner": "plaster_grey",
             "floor": "planks_dark", "frame": "iron_rust", "lit": 0.7, "arch": "flat"},
    "science": {"wall": "ashlar", "ground": "ashlar_dark", "trim": "brass", "roof": "copper", "inner": "plaster_cream", "floor": "planks",
                "frame": "brass", "lit": 0.8, "glass": "glass_teal", "arch": "gothic"},
    "rural": {"wall": "plaster_cream", "ground": "ashlar_dark", "trim": "timber", "roof": "roof_tile", "inner": "plaster_cream",
              "floor": "planks", "frame": "timber", "lit": 0.5, "arch": "flat"},
    "atoxic": {"wall": "iron", "ground": "brick_soot", "trim": "brass", "roof": "copper", "inner": "plaster_grey", "floor": "planks_dark",
               "frame": "brass", "lit": 0.85, "glass": "glass_teal", "arch": "gothic"},
}


TOWN_FRONT_STYLES = ("palace", "residence", "minster")
TOWN_FRONT_BAYS = (2, 7)
HAND_MODELLED_PIECES = ("front_", "side_", "crest_", "crown_", "parapetrun_")


HOUSE_KIT_ROOF_PIECES = ("chimney", "dormer")
HOUSE_KIT_WALLS = ("wall_shop_40", "wall_door_40", "wall_door_34")
HOUSE_KIT_WALL_STYLES = ("atoxic", "baroque", "brick", "civic", "harbor", "rural", "science", "slum", "soot")


def is_hand_modelled(style, name):
    """Pieces written by the scripts in tools/blender/houses/; write_kit() must never overwrite them."""
    if name in HOUSE_KIT_ROOF_PIECES:
        return style in STYLES
    if name in HOUSE_KIT_WALLS:
        return style in HOUSE_KIT_WALL_STYLES
    return style in TOWN_FRONT_STYLES and name.startswith(HAND_MODELLED_PIECES)


def _arch_molding(m, mat, x0, x1, y_spring, rise, z_front, z_back, thick, pointed=False, segs=8):
    cx = 0.5 * (x0 + x1)
    rx = 0.5 * (x1 - x0)
    pts = []
    for k in range(segs + 1):
        t = k / segs
        a = math.pi * (1.0 - t)
        px = cx + math.cos(a) * rx
        if pointed:
            u = abs(t - 0.5) * 2.0
            py = y_spring + rise * (1.0 - u * u)
        else:
            py = y_spring + math.sin(a) * rise
        pts.append((px, py))
    for k in range(segs):
        ax, ay = pts[k]
        bx, by = pts[k + 1]
        m.segment_box(mat, (ax, ay, z_front), (bx, by, z_front), thick, thick)
        if z_back is not None:
            m.quad(mat, (ax, ay, z_back), (bx, by, z_back), (bx, by, z_front), (ax, ay, z_front), facing=(0, -1, 0))


def _molded_cornice(m, trim, accent, height, x0=0.0, x1=BAY):
    m.box(trim, (x0, height - 0.30, 0.0), (x1, height - 0.18, 0.11), faces="xXyYzZ")
    m.box(trim, (x0, height - 0.18, 0.0), (x1, height - 0.06, 0.22), faces="xXyYzZ")
    m.box(accent, (x0, height - 0.06, 0.0), (x1, height, 0.28), faces="xXyYzZ")
    x = x0 + 0.16
    while x < x1 - 0.12:
        m.box(trim, (x - 0.05, height - 0.25, 0.08), (x + 0.05, height - 0.17, 0.16), faces="xXyYzZ")
        x += 0.32


def _fluted_pilaster(m, trim, x0, x1, y0, y1):
    cx = 0.5 * (x0 + x1)
    w = 0.5 * (x1 - x0)
    m.box(trim, (x0 - 0.02, y0, 0.0), (x1 + 0.02, y0 + 0.24, 0.15), faces="xXyYzZ")
    m.box(trim, (x0, y0 + 0.24, 0.0), (x1, y1 - 0.28, 0.11), faces="xXyYzZ")
    m.box(trim, (cx - w * 0.35, y0 + 0.28, 0.10), (cx + w * 0.35, y1 - 0.32, 0.14), faces="xXzZ")
    m.box(trim, (x0 - 0.03, y1 - 0.28, 0.0), (x1 + 0.03, y1 - 0.14, 0.16), faces="xXyYzZ")
    m.box(trim, (x0 - 0.05, y1 - 0.14, 0.0), (x1 + 0.05, y1, 0.21), faces="xXyYzZ")


def _wall_with_openings(m, height, openings, outer, inner, trim, frame, glass, arch_style="baroque", ground_plinth=False):
    xs = sorted({0.0, BAY} | {o[0] for o in openings} | {o[1] for o in openings})
    for k in range(len(xs) - 1):
        xa, xb = xs[k], xs[k + 1]
        cuts = [o for o in openings if o[0] <= xa + 1e-6 and o[1] >= xb - 1e-6]
        spans = [(0.0, height)]
        for o in cuts:
            nxt = []
            for ya, yb in spans:
                if o[3] <= ya or o[2] >= yb:
                    nxt.append((ya, yb))
                    continue
                if o[2] > ya:
                    nxt.append((ya, o[2]))
                if o[3] < yb:
                    nxt.append((o[3], yb))
            spans = nxt
        for ya, yb in spans:
            m.quad(outer, (xa, ya, 0), (xb, ya, 0), (xb, yb, 0), (xa, yb, 0), facing=(0, 0, 1))
            m.quad(inner, (xb, ya, -WALL), (xa, ya, -WALL), (xa, yb, -WALL), (xb, yb, -WALL), facing=(0, 0, -1))
            if ground_plinth and ya < 0.02 and yb >= 0.45:
                m.box(trim, (xa, 0.0, 0.0), (xb, 0.34, 0.09), faces="xXyYzZ")
                m.box(trim, (xa, 0.34, 0.0), (xb, 0.44, 0.06), faces="xXyYzZ")
    for x0, x1, y0, y1, kind in openings:
        m.quad(trim, (x0, y0, 0), (x0, y1, 0), (x0, y1, -WALL), (x0, y0, -WALL), facing=(1, 0, 0))
        m.quad(trim, (x1, y0, -WALL), (x1, y1, -WALL), (x1, y1, 0), (x1, y0, 0), facing=(-1, 0, 0))
        m.quad(trim, (x0, y1, 0), (x1, y1, 0), (x1, y1, -WALL), (x0, y1, -WALL), facing=(0, -1, 0))
        if y0 > 0.01:
            m.quad(trim, (x0, y0, -WALL), (x1, y0, -WALL), (x1, y0, 0), (x0, y0, 0), facing=(0, 1, 0))
        mid_x = 0.5 * (x0 + x1)
        if kind == "window":
            m.quad(glass, (x0, y0, -WALL * 0.55), (x1, y0, -WALL * 0.55), (x1, y1, -WALL * 0.55), (x0, y1, -WALL * 0.55), facing=(0, 0, 1))
            m.box(trim, (x0 - 0.16, y0 - 0.14, 0.0), (x1 + 0.16, y0, 0.18), faces="xXyYzZ")
            m.box(trim, (x0 - 0.10, y0 - 0.32, 0.0), (x0 + 0.06, y0 - 0.14, 0.13), faces="xXyYzZ")
            m.box(trim, (x1 - 0.06, y0 - 0.32, 0.0), (x1 + 0.10, y0 - 0.14, 0.13), faces="xXyYzZ")
            m.box(trim, (x0 - 0.12, y0, 0.0), (x0, y1, 0.10), faces="xXyYzZ")
            m.box(trim, (x1, y0, 0.0), (x1 + 0.12, y1, 0.10), faces="xXyYzZ")
            m.box(frame, (x0, y0, -WALL * 0.45), (x0 + 0.05, y1, -WALL * 0.25), faces="xXzZ")
            m.box(frame, (x1 - 0.05, y0, -WALL * 0.45), (x1, y1, -WALL * 0.25), faces="xXzZ")
            m.box(frame, (mid_x - 0.03, y0, -WALL * 0.45), (mid_x + 0.03, y1, -WALL * 0.25), faces="xXzZ")
            ym = y0 + (y1 - y0) * 0.56
            m.box(frame, (x0, ym - 0.03, -WALL * 0.45), (x1, ym + 0.03, -WALL * 0.25), faces="yYzZ")
            if arch_style == "gothic":
                _arch_molding(m, trim, x0 - 0.10, x1 + 0.10, y1 - 0.18, 0.48, 0.14, None, 0.12, pointed=True, segs=6)
                m.box(frame, (mid_x - 0.09, y1 + 0.24, 0.0), (mid_x + 0.09, y1 + 0.44, 0.19), faces="xXyYzZ")
            elif arch_style == "baroque":
                m.box(trim, (x0 - 0.20, y1, 0.0), (x1 + 0.20, y1 + 0.16, 0.19), faces="xXyYzZ")
                _arch_molding(m, trim, x0 - 0.16, x1 + 0.16, y1 + 0.14, 0.34, 0.16, None, 0.11, pointed=False, segs=6)
                m.box(frame, (mid_x - 0.12, y1 + 0.06, 0.0), (mid_x + 0.12, y1 + 0.36, 0.22), faces="xXyYzZ")
            else:
                m.box(trim, (x0 - 0.18, y1, 0.0), (x1 + 0.18, y1 + 0.20, 0.16), faces="xXyYzZ")
                m.box(trim, (mid_x - 0.12, y1 + 0.14, 0.0), (mid_x + 0.12, y1 + 0.32, 0.20), faces="xXyYzZ")
        elif kind in ("door", "gate", "arcade"):
            m.box(trim, (x0 - 0.16, 0.0, 0.0), (x0, y1 + 0.14, 0.14), faces="xXyYzZ")
            m.box(trim, (x1, 0.0, 0.0), (x1 + 0.16, y1 + 0.14, 0.14), faces="xXyYzZ")
            m.box(trim, (x0 - 0.20, y1, 0.0), (x1 + 0.20, y1 + 0.22, 0.20), faces="xXyYzZ")
            if arch_style in ("gothic", "baroque"):
                _arch_molding(m, trim, x0 - 0.12, x1 + 0.12, y1 + 0.10, 0.40, 0.16, None, 0.12, pointed=(arch_style == "gothic"), segs=6)
            m.box(frame, (mid_x - 0.14, y1 + 0.16, 0.0), (mid_x + 0.14, y1 + 0.42, 0.23), faces="xXyYzZ")
            if kind == "door":
                m.box(frame, (x0 - 0.22, y1 - 0.20, 0.06), (x0 - 0.12, y1 - 0.08, 0.40), faces="xXyYzZ")
                m.box("lamp_glow", (x0 - 0.23, y1 - 0.40, 0.26), (x0 - 0.11, y1 - 0.20, 0.40), faces="xXyYzZ")


def wall_bay(style, kind, height):
    s = STYLES[style]
    m = Mesh()
    is_ground = height >= GROUND - 0.1 and kind in ("door", "shop", "gate", "win_g", "blank_g", "arcade")
    outer = s["ground"] if is_ground else s["wall"]
    glass = s.get("glass", "glass_lit")
    arch_style = s.get("arch", "baroque")
    if kind in ("win", "win_g"):
        sill = 0.98 if height < GROUND - 0.1 else 1.22
        openings = [(0.88, 2.12, sill, sill + 1.78, "window")]
    elif kind == "door":
        openings = [(0.70, 2.30, 0.0, 2.85, "door")]
    elif kind == "shop":
        openings = [(0.30, 2.70, 0.62, 3.05, "window")]
    elif kind == "gate":
        openings = [(0.35, 2.65, 0.0, 3.45, "gate")]
    elif kind == "arcade":
        openings = [(0.40, 2.60, 0.0, 3.45, "arcade")]
    elif kind == "hall_win":
        openings = [(0.65, 2.35, 1.55, 6.70, "window")]
    elif kind == "hall_gate":
        openings = [(0.30, 2.70, 0.0, 4.40, "gate")]
    else:
        openings = []
    _wall_with_openings(m, height, openings, outer, s["inner"] if height < HALL else s["wall"], s["trim"], s["frame"], glass,
                        arch_style=arch_style, ground_plinth=is_ground)
    if kind.startswith("hall") and openings:
        x0, x1, y0, y1, _ = openings[0]
        if kind == "hall_win":
            for k in range(1, 4):
                yy = y0 + (y1 - y0) * k / 4
                m.box(s["frame"], (x0, yy - 0.04, -WALL * 0.5), (x1, yy + 0.04, -WALL * 0.34))
            m.box(s["frame"], ((x0 + x1) / 2 - 0.04, y0, -WALL * 0.5), ((x0 + x1) / 2 + 0.04, y1, -WALL * 0.34))
    for x0, x1, y0, y1, opening in openings:
        if opening in ("door", "gate"):
            _doorway(m, s, kind, x0, x1, y1)
    _molded_cornice(m, s["trim"], s["frame"] if style in ("civic", "science", "atoxic") else s["trim"], height)
    if kind not in ("shop", "gate", "hall_gate", "arcade"):
        _fluted_pilaster(m, s["trim"], 0.0, 0.22, 0.0, height - 0.30)
        _fluted_pilaster(m, s["trim"], BAY - 0.22, BAY, 0.0, height - 0.30)
    else:
        m.box(s["trim"], (0.0, 0.0, 0.0), (0.14, height - 0.30, 0.09), faces="xXyYzZ")
        m.box(s["trim"], (BAY - 0.14, 0.0, 0.0), (BAY, height - 0.30, 0.09), faces="xXyYzZ")
    return m


def _door_leaf_panel(m, s, x0, x1, y1, z0, z1, facing_x):
    leaf = "planks_dark"
    stile = s["frame"] if s["frame"] in ("timber", "iron", "iron_rust") else "timber"
    w = x1 - x0
    if facing_x:
        m.box(leaf, (z0, 0.04, x0), (z1, y1, x1), faces="xXyYzZ")
        for ya, yb in ((0.22, y1 * 0.46), (y1 * 0.54, y1 - 0.22)):
            m.box(stile, (z1, ya, x0 + w * 0.16), (z1 + 0.03, yb, x1 - w * 0.16), faces="XyYzZ")
            m.box(stile, (z0 - 0.03, ya, x0 + w * 0.16), (z0, yb, x1 - w * 0.16), faces="xyYzZ")
        return
    m.box(leaf, (x0, 0.04, z0), (x1, y1, z1), faces="xXyYzZ")
    for ya, yb in ((0.22, y1 * 0.46), (y1 * 0.54, y1 - 0.22)):
        m.box(stile, (x0 + w * 0.16, ya, z1), (x1 - w * 0.16, yb, z1 + 0.03), faces="xXyYZ")
    m.box("iron", (x0, y1 * 0.18, z1), (x1, y1 * 0.18 + 0.07, z1 + 0.02), faces="yYZ")
    m.box("iron", (x0, y1 * 0.82, z1), (x1, y1 * 0.82 + 0.07, z1 + 0.02), faces="yYZ")


def door_leaf_mesh(side):
    m = Mesh()
    x0, x1 = (0.0, 1.0) if side == "l" else (-1.0, 0.0)
    z0, z1 = -DOOR_LEAF_THICK * 0.5, DOOR_LEAF_THICK * 0.5
    m.box("planks_dark", (x0, 0.01, z0), (x1, 0.99, z1), faces="xXyYzZ")
    for ya, yb in ((0.09, 0.44), (0.52, 0.90)):
        px0, px1 = x0 + 0.14, x1 - 0.14
        m.box("timber", (px0, ya, z1), (px1, yb, z1 + 0.025), faces="xXyYZ")
        m.box("timber", (px0, ya, z0 - 0.025), (px1, yb, z0), faces="xXyYz")
    for yy in (0.16, 0.80):
        m.box("iron", (x0, yy, z1), (x1, yy + 0.032, z1 + 0.018), faces="xXyYZ")
        m.box("iron", (x0, yy, z0 - 0.018), (x1, yy + 0.032, z0), faces="xXyYz")
    hx = x1 - 0.11 if side == "l" else x0 + 0.11
    m.box("brass", (hx - 0.035, 0.44, z1), (hx + 0.035, 0.51, z1 + 0.055), faces="xXyYZ")
    m.box("brass", (hx - 0.035, 0.44, z0 - 0.055), (hx + 0.035, 0.51, z0), faces="xXyYz")
    return m


def _doorway(m, s, kind, x0, x1, y_open):
    m.box(s["trim"], (x0, 0.0, -WALL), (x1, THRESHOLD_HEIGHT, 0.20), faces="xXYzZ")
    if kind == "door":
        top = min(DOOR_LEAF_HEIGHT, y_open - 0.3)
        m.box(s["frame"], (x0, top, -WALL * 0.6), (x1, top + 0.10, -WALL * 0.3), faces="xXyYzZ")
        m.quad(s.get("glass", "glass_lit"), (x0, top + 0.10, -WALL * 0.45), (x1, top + 0.10, -WALL * 0.45), (x1, y_open, -WALL * 0.45),
               (x0, y_open, -WALL * 0.45), facing=(0, 0, 1))
        return
    top = GATE_LEAF_HEIGHT if kind == "gate" else HALL_GATE_LEAF_HEIGHT
    top = min(top, y_open - 0.2)
    m.box(s["frame"], (x0, top, -WALL * 0.6), (x1, top + 0.12, -WALL * 0.3), faces="xXyYzZ")


def wall_run(style, kind, height, count):
    m = Mesh()
    bay = wall_bay(style, kind, height)
    for i in range(count):
        m.merge(bay, _shift(i * BAY))
    return m


def _shift(x, y=0.0, z=0.0):
    out = np.eye(4)
    out[:3, 3] = (x, y, z)
    return out


def quoin(style, height):
    s = STYLES[style]
    m = Mesh()
    step = 0.52
    y = 0.0
    alt = 0
    while y < height - 0.05:
        y1 = min(height, y + step - 0.04)
        ext = 0.44 if alt % 2 == 0 else 0.34
        m.box(s["trim"], (-0.06, y, -0.06), (ext, y1, ext), faces="xXyYzZ")
        y += step
        alt += 1
    return m


def cornice(style):
    s = STYLES[style]
    m = Mesh()
    m.box(s["trim"], (0.0, -0.26, 0.0), (BAY, -0.06, 0.24), faces="xXyYzZ")
    m.box(s["trim"], (0.0, -0.06, 0.0), (BAY, 0.18, 0.42), faces="xXyYzZ")
    m.box(s["frame"] if style in ("civic", "science", "atoxic") else s["trim"], (0.0, 0.18, 0.0), (BAY, 0.36, 0.52), faces="xXyYzZ")
    for k in range(8):
        x = 0.18 + k * 0.36
        m.box(s["trim"], (x - 0.07, -0.18, 0.20), (x + 0.07, -0.04, 0.34), faces="xXyYzZ")
    return m


def floor_tile(style, ground=False):
    s = STYLES[style]
    m = Mesh()
    top = "flagstone" if ground and style in ("baroque", "civic", "science") else s["floor"]
    m.quad(top, (0, 0, 0), (BAY, 0, 0), (BAY, 0, -BAY), (0, 0, -BAY), facing=(0, 1, 0))
    if not ground:
        ceil_mat = s["inner"] if s["inner"].startswith("plaster") else "plaster_cream"
        m.quad(ceil_mat, (0, -SLAB, -BAY), (BAY, -SLAB, -BAY), (BAY, -SLAB, 0), (0, -SLAB, 0), facing=(0, -1, 0))
        beam_mat = "iron" if style in ("soot", "atoxic") else "timber"
        m.box(beam_mat, (0.0, -SLAB - 0.14, -1.62), (BAY, -SLAB, -1.38), faces="xXyZz")
    return m


def stair_well_bays(bw, bd):
    return {(0, bd - 2), (0, bd - 1)}


def floor_plate(style, bw, bd, ground, well):
    m = Mesh()
    tile = floor_tile(style, ground)
    strip = floor_strip(style)
    holes = stair_well_bays(bw, bd) if well else set()
    for i in range(bw):
        for j in range(bd):
            if (i, j) in holes:
                if j == bd - 2:
                    m.merge(strip, _shift(i * BAY, 0.0, -j * BAY))
                continue
            m.merge(tile, _shift(i * BAY, 0.0, -j * BAY))
    return m


def roof_plate(style, bw, bd, well):
    m = Mesh()
    tile = roof_flat(style)
    holes = stair_well_bays(bw, bd) if well else set()
    for i in range(bw):
        for j in range(bd):
            if (i, j) not in holes:
                m.merge(tile, _shift(i * BAY, 0.0, -j * BAY))
    if well:
        m.merge(floor_strip(style), _shift(0.0, 0.0, -(bd - 2) * BAY))
        m.merge(roof_hatch(style), _shift(0.0, 0.0, -(bd - 2) * BAY))
    return m


def roof_hatch(style):
    s = STYLES[style]
    m = Mesh()
    curb = s["trim"]
    z_back = -2 * BAY + 0.05
    m.box(curb, (BAY - 0.12, 0.0, z_back), (BAY + 0.02, 0.16, -STAIR_STRIP), faces="xXYzZ")
    m.box(curb, (0.30, 0.0, z_back - 0.02), (BAY, 0.16, z_back + 0.12), faces="xXYzZ")
    m.box("planks_dark", (0.45, 0.16, z_back - 0.01), (BAY - 0.3, 1.55, z_back + 0.05), faces="xXyYzZ")
    for x in (0.65, BAY - 0.5):
        m.box("iron", (x - 0.03, 0.2, z_back + 0.05), (x + 0.03, 1.5, z_back + 0.08), faces="xXZ")
    m.box("lamp_glow", (BAY - 0.35, 1.2, z_back + 0.05), (BAY - 0.15, 1.45, z_back + 0.25), faces="xXyYZ")
    return m


def parapet_run(style, count):
    m = Mesh()
    one = parapet(style)
    for i in range(count):
        m.merge(one, _shift(i * BAY))
    return m


def roof_run(style, depth, count):
    m = Mesh()
    one = roof_gable(style, depth)
    for i in range(count):
        m.merge(one, _shift(i * BAY))
    return m


def cornice_run(style, count):
    m = Mesh()
    one = cornice(style)
    for i in range(count):
        m.merge(one, _shift(i * BAY))
    return m


MANSARD_BREAK = 2.5
MANSARD_INSET = 1.0
MANSARD_TOP = 0.7


def roof_mansard(style, depth):
    s = STYLES[style]
    m = Mesh()
    over = 0.35
    zr = -depth / 2
    for z_eave, sign in ((0.0, 1), (-depth, -1)):
        ze = z_eave + sign * over
        zb = z_eave - sign * MANSARD_INSET
        m.quad(s["roof"], (0, -0.25, ze), (BAY, -0.25, ze), (BAY, MANSARD_BREAK, zb), (0, MANSARD_BREAK, zb), facing=(0, 0.4, sign))
        m.quad(s["roof"], (0, MANSARD_BREAK, zb), (BAY, MANSARD_BREAK, zb), (BAY, MANSARD_BREAK + MANSARD_TOP, zr), (0, MANSARD_BREAK + MANSARD_TOP, zr),
               facing=(0, 1, sign * 0.3))
        m.box(s["trim"], (0.0, MANSARD_BREAK - 0.08, min(zb, zb + sign * 0.18)), (BAY, MANSARD_BREAK + 0.08, max(zb, zb + sign * 0.18)),
              faces="xXyYzZ")
        m.quad(s["trim"], (0, -0.42, ze), (BAY, -0.42, ze), (BAY, -0.25, ze), (0, -0.25, ze), facing=(0, 0, sign))
        zw = z_eave - sign * (MANSARD_INSET * 0.45)
        m.box(s["wall"], (0.85, 0.55, min(zw, zw + sign * 0.5)), (2.15, 1.95, max(zw, zw + sign * 0.5)), faces="xXYzZ")
        m.quad(s.get("glass", "glass_lit"), (0.98 if sign > 0 else 2.02, 0.68, zw + sign * 0.51), (2.02 if sign > 0 else 0.98, 0.68, zw + sign * 0.51),
               (2.02 if sign > 0 else 0.98, 1.80, zw + sign * 0.51), (0.98 if sign > 0 else 2.02, 1.80, zw + sign * 0.51), facing=(0, 0, sign))
        m.quad(s["roof"], (0.75, 1.95, zw + sign * 0.62), (2.25, 1.95, zw + sign * 0.62), (2.25, 2.25, zw - sign * 0.1),
               (0.75, 2.25, zw - sign * 0.1), facing=(0, 1, sign))
    m.quad(s["inner"] if s["inner"].startswith("plaster") else "plaster_cream", (0, -0.02, -depth), (BAY, -0.02, -depth), (BAY, -0.02, 0),
           (0, -0.02, 0), facing=(0, -1, 0))
    return m


def mansard_end(style, depth):
    s = STYLES[style]
    m = Mesh()
    pts = [(0, 0, 0), (0, MANSARD_BREAK, -MANSARD_INSET), (0, MANSARD_BREAK + MANSARD_TOP, -depth / 2), (0, MANSARD_BREAK, -depth + MANSARD_INSET),
           (0, 0, -depth)]
    m.poly(s["wall"], pts, facing=(-1, 0, 0))
    m.poly(s["inner"], [(WALL, y, z) for _, y, z in pts[::-1]], facing=(1, 0, 0))
    return m


ROOF_PROPS = ("tank", "vents", "garden", "laundry", "skylight", "shed", "pigeons")
SOLID_ROOF_PROPS = ("tank", "shed", "skylight")


def roof_prop(kind):
    m = Mesh()
    cx, cz = BAY / 2, -BAY / 2
    if kind == "tank":
        for dx in (-0.8, 0.8):
            for dz in (-0.8, 0.8):
                m.box("iron", (cx + dx - 0.07, 0.0, cz + dz - 0.07), (cx + dx + 0.07, 1.6, cz + dz + 0.07), faces="xXzZ")
        m.box("iron", (cx - 1.0, 1.5, cz - 1.0), (cx + 1.0, 1.62, cz + 1.0))
        m.cylinder("planks_dark", (cx, 1.62, cz), 1.05, 1.9, 12)
        for y in (1.9, 2.6, 3.3):
            m.cylinder("iron", (cx, y, cz), 1.08, 0.07, 12, caps=False)
        m.cone("copper", (cx, 3.52, cz), 1.18, 0.75, 12)
    elif kind == "vents":
        for k, (dx, dz, h, r) in enumerate(((-0.7, -0.5, 1.6, 0.16), (0.2, 0.6, 2.1, 0.22), (0.8, -0.7, 1.2, 0.13), (-0.3, 0.2, 0.9, 0.3))):
            m.cylinder("iron", (cx + dx, 0.0, cz + dz), r, h, 8)
            m.cone("brass" if k % 2 else "iron", (cx + dx, h, cz + dz), r * 1.6, r * 1.2, 8)
        m.segment_box("iron", (cx - 0.7, 1.2, cz - 0.5), (cx + 0.2, 1.2, cz + 0.6), 0.09, 0.09)
    elif kind == "garden":
        for dz in (-0.9, 0.9):
            m.box("timber", (cx - 1.2, 0.0, cz + dz - 0.35), (cx + 1.2, 0.5, cz + dz + 0.35))
            m.box("dirt", (cx - 1.12, 0.46, cz + dz - 0.28), (cx + 1.12, 0.52, cz + dz + 0.28), faces="Y")
            for dx in (-0.7, 0.0, 0.7):
                m.dome("foliage_blossom" if dx == 0.0 else "foliage_lush", (cx + dx, 0.5, cz + dz), 0.38, 0.42, 8, 3)
        m.box("planks", (cx - 0.8, 0.42, cz - 0.15), (cx + 0.8, 0.47, cz + 0.15))
        for dx in (-0.7, 0.7):
            m.box("iron", (cx + dx - 0.04, 0.0, cz - 0.12), (cx + dx + 0.04, 0.42, cz + 0.12))
    elif kind == "laundry":
        for dx in (-1.25, 1.25):
            m.box("timber", (cx + dx - 0.05, 0.0, cz - 0.05), (cx + dx + 0.05, 2.1, cz + 0.05), faces="xXYzZ")
            m.segment_box("timber", (cx + dx, 2.0, cz - 0.6), (cx + dx, 2.0, cz + 0.6), 0.05, 0.05)
        for dz in (-0.55, 0.55):
            m.segment_box("iron", (cx - 1.25, 2.0, cz + dz), (cx + 1.25, 1.92, cz + dz), 0.02, 0.02)
            for k, (x0, x1) in enumerate(((-1.05, -0.45), (-0.3, 0.25), (0.4, 1.0))):
                mat = ("fabric_red", "plaster_cream", "fabric_blue", "fabric_green")[(k + (dz > 0)) % 4]
                y_bot = 1.2 + 0.1 * k
                m.quad(mat, (cx + x0, 1.95, cz + dz + 0.01), (cx + x1, 1.95, cz + dz + 0.01),
                       (cx + x1, y_bot, cz + dz + 0.01), (cx + x0, y_bot, cz + dz + 0.01), facing=(0, 0, 1))
                m.quad(mat, (cx + x1, 1.95, cz + dz - 0.01), (cx + x0, 1.95, cz + dz - 0.01),
                       (cx + x0, y_bot, cz + dz - 0.01), (cx + x1, y_bot, cz + dz - 0.01), facing=(0, 0, -1))
    elif kind == "skylight":
        m.box("ashlar_dark", (cx - 1.1, 0.0, cz - 0.9), (cx + 1.1, 0.35, cz + 0.9), faces="xXzZ")
        m.box("brass", (cx - 1.15, 0.35, cz - 0.95), (cx + 1.15, 0.42, cz + 0.95))
        m.quad("glass_lit", (cx - 1.1, 0.42, cz + 0.9), (cx + 1.1, 0.42, cz + 0.9), (cx + 1.1, 1.0, cz), (cx - 1.1, 1.0, cz), facing=(0, 1, 1))
        m.quad("glass_lit", (cx + 1.1, 0.42, cz - 0.9), (cx - 1.1, 0.42, cz - 0.9), (cx - 1.1, 1.0, cz), (cx + 1.1, 1.0, cz), facing=(0, 1, -1))
        m.poly("brass", [(cx - 1.1, 0.42, cz + 0.9), (cx - 1.1, 1.0, cz), (cx - 1.1, 0.42, cz - 0.9)], facing=(-1, 0, 0))
        m.poly("brass", [(cx + 1.1, 0.42, cz - 0.9), (cx + 1.1, 1.0, cz), (cx + 1.1, 0.42, cz + 0.9)], facing=(1, 0, 0))
    elif kind == "shed":
        m.box("planks_dark", (cx - 1.1, 0.0, cz - 0.9), (cx + 1.1, 2.1, cz + 0.9), faces="xXzZ")
        m.quad("iron_rust", (cx - 1.3, 2.35, cz + 1.1), (cx + 1.3, 2.35, cz + 1.1), (cx + 1.3, 2.05, cz - 1.1), (cx - 1.3, 2.05, cz - 1.1),
               facing=(0, 1, 0.15))
        m.box("timber", (cx - 0.4, 0.0, cz + 0.9), (cx + 0.4, 1.8, cz + 0.95), faces="Z")
    elif kind == "pigeons":
        m.box("timber", (cx - 0.9, 0.0, cz - 0.6), (cx + 0.9, 1.2, cz + 0.6), faces="xXzZ")
        m.quad("roof_tile", (cx - 1.0, 1.55, cz), (cx + 1.0, 1.55, cz), (cx + 1.0, 1.15, cz + 0.75), (cx - 1.0, 1.15, cz + 0.75), facing=(0, 1, 1))
        m.quad("roof_tile", (cx + 1.0, 1.55, cz), (cx - 1.0, 1.55, cz), (cx - 1.0, 1.15, cz - 0.75), (cx + 1.0, 1.15, cz - 0.75), facing=(0, 1, -1))
        for dx in (-0.5, 0.0, 0.5):
            m.box("ashlar_dark", (cx + dx - 0.12, 0.6, cz + 0.6), (cx + dx + 0.12, 0.85, cz + 0.62), faces="Z")
    else:
        raise KeyError(kind)
    return m


def stair_flights(rise):
    vis, col = Mesh(), Mesh()
    half = rise / 2.0
    steps = max(4, int(math.ceil(half / STAIR_RISER_MAX - 1e-6)))
    step_h = half / steps
    run = STAIR_RUN
    tread = run / steps
    landing_z0 = -STAIR_STRIP - run
    lanes = ((0.18, 1.44, -STAIR_STRIP, +1), (1.56, 2.82, landing_z0, -1))
    for lane, (x0, x1, z_start, direction) in enumerate(lanes):
        y_base = 0.0 if lane == 0 else half
        for k in range(steps):
            za = z_start - direction * k * tread if direction > 0 else z_start + k * tread
            zb = za - tread if direction > 0 else za + tread
            y1 = y_base + (k + 1) * step_h
            lo, hi = min(za, zb), max(za, zb)
            vis.box("planks", (x0, y1 - step_h, lo), (x1, y1, hi), faces="YxXzZ")
        z_end = z_start - run if direction > 0 else z_start + run
        _ramp(col, x0, x1, (z_start + (0.18 if direction > 0 else -0.18), y_base), (z_end - (0.18 if direction > 0 else -0.18), y_base + half))
        rail_x = x0 - 0.06 if lane == 0 else x1 + 0.06
        vis.segment_box("brass", (rail_x, y_base + 0.92, z_start), (rail_x, y_base + half + 0.92, z_end), 0.07, 0.07)
        vis.box("timber", (rail_x - 0.05, y_base, z_start - 0.05), (rail_x + 0.05, y_base + 1.0, z_start + 0.05))
        vis.box("timber", (rail_x - 0.05, y_base + half, z_end - 0.05), (rail_x + 0.05, y_base + half + 1.0, z_end + 0.05))
    vis.box("planks", (0.18, half - 0.22, landing_z0 - 1.38), (2.82, half, landing_z0), faces="YyxXzZ")
    col.box("planks", (0.18, half - 0.22, landing_z0 - 1.38), (2.82, half, landing_z0), faces="Y")
    return vis, col


def _ramp(m, x0, x1, lo, hi):
    (za, ya), (zb, yb) = lo, hi
    m.quad("planks", (x0, ya, za), (x1, ya, za), (x1, yb, zb), (x0, yb, zb), facing=(0, 1, 0))


def stairwell_rail(style):
    m = Mesh()
    for (a, b) in (((BAY, -STAIR_STRIP), (BAY, -2 * BAY + 0.05)), ((0.0, -2 * BAY + 0.05), (BAY, -2 * BAY + 0.05))):
        m.segment_box("brass", (a[0], 0.95, a[1]), (b[0], 0.95, b[1]), 0.08, 0.08)
        steps = int(math.hypot(b[0] - a[0], b[1] - a[1]) / 0.45)
        for k in range(steps + 1):
            t = k / max(steps, 1)
            x, z = a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t
            m.box("iron", (x - 0.025, 0, z - 0.025), (x + 0.025, 0.95, z + 0.025), faces="xXzZ")
    return m


def stairwell_guard():
    m = Mesh()
    m.box("iron", (BAY - 0.05, 0, -2 * BAY + 0.05), (BAY + 0.05, 1.0, -STAIR_STRIP), faces="xXzZ")
    m.box("iron", (0.0, 0, -2 * BAY), (BAY, 1.0, -2 * BAY + 0.1), faces="xXzZ")
    return m


def floor_strip(style):
    s = STYLES[style]
    m = Mesh()
    m.quad(s["floor"], (0, 0, 0), (BAY, 0, 0), (BAY, 0, -STAIR_STRIP), (0, 0, -STAIR_STRIP), facing=(0, 1, 0))
    m.quad("plaster_cream", (0, -SLAB, -STAIR_STRIP), (BAY, -SLAB, -STAIR_STRIP), (BAY, -SLAB, 0), (0, -SLAB, 0), facing=(0, -1, 0))
    return m


def roof_gable(style, depth):
    s = STYLES[style]
    m = Mesh()
    rise = depth / 2 * ROOF_PITCH
    over = 0.55
    zr = -depth / 2
    for z_eave, sign in ((0.0, 1), (-depth, -1)):
        ze = z_eave + sign * over
        ye = -over * ROOF_PITCH
        m.quad(s["roof"], (0, ye, ze), (BAY, ye, ze), (BAY, rise, zr), (0, rise, zr), facing=(0, 1, sign))
        m.quad(s["roof"], (BAY, ye - 0.14, ze), (0, ye - 0.14, ze), (0, rise - 0.14, zr), (BAY, rise - 0.14, zr), facing=(0, -1, -sign))
        m.quad(s["trim"], (0, ye - 0.14, ze), (BAY, ye - 0.14, ze), (BAY, ye, ze), (0, ye, ze), facing=(0, 0, sign))
    ridge_mat = "brass" if style in ("civic", "baroque", "science", "atoxic") else s["trim"]
    m.box(ridge_mat, (0.0, rise - 0.06, zr - 0.14), (BAY, rise + 0.18, zr + 0.14), faces="xXyYzZ")
    if style in ("civic", "baroque", "science", "atoxic"):
        for x in (0.45, 1.5, 2.55):
            m.cylinder("brass", (x, rise + 0.16, zr), 0.04, 0.36, 6, top_radius=0.015)
    return m


def gable_end(style, depth):
    s = STYLES[style]
    m = Mesh()
    rise = depth / 2 * ROOF_PITCH
    m.poly(s["wall"], [(0, 0, 0), (0, 0, -depth), (0, rise, -depth / 2)], facing=(-1, 0, 0))
    m.poly(s["inner"], [(WALL, 0, 0), (WALL, rise - 0.3, -depth / 2), (WALL, 0, -depth)], facing=(1, 0, 0))
    m.segment_box(s["trim"], (-0.06, 0.0, 0.15), (-0.06, rise + 0.12, -depth / 2), 0.22, 0.22)
    m.segment_box(s["trim"], (-0.06, 0.0, -depth - 0.15), (-0.06, rise + 0.12, -depth / 2), 0.22, 0.22)
    return m


def roof_flat(style):
    s = STYLES[style]
    m = Mesh()
    m.quad("ashlar_dark" if s["roof"] != "iron_rust" else "iron_rust", (0, 0.05, 0), (BAY, 0.05, 0), (BAY, 0.05, -BAY), (0, 0.05, -BAY),
           facing=(0, 1, 0))
    m.quad(s["inner"] if s["inner"].startswith("plaster") else "plaster_cream", (0, -SLAB, -BAY), (BAY, -SLAB, -BAY), (BAY, -SLAB, 0),
           (0, -SLAB, 0), facing=(0, -1, 0))
    return m


def parapet(style):
    s = STYLES[style]
    m = Mesh()
    m.box(s["wall"], (0.0, 0.0, -WALL), (BAY, 0.42, 0.0), faces="xXyYzZ")
    for k in range(6):
        x = 0.25 + k * 0.50
        m.box(s["trim"], (x - 0.09, 0.42, -WALL * 0.72), (x + 0.09, 0.96, -WALL * 0.28), faces="xXyYzZ")
    m.box(s["trim"], (0.0, 0.42, -WALL), (0.28, 1.04, 0.02), faces="xXyYzZ")
    m.box(s["trim"], (BAY - 0.28, 0.42, -WALL), (BAY, 1.04, 0.02), faces="xXyYzZ")
    m.box(s["trim"], (-0.04, 0.96, -WALL - 0.08), (BAY + 0.04, 1.14, 0.08), faces="xXyYzZ")
    return m


def chimney(style):
    s = STYLES[style]
    m = Mesh()
    mat = s["wall"] if s["wall"].startswith("brick") else "brick_red"
    m.box(mat, (-0.50, 0.0, -0.38), (0.50, 2.7, 0.38), faces="xXYzZ")
    m.box(s["trim"], (-0.60, 2.55, -0.48), (0.60, 2.85, 0.48), faces="xXyYzZ")
    for dx in (-0.24, 0.24):
        m.cylinder("iron", (dx, 2.85, 0), 0.12, 0.58, 8, top_radius=0.09)
        m.cylinder("brass", (dx, 3.36, 0), 0.13, 0.08, 8)
    return m


def crown_spire(style):
    s = STYLES[style]
    m = Mesh()
    wall, trim, roof = s["wall"], s["trim"], s["roof"]
    glow = "reactor" if style in ("science", "atoxic") else "lamp_glow"
    m.box(wall, (-2.35, -0.8, -2.35), (2.35, 10.2, 2.35), faces="xXYzZ")
    m.box(trim, (-2.65, 9.8, -2.65), (2.65, 10.5, 2.65))
    m.box("brass", (-2.75, 10.5, -2.75), (2.75, 10.75, 2.75))
    for sx in (-1, 1):
        for sz in (-1, 1):
            m.box(trim, (sx * 2.3 - 0.42, -0.6, sz * 2.3 - 0.42), (sx * 2.3 + 0.42, 12.2, sz * 2.3 + 0.42))
            m.cone(roof, (sx * 2.3, 12.2, sz * 2.3), 0.56, 3.4, 6)
            m.cylinder("brass", (sx * 2.3, 15.5, sz * 2.3), 0.07, 1.2, 6, top_radius=0.02)
            m.segment_box(trim, (sx * 2.5, 4.5, sz * 2.5), (sx * 1.6, 11.4, sz * 1.6), 0.34, 0.44)
    for d in (-2.38, 2.38):
        m.box(glow, (-0.62, 3.8, d - 0.05), (0.62, 8.2, d + 0.05))
        m.box(glow, (d - 0.05, 3.8, -0.62), (d + 0.05, 8.2, 0.62))
        for yy in (3.7, 6.0, 8.2):
            m.box("brass", (-0.75, yy - 0.09, d - 0.08), (0.75, yy + 0.09, d + 0.08))
            m.box("brass", (d - 0.08, yy - 0.09, -0.75), (d + 0.08, yy + 0.09, 0.75))
    m.cylinder(wall, (0, 10.7, 0), 2.05, 4.8, 8, top_radius=1.85)
    for k in range(8):
        a = k * math.pi / 4.0
        m.cylinder(trim, (math.cos(a) * 2.0, 10.7, math.sin(a) * 2.0), 0.22, 4.8, 6)
    m.cylinder("brass", (0, 15.4, 0), 2.15, 0.45, 8)
    m.cone(roof, (0, 15.8, 0), 2.05, 14.5, 8)
    for k in range(8):
        a = k * math.pi / 4.0
        m.segment_box("brass", (math.cos(a) * 2.06, 15.8, math.sin(a) * 2.06), (0.0, 30.2, 0.0), 0.12, 0.12)
    m.cylinder("brass", (0, 30.0, 0), 0.14, 3.8, 6, top_radius=0.02)
    return m


def crown_dome(style):
    s = STYLES[style]
    m = Mesh()
    wall, trim = s["wall"], s["trim"]
    dome_mat = "copper" if style in ("civic", "science", "baroque", "atoxic") else s["roof"]
    glow = "reactor" if style in ("science", "atoxic") else "lamp_glow"
    m.cylinder(wall, (0, -0.6, 0), 3.45, 5.4, 16)
    m.cylinder(trim, (0, 4.5, 0), 3.78, 0.55, 16)
    m.cylinder("brass", (0, 5.0, 0), 3.84, 0.22, 16)
    m.cylinder(glow, (0, 1.3, 0), 3.49, 2.4, 16)
    for k in range(12):
        a = k * math.pi / 6.0
        cx, cz = math.cos(a) * 3.55, math.sin(a) * 3.55
        m.cylinder(trim, (cx, 0.4, cz), 0.26, 4.3, 8)
        m.box("brass", (cx - 0.30, 4.4, cz - 0.30), (cx + 0.30, 4.7, cz + 0.30))
        rib_pts = []
        for j in range(7):
            th = j / 6.0 * (math.pi * 0.47)
            rr = 3.62 * math.cos(th)
            yy = 5.1 + 5.1 * math.sin(th)
            rib_pts.append((math.cos(a) * rr, yy, math.sin(a) * rr))
        for j in range(6):
            m.segment_box("brass", rib_pts[j], rib_pts[j + 1], 0.15, 0.15)
    m.dome(dome_mat, (0, 5.1, 0), 3.55, 5.05, 16, 6)
    m.cylinder("brass", (0, 10.0, 0), 1.12, 2.8, 10)
    m.cylinder(glow, (0, 10.4, 0), 1.15, 1.7, 10)
    for k in range(6):
        a = k * math.pi / 3.0
        m.cylinder("brass", (math.cos(a) * 1.18, 10.2, math.sin(a) * 1.18), 0.10, 2.4, 6)
    m.dome("brass", (0, 12.7, 0), 1.18, 1.4, 10, 4)
    m.cylinder("brass", (0, 14.0, 0), 0.10, 3.2, 6, top_radius=0.02)
    return m


def crown_turret(style):
    s = STYLES[style]
    m = Mesh()
    wall, trim, roof = s["wall"], s["trim"], s["roof"]
    glow = "reactor" if style in ("science", "atoxic") else "lamp_glow"
    m.box(wall, (-1.75, -0.6, -1.75), (1.75, 7.6, 1.75), faces="xXYzZ")
    m.box(trim, (-2.05, 7.25, -2.05), (2.05, 7.85, 2.05))
    for sx in (-1, 1):
        for sz in (-1, 1):
            m.box(trim, (sx * 1.78 - 0.25, -0.4, sz * 1.78 - 0.25), (sx * 1.78 + 0.25, 8.2, sz * 1.78 + 0.25))
            m.cone("brass", (sx * 1.78, 8.2, sz * 1.78), 0.30, 1.1, 6)
    for d in (-1.78, 1.78):
        m.box(glow, (-0.54, 3.4, d - 0.05), (0.54, 6.2, d + 0.05))
        m.box(glow, (d - 0.05, 3.4, -0.54), (d + 0.05, 6.2, 0.54))
    m.cone(roof, (0, 7.85, 0), 2.65, 7.0, 8)
    m.cylinder("brass", (0, 14.7, 0), 0.10, 2.6, 6, top_radius=0.02)
    return m


def crown_cupola(style):
    s = STYLES[style]
    m = Mesh()
    wall, trim = s["wall"], s["trim"]
    dome_mat = "copper" if style in ("civic", "science", "baroque", "atoxic") else s["roof"]
    glow = "reactor" if style in ("science", "atoxic") else "lamp_glow"
    m.cylinder(wall, (0, -0.5, 0), 1.38, 3.5, 10)
    m.cylinder(glow, (0, 0.8, 0), 1.40, 1.6, 10)
    for k in range(8):
        a = k * math.pi / 4.0
        m.cylinder(trim, (math.cos(a) * 1.44, 0.0, math.sin(a) * 1.44), 0.13, 3.2, 6)
    m.cylinder("brass", (0, 2.9, 0), 1.56, 0.32, 10)
    m.dome(dome_mat, (0, 3.2, 0), 1.48, 2.7, 12, 4)
    m.cylinder("brass", (0, 5.8, 0), 0.08, 2.2, 6, top_radius=0.02)
    return m


def crown_stack(style):
    s = STYLES[style]
    m = Mesh()
    shaft = "brick_soot" if style in ("soot", "slum", "atoxic") else "brick_red"
    m.box(shaft, (-1.25, -0.6, -1.25), (1.25, 3.8, 1.25), faces="xXYzZ")
    m.box("iron", (-1.40, 3.55, -1.40), (1.40, 4.0, 1.40))
    m.cylinder(shaft, (0, 3.9, 0), 1.02, 16.5, 12, top_radius=0.62)
    for y in (7.5, 11.5, 15.5, 19.2):
        r = 1.02 + (0.62 - 1.02) * ((y - 3.9) / 16.5)
        m.cylinder("iron", (0, y, 0), r + 0.08, 0.24, 12)
    m.cylinder("iron", (0, 19.8, 0), 0.78, 1.1, 12, top_radius=0.86)
    return m


def dormer(style):
    s = STYLES[style]
    m = Mesh()
    wall, inner = s["wall"], s["inner"]
    m.box(wall, (0.68, 0, -1.45), (2.32, 1.65, 0.12), faces="xX")
    m.quad(wall, (0.68, 0.0, 0.12), (0.98, 0.0, 0.12), (0.98, 1.65, 0.12), (0.68, 1.65, 0.12), facing=(0, 0, 1))
    m.quad(wall, (2.02, 0.0, 0.12), (2.32, 0.0, 0.12), (2.32, 1.65, 0.12), (2.02, 1.65, 0.12), facing=(0, 0, 1))
    m.quad(wall, (0.98, 0.0, 0.12), (2.02, 0.0, 0.12), (2.02, 0.25, 0.12), (0.98, 0.25, 0.12), facing=(0, 0, 1))
    m.quad(wall, (0.98, 1.38, 0.12), (2.02, 1.38, 0.12), (2.02, 1.65, 0.12), (0.98, 1.65, 0.12), facing=(0, 0, 1))
    m.quad(inner, (0.98, 0.25, -1.40), (2.02, 0.25, -1.40), (2.02, 1.38, -1.40), (0.98, 1.38, -1.40), facing=(0, 0, 1))
    m.quad(inner, (0.98, 0.25, 0.12), (0.98, 1.38, 0.12), (0.98, 1.38, -1.40), (0.98, 0.25, -1.40), facing=(1, 0, 0))
    m.quad(inner, (2.02, 0.25, -1.40), (2.02, 1.38, -1.40), (2.02, 1.38, 0.12), (2.02, 0.25, 0.12), facing=(-1, 0, 0))
    m.quad(s["floor"], (0.98, 0.25, -1.40), (2.02, 0.25, -1.40), (2.02, 0.25, 0.12), (0.98, 0.25, 0.12), facing=(0, 1, 0))
    m.quad(inner, (0.98, 1.38, 0.12), (2.02, 1.38, 0.12), (2.02, 1.38, -1.40), (0.98, 1.38, -1.40), facing=(0, -1, 0))
    m.quad(s.get("glass", "glass_lit"), (0.98, 0.25, 0.06), (2.02, 0.25, 0.06), (2.02, 1.38, 0.06), (0.98, 1.38, 0.06), facing=(0, 0, 1))
    m.box(s["trim"], (0.60, 0.0, 0.10), (0.76, 1.65, 0.20), faces="xXyYzZ")
    m.box(s["trim"], (2.24, 0.0, 0.10), (2.40, 1.65, 0.20), faces="xXyYzZ")
    m.quad(s["roof"], (0.48, 1.54, 0.38), (1.50, 2.30, 0.38), (1.50, 2.30, -1.45), (0.48, 1.54, -1.45), facing=(-1, 1, 0))
    m.quad(s["roof"], (1.50, 2.30, 0.38), (2.52, 1.54, 0.38), (2.52, 1.54, -1.45), (1.50, 2.30, -1.45), facing=(1, 1, 0))
    m.poly(wall, [(0.68, 1.65, 0.12), (2.32, 1.65, 0.12), (1.50, 2.24, 0.12)], facing=(0, 0, 1))
    m.cylinder("brass", (1.50, 2.28, 0.32), 0.04, 0.55, 6, top_radius=0.015)
    return m


def balcony(style):
    s = STYLES[style]
    m = Mesh()
    m.box(s["trim"], (0.48, -0.22, 0.0), (2.52, 0.0, 0.98))
    for x in (0.64, 1.50, 2.36):
        m.box(s["trim"], (x - 0.10, -0.52, 0.0), (x + 0.10, -0.22, 0.56))
    for k in range(11):
        x = 0.54 + k * 0.192
        m.box("iron", (x - 0.025, 0.0, 0.90), (x + 0.025, 1.02, 0.95), faces="xXzZ")
    for sx in (0.52, 2.48):
        for k in range(4):
            z = 0.16 + k * 0.22
            m.box("iron", (sx - 0.025, 0.0, z - 0.025), (sx + 0.025, 1.02, z + 0.025), faces="xXzZ")
        m.box(s["frame"], (sx - 0.05, 0.98, 0.0), (sx + 0.05, 1.08, 0.98))
    m.box(s["frame"], (0.48, 0.98, 0.88), (2.52, 1.08, 0.98))
    return m


def awning(material):
    m = Mesh()
    m.quad(material, (0.08, 3.45, 0.05), (2.92, 3.45, 0.05), (2.92, 2.75, 1.48), (0.08, 2.75, 1.48), facing=(0, 1, 1))
    m.quad(material, (2.92, 3.42, 0.05), (0.08, 3.42, 0.05), (0.08, 2.72, 1.48), (2.92, 2.72, 1.48), facing=(0, -1, -1))
    m.quad(material, (0.08, 2.75, 1.48), (2.92, 2.75, 1.48), (2.92, 2.45, 1.50), (0.08, 2.45, 1.50), facing=(0, 0, 1))
    for sx in (0.14, 2.86):
        m.segment_box("iron", (sx, 2.75, 0.05), (sx, 2.75, 1.48), 0.05, 0.05)
    return m


def sign_board(material):
    m = Mesh()
    m.box("iron", (0.36, 3.02, 0.02), (2.64, 3.68, 0.14))
    m.box(material, (0.46, 3.10, 0.14), (2.54, 3.60, 0.17), faces="Z")
    return m


def furniture(kind):
    m = Mesh()
    if kind == "table":
        m.box("planks", (-0.8, 0.72, -0.5), (0.8, 0.78, 0.5))
        for x in (-0.7, 0.7):
            for z in (-0.4, 0.4):
                m.box("timber", (x - 0.04, 0, z - 0.04), (x + 0.04, 0.72, z + 0.04), faces="xXzZ")
    elif kind == "chair":
        m.box("planks", (-0.22, 0.44, -0.22), (0.22, 0.48, 0.22))
        m.box("timber", (-0.22, 0.48, -0.24), (0.22, 1.0, -0.2))
        for x in (-0.19, 0.19):
            for z in (-0.19, 0.19):
                m.box("timber", (x - 0.025, 0, z - 0.025), (x + 0.025, 0.44, z + 0.025), faces="xXzZ")
    elif kind == "bench":
        m.box("planks", (-0.9, 0.42, -0.2), (0.9, 0.47, 0.2))
        m.box("iron", (-0.85, 0, -0.18), (-0.8, 0.42, 0.18))
        m.box("iron", (0.8, 0, -0.18), (0.85, 0.42, 0.18))
        m.box("planks", (-0.9, 0.5, -0.22), (0.9, 0.85, -0.18))
    elif kind == "bed":
        m.box("timber", (-0.5, 0, -1.0), (0.5, 0.45, 1.0))
        m.box("fabric_blue", (-0.48, 0.45, -0.95), (0.48, 0.6, 0.95), faces="xXYzZ")
        m.box("plaster_cream", (-0.4, 0.6, -0.9), (0.4, 0.72, -0.55), faces="xXYzZ")
        m.box("timber", (-0.5, 0, -1.05), (0.5, 1.0, -0.98))
    elif kind == "counter":
        m.box("planks_dark", (-1.4, 0, -0.35), (1.4, 1.05, 0.35))
        m.box("brass", (-1.45, 1.05, -0.4), (1.45, 1.1, 0.4))
    elif kind == "shelf":
        m.box("timber", (-0.9, 0, -0.2), (0.9, 2.0, -0.15))
        for y in (0.4, 0.9, 1.4, 1.9):
            m.box("planks", (-0.9, y, -0.2), (0.9, y + 0.04, 0.15))
        for k, x in enumerate((-0.6, -0.2, 0.3, 0.65)):
            m.cylinder("glass_dark" if k % 2 else "brass", (x, 0.94, 0.0), 0.08, 0.25, 8)
            m.box("fabric_red" if k % 2 else "fabric_green", (x - 0.12, 1.44, -0.12), (x + 0.12, 1.7, 0.1))
    elif kind == "barrel":
        m.cylinder("planks", (0, 0, 0), 0.38, 1.0, 12, top_radius=0.38)
        for y in (0.15, 0.85):
            m.cylinder("iron", (0, y, 0), 0.4, 0.06, 12, caps=False)
    elif kind == "crate":
        m.box("planks", (-0.45, 0, -0.45), (0.45, 0.9, 0.45))
        m.box("timber", (-0.47, 0.0, -0.47), (0.47, 0.08, 0.47))
        m.box("timber", (-0.47, 0.82, -0.47), (0.47, 0.9, 0.47))
    elif kind == "crate_stack":
        for (x, z, y) in ((-0.5, -0.5, 0), (0.5, -0.5, 0), (-0.5, 0.5, 0), (0.5, 0.5, 0), (0, 0, 0.9), (0.5, -0.4, 0.9)):
            m.box("planks", (x - 0.45, y, z - 0.45), (x + 0.45, y + 0.9, z + 0.45))
    elif kind == "sacks":
        for (x, z) in ((-0.4, 0), (0.1, 0.1), (0.5, -0.2), (-0.1, -0.4)):
            m.box("field", (x - 0.28, 0, z - 0.2), (x + 0.28, 0.45, z + 0.2))
    elif kind == "workbench":
        m.box("planks_dark", (-1.1, 0.85, -0.45), (1.1, 0.95, 0.45))
        for x in (-1.0, 1.0):
            m.box("timber", (x - 0.06, 0, -0.4), (x + 0.06, 0.85, 0.4))
        m.box("iron", (-0.8, 0.95, -0.2), (-0.4, 1.15, 0.1))
        m.cylinder("brass", (0.5, 0.95, 0.0), 0.12, 0.3, 8)
        m.box("planks_dark", (-1.1, 0.95, -0.45), (1.1, 1.6, -0.4))
    elif kind == "anvil":
        m.box("iron", (-0.2, 0, -0.15), (0.2, 0.55, 0.15))
        m.box("iron", (-0.45, 0.55, -0.18), (0.4, 0.8, 0.18))
        m.poly("iron", [(0.4, 0.8, -0.1), (0.4, 0.8, 0.1), (0.7, 0.75, 0.0)], facing=(0, 1, 0))
    elif kind == "stove":
        m.box("iron", (-0.5, 0, -0.4), (0.5, 0.9, 0.4))
        m.box("molten", (-0.25, 0.2, 0.4), (0.25, 0.5, 0.42), faces="Z")
        m.cylinder("iron", (0.2, 0.9, -0.15), 0.1, 1.6, 8)
    elif kind == "hearth":
        m.box("brick_red", (-1.1, 0, -0.6), (1.1, 1.6, 0.0))
        m.box("molten", (-0.6, 0.15, 0.0), (0.6, 0.9, 0.02), faces="Z")
        m.box("ashlar", (-1.25, 1.6, -0.7), (1.25, 1.75, 0.15))
    elif kind == "lab_bench":
        m.box("ashlar", (-1.2, 0.88, -0.45), (1.2, 0.95, 0.45))
        m.box("planks_dark", (-1.15, 0, -0.4), (1.15, 0.88, 0.4))
        for k, x in enumerate((-0.8, -0.3, 0.3, 0.8)):
            m.cylinder("glass_teal" if k % 2 else "brass", (x, 0.95, 0.05), 0.09 + 0.03 * (k % 2), 0.35, 10)
        m.segment_box("brass", (-0.8, 1.3, 0.05), (0.8, 1.3, 0.05), 0.04, 0.04)
    elif kind == "machine":
        m.cylinder("iron", (0, 0.3, 0), 0.9, 2.2, 16)
        m.dome("brass", (0, 2.5, 0), 0.9, 0.5, 16, 4)
        m.box("iron", (-1.1, 0, -1.1), (1.1, 0.3, 1.1))
        for a in range(4):
            ang = a * math.pi / 2
            m.cylinder("brass", (math.cos(ang) * 0.95, 1.0, math.sin(ang) * 0.95), 0.12, 1.2, 8)
        m.cylinder("iron", (0.4, 2.9, 0.2), 0.18, 2.5, 8)
        m.box("lamp_glow", (-0.35, 1.2, 0.88), (0.35, 1.7, 0.95), faces="Z")
    elif kind == "pew":
        m.box("planks_dark", (-1.6, 0.42, -0.25), (1.6, 0.48, 0.25))
        m.box("planks_dark", (-1.6, 0.48, -0.3), (1.6, 1.0, -0.24))
        for x in (-1.55, 1.55):
            m.box("timber", (x - 0.05, 0, -0.3), (x + 0.05, 1.0, 0.25))
    elif kind == "altar":
        m.box("ashlar", (-1.2, 0, -0.5), (1.2, 1.1, 0.5))
        m.box("fabric_red", (-1.25, 1.1, -0.55), (1.25, 1.15, 0.55))
        m.cylinder("brass", (-0.8, 1.15, 0), 0.06, 0.6, 8)
        m.cylinder("brass", (0.8, 1.15, 0), 0.06, 0.6, 8)
        m.box("brass", (-0.05, 1.15, -0.3), (0.05, 2.2, -0.2))
        m.box("brass", (-0.4, 1.8, -0.3), (0.4, 1.9, -0.2))
    elif kind == "desk":
        m.box("planks_dark", (-0.8, 0.74, -0.4), (0.8, 0.8, 0.4))
        m.box("timber", (-0.8, 0, -0.4), (-0.4, 0.74, 0.4))
        m.box("timber", (0.4, 0, -0.4), (0.8, 0.74, 0.4))
        m.box("plaster_cream", (-0.3, 0.8, -0.1), (0.1, 0.82, 0.2))
    elif kind == "bookcase":
        m.box("timber", (-0.9, 0, -0.35), (0.9, 2.4, -0.3))
        for y in (0.1, 0.6, 1.1, 1.6, 2.1):
            m.box("timber", (-0.9, y, -0.35), (0.9, y + 0.04, 0.0))
            for k in range(8):
                x = -0.8 + k * 0.2
                m.box(("fabric_red", "fabric_green", "fabric_blue", "planks")[k % 4], (x, y + 0.04, -0.3), (x + 0.16, y + 0.42, -0.05))
    elif kind == "lamp":
        m.cylinder("iron", (0, 0, 0), 0.06, 2.2, 8)
        m.box("lamp_glow", (-0.15, 2.2, -0.15), (0.15, 2.55, 0.15))
        m.cone("iron", (0, 2.55, 0), 0.25, 0.25, 8)
    elif kind == "rug":
        m.quad("fabric_red", (-1.2, 0.015, 0.8), (1.2, 0.015, 0.8), (1.2, 0.015, -0.8), (-1.2, 0.015, -0.8), facing=(0, 1, 0))
    elif kind == "vat":
        m.cylinder("iron_rust", (0, 0, 0), 1.2, 1.6, 16)
        m.cylinder("molten", (0, 1.58, 0), 1.05, 0.04, 16)
    elif kind == "loom":
        m.box("timber", (-1.0, 0, -0.5), (1.0, 0.1, 0.5))
        for x in (-0.95, 0.95):
            m.box("timber", (x - 0.05, 0, -0.05), (x + 0.05, 1.8, 0.05))
        m.box("timber", (-1.0, 1.7, -0.05), (1.0, 1.8, 0.05))
        m.box("fabric_blue", (-0.85, 0.6, -0.02), (0.85, 1.6, 0.02))
    elif kind == "piano":
        m.box("planks_dark", (-0.75, 0, -0.35), (0.75, 1.3, 0.0))
        m.box("plaster_cream", (-0.7, 0.75, 0.0), (0.7, 0.8, 0.2))
        m.box("planks_dark", (-0.75, 0.0, 0.0), (0.75, 0.75, 0.25), faces="YxXz" + "Z")
    else:
        raise KeyError(kind)
    return m


FURNITURE = ("table", "chair", "bench", "bed", "counter", "shelf", "barrel", "crate", "crate_stack", "sacks", "workbench", "anvil", "stove",
             "hearth", "lab_bench", "machine", "pew", "altar", "desk", "bookcase", "lamp", "rug", "vat", "loom", "piano")
DECO_FURNITURE = ("lamp", "rug")
