"""Modular building kit: wall bays, floors, stairs, roofs and furniture, one fixed design per style.

Frames (metres): a wall bay spans x 0..BAY, y 0..storey height, outer face on z = 0 facing +Z, inner face at
z = -WALL. Floors span x 0..BAY, z -BAY..0 with the walking surface at y = 0. Roofs span one bay along x, eaves at
z = 0 and z = -depth (y = 0), ridge at z = -depth/2. Furniture stands on y = 0 facing +Z.
Districts place them through buildings.py; the engine instances every module (same mesh + material = one draw).
"""

import math

from .mesh import Mesh

BAY = 3.0
WALL = 0.4
GROUND = 4.0
UPPER = 3.4
HALL = 8.0
SLAB = 0.25
ROOF_DEPTHS = (6, 9, 12, 15, 18)
ROOF_PITCH = 0.75
STAIR_STRIP = 1.2
STAIR_RUN = 2.6

STYLES = {
    "baroque": {"wall": "ashlar", "ground": "ashlar_dark", "trim": "ashlar", "roof": "slate", "inner": "wallpaper_green", "floor": "planks",
                "frame": "timber", "lit": 0.5},
    "civic": {"wall": "plaster_cream", "ground": "ashlar", "trim": "ashlar", "roof": "copper", "inner": "wallpaper_red", "floor": "planks",
              "frame": "brass", "lit": 0.6},
    "brick": {"wall": "brick_red", "ground": "ashlar_dark", "trim": "ashlar", "roof": "slate", "inner": "plaster_cream", "floor": "planks",
              "frame": "timber", "lit": 0.4},
    "soot": {"wall": "brick_soot", "ground": "brick_soot", "trim": "iron", "roof": "slate", "inner": "plaster_grey", "floor": "planks_dark",
             "frame": "iron", "lit": 0.45},
    "harbor": {"wall": "plaster_ochre", "ground": "ashlar_dark", "trim": "timber", "roof": "roof_tile", "inner": "plaster_cream",
               "floor": "planks", "frame": "timber", "lit": 0.4},
    "slum": {"wall": "planks_dark", "ground": "brick_soot", "trim": "iron_rust", "roof": "iron_rust", "inner": "plaster_grey",
             "floor": "planks_dark", "frame": "iron_rust", "lit": 0.55},
    "science": {"wall": "ashlar", "ground": "ashlar_dark", "trim": "brass", "roof": "copper", "inner": "plaster_cream", "floor": "planks",
                "frame": "brass", "lit": 0.6, "glass": "glass_teal"},
    "rural": {"wall": "plaster_cream", "ground": "ashlar_dark", "trim": "timber", "roof": "roof_tile", "inner": "plaster_cream",
              "floor": "planks", "frame": "timber", "lit": 0.3},
    "atoxic": {"wall": "iron", "ground": "brick_soot", "trim": "brass", "roof": "copper", "inner": "plaster_grey", "floor": "planks_dark",
               "frame": "brass", "lit": 0.7},
}


