"""Die Tiefe: dirt, poverty and secrets (the gorge below the city).

A deep, winding gorge under the upper districts. The Russbach runs between quay walls on the floor; slum houses are
stacked on three terraces cut into both flanks, their lower storeys hanging below the terrace roads. Steep stairs
climb from terrace to terrace, timber footbridges cross the stream and two long bridges span the whole gorge at the
middle and upper terraces. Lifts lead up to the Innenstadt, the Hafenviertel and the Aussenbezirk.

Around this hand-placed core the gorge runs on through a 3.5 x 2.5 km landscape of ridges and mountain flanks. The
sprawl grows slum and brick neighbourhoods, soot-stained works and outskirts along roads that cross the gorge on
iron bridges, with conifer woods on the steep ground.
"""

import math

import numpy as np

from mmworld import sprawl
from mmworld.city import Street, bridge, plaza, stairs
from mmworld.lots import frontage
from mmworld.scene import District
from mmworld.terrain import fbm_2d, smoothstep
from mmworld.transit_sites import TransitPlan, lift

from .common import banners_along, flora_along, lamps_along, quay, scatter_trees, water

WALL = 50.0
RIVER_HALF = 6.0
RIVER_FLOOR, RIVER_Y = -2.4, -0.7
TERRACES = (30.0, 52.0, 74.0)


def meander(z):
    return 9.0 * np.sin(np.asarray(z, dtype=np.float64) / 55.0) + 4.0 * np.sin(np.asarray(z, dtype=np.float64) / 23.0 + 1.0)


def relief(X, Z):
    w = np.abs(X - meander(Z))
    gorge = WALL * smoothstep(16.0, 100.0, w + 5.0 * fbm_2d(X, Z, 40.0, 3, 61))
    rim = 22.0 * smoothstep(110.0, 220.0, w) * (0.6 + fbm_2d(X, Z, 90.0, 3, 63))
    rough = 1.0 * fbm_2d(X, Z, 12.0, 3, 67) + 2.5 * fbm_2d(X, Z, 35.0, 3, 69) * smoothstep(20.0, 60.0, w)
    return 0.6 + gorge + rim + rough


def carve(base):
    def land(X, Z):
        y = base(X, Z)
        w = np.abs(X - meander(Z)) + 5.0 * fbm_2d(X, Z, 40.0, 3, 61)
        return 0.6 + (y - 0.6) * smoothstep(16.0, 100.0, w) + 1.0 * fbm_2d(X, Z, 12.0, 3, 67)

    return land


def _ground(x, z, y, slope):
    patch = fbm_2d(x, z, 17.0, 2, 3)
    return np.where(slope < 0.8, "rock_dark", np.where(slope < 0.92, np.where(patch > 0.0, "rock", "dirt"),
                    np.where(patch > 0.3, "ballast", "dirt")))


def _line(offset, z0, z1, step=14.0):
    zs = np.arange(z0, z1 + 0.1, step)
    return [(float(meander(z) + offset), float(z)) for z in zs]


