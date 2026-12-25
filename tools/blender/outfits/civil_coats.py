"""Jackets, long coats, the cleric's robe and the travel cloak. Coats keep a slit at the back middle from the belt
line down (the ratfolk's tail). Run: python -I civil_coats.py"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from civil_kit import (FRONT, LOD_INFLATE, UP, Mesh, body_radius, both, disc_studs, grid_mesh, loft, math, merge, np,
                       panel, pick, refined, run, tube)
from civil_torso import (buttons, cuffs, facing, fold_collar, full_surface, opened, pocket, stand_collar, top_shell)
from set_kit import embroidery

TOP_REGION = ("pelvis", "spine", "chest", "neck", "shoulder", "upperarm", "forearm")
JACKET_TARGETS = (1500, 450, 110)
COAT_TARGETS = (1800, 420, 100)
SLIT = (0.020, 0.045)


def body_part(g, lod, key, hem, half=None, slot="PRIMARY", sleeve_to=0.93, neck=None, targets=JACKET_TARGETS, ease=0.023,
              arm_ease=0.018, open_below=10.0):
    """The coat's body and sleeves; returns the closed surface to lay details on."""
    shell = top_shell(g, key, neck or g.fit.neck, hem, sleeve_to, ease, arm_ease)
    surface = full_surface(g, key, shell)
    if half:
        shell = g.cached(("open", key), lambda: opened(shell, half, g.chest_trunk().centre[1], open_below))
    g.soft(lod, slot, g.shaped(shell, lod, targets), TOP_REGION)
    return surface


def opening(g, top_half, waist_half):
    top = g.fit.neck.top - 0.07
    return lambda y: float(np.interp(y, [g.fit.waist - 0.1, g.fit.waist + 0.08, g.fit.chest, top], [waist_half, waist_half * 0.7, (top_half + waist_half) / 2, top_half]))


def lapels(g, lod, surface, half, slot, width, top, bottom, piping=None, lift=0.006):
    def breadth(t):
        return width * float(np.interp(t, [0.0, 0.12, 0.2, 0.3, 1.0], [0.6, 1.25, 0.8, 1.0, 0.15]))

    if lod < 2:
        facing(g, lod, surface, slot, lambda y: half(y) - 0.002, breadth, top, bottom, lift, 14, 0.005, piping=piping)


def grid_patch(grid, u, v, du, dv, outward, lift=0.006, cells=2):
    """A patch at (across u, down v) of a draped grid, both in 0..1."""
    g = np.asarray(grid, float)
    rows, cols = g.shape[0] - 1, g.shape[1] - 1

    def at(a, b):
        x, y = np.clip(a, 0, 1) * cols, np.clip(b, 0, 1) * rows
        i, j = min(int(x), cols - 1), min(int(y), rows - 1)
        s, t = x - i, y - j
        return (g[j, i] * (1 - s) + g[j, i + 1] * s) * (1 - t) + (g[j + 1, i] * (1 - s) + g[j + 1, i + 1] * s) * t

    sheet = np.array([[at(u + du * (a - 0.5), v + dv * (b - 0.5)) for a in np.linspace(0, 1, cells + 1)] for b in np.linspace(0, 1, cells + 1)])
    push = np.stack([outward(row) for row in sheet])
    push /= np.maximum(np.linalg.norm(push, axis=2, keepdims=True), 1e-9)
    return panel(sheet + push * lift, 0.004, outward)


def tails(g, lod, hem, front_angles, slot="PRIMARY", ease=0.028, flare=0.075, trim=None, ragged=0.0, slit=SLIT, top=None,
          pleats=0.0, nx=(12, 7, 3), ny=(10, 5, 2)):
    """The skirt of a coat from the waist down: front_angles = (at the waist, at the hem) is where it opens in front."""
    top = top or g.fit.waist + 0.025
    knee = (top + hem) / 2
    a0, a1 = front_angles
    if g.female:
        ease, flare = ease + 0.012, flare + 0.012
    rows = [(top, a0, math.pi, ease), (top - (top - hem) * 0.25, a0 + (a1 - a0) * 0.25, math.pi, ease + flare * 0.25),
            (knee, a0 + (a1 - a0) * 0.55, math.pi, ease + flare * 0.55), (hem, a1, math.pi, ease + flare)]
    rip = None
    if ragged:
        rip = lambda a: ragged * math.sin(a * 11.0) * math.sin(a * 5.0 + 1.0)
    grid, outward = g.drape(rows, pick(lod, *nx) * (2 if ragged and lod == 0 else 1), pick(lod, *ny), slit, pleats, hem=rip)
    g.hang(lod, slot, grid, outward, top, hem)
    if trim and lod < 2:
        g.band_on(lod, trim, grid, outward, "bottom", 0.020, top=top, hem=hem)
        g.band_on(lod, trim, grid, outward, "first", 0.018, top=top, hem=hem)
    return grid, outward, top, hem