def _wall_with_openings(m, height, openings, outer, inner, trim, frame, glass, sill_band=True):
    """openings: list of (x0, x1, y0, y1, kind) with kind 'window' | 'door' | 'gate'."""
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
    for x0, x1, y0, y1, kind in openings:
        m.quad(trim, (x0, y0, 0), (x0, y1, 0), (x0, y1, -WALL), (x0, y0, -WALL), facing=(1, 0, 0))
        m.quad(trim, (x1, y0, -WALL), (x1, y1, -WALL), (x1, y1, 0), (x1, y0, 0), facing=(-1, 0, 0))
        m.quad(trim, (x0, y1, 0), (x1, y1, 0), (x1, y1, -WALL), (x0, y1, -WALL), facing=(0, -1, 0))
        if y0 > 0.01:
            m.quad(trim, (x0, y0, -WALL), (x1, y0, -WALL), (x1, y0, 0), (x0, y0, 0), facing=(0, 1, 0))
        if kind == "window":
            m.quad(glass, (x0, y0, -WALL * 0.55), (x1, y0, -WALL * 0.55), (x1, y1, -WALL * 0.55), (x0, y1, -WALL * 0.55), facing=(0, 0, 1))
            if sill_band:
                m.box(trim, (x0 - 0.14, y0 - 0.14, 0), (x1 + 0.14, y0, 0.14))
                m.box(trim, (x0 - 0.08, y0 - 0.30, 0), (x0 + 0.06, y0 - 0.14, 0.11))
                m.box(trim, (x1 - 0.06, y0 - 0.30, 0), (x1 + 0.08, y0 - 0.14, 0.11))
            m.box(trim, (x0 - 0.18, y1, 0), (x1 + 0.18, y1 + 0.18, 0.15))
            mid_x = (x0 + x1) * 0.5
            m.box(trim, (mid_x - 0.14, y1 + 0.16, 0), (mid_x + 0.14, y1 + 0.34, 0.18))
            m.box(frame, (x0 - 0.07, y0, 0), (x0, y1, 0.07))
            m.box(frame, (x1, y0, 0), (x1 + 0.07, y1, 0.07))
        elif kind in ("door", "gate"):
            m.box(frame, (x0 - 0.12, 0, 0), (x0, y1 + 0.12, 0.1))
            m.box(frame, (x1, 0, 0), (x1 + 0.12, y1 + 0.12, 0.1))
            m.box(frame, (x0, y1, 0), (x1, y1 + 0.12, 0.1))


def wall_bay(style, kind, height):
    s = STYLES[style]
    m = Mesh()
    outer = s["ground"] if height >= GROUND and kind in ("door", "shop", "gate", "win_g", "blank_g") else s["wall"]
    glass = s.get("glass", "glass_lit")
    if kind in ("win", "win_g"):
        sill = 1.0 if height < GROUND else 1.2
        openings = [(0.95, 2.05, sill, sill + 1.75, "window")]
    elif kind == "door":
        openings = [(0.8, 2.2, 0.0, 2.7, "door")]
    elif kind == "shop":
        openings = [(0.25, 1.45, 0.0, 2.7, "door"), (1.75, 2.8, 0.7, 3.0, "window")]
    elif kind == "gate":
        openings = [(0.3, 2.7, 0.0, 3.4, "gate")]
    elif kind == "hall_win":
        openings = [(0.7, 2.3, 1.6, 6.6, "window")]
    elif kind == "hall_gate":
        openings = [(0.3, 2.7, 0.0, 4.2, "gate")]
    else:
        openings = []
    _wall_with_openings(m, height, openings, outer, s["inner"] if height < HALL else s["wall"], s["trim"], s["frame"], glass)
    if kind.startswith("hall") and openings:
        x0, x1, y0, y1, _ = openings[0]
        if kind == "hall_win":
            for k in range(1, 4):
                m.box(s["frame"], (x0, y0 + (y1 - y0) * k / 4 - 0.04, -WALL * 0.5), (x1, y0 + (y1 - y0) * k / 4 + 0.04, -WALL * 0.4))
            m.box(s["frame"], ((x0 + x1) / 2 - 0.04, y0, -WALL * 0.5), ((x0 + x1) / 2 + 0.04, y1, -WALL * 0.4))
    m.box(s["trim"], (0, height - 0.24, 0), (BAY, height, 0.14))
    m.box(s["trim"], (0, 0, 0), (0.14, height - 0.24, 0.07))
    m.box(s["trim"], (BAY - 0.14, 0, 0), (BAY, height - 0.24, 0.07))
    return m


def quoin(style, height):
    s = STYLES[style]
    m = Mesh()
    m.box(s["trim"], (-0.05, 0, -0.05), (0.42, height, 0.42), faces="xXzZ")
    return m


def cornice(style):
    s = STYLES[style]
    m = Mesh()
    m.box(s["trim"], (0, 0, 0), (BAY, 0.35, 0.45), faces="xXyYz" + "Z")
    m.box(s["trim"], (0, -0.25, 0), (BAY, 0.0, 0.22), faces="yZ")
    return m


