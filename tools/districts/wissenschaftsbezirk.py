"""Wissenschaftsbezirk: research, invention and insight (city_aetherhaven.png, panel 5).

Expanded 840 x 840 m 100% hand-authored academy metropolis: three crowned hill summits (Sternwartenhuegel
with the Aether Orrery, Akademiehuegel with the Aether Observatory, and Aetherhoehe with the Celestial
Armillary), linked by roofed iron sky-viaducts and surrounded by the dense Gelehrtenring and outer
university avenues packed with colonnaded laboratories, Tesla spires, conservatories, and botanical groves.
"""

import math

import numpy as np

from mmworld.city import Street, branch, bridge, edge_point, plaza, skybridge
from mmworld.lots import fill_row
from mmworld.scene import District
from mmworld.terrain import Terrain, fbm_2d, smoothstep
from mmworld.transit_sites import TransitPlan, station

from .common import banners_along, flora_along, lamps_along, landmark, place_grove, plaza_planters, ring_grove

BOUNDS = (-900.0, -900.0, 900.0, 900.0)
URBAN = (-820.0, -820.0, 820.0, 820.0)
CORE = (-260.0, -260.0, 260.0, 260.0)
SKYBRIDGE_FACADE_REACH = 0.3
HILL_A = (-40.0, -34.0, 44.0, 72.0)
HILL_B = (62.0, 42.0, 34.0, 62.0)
HILL_C = (-168.0, 168.0, 30.0, 72.0)
HILL_D = (340.0, -320.0, 36.0, 95.0)
HILL_E = (-380.0, -340.0, 32.0, 92.0)


def relief(X, Z):
    y = 4.0
    for cx, cz, hh, r in (HILL_A, HILL_B, HILL_C, HILL_D, HILL_E):
        y = y + hh * np.exp(-(((X - cx) ** 2 + (Z - cz) ** 2) / r ** 2) ** 1.4)
    rough = 2.0 * fbm_2d(X, Z, 90.0, 4, 71) + 0.55 * fbm_2d(X, Z, 20.0, 3, 73)
    ridge = 1.0 - np.abs(fbm_2d(X, Z, 190.0, 4, 75))
    far = 148.0 * smoothstep(820.0, 1080.0, np.hypot(X, Z)) * (0.45 + 0.85 * ridge * ridge)
    return y + rough + far


def _ground(x, z, y, slope):
    patch = fbm_2d(x, z, 23.0, 2, 11)
    return np.where(slope < 0.72, "rock", np.where(slope < 0.9, "dirt", np.where(patch > 0.45, "dirt", "grass")))


def _ring(cx, cz, r, n=10, phase=0.0):
    return [(cx + r * math.sin(phase + 2 * math.pi * k / n), cz + r * math.cos(phase + 2 * math.pi * k / n)) for k in range(n)]


def _loop(r, n=40, sx=1.04, sz=0.98):
    return [(r * sx * math.sin(2 * math.pi * k / n), r * sz * math.cos(2 * math.pi * k / n)) for k in range(n + 1)]


def _place_monument(d, kind, x, z, yaw=0.0, y=None, pad_r=6.8, scale=(1.0, 1.0, 1.0)):
    y = round(float(d.terrain.height(x, z)), 2) if y is None else y
    if pad_r > 0:
        d.terrain.grade_polygon([(x - pad_r, z - pad_r), (x + pad_r, z - pad_r), (x + pad_r, z + pad_r), (x - pad_r, z + pad_r)],
                                y, margin=0.4, shoulder=4.5, under=0.22)
        d.keep_clear.append((x - pad_r - 1.5, z - pad_r - 1.5, x + pad_r + 1.5, z + pad_r + 1.5))
    d.prop(kind, x, z, yaw, y, scale=scale)
    return y


