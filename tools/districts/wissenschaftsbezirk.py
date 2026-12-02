"""Wissenschaftsbezirk: research, invention and insight.

Two hills rise over a green valley. The Sternwartenhuegel carries the observatory square with the great orrery, the
Akademiehuegel the academy forecourt; a roofed iron bridge links both summits high over the valley. A spiral road
winds up the observatory hill between laboratories and scholars' houses, the Laborsteig climbs the academy hill.
The Forschungsallee follows the valley from the Innenstadt station; the Hafenstrasse comes up from the harbour line.
"""

import math

import numpy as np

from mmworld import sprawl
from mmworld.city import Street, branch, bridge, edge_point, plaza
from mmworld.lots import frontage
from mmworld.scene import District
from mmworld.terrain import fbm_2d, smoothstep
from mmworld.transit_sites import TransitPlan, station

from .common import banners_along, flora_along, lamps_along, landmark, plaza_planters, scatter_trees

HILL_A = (-40.0, -34.0, 30.0, 58.0)
HILL_B = (62.0, 42.0, 21.0, 44.0)


def relief(X, Z):
    y = 4.0
    for cx, cz, hh, r in (HILL_A, HILL_B):
        y = y + hh * np.exp(-(((X - cx) ** 2 + (Z - cz) ** 2) / r ** 2) ** 1.4)
    rough = 1.6 * fbm_2d(X, Z, 50.0, 4, 71) + 0.5 * fbm_2d(X, Z, 13.0, 3, 73)
    return y + rough


def _ground(x, z, y, slope):
    patch = fbm_2d(x, z, 21.0, 2, 11)
    return np.where(slope < 0.72, "rock", np.where(slope < 0.9, "dirt", np.where(patch > 0.45, "dirt", "grass")))


def _ring(cx, cz, r, n=10, phase=0.0):
    return [(cx + r * math.sin(phase + 2 * math.pi * k / n), cz + r * math.cos(phase + 2 * math.pi * k / n)) for k in range(n)]


