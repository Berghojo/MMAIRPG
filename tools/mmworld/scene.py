"""District accumulator and writer: unique meshes (terrain, structures), kit instances, lights, POIs, the
townsfolk graph and building records -> assets/models/env/districts/<id>/*.glb, assets/models/env/kit/**,
assets/models/kitcol/** and assets/maps/<id>/scene.json.
"""

import json
import math
import os

import numpy as np

import fit_masonry

from . import ASSETS, ENV_DIR, TEX_DIR, kit
from .buildings import Building, build
from .glb import write_glb
from .landmarks import HAND_MODELLED_ARCHITECTURE, HAND_MODELLED_DECORATION
from .mesh import Mesh
from .textures import write_material_textures

KIT_MODULES = {}
NODE_KINDS = {"street": 0, "sidewalk": 1, "plaza": 2, "door": 3, "tram": 4, "indoor": 5, "stairs": 5}
NODE_CELL = 16.0
FP_CELL = 32.0
STREET_CELL = 32.0
INTERIOR_NODE_KINDS = ("indoor", "stairs")
DOOR_LINK_REACH = 24.0
DOOR_LINK_RISE = 1.6
DOOR_LINK_FALLBACK = 64.0
ROOF_LINK_GAP = 0.8
ROOF_STEP_UP = 0.5
ROOF_LINK_RISE = 1.8
ROOF_LINK_INSET = 0.25
ROOF_STEP_RISER = 0.22
ROOF_STEP_TREAD = 0.3
ROOF_STEP_MARGIN = 0.3
EDGE_KINDS = {"sidewalk": 0, "street": 1, "crossing": 2, "stairs": 3, "plaza": 0, "walk": 0}


def kit_mesh(style, name):
    if style == "furniture":
        return kit.furniture(name)
    if style == "any":
        if name == "stairwell_rail":
            return kit.stairwell_rail("brick")
        if name == "stairwell_guard":
            return kit.stairwell_guard()
        if name.startswith("awning_"):
            return kit.awning(name[len("awning_"):])
        if name.startswith("sign_"):
            return kit.sign_board(name[len("sign_"):])
        if name.startswith("stair_"):
            return kit.stair_flights(int(name.split("_")[1]) / 10.0)[0]
        if name.startswith("prop_"):
            return prop_mesh(name[len("prop_"):])
        if name in ("door_leaf_l", "door_leaf_r"):
            return kit.door_leaf_mesh(name[-1])
    if style == "any" and name.startswith("roofprop_"):
        return kit.roof_prop(name[len("roofprop_"):])
    if name.startswith("wallrun_"):
        kind, h, count = name[len("wallrun_"):].rsplit("_", 2)
        return kit.wall_run(style, kind, int(h) / 10.0, int(count))
    if name.startswith("wall_"):
        kind, h = name[len("wall_"):].rsplit("_", 1)
        return kit.wall_bay(style, kind, int(h) / 10.0)
    plate = _plate_mesh(style, name)
    if plate is not None:
        return plate
    if name.startswith(("roofrun_", "mansardrun_")):
        kind, depth, count = name.split("_")
        return (kit.roof_run if kind == "roofrun" else _mansard_run)(style, int(depth), int(count))
    if name.startswith("mansardend_"):
        return kit.mansard_end(style, int(name.split("_")[1]))
    if name.startswith("cornicerun_"):
        return kit.cornice_run(style, int(name.split("_")[1]))
    if name.startswith("parapetrun_"):
        return kit.parapet_run(style, int(name.split("_")[1]))
    if name.startswith("quoin_"):
        return kit.quoin(style, int(name.split("_")[1]) / 10.0)
    if name.startswith("roof_") and name != "roof_flat":
        return kit.roof_gable(style, int(name.split("_")[1]))
    if name.startswith("gable_"):
        return kit.gable_end(style, int(name.split("_")[1]))
    builders = {"cornice": kit.cornice, "floor": lambda s: kit.floor_tile(s, False), "floor_g": lambda s: kit.floor_tile(s, True),
                "floor_strip": kit.floor_strip, "roof_flat": kit.roof_flat, "parapet": kit.parapet, "chimney": kit.chimney,
                "dormer": kit.dormer, "balcony": kit.balcony, "crown_spire": kit.crown_spire, "crown_dome": kit.crown_dome,
                "crown_turret": kit.crown_turret, "crown_cupola": kit.crown_cupola, "crown_stack": kit.crown_stack}
    return builders[name](style)


def _plate_mesh(style, name):
    for prefix, ground, well, roof in (("floor_g_", True, False, False), ("floor_w_", False, True, False), ("floor_p_", False, False, False),
                                       ("roofplate_w_", False, True, True), ("roofplate_p_", False, False, True)):
        if name.startswith(prefix):
            bw, bd = (int(v) for v in name[len(prefix):].split("x"))
            return kit.roof_plate(style, bw, bd, well) if roof else kit.floor_plate(style, bw, bd, ground, well)
    return None


def _mansard_run(style, depth, count):
    from .mesh import Mesh, yaw_matrix
    m = Mesh()
    one = kit.roof_mansard(style, depth)
    for i in range(count):
        m.merge(one, yaw_matrix(0.0, (i * kit.BAY, 0.0, 0.0)))
    return m


