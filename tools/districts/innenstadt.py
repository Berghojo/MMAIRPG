"""Innenstadt: the imperial old town on the castle hill (city_aetherhaven.png, panel 1).

Expanded 840 x 840 m 100% hand-authored imperial capital: dense terraced marble & cobblestone boulevards
climb from the outer Ringallee, Opernplatz, Akademieplatz and Kaisertorplatz over the Hero Plaza / Market
Square and Belvedere Viaduct up to the Crown Plaza dominated by the Clock Citadel, Palace, and Cathedral.
"""

import math

import numpy as np

from mmworld.city import Street, branch, bridge, plaza, skybridge, stairs
from mmworld.lots import fill_row
from mmworld.scene import District
from mmworld.terrain import Terrain, fbm_2d, smoothstep
from mmworld.transit_sites import TransitPlan, lift, station

from .common import banners_along, flora_along, lamps_along, landmark, place_grove, plaza_planters, ring_grove

BOUNDS = (-900.0, -900.0, 900.0, 900.0)
URBAN = (-820.0, -820.0, 820.0, 820.0)
CORE = (-260.0, -260.0, 260.0, 260.0)


def relief(X, Z):
    hill = 46.0 * np.exp(-(((X - 10.0) / 118.0) ** 2 + ((Z + 55.0) / 128.0) ** 2))
    shoulder = 14.0 * np.exp(-(((X + 95.0) / 96.0) ** 2 + ((Z + 35.0) / 106.0) ** 2))
    outer_terrace = 12.0 * np.exp(-(((X - 240.0) / 180.0) ** 2 + ((Z + 180.0) / 180.0) ** 2))
    west_ridge = 14.0 * np.exp(-(((X + 420.0) / 210.0) ** 2 + ((Z - 260.0) / 220.0) ** 2))
    cliff = -14.0 * smoothstep(134.0, 195.0, X) * (1.0 - smoothstep(260.0, 350.0, X))
    river = -4.5 * np.exp(-((Z - 420.0) / 26.0) ** 2)
    rough = 3.8 * fbm_2d(X, Z, 110.0, 4, 11) + 1.0 * fbm_2d(X, Z, 26.0, 3, 23)
    far_r = smoothstep(820.0, 1080.0, np.hypot(X, Z))
    ridge = 1.0 - np.abs(fbm_2d(X, Z, 190.0, 4, 5))
    far = 148.0 * far_r * (0.45 + 0.85 * ridge * ridge)
    return 4.0 + hill + shoulder + outer_terrace + west_ridge + cliff + river + rough + far


def _place_monument(d, kind, x, z, yaw=0.0, y=None, pad_r=5.5, scale=(1.0, 1.0, 1.0)):
    y = round(float(d.terrain.height(x, z)), 2) if y is None else y
    if pad_r > 0:
        d.terrain.grade_polygon([(x - pad_r, z - pad_r), (x + pad_r, z - pad_r), (x + pad_r, z + pad_r), (x - pad_r, z + pad_r)],
                                y, margin=0.4, shoulder=4.5, under=0.22)
        d.keep_clear.append((x - pad_r - 1.5, z - pad_r - 1.5, x + pad_r + 1.5, z + pad_r + 1.5))
    d.prop(kind, x, z, yaw, y, scale=scale)
    return y


def _ring_pts(r, n=36, stretch_x=1.04, stretch_z=0.98, cx=0.0, cz=0.0):
    return [(cx + r * stretch_x * math.sin(2 * math.pi * k / n), cz + r * stretch_z * math.cos(2 * math.pi * k / n)) for k in range(n + 1)]


