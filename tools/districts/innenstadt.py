"""Innenstadt: the old town on the castle hill. Power, splendour and politics (city_aetherhaven.png, panel 1).

The hill rises from the river meadows in the south to the palace square on the crown. The Koenigsweg climbs it in
switchbacks along the contours, so the town stands in three stacked rows; stairs cut straight up between the rows,
the grand stair climbs from the market over a viewing terrace to the crown, and a stone bridge carries the
Hangweg over the lower switchback. Stations sit at the foot of the hill (west and south) and behind the palace;
the lift to Die Tiefe stands on the eastern cliff.
"""

import math

import numpy as np

from mmworld import sprawl
from mmworld.city import Street, branch, bridge, plaza, stairs
from mmworld.lots import frontage
from mmworld.scene import District
from mmworld.terrain import fbm_2d, smoothstep
from mmworld.transit_sites import TransitPlan, lift, station

from .common import banners_along, flora_along, lamps_along, plaza_planters, scatter_trees


def relief(X, Z):
    hill = 34.0 * np.exp(-(((X - 10) / 85.0) ** 2 + ((Z + 55) / 95.0) ** 2))
    shoulder = 8.0 * np.exp(-(((X + 70) / 60.0) ** 2 + ((Z + 40) / 70.0) ** 2))
    cliff = -16.0 * smoothstep(112.0, 150.0, X)
    river = -5.0 * np.exp(-((Z - 170.0) / 18.0) ** 2)
    rough = 4.0 * fbm_2d(X, Z, 70.0, 4, 11) + 1.2 * fbm_2d(X, Z, 17.0, 3, 23)
    far = 25.0 * smoothstep(240.0, 480.0, np.hypot(X, Z)) * (0.6 + fbm_2d(X, Z, 160.0, 3, 5))
    return 3.0 + hill + shoulder + cliff + river + rough + far


