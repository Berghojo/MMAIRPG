import math

import numpy as np

from mmworld.city import Street, bridge, plaza, skybridge
from mmworld.lots import fill_row
from mmworld.scene import District
from mmworld.terrain import Terrain, fbm_2d, smoothstep
from mmworld.transit_sites import TransitPlan, lift, station

from .common import (
    prop_outline,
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
    place_grove,
    plaza_planters,
    poly_circle,
    quay,
    ring_grove,
    showpiece_square,
    water,
)

BOUNDS = (-1800.0, -1800.0, 1800.0, 1800.0)
URBAN = (-1320.0, -1320.0, 1320.0, 1320.0)
CORE = (-320.0, -320.0, 320.0, 320.0)
KAI_Y = 2.4
WHALE_X, WHALE_Z = -6.0, 217.5
SEA_Y = 0.0


def shore_z(x):
    x = np.asarray(x, dtype=np.float64)
    return 240.0 - 0.00018 * x * x + 34.0 * np.sin(x / 360.0)


def cliff_r(x, z):
    return np.hypot(x * 0.84, (z + 360.0) * 1.12)


def cliff_lim(x, z):
    a = np.arctan2(x, z + 360.0)
    return 1060.0 + 90.0 * np.sin(3.0 * a + 0.5) + 42.0 * np.cos(2.0 * a - 0.4)


def relief(X, Z):
    sz = shore_z(X)
    inland = np.maximum(0.0, sz - Z)
    slope = 96.0 * smoothstep(20.0, 1220.0, inland)
    basin = -9.0 * smoothstep(sz - 6.0, sz + 38.0, Z)
    rough = 2.6 * fbm_2d(X, Z, 145.0, 4, 51) * smoothstep(sz + 15.0, sz - 40.0, Z)
    ridge = 1.0 - np.abs(fbm_2d(X, Z, 240.0, 4, 55))
    cliffs = 195.0 * smoothstep(cliff_lim(X, Z) + 35.0, cliff_lim(X, Z) + 360.0, cliff_r(X, Z)) * smoothstep(sz + 20.0, sz - 110.0, Z) * (0.55 + 0.75 * ridge * ridge)
    return 2.2 + slope + basin + rough + cliffs


def _ground(x, z, y, slope):
    patch = fbm_2d(x, z, 32.0, 2, 7)
    shore = z > shore_z(x) - 30.0
    return np.where(slope < 0.72, "rock", np.where(slope < 0.9, "dirt", np.where(
        shore, np.where(patch > 0.0, "ballast", "dirt"), np.where(patch > 0.35, "dirt", "grass"))))


def _inside(x, z):
    sz = float(shore_z(x))
    return (sz - z > 18.0) and (float(cliff_r(x, z)) < float(cliff_lim(x, z)) - 26.0) and (abs(x) < 1200.0)


def _quarter_style(x, z, style, crown, k):
    inland = float(shore_z(x)) - z
    if inland < 190.0:
        return ("harbor", "brick", "harbor")[k % 3], ("cupola" if k % 3 == 0 else None)
    if x < -260.0 and inland < 620.0:
        return ("slum", "brick", "harbor")[k % 3], ("turret" if k % 4 == 0 else None)
    if inland > 740.0:
        return ("civic", "harbor", "baroque")[k % 3], ("spire", "dome", None)[k % 3]
    return ("harbor", "civic", "baroque")[k % 3], ("turret", "cupola", "dome")[k % 3]


def _node_near(d, nodes, xz):
    return min(nodes, key=lambda n: math.hypot(d.nodes[n][0] - xz[0], d.nodes[n][2] - xz[1]))


HILL_GATE = [(0.0, -1290.0, 0.0)]


