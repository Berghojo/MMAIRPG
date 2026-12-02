"""Industriebezirk: steam, steel and progress (city_aetherhaven.png, panel 2).

The district falls from a western plateau over a sooty escarpment to the Kohlekanal and rises again to the eastern
works. Foundries and factory halls stand on the plateau under their smokestacks, warehouses line both quays,
workers' houses climb the escarpment. Two iron bridges and a high catwalk cross the canal; the station to the
Innenstadt sits at the top of the plateau, the harbour line leaves along the canal to the south, and the lift down
to Atoxic stands next to the undercity stair at the north-eastern works.
"""

import math

import numpy as np

from mmworld import sprawl
from mmworld.city import Street, branch, bridge, plaza, stairs
from mmworld.lots import frontage
from mmworld.scene import District
from mmworld.terrain import fbm_2d, smoothstep
from mmworld.transit_sites import TransitPlan, lift, station

from .common import banners_along, flora_along, lamps_along, landmark, quay, scatter_trees, undercity_gate, water

CANAL_X0, CANAL_X1 = 14.0, 30.0
CANAL_FLOOR, CANAL_WATER = -2.6, -0.8
CANAL_NORTH = -820.0
CANAL_BANK = 5.0


def relief(X, Z):
    plateau = 11.0 * smoothstep(-28.0, -62.0, X)
    canal = -6.0 * np.exp(-((X - 22.0) / 11.0) ** 2)
    east = 7.0 * smoothstep(50.0, 130.0, X)
    rough = 2.2 * fbm_2d(X, Z, 60.0, 4, 31) + 0.8 * fbm_2d(X, Z, 15.0, 3, 37)
    return 5.0 + plateau + canal + east + rough


def carve(base):
    def land(X, Z):
        y = base(X, Z)
        dz = np.maximum(Z - 104.0, 0.0) + np.maximum(CANAL_NORTH - Z, 0.0)
        dist = np.hypot(np.abs(X - 22.0), dz)
        return CANAL_BANK + (y - CANAL_BANK) * smoothstep(14.0, 70.0, dist)

    return land


def _ground(x, z, y, slope):
    near_canal = (x > CANAL_X0 - 14) & (x < CANAL_X1 + 14) & (z < 104)
    town = np.hypot(x, z) < 150 + 40 * fbm_2d(x, z, 80.0, 2, 9)
    patch = fbm_2d(x, z, 23.0, 2, 5)
    return np.where(slope < 0.72, "rock_dark", np.where(slope < 0.9, "dirt", np.where(near_canal, "ballast", np.where(
        town, np.where(patch > 0.15, "ballast", np.where(patch > -0.2, "dirt", "grass")), np.where(patch > 0.3, "dirt", "grass")))))


