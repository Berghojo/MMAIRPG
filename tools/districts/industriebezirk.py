"""Industriebezirk: steam, steel and progress (city_aetherhaven.png, panel 2).

Expanded 840 x 840 m 100% hand-authored industrial metropolis: the Kohlekanal runs across the full
district spanned by five arched stone & iron bridges and two roofed steel viaduct catwalks, flanked by
the Blast Furnace Titan, foundries, gasholders, cooling towers, rail yards, and dense worker quarters.
"""

import math

import numpy as np

from mmworld.city import Street, branch, bridge, plaza, skybridge, stairs
from mmworld.lots import fill_row
from mmworld.scene import District
from mmworld.terrain import Terrain, fbm_2d, smoothstep
from mmworld.transit_sites import TransitPlan, lift, station

from .common import banners_along, flora_along, lamps_along, landmark, place_grove, quay, ring_grove, undercity_gate, water

BOUNDS = (-900.0, -900.0, 900.0, 900.0)
URBAN = (-820.0, -820.0, 820.0, 820.0)
CORE = (-260.0, -260.0, 260.0, 260.0)
CANAL_X0, CANAL_X1 = 14.0, 30.0
CANAL_FLOOR, CANAL_WATER = -2.6, -0.8
CANAL_NORTH, CANAL_SOUTH = -1080.0, 780.0
CANAL_BANK = 5.0
SMOKESTACK_CLEAR = 3.5


def relief(X, Z):
    plateau = 14.0 * smoothstep(-28.0, -86.0, X)
    canal = -6.0 * np.exp(-((X - 22.0) / 11.0) ** 2)
    east = 12.0 * smoothstep(50.0, 240.0, X)
    rough = 2.6 * fbm_2d(X, Z, 96.0, 4, 31) + 0.8 * fbm_2d(X, Z, 22.0, 3, 37)
    ridge = 1.0 - np.abs(fbm_2d(X, Z, 190.0, 4, 33))
    far = 136.0 * smoothstep(820.0, 1080.0, np.hypot(X, Z)) * (0.45 + 0.85 * ridge * ridge)
    y = 5.0 + plateau + canal + east + rough + far
    dz = np.maximum(Z - CANAL_SOUTH, 0.0) + np.maximum(CANAL_NORTH - Z, 0.0)
    dist = np.hypot(np.abs(X - 22.0), dz)
    return CANAL_BANK + (y - CANAL_BANK) * smoothstep(14.0, 62.0, dist)


def _ground(x, z, y, slope):
    near_canal = (x > CANAL_X0 - 16) & (x < CANAL_X1 + 16) & (z < CANAL_SOUTH)
    patch = fbm_2d(x, z, 25.0, 2, 5)
    return np.where(slope < 0.72, "rock_dark", np.where(slope < 0.9, "dirt", np.where(
        near_canal, "ballast", np.where(patch > 0.10, "ballast", np.where(patch > -0.28, "dirt", "grass")))))


def _place_monument(d, kind, x, z, yaw=0.0, y=None, pad_r=7.0, scale=(1.0, 1.0, 1.0)):
    y = round(float(d.terrain.height(x, z)), 2) if y is None else y
    if pad_r > 0:
        d.terrain.grade_polygon([(x - pad_r, z - pad_r), (x + pad_r, z - pad_r), (x + pad_r, z + pad_r), (x - pad_r, z + pad_r)],
                                y, margin=0.4, shoulder=4.5, under=0.22)
        d.keep_clear.append((x - pad_r - 2.0, z - pad_r - 2.0, x + pad_r + 2.0, z + pad_r + 2.0))
    d.prop(kind, x, z, yaw, y, scale=scale)
    return y