def prop_mesh(name):
    from .landmarks import AMBIENT_PROPS, LANDMARKS
    if name in LANDMARKS:
        return LANDMARKS[name]()
    if name in AMBIENT_PROPS:
        return AMBIENT_PROPS[name]()
    if name in HAND_MODELLED_ARCHITECTURE + HAND_MODELLED_DECORATION:
        raise FileNotFoundError(f"prop_{name}.glb fehlt: python -I tools/blender/city/{name}.py")
    m = Mesh()
    if name == "lamp_post":
        m.cylinder("iron", (0, 0, 0), 0.14, 0.5, 8, top_radius=0.1)
        m.cylinder("iron", (0, 0.5, 0), 0.07, 3.3, 8)
        m.segment_box("iron", (0, 3.6, 0), (0, 3.6, 0.55), 0.06, 0.06)
        m.box("lamp_glow", (-0.16, 3.25, 0.39), (0.16, 3.62, 0.71))
        m.cone("iron", (0, 3.62, 0.55), 0.26, 0.3, 8)
    elif name in ("tree_a", "tree_b", "tree_c"):
        crowns = {"tree_a": ((0, 4.5, 0, 2.2), (1.1, 3.7, 0.5, 1.6), (-1.0, 3.9, -0.6, 1.6), (0.2, 5.6, -0.3, 1.5), (-0.4, 5.1, 0.9, 1.3)),
                  "tree_b": ((0, 5.2, 0, 1.9), (0.8, 4.2, 0.7, 1.5), (-0.9, 4.4, 0.2, 1.4), (0.1, 6.4, 0.1, 1.3), (0.5, 5.7, -0.9, 1.3)),
                  "tree_c": ((0, 3.9, 0, 2.5), (1.3, 3.4, -0.3, 1.7), (-1.2, 3.5, 0.4, 1.8), (0.0, 4.8, 0.8, 1.4))}[name]
        trunk = {"tree_a": 3.4, "tree_b": 4.2, "tree_c": 3.0}[name]
        m.cylinder("bark", (0, 0, 0), 0.34, 0.9, 8, top_radius=0.22)
        m.cylinder("bark", (0, 0.8, 0), 0.22, trunk - 0.8, 8, top_radius=0.13)
        for dx, dy, dz, _ in crowns[1:3]:
            m.segment_box("bark", (0, trunk * 0.72, 0), (dx * 0.65, dy - 0.3, dz * 0.65), 0.12, 0.12)
        for dx, dy, dz, r in crowns:
            m.dome("foliage_lush", (dx, dy, dz), r, r * 0.88, 10, 4)
            m.dome("foliage_lush", (dx, dy + 0.02, dz), r, -r * 0.52, 10, 3, flip=True)
    elif name == "conifer":
        m.cylinder("bark", (0, 0, 0), 0.30, 2.4, 8, top_radius=0.17)
        for y, r, hgt in ((1.4, 2.5, 3.2), (3.0, 2.1, 3.0), (4.6, 1.7, 2.8), (6.1, 1.3, 2.5), (7.5, 0.88, 2.2), (8.6, 0.48, 1.6)):
            m.cone("foliage_pine", (0, y, 0), r, hgt, 10)
    elif name == "cypress":
        m.cylinder("bark", (0, 0, 0), 0.22, 1.4, 8, top_radius=0.16)
        for y, r, hgt in ((1.0, 1.05, 2.6), (2.5, 0.96, 2.6), (4.0, 0.84, 2.5), (5.5, 0.66, 2.3), (6.9, 0.44, 2.1)):
            m.cone("foliage_pine", (0, y, 0), r, hgt, 10)
    elif name == "tree_autumn":
        m.cylinder("bark_birch", (0, 0, 0), 0.26, 3.4, 8, top_radius=0.13)
        crowns = ((0, 4.6, 0, 2.3), (1.2, 3.9, 0.5, 1.6), (-1.1, 4.1, -0.5, 1.6), (0.3, 5.7, -0.2, 1.4), (-0.5, 5.0, 0.9, 1.3))
        for dx, dy, dz, _ in crowns[1:4]:
            m.segment_box("bark_birch", (0, 2.5, 0), (dx * 0.65, dy - 0.3, dz * 0.65), 0.10, 0.10)
        for dx, dy, dz, r in crowns:
            m.dome("foliage_autumn", (dx, dy, dz), r, r * 0.85, 10, 4)
            m.dome("foliage_autumn", (dx, dy + 0.02, dz), r, -r * 0.48, 10, 3, flip=True)
    elif name == "tree_coastal":
        m.segment_box("bark", (0, 0, 0), (0.45, 2.4, 0.15), 0.28, 0.28)
        m.segment_box("bark", (0.45, 2.4, 0.15), (1.05, 4.4, 0.35), 0.20, 0.20)
        m.segment_box("bark", (0.70, 3.2, 0.22), (-0.45, 4.3, -0.35), 0.14, 0.14)
        for dx, dy, dz, r, h in ((1.1, 4.6, 0.35, 2.4, 1.35), (-0.4, 4.4, -0.3, 1.7, 1.05), (0.6, 5.2, -0.5, 1.5, 0.95)):
            m.dome("foliage_pine", (dx, dy, dz), r, h, 10, 4)
            m.dome("foliage_pine", (dx, dy + 0.02, dz), r, -h * 0.45, 10, 3, flip=True)
    elif name == "tree_soot":
        m.box("iron", (-0.85, 0.0, -0.85), (0.85, 0.08, 0.85))
        m.cylinder("bark_soot", (0, 0.05, 0), 0.26, 3.1, 8, top_radius=0.14)
        for dx, dy, dz, r in ((0.9, 3.9, 0.4, 1.3), (-0.9, 3.7, -0.3, 1.2), (0.1, 4.7, -0.5, 1.15), (-0.2, 4.4, 0.7, 1.05)):
            m.segment_box("bark_soot", (0, 2.3, 0), (dx * 0.75, dy - 0.2, dz * 0.75), 0.11, 0.11)
            m.dome("foliage_soot", (dx, dy, dz), r, r * 0.75, 8, 3)
            m.dome("foliage_soot", (dx, dy + 0.02, dz), r, -r * 0.45, 8, 2, flip=True)
    elif name == "tree_botanical":
        m.cylinder("ashlar", (0, 0, 0), 0.72, 0.35, 10)
        m.cylinder("brass", (0, 0.35, 0), 0.76, 0.08, 10)
        m.cylinder("bark_birch", (0, 0.35, 0), 0.24, 3.6, 8, top_radius=0.13)
        for dx, dy, dz, r in ((0, 4.8, 0, 2.1), (1.0, 4.1, 0.5, 1.45), (-1.0, 4.3, -0.4, 1.45), (0.2, 5.9, -0.2, 1.35)):
            m.dome("foliage_lush", (dx, dy, dz), r, r * 0.85, 10, 4)
            m.dome("foliage_lush", (dx, dy + 0.02, dz), r, -r * 0.5, 10, 3, flip=True)
        for bx, by, bz in ((1.4, 4.5, 0.6), (-1.3, 4.7, -0.5), (0.4, 5.8, 0.9), (-0.6, 5.5, -0.9), (0.1, 6.9, 0.0)):
            m.dome("fungus_glow", (bx, by, bz), 0.28, 0.26, 8, 3)
    elif name == "planter_baroque":
        m.box("ashlar", (-0.75, 0.0, -0.75), (0.75, 0.72, 0.75))
        m.box("brass", (-0.82, 0.68, -0.82), (0.82, 0.80, 0.82))
        m.box("dirt", (-0.64, 0.76, -0.64), (0.64, 0.82, 0.64))
        m.dome("foliage_blossom", (0, 1.25, 0), 0.72, 0.75, 10, 4)
        m.dome("foliage_blossom", (0, 1.27, 0), 0.72, -0.46, 10, 3, flip=True)
        m.dome("foliage_blossom", (0, 2.15, 0), 0.44, 0.46, 8, 3)
        m.dome("foliage_blossom", (0, 2.17, 0), 0.44, -0.32, 8, 2, flip=True)
    elif name == "planter_botanical":
        m.cylinder("copper", (0, 0, 0), 0.72, 0.78, 8, top_radius=0.82)
        m.cylinder("brass", (0, 0.74, 0), 0.86, 0.10, 8)
        m.dome("foliage_lush", (0, 1.15, 0), 0.85, 0.65, 10, 3)
        m.dome("foliage_lush", (0, 1.17, 0), 0.85, -0.36, 10, 2, flip=True)
        m.dome("fungus_glow", (0, 1.78, 0), 0.34, 0.42, 8, 3)
        m.dome("fungus_glow", (0.45, 1.35, 0.32), 0.22, 0.24, 6, 2)
        m.dome("fungus_glow", (-0.42, 1.32, -0.30), 0.22, 0.24, 6, 2)
    elif name == "planter_iron":
        m.box("iron", (-0.85, 0.0, -0.55), (0.85, 0.66, 0.55))
        m.box("brass", (-0.90, 0.62, -0.60), (0.90, 0.72, 0.60))
        for dx, r in ((-0.42, 0.50), (0.0, 0.58), (0.42, 0.48)):
            m.dome("foliage_soot", (dx, 0.96, 0), r, r * 0.85, 8, 3)
            m.dome("foliage_soot", (dx, 0.98, 0), r, -r * 0.42, 8, 2, flip=True)
    elif name == "planter_atoxic":
        m.cylinder("iron", (0, 0, 0), 0.82, 0.62, 8, top_radius=0.90)
        m.cylinder("brass", (0, 0.58, 0), 0.94, 0.10, 8)
        m.dome("fungus_cap", (0, 0.92, 0), 0.74, 0.48, 10, 3)
        m.dome("fungus_glow", (0, 1.28, 0), 0.36, 0.32, 8, 3)
        for ax, az in ((0.46, 0.24), (-0.44, 0.28), (0.08, -0.48)):
            m.cylinder("bark_soot", (ax, 0.62, az), 0.07, 0.48, 6, top_radius=0.05)
            m.dome("fungus_cap", (ax, 1.12, az), 0.28, 0.22, 8, 3)
            m.dome("fungus_glow", (ax, 1.12, az), 0.26, -0.10, 8, 2, flip=True)
    elif name == "hedge_trimmed":
        m.box("ashlar", (-1.65, 0.0, -0.48), (1.65, 0.28, 0.48))
        m.box("foliage_lush", (-1.55, 0.28, -0.40), (1.55, 1.05, 0.40))
        for x in (-1.0, 0.0, 1.0):
            m.dome("foliage_lush", (x, 1.02, 0.0), 0.56, 0.34, 8, 3)
    elif name == "bush_wild":
        for dx, dy, dz, r, mat in ((0, 0.65, 0, 0.95, "foliage_lush"), (0.7, 0.52, 0.35, 0.70, "foliage_blossom"),
                                   (-0.65, 0.55, -0.3, 0.72, "foliage_lush"), (0.15, 0.95, -0.25, 0.62, "foliage_blossom")):
            m.dome(mat, (dx, dy, dz), r, r * 0.78, 8, 3)
            m.dome(mat, (dx, dy + 0.02, dz), r, -r * 0.42, 8, 2, flip=True)
    elif name == "bush_coastal":
        for dx, dy, dz, r, mat in ((0, 0.55, 0, 0.95, "foliage_pine"), (0.75, 0.42, 0.25, 0.68, "foliage_soot"),
                                   (-0.65, 0.48, -0.28, 0.66, "foliage_pine")):
            m.dome(mat, (dx, dy, dz), r, r * 0.62, 8, 3)
            m.dome(mat, (dx, dy + 0.02, dz), r, -r * 0.35, 8, 2, flip=True)
    elif name == "bush_moss":
        for dx, dy, dz, r, mat in ((0, 0.42, 0, 0.85, "foliage_soot"), (0.55, 0.34, 0.32, 0.56, "foliage_soot"),
                                   (-0.52, 0.36, -0.22, 0.54, "fungus_cap")):
            m.dome(mat, (dx, dy, dz), r, r * 0.55, 8, 3)
    elif name == "mushroom_giant":
        m.segment_box("bark_soot", (0, 0, 0), (0.28, 2.2, 0.12), 0.46, 0.46)
        m.segment_box("bark_soot", (0.28, 2.2, 0.12), (0.12, 4.1, 0.04), 0.34, 0.34)
        m.dome("fungus_cap", (0.12, 4.05, 0.04), 2.15, 1.35, 12, 4)
        m.dome("fungus_glow", (0.12, 4.08, 0.04), 2.02, -0.52, 12, 3, flip=True)
        for sx, sy, sz, sr in ((-1.1, 2.1, 0.6, 0.95), (1.05, 1.7, -0.55, 0.82)):
            m.segment_box("bark_soot", (sx * 0.35, 0.0, sz * 0.35), (sx, sy, sz), 0.22, 0.22)
            m.dome("fungus_cap", (sx, sy, sz), sr, sr * 0.65, 10, 3)
            m.dome("fungus_glow", (sx, sy + 0.02, sz), sr * 0.92, -sr * 0.28, 10, 2, flip=True)
    elif name == "fungus_cluster":
        for sx, sh, sz, sr in ((0.0, 1.25, 0.0, 0.62), (0.58, 0.92, 0.28, 0.46), (-0.52, 0.84, -0.26, 0.44), (0.12, 0.65, -0.52, 0.34)):
            m.cylinder("bark_soot", (sx, 0.0, sz), sr * 0.24, sh, 7, top_radius=sr * 0.16)
            m.dome("fungus_cap", (sx, sh, sz), sr, sr * 0.65, 8, 3)
            m.dome("fungus_glow", (sx, sh + 0.02, sz), sr * 0.92, -sr * 0.26, 8, 2, flip=True)
    elif name == "bench":
        return kit.furniture("bench")
    elif name == "stall":
        for x in (-1.3, 1.3):
            for z in (-0.8, 0.8):
                m.box("timber", (x - 0.06, 0, z - 0.06), (x + 0.06, 2.62, z + 0.06), faces="xXzZ")
        m.box("planks", (-1.4, 0.85, -0.9), (1.4, 0.95, 0.9))
        for sz in (1, -1):
            eave, ridge = (1.7, 2.3, 1.25 * sz), (1.7, 3.1, 0.0)
            m.quad("fabric_red", (-eave[0], eave[1], eave[2]), (eave[0], eave[1], eave[2]), (ridge[0], ridge[1], 0.0),
                   (-ridge[0], ridge[1], 0.0), facing=(0, 1, 0.6 * sz))
            m.quad("fabric_red", (eave[0], eave[1] - 0.03, eave[2]), (-eave[0], eave[1] - 0.03, eave[2]), (-ridge[0], ridge[1] - 0.03, 0.0),
                   (ridge[0], ridge[1] - 0.03, 0.0), facing=(0, -1, -0.6 * sz))
            m.quad("fabric_red", (-eave[0], eave[1], eave[2]), (eave[0], eave[1], eave[2]), (eave[0], eave[1] - 0.35, eave[2]),
                   (-eave[0], eave[1] - 0.35, eave[2]), facing=(0, 0, sz))
        m.segment_box("timber", (-1.5, 3.05, 0.0), (1.5, 3.05, 0.0), 0.08, 0.08)
        for x in (-1.3, 1.3):
            m.segment_box("timber", (x, 2.4, 0.0), (x, 3.05, 0.0), 0.06, 0.06)
        for k, x in enumerate((-0.9, -0.3, 0.3, 0.9)):
            m.box(("field", "fabric_green", "brass", "planks")[k], (x - 0.25, 0.95, -0.4), (x + 0.25, 1.2, 0.4))
    elif name == "fountain":
        m.cylinder("ashlar", (0, 0, 0), 4.2, 0.7, 24)
        m.cylinder("water", (0, 0.55, 0), 3.8, 0.05, 24)
        m.cylinder("ashlar", (0, 0, 0), 0.6, 2.4, 12)
        m.cylinder("brass", (0, 2.4, 0), 1.5, 0.25, 16, top_radius=0.4)
        m.cylinder("brass", (0, 2.65, 0), 0.25, 1.2, 10, top_radius=0.1)
    elif name == "statue":
        m.box("ashlar", (-1.6, 0, -1.6), (1.6, 1.2, 1.6))
        m.box("ashlar_dark", (-1.2, 1.2, -1.2), (1.2, 3.6, 1.2))
        m.box("ashlar", (-1.4, 3.6, -1.4), (1.4, 3.9, 1.4))
        m.cylinder("brass", (-0.25, 3.9, 0), 0.2, 1.9, 10, top_radius=0.17)
        m.cylinder("brass", (0.25, 3.9, 0), 0.2, 1.9, 10, top_radius=0.17)
        m.cylinder("brass", (0, 5.8, 0), 0.55, 1.8, 12, top_radius=0.45)
        m.dome("brass", (0, 7.6, 0), 0.32, 0.4, 10, 4)
        m.segment_box("brass", (0.5, 7.2, 0), (1.1, 8.8, 0.3), 0.1, 0.1)
        m.segment_box("brass", (1.1, 8.8, 0.3), (1.2, 9.8, 0.3), 0.06, 0.06)
        m.segment_box("fabric_red", (-0.5, 7.3, -0.4), (-0.9, 4.8, -0.7), 0.6, 0.06)
    elif name == "crates":
        return kit.furniture("crate_stack")
    elif name == "barrels":
        for x, z in ((-0.5, 0), (0.4, 0.3), (0.1, -0.6)):
            sub = kit.furniture("barrel")
            from .mesh import yaw_matrix
            m.merge(sub, yaw_matrix(0, (x, 0, z)))
    elif name == "banner":
        m.cylinder("iron", (0, 0, 0), 0.08, 7.2, 8)
        m.cone("brass", (0, 7.2, 0), 0.14, 0.45, 6)
        m.segment_box("brass", (0, 6.9, 0), (1.5, 6.9, 0), 0.07, 0.07)
        m.quad("fabric_red", (0.1, 6.8, 0.02), (1.4, 6.8, 0.02), (1.4, 3.4, 0.02), (0.1, 3.4, 0.02), facing=(0, 0, 1))
        m.quad("fabric_red", (1.4, 6.8, -0.02), (0.1, 6.8, -0.02), (0.1, 3.4, -0.02), (1.4, 3.4, -0.02), facing=(0, 0, -1))
        m.poly("fabric_red", [(0.1, 3.4, 0.02), (1.4, 3.4, 0.02), (0.75, 2.7, 0.02)], facing=(0, 0, 1))
        m.poly("fabric_red", [(1.4, 3.4, -0.02), (0.1, 3.4, -0.02), (0.75, 2.7, -0.02)], facing=(0, 0, -1))
    elif name == "pipe_run":
        m.cylinder("iron_rust", (0, 0, 0), 0.35, 6.0, 12)
        m.cylinder("brass", (0, 2.0, 0), 0.42, 0.2, 12)
        m.cylinder("brass", (0, 4.0, 0), 0.42, 0.2, 12)
    elif name == "smokestack":
        m.cylinder("brick_soot", (0, 0, 0), 1.6, 28.0, 16, top_radius=1.1)
        m.cylinder("iron", (0, 28.0, 0), 1.3, 0.8, 16)
    elif name == "crane":
        m.box("iron", (-0.4, 0, -0.4), (0.4, 14, 0.4))
        m.segment_box("iron", (0, 14, 0), (0, 14, 12), 0.5, 0.6)
        m.segment_box("iron", (0, 14, 0), (0, 12.6, -4), 0.3, 0.3)
        m.box("brick_soot", (-1.2, 11.5, -5), (1.2, 13, -3.5))
        m.segment_box("iron", (0, 13.7, 11), (0, 6, 11), 0.06, 0.06)
        m.box("crate_stack" and "planks", (-0.8, 4.8, 10.2), (0.8, 6.0, 11.8))
    elif name == "ship":
        m.box("planks_dark", (-3.2, -1.0, -16), (3.2, 2.6, 16), faces="xXYzZ")
        m.poly("planks_dark", [(-3.2, 2.6, 16), (3.2, 2.6, 16), (0, 2.6, 22), (0, -1.0, 21)], facing=(0, 0.2, 1))
        m.quad("planks", (-3.0, 2.62, -15.8), (3.0, 2.62, -15.8), (3.0, 2.62, 15.8), (-3.0, 2.62, 15.8), facing=(0, 1, 0))
        for z, h in ((-7, 16), (4, 19)):
            m.cylinder("timber", (0, 2.6, z), 0.3, h, 10, top_radius=0.18)
            m.quad("fabric_blue" if z < 0 else "plaster_cream", (-4, 6, z + 0.3), (4, 6, z + 0.3), (3.4, h - 2, z + 0.3), (-3.4, h - 2, z + 0.3),
                   facing=(0, 0, 1))
        m.box("brass", (-1.5, 2.6, 8), (1.5, 5.0, 12))
        m.cylinder("iron", (0, 5.0, 10), 0.6, 4.0, 10)
    elif name == "airship":
        m.ellipsoid("brass", (0, 0, 0), 5.4, 5.3, 18.5, 24, 14)
        for z in (-13.5, -9.0, -4.5, 0.0, 4.5, 9.0, 13.5):
            r = 5.52 * math.sqrt(max(0.0, 1 - (z / 18.5) ** 2))
            if r > 0.8:
                for k in range(16):
                    a0 = k * math.pi * 2 / 16
                    a1 = (k + 1) * math.pi * 2 / 16
                    m.segment_box("iron", (math.cos(a0) * r, math.sin(a0) * r, z), (math.cos(a1) * r, math.sin(a1) * r, z), 0.22, 0.26)
        for k in range(8):
            ang = k * math.pi / 4
            cx, cy = math.cos(ang), math.sin(ang)
            pts = []
            for j in range(9):
                zt = -16.5 + j * 4.125
                rr = 5.48 * math.sqrt(max(0.0, 1 - (zt / 18.5) ** 2))
                pts.append((cx * rr, cy * rr, zt))
            for j in range(8):
                m.segment_box("iron", pts[j], pts[j + 1], 0.16, 0.16)
        m.segment_box("brass", (0, 0, 18.0), (0, 0, 20.6), 0.35, 0.35)
        m.box("planks_dark", (-1.8, -8.2, -6.5), (1.8, -5.4, 6.5))
        m.box("brass", (-1.92, -5.6, -6.7), (1.92, -5.25, 6.7))
        m.box("brass", (-1.92, -8.35, -6.7), (1.92, -8.0, 6.7))
        for wz in (-4.8, -2.4, 0.0, 2.4, 4.8):
            m.box("lamp_glow", (-1.86, -7.3, wz - 0.65), (1.86, -6.1, wz + 0.65), faces="xX")
        for sx in (-1, 1):
            m.box("iron", (sx * 2.5 - 0.55, -7.4, -3.5), (sx * 2.5 + 0.55, -6.2, -0.5))
            m.box("lamp_glow", (sx * 2.5 - 0.35, -7.1, -3.65), (sx * 2.5 + 0.35, -6.5, -3.45))
            m.segment_box("brass", (sx * 1.8, -6.8, -2.0), (sx * 2.5, -6.8, -2.0), 0.18, 0.18)
            for z in (-5.0, -1.5, 2.0, 5.0):
                m.segment_box("iron", (sx * 1.6, -5.4, z), (sx * 3.4, -4.0, z), 0.09, 0.09)
        m.poly("fabric_red", [(0, 1.5, -13), (0, 7.6, -19.5), (0, 1.0, -20.0)], facing=(1, 0, 0))
        m.poly("fabric_red", [(0, 1.5, -13), (0, 1.0, -20.0), (0, 7.6, -19.5)], facing=(-1, 0, 0))
        m.poly("fabric_red", [(0, -1.5, -13), (0, -6.2, -18.5), (0, -1.0, -19.5)], facing=(1, 0, 0))
        m.poly("fabric_red", [(0, -1.5, -13), (0, -1.0, -19.5), (0, -6.2, -18.5)], facing=(-1, 0, 0))
        for sx in (-1, 1):
            m.poly("fabric_red", [(sx * 1.6, 0, -13), (sx * 6.8, 0, -18.8), (sx * 1.2, 0, -19.5)], facing=(0, 1, 0))
            m.poly("fabric_red", [(sx * 1.6, 0, -13), (sx * 1.2, 0, -19.5), (sx * 6.8, 0, -18.8)], facing=(0, -1, 0))
    elif name == "water_tank":
        for x in (-1.4, 1.4):
            for z in (-1.4, 1.4):
                m.box("iron", (x - 0.12, 0, z - 0.12), (x + 0.12, 6, z + 0.12), faces="xXzZ")
        m.cylinder("planks_dark", (0, 6, 0), 2.0, 3.0, 14)
        m.cone("copper", (0, 9, 0), 2.2, 1.2, 14)
    elif name == "windmill":
        m.cylinder("plaster_cream", (0, 0, 0), 3.2, 11, 12, top_radius=2.3)
        m.cone("roof_tile", (0, 11, 0), 2.8, 3.0, 12)
        m.box("planks_dark", (-0.6, 0, 3.0), (0.6, 2.2, 3.3))
        for a in range(4):
            ang = a * math.pi / 2 + 0.3
            m.segment_box("timber", (0, 10.5, 2.9), (math.cos(ang) * 9, 10.5 + math.sin(ang) * 9, 2.9), 0.25, 0.15)
            tip = (math.cos(ang) * 9, 10.5 + math.sin(ang) * 9)
            mid = (math.cos(ang) * 2, 10.5 + math.sin(ang) * 2)
            side = (-math.sin(ang) * 1.4, math.cos(ang) * 1.4)
            m.quad("plaster_cream", (mid[0], mid[1], 3.0), (tip[0], tip[1], 3.0), (tip[0] + side[0], tip[1] + side[1], 3.0),
                   (mid[0] + side[0], mid[1] + side[1], 3.0), facing=(0, 0, 1))
    elif name == "orrery":
        m.cylinder("ashlar", (0, 0, 0), 2.5, 1.2, 16)
        m.cylinder("brass", (0, 1.2, 0), 0.3, 6.0, 10)
        for k, r in enumerate((3.4, 4.6, 5.8)):
            for s in range(24):
                a0, a1 = 2 * math.pi * s / 24, 2 * math.pi * (s + 1) / 24
                tilt = 0.35 * (k - 1)
                p0 = (math.cos(a0) * r, 7.0 + math.sin(a0) * r * math.sin(tilt), math.sin(a0) * r * math.cos(tilt))
                p1 = (math.cos(a1) * r, 7.0 + math.sin(a1) * r * math.sin(tilt), math.sin(a1) * r * math.cos(tilt))
                m.segment_box("brass", p0, p1, 0.12, 0.12)
            m.dome("copper", (r * 0.7, 7.0, r * 0.7), 0.6, 0.6, 10, 4)
        m.dome("lamp_glow", (0, 7.0, 0), 1.1, 1.1, 12, 5)
        m.dome("lamp_glow", (0, 7.0, 0), 1.1, -1.1, 12, 5, flip=True)
    elif name == "reactor":
        m.cylinder("iron", (0, 0, 0), 9.0, 3.0, 24)
        m.cylinder("reactor", (0, 3.0, 0), 4.0, 22.0, 20)
        for a in range(8):
            ang = a * math.pi / 4
            m.cylinder("brass", (math.cos(ang) * 6.5, 0, math.sin(ang) * 6.5), 0.5, 24.0, 10)
        for y in (8, 15, 22):
            m.cylinder("brass", (0, y, 0), 7.0, 0.6, 24)
        m.dome("copper", (0, 25, 0), 8.0, 6.0, 24, 6)
    elif name == "tunnel":
        m.box("ashlar_dark", (-7, 0, -0.8), (-3.6, 8.5, 0.8))
        m.box("ashlar_dark", (3.6, 0, -0.8), (7, 8.5, 0.8))
        m.box("ashlar_dark", (-7, 6.2, -0.8), (7, 9.5, 0.8))
        for s in range(10):
            a0, a1 = math.pi * s / 10, math.pi * (s + 1) / 10
            m.quad("ashlar", (math.cos(a0) * 3.6, 3.6 + math.sin(a0) * 2.6, 0.82), (math.cos(a1) * 3.6, 3.6 + math.sin(a1) * 2.6, 0.82),
                   (math.cos(a1) * 3.6, 3.6 + math.sin(a1) * 2.6, -0.8), (math.cos(a0) * 3.6, 3.6 + math.sin(a0) * 2.6, -0.8),
                   facing=(-math.cos((a0 + a1) / 2), -math.sin((a0 + a1) / 2), 0))
        m.box("rock_dark", (-3.6, -1, -40), (3.6, 0.02, -0.8), faces="Y")
        m.box("rock_dark", (-3.6, 0, -40), (-3.5, 6.2, -0.8), faces="X")
        m.box("rock_dark", (3.5, 0, -40), (3.6, 6.2, -0.8), faces="x")
        m.box("rock_dark", (-3.6, 6.1, -40), (3.6, 6.2, -0.8), faces="y")
        m.box("iron", (-3.6, 0, -40.2), (3.6, 6.2, -40), faces="Z")
    else:
        raise KeyError(name)
    return m


