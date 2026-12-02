"""Atoxic: the dark heart below the city.

A vast cavern two levels under Aetherhaven. In its middle the great reactor stands on a rock island, ringed by a chasm
that glows with spilled aether far below. Four iron bridges cross the chasm to the Schlackenring, where iron houses,
workshops and labs crowd the cavern floor; stairs and a ramp climb to the Felsensims, a ledge at the foot of the
cavern wall. The lift leads up to the Industriebezirk, the iron stair beside the reactor down into the undercity.

Beyond the cavern wall three passes open onto the outer cavern, a 3.5 x 2.5 km underground plain under a rock roof
that sinks to the floor at the map edge. Rock pillars carry the roof; iron settlements, labs and factories grow along
roads that cross a deep rift on iron bridges.
"""

import math

import numpy as np

from mmworld import sprawl
from mmworld.city import Street, bridge, plaza, stairs
from mmworld.lots import frontage
from mmworld.scene import District
from mmworld.terrain import fbm_2d, smoothstep
from mmworld.transit_sites import TransitPlan, lift

from .common import cavern_ceiling, flora_along, lamps_along, landmark, plaza_planters, scatter_trees, undercity_gate

ISLAND_Y = 4.2
RING_R, LEDGE_R = 88.0, 136.0
PASSES = (0.0, 1.75, -1.75)


def relief(X, Z):
    r = np.hypot(X, Z)
    island = 2.2 * (1.0 - smoothstep(38.0, 46.0, r))
    chasm = -40.0 * smoothstep(42.0, 50.0, r) * (1.0 - smoothstep(66.0, 76.0, r))
    ledge = 9.0 * smoothstep(104.0, 124.0, r)
    a = np.arctan2(X, Z)
    gap = np.zeros_like(r)
    for p in PASSES:
        across = r * np.abs((a - p + math.pi) % (2.0 * math.pi) - math.pi)
        gap = np.maximum(gap, 1.0 - smoothstep(16.0, 42.0, across))
    rim = 46.0 * smoothstep(150.0, 182.0, r) * (1.0 - smoothstep(214.0, 262.0, r)) * (0.8 + 0.4 * fbm_2d(X, Z, 45.0, 3, 91)) * (1.0 - gap)
    outside = 7.0 * smoothstep(150.0, 240.0, r)
    rough = 0.6 * fbm_2d(X, Z, 9.0, 3, 93) + 1.4 * fbm_2d(X, Z, 30.0, 3, 95) * smoothstep(140.0, 160.0, r)
    return 2.0 + island + chasm + ledge + rim + outside + rough


LAND = sprawl.landscape(91, sprawl.ring_mean(relief, 310.0), hills=16.0, mountains=150.0, ravines=((0.9, 520.0, 48.0, 22.0),))


def floor_height(X, Z):
    w = smoothstep(200.0, 420.0, np.hypot(X, Z))
    return relief(X, Z) * (1.0 - w) + LAND(X, Z) * w


def ceiling(X, Z):
    r = np.hypot(X, Z)
    dome = 64.0 + 9.0 * fbm_2d(X, Z, 55.0, 3, 97) + 20.0 * (1.0 - smoothstep(0.0, 100.0, r))
    floor = floor_height(X, Z)
    e = sprawl.edge(X, Z)
    clear = 3.0 + (44.0 + 18.0 * fbm_2d(X, Z, 210.0, 3, 98) + 7.0 * fbm_2d(X, Z, 48.0, 3, 99)) * (1.0 - smoothstep(0.74, 0.95, e))
    roof = dome + (np.maximum(floor, 18.0) + clear - dome) * smoothstep(170.0, 380.0, r)
    return np.maximum(floor + 3.0, roof)


def _ground(x, z, y, slope):
    patch = fbm_2d(x, z, 13.0, 2, 5)
    rock = np.where(slope < 0.8, "rock_dark", np.where(patch > 0.15, "ballast", "rock_dark"))
    return np.where(y < -26.0, "reactor", np.where(y < -8.0, "rock_dark", rock))


def _arc(r, a0, a1, step_deg=8.0):
    n = max(2, int(abs(a1 - a0) / math.radians(step_deg)))
    return [(r * math.sin(a0 + (a1 - a0) * k / n), r * math.cos(a0 + (a1 - a0) * k / n)) for k in range(n + 1)]


def _polar(r, a):
    return r * math.sin(a), r * math.cos(a)