def build():
    land = sprawl.landscape(13, sprawl.ring_mean(relief, 310.0), hills=16.0, ravines=((0.9, 320.0, 18.0, 22.0), (2.6, -420.0, 14.0, 18.0)))
    d = District("innenstadt", "INNENSTADT", "Macht, Pracht und Politik", sprawl.terrain(relief, land), sprawl.BOUNDS)
    plan = TransitPlan(d)
    h = d.terrain.natural_height

    _, west_court = station(d, plan, "industriebezirk", -128.0, 20.0, math.pi / 2)
    _, south_court = station(d, plan, "aussenbezirk", -30.0, 128.0, math.pi)
    _, north_court = station(d, plan, "wissenschaftsbezirk", 60.0, -112.0, 0.0, tunnel=(True, False))
    lift_node, lift_court = lift(d, plan, "dietiefe", 122.0, 26.0, -math.pi / 2)

    market_y = round(h(-34, 50) + 0.2, 2)
    market = [(-58, 34), (-14, 30), (-10, 66), (-52, 72)]
    d.keep_clear.append((-40, -40, -22, 32))
    plaza(d, market, market_y)
    d.prop("fountain", -34, 51, 0.0, market_y)
    d.collider_cylinder(-34, market_y, 51, 4.2, 1.0)
    for sx, sz in ((-50, 40), (-44, 40), (-24, 38), (-18, 44), (-50, 62), (-20, 62)):
        face = math.pi if sz < 50 else 0.0
        d.prop("stall", sx, sz, face, market_y)
        d.collider_cylinder(sx, market_y, sz, 1.4, 2.4)
        d.poi("market", (sx, market_y, sz + (1.6 if sz < 50 else -1.6)), face)
    for bx, bz in ((-40, 64), (-28, 64)):
        d.prop("bench", bx, bz, math.pi, market_y)
        d.poi("bench", (bx, market_y, bz), math.pi)

    koenigsweg = Street(d, [(-12, 32), (20, 28), (56, 16), (76, -6), (50, -14), (16, -20), (-14, -24), (-30, -36), (-16, -48)], 11.0,
                        name="Koenigsweg", ends=(market_y, None), max_grade=0.12)
    top_y = round(float(koenigsweg.y[-1]), 2)
    crown = [(-22, -46), (36, -46), (40, -90), (-18, -94)]
    plaza(d, crown, top_y)
    d.prop("statue", 10, -66, 0.0, top_y)
    d.collider_cylinder(10, top_y, -66, 2.0, 4.0)
    d.prop("clocktower_imperial", -8.0, -68.0, 0.0, top_y)
    d.collider_cylinder(-8.0, top_y, -68.0, 6.4, 58.0)
    d.keep_clear.append((-16.0, -76.0, 0.0, -60.0))
    d.light((-8.0, top_y + 39.0, -62.0), 42.0, (1.0, 0.78, 0.42), 3.4)
    for gx in (2, 18):
        d.poi("guard", (gx, top_y, -60), 0.0)
    for bx in (-6, 26):
        d.prop("bench", bx, -52, 0.0, top_y)
        d.poi("bench", (bx, top_y, -52), 0.0)

    bahnhof = Street(d, [west_court[::2], (-96, 26), (-74, 38), (-58, 46)], 9.0, name="Bahnhofstrasse", ends=(west_court[1], market_y))
    suedstr = Street(d, [south_court[::2], (-30, 104), (-34, 88), (-34, 72)], 10.0, name="Suedstrasse", ends=(south_court[1], market_y))
    _connect(d, bahnhof, west_court)
    _connect(d, suedstr, south_court)

    landing_y = round((market_y + top_y) / 2, 2)
    terrace = [(-44, -2), (-22, -2), (-22, 10), (-44, 10)]
    plaza(d, terrace, landing_y, nav_step=8.0)
    stairs(d, (-33, market_y, 30), (-33, landing_y, 10.5), 7.0, "ashlar", rail=True)
    stairs(d, (-33, landing_y, -2.5), (-26, top_y, -45.5), 7.0, "ashlar", rail=True)
    d.prop("bench", -40, 8, math.pi, landing_y)
    d.poi("bench", (-40, landing_y, 8), math.pi)

    hang_w = Street(d, [(-45, 4), (-66, 0), (-92, -6), (-114, -2)], 7.0, name="Hangweg", ends=(landing_y, None), max_grade=0.1)

    s2, s5 = _closest(koenigsweg, (30, 24)), _closest(koenigsweg, (30, -18))
    d.keep_clear.append((12, -16, 38, 26))
    p2, p5 = koenigsweg.point(s2), koenigsweg.point(s5)
    stairs(d, (p2[0] + 4, p2[1], p2[2] - 5.6), (p5[0] + 4, p5[1], p5[2] + 5.6), 4.0, "ashlar", rail=True)

    north_lane = stairs(d, (north_court[0], north_court[1], north_court[2]), (40, top_y, -88), 6.0, "ashlar", rail=True)

    s3 = _closest(koenigsweg, (64, 8))
    p3 = koenigsweg.point(s3)
    klippe = Street(d, [(p3[0] + 5, p3[2] + 3), (84, 18), (104, 24), lift_court[::2]], 6.0, name="Klippenweg", ends=(p3[1], lift_court[1]))
    d.nav_edge(lift_node, klippe.nodes[-1], 3.0)

    s5b = _closest(koenigsweg, (24, -18))
    upper = koenigsweg.point(s5b)
    bridge_y = round(upper[1], 2)
    belvedere = [(14, 33), (34, 33), (34, 46), (14, 46)]
    plaza(d, belvedere, bridge_y, nav_step=8.0)
    bridge(d, (24, bridge_y, upper[2] + 5.6), (24, bridge_y, 33.2), 4.5, "iron", pier_at=(0.12, 0.5))
    d.prop("bench", 20, 44, math.pi, bridge_y)
    d.poi("bench", (20, bridge_y, 44), math.pi)
    d.lamp(32, 44, math.pi, bridge_y)
    stairs(d, (-9.6, market_y, 40), (13.8, bridge_y, 40), 4.0, "ashlar", rail=True)
    d.keep_clear.append((-10, 36, 36, 48))
    d.keep_clear.append((12, -16, 36, 48))

    lanes = [
        branch(d, bahnhof, (-82, 32), [(-86, 56), (-82, 80), (-74, 100)], 7.0, name="Gerbergasse"),
        branch(d, suedstr, (-31, 98), [(-52, 100), (-80, 110), (-112, 104)], 7.0, name="Uferweg West"),
        branch(d, suedstr, (-31, 98), [(-6, 98), (24, 96), (56, 98), (88, 92)], 8.0, name="Uferweg Ost"),
        Street(d, [(-9.6, 60), (14, 72), (40, 80), (70, 78), (102, 68)], 8.0, ends=(market_y, None), name="Ostgasse"),
        Street(d, [(-22.5, -70), (-50, -66), (-76, -52), (-98, -30)], 7.0, ends=(top_y, None), name="Burggasse"),
        Street(d, [(40.5, -66), (66, -58), (88, -40), (100, -14)], 7.0, ends=(top_y, None), name="Domgasse"),
    ]

    for st in (bahnhof, suedstr, koenigsweg, hang_w, klippe, *lanes):
        lamps_along(d, st)
    banners_along(d, koenigsweg)
    banners_along(d, suedstr, 30.0)

    _landmarks(d, top_y, market_y)
    _frontages(d, bahnhof, suedstr, koenigsweg, hang_w, klippe)
    styles = ("brick", "baroque", "civic", "brick", "baroque", "civic")
    uses = (("home", "workshop", "home", "tavern"), ("home", "shop", "home"), ("home", "shop", "workshop", "warehouse"),
            ("home", "shop", "tavern", "office"), ("home", "office", "home"), ("home", "shop", "office"))
    for k, lane in enumerate(lanes):
        for side in (1, -1):
            frontage(d, lane, side, 3, lane.length - 3, styles[k], uses[k], f"lane{k}{'ab'[side < 0]}", widths=(2, 2, 3, 3, 4),
                     depths=(3, 3, 4), floors=(4, 4, 5, 6), awning=("fabric_red", "fabric_green", "fabric_blue")[k % 3],
                     sign=("fabric_red", "fabric_green", "fabric_blue")[(k + 1) % 3])

    for st in (koenigsweg, suedstr, bahnhof):
        flora_along(d, st, ("planter_baroque", "hedge_trimmed"), spacing=20.0, start=10.0)
    plaza_planters(d, market, market_y, ("planter_baroque", "cypress"), inset=2.2)
    plaza_planters(d, crown, top_y, ("cypress", "planter_baroque"), inset=2.0)
    plaza_planters(d, terrace, landing_y, ("planter_baroque",), inset=1.8, stride=2)
    plaza_planters(d, belvedere, bridge_y, ("planter_baroque",), inset=1.8, stride=2)
    scatter_trees(d, (-150, -150, 150, 150), 160, "innenstadt-trees",
                  kinds=("cypress", "tree_a", "tree_b", "tree_autumn"), shrubs=("bush_wild", "hedge_trimmed"))
    for k, (ax, az, ay) in enumerate(((-60, -20, 70), (80, 60, 85), (-20, 120, 95))):
        d.prop("airship", ax, az, k * 1.9, ay, "deco")
    d.spawn = (-34.0, market_y, 60.0)
    d.spawn_yaw = math.pi
    d.sprawl = sprawl.grow(d, sprawl.Plan(("baroque", "civic", "brick"), ("home", "shop", "home", "tavern", "office", "workshop"),
                                         home_styles=("brick", "civic", "baroque"), works_angle=2.4, awning="fabric_red", sign="fabric_green",
                                         tree_kinds=("cypress", "tree_a", "tree_b", "tree_autumn"),
                                         shrub_kinds=("bush_wild", "hedge_trimmed"),
                                         street_flora=("planter_baroque", "hedge_trimmed"), tree_density=1.15,
                                         landmark_kinds=("triumphal_arch", "rotunda_pavilion", "bell_campanile", "obelisk_monument",
                                                         "airship_mooring_mast", "statue_colossus", "glass_conservatory"),
                                         landmark_target=99))
    d.weld()
    plan.emit()
    return d