def jacket_short(g, lod):
    fit = g.fit
    half = opening(g, 0.070, 0.050)
    hem = fit.waist - (0.02 if g.female else 0.055)
    surface = body_part(g, lod, "jacket_short", hem, half, neck=fit.open_neck)
    fold_collar(g, lod, surface, fit.open_neck, "PRIMARY", gap=0.75, stand=0.022, fold=0.042, lift=0.010, piping="ACCENT")
    lapels(g, lod, surface, half, "ACCENT", 0.050, fit.neck.top - 0.075, fit.waist + 0.06)
    for x, y in ((0.110, fit.waist + 0.055),):
        pocket(g, lod, surface, "PRIMARY", x, y, 0.085, 0.060, 0.002, flap="ACCENT")
    buttons(g, lod, surface, "TRIM", (-0.085, 0.085), (fit.waist + 0.10, fit.chest - 0.09, fit.chest - 0.02), 0.012, 0.011)
    cuffs(g, lod, "ACCENT", 0.88, 0.052, 0.020)


def jacket_work(g, lod):
    fit = g.fit
    hem = fit.waist - 0.085
    surface = body_part(g, lod, "jacket_work", hem, neck=fit.neck)
    fold_collar(g, lod, surface, fit.neck, "ACCENT", gap=0.18, stand=0.024, fold=0.040, lift=0.010)
    if lod < 2:
        facing(g, lod, surface, "STRAP", lambda y: 0.0, lambda t: 0.016, fit.neck.top - 0.07, hem + 0.012, 0.005, 10, 0.004)
    buttons(g, lod, surface, "METAL", (0.0,), np.linspace(fit.neck.top - 0.10, fit.waist, 5), 0.012, 0.010)
    pocket(g, lod, surface, "PRIMARY", 0.090, fit.chest - 0.03, 0.085, 0.085, 0.004, flap="ACCENT", button="METAL")
    pocket(g, lod, surface, "PRIMARY", 0.095, fit.waist - 0.010, 0.095, 0.095, 0.004, flap="ACCENT")
    if lod < 2:
        band = g.trunk().band(lambda a: hem + 0.022, 0.042, 0.022, 0.006, pick(lod, 30, 16, 0))
        g.soft(lod, "ACCENT", band, ("pelvis", "spine"))
    cuffs(g, lod, "ACCENT", 0.89, 0.050, 0.020)
    fore = g.fore(pick(lod, 14, 8, 6))
    if lod < 2:
        g.pair(lod, "STRAP", fore.plate([(-0.10, 0.021, 2.2, 4.1), (0.04, 0.024, 2.0, 4.3), (0.18, 0.021, 2.2, 4.1)], 0.004), "forearm", ("forearm", "upperarm"))


def coat_long(g, lod):
    fit = g.fit
    half = opening(g, 0.085, 0.055)
    surface = body_part(g, lod, "coat_long", fit.waist - 0.03, half, targets=COAT_TARGETS)
    stand_collar(g, lod, fit.neck, "PRIMARY", gap=0.85, height=0.060, flare=0.028, piping="TRIM")
    lapels(g, lod, surface, half, "PRIMARY", 0.066, fit.neck.top - 0.075, fit.waist + 0.04, piping="TRIM", lift=0.010)
    tails(g, lod, 0.40 if g.female else 0.38, (0.24, 0.62), trim="TRIM", flare=0.095 if g.female else 0.075)
    buttons(g, lod, surface, "TRIM", (-0.125, 0.125), (fit.waist + 0.07, fit.waist + 0.15), 0.012, 0.012)
    pocket(g, lod, surface, "PRIMARY", 0.115, fit.waist + 0.035, 0.080, 0.022, 0.006, flap="TRIM")
    cuffs(g, lod, "PRIMARY", 0.86, 0.085, 0.022)
    cuffs(g, lod, "TRIM", 0.80, 0.012, 0.028)
    if lod == 0:
        g.soft(lod, "TRIM", disc_studs(*zip(surface.front(0.14, fit.chest + 0.06, 0.020)), 0.016, 0.008, 8), ("chest",))


