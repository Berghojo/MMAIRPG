"""Writes a district for the engine's world stream (game/world_stream.cpp):

* assets/maps/<id>/terrain<k>.png  - nested height grids (terrain.py), drawn and walked on by the engine
* models/env/districts/<id>/terrain_palette.glb - one primitive per ground material, in material-index order
* models/env/districts/<id>/<kind>_<cx>_<cz>.glb - the district meshes cut into 128 m chunks
* models/env/districts/<id>/shell_<cx>_<cz>.glb - every building of a chunk merged into a plain box with roof and lit windows
* models/env/districts/<id>/trees_<cx>_<cz>.glb - every tree of a chunk as a welded crown on a trunk (positions only), the chunk's far stand-in
* assets/maps/<id>/props.bin + scene.json - all placed glbs with their draw tier and the point the tier is measured from

Draw tiers: a building's walls, roofs and facade pieces are measured from the centre of its shell chunk, so a whole
chunk swaps between full facades and its shell at once; floors, stairs and furniture are measured from the building
itself and only drawn near it.
"""

import json
import math
import os
import struct
import zlib

import numpy as np

from .rolling import roll_open_ground
from .terraces import cut_terraces
from . import ASSETS, ENV_DIR, TEX_DIR, kit
from .buildings import town_front_pieces, town_front_storey
from .foundations import finish_foundations
from .glb import write_glb
from .ground_dressing import dress_ground
from .landmarks import HAND_MODELLED_ARCHITECTURE, LANDMARKS
from .leaning import packed, settle_on_slopes
from .mesh import Mesh, Part
from .paving import STREET_MATERIALS
from .textures import MATERIALS, write_material_textures

ALWAYS, EXTERIOR, DECO, INTERIOR, SHELL = 0, 1, 2, 3, 4
SLAB_OVER_GROUND = 0.3
CHUNK = 160.0
F_COLLIDES, F_WALKABLE, F_SHADOW, F_VISIBLE = 1, 2, 4, 8
LAYER_FLAGS = {"solid": F_COLLIDES | F_WALKABLE | F_SHADOW | F_VISIBLE, "deco": F_SHADOW | F_VISIBLE, "collision": F_COLLIDES | F_WALKABLE,
               "shell": F_SHADOW | F_VISIBLE}
LANDMARK_PROPS = ("prop_statue", "prop_fountain", "prop_smokestack", "prop_crane", "prop_ship", "prop_airship", "prop_water_tank",
                  "prop_windmill", "prop_orrery", "prop_reactor", "prop_tunnel", "prop_koenigsdom",
                  "prop_kuppelpalast") + tuple(f"prop_{k}" for k in (*LANDMARKS, *HAND_MODELLED_ARCHITECTURE))
INTERIOR_PREFIXES = ("floor", "stair_", "stairwell_")
REC = struct.Struct("<HBB10fi3bx")


def split_mesh(mesh, size=CHUNK):
    out = {}
    for mat, part in mesh.parts.items():
        if not part.idx:
            continue
        pos = np.asarray(part.pos, np.float64).reshape(-1, 3)
        nrm = np.asarray(part.nrm, np.float64).reshape(-1, 3)
        uv = np.asarray(part.uv, np.float64).reshape(-1, 2)
        tri = np.asarray(part.idx, np.int64).reshape(-1, 3)
        cent = pos[tri].mean(axis=1)
        keys = np.stack([np.floor(cent[:, 0] / size), np.floor(cent[:, 2] / size)], axis=1).astype(np.int64)
        uniq, inverse = np.unique(keys, axis=0, return_inverse=True)
        inverse = inverse.reshape(-1)
        for k, (kx, kz) in enumerate(uniq):
            sel = tri[inverse == k]
            used, remap = np.unique(sel.reshape(-1), return_inverse=True)
            p = Part()
            p.pos, p.nrm, p.uv = pos[used], nrm[used], uv[used]
            p.idx = remap.reshape(-1).tolist()
            out.setdefault((int(kx), int(kz)), Mesh()).parts[mat] = p
    return out


def chunk_key(x, z):
    return int(math.floor(x / CHUNK)), int(math.floor(z / CHUNK))


def chunk_centre(key):
    return (key[0] + 0.5) * CHUNK, (key[1] + 0.5) * CHUNK