def floor_tile(style, ground=False):
    s = STYLES[style]
    m = Mesh()
    top = "flagstone" if ground and style in ("baroque", "civic", "science") else s["floor"]
    m.quad(top, (0, 0, 0), (BAY, 0, 0), (BAY, 0, -BAY), (0, 0, -BAY), facing=(0, 1, 0))
    if not ground:
        m.quad(s["inner"] if s["inner"].startswith("plaster") else "plaster_cream", (0, -SLAB, -BAY), (BAY, -SLAB, -BAY), (BAY, -SLAB, 0),
               (0, -SLAB, 0), facing=(0, -1, 0))
    return m


def stair_flights(rise):
    """Dogleg stair inside one bay (x 0..BAY) over two bays of depth (z 0..-2*BAY): returns (visual, ramps)."""
    vis, col = Mesh(), Mesh()
    half = rise / 2
    steps = max(6, int(round(half / 0.18)))
    step_h = half / steps
    run = STAIR_RUN
    tread = run / steps
    landing_z0 = -STAIR_STRIP - run
    lanes = ((0.25, 1.45, -STAIR_STRIP, +1), (1.55, 2.75, landing_z0, -1))
    for lane, (x0, x1, z_start, direction) in enumerate(lanes):
        y_base = 0 if lane == 0 else half
        for k in range(steps):
            za = z_start - direction * k * tread if direction > 0 else z_start + k * tread
            zb = za - tread if direction > 0 else za + tread
            y1 = y_base + (k + 1) * step_h
            lo, hi = min(za, zb), max(za, zb)
            vis.box("planks", (x0, y1 - step_h, lo), (x1, y1, hi), faces="YxXzZ")
        z_end = z_start - run if direction > 0 else z_start + run
        ramp_lo = (z_start, y_base)
        ramp_hi = (z_end, y_base + half)
        _ramp(col, x0, x1, ramp_lo, ramp_hi)
        vis.box("timber", (x0 - 0.08 if lane == 0 else x1, y_base, min(z_start, z_end)), (x0 if lane == 0 else x1 + 0.08, y_base + half + 1.0,
                                                                                         max(z_start, z_end)), faces="xXyYzZ")
    vis.box("planks", (0.25, half - 0.2, landing_z0 - 1.3), (2.75, half, landing_z0), faces="YyxXzZ")
    col.box("planks", (0.25, half - 0.2, landing_z0 - 1.3), (2.75, half, landing_z0), faces="Y")
    return vis, col


def _ramp(m, x0, x1, lo, hi):
    (za, ya), (zb, yb) = lo, hi
    m.quad("planks", (x0, ya, za), (x1, ya, za), (x1, yb, zb), (x0, yb, zb), facing=(0, 1, 0))


def stairwell_rail(style):
    m = Mesh()
    for (a, b) in (((BAY, -STAIR_STRIP), (BAY, -2 * BAY + 0.05)), ((0.0, -2 * BAY + 0.05), (BAY, -2 * BAY + 0.05))):
        m.segment_box("iron", (a[0], 0.95, a[1]), (b[0], 0.95, b[1]), 0.07, 0.07)
        steps = int(math.hypot(b[0] - a[0], b[1] - a[1]) / 0.5)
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
    over = 0.5
    zr = -depth / 2
    for z_eave, sign in ((0.0, 1), (-depth, -1)):
        ze = z_eave + sign * over
        ye = -over * ROOF_PITCH
        m.quad(s["roof"], (0, ye, ze), (BAY, ye, ze), (BAY, rise, zr), (0, rise, zr), facing=(0, 1, sign))
        m.quad(s["roof"], (BAY, ye - 0.12, ze), (0, ye - 0.12, ze), (0, rise - 0.12, zr), (BAY, rise - 0.12, zr), facing=(0, -1, -sign))
        m.quad(s["trim"], (0, ye - 0.12, ze), (BAY, ye - 0.12, ze), (BAY, ye, ze), (0, ye, ze), facing=(0, 0, sign))
    m.box(s["trim"] if s["roof"] != "copper" else "brass", (0, rise - 0.05, zr - 0.12), (BAY, rise + 0.15, zr + 0.12), faces="YzZ")
    return m


