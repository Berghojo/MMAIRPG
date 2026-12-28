import math

import numpy as np

from mmworld.city import Street, plaza, skybridge, stairs
from mmworld.lots import fill_row
from mmworld.scene import District
from mmworld.terrain import Terrain, fbm_2d, smoothstep
from mmworld.transit_sites import TransitPlan, lift, station

from .common import (
    banners_along,
    build_perimeter_wall,
    clipped_street,
    flora_along,
    furnish_park,
    furnish_plaza_life,
    furnish_street_ambient,
    gate_roads,
    lamps_along,
    landmark,
    monument,
    organic_ring,
    organic_spoke,
    place_grove,
    plaza_planters,
    poly_circle,
    ring_grove,
    road_bridge,
    showpiece_square,
    water,
    water_gates,
)

BOUNDS = (-1800.0, -1800.0, 1800.0, 1800.0)
URBAN = (-1320.0, -1320.0, 1320.0, 1320.0)
CORE = (-320.0, -320.0, 320.0, 320.0)
RIVER_HALF = 22.0
CATHEDRAL = (7.0, -132.0)
PALACE = (-45.0, 30.0)
PALACE_BACK_SLOPE, PALACE_SIDE_SLOPE = 13.0, 8.0
RIVER_BANK = 5.5


def wall_r(a):
    return 1120.0 + 105.0 * np.sin(2.0 * a + 0.4) + 68.0 * np.cos(3.0 * a - 0.8) + 34.0 * np.sin(5.0 * a + 1.1)


def river_z(x):
    return 700.0 + 90.0 * np.sin(x / 310.0) + 30.0 * np.cos(x / 150.0)


def relief(X, Z):
    r = np.hypot(X, Z)
    a = np.arctan2(X, Z)
    hill = 52.0 * np.exp(-(((X - 15.0) / 190.0) ** 2 + ((Z + 85.0) / 200.0) ** 2))
    shoulder = 20.0 * np.exp(-(((X + 240.0) / 230.0) ** 2 + ((Z + 95.0) / 230.0) ** 2))
    east_h = 18.0 * np.exp(-(((X - 460.0) / 290.0) ** 2 + ((Z + 280.0) / 280.0) ** 2))
    river = -6.5 * np.exp(-((Z - river_z(X)) / 32.0) ** 2)
    rough = 3.8 * fbm_2d(X, Z, 175.0, 4, 11) + 0.95 * fbm_2d(X, Z, 42.0, 3, 23)
    ridge = 1.0 - np.abs(fbm_2d(X, Z, 260.0, 4, 5))
    mountains = 185.0 * smoothstep(wall_r(a) + 75.0, wall_r(a) + 460.0, r) * (0.5 + 0.8 * ridge * ridge)
    return 5.0 + hill + shoulder + east_h + river + rough + mountains


PARKS = ((-560.0, -420.0, 125.0, 95.0), (570.0, 320.0, 115.0, 88.0))


def _ground(x, z, y, slope):
    """Paved city on masonry terraces; lawn only in the parks and outside the wall."""
    natural = np.where(slope < 0.72, "rock", np.where(slope < 0.9, "dirt", "grass"))
    park = np.zeros(np.shape(x), bool)
    for cx, cz, rx, rz in PARKS:
        park |= ((x - cx) / rx) ** 2 + ((z - cz) / rz) ** 2 < 1.0
    in_town = np.hypot(x, z) < wall_r(np.arctan2(x, z)) - 4.0
    court = fbm_2d(x, z, 46.0, 2, 17)
    paved = np.where(slope < 0.80, "ashlar_dark", np.where(court > 0.12, "cobble_dark", "flagstone"))
    return np.where(in_town & ~park, paved, natural)


def _place_palace(d, y):
    x, z = PALACE

    def slope_width(px, pz):
        behind = np.maximum(z - 15 - pz, 0.0)
        beside = np.maximum(np.abs(px - x) - 32, 0.0)
        facing_back = smoothstep(0.7, 1.0, behind / np.maximum(np.hypot(behind, beside), 1e-6))
        return PALACE_SIDE_SLOPE + (PALACE_BACK_SLOPE - PALACE_SIDE_SLOPE) * facing_back

    d.terrain.grade_polygon([(x - 32, z - 15), (x + 32, z - 15), (x + 32, z + 23), (x - 32, z + 23)], y, margin=0.4, shoulder=PALACE_BACK_SLOPE, under=0.3, narrowed=slope_width)
    d.keep_clear.append((x - 34, z - 17, x + 34, z + 26))
    d.add_wall_opening((x - 32, z + 22), (x + 32, z + 22), 3.0)
    d.prop("kuppelpalast", x, z, 0.0, y)
    for off in (-24.0, -14.0, 0.0, 14.0, 24.0):
        d.light((x + off, y + 5.0, z + 20.0), 20.0, (1.0, 0.74, 0.42), 2.6)
    d.light((x, y + 46.0, z + 14.0), 40.0, (1.0, 0.78, 0.46), 3.0)


