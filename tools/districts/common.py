"""Shared authored placement helpers for districts (lamps, banners, flora, curated groves, quays, water, cavern roof)."""

import math

from mmworld.city import tree


def lamps_along(d, street, spacing=18.0, side=1, offset=0.9, start=6.0):
    s = start
    k = 0
    while s < street.length - 3:
        x, y, z, t = street.point(s)
        nx, nz = -t[1], t[0]
        sd = side if k % 2 == 0 else -side
        px, pz = x + nx * (street.width / 2 - offset) * sd, z + nz * (street.width / 2 - offset) * sd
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
        d.prop("banner", x + nx * (street.width / 2 - 0.5) * sd, z + nz * (street.width / 2 - 0.5) * sd, math.atan2(t[0], t[1]), y, "deco")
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


def _near_street(d, x, z, margin):
    import numpy as np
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


def water(d, poly, y):
    d.structure.poly("water", [(px, y, pz) for px, pz in poly], facing=(0, 1, 0))


def quay(d, a, b, top, bottom, toward, material="ashlar_dark"):
    d.wall_segment(a, b, bottom, bottom, top, top, (-toward[0], -toward[1]), material, thick=0.8)


def cavern_ceiling(d, height_fn, material="rock_dark", bounds=(-280.0, -280.0, 280.0, 280.0), cell=8.0, tile_cells=48):
    import numpy as np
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
    node = d.nav_node((x + fx * 5, y, z + fz * 5), "plaza")
    return node, (x + fx * 8, y, z + fz * 8)