def gable_end(style, depth):
    s = STYLES[style]
    m = Mesh()
    rise = depth / 2 * ROOF_PITCH
    m.poly(s["wall"], [(0, 0, 0), (0, 0, -depth), (0, rise, -depth / 2)], facing=(-1, 0, 0))
    m.poly(s["inner"], [(WALL, 0, 0), (WALL, rise - 0.3, -depth / 2), (WALL, 0, -depth)], facing=(1, 0, 0))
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
    m.box(s["wall"], (0, 0, -WALL), (BAY, 0.9, 0), faces="yYzZ")
    m.box(s["trim"], (-0.02, 0.9, -WALL - 0.06), (BAY + 0.02, 1.05, 0.06), faces="yYzZ")
    return m


def chimney(style):
    s = STYLES[style]
    m = Mesh()
    m.box(s["wall"] if s["wall"].startswith("brick") else "brick_red", (-0.45, 0, -0.35), (0.45, 2.6, 0.35), faces="xXYzZ")
    m.box(s["trim"], (-0.55, 2.6, -0.45), (0.55, 2.8, 0.45), faces="xXYzZy")
    for dx in (-0.2, 0.2):
        m.cylinder("iron", (dx, 2.8, 0), 0.11, 0.5, 8)
    return m


def crown_spire(style):
    s = STYLES[style]
    m = Mesh()
    wall, trim, roof = s["wall"], s["trim"], s["roof"]
    glow = "reactor" if style in ("science", "atoxic") else "lamp_glow"
    m.box(wall, (-2.2, -0.8, -2.2), (2.2, 9.5, 2.2), faces="xXYzZ")
    m.box(trim, (-2.45, 9.2, -2.45), (2.45, 9.8, 2.45))
    for sx in (-1, 1):
        for sz in (-1, 1):
            m.box(trim, (sx * 2.1 - 0.35, -0.6, sz * 2.1 - 0.35), (sx * 2.1 + 0.35, 11.2, sz * 2.1 + 0.35))
            m.cone(roof, (sx * 2.1, 11.2, sz * 2.1), 0.48, 2.2, 4)
    for d in (-2.22, 2.22):
        m.box(glow, (-0.55, 4.2, d - 0.04), (0.55, 7.6, d + 0.04))
        m.box(glow, (d - 0.04, 4.2, -0.55), (d + 0.04, 7.6, 0.55))
        m.box("brass", (-0.68, 4.05, d - 0.06), (0.68, 4.24, d + 0.06))
        m.box("brass", (-0.68, 7.56, d - 0.06), (0.68, 7.75, d + 0.06))
        m.box("brass", (d - 0.06, 4.05, -0.68), (d + 0.06, 4.24, 0.68))
        m.box("brass", (d - 0.06, 7.56, -0.68), (d + 0.06, 7.75, 0.68))
    m.cylinder(wall, (0, 9.8, 0), 1.8, 4.2, 8, top_radius=1.65)
    m.cylinder("brass", (0, 13.8, 0), 1.9, 0.35, 8)
    m.cone(roof, (0, 14.1, 0), 1.9, 13.0, 8)
    m.cylinder("brass", (0, 26.8, 0), 0.12, 3.2, 6, top_radius=0.02)
    return m