def build():
    terrain = Terrain(relief, bounds=BOUNDS, urban=URBAN, core=CORE, margin=200.0, coarse=4.0)
    d = District("innenstadt", "INNENSTADT", "Macht, Pracht und Politik", terrain, BOUNDS,
                 fog=(0.76, 0.65, 0.55), fog_density=0.0012)
    d.sun_dir = [0.46, 0.50, 0.73]
    d.sun_color = [3.10, 2.34, 1.58]
    d.ambient = [0.20, 0.17, 0.15]
    plan = TransitPlan(d)
    h = d.terrain.natural_height

    _, west_court = station(d, plan, "industriebezirk", -142.0, 20.0, math.pi / 2)
    _, south_court = station(d, plan, "aussenbezirk", -30.0, 146.0, math.pi)
    _, north_court = station(d, plan, "wissenschaftsbezirk", 60.0, -138.0, 0.0, tunnel=(True, False))
    lift_node, lift_court = lift(d, plan, "dietiefe", 132.0, 26.0, -math.pi / 2)

    market_y = round(h(-34, 50) + 0.2, 2)
    market = [(-60, 32), (-12, 28), (-8, 68), (-54, 74)]
    d.keep_clear.append((-42, -42, -20, 32))
    plaza(d, market, market_y)
    d.prop("fountain", -34, 51, 0.0, market_y)
    d.prop("statue_colossus", -20, 62, math.pi * 0.85, market_y, scale=(1.2, 1.2, 1.2))
    d.keep_clear.append((-26, 56, -14, 68))
    for sx, sz in ((-50, 40), (-44, 40), (-24, 38), (-50, 62)):
        face = math.pi if sz < 50 else 0.0
        d.prop("stall", sx, sz, face, market_y)
        d.poi("market", (sx, market_y, sz + (1.6 if sz < 50 else -1.6)), face)
    for bx, bz in ((-40, 64), (-28, 64)):
        d.prop("bench", bx, bz, math.pi, market_y)
        d.poi("bench", (bx, market_y, bz), math.pi)

    koenigsweg = Street(d, [(-10, 32), (22, 28), (58, 16), (78, -6), (52, -16), (16, -20), (-14, -24), (-30, -36), (-16, -48)], 11.0,
                        name="Koenigsweg", ends=(market_y, None), max_grade=0.11)
    top_y = round(float(koenigsweg.y[-1]), 2)
    crown = [(-26, -44), (40, -44), (44, -96), (-22, -100)]
    plaza(d, crown, top_y)
    d.prop("statue", 18, -66, 0.0, top_y)
    d.prop("clocktower_imperial", -6.0, -72.0, 0.0, top_y, scale=(1.35, 1.38, 1.35))
    d.keep_clear.append((-26.0, -90.0, 14.0, -54.0))
    d.light((-6.0, top_y + 56.0, -64.0), 68.0, (1.0, 0.78, 0.42), 4.2)
    for gx in (2, 18):
        d.poi("guard", (gx, top_y, -60), 0.0)
    for bx in (-6, 26):
        d.prop("bench", bx, -52, 0.0, top_y)
        d.poi("bench", (bx, top_y, -52), 0.0)

    bahnhof = Street(d, [west_court[::2], (-102, 26), (-78, 38), (-60, 46)], 9.5, name="Bahnhofstrasse", ends=(west_court[1], market_y))
    suedstr = Street(d, [south_court[::2], (-30, 114), (-34, 92), (-34, 74)], 10.5, name="Suedstrasse", ends=(south_court[1], market_y))
    _connect(d, bahnhof, west_court)
    _connect(d, suedstr, south_court)
    d.prop("triumphal_arch", -32.0, 102.0, 0.0, float(suedstr.point(_closest(suedstr, (-32, 102)))[1]))

    landing_y = round((market_y + top_y) / 2, 2)
    terrace = [(-44, -2), (-22, -2), (-22, 10), (-44, 10)]
    plaza(d, terrace, landing_y, nav_step=8.0)
    stairs(d, (-33, market_y, 30), (-33, landing_y, 10.5), 7.5, "ashlar", rail=True)
    stairs(d, (-33, landing_y, -2.5), (-26, top_y, -45.5), 7.5, "ashlar", rail=True)
    d.prop("bench", -40, 8, math.pi, landing_y)
    d.poi("bench", (-40, landing_y, 8), math.pi)

    hang_w = Street(d, [(-45, 4), (-78, 0), (-124, -8), (-186, -10), (-268, -14), (-380, -16), (-540, -14), (-720, -10)], 8.5,
                    name="Hangweg", ends=(landing_y, None), max_grade=0.10)

    s2, s5 = _closest(koenigsweg, (30, 24)), _closest(koenigsweg, (30, -18))
    d.keep_clear.append((12, -16, 38, 26))
    p2, p5 = koenigsweg.point(s2), koenigsweg.point(s5)
    stairs(d, (p2[0] + 4, p2[1], p2[2] - 5.6), (p5[0] + 4, p5[1], p5[2] + 5.6), 4.5, "ashlar", rail=True)
    stairs(d, (north_court[0], north_court[1], north_court[2]), (44, top_y, -90), 6.5, "ashlar", rail=True)

    s3 = _closest(koenigsweg, (66, 8))
    p3 = koenigsweg.point(s3)
    klippe = Street(d, [(p3[0] + 5, p3[2] + 3), (88, 18), (110, 24), lift_court[::2]], 6.5, name="Klippenweg", ends=(p3[1], lift_court[1]))
    d.nav_edge(lift_node, klippe.nodes[-1], 3.0)

    s5b = _closest(koenigsweg, (24, -18))
    upper = koenigsweg.point(s5b)
    bridge_y = round(upper[1], 2)
    belvedere = [(14, 33), (36, 33), (36, 48), (14, 48)]
    plaza(d, belvedere, bridge_y, nav_step=8.0)
    bridge(d, (24, bridge_y, upper[2] + 5.6), (24, bridge_y, 33.2), 5.0, "stone", pier_at=(0.15, 0.5, 0.85), lamps=True)
    d.prop("bench", 20, 45, math.pi, bridge_y)
    d.poi("bench", (20, bridge_y, 45), math.pi)
    d.lamp(33, 45, math.pi, bridge_y)
    stairs(d, (-8.0, market_y, 40), (13.8, bridge_y, 40), 4.5, "ashlar", rail=True)
    d.keep_clear.append((-10, 35, 38, 50))
    d.keep_clear.append((12, -16, 36, 50))

    # Inner lanes extending outward across the full 1800x1800 m metropolis
    lanes = [
        branch(d, bahnhof, (-86, 32), [(-92, 86), (-90, 178), (-86, 310), (-82, 470), (-80, 660)], 8.5, name="Gerbergasse"),
        branch(d, suedstr, (-32, 108), [(-98, 112), (-210, 120), (-360, 118), (-540, 112), (-720, 104)], 8.5, name="Uferweg West"),
        branch(d, suedstr, (-32, 108), [(40, 108), (150, 108), (310, 104), (500, 96), (710, 90)], 9.0, name="Uferweg Ost"),
        Street(d, [(-8.0, 60), (42, 74), (130, 80), (260, 74), (420, 66), (600, 56), (740, 48)], 8.5, ends=(market_y, None), name="Ostgasse"),
        Street(d, [(-24.5, -70), (-88, -68), (-186, -56), (-330, -48), (-510, -42), (-710, -36)], 8.5, ends=(top_y, None), name="Burggasse"),
        Street(d, [(44.5, -66), (112, -58), (220, -44), (370, -28), (540, -18), (720, -12)], 8.5, ends=(top_y, None), name="Domgasse"),
    ]

    # Four Concentric Grand Imperial Boulevard Rings across the 3.24 km^2 Capital
    ring_1 = Street(d, _ring_pts(210.0, 32, 1.04, 0.96), 11.0, name="Ringallee", max_grade=0.08)
    ring_2 = Street(d, _ring_pts(370.0, 44, 1.04, 0.96), 10.5, name="Kaiserring", max_grade=0.08)
    ring_3 = Street(d, _ring_pts(555.0, 56, 1.04, 0.96), 10.0, name="Aussenring", max_grade=0.08)
    ring_4 = Street(d, _ring_pts(735.0, 68, 1.03, 0.96), 9.5, name="Reichswall", max_grade=0.08)
    rings = (ring_1, ring_2, ring_3, ring_4)

    # Outer ceremonial plazas
    opern_y = round(h(-212, 42) + 0.2, 2)
    opern = [(-236, 22), (-188, 22), (-188, 62), (-236, 62)]
    plaza(d, opern, opern_y, rim="ashlar")
    d.prop("rotunda_pavilion", -212, 42, 0.0, opern_y)
    d.keep_clear.append((-222, 32, -202, 52))

    akad_y = round(h(214, -46) + 0.2, 2)
    akad = [(190, -68), (238, -68), (238, -24), (190, -24)]
    plaza(d, akad, akad_y, rim="ashlar")
    d.prop("bell_campanile", 214, -46, 0.0, akad_y)
    d.keep_clear.append((206, -54, 222, -38))

    kaiser_y = round(h(-14, 212) + 0.2, 2)
    kaiser = [(-40, 192), (14, 192), (14, 232), (-40, 232)]
    plaza(d, kaiser, kaiser_y, rim="ashlar")
    d.prop("fountain", -14, 212, 0.0, kaiser_y)
    d.prop("triumphal_arch", -14, 236, 0.0, kaiser_y)
    d.keep_clear.append((-24, 202, -4, 244))

    nord_y = round(h(8, -210) + 0.2, 2)
    nordp = [(-18, -230), (34, -230), (34, -190), (-18, -190)]
    plaza(d, nordp, nord_y, rim="ashlar")
    d.prop("obelisk_monument", 8, -210, 0.0, nord_y)

    # Outer monumental squares at r ~ 550 m
    for px, pz, kind in ((-550, 0, "rotunda_pavilion"), (550, 0, "bell_campanile"), (0, -540, "statue_colossus"), (0, 540, "triumphal_arch")):
        py = round(h(px, pz) + 0.2, 2)
        plaza(d, [(px - 26, pz - 22), (px + 26, pz - 22), (px + 26, pz + 22), (px - 26, pz + 22)], py, rim="ashlar")
        d.prop(kind, px, pz, 0.0, py, scale=(1.2, 1.2, 1.2) if kind == "statue_colossus" else (1.0, 1.0, 1.0))
        d.keep_clear.append((px - 14, pz - 14, px + 14, pz + 14))

    # 16 Radial & cross-city avenues linking all 4 concentric rings into a dense 3.24 km^2 network
    radials = [
        Street(d, [(-14, 232), (-14, 370), (-14, 515), (-14, 735)], 11.0, name="Kaiserallee Sued", ends=(kaiser_y, None), max_grade=0.08),
        Street(d, [(8, -190), (8, -148), (14, -98)], 9.5, name="Palastallee Nord", ends=(nord_y, top_y), max_grade=0.10),
        Street(d, [(8, -230), (8, -370), (8, -515), (8, -735)], 10.5, name="Kronpromenade", ends=(nord_y, None), max_grade=0.08),
        Street(d, [(-236, 42), (-370, 42), (-520, 42), (-740, 42)], 10.0, name="Opernallee West", ends=(opern_y, None), max_grade=0.08),
        Street(d, [(238, -46), (370, -46), (520, -46), (740, -46)], 10.0, name="Akademieallee Ost", ends=(akad_y, None), max_grade=0.08),
        Street(d, [(-150, -145), (-260, -255), (-400, -390), (-530, -520)], 9.5, name="Nordwestboulevard", max_grade=0.08),
        Street(d, [(150, -145), (260, -255), (400, -390), (530, -520)], 9.5, name="Nordostboulevard", max_grade=0.08),
        Street(d, [(-150, 145), (-260, 255), (-400, 390), (-530, 520)], 9.5, name="Suedwestboulevard", max_grade=0.08),
        Street(d, [(150, 145), (260, 255), (400, 390), (530, 520)], 9.5, name="Suedostboulevard", max_grade=0.08),
        Street(d, [(-260, -680), (-260, -460), (-260, -220), (-260, 20), (-260, 260), (-260, 480), (-260, 680)], 8.5, name="Theaterachse West", max_grade=0.08),
        Street(d, [(260, -680), (260, -460), (260, -220), (260, 20), (260, 260), (260, 480), (260, 680)], 8.5, name="Kanzleiachse Ost", max_grade=0.08),
        Street(d, [(-680, -260), (-460, -260), (-220, -260), (20, -260), (260, -260), (480, -260), (680, -260)], 8.5, name="Nordquerstrasse", max_grade=0.08),
        Street(d, [(-680, 260), (-460, 260), (-220, 260), (20, 260), (260, 260), (480, 260), (680, 260)], 8.5, name="Suedquerstrasse", max_grade=0.08),
        Street(d, [(-460, -560), (-460, -260), (-460, 40), (-460, 300), (-460, 560)], 8.5, name="Westwall-Allee", max_grade=0.08),
        Street(d, [(460, -560), (460, -260), (460, 40), (460, 300), (460, 560)], 8.5, name="Ostwall-Allee", max_grade=0.08),
    ]

    # Curated monumental skyline across the 3.24 km^2 imperial capital
    _place_monument(d, "rotunda_pavilion", -102.0, -76.0, 0.4, pad_r=7.5)
    _place_monument(d, "bell_campanile", 104.0, -72.0, -0.3, pad_r=5.0)
    _place_monument(d, "obelisk_monument", 66.0, 56.0, 0.0, pad_r=4.8)
    _place_monument(d, "airship_mooring_mast", -116.0, 82.0, 0.8, pad_r=5.5)
    _place_monument(d, "airship_mooring_mast", 340.0, 220.0, -0.5, pad_r=5.8)
    _place_monument(d, "airship_mooring_mast", -340.0, -220.0, 0.6, pad_r=5.8)
    _place_monument(d, "airship_mooring_mast", 520.0, -340.0, 0.3, pad_r=5.8)
    _place_monument(d, "airship_mooring_mast", -520.0, 340.0, -0.3, pad_r=5.8)
    _place_monument(d, "glass_conservatory", 118.0, -64.0, 0.5, pad_r=8.0)
    _place_monument(d, "glass_conservatory", -360.0, 360.0, 0.2, pad_r=8.0)
    _place_monument(d, "statue_colossus", 360.0, 360.0, -0.4, pad_r=6.5, scale=(1.2, 1.2, 1.2))
    _place_monument(d, "statue_colossus", -360.0, -360.0, 0.5, pad_r=6.5, scale=(1.2, 1.2, 1.2))
    _place_monument(d, "clocktower_imperial", 460.0, -420.0, 0.4, pad_r=15.0, scale=(0.82, 0.85, 0.82))
    _place_monument(d, "triumphal_arch", 252.0, -46.0, math.pi / 2, pad_r=0.0)
    _place_monument(d, "triumphal_arch", -254.0, 42.0, math.pi / 2, pad_r=0.0)

    _landmarks(d, top_y, market_y, opern_y, akad_y, kaiser_y)
    _curated_frontages(d, bahnhof, suedstr, koenigsweg, hang_w, klippe, lanes, rings, radials)

    # 16 Curated high-level imperial skybridges
    for st, pt, cov, sty in (
        (koenigsweg, (34, 24), True, "civic"),
        (suedstr, (-32, 86), True, "baroque"),
        (lanes[3], (46, 80), False, "civic"),
        (lanes[2], (140, 106), True, "baroque"),
        (lanes[4], (-124, -56), True, "civic"),
        (lanes[5], (148, -44), False, "baroque"),
        (radials[0], (-14, 310), True, "civic"),
        (radials[0], (-14, 460), True, "baroque"),
        (radials[2], (8, -310), True, "baroque"),
        (radials[2], (8, -460), True, "civic"),
        (radials[3], (-320, 42), True, "civic"),
        (radials[4], (320, -46), True, "baroque"),
        (radials[9], (-260, 140), True, "civic"),
        (radials[10], (260, -140), True, "baroque"),
    ):
        pm = st.point(_closest(st, pt))
        nx, nz = -pm[3][1], pm[3][0]
        half = st.width * 0.5 + 1.8
        skybridge(d, (pm[0] - nx * half, pm[2] - nz * half), (pm[0] + nx * half, pm[2] + nz * half), pm[1] + 9.2, style=sty, covered=cov)

    all_streets = (bahnhof, suedstr, koenigsweg, hang_w, klippe, *rings, *lanes, *radials)
    for st in all_streets:
        lamps_along(d, st, 32.0)
    for st in (koenigsweg, suedstr, bahnhof, ring_1, ring_2):
        banners_along(d, st, 28.0)
    for st in (koenigsweg, suedstr, bahnhof, ring_1, ring_2):
        flora_along(d, st, ("planter_baroque", "hedge_trimmed"), spacing=26.0, start=10.0, both=True)
    plaza_planters(d, market, market_y, ("planter_baroque", "cypress"), inset=2.2)
    plaza_planters(d, crown, top_y, ("cypress", "planter_baroque"), inset=2.0)
    plaza_planters(d, opern, opern_y, ("cypress", "planter_baroque"), inset=2.2)
    plaza_planters(d, akad, akad_y, ("cypress", "planter_baroque"), inset=2.2)
    plaza_planters(d, kaiser, kaiser_y, ("planter_baroque", "cypress"), inset=2.2)
    plaza_planters(d, nordp, nord_y, ("cypress", "planter_baroque"), inset=2.2)
    plaza_planters(d, terrace, landing_y, ("planter_baroque",), inset=1.8, stride=2)
    plaza_planters(d, belvedere, bridge_y, ("planter_baroque",), inset=1.8, stride=2)

    grove = ring_grove(0.0, 0.0, 90.0, 840.0, 520, phase=0.2)
    place_grove(d, grove, ("cypress", "tree_a", "tree_b", "tree_autumn"), shrubs=("bush_wild", "hedge_trimmed"))

    for k, (ax, az, ay) in enumerate((
        (-64, -22, 92), (82, 54, 108), (-22, 148, 114), (10, -140, 112),
        (-280, -210, 122), (310, 220, 126), (-420, 320, 132), (440, -320, 128),
        (0, 480, 120), (0, -480, 124),
    )):
        d.prop("airship", ax, az, k * 1.45, ay, "deco", scale=(1.15, 1.15, 1.15))

    d.spawn = (-34.0, market_y, 60.0)
    d.spawn_yaw = math.pi
    d.weld()
    plan.emit()
    return d


