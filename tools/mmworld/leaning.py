"""Sets the small pieces of a district properly on sloping ground, once every street and base is laid.

What is only put down (benches, crates, carts, covers, litter) lies at the angle of the ground. What is built upright (lamps, trees,
kiosks) stays upright and is let in until its downhill edge meets the ground.
"""

import json
import math
import os
import struct

import numpy as np

from . import ASSETS

LYING = {
    "barrels", "bench", "bush_coastal", "bush_moss", "bush_wild", "cafe_table_set", "cargo_crate_stack", "cargo_handcart", "coal_heap_barrow",
    "crack_weeds", "crates", "dock_bollard_cluster", "flower_cart", "fungus_cluster", "gully_grate", "hay_wagon", "hedge_trimmed", "ladle_wagon",
    "litter_leaves", "litter_papers", "litter_straw", "lobster_pot_pile", "manhole_cover", "milk_churn_cart", "net_drying_rack",
    "planter_atoxic", "planter_baroque", "planter_botanical", "planter_iron", "royal_carriage", "rural_cart_well", "scarecrow_haystack",
    "scrap_heap_shrine", "steam_grate_vent", "tool_rack_workbench",
}
UPRIGHT = {
    "aether_brazier", "banner", "conifer", "crystal_lantern", "crystal_sampler_station", "cypress", "filter_mask_stand", "lamp_post",
    "laundry_line_posts", "market_stall_cluster", "mushroom_giant", "newspaper_kiosk", "noodle_stall", "notice_board", "park_pergola",
    "specimen_cabinet", "specimen_dome", "square_candelabra", "statue", "steam_boiler_unit", "street_clock_kiosk", "street_shrine",
    "telescope_stand", "tree_a", "tree_autumn", "tree_b", "tree_botanical", "tree_c", "tree_coastal", "tree_soot", "water_pump_fountain",
}
FOOT_HEIGHT = 0.35
SMALLEST_FOOT = 0.12
PROBES = (-1.0, 0.0, 1.0)
HEADROOM = 0.45
UNEVEN = 0.07
FEWEST_PROBES = 6
MOVED_AT_MOST = 0.45
STEEPEST_LEAN = 0.5
LEVEL_GRADE = 0.012
LEAN_STEP = 1.0 / 200.0


def _foot(glb, cache):
    """Extent of a piece near its base: x and z from, x and z to."""
    if glb not in cache:
        with open(os.path.join(ASSETS, glb), "rb") as f:
            raw = f.read()
        size = struct.unpack("<I", raw[12:16])[0]
        gltf, blob = json.loads(raw[20:20 + size]), raw[28 + size:]
        points = []
        for mesh in gltf["meshes"]:
            for prim in mesh["primitives"]:
                acc = gltf["accessors"][prim["attributes"]["POSITION"]]
                view = gltf["bufferViews"][acc["bufferView"]]
                stride = view.get("byteStride", 12) // 4
                values = np.frombuffer(blob, np.float32, (acc["count"] - 1) * stride + 3, view.get("byteOffset", 0) + acc.get("byteOffset", 0))
                points.append(np.lib.stride_tricks.as_strided(values, (acc["count"], 3), (stride * 4, 4)))
        points = np.concatenate(points)
        low = points[points[:, 1] < points[:, 1].min() + FOOT_HEIGHT]
        cache[glb] = (low[:, 0].min(), low[:, 2].min(), low[:, 0].max(), low[:, 2].max())
    return cache[glb]


def _slope(ground, x, y, z, yaw, foot):
    """The plane under a piece as (height at its origin, rise along x, rise along z), without kerbs and steps; None where there is none.
    A piece across a ledge touches ground on both sides but not in the middle: that is a step, no slope."""
    c, s = math.cos(yaw), math.sin(yaw)
    x0, z0, x1, z1 = foot
    mx, mz = (x0 + x1) / 2, (z0 + z1) / 2
    hx, hz = max((x1 - x0) / 2, SMALLEST_FOOT), max((z1 - z0) / 2, SMALLEST_FOOT)
    rows, heights = [], []
    for i in PROBES:
        for j in PROBES:
            px, pz = mx + hx * i, mz + hz * j
            dx, dz = px * c + pz * s, -px * s + pz * c
            rows.append((1.0, dx, dz))
            heights.append(ground.level(x + dx, z + dz, y + HEADROOM)[0])
    rows, heights = np.array(rows), np.array(heights)
    middle, under_middle = rows[len(rows) // 2], heights[len(rows) // 2]
    plane = np.linalg.lstsq(rows, heights, rcond=None)[0]
    off = np.abs(rows @ plane - heights)
    while off.max() > UNEVEN:
        keep = off < off.max()
        rows, heights = rows[keep], heights[keep]
        if len(rows) < FEWEST_PROBES or np.linalg.matrix_rank(rows, tol=1e-3) < 3:
            return None
        plane = np.linalg.lstsq(rows, heights, rcond=None)[0]
        off = np.abs(rows @ plane - heights)
    if abs(middle @ plane - under_middle) > UNEVEN:
        return None
    return plane


def _pitch_roll(yaw, gx, gz):
    """Turns about the piece's own x and z axis that lay it on a slope rising by (gx, gz)."""
    up = np.array([-gx, 1.0, -gz])
    up /= np.linalg.norm(up)
    c, s = math.cos(yaw), math.sin(yaw)
    side, ahead = c * up[0] - s * up[2], s * up[0] + c * up[2]
    return math.atan2(ahead, up[1]), math.asin(-side)


def settle_on_slopes(d, ground):
    """Fills d.leans with (pitch, roll) per instance number and lowers what stays upright."""
    feet, d.leans, sunk = {}, {}, 0
    for k, (glb, (x, y, z), yaw, layer, scale, owner, *rest) in enumerate(d.instances):
        kind = os.path.basename(glb)[:-len(".glb")].removeprefix("prop_")
        if owner is not None or kind not in LYING and kind not in UPRIGHT:
            continue
        x0, z0, x1, z1 = _foot(glb, feet)
        foot = (x0 * scale[0], z0 * scale[2], x1 * scale[0], z1 * scale[2])
        plane = _slope(ground, x, y, z, yaw, foot)
        if plane is None:
            continue
        level, gx, gz = plane
        if math.hypot(gx, gz) < LEVEL_GRADE or math.hypot(gx, gz) > STEEPEST_LEAN or abs(level - y) > MOVED_AT_MOST:
            continue
        if kind in LYING:
            d.leans[k] = _pitch_roll(yaw, gx, gz)
        else:
            c, s = math.cos(yaw), math.sin(yaw)
            corners = [(px * c + pz * s, -px * s + pz * c) for px in (foot[0], foot[2]) for pz in (foot[1], foot[3])]
            level = min(y, level + min(gx * dx + gz * dz for dx, dz in corners))
            sunk += 1
        d.instances[k] = (glb, (x, float(level), z), yaw, layer, scale, owner, *rest)
    print(f"  {d.id}: am Hang {len(d.leans)} Stuecke geneigt, {sunk} eingelassen")


def packed(lean):
    return tuple(max(-127, min(127, round(angle / LEAN_STEP))) for angle in lean)
