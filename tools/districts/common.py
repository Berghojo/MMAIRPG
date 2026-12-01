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


def scatter_trees(d, region, count, tag, min_slope_y=None, avoid=()):
    x0, z0, x1, z1 = region
    placed = 0
    k = 0
    while placed < count and k < count * 30:
        h = fixed_hash(tag, k)
        x = x0 + (h % 10007) / 10007 * (x1 - x0)
        z = z0 + ((h >> 14) % 10007) / 10007 * (z1 - z0)
        k += 1
        if any(a[0] < x < a[2] and a[1] < z < a[3] for a in d.keep_clear) or any(a[0] < x < a[2] and a[1] < z < a[3] for a in avoid):
            continue
        if _near_street(d, x, z, 4.0) or _in_building(d, x, z):
            continue
        from mmworld.city import tree
        tree(d, x, z, 0.8 + (h >> 20) % 5 * 0.12)
        placed += 1


def _near_street(d, x, z, margin):
    import numpy as np
    for st in d.streets:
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
    for fp in d.footprints:
        xs = [p[0] for p in fp]
        zs = [p[1] for p in fp]
        if min(xs) - 2 < x < max(xs) + 2 and min(zs) - 2 < z < max(zs) + 2:
            return True
    return False
