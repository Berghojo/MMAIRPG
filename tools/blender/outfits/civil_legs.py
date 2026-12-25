"""Trousers, breeches, skirts and overalls, and the footwear: tall and work boots, shoes and foot wraps. Skirts keep a
slit at the back middle for the ratfolk's tail. Run: python -I civil_legs.py"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from civil_kit import (FRONT, LOD_INFLATE, UP, across, body_radius, both, box, buckle, disc_studs, fitted, grid_mesh,
                       keep_below, loft, math, merge, np, panel, pick, ribbon, run, tube)
from set_schuetze import shoe_shapes

LEG_REGION = ("pelvis", "spine", "thigh", "shin")
SKIRT_SLIT = (0.020, 0.045)


def legs_shell(g, key, ankle, ease, top=None):
    fit = g.fit
    top = top or fit.waist + 0.010
    cuts = [keep_below(top)]
    return g.shell(key, {"spine": cuts, "pelvis": cuts, "thigh": [], "shin": [across(g.ref, "shin_l", "foot_l", ankle)]}, ease)


def heights(table):
    ys, values = zip(*sorted(table))
    return lambda p, base: np.interp(p[:, 1], ys, values)


def waistband(g, lod, slot="PRIMARY", ease=0.015, width=0.048):
    band = g.trunk().band(lambda a: g.fit.waist - 0.008, width, ease + 0.002, 0.004, pick(lod, 32, 18, 8))
    g.soft(lod, slot, band, ("pelvis", "spine"))


def fly(g, lod, lift=0.011):
    if lod == 2:
        return
    trunk = g.trunk()
    line = [trunk.point(y, 0.0, lift) for y in np.linspace(g.fit.waist - 0.03, g.fit.waist - 0.17, 5)]
    g.soft(lod, "STRAP", tube(line, (0.004, 0.0022), 4), ("pelvis",))
    point, _ = trunk.frame(g.fit.waist - 0.008, 0.0, lift + 0.010)
    g.soft(lod, "TRIM", disc_studs([point], [FRONT], 0.011, 0.006), ("pelvis",))


def hip_pockets(g, lod, slot="ACCENT", lift=0.011):
    if lod == 2:
        return
    trunk = g.trunk()
    slant = [trunk.point(g.fit.waist - 0.03 - 0.085 * t, 0.62 + 0.42 * t, lift) for t in np.linspace(0, 1, pick(lod, 5, 3, 0))]
    g.soft(lod, slot, both(tube(slant, (0.004, 0.002), 4)), ("pelvis",))
    w, h = 0.085, 0.085
    y = g.fit.waist - 0.085
    grid = [[trunk.point(y + h / 2 - h * t, math.pi - 0.62 + s * 0.30, lift + 0.002) for s in (-1, 0, 1)] for t in (0.0, 0.5, 1.0)]
    g.soft(lod, "PRIMARY", both(panel(grid, 0.005, trunk.outward)), ("pelvis", "thigh"))


def leg_patch(g, lod, limb, t0, t1, a0, a1, ease, slot, sides="both", thick=0.005):
    if lod == 2:
        return
    shape = limb.plate([(t0, ease, a0, a1), ((t0 + t1) / 2, ease + 0.002, a0, a1), (t1, ease, a0, a1)], thick)
    g.soft(lod, slot, both(shape) if sides == "both" else shape, ("thigh", "shin"))


def side_pocket(g, lod, t, ease, slot="PRIMARY"):
    if lod == 2:
        return
    thigh = g.thigh(16)
    point, axes = thigh.frame(t, 1.45, ease)
    down = -axes[1] if axes[1][1] > 0 else axes[1]
    place = (point, (axes[0], -down, axes[2]))
    g.pair(lod, slot, box(place, (0.050, 0.062, 0.012), 0.12), "thigh", ("thigh",))
    flap = box((point - down * 0.050 + axes[2] * 0.028, place[1]), (0.054, 0.022, 0.006), 0.2)
    g.pair(lod, "ACCENT", flap, "thigh", ("thigh",))
    if lod == 0:
        g.pair(lod, "METAL", disc_studs([point - down * 0.040 + axes[2] * 0.040], [axes[2]], 0.008, 0.005), "thigh", ("thigh",))


TROUSER_TARGETS = (2300, 700, 180)


def trousers_straight(g, lod):
    shell = legs_shell(g, "straight", 0.94, heights([(0.1, 0.014), (0.45, 0.012), (0.6, 0.009), (0.9, 0.007), (1.2, 0.006)]))
    g.soft(lod, "PRIMARY", g.shaped(shell, lod, TROUSER_TARGETS), LEG_REGION)
    waistband(g, lod)
    fly(g, lod)
    hip_pockets(g, lod)
    if lod < 2:
        g.pair(lod, "PRIMARY", g.shin(pick(lod, 16, 9, 0)).band(0.90, 0.040, 0.014, 0.006), "shin", ("shin",))


def trousers_cargo(g, lod):
    shell = legs_shell(g, "cargo", 0.90, heights([(0.1, 0.020), (0.22, 0.020), (0.35, 0.017), (0.6, 0.014), (0.85, 0.010), (1.2, 0.006)]))
    g.soft(lod, "PRIMARY", g.shaped(shell, lod, TROUSER_TARGETS), LEG_REGION)
    waistband(g, lod)
    fly(g, lod)
    hip_pockets(g, lod)
    side_pocket(g, lod, 0.62, 0.010)
    leg_patch(g, lod, g.shin(14), -0.02, 0.18, -0.75, 0.75, 0.019, "ACCENT")
    if lod < 2:
        g.pair(lod, "ACCENT", g.shin(pick(lod, 16, 9, 0)).band(0.87, 0.045, 0.021, 0.006), "shin", ("shin",))


def breeches_puffed(g, lod):
    gather = 0.30
    upper = g.shell("puffed", {"spine": [keep_below(g.fit.waist + 0.01)], "pelvis": [keep_below(g.fit.waist + 0.01)], "thigh": [],
                               "shin": [across(g.ref, "shin_l", "foot_l", gather)]},
                    heights([(0.3, 0.010), (0.40, 0.022), (0.48, 0.046), (0.58, 0.044), (0.75, 0.028), (0.90, 0.014), (1.2, 0.006)]), 40)
    g.soft(lod, "PRIMARY", g.shaped(upper, lod, (1800, 560, 150)), LEG_REGION)
    lower = g.shell("stocking", {"shin": [across(g.ref, "shin_l", "foot_l", gather - 0.06, False), across(g.ref, "shin_l", "foot_l", 0.94)]},
                    lambda p, base: 0.007, 10)
    g.soft(lod, "ACCENT", g.shaped(lower, lod, (600, 200, 60)), ("shin",))
    waistband(g, lod, "STRAP")
    fly(g, lod)
    shin = g.shin(pick(lod, 16, 9, 6))
    if lod < 2:
        g.pair(lod, "STRAP", shin.band(gather - 0.015, 0.040, 0.018, 0.007), "shin", ("shin",))
        g.pair(lod, "TRIM", buckle(shin.frame(gather - 0.015, 1.2, 0.028), 0.016, 0.016), "shin", ("shin",))
    leg_patch(g, lod, g.thigh(16), 0.55, 0.80, -0.55, 0.45, 0.036, "ACCENT", "left")


def skirt_tier(g, lod, slot, top, hem, ease_top, ease_hem, pleats, a1=math.pi, shape=None, trim=None, nx=(20, 11, 5), ny=(11, 5, 2), count=17):
    mid = (top + hem) / 2
    rows = [(top, 0.0, a1, ease_top), (top - (top - hem) * 0.18, 0.0, a1, ease_top + 0.010), (mid, 0.0, a1, (ease_top + ease_hem) * 0.5),
            (hem, 0.0, a1, ease_hem)]
    grid, outward = g.drape(rows, pick(lod, *nx), pick(lod, *ny), SKIRT_SLIT, pleats if lod < 2 else 0.0, count, hem=shape)
    g.hang(lod, slot, grid, outward, top, hem)
    if trim and lod < 2:
        g.band_on(lod, trim, grid, outward, "bottom", 0.024, top=top, hem=hem)
    return grid, outward


def skirt_long(g, lod):
    top = g.fit.waist + 0.012
    skirt_tier(g, lod, "PRIMARY", top, 0.14, 0.009, 0.100, 0.012, trim="ACCENT", nx=(26, 13, 5), ny=(14, 6, 2))
    waistband(g, lod, "ACCENT", 0.018, 0.055)


def skirt_layered(g, lod):
    top = g.fit.waist + 0.012
    skirt_tier(g, lod, "ACCENT", top, 0.15, 0.007, 0.080, 0.009, nx=(20, 10, 4), ny=(11, 5, 2))
    skirt_tier(g, lod, "PRIMARY", top, 0.44, 0.013, 0.082, 0.009, shape=lambda a: -0.10 * math.cos(a * 2.0) ** 2 + 0.02, trim="TRIM",
               nx=(20, 10, 5), ny=(8, 4, 2), count=13)
    skirt_tier(g, lod, "PRIMARY", top, 0.72, 0.019, 0.050, 0.004, shape=lambda a: -0.13 * max(0.0, math.cos(a - 0.6)) ** 2, trim="TRIM",
               nx=(14, 8, 4), ny=(5, 3, 1), count=11)
    waistband(g, lod, "STRAP", 0.030, 0.055)


def bib(g, lod, lift):
    fit = g.fit
    trunk = g.chest_trunk()
    low, high = fit.waist - 0.01, fit.chest + 0.005
    rows, cols = pick(lod, 8, 4, 2), pick(lod, 8, 4, 2)
    grid = [[trunk.point(y, a, lift + LOD_INFLATE[lod]) for a in np.linspace(-1.0, 1.0, cols + 1) * (0.56 + 0.10 * (fit.chest - y) / 0.3)]
            for y in np.linspace(high, low, rows + 1)]
    g.soft(lod, "PRIMARY", grid_mesh(grid, trunk.outward, 0.006, rimless=lod == 2), ("pelvis", "spine", "chest"))
    if lod == 2:
        return
    g.soft(lod, "ACCENT", tube([row[0] for row in grid], 0.004, 4), ("pelvis", "spine", "chest"))
    g.soft(lod, "ACCENT", tube([row[-1] for row in grid], 0.004, 4), ("pelvis", "spine", "chest"))
    g.soft(lod, "ACCENT", tube(grid[0], 0.005, 4), ("chest",))
    y = fit.chest - 0.085
    pocket_grid = [[trunk.point(y + 0.045 - 0.09 * t, a, lift + 0.008) for a in (-0.30, -0.10, 0.10, 0.30)] for t in (0.0, 0.5, 1.0)]
    g.soft(lod, "PRIMARY", panel(pocket_grid, 0.004, trunk.outward), ("spine", "chest"))
    g.soft(lod, "ACCENT", tube(pocket_grid[0], 0.004, 4), ("spine", "chest"))


def suspenders(g, lod, lift=0.017, slot="STRAP", width=0.034):
    fit = g.fit
    body = g.body(("pelvis", "spine", "chest", "neck", "shoulder"))
    guides = [(0.072, fit.chest - 0.01, 0.30), (0.090, fit.shoulder - 0.055, 0.24), (0.102, fit.shoulder + 0.015, 0.14),
              (0.100, fit.shoulder + 0.035, 0.07), (0.085, fit.shoulder - 0.02, -0.04), (0.035, fit.chest - 0.03, -0.09),
              (0.040, fit.waist + 0.01, -0.06)]
    points, normals = body.path(guides, lift + LOD_INFLATE[lod], pick(lod, 4, 2, 1))
    g.soft(lod, slot, both(ribbon(points, normals, width, 0.004)), ("pelvis", "spine", "chest", "neck", "shoulder"))
    if lod < 2:
        point = points[0] + normals[0] * 0.008
        g.soft(lod, "TRIM", both(buckle((point, (np.array([1.0, 0, 0]), UP, normals[0])), 0.022, 0.018)), ("chest",))


def overalls(g, lod):
    shell = legs_shell(g, "overalls", 0.90, heights([(0.1, 0.019), (0.25, 0.022), (0.45, 0.015), (0.6, 0.013), (0.9, 0.008), (1.2, 0.007)]))
    g.soft(lod, "PRIMARY", g.shaped(shell, lod, (2000, 620, 140)), LEG_REGION)
    waistband(g, lod, "PRIMARY", 0.016, 0.055)
    bib(g, lod, 0.015)
    suspenders(g, lod)
    hip_pockets(g, lod, lift=0.016)
    side_pocket(g, lod, 0.66, 0.008)
    leg_patch(g, lod, g.thigh(16), 0.72, 0.94, -0.6, 0.5, 0.012, "ACCENT", "left")
    leg_patch(g, lod, g.shin(14), 0.08, 0.30, -0.7, 0.7, 0.020, "ACCENT", "left")
    if lod < 2:
        g.pair(lod, "PRIMARY", g.shin(pick(lod, 16, 9, 0)).band(0.87, 0.050, 0.020, 0.007), "shin", ("shin",))


def feet(g, lod, slot="PRIMARY", sole="STRAP", sole_grow=1.0, cap=True):
    """Upper, sole and toe cap round both feet."""
    upper, base, toe = g.cached("shoes", lambda: shoe_shapes(g.ref))
    if sole_grow != 1.0:
        centre = base.v.mean(axis=0)
        base = type(base)((base.v - centre) * np.array([sole_grow, 1.0, sole_grow]) + centre, base.f)
    g.pair(lod, slot, upper, "foot", ("foot",))
    g.pair(lod, sole, base, "foot", ("foot",))
    if cap and lod < 2:
        g.pair(lod, sole, toe, "foot", ("foot",))


def shaft(g, lod, stations, slot="PRIMARY"):
    shin = g.shin(pick(lod, 16, 9, 6))
    if lod == 2:
        stations = [(t, ease + 0.012) for t, ease in (stations[0], stations[len(stations) // 2], stations[-1])]
    g.soft(lod, slot, both(shin.tube(stations)), ("shin", "foot"))


def straps(g, lod, at, ease, width=0.028, slot="STRAP", buckles=True):
    if lod == 2:
        return
    shin = g.shin(pick(lod, 16, 9, 0))
    for t in at:
        g.soft(lod, slot, both(shin.band(t, width, ease, 0.006)), ("shin", "foot"))
        if buckles:
            g.soft(lod, "TRIM", both(buckle(shin.frame(t, 0.55, ease + 0.008), 0.017, 0.017)), ("shin", "foot"))


def boots_tall(g, lod):
    feet(g, lod)
    shaft(g, lod, [(0.13, 0.029), (0.24, 0.028), (0.36, 0.029), (0.52, 0.027), (0.72, 0.024), (0.90, 0.019), (1.03, 0.012)])
    if lod < 2:
        g.pair(lod, "ACCENT", g.shin(pick(lod, 16, 9, 0)).tube([(0.11, 0.018), (0.10, 0.033), (0.22, 0.036), (0.23, 0.020)], tilt=0.014), "shin", ("shin",))
    straps(g, lod, (0.38, 0.80), 0.028)
    if lod == 0:
        shin = g.shin(16)
        line = [shin.frame(t, 0.0, 0.028)[0] for t in np.linspace(0.25, 0.92, 8)]
        g.soft(lod, "STRAP", both(tube(line, 0.0035, 4)), ("shin", "foot"))


def boots_work(g, lod):
    feet(g, lod, sole_grow=1.07)
    shaft(g, lod, [(0.60, 0.020), (0.72, 0.024), (0.90, 0.021), (1.03, 0.012)])
    if lod < 2:
        shin = g.shin(pick(lod, 16, 9, 0))
        g.pair(lod, "STRAP", shin.band(0.61, 0.030, 0.022, 0.009), "shin", ("shin",))
    straps(g, lod, (0.84,), 0.025, 0.034)
    if lod == 0:
        shin = g.shin(16)
        for t in (0.68, 0.73, 0.78):
            lace = [shin.frame(t + 0.015 * (k % 2), a, 0.029)[0] for k, a in enumerate((-0.32, 0.0, 0.32))]
            g.soft(lod, "ACCENT", both(tube(lace, 0.003, 4)), ("shin", "foot"))


def shoes(g, lod):
    feet(g, lod, cap=False)
    shaft(g, lod, [(0.91, 0.010), (0.96, 0.013), (1.03, 0.010)])
    if lod < 2:
        upper, _, _ = g.cached("shoes", lambda: shoe_shapes(g.ref))
        foot = g.ref.p[g.ref.left & (g.ref.base == "foot")]
        x, z = foot[:, 0].mean(), foot[:, 2].min() + (foot[:, 2].max() - foot[:, 2].min()) * 0.55
        top = upper.v[np.abs(upper.v[:, 2] - z) < 0.03][:, 1].max()
        place = (np.array([x, top + 0.002, z]), (np.array([1.0, 0, 0]), np.array([0, 0, 1.0]), UP))
        g.pair(lod, "TRIM", buckle(place, 0.022, 0.020), "foot", ("foot",))
        strap = tube([(x - 0.045, top - 0.022, z), (x - 0.025, top + 0.002, z), (x + 0.025, top + 0.002, z), (x + 0.045, top - 0.022, z)], (0.010, 0.003), 4)
        g.pair(lod, "STRAP", strap, "foot", ("foot",))


def wraps(g, lod):
    """Cloth wound round foot and shin."""
    upper, base, _ = g.cached("shoes", lambda: shoe_shapes(g.ref))
    g.pair(lod, "PRIMARY", upper, "foot", ("foot",))
    g.pair(lod, "STRAP", base, "foot", ("foot",))
    shaft(g, lod, [(0.55, 0.014), (0.80, 0.016), (1.03, 0.011)])
    if lod < 2:
        shin = g.shin(pick(lod, 14, 8, 0))
        for k, t in enumerate(np.linspace(0.57, 0.95, pick(lod, 6, 4, 0))):
            g.soft(lod, "ACCENT" if k % 3 == 1 else "PRIMARY", both(shin.band(t, 0.038, 0.017 + 0.002 * (k % 2), 0.004, tilt=0.018 * (-1) ** k)), ("shin", "foot"))
        g.pair(lod, "STRAP", shin.band(0.57, 0.012, 0.023, 0.006), "shin", ("shin",))


PIECES = {"trousers_straight": trousers_straight, "trousers_cargo": trousers_cargo, "breeches_puffed": breeches_puffed,
          "skirt_long": skirt_long, "skirt_layered": skirt_layered, "overalls": overalls, "boots_tall": boots_tall,
          "boots_work": boots_work, "shoes": shoes, "wraps": wraps}

if __name__ == "__main__":
    run(PIECES)