def coat_frock(g, lod):
    fit = g.fit
    half = opening(g, 0.070, 0.028)
    surface = body_part(g, lod, "coat_frock", fit.waist - 0.03, half, targets=COAT_TARGETS)
    fold_collar(g, lod, surface, fit.neck, "ACCENT", gap=0.80, stand=0.028, fold=0.038, lift=0.010, piping="TRIM")
    lapels(g, lod, surface, half, "ACCENT", 0.058, fit.neck.top - 0.075, fit.waist + 0.12, piping="TRIM", lift=0.010)
    grid, outward, top, hem = tails(g, lod, 0.50, (0.08, 1.15), trim="TRIM", flare=0.09 if g.female else 0.055)
    buttons(g, lod, surface, "TRIM", (-0.070, 0.070), np.linspace(fit.waist + 0.03, fit.chest - 0.05, 4), 0.012, 0.011)
    cuffs(g, lod, "ACCENT", 0.85, 0.080, 0.022)
    if lod == 0:
        scrolls = [[(0.06, 0.95), (0.16, 0.82), (0.32, 0.84), (0.30, 0.91), (0.22, 0.89)], [(0.06, 0.82), (0.05, 0.66), (0.14, 0.62), (0.16, 0.70)],
                   [(0.20, 0.96), (0.40, 0.93), (0.52, 0.97)]]
        g.hang_mesh(lod, "TRIM", both(embroidery(grid, scrolls, 0.014, outward, 0.006)), top, hem)
    if lod < 2:
        g.soft(lod, "TRIM", g.trunk().band(lambda a: fit.waist + 0.03, 0.016, 0.022, 0.006, pick(lod, 30, 16, 0)), ("pelvis", "spine"))


def coat_patched(g, lod):
    fit = g.fit
    half = opening(g, 0.050, 0.028)
    hem_top = fit.waist - 0.03
    surface = body_part(g, lod, "coat_patched", hem_top, half, targets=COAT_TARGETS, ease=0.024, arm_ease=0.020)
    fold_collar(g, lod, surface, fit.neck, "PRIMARY", gap=0.55, stand=0.020, fold=0.060, tip=0.035, lift=0.012)
    grid, outward, top, hem = tails(g, lod, 0.46, (0.10, 0.34), trim=None, ragged=0.028, flare=0.065)
    buttons(g, lod, surface, "METAL", (0.058,), np.linspace(fit.waist + 0.05, fit.chest, 4), 0.012, 0.012)
    pocket(g, lod, surface, "PRIMARY", 0.100, fit.waist + 0.015, 0.100, 0.085, 0.006, flap="PRIMARY")
    if lod < 2:
        g.soft(lod, "ACCENT", surface.patch(-0.095, fit.chest - 0.01, 0.07, 0.085, 0.006 + LOD_INFLATE[lod], 1, 2), ("chest", "spine"))
        g.soft(lod, "STRAP", surface.patch(0.085, fit.waist + 0.13, 0.055, 0.05, 0.006 + LOD_INFLATE[lod], 1, 1, back=True), ("chest", "spine"))
        for u, v, du, dv, slot, side in ((0.30, 0.55, 0.26, 0.18, "ACCENT", 1.0), (0.55, 0.30, 0.18, 0.13, "STRAP", -1.0), (0.72, 0.74, 0.22, 0.14, "ACCENT", -1.0)):
            patch = grid_patch(grid, u, v, du, dv, outward)
            g.hang_mesh(lod, slot, patch if side > 0 else patch.mirrored(), top, hem)
    fore = g.fore(pick(lod, 14, 8, 6))
    if lod < 2:
        g.pair(lod, "PRIMARY", merge(fore.band(0.86, 0.06, 0.022, 0.010), fore.band(0.70, 0.03, 0.020, 0.008)), "forearm", ("forearm", "upperarm"))
        g.stiff(lod, "ACCENT", fore.plate([(0.15, 0.026, 0.4, 2.0), (0.40, 0.025, 0.4, 2.0)], 0.004), "forearm_l", ("forearm",))