def _closest(street, xz):
    pts = street.pts
    k = int(np.argmin(np.hypot(pts[:, 0] - xz[0], pts[:, 1] - xz[1])))
    return min(street.length, k * street.spacing)


def _connect(d, street, court):
    n = d.nav_node((court[0], court[1], court[2]), "plaza")
    if street.nodes:
        d.nav_edge(n, street.nodes[0], 4.0)


def _landmarks(d, top_y, market_y, opern_y, akad_y, kaiser_y):
    d.building("palast", -14, -84, 0.0, 9, 4, 8, top_y, "civic", "office", doors=[("front", 4, 0), ("back", 4, 0)], roof="gable",
               dormers=True, balconies=True, chimneys=3, crown="spire", arcade=True)
    d.building("dom", 28, -52, -math.pi / 2, 6, 4, 5, top_y, "baroque", "church", hall=True, doors=[("front", 1, 0), ("front", 3, 0)],
               roof="flat", chimneys=0, crown="spire", arcade=True)
    d.building("rathaus", -64, 72, math.pi / 2, 4, 4, 8, market_y, "civic", "office", doors=[("front", 1, 0), ("front", 2, 0)],
               dormers=True, balconies=True, crown="turret", arcade=True)
    d.building("zum_goldenen_zahnrad", -4, 72, -math.pi / 2, 3, 4, 7, market_y, "baroque", "tavern", doors=[("front", 1, 0)],
               sign="fabric_red", awning="fabric_red", chimneys=2, crown="cupola", balconies=True)
    d.building("markthalle", -14, 77, math.pi, 5, 3, 3, market_y, "brick", "market", hall=True, doors=[("front", 2, 0)], roof="flat",
               crown="dome", arcade=True)
    landmark(d, "staatsbibliothek", 204, -72, 0.0, 6, 4, 8, "civic", "office", y=akad_y,
             doors=[("front", 2, 0), ("front", 4, 0)], dormers=True, balconies=True, crown="spire", arcade=True)
    landmark(d, "kaiserliche_bank", 18, 224, -math.pi / 2, 5, 4, 8, "civic", "office", y=kaiser_y,
             doors=[("front", 2, 0)], balconies=True, crown="dome", arcade=True)