def crown_dome(style):
    s = STYLES[style]
    m = Mesh()
    wall, trim = s["wall"], s["trim"]
    dome_mat = "copper" if style in ("civic", "science", "baroque", "atoxic") else s["roof"]
    glow = "reactor" if style in ("science", "atoxic") else "lamp_glow"
    m.cylinder(wall, (0, -0.6, 0), 3.15, 5.1, 12)
    m.cylinder(trim, (0, 4.2, 0), 3.4, 0.45, 12)
    m.cylinder(glow, (0, 1.4, 0), 3.19, 2.1, 12)
    for k in range(8):
        a = k * math.pi / 4
        cx, cz = math.cos(a) * 3.18, math.sin(a) * 3.18
        m.box(trim, (cx - 0.28, 0.6, cz - 0.28), (cx + 0.28, 4.2, cz + 0.28))
        rib_pts = []
        for j in range(6):
            th = j / 5.0 * (math.pi * 0.46)
            rr = 3.36 * math.cos(th)
            yy = 4.5 + 4.66 * math.sin(th)
            rib_pts.append((math.cos(a) * rr, yy, math.sin(a) * rr))
        for j in range(5):
            m.segment_box("brass", rib_pts[j], rib_pts[j + 1], 0.14, 0.14)
    m.dome(dome_mat, (0, 4.5, 0), 3.3, 4.6, 14, 5)
    m.cylinder("brass", (0, 8.9, 0), 0.88, 2.3, 8)
    m.cylinder(glow, (0, 9.3, 0), 0.91, 1.3, 8)
    m.dome("brass", (0, 11.1, 0), 0.96, 1.1, 8, 3)
    m.cylinder("brass", (0, 12.1, 0), 0.09, 2.4, 6, top_radius=0.02)
    return m


def crown_turret(style):
    s = STYLES[style]
    m = Mesh()
    wall, trim, roof = s["wall"], s["trim"], s["roof"]
    glow = "reactor" if style in ("science", "atoxic") else "lamp_glow"
    m.box(wall, (-1.65, -0.6, -1.65), (1.65, 7.2, 1.65), faces="xXYzZ")
    m.box(trim, (-1.9, 6.9, -1.9), (1.9, 7.45, 1.9))
    for d in (-1.67, 1.67):
        m.box(glow, (-0.5, 3.6, d - 0.04), (0.5, 5.9, d + 0.04))
        m.box(glow, (d - 0.04, 3.6, -0.5), (d + 0.04, 5.9, 0.5))
    m.cone(roof, (0, 7.45, 0), 2.45, 6.2, 4)
    m.cylinder("brass", (0, 13.5, 0), 0.09, 2.1, 6, top_radius=0.02)
    return m


def crown_cupola(style):
    s = STYLES[style]
    m = Mesh()
    wall, trim = s["wall"], s["trim"]
    dome_mat = "copper" if style in ("civic", "science", "baroque", "atoxic") else s["roof"]
    m.cylinder(wall, (0, -0.5, 0), 1.25, 3.3, 8)
    m.cylinder(trim, (0, 2.6, 0), 1.42, 0.3, 8)
    m.dome(dome_mat, (0, 2.85, 0), 1.35, 2.4, 10, 4)
    m.cylinder("brass", (0, 5.15, 0), 0.07, 1.85, 6, top_radius=0.02)
    return m


def crown_stack(style):
    s = STYLES[style]
    m = Mesh()
    shaft = "brick_soot" if style in ("soot", "slum", "atoxic") else "brick_red"
    m.box(shaft, (-1.1, -0.6, -1.1), (1.1, 3.5, 1.1), faces="xXYzZ")
    m.box("iron", (-1.22, 3.3, -1.22), (1.22, 3.7, 1.22))
    m.cylinder(shaft, (0, 3.6, 0), 0.94, 15.4, 10, top_radius=0.58)
    m.cylinder("iron", (0, 18.4, 0), 0.72, 1.1, 10, top_radius=0.78)
    return m