def epaulettes(g, lod):
    if lod == 2:
        return
    body = g.body(("spine", "chest", "shoulder", "upperarm"))
    guides = [(0.10, g.fit.shoulder + 0.06, 0.07), (0.145, g.fit.shoulder + 0.035, 0.075), (0.19, g.fit.shoulder + 0.0, 0.078)]
    points, normals = body.path(guides, 0.030, pick(lod, 3, 1, 1))
    from civil_kit import ribbon
    g.soft(lod, "ACCENT", both(ribbon(points, normals, 0.055, 0.008)), ("chest", "shoulder", "upperarm"))
    if lod == 0:
        g.soft(lod, "TRIM", both(disc_studs([points[-1] + normals[-1] * 0.006], [normals[-1]], 0.026, 0.010, 8)), ("shoulder", "upperarm"))


def coat_uniform(g, lod):
    fit = g.fit
    half = opening(g, 0.045, 0.008)
    surface = body_part(g, lod, "coat_uniform", fit.waist - 0.03, half, targets=COAT_TARGETS)
    fold_collar(g, lod, surface, fit.neck, "PRIMARY", gap=0.45, stand=0.040, fold=0.034, lift=0.010, piping="TRIM")
    lapels(g, lod, surface, half, "PRIMARY", 0.050, fit.neck.top - 0.075, fit.chest - 0.07, piping="TRIM", lift=0.010)
    tails(g, lod, 0.52, (0.03, 0.30), trim="TRIM", flare=0.070 if g.female else 0.050)
    buttons(g, lod, surface, "TRIM", (-0.062, 0.062), np.linspace(fit.waist + 0.03, fit.chest + 0.02, 4), 0.014, 0.012)
    epaulettes(g, lod)
    cuffs(g, lod, "PRIMARY", 0.85, 0.075, 0.022)
    cuffs(g, lod, "TRIM", 0.80, 0.014, 0.028)
    if lod < 2:
        g.soft(lod, "STRAP", g.trunk().band(lambda a: fit.waist + 0.035, 0.036, 0.024, 0.006, pick(lod, 30, 16, 0)), ("pelvis", "spine"))


def coat_lab(g, lod):
    fit = g.fit
    half = opening(g, 0.062, 0.022)
    surface = body_part(g, lod, "coat_lab", fit.waist - 0.03, half, targets=COAT_TARGETS)
    fold_collar(g, lod, surface, fit.neck, "PRIMARY", gap=0.70, stand=0.030, fold=0.040, lift=0.010, piping="ACCENT")
    lapels(g, lod, surface, half, "PRIMARY", 0.056, fit.neck.top - 0.075, fit.waist + 0.10, piping="ACCENT", lift=0.010)
    grid, outward, top, hem = tails(g, lod, 0.34, (0.09, 0.45), trim="ACCENT", flare=0.085 if g.female else 0.060)
    buttons(g, lod, surface, "TRIM", (0.052,), np.linspace(fit.waist + 0.02, fit.chest - 0.06, 3), 0.012, 0.012)
    pocket(g, lod, surface, "PRIMARY", 0.100, fit.chest - 0.01, 0.075, 0.075, 0.005)
    if lod < 2:
        g.hang_mesh(lod, "PRIMARY", both(grid_patch(grid, 0.36, 0.26, 0.30, 0.17, outward, 0.007)), top, hem)
        g.hang_mesh(lod, "ACCENT", both(grid_patch(grid, 0.36, 0.185, 0.32, 0.025, outward, 0.012)), top, hem)
    if lod == 0:
        scrolls = [[(0.05, 0.96), (0.10, 0.80), (0.26, 0.74), (0.30, 0.82), (0.20, 0.84)], [(0.10, 0.80), (0.07, 0.62), (0.16, 0.57), (0.18, 0.66)],
                   [(0.10, 0.95), (0.30, 0.90), (0.36, 0.95)]]
        g.hang_mesh(lod, "ACCENT", both(embroidery(grid, scrolls, 0.015, outward, 0.006)), top, hem)
    cuffs(g, lod, "PRIMARY", 0.85, 0.085, 0.022)
    cuffs(g, lod, "ACCENT", 0.81, 0.010, 0.029)


