"""Curated street-frontage building placement (zero procedural randomization).

District authors pass explicit architectural building specs along a street; each house sits flush on the street
edge with its front door level with the street and clean collision clearance from neighbouring streets and buildings.
"""

import math

import numpy as np

from .kit import BAY, GROUND, UPPER
from .terrain import point_in_polygon

CLEAR_SAMPLE = 2.0
PLAZA_RIM = 1.0


def _sample_points(outline):
    c0, c1, c3 = (np.array(outline[i], np.float64) for i in (0, 1, 3))
    nu = max(2, int(math.ceil(np.linalg.norm(c1 - c0) / CLEAR_SAMPLE)) + 1)
    nv = max(2, int(math.ceil(np.linalg.norm(c3 - c0) / CLEAR_SAMPLE)) + 1)
    u, v = np.meshgrid(np.linspace(0.0, 1.0, nu), np.linspace(0.0, 1.0, nv))
    u, v = u.ravel()[:, None], v.ravel()[:, None]
    return c0 + u * (c1 - c0) + v * (c3 - c0)


def _clear_of_streets(d, outline, own, margin=0.45):
    if d.obstructed(outline):
        return False
    px0 = min(p[0] for p in outline)
    px1 = max(p[0] for p in outline)
    pz0 = min(p[1] for p in outline)
    pz1 = max(p[1] for p in outline)
    pts = None
    for x0, z0, x1, z1 in d.keep_clear:
        if px1 <= x0 or px0 >= x1 or pz1 <= z0 or pz0 >= z1:
            continue
        if pts is None:
            pts = _sample_points(outline)
        if ((pts[:, 0] > x0) & (pts[:, 0] < x1) & (pts[:, 1] > z0) & (pts[:, 1] < z1)).any():
            return False
    if pts is None:
        pts = _sample_points(outline)
    reach = margin + 1.0
    for st in d.streets_near(px0 - reach, pz0 - reach, px1 + reach, pz1 + reach):
        hw = st.width / 2 + margin
        seg_a, seg_b = st.pts[:-1], st.pts[1:]
        sel = ((np.maximum(seg_a[:, 0], seg_b[:, 0]) >= px0 - hw) & (np.minimum(seg_a[:, 0], seg_b[:, 0]) <= px1 + hw)
               & (np.maximum(seg_a[:, 1], seg_b[:, 1]) >= pz0 - hw) & (np.minimum(seg_a[:, 1], seg_b[:, 1]) <= pz1 + hw))
        if not np.any(sel):
            continue
        seg_a, seg_b = seg_a[sel], seg_b[sel]
        dx, dz = seg_b[:, 0] - seg_a[:, 0], seg_b[:, 1] - seg_a[:, 1]
        ll = np.maximum(dx * dx + dz * dz, 1e-9)
        px, pz = pts[:, 0:1], pts[:, 1:2]
        t = np.clip(((px - seg_a[:, 0]) * dx + (pz - seg_a[:, 1]) * dz) / ll, 0, 1)
        dist = np.hypot(px - (seg_a[:, 0] + t * dx), pz - (seg_a[:, 1] + t * dz)).min()
        limit = hw - (0.9 if st is own else 0.0)
        if dist < limit:
            return False
    for poly, _, _ in d.plazas:
        if px1 < min(p[0] for p in poly) or px0 > max(p[0] for p in poly) or pz1 < min(p[1] for p in poly) or pz0 > max(p[1] for p in poly):
            continue
        if point_in_polygon(pts[:, 0], pts[:, 1], poly).any():
            return False
        rim = np.asarray(_inflate(poly, PLAZA_RIM), np.float64)
        if point_in_polygon(rim[:, 0], rim[:, 1], outline).any():
            return False
    for wet in d.wet:
        if np.any(wet(pts[:, 0], pts[:, 1])):
            return False
    return True


def _inflate(outline, r):
    c = np.mean(np.array(outline), axis=0)
    out = []
    for p in outline:
        v = np.array(p) - c
        n = np.linalg.norm(v)
        out.append(tuple(c + v * (1 + r / max(n, 1e-6))))
    return out


