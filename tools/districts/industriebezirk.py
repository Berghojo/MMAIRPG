import math

import numpy as np

from mmworld.city import Street, bridge, plaza, skybridge
from mmworld.lots import fill_row
from mmworld.scene import District
from mmworld.terrain import Terrain, fbm_2d, smoothstep
from mmworld.transit_sites import TransitPlan, lift, station

from .common import (
    banners_along,
    build_perimeter_wall,
    clipped_street,
    flora_along,
    furnish_plaza_life,
    furnish_street_ambient,
    lamps_along,
    place_grove,
    poly_circle,
    quay,
    ring_grove,
    undercity_gate,
    water,
)

BOUNDS = (-1800.0, -1800.0, 1800.0, 1800.0)
URBAN = (-1320.0, -1320.0, 1320.0, 1320.0)
CORE = (-320.0, -320.0, 320.0, 320.0)
CANAL_HALF = 16.0
CANAL_FLOOR, CANAL_WATER = -2.6, -0.8
CANAL_BANK = 5.0


def canal_x(z):
    z = np.asarray(z, dtype=np.float64)
    return 35.0 + 92.0 * np.sin(z / 420.0) + 32.0 * np.cos(z / 210.0)


def wall_r(a):
    return 1100.0 + 100.0 * np.cos(2.0 * a - 0.5) + 72.0 * np.sin(3.0 * a + 0.9)


def relief(X, Z):
    r = np.hypot(X, Z)
    a = np.arctan2(X, Z)
    cx = canal_x(Z)
    plateau = 16.0 * smoothstep(cx - 80.0, cx - 220.0, X)
    east = 20.0 * smoothstep(cx + 90.0, cx + 440.0, X)
    rough = 2.8 * fbm_2d(X, Z, 155.0, 4, 31) + 0.8 * fbm_2d(X, Z, 36.0, 3, 37)
    ridge = 1.0 - np.abs(fbm_2d(X, Z, 250.0, 4, 33))
    cliffs = 180.0 * smoothstep(wall_r(a) + 75.0, wall_r(a) + 440.0, r) * (0.5 + 0.8 * ridge * ridge)
    y = 5.0 + plateau + east + rough + cliffs
    dist = np.abs(X - cx)
    return CANAL_BANK + (y - CANAL_BANK) * smoothstep(22.0, 75.0, dist)


def _ground(x, z, y, slope):
    near_canal = np.abs(x - canal_x(z)) < 40.0
    patch = fbm_2d(x, z, 36.0, 2, 5)
    return np.where(slope < 0.72, "rock_dark", np.where(slope < 0.9, "dirt", np.where(
        near_canal, "ballast", np.where(patch > 0.10, "ballast", np.where(patch > -0.28, "dirt", "grass")))))


def _inside(x, z):
    a = math.atan2(x, z)
    return math.hypot(x, z) < float(wall_r(a)) - 26.0


def _quarter_style(x, z, style, crown, k):
    cx = float(canal_x(z))
    if abs(x - cx) < 165.0:
        return ("soot", "brick", "harbor")[k % 3], ("stack" if k % 3 == 0 else None)
    if x < cx - 165.0 and -360.0 < z < 320.0:
        return ("soot", "soot", "brick")[k % 3], ("stack" if k % 2 == 0 else None)
    if x < cx - 165.0:
        return ("brick", "brick", "slum")[k % 3], ("stack" if k % 5 == 0 else None)
    return ("soot", "brick", "soot")[k % 3], ("stack" if k % 3 == 0 else None)


def _place_monument(d, kind, x, z, yaw=0.0, y=None, pad_r=8.0, scale=(1.0, 1.0, 1.0)):
    y = round(float(d.terrain.height(x, z)), 2) if y is None else y
    if pad_r > 0:
        d.terrain.grade_polygon([(x - pad_r, z - pad_r), (x + pad_r, z - pad_r), (x + pad_r, z + pad_r), (x - pad_r, z + pad_r)],
                                y, margin=0.4, shoulder=4.5, under=0.22)
        d.keep_clear.append((x - pad_r - 2.0, z - pad_r - 2.0, x + pad_r + 2.0, z + pad_r + 2.0))
    d.prop(kind, x, z, yaw, y, scale=scale)
    return y


def _closest(street, xz):
    pts = street.pts
    k = int(np.argmin(np.hypot(pts[:, 0] - xz[0], pts[:, 1] - xz[1])))
    return min(street.length, k * street.spacing)


