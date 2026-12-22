import math

import numpy as np

from mmworld.city import Street, bridge, plaza, skybridge
from mmworld.lots import fill_row
from mmworld.scene import District
from mmworld.terrain import Terrain, fbm_2d, smoothstep
from mmworld.transit_sites import TransitPlan, lift

from .common import (
    banners_along,
    build_perimeter_wall,
    cavern_ceiling,
    clipped_street,
    flora_along,
    furnish_park,
    furnish_plaza_life,
    furnish_street_ambient,
    lamps_along,
    organic_ring,
    organic_spoke,
    place_grove,
    plaza_planters,
    poly_circle,
    ring_grove,
)

BOUNDS = (-1800.0, -1800.0, 1800.0, 1800.0)
URBAN = (-1320.0, -1320.0, 1320.0, 1320.0)
CORE = (-320.0, -320.0, 320.0, 320.0)
ISLAND_Y = 4.2


def chasm_r(a):
    return 125.0 + 24.0 * np.sin(3.0 * a + 0.4) + 14.0 * np.cos(5.0 * a - 0.7)


def cavern_r(a):
    return 1100.0 + 120.0 * np.sin(2.0 * a - 0.8) + 84.0 * np.cos(3.0 * a + 0.5) + 38.0 * np.sin(5.0 * a)


def relief(X, Z):
    r = np.hypot(X, Z)
    a = np.arctan2(X, Z)
    cr = chasm_r(a)
    island = 2.6 * (1.0 - smoothstep(cr - 46.0, cr - 34.0, r))
    chasm = -62.0 * smoothstep(cr - 40.0, cr - 26.0, r) * (1.0 - smoothstep(cr + 14.0, cr + 30.0, r))
    terr = 16.0 * smoothstep(290, 370, r) + 18.0 * smoothstep(580, 680, r) + 22.0 * smoothstep(880, 980, r)
    wall = 195.0 * smoothstep(cavern_r(a) - 10.0, cavern_r(a) + 340.0, r) * (0.82 + 0.34 * fbm_2d(X, Z, 150.0, 3, 91))
    rough = 1.6 * fbm_2d(X, Z, 64.0, 3, 95)
    return 2.0 + island + chasm + terr + wall + rough


def ceiling(X, Z):
    r = np.hypot(X, Z)
    floor = relief(X, Z)
    dome = 240.0 + 22.0 * fbm_2d(X, Z, 180.0, 3, 97) + 52.0 * (1.0 - smoothstep(0.0, 420.0, r))
    slope_down = dome * (1.0 - 0.56 * smoothstep(1050.0, 1720.0, r))
    return np.maximum(floor + 16.0, slope_down)


def _ground(x, z, y, slope):
    patch = fbm_2d(x, z, 28.0, 2, 5)
    rock = np.where(slope < 0.8, "rock_dark", np.where(patch > 0.15, "ballast", "rock_dark"))
    return np.where(y < -34.0, "reactor", np.where(y < -10.0, "rock_dark", rock))


def _inside(x, z):
    r = math.hypot(x, z)
    a = math.atan2(x, z)
    return (float(chasm_r(a)) + 36.0 < r < float(cavern_r(a)) - 26.0)


def _quarter_style(x, z, style, crown, k):
    ang = math.degrees(math.atan2(x, z))
    if -140.0 <= ang < -35.0:
        return ("soot", "brick", "soot")[k % 3], ("stack" if k % 3 == 0 else None)
    if -35.0 <= ang < 45.0:
        return ("slum", "brick", "slum")[k % 3], ("turret" if k % 4 == 0 else None)
    if 45.0 <= ang < 135.0:
        return ("atoxic", "atoxic", "science")[k % 3], ("spire", "dome", None)[k % 3]
    return ("science", "atoxic", "science")[k % 3], ("dome", "cupola", None)[k % 3]


def _place_monument(d, kind, x, z, yaw=0.0, y=None, pad_r=7.0, scale=(1.0, 1.0, 1.0)):
    y = round(float(d.terrain.height(x, z)), 2) if y is None else y
    if pad_r > 0:
        d.terrain.grade_polygon([(x - pad_r, z - pad_r), (x + pad_r, z - pad_r), (x + pad_r, z + pad_r), (x - pad_r, z + pad_r)],
                                y, margin=0.4, shoulder=4.5, under=0.22)
        d.keep_clear.append((x - pad_r - 1.5, z - pad_r - 1.5, x + pad_r + 1.5, z + pad_r + 1.5))
    d.prop(kind, x, z, yaw, y, scale=scale)
    return y