def place_row(d, street, side, s_start, specs, prefix, gap=0.7, setback=0.2, max_below=2, default_roof="gable",
              balconies=False, dormers=True, awning=None, sign=None, arcade=False, shop_uses=("shop",)):
    """Places an explicit authored sequence of buildings along one side of a street.
    Each spec is a tuple: (bays_w, bays_d, floors, style, use, crown) or dict overriding any Building kwarg."""
    placed = []
    s = float(s_start)
    for k, raw in enumerate(specs):
        if isinstance(raw, dict):
            bw, bd, nf = raw["bw"], raw["bd"], raw["floors"]
            style, use = raw["style"], raw["use"]
            crown = raw.get("crown")
            extra = {key: val for key, val in raw.items() if key not in ("bw", "bd", "floors", "style", "use", "crown", "name")}
            name = raw.get("name", f"{prefix}_{k}")
        else:
            bw, bd, nf, style, use, crown = raw
            extra = {}
            name = f"{prefix}_{k}"
        W = bw * BAY
        if s + W > street.length - 1.5:
            break
        x, y, z, t = street.point(s + W / 2)
        nx, nz = -t[1] * side, t[0] * side
        fx, fz = x + nx * (street.width / 2 + setback), z + nz * (street.width / 2 + setback)
        yaw = math.atan2(-nx, -nz)
        ax, az = math.cos(yaw), -math.sin(yaw)
        cx, cz = fx - ax * W / 2, fz - az * W / 2
        D = bd * BAY
        back_x, back_z = fx + nx * D, fz + nz * D
        back_ground = d.terrain.natural_height(back_x, back_z)
        below = 0
        drop = y - back_ground
        while below < max_below and drop > (below + 1) * UPPER + 0.9:
            below += 1
        base = y - (0.0 if below == 0 else GROUND + (below - 1) * UPPER)
        outline = [(cx, cz), (cx + ax * W, cz + az * W), (cx + ax * W + nx * D, cz + az * W + nz * D), (cx + nx * D, cz + nz * D)]
        if _clear_of_streets(d, outline, street) and not d.overlaps(_inflate(outline, 0.25)):
            door_bay = bw // 2
            kw = dict(
                doors=[("front", door_bay, below)],
                shopfront=(use in shop_uses and below == 0),
                roof=default_roof,
                balconies=balconies,
                dormers=dormers and (nf + below >= 3),
                awning=awning if use in shop_uses else None,
                sign=sign if use in ("shop", "tavern", "workshop") else None,
                chimneys=1,
                crown=crown,
                arcade=arcade and below == 0,
                street=street,
            )
            kw.update(extra)
            b = d.building(name, cx, cz, yaw, bw, bd, nf + below, base, style, use, **kw)
            placed.append(b)
            s += W + gap
        else:
            s += BAY
    return placed


FLOOR_VARIATION = (-2, -1, 0, 0, 1, 2, 3)
DEPTH_VARIATION = (0, 1, 1, 2)
TERRACE_SHARE = 40
PITCHED_ROOFS = (("gable", 13), ("gable_front", 12), ("mansard", 9))
ALLEY_WIDTH = 3.2
ALLEY_CLEARANCE = 0.45
ALLEY_DEPTH = 115.0
ALLEY_MIN = 12.0
ALLEY_EVERY = (2, 2, 3)
ALLEY_MAX_GRADE = 0.16
BACK_ROW_START = 11.5
BACK_USES = ("workshop", "home", "warehouse", "home")
ROW_LINK_GAP = 0.9
DOOR_STEP = 0.3
DOORSTEP_DEPTH = 1.4
DOORSTEP_MISMATCH = 0.15


def _row_hash(prefix, k, salt=""):
    from .buildings import fixed_hash
    return fixed_hash(prefix, k, salt)


def _roof_for(default_roof, h, prev_roof, pitched_roofs):
    if default_roof == "flat":
        return "flat" if h % 100 < 82 else "gable"
    pick = h % 100
    acc = 100
    for kind, share in pitched_roofs:
        acc -= share
        if pick >= acc:
            return kind if kind != prev_roof else "flat"
    return "flat"


