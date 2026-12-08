"""Die Tiefe: dirt, poverty and secrets (city_aetherhaven.png, panel 4).

Expanded 840 x 840 m 100% hand-authored canyon metropolis: the winding Russbach gorge runs 760 m
between quay walls, crossed by 8 canal bridges, 4 high-altitude gorge viaducts, the monumental Viaduct
Arch Gate, and 12 elevated skybridges; four stacked canyon terraces plus outer rim quarters pack both
flanks wall-to-wall with overhanging slum/brick tenements, red neon signs, stairs, and lifts.
"""

import math

import numpy as np

from mmworld.city import Street, bridge, plaza, skybridge, stairs
from mmworld.lots import fill_row
from mmworld.scene import District
from mmworld.terrain import Terrain, fbm_2d, smoothstep
from mmworld.transit_sites import TransitPlan, lift

from .common import banners_along, flora_along, lamps_along, place_grove, quay, ring_grove, water

BOUNDS = (-900.0, -900.0, 900.0, 900.0)
URBAN = (-820.0, -820.0, 820.0, 820.0)
CORE = (-260.0, -260.0, 260.0, 260.0)
WALL = 108.0
RIVER_HALF = 6.5
RIVER_FLOOR, RIVER_Y = -2.4, -0.7
TERRACES = (30.0, 56.0, 86.0, 122.0, 168.0, 224.0)


def meander(z):
    z = np.asarray(z, dtype=np.float64)
    return 14.0 * np.sin(z / 92.0) + 5.0 * np.sin(z / 34.0 + 1.0)


def relief(X, Z):
    w = np.abs(X - meander(Z))
    gorge = WALL * smoothstep(16.0, 240.0, w + 5.5 * fbm_2d(X, Z, 55.0, 3, 61))
    ridge = 1.0 - np.abs(fbm_2d(X, Z, 170.0, 4, 63))
    rim = 112.0 * smoothstep(760.0, 1060.0, np.hypot(X, Z)) * (0.45 + 0.85 * ridge * ridge)
    rough = 1.0 * fbm_2d(X, Z, 18.0, 3, 67) + 2.5 * fbm_2d(X, Z, 54.0, 3, 69) * smoothstep(24.0, 90.0, w)
    return 0.6 + gorge + rim + rough


def _ground(x, z, y, slope):
    patch = fbm_2d(x, z, 19.0, 2, 3)
    return np.where(slope < 0.8, "rock_dark", np.where(slope < 0.92, np.where(patch > 0.0, "rock", "dirt"),
                    np.where(patch > 0.3, "ballast", "dirt")))


def _line(offset, z0, z1, step=22.0):
    zs = np.arange(z0, z1 + 0.1, step)
    return [(float(meander(z) + offset), float(z)) for z in zs]


def _place_monument(d, kind, x, z, yaw=0.0, y=None, pad_r=5.5, scale=(1.0, 1.0, 1.0)):
    y = round(float(d.terrain.height(x, z)), 2) if y is None else y
    if pad_r > 0:
        d.terrain.grade_polygon([(x - pad_r, z - pad_r), (x + pad_r, z - pad_r), (x + pad_r, z + pad_r), (x - pad_r, z + pad_r)],
                                y, margin=0.4, shoulder=4.5, under=0.22)
        d.keep_clear.append((x - pad_r - 1.5, z - pad_r - 1.5, x + pad_r + 1.5, z + pad_r + 1.5))
    d.prop(kind, x, z, yaw, y, scale=scale)
    return y