def build():
    terrain = Terrain(relief, bounds=BOUNDS, urban=URBAN, core=CORE, margin=240.0, coarse=8.0)
    d = District("hafenviertel", "HAFENVIERTEL", "Handel, Waren und Abenteuer", terrain, BOUNDS,
                 fog=(0.64, 0.63, 0.60), fog_density=0.0009)
    d.ground_rule = _ground
    d.sun_dir = [0.5, 0.55, 0.67]
    d.sun_color = [2.85, 2.25, 1.65]
    d.ambient = [0.18, 0.17, 0.16]
    plan = TransitPlan(d)
    h = d.terrain.natural_height

    _, east_court = station(d, plan, "industriebezirk", 270.0, -40.0, -math.pi / 2, building_style="brick")
    _, west_court = station(d, plan, "wissenschaftsbezirk", -270.0, -80.0, math.pi / 2, building_style="harbor")
    lift_node, lift_court = lift(d, plan, "dietiefe", -195.0, 165.0, 0.0, y=round(float(h(-195, 165)) + 0.2, 2))

    xs_q = np.linspace(-1240.0, 1240.0, 50)
    kai_pts = [(float(x), float(shore_z(x)) - 10.0) for x in xs_q]
    kai = Street(d, kai_pts, 13.0, heights=[KAI_Y] * len(kai_pts), name="Hafenkai", walls=False)
    for k in range(len(xs_q) - 1):
        x0, x1 = float(xs_q[k]), float(xs_q[k + 1])
        z0, z1 = float(shore_z(x0)), float(shore_z(x1))
        quay(d, (x0, z0), (x1, z1), KAI_Y - 0.05, -5.5, (0, 1), "ashlar")
        water(d, [(x0, z0 + 0.2), (x1, z1 + 0.2), (x1, 1800.0), (x0, 1800.0)], SEA_Y)
    water(d, [(-1800.0, float(shore_z(-1240.0))), (-1240.0, float(shore_z(-1240.0))), (-1240.0, 1800.0), (-1800.0, 1800.0)], SEA_Y)
    water(d, [(1240.0, float(shore_z(1240.0))), (1800.0, float(shore_z(1240.0))), (1800.0, 1800.0), (1240.0, 1800.0)], SEA_Y)
    d.wet.append(lambda x, z: np.asarray(z) > shore_z(np.asarray(x)) - 2.0)

    crest_pts = []
    for k in range(65):
        a = math.pi * 0.42 + math.pi * 1.16 * k / 64.0
        r_est = 1060.0 + 90.0 * math.sin(3.0 * a + 0.5) + 42.0 * math.cos(2.0 * a - 0.4)
        x = (r_est / 0.84) * math.sin(a)
        z = -360.0 + (r_est / 1.12) * math.cos(a)
        if z < float(shore_z(x)) + 10.0:
            crest_pts.append((x, z))
    build_perimeter_wall(d, crest_pts, height=22.0, thick=7.0, material="ashlar", tower_spacing=240.0,
                         gates=HILL_GATE)

    bw_w = [(-1210.0, float(shore_z(-1210.0)) + 10.0), (-1120.0, 480.0), (-800.0, 750.0), (-410.0, 865.0), (-150.0, 880.0)]
    bw_e = [(1210.0, float(shore_z(1210.0)) + 10.0), (1120.0, 490.0), (800.0, 760.0), (410.0, 870.0), (150.0, 880.0)]
    build_perimeter_wall(d, bw_w, height=11.0, thick=10.0, material="ashlar_dark", tower_spacing=340.0,
                         gates=[(-150.0, 880.0, 0.0)], gate_kind="breakwater_bastion", base_y_override=SEA_Y)
    build_perimeter_wall(d, bw_e, height=11.0, thick=10.0, material="ashlar_dark", tower_spacing=340.0,
                         gates=[(150.0, 880.0, 0.0)], gate_kind="breakwater_bastion", base_y_override=SEA_Y)

    market_y = round(KAI_Y + 0.4, 2)
    markt = poly_circle(5, 190, 42, 32, 10, 0.06)
    plaza(d, markt, market_y, rim="ashlar")
    d.prop("fountain", 5, 190, 0.0, market_y)
    d.prop("market_gazebo", -14, 186, 0.2, market_y)
    d.prop("whale_skeleton", WHALE_X, WHALE_Z, 0.0, market_y)
    d.add_footprint(prop_outline("whale_skeleton", WHALE_X, WHALE_Z, 0.0))
    d.keep_clear.append((WHALE_X - 10.0, WHALE_Z - 4.0, WHALE_X + 10.0, WHALE_Z + 4.0))
    for k, (sx, sz) in enumerate(((-12, 172), (18, 174), (22, 202), (-16, 204))):
        d.prop("stall", sx, sz, k * 1.3, market_y)
        d.poi("stall", (sx, market_y, sz), k * 1.3)
    d.poi("market", (5, market_y, 196), 0.0)

    adm_y = round(h(-8, -320) + 0.2, 2)
    adm_plaza = poly_circle(-8, -320, 48, 38, 12, 0.06)
    plaza(d, adm_plaza, adm_y, rim="ashlar")
    d.prop("fountain", -8, -320, 0.0, adm_y)


    d.nav_edge(lift_node, _node_near(d, kai.nodes, (-195.0, float(shore_z(-195.0)) - 10.0)), 3.0)

    squares = [
        showpiece_square(d, "trade_exchange", 95.0, -225.0, 0.0, material="flagstone", rim="ashlar"),
        showpiece_square(d, "twin_minster", -330.0, -460.0, 0.2, material="flagstone", rim="ashlar"),
    ]

    web_streets = []
    for ci, off in enumerate(range(70, 1290, 56)):
        pts = [(float(x), float(shore_z(x)) - off - 14.0 * math.sin(x / 240.0 + ci * 0.8)) for x in np.linspace(-1200.0, 1200.0, 36)]
        web_streets += clipped_street(d, pts, 8.8 if ci % 3 == 0 else 7.2, f"Kuestenterrasse_{ci}", _inside, max_grade=0.10)

    for fi, x_base in enumerate(range(-1080, 1100, 66)):
        pts = []
        for k in range(15):
            t = k / 14.0
            x = x_base * (1.0 + 0.08 * t) + 26.0 * math.sin(t * math.pi * 1.5 + fi * 0.7)
            z = float(shore_z(x)) - 16.0 - t * 1320.0
            pts.append((x, z))
        web_streets += clipped_street(d, pts, 8.2 if fi % 2 == 0 else 6.8, f"Aufstieg_{fi}", _inside, max_grade=0.12)

    for px in range(-960, 980, 160):
        sz = float(shore_z(px))
        slope_x = -0.00036 * px + (34.0 / 360.0) * math.cos(px / 360.0)
        ln = math.hypot(slope_x, 1.0)
        nx, nz = -slope_x / ln, 1.0 / ln
        bridge(d, (float(px), KAI_Y, sz - 0.5), (px + nx * 125.0, KAI_Y, sz + nz * 125.0), 6.2, "timber", pier_at=None, lamps=True)
        d.prop("ship", px + nx * 62.0 + 13.0, sz + nz * 62.0, math.atan2(nx, nz), SEA_Y, scale=(1.15, 1.15, 1.15))
        d.prop("dock_bollard_cluster", float(px), sz - 4.5, 0.0, KAI_Y, "solid")

    lh_z = float(shore_z(-24.0))
    bridge(d, (-24.0, KAI_Y, lh_z - 0.5), (-24.0, KAI_Y, lh_z + 18.0), 6.0, "stone", pier_at=None)
    d.prop("lighthouse_harbor", -24.0, lh_z + 22.0, 0.0, KAI_Y, scale=(1.35, 1.35, 1.35))
    d.keep_clear.append((-36.0, lh_z + 6.0, -12.0, lh_z + 36.0))
    d.light((-24.0, KAI_Y + 62.0, lh_z + 22.0), 80.0, (1.0, 0.85, 0.55), 4.6)

    for gx in (-820.0, -460.0, -140.0, 180.0, 520.0, 860.0):
        d.prop("harbor_gantry_crane", gx, float(shore_z(gx)) - 2.5, 0.0, KAI_Y)
    for dx_a in (-640.0, -280.0, 340.0, 700.0):
        d.prop("drydock_arch", dx_a, float(shore_z(dx_a)) + 2.0, 0.0, KAI_Y)
    web_streets += gate_roads(d, HILL_GATE, centre=(0.0, -360.0))
    for mx, mz, kind in (
        (-300, -170, "tide_clock"), (430, -250, "tide_clock"),
        (-640, -540, "maritime_signal_mast"), (640, -540, "maritime_signal_mast"), (260, -340, "maritime_signal_mast"),
        (-420, -460, "airship_mooring_mast"), (780, -680, "airship_mooring_mast"), (65, -460, "bell_campanile"),
        (0, -760, "statue_colossus"), (-140, 70, "net_drying_rack"), (190, 60, "net_drying_rack"), (-420, 40, "net_drying_rack"),
        (450, 40, "net_drying_rack"),
    ):
        monument(d, kind, float(mx), float(mz))
    furnish_park(d, 620.0, -640.0, 115.0, 85.0, ("tree_coastal", "conifer", "tree_c"), ("bush_coastal", "bush_wild"))
    furnish_park(d, -640.0, -720.0, 105.0, 80.0, ("tree_coastal", "conifer"), ("bush_coastal", "planter_iron"))

    landmark(d, "zollhaus", -48, 188, math.pi / 2, 5, 4, 8, "civic", "office", y=market_y, doors=[("front", 2, 0)], sign="fabric_blue",
             chimneys=2, dormers=True, crown="dome", arcade=True)
    landmark(d, "fischhalle", 54, 188, -math.pi / 2, 7, 4, 4, "harbor", "market", y=market_y, hall=True,
             doors=[("front", 1, 0), ("front", 5, 0)], roof="gable", chimneys=0, crown="cupola", arcade=True)
    landmark(d, "seemannskirche", -8, -140, 0.0, 5, 5, 6, "civic", "church", doors=[("front", 2, 0)], chimneys=0, crown="spire")

    harbor_pat = [
        (5, 4, 7, "harbor", "warehouse", "cupola"),
        (4, 4, 6, "brick", "shop", None),
        (4, 4, 8, "civic", "office", "dome"),
        (4, 3, 6, "harbor", "tavern", "turret"),
        (3, 4, 7, "slum", "home", None),
        (5, 4, 7, "harbor", "office", "cupola"),
    ]
    all_streets = [kai] + web_streets
    haf_awnings = ("fabric_blue", "fabric_red", "fabric_green")
    for idx, st in enumerate(all_streets):
        for side in (1, -1):
            if st is kai and side > 0:
                continue
            pat = harbor_pat if side > 0 else harbor_pat[::-1]
            fill_row(d, st, side, 4.0, st.length - 4.0, pat, f"haf_{idx}_{'ab'[side < 0]}",
                     balconies=(idx % 2 == 0 or idx < 24),
                     awning=haf_awnings[(idx + (0 if side > 0 else 1)) % 3],
                     sign=haf_awnings[(idx + 2) % 3],
                     arcade=(idx < 6 and side < 0),
                     style_fn=_quarter_style, courtyards=True)

    for st in web_streets[:14]:
        if st.length < 40.0:
            continue
        pm = st.point(st.length * 0.46)
        nx, nz = -pm[3][1], pm[3][0]
        half = st.width * 0.5 + 1.8
        skybridge(d, (pm[0] - nx * half, pm[2] - nz * half), (pm[0] + nx * half, pm[2] + nz * half), pm[1] + 9.2, style="harbor", covered=True)

    for idx, st in enumerate(all_streets):
        lamps_along(d, st, 26.0 if idx < 18 else 44.0)
    for st in all_streets[:20]:
        banners_along(d, st, 34.0)
        flora_along(d, st, ("planter_iron", "bush_coastal"), spacing=26.0, start=10.0, both=False)
    plaza_planters(d, markt, market_y, ("planter_iron", "bush_coastal"), inset=2.0)
    plaza_planters(d, adm_plaza, adm_y, ("planter_iron", "bush_coastal"), inset=2.0)
    furnish_plaza_life(d, markt, market_y, theme="harbor")
    furnish_plaza_life(d, adm_plaza, adm_y, theme="harbor")

    for outline, level in squares:
        plaza_planters(d, outline, level, ("planter_iron", "bush_coastal"), inset=2.4)
        furnish_plaza_life(d, outline, level, theme="harbor")

    furnish_street_ambient(d, all_streets, theme="harbor", arch_every=78.0, accent_every=36.0)

    grove = [(x, z, sc) for x, z, sc in ring_grove(0.0, -480.0, 120.0, 1180.0, 560, phase=0.3) if z < float(shore_z(x)) - 22.0]
    place_grove(d, grove, ("tree_coastal", "tree_coastal", "conifer", "tree_c"), shrubs=("bush_coastal", "bush_wild"))

    for k, (ax, az, ay) in enumerate((
        (-140, 320, 95), (160, -140, 118), (-520, 280, 112), (540, 290, 116),
        (-740, -520, 134), (740, -520, 136), (0, -820, 164),
    )):
        d.prop("airship", ax, az, k * 1.4, ay, "deco", scale=(1.15, 1.15, 1.15))

    d.spawn = (5.0, market_y, 202.0)
    d.spawn_yaw = math.pi
    d.weld()
    plan.emit()
    return d