def _row_spec(raw):
    if isinstance(raw, dict):
        extra = {key: val for key, val in raw.items() if key not in ("bw", "bd", "floors", "style", "use", "crown", "name")}
        return raw["bw"], raw["bd"], raw["floors"], raw["style"], raw["use"], raw.get("crown"), extra
    bw, bd, nf, style, use, crown = raw
    return bw, bd, nf, style, use, crown, {}


def _row_slot(d, street, side, s, W, D, setback, max_below):
    """Lot of a house along the street, its floor level with the pavement (at the door where the street is steep)."""
    x, y, z, t = street.point(s + W / 2)
    nx, nz = -t[1] * side, t[0] * side
    fx, fz = x + nx * (street.width / 2 + setback), z + nz * (street.width / 2 + setback)
    yaw = math.atan2(-nx, -nz)
    ax, az = math.cos(yaw), -math.sin(yaw)
    cx, cz = fx - ax * W / 2, fz - az * W / 2
    door_offset = (int(round(W / BAY)) // 2 + 0.5) * BAY - W / 2
    door_level = street.point(s + W / 2 + door_offset * (ax * t[0] + az * t[1]))[1]
    if abs(door_level - y) > DOOR_STEP:
        y = door_level
    back_ground = d.terrain.natural_height(fx + nx * D, fz + nz * D)
    below = 0
    drop = y - back_ground
    while below < max_below and drop > (below + 1) * UPPER + 0.9:
        below += 1
    base = y - (0.0 if below == 0 else GROUND + (below - 1) * UPPER)
    outline = [(cx, cz), (cx + ax * W, cz + az * W), (cx + ax * W + nx * D, cz + az * W + nz * D), (cx + nx * D, cz + nz * D)]
    return cx, cz, yaw, base, below, outline


def _doorstep_level(d, street, outline, W, level):
    """Whether the ground before the front door belongs to its own street, or to a neighbouring one at the same height."""
    left, right, back = (np.asarray(outline[i], np.float64) for i in (0, 1, 3))
    door = left + (right - left) * (int(round(W / BAY)) // 2 + 0.5) * BAY / W
    step = door - (back - left) / np.linalg.norm(back - left) * DOORSTEP_DEPTH
    for st in d.streets_near(step[0], step[1], step[0], step[1]):
        if st is street:
            continue
        away = np.hypot(st.pts[:, 0] - step[0], st.pts[:, 1] - step[1])
        nearest = int(np.argmin(away))
        if away[nearest] < st.width / 2 + DOORSTEP_DEPTH and abs(float(st.y[nearest]) - level) > DOORSTEP_MISMATCH:
            return False
    return True


def _neighbours(prev, b):
    if prev is None:
        return False
    ends = [prev.footprint()[i] for i in range(4)]
    near = [b.footprint()[i] for i in range(4)]
    best = min(math.hypot(p[0] - q[0], p[1] - q[1]) for p in ends for q in near)
    return best < ROW_LINK_GAP


PARTY_WALL_INSET = 0.48


def _shrink(outline, r):
    p = [np.asarray(q, np.float64) for q in outline]
    u = (p[1] - p[0]) / max(np.linalg.norm(p[1] - p[0]), 1e-9)
    v = (p[3] - p[0]) / max(np.linalg.norm(p[3] - p[0]), 1e-9)
    return [tuple(p[0] + (u + v) * r), tuple(p[1] + (-u + v) * r), tuple(p[2] - (u + v) * r), tuple(p[3] + (u - v) * r)]


def fill_row(d, street, side, s_start, s_end, pattern, prefix, gap=0.04, setback=0.05, max_below=2, default_roof="gable",
             balconies=False, dormers=True, awning=None, sign=None, arcade=False, shop_uses=("shop",), style_fn=None, height_boost=0,
             courtyards=True, back_floors=(2, 5), alley_depth=1, floor_variation=FLOOR_VARIATION, pitched_roofs=PITCHED_ROOFS):
    """Fills [s_start, s_end] along a street densely with the curated pattern, varied per lot by a fixed hash of the row and
    lot index: storeys, depth and roof form change from house to house, level neighbours form walkable roof terraces, and
    every few lots a cobbled side alley leads into the block to a back row of workshops and homes facing it."""
    placed = []
    s = float(s_start)
    end = min(float(s_end), street.length - 1.5)
    k = 0
    n_pat = len(pattern)
    prev, prev_below = None, 0
    since_alley = 0
    next_alley = ALLEY_EVERY[_row_hash(prefix, 0, "alley") % len(ALLEY_EVERY)]
    while s < end - 2 * BAY:
        if courtyards and since_alley >= next_alley and s + ALLEY_WIDTH + 2 * ALLEY_CLEARANCE < end:
            slot = ALLEY_WIDTH + 2 * ALLEY_CLEARANCE
            alley = side_alley(d, street, side, s + slot / 2, f"{prefix}_g{k}")
            since_alley = 0
            next_alley = ALLEY_EVERY[_row_hash(prefix, k, "alley") % len(ALLEY_EVERY)]
            if alley is not None:
                placed += _back_rows(d, alley, pattern, f"{prefix}_h{k}", default_roof, back_floors, style_fn, alley_depth, floor_variation, pitched_roofs)
                s += slot
                prev = None
                continue
        h = _row_hash(prefix, k)
        bw, bd, nf, style, use, crown, extra = _row_spec(pattern[(k + (h >> 20) % 2) % n_pat])
        nf = max(2, nf + height_boost + floor_variation[h % len(floor_variation)])
        roof_kind = _roof_for(default_roof, h >> 8, prev.roof if prev else None, pitched_roofs)
        if prev is not None and prev.roof == "flat" and (h >> 24) % 100 < TERRACE_SHARE and "floors" not in extra:
            nf, roof_kind = prev.floors - prev_below, "flat"
        if prev is not None and (prev.style, prev.floors - prev_below, prev.roof, prev.bw) == (style, nf, roof_kind, bw):
            nf += 1
        W = bw * BAY
        if s + W > end:
            break
        built = None
        for depth in dict.fromkeys((bd + DEPTH_VARIATION[(h >> 12) % len(DEPTH_VARIATION)], bd, max(2, bd - 1))):
            D = depth * BAY
            cx, cz, yaw, base, below, outline = _row_slot(d, street, side, s, W, D, setback, max_below)
            if not (_clear_of_streets(d, outline, street, margin=0.22) and not d.overlaps(_shrink(outline, PARTY_WALL_INSET))):
                continue
            if not _doorstep_level(d, street, outline, W, base + (0.0 if below == 0 else GROUND + (below - 1) * UPPER)):
                print(f"  {prefix}_{k}: Haustuer laege auf einer hoeheren oder tieferen Nachbarstrasse")
                continue
            fx, fz = (outline[0][0] + outline[1][0]) / 2, (outline[0][1] + outline[1][1]) / 2
            row_style, row_crown = (style_fn(fx, fz, style, crown, k) if style_fn is not None else (style, crown))
            if row_crown is not None and (k % (2 if row_crown == "stack" else 3)) != 0:
                row_crown = None
            kw = dict(
                doors=[("front", bw // 2, below)],
                shopfront=(use in shop_uses and below == 0),
                roof=roof_kind,
                balconies=balconies,
                dormers=dormers and (nf + below >= 3),
                awning=awning if use in shop_uses else None,
                sign=sign if use in ("shop", "tavern", "workshop") else None,
                chimneys=1 + (h >> 18) % 2,
                crown=row_crown,
                arcade=arcade and below == 0,
                street=street,
                roof_props=1 + (h >> 16) % 2,
            )
            kw.update(extra)
            built = d.building(f"{prefix}_{k}", cx, cz, yaw, bw, depth, nf + below, base, row_style, use, **kw)
            break
        if built is None:
            s += BAY * 0.65
            prev = None
            continue
        if _neighbours(prev, built):
            d.link_roofs(prev, built)
        placed.append(built)
        prev, prev_below = built, below
        s += W + gap
        k += 1
        since_alley += 1
    return placed


def _alley_blocked(d, x, z, own, reach):
    for st in d.streets_near(x - reach - 8, z - reach - 8, x + reach + 8, z + reach + 8):
        if st is own:
            continue
        lim = st.width / 2 + reach
        pts = st.pts
        sel = (pts[:, 0] >= x - lim) & (pts[:, 0] <= x + lim) & (pts[:, 1] >= z - lim) & (pts[:, 1] <= z + lim)
        if np.any(sel) and float(np.hypot(pts[sel, 0] - x, pts[sel, 1] - z).min()) < lim:
            return True
    half = ALLEY_WIDTH / 2
    probe = [(x - half, z - half), (x + half, z - half), (x + half, z + half), (x - half, z + half)]
    if d.overlaps(probe):
        return True
    for poly, _, _ in d.plazas:
        xs = [p[0] for p in poly]
        zs = [p[1] for p in poly]
        if min(xs) <= x <= max(xs) and min(zs) <= z <= max(zs):
            if point_in_polygon(np.array([x]), np.array([z]), poly)[0]:
                return True
    for x0, z0, x1, z1 in d.keep_clear:
        if x0 - reach < x < x1 + reach and z0 - reach < z < z1 + reach:
            return True
    return any(bool(np.any(wet(np.array([x]), np.array([z])))) for wet in d.wet)


def side_alley(d, street, side, s_mid, name, width=ALLEY_WIDTH, depth=ALLEY_DEPTH):
    from .city import Street
    x, y, z, t = street.point(s_mid)
    nx, nz = -t[1] * side, t[0] * side
    start = (x + nx * (street.width / 2 - 0.3), z + nz * (street.width / 2 - 0.3))
    reach = width / 2 + ALLEY_CLEARANCE
    length = 0.0
    step = 2.0
    while length + step <= depth:
        px, pz = start[0] + nx * (length + step), start[1] + nz * (length + step)
        if length + step > street.width / 2 + reach and _alley_blocked(d, px, pz, street, reach):
            break
        ground = d.terrain.natural_height(px, pz)
        if abs(ground - y) > ALLEY_MAX_GRADE * (length + step) + 1.0:
            break
        length += step
    length -= 1.0
    if length < ALLEY_MIN:
        return None
    pts = [start, (start[0] + nx * length, start[1] + nz * length)]
    alley = Street(d, pts, width, material="cobble_dark", curb=None, walls=False, smooth=False, ends=(y, None), name=name, shoulder=1.5,
                   max_grade=ALLEY_MAX_GRADE)
    if alley.nodes and street.nodes:
        head = d.nodes[alley.nodes[0]]
        nearest = min(street.nodes, key=lambda n: math.hypot(d.nodes[n][0] - head[0], d.nodes[n][2] - head[2]))
        d.nav_edge(alley.nodes[0], nearest, width * 0.8, "street")
    if len(alley.nodes) >= 2:
        tail_idx = alley.nodes[-1]
        tail = d.nodes[tail_idx]
        own_set = set(alley.nodes)
        best, bd = -1, 16.0
        for cand in d.nodes_near(tail[0], tail[2], 16.0):
            if cand in own_set or d.node_kind[cand] not in (0, 1, 2):
                continue
            cx, cy, cz = d.nodes[cand]
            if abs(cy - tail[1]) > 2.2:
                continue
            dd = math.hypot(cx - tail[0], cz - tail[2])
            if dd < bd:
                best, bd = cand, dd
        if best >= 0:
            d.nav_edge(tail_idx, best, width * 0.8, "street")
    return alley


def _back_rows(d, alley, pattern, prefix, default_roof, back_floors, style_fn, alley_depth, floor_variation, pitched_roofs):
    lo, hi = back_floors
    back = []
    for k in range(4):
        h = _row_hash(prefix, k, "back")
        bw, _, nf, style, use, _, _ = _row_spec(pattern[(h >> 3) % len(pattern)])
        back.append((2 + (h >> 7) % 2, 3, max(lo, min(hi, nf - 3 + (h % 3))), style, BACK_USES[(h >> 11) % len(BACK_USES)], None))
    placed = []
    branch = alley_depth > 0 and alley.length > 44.0
    for side in (1, -1):
        placed += fill_row(d, alley, side, BACK_ROW_START, alley.length - 0.5, back if side > 0 else back[::-1], f"{prefix}{'ab'[side < 0]}",
                           default_roof=default_roof, max_below=1, courtyards=branch, style_fn=style_fn, dormers=False,
                           alley_depth=alley_depth - 1, floor_variation=floor_variation, pitched_roofs=pitched_roofs)
    return placed