def bell_sleeve(g, lod):
    fore = g.fore(pick(lod, 16, 9, 6))
    stations = pick(lod, [(0.02, 0.020), (0.30, 0.022), (0.55, 0.034), (0.80, 0.052), (0.98, 0.066)], [(0.02, 0.020), (0.55, 0.034), (0.98, 0.066)],
                    [(0.02, 0.022), (0.98, 0.064)])
    outer = fore.tube(stations)
    shape = outer
    if lod < 2:
        inner = fore.tube([(t, e - 0.007) for t, e in stations])
        shape = merge(outer, Mesh(inner.v, inner.f[:, ::-1]))
    g.pair(lod, "PRIMARY", shape, "forearm", ("forearm", "upperarm"))
    cuffs(g, lod, "ACCENT", 0.96, 0.030, 0.064)


def robe_cleric(g, lod):
    fit = g.fit
    surface = body_part(g, lod, "robe_cleric", fit.waist - 0.03, sleeve_to=-0.96, targets=COAT_TARGETS)
    bell_sleeve(g, lod)
    stand_collar(g, lod, fit.neck, "PRIMARY", gap=0.14, height=0.040, flare=0.008, piping="TRIM")
    hem = 0.16
    tails(g, lod, hem, (0.0, 0.0), flare=0.095, trim="TRIM", pleats=0.010 if lod < 2 else 0.0, nx=(14, 8, 3), ny=(12, 6, 3))
    if lod < 2:
        facing(g, lod, surface, "ACCENT", lambda y: 0.034, lambda t: 0.048, fit.neck.top - 0.085, fit.waist, 0.006, 8, 0.004, piping="TRIM")
    stole, outward = g.drape([(fit.waist + 0.02, 0.17, 0.42, 0.040), (0.80, 0.12, 0.34, 0.068), (0.40, 0.09, 0.27, 0.118)], pick(lod, 3, 2, 1), pick(lod, 8, 4, 2))
    g.hang(lod, "ACCENT", stole, outward, fit.waist + 0.02, 0.40)
    if lod < 2:
        g.band_on(lod, "TRIM", stole, outward, "bottom", 0.040, top=fit.waist, hem=0.40, lift=0.006)
        band = g.trunk().band(lambda a: fit.waist + 0.01, 0.050, 0.034, 0.006, pick(lod, 30, 16, 0))
        g.soft(lod, "STRAP", band, ("pelvis", "spine"))
    if lod == 0:
        point, _ = surface.front(0.0, fit.chest, 0.016)
        cross = merge(*[tube([point + a, point + b], 0.006, 4) for a, b in ((UP * 0.038, -UP * 0.052), (np.array([-0.026, 0.012, 0]), np.array([0.026, 0.012, 0])))])
        g.soft(lod, "TRIM", cross, ("chest",))
        chain = [surface.front(x, y, 0.014)[0] for x, y in ((0.075, fit.neck.top - 0.085), (0.045, fit.chest + 0.07), (0.0, fit.chest + 0.038))]
        g.soft(lod, "TRIM", both(tube(refined(chain, 3), 0.003, 4)), ("chest",))


def capelet(g, lod, slot="PRIMARY"):
    """A short cape over both shoulders, open in front."""
    fit = g.fit
    centre = np.array([0.0, fit.neck.centre[1]])
    cols = pick(lod, 24, 13, 6)
    angles = np.linspace(0.30, math.pi, cols + 1)
    bones = ("spine", "chest", "neck", "shoulder", "upperarm")
    levels = [(fit.neck.top + 0.025, 0.006), (fit.neck.top - 0.015, 0.024), (fit.shoulder + 0.012, 0.040), (fit.shoulder - 0.045, 0.040),
              (fit.shoulder - 0.110, 0.045), (fit.shoulder - 0.170, 0.050)]
    levels = pick(lod, levels, levels[::2] + levels[-1:], [levels[0], levels[2], levels[-1]])
    widest = np.zeros(len(angles))
    grid = []
    for k, (y, ease) in enumerate(levels):
        here = body_radius(g.ref, min(y, fit.neck.top + 0.02), bones, centre, angles)
        widest = np.maximum(widest, here)
        r = widest + ease
        if k == 0:
            r = np.full(len(angles), 0.082)
        yy = np.full(len(angles), y) - (0.050 * (k / (len(levels) - 1)) ** 2) * np.maximum(-np.cos(angles), 0)
        grid.append(np.stack([r * np.sin(angles), yy, centre[1] + r * np.cos(angles)], axis=1))
    outward = lambda p: np.stack([p[:, 0], np.full(len(p), 0.05), p[:, 2] - centre[1]], axis=1)
    g.soft(lod, slot, both(grid_mesh(grid, outward, 0.006, rimless=lod == 2)), ("chest", "neck", "shoulder", "upperarm"))
    if lod == 0:
        edge = np.array(grid[-1])
        g.soft(lod, "ACCENT", both(tube(edge, 0.005, 4)), ("chest", "shoulder", "upperarm"))
    return grid


