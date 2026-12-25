"""Aprons, belts, gloves, neckwear and bags with the professions' gear. Run: python -I civil_gear.py"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from civil_kit import (FRONT, LOD_INFLATE, UP, Mesh, across, body_radius, both, box, buckle, cylinder, disc_studs, fitted,
                       grid_mesh, loft, math, merge, np, panel, pick, refined, revolve, ribbon, run, tube, unit)
from civil_torso import neck_ring

HIPS = ("pelvis", "spine")
TORSO_SOFT = ("pelvis", "spine", "chest", "neck", "shoulder")


def pad(place, half_w, half_h, depth, sides=16, square=4.0):
    """A soft-cornered bag body standing on place = (point, (across, up, outward))."""
    point, (side, up, normal) = place
    t = (np.arange(sides) + 0.5) * 2 * math.pi / sides
    c, s = np.cos(t), np.sin(t)
    flat = np.stack([np.sign(c) * np.abs(c) ** (2.0 / square), np.sign(s) * np.abs(s) ** (2.0 / square)], axis=1)
    rings = [point + side * (flat[:, :1] * half_w * k) + up * (flat[:, 1:] * half_h * k) + normal * (depth * d)
             for d, k in ((0.0, 0.86), (0.18, 1.0), (0.80, 0.98), (1.0, 0.82))]
    middle = point + normal * depth / 2
    return loft(rings, lambda p: p - middle, caps=(True, True))


def upright(g, y, angle, ease):
    point, (side, up, normal) = g.trunk().frame(y, angle, ease)
    return point, (side, up, normal)


def carried(g, lod, slot, shape):
    """Something hanging from belt or strap: follows the pelvis."""
    g.stiff(lod, slot, shape, "pelvis", ("pelvis",))


def apron_drape(g, lod, slot, top, hem, a_top, a_hem, eases, ny=(9, 4, 2), nx=(8, 4, 2)):
    rows = [(top, 0.0, a_top, eases[0]), (top - (top - hem) * 0.35, 0.0, (a_top + a_hem) / 2, eases[1]), (hem, 0.0, a_hem, eases[2])]
    grid, outward = g.drape(rows, pick(lod, *nx), pick(lod, *ny))
    g.hang(lod, slot, grid, outward, top, hem)
    return grid, outward


def apron_ties(g, lod, y, slot):
    band = g.trunk().band(lambda a: y, 0.030, 0.029, 0.005, pick(lod, 32, 16, 8))
    g.soft(lod, slot, band, HIPS)
    if lod == 0:
        trunk = g.trunk()
        knot = trunk.point(y, math.pi - 0.45, 0.044)
        g.soft(lod, slot, pad(trunk.frame(y, math.pi - 0.45, 0.034), 0.022, 0.018, 0.018, 8), HIPS)
        for dx in (-0.014, 0.022):
            g.soft(lod, slot, tube([knot, knot + np.array([dx, -0.07, -0.012]), knot + np.array([dx * 1.8, -0.15, -0.006])], (0.011, 0.003), 4), HIPS)


def flat_pocket(g, lod, grid, outward, top, hem, u, v, du, dv, slot, rim):
    from civil_coats import grid_patch
    sheet = grid_patch(grid, u, v, du, dv, outward, 0.008)
    g.hang_mesh(lod, slot, both(sheet), top, hem)
    edge = grid_patch(grid, u, v - dv / 2, du * 1.04, dv * 0.14, outward, 0.015, 3)
    g.hang_mesh(lod, rim, both(edge), top, hem)


def apron_leather(g, lod):
    fit = g.fit
    trunk = g.chest_trunk()
    waist = fit.waist - 0.015
    rows, cols = pick(lod, 9, 4, 2), pick(lod, 8, 4, 2)
    grid = []
    for y in np.linspace(fit.chest + 0.02, waist, rows + 1):
        half = float(np.interp(y, [waist, fit.waist + 0.10, fit.chest + 0.02], [0.90, 0.68, 0.52]))
        grid.append([trunk.point(y, a, 0.031 + LOD_INFLATE[lod]) for a in np.linspace(-half, half, cols + 1)])
    g.soft(lod, "PRIMARY", grid_mesh(grid, trunk.outward, 0.007, rimless=lod == 2), ("pelvis", "spine", "chest"))
    skirt, outward = apron_drape(g, lod, "PRIMARY", waist, 0.44 if g.female else 0.42, 1.05, 0.92, (0.031, 0.056, 0.085))
    apron_ties(g, lod, waist, "STRAP")
    body = g.body(TORSO_SOFT)
    guides = [(0.070, fit.chest + 0.015, 0.25), (0.085, fit.shoulder - 0.02, 0.20), (0.085, fit.shoulder + 0.04, 0.11), (0.050, fit.neck.top + 0.02, 0.02),
              (0.0, fit.neck.top + 0.015, 0.0)]
    points, normals = body.path(guides, 0.026 + LOD_INFLATE[lod], pick(lod, 4, 2, 1))
    g.soft(lod, "STRAP", both(ribbon(points, normals, 0.028, 0.005)), ("chest", "neck", "shoulder"))
    if lod == 2:
        return
    y = fit.waist + 0.10
    pocket = [[trunk.point(y + 0.05 - 0.10 * t, a, 0.040) for a in np.linspace(-0.34, 0.34, 5)] for t in (0.0, 0.5, 1.0)]
    g.soft(lod, "ACCENT", panel(pocket, 0.005, trunk.outward), ("spine", "chest"))
    g.soft(lod, "STRAP", tube(pocket[0], 0.005, 4), ("spine", "chest"))
    for line in (grid[0], [r[0] for r in grid], [r[-1] for r in grid]):
        g.soft(lod, "STRAP", tube(line, 0.0045, 4, caps=False), ("pelvis", "spine", "chest"))
    g.band_on(lod, "STRAP", skirt, outward, "bottom", 0.016, top=waist, hem=0.42)
    g.band_on(lod, "STRAP", skirt, outward, "last", 0.012, top=waist, hem=0.42)
    flat_pocket(g, lod, skirt, outward, waist, 0.42, 0.42, 0.40, 0.50, 0.24, "ACCENT", "STRAP")
    points = [trunk.point(fit.chest, a, 0.040) for a in (-0.42, 0.42)]
    g.soft(lod, "TRIM", disc_studs(points, [FRONT, FRONT], 0.014, 0.008, 8), ("chest",))
    if lod == 0:
        rag = [[trunk.point(waist - 0.015, -0.78, 0.040)], ]
        rag = [[g.trunk().point(waist - 0.015 - 0.26 * t, -0.80 + s * (0.10 + 0.10 * t) + 0.04 * math.sin(t * 5), 0.050 + 0.040 * t) for s in (-1.0, 0.0, 1.0)]
               for t in np.linspace(0, 1, 6)]
        g.soft(lod, "ACCENT", panel(rag, 0.005, g.trunk().outward), ("pelvis", "thigh"))


def apron_cloth(g, lod):
    fit = g.fit
    waist = fit.waist + 0.005
    skirt, outward = apron_drape(g, lod, "PRIMARY", waist, 0.40, 1.15, 0.92, (0.030, 0.060, 0.095), nx=(9, 5, 2))
    apron_ties(g, lod, waist, "ACCENT")
    if lod < 2:
        g.band_on(lod, "ACCENT", skirt, outward, "bottom", 0.028, top=waist, hem=0.40)
        flat_pocket(g, lod, skirt, outward, waist, 0.40, 0.47, 0.32, 0.36, 0.20, "PRIMARY", "ACCENT")
    if lod == 0:
        from civil_coats import grid_patch
        g.hang_mesh(lod, "ACCENT", grid_patch(skirt, 0.55, 0.74, 0.22, 0.14, outward, 0.008), waist, 0.40)


def belt_band(g, lod, y, width=0.048, slot="PRIMARY", ease=0.030, height=None):
    g.soft(lod, slot, g.trunk().band(height or (lambda a: y), width, ease, 0.005, pick(lod, 34, 20, 10)), ("pelvis", "spine", "thigh"))


def front_buckle(g, lod, y, angle=0.0, size=0.030, ease=0.037):
    g.soft(lod, "TRIM", buckle(g.trunk().frame(y, angle, ease), size * 1.15, size), HIPS)


def belt_plain(g, lod):
    y = g.fit.waist - 0.005
    belt_band(g, lod, y, 0.050)
    front_buckle(g, lod, y)
    if lod == 2:
        return
    trunk = g.trunk()
    tongue = [trunk.point(y - 0.004, a, 0.040) for a in (0.14, 0.30, 0.46)]
    g.soft(lod, "STRAP", tube(tongue, (0.017, 0.004), 4), HIPS)
    if lod == 0:
        points = [trunk.point(y, a, 0.036) for a in np.linspace(0.60, 2 * math.pi - 0.40, 16)]
        normals = [unit(p - np.array([0, p[1], trunk.centre[1]])) for p in points]
        g.soft(lod, "METAL", disc_studs(points, normals, 0.006, 0.004), HIPS)


def pouch(g, lod, y, angle, half_w, half_h, depth, slot="STRAP", flap="ACCENT", ease=0.036):
    point, axes = upright(g, y, angle, ease)
    carried(g, lod, slot, pad((point, axes), half_w, half_h, depth, pick(lod, 14, 8, 4)))
    if lod == 2:
        return
    side, up, normal = axes
    lid = pad((point + up * half_h * 0.55 + normal * depth * 0.95, axes), half_w * 1.04, half_h * 0.50, depth * 0.20, pick(lod, 14, 8, 4))
    carried(g, lod, flap, lid)
    if lod == 0:
        carried(g, lod, "TRIM", disc_studs([point + up * half_h * 0.30 + normal * depth * 1.18], [normal], 0.009, 0.006))
        carried(g, lod, "STRAP", box((point + up * (half_h + 0.012) + normal * 0.006, axes), (0.012, 0.020, 0.006), 0.2))


def belt_pouches(g, lod):
    fit = g.fit
    y = fit.waist - 0.005
    belt_band(g, lod, y, 0.046)
    front_buckle(g, lod, y)
    low = lambda a: fit.waist - 0.075 - 0.038 * math.sin(a)
    belt_band(g, lod, y, 0.036, "STRAP", 0.040, low)
    pouch(g, lod, fit.waist - 0.105, 0.90, 0.048, 0.056, 0.036, ease=0.044)
    pouch(g, lod, fit.waist - 0.105, -1.20, 0.058, 0.062, 0.042, ease=0.044)
    pouch(g, lod, fit.waist - 0.055, 2.55, 0.050, 0.046, 0.034)
    if lod < 2:
        front_buckle(g, lod, low(-0.4), -0.4, 0.022, 0.049)


def spanner(point, axes, length):
    side, up, normal = axes
    shaft = box((point, axes), (0.008, length / 2, 0.004))
    head = point + up * (length / 2 + 0.012)
    jaw = [box((head + side * s * 0.012 + up * 0.010, axes), (0.006, 0.016, 0.005), 0.2) for s in (-1, 1)]
    return merge(shaft, box((head - up * 0.004, axes), (0.018, 0.008, 0.005), 0.2), *jaw)


def belt_tools(g, lod):
    fit = g.fit
    y = fit.waist - 0.005
    belt_band(g, lod, y, 0.058)
    front_buckle(g, lod, y, 0.0, 0.034)
    pouch(g, lod, fit.waist - 0.085, 2.45, 0.052, 0.052, 0.036)
    point, axes = upright(g, fit.waist - 0.110, -1.05, 0.046)
    side, up, normal = axes
    carried(g, lod, "STRAP", pad((point, axes), 0.062, 0.062, 0.030, pick(lod, 12, 8, 4)))
    if lod < 2:
        for k, length in ((-1, 0.13), (1, 0.11)):
            carried(g, lod, "METAL", spanner(point + side * k * 0.028 + up * 0.050 + normal * 0.020, axes, length))
        hp, haxes = upright(g, fit.waist - 0.040, 1.30, 0.050)
        hs, hu, hn = haxes
        carried(g, lod, "STRAP", cylinder(hp - hu * 0.105, hu, 0.014, 0.19, pick(lod, 8, 5, 4)))
        carried(g, lod, "METAL", box((hp - hu * 0.0 + hn * 0.0, haxes), (0.052, 0.024, 0.022), 0.25))
        carried(g, lod, "TRIM", cylinder(hp - hu * 0.205, hu, 0.017, 0.022, pick(lod, 8, 5, 4)))
        rp, raxes = upright(g, fit.waist - 0.085, 0.72, 0.048)
        carried(g, lod, "ACCENT", pad((rp, raxes), 0.038, 0.050, 0.024, pick(lod, 12, 8, 4)))
        for k in (-1, 1):
            carried(g, lod, "METAL", cylinder(rp + raxes[0] * k * 0.014 + raxes[1] * 0.070 + raxes[2] * 0.012, raxes[1], 0.007, 0.070, 5))
            carried(g, lod, "TRIM", cylinder(rp + raxes[0] * k * 0.014 + raxes[1] * 0.110 + raxes[2] * 0.012, raxes[1], 0.011, 0.020, 5))


def glove_shell(g, lod, start, key, ease, targets):
    shell = g.shell(key, {"forearm": [across(g.ref, "forearm_l", "hand_l", start, False)], "hand": []}, lambda p, base: np.where(base == "hand", 0.0032, ease), smooth=4)
    g.soft(lod, "PRIMARY", g.shaped(shell, lod, targets, 0.0025), ("forearm", "hand"))


def knuckles(g, lod):
    if lod:
        return
    fore = g.fore(14)
    g.pair(lod, "STRAP", fore.plate([(1.02, 0.008, 0.9, 2.3), (1.14, 0.009, 0.9, 2.3)], 0.004), "hand", ("hand", "forearm"))


def gloves_leather(g, lod):
    glove_shell(g, lod, 0.90, "glove", 0.012, (2600, 900, 210))
    if lod < 2:
        fore = g.fore(pick(lod, 16, 9, 6))
        g.pair(lod, "STRAP", fore.tube([(0.76, 0.028), (0.93, 0.016)]), "forearm", ("forearm", "hand"))
        g.pair(lod, "ACCENT", fore.band(0.93, 0.018, 0.017, 0.005), "forearm", ("forearm", "hand"))
        if lod == 0:
            g.pair(lod, "TRIM", disc_studs([fore.frame(0.90, 1.6, 0.026)[0]], [fore.frame(0.90, 1.6, 0.026)[1][2]], 0.008, 0.005), "forearm", ("forearm",))
    knuckles(g, lod)


def gloves_long(g, lod):
    glove_shell(g, lod, 0.86, "glove_long", 0.012, (2200, 760, 170))
    fore = g.fore(pick(lod, 16, 9, 6))
    stations = [(0.34, 0.030), (0.38, 0.034), (0.62, 0.027), (0.90, 0.018)]
    outer = fore.tube(stations if lod < 2 else [stations[0], stations[-1]])
    g.pair(lod, "PRIMARY", outer, "forearm", ("forearm", "upperarm"))
    if lod < 2:
        g.pair(lod, "ACCENT", fore.band(0.355, 0.024, 0.033, 0.006), "forearm", ("forearm",))
        for t in (0.55, 0.78):
            g.pair(lod, "STRAP", fore.band(t, 0.022, 0.031 - 0.014 * (t - 0.5), 0.005), "forearm", ("forearm",))
            if lod == 0:
                point, axes = fore.frame(t, 1.6, 0.040 - 0.014 * (t - 0.5))
                g.pair(lod, "TRIM", buckle((point, axes), 0.012, 0.012), "forearm", ("forearm",))
    knuckles(g, lod)


def throat(g):
    hole = g.fit.neck
    return hole.top - hole.tilt * hole.radii[1] - 0.008


def neck_band(g, lod, slot, grow, radius, drop=0.0, wobble=0.0, region=("neck", "chest", "shoulder")):
    n = pick(lod, 24, 13, 7)
    half = [neck_ring(g, g.fit.neck, a, grow, drop + wobble * math.sin(a * 3.0)) for a in np.linspace(0.0, math.pi, n // 2 + 1)]
    line = half + [p * np.array([-1.0, 1.0, 1.0]) for p in half[-2:0:-1]]
    g.soft(lod, slot, tube(line, radius, pick(lod, 6, 4, 3), closed=True), region)


def fall(g, lod, slot, top, bottom, widths, lift, cols=4, ripple=0.004, offset=0.0, rows=8):
    """A cloth falling down the chest; widths = half widths from top to bottom."""
    body = g.body(TORSO_SOFT)
    n, m = pick(lod, rows, rows // 2, 2), pick(lod, cols, max(2, cols // 2), 2)
    grid = []
    for t in np.linspace(0.0, 1.0, n + 1):
        y = top + (bottom - top) * t
        half = float(np.interp(t, np.linspace(0, 1, len(widths)), widths))
        row = []
        for s in np.linspace(-1.0, 1.0, m + 1):
            fold = ripple * math.cos(s * math.pi * 1.5) * min(t * 3.0, 1.0)
            row.append(body.front(offset + s * half, y, lift + fold + LOD_INFLATE[lod])[0])
        grid.append(row)
    g.soft(lod, slot, grid_mesh(grid, lambda p: np.tile(FRONT, (len(p), 1)), 0.005, rimless=lod == 2), ("neck", "chest", "spine"))
    return grid


def cravat(g, lod):
    top = throat(g)
    neck_band(g, lod, "PRIMARY", 0.004, (0.006, 0.013), 0.004)
    body = g.body(TORSO_SOFT)
    point, normal = body.front(0.0, top - 0.012, 0.022)
    g.soft(lod, "PRIMARY", pad((point - normal * 0.006, (np.array([1.0, 0, 0]), UP, FRONT)), 0.028, 0.022, 0.022, pick(lod, 12, 8, 5), 2.5), ("neck", "chest"))
    fall(g, lod, "PRIMARY", top - 0.02, top - 0.15, [0.020, 0.052, 0.040], 0.024, ripple=0.006)
    fall(g, lod, "PRIMARY", top - 0.02, top - 0.10, [0.018, 0.044, 0.028], 0.033, ripple=0.005)
    if lod < 2:
        g.soft(lod, "TRIM", disc_studs([point + FRONT * 0.020], [FRONT], 0.010, 0.007, 8), ("neck", "chest"))


def scarf_wrap(g, lod):
    top = throat(g)
    neck_band(g, lod, "PRIMARY", 0.020, 0.021, 0.018, 0.006)
    neck_band(g, lod, "PRIMARY", 0.024, 0.020, -0.012, -0.007)
    if lod < 2:
        neck_band(g, lod, "PRIMARY", 0.046, 0.018, 0.050, 0.010)
    end = fall(g, lod, "PRIMARY", top - 0.015, g.fit.waist + 0.17, [0.032, 0.038, 0.042], 0.038, offset=0.062, ripple=0.008, rows=10)
    fall(g, lod, "PRIMARY", top - 0.02, g.fit.chest - 0.02, [0.030, 0.034], 0.030, offset=-0.040, ripple=0.006, rows=6)
    if lod < 2:
        last = np.array(end[-1])
        for p in last[::pick(lod, 1, 1, 1)]:
            g.soft(lod, "ACCENT", tube([p, p + np.array([0.0, -0.035, 0.004])], 0.004, 3), ("chest", "spine"))
        g.soft(lod, "ACCENT", tube([p + FRONT * 0.004 for p in end[-2]], (0.006, 0.003), 4), ("chest", "spine"))


def neckerchief(g, lod):
    top = throat(g)
    neck_band(g, lod, "PRIMARY", 0.010, (0.013, 0.014), 0.006, 0.003)
    fall(g, lod, "PRIMARY", top - 0.008, top - 0.135, [0.080, 0.060, 0.026, 0.002], 0.023, cols=6, ripple=0.006, rows=7)
    if lod < 2:
        body = g.body(TORSO_SOFT)
        point, _ = body.front(0.0, top - 0.010, 0.030)
        g.soft(lod, "PRIMARY", pad((point - FRONT * 0.008, (np.array([1.0, 0, 0]), UP, FRONT)), 0.022, 0.017, 0.018, pick(lod, 10, 7, 4), 2.5), ("neck", "chest"))


def respirator(g, lod):
    body = g.body(TORSO_SOFT)
    y = g.fit.chest + 0.055
    point, _ = body.front(0.0, y, 0.026)
    axes = (np.array([1.0, 0, 0]), UP, FRONT)
    g.stiff(lod, "PRIMARY", pad((point, axes), 0.046, 0.040, 0.046, pick(lod, 14, 9, 6), 2.6), "chest", ("chest", "neck"))
    for side in (-1.0, 1.0):
        centre = point + np.array([side * 0.052, -0.008, 0.030])
        axis = unit(np.array([side * 0.55, -0.10, 0.85]))
        g.stiff(lod, "METAL", cylinder(centre, axis, 0.028, 0.040, pick(lod, 12, 8, 5), 0.006), "chest", ("chest", "neck"))
        if lod < 2:
            g.stiff(lod, "TRIM", cylinder(centre + axis * 0.022, axis, 0.022, 0.008, pick(lod, 12, 8, 5)), "chest", ("chest", "neck"))
    if lod < 2:
        g.stiff(lod, "TRIM", cylinder(point + FRONT * 0.048 - UP * 0.008, FRONT, 0.018, 0.012, pick(lod, 10, 7, 5)), "chest", ("chest", "neck"))
    if lod == 0:
        for k in (-1, 0, 1):
            g.stiff(lod, "METAL", box((point + FRONT * 0.052 - UP * 0.008 + UP * 0.008 * k, axes), (0.013, 0.0022, 0.002)), "chest", ("chest", "neck"))
    for side in (-1.0, 1.0):
        guides = [(side * 0.045, y + 0.02, 0.19), (side * 0.070, g.fit.neck.top - 0.035, 0.15), (side * 0.085, g.fit.neck.top + 0.005, 0.07),
                  (side * 0.030, g.fit.neck.top + 0.03, 0.0)]
        points, normals = body.path(guides, 0.024, pick(lod, 3, 2, 1))
        points[0] = point + np.array([side * 0.040, 0.018, 0.020])
        g.soft(lod, "STRAP", ribbon(points, normals, 0.014, 0.004), ("chest", "neck", "shoulder"))


def sling(g, lod, side, hip_y, hip_angle, width=0.034, slot="STRAP", lift=0.032):
    """A strap from one shoulder (side +1 left) across chest and back to the other hip."""
    fit = g.fit
    body = g.body(("pelvis", "spine", "chest", "neck", "shoulder"))
    hip = g.trunk().point(hip_y, hip_angle, 0.045)
    front = [tuple(hip), (-side * 0.105, fit.waist + 0.03, 0.19), (-side * 0.030, fit.waist + 0.14, 0.21), (side * 0.055, fit.chest + 0.02, 0.23),
             (side * 0.105, fit.shoulder - 0.02, 0.17)]
    back = [(side * 0.105, fit.shoulder - 0.02, 0.17), (side * 0.110, fit.shoulder + 0.05, 0.07), (side * 0.095, fit.shoulder - 0.03, -0.06),
            (side * 0.020, fit.chest - 0.06, -0.10), (-side * 0.080, fit.waist + 0.08, -0.08), tuple(hip)]
    for half in (front, back):
        points, normals = body.path(half, lift + LOD_INFLATE[lod], pick(lod, 4, 2, 1), soften=2)
        g.soft(lod, slot, ribbon(points, normals, width, 0.005), TORSO_SOFT)
    if lod == 0:
        point, normal = body.nearest((side * 0.045, fit.chest, 0.23), lift + 0.008)
        along = unit(np.array([side * 0.6, 1.0, 0.0]))
        g.soft(lod, "TRIM", buckle((point, (unit(np.cross(along, normal)), along, normal)), 0.022, 0.020), ("chest", "spine"))


def bag_at(g, lod, side, y, angle_size, half_w, half_h, depth, ease, slot="PRIMARY", flap="PRIMARY"):
    angle = -side * angle_size
    point, axes = upright(g, y, angle, ease)
    carried(g, lod, slot, pad((point, axes), half_w, half_h, depth, pick(lod, 18, 10, 5)))
    across_, up, normal = axes
    if lod < 2:
        lid = pad((point + up * half_h * 0.42 + normal * depth * 0.96, axes), half_w * 1.05, half_h * 0.62, depth * 0.16, pick(lod, 18, 10, 5), 5.0)
        carried(g, lod, flap, lid)
        top = pad((point + up * (half_h - 0.008), (across_, -normal, up)), half_w * 0.96, depth * 0.45, 0.018, pick(lod, 14, 8, 4))
        top = Mesh(top.v + normal * depth * 0.5, top.f)
        carried(g, lod, flap, top)
    if lod == 0:
        for k in (-0.55, 0.55):
            base = point + across_ * half_w * k + normal * depth * 1.16
            carried(g, lod, "STRAP", box((base + up * half_h * 0.20, axes), (0.011, half_h * 0.45, 0.004), 0.2))
            carried(g, lod, "TRIM", buckle((base - up * half_h * 0.05 + normal * 0.008, axes), 0.015, 0.014))
        for k in (-1, 1):
            carried(g, lod, "TRIM", disc_studs([point + across_ * k * half_w * 0.85 + up * (half_h - 0.02) + normal * (depth + 0.002)], [normal], 0.008, 0.005))
    return point, axes


def satchel(g, lod):
    y = g.fit.waist - 0.085
    sling(g, lod, 1.0, g.fit.waist - 0.03, -1.15)
    bag_at(g, lod, 1.0, y, 1.10, 0.095, 0.080, 0.050, 0.050, "PRIMARY", "ACCENT")


def shoulder_bag(g, lod):
    y = g.fit.waist - 0.120
    sling(g, lod, -1.0, g.fit.waist - 0.05, 1.15, 0.048, "ACCENT")
    point, axes = bag_at(g, lod, -1.0, y, 1.10, 0.130, 0.105, 0.070, 0.050, "PRIMARY", "PRIMARY")
    across_, up, normal = axes
    if lod < 2:
        carried(g, lod, "ACCENT", box((point + across_ * 0.055 - up * 0.040 + normal * 0.068, axes), (0.040, 0.038, 0.004)))
        for k, dx in ((0, -0.060), (1, -0.020)):
            roll = point + across_ * dx + up * 0.125 + normal * (0.026 + 0.020 * k)
            carried(g, lod, "ACCENT", cylinder(roll, unit(up + across_ * 0.15 * (k * 2 - 1)), 0.017, 0.11, pick(lod, 8, 5, 4)))


def woven(centre, radius, height, sides):
    profile = [(radius * 0.99, radius * 0.72, height), (radius * 1.08, radius * 0.80, height + 0.006), (radius * 1.02, radius * 0.76, height - 0.012),
               (radius * 0.94, radius * 0.69, height * 0.45), (radius * 0.80, radius * 0.56, 0.006), (radius * 0.70, radius * 0.48, 0.0), (0.0, 0.0, 0.0)]
    shape = revolve([(rx, rz, centre[1] + y) for rx, rz, y in profile], centre[2], sides, centre[0])
    inner = revolve([(radius * 0.90, radius * 0.66, centre[1] + height), (radius * 0.80, radius * 0.56, centre[1] + height * 0.55), (0.0, 0.0, centre[1] + height * 0.50)],
                    centre[2], sides, centre[0])
    return merge(shape, Mesh(inner.v, inner.f[:, ::-1]))


def basket(g, lod):
    fit = g.fit
    point, _ = upright(g, fit.waist - 0.20, -0.95, 0.120)
    centre = np.array([point[0], fit.waist - 0.27, point[2] + 0.02])
    radius, height = 0.125, 0.135
    carried(g, lod, "PRIMARY", woven(centre, radius, height, pick(lod, 20, 11, 6)))
    if lod < 2:
        for share, grow in ((0.30, 0.90), (0.56, 0.97), (0.82, 1.025)):
            line = [centre + np.array([radius * grow * math.sin(a), height * share, radius * grow * 0.72 * math.cos(a)]) for a in np.arange(pick(lod, 20, 11, 6)) * 2 * math.pi / pick(lod, 20, 11, 6)]
            carried(g, lod, "ACCENT", tube(line, 0.006, 4, closed=True))
    handle = [centre + np.array([0.0, height + 0.11 * math.sin(a), radius * 0.74 * math.cos(a)]) for a in np.linspace(0.0, math.pi, pick(lod, 11, 7, 4))]
    carried(g, lod, "PRIMARY", tube(handle, 0.008, pick(lod, 5, 4, 3)))
    if lod < 2:
        for dx, dz, r in ((-0.035, -0.025, 0.040), (0.035, 0.015, 0.045), (-0.005, 0.040, 0.034)):
            top = centre + np.array([dx, height * 0.82, dz])
            carried(g, lod, "ACCENT" if dx > 0 else "METAL", pad((top, (np.array([1.0, 0, 0]), np.array([0, 0, 1.0]), UP)), r, r, 0.035, pick(lod, 10, 6, 4), 2.0))
    sling(g, lod, 1.0, fit.waist - 0.02, -0.95, 0.024, "STRAP", 0.031)
    hook = g.trunk().point(fit.waist - 0.02, -0.95, 0.048)
    g.stiff(lod, "STRAP", tube([hook, centre + np.array([0.0, height + 0.108, 0.0])], (0.010, 0.003), 4), "pelvis", ("pelvis",))


def rope_coil(g, lod):
    fit = g.fit
    body = g.body(("pelvis", "spine", "chest", "neck", "shoulder"))
    guides = [(0.115, fit.shoulder + 0.055, 0.075), (0.125, fit.shoulder - 0.03, 0.18), (0.060, fit.chest - 0.03, 0.23), (-0.060, fit.waist + 0.10, 0.20),
              (-0.175, fit.waist - 0.02, 0.09), (-0.155, fit.waist + 0.01, -0.04), (-0.050, fit.waist + 0.13, -0.09), (0.060, fit.chest + 0.01, -0.09),
              (0.115, fit.shoulder + 0.0, -0.04), (0.115, fit.shoulder + 0.055, 0.075)]
    strands = pick(lod, ((0.0, 0.034), (-0.030, 0.038), (0.030, 0.038), (-0.012, 0.062), (0.022, 0.060)), ((0.0, 0.036), (-0.030, 0.042), (0.028, 0.050)), ((0.0, 0.045),))
    for k, (shift, lift) in enumerate(strands):
        moved = [(x + shift * 0.9, y + shift * 0.45, z) for x, y, z in guides]
        points, _ = body.path(moved, lift + 0.004 * (k % 2), pick(lod, 3, 2, 1), soften=2)
        g.soft(lod, "PRIMARY", tube(points[:-1], 0.0135 if lod < 2 else 0.038, pick(lod, 5, 4, 3), closed=True), TORSO_SOFT)
    if lod < 2:
        for x, y, z in ((0.120, fit.shoulder + 0.0, 0.16), (-0.115, fit.waist + 0.050, 0.17)):
            point, normal = body.nearest((x, y, z), 0.050)
            along = unit(np.array([0.55, 0.85, 0.0]))
            sideways = unit(np.cross(normal, along))
            wrap = [point + sideways * 0.052 * math.cos(a) + normal * 0.030 * math.sin(a) for a in np.arange(10) * 2 * math.pi / 10]
            g.soft(lod, "STRAP", tube(wrap, 0.010, 4, closed=True), TORSO_SOFT)


def lantern(g, lod):
    fit = g.fit
    point, axes = upright(g, fit.waist - 0.20, 0.95, 0.092)
    sides = pick(lod, 10, 7, 4)
    carried(g, lod, "GLOW", cylinder(point, UP, 0.036, 0.095, sides))
    for dy, r, h in ((-0.057, 0.048, 0.022), (0.057, 0.047, 0.020)):
        carried(g, lod, "PRIMARY", cylinder(point + UP * dy, UP, r, h, sides, 0.006))
    carried(g, lod, "PRIMARY", loft([[point + UP * (0.067 + h) + np.array([r * math.sin(a), 0, r * math.cos(a)]) for a in np.arange(sides) * 2 * math.pi / sides]
                                      for r, h in ((0.040, 0.0), (0.012, 0.030))], lambda p: p - point, caps=(False, True)))
    if lod < 2:
        for a in np.arange(4) * math.pi / 2 + math.pi / 4:
            offset = np.array([0.040 * math.sin(a), 0, 0.040 * math.cos(a)])
            carried(g, lod, "TRIM", tube([point - UP * 0.050 + offset, point + UP * 0.050 + offset], 0.0045, 4))
        ring = [point + UP * (0.118 + 0.022 * math.sin(a)) + FRONT * 0.022 * math.cos(a) for a in np.arange(10) * 2 * math.pi / 10]
        carried(g, lod, "TRIM", tube(ring, 0.004, 4, closed=True))
    hook = g.trunk().point(fit.waist - 0.01, 0.95, 0.042)
    carried(g, lod, "STRAP", tube([hook, (hook + point + UP * 0.13) / 2 + g.trunk().frame(fit.waist, 0.95, 0.0)[1][2] * 0.02, point + UP * 0.135], (0.010, 0.003), 4))


def evac_pack(g, lod):
    fit = g.fit
    trunk = g.chest_trunk()
    y = fit.chest - 0.10
    back = min(trunk.point(h, math.pi, 0.0)[2] for h in (fit.chest, fit.chest - 0.08, fit.waist + 0.05))
    base = np.array([0.0, y, back - 0.028])
    axes = (np.array([-1.0, 0, 0]), UP, -FRONT)
    stiff = lambda slot, shape: g.stiff(lod, slot, shape, "chest", ("chest", "spine"))
    stiff("PRIMARY", pad((base, axes), 0.160, 0.185, 0.150, pick(lod, 20, 11, 6)))
    stiff("ACCENT", cylinder(base + np.array([0.0, 0.235, -0.070]), (1, 0, 0), 0.062, 0.40, pick(lod, 12, 8, 5), 0.012))
    if lod < 2:
        stiff("ACCENT", pad((base + np.array([0.0, 0.085, -0.146]), axes), 0.150, 0.095, 0.026, pick(lod, 20, 11, 6), 5.0))
        stiff("PRIMARY", pad((base + np.array([0.0, -0.075, -0.148]), axes), 0.105, 0.075, 0.040, pick(lod, 16, 9, 5)))
        for side in (-1.0, 1.0):
            stiff("PRIMARY", pad((base + np.array([side * 0.155, -0.070, -0.075]), (np.array([0, 0, side]), UP, np.array([side, 0, 0]))), 0.055, 0.085, 0.040, pick(lod, 14, 8, 4)))
        for x in (-0.11, 0.11):
            loop = [base + np.array([x, 0.235 + 0.068 * math.cos(a), -0.070 + 0.068 * math.sin(a)]) for a in np.arange(12) * 2 * math.pi / 12]
            stiff("STRAP", tube(loop, (0.012, 0.004), 4, closed=True))
        stiff("METAL", cylinder(base + np.array([0.195, -0.165, -0.085]), UP, 0.035, 0.062, pick(lod, 10, 7, 4)))
    if lod == 0:
        for x in (-0.07, 0.07):
            stiff("STRAP", box((base + np.array([x, 0.02, -0.176]), axes), (0.012, 0.070, 0.004)))
            stiff("TRIM", buckle((base + np.array([x, -0.02, -0.184]), axes), 0.018, 0.017))
    body = g.body(("pelvis", "spine", "chest", "neck", "shoulder"))
    guides = [(0.135, fit.chest - 0.12, 0.10), (0.125, fit.chest, 0.21), (0.110, fit.shoulder - 0.03, 0.17), (0.105, fit.shoulder + 0.05, 0.08),
              (0.095, fit.shoulder - 0.01, -0.05), (0.09, fit.chest + 0.02, -0.09)]
    points, normals = body.path(guides, 0.034 + LOD_INFLATE[lod], pick(lod, 4, 2, 1), soften=2)
    g.soft(lod, "STRAP", both(ribbon(points, normals, 0.040, 0.006)), TORSO_SOFT)
    if lod < 2:
        chest_strap = [body.front(x, fit.chest - 0.01, 0.038)[0] for x in np.linspace(-0.11, 0.11, 7)]
        g.soft(lod, "STRAP", tube(chest_strap, (0.012, 0.004), 4), ("chest",))
        g.soft(lod, "TRIM", buckle((body.front(0.0, fit.chest - 0.01, 0.046)[0], (np.array([1.0, 0, 0]), UP, FRONT)), 0.022, 0.018), ("chest",))


def rescue_kit(g, lod):
    fit = g.fit
    sling(g, lod, -1.0, fit.waist - 0.04, 1.15, 0.040)
    point, axes = bag_at(g, lod, -1.0, fit.waist - 0.110, 1.10, 0.100, 0.085, 0.072, 0.052, "PRIMARY", "PRIMARY")
    across_, up, normal = axes
    face = point + normal * 0.090
    carried(g, lod, "ACCENT", box((face - up * 0.004, axes), (0.014, 0.045, 0.004)))
    carried(g, lod, "ACCENT", box((face - up * 0.004, axes), (0.045, 0.014, 0.0045)))
    carried(g, lod, "ACCENT", cylinder(point + up * 0.118 + normal * 0.036, across_, 0.030, 0.17, pick(lod, 10, 7, 4), 0.006))
    if lod < 2:
        for k in (-0.55, 0.55):
            loop = [point + up * (0.118 + 0.035 * math.cos(a)) + normal * (0.036 + 0.035 * math.sin(a)) + across_ * 0.085 * k for a in np.arange(10) * 2 * math.pi / 10]
            carried(g, lod, "STRAP", tube(loop, 0.006, 4, closed=True))
        coil_centre = g.trunk().point(fit.waist - 0.11, -1.25, 0.062)
        _, (side, _, out) = g.trunk().frame(fit.waist - 0.11, -1.25, 0.0)
        for k in range(pick(lod, 3, 2, 0)):
            loop = [coil_centre + side * (0.058 - 0.006 * k) * math.cos(a) + UP * (0.085 - 0.008 * k) * math.sin(a) + out * 0.014 * k for a in np.arange(14) * 2 * math.pi / 14]
            carried(g, lod, "METAL", tube(loop, 0.008, 4, closed=True))


PIECES = {"apron_leather": apron_leather, "apron_cloth": apron_cloth, "belt_plain": belt_plain, "belt_pouches": belt_pouches,
          "belt_tools": belt_tools, "gloves_leather": gloves_leather, "gloves_long": gloves_long, "cravat": cravat,
          "scarf_wrap": scarf_wrap, "neckerchief": neckerchief, "respirator": respirator, "satchel": satchel,
          "shoulder_bag": shoulder_bag, "basket": basket, "rope_coil": rope_coil, "lantern": lantern, "evac_pack": evac_pack,
          "rescue_kit": rescue_kit}

if __name__ == "__main__":
    run(PIECES)
