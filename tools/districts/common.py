"""Shared pieces of the district layouts: lamps along streets, trees, banners."""

import math

from mmworld.buildings import fixed_hash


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


def scatter_trees(d, region, count, tag, min_slope_y=None, avoid=(), kinds=None, shrubs=(), margin=2.8):
    x0, z0, x1, z1 = region
    placed = 0
    k = 0
    while placed < count and k < count * 34:
        h = fixed_hash(tag, k)
        x = x0 + (h % 10007) / 10007 * (x1 - x0)
        z = z0 + ((h >> 14) % 10007) / 10007 * (z1 - z0)
        k += 1
        if any(a[0] < x < a[2] and a[1] < z < a[3] for a in d.keep_clear) or any(a[0] < x < a[2] and a[1] < z < a[3] for a in avoid):
            continue
        if any(bool(wet(x, z)) for wet in d.wet):
            continue
        from mmworld.city import tree
        if not _near_street(d, x, z, margin) and not _in_building(d, x, z):
            kind = kinds[(h >> 16) % len(kinds)] if kinds else None
            tree(d, x, z, 0.85 + (h >> 20) % 5 * 0.12, kind=kind)
            placed += 1
        elif shrubs and not _near_street(d, x, z, 1.5) and not _in_building(d, x, z):
            sk = shrubs[(h >> 16) % len(shrubs)]
            sc = 0.85 + (h >> 20) % 5 * 0.12
            d.prop(sk, x, z, (h % 628) / 100.0, None, "deco", (sc, sc, sc))
            placed += 1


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
    probe = [(x - 2, z - 2), (x + 2, z - 2), (x + 2, z + 2), (x - 2, z + 2)]
    for fp in d.footprints_near(probe):
        xs = [p[0] for p in fp]
        zs = [p[1] for p in fp]
        if min(xs) - 2 < x < max(xs) + 2 and min(zs) - 2 < z < max(zs) + 2:
            return True
    return False


def landmark(d, name, x, z, yaw, bays_w, bays_d, floors, style, use, y=None, **kw):
    """A hand-placed building by its front-left corner; skipped (with a note) when it would cut a street or another house."""
    from mmworld.buildings import Building
    from mmworld.kit import BAY
    from mmworld.lots import _clear_of_streets, _inflate
    probe = Building(name, x, z, yaw, bays_w, bays_d, max(1, floors), 0.0, style, use)
    outline = [tuple(p) for p in probe.footprint()]
    if y is None:
        fx, fz = math.cos(yaw), -math.sin(yaw)
        y = round(float(d.terrain.height(x + fx * bays_w * BAY / 2, z + fz * bays_w * BAY / 2)), 2)
    if not _clear_of_streets(d, outline, None, margin=0.2) or d.overlaps(_inflate(outline, 0.2)):
        print(f"  {d.id}: {name} uebersprungen (Strasse oder Nachbarhaus)")
        return None
    return d.building(name, x, z, yaw, bays_w, bays_d, floors, y, style, use, **kw)


def water(d, poly, y):
    d.structure.poly("water", [(px, y, pz) for px, pz in poly], facing=(0, 1, 0))


def quay(d, a, b, top, bottom, toward, material="ashlar_dark"):
    """Vertical quay wall from a to b (x, z), its face toward the water side."""
    d.wall_segment(a, b, bottom, bottom, top, top, (-toward[0], -toward[1]), material, thick=0.8)


def cavern_ceiling(d, height_fn, material="rock_dark", bounds=(-330.0, -330.0, 330.0, 330.0), cell=6.0, tile_cells=48):
    """Cavern roof over bounds as a heightfield seen from below, split into tiles of tile_cells for culling."""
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
    """Iron stair head down into the undercity; the POI must follow the transit sites (plan.emit first)."""
    y = d.terrain.height(x, z) if y is None else y
    pad = [(x - 5, z - 5), (x + 5, z - 5), (x + 5, z + 5), (x - 5, z + 5)]
    d.terrain.grade_polygon(pad, y, margin=0.4, shoulder=5.0)
    d.structure.poly("iron", [(px, y + 0.03, pz) for px, pz in pad], facing=(0, 1, 0))
    d.instance("models/env/transit/lift_shaft.glb", (x, y, z), yaw, "solid")
    d.keep_clear.append((x - 7, z - 7, x + 7, z + 7))
    fx, fz = math.sin(yaw), math.cos(yaw)
    d.lamp(x + fx * 5 + math.cos(yaw) * 3, z + fz * 5 - math.sin(yaw) * 3, yaw, y)
    node = d.nav_node((x + fx * 5, y, z + fz * 5), "plaza")
    return node, (x + fx * 8, y, z + fz * 8)