def build():
    land = carve(sprawl.landscape(31, sprawl.ring_mean(relief, 310.0), hills=15.0, mountains=160.0, ravines=((0.4, -360.0, 14.0, 20.0),)))
    d = District("industriebezirk", "INDUSTRIEBEZIRK", "Dampf, Stahl und Fortschritt", sprawl.terrain(relief, land), sprawl.BOUNDS,
                 fog=(0.55, 0.50, 0.44), fog_density=0.0045)
    d.ground_rule = _ground
    d.sun_color = [2.6, 2.0, 1.45]
    plan = TransitPlan(d)
    h = d.terrain.natural_height

    _, west_court = station(d, plan, "innenstadt", -126.0, -30.0, math.pi / 2, building_style="brick")
    _, south_court = station(d, plan, "hafenviertel", 52.0, 126.0, math.pi, building_style="soot")
    lift_node, lift_court = lift(d, plan, "atoxic", 104.0, -104.0, -math.pi * 0.75)

    canal = [(CANAL_X0, -160), (CANAL_X1, -160), (CANAL_X1, 104), (CANAL_X0, 104)]
    d.terrain.grade_polygon(canal, CANAL_FLOOR, margin=0.2, shoulder=0.0, dig_only=True)
    d.keep_clear.append((CANAL_X0 - 1, -160, CANAL_X1 + 1, 104))

    works_y = round(h(-90, 0) + 0.3, 2)
    yard = [(-108, -12), (-70, -12), (-70, 30), (-108, 30)]
    plaza(d, yard, works_y, material="cobble_dark")
    d.prop("crates", -100, 24, 0.3, works_y)
    d.prop("barrels", -78, 24, 1.2, works_y)
    d.collider_cylinder(-100, works_y, 24, 1.0, 1.5)
    d.collider_cylinder(-78, works_y, 24, 1.0, 1.2)
    d.prop("water_tank", -104, -6, 0.0, works_y)
    d.collider_cylinder(-104, works_y, -6, 2.2, 9.0)
    bf_y = round(float(h(-26.0, -30.0)), 2)
    d.prop("blast_furnace_titan", -26.0, -30.0, 0.35, bf_y)
    d.collider_cylinder(-26.0, bf_y, -30.0, 8.4, 52.0)
    d.keep_clear.append((-38.0, -42.0, -14.0, -18.0))
    d.light((-26.0, bf_y + 12.0, -24.0), 34.0, (1.0, 0.48, 0.16), 3.6)
    d.vent((-26.0, bf_y + 47.0, -30.0), 2.8)

    gleis = Street(d, [west_court[::2], (-112, -24), (-100, -14)], 9.0, name="Gleisweg", material="cobble_dark",
                   ends=(west_court[1], works_y))
    hoch = Street(d, [(-89, -12.5), (-90, -40), (-84, -80), (-60, -108), (-20, -118)], 10.0, name="Hochofenstrasse",
                  material="cobble_dark", ends=(works_y, None))
    werk = Street(d, [(-89, 30.5), (-88, 60), (-70, 92), (-40, 112)], 9.0, name="Werkstrasse", material="cobble_dark",
                  ends=(works_y, None))

    bank_w = round(max(h(6, -40), h(6, 40)) + 0.2, 2)
    kanal = Street(d, [(6, -130), (6, -60), (7, 0), (6, 60), (6, 100)], 10.0, name="Kanalstrasse", material="cobble_dark",
                   max_grade=0.05)
    ostkai = Street(d, [(38, -130), (38, -60), (38, 0), (38, 60), (40, 100), (48, 112)], 10.0, name="Ostkai", material="cobble_dark",
                    max_grade=0.05)
    d.terrain.grade_polygon(canal, CANAL_FLOOR, margin=0.2, shoulder=0.0, dig_only=True)
    for st, x_face, toward in ((kanal, CANAL_X0, (1, 0)), (ostkai, CANAL_X1, (-1, 0))):
        for k in range(len(st.pts) - 1):
            (x0, z0), (x1, z1) = st.pts[k], st.pts[k + 1]
            if -150 < z0 < 102 and -150 < z1 < 102:
                quay(d, (x_face, z0), (x_face, z1), float(st.y[k]) - 0.1, CANAL_FLOOR - 0.5, toward)
    water(d, [(CANAL_X0, -160), (CANAL_X1, -160), (CANAL_X1, 102), (CANAL_X0, 102)], CANAL_WATER)
    north = [(CANAL_X0, CANAL_NORTH), (CANAL_X1, CANAL_NORTH), (CANAL_X1, -160), (CANAL_X0, -160)]
    d.terrain.grade_polygon(north, CANAL_FLOOR, margin=0.2, shoulder=0.0, dig_only=True)
    water(d, north, CANAL_WATER)
    for x_face, toward in ((CANAL_X0, (1, 0)), (CANAL_X1, (-1, 0))):
        for z0 in np.arange(CANAL_NORTH, -160.0, 24.0):
            z1 = min(z0 + 24.0, -160.0)
            top = float(min(d.terrain.natural_height(x_face, z0), d.terrain.natural_height(x_face, z1)))
            quay(d, (x_face, z0), (x_face, z1), top - 0.1, CANAL_FLOOR - 0.5, toward)
    d.wet.append(lambda x, z: (np.asarray(x) > CANAL_X0 - 3.0) & (np.asarray(x) < CANAL_X1 + 3.0) & (np.asarray(z) > CANAL_NORTH - 3.0)
                 & (np.asarray(z) < 104.0))

    low_y = _escarpment_stairs(d, hoch, -60)
    Street(d, [(-38, -60), (-20, -61), (1, -60)], 7.0, name="Treppengasse", material="cobble_dark",
           ends=(low_y, float(kanal.point(_closest(kanal, (6, -60)))[1])))
    abstieg = Street(d, [(-70, 10), (-48, 6), (-30, 2), (-12, 0), (1, 0)], 9.0, name="Abstieg", material="cobble_dark",
                     ends=(works_y, float(kanal.point(_closest(kanal, (6, 0)))[1])), max_grade=0.12)
    unten = Street(d, [(1, 60), (-20, 62), (-40, 70), (-60, 82), (-75, 84)], 8.0, name="Russgasse", material="cobble_dark",
                   ends=(float(kanal.point(_closest(kanal, (6, 60)))[1]), None))

    b1 = kanal.point(_closest(kanal, (6, -40)))
    e1 = ostkai.point(_closest(ostkai, (38, -40)))
    bridge(d, (11.2, b1[1], -40), (32.8, e1[1], -40), 7.0, "iron")
    b2 = kanal.point(_closest(kanal, (6, 40)))
    e2 = ostkai.point(_closest(ostkai, (38, 40)))
    bridge(d, (11.2, b2[1], 40), (32.8, e2[1], 40), 7.0, "stone")
    d.keep_clear.append((0, -46, 44, -34))
    d.keep_clear.append((0, 34, 44, 46))

    cat_y = round(works_y + 2.0, 2)
    foot_y = round(float(kanal.point(_closest(kanal, (6, -82)))[1]), 2)
    stairs(d, (-3, foot_y, -82), (-3, cat_y, -104), 3.2, "iron", rail=True)
    bridge(d, (-3, cat_y, -106), (54, cat_y, -106), 3.2, "iron", roof=True)
    east_y = round(h(56, -84) + 0.1, 2)
    stairs(d, (56, cat_y, -106), (56, east_y, -84), 3.2, "iron", rail=True)
    d.keep_clear.append((-6, -110, 60, -80))

    ost = Street(d, [(43, 0), (70, -4), (96, -20), (110, -50), (112, -86), lift_court[::2]], 10.0, name="Kesselweg",
                 material="cobble_dark", ends=(float(ostkai.point(_closest(ostkai, (38, 0)))[1]), lift_court[1]))
    d.nav_edge(lift_node, ost.nodes[-1], 3.0)
    gate_node, gate_court = undercity_gate(d, 78.0, -112.0, 0.0)
    unter = branch(d, ost, (108, -80), [(90, -100), gate_court[::2]], 7.0, name="Unterstadtweg", material="cobble_dark")
    d.nav_edge(gate_node, unter.nodes[-1], 3.0)

    sued = branch(d, ostkai, (46, 108), [south_court[::2]], 9.0, name="Bahnhofsrampe", material="cobble_dark")
    d.nav_edge(sued.nodes[-1], d.nav_node(south_court, "plaza"), 4.0)
    gleisnode = d.nav_node(west_court, "plaza")
    if gleis.nodes:
        d.nav_edge(gleisnode, gleis.nodes[0], 4.0)

    lanes = [
        branch(d, ost, (80, -10), [(84, 20), (90, 50), (96, 80)], 8.0, name="Nietgasse", material="cobble_dark"),
        branch(d, hoch, (-86, -60), [(-110, -64), (-130, -76)], 7.0, name="Schlackenweg", material="cobble_dark"),
        branch(d, kanal, (6, -100), [(-16, -96), (-36, -88)], 7.0, name="Kohlenstiege", material="cobble_dark"),
    ]

    _works(d, works_y, ostkai, ost)
    common = dict(widths=(2, 3, 3), depths=(3, 3, 4), floors=(4, 5, 6, 7), roof="gable", dormers=False)
    frontage(d, kanal, -1, 4, kanal.length - 4, "brick", ("warehouse", "home", "workshop", "home", "tavern"), "kan_w",
             awning="fabric_green", sign="fabric_green", **common)
    frontage(d, ostkai, 1, 4, ostkai.length - 10, "soot", ("warehouse", "warehouse", "workshop", "home"), "kai_o", **common)
    frontage(d, hoch, 1, 6, hoch.length - 2, "soot", ("home", "workshop", "home", "shop"), "hoch_o", awning="fabric_red",
             sign="fabric_red", **common)
    frontage(d, hoch, -1, 6, hoch.length - 2, "brick", ("home", "home", "tavern", "workshop"), "hoch_w", **common)
    frontage(d, werk, 1, 6, werk.length - 2, "brick", ("home", "shop", "home"), "werk_o", awning="fabric_blue", sign="fabric_blue",
             **common)
    frontage(d, werk, -1, 6, werk.length - 2, "soot", ("workshop", "home", "warehouse"), "werk_w", **common)
    frontage(d, abstieg, 1, 4, abstieg.length - 6, "brick", ("home", "home", "shop"), "abs_n", awning="fabric_red", sign="fabric_red",
             **common)
    frontage(d, abstieg, -1, 4, abstieg.length - 6, "soot", ("home", "workshop", "home"), "abs_s", **common)
    frontage(d, unten, 1, 4, unten.length - 2, "slum", ("home", "home", "tavern"), "russ_n", **common)
    frontage(d, unten, -1, 4, unten.length - 2, "brick", ("home", "shop", "home"), "russ_s", **common)
    frontage(d, ost, 1, 6, ost.length - 10, "soot", ("warehouse", "workshop", "home"), "ost_n", **common)
    frontage(d, ost, -1, 6, ost.length - 10, "brick", ("home", "tavern", "home", "shop"), "ost_s", awning="fabric_green",
             sign="fabric_green", **common)
    for k, lane in enumerate(lanes):
        for side in (1, -1):
            frontage(d, lane, side, 3, lane.length - 3, ("brick", "soot")[(k + side) % 2], ("home", "workshop", "home", "warehouse"),
                     f"lane{k}{'ab'[side < 0]}", **common)

    for st in (gleis, hoch, werk, kanal, ostkai, abstieg, unten, ost, *lanes):
        lamps_along(d, st, 16.0)
    banners_along(d, kanal, 36.0)
    for z in (-110, -20, 60):
        d.prop("crane", 34.5, z, -math.pi / 2, float(ostkai.point(_closest(ostkai, (38, z)))[1]), "solid")
        d.collider_cylinder(34.5, float(ostkai.point(_closest(ostkai, (38, z)))[1]), z, 0.7, 14.0)
    for z in (-90, -10, 70):
        d.prop("ship", 22.0, z, 0.0, CANAL_WATER, "deco", scale=(0.5, 0.5, 0.5))
    for k in range(10):
        d.prop("pipe_run", -112 + k * 4.0, -10.0, 0.0, works_y, "deco", scale=(1.0, 1.0, 1.0))
    for st in (hoch, kanal, ostkai):
        flora_along(d, st, ("planter_iron",), spacing=28.0, start=14.0)
    scatter_trees(d, (-150, -150, 150, 150), 80, "industrie-trees",
                  kinds=("tree_soot", "tree_soot", "conifer"), shrubs=("bush_moss", "planter_iron"))
    for k, (ax, az, ay) in enumerate(((-40, -60, 85), (90, 40, 95))):
        d.prop("airship", ax, az, k * 2.3, ay, "deco")
    d.spawn = (-89.0, works_y, 10.0)
    d.spawn_yaw = math.pi / 2
    d.sprawl = sprawl.grow(d, sprawl.Plan(("soot", "brick"), ("workshop", "warehouse", "home", "tavern", "shop", "home"),
                                         home_styles=("brick", "soot", "slum"), works_uses=("factory", "foundry", "warehouse", "workshop"),
                                         works_angle=0.0, works_spread=0.9, material="cobble_dark", lane_material="cobble_dark",
                                         bridge_kind="iron", awning="fabric_red", sign="fabric_red", angle0=0.15, conifers=0.35,
                                         tree_kinds=("tree_soot", "tree_soot", "conifer"), shrub_kinds=("bush_moss",),
                                         street_flora=("planter_iron",), tree_density=0.75,
                                         landmark_kinds=("gasholder_frame", "steam_hammer_gantry", "cooling_tower_hyper",
                                                         "cogwheel_monument", "airship_mooring_mast", "canyon_lift_tower"),
                                         landmark_target=99))
    d.weld()
    plan.emit()
    d.poi("undercity", (78.0, d.terrain.height(78, -112), -112.0), 0.0, targetMap="atoxic", targetSite=0)
    return d


