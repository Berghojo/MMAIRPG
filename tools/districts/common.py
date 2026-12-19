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


def clipped_street(d, pts, width, name, inside_fn, material="cobble", max_grade=0.09, **kw):
    from mmworld.city import Street
    import numpy as np
    segs = []
    cur = []
    for x, z in pts:
        ok = bool(inside_fn(x, z)) and not any(bool(np.any(wet(np.array([x]), np.array([z])))) for wet in d.wet)
        if ok:
            cur.append((float(x), float(z)))
        else:
            if len(cur) >= 2:
                segs.append(cur)
            cur = []
    if len(cur) >= 2:
        segs.append(cur)
    out = []
    for idx, seg in enumerate(segs):
        span = sum(math.hypot(seg[i + 1][0] - seg[i][0], seg[i + 1][1] - seg[i][1]) for i in range(len(seg) - 1))
        if span < 28.0:
            continue
        st = Street(d, seg, width, material=material, name=f"{name}_{idx}" if len(segs) > 1 else name, max_grade=max_grade, **kw)
        out.append(st)
    return out


def build_perimeter_wall(d, pts, height=22.0, thick=6.5, material="ashlar", tower_spacing=240.0, gates=(),
                         tower_kind="city_wall_tower", gate_kind="city_wall_gatehouse", beacon_color=(1.0, 0.74, 0.38),
                         base_y_override=None):
    dist_acc = 0.0
    next_tower = tower_spacing * 0.45
    for k in range(len(pts) - 1):
        p0, p1 = pts[k], pts[k + 1]
        dx, dz = p1[0] - p0[0], p1[1] - p0[1]
        seg_len = math.hypot(dx, dz)
        if seg_len < 1.0:
            continue
        mx, mz = 0.5 * (p0[0] + p1[0]), 0.5 * (p0[1] + p1[1])
        near_gate = any(math.hypot(mx - gx, mz - gz) < 18.0 for gx, gz, *_ in gates)
        y0 = float(d.terrain.natural_height(p0[0], p0[1])) if base_y_override is None else float(base_y_override)
        y1 = float(d.terrain.natural_height(p1[0], p1[1])) if base_y_override is None else float(base_y_override)
        if not near_gate:
            nx, nz = -dz / seg_len, dx / seg_len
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

    for gx, gz, gyaw in gates:
        gy = float(d.terrain.height(gx, gz)) if base_y_override is None else float(base_y_override)
        d.prop(gate_kind, gx, gz, gyaw, gy, "solid")
        d.light((gx, gy + 15.0, gz), 42.0, beacon_color, 3.2)
        d.keep_clear.append((gx - 18.0, gz - 18.0, gx + 18.0, gz + 18.0))


def furnish_park(d, cx, cz, rx, rz, tree_kinds, shrub_kinds, pergolas=3, gazebos=1, fountains=1, lamps=6):
    d.keep_clear.append((cx - rx, cz - rz, cx + rx, cz + rz))
    if gazebos > 0:
        gy = round(float(d.terrain.height(cx, cz)), 2)
        d.prop("market_gazebo", cx, cz, 0.0, gy, "solid")
        d.light((cx, gy + 4.2, cz), 22.0, (1.0, 0.78, 0.45), 2.2)
    if fountains > 0:
        fx, fz = cx + rx * 0.34, cz - rz * 0.22
        fy = round(float(d.terrain.height(fx, fz)), 2)
        d.prop("water_pump_fountain", fx, fz, 0.0, fy, "solid")
    for k in range(pergolas):
        a = k * (2.0 * math.pi / max(1, pergolas)) + 0.5
        px, pz = cx + math.cos(a) * rx * 0.52, cz + math.sin(a) * rz * 0.52
        py = round(float(d.terrain.height(px, pz)), 2)
        d.prop("park_pergola", px, pz, a + math.pi * 0.5, py, "solid")
        d.prop("bench", px + math.cos(a) * 3.2, pz + math.sin(a) * 3.2, a + math.pi, py, "solid")
    for k in range(lamps):
        a = k * (2.0 * math.pi / max(1, lamps)) + 0.2
        lx, lz = cx + math.cos(a) * rx * 0.72, cz + math.sin(a) * rz * 0.72
        d.lamp(lx, lz, a + math.pi)
    coords = []
    for k in range(42):
        f = 0.24 + 0.72 * ((k + 0.5) / 42.0)
        a = k * 2.399963229728653
        tx, tz = cx + math.cos(a) * rx * f, cz + math.sin(a) * rz * f
        if math.hypot(tx - cx, tz - cz) < 10.0:
            continue
        coords.append((tx, tz, 0.92 + (k % 4) * 0.14))
    for idx, (tx, tz, sc) in enumerate(coords):
        if any(bool(wet(tx, tz)) for wet in d.wet):
            continue
        yaw = (idx * 1.17) % (2.0 * math.pi)
        if idx % 3 != 0:
            tree(d, tx, tz, sc, kind=tree_kinds[idx % len(tree_kinds)], yaw=yaw)
        elif shrub_kinds:
            d.prop(shrub_kinds[idx % len(shrub_kinds)], tx, tz, yaw, None, "deco", (sc, sc, sc))