def kit_path(style, name):
    return f"models/env/kit/{style}/{name}.glb"


POLYHAVEN_PROTECTED = {
    "models/env/kit/any/prop_lamp_post.glb",
    "models/env/kit/any/prop_bench.glb",
    "models/env/kit/any/prop_barrels.glb",
    "models/env/kit/any/prop_crates.glb",
    "models/env/kit/any/prop_statue.glb",
    "models/env/kit/any/prop_bush_wild.glb",
    "models/env/kit/any/prop_bush_moss.glb",
    "models/env/kit/any/prop_planter_iron.glb",
    "models/env/kit/any/prop_planter_baroque.glb",
    "models/env/kit/furniture/bench.glb",
    "models/env/kit/furniture/barrel.glb",
    "models/env/kit/furniture/crate.glb",
    "models/env/kit/furniture/crate_stack.glb",
    "models/env/kit/furniture/stove.glb",
    "models/env/kit/furniture/lamp.glb",
    "models/env/kit/furniture/bookcase.glb",
    "models/env/kit/furniture/shelf.glb",
    "models/env/kit/furniture/table.glb",
    "models/env/kit/furniture/counter.glb",
    "models/env/kit/furniture/lab_bench.glb",
    "models/env/kit/furniture/workbench.glb",
    "models/env/kit/furniture/bed.glb",
    "models/env/kit/furniture/chair.glb",
    "models/env/kit/furniture/desk.glb",
    "models/env/kit/furniture/sacks.glb",
}