def _closest(street, xz):
    s_best, d_best = 0.0, 1e9
    s = 0.0
    while s <= street.length:
        x, _, z, _ = street.point(s)
        dd = math.hypot(x - xz[0], z - xz[1])
        if dd < d_best:
            s_best, d_best = s, dd
        s += 1.0
    return s_best


def _connect(d, street, court):
    n = d.nav_node((court[0], court[1], court[2]), "plaza")
    if street.nodes:
        d.nav_edge(n, street.nodes[0], 4.0)


def _landmarks(d, top_y, market_y):
    d.building("palast", -14, -84, 0.0, 9, 4, 6, top_y, "civic", "office", doors=[("front", 4, 0), ("back", 4, 0)], roof="gable",
               dormers=True, balconies=True, chimneys=3, crown="spire")
    d.building("dom", 28, -52, -math.pi / 2, 6, 4, 3, top_y, "baroque", "church", hall=True, doors=[("front", 1, 0), ("front", 2, 0)],
               roof="flat", chimneys=0, crown="spire")
    d.building("rathaus", -62, 70, math.pi / 2, 4, 4, 6, market_y, "civic", "office", doors=[("front", 1, 0), ("front", 2, 0)],
               dormers=True, balconies=True, crown="turret")
    d.building("zum_goldenen_zahnrad", -6, 70, -math.pi / 2, 3, 4, 4, market_y, "baroque", "tavern", doors=[("front", 1, 0)],
               sign="fabric_red", awning="fabric_red", chimneys=2, crown="cupola")
    d.building("markthalle", -14, 75, math.pi, 5, 3, 2, market_y, "brick", "market", hall=True, doors=[("front", 2, 0)], roof="flat",
               crown="dome")