def _polar(r, a):
    return r * math.sin(a), r * math.cos(a)


def build():
    terrain = Terrain(relief, bounds=BOUNDS, urban=URBAN, core=CORE, margin=240.0, coarse=8.0)
    d = District("atoxic", "ATOXIC", "Das dunkle Herz unter der Stadt", terrain, BOUNDS,
                 sky="maps/sky_atoxic.png", underground=True, fog=(0.04, 0.13, 0.15), fog_density=0.0014)
    d.ground_rule = _ground
    d.sun_dir = [-0.25, -0.45, 0.55]
    d.sun_color = [0.22, 0.44, 0.48]
    d.ambient = [0.05, 0.13, 0.14]
    d.ibl = 0.82
    d.time_of_day = 0.08
    d.probes = [
        {"pos": [0.0, 18.0, 0.0], "radius": 240.0, "tint": [0.34, 0.96, 0.88]},
        {"pos": [-460.0, 28.0, 0.0], "radius": 420.0, "tint": [1.0, 0.44, 0.16]},
        {"pos": [0.0, 28.0, -460.0], "radius": 420.0, "tint": [0.34, 0.68, 1.0]},
        {"pos": [0.0, 28.0, 460.0], "radius": 420.0, "tint": [1.0, 0.58, 0.26]},
    ]
    plan = TransitPlan(d)
    h = d.terrain.natural_height

    lift_x, lift_z = 0.0, -210.0
    lift_node, lift_court = lift(d, plan, "industriebezirk", lift_x, lift_z, 0.0, y=round(h(lift_x, lift_z), 2))

    d.wet.append(lambda x, z: (np.hypot(np.asarray(x), np.asarray(z)) > chasm_r(np.arctan2(np.asarray(x), np.asarray(z))) - 36.0)
                 & (np.hypot(np.asarray(x), np.asarray(z)) < chasm_r(np.arctan2(np.asarray(x), np.asarray(z))) + 28.0))

    wall_pts = [(float(cavern_r(2.0 * math.pi * k / 84)) * math.sin(2.0 * math.pi * k / 84),
                 float(cavern_r(2.0 * math.pi * k / 84)) * math.cos(2.0 * math.pi * k / 84)) for k in range(85)]
    build_perimeter_wall(d, wall_pts, height=28.0, thick=8.0, material="ashlar_dark", tower_spacing=260.0,
                         beacon_color=(0.30, 0.96, 0.88))

    island = poly_circle(0.0, 0.0, 68.0, 68.0, 16, 0.05)
    plaza(d, island, ISLAND_Y, material="iron", rim="ashlar_dark")
    d.prop("reactor_cathedral", 0.0, 0.0, 0.0, ISLAND_Y, scale=(1.42, 1.45, 1.42))
    d.keep_clear.append((-24.0, -24.0, 24.0, 24.0))
    for k in range(6):
        lx, lz = _polar(28.0, k * math.pi / 3.0)
        d.light((lx, ISLAND_Y + 8.0, lz), 42.0, (0.32, 0.98, 0.86), 2.8)
        d.prop("aether_brazier", lx, lz, k * math.pi / 3.0, ISLAND_Y, "solid")

    for ang_deg in (12, 74, 138, 195, 252, 315):
        a = math.radians(ang_deg)
        cr = float(chasm_r(a))
        p0 = _polar(cr - 48.0, a)
        p1 = _polar(cr + 42.0, a)
        y1 = round(float(h(p1[0], p1[1])) + 0.2, 2)
        bridge(d, (p0[0], ISLAND_Y, p0[1]), (p1[0], y1, p1[1]), 8.5, "iron", roof=(ang_deg % 2 == 0), lamps=True)

    furnish_park(d, -135.0, -560.0, 120.0, 90.0, ("mushroom_giant",), ("planter_atoxic", "fungus_cluster"))
    furnish_park(d, 560.0, -340.0, 110.0, 82.0, ("mushroom_giant",), ("planter_atoxic", "fungus_cluster"))

    web_streets = []
    for ri, r in enumerate(range(180, 1110, 52)):
        pts = organic_ring(0.0, 0.0, float(r), n=56, wob1=0.074, wob2=0.042, ph1=0.35 + ri * 0.40, ph2=1.5 + ri * 0.26)
        web_streets += clipped_street(d, pts, 8.8 if ri % 3 == 0 else 7.2, f"Sims_{ri}", _inside, material="cobble_dark", max_grade=0.09)

    for k in range(16):
        ang = 0.35 + 2.0 * math.pi * k / 16.0
        pts = organic_spoke(0.0, 0.0, 180.0, 1180.0, ang, bend=0.09 * (1 if k % 2 == 0 else -1), n=16, ph=k * 0.6)
        web_streets += clipped_street(d, pts, 8.4, f"Stollen1_{k}", _inside, material="cobble_dark", max_grade=0.09)

    for k in range(16):
        ang = 0.35 + 2.0 * math.pi * (k + 0.5) / 16.0
        pts = organic_spoke(0.0, 0.0, 340.0, 1180.0, ang, bend=0.075 * (-1 if k % 2 == 0 else 1), n=14, ph=k * 0.8)
        web_streets += clipped_street(d, pts, 7.2, f"Stollen2_{k}", _inside, material="cobble_dark", max_grade=0.09)

    for k in range(32):
        ang = 0.35 + 2.0 * math.pi * (k + 0.5) / 32.0
        pts = organic_spoke(0.0, 0.0, 580.0, 1180.0, ang, bend=0.055 * (1 if k % 2 == 0 else -1), n=10, ph=k * 0.5)
        web_streets += clipped_street(d, pts, 6.6, f"Stollen3_{k}", _inside, material="cobble_dark", max_grade=0.09)

    if web_streets:
        nearest = min(web_streets[0].nodes, key=lambda n: math.hypot(d.nodes[n][0] - lift_court[0], d.nodes[n][2] - lift_court[2]))
        d.nav_edge(lift_node, nearest, 4.0)

    for mx, mz, kind in (
        (360, 120, "aether_condenser_tower"), (620, 240, "aether_condenser_tower"),
        (-420, 80, "cavern_drill_rig"), (-680, -140, "cavern_drill_rig"),
        (120, -420, "spore_cultivation_vat"), (-240, -520, "spore_cultivation_vat"),
        (80, 460, "subterranean_relay_arch"), (-260, 560, "subterranean_relay_arch"),
    ):
        _place_monument(d, kind, float(mx), float(mz), 0.3, pad_r=7.0)

    atoxic_pat = [
        (5, 4, 8, "atoxic", "factory", "spire"),
        (4, 4, 7, "science", "office", "dome"),
        (4, 4, 8, "soot", "workshop", "stack"),
        (3, 4, 7, "slum", "home", None),
        (4, 4, 7, "brick", "tavern", "turret"),
        (5, 4, 8, "atoxic", "warehouse", "cupola"),
    ]
    atx_signs = ("fabric_blue", "fabric_red", "fabric_green")
    for idx, st in enumerate(web_streets):
        for side in (1, -1):
            pat = atoxic_pat if side > 0 else atoxic_pat[::-1]
            fill_row(d, st, side, 4.0, st.length - 4.0, pat, f"atx_{idx}_{'ab'[side < 0]}",
                     default_roof="flat" if idx % 2 == 0 else "gable",
                     awning=atx_signs[idx % 3] if idx % 2 == 0 else None,
                     sign=atx_signs[(idx + 1) % 3],
                     balconies=(idx % 3 == 0),
                     style_fn=_quarter_style, courtyards=True)

    for st in web_streets[:14]:
        if st.length < 40.0:
            continue
        pm = st.point(st.length * 0.45)
        nx, nz = -pm[3][1], pm[3][0]
        half = st.width * 0.5 + 1.8
        skybridge(d, (pm[0] - nx * half, pm[2] - nz * half), (pm[0] + nx * half, pm[2] + nz * half), pm[1] + 9.4, style="atoxic", covered=True)

    for idx, st in enumerate(web_streets):
        lamps_along(d, st, 28.0 if idx < 18 else 46.0)
    for st in web_streets[:20]:
        banners_along(d, st, 36.0)
        flora_along(d, st, ("planter_atoxic", "fungus_cluster"), spacing=26.0, start=10.0, both=False)
    plaza_planters(d, island, ISLAND_Y, ("planter_atoxic", "mushroom_giant"), inset=2.5)
    furnish_plaza_life(d, island, ISLAND_Y, theme="atoxic")

    furnish_street_ambient(d, web_streets, theme="atoxic", arch_every=80.0, accent_every=38.0)

    grove = ring_grove(0.0, 0.0, 210.0, 1180.0, 520, phase=0.3)
    place_grove(d, grove, ("mushroom_giant",), shrubs=("planter_atoxic", "fungus_cluster"))

    cavern_ceiling(d, ceiling, material="rock_dark", bounds=(-1450.0, -1450.0, 1450.0, 1450.0), cell=24.0, tile_cells=48)

    d.spawn = (0.0, ISLAND_Y, 44.0)
    d.spawn_yaw = 0.0
    d.weld()
    plan.emit()
    return d