def build():
    land = sprawl.landscape(71, sprawl.ring_mean(relief, 310.0), hills=30.0, mountains=180.0, ravines=((1.9, 300.0, 16.0, 20.0),))
    d = District("wissenschaftsbezirk", "WISSENSCHAFTSBEZIRK", "Forschung, Erfindung und Erkenntnis", sprawl.terrain(relief, land),
                 sprawl.BOUNDS, fog=(0.6, 0.64, 0.68), fog_density=0.0034)
    d.ground_rule = _ground
    d.sun_dir = [0.42, 0.66, 0.62]
    d.sun_color = [2.7, 2.3, 1.8]
    d.ambient = [0.16, 0.16, 0.17]
    plan = TransitPlan(d)
    h = d.terrain.natural_height

    _, west_court = station(d, plan, "innenstadt", -126.0, 40.0, math.pi / 2, building_style="science")
    _, south_court = station(d, plan, "hafenviertel", 14.0, 126.0, math.pi, building_style="science")

    ax, az = HILL_A[0], HILL_A[1]
    bx, bz = HILL_B[0], HILL_B[1]
    top_a = round(float(h(ax, az)) + 0.3, 2)
    top_b = round(float(h(bx, bz)) + 0.3, 2)
    plaza(d, _ring(ax, az, 19.0, 12), top_a, rim="ashlar")
    plaza(d, _ring(bx, bz, 14.5, 10), top_b, rim="ashlar")
    d.prop("orrery", ax, az, 0.0, top_a)
    d.collider_cylinder(ax, top_a, az, 3.5, 6.0)
    d.poi("market", (ax + 6, top_a, az + 8), 0.0)
    for k, (px, pz) in enumerate(_ring(ax, az, 11.0, 6, 0.5)):
        d.prop("bench", px, pz, math.atan2(ax - px, az - pz), top_a)
        d.poi("bench", (px, top_a, pz), math.atan2(ax - px, az - pz))
    d.prop("aether_observatory", bx, bz, -0.55, top_b)
    d.collider_cylinder(bx, top_b, bz, 10.2, 48.0)
    d.keep_clear.append((bx - 12.0, bz - 12.0, bx + 12.0, bz + 12.0))
    d.light((bx, top_b + 38.0, bz), 48.0, (0.4, 0.95, 1.0), 3.6)

    allee = Street(d, [west_court[::2], (-96, 44), (-60, 46), (-24, 38), (6, 18), (24, -8), (52, -22), (90, -30), (130, -26)], 11.0,
                   name="Forschungsallee", ends=(west_court[1], None), max_grade=0.07)
    hafen = branch(d, allee, (8, 18), [(18, 44), (16, 80), south_court[::2]], 9.0, name="Hafenstrasse")
    d.nav_edge(hafen.nodes[-1], d.nav_node(south_court, "plaza"), 4.0)
    d.nav_edge(allee.nodes[0], d.nav_node(west_court, "plaza"), 4.0)

    spiral = []
    for k in range(0, 37):
        th = 0.15 + k * 0.17
        r = 56.0 - (56.0 - 20.0) * k / 36.0
        spiral.append((ax + r * math.sin(th), az + r * math.cos(th)))
    s0 = edge_point(allee, (-37, 41), spiral[0])
    spiral_st = Street(d, [(s0[0], s0[2])] + spiral, 8.0, name="Spiralweg", max_grade=0.12, ends=(s0[1], top_a))

    l0 = edge_point(allee, (60, -24), (84, -10))
    labor = Street(d, [(l0[0], l0[2]), (84, -10), (98, 16), (96, 44), (84, 58), _ring(bx, bz, 15.2, 10)[1]], 8.0, name="Laborsteig",
                   max_grade=0.12, ends=(l0[1], top_b))

    dx, dz = bx - ax, bz - az
    L = math.hypot(dx, dz)
    ux, uz = dx / L, dz / L
    p0 = (ax + ux * 18.5, top_a, az + uz * 18.5)
    p1 = (bx - ux * 14.0, top_b, bz - uz * 14.0)
    bridge(d, p0, p1, 4.5, "iron", roof=True)
    span = math.hypot(p1[0] - p0[0], p1[2] - p0[2])
    for k in range(int(span // 5) + 1):
        cx, cz = p0[0] + ux * k * 5, p0[2] + uz * k * 5
        d.keep_clear.append((cx - 6, cz - 6, cx + 6, cz + 6))

    north = Street(d, [(-150, -110), (-100, -112), (-60, -104), (-10, -110), (40, -96), (90, -100), (140, -92)], 8.0, name="Sternenweg")
    west_lane = branch(d, allee, (-100, 44), [(-108, 10), (-112, -30), (-104, -70)], 7.0, name="Kupferweg", end=(north, (-100, -110)),
                       max_grade=0.11)
    east_lane = branch(d, allee, (110, -28), [(114, -50), (110, -80)], 7.0, name="Messinggasse", end=(north, (100, -98)), max_grade=0.11)
    south_lane = branch(d, hafen, (17, 70), [(-10, 76), (-50, 84), (-90, 80)], 7.0, name="Glaserweg", max_grade=0.11)
    east_low = branch(d, hafen, (17, 90), [(50, 96), (90, 92), (126, 84)], 7.0, name="Funkengasse", max_grade=0.11)
    lanes = (west_lane, east_lane, south_lane, east_low)


    landmark(d, "sternwarte", ax - 6, az - 19.6, 0.0, 4, 4, 6, "science", "lab", y=top_a, doors=[("front", 2, 0)], roof="flat",
             chimneys=0, crown="dome")
    landmark(d, "akademie", bx - 6, bz - 15.2, 0.0, 4, 4, 5, "civic", "hall", y=top_b, hall=True, doors=[("front", 2, 0)],
             roof="flat", chimneys=0, crown="spire")
    landmark(d, "versuchsanstalt", -70, 60, math.pi, 6, 4, 3, "science", "factory", hall=True, doors=[("front", 2, 0), ("front", 4, 0)],
             roof="flat", chimneys=0, crown="dome")
    landmark(d, "patentamt", 30, -36, 0.0, 4, 3, 6, "civic", "office", doors=[("front", 2, 0)], sign="fabric_blue", crown="dome")

    common = dict(widths=(2, 3, 3, 4), depths=(3, 4), floors=(4, 5, 6, 7), roof="gable", dormers=True, balconies=True)
    frontage(d, allee, 1, 6, allee.length - 6, "science", ("lab", "shop", "office", "home", "tavern"), "allee_s", awning="fabric_blue",
             sign="fabric_blue", **common)
    frontage(d, allee, -1, 6, allee.length - 6, "civic", ("home", "lab", "shop", "office"), "allee_n", awning="fabric_green",
             sign="fabric_green", **common)
    for side in (1, -1):
        frontage(d, spiral_st, side, 8, spiral_st.length - 8, "science", ("lab", "home", "workshop", "home"),
                 f"spir{'ab'[side < 0]}", **common)
        frontage(d, labor, side, 6, labor.length - 6, "science", ("lab", "home", "office"), f"lab{'ab'[side < 0]}", **common)
        frontage(d, hafen, side, 6, hafen.length - 6, "civic", ("home", "shop", "tavern", "home"), f"haf{'ab'[side < 0]}",
                 awning="fabric_red", sign="fabric_red", **common)
        frontage(d, north, side, 4, north.length - 4, "science", ("home", "lab", "home"), f"nord{'ab'[side < 0]}", **common)
        for k, lane in enumerate(lanes):
            frontage(d, lane, side, 3, lane.length - 3, ("science", "civic")[k % 2], ("home", "workshop", "lab", "home"),
                     f"lane{k}{'ab'[side < 0]}", **common)

    for st in (allee, hafen, spiral_st, labor, north, *lanes):
        lamps_along(d, st, 16.0)
    banners_along(d, allee, 30.0)
    for st in (allee, spiral_st, hafen):
        flora_along(d, st, ("planter_botanical", "hedge_trimmed"), spacing=18.0, start=9.0)
    plaza_planters(d, _ring(ax, az, 19.0, 12), top_a, ("planter_botanical", "cypress"), inset=1.8, stride=2)
    plaza_planters(d, _ring(bx, bz, 14.5, 10), top_b, ("planter_botanical", "cypress"), inset=1.6, stride=2)
    scatter_trees(d, (-150, -150, 150, 150), 170, "wissen-trees",
                  kinds=("tree_botanical", "cypress", "tree_b", "tree_autumn"), shrubs=("bush_wild", "planter_botanical"))
    for k, (px, pz, py) in enumerate(((-20, 60, 70), (90, -60, 90), (-110, -90, 100))):
        d.prop("airship", px, pz, k * 1.7, py, "deco")
    d.spawn = (ax + 4.0, top_a, az + 12.0)
    d.spawn_yaw = math.pi * 0.8
    d.sprawl = sprawl.grow(d, sprawl.Plan(("science", "civic"), ("lab", "office", "home", "shop", "tavern", "home"),
                                         home_styles=("civic", "science", "brick"), works_styles=("science", "soot"),
                                         works_uses=("factory", "workshop", "lab", "warehouse"), works_angle=1.2, awning="fabric_blue",
                                         sign="fabric_blue", angle0=0.5,
                                         tree_kinds=("tree_botanical", "cypress", "tree_b", "tree_autumn"),
                                         shrub_kinds=("bush_wild", "hedge_trimmed"),
                                         street_flora=("planter_botanical", "hedge_trimmed"), tree_density=1.25,
                                         landmark_kinds=("tesla_spire", "glass_conservatory", "celestial_armillary",
                                                         "alchemical_alembic", "rotunda_pavilion", "airship_mooring_mast", "obelisk_monument"),
                                         landmark_target=99))
    d.weld()
    plan.emit()
    return d
