"""Aussenbezirk: fields, works and open country.

A farming village on rolling land outside the city. The Dorfanger with its well and market stalls lies between the
village church and the inn; the Landstrasse comes in from the railway station, the Oststrasse leads to the lift down
into Die Tiefe. South of the green the Muehlenweg crosses the Muehlbach on a stone bridge beside the watermill. North
of the village a switchback road climbs the windmill ridge, two terrace lanes with farmhouses follow the contour of
the slope, and the Kammweg runs along the crest past the windmills.
"""

import math

import numpy as np

from mmworld import sprawl
from mmworld.city import Street, branch, bridge, edge_point, plaza
from mmworld.lots import frontage
from mmworld.scene import District
from mmworld.terrain import fbm_2d, smoothstep
from mmworld.transit_sites import TransitPlan, lift, station

from .common import flora_along, landmark, lamps_along, plaza_planters, quay, scatter_trees

BANK_Y = 5.0
STREAM_FLOOR, STREAM_Y = 1.6, 3.4
STREAM_HALF = 5.0


def stream_z(x):
    x = np.asarray(x, dtype=np.float64)
    return 70.0 + 12.0 * np.sin(x / 40.0) + 50.0 * np.sin(x / 310.0) * smoothstep(220.0, 420.0, np.abs(x))


def stream_bank(x):
    x = np.asarray(x, dtype=np.float64)
    return BANK_Y - 0.004 * np.sign(x) * np.maximum(np.abs(x) - 200.0, 0.0)


def stream_open(x):
    return smoothstep(200.0, 420.0, np.hypot(x, stream_z(x)))


def stream_level(x):
    return stream_bank(x) - (BANK_Y - STREAM_Y) - 4.8 * stream_open(x)


def carve(base):
    def land(X, Z):
        y = base(X, Z)
        dz = np.abs(Z - stream_z(X))
        w = stream_open(X)
        bank = stream_bank(X)
        y = bank + (y - bank) * smoothstep(9.0 + 6.0 * w, 40.0 + 30.0 * w, dz)
        depth = (BANK_Y - STREAM_FLOOR) + 4.6 * w
        return y - depth * (1.0 - smoothstep(STREAM_HALF - 1.0 + 2.0 * w, STREAM_HALF + 2.5 + 3.0 * w, dz))

    return land


def relief(X, Z):
    rolling = 6.0 + 5.0 * fbm_2d(X, Z, 90.0, 3, 41) + 0.8 * fbm_2d(X, Z, 17.0, 3, 43)
    ridge = 22.0 * smoothstep(25.0, 105.0, -Z) * (0.85 + 0.3 * fbm_2d(X, Z, 70.0, 2, 47))
    dz = np.abs(Z - stream_z(X))
    near = smoothstep(9.0, 40.0, dz)
    land = BANK_Y + (rolling + ridge - BANK_Y) * near
    channel = (BANK_Y - STREAM_FLOOR) * (1.0 - smoothstep(STREAM_HALF - 1.0, STREAM_HALF + 2.5, dz))
    return land - channel


def _ground(x, z, y, slope):
    i = np.floor((x + 7.0 * np.sin(z / 31.0)) / 34.0)
    j = np.floor((z + 5.0 * np.sin(x / 27.0)) / 26.0)
    v = np.mod(np.sin(i * 127.1 + j * 311.7) * 43758.5453, 1.0)
    crop = np.where(v < 0.5, "field", np.where(v < 0.62, "dirt", "grass"))
    village = np.hypot(x, z - 10.0) < 55.0
    land = np.where(village, "grass", crop)
    return np.where(slope < 0.75, "rock", np.where(slope < 0.9, "grass", land))


