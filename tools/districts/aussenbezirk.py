"""Aussenbezirk: fields, works and open country (city_aetherhaven.png, panel 6).

Expanded 840 x 840 m 100% hand-authored sunlit countryside valley: the thriving Dorfanger village green
and timber-framed town centre surrounded by three curated outer hamlets (Muehlendorf south across the
stone-bridged Muehlbach, Windberg along the northern windmill ridge with 8 windmills & the Grand Stone
Windmill, and Gutshof Ost with granary silos, orchards, and watch keeps) framed by autumn woodlands.
"""

import math

import numpy as np

from mmworld.city import Street, branch, bridge, edge_point, plaza, skybridge
from mmworld.lots import fill_row
from mmworld.scene import District
from mmworld.terrain import Terrain, fbm_2d, smoothstep
from mmworld.transit_sites import TransitPlan, lift, station

from .common import flora_along, landmark, lamps_along, place_grove, plaza_planters, quay, ring_grove

BOUNDS = (-900.0, -900.0, 900.0, 900.0)
URBAN = (-820.0, -820.0, 820.0, 820.0)
CORE = (-260.0, -260.0, 260.0, 260.0)
BANK_Y = 5.0
STREAM_FLOOR, STREAM_Y = 1.6, 3.4
STREAM_HALF = 6.0


def stream_z(x):
    x = np.asarray(x, dtype=np.float64)
    return 72.0 + 18.0 * np.sin(x / 72.0)


def relief(X, Z):
    rolling = 6.0 + 6.5 * fbm_2d(X, Z, 135.0, 3, 41) + 0.85 * fbm_2d(X, Z, 24.0, 3, 43)
    ridge = 38.0 * smoothstep(25.0, 240.0, -Z) * (0.85 + 0.28 * fbm_2d(X, Z, 110.0, 2, 47))
    alp = 1.0 - np.abs(fbm_2d(X, Z, 195.0, 4, 49))
    far = 148.0 * smoothstep(820.0, 1080.0, np.hypot(X, Z)) * (0.45 + 0.85 * alp * alp)
    dz = np.abs(Z - stream_z(X))
    near = smoothstep(10.0, 44.0, dz)
    land = BANK_Y + (rolling + ridge + far - BANK_Y) * near
    channel = (BANK_Y - STREAM_FLOOR) * (1.0 - smoothstep(STREAM_HALF - 1.0, STREAM_HALF + 2.5, dz))
    return land - channel


