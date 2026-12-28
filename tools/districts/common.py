"""Shared authored placement helpers for districts (lamps, banners, flora, curated groves, quays, water, cavern roof)."""

import functools
import json
import math
import os
import struct

import numpy as np

from mmworld.city import tree
from mmworld.stages import Stages
from mmworld.terrain import point_in_polygon

MONUMENT_STREET_GAP = 1.2
MONUMENT_PAD = 1.0
MONUMENT_SEARCH_STEP = 4.0
MONUMENT_SEARCH_REACH = 260.0
MONUMENT_SEARCH_DIRECTIONS = 16
CLIP_SPACING = 4.0
FOOTBRIDGE_SHARES = (0.45, 0.5, 0.4, 0.55, 0.35, 0.6, 0.3, 0.65)
STAIR_STOREY = 3.5
STAIR_CLEARANCE = 3.0
PLAZA_LINK_REACH = 20.0
LINK_MAX_GRADE = 0.26
LINK_MIN_RUN = 4.0
FORECOURT_DEPTH = 26.0
SQUARE_BORDER = 5.0
PLAZA_EDGE_DROP = 0.5
WALL_GATE_REACH = 10.0
WALL_GATE_LAP = 2.5
WALL_STREET_GAP = 6.0
TOWER_GATE_GAP = 45.0
CONNECTOR_REACH = 220.0
BRIDGE_AT_STREET = 7.0
ARCH_JUNCTION_GAP = 13.0
VIGNETTE_SPACING = 13.0
VIGNETTE_MIN_STREET = 24.0
VIGNETTE_DOOR_GAP = 2.6
VIGNETTE_PROP_GAP = 0.25
VIGNETTE_WALL_GAP = 0.15
SOLID_STREET_WIDTH = 8.0
PROP_SEARCH_CELL = 8.0
PROP_REACH = {
    "newspaper_kiosk": 1.2, "fountain_bench_ring": 2.4, "tool_rack_workbench": 1.3, "coal_heap_barrow": 1.3,
    "cargo_crate_stack": 1.3, "lobster_pot_pile": 1.3, "scrap_heap_shrine": 1.3, "laundry_line_posts": 2.5,
    "telescope_stand": 0.9, "specimen_cabinet": 1.1, "milk_churn_cart": 1.3, "scarecrow_haystack": 1.3,
    "crystal_sampler_station": 1.3, "filter_mask_stand": 1.1, "barrels": 0.8, "crates": 1.0, "bench": 0.9,
    "planter_baroque": 0.8, "planter_iron": 0.9, "planter_botanical": 0.9, "planter_atoxic": 1.0,
    "hedge_trimmed": 1.8, "bush_moss": 1.5, "bush_wild": 1.2, "bush_coastal": 1.4, "fungus_cluster": 1.1,
    "notice_board": 1.4, "lamp_post": 0.5, "banner": 0.5,
}
PROP_DEPTH = {
    "newspaper_kiosk": 2.1, "tool_rack_workbench": 1.3, "coal_heap_barrow": 1.9, "cargo_crate_stack": 1.6,
    "lobster_pot_pile": 1.7, "scrap_heap_shrine": 1.7, "laundry_line_posts": 1.0, "telescope_stand": 1.7,
    "specimen_cabinet": 1.2, "milk_churn_cart": 1.7, "scarecrow_haystack": 1.9, "crystal_sampler_station": 1.3,
    "filter_mask_stand": 0.9, "barrels": 1.3, "crates": 1.0, "bench": 0.6, "planter_baroque": 1.5,
    "planter_iron": 1.1, "planter_botanical": 1.7, "planter_atoxic": 1.9, "hedge_trimmed": 1.1,
    "bush_moss": 2.5, "fungus_cluster": 1.7,
}
UNLISTED_PROP_REACH = 1.6
SAME_PIECE_GAP = {
    "newspaper_kiosk": 150.0, "tool_rack_workbench": 60.0, "coal_heap_barrow": 55.0, "cargo_crate_stack": 45.0,
    "lobster_pot_pile": 55.0, "scrap_heap_shrine": 80.0, "laundry_line_posts": 45.0, "telescope_stand": 90.0,
    "specimen_cabinet": 90.0, "milk_churn_cart": 60.0, "scarecrow_haystack": 70.0, "crystal_sampler_station": 60.0,
    "filter_mask_stand": 80.0, "hedge_trimmed": 26.0,
}
OVERHEAD_PROPS = ("lantern_arch", "overhead_garland", "airship", "pipe_bridge", "neon_gateway")
VIGNETTES = {
    "imperial": (
        (("newspaper_kiosk", 0.0), ("planter_baroque", 2.3)),
        (("bench", 0.0), ("planter_baroque", -2.0), ("planter_baroque", 2.0)),
        (("barrels", 0.0), ("crates", 2.1)),
        (("hedge_trimmed", 0.0), ("bench", 3.0)),
        (("milk_churn_cart", 0.0), ("crates", 2.6)),
        (("coal_heap_barrow", 0.0),),
        (("telescope_stand", 0.0), ("bench", 2.1)),
        (("cargo_crate_stack", 0.0),),
    ),
    "industrial": (
        (("tool_rack_workbench", 0.0), ("barrels", 2.4)),
        (("coal_heap_barrow", 0.0), ("crates", 2.6)),
        (("bench", 0.0), ("planter_iron", 2.1)),
        (("cargo_crate_stack", 0.0), ("barrels", -2.4)),
        (("laundry_line_posts", 0.0),),
        (("crates", 0.0), ("barrels", 2.1)),
        (("scrap_heap_shrine", 0.0),),
    ),
    "harbor": (
        (("lobster_pot_pile", 0.0), ("barrels", 2.4)),
        (("cargo_crate_stack", 0.0), ("crates", 2.6)),
        (("bench", 0.0), ("lobster_pot_pile", 2.6)),
        (("barrels", 0.0), ("planter_iron", 2.0)),
        (("laundry_line_posts", 0.0),),
        (("tool_rack_workbench", 0.0), ("barrels", 2.4)),
        (("newspaper_kiosk", 0.0),),
    ),
    "deep": (
        (("scrap_heap_shrine", 0.0), ("barrels", 2.4)),
        (("laundry_line_posts", 0.0), ("crates", 3.8)),
        (("tool_rack_workbench", 0.0), ("scrap_heap_shrine", 2.9)),
        (("bench", 0.0), ("bush_moss", 2.7)),
        (("coal_heap_barrow", 0.0), ("barrels", 2.4)),
        (("crates", 0.0), ("barrels", 2.1)),
        (("filter_mask_stand", 0.0),),
        (("cargo_crate_stack", 0.0),),
    ),
    "science": (
        (("telescope_stand", 0.0), ("bench", 2.1)),
        (("specimen_cabinet", 0.0), ("planter_botanical", 2.3)),
        (("bench", 0.0), ("planter_botanical", -2.1), ("planter_botanical", 2.1)),
        (("hedge_trimmed", 0.0), ("telescope_stand", 3.0)),
        (("crystal_sampler_station", 0.0),),
        (("newspaper_kiosk", 0.0), ("bench", 2.4)),
        (("crates", 0.0), ("barrels", 2.1)),
        (("tool_rack_workbench", 0.0),),
    ),
    "rural": (
        (("milk_churn_cart", 0.0), ("barrels", 2.4)),
        (("scarecrow_haystack", 0.0), ("milk_churn_cart", 2.9)),
        (("laundry_line_posts", 0.0),),
        (("bench", 0.0), ("planter_baroque", 2.0)),
        (("crates", 0.0), ("barrels", 2.1)),
        (("tool_rack_workbench", 0.0),),
    ),
    "atoxic": (
        (("crystal_sampler_station", 0.0), ("planter_atoxic", 2.6)),
        (("filter_mask_stand", 0.0), ("crates", 2.4)),
        (("bench", 0.0), ("fungus_cluster", 2.3)),
        (("barrels", 0.0), ("crystal_sampler_station", 2.4)),
        (("cargo_crate_stack", 0.0),),
        (("tool_rack_workbench", 0.0), ("barrels", 2.4)),
        (("scrap_heap_shrine", 0.0),),
        (("crates", 0.0), ("barrels", 2.1)),
    ),
}