def build():
    terrain = Terrain(relief, bounds=BOUNDS, urban=URBAN, core=CORE, margin=200.0, coarse=4.0)
    d = District("dietiefe", "DIE TIEFE", "Schmutz, Armut und Geheimnisse", terrain, BOUNDS,
                 fog=(0.24, 0.27, 0.25), fog_density=0.0022)
    d.ground_rule = _ground
    d.sun_dir = [0.22, 0.88, 0.40]
    d.sun_color = [1.55, 1.32, 1.04]
    d.ambient = [0.14, 0.14, 0.12]
    d.ibl = 0.82
    d.time_of_day = 0.6
    d.probes = [{"pos": [0.0, 12.0, 0.0], "radius": 140.0, "tint": [0.88, 0.92, 0.82]}]
    plan = TransitPlan(d)
    h = d.terrain.natural_height

    river = _line(0.0, -1060.0, 1060.0, 8.0)
    d.terrain.grade_corridor(np.array(river), [RIVER_FLOOR] * len(river), RIVER_HALF, 0.0, None, under=0.0)
    for k in range(len(river) - 1):
        (x0, z0), (x1, z1) = river[k], river[k + 1]
        water(d, [(x0 - RIVER_HALF - 0.3, z0), (x1 - RIVER_HALF - 0.3, z1), (x1 + RIVER_HALF + 0.3, z1), (x0 + RIVER_HALF + 0.3, z0)], RIVER_Y)

    hafen_node, hafen_court = lift(d, plan, "hafenviertel", float(meander(142)) - 13.0, 142.0, math.pi,
                                   y=round(float(h(meander(142) - 13, 142)) + 0.3, 2))
    inn_x = float(meander(-142)) - TERRACES[2]
    inn_node, inn_court = lift(d, plan, "innenstadt", inn_x, -142.0, 0.0, y=round(float(h(inn_x, -142)), 2))
    aus_x = float(meander(-140)) + TERRACES[1]
    aus_node, aus_court = lift(d, plan, "aussenbezirk", aus_x, -140.0, 0.0, y=round(float(h(aus_x, -140)), 2))

    # Canal-bank boulevards spanning 1,520 m along the gorge floor
    west = Street(d, _line(-13.5, -760, 760), 7.5, name="Russbachufer", material="cobble_dark", max_grade=0.04)
    east = Street(d, _line(13.5, -760, 760), 7.5, name="Schattenufer", material="cobble_dark", max_grade=0.04)
    d.nav_edge(hafen_node, _node_near(d, west.nodes, hafen_court[::2]), 3.0)
    d.terrain.grade_corridor(np.array(river), [RIVER_FLOOR] * len(river), RIVER_HALF, 0.0, None, under=0.0)
    for st, sgn in ((west, -1), (east, 1)):
        for k in range(len(river) - 1):
            (x0, z0), (x1, z1) = river[k], river[k + 1]
            if not (-770 < z0 < 770):
                continue
            top = float(np.interp(z0, st.pts[:, 1], st.y)) - 0.15
            quay(d, (x0 + sgn * RIVER_HALF, z0), (x1 + sgn * RIVER_HALF, z1), top, RIVER_FLOOR - 0.5, (-sgn, 0))

    # 14 canal bridges along the full 1.5 km gorge
    for z in (-680.0, -560.0, -440.0, -320.0, -210.0, -104.0, -40.0, 22.0, 84.0, 180.0, 300.0, 430.0, 560.0, 680.0):
        m = float(meander(z))
        yw = float(np.interp(z, west.pts[:, 1], west.y))
        ye = float(np.interp(z, east.pts[:, 1], east.y))
        bridge(d, (m - 9.8, yw, z), (m + 9.8, ye, z), 4.4, "timber" if int(abs(z)) % 3 else "iron", lamps=True)
        d.keep_clear.append((m - 12, z - 3, m + 12, z + 3))

    markt_z0, markt_z1 = -14.0, 12.0
    mx = float(meander(-2))
    markt_y = round(float(np.interp(-2, west.pts[:, 1], west.y)) + 0.1, 2)
    markt = [(mx - 17.2, markt_z0), (mx - 17.2, markt_z1), (mx - 31, markt_z1), (mx - 31, markt_z0)]
    plaza(d, markt, markt_y, material="cobble_dark", rim="ashlar_dark")
    for k, (sx, sz) in enumerate(((mx - 21, -9), (mx - 26, -2), (mx - 21, 5))):
        d.prop("stall", sx, sz, math.pi / 2 + k * 0.2, markt_y)
        d.poi("stall", (sx, markt_y, sz), math.pi / 2)
    d.poi("market", (mx - 23, markt_y, 0), math.pi / 2)
    d.keep_clear.append((mx - 32, markt_z0 - 1, mx - 16, markt_z1 + 1))

    # Six stacked canyon terraces on BOTH flanks climbing 108 m up the gorge walls
    terr = {}
    t_names = ("Untere", "Mittlere", "Obere", "Kron-", "Felsen-", "Gipfel-")
    for sgn, side in ((-1, "w"), (1, "e")):
        for level, off in enumerate(TERRACES):
            zlim = 750 - level * 20
            pts = _line(sgn * off, -zlim, zlim, 26.0)
            terr[(side, level)] = Street(d, pts, 7.4 - level * 0.15, name=t_names[level] + (" Westterrasse" if sgn < 0 else " Ostterrasse"),
                                         material="cobble_dark", max_grade=0.09)
    d.nav_edge(inn_node, _node_near(d, terr[("w", 2)].nodes, inn_court[::2]), 3.0)
    d.nav_edge(aus_node, _node_near(d, terr[("e", 1)].nodes, aus_court[::2]), 3.0)

    # Outer rim plateau avenues filling out the full 1800x1800 m district
    rim_streets = []
    for off, zlim, tag in ((330.0, 680, "Kamm"), (460.0, 640, "Hochrand"), (600.0, 580, "Aussenrand"), (730.0, 480, "Grenzwall")):
        for sgn, sname in ((-1, "West"), (1, "Ost")):
            rim_streets.append(Street(d, _line(sgn * off, -zlim, zlim, 34.0), 8.0, name=f"{tag}_{sname}", material="cobble_dark", max_grade=0.08))

    # Stairs connecting canyon terraces along the gorge
    for side, sgn in (("w", -1), ("e", 1)):
        for lvl, zs in (
            (0, (-600.0, -420.0, -240.0, -90.0, 40.0, 200.0, 400.0, 600.0)),
            (1, (-520.0, -300.0, -130.0, 10.0, 160.0, 340.0, 520.0)),
            (2, (-440.0, -210.0, -40.0, 120.0, 290.0, 460.0)),
            (3, (-360.0, -140.0, 80.0, 320.0)),
            (4, (-280.0, 0.0, 280.0)),
            (5, (-220.0, 220.0)),
        ):
            for z in zs:
                lo = west if lvl == 0 and side == "w" else east if lvl == 0 else terr[(side, lvl - 1)]
                hi = terr[(side, lvl)]
                ylo = float(np.interp(z, lo.pts[:, 1], lo.y))
                yhi = float(np.interp(z + 20, hi.pts[:, 1], hi.y))
                xlo = float(meander(z)) + sgn * ((13.5 if lvl == 0 else TERRACES[lvl - 1]) + lo.width / 2 + 0.4)
                xhi = float(meander(z + 20)) + sgn * (TERRACES[lvl] - hi.width / 2 - 0.4)
                stairs(d, (xlo, ylo, z), (xhi, yhi, z + 20), 3.6, "ashlar_dark", rail=True)
                d.keep_clear.append((min(xlo, xhi) - 2.5, z - 2.5, max(xlo, xhi) + 2.5, z + 22.5))

    # Cross-roads linking the top canyon terrace to the outer rim plateaus
    cross_rim = []
    for sgn, side in ((-1, "w"), (1, "e")):
        for zc in (-460.0, -220.0, 0.0, 220.0, 460.0):
            m = float(meander(zc))
            cross_rim.append(Street(d, [(m + sgn * (TERRACES[-1] + 4.0), zc), (m + sgn * 330.0, zc), (m + sgn * 460.0, zc),
                                        (m + sgn * 600.0, zc), (m + sgn * 725.0, zc)], 8.0,
                                    name=f"Kammquerung_{side}_{int(zc)}", material="cobble_dark", max_grade=0.10))

    # 10 high-altitude gorge-spanning viaduct bridges across multiple elevations
    for z, lvl, kind in (
        (-560.0, 3, "iron"), (-380.0, 2, "iron"), (-210.0, 2, "iron"), (-20.0, 1, "timber"),
        (54.0, 2, "iron"), (210.0, 2, "iron"), (380.0, 3, "iron"), (560.0, 3, "iron"),
        (-130.0, 4, "iron"), (150.0, 4, "iron"),
    ):
        a, b = terr[("w", lvl)], terr[("e", lvl)]
        ya, yb = float(np.interp(z, a.pts[:, 1], a.y)), float(np.interp(z, b.pts[:, 1], b.y))
        m = float(meander(z))
        xa = m - TERRACES[lvl] + a.width / 2 + 0.2
        xb = m + TERRACES[lvl] - b.width / 2 - 0.2
        bridge(d, (xa, ya, z), (xb, yb, z), 5.0, kind, roof=(kind == "iron"), lamps=True)
        d.keep_clear.append((xa - 4, z - 5, xb + 4, z + 5))

    # 3 Monumental Viaduct Arch Gates straddling the mega-gorge
    for zg, sc in ((-62.0, 1.35), (-310.0, 1.25), (310.0, 1.25)):
        gx = float(meander(zg))
        d.prop("viaduct_arch_gate", gx, zg, 0.0, RIVER_FLOOR, scale=(sc, sc, sc))
        for sx in (-1, 1):
            d.keep_clear.append((gx + sx * 22.0 * sc - 6.0, zg - 8.0, gx + sx * 22.0 * sc + 6.0, zg + 8.0))
        d.light((gx, RIVER_FLOOR + 34.0 * sc, zg), 58.0, (1.0, 0.65, 0.35), 3.8)

    for mx_t, mz_t, kind in (
        (-144, 96, "canyon_lift_tower"), (144, -120, "canyon_lift_tower"),
        (-390, 220, "canyon_lift_tower"), (390, -240, "canyon_lift_tower"),
        (146, -96, "sewer_siphon_dome"), (-148, 150, "sewer_siphon_dome"),
        (380, 320, "sewer_siphon_dome"), (-380, -320, "sewer_siphon_dome"),
        (280, 112, "cogwheel_monument"), (-280, -140, "steam_hammer_gantry"),
        (520, -340, "blast_furnace_titan"), (-520, 340, "blast_furnace_titan"),
    ):
        _place_monument(d, kind, float(meander(mz_t)) + float(mx_t), float(mz_t), 0.2, pad_r=7.0)
    for z_py, sgn in ((12.0, 1), (-82.0, -1), (128.0, 1), (-170.0, -1), (260.0, 1), (-260.0, -1)):
        st_ref = east if sgn > 0 else west
        _place_monument(d, "hanging_lantern_pylon", float(meander(z_py)) + sgn * 20.0, z_py, 0.0,
                        y=float(np.interp(z_py, st_ref.pts[:, 1], st_ref.y)), pad_r=0.0)

    _curated_frontages(d, west, east, terr, rim_streets, cross_rim)

    # 20 elevated skybridges criss-crossing the mega-gorge and canyon terraces
    for z_sb, cov in ((-510.0, True), (-410.0, False), (-250.0, True), (-150.0, False), (-86.0, False), (-14.0, False),
                      (36.0, True), (122.0, True), (236.0, False), (350.0, True), (490.0, False)):
        m = float(meander(z_sb))
        y_sb = max(float(np.interp(z_sb, west.pts[:, 1], west.y)), float(np.interp(z_sb, east.pts[:, 1], east.y))) + 9.4
        skybridge(d, (m - 12.5, z_sb), (m + 12.5, z_sb), y_sb, style="slum", covered=cov)
    for side, sgn, z_sb in (("w", -1, -6.0), ("e", 1, 66.0), ("w", -1, 144.0), ("e", 1, -132.0), ("w", -1, -218.0),
                            ("e", 1, 290.0), ("w", -1, 390.0), ("e", 1, -390.0)):
        st0 = terr[(side, 0)]
        x_sb = float(meander(z_sb)) + sgn * TERRACES[0]
        y_sb = float(np.interp(z_sb, st0.pts[:, 1], st0.y)) + 9.4
        skybridge(d, (x_sb - 5.2, z_sb), (x_sb + 5.2, z_sb), y_sb, style="slum", covered=True)

    for st in (west, east, *terr.values(), *rim_streets, *cross_rim):
        lamps_along(d, st, 40.0)
    banners_along(d, west, 38.0)
    banners_along(d, east, 42.0)
    for k in range(36):
        z = -720 + k * 40
        d.prop("pipe_run", float(meander(z)) + (8.5 if k % 2 else -8.5), z, 0.0, RIVER_FLOOR, "deco")
    for st in (west, east, terr[("w", 0)], terr[("e", 0)]):
        flora_along(d, st, ("bush_moss", "fungus_cluster"), spacing=28.0, start=10.0)
    grove = ring_grove(0.0, 0.0, 240.0, 840.0, 360, phase=0.1)
    place_grove(d, grove, ("tree_soot", "tree_soot", "conifer"), shrubs=("bush_moss", "fungus_cluster"))

    for k, (ax, az, ay) in enumerate(((-90, -200, 142), (110, 180, 148), (-160, 420, 154), (160, -420, 150))):
        d.prop("airship", ax, az, k * 1.4, ay, "deco", scale=(1.15, 1.15, 1.15))

    d.spawn = (mx - 23.0, markt_y, 0.0)
    d.spawn_yaw = math.pi / 2
    d.wet.append(lambda x, z: np.abs(np.asarray(x) - meander(z)) < RIVER_HALF + 4.0)
    d.weld()
    plan.emit()
    return d


