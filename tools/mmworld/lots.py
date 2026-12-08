"""Curated street-frontage building placement (zero procedural randomization).

District authors pass explicit architectural building specs along a street; each house sits flush on the street
edge with its front door level with the street and clean collision clearance from neighbouring streets and buildings.
"""

import math

import numpy as np

from .kit import BAY, GROUND, UPPER
from .terrain import point_in_polygon


def _clear_of_streets(d, outline, own, margin=0.45):
    pts = np.array(outline + [((outline[i][0] + outline[(i + 1) % 4][0]) / 2, (outline[i][1] + outline[(i + 1) % 4][1]) / 2) for i in range(4)]
                   + [tuple(np.mean(np.array(outline), axis=0))])
    reach = margin + 1.0
    for st in d.streets_near(pts[:, 0].min() - reach, pts[:, 1].min() - reach, pts[:, 0].max() + reach, pts[:, 1].max() + reach):
        hw = st.width / 2 + margin
        seg_a, seg_b = st.pts[:-1], st.pts[1:]
        for p in pts:
            dx, dz = seg_b[:, 0] - seg_a[:, 0], seg_b[:, 1] - seg_a[:, 1]
            ll = np.maximum(dx * dx + dz * dz, 1e-9)
            t = np.clip(((p[0] - seg_a[:, 0]) * dx + (p[1] - seg_a[:, 1]) * dz) / ll, 0, 1)
            dist = np.hypot(p[0] - (seg_a[:, 0] + t * dx), p[1] - (seg_a[:, 1] + t * dz)).min()
            limit = hw - (0.9 if st is own else 0.0)
            if dist < limit:
                return False
    for poly, _, _ in d.plazas:
        if point_in_polygon(pts[:, 0], pts[:, 1], poly).any():
            return False
    for x0, z0, x1, z1 in d.keep_clear:
        if ((pts[:, 0] > x0) & (pts[:, 0] < x1) & (pts[:, 1] > z0) & (pts[:, 1] < z1)).any():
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
            )
            kw.update(extra)
            b = d.building(name, cx, cz, yaw, bw, bd, nf + below, base, style, use, **kw)
            placed.append(b)
            s += W + gap
        else:
            s += BAY
    return placed


def fill_row(d, street, side, s_start, s_end, pattern, prefix, gap=0.14, setback=0.12, max_below=2, default_roof="gable",
             balconies=False, dormers=True, awning=None, sign=None, arcade=False, shop_uses=("shop",), style_fn=None, height_boost=0):
    """Fills [s_start, s_end] along a street densely using an explicit repeating curated architectural pattern."""
    placed = []
    s = float(s_start)
    end = min(float(s_end), street.length - 1.5)
    k = 0
    n_pat = len(pattern)
    while s < end - 2 * BAY:
        raw = pattern[k % n_pat]
        if isinstance(raw, dict):
            bw, bd, nf = raw["bw"], raw["bd"], raw["floors"]
            style, use = raw["style"], raw["use"]
            crown = raw.get("crown")
            extra = {key: val for key, val in raw.items() if key not in ("bw", "bd", "floors", "style", "use", "crown", "name")}
        else:
            bw, bd, nf, style, use, crown = raw
            extra = {}
        # Deterministic vertical modulation (+0..+2 storeys) for jagged concept-art skyline rhythm
        nf = max(2, nf + height_boost + (2 if (k % 5 == 0) else (1 if (k % 3 == 1) else 0)))
        W = bw * BAY
        if s + W > end:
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
        if _clear_of_streets(d, outline, street, margin=0.25) and not d.overlaps(_inflate(outline, 0.08)):
            if style_fn is not None:
                style, crown = style_fn(fx, fz, style, crown, k)
            if crown is not None:
                keep_mod = 2 if crown == "stack" else 3
                if (k % keep_mod) != 0:
                    crown = None
            roof_kind = default_roof
            if default_roof == "gable" and nf >= 6 and (k % 3 == 1):
                roof_kind = "flat"
            door_bay = bw // 2
            kw = dict(
                doors=[("front", door_bay, below)],
                shopfront=(use in shop_uses and below == 0),
                roof=roof_kind,
                balconies=balconies,
                dormers=dormers and (nf + below >= 3),
                awning=awning if use in shop_uses else None,
                sign=sign if use in ("shop", "tavern", "workshop") else None,
                chimneys=1,
                crown=crown,
                arcade=arcade and below == 0,
            )
            kw.update(extra)
            b = d.building(f"{prefix}_{k}", cx, cz, yaw, bw, bd, nf + below, base, style, use, **kw)
            placed.append(b)
            s += W + gap
            k += 1
        else:
            s += BAY * 0.65
    return placed