def build():
    d = District("atoxic", "ATOXIC", "Das dunkle Herz unter der Stadt", sprawl.terrain(relief, LAND), sprawl.BOUNDS,
                 sky="maps/sky_atoxic.png", underground=True, fog=(0.05, 0.16, 0.17), fog_density=0.0085)
    d.ground_rule = _ground
    d.sun_dir = [-0.25, -0.45, 0.55]
    d.sun_color = [0.22, 0.48, 0.5]
    d.ambient = [0.05, 0.18, 0.16]
    d.ibl = 0.95
    d.time_of_day = 0.08
    d.probes = [{"pos": [0.0, 8.0, 0.0], "radius": 60.0, "tint": [0.45, 0.98, 0.9]},
                {"pos": [0.0, 6.0, -RING_R], "radius": 50.0, "tint": [0.35, 1.0, 0.92]},
                {"pos": [0.0, 6.0, RING_R], "radius": 50.0, "tint": [0.35, 1.0, 0.92]}]
    plan = TransitPlan(d)
    h = d.terrain.natural_height

    lift_x, lift_z = 0.0, -101.0
    lift_node, lift_court = lift(d, plan, "industriebezirk", lift_x, lift_z, 0.0, y=round(h(lift_x, lift_z), 2))

    island = [_polar(38.0, 2 * math.pi * k / 16) for k in range(16)]
    plaza(d, island, ISLAND_Y, material="iron", rim="ashlar_dark")
    d.prop("reactor_cathedral", 0.0, 0.0, 0.0, ISLAND_Y)
    d.collider_cylinder(0.0, ISLAND_Y, 0.0, 11.4, 54.0)
    for k in range(6):
        lx, lz = _polar(14.0, k * math.pi / 3)
        d.light((lx, ISLAND_Y + 5.0, lz), 22.0, (0.4, 1.0, 0.85), 3.2)
    d.light((0.0, ISLAND_Y + 30.0, 0.0), 70.0, (0.35, 1.0, 0.8), 2.4)
    for k in range(12):
        cx, cz = _polar(58.0, k * math.pi / 6 + 0.26)
        d.light((cx, -24.0, cz), 30.0, (0.3, 1.0, 0.75), 2.8)
    undercity_gate(d, 0.0, 24.0, 0.0, y=ISLAND_Y)

    ring = Street(d, _arc(RING_R, -math.pi + 0.06, math.pi - 0.06), 9.0, name="Schlackenring", material="cobble_dark",
                  max_grade=0.06)
    near = min(range(len(ring.nodes)), key=lambda i: math.hypot(d.nodes[ring.nodes[i]][0] - lift_court[0],
                                                                 d.nodes[ring.nodes[i]][2] - lift_court[2]))
    d.nav_edge(lift_node, ring.nodes[near], 3.0)
    ledge = Street(d, _arc(LEDGE_R, -math.pi + 0.5, math.pi - 0.5), 7.0, name="Felsensims", material="cobble_dark", max_grade=0.08)

    for k in range(4):
        a = math.pi / 4 + k * math.pi / 2
        ax, az = _polar(37.6, a)
        bx, bz = _polar(RING_R - 4.3, a)
        yb = float(np.interp(a, np.arctan2(ring.pts[:, 0], ring.pts[:, 1]), ring.y, period=2 * math.pi))
        bridge(d, (ax, ISLAND_Y, az), (bx, yb, bz), 4.5, "iron", roof=(k % 2 == 0))
        for s in np.linspace(0.0, 1.0, 10):
            cx, cz = ax + (bx - ax) * s, az + (bz - az) * s
            d.keep_clear.append((cx - 5, cz - 5, cx + 5, cz + 5))

    for k, a in enumerate((math.radians(40), math.radians(140), math.radians(215), math.radians(320))):
        lo = _polar(RING_R + 4.9, a)
        hi = _polar(LEDGE_R - 3.9, a + 0.12)
        ylo = float(np.interp(a, np.arctan2(ring.pts[:, 0], ring.pts[:, 1]), ring.y, period=2 * math.pi))
        yhi = float(np.interp(a + 0.12, np.arctan2(ledge.pts[:, 0], ledge.pts[:, 1]), ledge.y, period=2 * math.pi))
        stairs(d, (lo[0], ylo, lo[1]), (hi[0], yhi, hi[1]), 3.2, "ashlar_dark", rail=True)
        xs, zs = (lo[0], hi[0]), (lo[1], hi[1])
        d.keep_clear.append((min(xs) - 4, min(zs) - 4, max(xs) + 4, max(zs) + 4))

    for k in range(7):
        a = 2 * math.pi * k / 7 + 0.2
        px, pz = _polar(118.0, a)
        py = h(px, pz) - 1.0
        top = float(ceiling(np.array([px]), np.array([pz]))[0]) + 2.0
        d.structure.cylinder("rock_dark", (px, py, pz), 5.5 + (k % 3), top - py, 12, top_radius=3.5 + (k % 2))
        d.collider_cylinder(px, py, pz, 5.5 + (k % 3), top - py)
        d.keep_clear.append((px - 10, pz - 10, px + 10, pz + 10))

    d.building("reaktorwarte", -6.0, -18.0, math.pi, 4, 3, 5, ISLAND_Y, "atoxic", "lab", doors=[("front", 2, 0)], roof="flat", chimneys=0,
               crown="dome")
    landmark(d, "zur_gruenen_flamme", *_polar(RING_R + 4.7, math.radians(100)), math.radians(100) + math.pi, 4, 3, 5, "atoxic",
             "tavern", doors=[("front", 2, 0)], sign="neon_red", crown="turret")

    common = dict(widths=(2, 3, 3, 4), depths=(3, 4), floors=(4, 5, 6), roof="flat", dormers=False, balconies=True, max_below=2)
    frontage(d, ring, -1, 4, ring.length - 4, "atoxic", ("home", "workshop", "lab", "shop", "tavern", "home", "factory"), "ring_a",
             awning="fabric_green", sign="neon_red", **common)
    frontage(d, ring, 1, 4, ring.length - 4, "atoxic", ("home", "workshop", "warehouse", "home"), "ring_b", depths=(3,),
             **{k: v for k, v in common.items() if k != "depths"})
    frontage(d, ledge, 1, 4, ledge.length - 4, "atoxic", ("home", "lab", "home", "workshop"), "sims_a", **common)
    frontage(d, ledge, -1, 4, ledge.length - 4, "atoxic", ("home", "warehouse", "workshop", "home"), "sims_b", **common)

    for st in (ring, ledge):
        lamps_along(d, st, 15.0)
        flora_along(d, st, ("planter_atoxic", "fungus_cluster"), spacing=20.0, start=10.0)
    plaza_planters(d, island, ISLAND_Y, ("planter_atoxic", "fungus_cluster"), inset=2.2, stride=2)
    for k in range(14):
        px, pz = _polar(146.0, 2 * math.pi * k / 14)
        d.prop("pipe_run", px, pz, 2 * math.pi * k / 14, h(px, pz), "deco")
        d.vent((px, h(px, pz) + 6.0, pz), 1.2)
    scatter_trees(d, (-150, -150, 150, 150), 140, "atoxic-fungi",
                  kinds=("mushroom_giant",), shrubs=("fungus_cluster", "bush_moss"), margin=2.2)
    d.spawn = (lift_court[0], lift_court[1], lift_court[2] + 1.0)
    d.spawn_yaw = 0.0
    d.sprawl = sprawl.grow(d, sprawl.Plan(("atoxic",), ("home", "workshop", "lab", "shop", "tavern", "home", "factory"),
                                         home_styles=("atoxic", "soot", "slum"), home_uses=("home", "home", "workshop", "shop", "tavern"),
                                         works_styles=("atoxic", "soot"), works_uses=("factory", "lab", "warehouse", "workshop"),
                                         fringe_style="slum", fringe_uses=("home", "workshop", "warehouse"), works_angle=-1.0,
                                         material="cobble_dark", lane_material="ballast", track_material="ballast", bridge_kind="iron",
                                         awning="fabric_green", sign="neon_red", angle0=0.6, underground=True, ceiling=ceiling,
                                         street_flora=("planter_atoxic", "fungus_cluster"),
                                         landmark_kinds=("aether_condenser_tower", "cavern_drill_rig", "spore_cultivation_vat",
                                                         "subterranean_relay_arch", "sewer_siphon_dome", "tesla_spire"),
                                         landmark_target=99))
    cavern_ceiling(d, ceiling, bounds=sprawl.BOUNDS, cell=12.0)
    d.weld()
    plan.emit()
    d.poi("undercity", (0.0, ISLAND_Y, 24.0), 0.0, targetMap="", targetSite=-1)
    return d