BLENDER_HERO_PROTECTED = {
    "models/env/kit/any/prop_bell_campanile.glb",
    "models/env/kit/any/prop_fountain.glb",
    "models/env/kit/any/prop_rotunda_pavilion.glb",
    "models/env/kit/any/prop_tree_b.glb",
    "models/env/kit/any/prop_triumphal_arch.glb",
    "models/env/kit/any/prop_clocktower_imperial.glb",
    "models/env/kit/any/prop_koenigsdom.glb",
    "models/env/kit/any/prop_kuppelpalast.glb",
    "models/env/kit/any/prop_reactor_cathedral.glb",
    "models/env/kit/any/prop_aether_observatory.glb",
    "models/env/kit/any/prop_blast_furnace_titan.glb",
    "models/env/kit/any/prop_lighthouse_harbor.glb",
    "models/env/kit/any/prop_viaduct_arch_gate.glb",
    "models/env/kit/any/prop_grand_wind_mill.glb",
    "models/env/kit/any/prop_airship.glb",
    "models/env/kit/any/prop_ship.glb",
    "models/env/kit/any/prop_statue_colossus.glb",
}
BLENDER_HERO_PROTECTED |= {f"models/env/kit/any/prop_{name}.glb" for name in HAND_MODELLED_ARCHITECTURE + HAND_MODELLED_DECORATION}
BLENDER_HERO_PROTECTED |= {
    f"models/env/kit/any/roofprop_{name}.glb"
    for name in ("shed", "pigeons", "skylight", "laundry", "vents", "garden", "tank")
}
BLENDER_HERO_PROTECTED |= {
    f"models/env/kit/any/{kind}_fabric_{color}.glb"
    for kind in ("sign", "awning")
    for color in ("red", "green", "blue")
}
BLENDER_HERO_PROTECTED |= {
    f"models/env/kit/furniture/{name}.glb"
    for name in ("piano", "anvil", "machine", "hearth", "vat", "pew", "altar", "loom", "rug", "desk", "sacks", "stove", "barrel")
}
BLENDER_HERO_PROTECTED |= {
    f"models/env/kit/any/{name}.glb"
    for name in ("door_leaf_l", "door_leaf_r", "stair_34", "stair_40", "stair_80", "stairwell_rail")
}


