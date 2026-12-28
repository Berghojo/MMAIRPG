import math

import numpy as np

from mmworld.city import Street, bridge, edge_point, plaza, skybridge
from mmworld.lots import fill_row
from mmworld.scene import District
from mmworld.terrain import Terrain, fbm_2d, smoothstep
from mmworld.transit_sites import TransitPlan, station

from .common import (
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
    organic_ring,
    organic_spoke,
    place_grove,
    plaza_planters,
    poly_circle,
    ring_grove,
    showpiece_square,
)

BOUNDS = (-1800.0, -1800.0, 1800.0, 1800.0)
URBAN = (-1320.0, -1320.0, 1320.0, 1320.0)
CORE = (-320.0, -320.0, 320.0, 320.0)
HILLS = (
    (-80.0, -68.0, 40.0, 185.0),
    (132.0, 86.0, 32.0, 155.0),
    (-370.0, 340.0, 32.0, 200.0),
    (520.0, -440.0, 38.0, 225.0),
    (-520.0, -450.0, 34.0, 210.0),
)


def wall_r(a):
    return 1100.0 + 120.0 * np.sin(3.0 * a - 0.4) + 62.0 * np.cos(2.0 * a + 1.1)


def relief(X, Z):
    y = 5.0
    for cx, cz, hh, r in HILLS:
        y = y + hh * np.exp(-(((X - cx) ** 2 + (Z - cz) ** 2) / r ** 2) ** 1.1)
    rough = 2.6 * fbm_2d(X, Z, 155.0, 4, 71) + 0.65 * fbm_2d(X, Z, 36.0, 3, 73)
    ridge = 1.0 - np.abs(fbm_2d(X, Z, 250.0, 4, 75))
    a = np.arctan2(X, Z)
    mountains = 195.0 * smoothstep(wall_r(a) + 65.0, wall_r(a) + 450.0, np.hypot(X, Z)) * (0.5 + 0.8 * ridge * ridge)
    return y + rough + mountains


def _ground(x, z, y, slope):
    patch = fbm_2d(x, z, 36.0, 2, 11)
    return np.where(slope < 0.72, "rock", np.where(slope < 0.9, "dirt", np.where(patch > 0.45, "dirt", "grass")))


def _inside(x, z):
    a = math.atan2(x, z)
    return math.hypot(x, z) < float(wall_r(a)) - 26.0


def _quarter_style(x, z, style, crown, k):
    if math.hypot(x - 15.0, z - 10.0) < 320.0:
        return ("science", "civic", "science")[k % 3], ("dome", "spire", "cupola")[k % 3]
    if x > 150.0 and z < 230.0:
        return ("civic", "science", "baroque")[k % 3], ("dome", "cupola", None)[k % 3]
    if x < -80.0 and z > 120.0:
        return ("brick", "science", "baroque")[k % 3], ("turret", None, "cupola")[k % 3]
    return ("science", "civic", "brick")[k % 3], ("spire", "dome", None)[k % 3]