def _ground(x, z, y, slope):
    i = np.floor((x + 7.0 * np.sin(z / 31.0)) / 42.0)
    j = np.floor((z + 5.0 * np.sin(x / 27.0)) / 34.0)
    v = np.mod(np.sin(i * 127.1 + j * 311.7) * 43758.5453, 1.0)
    crop = np.where(v < 0.54, "field", np.where(v < 0.66, "dirt", "grass"))
    village = np.hypot(x, z - 10.0) < 110.0
    land = np.where(village, "grass", crop)
    return np.where(slope < 0.75, "rock", np.where(slope < 0.9, "grass", land))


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
    d = District("aussenbezirk", "AUSSENBEZIRK", "Felder, Anlagen und Weite", terrain, BOUNDS,
                 fog=(0.80, 0.72, 0.58), fog_density=0.0012)
    d.ground_rule = _ground
    d.sun_dir = [0.46, 0.52, 0.72]
    d.sun_color = [2.90, 2.20, 1.44]
    d.ambient = [0.21, 0.18, 0.14]
    d.ibl = 1.15
    d.time_of_day = 0.68
    plan = TransitPlan(d)
    h = d.terrain.natural_height

    _, west_court = station(d, plan, "innenstadt", -142.0, -6.0, math.pi / 2, building_style="rural")
    lift_x, lift_z = 138.0, 22.0
    lift_node, lift_court = lift(d, plan, "dietiefe", lift_x, lift_z, -math.pi / 2, y=round(h(lift_x, lift_z), 2))

    stream = [(float(x), float(stream_z(x))) for x in np.arange(-1080.0, 1081.0, 8.0)]

    # Central Dorfanger market square
    green_y = round(h(0.0, 10.0) + 0.2, 2)
    green = [(-19, -4), (-6, -7), (8, -6), (19, -2), (21, 12), (18, 25), (4, 27), (-10, 26), (-20, 18), (-22, 6)]
    plaza(d, green, green_y, material="flagstone", rim="ashlar")
    d.prop("fountain", 0.0, 10.0, 0.0, green_y)
    for sx, sz in ((-10, 4), (-11, 15), (10, 4), (10, 16)):
        yaw = math.atan2(-sx, 10 - sz)
        d.prop("stall", sx, sz, yaw, green_y)
        d.poi("stall", (sx, green_y, sz), yaw)
    for bx, bz in ((-4, 20), (5, 0)):
        yaw = math.atan2(-bx, 10 - bz)
        d.prop("bench", bx, bz, yaw, green_y)
        d.poi("bench", (bx, green_y, bz), yaw)
    d.poi("market", (0.0, green_y, 4.0), 0.0)

    # Outer valley hamlet squares
    mdorf_y = round(h(-150, 184) + 0.2, 2)
    plaza(d, [(-170, 166), (-130, 166), (-130, 202), (-170, 202)], mdorf_y, material="flagstone", rim="ashlar")
    d.prop("fountain", -150, 184, 0.0, mdorf_y)

    gut_y = round(h(230, -18) + 0.2, 2)
    plaza(d, [(210, -36), (250, -36), (250, 0), (210, 0)], gut_y, material="flagstone", rim="ashlar")

    _place_monument(d, "grand_wind_mill", 56.0, -42.0, -0.35, pad_r=10.5, scale=(1.35, 1.38, 1.35))
    _place_monument(d, "grand_wind_mill", -360.0, -290.0, 0.25, pad_r=9.5, scale=(1.15, 1.18, 1.15))
    _place_monument(d, "grand_wind_mill", 420.0, -310.0, -0.45, pad_r=9.5, scale=(1.15, 1.18, 1.15))

    # Main east-west country highway extending across the full 1800x1800 m valley
    land = Street(d, [west_court[::2], (-102, -4), (-68, 2), (-42, 6), (-23, 8)], 9.5, name="Landstrasse",
                  ends=(west_court[1], green_y), max_grade=0.07)
    d.nav_edge(land.nodes[0], d.nav_node(west_court, "plaza"), 4.0)
    west_ext = Street(d, [(-178, -6), (-320, -12), (-520, -18), (-740, -24)], 9.0, name="Westliche Reichsstrasse", max_grade=0.07)

    ost = Street(d, [(22, 10), (48, 14), (82, 18), (112, 22), lift_court[::2]], 9.5, name="Oststrasse",
                 ends=(green_y, lift_court[1]), max_grade=0.07)
    d.nav_edge(ost.nodes[-1], lift_node, 3.0)
    ost_ext = Street(d, [(154, 18), (186, 4), (210, -14)], 8.5, name="Gutshofstrasse", ends=(None, gut_y), max_grade=0.08)
    ost_far = Street(d, [(250, -18), (420, -24), (580, -26), (740, -28)], 8.5, name="Feldstrasse Ost", ends=(gut_y, None), max_grade=0.08)

    # Shimmering 1.8 km Muehlbach river + 7 stone bridges
    d.terrain.grade_corridor(np.array(stream), [STREAM_FLOOR] * len(stream), STREAM_HALF, 0.0, None, under=0.0)
    for (x0, z0), (x1, z1) in zip(stream, stream[1:]):
        w = STREAM_HALF + 0.4
        d.structure.quad("water", (x0, STREAM_Y, z0 - w), (x0, STREAM_Y, z0 + w), (x1, STREAM_Y, z1 + w), (x1, STREAM_Y, z1 - w),
                         facing=(0, 1, 0))
    for k in range(len(stream) - 1):
        (x0, z0), (x1, z1) = stream[k], stream[k + 1]
        if -680 < x0 < 680:
            for sgn in (-1, 1):
                quay(d, (x0, z0 + sgn * STREAM_HALF), (x1, z1 + sgn * STREAM_HALF), BANK_Y - 0.2, STREAM_FLOOR - 0.5, (0, -sgn))

    bridge_x = 8.0
    north_bank = float(stream_z(bridge_x)) - STREAM_HALF - 4.0
    south_bank = float(stream_z(bridge_x)) + STREAM_HALF + 4.0
    muehle = Street(d, [(4, 28), (6, 42), (bridge_x, north_bank)], 7.5, name="Muehlenweg", ends=(green_y, BANK_Y + 0.3), max_grade=0.09)
    bridge(d, (bridge_x, BANK_Y + 0.3, north_bank), (bridge_x, BANK_Y + 0.3, south_bank), 5.5, "stone", lamps=True)
    d.keep_clear.append((bridge_x - 6, north_bank - 2, bridge_x + 6, south_bank + 2))

    for bx_s in (-620.0, -400.0, -150.0, 186.0, 420.0, 620.0):
        nb, sb = float(stream_z(bx_s)) - STREAM_HALF - 4.0, float(stream_z(bx_s)) + STREAM_HALF + 4.0
        bridge(d, (bx_s, BANK_Y + 0.3, nb), (bx_s, BANK_Y + 0.3, sb), 5.0, "stone", lamps=True)
        d.keep_clear.append((bx_s - 6, nb - 2, bx_s + 6, sb + 2))

    wnb, wsb = float(stream_z(-150.0)) - STREAM_HALF - 4.0, float(stream_z(-150.0)) + STREAM_HALF + 4.0
    enb, esb = float(stream_z(186.0)) - STREAM_HALF - 4.0, float(stream_z(186.0)) + STREAM_HALF + 4.0

    sued = Street(d, [(bridge_x, south_bank), (10, 118), (-22, 152), (-86, 174), (-130, 184)], 7.5, name="Suedweg", material="dirt",
                  curb=None, ends=(BANK_Y + 0.3, mdorf_y), max_grade=0.09)
    sued_w = Street(d, [(-170, 184), (-340, 188), (-540, 182), (-740, 176)], 7.5, name="Muehlendorfer Weg", material="dirt", curb=None,
                    ends=(mdorf_y, None), max_grade=0.08)
    sued_s = Street(d, [(-150, 202), (-150, 340), (-80, 460), (40, 480), (220, 460), (440, 440), (660, 400)], 7.5,
                    name="Ackerlandring Sued", material="dirt", curb=None, ends=(mdorf_y, None), max_grade=0.08)
    sued_ost = Street(d, [(12, 134), (78, 146), (146, 148), (186, esb)], 7.0, name="Ackerweg", material="dirt", curb=None,
                      ends=(None, BANK_Y + 0.3), max_grade=0.09)
    sued_far_e = Street(d, [(186, esb + 8), (320, 176), (520, 186), (720, 176)], 7.0, name="Weideweg Ost", material="dirt", curb=None,
                        max_grade=0.08)
    west_bridge_n = Street(d, [(-150, wnb), (-150, 24), (-150, -6)], 7.5, name="Bachbrueckenweg West", ends=(BANK_Y + 0.3, None), max_grade=0.09)
    west_bridge_s = Street(d, [(-150, wsb), (-150, 134), (-150, 166)], 7.5, name="Muehlendorfstrasse", ends=(BANK_Y + 0.3, mdorf_y), max_grade=0.09)
    east_bridge_n = Street(d, [(186, enb), (196, 26), (218, 0)], 7.5, name="Gutshofbruecke", ends=(BANK_Y + 0.3, gut_y), max_grade=0.09)

    # Extended southern valley roads & northern ridge avenues spanning +-740 m
    south_outer = [
        Street(d, [(-680, 340), (-420, 340), (-150, 340), (140, 340), (420, 340), (680, 340)], 7.5, name="Suedliche Kornstrasse", material="dirt", curb=None, max_grade=0.08),
        Street(d, [(-640, 560), (-320, 560), (0, 560), (320, 560), (640, 560)], 7.5, name="Suedring Feld", material="dirt", curb=None, max_grade=0.08),
        Street(d, [(-460, 710), (-160, 710), (160, 710), (460, 710)], 7.0, name="Suedlicher Talrand", material="dirt", curb=None, max_grade=0.08),
        Street(d, [(-400, float(stream_z(-400)) + STREAM_HALF + 4.0), (-400, 340), (-400, 560), (-400, 710)], 7.5, name="Westliche Muehlenachse", material="dirt", curb=None, max_grade=0.09),
        Street(d, [(420, float(stream_z(420)) + STREAM_HALF + 4.0), (420, 340), (420, 560), (420, 710)], 7.5, name="Oestliche Muehlenachse", material="dirt", curb=None, max_grade=0.09),
    ]

    kamm = Street(d, [(-720, -130), (-480, -124), (-240, -122), (0, -118), (240, -126), (480, -120), (720, -124)],
                  8.0, name="Kammweg", material="dirt", curb=None, max_grade=0.10)
    kamm_nord = Street(d, [(-700, -280), (-440, -274), (-160, -280), (160, -274), (440, -280), (700, -274)], 7.5,
                       name="Windbergring Nord", material="dirt", curb=None, max_grade=0.09)
    kamm_hoch = Street(d, [(-640, -450), (-320, -446), (0, -452), (320, -446), (640, -450)], 7.5, name="Hoehenkamm", material="dirt", curb=None,
                       max_grade=0.09)
    kamm_gipfel = Street(d, [(-540, -640), (-180, -636), (180, -640), (540, -636)], 7.0, name="Gipfelstrasse Nord", material="dirt", curb=None,
                         max_grade=0.09)

    top = edge_point(kamm, (6, -120), (20, -90))
    hoehe = Street(d, [(-10, -7), (-16, -28), (30, -48), (-22, -68), (34, -88), (top[0], top[2])], 7.5, name="Hoehenweg",
                   ends=(green_y, top[1]), max_grade=0.11)
    upper = branch(d, hoehe, (34, -88), [(120, -90), (280, -86), (480, -90), (680, -86)], 7.5, name="Obere Hangterrasse", max_grade=0.06)
    lower = branch(d, hoehe, (30, -48), [(82, -50), (156, -46), (210, -36)], 7.5, name="Untere Hangterrasse", max_grade=0.05)
    westhang = branch(d, hoehe, (-22, -68), [(-140, -66), (-320, -62), (-520, -64), (-700, -60)], 7.5, name="Westhang", max_grade=0.06)
    north_climbs = [
        Street(d, [(xc, -62), (xc, -280), (xc, -450), (xc, -638)], 7.5, name=f"Windmuehlensteig_{int(xc)}", max_grade=0.10)
        for xc in (-420.0, -180.0, 180.0, 420.0)
    ]

    # 16 ridge windmills + rural monuments across the 3.24 km^2 valley
    for k, (wx, wz) in enumerate((
        (-620, -162), (-480, -158), (-340, -152), (-210, -150), (-90, -142), (-24, -142), (48, -146), (132, -142),
        (240, -154), (360, -156), (510, -158), (640, -162), (-280, -360), (280, -360), (-120, -540), (120, -540),
    )):
        wy = round(h(wx, wz), 2)
        d.terrain.grade_polygon([(wx - 4.5, wz - 4.5), (wx + 4.5, wz - 4.5), (wx + 4.5, wz + 4.5), (wx - 4.5, wz + 4.5)],
                                wy, margin=0.4, shoulder=4.0, under=0.22)
        d.prop("windmill", wx, wz, math.pi + 0.2 * k, wy, scale=(1.15, 1.15, 1.15))
        d.keep_clear.append((wx - 10, wz - 6, wx + 10, wz + 6))

    for kx, kz in ((-128, -92), (274, -196), (-540, -360), (540, -360), (-480, 460), (480, 460)):
        _place_monument(d, "stone_watch_keep", float(kx), float(kz), 0.3, pad_r=5.5)
    for cx, cz in ((-76, 44), (-228, 244), (320, 260), (-320, -210)):
        _place_monument(d, "chapel_bell_gable", float(cx), float(cz), -0.2, pad_r=6.6)
    for gx, gz in ((98, 50), (276, 42), (-232, 126), (-520, 240), (520, 240), (0, 390)):
        _place_monument(d, "granary_silo_pair", float(gx), float(gz), 0.4, pad_r=8.6)
    for px, pz in ((-44, 108), (64, 102), (-268, 44), (340, 120), (-340, 280), (240, 490)):
        _place_monument(d, "wooden_wind_pump", float(px), float(pz), 0.6, pad_r=4.5)
    _place_monument(d, "rotunda_pavilion", 148.0, -24.0, 0.0, pad_r=7.5)
    _place_monument(d, "obelisk_monument", 0.0, -356.0, 0.0, pad_r=5.0)

    # Named village & hamlet landmarks
    landmark(d, "dorfkirche", 4, -10, 0.0, 3, 5, 4, "rural", "church", y=green_y, hall=True, doors=[("front", 1, 0)], roof="gable",
             chimneys=0, crown="spire")
    landmark(d, "zum_goldenen_halm", -2, 29, math.pi, 4, 3, 6, "rural", "tavern", y=green_y, doors=[("front", 1, 0)], sign="fabric_red",
             crown="cupola")
    landmark(d, "dorfladen", 24, 18, -math.pi / 2, 3, 3, 5, "rural", "shop", y=green_y, doors=[("front", 1, 0)], shopfront=True,
             awning="fabric_green", sign="fabric_green")
    landmark(d, "wassermuehle", 2.0, 60.0, math.pi / 2, 3, 4, 6, "rural", "mill", y=BANK_Y + 0.3, doors=[("front", 1, 0)],
             roof="gable", crown="turret")
    landmark(d, "kornspeicher", 50, 8, 0.0, 4, 4, 4, "rural", "warehouse", hall=True, doors=[("front", 2, 0)], roof="gable", chimneys=0)
    landmark(d, "gutshaus_ost", 224, -44, 0.0, 6, 4, 6, "rural", "office", y=gut_y, doors=[("front", 2, 0), ("front", 4, 0)],
             balconies=True, crown="cupola")
    landmark(d, "muehlendorf_schenke", -124, 198, -math.pi / 2, 4, 3, 5, "rural", "tavern", y=mdorf_y, doors=[("front", 2, 0)],
             sign="fabric_red", crown="turret")

    _curated_frontages(d, land, west_ext, ost, ost_ext, ost_far, muehle, hoehe, sued, sued_w, sued_s, sued_ost, sued_far_e,
                       west_bridge_n, west_bridge_s, east_bridge_n, kamm, kamm_nord, kamm_hoch, kamm_gipfel, westhang, upper, lower,
                       north_climbs, south_outer)

    # Covered timber village skybridges
    for st in (land, ost, west_ext, ost_far):
        pm = st.point(st.length * 0.45)
        nx, nz = -pm[3][1], pm[3][0]
        half = st.width * 0.5 + 1.5
        skybridge(d, (pm[0] - nx * half, pm[2] - nz * half), (pm[0] + nx * half, pm[2] + nz * half), pm[1] + 8.4, style="rural", covered=True)

    for st in (land, west_ext, ost, ost_ext, ost_far, muehle, hoehe, sued, upper, lower, westhang, kamm):
        lamps_along(d, st, 36.0)
    for k, (cx, cz) in enumerate(((58, 12), (-60, 12), (30, 114), (-40, 124), (-166, 174), (240, -8))):
        d.prop(("crates", "barrels")[k % 2], cx, cz, 0.4 * k, round(d.terrain.height(cx, cz), 2), "deco")
    for st in (land, ost, muehle, sued, sued_w, ost_ext, upper, lower):
        flora_along(d, st, ("bush_wild",), spacing=26.0, start=10.0, both=True)
    plaza_planters(d, green, green_y, ("bush_wild", "planter_baroque"), inset=2.0)

    grove = ring_grove(0.0, 0.0, 75.0, 845.0, 720, phase=0.25)
    place_grove(d, grove, ("tree_autumn", "tree_autumn", "tree_a", "tree_b", "tree_c", "conifer"), shrubs=("bush_wild",))

    for k, (ax, az, ay) in enumerate((
        (-42, 64, 96), (92, -72, 110), (-320, -240, 118), (340, 260, 122),
        (-480, 340, 126), (480, -340, 124),
    )):
        d.prop("airship", ax, az, k * 1.6 + 0.5, ay, "deco", scale=(1.15, 1.15, 1.15))

    d.spawn = (0.0, green_y, 20.0)
    d.spawn_yaw = math.pi
    d.wet.append(lambda x, z: np.abs(np.asarray(z) - stream_z(x)) < STREAM_HALF + 4.0)
    d.weld()
    plan.emit()
    return d


