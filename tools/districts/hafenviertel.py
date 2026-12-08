"""Hafenviertel: trade, goods and adventure (city_aetherhaven.png, panel 3).

Expanded 840 x 840 m 100% hand-authored maritime amphitheatre: broad 720 m stone Hafenkai promenade with
timber jetties, moored steam-ships, gantry cranes, drydock arches and the Harbor Lighthouse Bastion;
rising behind it are six tiered coastal contour boulevards packed with merchant arcades, skybridges,
Customs House, Admiralty Plaza, Seemannskirche, and cliffside townhouses.
"""

import math

import numpy as np

from mmworld.city import Street, branch, bridge, plaza, skybridge, stairs
from mmworld.lots import fill_row
from mmworld.scene import District
from mmworld.terrain import Terrain, fbm_2d, smoothstep
from mmworld.transit_sites import TransitPlan, lift, station

from .common import banners_along, flora_along, lamps_along, landmark, place_grove, plaza_planters, quay, ring_grove, water

BOUNDS = (-900.0, -900.0, 900.0, 900.0)
URBAN = (-820.0, -820.0, 820.0, 820.0)
CORE = (-260.0, -260.0, 260.0, 260.0)
QUAY_Z = 64.0
KAI_Y = 2.2
SEA_Y = 0.0


def relief(X, Z):
    slope = 78.0 * smoothstep(60.0, -780.0, Z)
    basin = -7.5 * smoothstep(52.0, 82.0, Z)
    rough = 2.2 * fbm_2d(X, Z, 90.0, 4, 51) * smoothstep(70.0, 25.0, Z) + 0.65 * fbm_2d(X, Z, 20.0, 3, 53)
    ridge = 1.0 - np.abs(fbm_2d(X, Z, 185.0, 4, 55))
    far_inland = 148.0 * smoothstep(820.0, 1080.0, np.hypot(X, Z)) * smoothstep(60.0, -80.0, Z) * (0.45 + 0.85 * ridge * ridge)
    return 2.0 + slope + basin + rough + far_inland


def _ground(x, z, y, slope):
    patch = fbm_2d(x, z, 21.0, 2, 7)
    shore = z > 52
    return np.where(slope < 0.72, "rock", np.where(slope < 0.9, "dirt", np.where(
        shore, np.where(patch > 0.0, "ballast", "dirt"), np.where(patch > 0.35, "dirt", "grass"))))


def _place_monument(d, kind, x, z, yaw=0.0, y=None, pad_r=6.5, scale=(1.0, 1.0, 1.0)):
    y = round(float(d.terrain.height(x, z)), 2) if y is None else y
    if pad_r > 0:
        d.terrain.grade_polygon([(x - pad_r, z - pad_r), (x + pad_r, z - pad_r), (x + pad_r, z + pad_r), (x - pad_r, z + pad_r)],
                                y, margin=0.4, shoulder=4.5, under=0.22)
        d.keep_clear.append((x - pad_r - 1.5, z - pad_r - 1.5, x + pad_r + 1.5, z + pad_r + 1.5))
    d.prop(kind, x, z, yaw, y, scale=scale)
    return y


