import math

import numpy as np

from mmworld.city import Street, plaza, skybridge
from mmworld.lots import fill_row
from mmworld.scene import District
from mmworld.terrain import Terrain, fbm_2d, smoothstep
from mmworld.transit_sites import TransitPlan, lift

from .common import (
    arch_over_street,
    banners_along,
    build_perimeter_wall,
    clipped_street,
    flora_along,
    furnish_plaza_life,
    furnish_street_ambient,
    lamps_along,
    monument,
    place_grove,
    quay,
    ring_grove,
    road_bridge,
    water,
)

BOUNDS = (-1800.0, -1800.0, 1800.0, 1800.0)
URBAN = (-1320.0, -1320.0, 1320.0, 1320.0)
CORE = (-320.0, -320.0, 320.0, 320.0)
RIVER_HALF = 11.0
RIVER_FLOOR, RIVER_Y = -2.4, -0.7


def meander(z):
    z = np.asarray(z, dtype=np.float64)
    return 75.0 * np.sin(z / 240.0) + 28.0 * np.sin(z / 105.0 + 1.0)


def gorge_half_w(z):
    z = np.asarray(z, dtype=np.float64)
    z_taper = np.clip(1.0 - (z / 1280.0) ** 2, 0.0, 1.0)
    return 340.0 + 490.0 * np.sqrt(z_taper) + 60.0 * np.sin(z / 190.0 + 0.6)


def relief(X, Z):
    w = np.abs(X - meander(Z))
    gw = gorge_half_w(Z)
    reach = w + 7.0 * fbm_2d(X, Z, 75.0, 3, 61)
    even_climb = np.clip((reach - 22.0) / 498.0, 0.0, 1.0)
    gorge = 108.0 * (0.85 * even_climb + 0.15 * smoothstep(22.0, 520.0, reach))
    ridge = 1.0 - np.abs(fbm_2d(X, Z, 220.0, 4, 63))
    cliffs = (195.0 * smoothstep(gw - 8.0, gw + 240.0, w) + 195.0 * smoothstep(1210.0, 1480.0, np.abs(Z))) * (0.55 + 0.75 * ridge * ridge)
    rough = 1.6 * fbm_2d(X, Z, 34.0, 3, 67)
    return 0.6 + gorge + cliffs + rough


def _ground(x, z, y, slope):
    patch = fbm_2d(x, z, 28.0, 2, 3)
    return np.where(slope < 0.8, "rock_dark", np.where(slope < 0.92, np.where(patch > 0.0, "rock", "dirt"),
                    np.where(patch > 0.3, "ballast", "dirt")))


def _inside(x, z):
    w = abs(x - float(meander(z)))
    return (w < float(gorge_half_w(z)) - 24.0) and (abs(z) < 1190.0)


def _quarter_style(x, z, style, crown, k):
    dx = x - float(meander(z))
    if abs(dx) < 115.0:
        return ("slum", "slum", "brick")[k % 3], None
    if abs(dx) < 320.0:
        return ("slum", "brick", "slum")[k % 3], ("turret" if k % 5 == 0 else None)
    if dx < 0:
        return ("brick", "slum", "brick")[k % 3], ("cupola" if k % 4 == 0 else None)
    return ("soot", "slum", "brick")[k % 3], ("stack" if k % 3 == 0 else None)


def _node_near(d, nodes, xz):
    return min(nodes, key=lambda n: math.hypot(d.nodes[n][0] - xz[0], d.nodes[n][2] - xz[1]))