def build():
    terrain = Terrain(relief, bounds=BOUNDS, urban=URBAN, core=CORE, margin=200.0, coarse=4.0)
    d = District("wissenschaftsbezirk", "WISSENSCHAFTSBEZIRK", "Forschung, Erfindung und Erkenntnis", terrain, BOUNDS,
                 fog=(0.60, 0.65, 0.70), fog_density=0.0014)
    d.ground_rule = _ground
    d.sun_dir = [0.42, 0.66, 0.62]
    d.sun_color = [2.75, 2.38, 1.90]
    d.ambient = [0.17, 0.17, 0.19]
    plan = TransitPlan(d)
    h = d.terrain.natural_height

    _, west_court = station(d, plan, "innenstadt", -142.0, 40.0, math.pi / 2, building_style="science")
    _, south_court = station(d, plan, "hafenviertel", 14.0, 144.0, math.pi, building_style="science")

    ax, az = HILL_A[0], HILL_A[1]
    bx, bz = HILL_B[0], HILL_B[1]
    cx, cz = HILL_C[0], HILL_C[1]
    dx_h, dz_h = HILL_D[0], HILL_D[1]
    ex_h, ez_h = HILL_E[0], HILL_E[1]
    top_a = round(float(h(ax, az)) + 0.3, 2)
    top_b = round(float(h(bx, bz)) + 0.3, 2)
    top_c = round(float(h(cx, cz)) + 0.3, 2)
    top_d = round(float(h(dx_h, dz_h)) + 0.3, 2)
    top_e = round(float(h(ex_h, ez_h)) + 0.3, 2)
    plaza(d, _ring(ax, az, 22.0, 12), top_a, rim="ashlar")
    plaza(d, _ring(bx, bz, 18.5, 10), top_b, rim="ashlar")
    plaza(d, _ring(cx, cz, 19.0, 10), top_c, rim="ashlar")
    plaza(d, _ring(dx_h, dz_h, 22.0, 12), top_d, rim="ashlar")
    plaza(d, _ring(ex_h, ez_h, 20.0, 10), top_e, rim="ashlar")

    d.prop("orrery", ax, az, 0.0, top_a, scale=(1.25, 1.25, 1.25))
    d.light((ax, top_a + 12.0, az), 44.0, (0.4, 0.95, 1.0), 3.6)
    d.poi("market", (ax + 6, top_a, az + 8), 0.0)
    for px, pz in _ring(ax, az, 12.5, 6, 0.5):
        yaw = math.atan2(ax - px, az - pz)
        d.prop("bench", px, pz, yaw, top_a)
        d.poi("bench", (px, top_a, pz), yaw)

    d.prop("aether_observatory", bx, bz, -0.55, top_b, scale=(1.38, 1.40, 1.38))
    d.keep_clear.append((bx - 17.5, bz - 17.5, bx + 17.5, bz + 17.5))
    d.light((bx, top_b + 54.0, bz), 72.0, (0.4, 0.95, 1.0), 4.2)

    d.prop("celestial_armillary", cx, cz, 0.3, top_c, scale=(1.25, 1.25, 1.25))
    d.keep_clear.append((cx - 10.5, cz - 10.5, cx + 10.5, cz + 10.5))
    d.light((cx, top_c + 18.0, cz), 46.0, (0.4, 0.92, 1.0), 3.6)

    d.prop("aether_observatory", dx_h, dz_h, 0.4, top_d, scale=(1.15, 1.18, 1.15))
    d.keep_clear.append((dx_h - 15.0, dz_h - 15.0, dx_h + 15.0, dz_h + 15.0))
    d.light((dx_h, top_d + 46.0, dz_h), 64.0, (0.4, 0.95, 1.0), 4.0)

    d.prop("orrery", ex_h, ez_h, 0.2, top_e, scale=(1.25, 1.25, 1.25))
    d.keep_clear.append((ex_h - 12.0, ez_h - 12.0, ex_h + 12.0, ez_h + 12.0))
    d.light((ex_h, top_e + 16.0, ez_h), 46.0, (0.4, 0.95, 1.0), 3.6)

    # Core valley avenues extended across the full 1800x1800 m metropolis
    allee = Street(d, [west_court[::2], (-100, 44), (-62, 46), (-24, 38), (6, 18), (24, -8), (54, -22),
                       (140, -30), (320, -28), (540, -26), (740, -24)], 11.5, name="Forschungsallee",
                   ends=(west_court[1], None), max_grade=0.07)
    hafen = branch(d, allee, (8, 18), [(18, 46), (16, 86), south_court[::2]], 9.5, name="Hafenstrasse")
    d.nav_edge(hafen.nodes[-1], d.nav_node(south_court, "plaza"), 4.0)
    d.nav_edge(allee.nodes[0], d.nav_node(west_court, "plaza"), 4.0)

    spiral = []
    for k in range(0, 37):
        th = 0.15 + k * 0.17
        r = 56.0 - (56.0 - 23.0) * k / 36.0
        spiral.append((ax + r * math.sin(th), az + r * math.cos(th)))
    s0 = edge_point(allee, (-37, 41), spiral[0])
    spiral_st = Street(d, [(s0[0], s0[2])] + spiral, 8.2, name="Spiralweg", max_grade=0.11, ends=(s0[1], top_a))

    l0 = edge_point(allee, (60, -24), (86, -10))
    labor = Street(d, [(l0[0], l0[2]), (86, -10), (102, 16), (100, 44), (86, 60), _ring(bx, bz, 19.0, 10)[1]], 8.2, name="Laborsteig",
                   max_grade=0.11, ends=(l0[1], top_b))

    # Summit sky-viaduct connecting Sternwartenhuegel and Akademiehuegel
    dx, dz = bx - ax, bz - az
    L = math.hypot(dx, dz)
    ux, uz = dx / L, dz / L
    p0 = (ax + ux * 21.0, top_a, az + uz * 21.0)
    p1 = (bx - ux * 18.0, top_b, bz - uz * 18.0)
    bridge(d, p0, p1, 5.0, "iron", roof=True, lamps=True)
    span = math.hypot(p1[0] - p0[0], p1[2] - p0[2])
    for k in range(int(span // 5) + 1):
        qx, qz = p0[0] + ux * k * 5, p0[2] + uz * k * 5
        d.keep_clear.append((qx - 6, qz - 6, qx + 6, qz + 6))

    # Inner & outer campus street network spanning 1800x1800 m
    north = Street(d, [(-740, -116), (-500, -116), (-260, -114), (-40, -110), (120, -106), (380, -102), (740, -96)],
                   9.5, name="Sternenweg")
    west_lane = branch(d, allee, (-104, 44), [(-112, 8), (-116, -32), (-108, -74)], 7.5, name="Kupferweg", end=(north, (-108, -114)),
                       max_grade=0.10)
    east_lane = branch(d, allee, (114, -28), [(118, -52), (114, -84)], 7.5, name="Messinggasse", end=(north, (114, -105)), max_grade=0.10)
    south_lane = branch(d, hafen, (17, 74), [(-64, 88), (-220, 86), (-460, 84), (-740, 82)], 8.5, name="Glaserweg", max_grade=0.10)
    east_low = branch(d, hafen, (17, 94), [(140, 98), (340, 94), (540, 90), (740, 88)], 8.5, name="Funkengasse", max_grade=0.10)

    ring_1 = Street(d, _loop(210.0, 36, 1.04, 0.98), 10.5, name="Gelehrtenring", max_grade=0.08)
    ring_2 = Street(d, _loop(375.0, 48, 1.04, 0.98), 10.0, name="Aetherring", max_grade=0.08)
    ring_3 = Street(d, _loop(555.0, 60, 1.04, 0.98), 9.5, name="Sternenring", max_grade=0.08)
    ring_4 = Street(d, _loop(735.0, 72, 1.03, 0.98), 9.0, name="Akademiewall", max_grade=0.08)
    rings = (ring_1, ring_2, ring_3, ring_4)

    bot_y = round(h(184, 186) + 0.2, 2)
    bot_plaza = _ring(184, 186, 22.0, 10)
    plaza(d, bot_plaza, bot_y, rim="ashlar")
    d.prop("glass_conservatory", 184, 186, 0.3, bot_y)
    d.keep_clear.append((174, 176, 194, 196))

    radials = [
        Street(d, [(14, 168), (14, 340), (14, 540), (14, 740)], 10.0, name="Suedliche Akademieallee", max_grade=0.08),
        Street(d, [(-10, -114), (-10, -320), (-10, -540), (-10, -740)], 10.0, name="Nordstern-Allee", max_grade=0.08),
        Street(d, [(-168, 190), (-168, 380), (-168, 560), (-168, 720)], 8.5, name="Aetherhoehe Sued", ends=(top_c, None), max_grade=0.10),
        Street(d, [(-168, 146), (-168, 40), (-168, -114), (-168, -320), (-168, -540), (-168, -710)], 8.5, name="Westcampus-Achse", max_grade=0.09),
        Street(d, [(154, -28), (154, 80), (168, 168)], 8.5, name="Gartenallee Ost", ends=(None, bot_y), max_grade=0.09),
        Street(d, [(154, -104), (154, -320), (154, -540), (154, -710)], 8.5, name="Sternwartenallee Ost", max_grade=0.09),
        Street(d, [(-196, 40), (-420, 40), (-740, 40)], 9.0, name="Westallee", max_grade=0.08),
        Street(d, [(-180, -180), (-340, -340), (-530, -530)], 8.5, name="Prismaweg Nordwest", max_grade=0.08),
        Street(d, [(180, -180), (340, -340), (530, -530)], 8.5, name="Prismaweg Nordost", max_grade=0.08),
        Street(d, [(205, 205), (380, 380), (530, 530)], 8.5, name="Prismaweg Suedost", max_grade=0.08),
        Street(d, [(-190, 190), (-380, 380), (-530, 530)], 8.5, name="Prismaweg Suedwest", max_grade=0.08),
        Street(d, [(-460, -560), (-460, -240), (-460, 40), (-460, 320), (-460, 560)], 8.5, name="Westlicher Campusring", max_grade=0.08),
        Street(d, [(460, -560), (460, -240), (460, 40), (460, 320), (460, 560)], 8.5, name="Oestlicher Campusring", max_grade=0.08),
        Street(d, [(-640, 280), (-320, 280), (0, 280), (320, 280), (640, 280)], 8.5, name="Suedliche Querallee", max_grade=0.08),
        Street(d, [(-640, -280), (-320, -280), (0, -280), (320, -280), (640, -280)], 8.5, name="Noerdliche Querallee", max_grade=0.08),
    ]
    lanes = (west_lane, east_lane, south_lane, east_low)

    # Curated scientific monuments across the 3.24 km^2 academy metropolis
    for tx, tz, yaw in ((-8, -56, 0.0), (128, 44, 0.3), (-248, -76, 0.0), (254, -138, 0.5), (-82, 266, 0.2),
                        (440, 220, 0.1), (-440, 220, -0.2), (480, -480, 0.4), (-480, -480, -0.4), (0, 580, 0.0), (0, -580, 0.0)):
        ty = _place_monument(d, "tesla_spire", float(tx), float(tz), yaw, pad_r=5.5)
        d.light((float(tx), ty + 28.0, float(tz)), 42.0, (0.35, 0.9, 1.0), 3.2)
    for gx, gz in ((-74, 122), (460, 460), (-460, 460), (580, -140)):
        _place_monument(d, "glass_conservatory", float(gx), float(gz), 0.2, pad_r=8.0)
    for ax_m, az_m in ((74, -64), (260, 460), (-260, -460), (620, 200)):
        _place_monument(d, "celestial_armillary", float(ax_m), float(az_m), 0.4, pad_r=6.8)
    for lx, lz in ((-142, -48), (254, 42), (-580, -140), (580, 320)):
        _place_monument(d, "alchemical_alembic", float(lx), float(lz), 0.2, pad_r=6.5)
    for rx, rz in ((94, 144), (-246, 148), (340, -140), (-340, 140)):
        _place_monument(d, "rotunda_pavilion", float(rx), float(rz), 0.0, pad_r=7.5)
    _place_monument(d, "obelisk_monument", 16.0, -162.0, 0.0, pad_r=5.0)
    for mx_a, mz_a in ((268, 148), (-268, -188), (540, -280), (-540, 280)):
        _place_monument(d, "airship_mooring_mast", float(mx_a), float(mz_a), 0.2, pad_r=5.5)

    # Named campus landmark buildings
    landmark(d, "sternwarte", ax - 6, az - 22.6, 0.0, 4, 4, 8, "science", "lab", y=top_a, doors=[("front", 2, 0)], roof="flat",
             chimneys=0, crown="dome", arcade=True)
    landmark(d, "akademie", bx - 6, bz - 22.2, 0.0, 4, 4, 7, "civic", "hall", y=top_b, hall=True, doors=[("front", 2, 0)],
             roof="flat", chimneys=0, crown="spire", arcade=True)
    landmark(d, "versuchsanstalt", -72, 62, math.pi, 6, 4, 4, "science", "factory", hall=True, doors=[("front", 2, 0), ("front", 4, 0)],
             roof="flat", chimneys=0, crown="dome", arcade=True)
    landmark(d, "patentamt", 32, -38, 0.0, 4, 3, 8, "civic", "office", doors=[("front", 2, 0)], sign="fabric_blue", crown="dome", arcade=True)
    landmark(d, "aether_bibliothek", 68, -220, 0.0, 6, 4, 8, "science", "hall", hall=True, doors=[("front", 2, 0), ("front", 4, 0)],
             roof="flat", chimneys=0, crown="dome", arcade=True)

    _curated_frontages(d, allee, spiral_st, labor, hafen, north, lanes, rings, radials)

    # 12 Elevated campus skybridges
    for st, pt, cov, sty in (
        (allee, (-62, 46), True, "science"), (allee, (168, -28), True, "science"), (allee, (440, -26), True, "civic"),
        (hafen, (17, 56), True, "civic"), (north, (-10, -114), False, "science"), (north, (160, -104), True, "science"),
        (north, (-340, -115), True, "civic"), (radials[0], (14, 310), True, "civic"), (radials[1], (-10, -310), True, "science"),
        (radials[0], (14, 520), True, "science"), (radials[1], (-10, -520), True, "civic"),
    ):
        pm = st.point(_closest(st, pt))
        nx, nz = -pm[3][1], pm[3][0]
        half = st.width * 0.5 + SKYBRIDGE_FACADE_REACH
        skybridge(d, (pm[0] - nx * half, pm[2] - nz * half), (pm[0] + nx * half, pm[2] + nz * half), pm[1] + 9.2, style=sty, covered=cov)

    for st in (allee, hafen, spiral_st, labor, north, *rings, *lanes, *radials):
        lamps_along(d, st, 36.0)
    banners_along(d, allee, 34.0)
    banners_along(d, ring_1, 38.0)
    for st in (allee, spiral_st, hafen, north, ring_1, ring_2):
        flora_along(d, st, ("planter_botanical", "hedge_trimmed"), spacing=26.0, start=9.0, both=True)
    plaza_planters(d, _ring(ax, az, 22.0, 12), top_a, ("planter_botanical", "cypress"), inset=1.8, stride=2)
    plaza_planters(d, _ring(bx, bz, 18.5, 10), top_b, ("planter_botanical", "cypress"), inset=1.6, stride=2)
    plaza_planters(d, _ring(cx, cz, 19.0, 10), top_c, ("planter_botanical", "cypress"), inset=1.8, stride=2)
    plaza_planters(d, bot_plaza, bot_y, ("planter_botanical", "cypress"), inset=2.0, stride=2)

    grove = ring_grove(0.0, 0.0, 90.0, 840.0, 520, phase=0.4)
    place_grove(d, grove, ("tree_botanical", "tree_botanical", "cypress", "tree_b", "tree_autumn"),
                shrubs=("bush_wild", "planter_botanical"))

    for k, (px, pz, py) in enumerate((
        (-22, 64, 96), (94, -64, 118), (-116, -94, 124), (260, 180, 120),
        (-280, 220, 116), (420, -340, 134), (-440, -320, 128), (0, 480, 122),
    )):
        d.prop("airship", px, pz, k * 1.5, py, "deco", scale=(1.15, 1.15, 1.15))

    d.spawn = (ax + 4.0, top_a, az + 12.0)
    d.spawn_yaw = math.pi * 0.8
    d.weld()
    plan.emit()
    return d


def _curated_frontages(d, allee, spiral_st, labor, hafen, north, lanes, rings, radials):
    academy_pat = [
        (3, 3, 7, "science", "lab", "dome"),
        (4, 3, 9, "civic", "office", "spire"),
        (3, 3, 7, "science", "shop", "cupola"),
        (3, 3, 8, "science", "lab", "dome"),
        (3, 3, 7, "civic", "home", "turret"),
        (4, 3, 9, "science", "lab", "spire"),
    ]
    scholar_pat = [
        (3, 3, 7, "science", "lab", "dome"),
        (3, 3, 7, "civic", "home", "turret"),
        (3, 3, 6, "science", "workshop", None),
        (3, 3, 7, "science", "home", "cupola"),
        (3, 3, 8, "civic", "office", "dome"),
        (3, 3, 7, "science", "lab", "spire"),
    ]
    fill_row(d, allee, 1, 6.0, allee.length - 4.0, academy_pat, "allee_s", balconies=True, awning="fabric_blue", sign="fabric_blue", arcade=True)
    fill_row(d, allee, -1, 6.0, allee.length - 4.0, academy_pat[::-1], "allee_n", balconies=True, awning="fabric_green", sign="fabric_green", arcade=True)
    for st, tag, pat, awn in (
        (spiral_st, "spir", scholar_pat, None),
        (labor, "lab", scholar_pat, None),
        (hafen, "haf", academy_pat, "fabric_red"),
        (north, "nord", scholar_pat, "fabric_blue"),
    ):
        for side in (1, -1):
            fill_row(d, st, side, 4.0, st.length - 4.0, pat if side > 0 else pat[::-1], f"{tag}{'ab'[side < 0]}",
                     balconies=True, awning=awn if side > 0 else None, sign=awn if side > 0 else None,
                     arcade=(tag in ("haf", "spir") and side > 0))
    for ri, ring in enumerate(rings):
        for side in (1, -1):
            pat = academy_pat if ri < 2 else scholar_pat
            fill_row(d, ring, side, 4.0, ring.length - 4.0, pat if side > 0 else pat[::-1], f"ring{ri}{'ab'[side < 0]}",
                     balconies=True, awning="fabric_blue" if (ri < 2 and side > 0) else None, arcade=(ri == 0 and side > 0))
    for k, lane in enumerate((*lanes, *radials)):
        for side in (1, -1):
            pat = academy_pat if k % 2 == 0 else scholar_pat
            fill_row(d, lane, side, 4.0, lane.length - 4.0, pat if side > 0 else pat[::-1], f"lane{k}{'ab'[side < 0]}",
                     balconies=True, arcade=(k < 6 and side > 0))


def _closest(street, xz):
    pts = street.pts
    k = int(np.argmin(np.hypot(pts[:, 0] - xz[0], pts[:, 1] - xz[1])))
    return min(street.length, k * street.spacing)