def build():
    terrain = Terrain(relief, bounds=BOUNDS, urban=URBAN, core=CORE, margin=200.0, coarse=4.0)
    d = District("industriebezirk", "INDUSTRIEBEZIRK", "Dampf, Stahl und Fortschritt", terrain, BOUNDS,
                 fog=(0.56, 0.50, 0.43), fog_density=0.0018)
    d.ground_rule = _ground
    d.sun_color = [2.75, 2.05, 1.42]
    d.ambient = [0.16, 0.14, 0.13]
    plan = TransitPlan(d)
    h = d.terrain.natural_height

    _, west_court = station(d, plan, "innenstadt", -142.0, -30.0, math.pi / 2, building_style="brick")
    _, south_court = station(d, plan, "hafenviertel", 56.0, 146.0, math.pi, building_style="soot")
    lift_node, lift_court = lift(d, plan, "atoxic", 118.0, -118.0, -math.pi * 0.75)

    canal = [(CANAL_X0, CANAL_NORTH), (CANAL_X1, CANAL_NORTH), (CANAL_X1, CANAL_SOUTH), (CANAL_X0, CANAL_SOUTH)]
    d.terrain.grade_polygon(canal, CANAL_FLOOR, margin=0.2, shoulder=0.0, dig_only=True)
    d.keep_clear.append((CANAL_X0 - 1, CANAL_NORTH, CANAL_X1 + 1, CANAL_SOUTH))

    works_y = round(h(-90, 0) + 0.3, 2)
    yard = [(-112, -14), (-68, -14), (-68, 32), (-112, 32)]
    plaza(d, yard, works_y, material="cobble_dark")
    d.prop("crates", -102, 24, 0.3, works_y)
    d.prop("barrels", -78, 24, 1.2, works_y)
    d.prop("water_tank", -106, -6, 0.0, works_y)

    # Central + outer monumental Blast Furnace Titans
    bf_y = _place_monument(d, "blast_furnace_titan", -26.0, -30.0, 0.35, pad_r=11.0, scale=(1.38, 1.40, 1.38))
    d.light((-26.0, bf_y + 18.0, -24.0), 56.0, (1.0, 0.46, 0.14), 4.2)
    d.vent((-26.0, bf_y + 66.0, -30.0), 3.4)
    for bfx, bfz in ((-380.0, -340.0), (390.0, -280.0), (-360.0, 380.0)):
        by = _place_monument(d, "blast_furnace_titan", bfx, bfz, 0.2, pad_r=10.0, scale=(1.15, 1.18, 1.15))
        d.light((bfx, by + 16.0, bfz), 48.0, (1.0, 0.45, 0.14), 3.8)
        d.vent((bfx, by + 56.0, bfz), 2.8)

    # Outer industrial yards
    nord_yard_y = round(h(-150, -220) + 0.2, 2)
    plaza(d, [(-176, -244), (-124, -244), (-124, -196), (-176, -196)], nord_yard_y, material="cobble_dark")
    ost_yard_y = round(h(190, 120) + 0.2, 2)
    plaza(d, [(164, 96), (216, 96), (216, 144), (164, 144)], ost_yard_y, material="cobble_dark")

    gleis = Street(d, [west_court[::2], (-118, -24), (-102, -14)], 9.5, name="Gleisweg", material="cobble_dark",
                   ends=(west_court[1], works_y))
    hoch = Street(d, [(-89, -14.5), (-90, -110), (-88, -260), (-84, -460), (-80, -720)], 10.0, name="Hochofenstrasse",
                  material="cobble_dark", ends=(works_y, None))
    werk = Street(d, [(-89, 32.5), (-88, 130), (-86, 300), (-82, 500), (-78, 720)], 9.5, name="Werkstrasse", material="cobble_dark",
                  ends=(works_y, None))

    kanal = Street(d, [(6, -760), (6, -540), (6, -320), (6, -110), (7, 0), (6, 110), (6, 320), (6, 540), (6, 740)], 10.5,
                   name="Kanalstrasse", material="cobble_dark", max_grade=0.05)
    ostkai = Street(d, [(38, -760), (38, -540), (38, -320), (38, -110), (38, 0), (38, 110), (38, 320), (38, 540), (38, 740)], 10.5,
                    name="Ostkai", material="cobble_dark", max_grade=0.05)
    d.terrain.grade_polygon(canal, CANAL_FLOOR, margin=0.2, shoulder=0.0, dig_only=True)
    for st, x_face, toward in ((kanal, CANAL_X0, (1, 0)), (ostkai, CANAL_X1, (-1, 0))):
        for k in range(len(st.pts) - 1):
            (x0, z0), (x1, z1) = st.pts[k], st.pts[k + 1]
            if CANAL_NORTH < z0 < CANAL_SOUTH and CANAL_NORTH < z1 < CANAL_SOUTH:
                quay(d, (x_face, z0), (x_face, z1), float(st.y[k]) - 0.1, CANAL_FLOOR - 0.5, toward)
    water(d, [(CANAL_X0, CANAL_NORTH), (CANAL_X1, CANAL_NORTH), (CANAL_X1, CANAL_SOUTH - 2), (CANAL_X0, CANAL_SOUTH - 2)], CANAL_WATER)
    d.wet.append(lambda x, z: (np.asarray(x) > CANAL_X0 - 3.0) & (np.asarray(x) < CANAL_X1 + 3.0) & (np.asarray(z) > CANAL_NORTH - 3.0)
                 & (np.asarray(z) < CANAL_SOUTH))

    low_y = _escarpment_stairs(d, hoch, -60)
    Street(d, [(-38, -60), (-20, -61), (1, -60)], 7.5, name="Treppengasse", material="cobble_dark",
           ends=(low_y, float(kanal.point(_closest(kanal, (6, -60)))[1])))
    abstieg = Street(d, [(-68, 10), (-48, 6), (-30, 2), (-12, 0), (1, 0)], 9.0, name="Abstieg", material="cobble_dark",
                     ends=(works_y, float(kanal.point(_closest(kanal, (6, 0)))[1])), max_grade=0.11)
    unten = Street(d, [(1, 60), (-40, 62), (-120, 74), (-260, 84), (-460, 88), (-720, 84)], 8.5, name="Russgasse", material="cobble_dark",
                   ends=(float(kanal.point(_closest(kanal, (6, 60)))[1]), None))

    # 10 arched canal bridges spanning the 1.8 km Kohlekanal
    for zb, kind in ((-640.0, "iron"), (-480.0, "stone"), (-320.0, "iron"), (-160.0, "stone"), (-40.0, "iron"),
                     (40.0, "stone"), (170.0, "iron"), (320.0, "stone"), (480.0, "iron"), (640.0, "stone")):
        bw = kanal.point(_closest(kanal, (6, zb)))
        be = ostkai.point(_closest(ostkai, (38, zb)))
        bridge(d, (11.2, bw[1], zb), (32.8, be[1], zb), 7.5, kind, lamps=True)
        d.keep_clear.append((0, zb - 6, 44, zb + 6))

    # Elevated roofed iron viaduct catwalks
    cat_y = round(works_y + 2.0, 2)
    foot_y = round(float(kanal.point(_closest(kanal, (6, -82)))[1]), 2)
    stairs(d, (-3, foot_y, -82), (-3, cat_y, -104), 3.6, "iron", rail=True)
    bridge(d, (-3, cat_y, -106), (56, cat_y, -106), 3.6, "iron", roof=True, lamps=True)
    east_y = round(h(58, -84) + 0.1, 2)
    stairs(d, (58, cat_y, -106), (58, east_y, -84), 3.6, "iron", rail=True)
    d.keep_clear.append((-6, -110, 62, -80))
    for zv in (112.0, -240.0, 250.0, -410.0, 410.0):
        bridge(d, (-12, cat_y - 1.5, zv), (56, cat_y - 1.5, zv), 3.8, "iron", roof=True, lamps=True)
        d.keep_clear.append((-14, zv - 4, 60, zv + 4))

    ost = Street(d, [(43, 0), (74, -4), (104, -22), (120, -56), (122, -94), lift_court[::2]], 10.0, name="Kesselweg",
                 material="cobble_dark", ends=(float(ostkai.point(_closest(ostkai, (38, 0)))[1]), lift_court[1]))
    d.nav_edge(lift_node, ost.nodes[-1], 3.0)
    gate_node, gate_court = undercity_gate(d, 82.0, -124.0, 0.0)
    unter = branch(d, ost, (116, -84), [(96, -106), gate_court[::2]], 7.5, name="Unterstadtweg", material="cobble_dark")
    d.nav_edge(gate_node, unter.nodes[-1], 3.0)

    sued = branch(d, ostkai, (42, 122), [south_court[::2]], 9.5, name="Bahnhofsrampe", material="cobble_dark")
    d.nav_edge(sued.nodes[-1], d.nav_node(south_court, "plaza"), 4.0)
    gleisnode = d.nav_node(west_court, "plaza")
    if gleis.nodes:
        d.nav_edge(gleisnode, gleis.nodes[0], 4.0)

    # Full 3.24 km^2 industrial grid (8 North-South avenues & 10 East-West avenues out to +-760 m)
    outer_streets = [
        branch(d, ost, (82, -10), [(96, 86), (104, 240), (108, 460), (112, 700)], 8.5, name="Nietgasse", material="cobble_dark"),
        branch(d, hoch, (-86, -64), [(-210, -76), (-420, -86), (-720, -82)], 8.5, name="Schlackenweg", material="cobble_dark"),
        Street(d, [(43, 40), (220, 40), (460, 40), (740, 40)], 8.5, name="Turbinenallee", material="cobble_dark", max_grade=0.08),
    ]
    for zc in (-640.0, -480.0, -320.0, -160.0, 170.0, 320.0, 480.0, 640.0):
        outer_streets.append(branch(d, kanal, (6, zc), [(-180, zc), (-440, zc), (-740, zc)], 8.5, name=f"Westachse_{int(zc)}", material="cobble_dark"))
        outer_streets.append(branch(d, ostkai, (38, zc), [(220, zc), (460, zc), (740, zc)], 8.5, name=f"Ostachse_{int(zc)}", material="cobble_dark"))
    for xc in (-700.0, -510.0, -320.0, -196.0, 196.0, 340.0, 520.0, 700.0):
        outer_streets.append(Street(d, [(xc, -720), (xc, -480), (xc, -240), (xc, 0), (xc, 240), (xc, 480), (xc, 720)], 9.0,
                                    name=f"Werksring_{int(xc)}", material="cobble_dark", max_grade=0.08))

    # Curated industrial monuments across the 3.24 km^2 district
    for gx, gz in ((148, 12), (-248, 212), (-440, -120), (440, 260), (-600, 440), (600, -420)):
        _place_monument(d, "gasholder_frame", float(gx), float(gz), 0.3, pad_r=9.0)
    for sx, sz in ((-128, 36), (244, -92), (-420, 240), (420, -120)):
        _place_monument(d, "steam_hammer_gantry", float(sx), float(sz), 0.5, pad_r=7.0)
    for cx, cz in ((148, -54), (-246, -198), (248, 214), (-440, -540), (440, 540), (580, -120), (-580, 120)):
        _place_monument(d, "cooling_tower_hyper", float(cx), float(cz), 0.0, pad_r=8.6)
    _place_monument(d, "cogwheel_monument", -46.0, 32.0, 0.4, pad_r=6.4)
    _place_monument(d, "cogwheel_monument", 190.0, 120.0, 0.0, y=ost_yard_y, pad_r=0.0)
    _place_monument(d, "airship_mooring_mast", -148.0, -220.0, 0.0, y=nord_yard_y, pad_r=0.0)
    _place_monument(d, "airship_mooring_mast", 248.0, -204.0, 0.5, pad_r=5.8)
    _place_monument(d, "airship_mooring_mast", -580.0, -340.0, 0.2, pad_r=5.8)
    _place_monument(d, "airship_mooring_mast", 580.0, 380.0, -0.4, pad_r=5.8)

    _works(d, works_y)
    _curated_frontages(d, kanal, ostkai, hoch, werk, abstieg, unten, ost, outer_streets)

    # High-level steel skybridges
    for st, pt, cov in (
        (kanal, (6, 20), True), (kanal, (6, -196), True), (kanal, (6, 118), False),
        (kanal, (6, -380), True), (kanal, (6, 380), True),
        (hoch, (-86, -50), False), (ost, (78, -6), True),
    ):
        pm = st.point(_closest(st, pt))
        nx, nz = -pm[3][1], pm[3][0]
        half = (15.0 if st is kanal else st.width * 0.5 + 1.8)
        skybridge(d, (pm[0] - nx * half, pm[2] - nz * half), (pm[0] + nx * half, pm[2] + nz * half), pm[1] + 9.2, style="soot", covered=cov)

    for st in (gleis, hoch, werk, kanal, ostkai, abstieg, unten, ost, *outer_streets):
        lamps_along(d, st, 36.0)
    banners_along(d, kanal, 34.0)
    banners_along(d, ostkai, 38.0)
    for z in (-680, -520, -360, -200, -110, -20, 72, 140, 240, 420, 580):
        d.prop("crane", 34.5, z, -math.pi / 2, float(ostkai.point(_closest(ostkai, (38, z)))[1]), "solid")
    for z in (-700, -540, -380, -210, -96, -12, 72, 150, 290, 440, 610):
        d.prop("ship", 22.0, z, 0.0, CANAL_WATER, "deco", scale=(0.56, 0.56, 0.56))
    for k in range(10):
        d.prop("pipe_run", -114 + k * 4.0, -12.0, 0.0, works_y, "deco")
    for st in (hoch, kanal, ostkai, werk):
        flora_along(d, st, ("planter_iron",), spacing=28.0, start=12.0, both=True)
    grove = ring_grove(0.0, 0.0, 96.0, 840.0, 360, phase=0.5)
    place_grove(d, grove, ("tree_soot", "tree_soot", "conifer"), shrubs=("bush_moss", "planter_iron"))
    for k, (ax, az, ay) in enumerate((
        (-44, -64, 96), (96, 44, 108), (-10, 140, 102), (-260, -180, 114),
        (290, 210, 118), (-460, 320, 124), (480, -340, 122), (0, -480, 116),
    )):
        d.prop("airship", ax, az, k * 1.7, ay, "deco", scale=(1.15, 1.15, 1.15))

    d.spawn = (-89.0, works_y, 10.0)
    d.spawn_yaw = math.pi / 2
    d.weld()
    plan.emit()
    d.poi("undercity", (82.0, d.terrain.height(82, -124), -124.0), 0.0, targetMap="atoxic", targetSite=0)
    return d