class District:
    def __init__(self, map_id, name, motto, terrain, bounds, sky="maps/sky_aetherhaven.png", underground=False, fog=(0.34, 0.40, 0.48),
                 fog_density=0.0035):
        self.id, self.name, self.motto = map_id, name, motto
        self.terrain, self.bounds = terrain, bounds
        self.sky, self.underground, self.fog, self.fog_density = sky, underground, fog, fog_density
        self.structure, self.deco, self.collide = Mesh(fits_masonry=True), Mesh(fits_masonry=True), Mesh()
        self.instances, self.lights, self.pois, self.vents = [], [], [], []
        self.nodes, self.edges, self.node_kind = [], [], []
        self.streets, self.plazas, self.buildings, self.records = [], [], [], {}
        self.spawn, self.spawn_yaw = (0.0, 0.0, 0.0), 0.0
        self.extra_meshes = []
        self.footprints = []
        self.obstacles, self.obstacle_grid = [], {}
        self.keep_clear = []
        self.city_walls = []
        self.grounded = []
        self.wet = []
        self.door_nodes = {}
        self.beside_plaza = []
        self.sun_dir, self.sun_color = [0.45, 0.62, 0.64], [2.8, 2.1, 1.4]
        self.ambient, self.ibl, self.time_of_day = [0.18, 0.14, 0.11], 1.0, 0.65
        self.ground_rule = None
        self.terrain_holes = None
        self.probes = []
        self.owner = None
        self.node_fine, self.node_coarse, self.fp_grid = {}, {}, {}
        self.street_grid = {}
        self.wall_openings = []
        self.deferred_walls, self.deferred_paving = [], []
        self.interior_nodes = set()
        self.door_links = []
        self.edge_index = None
        self.building_footprints = []
        self.flat_roofs = []
        self.roof_links = []

    def module(self, style, kind, h):
        if h >= kit.HALL:
            name = {"hall_win": "hall_win", "hall_gate": "hall_gate"}.get(kind, "hall_blank")
            kind_name = name
        else:
            kind_name = {"win": "win_g" if h >= kit.GROUND else "win", "blank": "blank_g" if h >= kit.GROUND else "blank"}.get(kind, kind)
        return self.kit_glb(style, f"wall_{kind_name}_{int(round(h * 10))}")

    def module_run(self, style, kind, h, count):
        single = self.module(style, kind, h)
        stem = os.path.splitext(os.path.basename(single))[0]
        kind_name, height = stem[len("wall_"):].rsplit("_", 1)
        return self.kit_glb(style, f"wallrun_{kind_name}_{height}_{count}")

    def kit_glb(self, style, name):
        path = kit_path(style, name)
        if path not in KIT_MODULES:
            KIT_MODULES[path] = (style, name)
        return path

    def stair_glb(self, rise):
        return self.kit_glb("any", f"stair_{int(round(rise * 10))}")

    def stair_col_glb(self, rise):
        path = f"models/kitcol/stair_{int(round(rise * 10))}.glb"
        KIT_MODULES[path] = ("collision", f"stair_{int(round(rise * 10))}")
        return path

    def instance(self, glb, pos, yaw, layer="solid", scale=(1, 1, 1), storey=-1):
        if glb.endswith("stairwell_guard.glb"):
            glb = "models/kitcol/stairwell_guard.glb"
            KIT_MODULES[glb] = ("collision", "stairwell_guard")
        self.instances.append((glb, tuple(float(v) for v in pos), float(yaw), layer, tuple(float(v) for v in scale), self.owner, int(storey)))

    def prop(self, name, x, z, yaw=0.0, y=None, layer="solid", scale=(1, 1, 1)):
        if y is None:
            y = self.terrain.height(x, z)
            self.grounded.append((len(self.instances), 0.0))
        self.instance(self.kit_glb("any", f"prop_{name}"), (x, y, z), yaw, layer, scale)
        return y

    def lamp(self, x, z, yaw=0.0, y=None):
        y = self.prop("lamp_post", x, z, yaw, y, "deco")
        fx, fz = math.sin(yaw) * 0.55, math.cos(yaw) * 0.55
        self.light((x + fx, y + 3.4, z + fz), 15.0, (1.0, 0.66, 0.34), 11.0)
        self.poi("lamp", (x, y, z), yaw)

    def candelabra(self, x, z, y):
        """The five-armed lamp of the squares: it lights a wide pool around itself."""
        self.prop("square_candelabra", x, z, 0.0, y, "solid")
        self.light((x, y + 4.1, z), 21.0, (1.0, 0.66, 0.34), 14.0)
        self.poi("lamp", (x, y, z), 0.0)

    def light(self, pos, radius, color, intensity):
        self.lights.append({"pos": [round(float(v), 3) for v in pos], "radius": radius, "color": list(color), "intensity": intensity})

    def poi(self, kind, pos, yaw=0.0, **extra):
        p = {"id": f"{kind}_{len(self.pois)}", "kind": kind, "pos": [round(float(v), 3) for v in pos], "yaw": round(float(yaw), 4)}
        p.update(extra)
        self.pois.append(p)
        return p

    def vent(self, pos, radius=1.0):
        self.vents.append({"pos": [round(float(v), 3) for v in pos], "dir": [0, 1, 0], "radius": radius, "color": [0.9, 0.88, 0.84]})

    def nav_node(self, pos, kind="street"):
        x, y, z = (float(v) for v in pos)
        fx, fz = int(math.floor(x / 1.2)), int(math.floor(z / 1.2))
        for ix in (fx - 1, fx, fx + 1):
            for iz in (fz - 1, fz, fz + 1):
                for i in self.node_fine.get((ix, iz), ()):
                    nx, ny, nz = self.nodes[i]
                    if (nx - x) * (nx - x) + (nz - z) * (nz - z) < 0.30 and abs(ny - y) < 0.8:
                        return i
        self.nodes.append((x, y, z))
        self.node_kind.append(NODE_KINDS[kind])
        i = len(self.nodes) - 1
        if kind in INTERIOR_NODE_KINDS:
            self.interior_nodes.add(i)
        self.node_fine.setdefault((fx, fz), []).append(i)
        self.node_coarse.setdefault((int(math.floor(x / NODE_CELL)), int(math.floor(z / NODE_CELL))), []).append(i)
        return i

    def nodes_near(self, x, z, radius):
        cx, cz = int(math.floor(x / NODE_CELL)), int(math.floor(z / NODE_CELL))
        r = int(math.ceil(radius / NODE_CELL))
        for ix in range(cx - r, cx + r + 1):
            for iz in range(cz - r, cz + r + 1):
                yield from self.node_coarse.get((ix, iz), ())

    def nearest_node(self, pos, max_dy=1.5, max_dist=None):
        best, bd = -1, 1e9
        radius = NODE_CELL
        while True:
            for i in self.nodes_near(pos[0], pos[2], radius):
                x, y, z = self.nodes[i]
                if abs(y - pos[1]) > max_dy:
                    continue
                dd = math.hypot(x - pos[0], z - pos[2])
                if dd < bd:
                    best, bd = i, dd
            if bd <= radius or radius > 4000 or (max_dist is not None and radius >= max_dist):
                return best, bd
            radius *= 2

    def nav_edge(self, a, b, width, kind="walk"):
        if a == b or a < 0 or b < 0:
            return
        self.edges.append((a, b, round(float(width), 2), EDGE_KINDS[kind]))

    def link(self, pos, kind="street", max_dist=14.0):
        n = self.nav_node(pos, kind)
        best, bd = -1, 1e9
        for i in self.nodes_near(pos[0], pos[2], max_dist):
            x, y, z = self.nodes[i]
            if i == n or abs(y - pos[1]) > 1.2:
                continue
            dd = math.hypot(x - pos[0], z - pos[2])
            if dd < bd:
                best, bd = i, dd
        if best >= 0 and bd < max_dist:
            self.nav_edge(n, best, 2.0)
        return n

    def add_wall_opening(self, p0, p1, half_width, extend=2.5):
        dx, dz = p1[0] - p0[0], p1[1] - p0[1]
        L = math.hypot(dx, dz)
        if L > 1e-6:
            ux, uz = dx / L, dz / L
            p0 = (p0[0] - ux * extend, p0[1] - uz * extend)
            p1 = (p1[0] + ux * extend, p1[1] + uz * extend)
        item = (float(p0[0]), float(p0[1]), float(p1[0]), float(p1[1]), float(half_width))
        self.wall_openings.append(item)
        if not hasattr(self, "opening_grid"):
            self.opening_grid = {}
        ax, az, bx, bz, hw = item
        for ix in range(int(math.floor((min(ax, bx) - hw) / STREET_CELL)), int(math.floor((max(ax, bx) + hw) / STREET_CELL)) + 1):
            for iz in range(int(math.floor((min(az, bz) - hw) / STREET_CELL)), int(math.floor((max(az, bz) + hw) / STREET_CELL)) + 1):
                self.opening_grid.setdefault((ix, iz), []).append(item)

    def point_in_opening(self, x, z, skip_street=None):
        grid = getattr(self, "opening_grid", None)
        if grid:
            cell = (int(math.floor(x / STREET_CELL)), int(math.floor(z / STREET_CELL)))
            for ax, az, bx, bz, hw in grid.get(cell, ()):
                dx, dz = bx - ax, bz - az
                ll = max(dx * dx + dz * dz, 1e-9)
                t = max(0.0, min(1.0, ((x - ax) * dx + (z - az) * dz) / ll))
                if math.hypot(x - (ax + t * dx), z - (az + t * dz)) <= hw:
                    return True
        for st in self.streets_near(x - 10.0, z - 10.0, x + 10.0, z + 10.0):
            if st is skip_street:
                continue
            hw = st.width * 0.5 + 1.0
            seg_a, seg_b = st.pts[:-1], st.pts[1:]
            sel = ((np.maximum(seg_a[:, 0], seg_b[:, 0]) >= x - hw) & (np.minimum(seg_a[:, 0], seg_b[:, 0]) <= x + hw)
                   & (np.maximum(seg_a[:, 1], seg_b[:, 1]) >= z - hw) & (np.minimum(seg_a[:, 1], seg_b[:, 1]) <= z + hw))
            if not np.any(sel):
                continue
            seg_a, seg_b = seg_a[sel], seg_b[sel]
            dx, dz = seg_b[:, 0] - seg_a[:, 0], seg_b[:, 1] - seg_a[:, 1]
            ll = np.maximum(dx * dx + dz * dz, 1e-9)
            t = np.clip(((x - seg_a[:, 0]) * dx + (z - seg_a[:, 1]) * dz) / ll, 0.0, 1.0)
            if float(np.hypot(x - (seg_a[:, 0] + t * dx), z - (seg_a[:, 1] + t * dz)).min()) <= hw:
                return True
        return False

    def weld(self, reach=12.0, rise=1.6):
        for lay in self.deferred_paving + self.deferred_walls:
            lay()
        self.deferred_paving.clear()
        self.deferred_walls.clear()
        self._link_doors()
        degree = [0] * len(self.nodes)
        linked = set()
        for a, b, _, _ in self.edges:
            degree[a] += 1
            degree[b] += 1
            linked.add((min(a, b), max(a, b)))
        for i in range(len(self.nodes)):
            if degree[i] > 1 or self.node_kind[i] in (NODE_KINDS["door"],):
                continue
            px, py, pz = self.nodes[i]
            cands = []
            for j in self.nodes_near(px, pz, reach):
                if j == i:
                    continue
                x, y, z = self.nodes[j]
                if abs(y - py) > rise:
                    continue
                dd = math.hypot(x - px, z - pz)
                if dd <= reach:
                    cands.append((dd, j))
            for dd, j in sorted(cands)[:3]:
                key = (min(i, j), max(i, j))
                if key in linked:
                    continue
                self.nav_edge(i, j, 2.5)
                linked.add(key)
                degree[i] += 1
                degree[j] += 1
                break
        adj = [[] for _ in self.nodes]
        for a, b, _, _ in self.edges:
            if 0 <= a < len(adj) and 0 <= b < len(adj):
                adj[a].append(b)
                adj[b].append(a)
        seen = [False] * len(self.nodes)
        stack = [i for i, k in enumerate(self.node_kind) if k == NODE_KINDS["street"]]
        for i in stack:
            seen[i] = True
        while stack:
            u = stack.pop()
            for v in adj[u]:
                if not seen[v]:
                    seen[v] = True
                    stack.append(v)
        for i, k in enumerate(self.node_kind):
            if seen[i] or k not in (NODE_KINDS["plaza"], NODE_KINDS["door"]):
                continue
            px, _, pz = self.nodes[i]
            best, bd = -1, 1e9
            for rad in (24.0, 64.0, 160.0):
                for j in self.nodes_near(px, pz, rad):
                    if not seen[j]:
                        continue
                    dd = math.hypot(self.nodes[j][0] - px, self.nodes[j][2] - pz)
                    if dd < bd:
                        best, bd = j, dd
                if best >= 0:
                    break
            if best >= 0:
                self.nav_edge(i, best, 2.0, "sidewalk")
                seen[i] = True
                stack = [i]
                while stack:
                    u = stack.pop()
                    for v in adj[u]:
                        if not seen[v]:
                            seen[v] = True
                            stack.append(v)
        from .yards import furnish_yards
        furnish_yards(self)

    def _outdoor_node(self, i):
        return i not in self.interior_nodes and self.node_kind[i] != NODE_KINDS["door"]

    def _link_doors(self):
        for node, street in self.door_links:
            px, py, pz = self.nodes[node]
            best = -1
            for reach in (DOOR_LINK_REACH, DOOR_LINK_FALLBACK):
                pool = list(street.nodes) if street is not None else []
                pool += list(self.nodes_near(px, pz, reach))
                best, bd = -1, reach
                for j in pool:
                    if j == node or not self._outdoor_node(j):
                        continue
                    x, y, z = self.nodes[j]
                    if abs(y - py) > DOOR_LINK_RISE:
                        continue
                    dd = math.hypot(x - px, z - pz)
                    if dd < bd:
                        best, bd = j, dd
                if best >= 0:
                    break
            if best < 0:
                pool = list(street.nodes) if street is not None else []
                pool += list(self.nodes_near(px, pz, 48.0))
                best, bd = -1, 48.0
                for j in pool:
                    if j == node or self.node_kind[j] not in (NODE_KINDS["street"], NODE_KINDS["plaza"]):
                        continue
                    x, _, z = self.nodes[j]
                    dd = math.hypot(x - px, z - pz)
                    if dd < bd:
                        best, bd = j, dd
            if best >= 0:
                self.nav_edge(node, best, 1.6, "sidewalk")
        self.door_links.clear()

    def spot(self, b, pos, yaw, floor, kind):
        self.records[b.name]["spots"].append([round(float(pos[0]), 3), round(float(pos[1]), 3), round(float(pos[2]), 3), round(float(yaw), 3),
                                               int(floor), kind])

    def door(self, b, outside, inside, node, floor):
        self.records[b.name]["doors"].append([round(float(v), 3) for v in (*outside, *inside)] + [int(floor)])
        self.door_nodes.setdefault(b.name, []).append(node)

    def wall_segment(self, p0, p1, bottom0, bottom1, top0, top1, direction, material="ashlar", thick=None, **_):
        thick = 0.6 if thick is None else thick
        p0, p1 = np.asarray(p0, np.float64), np.asarray(p1, np.float64)
        n = np.asarray(direction, np.float64)
        n = n / max(np.linalg.norm(n), 1e-9)
        q0, q1 = p0 + n * thick, p1 + n * thick
        m = self.structure
        m.quad(material, (q0[0], bottom0, q0[1]), (q1[0], bottom1, q1[1]), (q1[0], top1, q1[1]), (q0[0], top0, q0[1]), facing=(n[0], 0, n[1]))
        m.quad(material, (p1[0], bottom1, p1[1]), (p0[0], bottom0, p0[1]), (p0[0], top0, p0[1]), (p1[0], top1, p1[1]), facing=(-n[0], 0, -n[1]))
        m.quad(material, (p0[0], top0, p0[1]), (q0[0], top0, q0[1]), (q1[0], top1, q1[1]), (p1[0], top1, p1[1]), facing=(0, 1, 0))
        m.quad(material, (p0[0], bottom0, p0[1]), (q0[0], bottom0, q0[1]), (q0[0], top0, q0[1]), (p0[0], top0, p0[1]),
               facing=(p0[0] - p1[0], 0, p0[1] - p1[1]))
        m.quad(material, (q1[0], bottom1, q1[1]), (p1[0], bottom1, p1[1]), (p1[0], top1, p1[1]), (q1[0], top1, q1[1]),
               facing=(p1[0] - p0[0], 0, p1[1] - p0[1]))

    def collider_cylinder(self, x, y, z, r, h):
        if r > 0.45:
            return
        pts = [(x + math.cos(a) * r, z + math.sin(a) * r) for a in np.linspace(0, 2 * math.pi, 7)[:-1]]
        for i in range(6):
            a, b = pts[i], pts[(i + 1) % 6]
            self.collide.quad("iron", (a[0], y, a[1]), (b[0], y, b[1]), (b[0], y + h, b[1]), (a[0], y + h, a[1]),
                              facing=((a[0] + b[0]) / 2 - x, 0, (a[1] + b[1]) / 2 - z))

    def lead_door_to(self, door, foot):
        """Sends everyone who leaves the house by this door over the foot of its steps."""
        ways = [k for k in self.edges_at(door) if not self.interior_nodes.intersection(self.edges[k][:2])]
        if not ways:
            return
        node = self.nav_node(foot, "sidewalk")
        if node == door:
            return
        for k in ways:
            a, b, width, kind = self.edges[k]
            other = b if a == door else a
            if other != node:
                self.edges[k] = (node, other, width, kind)
        self.nav_edge(door, node, 1.6, "stairs")

    def edges_at(self, node):
        if self.edge_index is None:
            self.edge_index = {}
            for k, (a, b, _, _) in enumerate(self.edges):
                self.edge_index.setdefault(a, []).append(k)
                self.edge_index.setdefault(b, []).append(k)
        return self.edge_index.get(node, ())

    @staticmethod
    def _outward(outline, i):
        a, c = np.asarray(outline[i]), np.asarray(outline[(i + 1) % len(outline)])
        centre = np.mean(np.asarray(outline), axis=0)
        e = c - a
        nrm = np.array([e[1], -e[0]])
        if np.dot((a + c) / 2 - centre, nrm) < 0:
            nrm = -nrm
        return (nrm[0], 0, nrm[1])

    def building(self, name, x, z, yaw, bays_w, bays_d, floors, base_y, style, use, **kw):
        b = Building(name, x, z, yaw, bays_w, bays_d, floors, base_y, style, use, ground_at=self.terrain.height, **kw)
        self.records[name] = {"name": name, "use": use, "style": style, "spots": [], "doors": [], "floors": floors,
                              "outline": [[round(float(p[0]), 3), round(float(p[1]), 3)] for p in b.footprint()], "baseY": round(float(base_y), 3),
                              "roofY": round(float(base_y + b.top()), 3),
                              "storeys": [round(float(base_y + b.storey_base(k)), 3) for k in range(floors)]}
        if b.roof_access:
            self.records[name]["roofAccess"] = [[round(float(v), 3) for v in q] for q in b.roof_access_path()]
        self.buildings.append(b)
        self.add_footprint(b.footprint(0.3))
        self.building_footprints.append(self.footprints[-1])
        self.owner = len(self.buildings) - 1
        try:
            build(self, b)
        finally:
            self.owner = None
        return b

    def add_street(self, st):
        k = len(self.streets)
        self.streets.append(st)
        a, b = st.pts[:-1], st.pts[1:]
        reach = st.width / 2
        lo = np.floor((np.minimum(a, b) - reach) / STREET_CELL).astype(int)
        hi = np.floor((np.maximum(a, b) + reach) / STREET_CELL).astype(int)
        cells = set()
        for i in range(len(a)):
            for cx in range(lo[i, 0], hi[i, 0] + 1):
                for cz in range(lo[i, 1], hi[i, 1] + 1):
                    cells.add((cx, cz))
        for key in cells:
            self.street_grid.setdefault(key, []).append(k)

    def streets_near(self, x0, z0, x1, z1):
        found = set()
        for cx in range(int(math.floor(x0 / STREET_CELL)), int(math.floor(x1 / STREET_CELL)) + 1):
            for cz in range(int(math.floor(z0 / STREET_CELL)), int(math.floor(z1 / STREET_CELL)) + 1):
                found.update(self.street_grid.get((cx, cz), ()))
        return [self.streets[k] for k in sorted(found)]

    def add_footprint(self, fp):
        self.footprints.append(fp)
        k = len(self.footprints) - 1
        for key in _grid_keys(fp, FP_CELL):
            self.fp_grid.setdefault(key, []).append(k)

    def footprints_near(self, outline):
        seen = set()
        for key in _grid_keys(outline, FP_CELL):
            for k in self.fp_grid.get(key, ()):
                if k not in seen:
                    seen.add(k)
                    yield self.footprints[k]

    def add_obstacle(self, poly):
        poly = [(float(x), float(z)) for x, z in poly]
        self.obstacles.append(poly)
        k = len(self.obstacles) - 1
        for key in _grid_keys(poly, FP_CELL):
            self.obstacle_grid.setdefault(key, []).append(k)

    def add_corridor(self, p0, p1, half_width, trim=0.0):
        dx, dz = p1[0] - p0[0], p1[1] - p0[1]
        length = math.hypot(dx, dz)
        if length <= 2 * trim + 1e-6:
            return
        ux, uz = dx / length, dz / length
        a = (p0[0] + ux * trim, p0[1] + uz * trim)
        b = (p1[0] - ux * trim, p1[1] - uz * trim)
        nx, nz = -uz * half_width, ux * half_width
        self.add_obstacle([(a[0] + nx, a[1] + nz), (b[0] + nx, b[1] + nz), (b[0] - nx, b[1] - nz), (a[0] - nx, a[1] - nz)])

    def obstacles_at(self, point):
        x, z = point
        probe = [(x - 0.1, z - 0.1), (x + 0.1, z - 0.1), (x + 0.1, z + 0.1), (x - 0.1, z + 0.1)]
        for key in _grid_keys(probe, FP_CELL):
            for k in self.obstacle_grid.get(key, ()):
                if _polygons_overlap(probe, self.obstacles[k]):
                    yield self.obstacles[k]

    def obstructed(self, outline, ignored=()):
        seen = set()
        for key in _grid_keys(outline, FP_CELL):
            for k in self.obstacle_grid.get(key, ()):
                if k not in seen:
                    seen.add(k)
                    if id(self.obstacles[k]) not in ignored and _polygons_overlap(outline, self.obstacles[k]):
                        return True
        return False

    def overlaps(self, outline):
        for fp in self.footprints_near(outline):
            if _polygons_overlap(outline, fp):
                return True
        return False

    def link_roofs(self, a, b):
        self.roof_links.append((a, b))

    def finish_roofs(self):
        from .roofs import emit_parapets, link_pair
        for a, b in self.roof_links:
            link_pair(self, a, b)
        self.roof_links.clear()
        for idx in self.flat_roofs:
            self.owner = idx
            try:
                emit_parapets(self, self.buildings[idx])
            finally:
                self.owner = None
        self.flat_roofs.clear()

    def write(self):
        from .export import write_district
        from .town_walls import finish_walls
        finish_walls(self)
        self.finish_roofs()
        self._building_pois()
        return write_district(self)

    def _building_pois(self):
        kinds = {"tavern": "tavern", "workshop": "workshop", "shop": "workshop", "office": "workshop", "lab": "workshop", "mill": "workshop",
                 "market": "workshop", "factory": "factory", "foundry": "factory", "warehouse": "factory"}
        for index, record in enumerate(self.records.values()):
            kind = kinds.get(record["use"])
            if kind is None or not record["doors"] or not record["spots"]:
                continue
            door = record["doors"][0]
            yaw = math.atan2(door[3] - door[0], door[5] - door[2])
            self.poi(kind, door[:3], yaw, building=index)

    def ground_material(self, x, z, y, slope):
        if self.ground_rule is not None:
            return self.ground_rule(x, z, y, slope)
        return np.where(slope < 0.72, "rock", np.where(slope < 0.9, "dirt", "grass"))