def build():
    terrain = Terrain(relief, bounds=BOUNDS, urban=URBAN, core=CORE, margin=240.0, coarse=8.0)
    d = District("industriebezirk", "INDUSTRIEBEZIRK", "Dampf, Stahl und Fortschritt", terrain, BOUNDS,
                 fog=(0.56, 0.50, 0.43), fog_density=0.0011)
    d.ground_rule = _ground
    d.sun_color = [2.75, 2.05, 1.42]
    d.ambient = [0.16, 0.14, 0.13]
    plan = TransitPlan(d)
    h = d.terrain.natural_height

    _, west_court = station(d, plan, "innenstadt", -270.0, -55.0, math.pi / 2, building_style="brick")
    _, south_court = station(d, plan, "hafenviertel", 110.0, 275.0, math.pi, building_style="soot")
    lift_node, lift_court = lift(d, plan, "atoxic", 225.0, -220.0, -math.pi * 0.75)

    canal_pts = [(float(canal_x(z)), float(z)) for z in np.arange(-1400.0, 1401.0, 20.0)]
    d.terrain.grade_corridor(np.array(canal_pts), [CANAL_FLOOR] * len(canal_pts), CANAL_HALF, 0.0, None, under=0.0)
    for (x0, z0), (x1, z1) in zip(canal_pts, canal_pts[1:]):
        water(d, [(x0 - CANAL_HALF, z0), (x1 - CANAL_HALF, z1), (x1 + CANAL_HALF, z1), (x0 + CANAL_HALF, z0)], CANAL_WATER)
        if -1150.0 < z0 < 1150.0:
            quay(d, (x0 - CANAL_HALF, z0), (x1 - CANAL_HALF, z1), CANAL_BANK - 0.1, CANAL_FLOOR - 0.5, (1, 0))
            quay(d, (x0 + CANAL_HALF, z0), (x1 + CANAL_HALF, z1), CANAL_BANK - 0.1, CANAL_FLOOR - 0.5, (-1, 0))
    d.wet.append(lambda x, z: (np.abs(np.asarray(x) - canal_x(np.asarray(z))) < CANAL_HALF + 4.5) & (np.abs(np.asarray(z)) < 1420.0))

    wall_pts = [(float(wall_r(2.0 * math.pi * k / 84)) * math.sin(2.0 * math.pi * k / 84),
                 float(wall_r(2.0 * math.pi * k / 84)) * math.cos(2.0 * math.pi * k / 84)) for k in range(85)]
    gates = [
        (float(canal_x(-1070.0)), -1070.0, 0.0),
        (float(canal_x(1070.0)), 1070.0, math.pi),
        (float(wall_r(1.5 * math.pi)) * math.sin(1.5 * math.pi), float(wall_r(1.5 * math.pi)) * math.cos(1.5 * math.pi), 0.0),
        (float(wall_r(0.5 * math.pi)) * math.sin(0.5 * math.pi), float(wall_r(0.5 * math.pi)) * math.cos(0.5 * math.pi), math.pi),
    ]
    build_perimeter_wall(d, wall_pts, height=24.0, thick=7.0, material="ashlar_dark", tower_spacing=240.0, gates=gates,
                         beacon_color=(1.0, 0.52, 0.22))

    works_y = round(h(-170, 15) + 0.3, 2)
    yard = poly_circle(-170, 15, 48, 40, 10, 0.08)
    plaza(d, yard, works_y, material="cobble_dark")
    d.prop("crates", -186, 26, 0.3, works_y)
    d.prop("barrels", -154, 24, 1.2, works_y)
    d.prop("water_tank", -192, -6, 0.0, works_y)
    d.prop("steam_boiler_unit", -150, -4, 0.5, works_y)

    for yx, yz in ((-500.0, -220.0), (490.0, -320.0), (460.0, 440.0)):
        yy = round(h(yx, yz) + 0.2, 2)
        plaza(d, poly_circle(yx, yz, 46, 38, 10, 0.08), yy, material="cobble_dark")
        d.prop("cogwheel_monument", yx, yz, 0.4, yy)

    bf_y = _place_monument(d, "blast_furnace_titan", -55.0, -50.0, 0.35, pad_r=17.0, scale=(1.38, 1.40, 1.38))
    d.light((-55.0, bf_y + 18.0, -44.0), 62.0, (1.0, 0.46, 0.14), 4.2)
    d.vent((-55.0, bf_y + 66.0, -50.0), 3.4)
    for bfx, bfz in ((-560.0, -480.0), (580.0, -420.0), (-540.0, 540.0)):
        by = _place_monument(d, "blast_furnace_titan", bfx, bfz, 0.2, pad_r=15.0, scale=(1.18, 1.20, 1.18))
        d.light((bfx, by + 16.0, bfz), 52.0, (1.0, 0.45, 0.14), 3.8)
        d.vent((bfx, by + 56.0, bfz), 2.8)

    zs = np.linspace(-1060.0, 1060.0, 34)
    kanal = Street(d, [(float(canal_x(z)) - CANAL_HALF - 10.0, float(z)) for z in zs], 10.5, name="Westkai", material="cobble_dark", max_grade=0.05)
    ostkai = Street(d, [(float(canal_x(z)) + CANAL_HALF + 10.0, float(z)) for z in zs], 10.5, name="Ostkai", material="cobble_dark", max_grade=0.05)

    for zb, kind in ((-880, "iron"), (-660, "stone"), (-440, "iron"), (-220, "stone"), (-40, "iron"),
                     (110, "stone"), (320, "iron"), (540, "stone"), (760, "iron"), (940, "stone")):
        cx = float(canal_x(zb))
        bw = kanal.point(_closest(kanal, (cx - 26, zb)))
        be = ostkai.point(_closest(ostkai, (cx + 26, zb)))
        bridge(d, (cx - CANAL_HALF - 4.0, bw[1], float(zb)), (cx + CANAL_HALF + 4.0, be[1], float(zb)), 8.0, kind, lamps=True)
        d.keep_clear.append((cx - CANAL_HALF - 10.0, zb - 7.0, cx + CANAL_HALF + 10.0, zb + 7.0))

    gleis = Street(d, [west_court[::2], (-220, -25), (-185, 5)], 9.5, name="Gleisweg", material="cobble_dark", ends=(west_court[1], works_y))
    d.nav_edge(d.nav_node(west_court, "plaza"), gleis.nodes[0], 4.0)
    sued = Street(d, [(float(canal_x(275.0)) + CANAL_HALF + 14.0, 275.0), south_court[::2]], 9.5, name="Bahnhofsrampe", material="cobble_dark",
                  ends=(None, south_court[1]))
    d.nav_edge(sued.nodes[-1], d.nav_node(south_court, "plaza"), 4.0)
    ost = Street(d, [(float(canal_x(-40.0)) + CANAL_HALF + 14.0, -40.0), (145, -110), (195, -175), lift_court[::2]], 9.5,
                 name="Kesselweg", material="cobble_dark", ends=(None, lift_court[1]))
    d.nav_edge(lift_node, ost.nodes[-1], 3.0)
    gate_node, gate_court = undercity_gate(d, 155.0, -240.0, 0.0)
    unter = Street(d, [(185, -185), gate_court[::2]], 7.5, name="Unterstadtweg", material="cobble_dark")
    d.nav_edge(gate_node, unter.nodes[-1], 3.0)

    web_streets = []
    for sgn in (-1, 1):
        for oi, off in enumerate(range(95, 1050, 58)):
            pts = [
                (float(canal_x(z)) + sgn * (off + 32.0 * math.sin(z / 240.0 + oi * 0.65 * sgn)), float(z))
                for z in np.linspace(-1060.0, 1060.0, 24)
            ]
            web_streets += clipped_street(d, pts, 8.8 if oi % 3 == 0 else 7.2, f"Bahn_{sgn}_{oi}", _inside, material="cobble_dark", max_grade=0.09)

    for sgn in (-1, 1):
        for ci, z0 in enumerate(range(-972, 980, 72)):
            pts = []
            for k in range(10):
                t = k / 9.0
                x = float(canal_x(z0)) + sgn * (36.0 + t * 1120.0)
                z = z0 + sgn * t * 180.0 * (1 if ci % 2 == 0 else -0.65) + 24.0 * math.sin(t * math.pi * 1.5 + ci)
                pts.append((x, z))
            web_streets += clipped_street(d, pts, 8.2 if ci % 2 == 0 else 6.8, f"Haul_{sgn}_{ci}", _inside, material="cobble_dark", max_grade=0.09)

    for gx, gz in ((280, 45), (-390, 320), (-720, -180), (740, 380), (-820, 620), (820, -560)):
        _place_monument(d, "gasholder_frame", float(gx), float(gz), 0.3, pad_r=9.5)
    for sx, sz in ((-240, 85), (410, -150), (-680, 360), (680, -210)):
        _place_monument(d, "steam_hammer_gantry", float(sx), float(sz), 0.5, pad_r=7.5)
    for cx, cz in ((280, -95), (-410, -340), (420, 340), (-720, -740), (720, 740)):
        _place_monument(d, "cooling_tower_hyper", float(cx), float(cz), 0.0, pad_r=9.0)
    for mx, mz in ((-310, -340), (420, -360), (-780, -480), (780, 520)):
        _place_monument(d, "airship_mooring_mast", float(mx), float(mz), 0.3, pad_r=6.0)

    ind_pat = [
        (5, 4, 7, "soot", "factory", "stack"),
        (4, 4, 6, "brick", "workshop", None),
        (4, 4, 8, "soot", "warehouse", "stack"),
        (3, 4, 6, "brick", "home", None),
        (5, 4, 7, "soot", "factory", "stack"),
        (4, 3, 5, "brick", "tavern", None),
    ]
    core_streets = [kanal, ostkai, gleis, sued, ost, unter]
    ind_signs = ("fabric_red", "fabric_blue", "fabric_green")
    for idx, st in enumerate(core_streets + web_streets):
        for side in (1, -1):
            if (st is kanal and side < 0) or (st is ostkai and side > 0):
                continue
            pat = ind_pat if side > 0 else ind_pat[::-1]
            fill_row(d, st, side, 4.0, st.length - 4.0, pat, f"ind_{idx}_{'ab'[side < 0]}",
                     default_roof="flat" if idx % 2 == 0 else "gable",
                     awning=ind_signs[idx % 3] if idx % 2 == 0 else None,
                     sign=ind_signs[(idx + 1) % 3],
                     balconies=(idx % 3 == 0),
                     style_fn=_quarter_style, courtyards=True)

    for st in [kanal, ostkai] + web_streets[:12]:
        if st.length < 40.0:
            continue
        pm = st.point(st.length * 0.48)
        nx, nz = -pm[3][1], pm[3][0]
        half = st.width * 0.5 + 1.8
        skybridge(d, (pm[0] - nx * half, pm[2] - nz * half), (pm[0] + nx * half, pm[2] + nz * half), pm[1] + 9.4, style="soot", covered=True)

    all_streets = core_streets + web_streets
    for idx, st in enumerate(all_streets):
        lamps_along(d, st, 28.0 if idx < 18 else 46.0)
    for st in core_streets + web_streets[:16]:
        banners_along(d, st, 36.0)
        flora_along(d, st, ("planter_iron", "bush_moss"), spacing=28.0, start=12.0, both=False)
    for z in range(-960, 980, 140):
        cx = float(canal_x(z))
        d.prop("crane", cx + CANAL_HALF + 4.5, float(z), -math.pi / 2, CANAL_BANK, "solid")
        d.prop("dock_bollard_cluster", cx - CANAL_HALF - 4.0, float(z + 25), math.pi / 2, CANAL_BANK, "solid")
        d.prop("ship", cx, float(z + 40), 0.0, CANAL_WATER, "deco", scale=(0.65, 0.65, 0.65))
    for poly, py, _ in d.plazas:
        furnish_plaza_life(d, poly, py, theme="industrial")

    furnish_street_ambient(d, all_streets, theme="industrial", arch_every=82.0, accent_every=38.0)

    grove = ring_grove(0.0, 0.0, 120.0, 1220.0, 480, phase=0.5)
    place_grove(d, grove, ("tree_soot", "tree_soot", "conifer"), shrubs=("bush_moss", "planter_iron"))

    for k, (ax, az, ay) in enumerate((
        (-90, -110, 108), (180, 90, 118), (-460, -320, 126), (480, 340, 128),
        (-740, 520, 134), (760, -520, 132), (0, -780, 124),
    )):
        d.prop("airship", ax, az, k * 1.35, ay, "deco", scale=(1.15, 1.15, 1.15))

    d.spawn = (-170.0, works_y, 26.0)
    d.spawn_yaw = 0.0
    d.weld()
    plan.emit()
    return d