def build():
    terrain = Terrain(relief, bounds=BOUNDS, urban=URBAN, core=CORE, margin=240.0, coarse=8.0)
    d = District("dietiefe", "DIE TIEFE", "Schmutz, Armut und Geheimnisse", terrain, BOUNDS,
                 fog=(0.24, 0.27, 0.25), fog_density=0.0014)
    d.ground_rule = _ground
    d.sun_dir = [0.22, 0.88, 0.40]
    d.sun_color = [1.55, 1.32, 1.04]
    d.ambient = [0.14, 0.14, 0.12]
    d.ibl = 0.82
    d.time_of_day = 0.6
    d.probes = [{"pos": [0.0, 12.0, 0.0], "radius": 220.0, "tint": [0.88, 0.92, 0.82]}]
    plan = TransitPlan(d)
    h = d.terrain.natural_height

    river_pts = [(float(meander(z)), float(z)) for z in np.arange(-1460.0, 1461.0, 16.0)]
    d.terrain.grade_corridor(np.array(river_pts), [RIVER_FLOOR] * len(river_pts), RIVER_HALF, 0.0, None, under=0.0)
    for (x0, z0), (x1, z1) in zip(river_pts, river_pts[1:]):
        water(d, [(x0 - RIVER_HALF - 0.3, z0), (x1 - RIVER_HALF - 0.3, z1), (x1 + RIVER_HALF + 0.3, z1), (x0 + RIVER_HALF + 0.3, z0)], RIVER_Y)
    d.wet.append(lambda x, z: np.abs(np.asarray(x) - meander(np.asarray(z))) < RIVER_HALF + 4.0)

    hafen_node, hafen_court = lift(d, plan, "hafenviertel", float(meander(240)) - 22.0, 240.0, math.pi,
                                   y=round(float(h(meander(240) - 22, 240)) + 0.3, 2))
    inn_x = float(meander(-240)) - 175.0
    inn_node, inn_court = lift(d, plan, "innenstadt", inn_x, -240.0, 0.0, y=round(float(h(inn_x, -240)), 2))
    aus_x = float(meander(-230)) + 135.0
    aus_node, aus_court = lift(d, plan, "aussenbezirk", aus_x, -230.0, 0.0, y=round(float(h(aus_x, -230)), 2))

    zs_w = np.linspace(-1210.0, 1210.0, 46)
    w_west = [(float(meander(z)) - float(gorge_half_w(z)), float(z)) for z in zs_w]
    w_east = [(float(meander(z)) + float(gorge_half_w(z)), float(z)) for z in zs_w]
    build_perimeter_wall(d, w_west, height=22.0, thick=6.5, material="ashlar_dark", tower_spacing=260.0, beacon_color=(1.0, 0.42, 0.18))
    build_perimeter_wall(d, w_east, height=22.0, thick=6.5, material="ashlar_dark", tower_spacing=260.0, beacon_color=(1.0, 0.42, 0.18))
    build_perimeter_wall(d, [w_west[0], w_east[0]], height=26.0, thick=7.5, material="ashlar", tower_spacing=220.0,
                         gates=[(float(meander(-1210.0)), -1210.0, 0.0)], beacon_color=(1.0, 0.42, 0.18))
    build_perimeter_wall(d, [w_west[-1], w_east[-1]], height=26.0, thick=7.5, material="ashlar", tower_spacing=220.0,
                         gates=[(float(meander(1210.0)), 1210.0, math.pi)], beacon_color=(1.0, 0.42, 0.18))

    zs = np.linspace(-1170.0, 1170.0, 44)
    west = Street(d, [(float(meander(z)) - RIVER_HALF - 9.0, float(z)) for z in zs], 8.0, name="Russbachufer", material="cobble_dark", max_grade=0.05)
    east = Street(d, [(float(meander(z)) + RIVER_HALF + 9.0, float(z)) for z in zs], 8.0, name="Schattenufer", material="cobble_dark", max_grade=0.05)
    d.nav_edge(hafen_node, _node_near(d, west.nodes, hafen_court[::2]), 3.0)
    for st, sgn in ((west, -1), (east, 1)):
        for (x0, z0), (x1, z1) in zip(river_pts, river_pts[1:]):
            if -1180.0 < z0 < 1180.0:
                top = float(np.interp(z0, st.pts[:, 1], st.y)) - 0.15
                quay(d, (x0 + sgn * RIVER_HALF, z0), (x1 + sgn * RIVER_HALF, z1), top, RIVER_FLOOR - 0.5, (-sgn, 0))

    for zb in range(-1040, 1060, 160):
        m = float(meander(zb))
        yw = float(np.interp(zb, west.pts[:, 1], west.y))
        ye = float(np.interp(zb, east.pts[:, 1], east.y))
        road_bridge(d, (m - RIVER_HALF - 4.0, yw, float(zb)), (m + RIVER_HALF + 4.0, ye, float(zb)), 5.2, "timber" if abs(zb) % 320 else "iron", lamps=True)

    mx = float(meander(0))
    markt_y = round(float(np.interp(0, west.pts[:, 1], west.y)) + 0.1, 2)
    markt = [(mx - 42, -20), (mx - 24, -20), (mx - 24, 20), (mx - 42, 20)]
    plaza(d, markt, markt_y, material="cobble_dark", rim="ashlar_dark")
    for k, (sx, sz) in enumerate(((mx - 30, -10), (mx - 36, 0), (mx - 30, 10))):
        d.prop("stall", sx, sz, math.pi / 2 + k * 0.2, markt_y)
        d.poi("stall", (sx, markt_y, sz), math.pi / 2)
    d.poi("market", (mx - 32, markt_y, 0), math.pi / 2)

    gate_x = float(meander(-60.0))
    gate_y = round(float(np.interp(-60.0, west.pts[:, 1], west.y)), 2)
    current = math.atan2(float(meander(-50.0)) - float(meander(-70.0)), 20.0)
    d.prop("viaduct_arch_gate", gate_x, -60.0, current, gate_y, scale=(1.25, 1.25, 1.25))
    d.keep_clear.append((gate_x - 32.0, -82.0, gate_x + 32.0, -38.0))

    web_streets = []
    for sgn in (-1, 1):
        for ti, off in enumerate(range(75, 850, 54)):
            pts = [
                (float(meander(z)) + sgn * (off + (20.0 * math.sin(z / 195.0 + ti * 1.1 * sgn) if off > 150 else 0.0)), float(z))
                for z in np.linspace(-1170.0, 1170.0, 38)
            ]
            web_streets += clipped_street(d, pts, 7.6 if ti % 3 == 0 else 6.4, f"Terrasse_{sgn}_{ti}", _inside, material="cobble_dark", max_grade=0.10)

    for ci, zb in enumerate(range(-1060, 1070, 76)):
        for sgn in (-1, 1):
            pts = []
            for k in range(10):
                t = k / 9.0
                z = zb + sgn * 38.0 * math.sin(t * math.pi + ci) + t * 38.0 * (1 if ci % 2 == 0 else -1)
                x = float(meander(z)) + sgn * (28.0 + t * 840.0)
                pts.append((x, z))
            web_streets += clipped_street(d, pts, 6.4, f"Stiege_{sgn}_{ci}", _inside, material="cobble_dark", max_grade=0.12)

    if web_streets:
        d.nav_edge(inn_node, _node_near(d, web_streets[0].nodes, inn_court[::2]), 3.0)
        d.nav_edge(aus_node, _node_near(d, web_streets[-1].nodes, aus_court[::2]), 3.0)

    for lx, lz, kind in (
        (-280, -340, "canyon_lift_tower"), (280, 340, "canyon_lift_tower"), (-480, 180, "sewer_siphon_dome"),
        (480, -180, "sewer_siphon_dome"), (-160, 480, "hanging_lantern_pylon"), (160, -480, "hanging_lantern_pylon"),
        (-520, -560, "hanging_lantern_pylon"), (520, 560, "hanging_lantern_pylon"),
        (-130, 90, "lantern_tenement"), (150, -120, "lantern_tenement"), (-230, -620, "lantern_tenement"), (240, 640, "lantern_tenement"),
        (-190, 330, "scrap_temple"), (330, -520, "scrap_temple"), (-120, -110, "noodle_stall"), (120, 60, "noodle_stall"),
        (100, 200, "noodle_stall"), (-230, 40, "noodle_stall"),
    ):
        monument(d, kind, float(meander(lz)) + lx, float(lz))
    terraces = [st for st in web_streets if st.name.startswith("Terrasse")]
    for lx, lz in ((-75, 40), (75, -20), (-130, -300), (130, 300), (-185, 560), (185, -640)):
        arch_over_street(d, "neon_gateway", terraces, float(meander(lz)) + lx, float(lz))

    deep_pat = [
        (4, 4, 7, "slum", "home", None),
        (3, 4, 8, "brick", "tavern", "turret"),
        (4, 4, 6, "slum", "workshop", None),
        (5, 4, 8, "soot", "warehouse", "stack"),
        (3, 4, 7, "slum", "shop", None),
        (4, 3, 6, "brick", "home", None),
    ]
    all_streets = [west, east] + web_streets
    dt_awnings = ("fabric_red", "fabric_green", "fabric_blue")
    for idx, st in enumerate(all_streets):
        for side in (1, -1):
            if (st is west and side < 0) or (st is east and side > 0):
                continue
            pat = deep_pat if side > 0 else deep_pat[::-1]
            fill_row(d, st, side, 4.0, st.length - 4.0, pat, f"dt_{idx}_{'ab'[side < 0]}",
                     default_roof="flat" if idx % 3 == 0 else "gable",
                     awning=dt_awnings[idx % 3] if idx % 2 == 0 else None,
                     sign=dt_awnings[(idx + 1) % 3],
                     balconies=(idx % 3 == 0),
                     style_fn=_quarter_style, courtyards=True)

    for st in [west, east] + web_streets[:14]:
        if st.length < 40.0:
            continue
        pm = st.point(st.length * 0.45)
        nx, nz = -pm[3][1], pm[3][0]
        half = st.width * 0.5 + 1.8
        skybridge(d, (pm[0] - nx * half, pm[2] - nz * half), (pm[0] + nx * half, pm[2] + nz * half), pm[1] + 9.2, style="slum", covered=True)

    for idx, st in enumerate(all_streets):
        lamps_along(d, st, 28.0 if idx < 18 else 46.0)
    for st in all_streets[:18]:
        banners_along(d, st, 36.0)
        flora_along(d, st, ("bush_moss", "planter_iron"), spacing=28.0, start=10.0, both=False)
    furnish_plaza_life(d, markt, markt_y, theme="deep")

    furnish_street_ambient(d, all_streets, theme="deep", arch_every=80.0, accent_every=38.0)

    grove = ring_grove(0.0, 0.0, 120.0, 1180.0, 460, phase=0.8)
    place_grove(d, grove, ("tree_soot", "mushroom_giant", "tree_soot"), shrubs=("bush_moss", "fungus_cluster"))

    d.spawn = (float(meander(0)) - 22.0, markt_y, 0.0)
    d.spawn_yaw = 0.0
    d.weld()
    plan.emit()
    return d