def _grid_keys(poly, cell):
    xs = [p[0] for p in poly]
    zs = [p[1] for p in poly]
    for ix in range(int(math.floor(min(xs) / cell)), int(math.floor(max(xs) / cell)) + 1):
        for iz in range(int(math.floor(min(zs) / cell)), int(math.floor(max(zs) / cell)) + 1):
            yield ix, iz


def _polygons_overlap(a, b):
    for poly in (a, b):
        n = len(poly)
        for i in range(n):
            e = (poly[(i + 1) % n][0] - poly[i][0], poly[(i + 1) % n][1] - poly[i][1])
            axis = (-e[1], e[0])
            pa = [p[0] * axis[0] + p[1] * axis[1] for p in a]
            pb = [p[0] * axis[0] + p[1] * axis[1] for p in b]
            if max(pa) < min(pb) or max(pb) < min(pa):
                return False
    return True


def write_kit():
    tex = write_material_textures(TEX_DIR)
    count = 0
    for path, (style, name) in sorted(KIT_MODULES.items()):
        full = os.path.join(ASSETS, path)
        if (path in POLYHAVEN_PROTECTED or path in BLENDER_HERO_PROTECTED) and os.path.exists(full):
            continue
        if kit.is_hand_modelled(style, name):
            if not os.path.exists(full):
                raise FileNotFoundError(f"{path}: run its script in tools/blender/houses/ for {style}")
            continue
        if style == "collision":
            if name.startswith("stair_"):
                mesh = kit.stair_flights(int(name.split("_")[1]) / 10.0)[1]
            else:
                mesh = kit.stairwell_guard()
        else:
            mesh = kit_mesh(style, name)
        write_glb(full, mesh, TEX_DIR, tex)
        if style != "collision":
            fit_masonry.refit(full)
        count += 1
    return count