def _curated_frontages(d, west, east, terr, rim_streets, cross_rim):
    slum_a = [
        (3, 3, 7, "slum", "tavern", "turret"),
        (2, 3, 8, "brick", "home", None),
        (3, 3, 8, "slum", "workshop", "cupola"),
        (2, 3, 7, "slum", "shop", None),
        (3, 3, 9, "brick", "home", "turret"),
        (3, 3, 8, "slum", "tavern", "stack"),
    ]
    slum_b = [
        (3, 3, 7, "slum", "warehouse", None),
        (3, 3, 8, "brick", "home", "turret"),
        (2, 3, 7, "slum", "workshop", None),
        (3, 3, 9, "slum", "home", "cupola"),
        (3, 3, 8, "brick", "tavern", "stack"),
        (3, 3, 7, "slum", "shop", "turret"),
    ]
    fill_row(d, west, -1, 4.0, west.length - 4.0, slum_a, "ufer_w", gap=0.14, max_below=3, balconies=True, awning="fabric_red", sign="neon_red")
    fill_row(d, east, 1, 4.0, east.length - 4.0, slum_b, "ufer_e", gap=0.14, max_below=3, balconies=True, awning="fabric_green", sign="neon_red")
    for side_name in ("w", "e"):
        for lvl in range(len(TERRACES)):
            st = terr[(side_name, lvl)]
            for side in (1, -1):
                pat = slum_a if (lvl + (side > 0)) % 2 == 0 else slum_b
                fill_row(d, st, side, 4.0, st.length - 4.0, pat, f"t{side_name}{lvl}{'ab'[side < 0]}", gap=0.14, max_below=3,
                         balconies=True, awning="fabric_green" if lvl == 0 else None, sign="neon_red" if lvl <= 2 else None)
    for k, st in enumerate((*rim_streets, *cross_rim)):
        for side in (1, -1):
            pat = slum_b if (k + (side > 0)) % 2 == 0 else slum_a
            fill_row(d, st, side, 4.0, st.length - 4.0, pat, f"rim{k}{'ab'[side < 0]}", gap=0.18, max_below=2, balconies=True,
                     sign="neon_red" if k < 4 else None)


def _node_near(d, nodes, xz):
    return min(nodes, key=lambda n: math.hypot(d.nodes[n][0] - xz[0], d.nodes[n][2] - xz[1]))
