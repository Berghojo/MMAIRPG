import math

import numpy as np

from mmworld.city import Street, bridge, plaza, skybridge
from mmworld.lots import fill_row
from mmworld.scene import District
from mmworld.terrain import Terrain, fbm_2d, smoothstep
from mmworld.transit_sites import TransitPlan, lift, station

from .common import (
    build_perimeter_wall,
    clipped_street,
    flora_along,
    furnish_plaza_life,
    furnish_street_ambient,
    lamps_along,
    landmark,
    organic_ring,
    organic_spoke,
    place_grove,
    plaza_planters,
    poly_circle,
    quay,
    ring_grove,
)

BOUNDS = (-1800.0, -1800.0, 1800.0, 1800.0)
URBAN = (-1380.0, -1380.0, 1380.0, 1380.0)
CORE = (-320.0, -320.0, 320.0, 320.0)
BANK_Y = 5.0
STREAM_FLOOR, STREAM_Y = 1.6, 3.4
STREAM_HALF = 12.0

CLUSTERS = (
    (0.0, 12.0, 340.0, 290.0),
    (-520.0, 500.0, 245.0, 210.0),
    (590.0, -65.0, 250.0, 215.0),
    (90.0, -610.0, 250.0, 200.0),
    (-650.0, -430.0, 225.0, 200.0),
    (520.0, 520.0, 220.0, 195.0),
)


def stream_z(x):
    x = np.asarray(x, dtype=np.float64)
    return 155.0 + 62.0 * np.sin(x / 230.0) + 26.0 * np.cos(x / 110.0)


def rim_r(a):
    return 1380.0 + 105.0 * np.sin(2.0 * a + 0.3) + 72.0 * np.cos(3.0 * a - 0.5)


def relief(X, Z):
    a = np.arctan2(X, Z)
    rolling = 6.0 + 8.5 * fbm_2d(X, Z, 220.0, 3, 41) + 0.9 * fbm_2d(X, Z, 40.0, 3, 43)
    ridge = 38.0 * smoothstep(60.0, 500.0, -Z) * (0.85 + 0.25 * fbm_2d(X, Z, 180.0, 2, 47))
    alp = 1.0 - np.abs(fbm_2d(X, Z, 260.0, 4, 49))
    far = 230.0 * smoothstep(rim_r(a) - 30.0, rim_r(a) + 340.0, np.hypot(X, Z)) * (0.5 + 0.8 * alp * alp)
    dz = np.abs(Z - stream_z(X))
    near = smoothstep(14.0, 56.0, dz)
    land = BANK_Y + (rolling + ridge + far - BANK_Y) * near
    channel = (BANK_Y - STREAM_FLOOR) * (1.0 - smoothstep(STREAM_HALF - 1.5, STREAM_HALF + 3.5, dz))
    return land - channel


def _ground(x, z, y, slope):
    i = np.floor((x + 12.0 * np.sin(z / 58.0)) / 78.0)
    j = np.floor((z + 10.0 * np.sin(x / 52.0)) / 64.0)
    v = np.mod(np.sin(i * 127.1 + j * 311.7) * 43758.5453, 1.0)
    crop = np.where(v < 0.54, "field", np.where(v < 0.66, "dirt", "grass"))
    village = np.hypot(x, z - 12.0) < 280.0
    land = np.where(village, "grass", crop)
    return np.where(slope < 0.75, "rock", np.where(slope < 0.9, "grass", land))


def _in_cluster(x, z):
    for cx, cz, rx, rz in CLUSTERS:
        if ((x - cx) / rx) ** 2 + ((z - cz) / rz) ** 2 < 0.96:
            return True
    return False


def _quarter_style(x, z, style, crown, k):
    if math.hypot(x, z - 12.0) < 350.0:
        return ("rural", "brick", "rural")[k % 3], ("turret" if k % 4 == 0 else None)
    if math.hypot(x - 590.0, z + 65.0) < 260.0:
        return ("brick", "rural", "civic")[k % 3], ("cupola" if k % 4 == 0 else None)
    return ("rural", "rural", "brick")[k % 3], None