def _works(d, works_y):
    for name, x, z, yaw, bw, bd, use in (
        ("hochofen", -64, -24, math.pi / 2, 8, 5, "foundry"),
        ("walzwerk", 112, 72, -math.pi / 2, 6, 4, "factory"),
        ("giesserei_sued", -146, 224, math.pi, 7, 4, "foundry"),
    ):
        b = landmark(d, name, x, z, yaw, bw, bd, 4, "soot", use, y=works_y if name == "hochofen" else None, hall=True,
                     doors=[("front", 1, 0), ("front", bw - 2, 0)], roof="flat", chimneys=0, crown="stack")
        if b is not None:
            cx, _, cz = b.world(b.W + 3.0, 0, -b.D * 0.5)
            d.prop("smokestack", cx, cz, 0.0, b.base_y - 0.2)
            d.keep_clear.append((cx - SMOKESTACK_CLEAR, cz - SMOKESTACK_CLEAR, cx + SMOKESTACK_CLEAR, cz + SMOKESTACK_CLEAR))
            d.vent((cx, b.base_y + 29.0, cz), 2.0)
            d.light((cx, b.base_y + 8.0, cz), 26.0, (1.0, 0.5, 0.18), 2.6)
    landmark(d, "zum_rostigen_kessel", -68, 42, -math.pi / 2, 3, 3, 7, "brick", "tavern", doors=[("front", 1, 0)], sign="fabric_red",
             awning="fabric_red", chimneys=2, crown="turret")
    landmark(d, "maschinenhalle_ost", 62, -62, -math.pi / 2, 6, 4, 4, "soot", "factory", hall=True, doors=[("front", 1, 0), ("front", 4, 0)],
             roof="flat", chimneys=0, crown="stack")
    landmark(d, "gaswerk", 68, 56, -math.pi / 2, 5, 4, 4, "brick", "factory", hall=True, doors=[("front", 2, 0)], roof="flat", chimneys=0,
             crown="stack")
    for sx, sz in ((124, -10), (-238, -28), (-238, 124), (240, 126), (132, -214), (-440, 120), (440, -140), (-420, -400), (420, 400)):
        d.prop("smokestack", sx, sz, 0.0)
        d.keep_clear.append((sx - SMOKESTACK_CLEAR, sz - SMOKESTACK_CLEAR, sx + SMOKESTACK_CLEAR, sz + SMOKESTACK_CLEAR))
        d.vent((sx, d.terrain.height(sx, sz) + 28.5, sz), 2.0)
    for x, z in ((132, 42), (132, 58), (-244, 42), (244, -14)):
        d.prop("water_tank", x, z, 0.0)