def build():
    land = carve(sprawl.landscape(29, sprawl.ring_mean(relief, 310.0), hills=18.0, mountains=150.0, ravines=((2.2, 380.0, 12.0, 20.0),)))
    d = District("aussenbezirk", "AUSSENBEZIRK", "Felder, Anlagen und Weite", sprawl.terrain(relief, land), sprawl.BOUNDS,
                 fog=(0.78, 0.7, 0.58), fog_density=0.0026)
    d.ground_rule = _ground
    d.sun_dir = [0.46, 0.52, 0.72]
    d.sun_color = [2.85, 2.15, 1.42]
    d.ambient = [0.2, 0.17, 0.13]
    d.ibl = 1.15
    d.time_of_day = 0.68
    plan = TransitPlan(d)
    h = d.terrain.natural_height

    _, west_court = station(d, plan, "innenstadt", -126.0, -6.0, math.pi / 2, building_style="rural")
    lift_x, lift_z = 124.0, 22.0
    lift_node, lift_court = lift(d, plan, "dietiefe", lift_x, lift_z, -math.pi / 2, y=round(h(lift_x, lift_z), 2))

    stream = [(float(x), float(stream_z(x))) for x in np.arange(-170.0, 171.0, 6.0)]

    green_y = round(h(0.0, 10.0) + 0.2, 2)
    green = [(-18, -4), (-6, -7), (8, -6), (18, -2), (20, 12), (17, 24), (4, 26), (-10, 25), (-19, 18), (-21, 6)]
    plaza(d, green, green_y, material="flagstone", rim="ashlar")
    d.prop("fountain", 0.0, 10.0, 0.0, green_y)
    d.collider_cylinder(0.0, green_y, 10.0, 2.4, 1.4)
    for k, (sx, sz) in enumerate(((-10, 4), (-11, 15), (10, 4), (10, 16))):
        yaw = math.atan2(-sx, 10 - sz)
        d.prop("stall", sx, sz, yaw, green_y)
        d.collider_cylinder(sx, green_y, sz, 1.6, 2.6)
        d.poi("stall", (sx, green_y, sz), yaw)
    for bx, bz in ((-4, 20), (5, 0)):
        d.prop("bench", bx, bz, math.atan2(-bx, 10 - bz), green_y)
        d.poi("bench", (bx, green_y, bz), math.atan2(-bx, 10 - bz))
    d.poi("market", (0.0, green_y, 4.0), 0.0)
    wm_y = round(float(h(56.0, -42.0)), 2)
    d.prop("grand_wind_mill", 56.0, -42.0, -0.35, wm_y)
    d.collider_cylinder(56.0, wm_y, -42.0, 7.6, 42.0)
    d.keep_clear.append((44.0, -54.0, 68.0, -30.0))

    land = Street(d, [west_court[::2], (-96, -4), (-64, 2), (-40, 6), (-22, 8)], 9.0, name="Landstrasse",
                  ends=(west_court[1], green_y), max_grade=0.07)
    d.nav_edge(land.nodes[0], d.nav_node(west_court, "plaza"), 4.0)
    ost = Street(d, [(21, 10), (46, 14), (76, 18), (100, 22), lift_court[::2]], 9.0, name="Oststrasse", ends=(green_y, lift_court[1]),
                 max_grade=0.07)
    d.nav_edge(ost.nodes[-1], lift_node, 3.0)

    bridge_x = 8.0
    north_bank = float(stream_z(bridge_x)) - STREAM_HALF - 4.0
    south_bank = float(stream_z(bridge_x)) + STREAM_HALF + 4.0
    muehle = Street(d, [(4, 27), (6, 40), (bridge_x, north_bank)], 7.0, name="Muehlenweg", ends=(green_y, BANK_Y + 0.3), max_grade=0.09)
    sued = Street(d, [(bridge_x, south_bank), (10, 104), (-14, 126), (-60, 132), (-110, 124)], 6.5, name="Suedweg", material="dirt",
                  curb=None, ends=(BANK_Y + 0.3, None), max_grade=0.09)
    sued_ost = branch(d, sued, (10, 106), [(40, 116), (80, 112), (120, 120)], 6.0, name="Ackerweg", material="dirt", curb=None,
                      max_grade=0.09)
    d.terrain.grade_corridor(np.array(stream), [STREAM_FLOOR] * len(stream), STREAM_HALF, 0.0, None, under=0.0)
    course = [(float(x), float(stream_z(x)), float(stream_level(x)), STREAM_HALF + 0.3 + 2.5 * float(stream_open(x)))
              for x in np.arange(-sprawl.HALF_X, sprawl.HALF_X + 1.0, 6.0)]
    for (x0, z0, y0, w0), (x1, z1, y1, w1) in zip(course, course[1:]):
        d.structure.quad("water", (x0, y0, z0 - w0), (x0, y0, z0 + w0), (x1, y1, z1 + w1), (x1, y1, z1 - w1), facing=(0, 1, 0))
    for k in range(len(stream) - 1):
        (x0, z0), (x1, z1) = stream[k], stream[k + 1]
        if -40 < x0 < 50:
            for sgn in (-1, 1):
                quay(d, (x0, z0 + sgn * STREAM_HALF), (x1, z1 + sgn * STREAM_HALF), BANK_Y - 0.2, STREAM_FLOOR - 0.5, (0, -sgn))
    bridge(d, (bridge_x, BANK_Y + 0.3, north_bank), (bridge_x, BANK_Y + 0.3, south_bank), 5.0, "stone")
    d.keep_clear.append((bridge_x - 6, north_bank - 2, bridge_x + 6, south_bank + 2))

    kamm = Street(d, [(-96, -116), (-60, -118), (-20, -112), (20, -116), (60, -120), (100, -114), (140, -118)], 6.0, name="Kammweg",
                  material="dirt", curb=None, max_grade=0.1)
    top = edge_point(kamm, (6, -114), (20, -90))
    hoehe = Street(d, [(-10, -6), (-16, -28), (30, -46), (-22, -64), (34, -84), (top[0], top[2])], 7.0, name="Hoehenweg",
                   ends=(green_y, top[1]), max_grade=0.11)
    upper = branch(d, hoehe, (34, -84), [(60, -86), (90, -84), (128, -88)], 6.0, name="Obere Hangterrasse", max_grade=0.04)
    lower = branch(d, hoehe, (30, -46), [(58, -48), (92, -46), (128, -50)], 6.0, name="Untere Hangterrasse", max_grade=0.04)
    westhang = branch(d, hoehe, (-22, -64), [(-50, -62), (-84, -60)], 6.0, name="Westhang", max_grade=0.05)

    for k, (wx, wz) in enumerate(((-74, -130), (-30, -128), (44, -134), (116, -130))):
        wy = round(h(wx, wz), 2)
        d.terrain.grade_polygon([(wx - 4.5, wz - 4.5), (wx + 4.5, wz - 4.5), (wx + 4.5, wz + 4.5), (wx - 4.5, wz + 4.5)], wy, margin=0.4,
                                shoulder=4.0)
        d.prop("windmill", wx, wz, math.pi + 0.2 * k, wy)
        d.collider_cylinder(wx, wy, wz, 3.2, 11.0)
        d.keep_clear.append((wx - 10, wz - 6, wx + 10, wz + 6))

    landmark(d, "dorfkirche", 4, -9, 0.0, 3, 5, 3, "rural", "church", y=green_y, hall=True, doors=[("front", 1, 0)], roof="gable",
             chimneys=0, crown="spire")
    landmark(d, "zum_goldenen_halm", -2, 28, math.pi, 4, 3, 4, "rural", "tavern", y=green_y, doors=[("front", 1, 0)], sign="fabric_red",
             crown="cupola")
    landmark(d, "dorfladen", 23, 18, -math.pi / 2, 3, 3, 3, "rural", "shop", y=green_y, doors=[("front", 1, 0)], shopfront=True,
             awning="fabric_green", sign="fabric_green")
    landmark(d, "wassermuehle", 3.0, 60.0, math.pi / 2, 3, 4, 4, "rural", "mill", y=BANK_Y + 0.3, doors=[("front", 1, 0)],
             roof="gable", crown="turret")
    landmark(d, "kornspeicher", 48, 8, 0.0, 4, 4, 3, "rural", "warehouse", hall=True, doors=[("front", 2, 0)], roof="gable",
             chimneys=0)

    village = dict(widths=(2, 3, 3), depths=(3, 4), floors=(3, 4, 4, 5), roof="gable", dormers=True, balconies=False)
    farms = dict(widths=(3, 4), depths=(3, 4), floors=(2, 2, 3), roof="gable", dormers=False, balconies=False, gap=9.0)
    for side in (1, -1):
        frontage(d, land, side, 8, 70, "rural", ("home", "shop", "home", "workshop"), f"land{'ab'[side < 0]}", awning="fabric_green",
                 sign="fabric_green", **village)
        frontage(d, land, side, 70, land.length - 4, "rural", ("home", "home", "workshop"), f"landd{'ab'[side < 0]}", **village)
        frontage(d, ost, side, 4, ost.length - 8, "rural", ("home", "workshop", "home", "shop", "warehouse"), f"ost{'ab'[side < 0]}",
                 awning="fabric_red", sign="fabric_red", **village)
        frontage(d, muehle, side, 4, muehle.length - 4, "rural", ("home", "workshop"), f"mue{'ab'[side < 0]}", **village)
        frontage(d, hoehe, side, 6, hoehe.length - 6, "rural", ("home", "warehouse", "home"), f"hoe{'ab'[side < 0]}", max_below=2, **farms)
        frontage(d, sued, side, 6, sued.length - 6, "rural", ("home", "warehouse", "mill", "home"), f"sued{'ab'[side < 0]}", **farms)
        frontage(d, sued_ost, side, 4, sued_ost.length - 4, "rural", ("home", "warehouse", "home"), f"acker{'ab'[side < 0]}", **farms)
        frontage(d, kamm, side, 6, kamm.length - 6, "rural", ("home", "warehouse"), f"kamm{'ab'[side < 0]}", **farms)
        frontage(d, westhang, side, 4, westhang.length - 4, "rural", ("home", "warehouse", "workshop"), f"west{'ab'[side < 0]}",
                 max_below=2, **farms)
    terrace = dict(widths=(2, 3, 3), depths=(3,), floors=(3, 4, 4), roof="gable", dormers=True, balconies=True, max_below=3, gap=3.0)
    for st, tag in ((upper, "ober"), (lower, "unter")):
        for side in (1, -1):
            frontage(d, st, side, 4, st.length - 4, "rural", ("home", "home", "warehouse", "workshop", "tavern"), f"{tag}{'ab'[side < 0]}",
                     **terrace)

    for st in (land, ost, muehle, hoehe):
        lamps_along(d, st, 22.0)
    for k, (cx, cz) in enumerate(((58, 12), (-60, 12), (30, 112), (-40, 120))):
        d.prop(("crates", "barrels")[k % 2], cx, cz, 0.4 * k, round(d.terrain.height(cx, cz), 2), "deco")
    for st in (land, ost, muehle):
        flora_along(d, st, ("bush_wild",), spacing=24.0, start=12.0)
    plaza_planters(d, green, green_y, ("bush_wild", "planter_baroque"), inset=2.0)
    scatter_trees(d, (-150, -150, 150, 150), 220, "aussen-trees",
                  kinds=("tree_autumn", "tree_a", "tree_b", "tree_c", "conifer"), shrubs=("bush_wild",))
    d.prop("airship", -40, 60, 0.6, 85, "deco")
    d.spawn = (0.0, green_y, 20.0)
    d.spawn_yaw = math.pi
    d.wet.append(lambda x, z: np.abs(np.asarray(z) - stream_z(x)) < STREAM_HALF + 4.0 + 3.0 * stream_open(x))
    d.sprawl = sprawl.grow(d, sprawl.Plan(("rural",), ("home", "shop", "home", "tavern", "workshop"), home_styles=("rural", "rural", "brick"),
                                         works_styles=("rural", "brick"), works_uses=("warehouse", "mill", "workshop"), arterials=5,
                                         works_angle=-0.6, lane_material="dirt", awning="fabric_green", sign="fabric_red",
                                         rings=(250.0, 520.0, 900.0), dense_r=330.0, homes_r=600.0, angle0=0.9, conifers=0.22,
                                         tree_kinds=("tree_autumn", "tree_a", "tree_b", "tree_c"),
                                         shrub_kinds=("bush_wild",), street_flora=("bush_wild",), tree_density=1.45,
                                         landmark_kinds=("stone_watch_keep", "chapel_bell_gable", "granary_silo_pair",
                                                         "wooden_wind_pump", "rotunda_pavilion", "obelisk_monument"),
                                         landmark_target=99))
    d.weld()
    plan.emit()
    return d