def _place_monument(d, kind, x, z, yaw=0.0, y=None, pad_r=7.0, scale=(1.0, 1.0, 1.0)):
    y = round(float(d.terrain.height(x, z)), 2) if y is None else y
    if pad_r > 0:
        d.terrain.grade_polygon([(x - pad_r, z - pad_r), (x + pad_r, z - pad_r), (x + pad_r, z + pad_r), (x - pad_r, z + pad_r)],
                                y, margin=0.4, shoulder=4.5, under=0.22)
        d.keep_clear.append((x - pad_r - 1.5, z - pad_r - 1.5, x + pad_r + 1.5, z + pad_r + 1.5))
    d.prop(kind, x, z, yaw, y, scale=scale)
    return y


def build():
    terrain = Terrain(relief, bounds=BOUNDS, urban=URBAN, core=CORE, margin=240.0, coarse=8.0)
    d = District("aussenbezirk", "AUSSENBEZIRK", "Felder, Anlagen und Weite", terrain, BOUNDS,
                 fog=(0.80, 0.72, 0.58), fog_density=0.0007)
    d.ground_rule = _ground
    d.sun_dir = [0.46, 0.52, 0.72]
    d.sun_color = [2.90, 2.20, 1.44]
    d.ambient = [0.21, 0.18, 0.14]
    d.ibl = 1.15
    d.time_of_day = 0.68
    plan = TransitPlan(d)
    h = d.terrain.natural_height

    _, west_court = station(d, plan, "innenstadt", -270.0, -10.0, math.pi / 2, building_style="rural")
    lift_x, lift_z = 260.0, 42.0
    lift_node, lift_court = lift(d, plan, "dietiefe", lift_x, lift_z, -math.pi / 2, y=round(h(lift_x, lift_z), 2))

    stream = [(float(x), float(stream_z(x))) for x in np.arange(-1760.0, 1761.0, 16.0)]
    d.terrain.grade_corridor(np.array(stream), [STREAM_FLOOR] * len(stream), STREAM_HALF, 0.0, None, under=0.0)
    for (x0, z0), (x1, z1) in zip(stream, stream[1:]):
        w = STREAM_HALF + 0.5
        d.structure.quad("water", (x0, STREAM_Y, z0 - w), (x0, STREAM_Y, z0 + w), (x1, STREAM_Y, z1 + w), (x1, STREAM_Y, z1 - w),
                         facing=(0, 1, 0))
        if -1200.0 < x0 < 1200.0:
            for sgn in (-1, 1):
                quay(d, (x0, z0 + sgn * STREAM_HALF), (x1, z1 + sgn * STREAM_HALF), BANK_Y - 0.2, STREAM_FLOOR - 0.5, (0, -sgn))
    d.wet.append(lambda x, z: np.abs(np.asarray(z) - stream_z(np.asarray(x))) < STREAM_HALF + 4.5)

    pass_wall = [(-1380.0, -340.0), (-1335.0, -120.0), (-1325.0, 40.0), (-1370.0, 260.0)]
    build_perimeter_wall(d, pass_wall, height=20.0, thick=6.5, material="ashlar", tower_spacing=200.0,
                         gates=[(-1330.0, -55.0, 0.0)])

    green_y = round(h(0.0, 14.0) + 0.2, 2)
    green = poly_circle(0.0, 14.0, 36.0, 30.0, 12, 0.08)
    plaza(d, green, green_y, material="flagstone", rim="ashlar")
    d.prop("fountain", 0.0, 14.0, 0.0, green_y)
    d.prop("market_gazebo", 16.0, 24.0, 0.4, green_y)
    d.prop("rural_cart_well", -16.0, 4.0, 0.8, green_y)
    for sx, sz in ((-14, 14), (-12, 24), (14, 4), (12, -4)):
        yaw = math.atan2(-sx, 14 - sz)
        d.prop("stall", sx, sz, yaw, green_y)
        d.poi("stall", (sx, green_y, sz), yaw)
    d.poi("market", (0.0, green_y, 6.0), 0.0)

    mdorf_y = round(h(-520.0, 500.0) + 0.2, 2)
    plaza(d, poly_circle(-520.0, 500.0, 34.0, 28.0, 10, 0.08), mdorf_y, material="flagstone", rim="ashlar")
    d.prop("rural_cart_well", -520.0, 500.0, 0.0, mdorf_y)

    gut_y = round(h(590.0, -65.0) + 0.2, 2)
    plaza(d, poly_circle(590.0, -65.0, 36.0, 30.0, 10, 0.08), gut_y, material="flagstone", rim="ashlar")

    _place_monument(d, "grand_wind_mill", 95.0, -580.0, -0.35, pad_r=11.0, scale=(1.35, 1.38, 1.35))
    _place_monument(d, "grand_wind_mill", -620.0, -490.0, 0.25, pad_r=10.0, scale=(1.15, 1.18, 1.15))
    _place_monument(d, "grand_wind_mill", 660.0, -520.0, -0.45, pad_r=10.0, scale=(1.15, 1.18, 1.15))
    for wx, wz, kind in (
        (-560, 440, "wooden_wind_pump"), (560, 460, "wooden_wind_pump"), (640, -120, "granary_silo_pair"),
        (-680, -370, "stone_watch_keep"), (140, -540, "chapel_bell_gable"), (-480, 560, "granary_silo_pair"),
    ):
        _place_monument(d, kind, float(wx), float(wz), 0.3, pad_r=7.0)

    land = Street(d, [west_court[::2], (-170, -2), (-85, 8), (-36, 12)], 9.5, name="Landstrasse", ends=(west_court[1], green_y), max_grade=0.07)
    d.nav_edge(land.nodes[0], d.nav_node(west_court, "plaza"), 4.0)
    ost = Street(d, [(36, 16), (110, 26), (195, 36), lift_court[::2]], 9.5, name="Oststrasse", ends=(green_y, lift_court[1]), max_grade=0.07)
    d.nav_edge(ost.nodes[-1], lift_node, 3.0)

    highways = [
        Street(d, [(-1320, -55), (-860, -34), (-310, -14)], 9.0, name="Reichsstrasse_West", max_grade=0.07),
        Street(d, [(295, 36), (430, -15), (554, -58)], 8.5, name="Gutshofstrasse", ends=(None, gut_y), max_grade=0.08),
        Street(d, [(626, -68), (980, -82), (1280, -60)], 8.5, name="Feldstrasse_Ost", ends=(gut_y, None), max_grade=0.08),
        Street(d, [(4, -18), (35, -200), (70, -410), (90, -580), (115, -960)], 8.0, name="Windbergweg", ends=(green_y, None), max_grade=0.08),
        Street(d, [(-290, -25), (-450, -205), (-650, -430), (-960, -640)], 7.5, name="Waldweg", max_grade=0.08),
        Street(d, [(-520, 530), (-180, 610), (185, 620), (520, 520)], 7.5, name="Suedring", material="dirt", curb=None, max_grade=0.08),
        Street(d, [(-650, -430), (-290, -580), (90, -610), (390, -420), (590, -65)], 7.5, name="Hoehenweg", material="dirt", curb=None, max_grade=0.08),
    ]

    for bx in (-690.0, -440.0, 22.0, 370.0, 680.0):
        sz = float(stream_z(bx))
        bridge(d, (bx, BANK_Y + 0.3, sz - STREAM_HALF - 5.0), (bx, BANK_Y + 0.3, sz + STREAM_HALF + 5.0), 6.5, "stone", lamps=True)
        d.keep_clear.append((bx - 7.0, sz - STREAM_HALF - 7.0, bx + 7.0, sz + STREAM_HALF + 7.0))

    cluster_streets = []
    for ci, (cx, cz, rx, rz) in enumerate(CLUSTERS):
        radii = (70, 122, 174, 226) if ci == 0 else (62, 108, 154, 200)
        for ri, r in enumerate(radii):
            pts = organic_ring(cx, cz, r, n=36, wob1=0.085, wob2=0.045, ph1=ci * 0.8 + ri)
            cluster_streets += clipped_street(d, pts, 7.2 if ri == 0 else 6.4, f"Dorf_{ci}_R{ri}", _in_cluster, max_grade=0.09)
        n_sp = 10 if ci == 0 else 8
        for sk in range(n_sp):
            ang = ci * 0.5 + 2.0 * math.pi * sk / n_sp
            pts = organic_spoke(cx, cz, 40.0, min(rx, rz) * 0.96, ang, bend=0.12, n=9, ph=sk)
            cluster_streets += clipped_street(d, pts, 6.4, f"Dorf_{ci}_S{sk}", _in_cluster, max_grade=0.09)

    landmark(d, "gasthof_dorfanger", -44, 14, math.pi / 2, 5, 4, 8, "rural", "tavern", y=green_y, doors=[("front", 2, 0)],
             sign="fabric_red", awning="fabric_red", crown="turret")
    landmark(d, "gutshaus_ost", 632, -65, -math.pi / 2, 6, 4, 8, "civic", "office", y=gut_y, doors=[("front", 2, 0)],
             balconies=True, crown="dome")

    rural_pat = [
        (4, 4, 5, "rural", "home", None),
        (4, 3, 6, "brick", "workshop", "turret"),
        (3, 4, 5, "rural", "shop", None),
        (4, 4, 7, "rural", "tavern", "cupola"),
        (3, 3, 5, "rural", "home", None),
        (4, 4, 6, "brick", "warehouse", None),
    ]
    all_build_streets = [land, ost] + cluster_streets
    aus_awnings = ("fabric_green", "fabric_red", "fabric_blue")
    for idx, st in enumerate(all_build_streets):
        for side in (1, -1):
            pat = rural_pat if side > 0 else rural_pat[::-1]
            fill_row(d, st, side, 4.0, st.length - 4.0, pat, f"aus_{idx}_{'ab'[side < 0]}",
                     balconies=(idx % 3 == 0),
                     awning=aus_awnings[idx % 3],
                     sign=aus_awnings[(idx + 1) % 3],
                     style_fn=_quarter_style, courtyards=True)

    for st in [land, ost] + cluster_streets[:6]:
        if st.length < 36.0:
            continue
        pm = st.point(st.length * 0.48)
        nx, nz = -pm[3][1], pm[3][0]
        half = st.width * 0.5 + 1.8
        skybridge(d, (pm[0] - nx * half, pm[2] - nz * half), (pm[0] + nx * half, pm[2] + nz * half), pm[1] + 8.6, style="rural", covered=True)

    all_streets = [land, ost] + highways + cluster_streets
    for idx, st in enumerate(all_streets):
        lamps_along(d, st, 32.0 if idx < 18 else 52.0)
    for st in [land, ost] + cluster_streets[:16]:
        flora_along(d, st, ("bush_wild", "planter_baroque"), spacing=26.0, start=10.0, both=False)
    plaza_planters(d, green, green_y, ("bush_wild", "planter_baroque"), inset=2.0)
    furnish_plaza_life(d, green, green_y, theme="rural")

    furnish_street_ambient(d, all_build_streets, theme="rural", arch_every=88.0, accent_every=38.0)

    grove = ring_grove(0.0, 0.0, 260.0, 1420.0, 820, phase=0.1)
    place_grove(d, grove, ("tree_autumn", "tree_a", "conifer", "tree_autumn"), shrubs=("bush_wild",))

    d.spawn = (0.0, green_y, 26.0)
    d.spawn_yaw = math.pi
    d.weld()
    plan.emit()
    return d