def _spot_clear(d, x, z, radius=1.6, skip_street=None, check_keep_clear=True):
    if check_keep_clear:
        for x0, z0, x1, z1 in d.keep_clear:
            if x0 - radius < x < x1 + radius and z0 - radius < z < z1 + radius:
                return False
    if any(bool(wet(x, z)) for wet in d.wet):
        return False
    for ox, oz in ((0.0, 0.0), (radius, 0.0), (-radius, 0.0), (0.0, radius), (0.0, -radius)):
        if d.point_in_opening(x + ox, z + oz, skip_street=skip_street):
            return False
    probe = [(x - radius, z - radius), (x + radius, z - radius), (x + radius, z + radius), (x - radius, z + radius)]
    for fp in d.footprints_near(probe):
        xs = [p[0] for p in fp]
        zs = [p[1] for p in fp]
        if min(xs) - radius < x < max(xs) + radius and min(zs) - radius < z < max(zs) + radius:
            return False
    return True


def lamps_along(d, street, spacing=18.0, side=1, offset=0.9, start=6.0):
    s = start
    k = 0
    while s < street.length - 3:
        x, y, z, t = street.point(s)
        nx, nz = -t[1], t[0]
        sd = side if k % 2 == 0 else -side
        px, pz = x + nx * (street.width / 2 - offset) * sd, z + nz * (street.width / 2 - offset) * sd
        if _spot_clear(d, px, pz, radius=0.9, skip_street=street):
            d.lamp(px, pz, math.atan2(-nx * sd, -nz * sd), y)
        s += spacing
        k += 1


def banners_along(d, street, spacing=24.0, start=10.0):
    s = start
    k = 0
    while s < street.length - 3:
        x, y, z, t = street.point(s)
        nx, nz = -t[1], t[0]
        sd = 1 if k % 2 == 0 else -1
        px, pz = x + nx * (street.width / 2 - 0.5) * sd, z + nz * (street.width / 2 - 0.5) * sd
        if _spot_clear(d, px, pz, radius=0.7, skip_street=street):
            d.prop("banner", px, pz, math.atan2(t[0], t[1]), y, "deco")
        s += spacing
        k += 1


def flora_along(d, street, kinds, spacing=22.0, offset=0.85, start=12.0, both=False):
    s = start
    k = 0
    while s < street.length - 4.0:
        x, y, z, t = street.point(s)
        nx, nz = -t[1], t[0]
        yaw = math.atan2(t[0], t[1])
        sides = (1, -1) if both else (1 if k % 2 == 0 else -1,)
        for sd in sides:
            px = x + nx * (street.width / 2 - offset) * sd
            pz = z + nz * (street.width / 2 - offset) * sd
            on_level = abs(float(d.terrain.height(px, pz)) - y) < PLAZA_EDGE_DROP
            if on_level and _spot_clear(d, px, pz, radius=1.1, skip_street=street):
                kind = kinds[(k + (0 if sd > 0 else 1)) % len(kinds)]
                d.prop(kind, px, pz, yaw, y, "deco")
        s += spacing
        k += 1


def plaza_planters(d, poly, y, kinds, inset=1.8, stride=1):
    cx = sum(p[0] for p in poly) / len(poly)
    cz = sum(p[1] for p in poly) / len(poly)
    for i in range(0, len(poly), max(1, stride)):
        px, pz = poly[i]
        dx, dz = cx - px, cz - pz
        ln = math.hypot(dx, dz) or 1.0
        qx, qz = px + dx / ln * inset, pz + dz / ln * inset
        yaw = math.atan2(dx, dz)
        level = abs(float(d.terrain.height(qx, qz)) - y) < PLAZA_EDGE_DROP
        landing = any(x0 < qx < x1 and z0 < qz < z1 for x0, z0, x1, z1 in d.keep_clear)
        if level and not landing and not _on_street(d, qx, qz) and not _in_building(d, qx, qz):
            d.beside_plaza.append(len(d.instances))
            d.prop(kinds[i % len(kinds)], qx, qz, yaw, y, "deco")


def place_grove(d, coords, kinds, shrubs=(), margin=3.2):
    """Places curated trees and shrubs at explicit authored (x, z, scale) coordinates, skipping streets/buildings/water."""
    for idx, item in enumerate(coords):
        x, z = float(item[0]), float(item[1])
        sc = float(item[2]) if len(item) > 2 else 1.0
        yaw = (idx * 1.17) % (2.0 * math.pi)
        if any(a[0] < x < a[2] and a[1] < z < a[3] for a in d.keep_clear):
            continue
        if any(bool(wet(x, z)) for wet in d.wet):
            continue
        if _in_building(d, x, z):
            continue
        if not _near_street(d, x, z, margin):
            tree(d, x, z, sc, kind=kinds[idx % len(kinds)], yaw=yaw)
        elif shrubs and not _near_street(d, x, z, 1.6):
            d.prop(shrubs[idx % len(shrubs)], x, z, yaw, None, "deco", (sc, sc, sc))


def ring_grove(cx, cz, r_inner, r_outer, count, phase=0.0):
    """Deterministic golden-angle curated belt of coordinates around a district."""
    out = []
    for k in range(count):
        f = (k + 0.5) / max(count, 1)
        r = r_inner + (r_outer - r_inner) * f
        a = phase + k * 2.399963229728653
        sc = 0.90 + (k % 4) * 0.12
        out.append((cx + math.cos(a) * r, cz + math.sin(a) * r, sc))
    return out


def footbridge_spot(d, street, reach, rise):
    """Point (x, y, z, tangent) of a street where a footbridge reaching to both house fronts misses their stairwells."""
    stairs = [q for record in d.records.values() for q in record.get("roofAccess", ())]
    spots = [street.point(street.length * share) for share in FOOTBRIDGE_SHARES]
    for x, y, z, t in spots:
        ends = [(x - t[1] * reach * side, z + t[0] * reach * side) for side in (-1, 1)]
        if not any(abs(q[1] - y - rise) < STAIR_STOREY and math.hypot(q[0] - ex, q[2] - ez) < STAIR_CLEARANCE for ex, ez in ends for q in stairs):
            return x, y, z, t
    return spots[0]


def _on_street(d, x, z):
    spot = np.array([x, z])
    for st in d.streets_near(x, z, x, z):
        start, leg = st.pts[:-1], np.diff(st.pts, axis=0)
        t = np.clip(((spot - start) * leg).sum(axis=1) / np.maximum((leg * leg).sum(axis=1), 1e-9), 0.0, 1.0)
        if np.linalg.norm(start + leg * t[:, None] - spot, axis=1).min() < st.width / 2:
            return True
    return False


def _near_street(d, x, z, margin):
    for st in d.streets_near(x - margin, z - margin, x + margin, z + margin):
        dist = np.hypot(st.pts[:, 0] - x, st.pts[:, 1] - z).min()
        if dist < st.width / 2 + margin:
            return True
    for poly, _, _ in d.plazas:
        xs = [p[0] for p in poly]
        zs = [p[1] for p in poly]
        if min(xs) - margin < x < max(xs) + margin and min(zs) - margin < z < max(zs) + margin:
            return True
    return False


def _in_building(d, x, z):
    probe = [(x - 2.2, z - 2.2), (x + 2.2, z - 2.2), (x + 2.2, z + 2.2), (x - 2.2, z + 2.2)]
    for fp in d.footprints_near(probe):
        xs = [p[0] for p in fp]
        zs = [p[1] for p in fp]
        if min(xs) - 2.2 < x < max(xs) + 2.2 and min(zs) - 2.2 < z < max(zs) + 2.2:
            return True
    return False