def _works(d, works_y, ostkai, ost):
    for name, x, z, yaw, bw, bd, use in (("hochofen", -66, -22, math.pi / 2, 8, 5, "foundry"),
                                         ("kesselhalle", -132, 74, -math.pi / 2, 7, 4, "factory"),
                                         ("walzwerk", 104, 66, -math.pi / 2, 6, 4, "factory")):
        b = landmark(d, name, x, z, yaw, bw, bd, 3, "soot", use, y=works_y if name == "hochofen" else None, hall=True,
                     doors=[("front", 1, 0), ("front", bw - 2, 0)], roof="flat", chimneys=0, crown="stack")
        if b is not None:
            cx, _, cz = b.world(b.W + 3.0, 0, -b.D * 0.5)
            d.prop("smokestack", cx, cz, 0.0, b.base_y - 0.2)
            d.collider_cylinder(cx, b.base_y, cz, 1.7, 29.0)
            d.vent((cx, b.base_y + 29.0, cz), 2.0)
    landmark(d, "zum_rostigen_kessel", -70, 40, -math.pi / 2, 3, 3, 5, "brick", "tavern", doors=[("front", 1, 0)], sign="fabric_red",
             awning="fabric_red", chimneys=2, crown="turret")
    landmark(d, "maschinenhalle_ost", 60, -60, -math.pi / 2, 6, 4, 3, "soot", "factory", hall=True, doors=[("front", 1, 0), ("front", 4, 0)],
             roof="flat", chimneys=0, crown="stack")
    landmark(d, "gaswerk", 120, 10, -math.pi / 2, 5, 4, 3, "brick", "factory", hall=True, doors=[("front", 2, 0)], roof="flat", chimneys=0,
             crown="stack")
    d.prop("smokestack", 118, -8, 0.0)
    d.collider_cylinder(118, d.terrain.height(118, -8), -8, 1.7, 29.0)
    d.vent((118, d.terrain.height(118, -8) + 28.5, -8), 2.0)
    for x, z in ((126, 40), (126, 56)):
        d.prop("water_tank", x, z, 0.0)
        d.collider_cylinder(x, d.terrain.height(x, z), z, 2.2, 9.0)


def _escarpment_stairs(d, hoch, z):
    p_top = hoch.point(_closest(hoch, (-86, z)))
    low_y = round(float(d.terrain.natural_height(-40, z)) + 0.2, 2)
    stairs(d, (p_top[0] + 5.5, p_top[1], z), (-40, low_y, z), 4.0, "ashlar_dark", rail=True)
    d.keep_clear.append((p_top[0] + 4, z - 4, -38, z + 4))
    return low_y


def _closest(street, xz):
    pts = street.pts
    k = int(np.argmin(np.hypot(pts[:, 0] - xz[0], pts[:, 1] - xz[1])))
    return min(street.length, k * 2.0)
