"""Upper-storey skybridges connecting tall buildings across streets, canals and courtyards."""

import math

from .buildings import fixed_hash


def _wall_point(b, tx, tz):
    cx, _, cz = b.world(b.W / 2, 0.0, -b.D / 2)
    dx, dz = tx - cx, tz - cz
    c, s = math.cos(b.yaw), math.sin(b.yaw)
    lx = dx * c - dz * s
    lz = dx * s + dz * c
    hx, hz = b.W * 0.5, b.D * 0.5
    if hx < 1e-3 or hz < 1e-3:
        return cx, cz
    sx = abs(lx) / hx
    sz = abs(lz) / hz
    if sx >= sz:
        px = hx if lx >= 0 else -hx
        pz = max(-hz + 1.4, min(hz - 1.4, lz / max(sx, 1e-4)))
    else:
        pz = hz if lz >= 0 else -hz
        px = max(-hx + 1.4, min(hx - 1.4, lx / max(sz, 1e-4)))
    wx, _, wz = b.world(b.W * 0.5 + px, 0.0, -b.D * 0.5 + pz)
    return wx, wz


def _emit_skybridge(d, p0, p1, y, style, covered):
    x0, z0 = p0
    x1, z1 = p1
    dx, dz = x1 - x0, z1 - z0
    L = math.hypot(dx, dz)
    if L < 4.0:
        return False
    ux, uz = dx / L, dz / L
    rx, rz = -uz, ux
    hw = 1.3
    iron = "iron" if style not in ("civic", "baroque", "science") else "ashlar_dark"
    deck_mat = "planks_dark" if style in ("slum", "harbor", "atoxic") else "ashlar"
    trim_mat = "brass" if style in ("science", "baroque", "civic", "atoxic") else "iron"
    roof_mat = "copper" if style in ("civic", "science", "baroque", "atoxic") else "slate"
    glow_mat = "glass_teal" if style in ("science", "atoxic") else "lamp_glow"

    m = d.structure
    col = d.collide
    p0a = (x0 - ux * 0.6, y, z0 - uz * 0.6)
    p1a = (x1 + ux * 0.6, y, z1 + uz * 0.6)
    a0 = (p0a[0] - rx * hw, y, p0a[2] - rz * hw)
    a1 = (p0a[0] + rx * hw, y, p0a[2] + rz * hw)
    b1 = (p1a[0] + rx * hw, y, p1a[2] + rz * hw)
    b0 = (p1a[0] - rx * hw, y, p1a[2] - rz * hw)
    m.quad(deck_mat, a0, a1, b1, b0, facing=(0, 1, 0))
    col.quad("ashlar", a0, a1, b1, b0, facing=(0, 1, 0))
    m.quad(iron, (a1[0], y - 0.42, a1[2]), (a0[0], y - 0.42, a0[2]), (b0[0], y - 0.42, b0[2]), (b1[0], y - 0.42, b1[2]), facing=(0, -1, 0))
    for sgn in (-1.0, 1.0):
        ox, oz = rx * hw * sgn, rz * hw * sgn
        m.segment_box(iron, (p0a[0] + ox, y - 0.2, p0a[2] + oz), (p1a[0] + ox, y - 0.2, p1a[2] + oz), 0.16, 0.42)
        m.segment_box(trim_mat, (p0a[0] + ox, y + 1.02, p0a[2] + oz), (p1a[0] + ox, y + 1.02, p1a[2] + oz), 0.1, 0.1)
        m.segment_box(iron, (p0a[0] + ox, y + 0.52, p0a[2] + oz), (p1a[0] + ox, y + 0.52, p1a[2] + oz), 0.08, 0.08)
        col.segment_box("ashlar", (p0a[0] + ox, y + 0.55, p0a[2] + oz), (p1a[0] + ox, y + 0.55, p1a[2] + oz), 0.14, 1.05)

    segs = 6
    dip = min(2.6, L * 0.17)
    for sgn in (-1.0, 1.0):
        ox, oz = rx * (hw - 0.12) * sgn, rz * (hw - 0.12) * sgn
        pts = []
        for k in range(segs + 1):
            t = k / segs
            arch = dip * (1.0 - 4.0 * (t - 0.5) * (t - 0.5))
            pts.append((x0 + dx * t + ox, y - 0.35 - (dip - arch), z0 + dz * t + oz))
        for k in range(segs):
            m.segment_box(iron, pts[k], pts[k + 1], 0.18, 0.24)
        for k in range(1, segs):
            px, py, pz = pts[k]
            m.segment_box(iron, (px, py, pz), (px, y - 0.2, pz), 0.12, 0.12)

    posts = max(2, int(L / 4.2))
    for k in range(posts + 1):
        t = k / posts
        px, pz = x0 + dx * t, z0 + dz * t
        for sgn in (-1.0, 1.0):
            ox, oz = rx * hw * sgn, rz * hw * sgn
            top_h = 2.85 if covered or k in (0, posts) else 1.15
            m.segment_box(iron, (px + ox, y, pz + oz), (px + ox, y + top_h, pz + oz), 0.12, 0.12)
        if covered or k in (0, posts):
            m.segment_box(trim_mat, (px - rx * hw, y + 2.85, pz - rz * hw), (px + rx * hw, y + 2.85, pz + rz * hw), 0.14, 0.16)
        if k == posts // 2 or k in (0, posts):
            for sgn in (-1.0, 1.0):
                ox, oz = rx * (hw + 0.14) * sgn, rz * (hw + 0.14) * sgn
                ly = y + (2.35 if covered or k in (0, posts) else 1.35)
                m.box(glow_mat, (px + ox - 0.14, ly - 0.16, pz + oz - 0.14), (px + ox + 0.14, ly + 0.16, pz + oz + 0.14))

    if covered:
        rise = 0.85
        for sgn in (-1.0, 1.0):
            e0 = (p0a[0] + rx * (hw + 0.22) * sgn, y + 2.85, p0a[2] + rz * (hw + 0.22) * sgn)
            e1 = (p1a[0] + rx * (hw + 0.22) * sgn, y + 2.85, p1a[2] + rz * (hw + 0.22) * sgn)
            r0 = (p0a[0], y + 2.85 + rise, p0a[2])
            r1 = (p1a[0], y + 2.85 + rise, p1a[2])
            m.quad(roof_mat, e0, e1, r1, r0, facing=(rx * sgn, 1.0, rz * sgn))

    n0 = d.nav_node((x0, y, z0), "sidewalk")
    n1 = d.nav_node((x1, y, z1), "sidewalk")
    d.nav_edge(n0, n1, 2.0, "walk")
    return True


