"""Row houses along a street: lots of whole bays on one side, fronts on the street edge, ground floor level with the
street at the door, extra storeys below the street where the slope falls away behind the lot."""

import math

import numpy as np

from .buildings import fixed_hash
from .kit import BAY, GROUND, UPPER
from .terrain import point_in_polygon


def _clear_of_streets(d, outline, own, margin=0.4):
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


def frontage(d, street, side, s0, s1, style, uses, prefix, widths=(2, 3, 3, 4), depths=(3, 4), floors=(2, 3, 4), gap=0.6, shop_uses=("shop",),
             max_below=2, roof="gable", balconies=False, dormers=True, awning=None, sign=None, setback=0.0, hall=False):
    placed = []
    s = s0
    k = 0
    while s < s1:
        h = fixed_hash(prefix, k)
        bw = widths[h % len(widths)]
        bd = depths[(h >> 4) % len(depths)]
        nf = floors[(h >> 8) % len(floors)]
        use = uses[(h >> 12) % len(uses)]
        W = bw * BAY
        if s + W > s1:
            if bw > min(widths):
                k += 1
                continue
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
        while below < max_below and drop > (below + 1) * UPPER + 0.8:
            below += 1
        base = y - (0.0 if below == 0 else GROUND + (below - 1) * UPPER)
        outline = [(cx, cz), (cx + ax * W, cz + az * W), (cx + ax * W + nx * D, cz + az * W + nz * D), (cx + nx * D, cz + nz * D)]
        grown = [(px + (px - fx) * 0.0, pz) for px, pz in outline]
        if _clear_of_streets(d, grown, street) and not d.overlaps(_inflate(outline, 0.2)):
            door_bay = bw // 2
            d.building(f"{prefix}{k}", cx, cz, yaw, bw, bd, nf + below, base, style, use,
                       doors=[("front", door_bay, below)], shopfront=(use in shop_uses and below == 0), roof=roof, balconies=balconies,
                       dormers=dormers and nf + below >= 3, awning=awning if use in shop_uses else None,
                       sign=sign if use in ("shop", "tavern", "workshop") else None, chimneys=0 if hall else 1 + (h >> 16) % 2, hall=hall)
            placed.append((s, s + W))
            s += W + gap
        else:
            s += BAY
        k += 1
    return placed


def _inflate(outline, r):
    c = np.mean(np.array(outline), axis=0)
    out = []
    for p in outline:
        v = np.array(p) - c
        n = np.linalg.norm(v)
        out.append(tuple(c + v * (1 + r / max(n, 1e-6))))
    return out
