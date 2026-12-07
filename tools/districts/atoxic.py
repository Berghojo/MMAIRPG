"""Atoxic: the subterranean metropolis below Aetherhaven (city_atoxic_underground.png).

Expanded 840 x 840 m 100% hand-authored vaulted cavern city with three concentric hand-crafted urban rings
(Schlackenring, Felsensims, Kavernenring) and four themed quarters encircling the central Reactor Island:
  - Das Reaktorium (center island & east): turquoise Reactor Cathedral with crimson banners, condenser towers
  - Die Schmelze (west sector): molten orange foundry glow, Blast Furnace Titan, steam hammer gantries & drills
  - Die Tiefe (south sector): dense stacked iron/slum tenements with red neon signs, 10 skybridges & lanterns
  - Die Kaverne (north sector): cool-blue colonnaded research halls, Colossus statues, armillaries & spore vats
"""

import math

import numpy as np

from mmworld.city import Street, bridge, plaza, skybridge, stairs
from mmworld.lots import fill_row
from mmworld.scene import District
from mmworld.terrain import Terrain, fbm_2d, smoothstep
from mmworld.transit_sites import TransitPlan, lift

from .common import banners_along, cavern_ceiling, flora_along, lamps_along, landmark, place_grove, plaza_planters, ring_grove, undercity_gate

BOUNDS = (-900.0, -900.0, 900.0, 900.0)
URBAN = (-820.0, -820.0, 820.0, 820.0)
CORE = (-260.0, -260.0, 260.0, 260.0)
ISLAND_Y = 4.2
RINGS_R = (92.0, 158.0, 240.0, 340.0, 460.0, 595.0, 735.0)


def relief(X, Z):
    r = np.hypot(X, Z)
    island = 2.4 * (1.0 - smoothstep(38.0, 46.0, r))
    chasm = -56.0 * smoothstep(42.0, 50.0, r) * (1.0 - smoothstep(68.0, 78.0, r))
    t1 = 12.0 * smoothstep(115.0, 145.0, r)
    t2 = 14.0 * smoothstep(190.0, 224.0, r)
    t3 = 14.0 * smoothstep(285.0, 322.0, r)
    t4 = 16.0 * smoothstep(400.0, 440.0, r)
    t5 = 16.0 * smoothstep(530.0, 575.0, r)
    t6 = 16.0 * smoothstep(665.0, 710.0, r)
    wall = 115.0 * smoothstep(790.0, 1040.0, r) * (0.82 + 0.36 * fbm_2d(X, Z, 90.0, 3, 91))
    rough = 0.65 * fbm_2d(X, Z, 14.0, 3, 93) + 1.8 * fbm_2d(X, Z, 48.0, 3, 95) * smoothstep(160.0, 220.0, r)
    return 2.0 + island + chasm + t1 + t2 + t3 + t4 + t5 + t6 + wall + rough


def ceiling(X, Z):
    r = np.hypot(X, Z)
    floor = relief(X, Z)
    dome = 178.0 + 16.0 * fbm_2d(X, Z, 110.0, 3, 97) + 42.0 * (1.0 - smoothstep(0.0, 260.0, r))
    slope_down = dome * (1.0 - 0.56 * smoothstep(760.0, 1120.0, r))
    return np.maximum(floor + 12.0, slope_down)


def _ground(x, z, y, slope):
    patch = fbm_2d(x, z, 15.0, 2, 5)
    rock = np.where(slope < 0.8, "rock_dark", np.where(patch > 0.15, "ballast", "rock_dark"))
    return np.where(y < -34.0, "reactor", np.where(y < -10.0, "rock_dark", rock))


def _arc(r, a0, a1, step_deg=5.0):
    n = max(2, int(abs(a1 - a0) / math.radians(step_deg)))
    return [(r * math.sin(a0 + (a1 - a0) * k / n), r * math.cos(a0 + (a1 - a0) * k / n)) for k in range(n + 1)]


def _polar(r, a):
    return r * math.sin(a), r * math.cos(a)


def _place_monument(d, kind, x, z, yaw=0.0, y=None, pad_r=6.5, scale=(1.0, 1.0, 1.0)):
    y = round(float(d.terrain.height(x, z)), 2) if y is None else y
    if pad_r > 0:
        d.terrain.grade_polygon([(x - pad_r, z - pad_r), (x + pad_r, z - pad_r), (x + pad_r, z + pad_r), (x - pad_r, z + pad_r)],
                                y, margin=0.4, shoulder=4.5, under=0.22)
        d.keep_clear.append((x - pad_r - 1.5, z - pad_r - 1.5, x + pad_r + 1.5, z + pad_r + 1.5))
    d.prop(kind, x, z, yaw, y, scale=scale)
    return y