def shell_of(b, m, lit_hash):
    style = kit.STYLES.get(b.style, kit.STYLES["brick"])
    wall, roof = style["wall"], style["roof"]
    top = b.top()
    corners = [(0.0, 0.0), (b.W, 0.0), (b.W, -b.D), (0.0, -b.D)]
    world = [b.world(x, 0, z) for x, z in corners]
    win_mat = {"atoxic": "reactor", "science": "sapphire_glow", "soot": "molten"}.get(b.style, "amber_window")
    for i in range(4):
        a, c = world[i], world[(i + 1) % 4]
        out_n = _outward(world, i)
        m.quad(wall, (a[0], b.base_y - 0.4, a[2]), (c[0], b.base_y - 0.4, c[2]), (c[0], b.base_y + top, c[2]), (a[0], b.base_y + top, a[2]),
               facing=out_n)
        if b.foot[i] < b.base_y - 0.4:
            foot = b.foot[i]
            m.quad(style["ground"], (a[0], foot, a[2]), (c[0], foot, c[2]), (c[0], b.base_y - 0.4, c[2]), (a[0], b.base_y - 0.4, a[2]), facing=out_n)
        if b.lit:
            dx, dz = c[0] - a[0], c[2] - a[2]
            slen = math.hypot(dx, dz)
            if slen >= 3.2:
                nx, nz = out_n[0], out_n[2]
                nl = math.hypot(nx, nz) or 1.0
                ox, oz = nx / nl * 0.08, nz / nl * 0.08
                if i == 0 and town_front_storey(b) is not None:
                    _shell_town_front(b, m, win_mat, a, c, (ox, oz), out_n)
                    continue
                nbays = max(1, int(slen // 4.0))
                for fk in range(b.floors):
                    fy = b.base_y + b.storey_base(fk) + b.storey_height(fk) * 0.38
                    fh = min(1.55, b.storey_height(fk) * 0.42)
                    for bi in range(nbays):
                        if (lit_hash(b.name, i, fk, bi) & 3) == 0:
                            continue
                        t0 = (bi + 0.24) / nbays
                        t1 = (bi + 0.76) / nbays
                        p0x, p0z = a[0] + dx * t0 + ox, a[2] + dz * t0 + oz
                        p1x, p1z = a[0] + dx * t1 + ox, a[2] + dz * t1 + oz
                        m.quad(win_mat, (p0x, fy, p0z), (p1x, fy, p1z), (p1x, fy + fh, p1z), (p0x, fy + fh, p0z), facing=out_n)
    _shell_doors(b, m)
    if b.roof == "gable_front":
        _shell_front_gable(b, m, roof, wall, top)
    elif b.roof == "mansard":
        _shell_mansard(b, m, roof, wall, top)
    elif b.roof == "gable":
        rise = b.D / 2 * kit.ROOF_PITCH
        e0, e1 = b.world(-0.3, top, 0.3), b.world(b.W + 0.3, top, 0.3)
        r0, r1 = b.world(-0.3, top + rise, -b.D / 2), b.world(b.W + 0.3, top + rise, -b.D / 2)
        k0, k1 = b.world(-0.3, top, -b.D - 0.3), b.world(b.W + 0.3, top, -b.D - 0.3)
        m.quad(roof, e0, e1, r1, r0, facing=_up_out(b, 1))
        m.quad(roof, k1, k0, r0, r1, facing=_up_out(b, -1))
        g = [b.world(0, top, 0), b.world(0, top + rise, -b.D / 2), b.world(0, top, -b.D)]
        m.poly(wall, g, facing=_side(b, -1))
        g = [b.world(b.W, top, 0), b.world(b.W, top + rise, -b.D / 2), b.world(b.W, top, -b.D)]
        m.poly(wall, g, facing=_side(b, 1))
    else:
        m.poly(roof, [b.world(x, top + 0.9, z) for x, z in corners], facing=(0, 1, 0))
        for i in range(4):
            a, c = b.world(*_lift(corners[i], top + 0.9)), b.world(*_lift(corners[(i + 1) % 4], top + 0.9))
            lo_a, lo_c = b.world(*_lift(corners[i], top)), b.world(*_lift(corners[(i + 1) % 4], top))
            m.quad(wall, lo_a, lo_c, c, a, facing=_outward(world, i))
        if b.floors >= 5 and b.bw >= 3:
            ins = 1.6
            pt = top + 3.4
            pc = [(ins, -ins), (b.W - ins, -ins), (b.W - ins, -b.D + ins), (ins, -b.D + ins)]
            pw = [b.world(x, 0, z) for x, z in pc]
            m.poly(roof, [b.world(x, pt, z) for x, z in pc], facing=(0, 1, 0))
            for i in range(4):
                pa, pb = pw[i], pw[(i + 1) % 4]
                m.quad(wall, (pa[0], b.base_y + top + 0.8, pa[2]), (pb[0], b.base_y + top + 0.8, pb[2]),
                       (pb[0], b.base_y + pt, pb[2]), (pa[0], b.base_y + pt, pa[2]), facing=_outward(pw, i))
            if b.floors >= 7 and b.bw >= 3 and b.bd >= 3:
                ins2 = min(3.0, b.W * 0.28, b.D * 0.28)
                pt2 = pt + 3.2
                pc2 = [(ins2, -ins2), (b.W - ins2, -ins2), (b.W - ins2, -b.D + ins2), (ins2, -b.D + ins2)]
                pw2 = [b.world(x, 0, z) for x, z in pc2]
                m.poly(roof, [b.world(x, pt2, z) for x, z in pc2], facing=(0, 1, 0))
                for i in range(4):
                    pa, pb = pw2[i], pw2[(i + 1) % 4]
                    m.quad(wall, (pa[0], b.base_y + pt, pa[2]), (pb[0], b.base_y + pt, pb[2]),
                           (pb[0], b.base_y + pt2, pb[2]), (pa[0], b.base_y + pt2, pa[2]), facing=_outward(pw2, i))
    if b.crown:
        _shell_crown(b, m, style, top)


SHELL_WINDOWS = {"front_ground": (0.62, 1.7, 2.9), "front_nobile": (0.95, 1.5, 4.8), "front_mid": (0.72, 1.16, 2.4), "front_attic": (0.7, 1.2, 2.0)}


def _shell_town_front(b, m, win_mat, a, c, lift, out_n):
    """The far stand-in keeps the window rhythm of the hand-modelled front, so chunks swap without a visible jump."""
    dx, dz = (c[0] - a[0]) / b.W, (c[2] - a[2]) / b.W
    for piece, storey in town_front_pieces(b):
        kind = "front_ground" if piece.startswith("front_ground") else piece
        sill, width, top = SHELL_WINDOWS[kind]
        base = b.base_y + b.storey_base(storey)
        for bay in range(b.bw):
            if kind == "front_ground" and bay == b.bw // 2 or (2 * bay + b.bw + storey) % 5 == 1:
                continue
            s0, s1 = (bay + 0.5) * kit.BAY - width / 2, (bay + 0.5) * kit.BAY + width / 2
            p0, p1 = (a[0] + dx * s0 + lift[0], a[2] + dz * s0 + lift[1]), (a[0] + dx * s1 + lift[0], a[2] + dz * s1 + lift[1])
            m.quad(win_mat, (p0[0], base + sill, p0[1]), (p1[0], base + sill, p1[1]), (p1[0], base + top, p1[1]), (p0[0], base + top, p0[1]), facing=out_n)


SHELL_DOOR_WIDTH = 1.6
SHELL_DOOR_HEIGHT = 2.5
SHELL_DOOR_LIFT = 0.12


def _shell_doors(b, m):
    for side, bay, floor in b.doors:
        lx, lz, nx, nz = b._side_point(side, bay + 0.5)
        tx, tz = -nz, nx
        y0 = b.storey_base(floor)
        hw = SHELL_DOOR_WIDTH / 2
        ox, oz = lx + nx * SHELL_DOOR_LIFT, lz + nz * SHELL_DOOR_LIFT
        corners = [b.world(ox - tx * hw, y0, oz - tz * hw), b.world(ox + tx * hw, y0, oz + tz * hw),
                   b.world(ox + tx * hw, y0 + SHELL_DOOR_HEIGHT, oz + tz * hw), b.world(ox - tx * hw, y0 + SHELL_DOOR_HEIGHT, oz - tz * hw)]
        out = b.world(nx, 0, nz)
        origin = b.world(0, 0, 0)
        m.quad("planks_dark", *corners, facing=(out[0] - origin[0], 0.0, out[2] - origin[2]))


def _shell_front_gable(b, m, roof, wall, top):
    rise = b.W / 2 * kit.ROOF_PITCH
    e0, e1 = b.world(-0.3, top, 0.3), b.world(-0.3, top, -b.D - 0.3)
    r0, r1 = b.world(b.W / 2, top + rise, 0.3), b.world(b.W / 2, top + rise, -b.D - 0.3)
    k0, k1 = b.world(b.W + 0.3, top, 0.3), b.world(b.W + 0.3, top, -b.D - 0.3)
    m.quad(roof, e1, e0, r0, r1, facing=_side_up(b, -1))
    m.quad(roof, k0, k1, r1, r0, facing=_side_up(b, 1))
    m.poly(wall, [b.world(0, top, 0), b.world(b.W, top, 0), b.world(b.W / 2, top + rise, 0)], facing=_front(b, 1))
    m.poly(wall, [b.world(b.W, top, -b.D), b.world(0, top, -b.D), b.world(b.W / 2, top + rise, -b.D)],
           facing=_front(b, -1))


def _shell_mansard(b, m, roof, wall, top):
    brk, cap = kit.MANSARD_BREAK, kit.MANSARD_BREAK + kit.MANSARD_TOP
    inset = kit.MANSARD_INSET
    rows = ((0.3, top - 0.25), (-inset, top + brk), (-b.D / 2, top + cap), (-b.D + inset, top + brk), (-b.D - 0.3, top - 0.25))
    for (za, ya), (zb, yb) in zip(rows[:-1], rows[1:]):
        a0, a1 = b.world(0, ya, za), b.world(b.W, ya, za)
        b0, b1 = b.world(0, yb, zb), b.world(b.W, yb, zb)
        m.quad(roof, a0, a1, b1, b0, facing=_up_out(b, 1 if za > -b.D / 2 else -1))
    for x, sgn in ((0.0, -1), (b.W, 1)):
        m.poly(wall, [b.world(x, y, z) for z, y in rows], facing=_side(b, sgn))


def _front(b, sgn):
    o, f = b.world(0, 0, 0), b.world(0, 0, 1)
    return ((f[0] - o[0]) * sgn, 0.0, (f[2] - o[2]) * sgn)


def _side_up(b, sgn):
    o, f = b.world(0, 0, 0), b.world(1, 0, 0)
    return ((f[0] - o[0]) * sgn, 1.0, (f[2] - o[2]) * sgn)


def _shell_crown(b, m, style, top):
    wall, roof = style["wall"], style["roof"]
    dome_mat = "copper" if b.style in ("civic", "science", "baroque", "atoxic", "residence") else roof
    base = b.roof_peak() - 0.5 if b.roof != "flat" else top + 0.8
    cx, cy, cz = b.world(b.crown_pos[0], base, b.crown_pos[1])
    if b.crown == "spire":
        m.cylinder(wall, (cx, cy - 0.5, cz), 2.3, 14.0, 6, top_radius=1.7)
        m.cone(roof, (cx, cy + 13.5, cz), 1.9, 13.5, 6)
        m.cylinder("brass", (cx, cy + 26.8, cz), 0.14, 3.0, 5, top_radius=0.03)
    elif b.crown == "dome":
        m.cylinder(wall, (cx, cy - 0.4, cz), 3.15, 4.9, 8)
        m.dome(dome_mat, (cx, cy + 4.4, cz), 3.3, 4.6, 8, 3)
        m.cylinder("brass", (cx, cy + 8.8, cz), 0.85, 3.2, 6, top_radius=0.15)
    elif b.crown == "turret":
        m.cylinder(wall, (cx, cy - 0.4, cz), 2.0, 7.6, 4)
        m.cone(roof, (cx, cy + 7.2, cz), 2.4, 6.4, 4)
    elif b.crown == "cupola":
        m.cylinder(wall, (cx, cy - 0.3, cz), 1.25, 3.0, 6)
        m.dome(dome_mat, (cx, cy + 2.7, cz), 1.35, 2.5, 6, 3)
    elif b.crown == "stack":
        shaft = "brick_soot" if b.style in ("soot", "slum", "atoxic") else "brick_red"
        m.cylinder(shaft, (cx, cy - 0.5, cz), 1.0, 19.5, 6, top_radius=0.58)


SHELL_CORNICE = {"low": -0.26, "high": 0.36, "reach": 0.52}
SHELL_CHIMNEY = {"half_x": 0.55, "half_z": 0.43, "top": 3.3}
SHELL_DORMER = {"left": 0.6, "right": 2.4, "front": 0.2, "back": -1.45, "eave": 1.54, "ridge": 2.3, "sill": 0.25, "head": 1.38, "pane": 0.52}
SHELL_CREST = {"half": 0.84, "front": 0.24, "back": -0.95, "eave": 2.2, "ridge": 2.95, "sill": 0.42, "head": 1.75, "pane": 0.5}
SHELL_PANE_LIFT = 0.05


def _shell_dormer(m, at, out, wall, roof, pane, x, size):
    """One roof window as the far stand-in sees it: front with its gable, the pane, both cheeks and roof slopes."""
    half, front, back = size["half"], size["front"], size["back"]
    eave, ridge = size["eave"], size["ridge"]
    m.poly(wall, [at(x - half, -0.1, front), at(x + half, -0.1, front), at(x + half, eave, front), at(x, ridge, front), at(x - half, eave, front)],
           facing=out(0, 0, 1))
    if pane:
        m.quad(pane, at(x - size["pane"], size["sill"], front + SHELL_PANE_LIFT), at(x + size["pane"], size["sill"], front + SHELL_PANE_LIFT),
               at(x + size["pane"], size["head"], front + SHELL_PANE_LIFT), at(x - size["pane"], size["head"], front + SHELL_PANE_LIFT), facing=out(0, 0, 1))
    for s in (-1, 1):
        m.quad(wall, at(x + s * half, -0.1, front), at(x + s * half, eave, front), at(x + s * half, eave, back), at(x + s * half, -0.1, back), facing=out(s, 0, 0))
        m.quad(roof, at(x + s * (half + 0.1), eave, front), at(x, ridge, front), at(x, ridge, back), at(x + s * (half + 0.1), eave, back), facing=out(s, 1, 0))


def shell_roof_piece(b, name, pos, yaw, m):
    """Cornices, chimneys and dormers of the far stand-in, at the very places the modelled roof pieces of the building stand."""
    kind, _, bays = name.partition("_")
    style = kit.STYLES.get(b.style, kit.STYLES["brick"])
    c, s = math.cos(yaw), math.sin(yaw)

    def out(x, y, z):
        return x * c + z * s, y, -x * s + z * c

    def at(x, y, z):
        dx, dy, dz = out(x, y, z)
        return pos[0] + dx, pos[1] + dy, pos[2] + dz

    if kind == "cornicerun":
        width, low, high, reach = int(bays) * kit.BAY, SHELL_CORNICE["low"], SHELL_CORNICE["high"], SHELL_CORNICE["reach"]
        m.quad(style["trim"], at(0, low, reach * 0.4), at(width, low, reach * 0.4), at(width, high, reach), at(0, high, reach), facing=out(0, 0, 1))
        m.quad(style["trim"], at(0, high, 0), at(width, high, 0), at(width, high, reach), at(0, high, reach), facing=(0, 1, 0))
    elif kind == "chimney":
        hx, hz, top = SHELL_CHIMNEY["half_x"], SHELL_CHIMNEY["half_z"], SHELL_CHIMNEY["top"]
        ring = ((-hx, -hz), (hx, -hz), (hx, hz), (-hx, hz))
        shaft = "brick_soot" if b.style in ("soot", "slum", "atoxic") else "brick_red"
        for (x0, z0), (x1, z1) in zip(ring, ring[1:] + ring[:1]):
            m.quad(shaft, at(x0, 0, z0), at(x1, 0, z1), at(x1, top, z1), at(x0, top, z0), facing=out(x0 + x1, 0, z0 + z1))
        m.poly("iron", [at(x, top, z) for x, z in ring], facing=(0, 1, 0))
    elif kind == "dormer":
        size = {**SHELL_DORMER, "half": (SHELL_DORMER["right"] - SHELL_DORMER["left"]) / 2}
        _shell_dormer(m, at, out, style["wall"], style["roof"], "amber_window", kit.BAY / 2, size)
    elif kind == "crest":
        count = int(bays)
        for k in range(count):
            _shell_dormer(m, at, out, style["trim"], style["roof"], "amber_window" if (k + count) % 3 else None, (k + 0.5) * kit.BAY, SHELL_CREST)


def is_tree(glb):
    name = os.path.splitext(os.path.basename(glb))[0]
    return name.startswith("prop_tree") or name in ("prop_conifer", "prop_cypress", "prop_mushroom_giant")


TREE_SHELLS = {
    "prop_cypress": ("foliage_pine", 0.16, ((0.8, 0.6), (3.2, 1.15), (6.4, 0.75), (8.8, 0.0))),
    "prop_conifer": ("foliage_pine", 0.22, ((1.6, 2.2), (4.6, 1.45), (9.8, 0.0))),
    "prop_tree_autumn": ("foliage_autumn", 0.24, ((3.4, 1.0), (4.6, 2.4), (6.0, 2.1), (7.2, 0.7))),
    "prop_tree_coastal": ("foliage_pine", 0.24, ((3.9, 1.3), (4.6, 2.6), (5.5, 1.9), (6.1, 0.6))),
    "prop_tree_soot": ("foliage_soot", 0.22, ((2.9, 0.8), (4.0, 1.9), (5.1, 1.5), (5.9, 0.4))),
    "prop_mushroom_giant": ("fungus_cap", 0.38, ((3.9, 2.0), (4.3, 2.2), (5.1, 1.4), (5.5, 0.4))),
}
COMMON_TREE_SHELL = ("foliage_lush", 0.26, ((3.2, 1.0), (4.4, 2.5), (6.1, 2.1), (7.3, 0.7)))
SHELL_TRUNK = "bark"


def tree_shell(glb, pos, scale, m):
    """TREE_SHELLS: crown material, trunk radius, then (height, radius) of the crown from below."""
    s = scale[1]
    mat, trunk, rows = TREE_SHELLS.get(os.path.splitext(os.path.basename(glb))[0], COMMON_TREE_SHELL)

    def ring(height, radius, sides):
        return [(pos[0] + math.cos(a) * radius * s, pos[1] + height * s, pos[2] + math.sin(a) * radius * s) for a in np.linspace(0.0, 2 * math.pi, sides + 1)[:-1]]

    def band(material, low, high, rise):
        for i in range(len(low)):
            k = (i + 1) % len(low)
            facing = (low[i][0] + low[k][0] - 2 * pos[0], rise, low[i][2] + low[k][2] - 2 * pos[2])
            m.poly(material, [low[i], low[k], high[k], high[i]] if high[i] != high[k] else [low[i], low[k], high[i]], facing=facing)

    band(SHELL_TRUNK, ring(0.0, trunk * 1.4, 3), ring(rows[0][0] + 0.2, trunk, 3), 0.0)
    m.poly(mat, ring(*rows[0], 5), facing=(0, -1, 0))
    for (low, wide), (high, narrow) in zip(rows, rows[1:]):
        band(mat, ring(low, wide, 5), ring(high, narrow, 5), 2 * (wide - narrow) * s)
    if rows[-1][1]:
        m.poly(mat, ring(*rows[-1], 5), facing=(0, 1, 0))


def _lift(c, y):
    return c[0], y, c[1]


def _outward(world, i):
    a, c = np.asarray(world[i])[[0, 2]], np.asarray(world[(i + 1) % 4])[[0, 2]]
    centre = np.mean(np.asarray(world)[:, [0, 2]], axis=0)
    e = c - a
    nrm = np.array([e[1], -e[0]])
    if np.dot((a + c) / 2 - centre, nrm) < 0:
        nrm = -nrm
    return (nrm[0], 0, nrm[1])


def _up_out(b, sgn):
    o, f = b.world(0, 0, 0), b.world(0, 0, 1)
    return ((f[0] - o[0]) * sgn, 1.0, (f[2] - o[2]) * sgn)


def _side(b, sgn):
    o, f = b.world(0, 0, 0), b.world(1, 0, 0)
    return ((f[0] - o[0]) * sgn, 0.0, (f[2] - o[2]) * sgn)


def classify(glb, layer, owner):
    name = os.path.splitext(os.path.basename(glb))[0]
    if owner is not None:
        if "/furniture/" in glb or name.startswith(INTERIOR_PREFIXES):
            return INTERIOR, "building"
        return EXTERIOR, "chunk"
    if "/transit/" in glb or name in LANDMARK_PROPS:
        return ALWAYS, "own"
    if is_tree(glb):
        return EXTERIOR, "chunk"
    if layer == "collision":
        return ALWAYS, "own"
    if layer == "deco" or name.startswith("prop_"):
        return DECO, "own"
    return EXTERIOR, "own"


def settle_props(d):
    """Lowers what stands on open ground onto the final terrain, which was cut down below nearby streets and floors."""
    for k, depth in d.grounded:
        glb, (x, y, z), *rest = d.instances[k]
        d.instances[k] = (glb, (x, min(y, float(d.terrain.height(x, z)) - depth), z), *rest)
    for k in d.beside_plaza:
        glb, (x, y, z), *rest = d.instances[k]
        ground = float(d.terrain.height(x, z))
        if y - ground > SLAB_OVER_GROUND:
            d.instances[k] = (glb, (x, ground, z), *rest)


def write_district(d):
    tex = write_material_textures(TEX_DIR)
    cut_terraces(d)
    roll_open_ground(d)
    rel_dir = f"models/env/districts/{d.id}"
    out = os.path.join(ASSETS, rel_dir)
    map_dir = os.path.join(ASSETS, "maps", d.id)
    os.makedirs(out, exist_ok=True)
    os.makedirs(map_dir, exist_ok=True)
    for f in os.listdir(out):
        if f.endswith(".glb"):
            os.remove(os.path.join(out, f))
    for f in os.listdir(map_dir):
        if f.startswith("terrain") and f.endswith(".png") or f in ("collision.glb", "navmesh.bin", "props.bin"):
            os.remove(os.path.join(map_dir, f))

    d.terrain.recess_mesh(d.structure, ("dirt", "planks", "iron", *STREET_MATERIALS), clearance=0.10, min_ny=0.7)
    d.terrain.recess_mesh(d.collide, ("planks",), clearance=0.10, min_ny=0.5)
    materials, layers = d.terrain.export(map_dir, "terrain", d.ground_material, d.terrain_holes)
    settle_props(d)
    ground_level = finish_foundations(d)
    dress_ground(d, ground_level)
    settle_on_slopes(d, ground_level)
    palette = Mesh()
    for k, name in enumerate(materials):
        palette.quad(name, (k, 0, 0), (k + 1, 0, 0), (k + 1, 0, 1), (k, 0, 1), facing=(0, 1, 0))
    palette_rel = f"{rel_dir}/terrain_palette.glb"
    write_glb(os.path.join(ASSETS, palette_rel), palette, TEX_DIR, tex)

    records = []
    stats = {"chunks": 0, "triangles": 0}

    def ground(x, z):
        return float(d.terrain.height(x, z))

    def add(glb, flags, lod, pos, yaw, scale, anchor, building=-1, storey=-1, lean=(0.0, 0.0)):
        records.append((glb, flags, lod, pos, yaw, scale, anchor, int(building), int(storey), packed(lean)))

    meshes = [("s", d.structure, "solid", ALWAYS), ("d", d.deco, "deco", EXTERIOR), ("c", d.collide, "collision", ALWAYS)]
    meshes += [(f"x{k}", m, "solid", ALWAYS) for k, m in enumerate(d.extra_meshes)]
    for kind, mesh, layer, lod in meshes:
        for key, sub in sorted(split_mesh(mesh).items()):
            rel = f"{rel_dir}/{kind}_{key[0]}_{key[1]}.glb"
            stats["triangles"] += write_glb(os.path.join(ASSETS, rel), sub, TEX_DIR, tex, positions_only=layer == "collision")
            stats["chunks"] += 1
            cx, cz = chunk_centre(key)
            add(rel, LAYER_FLAGS[layer], lod, (0.0, 0.0, 0.0), 0.0, (1.0, 1.0, 1.0), (cx, ground(cx, cz), cz))

    from .buildings import fixed_hash
    shells = {}
    centres = []
    for b in d.buildings:
        c = b.world(b.W / 2, b.top() / 2, -b.D / 2)
        centres.append(c)
        key = chunk_key(c[0], c[2])
        shell_of(b, shells.setdefault(key, Mesh()), fixed_hash)
    groves = {}
    for inst in d.instances:
        glb, pos, yaw, layer, scale, owner = inst[:6]
        if owner is not None:
            c = centres[owner]
            shell_roof_piece(d.buildings[owner], os.path.splitext(os.path.basename(glb))[0], pos, yaw, shells[chunk_key(c[0], c[2])])
        elif is_tree(glb):
            tree_shell(glb, pos, scale, groves.setdefault(chunk_key(pos[0], pos[2]), Mesh()))
    chunk_anchor = {}
    for prefix, group, compact in (("shell", shells, False), ("trees", groves, True)):
        for key, mesh in sorted(group.items()):
            rel = f"{rel_dir}/{prefix}_{key[0]}_{key[1]}.glb"
            write_glb(os.path.join(ASSETS, rel), mesh, TEX_DIR, tex, positions_only=compact)
            cx, cz = chunk_centre(key)
            chunk_anchor[key] = (cx, ground(cx, cz), cz)
            add(rel, LAYER_FLAGS["shell"], SHELL, (0.0, 0.0, 0.0), 0.0, (1.0, 1.0, 1.0), chunk_anchor[key])

    for k, inst in enumerate(d.instances):
        glb, pos, yaw, layer, scale, owner = inst[:6]
        storey = inst[6] if len(inst) > 6 else -1
        lod, mode = classify(glb, layer, owner)
        if mode == "building":
            anchor = centres[owner]
        elif mode == "chunk":
            c = centres[owner] if owner is not None else pos
            anchor = chunk_anchor[chunk_key(c[0], c[2])]
        else:
            anchor = pos
        bld_idx = -1 if owner is None else int(owner)
        add(glb, LAYER_FLAGS[layer], lod, pos, yaw, scale, anchor, bld_idx, storey, d.leans.get(k, (0.0, 0.0)))

    table = sorted({r[0] for r in records})
    index = {g: i for i, g in enumerate(table)}
    assert len(table) < 65536
    raw = b"".join(REC.pack(index[glb], flags, lod, *pos, yaw, *scale, *anchor, building, storey, *lean)
                   for glb, flags, lod, pos, yaw, scale, anchor, building, storey, lean in records)
    with open(os.path.join(map_dir, "props.bin"), "wb") as f:
        f.write(b"MMP3" + struct.pack("<I", len(raw)) + zlib.compress(raw, 6))

    x0, z0, x1, z1 = d.bounds
    scene = {
        "id": d.id, "name": d.name, "motto": d.motto, "skybox": d.sky, "navmesh": "",
        "sunDir": list(d.sun_dir), "sunColor": list(d.sun_color), "fogColor": list(d.fog), "fogDensity": d.fog_density,
        "ambientBounce": list(d.ambient), "iblIntensity": d.ibl, "timeOfDay": d.time_of_day,
        "groundY": round(float(d.spawn[1]), 3),
        "bounds": [x0, z0, x1, z1], "playerSpawn": [round(float(v), 3) for v in d.spawn], "spawnYaw": round(d.spawn_yaw, 4),
        "underground": d.underground,
        "terrain": {"palette": palette_rel, "materials": materials, "tiles": [MATERIALS[m]["tile"] for m in materials], "layers": layers},
        "propTable": table, "propsBin": "props.bin", "props": [],
        "lights": d.lights, "probes": d.probes, "steamVents": d.vents, "pois": d.pois,
        "nav": {"nodes": [[round(n[0], 2), round(n[1], 2), round(n[2], 2), k] for n, k in zip(d.nodes, d.node_kind)],
                "edges": [list(e) for e in d.edges]},
        "buildings": list(d.records.values()),
    }
    with open(os.path.join(map_dir, "scene.json"), "w", encoding="utf-8", newline="\n") as f:
        json.dump(scene, f, separators=(",", ":"))
    stats.update({"props": len(records), "glbs": len(table), "buildings": len(d.buildings), "shells": len(shells), "nodes": len(d.nodes),
                  "lights": len(d.lights), "terrain": [(l["cols"], l["rows"], l["cell"]) for l in layers]})
    return stats