def cloak_travel(g, lod):
    fit = g.fit
    front = capelet(g, lod)
    top = fit.shoulder - 0.09
    cols = pick(lod, 16, 9, 4)
    rows = pick(lod, 14, 7, 3)
    centre = g.trunk().centre
    levels = [top, fit.chest - 0.06, fit.waist + 0.02, 0.75, 0.34]
    start = [1.55, 1.80, 1.60, 1.55, 1.45]
    ease = [0.040, 0.060, 0.085, 0.115, 0.170]
    widest = np.zeros(cols + 1)
    grid = []
    for k in range(rows + 1):
        y = top + (levels[-1] - top) * k / rows
        a0 = float(np.interp(-y, [-v for v in levels], start))
        lift = float(np.interp(-y, [-v for v in levels], ease))
        half = float(np.interp(-y, [-top, -(fit.waist + 0.03), -(fit.waist - 0.12), -0.34], [0.0, 0.0, 0.03, 0.046]))
        here = body_radius(g.ref, max(y, 0.4), ("pelvis", "spine", "chest", "thigh", "shin"), centre, np.linspace(a0, math.pi, cols + 1))
        widest = np.maximum(widest, here)
        angles = np.linspace(a0, math.pi - math.asin(min(0.9, half / (widest[-1] + lift))), cols + 1)
        fold = 0.016 * min(k / rows * 2.5, 1.0) * np.cos(np.arange(cols + 1) * math.pi / 2.0)
        r = widest + lift + fold
        x = r * np.sin(angles)
        x[np.abs(angles - math.pi) < 1e-6] = 0.0
        grid.append(np.stack([x, np.full(cols + 1, y), centre[1] + r * np.cos(angles)], axis=1))
    grid = np.array(grid)
    outward = g.trunk().outward
    shape = grid_mesh(grid, outward, 0.006, rimless=lod == 2)
    g.part(lod, "cloak", "PRIMARY", both(shape), ("pelvis", "spine", "chest"), anchor="pelvis",
           anchor_curve=[(levels[-1], 0.75), (fit.waist, 0.25), (fit.waist + 0.15, 0.0)])
    if lod < 2:
        edge = merge(tube(grid[-1], 0.006, 4, caps=False), tube(grid[:, 0], 0.006, 4, caps=False))
        g.part(lod, "cloak_edge", "ACCENT", both(edge), ("pelvis", "spine", "chest"), anchor="pelvis",
               anchor_curve=[(levels[-1], 0.75), (fit.waist, 0.25), (fit.waist + 0.15, 0.0)])
    if lod < 2:
        clasp = np.array(front[2][0]), np.array(front[3][0])
        body = g.body()
        left = body.nearest(clasp[1], 0.040)[0]
        mid = body.front(0.0, fit.shoulder - 0.075, 0.042)[0]
        g.soft(lod, "STRAP", both(tube([left, (left + mid) / 2 - UP * 0.012, mid - UP * 0.016], 0.006, 4)), ("chest",))
        g.soft(lod, "TRIM", both(disc_studs([left + FRONT * 0.004], [FRONT], 0.020, 0.010, 8)), ("chest", "shoulder"))


PIECES = {"jacket_short": jacket_short, "jacket_work": jacket_work, "coat_long": coat_long, "coat_frock": coat_frock,
          "coat_patched": coat_patched, "coat_uniform": coat_uniform, "coat_lab": coat_lab, "robe_cleric": robe_cleric,
          "cloak_travel": cloak_travel}

if __name__ == "__main__":
    run(PIECES)