def build():
    terrain = Terrain(relief, bounds=BOUNDS, urban=URBAN, core=CORE, margin=200.0, coarse=4.0)
    d = District("atoxic", "ATOXIC", "Das dunkle Herz unter der Stadt", terrain, BOUNDS,
                 sky="maps/sky_atoxic.png", underground=True, fog=(0.04, 0.13, 0.15), fog_density=0.0022)
    d.ground_rule = _ground
    d.sun_dir = [-0.25, -0.45, 0.55]
    d.sun_color = [0.22, 0.44, 0.48]
    d.ambient = [0.05, 0.13, 0.14]
    d.ibl = 0.82
    d.time_of_day = 0.08
    d.probes = [
        {"pos": [0.0, 16.0, 0.0], "radius": 130.0, "tint": [0.34, 0.96, 0.88]},
        {"pos": [-220.0, 24.0, 0.0], "radius": 240.0, "tint": [1.0, 0.44, 0.16]},
        {"pos": [0.0, 24.0, -220.0], "radius": 240.0, "tint": [0.34, 0.68, 1.0]},
        {"pos": [0.0, 24.0, 220.0], "radius": 240.0, "tint": [1.0, 0.58, 0.26]},
    ]
    plan = TransitPlan(d)
    h = d.terrain.natural_height

    RING_R = RINGS_R[0]
    LEDGE_R = RINGS_R[1]

    lift_x, lift_z = 0.0, -106.0
    lift_node, lift_court = lift(d, plan, "industriebezirk", lift_x, lift_z, 0.0, y=round(h(lift_x, lift_z), 2))

    # Central Reactor Island (Das Reaktorium) + 113 m Blender Reactor Cathedral + 8 chasm waterfalls
    island = [_polar(39.0, 2 * math.pi * k / 16) for k in range(16)]
    plaza(d, island, ISLAND_Y, material="iron", rim="ashlar_dark")
    d.prop("reactor_cathedral", 0.0, 0.0, 0.0, ISLAND_Y, scale=(1.42, 1.45, 1.42))
    d.keep_clear.append((-20.0, -20.0, 20.0, 20.0))
    for k in range(8):
        a = k * math.pi / 4.0 + 0.08
        if abs(((a - math.pi / 4.0) % (math.pi / 2.0))) < 0.16:
            a += 0.22
        cx, cz = _polar(39.5, a)
        tx, tz = math.cos(a), -math.sin(a)
        nx, nz = math.sin(a), math.cos(a)
        hw = 2.8 if k % 2 == 0 else 2.1
        d.deco.quad("waterfall",
                    (cx - tx * hw, ISLAND_Y - 0.3, cz - tz * hw),
                    (cx + tx * hw, ISLAND_Y - 0.3, cz + tz * hw),
                    (cx + tx * hw + nx * 3.0, -50.0, cz + tz * hw + nz * 3.0),
                    (cx - tx * hw + nx * 3.0, -50.0, cz - tz * hw + nz * 3.0),
                    facing=(nx, 0.05, nz))
    # 12 towering subterranean cavern waterfalls plunging from the high vaulted East/North cavern cliffs
    for a_wf in (math.radians(15), math.radians(38), math.radians(62), math.radians(88), math.radians(114),
                 math.radians(140), math.radians(325), math.radians(348), math.radians(25), math.radians(76),
                 math.radians(126), math.radians(355)):
        r_wf = 770.0 if a_wf < math.radians(150) else 410.0
        cx, cz = _polar(r_wf, a_wf)
        nx, nz = -math.sin(a_wf), -math.cos(a_wf)
        tx, tz = math.cos(a_wf), -math.sin(a_wf)
        y_bot = float(h(cx, cz)) - 1.5
        y_top = min(float(ceiling(np.array([cx]), np.array([cz]))[0]) - 2.0, y_bot + 95.0)
        hw = 5.2
        d.deco.quad("waterfall",
                    (cx - tx * hw, y_top, cz - tz * hw),
                    (cx + tx * hw, y_top, cz + tz * hw),
                    (cx + tx * hw + nx * 6.0, y_bot, cz + tz * hw + nz * 6.0),
                    (cx - tx * hw + nx * 6.0, y_bot, cz - tz * hw + nz * 6.0),
                    facing=(nx, 0.1, nz))
        d.light((cx + nx * 10.0, y_bot + 24.0, cz + nz * 10.0), 58.0, (0.28, 0.94, 0.88), 2.8)

    # 7 Molten orange lava cascades pouring in Die Schmelze (West sector)
    for r_lv, a_lv in ((76.0, math.radians(-115)), (76.0, math.radians(-92)), (76.0, math.radians(-68)),
                       (310.0, math.radians(-110)), (310.0, math.radians(-78)), (550.0, math.radians(-98)), (550.0, math.radians(-72))):
        cx, cz = _polar(r_lv, a_lv)
        nx, nz = -math.sin(a_lv), -math.cos(a_lv)
        tx, tz = math.cos(a_lv), -math.sin(a_lv)
        y_top = 4.0 if r_lv < 100 else float(h(cx, cz)) + 42.0
        y_bot = -48.0 if r_lv < 100 else float(h(cx, cz)) - 2.0
        hw = 3.2
        d.deco.quad("lava",
                    (cx - tx * hw, y_top, cz - tz * hw),
                    (cx + tx * hw, y_top, cz + tz * hw),
                    (cx + tx * hw + nx * 7.5, y_bot, cz + tz * hw + nz * 7.5),
                    (cx - tx * hw + nx * 7.5, y_bot, cz - tz * hw + nz * 7.5),
                    facing=(nx, 0.1, nz))
        d.light((cx + nx * 8.0, (y_top + y_bot) * 0.5, cz + nz * 8.0), 54.0, (1.0, 0.42, 0.12), 4.0)

    for k in range(6):
        lx, lz = _polar(18.0, k * math.pi / 3)
        d.light((lx, ISLAND_Y + 8.0, lz), 34.0, (0.32, 0.98, 0.86), 2.8)
    d.light((0.0, ISLAND_Y + 58.0, 0.0), 115.0, (0.30, 0.96, 0.84), 2.8)
    for k in range(12):
        cx, cz = _polar(58.0, k * math.pi / 6 + 0.26)
        col = (1.0, 0.44, 0.14) if cx < -24.0 else (0.26, 0.94, 0.80)
        d.light((cx, -32.0, cz), 42.0, col, 2.8)
    undercity_gate(d, -22.0, 16.0, math.pi * 0.25, y=ISLAND_Y)

    # Seven concentric stepped subterranean ring boulevards climbing 88 m across 3.24 km^2
    ring_names = ("Schlackenring", "Felsensims", "Kavernenring", "Tiefenwall", "Basaltterrasse", "Abgrundring", "Krustenwall")
    rings = []
    for ri, rr in enumerate(RINGS_R):
        step_deg = max(3.0, 6.0 - ri * 0.45)
        w = max(8.0, 9.8 - ri * 0.25)
        rings.append(Street(d, _arc(rr, -math.pi + 0.04, math.pi - 0.04, step_deg), w, name=ring_names[ri],
                            material="cobble_dark", max_grade=0.08))
    ring, ledge = rings[0], rings[1]
    near = min(range(len(ring.nodes)), key=lambda i: math.hypot(d.nodes[ring.nodes[i]][0] - lift_court[0],
                                                                 d.nodes[ring.nodes[i]][2] - lift_court[2]))
    d.nav_edge(lift_node, ring.nodes[near], 3.0)

    # Four arched iron bridges spanning the glowing reactor chasm
    for k in range(4):
        a = math.pi / 4 + k * math.pi / 2
        ax, az = _polar(38.5, a)
        bx, bz = _polar(RING_R - 4.5, a)
        yb = float(np.interp(a, np.arctan2(ring.pts[:, 0], ring.pts[:, 1]), ring.y, period=2 * math.pi))
        bridge(d, (ax, ISLAND_Y, az), (bx, yb, bz), 5.5, "iron", roof=(k % 2 == 0), lamps=True)
        for s in np.linspace(0.0, 1.0, 10):
            cx, cz = ax + (bx - ax) * s, az + (bz - az) * s
            d.keep_clear.append((cx - 5, cz - 5, cx + 5, cz + 5))

    # 12 Radial avenues climbing across all 7 concentric cavern rings
    radials = []
    for k in range(12):
        a = k * (2.0 * math.pi / 12.0) + math.pi / 12.0
        pts = [_polar(RINGS_R[0] + 4.8, a)] + [_polar(rr, a) for rr in RINGS_R[1:-1]] + [_polar(RINGS_R[-1] - 4.0, a)]
        radials.append(Street(d, pts, 8.0, name=f"Kavernenachse_{k}", material="cobble_dark", max_grade=0.11))

    # Grand stairs between Schlackenring and Felsensims
    for a in (math.radians(40), math.radians(140), math.radians(215), math.radians(320)):
        lo = _polar(RING_R + 5.0, a)
        hi = _polar(LEDGE_R - 4.2, a + 0.10)
        ylo = float(np.interp(a, np.arctan2(ring.pts[:, 0], ring.pts[:, 1]), ring.y, period=2 * math.pi))
        yhi = float(np.interp(a + 0.10, np.arctan2(ledge.pts[:, 0], ledge.pts[:, 1]), ledge.y, period=2 * math.pi))
        stairs(d, (lo[0], ylo, lo[1]), (hi[0], yhi, hi[1]), 4.0, "ashlar_dark", rail=True)
        xs, zs = (lo[0], hi[0]), (lo[1], hi[1])
        d.keep_clear.append((min(xs) - 4, min(zs) - 4, max(xs) + 4, max(zs) + 4))

    # 32 sculpted jagged stalagmite-to-stalactite mega-columns + 54 hanging stalactites
    for ring_r_col, phase, base_r, count in ((198.0, 0.22, 6.8, 8), (398.0, 0.42, 8.4, 12), (665.0, 0.18, 9.8, 12)):
        for k in range(count):
            a = 2 * math.pi * k / count + phase
            px, pz = _polar(ring_r_col, a)
            py = h(px, pz) - 1.5
            top = float(ceiling(np.array([px]), np.array([pz]))[0]) + 3.0
            span = max(24.0, top - py)
            r0 = base_r + (k % 3) * 1.1
            rw = r0 * 0.50
            rt = r0 * 1.22
            d.structure.cylinder("rock_dark", (px, py, pz), r0 * 1.18, span * 0.28, 7, top_radius=rw * 1.12)
            d.structure.cylinder("rock_dark", (px, py + span * 0.26, pz), rw * 1.12, span * 0.44, 7, top_radius=rw * 0.96)
            d.structure.cylinder("rock_dark", (px, py + span * 0.68, pz), rw * 0.96, span * 0.34, 7, top_radius=rt)
            for f_i in range(3):
                fa = a + f_i * 2.1
                fx, fz = px + math.cos(fa) * r0 * 0.75, pz + math.sin(fa) * r0 * 0.75
                d.structure.cone("rock_dark", (fx, py, fz), r0 * 0.50, span * 0.34, 5)
            d.keep_clear.append((px - r0 * 1.6, pz - r0 * 1.6, px + r0 * 1.6, pz + r0 * 1.6))
    for k in range(54):
        a = 2 * math.pi * k / 54.0 + 0.11
        sr = 95.0 + (k % 6) * 115.0
        sx, sz = _polar(sr, a)
        top = float(ceiling(np.array([sx]), np.array([sz]))[0]) + 2.0
        drop = 22.0 + (k % 4) * 10.0
        d.deco.cylinder("rock_dark", (sx, top - drop, sz), 0.45, drop, 6, top_radius=5.2 + (k % 3) * 1.8)

    # Quarter 1 — Die Schmelze (West, fiery molten foundry glow)
    for mx, mz, kind, sc in (
        (-124.0, -14.0, "steam_hammer_gantry", 1.1), (-124.0, 36.0, "cavern_drill_rig", 1.1),
        (-290.0, -18.0, "blast_furnace_titan", 1.3), (-288.0, 74.0, "steam_hammer_gantry", 1.1),
        (-520.0, -40.0, "blast_furnace_titan", 1.35), (-520.0, 120.0, "cavern_drill_rig", 1.15),
    ):
        my = _place_monument(d, kind, mx, mz, 0.3, pad_r=9.5, scale=(sc, sc, sc))
        d.light((mx, my + 22.0, mz), 72.0, (1.0, 0.42, 0.12), 4.4)
    for sx, sz in ((-188.0, 8.0), (-292.0, -98.0), (-490.0, 42.0), (-640.0, -120.0)):
        d.prop("smokestack", sx, sz, 0.0)
        d.vent((sx, h(sx, sz) + 32.0, sz), 2.4)

    # Quarter 2 — Das Reaktorium (East, turquoise aether glow)
    for mx, mz, kind in ((124.0, -10.0, "aether_condenser_tower"), (124.0, 42.0, "subterranean_relay_arch"),
                         (290.0, -24.0, "aether_condenser_tower"), (290.0, 64.0, "subterranean_relay_arch"),
                         (520.0, -40.0, "aether_condenser_tower"), (520.0, 90.0, "subterranean_relay_arch")):
        my = _place_monument(d, kind, mx, mz, math.pi * 0.5 if "arch" in kind else 0.0, pad_r=8.0)
        d.light((mx, my + 20.0, mz), 60.0, (0.28, 0.96, 0.86), 3.4)

    # Quarter 3 — Die Kaverne (North, cool sapphire research glow)
    for mx, mz, kind in ((38.0, -124.0, "celestial_armillary"), (-38.0, -124.0, "statue_colossus"),
                         (74.0, -112.0, "spore_cultivation_vat"), (-74.0, -112.0, "tesla_spire"),
                         (52.0, -290.0, "celestial_armillary"), (-52.0, -290.0, "tesla_spire"),
                         (130.0, -280.0, "spore_cultivation_vat"), (-130.0, -280.0, "statue_colossus"),
                         (60.0, -520.0, "aether_observatory"), (-80.0, -520.0, "statue_colossus")):
        my = _place_monument(d, kind, mx, mz, 0.2, pad_r=8.0)
        d.light((mx, my + 20.0, mz), 60.0, (0.34, 0.72, 1.0), 3.4)

    # Quarter 4 — Die Tiefe (South, warm amber & neon slum towers)
    for mx, mz, kind in ((-24.0, 124.0, "sewer_siphon_dome"), (24.0, 124.0, "hanging_lantern_pylon"),
                         (-64.0, 290.0, "sewer_siphon_dome"), (64.0, 290.0, "hanging_lantern_pylon"),
                         (0.0, 294.0, "canyon_lift_tower"), (-90.0, 520.0, "canyon_lift_tower"),
                         (90.0, 520.0, "sewer_siphon_dome")):
        my = _place_monument(d, kind, mx, mz, 0.0, pad_r=7.0)
        d.light((mx, my + 16.0, mz), 56.0, (1.0, 0.52, 0.20), 3.6)

    # Named cavern landmarks
    d.building("reaktorwarte", -6.0, -22.0, math.pi, 4, 3, 7, ISLAND_Y, "atoxic", "lab", doors=[("front", 2, 0)], roof="flat",
               chimneys=0, crown="dome", arcade=True)
    landmark(d, "zur_gruenen_flamme", *_polar(RING_R + 4.9, math.radians(100)), math.radians(100) + math.pi, 4, 3, 7, "atoxic",
             "tavern", doors=[("front", 2, 0)], sign="neon_red", crown="turret")

    _curated_frontages(d, rings, radials)

    # 18 elevated cavern skybridges over the inner & middle rings
    for r_idx, angles in (
        (0, (math.radians(180), math.radians(240), math.radians(120), math.radians(300), math.radians(60), math.radians(200))),
        (1, (math.radians(160), math.radians(205), math.radians(35), math.radians(325), math.radians(95), math.radians(265))),
        (2, (math.radians(45), math.radians(135), math.radians(225), math.radians(315))),
    ):
        r_sb, st_ref = RINGS_R[r_idx], rings[r_idx]
        for k_sb, a_sb in enumerate(angles):
            x0, z0 = _polar(r_sb - 6.4, a_sb)
            x1, z1 = _polar(r_sb + 6.4, a_sb)
            y_sb = float(np.interp(a_sb, np.arctan2(st_ref.pts[:, 0], st_ref.pts[:, 1]), st_ref.y, period=2 * math.pi)) + 9.4
            skybridge(d, (x0, z0), (x1, z1), y_sb, style="atoxic", covered=(k_sb % 2 == 0))

    for st in (*rings, *radials):
        lamps_along(d, st, 40.0)
    for st in rings[:3]:
        flora_along(d, st, ("planter_atoxic", "fungus_cluster"), spacing=26.0, start=10.0, both=True)
    banners_along(d, ring, 30.0)
    banners_along(d, ledge, 38.0)
    plaza_planters(d, island, ISLAND_Y, ("planter_atoxic", "fungus_cluster"), inset=2.2, stride=2)
    for k in range(32):
        px, pz = _polar(780.0, 2 * math.pi * k / 32)
        d.prop("pipe_run", px, pz, 2 * math.pi * k / 32, h(px, pz), "deco")
        d.vent((px, h(px, pz) + 8.0, pz), 1.6)

    grove = ring_grove(0.0, 0.0, 82.0, 820.0, 520, phase=0.15)
    place_grove(d, grove, ("mushroom_giant",), shrubs=("fungus_cluster", "bush_moss"), margin=2.2)

    for k, (ax, az, ay) in enumerate((
        (-54, -36, 84), (62, 28, 92), (-24, 72, 82), (-190, 110, 108), (210, -130, 112),
        (0, -210, 104), (-380, -240, 128), (380, 260, 132), (0, 420, 124), (-440, 320, 136),
    )):
        d.prop("airship", ax, az, k * 1.4 + 0.5, ay, "deco", scale=(0.95, 0.95, 0.95))

    cavern_ceiling(d, ceiling, bounds=(-1080.0, -1080.0, 1080.0, 1080.0), cell=20.0)
    d.spawn = (0.0, ISLAND_Y, 31.0)
    d.spawn_yaw = math.pi
    d.wet.append(lambda x, z: (np.hypot(np.asarray(x), np.asarray(z)) > 41.0) & (np.hypot(np.asarray(x), np.asarray(z)) < 76.0))
    d.weld()
    plan.emit()
    d.poi("undercity", (-22.0, ISLAND_Y, 16.0), math.pi * 0.25, targetMap="", targetSite=-1)
    return d