def build():
    terrain = Terrain(relief, bounds=BOUNDS, urban=URBAN, core=CORE, margin=200.0, coarse=4.0)
    d = District("hafenviertel", "HAFENVIERTEL", "Handel, Waren und Abenteuer", terrain, BOUNDS,
                 fog=(0.64, 0.63, 0.60), fog_density=0.0014)
    d.ground_rule = _ground
    d.sun_dir = [0.5, 0.55, 0.67]
    d.sun_color = [2.85, 2.25, 1.65]
    d.ambient = [0.18, 0.17, 0.16]
    plan = TransitPlan(d)
    h = d.terrain.natural_height

    _, east_court = station(d, plan, "industriebezirk", 142.0, -26.0, -math.pi / 2, building_style="brick")
    _, west_court = station(d, plan, "wissenschaftsbezirk", -142.0, -44.0, math.pi / 2, building_style="harbor")
    lift_node, lift_court = lift(d, plan, "dietiefe", -102.0, 38.0, 0.0, y=round(float(h(-102, 38)) + 0.2, 2))

    # Grand 1,600 m stone quay promenade spanning the full harbor bay
    kai = Street(d, [(float(x), 58.0) for x in range(-800, 801, 100)], 13.0, heights=[KAI_Y] * 17, name="Hafenkai", walls=False)
    basin = [(-1090, QUAY_Z), (1090, QUAY_Z), (1090, 1090), (-1090, 1090)]
    d.terrain.grade_polygon(basin, -5.0, margin=0.2, shoulder=0.0, dig_only=True)
    quay(d, (-800, QUAY_Z), (800, QUAY_Z), KAI_Y - 0.05, -5.5, (0, 1), "ashlar")
    water(d, [(-1090, QUAY_Z + 0.4), (1090, QUAY_Z + 0.4), (1090, 1090), (-1090, 1090)], SEA_Y)
    d.keep_clear.append((-804, QUAY_Z - 0.5, 804, 900))
    d.wet.append(lambda x, z: np.asarray(z) > QUAY_Z - 1.0)

    market_y = round(KAI_Y + 0.4, 2)
    markt = [(-24, 28), (28, 28), (28, 51.6), (-24, 51.6)]
    plaza(d, markt, market_y, rim="ashlar")
    d.prop("fountain", 2, 38, 0.0, market_y)
    for k, (sx, sz) in enumerate(((-14, 34), (-8, 46), (12, 46), (18, 34))):
        d.prop("stall", sx, sz, k * 1.3, market_y)
        d.poi("stall", (sx, market_y, sz), k * 1.3)
    d.poi("market", (2, market_y, 40), 0.0)

    adm_y = round(h(-4, -184) + 0.2, 2)
    adm_plaza = [(-28, -204), (24, -204), (24, -164), (-28, -164)]
    plaza(d, adm_plaza, adm_y, rim="ashlar")
    d.prop("fountain", -2, -184, 0.0, adm_y)

    werft_y = round(KAI_Y + 0.4, 2)
    werft = [(210, 22), (258, 22), (258, 51.6), (210, 51.6)]
    plaza(d, werft, werft_y, rim="ashlar")

    # 10 rising amphitheatre coastal contour boulevards climbing 78 m up to z = -760 m
    kauf = Street(d, [(float(x), 8.0 + (2.0 if (x // 100) % 2 else -2.0)) for x in range(-780, 781, 130)], 9.5, name="Kaufmannsgasse")
    p_k = kauf.point(_closest(kauf, (2, 6)))
    marktgasse = Street(d, [(2, 27.5), (2, 18), (2, p_k[2] + 4.0)], 8.5, name="Marktgasse", ends=(market_y, p_k[1]), max_grade=0.14)

    ober = Street(d, [west_court[::2], (-116, -48), (-70, -56), (-20, -48), (30, -54), (84, -46), (118, -38), east_court[::2]], 10.0,
                  name="Oberstrasse", ends=(west_court[1], east_court[1]), max_grade=0.09)
    ober_w = Street(d, [(-780, -50), (-580, -48), (-380, -50), (-186, -46)], 9.5, name="Westliche Oberstrasse", max_grade=0.09)
    ober_e = Street(d, [(186, -34), (380, -44), (580, -48), (780, -50)], 9.5, name="Oestliche Oberstrasse", max_grade=0.09)

    admiral = Street(d, [(-760, -184), (-520, -180), (-260, -184), (-28, -184)], 9.5, name="Admiralitaetsring West",
                     ends=(None, adm_y), max_grade=0.09)
    admiral_e = Street(d, [(24, -184), (260, -184), (520, -180), (760, -184)], 9.5, name="Admiralitaetsring Ost",
                       ends=(adm_y, None), max_grade=0.09)

    contours = [
        Street(d, [(float(x), float(zc) + (3.0 if (x // 140) % 2 else -3.0)) for x in range(-760, 761, 152)], 9.0,
               name=f"Kuestenring_{abs(int(zc))}", max_grade=0.09)
        for zc in (-116.0, -268.0, -360.0, -460.0, -560.0, -660.0, -756.0)
    ]

    # Stairways linking inner terraces cleanly
    p_o = ober.point(_closest(ober, (-20, -48)))
    p_k2 = kauf.point(_closest(kauf, (-20, 8)))
    stairs(d, (-20, p_k2[1], p_k2[2] - 4.6), (-20, p_o[1], p_o[2] + 5.1), 5.5, "ashlar", rail=True)
    d.keep_clear.append((-24, p_o[2] + 4, -16, p_k2[2] - 3))
    klippe = contours[0]
    p_c = klippe.point(_closest(klippe, (40, -116)))
    p_o2 = ober.point(_closest(ober, (40, -52)))
    stairs(d, (40, p_o2[1], p_o2[2] - 5.1), (40, p_c[1], p_c[2] + 4.1), 4.5, "ashlar", rail=True)
    d.keep_clear.append((36, p_c[2] + 3, 44, p_o2[2] - 4))

    # Climbing cross-streets linking all 10 coastal contour tiers from quay to z = -756 m
    lanes = [
        branch(d, kauf, (60, 10), [(70, -12), (76, -38)], 7.0, name="Seilergasse", end=(ober, (80, -46)), max_grade=0.14),
        branch(d, kauf, (-70, 6), [(-80, -20), (-88, -42)], 7.0, name="Netzgasse", end=(ober, (-90, -52)), max_grade=0.14),
        branch(d, kai, (-60, 57), [(-62, 40), (-64, 20)], 7.5, name="Taugasse", end=(kauf, (-64, 7)), max_grade=0.13),
        branch(d, kai, (70, 57), [(72, 40), (74, 22)], 7.5, name="Ankergasse", end=(kauf, (74, 9)), max_grade=0.13),
        Street(d, [(0, -116), (0, -162)], 8.5, name="Admiralitaetsaufstieg", ends=(None, adm_y), max_grade=0.11),
        Street(d, [(0, -206), (0, -360), (0, -560), (0, -756)], 8.5, name="Leuchtturmweg", ends=(adm_y, None), max_grade=0.11),
    ]
    for xc in (-700.0, -520.0, -340.0, -212.0, -112.0, 112.0, 212.0, 340.0, 520.0, 700.0):
        lanes.append(Street(d, [(xc, 52), (xc, -48), (xc, -184), (xc, -360), (xc, -560), (xc, -756)], 8.0,
                            name=f"Hafenstiege_{int(xc)}", max_grade=0.12))
    d.nav_edge(lift_node, _node_near(d, kai.nodes, (-102, 57)), 3.0)

    # 13 timber jetties + moored Blender 3-mast steam clippers along the 1.6 km waterfront
    for x in (-720.0, -600.0, -480.0, -360.0, -240.0, -130.0, 36.0, 130.0, 240.0, 360.0, 480.0, 600.0, 720.0):
        bridge(d, (x, KAI_Y, QUAY_Z - 0.2), (x, KAI_Y, QUAY_Z + 72), 5.8, "timber", pier_at=None, lamps=True)
        d.prop("ship", x + 11.5, QUAY_Z + 38, 0.0, SEA_Y, scale=(1.15, 1.15, 1.15))
        d.prop("crates", x - 1.3, QUAY_Z + 56, 0.4, KAI_Y + 0.25)
    for sx, sz, syaw in ((-660, QUAY_Z + 115, 0.6), (-320, QUAY_Z + 130, 1.1), (-80, QUAY_Z + 145, 0.85),
                         (180, QUAY_Z + 140, -0.55), (440, QUAY_Z + 125, -0.75), (680, QUAY_Z + 110, -0.9)):
        d.prop("ship", sx, sz, syaw, SEA_Y, scale=(1.2, 1.2, 1.2))

    # Hero Harbor Lighthouse Bastion (86 m tall!) + outer beacon lighthouses
    bridge(d, (-24.0, KAI_Y, QUAY_Z - 0.2), (-24.0, KAI_Y, QUAY_Z + 14.0), 6.0, "stone", pier_at=None)
    d.prop("lighthouse_harbor", -24.0, QUAY_Z + 18.0, 0.0, KAI_Y, scale=(1.35, 1.35, 1.35))
    d.keep_clear.append((-36.0, QUAY_Z + 4.0, -12.0, QUAY_Z + 32.0))
    d.light((-24.0, KAI_Y + 62.0, QUAY_Z + 18.0), 76.0, (1.0, 0.85, 0.55), 4.6)
    for lx in (-780.0, 780.0):
        d.prop("lighthouse_harbor", lx, QUAY_Z + 12.0, 0.0, KAI_Y, scale=(1.05, 1.05, 1.05))
        d.light((lx, KAI_Y + 48.0, QUAY_Z + 12.0), 60.0, (1.0, 0.85, 0.55), 4.0)

    for gx in (-660.0, -420.0, -180.0, 78.0, 300.0, 540.0):
        d.prop("harbor_gantry_crane", gx, QUAY_Z - 2.0, 0.0, KAI_Y)
    for dx_a in (-540.0, -290.0, 178.0, 440.0):
        d.prop("drydock_arch", dx_a, QUAY_Z + 2.0, 0.0, KAI_Y)
    for bx_s in (-740.0, -410.0, 410.0, 740.0):
        _place_monument(d, "sea_watch_bastion", bx_s, 32.0, 0.0, pad_r=7.0)
    for mx_m, mz_m in ((-420, -420), (420, -420), (-156, -220), (156, -220)):
        _place_monument(d, "maritime_signal_mast", float(mx_m), float(mz_m), 0.2, pad_r=5.0)
    for mx_a, mz_a in ((-280, -310), (280, -310), (-580, -520), (580, -520)):
        _place_monument(d, "airship_mooring_mast", float(mx_a), float(mz_a), 0.3, pad_r=5.5)
    _place_monument(d, "bell_campanile", 44.0, -310.0, 0.0, pad_r=5.0)
    _place_monument(d, "statue_colossus", 0.0, -510.0, 0.0, pad_r=7.0, scale=(1.25, 1.25, 1.25))

    for x in range(-740, 741, 120):
        d.prop("crane", float(x), QUAY_Z - 1.6, 0.0, KAI_Y, "solid")
    for x in range(-720, 721, 90):
        d.prop("barrels", float(x), QUAY_Z - 2.2, x * 0.1, KAI_Y)
        d.prop("crates", float(x + 4), QUAY_Z - 2.4, x * 0.07, KAI_Y)

    # Named harbor landmarks
    landmark(d, "zollhaus", -28, 49, math.pi / 2, 5, 4, 8, "civic", "office", y=market_y, doors=[("front", 2, 0)], sign="fabric_blue",
             chimneys=2, dormers=True, crown="dome", arcade=True)
    landmark(d, "fischhalle", 32, 26, -math.pi / 2, 7, 4, 3, "harbor", "market", y=market_y, hall=True,
             doors=[("front", 1, 0), ("front", 5, 0)], roof="gable", chimneys=0, crown="cupola", arcade=True)
    landmark(d, "seemannskirche", -4, -68, 0.0, 4, 5, 5, "civic", "church", doors=[("front", 2, 0)], chimneys=0, crown="spire")
    landmark(d, "kontor_ost", 88, 26, -math.pi / 2, 4, 4, 8, "harbor", "office", doors=[("front", 2, 0)], sign="fabric_green", crown="turret",
             arcade=True)
    landmark(d, "handelskontor_west", -254, 48, 0.0, 6, 4, 7, "harbor", "office", y=KAI_Y,
             doors=[("front", 2, 0), ("front", 4, 0)], balconies=True, crown="turret", arcade=True)

    _curated_frontages(d, kai, kauf, ober, ober_w, ober_e, admiral, admiral_e, contours, lanes)

    # 12 Maritime skybridges
    for st, pt, cov, sty in (
        (kauf, (34, 10), True, "harbor"), (kauf, (-260, 8), True, "harbor"), (kauf, (260, 6), False, "civic"),
        (kauf, (-520, 8), True, "harbor"), (kauf, (520, 8), True, "civic"),
        (ober, (-54, -54), False, "civic"),
        (contours[0], (-160, -116), True, "harbor"), (contours[0], (160, -116), True, "civic"),
        (contours[2], (-240, -360), True, "harbor"), (contours[2], (240, -360), True, "civic"),
    ):
        pm = st.point(_closest(st, pt))
        nx, nz = -pm[3][1], pm[3][0]
        half = st.width * 0.5 + 1.8
        skybridge(d, (pm[0] - nx * half, pm[2] - nz * half), (pm[0] + nx * half, pm[2] + nz * half), pm[1] + 9.2, style=sty, covered=cov)

    for st in (kai, kauf, ober, ober_w, ober_e, admiral, admiral_e, marktgasse, *contours, *lanes):
        lamps_along(d, st, 36.0)
    banners_along(d, kauf, 36.0)
    banners_along(d, ober, 40.0)
    for st in (kai, ober, kauf, admiral, admiral_e):
        flora_along(d, st, ("planter_iron", "bush_coastal"), spacing=28.0, start=10.0, both=True)
    plaza_planters(d, markt, market_y, ("planter_iron", "bush_coastal"), inset=2.0)
    plaza_planters(d, adm_plaza, adm_y, ("planter_iron", "bush_coastal"), inset=2.0)

    grove = [(x, z, sc) for x, z, sc in ring_grove(0.0, -340.0, 90.0, 820.0, 480, phase=0.3) if z < QUAY_Z - 14.0]
    place_grove(d, grove, ("tree_coastal", "tree_coastal", "conifer", "tree_c"), shrubs=("bush_coastal", "bush_wild"))

    for k, (ax, az, ay) in enumerate((
        (-84, 154, 82), (94, -84, 114), (18, 192, 96), (-320, 140, 102),
        (340, 140, 106), (-480, -320, 128), (480, -320, 132), (0, -480, 140),
    )):
        d.prop("airship", ax, az, k * 1.7 + 0.4, ay, "deco", scale=(1.15, 1.15, 1.15))

    d.spawn = (2.0, market_y, 44.0)
    d.spawn_yaw = math.pi
    d.weld()
    plan.emit()
    return d


def _curated_frontages(d, kai, kauf, ober, ober_w, ober_e, admiral, admiral_e, contours, lanes):
    quay_pat = [
        (3, 3, 7, "harbor", "warehouse", "cupola"),
        (3, 3, 7, "harbor", "tavern", "turret"),
        (4, 3, 8, "civic", "office", "dome"),
        (3, 3, 7, "harbor", "shop", "cupola"),
        (3, 3, 7, "brick", "home", "turret"),
        (3, 3, 7, "harbor", "warehouse", None),
    ]
    merchant_pat = [
        (3, 3, 7, "harbor", "shop", "cupola"),
        (3, 3, 8, "civic", "office", "dome"),
        (3, 3, 7, "harbor", "home", None),
        (3, 3, 7, "harbor", "tavern", "turret"),
        (3, 3, 8, "civic", "home", "cupola"),
        (3, 3, 6, "brick", "workshop", None),
    ]
    cliff_pat = [
        (3, 3, 6, "harbor", "home", "cupola"),
        (3, 3, 6, "slum", "home", None),
        (3, 3, 7, "harbor", "workshop", "turret"),
        (3, 3, 7, "civic", "home", "dome"),
        (3, 3, 6, "harbor", "tavern", "cupola"),
        (3, 3, 6, "brick", "home", None),
    ]
    fill_row(d, kai, -1, 4.0, kai.length - 4.0, quay_pat, "kai_n", balconies=True, awning="fabric_red", sign="fabric_red", arcade=True)
    for st, tag, pat, awn in (
        (kauf, "kauf", merchant_pat, "fabric_green"),
        (ober, "ober", merchant_pat, "fabric_blue"),
        (ober_w, "oberw", quay_pat, "fabric_red"),
        (ober_e, "obere", merchant_pat, "fabric_blue"),
        (admiral, "admw", merchant_pat, "fabric_blue"),
        (admiral_e, "adme", merchant_pat, "fabric_blue"),
    ):
        for side in (1, -1):
            fill_row(d, st, side, 4.0, st.length - 4.0, pat if side > 0 else pat[::-1], f"{tag}{'ab'[side < 0]}",
                     balconies=True, awning=awn if side > 0 else None, sign=awn if side > 0 else None,
                     arcade=(tag in ("kauf", "ober", "admw", "adme") and side > 0))
    for ci, st in enumerate(contours):
        for side in (1, -1):
            pat = merchant_pat if ci < 3 else cliff_pat
            fill_row(d, st, side, 4.0, st.length - 4.0, pat if side > 0 else pat[::-1], f"con{ci}{'ab'[side < 0]}",
                     balconies=True, awning="fabric_green" if (ci < 2 and side > 0) else None)
    for k, lane in enumerate(lanes):
        for side in (1, -1):
            pat = merchant_pat if k % 2 == 0 else cliff_pat
            fill_row(d, lane, side, 3.0, lane.length - 3.0, pat if side > 0 else pat[::-1], f"lane{k}{'ab'[side < 0]}", balconies=True)


def _closest(street, xz):
    pts = street.pts
    k = int(np.argmin(np.hypot(pts[:, 0] - xz[0], pts[:, 1] - xz[1])))
    return min(street.length, k * street.spacing)


def _node_near(d, nodes, xz):
    return min(nodes, key=lambda n: math.hypot(d.nodes[n][0] - xz[0], d.nodes[n][2] - xz[1]))