def _curated_frontages(d, land, west_ext, ost, ost_ext, ost_far, muehle, hoehe, sued, sued_w, sued_s, sued_ost, sued_far_e,
                       west_bridge_n, west_bridge_s, east_bridge_n, kamm, kamm_nord, kamm_hoch, kamm_gipfel, westhang, upper, lower,
                       north_climbs, south_outer):
    village_pat = [
        (3, 3, 5, "rural", "shop", "cupola"),
        (3, 3, 6, "rural", "home", "turret"),
        (3, 3, 5, "rural", "workshop", None),
        (3, 3, 6, "rural", "tavern", "cupola"),
        (3, 3, 5, "rural", "home", None),
        (3, 3, 6, "brick", "home", "turret"),
    ]
    farm_pat = [
        (3, 3, 4, "rural", "home", None),
        (4, 3, 4, "rural", "warehouse", None),
        (3, 3, 5, "rural", "mill", "turret"),
        (3, 3, 4, "rural", "home", None),
        (4, 3, 5, "rural", "workshop", "cupola"),
    ]
    terrace_pat = [
        (3, 3, 5, "rural", "home", None),
        (3, 3, 6, "rural", "tavern", "cupola"),
        (3, 3, 5, "rural", "workshop", None),
        (3, 3, 6, "rural", "home", "turret"),
        (3, 3, 5, "rural", "warehouse", None),
    ]
    for st, tag, awn in ((land, "land", "fabric_green"), (ost, "ost", "fabric_red"), (muehle, "mue", None),
                         (west_bridge_n, "wbn", None), (west_bridge_s, "wbs", "fabric_green"), (east_bridge_n, "ebn", "fabric_red"),
                         (ost_ext, "oste", "fabric_red")):
        for side in (1, -1):
            fill_row(d, st, side, 4.0, st.length - 4.0, village_pat if side > 0 else village_pat[::-1], f"{tag}{'ab'[side < 0]}",
                     gap=0.45, awning=awn if side > 0 else None, sign=awn if side > 0 else None)
    for st, tag in ((upper, "ober"), (lower, "unter"), (westhang, "west"), (west_ext, "wext"), (ost_far, "ofar")):
        for side in (1, -1):
            fill_row(d, st, side, 4.0, st.length - 4.0, terrace_pat if side > 0 else terrace_pat[::-1], f"{tag}{'ab'[side < 0]}",
                     gap=0.85, balconies=True, max_below=3)
    for st, tag in ((hoehe, "hoe"), (sued, "sued"), (sued_w, "suedw"), (sued_s, "sueds"),
                    (sued_ost, "acker"), (sued_far_e, "weide"), (kamm, "kamm"), (kamm_nord, "kammn"),
                    (kamm_hoch, "kammh"), (kamm_gipfel, "kammg"),
                    *[(s, f"nc{i}") for i, s in enumerate(north_climbs)],
                    *[(s, f"so{i}") for i, s in enumerate(south_outer)]):
        for side in (1, -1):
            fill_row(d, st, side, 5.0, st.length - 5.0, farm_pat if side > 0 else farm_pat[::-1], f"{tag}{'ab'[side < 0]}",
                     gap=3.2, dormers=False, max_below=2)