def connect_skybridges(d):
    if d.id == "aussenbezirk":
        max_bridges = 18
        chance = 26
    else:
        max_bridges = 160
        chance = 58

    tall = [b for b in d.buildings if b.floors >= 4 and b.style != "rural"]
    if len(tall) < 2:
        return 0
    cell = 34.0
    grid = {}
    centres = []
    for idx, b in enumerate(tall):
        cx, _, cz = b.world(b.W / 2, 0.0, -b.D / 2)
        centres.append((cx, cz))
        grid.setdefault((int(math.floor(cx / cell)), int(math.floor(cz / cell))), []).append(idx)

    used = {}
    placed = []
    count = 0
    for i, a in enumerate(tall):
        if count >= max_bridges:
            break
        ax, az = centres[i]
        if math.hypot(ax, az) > 760.0:
            continue
        if used.get(i, 0) >= 2:
            continue
        gx, gz = int(math.floor(ax / cell)), int(math.floor(az / cell))
        best = []
        for ox in (-1, 0, 1):
            for oz in (-1, 0, 1):
                for j in grid.get((gx + ox, gz + oz), ()):
                    if j <= i or used.get(j, 0) >= 2:
                        continue
                    bx, bz = centres[j]
                    dist = math.hypot(bx - ax, bz - az)
                    if dist < 12.0 or dist > 38.0:
                        continue
                    best.append((dist, j))
        best.sort()
        for _, j in best[:3]:
            if count >= max_bridges or used.get(i, 0) >= 2:
                break
            b = tall[j]
            h = fixed_hash(d.id, "sky", a.name, b.name)
            if h % 100 >= chance:
                continue
            bx, bz = centres[j]
            p0 = _wall_point(a, bx, bz)
            p1 = _wall_point(b, ax, az)
            span = math.hypot(p1[0] - p0[0], p1[1] - p0[1])
            if span < 5.5 or span > 24.0:
                continue
            mx, mz = (p0[0] + p1[0]) * 0.5, (p0[1] + p1[1]) * 0.5
            if any(math.hypot(mx - px, mz - pz) < 12.0 for px, pz in placed):
                continue
            probe = [(mx - 1.2, mz - 1.2), (mx + 1.2, mz - 1.2), (mx + 1.2, mz + 1.2), (mx - 1.2, mz + 1.2)]
            if d.overlaps(probe):
                continue
            ground_mid = float(d.terrain.height(mx, mz))
            levels = []
            for ka in range(2, a.floors):
                ya = a.base_y + a.storey_base(ka)
                if ya < ground_mid + 5.8:
                    continue
                if ya < b.base_y + 4.5 or ya > b.base_y + b.top() - 1.2:
                    continue
                levels.append(ya)
            if not levels:
                continue
            pick = [levels[(h >> 8) % len(levels)]]
            if len(levels) >= 3 and (h >> 12) % 3 == 0:
                other = levels[-1] if pick[0] != levels[-1] else levels[0]
                if abs(other - pick[0]) >= 5.5:
                    pick.append(other)
            for idx_y, y_bridge in enumerate(pick):
                covered = ((h >> (16 + idx_y)) % 100) < 38
                if _emit_skybridge(d, p0, p1, y_bridge, a.style, covered):
                    count += 1
            used[i] = used.get(i, 0) + 1
            used[j] = used.get(j, 0) + 1
            placed.append((mx, mz))
    return count