LANDMARK_SEARCH_RINGS = (6.0, 12.0, 18.0, 24.0, 30.0, 36.0, 44.0)
LANDMARK_SEARCH_DIRECTIONS = 8


def landmark(d, name, x, z, yaw, bays_w, bays_d, floors, style, use, y=None, **kw):
    """Places a named landmark house at its authored spot or, if a street or neighbour is in the way, at the nearest
    free spot on a fixed search spiral around it (same orientation, ground height taken at the new front door)."""
    from mmworld.buildings import Building
    from mmworld.kit import BAY
    from mmworld.lots import _clear_of_streets, _inflate
    candidates = [(0.0, 0.0)] + [(r * math.cos(2 * math.pi * k / LANDMARK_SEARCH_DIRECTIONS), r * math.sin(2 * math.pi * k / LANDMARK_SEARCH_DIRECTIONS))
                                 for r in LANDMARK_SEARCH_RINGS for k in range(LANDMARK_SEARCH_DIRECTIONS)]
    for dx, dz in candidates:
        px, pz = x + dx, z + dz
        probe = Building(name, px, pz, yaw, bays_w, bays_d, max(1, floors), 0.0, style, use)
        outline = [tuple(p) for p in probe.footprint()]
        if not _clear_of_streets(d, outline, None, margin=0.2) or d.overlaps(_inflate(outline, 0.2)):
            continue
        py = y
        if py is None or (dx, dz) != (0.0, 0.0):
            fx, fz = math.cos(yaw), -math.sin(yaw)
            py = round(float(d.terrain.height(px + fx * bays_w * BAY / 2, pz + fz * bays_w * BAY / 2)), 2)
        if (dx, dz) != (0.0, 0.0):
            print(f"  {d.id}: {name} um ({dx:.0f}, {dz:.0f}) m verschoben")
        return d.building(name, px, pz, yaw, bays_w, bays_d, floors, py, style, use, **kw)
    print(f"  {d.id}: {name} uebersprungen (Strasse oder Nachbarhaus)")
    return None


@functools.lru_cache(maxsize=None)
def prop_bounds(kind):
    """Bounds (min, max) of a placed prop: from its written glb (hand-modelled ones exist only there), else from its mesh."""
    from mmworld import ASSETS
    from mmworld.scene import BLENDER_HERO_PROTECTED, kit_path, prop_mesh
    rel = kit_path("any", f"prop_{kind}")
    if rel not in BLENDER_HERO_PROTECTED:
        import numpy as np
        pts = np.concatenate([np.asarray(p.pos, float).reshape(-1, 3) for p in prop_mesh(kind).parts.values() if p.idx])
        return tuple(pts.min(0)), tuple(pts.max(0))
    with open(os.path.join(ASSETS, rel), "rb") as f:
        raw = f.read()
    gltf = json.loads(raw[20:20 + struct.unpack("<I", raw[12:16])[0]])
    acc = [gltf["accessors"][p["attributes"]["POSITION"]] for m in gltf["meshes"] for p in m["primitives"]]
    return (tuple(min(a["min"][i] for a in acc) for i in range(3)), tuple(max(a["max"][i] for a in acc) for i in range(3)))


def prop_outline(kind, x, z, yaw, scale=(1.0, 1.0, 1.0), grow=0.0):
    lo, hi = prop_bounds(kind)
    c, s = math.cos(yaw), math.sin(yaw)
    x0, x1 = lo[0] * scale[0] - grow, hi[0] * scale[0] + grow
    z0, z1 = lo[2] * scale[2] - grow, hi[2] * scale[2] + grow
    return [(x + px * c + pz * s, z - px * s + pz * c) for px, pz in ((x0, z0), (x1, z0), (x1, z1), (x0, z1))]


def _keep_clear_outline(d, outline, margin):
    xs, zs = [p[0] for p in outline], [p[1] for p in outline]
    d.keep_clear.append((min(xs) - margin, min(zs) - margin, max(xs) + margin, max(zs) + margin))


def _yaw_to_street(d, x, z):
    best = None
    for st in d.streets_near(x - 60.0, z - 60.0, x + 60.0, z + 60.0):
        dx, dz = st.pts[:, 0] - x, st.pts[:, 1] - z
        gap = dx * dx + dz * dz
        k = int(gap.argmin())
        if best is None or gap[k] < best[0]:
            best = (gap[k], math.atan2(dx[k], dz[k]))
    return best[1] if best else 0.0


def monument(d, kind, x, z, yaw=None, scale=(1.0, 1.0, 1.0)):
    """Stands a monument on free ground at its authored spot or, if a street, square or neighbour is in the way, at the
    nearest free spot around it, levels the ground below it and keeps houses off. Without a yaw its front faces the
    nearest street. Call it after the streets are laid."""
    from mmworld.lots import _clear_of_streets
    spots = [(0.0, 0.0)]
    r = MONUMENT_SEARCH_STEP
    while r <= MONUMENT_SEARCH_REACH:
        for k in range(MONUMENT_SEARCH_DIRECTIONS):
            a = 2.0 * math.pi * k / MONUMENT_SEARCH_DIRECTIONS
            spots.append((r * math.sin(a), r * math.cos(a)))
        r += MONUMENT_SEARCH_STEP
    for dx, dz in spots:
        px, pz = x + dx, z + dz
        heading = _yaw_to_street(d, px, pz) if yaw is None else yaw
        outline = prop_outline(kind, px, pz, heading, scale, MONUMENT_PAD)
        if not _clear_of_streets(d, outline, None, margin=MONUMENT_STREET_GAP) or d.overlaps(outline):
            continue
        y = round(float(d.terrain.height(px, pz)), 2)
        d.terrain.grade_polygon(outline, y, margin=0.4, shoulder=4.0, under=0.0)
        _keep_clear_outline(d, outline, 0.5)
        d.add_footprint(outline)
        d.prop(kind, px, pz, heading, y, scale=scale)
        if (dx, dz) != (0.0, 0.0):
            print(f"  {d.id}: {kind} um ({dx:.0f}, {dz:.0f}) m verschoben")
        return px, y, pz
    raise ValueError(f"{d.id}: kein freier Platz fuer {kind} um ({x:.0f}, {z:.0f})")


def showpiece_square(d, kind, x, z, yaw, material="flagstone", rim="ashlar", forecourt=FORECOURT_DEPTH):
    """A signature building at the back of its own square, centred at (x, z) and facing yaw. Call it before the streets,
    which then end at the square. Returns (outline, height) for the square's furniture."""
    from mmworld.city import plaza
    lo, hi = prop_bounds(kind)
    half = (hi[0] - lo[0]) / 2 + SQUARE_BORDER
    back, front = lo[2] - SQUARE_BORDER, hi[2] + forecourt
    c, s = math.cos(yaw), math.sin(yaw)
    middle = (lo[0] + hi[0]) / 2

    def at(px, pz):
        return x + px * c + pz * s, z - px * s + pz * c

    outline = [at(middle - half, back), at(middle + half, back), at(middle + half, front), at(middle - half, front)]
    y = round(float(d.terrain.natural_height(*at(middle, front))) + 0.2, 2)
    plaza(d, outline, y, material=material, rim=rim)
    d.prop(kind, x, z, yaw, y)
    building = prop_outline(kind, x, z, yaw)
    d.add_footprint(building)
    _keep_clear_outline(d, building, 0.5)
    for side in (-1, 1):
        lx, lz = at(middle + side * half * 0.45, hi[2] + forecourt * 0.5)
        d.lamp(lx, lz, yaw, y)
    return outline, y


def _other_street_near(d, x, z, street):
    reach = ARCH_JUNCTION_GAP
    for other in d.streets_near(x - reach, z - reach, x + reach, z + reach):
        gap = (other.pts[:, 0] - x) ** 2 + (other.pts[:, 1] - z) ** 2
        if other is not street and gap.min() < reach * reach:
            return True
    return False