def _place_cathedral(d, y):
    x, z = CATHEDRAL
    d.keep_clear.append((x - 44, z - 31, x + 44, z + 38))
    d.prop("koenigsdom", x, z, 0.0, y)
    for off, height in ((-30.0, 9.0), (-12.0, 9.0), (12.0, 9.0), (30.0, 9.0), (0.0, 34.0)):
        d.light((x + off, y + height, z + 33.0), 26.0, (1.0, 0.76, 0.44), 3.0)
    d.light((x, y + 96.0, z + 8.0), 80.0, (1.0, 0.78, 0.42), 4.2)
    d.light((x, y + 116.0, z - 6.0), 60.0, (1.0, 0.80, 0.48), 4.0)


def _inside(x, z):
    a = math.atan2(x, z)
    return math.hypot(x, z) < float(wall_r(a)) - 26.0


TOWN_FLOORS = (-1, 0, 0, 1, 0, 1)
TOWN_ROOFS = (("mansard", 58), ("gable", 6))


def _quarter_style(x, z, style, crown, k):
    if z > float(river_z(x)) - 25.0:
        return ("residence", "brick", "palace")[k % 3], ("cupola" if k % 4 == 0 else None)
    if math.hypot(x - 10.0, z + 75.0) < 280.0:
        return ("palace", "minster", "residence")[k % 3], ("dome", "spire", "turret")[(k // 3) % 3]
    if x < -240.0 and z < 420.0:
        return ("palace", "residence", "palace")[k % 3], ("dome", "turret", "cupola")[(k // 3) % 3]
    if x > 210.0:
        return ("residence", "minster", "palace")[k % 3], ("turret", "spire", "cupola")[(k // 3) % 3]
    return ("palace", "residence", "minster")[k % 3], ("turret", "cupola", "dome")[(k // 3) % 3]


def _closest(street, xz):
    pts = street.pts
    k = int(np.argmin(np.hypot(pts[:, 0] - xz[0], pts[:, 1] - xz[1])))
    return min(street.length, k * street.spacing)


def _connect(d, street, court):
    n = d.nav_node((court[0], court[1], court[2]), "plaza")
    if street.nodes:
        d.nav_edge(n, street.nodes[0], 4.0)


def build():
    terrain = Terrain(relief, bounds=BOUNDS, urban=URBAN, core=CORE, margin=240.0, coarse=8.0)
    d = District("innenstadt", "INNENSTADT", "Macht, Pracht und Politik", terrain, BOUNDS,
                 fog=(1.60, 1.28, 1.04), fog_density=0.0065)
    d.ground_rule = _ground
    d.sun_dir = [0.46, 0.50, 0.73]
    d.sun_color = [3.10, 2.34, 1.58]
    d.ambient = [0.20, 0.17, 0.15]
    plan = TransitPlan(d)
    h = d.terrain.natural_height

    _, west_court = station(d, plan, "industriebezirk", -260.0, 36.0, math.pi / 2)
    _, south_court = station(d, plan, "aussenbezirk", -48.0, 275.0, math.pi)
    _, north_court = station(d, plan, "wissenschaftsbezirk", 110.0, -255.0, 0.0, tunnel=(True, False))
    lift_node, lift_court = lift(d, plan, "dietiefe", 245.0, 44.0, -math.pi / 2)

    river_pts = [(float(x), float(river_z(x))) for x in np.arange(-1750.0, 1751.0, 20.0)]
    d.terrain.grade_corridor(np.array(river_pts), [0.5] * len(river_pts), RIVER_HALF, 6.0, None, under=0.0)
    for (x0, z0), (x1, z1) in zip(river_pts, river_pts[1:]):
        water(d, [(x0, z0 - RIVER_HALF), (x1, z1 - RIVER_HALF), (x1, z1 + RIVER_HALF), (x0, z0 + RIVER_HALF)], 2.2)
    d.wet.append(lambda x, z: np.abs(np.asarray(z) - river_z(np.asarray(x))) < RIVER_HALF + 4.0)

    wall_pts = [(float(wall_r(2.0 * math.pi * k / 84)) * math.sin(2.0 * math.pi * k / 84),
                 float(wall_r(2.0 * math.pi * k / 84)) * math.cos(2.0 * math.pi * k / 84)) for k in range(85)]
    gates = [
        (float(wall_r(a)) * math.sin(a), float(wall_r(a)) * math.cos(a), a + math.pi * 0.5)
        for a in (0.0, math.pi * 0.5, math.pi, 1.5 * math.pi)
    ]
    wall_pts, river_gates = water_gates(wall_pts, lambda x, z: z - river_z(x), RIVER_BANK, (1.0, 1.0, 1.0))
    build_perimeter_wall(d, wall_pts, height=24.0, thick=7.0, material="ashlar", tower_spacing=240.0, gates=gates + river_gates)

    market_y = round(h(-40, 88) + 0.2, 2)
    market = [(-78, 52), (-10, 52), (-6, 114), (-68, 120)]
    plaza(d, market, market_y)
    _place_palace(d, market_y)
    d.prop("fountain", -40, 88, 0.0, market_y)
    d.light((-40.0, market_y + 3.1, 88.0), 24.0, (1.0, 0.74, 0.42), 14.0)
    d.prop("market_gazebo", -22, 102, 0.3, market_y)
    d.prop("statue_colossus", -56, 104, math.pi * 0.85, market_y, scale=(1.2, 1.2, 1.2))
    d.keep_clear.append((-64, 96, -48, 112))
    for sx, sz in ((-60, 72), (-48, 72), (-24, 70), (-58, 92)):
        face = math.pi if sz < 88 else 0.0
        d.poi("market", (sx, market_y, sz + (1.6 if sz < 88 else -1.6)), face)
    for bx, bz in ((-46, 106), (-32, 106)):
        d.prop("bench", bx, bz, math.pi, market_y)
        d.poi("bench", (bx, market_y, bz), math.pi)

    koenigsweg = Street(d, [(-8, 62), (48, 48), (110, 22), (138, -16), (86, -40), (22, -46), (-38, -56), (-18, -88)], 11.5,
                        name="Koenigsweg", ends=(market_y, None), max_grade=0.11)
    top_y = round(float(koenigsweg.y[-1]), 2)
    crown = [(-44, -80), (58, -80), (60, -164), (-40, -164)]
    plaza(d, crown, top_y)
    d.prop("statue", 38, -88, 0.0, top_y)
    _place_cathedral(d, top_y)
    d.keep_clear.append((-42.0, -86.0, -24.0, -68.0))
    for gx in (6, 26):
        d.poi("guard", (gx, top_y, -91), 0.0)

    bahnhof = Street(d, [west_court[::2], (-195, 42), (-132, 62), (-74, 82)], 10.0, name="Bahnhofstrasse", ends=(west_court[1], market_y))
    suedstr = Street(d, [south_court[::2], (-46, 215), (-44, 162), (-42, 118)], 10.5, name="Suedstrasse", ends=(south_court[1], market_y))
    _connect(d, bahnhof, west_court)
    _connect(d, suedstr, south_court)
    d.prop("triumphal_arch", -45.0, 185.0, 0.0, float(suedstr.point(_closest(suedstr, (-45, 185)))[1]))
    d.keep_clear.append((-58.0, 174.0, -32.0, 196.0))

    klippe = Street(d, [(134, -10), (178, 14), (212, 32), lift_court[::2]], 7.5, name="Klippenweg", ends=(None, lift_court[1]))
    d.nav_edge(lift_node, klippe.nodes[-1], 3.0)
    stairs(d, (north_court[0], north_court[1], north_court[2]), (54, top_y, -142), 6.5, "ashlar", rail=True)

    opern_y = round(h(-430, 65) + 0.2, 2)
    opern = poly_circle(-430, 65, 44, 36, 12, 0.06)
    plaza(d, opern, opern_y, rim="ashlar")
    d.prop("rotunda_pavilion", -430, 65, 0.0, opern_y)
    d.keep_clear.append((-444, 52, -416, 78))

    akad_y = round(h(420, -85) + 0.2, 2)
    akad = poly_circle(420, -85, 42, 36, 12, 0.06)
    plaza(d, akad, akad_y, rim="ashlar")
    d.prop("bell_campanile", 420, -85, 0.0, akad_y)
    d.keep_clear.append((410, -95, 430, -75))

    kaiser_y = round(h(-26, 400) + 0.2, 2)
    kaiser = poly_circle(-26, 400, 44, 34, 12, 0.06)
    plaza(d, kaiser, kaiser_y, rim="ashlar")
    d.prop("fountain", -26, 400, 0.0, kaiser_y)
    d.prop("triumphal_arch", -26, 432, 0.0, kaiser_y)
    d.keep_clear.append((-38, 388, -14, 442))
    d.prop("royal_carriage", -4, 396, 1.9, kaiser_y)
    d.prop("royal_carriage", -404, 74, -0.5, opern_y)


    squares = [
        showpiece_square(d, "senate_palace", 70.0, 480.0, 0.0, material="flagstone", rim="ashlar"),
        showpiece_square(d, "twin_minster", -400.0, 440.0, 2.4, material="flagstone", rim="ashlar"),
        showpiece_square(d, "aether_clock_spire", 500.0, -400.0, -0.9, material="flagstone", rim="ashlar"),
        showpiece_square(d, "steam_works", -190.0, 775.0, math.pi, material="cobble_dark", rim="ashlar_dark"),
    ]

    web_streets = []
    for ri, r in enumerate(range(180, 1110, 56)):
        pts = organic_ring(0.0, 0.0, float(r), n=56, wob1=0.068, wob2=0.040, ph1=0.2 + ri * 0.40, ph2=1.4 + ri * 0.26)
        web_streets += clipped_street(d, pts, 9.2 if ri % 3 == 0 else 7.4, f"Ring_{ri}", _inside, max_grade=0.09)

    for k in range(16):
        ang = 0.2 + 2.0 * math.pi * k / 16.0
        pts = organic_spoke(0.0, 0.0, 155.0, 1180.0, ang, bend=0.09 * (1 if k % 2 == 0 else -1), n=16, ph=k * 0.6)
        web_streets += clipped_street(d, pts, 8.8, f"Spoke1_{k}", _inside, max_grade=0.09)

    for k in range(16):
        ang = 0.2 + 2.0 * math.pi * (k + 0.5) / 16.0
        pts = organic_spoke(0.0, 0.0, 320.0, 1180.0, ang, bend=0.075 * (-1 if k % 2 == 0 else 1), n=14, ph=k * 0.9 + 1.0)
        web_streets += clipped_street(d, pts, 7.4, f"Spoke2_{k}", _inside, max_grade=0.09)

    for k in range(32):
        ang = 0.2 + 2.0 * math.pi * (k + 0.5) / 32.0
        pts = organic_spoke(0.0, 0.0, 580.0, 1180.0, ang, bend=0.055 * (1 if k % 2 == 0 else -1), n=10, ph=k * 0.5)
        web_streets += clipped_street(d, pts, 6.6, f"Spoke3_{k}", _inside, max_grade=0.09)

    for bx in (-660.0, -340.0, -25.0, 290.0, 610.0):
        rz = float(river_z(bx))
        y_b = round(max(float(h(bx, rz - 30.0)), float(h(bx, rz + 30.0))) + 0.8, 2)
        web_streets += road_bridge(d, (bx, y_b, rz - RIVER_HALF - 6.0), (bx, y_b, rz + RIVER_HALF + 6.0), 8.5, "stone",
                                   name=f"Flussbruecke_{int(bx)}", pier_at=(0.3, 0.7), lamps=True)
    web_streets += gate_roads(d, gates)

    for mx, mz, kind in (
        (-165, -135, "rotunda_pavilion"), (170, -130, "bell_campanile"), (125, 115, "obelisk_monument"),
        (380, 260, "airship_mooring_mast"), (-560, -420, "glass_conservatory"), (640, 520, "statue_colossus"),
        (-640, -560, "statue_colossus"), (780, -680, "clocktower_imperial"),
        (-150, 235, "imperial_colonnade"), (330, -190, "imperial_colonnade"), (-360, -200, "imperial_colonnade"),
        (150, 400, "imperial_colonnade"), (570, 320, "imperial_colonnade"),
    ):
        monument(d, kind, float(mx), float(mz))
    furnish_park(d, -560.0, -420.0, 125.0, 95.0, ("cypress", "tree_a", "tree_b", "tree_autumn"), ("bush_wild", "hedge_trimmed", "planter_baroque"),
                 gazebos=0)
    furnish_park(d, 570.0, 320.0, 115.0, 88.0, ("cypress", "tree_a", "tree_autumn"), ("planter_baroque", "hedge_trimmed"))

    d.building("rathaus", -78, 108, math.pi / 2, 5, 4, 5, market_y, "palace", "office", doors=[("front", 2, 0)],
               dormers=True, balconies=True, crown="turret", arcade=True)
    d.building("zum_goldenen_zahnrad", -2, 110, -math.pi / 2, 4, 4, 4, market_y, "residence", "tavern", doors=[("front", 1, 0)],
               sign="fabric_red", awning="fabric_red", chimneys=2, crown="cupola", balconies=True)
    landmark(d, "staatsbibliothek", 420, -132, 0.0, 6, 4, 6, "minster", "office", y=akad_y,
             doors=[("front", 3, 0)], dormers=True, balconies=True, crown="spire", arcade=True)
    landmark(d, "opernhaus", -482, 65, math.pi / 2, 7, 5, 5, "palace", "hall", y=opern_y,
             doors=[("front", 3, 0)], balconies=True, crown="dome", arcade=True)

    imperial_pat = [
        (5, 4, 5, "palace", "office", "dome"),
        (4, 4, 4, "residence", "shop", "turret"),
        (4, 3, 4, "palace", "tavern", "cupola"),
        (6, 4, 5, "minster", "home", "spire"),
        (5, 4, 4, "residence", "shop", "dome"),
        (3, 4, 4, "palace", "home", None),
    ]
    core_streets = [koenigsweg, suedstr, bahnhof, klippe]
    awnings = ("fabric_red", "fabric_green", "fabric_blue")
    for idx, st in enumerate(core_streets + web_streets):
        for side in (1, -1):
            pat = imperial_pat if side > 0 else imperial_pat[::-1]
            fill_row(d, st, side, 4.0, st.length - 4.0, pat, f"in_{idx}_{'ab'[side < 0]}",
                     balconies=(idx % 2 == 0 or idx < 32), awning=awnings[(idx + (0 if side > 0 else 1)) % 3],
                     sign=awnings[(idx + 2) % 3] if idx % 2 == 0 or idx < 36 else None, arcade=(idx < 10 and side > 0),
                     style_fn=_quarter_style, courtyards=True, floor_variation=TOWN_FLOORS, pitched_roofs=TOWN_ROOFS)

    for st in core_streets[:3] + web_streets[:14]:
        if st.length < 40.0:
            continue
        pm = st.point(st.length * 0.45)
        nx, nz = -pm[3][1], pm[3][0]
        half = st.width * 0.5 + 1.8
        skybridge(d, (pm[0] - nx * half, pm[2] - nz * half), (pm[0] + nx * half, pm[2] + nz * half), pm[1] + 9.4,
                  style="civic" if st.length > 180 else "baroque", covered=True)

    all_streets = core_streets + web_streets
    for idx, st in enumerate(all_streets):
        lamps_along(d, st, 26.0 if idx < 20 else 44.0)
    for st in core_streets + web_streets[:22]:
        banners_along(d, st, 32.0)
        flora_along(d, st, ("planter_baroque", "hedge_trimmed"), spacing=26.0, start=10.0, both=False)
    for poly, py in ((market, market_y), (crown, top_y), (opern, opern_y), (akad, akad_y), (kaiser, kaiser_y)):
        plaza_planters(d, poly, py, ("cypress", "planter_baroque"), inset=2.2)
        furnish_plaza_life(d, poly, py, theme="imperial")

    for outline, level in squares:
        plaza_planters(d, outline, level, ("cypress", "planter_baroque"), inset=2.4)
        furnish_plaza_life(d, outline, level, theme="imperial")

    furnish_street_ambient(d, all_streets, theme="imperial", arch_every=76.0, accent_every=36.0)

    grove = ring_grove(0.0, 0.0, 120.0, 1240.0, 620, phase=0.2)
    place_grove(d, grove, ("cypress", "tree_a", "tree_b", "tree_autumn"), shrubs=("bush_wild", "hedge_trimmed"))

    for k, (ax, az, ay) in enumerate((
        (-110, -40, 108), (150, 95, 118), (-420, -340, 130), (460, 320, 134),
        (-680, 520, 140), (720, -520, 138), (0, 820, 126), (0, -820, 128),
    )):
        d.prop("airship", ax, az, k * 1.45, ay, "deco", scale=(1.2, 1.2, 1.2))

    d.spawn = (-40.0, market_y, 98.0)
    d.spawn_yaw = math.pi
    d.weld()
    plan.emit()
    return d