def build():
    terrain = Terrain(relief, bounds=BOUNDS, urban=URBAN, core=CORE, margin=240.0, coarse=8.0)
    d = District("wissenschaftsbezirk", "WISSENSCHAFTSBEZIRK", "Forschung, Erfindung und Erkenntnis", terrain, BOUNDS,
                 fog=(0.60, 0.65, 0.70), fog_density=0.0009)
    d.ground_rule = _ground
    d.sun_dir = [0.42, 0.66, 0.62]
    d.sun_color = [2.75, 2.38, 1.90]
    d.ambient = [0.17, 0.17, 0.19]
    plan = TransitPlan(d)
    h = d.terrain.natural_height

    _, west_court = station(d, plan, "innenstadt", -270.0, 75.0, math.pi / 2, building_style="science")
    _, south_court = station(d, plan, "hafenviertel", 26.0, 275.0, math.pi, building_style="science")

    wall_pts = [(float(wall_r(2.0 * math.pi * k / 84)) * math.sin(2.0 * math.pi * k / 84),
                 float(wall_r(2.0 * math.pi * k / 84)) * math.cos(2.0 * math.pi * k / 84)) for k in range(85)]
    gates = [
        (float(wall_r(a)) * math.sin(a), float(wall_r(a)) * math.cos(a), a + math.pi * 0.5)
        for a in (0.15, math.pi * 0.5, math.pi * 1.5)
    ]
    build_perimeter_wall(d, wall_pts, height=23.0, thick=6.8, material="ashlar", tower_spacing=245.0, gates=gates,
                         beacon_color=(0.45, 0.92, 1.0))

    tops = []
    hill_plazas = []
    for hx, hz, _, _ in HILLS:
        ty = round(float(h(hx, hz)) + 0.3, 2)
        poly = poly_circle(hx, hz, 28.0, 26.0, 12, 0.04)
        plaza(d, poly, ty, rim="ashlar")
        tops.append(ty)
        hill_plazas.append((poly, ty))

    ax, az = HILLS[0][0], HILLS[0][1]
    bx, bz = HILLS[1][0], HILLS[1][1]
    cx, cz = HILLS[2][0], HILLS[2][1]
    dx_h, dz_h = HILLS[3][0], HILLS[3][1]
    ex_h, ez_h = HILLS[4][0], HILLS[4][1]

    d.prop("orrery", ax, az, 0.0, tops[0], scale=(1.25, 1.25, 1.25))
    d.light((ax, tops[0] + 12.0, az), 48.0, (0.4, 0.95, 1.0), 3.6)
    d.poi("market", (ax + 8, tops[0], az + 10), 0.0)

    d.prop("aether_observatory", bx, bz, -0.55, tops[1], scale=(1.38, 1.40, 1.38))
    d.keep_clear.append((bx - 18.0, bz - 18.0, bx + 18.0, bz + 18.0))
    d.light((bx, tops[1] + 54.0, bz), 76.0, (0.4, 0.95, 1.0), 4.2)

    d.prop("celestial_armillary", cx, cz, 0.3, tops[2], scale=(1.25, 1.25, 1.25))
    d.keep_clear.append((cx - 12.0, cz - 12.0, cx + 12.0, cz + 12.0))
    d.light((cx, tops[2] + 18.0, cz), 48.0, (0.4, 0.92, 1.0), 3.6)

    d.prop("aether_observatory", dx_h, dz_h, 0.4, tops[3], scale=(1.18, 1.20, 1.18))
    d.keep_clear.append((dx_h - 16.0, dz_h - 16.0, dx_h + 16.0, dz_h + 16.0))
    d.light((dx_h, tops[3] + 46.0, dz_h), 64.0, (0.4, 0.95, 1.0), 4.0)

    d.prop("orrery", ex_h, ez_h, 0.2, tops[4], scale=(1.25, 1.25, 1.25))
    d.keep_clear.append((ex_h - 12.0, ez_h - 12.0, ex_h + 12.0, ez_h + 12.0))

    dx, dz = bx - ax, bz - az
    L = math.hypot(dx, dz)
    ux, uz = dx / L, dz / L
    p0 = (ax + ux * 26.0, tops[0], az + uz * 26.0)
    p1 = (bx - ux * 26.0, tops[1], bz - uz * 26.0)
    bridge(d, p0, p1, 5.5, "iron", roof=True, lamps=True)
    for k in range(int(L // 10) + 1):
        qx, qz = p0[0] + ux * k * 10, p0[2] + uz * k * 10
        d.keep_clear.append((qx - 7.0, qz - 7.0, qx + 7.0, qz + 7.0))

    allee = Street(d, [west_court[::2], (-180, 72), (-90, 62), (-15, 32), (40, -18), (165, -45), (360, -52)], 11.0,
                   name="Forschungsallee", ends=(west_court[1], None), max_grade=0.08)
    hafen = Street(d, [(20, 12), (24, 130), south_court[::2]], 9.5, name="Hafenstrasse", ends=(None, south_court[1]), max_grade=0.09)
    d.nav_edge(allee.nodes[0], d.nav_node(west_court, "plaza"), 4.0)
    d.nav_edge(hafen.nodes[-1], d.nav_node(south_court, "plaza"), 4.0)

    spiral = [(ax + (84.0 - 54.0 * k / 28.0) * math.sin(0.2 + k * 0.2), az + (84.0 - 54.0 * k / 28.0) * math.cos(0.2 + k * 0.2)) for k in range(29)]
    s0 = edge_point(allee, (-65, 55), spiral[0])
    spiral_st = Street(d, [(s0[0], s0[2])] + spiral, 8.2, name="Spiralweg", max_grade=0.11, ends=(s0[1], tops[0]))


    squares = [
        showpiece_square(d, "aether_wheel_hall", 320.0, -140.0, 0.6, material="flagstone", rim="ashlar"),
        showpiece_square(d, "grand_library", -400.0, -80.0, math.pi / 2, material="flagstone", rim="ashlar"),
        showpiece_square(d, "aether_clock_spire", 330.0, 330.0, -2.36, material="flagstone", rim="ashlar"),
    ]

    web_streets = []
    for ri, r in enumerate(range(180, 1110, 56)):
        pts = organic_ring(0.0, 0.0, float(r), n=56, wob1=0.074, wob2=0.042, ph1=0.45 + ri * 0.40, ph2=1.6 + ri * 0.26)
        web_streets += clipped_street(d, pts, 9.0 if ri % 3 == 0 else 7.4, f"Campusring_{ri}", _inside, max_grade=0.09)

    for k in range(16):
        ang = 0.45 + 2.0 * math.pi * k / 16.0
        pts = organic_spoke(0.0, 0.0, 160.0, 1180.0, ang, bend=0.09 * (1 if k % 2 == 0 else -1), n=16, ph=k * 0.7)
        web_streets += clipped_street(d, pts, 8.6, f"Allee1_{k}", _inside, max_grade=0.09)

    for k in range(16):
        ang = 0.45 + 2.0 * math.pi * (k + 0.5) / 16.0
        pts = organic_spoke(0.0, 0.0, 320.0, 1180.0, ang, bend=0.075 * (-1 if k % 2 == 0 else 1), n=14, ph=k * 0.9)
        web_streets += clipped_street(d, pts, 7.4, f"Allee2_{k}", _inside, max_grade=0.09)

    for k in range(32):
        ang = 0.45 + 2.0 * math.pi * (k + 0.5) / 32.0
        pts = organic_spoke(0.0, 0.0, 580.0, 1180.0, ang, bend=0.055 * (1 if k % 2 == 0 else -1), n=10, ph=k * 0.5)
        web_streets += clipped_street(d, pts, 6.6, f"Allee3_{k}", _inside, max_grade=0.09)

    web_streets += gate_roads(d, gates)
    for mx, mz, kind in (
        (-280, -240, "tesla_spire"), (290, 260, "tesla_spire"), (-620, 480, "tesla_spire"), (640, -560, "tesla_spire"),
        (430, 55, "glass_conservatory"), (-640, 40, "glass_conservatory"), (310, -240, "alchemical_alembic"),
        (-310, 210, "alchemical_alembic"), (680, 420, "airship_mooring_mast"), (150, 130, "aether_orrery"), (-120, -230, "aether_orrery"),
        (-100, 220, "specimen_dome"), (330, 110, "specimen_dome"), (-560, 60, "specimen_dome"),
    ):
        monument(d, kind, float(mx), float(mz))
    furnish_park(d, 430.0, 55.0, 125.0, 95.0, ("tree_botanical", "cypress", "tree_a"), ("planter_botanical", "hedge_trimmed"),
                 gazebos=0)
    furnish_park(d, -640.0, 40.0, 110.0, 85.0, ("tree_botanical", "cypress"), ("planter_botanical", "bush_wild"),
                 gazebos=0)

    landmark(d, "grosse_bibliothek", -155, -145, 0.5, 6, 4, 8, "civic", "office", doors=[("front", 2, 0), ("front", 4, 0)],
             balconies=True, crown="dome", arcade=True)

    sci_pat = [
        (5, 4, 8, "science", "office", "dome"),
        (4, 4, 7, "civic", "office", "spire"),
        (4, 4, 7, "science", "workshop", "cupola"),
        (4, 3, 6, "brick", "home", None),
        (5, 4, 8, "civic", "shop", "dome"),
        (4, 4, 7, "science", "home", "turret"),
    ]
    core_streets = [allee, hafen, spiral_st]
    sci_awnings = ("fabric_blue", "fabric_green", "fabric_red")
    for idx, st in enumerate(core_streets + web_streets):
        for side in (1, -1):
            pat = sci_pat if side > 0 else sci_pat[::-1]
            fill_row(d, st, side, 4.0, st.length - 4.0, pat, f"wis_{idx}_{'ab'[side < 0]}",
                     default_roof="flat" if idx % 3 == 0 else "gable",
                     balconies=(idx % 2 == 0 or idx < 24),
                     awning=sci_awnings[idx % 3],
                     sign=sci_awnings[(idx + 1) % 3] if idx % 2 == 0 or idx < 28 else None,
                     arcade=(idx < 8 and side > 0),
                     style_fn=_quarter_style, courtyards=True)

    for st in [allee, hafen] + web_streets[:14]:
        if st.length < 40.0:
            continue
        pm = st.point(st.length * 0.48)
        nx, nz = -pm[3][1], pm[3][0]
        half = st.width * 0.5 - 0.25
        skybridge(d, (pm[0] - nx * half, pm[2] - nz * half), (pm[0] + nx * half, pm[2] + nz * half), pm[1] + 9.4, style="science", covered=True)

    all_streets = core_streets + web_streets
    for idx, st in enumerate(all_streets):
        lamps_along(d, st, 26.0 if idx < 18 else 44.0)
    for st in core_streets + web_streets[:20]:
        banners_along(d, st, 34.0)
        flora_along(d, st, ("planter_botanical", "hedge_trimmed"), spacing=26.0, start=10.0, both=False)
    for poly, py in hill_plazas:
        plaza_planters(d, poly, py, ("cypress", "planter_botanical"), inset=2.0)
        furnish_plaza_life(d, poly, py, theme="science")

    for outline, level in squares:
        plaza_planters(d, outline, level, ("cypress", "planter_botanical"), inset=2.4)
        furnish_plaza_life(d, outline, level, theme="science")

    furnish_street_ambient(d, all_streets, theme="science", arch_every=78.0, accent_every=36.0)

    grove = ring_grove(0.0, 0.0, 120.0, 1220.0, 580, phase=0.4)
    place_grove(d, grove, ("tree_botanical", "cypress", "tree_a"), shrubs=("planter_botanical", "hedge_trimmed"))

    for k, (ship_x, ship_z, ship_y) in enumerate((
        (-140, -140, 128), (180, 160, 134), (-480, 420, 140), (520, -440, 144),
        (0, -760, 138), (0, 760, 132),
    )):
        d.prop("airship", ship_x, ship_z, k * 1.4, ship_y, "deco", scale=(1.15, 1.15, 1.15))

    d.spawn = (ax, tops[0], az + 14.0)
    d.spawn_yaw = 0.0
    d.weld()
    plan.emit()
    return d
