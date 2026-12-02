"""Hafenviertel: trade, goods and adventure (city_aetherhaven.png, panel 3).

The quarter is an amphitheatre of terraces around the harbour basin. The Hafenkai runs along the quay wall with
cranes, timber jetties and moored ships; the fish market opens onto it. Contour streets climb the slope in three
terraces joined by stairs and ramps: the Kaufmannsgasse with shops and taverns, the Oberstrasse with merchants'
houses and the Klippenweg along the cliff top. Stations to the Industriebezirk and the Wissenschaftsbezirk sit at
the two ends of the town, the lift down to Die Tiefe stands at the western quay.
"""

import math

import numpy as np

from mmworld import sprawl
from mmworld.city import Street, branch, bridge, plaza, stairs
from mmworld.lots import frontage
from mmworld.scene import District
from mmworld.terrain import fbm_2d, smoothstep
from mmworld.transit_sites import TransitPlan, lift, station

from .common import banners_along, flora_along, lamps_along, landmark, plaza_planters, quay, scatter_trees, water

QUAY_Z = 64.0
KAI_Y = 2.2
SEA_Y = 0.0


def relief(X, Z):
    slope = 20.0 * smoothstep(60.0, -140.0, Z)
    basin = -7.5 * smoothstep(52.0, 82.0, Z)
    rough = 1.6 * fbm_2d(X, Z, 55.0, 4, 51) * smoothstep(70.0, 30.0, Z) + 0.6 * fbm_2d(X, Z, 14.0, 3, 53)
    return 2.0 + slope + basin + rough


def _ground(x, z, y, slope):
    patch = fbm_2d(x, z, 19.0, 2, 7)
    shore = z > 52
    return np.where(slope < 0.72, "rock", np.where(slope < 0.9, "dirt", np.where(shore, np.where(patch > 0.0, "ballast", "dirt"),
                    np.where(patch > 0.35, "dirt", "grass"))))