def _quarter_style(x, z, default_style, default_crown, k):
    if x < -abs(z) * 0.85:
        return ("soot" if k % 3 != 2 else "brick"), ("stack" if default_crown in ("dome", "cupola", "stack") else default_crown)
    if z < -abs(x) * 0.85:
        return ("science" if k % 3 != 2 else "atoxic"), ("dome" if default_crown == "stack" else default_crown)
    if z > abs(x) * 0.85:
        return ("slum" if k % 2 == 0 else "brick"), ("turret" if default_crown == "dome" else default_crown)
    return "atoxic", default_crown


def _curated_frontages(d, rings, radials):
    ring_pat = [
        (3, 3, 7, "atoxic", "lab", "dome"),
        (3, 3, 9, "atoxic", "office", "turret"),
        (3, 3, 8, "soot", "workshop", "stack"),
        (3, 3, 7, "slum", "tavern", "turret"),
        (3, 3, 9, "atoxic", "home", "cupola"),
        (4, 3, 8, "atoxic", "factory", "stack"),
        (3, 3, 9, "science", "lab", "dome"),
        (3, 3, 8, "atoxic", "shop", "turret"),
    ]
    outer_pat = [
        (3, 3, 7, "atoxic", "home", "turret"),
        (3, 3, 8, "science", "lab", "dome"),
        (3, 3, 7, "soot", "workshop", "stack"),
        (3, 3, 8, "atoxic", "tavern", "cupola"),
        (3, 3, 7, "slum", "home", None),
        (3, 3, 8, "atoxic", "warehouse", "stack"),
    ]
    for ri, st in enumerate(rings):
        pat = ring_pat if ri < 3 else outer_pat
        for side in (1, -1):
            fill_row(d, st, side, 4.0, st.length - 4.0, pat if side > 0 else pat[::-1], f"r{ri}{'ab'[side < 0]}",
                     default_roof="flat", dormers=False, balconies=True, max_below=2,
                     awning="fabric_green" if (ri < 2 and side < 0) else None, sign="neon_red" if ri < 4 else None,
                     arcade=(ri < 2 and side < 0), style_fn=_quarter_style)
    for k, rad in enumerate(radials):
        for side in (1, -1):
            pat = ring_pat if k % 2 == 0 else outer_pat
            fill_row(d, rad, side, 4.0, rad.length - 4.0, pat if side > 0 else pat[::-1], f"rad{k}{'ab'[side < 0]}",
                     default_roof="flat", dormers=False, balconies=True, max_below=2, sign="neon_red",
                     style_fn=_quarter_style)