def build():
    land = carve(sprawl.landscape(61, sprawl.ring_mean(relief, 310.0), hills=20.0, mountains=160.0))
    d = District("dietiefe", "DIE TIEFE", "Schmutz, Armut und Geheimnisse", sprawl.terrain(relief, land), sprawl.BOUNDS,
                 fog=(0.24, 0.27, 0.25), fog_density=0.006)
    d.ground_rule = _ground
    d.sun_dir = [0.2, 0.9, 0.38]
    d.sun_color = [1.3, 1.15, 0.95]
    d.ambient = [0.12, 0.12, 0.1]
    d.ibl = 0.7
    d.time_of_day = 0.6
    d.probes = [{"pos": [0.0, 6.0, 0.0], "radius": 60.0, "tint": [0.85, 0.9, 0.8]}]
    plan = TransitPlan(d)
    h = d.terrain.natural_height

    river = _line(0.0, -sprawl.HALF_Z, sprawl.HALF_Z, 6.0)
    d.terrain.grade_corridor(np.array(river), [RIVER_FLOOR] * len(river), RIVER_HALF, 0.0, None, under=0.0)
    for k in range(len(river) - 1):
        (x0, z0), (x1, z1) = river[k], river[k + 1]
        water(d, [(x0 - RIVER_HALF - 0.3, z0), (x1 - RIVER_HALF - 0.3, z1), (x1 + RIVER_HALF + 0.3, z1), (x0 + RIVER_HALF + 0.3, z0)], RIVER_Y)

    hafen_node, hafen_court = lift(d, plan, "hafenviertel", float(meander(136)) - 13.0, 136.0, math.pi,
                                   y=round(float(h(meander(136) - 13, 136)) + 0.3, 2))
    inn_x = float(meander(-134)) - TERRACES[2]
    inn_node, inn_court = lift(d, plan, "innenstadt", inn_x, -134.0, 0.0, y=round(float(h(inn_x, -134)), 2))
    aus_x = float(meander(-132)) + TERRACES[1]
    aus_node, aus_court = lift(d, plan, "aussenbezirk", aus_x, -132.0, 0.0, y=round(float(h(aus_x, -132)), 2))

    floor_y = 0.9
    west = Street(d, _line(-13.0, -146, 128) + [hafen_court[::2]], 7.0, name="Russbachufer", material="cobble_dark",
                  max_grade=0.04, ends=(None, hafen_court[1]))
    east = Street(d, _line(13.0, -146, 146), 7.0, name="Schattenufer", material="cobble_dark", max_grade=0.04)
    d.nav_edge(hafen_node, west.nodes[-1], 3.0)
    d.terrain.grade_corridor(np.array(river), [RIVER_FLOOR] * len(river), RIVER_HALF, 0.0, None, under=0.0)
    for st, sgn in ((west, -1), (east, 1)):
        for k in range(len(river) - 1):
            (x0, z0), (x1, z1) = river[k], river[k + 1]
            if not (-148 < z0 < 148):
                continue
            top = float(np.interp(z0, st.pts[:, 1], st.y)) - 0.15
            quay(d, (x0 + sgn * RIVER_HALF, z0), (x1 + sgn * RIVER_HALF, z1), top, RIVER_FLOOR - 0.5, (-sgn, 0))

    bridges_z = (-100.0, -40.0, 20.0, 80.0)
    for z in bridges_z:
        m = float(meander(z))
        yw = float(np.interp(z, west.pts[:, 1], west.y))
        ye = float(np.interp(z, east.pts[:, 1], east.y))
        bridge(d, (m - 9.6, yw, z), (m + 9.6, ye, z), 3.6, "timber")
        d.keep_clear.append((m - 11, z - 3, m + 11, z + 3))

    markt_z0, markt_z1 = -14.0, 10.0
    mx = float(meander(-2))
    markt_y = round(float(np.interp(-2, west.pts[:, 1], west.y)) + 0.1, 2)
    markt = [(mx - 16.6, markt_z0), (mx - 16.6, markt_z1), (mx - 30, markt_z1), (mx - 30, markt_z0)]
    plaza(d, markt, markt_y, material="cobble_dark", rim="ashlar_dark")
    for k, (sx, sz) in enumerate(((mx - 21, -9), (mx - 26, -2), (mx - 21, 5))):
        d.prop("stall", sx, sz, math.pi / 2 + k * 0.2, markt_y)
        d.collider_cylinder(sx, markt_y, sz, 1.6, 2.6)
        d.poi("stall", (sx, markt_y, sz), math.pi / 2)
    d.poi("market", (mx - 23, markt_y, 0), math.pi / 2)
    d.keep_clear.append((mx - 31, markt_z0 - 1, mx - 16, markt_z1 + 1))

    terr = {}
    for sgn, side in ((-1, "w"), (1, "e")):
        for level, off in enumerate(TERRACES):
            z0, z1 = (-140, 140)
            pts = _line(sgn * off, z0, z1)
            if (sgn, level) == (-1, 2):
                pts = [inn_court[::2]] + _line(sgn * off, -124, z1)
            if (sgn, level) == (1, 1):
                pts = [aus_court[::2]] + _line(sgn * off, -122, z1)
            name = ("Untere", "Mittlere", "Obere")[level] + (" Westterrasse" if sgn < 0 else " Ostterrasse")
            ends = (inn_court[1], None) if (sgn, level) == (-1, 2) else (aus_court[1], None) if (sgn, level) == (1, 1) else None
            terr[(side, level)] = Street(d, pts, 7.0 - level * 0.5, name=name, material="cobble_dark", max_grade=0.09, ends=ends)
    d.nav_edge(inn_node, terr[("w", 2)].nodes[0], 3.0)
    d.nav_edge(aus_node, terr[("e", 1)].nodes[0], 3.0)

    links = []
    for side, sgn in (("w", -1), ("e", 1)):
        for lvl, zs in ((0, (-120.0, -30.0, 60.0, 118.0)), (1, (-80.0, 10.0, 100.0)), (2, (-50.0, 40.0))):
            for z in zs:
                lo = west if lvl == 0 and side == "w" else east if lvl == 0 else terr[(side, lvl - 1)]
                hi = terr[(side, lvl)]
                if lvl == 0:
                    lo = west if side == "w" else east
                    hi = terr[(side, 0)]
                ylo = float(np.interp(z, lo.pts[:, 1], lo.y))
                yhi = float(np.interp(z + 16, hi.pts[:, 1], hi.y))
                xlo = float(meander(z)) + sgn * ((13.0 if lvl == 0 else TERRACES[lvl - 1]) + lo.width / 2 + 0.4)
                xhi = float(meander(z + 16)) + sgn * (TERRACES[lvl] - hi.width / 2 - 0.4)
                stairs(d, (xlo, ylo, z), (xhi, yhi, z + 16), 3.0, "ashlar_dark", rail=True)
                d.keep_clear.append((min(xlo, xhi) - 2.5, z - 2.5, max(xlo, xhi) + 2.5, z + 18.5))
                links.append((xlo, z))

    for z, lvl, kind in ((-20.0, 1, "timber"), (52.0, 2, "iron")):
        a = terr[("w", lvl)]
        b = terr[("e", lvl)]
        ya = float(np.interp(z, a.pts[:, 1], a.y))
        yb = float(np.interp(z, b.pts[:, 1], b.y))
        m = float(meander(z))
        xa = m - TERRACES[lvl] + a.width / 2 + 0.2
        xb = m + TERRACES[lvl] - b.width / 2 - 0.2
        bridge(d, (xa, ya, z), (xb, yb, z), 4.0, kind, roof=(kind == "iron"))
        d.keep_clear.append((xa - 4, z - 5, xb + 4, z + 5))
    gx = float(meander(-62.0))
    d.prop("viaduct_arch_gate", gx, -62.0, 0.0, RIVER_FLOOR)
    for sx in (-1, 1):
        d.collider_cylinder(gx + sx * 19.5, RIVER_FLOOR, -62.0, 4.2, 46.0)
        d.keep_clear.append((gx + sx * 19.5 - 5.0, -68.0, gx + sx * 19.5 + 5.0, -56.0))
    d.light((gx, RIVER_FLOOR + 29.0, -62.0), 42.0, (1.0, 0.65, 0.35), 3.2)

    common = dict(widths=(2, 2, 3), depths=(3, 3), floors=(4, 5, 6, 7), roof="gable", balconies=True, max_below=3, gap=0.4)
    uses = [("home", "home", "workshop", "home", "tavern"), ("home", "shop", "home", "warehouse"), ("home", "home", "workshop")]
    for side_name, sgn in (("w", -1), ("e", 1)):
        for lvl in range(3):
            st = terr[(side_name, lvl)]
            for side in (1, -1):
                frontage(d, st, side, 3, st.length - 3, ("slum", "slum", "brick")[(lvl + (side > 0)) % 3], uses[lvl],
                         f"t{side_name}{lvl}{'ab'[side < 0]}", awning="fabric_green" if lvl == 0 else None,
                         sign="fabric_red" if lvl == 0 else None, **common)
    frontage(d, west, -1, 3, west.length - 3, "slum", ("home", "workshop", "tavern", "shop"), "ufer_w", awning="fabric_red",
             sign="fabric_red", **common)
    frontage(d, east, 1, 3, east.length - 3, "slum", ("warehouse", "home", "workshop", "home"), "ufer_e", **common)

    for st in (west, east, *terr.values()):
        lamps_along(d, st, 14.0)
    banners_along(d, west, 40.0)
    for k in range(10):
        z = -130 + k * 28
        d.prop("pipe_run", float(meander(z)) + (8.5 if k % 2 else -8.5), z, 0.0, RIVER_FLOOR, "deco")
    for st in (west, east):
        flora_along(d, st, ("bush_moss", "fungus_cluster"), spacing=26.0, start=12.0)
    scatter_trees(d, (-150, -150, 150, 150), 70, "tiefe-trees",
                  kinds=("tree_soot", "conifer"), shrubs=("bush_moss", "fungus_cluster"))
    d.spawn = (mx - 23.0, markt_y, 0.0)
    d.spawn_yaw = math.pi / 2
    d.wet.append(lambda x, z: np.abs(np.asarray(x) - meander(z)) < RIVER_HALF + 4.0)
    d.sprawl = sprawl.grow(d, sprawl.Plan(("slum", "brick"), ("home", "workshop", "home", "tavern", "shop", "warehouse"),
                                         home_styles=("slum", "slum", "brick"), works_styles=("soot", "slum"),
                                         works_uses=("warehouse", "workshop"), works_angle=2.4, fringe_uses=("home", "home", "workshop"),
                                         material="cobble_dark", lane_material="dirt", bridge_kind="iron", awning="fabric_green",
                                         sign="fabric_red", angle0=0.0, conifers=0.5,
                                         tree_kinds=("tree_soot", "conifer"), shrub_kinds=("bush_moss", "fungus_cluster"),
                                         street_flora=("bush_moss", "planter_iron"), tree_density=0.80,
                                         landmark_kinds=("canyon_lift_tower", "sewer_siphon_dome", "hanging_lantern_pylon",
                                                         "cogwheel_monument", "steam_hammer_gantry", "drydock_arch"),
                                         landmark_target=99))
    d.weld()
    plan.emit()
    return d