def build():
    land = sprawl.landscape(51, sprawl.ring_mean(relief, 310.0) + 6.0, hills=18.0, mountains=170.0, ravines=((1.3, -250.0, 14.0, 18.0),),
                            sea=(150.0, 46.0))
    d = District("hafenviertel", "HAFENVIERTEL", "Handel, Waren und Abenteuer", sprawl.terrain(relief, land), sprawl.BOUNDS,
                 fog=(0.62, 0.62, 0.6), fog_density=0.0038)
    d.ground_rule = _ground
    d.sun_dir = [0.5, 0.55, 0.67]
    d.sun_color = [2.8, 2.2, 1.6]
    d.ambient = [0.17, 0.16, 0.15]
    plan = TransitPlan(d)
    h = d.terrain.natural_height

    _, east_court = station(d, plan, "industriebezirk", 126.0, -26.0, -math.pi / 2, building_style="brick")
    _, west_court = station(d, plan, "wissenschaftsbezirk", -126.0, -44.0, math.pi / 2, building_style="harbor")
    lift_node, lift_court = lift(d, plan, "dietiefe", -96.0, 38.0, 0.0, y=round(float(h(-96, 38)) + 0.2, 2))

    kai = Street(d, [(-150, 58), (-90, 57), (-30, 58), (30, 58), (90, 57), (150, 58)], 12.0, heights=[KAI_Y] * 6, name="Hafenkai",
                 walls=False)
    basin = [(-175, QUAY_Z), (175, QUAY_Z), (175, 200), (-175, 200)]
    d.terrain.grade_polygon(basin, -5.0, margin=0.2, shoulder=0.0, dig_only=True)
    quay(d, (-150, QUAY_Z), (150, QUAY_Z), KAI_Y - 0.05, -5.5, (0, 1), "ashlar")
    reach_x, reach_z = sprawl.HALF_X + 380.0, sprawl.HALF_Z + 380.0
    water(d, [(-reach_x, QUAY_Z + 0.4), (reach_x, QUAY_Z + 0.4), (reach_x, reach_z), (-reach_x, reach_z)], SEA_Y)
    d.keep_clear.append((-152, QUAY_Z - 0.5, 152, 200))

    market_y = round(KAI_Y + 0.4, 2)
    markt = [(-22, 28), (26, 28), (26, 51.6), (-22, 51.6)]
    plaza(d, markt, market_y, rim="ashlar")
    d.prop("fountain", 2, 38, 0.0, market_y)
    d.collider_cylinder(2, market_y, 38, 2.6, 2.0)
    for k, (sx, sz) in enumerate(((-14, 34), (-8, 46), (12, 46), (18, 34))):
        d.prop("stall", sx, sz, k * 1.3, market_y)
        d.collider_cylinder(sx, market_y, sz, 1.6, 2.6)
        d.poi("stall", (sx, market_y, sz), k * 1.3)
    d.poi("market", (2, market_y, 40), 0.0)

    kauf = Street(d, [(-150, 10), (-96, 4), (-40, 10), (2, 6), (50, 12), (100, 4), (122, 2)], 9.0, name="Kaufmannsgasse")
    p_k = kauf.point(_closest(kauf, (2, 6)))
    marktgasse = Street(d, [(2, 27.5), (2, 18), (2, p_k[2] + 4.0)], 8.0, name="Marktgasse", ends=(market_y, p_k[1]), max_grade=0.16)

    ober = Street(d, [west_court[::2], (-112, -48), (-70, -56), (-20, -48), (30, -54), (80, -46), (112, -40), east_court[::2]], 10.0,
                  name="Oberstrasse", ends=(west_court[1], east_court[1]), max_grade=0.09)
    p_o = ober.point(_closest(ober, (-20, -48)))
    p_k2 = kauf.point(_closest(kauf, (-20, 8)))
    stairs(d, (-20, p_k2[1], p_k2[2] - 4.6), (-20, p_o[1], p_o[2] + 5.1), 5.0, "ashlar", rail=True)
    d.keep_clear.append((-24, p_o[2] + 4, -16, p_k2[2] - 3))

    klippe = Street(d, [(-130, -112), (-80, -104), (-30, -112), (20, -104), (70, -112), (120, -108)], 8.0, name="Klippenweg")
    p_c = klippe.point(_closest(klippe, (40, -108)))
    p_o2 = ober.point(_closest(ober, (40, -52)))
    stairs(d, (40, p_o2[1], p_o2[2] - 5.1), (40, p_c[1], p_c[2] + 4.1), 4.0, "ashlar", rail=True)
    d.keep_clear.append((36, p_c[2] + 3, 44, p_o2[2] - 4))

    lanes = [
        branch(d, kauf, (60, 11), [(70, -10), (76, -36)], 6.0, name="Seilergasse", end=(ober, (80, -46)), max_grade=0.16),
        branch(d, kauf, (-70, 6), [(-80, -20), (-88, -40)], 6.0, name="Netzgasse", end=(ober, (-90, -52)), max_grade=0.16),
        branch(d, ober, (-40, -52), [(-48, -76), (-58, -98)], 6.0, name="Moewensteig", end=(klippe, (-60, -108)), max_grade=0.16),
        branch(d, kai, (-60, 57), [(-62, 40), (-64, 20)], 7.0, name="Taugasse", end=(kauf, (-64, 7)), max_grade=0.14),
        branch(d, kai, (70, 57), [(72, 40), (74, 22)], 7.0, name="Ankergasse", end=(kauf, (74, 9)), max_grade=0.14),
    ]
    d.nav_edge(lift_node, _node_near(d, kai.nodes, (-96, 57)), 3.0)

    for x in (-70.0, 20.0, 96.0):
        bridge(d, (x, KAI_Y, QUAY_Z - 0.2), (x, KAI_Y, QUAY_Z + 52), 5.0, "timber", pier_at=None)
        d.prop("ship", x + 9.5, QUAY_Z + 30, 0.0, SEA_Y)
        d.prop("crates", x - 1.2, QUAY_Z + 46, 0.4, KAI_Y + 0.25)
        d.collider_cylinder(x - 1.2, KAI_Y + 0.25, QUAY_Z + 46, 1.0, 1.4)
    d.prop("ship", -130, QUAY_Z + 60, 1.3, SEA_Y)
    d.prop("ship", 140, QUAY_Z + 80, -0.4, SEA_Y)
    bridge(d, (-24.0, KAI_Y, QUAY_Z - 0.2), (-24.0, KAI_Y, QUAY_Z + 11.0), 5.0, "stone", pier_at=None)
    d.prop("lighthouse_harbor", -24.0, QUAY_Z + 15.0, 0.0, KAI_Y)
    d.collider_cylinder(-24.0, KAI_Y, QUAY_Z + 15.0, 6.8, 54.0)
    d.keep_clear.append((-34.0, QUAY_Z + 4.0, -14.0, QUAY_Z + 26.0))
    d.light((-24.0, KAI_Y + 44.5, QUAY_Z + 15.0), 55.0, (1.0, 0.85, 0.55), 4.0)
    for x in (-118, -40, 52, 124):
        d.prop("crane", x, QUAY_Z - 1.6, 0.0, KAI_Y, "solid")
        d.collider_cylinder(x, KAI_Y, QUAY_Z - 1.6, 0.7, 14.0)
    for x in (-130, -84, -6, 36, 110):
        d.prop("barrels", x, QUAY_Z - 2.2, x * 0.1, KAI_Y)
        d.collider_cylinder(x, KAI_Y, QUAY_Z - 2.2, 1.0, 1.2)
        d.prop("crates", x + 4, QUAY_Z - 2.4, x * 0.07, KAI_Y)
        d.collider_cylinder(x + 4, KAI_Y, QUAY_Z - 2.4, 1.0, 1.5)

    landmark(d, "zollhaus", -27, 49, math.pi / 2, 5, 4, 6, "civic", "office", y=market_y, doors=[("front", 2, 0)], sign="fabric_blue",
             chimneys=2, dormers=True, crown="dome")
    landmark(d, "fischhalle", 30, 26, -math.pi / 2, 7, 4, 2, "harbor", "market", y=market_y, hall=True,
             doors=[("front", 1, 0), ("front", 5, 0)], roof="gable", chimneys=0, crown="cupola")
    landmark(d, "zum_ankerplatz", -36, 26, math.pi / 2, 4, 3, 5, "harbor", "tavern", y=market_y, doors=[("front", 2, 0)],
             sign="fabric_red", awning="fabric_red", balconies=True, crown="cupola")
    landmark(d, "seemannskirche", -4, -64, 0.0, 4, 5, 4, "civic", "church", doors=[("front", 2, 0)], chimneys=0, crown="spire")
    landmark(d, "kontor_ost", 86, 26, -math.pi / 2, 4, 4, 6, "harbor", "office", doors=[("front", 2, 0)], sign="fabric_green", crown="turret")

    common = dict(widths=(2, 3, 3), depths=(3, 3, 4), floors=(4, 5, 5, 6), roof="gable", balconies=True)
    frontage(d, kai, -1, 4, kai.length - 4, "harbor", ("warehouse", "tavern", "warehouse", "shop", "home"), "kai_n", awning="fabric_red",
             sign="fabric_red", **common)
    frontage(d, kauf, 1, 4, kauf.length - 4, "harbor", ("shop", "home", "tavern", "shop", "workshop"), "kauf_s", awning="fabric_green",
             sign="fabric_green", **common)
    frontage(d, kauf, -1, 4, kauf.length - 4, "harbor", ("home", "shop", "home", "workshop"), "kauf_n", awning="fabric_blue",
             sign="fabric_blue", **common)
    frontage(d, ober, 1, 6, ober.length - 6, "civic", ("home", "office", "home", "shop"), "ober_s", awning="fabric_blue",
             sign="fabric_blue", **common)
    frontage(d, ober, -1, 6, ober.length - 6, "harbor", ("home", "home", "shop", "tavern"), "ober_n", awning="fabric_red",
             sign="fabric_red", **common)
    frontage(d, klippe, 1, 4, klippe.length - 4, "harbor", ("home", "home", "workshop"), "klip_s", **common)
    frontage(d, klippe, -1, 4, klippe.length - 4, "slum", ("home", "home", "tavern"), "klip_n", **common)
    for k, lane in enumerate(lanes):
        for side in (1, -1):
            frontage(d, lane, side, 3, lane.length - 3, ("harbor", "slum", "harbor")[k % 3], ("home", "shop", "home", "workshop"),
                     f"lane{k}{'ab'[side < 0]}", **common)

    for st in (kai, kauf, ober, klippe, marktgasse, *lanes):
        lamps_along(d, st, 17.0)
    lamps_along(d, kai, 34.0, side=-1, start=20.0)
    banners_along(d, kauf, 30.0)
    banners_along(d, ober, 36.0)
    for st in (kai, ober):
        flora_along(d, st, ("planter_iron", "bush_coastal"), spacing=24.0, start=12.0)
    plaza_planters(d, markt, market_y, ("planter_iron", "bush_coastal"), inset=2.0)
    scatter_trees(d, (-150, -150, 150, 40), 125, "hafen-trees",
                  kinds=("tree_coastal", "conifer", "tree_c"), shrubs=("bush_coastal", "bush_wild"))
    for k, (ax, az, ay) in enumerate(((-60, 120, 70), (80, -60, 95))):
        d.prop("airship", ax, az, k * 2.1 + 0.4, ay, "deco")
    d.spawn = (2.0, market_y, 44.0)
    d.spawn_yaw = math.pi
    d.sprawl = sprawl.grow(d, sprawl.Plan(("harbor", "brick"), ("warehouse", "tavern", "shop", "home", "office", "home"),
                                         home_styles=("harbor", "harbor", "brick", "slum"), works_styles=("harbor", "soot"),
                                         works_uses=("warehouse", "workshop", "factory"), works_angle=-0.3, bridge_kind="timber",
                                         blocked=lambda x, z: float(d.terrain.natural_height(x, z)) < 2.5 or z > 100.0, arterials=8,
                                         awning="fabric_blue", sign="fabric_red", angle0=0.0,
                                         tree_kinds=("tree_coastal", "tree_coastal", "tree_c", "conifer"),
                                         shrub_kinds=("bush_coastal",), street_flora=("planter_iron", "bush_coastal"), tree_density=1.05,
                                         landmark_kinds=("harbor_gantry_crane", "sea_watch_bastion", "maritime_signal_mast",
                                                         "drydock_arch", "airship_mooring_mast", "bell_campanile"),
                                         landmark_target=99))
    d.weld()
    plan.emit()
    return d


def _closest(street, xz):
    pts = street.pts
    k = int(np.argmin(np.hypot(pts[:, 0] - xz[0], pts[:, 1] - xz[1])))
    return min(street.length, k * 2.0)


def _node_near(d, nodes, xz):
    return min(nodes, key=lambda n: math.hypot(d.nodes[n][0] - xz[0], d.nodes[n][2] - xz[1]))