def _curated_frontages(d, kanal, ostkai, hoch, werk, abstieg, unten, ost, outer_streets):
    canal_pat = [
        (3, 3, 7, "brick", "warehouse", "stack"),
        (3, 3, 8, "soot", "workshop", "turret"),
        (4, 3, 7, "soot", "warehouse", "stack"),
        (3, 3, 7, "brick", "tavern", "cupola"),
        (3, 3, 8, "soot", "home", "stack"),
        (3, 3, 7, "brick", "workshop", "turret"),
    ]
    worker_pat = [
        (3, 3, 6, "brick", "home", None),
        (3, 3, 8, "soot", "workshop", "stack"),
        (3, 3, 6, "brick", "tavern", "turret"),
        (3, 3, 7, "soot", "home", "stack"),
        (3, 3, 6, "brick", "shop", "cupola"),
        (3, 3, 7, "soot", "warehouse", "stack"),
    ]
    fill_row(d, kanal, -1, 4.0, kanal.length - 4.0, canal_pat, "kan_w", dormers=False, awning="fabric_green", sign="fabric_green", arcade=True)
    fill_row(d, ostkai, 1, 4.0, ostkai.length - 4.0, canal_pat[::-1], "kai_o", dormers=False, arcade=True)
    for st, tag, awn in ((hoch, "hoch", "fabric_red"), (werk, "werk", "fabric_blue"), (abstieg, "abs", "fabric_red"),
                         (unten, "russ", None), (ost, "ost", "fabric_green")):
        for side in (1, -1):
            fill_row(d, st, side, 4.0, st.length - 4.0, worker_pat if side > 0 else canal_pat, f"{tag}{'ab'[side < 0]}",
                     dormers=False, awning=awn if side > 0 else None, sign=awn if side > 0 else None)
    for k, st in enumerate(outer_streets):
        for side in (1, -1):
            pat = canal_pat if (k + (side > 0)) % 2 == 0 else worker_pat
            fill_row(d, st, side, 4.0, st.length - 4.0, pat, f"out{k}{'ab'[side < 0]}", dormers=False,
                     awning=("fabric_red", "fabric_green", None)[k % 3], sign=("fabric_red", "fabric_green", None)[k % 3])


def _escarpment_stairs(d, hoch, z):
    p_top = hoch.point(_closest(hoch, (-86, z)))
    low_y = round(float(d.terrain.natural_height(-40, z)) + 0.2, 2)
    stairs(d, (p_top[0] + 5.5, p_top[1], z), (-40, low_y, z), 4.5, "ashlar_dark", rail=True)
    d.keep_clear.append((p_top[0] + 4, z - 4, -38, z + 4))
    return low_y


def _closest(street, xz):
    pts = street.pts
    k = int(np.argmin(np.hypot(pts[:, 0] - xz[0], pts[:, 1] - xz[1])))
    return min(street.length, k * street.spacing)