def arch_over_street(d, kind, streets, x, z, scale=(1.0, 1.0, 1.0)):
    """Stands a gateway across the street point closest to (x, z), its passage along the street, and keeps houses off its piers."""
    best = None
    for st in streets:
        s = 0.0
        while s <= st.length:
            px, py, pz, t = st.point(s)
            dist = math.hypot(px - x, pz - z)
            if (best is None or dist < best[0]) and not _other_street_near(d, px, pz, st):
                best = (dist, px, py, pz, t)
            s += st.spacing
    _, px, py, pz, t = best
    yaw = math.atan2(t[0], t[1])
    d.prop(kind, px, pz, yaw, py, scale=scale)
    _keep_clear_outline(d, prop_outline(kind, px, pz, yaw, scale), 0.5)
    return px, py, pz


def _crosses_water(d, a, b):
    n = max(2, int(math.hypot(b[0] - a[0], b[1] - a[1]) / 2.0))
    xs, zs = np.linspace(a[0], b[0], n), np.linspace(a[1], b[1], n)
    return any(bool(np.any(wet(xs, zs)[n // 6 + 1:])) for wet in d.wet)


def connect_bridge(d, end, inward, width, name, reach=CONNECTOR_REACH):
    """Lays the approach road from a bridge end (x, y, z) to the nearest street on its own bank."""
    from mmworld.city import Street
    ex, ey, ez = end
    best = None
    for st in d.streets_near(ex - reach, ez - reach, ex + reach, ez + reach):
        for (px, pz), py in zip(st.pts[::3], st.y[::3]):
            dist = math.hypot(px - ex, pz - ez)
            ahead = (px - ex) * inward[0] + (pz - ez) * inward[1]
            if dist > reach or ahead < 0.35 * dist or (best is not None and dist >= best[0]):
                continue
            if not _crosses_water(d, (ex, ez), (px, pz)):
                best = (dist, float(px), float(py), float(pz))
    if best is None:
        print(f"  {d.id}: {name} findet keine Strasse in {reach:.0f} m")
        return None
    dist, px, py, pz = best
    if dist < BRIDGE_AT_STREET:
        d.nav_edge(d.nav_node(end, "street"), d.nearest_node((px, py, pz), max_dy=3.0)[0], width * 0.8, "street")
        return None
    lead = min(8.0, dist * 0.3)
    pts = [(ex, ez), (ex + inward[0] * lead, ez + inward[1] * lead), (px, pz)]
    return Street(d, pts, width, name=name, ends=(ey, py), max_grade=0.12)


def road_bridge(d, a, b, width, kind="stone", name="Bruecke", reach=CONNECTOR_REACH, joined=(True, True), **kw):
    """A bridge whose joined ends lead into the street network over approach roads."""
    from mmworld.city import bridge
    bridge(d, a, b, width, kind, **kw)
    span = math.hypot(b[0] - a[0], b[2] - a[2])
    ux, uz = (b[0] - a[0]) / span, (b[2] - a[2]) / span
    x0, x1 = min(a[0], b[0]), max(a[0], b[0])
    z0, z1 = min(a[2], b[2]), max(a[2], b[2])
    d.keep_clear.append((x0 - width / 2 - 2.0, z0 - width / 2 - 2.0, x1 + width / 2 + 2.0, z1 + width / 2 + 2.0))
    ends = ((a, (-ux, -uz), f"{name}_a"), (b, (ux, uz), f"{name}_b"))
    roads = [connect_bridge(d, end, inward, width, label, reach) for (end, inward, label), wanted in zip(ends, joined) if wanted]
    return [road for road in roads if road is not None]


def gate_roads(d, gates, centre=(0.0, 0.0), width=8.5):
    """The road from every city gate to the nearest street inside the wall."""
    roads = []
    for k, (gx, gz, *_) in enumerate(gates):
        far = math.hypot(gx - centre[0], gz - centre[1])
        inward = ((centre[0] - gx) / far, (centre[1] - gz) / far)
        end = (gx + inward[0] * 4.0, float(d.terrain.height(gx + inward[0] * 4.0, gz + inward[1] * 4.0)), gz + inward[1] * 4.0)
        road = connect_bridge(d, end, inward, width, f"Torstrasse_{k}")
        roads += [road] if road is not None else []
    return roads


def water_gates(pts, bank_side, bank_y, scale):
    """Breaks a wall line where it crosses a waterway (bank_side changes its sign there) and stands a water gate square to
    the current in each gap. Returns the wall line, running through the gates' end towers, and the gate entries."""
    lo, hi = prop_bounds("river_gate")
    half = (hi[0] - lo[0]) / 2 * scale[0] - 4.0
    line, gates = [pts[0]], []
    for p0, p1 in zip(pts[:-1], pts[1:]):
        s0, s1 = float(bank_side(*p0)), float(bank_side(*p1))
        if s0 * s1 < 0.0:
            t0, t1 = 0.0, 1.0
            for _ in range(40):
                tm = (t0 + t1) / 2
                if float(bank_side(p0[0] + (p1[0] - p0[0]) * tm, p0[1] + (p1[1] - p0[1]) * tm)) * s0 > 0.0:
                    t0 = tm
                else:
                    t1 = tm
            x, z = p0[0] + (p1[0] - p0[0]) * t0, p0[1] + (p1[1] - p0[1]) * t0
            gx = float(bank_side(x + 0.5, z)) - float(bank_side(x - 0.5, z))
            gz = float(bank_side(x, z + 0.5)) - float(bank_side(x, z - 0.5))
            sign = 1.0 if s1 > 0.0 else -1.0
            ux, uz = sign * gx / math.hypot(gx, gz), sign * gz / math.hypot(gx, gz)
            while len(line) > 1 and math.hypot(line[-1][0] - x, line[-1][1] - z) < half + 12.0:
                line.pop()
            line += [(x - ux * half, z - uz * half), (x + ux * half, z + uz * half)]
            gates.append((x, z, math.atan2(-uz, ux), "river_gate", scale, bank_y))
        if not gates or math.hypot(p1[0] - gates[-1][0], p1[1] - gates[-1][1]) > half + 12.0:
            line.append(p1)
    return line, gates

def water(d, poly, y):
    d.structure.poly("water", [(px, y, pz) for px, pz in poly], facing=(0, 1, 0))


def quay(d, a, b, top, bottom, toward, material="ashlar_dark"):
    d.wall_segment(a, b, bottom, bottom, top, top, (-toward[0], -toward[1]), material, thick=0.8)


def cavern_ceiling(d, height_fn, material="rock_dark", bounds=(-280.0, -280.0, 280.0, 280.0), cell=8.0, tile_cells=48):
    from mmworld.mesh import Mesh
    from mmworld.textures import MATERIALS
    xs = np.arange(bounds[0], bounds[2] + cell * 0.5, cell)
    zs = np.arange(bounds[1], bounds[3] + cell * 0.5, cell)
    X, Z = np.meshgrid(xs, zs)
    Y = height_fn(X, Z)
    dx = np.gradient(Y, xs, axis=1)
    dz = np.gradient(Y, zs, axis=0)
    N = np.stack([dx, -np.ones_like(Y), dz], axis=-1)
    N = N / np.linalg.norm(N, axis=-1, keepdims=True)
    tile = MATERIALS[material]["tile"]
    for r0 in range(0, len(zs) - 1, tile_cells):
        for c0 in range(0, len(xs) - 1, tile_cells):
            r1, c1 = min(r0 + tile_cells, len(zs) - 1), min(c0 + tile_cells, len(xs) - 1)
            rows, cols = r1 - r0 + 1, c1 - c0 + 1
            pos = np.stack([X[r0:r1 + 1, c0:c1 + 1], Y[r0:r1 + 1, c0:c1 + 1], Z[r0:r1 + 1, c0:c1 + 1]], axis=-1).reshape(-1, 3)
            n = N[r0:r1 + 1, c0:c1 + 1].reshape(-1, 3)
            r, c = np.meshgrid(np.arange(rows - 1), np.arange(cols - 1), indexing="ij")
            a = (r * cols + c).reshape(-1)
            tris = np.stack([a, a + 1, a + cols + 1, a, a + cols + 1, a + cols], axis=-1).reshape(-1)
            uv = np.stack([pos[:, 0] / tile, pos[:, 2] / tile], axis=-1)
            m = Mesh()
            m.raw(material, pos.tolist(), n.tolist(), uv.tolist(), tris.tolist())
            d.extra_meshes.append(m)


def undercity_gate(d, x, z, yaw, y=None):
    y = d.terrain.height(x, z) if y is None else y
    pad = [(x - 5, z - 5), (x + 5, z - 5), (x + 5, z + 5), (x - 5, z + 5)]
    d.terrain.grade_polygon(pad, y, margin=0.5, shoulder=5.0, under=0.24)
    d.structure.poly("iron", [(px, y + 0.03, pz) for px, pz in pad], facing=(0, 1, 0))
    d.instance("models/env/transit/lift_shaft.glb", (x, y, z), yaw, "solid")
    d.keep_clear.append((x - 7, z - 7, x + 7, z + 7))
    fx, fz = math.sin(yaw), math.cos(yaw)
    d.lamp(x + fx * 5 + math.cos(yaw) * 3, z + fz * 5 - math.sin(yaw) * 3, yaw, y)
    d.poi("undercity", (x, y, z), yaw)
    node = d.nav_node((x + fx * 5, y, z + fz * 5), "plaza")
    return node, (x + fx * 8, y, z + fz * 8)


def organic_ring(cx, cz, r, n=48, wob1=0.075, wob2=0.045, ph1=0.3, ph2=1.4, sx=1.0, sz=1.0):
    pts = []
    for k in range(n + 1):
        a = 2.0 * math.pi * k / n
        dr = 1.0 + wob1 * math.sin(2.0 * a + ph1) + wob2 * math.cos(3.0 * a + ph2) + 0.02 * math.sin(5.0 * a - ph1)
        pts.append((cx + r * sx * dr * math.sin(a), cz + r * sz * dr * math.cos(a)))
    return pts


def organic_spoke(cx, cz, r0, r1, angle, bend=0.11, n=12, ph=0.0):
    pts = []
    for k in range(n):
        t = k / max(1, n - 1)
        r = r0 + (r1 - r0) * t
        a = angle + bend * math.sin(t * math.pi * 1.4 + ph)
        pts.append((cx + r * math.sin(a), cz + r * math.cos(a)))
    return pts


def poly_circle(cx, cz, rx, rz, n=12, wob=0.10, ph=0.0):
    return [
        (
            cx + rx * (1.0 + wob * math.sin(3.0 * 2.0 * math.pi * k / n + ph)) * math.sin(2.0 * math.pi * k / n),
            cz + rz * (1.0 + wob * math.cos(2.0 * 2.0 * math.pi * k / n - ph)) * math.cos(2.0 * math.pi * k / n),
        )
        for k in range(n)
    ]


PLAZA_OVERLAP = 3.0


def _inside(x, z, poly):
    """point_in_polygon for a single point, without building arrays."""
    inside = False
    ax, az = poly[-1]
    for bx, bz in poly:
        if (az > z) != (bz > z) and x < ax + (z - az) * (bx - ax) / (bz - az):
            inside = not inside
        ax, az = bx, bz
    return inside


def _plaza_level(d, x, z):
    """Height of the square a point lies on (its outer rim excepted, so streets still reach it), or None."""
    for poly, y, _ in d.plazas:
        cx, cz = sum(p[0] for p in poly) / len(poly), sum(p[1] for p in poly) / len(poly)
        reach = max(math.hypot(x - cx, z - cz), 1e-6)
        outward = 1.0 + PLAZA_OVERLAP / reach
        if _inside(cx + (x - cx) * outward, cz + (z - cz) * outward, poly):
            return float(y)
    return None


def _at_city_wall(d, x, z, reach):
    for (ax, az), (bx, bz), thick in d.city_walls:
        dx, dz = bx - ax, bz - az
        t = min(1.0, max(0.0, ((x - ax) * dx + (z - az) * dz) / (dx * dx + dz * dz)))
        if math.hypot(x - ax - dx * t, z - az - dz * t) < reach + thick / 2 + WALL_STREET_GAP:
            return True
    return False


def _climbable_stretches(d, pts, ends, width):
    """Splits a planned side street where two neighbouring crossings differ too much in height to link them by a street."""
    from mmworld.city import chaikin, resample, street_junctions
    line = np.asarray(resample(chaikin(pts, 2) if len(pts) > 2 else pts, 2.0), np.float64)
    cum = np.concatenate([[0.0], np.cumsum(np.hypot(*np.diff(line, axis=0).T))])
    total = float(cum[-1])
    fixed = [(s, level, half) for s, level, half, _, _ in street_junctions(d, line, width)]
    if ends[0] is not None:
        fixed = [(0.0, ends[0], 0.0)] + fixed
    if ends[1] is not None:
        fixed = fixed + [(total, ends[1], 0.0)]
    cuts = [(a[0], b[0]) for a, b in zip(fixed, fixed[1:])
            if abs(b[1] - a[1]) > LINK_MAX_GRADE * max(b[0] - b[2] - a[0] - a[2], LINK_MIN_RUN)]
    if not cuts:
        return [(pts, ends)]
    starts, stops = [0.0] + [c[1] for c in cuts], [c[0] for c in cuts] + [total]
    stretches = []
    for k, (start, stop) in enumerate(zip(starts, stops)):
        inner = line[(cum >= start - 1e-6) & (cum <= stop + 1e-6)]
        if len(inner) >= 2:
            level = (ends[0] if k == 0 else None, ends[1] if k == len(starts) - 1 else None)
            stretches.append(([(float(x), float(z)) for x, z in inner[::2]], level))
    return [q for q in stretches if len(q[0]) >= 2]


def _join_plaza(d, node):
    """Links the end of a street to the walking graph of the plaza it runs into."""
    x, y, z = d.nodes[node]
    reachable = [(math.hypot(d.nodes[n][0] - x, d.nodes[n][2] - z), n) for _, level, nodes in d.plazas if abs(level - y) < 1.0 for n in nodes]
    if reachable and min(reachable)[0] < PLAZA_LINK_REACH:
        d.nav_edge(node, min(reachable)[1], 3.0, "street")


def clipped_street(d, pts, width, name, inside_fn, material="cobble", max_grade=0.09, **kw):
    from mmworld.city import Street, chaikin, resample
    segs = []
    cur = []
    levels = [None]
    reach = width / 2 + 1.0
    ring = np.array([(0.0, 0.0), (reach, 0.0), (-reach, 0.0), (0.0, reach), (0.0, -reach)])
    for x, z in resample(chaikin(pts, 2) if len(pts) > 2 else pts, CLIP_SPACING):
        ok = bool(inside_fn(x, z)) and not _at_city_wall(d, x, z, width / 2) and not any(bool(np.any(wet(x + ring[:, 0], z + ring[:, 1]))) for wet in d.wet)
        level = _plaza_level(d, x, z) if ok else None
        if ok and level is None:
            cur.append((float(x), float(z)))
        else:
            if len(cur) >= 2:
                segs.append((cur, (levels[0], level)))
            cur = []
            levels[0] = level
    if len(cur) >= 2:
        segs.append((cur, (levels[0], None)))
    segs = [stretch for seg, ends in segs for stretch in _climbable_stretches(d, seg, ends, width)]
    out = []
    for idx, (seg, ends) in enumerate(segs):
        span = sum(math.hypot(seg[i + 1][0] - seg[i][0], seg[i + 1][1] - seg[i][1]) for i in range(len(seg) - 1))
        if span < 28.0:
            continue
        st = Street(d, seg, width, material=material, name=f"{name}_{idx}" if len(segs) > 1 else name, max_grade=max_grade,
                    ends=ends if ends != (None, None) else None, **kw)
        for level, node in ((ends[0], st.nodes[0]), (ends[1], st.nodes[-1])) if st.nodes else ():
            if level is not None:
                _join_plaza(d, node)
        out.append(st)
    return out


def build_perimeter_wall(d, pts, height=22.0, thick=6.5, material="ashlar", tower_spacing=240.0, gates=(),
                         tower_kind="city_wall_tower", gate_kind="city_wall_gatehouse", beacon_color=(1.0, 0.74, 0.38),
                         base_y_override=None):
    dist_acc = 0.0
    next_tower = tower_spacing * 0.45
    for p0, p1 in _open_at_gates(pts, gates, gate_kind):
        dx, dz = p1[0] - p0[0], p1[1] - p0[1]
        seg_len = math.hypot(dx, dz)
        if seg_len < 1.0:
            continue
        mx, mz = 0.5 * (p0[0] + p1[0]), 0.5 * (p0[1] + p1[1])
        near_gate = any(math.hypot(mx - gx, mz - gz) < TOWER_GATE_GAP for gx, gz, *_ in gates)
        y0 = float(d.terrain.natural_height(p0[0], p0[1])) if base_y_override is None else float(base_y_override)
        y1 = float(d.terrain.natural_height(p1[0], p1[1])) if base_y_override is None else float(base_y_override)
        nx, nz = -dz / seg_len, dx / seg_len
        d.city_walls.append((p0, p1, thick))
        d.wall_segment(p0, p1, y0 - 6.0, y1 - 6.0, y0 + height, y1 + height, (nx, nz), material=material, thick=thick)
        d.keep_clear.append((min(p0[0], p1[0]) - thick, min(p0[1], p1[1]) - thick, max(p0[0], p1[0]) + thick, max(p0[1], p1[1]) + thick))
        dist_acc += seg_len
        if dist_acc >= next_tower and not near_gate:
            ty = float(d.terrain.natural_height(mx, mz)) if base_y_override is None else float(base_y_override)
            yaw = math.atan2(dx, dz)
            d.prop(tower_kind, mx, mz, yaw, ty, "solid")
            d.light((mx, ty + 33.5, mz), 46.0, beacon_color, 2.8)
            d.keep_clear.append((mx - 10.0, mz - 10.0, mx + 10.0, mz + 10.0))
            next_tower = dist_acc + tower_spacing

    for gate in gates:
        gx, gz = gate[:2]
        kind, scale, gy = gate[3:6] if len(gate) > 3 else (gate_kind, (1.0, 1.0, 1.0), None)
        gyaw = gate[2] if len(gate) > 3 else _wall_yaw(pts, gx, gz)
        if gy is None:
            gy = float(d.terrain.height(gx, gz)) if base_y_override is None else float(base_y_override)
        d.prop(kind, gx, gz, gyaw, gy, "solid", scale=scale)
        d.light((gx, gy + 15.0, gz), 42.0, beacon_color, 3.2)
        _keep_clear_outline(d, prop_outline(kind, gx, gz, gyaw, scale), 2.0)


def _open_at_gates(pts, gates, gate_kind):
    """Wall runs between consecutive points with an opening as wide as the gatehouse wherever a gate stands in them."""
    runs = []
    for p0, p1 in zip(pts[:-1], pts[1:]):
        dx, dz = p1[0] - p0[0], p1[1] - p0[1]
        length = max(math.hypot(dx, dz), 1e-6)
        solid = [(0.0, length)]
        for gate in gates:
            along = ((gate[0] - p0[0]) * dx + (gate[1] - p0[1]) * dz) / length
            if abs((gate[0] - p0[0]) * dz - (gate[1] - p0[1]) * dx) / length > WALL_GATE_REACH:
                continue
            kind, scale = gate[3:5] if len(gate) > 3 else (gate_kind, (1.0, 1.0, 1.0))
            lo, hi = prop_bounds(kind)
            half = (hi[0] - lo[0]) / 2 * scale[0] - WALL_GATE_LAP
            solid = [run for a, b in solid for run in ((a, min(b, along - half)), (max(a, along + half), b)) if run[1] - run[0] > 1.0]
        runs += [((p0[0] + dx * a / length, p0[1] + dz * a / length), (p0[0] + dx * b / length, p0[1] + dz * b / length)) for a, b in solid]
    return runs


def _wall_yaw(pts, x, z):
    """Yaw that sets a gatehouse (long side = local X) into the wall run closest to (x, z)."""
    k = min(range(len(pts) - 1), key=lambda i: math.hypot((pts[i][0] + pts[i + 1][0]) / 2 - x, (pts[i][1] + pts[i + 1][1]) / 2 - z))
    dx, dz = pts[k + 1][0] - pts[k][0], pts[k + 1][1] - pts[k][1]
    return math.atan2(-dz, dx)


def _park_spot(d, x, z, radius):
    for ring in range(0, 7):
        for k in range(8 if ring else 1):
            a = 2.0 * math.pi * k / 8
            px, pz = x + ring * 5.0 * math.sin(a), z + ring * 5.0 * math.cos(a)
            if _spot_clear(d, px, pz, radius=radius, check_keep_clear=False) and _apart(d, px, pz, radius):
                return px, pz
    return None


def _apart(d, x, z, radius):
    return all(math.hypot(px - x, pz - z) > radius + pr for px, pz, pr in d.park_spots)


def furnish_park(d, cx, cz, rx, rz, tree_kinds, shrub_kinds, pergolas=3, gazebos=1, fountains=1, lamps=6):
    if not hasattr(d, "park_spots"):
        d.park_spots = []

    def place(kind, x, z, radius, yaw=0.0):
        spot = _park_spot(d, x, z, radius)
        if spot is None:
            return None
        d.park_spots.append((*spot, radius))
        return spot[0], d.prop(kind, *spot, yaw), spot[1]

    if gazebos > 0:
        spot = place("market_gazebo", cx, cz, 5.5)
        if spot is not None:
            d.light((spot[0], spot[1] + 4.2, spot[2]), 22.0, (1.0, 0.78, 0.45), 2.2)
    if fountains > 0:
        place("water_pump_fountain", cx + rx * 0.34, cz - rz * 0.22, 2.4)
    for k in range(pergolas):
        a = k * (2.0 * math.pi / max(1, pergolas)) + 0.5
        spot = place("park_pergola", cx + math.cos(a) * rx * 0.52, cz + math.sin(a) * rz * 0.52, 3.6, a + math.pi * 0.5)
        if spot is not None:
            place("bench", spot[0] + math.cos(a) * 5.0, spot[2] + math.sin(a) * 5.0, 1.1, a + math.pi)
    for k in range(lamps):
        a = k * (2.0 * math.pi / max(1, lamps)) + 0.2
        spot = _park_spot(d, cx + math.cos(a) * rx * 0.72, cz + math.sin(a) * rz * 0.72, 0.9)
        if spot is not None:
            d.lamp(*spot, a + math.pi)
            d.park_spots.append((*spot, 0.9))
    for k in range(42):
        f = 0.24 + 0.72 * ((k + 0.5) / 42.0)
        a = k * 2.399963229728653
        tx, tz = cx + math.cos(a) * rx * f, cz + math.sin(a) * rz * f
        sc = 0.92 + (k % 4) * 0.14
        if not _spot_clear(d, tx, tz, radius=1.8, check_keep_clear=False) or not _apart(d, tx, tz, 1.8):
            continue
        d.park_spots.append((tx, tz, 1.8))
        yaw = (k * 1.17) % (2.0 * math.pi)
        if k % 3 != 0:
            tree(d, tx, tz, sc, kind=tree_kinds[k % len(tree_kinds)], yaw=yaw)
        elif shrub_kinds:
            d.prop(shrub_kinds[k % len(shrub_kinds)], tx, tz, yaw, None, "deco", (sc, sc, sc))
    d.keep_clear.append((cx - rx, cz - rz, cx + rx, cz + rz))


PLAZA_LAMP_GAP = 14.0
PLAZA_LAMP_INSET = 1.8
PLAZA_LAMP_CLEARANCE = 3.0
CANDELABRA_GAP = 18.0
CANDELABRA_INSET = 7.0
CANDELABRA_CLEARANCE = 4.0


def _spots_along_edge(poly, gap, inset):
    """Evenly spaced places just inside every side of a square, facing its middle."""
    turn = sum(a[0] * b[1] - b[0] * a[1] for a, b in zip(poly, poly[1:] + poly[:1]))
    side = 1.0 if turn > 0 else -1.0
    for (ax, az), (bx, bz) in zip(poly, poly[1:] + poly[:1]):
        length = math.hypot(bx - ax, bz - az)
        if length < gap * 0.5:
            continue
        ux, uz = (bx - ax) / length, (bz - az) / length
        nx, nz = -uz * side, ux * side
        count = max(1, round(length / gap))
        for k in range(count):
            along = (k + 0.5) * length / count
            yield ax + ux * along + nx * inset, az + uz * along + nz * inset, math.atan2(nx, nz)


def _spots_inside(poly, gap, inset):
    """Rows along the longest side of a square, centred on it and at least `inset` from its edges."""
    (ax, az), (bx, bz) = max(zip(poly, poly[1:] + poly[:1]), key=lambda side: math.dist(*side))
    length = math.hypot(bx - ax, bz - az)
    ux, uz = (bx - ax) / length, (bz - az) / length
    along = [x * ux + z * uz for x, z in poly]
    across = [z * ux - x * uz for x, z in poly]
    rows = []
    for values in (along, across):
        middle, half = (min(values) + max(values)) / 2, (max(values) - min(values)) / 2 - inset
        count = max(0, math.floor(2 * half / gap)) + 1 if half > 0 else 0
        rows.append([middle + (k - (count - 1) / 2) * gap for k in range(count)])
    for s in rows[0]:
        for t in rows[1]:
            x, z = s * ux - t * uz, s * uz + t * ux
            sides = zip(poly, poly[1:] + poly[:1])
            if _inside(x, z, poly) and all(_segment_distance(x, z, a, b) >= inset for a, b in sides):
                yield x, z


def _segment_distance(x, z, a, b):
    dx, dz = b[0] - a[0], b[1] - a[1]
    t = min(1.0, max(0.0, ((x - a[0]) * dx + (z - a[1]) * dz) / max(dx * dx + dz * dz, 1e-9)))
    return math.hypot(x - a[0] - dx * t, z - a[1] - dz * t)


def furnish_plaza_life(d, poly, y, theme="imperial"):
    if len(poly) < 3:
        return
    cx = sum(p[0] for p in poly) / len(poly)
    cz = sum(p[1] for p in poly) / len(poly)
    existing = [(inst[1][0], inst[1][2]) for inst in d.instances if inst[5] is None and math.hypot(inst[1][0] - cx, inst[1][2] - cz) < 85.0]
    if theme == "imperial":
        items = ("fountain_bench_ring", "newspaper_kiosk", "cafe_table_set", "flower_cart", "market_stall_cluster", "bench", "street_shrine", "cafe_table_set")
        planters = ("planter_baroque", "hedge_trimmed")
    elif theme == "industrial":
        items = ("tool_rack_workbench", "coal_heap_barrow", "cargo_handcart", "steam_boiler_unit", "notice_board", "bench", "crates", "street_shrine")
        planters = ("planter_iron", "bush_moss")
    elif theme == "harbor":
        items = ("cargo_crate_stack", "lobster_pot_pile", "market_stall_cluster", "cargo_handcart", "cafe_table_set", "flower_cart", "dock_bollard_cluster", "bench")
        planters = ("bush_coastal", "planter_iron")
    elif theme == "deep":
        items = ("scrap_heap_shrine", "laundry_line_posts", "steam_boiler_unit", "cargo_handcart", "market_stall_cluster", "street_shrine", "notice_board", "bench")
        planters = ("bush_moss", "planter_iron")
    elif theme == "science":
        items = ("telescope_stand", "specimen_cabinet", "fountain_bench_ring", "cafe_table_set", "aether_brazier", "street_shrine", "bench", "flower_cart", "notice_board")
        planters = ("planter_botanical", "hedge_trimmed")
    elif theme == "rural":
        items = ("milk_churn_cart", "scarecrow_haystack", "fountain_bench_ring", "flower_cart", "market_stall_cluster", "rural_cart_well", "cafe_table_set", "bench", "cargo_handcart")
        planters = ("bush_wild", "planter_baroque")
    else:
        items = ("crystal_sampler_station", "filter_mask_stand", "aether_brazier", "street_shrine", "cargo_handcart", "steam_boiler_unit", "notice_board", "bench")
        planters = ("planter_atoxic", "fungus_cluster")

    stages = Stages(d.id)

    def free_plaza_spot(qx, qz, min_sep=4.6):
        if stages.occupied(qx, qz):
            return False
        if not _spot_clear(d, qx, qz, radius=2.2, check_keep_clear=True) or abs(float(d.terrain.height(qx, qz)) - y) > PLAZA_EDGE_DROP:
            return False
        for ex, ez in existing:
            if math.hypot(qx - ex, qz - ez) < min_sep:
                return False
        return True

    for lx, lz in _spots_inside(poly, CANDELABRA_GAP, CANDELABRA_INSET):
        if free_plaza_spot(lx, lz, CANDELABRA_CLEARANCE):
            d.candelabra(lx, lz, y)
            existing.append((lx, lz))

    for lx, lz, yaw in _spots_along_edge(poly, PLAZA_LAMP_GAP, PLAZA_LAMP_INSET):
        if free_plaza_spot(lx, lz, PLAZA_LAMP_CLEARANCE):
            d.lamp(lx, lz, yaw, y)
            existing.append((lx, lz))

    n = len(poly)
    for i in range(n):
        px, pz = poly[i]
        dx, dz = cx - px, cz - pz
        ln = math.hypot(dx, dz) or 1.0
        yaw = math.atan2(dx, dz)
        lx, lz = px + dx / ln * 2.2, pz + dz / ln * 2.2
        if i % 2 == 0 and free_plaza_spot(lx, lz, 3.0):
            d.lamp(lx, lz, yaw, y)
            existing.append((lx, lz))
        elif free_plaza_spot(lx, lz, 2.4):
            d.beside_plaza.append(len(d.instances))
            d.prop(planters[i % len(planters)], lx, lz, yaw, y, "deco")
            existing.append((lx, lz))
        if ln > 16.0:
            mx = cx + (px - cx) * 0.58
            mz = cz + (pz - cz) * 0.58
            if free_plaza_spot(mx, mz, 5.2):
                kind = items[i % len(items)]
                layer = "deco" if kind in ("notice_board", "steam_grate_vent") else "solid"
                d.prop(kind, mx, mz, yaw, y, layer)
                existing.append((mx, mz))
                if kind in ("cafe_table_set", "bench"):
                    d.poi("bench", (mx, y, mz), yaw)
                elif kind in ("market_stall_cluster", "flower_cart"):
                    d.poi("market", (mx + dx / ln * 1.8, y, mz + dz / ln * 1.8), yaw)
                elif kind == "street_shrine":
                    d.light((mx, y + 3.0, mz), 18.0, (1.0, 0.78, 0.42), 2.0)


class PlacedProps:
    def __init__(self, d):
        self.cells, self.pieces = {}, {}
        for glb, pos, *_ in d.instances:
            name = glb.rsplit("/", 1)[-1].removesuffix(".glb")
            if name.startswith("prop_") and name[5:] not in OVERHEAD_PROPS:
                self.add(name[5:], pos[0], pos[2])

    def add(self, kind, x, z):
        cell = (math.floor(x / PROP_SEARCH_CELL), math.floor(z / PROP_SEARCH_CELL))
        self.cells.setdefault(cell, []).append((x, z, PROP_REACH.get(kind, UNLISTED_PROP_REACH)))

        if kind in SAME_PIECE_GAP:
            self.pieces.setdefault(kind, []).append((x, z))

    def is_fresh(self, kind, x, z):
        gap = SAME_PIECE_GAP.get(kind, 0.0)
        return all(math.hypot(x - ox, z - oz) >= gap for ox, oz in self.pieces.get(kind, ()))

    def leaves_room(self, kind, x, z):
        reach = PROP_REACH[kind] + VIGNETTE_PROP_GAP
        cx, cz = math.floor(x / PROP_SEARCH_CELL), math.floor(z / PROP_SEARCH_CELL)
        return all(math.hypot(x - ox, z - oz) >= reach + other
                   for ix in (cx - 1, cx, cx + 1) for iz in (cz - 1, cz, cz + 1)
                   for ox, oz, other in self.cells.get((ix, iz), ()))


def dress_street_edges(d, streets, theme):
    placed = PlacedProps(d)
    stages = Stages(d.id)
    doors = {}
    for node in (n for nodes in d.door_nodes.values() for n in nodes):
        x, _, z = d.nodes[node]
        doors.setdefault((math.floor(x / PROP_SEARCH_CELL), math.floor(z / PROP_SEARCH_CELL)), []).append((x, z))

    def before_door(kind, x, z):
        cx, cz = math.floor(x / PROP_SEARCH_CELL), math.floor(z / PROP_SEARCH_CELL)
        return any(math.hypot(x - ox, z - oz) < PROP_REACH[kind] + VIGNETTE_DOOR_GAP
                   for ix in (cx - 1, cx, cx + 1) for iz in (cz - 1, cz, cz + 1) for ox, oz in doors.get((ix, iz), ()))

    count = 0
    for si, st in enumerate(streets):
        if st.length < VIGNETTE_MIN_STREET:
            continue
        layer = "solid" if st.width >= SOLID_STREET_WIDTH else "deco"
        for k in range(int((st.length - VIGNETTE_SPACING) // VIGNETTE_SPACING)):
            side = -1 if (si + k) % 2 == 0 else 1
            choices = VIGNETTES[theme]
            mx, _, mz, _ = st.point(VIGNETTE_SPACING * (k + 0.8))
            turn = (choices[(si * 3 + k + i) % len(choices)] for i in range(len(choices)))
            vignette = next((v for v in turn if all(placed.is_fresh(kind, mx, mz) for kind, _ in v)), ())
            for kind, along in vignette:
                x, y, z, t = st.point(VIGNETTE_SPACING * (k + 0.8) + along)
                nx, nz = -t[1] * side, t[0] * side
                inset = st.width * 0.5 - PROP_DEPTH[kind] * 0.5 - VIGNETTE_WALL_GAP
                px, pz = x + nx * inset, z + nz * inset
                level = abs(float(d.terrain.height(px, pz)) - y) < PLAZA_EDGE_DROP
                if not level or stages.occupied(px, pz) or before_door(kind, px, pz) or not placed.leaves_room(kind, px, pz):
                    continue
                if not _spot_clear(d, px, pz, radius=PROP_REACH[kind] * 0.7, skip_street=st):
                    continue
                d.prop(kind, px, pz, math.atan2(-nx, -nz), y, layer)
                placed.add(kind, px, pz)
                count += 1
    print(f"Strassenrand {theme}: {count} Dekorationen", flush=True)


def furnish_street_ambient(d, streets, theme="imperial", arch_every=78.0, accent_every=36.0):
    arches = 0
    accents = 0
    stages = Stages(d.id)
    for si, st in enumerate(streets):
        if st.length < 36.0:
            continue
        if st.width <= 12.0 and arches < 800:
            s = arch_every * 0.45
            k_a = 0
            while s < st.length - 16.0 and arches < 800:
                x, y, z, t = st.point(s)
                if not d.point_in_opening(x, z, skip_street=st) and not _in_building(d, x, z):
                    yaw = math.atan2(t[0], t[1])
                    scale_x = max(0.85, min(1.32, st.width / 8.8))
                    overhead = "overhead_garland" if (si + k_a) % 2 == 1 and theme in ("imperial", "harbor", "rural", "science") else "lantern_arch"
                    d.prop(overhead, x, z, yaw, y, "deco", scale=(scale_x, 1.0, 1.0))
                    if arches % 3 == 0:
                        col = (0.35, 0.95, 0.92) if theme in ("science", "atoxic") else (1.0, 0.72, 0.36)
                        d.light((x, y + 5.6, z), 24.0, col, 2.2)
                    arches += 1
                k_a += 1
                s += arch_every

        s = accent_every * 0.45
        k = 0
        while s < st.length - 12.0 and accents < 4000:
            x, y, z, t = st.point(s)
            nx, nz = -t[1], t[0]
            sd = 1 if (si + k) % 2 == 0 else -1
            px, pz = x + nx * (st.width * 0.5 - 0.95) * sd, z + nz * (st.width * 0.5 - 0.95) * sd
            yaw = math.atan2(-nx * sd, -nz * sd)
            if theme == "imperial":
                kind = ("street_clock_kiosk", "flower_cart", "cafe_table_set", "notice_board", "water_pump_fountain", "street_shrine", "steam_grate_vent")[(si + k) % 7]
            elif theme == "industrial":
                kind = ("steam_grate_vent", "steam_boiler_unit", "cargo_handcart", "notice_board", "dock_bollard_cluster", "street_shrine")[(si + k) % 6]
            elif theme == "harbor":
                kind = ("dock_bollard_cluster", "cargo_handcart", "flower_cart", "notice_board", "water_pump_fountain", "street_clock_kiosk", "cafe_table_set")[(si + k) % 7]
            elif theme == "deep":
                kind = ("steam_grate_vent", "steam_boiler_unit", "cargo_handcart", "notice_board", "water_pump_fountain", "street_shrine")[(si + k) % 6]
            elif theme == "science":
                kind = ("aether_brazier", "street_clock_kiosk", "cafe_table_set", "street_shrine", "notice_board", "water_pump_fountain")[(si + k) % 6]
            elif theme == "rural":
                kind = ("rural_cart_well", "flower_cart", "cargo_handcart", "notice_board", "water_pump_fountain", "bench")[(si + k) % 6]
            else:
                kind = ("aether_brazier", "steam_grate_vent", "steam_boiler_unit", "cargo_handcart", "street_shrine", "notice_board")[(si + k) % 6]

            layer = "deco" if kind in ("steam_grate_vent", "notice_board") else "solid"
            rad = 1.4 if layer == "deco" else 2.2
            if not stages.occupied(px, pz) and _spot_clear(d, px, pz, radius=rad, skip_street=st):
                d.prop(kind, px, pz, yaw, y, layer)
                if kind in ("steam_grate_vent", "steam_boiler_unit"):
                    d.vent((px, y + (4.8 if kind == "steam_boiler_unit" else 0.4), pz), 1.35)
                elif kind == "aether_brazier" and accents % 3 == 0:
                    d.light((px, y + 3.0, pz), 22.0, (0.35, 0.96, 0.90), 2.4)
                elif kind in ("street_clock_kiosk", "street_shrine") and accents % 4 == 0:
                    d.light((px, y + (7.2 if kind == "street_clock_kiosk" else 3.2), pz), 20.0, (1.0, 0.82, 0.48), 2.0)
                if kind in ("cafe_table_set", "bench") and accents % 3 == 0:
                    d.poi("bench", (px, y, pz), yaw)
                elif kind in ("flower_cart", "market_stall_cluster", "notice_board") and accents % 3 == 0:
                    d.poi("market", (px - nx * sd * 1.4, y, pz - nz * sd * 1.4), yaw)
                accents += 1
            k += 1
            s += accent_every

    dress_street_edges(d, streets, theme)