def _frontages(d, bahnhof, suedstr, koenigsweg, hang_w, klippe):
    common = dict(widths=(2, 3, 3, 4), depths=(3, 4, 4), floors=(4, 5, 5, 6, 7))
    frontage(d, bahnhof, 1, 4, bahnhof.length - 8, "baroque", ("home", "shop", "home", "workshop"), "bhf_n", awning="fabric_green",
             sign="fabric_green", **common)
    frontage(d, bahnhof, -1, 4, bahnhof.length - 8, "brick", ("home", "shop", "tavern", "home"), "bhf_s", awning="fabric_red",
             sign="fabric_red", **common)
    frontage(d, suedstr, 1, 6, suedstr.length - 6, "baroque", ("shop", "home", "office"), "sued_w", awning="fabric_blue",
             sign="fabric_blue", **common)
    frontage(d, suedstr, -1, 6, suedstr.length - 6, "civic", ("home", "shop", "home"), "sued_o", awning="fabric_green", sign="fabric_green",
             **common)
    frontage(d, koenigsweg, 1, 8, koenigsweg.length - 4, "civic", ("home", "office", "shop", "home"), "kw_l", balconies=True,
             awning="fabric_red", sign="fabric_red", **common)
    frontage(d, koenigsweg, -1, 8, koenigsweg.length - 4, "baroque", ("home", "shop", "tavern", "office"), "kw_r", balconies=True,
             awning="fabric_blue", sign="fabric_blue", **common)
    frontage(d, hang_w, 1, 2, hang_w.length - 2, "brick", ("home", "workshop", "home"), "hw_n", **common)
    frontage(d, hang_w, -1, 2, hang_w.length - 2, "brick", ("home", "home", "shop"), "hw_s", **common)
    frontage(d, klippe, 1, 4, klippe.length - 10, "brick", ("home", "workshop"), "kl_n", **common)
    frontage(d, klippe, -1, 4, klippe.length - 10, "brick", ("home", "tavern"), "kl_s", **common)