def furnish_street_ambient(d, streets, theme="imperial", arch_every=115.0, accent_every=68.0):
    arches = 0
    accents = 0
    for si, st in enumerate(streets):
        if st.length < 48.0:
            continue
        if st.width <= 11.5 and si % 2 == 0 and arches < 160:
            s = arch_every * 0.55
            while s < st.length - 18.0 and arches < 160:
                x, y, z, t = st.point(s)
                yaw = math.atan2(t[0], t[1])
                scale_x = max(0.85, min(1.32, st.width / 8.8))
                d.prop("lantern_arch", x, z, yaw, y, "deco", scale=(scale_x, 1.0, 1.0))
                if arches % 2 == 0:
                    col = (0.35, 0.95, 0.92) if theme in ("science", "atoxic") else (1.0, 0.72, 0.36)
                    d.light((x, y + 5.6, z), 24.0, col, 2.2)
                arches += 1
                s += arch_every

        s = accent_every * 0.45
        k = 0
        while s < st.length - 14.0 and accents < 900:
            x, y, z, t = st.point(s)
            nx, nz = -t[1], t[0]
            sd = 1 if (si + k) % 2 == 0 else -1
            px, pz = x + nx * (st.width * 0.5 - 0.85) * sd, z + nz * (st.width * 0.5 - 0.85) * sd
            yaw = math.atan2(-nx * sd, -nz * sd)
            if theme == "imperial":
                kind = ("street_clock_kiosk", "notice_board", "water_pump_fountain", "steam_grate_vent")[(si + k) % 4]
            elif theme == "industrial":
                kind = ("steam_grate_vent", "steam_boiler_unit", "notice_board", "dock_bollard_cluster")[(si + k) % 4]
            elif theme == "harbor":
                kind = ("dock_bollard_cluster", "notice_board", "water_pump_fountain", "street_clock_kiosk")[(si + k) % 4]
            elif theme == "deep":
                kind = ("steam_grate_vent", "steam_boiler_unit", "notice_board", "water_pump_fountain")[(si + k) % 4]
            elif theme == "science":
                kind = ("aether_brazier", "street_clock_kiosk", "notice_board", "water_pump_fountain")[(si + k) % 4]
            elif theme == "rural":
                kind = ("rural_cart_well", "notice_board", "water_pump_fountain", "bench")[(si + k) % 4]
            else:
                kind = ("aether_brazier", "steam_grate_vent", "steam_boiler_unit", "notice_board")[(si + k) % 4]

            layer = "deco" if kind in ("steam_grate_vent", "notice_board") else "solid"
            blocked = False
            if layer == "solid":
                for ox, oz in ((0.0, 0.0), (1.8, 0.0), (-1.8, 0.0), (0.0, 1.8), (0.0, -1.8)):
                    if d.point_in_opening(px + ox, pz + oz, skip_street=st):
                        blocked = True
                        break
            if not blocked:
                d.prop(kind, px, pz, yaw, y, layer)
                if kind in ("steam_grate_vent", "steam_boiler_unit"):
                    d.vent((px, y + (4.8 if kind == "steam_boiler_unit" else 0.4), pz), 1.35)
                elif kind == "aether_brazier" and accents % 2 == 0:
                    d.light((px, y + 3.0, pz), 22.0, (0.35, 0.96, 0.90), 2.4)
                elif kind == "street_clock_kiosk" and accents % 3 == 0:
                    d.light((px, y + 7.2, pz), 20.0, (1.0, 0.82, 0.48), 2.0)
                accents += 1
            k += 1
            s += accent_every