def _curated_frontages(d, bahnhof, suedstr, koenigsweg, hang_w, klippe, lanes, rings, radials):
    imperial_pat = [
        (3, 3, 7, "baroque", "shop", "dome"),
        (4, 3, 9, "civic", "office", "spire"),
        (3, 3, 7, "baroque", "tavern", "cupola"),
        (3, 3, 8, "civic", "home", "turret"),
        (4, 3, 9, "baroque", "shop", "dome"),
        (3, 3, 8, "civic", "office", "spire"),
    ]
    town_pat = [
        (3, 3, 7, "baroque", "shop", "cupola"),
        (3, 3, 7, "brick", "home", "turret"),
        (4, 3, 8, "civic", "office", "dome"),
        (3, 3, 7, "baroque", "tavern", "cupola"),
        (3, 3, 6, "brick", "workshop", None),
        (3, 3, 8, "civic", "shop", "spire"),
    ]
    outer_pat = [
        (3, 3, 6, "civic", "home", "turret"),
        (3, 3, 7, "baroque", "shop", "dome"),
        (3, 3, 6, "brick", "home", None),
        (4, 3, 7, "civic", "office", "cupola"),
        (3, 3, 7, "baroque", "tavern", "spire"),
        (3, 3, 6, "brick", "workshop", None),
    ]
    fill_row(d, koenigsweg, 1, 6.0, koenigsweg.length - 4.0, imperial_pat, "kw_l", balconies=True, awning="fabric_red", sign="fabric_red", arcade=True)
    fill_row(d, koenigsweg, -1, 6.0, koenigsweg.length - 4.0, imperial_pat[::-1], "kw_r", balconies=True, awning="fabric_blue", sign="fabric_blue", arcade=True)
    fill_row(d, suedstr, 1, 4.0, suedstr.length - 4.0, imperial_pat, "sued_w", balconies=True, awning="fabric_blue", sign="fabric_blue", arcade=True)
    fill_row(d, suedstr, -1, 4.0, suedstr.length - 4.0, imperial_pat[::-1], "sued_o", balconies=True, awning="fabric_green", sign="fabric_green", arcade=True)
    fill_row(d, bahnhof, 1, 4.0, bahnhof.length - 4.0, town_pat, "bhf_n", balconies=True, awning="fabric_green", sign="fabric_green", arcade=True)
    fill_row(d, bahnhof, -1, 4.0, bahnhof.length - 4.0, town_pat[::-1], "bhf_s", balconies=True, awning="fabric_red", sign="fabric_red")
    for st, tag in ((hang_w, "hw"), (klippe, "kl")):
        for side in (1, -1):
            fill_row(d, st, side, 3.0, st.length - 3.0, town_pat if side > 0 else town_pat[::-1], f"{tag}{'ab'[side < 0]}", balconies=True)

    awnings = ("fabric_red", "fabric_green", "fabric_blue")
    for k, lane in enumerate(lanes):
        for side in (1, -1):
            pat = imperial_pat if k % 2 == 0 else town_pat
            fill_row(d, lane, side, 3.0, lane.length - 3.0, pat if side > 0 else pat[::-1], f"lane{k}{'ab'[side < 0]}",
                     balconies=True, awning=awnings[k % 3], sign=awnings[(k + 1) % 3], arcade=(k < 3 and side > 0))

    for ri, ring in enumerate(rings):
        for side in (1, -1):
            pat = imperial_pat if ri < 2 else (town_pat if ri == 2 else outer_pat)
            fill_row(d, ring, side, 4.0, ring.length - 4.0, pat if side > 0 else pat[::-1], f"ring{ri}{'ab'[side < 0]}",
                     balconies=True, awning=awnings[ri % 3] if side > 0 else None, sign=awnings[ri % 3] if side > 0 else None,
                     arcade=(ri < 2 and side < 0))

    for k, rad in enumerate(radials):
        for side in (1, -1):
            pat = imperial_pat if k < 5 else (town_pat if k < 11 else outer_pat)
            fill_row(d, rad, side, 4.0, rad.length - 4.0, pat if side > 0 else pat[::-1], f"rad{k}{'ab'[side < 0]}",
                     balconies=True, awning=awnings[k % 3] if k < 9 else None, sign=awnings[(k + 1) % 3] if k < 9 else None,
                     arcade=(k < 5 and side > 0))