def dormer(style):
    s = STYLES[style]
    m = Mesh()
    wall, inner = s["wall"], s["inner"]
    m.box(wall, (0.7, 0, -1.4), (2.3, 1.6, 0.1), faces="xX")
    m.quad(wall, (0.7, 0.0, 0.1), (1.0, 0.0, 0.1), (1.0, 1.6, 0.1), (0.7, 1.6, 0.1), facing=(0, 0, 1))
    m.quad(wall, (2.0, 0.0, 0.1), (2.3, 0.0, 0.1), (2.3, 1.6, 0.1), (2.0, 1.6, 0.1), facing=(0, 0, 1))
    m.quad(wall, (1.0, 0.0, 0.1), (2.0, 0.0, 0.1), (2.0, 0.25, 0.1), (1.0, 0.25, 0.1), facing=(0, 0, 1))
    m.quad(wall, (1.0, 1.35, 0.1), (2.0, 1.35, 0.1), (2.0, 1.6, 0.1), (1.0, 1.6, 0.1), facing=(0, 0, 1))
    m.quad(inner, (1.0, 0.25, -1.35), (2.0, 0.25, -1.35), (2.0, 1.35, -1.35), (1.0, 1.35, -1.35), facing=(0, 0, 1))
    m.quad(inner, (1.0, 0.25, 0.1), (1.0, 1.35, 0.1), (1.0, 1.35, -1.35), (1.0, 0.25, -1.35), facing=(1, 0, 0))
    m.quad(inner, (2.0, 0.25, -1.35), (2.0, 1.35, -1.35), (2.0, 1.35, 0.1), (2.0, 0.25, 0.1), facing=(-1, 0, 0))
    m.quad(s["floor"], (1.0, 0.25, -1.35), (2.0, 0.25, -1.35), (2.0, 0.25, 0.1), (1.0, 0.25, 0.1), facing=(0, 1, 0))
    m.quad(inner, (1.0, 1.35, 0.1), (2.0, 1.35, 0.1), (2.0, 1.35, -1.35), (1.0, 1.35, -1.35), facing=(0, -1, 0))
    m.quad(s.get("glass", "glass_lit"), (1.0, 0.25, 0.05), (2.0, 0.25, 0.05), (2.0, 1.35, 0.05), (1.0, 1.35, 0.05), facing=(0, 0, 1))
    m.quad(s["roof"], (0.5, 1.5, 0.35), (1.5, 2.2, 0.35), (1.5, 2.2, -1.4), (0.5, 1.5, -1.4), facing=(-1, 1, 0))
    m.quad(s["roof"], (1.5, 2.2, 0.35), (2.5, 1.5, 0.35), (2.5, 1.5, -1.4), (1.5, 2.2, -1.4), facing=(1, 1, 0))
    m.poly(wall, [(0.7, 1.6, 0.1), (2.3, 1.6, 0.1), (1.5, 2.15, 0.1)], facing=(0, 0, 1))
    return m


def balcony(style):
    s = STYLES[style]
    m = Mesh()
    m.box(s["trim"], (0.6, -0.2, 0), (2.4, 0.0, 0.9))
    for k in range(10):
        x = 0.65 + k * 0.19
        m.box("iron", (x - 0.02, 0, 0.84), (x + 0.02, 1.0, 0.88), faces="xXzZ")
    m.box("iron", (0.6, 1.0, 0.82), (2.4, 1.05, 0.9))
    return m


def awning(material):
    m = Mesh()
    m.quad(material, (0.1, 3.4, 0.05), (2.9, 3.4, 0.05), (2.9, 2.7, 1.4), (0.1, 2.7, 1.4), facing=(0, 1, 1))
    m.quad(material, (2.9, 3.38, 0.05), (0.1, 3.38, 0.05), (0.1, 2.68, 1.4), (2.9, 2.68, 1.4), facing=(0, -1, -1))
    m.quad(material, (0.1, 2.7, 1.4), (2.9, 2.7, 1.4), (2.9, 2.4, 1.42), (0.1, 2.4, 1.42), facing=(0, 0, 1))
    return m


def sign_board(material):
    m = Mesh()
    m.box("timber", (0.4, 3.0, 0.02), (2.6, 3.6, 0.12))
    m.box(material, (0.5, 3.08, 0.12), (2.5, 3.52, 0.14), faces="Z")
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
        for k, (x, z) in enumerate(((-0.4, 0), (0.1, 0.1), (0.5, -0.2), (-0.1, -0.4))):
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
        m.quad("fabric_red", (-1.2, 0.01, 0.8), (1.2, 0.01, 0.8), (1.2, 0.01, -0.8), (-1.2, 0.01, -0.8), facing=(0, 1, 0))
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
