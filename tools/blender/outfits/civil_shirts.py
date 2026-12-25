"""Shirts and waistcoats of the townsfolk: plain, rolled and striped shirts, the high-necked blouse, two dress
waistcoats and the leather work vest. Run: python -I civil_shirts.py"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from civil_kit import FRONT, LOD_INFLATE, both, disc_studs, grid_mesh, math, merge, np, panel, pick, ribbon, run, tube
from civil_torso import (buttons, cuffs, facing, fold_collar, full_surface, pocket, stand_collar, striped,
                         top_shell)

SHIRT_TARGETS = (1500, 420, 130)
SHIRT_REGION = ("pelvis", "spine", "chest", "neck", "shoulder", "upperarm", "forearm")
VEST_REGION = ("pelvis", "spine", "chest", "neck", "shoulder")


def shirt_base(g, key, sleeve_to, neck=None, bulge=None):
    fit = g.fit
    shell = top_shell(g, key, neck or fit.open_neck, fit.waist - 0.035, sleeve_to, 0.007, 0.008, bulge)
    return shell, full_surface(g, key, shell)


def placket(g, lod, surface, top, bottom, slot="ACCENT", button="TRIM", count=6, width=0.015):
    if lod == 2:
        return
    facing(g, lod, surface, slot, lambda y: 0.0, lambda t: width, top, bottom, 0.004, 8, 0.003)
    buttons(g, lod, surface, button, (0.0,), np.linspace(top - 0.03, bottom + 0.04, pick(lod, count, 3, 0)), 0.008, 0.006)


def neck_drop(hole):
    return hole.top - hole.tilt * hole.radii[1]


def shirt_plain(g, lod):
    shell, surface = shirt_base(g, "shirt_plain", 0.94)
    g.soft(lod, "PRIMARY", g.shaped(shell, lod, SHIRT_TARGETS), SHIRT_REGION)
    hole = g.fit.open_neck
    fold_collar(g, lod, surface, hole, "PRIMARY", gap=0.22, stand=0.020, fold=0.028)
    placket(g, lod, surface, neck_drop(hole) - 0.015, g.fit.waist, "PRIMARY")
    pocket(g, lod, surface, "PRIMARY", 0.080, g.fit.chest - 0.02, 0.070, 0.075, lift=0.001, flap="PRIMARY", button="TRIM")
    cuffs(g, lod, "PRIMARY", 0.88, 0.040, 0.014)


def shirt_rolled(g, lod):
    shell, surface = shirt_base(g, "shirt_rolled", 0.22)
    g.soft(lod, "PRIMARY", g.shaped(shell, lod, SHIRT_TARGETS), SHIRT_REGION)
    hole = g.fit.open_neck
    fold_collar(g, lod, surface, hole, "PRIMARY", gap=0.38, stand=0.016, fold=0.040, tip=0.030)
    placket(g, lod, surface, neck_drop(hole) - 0.05, g.fit.waist, "PRIMARY", count=5)
    pocket(g, lod, surface, "PRIMARY", 0.078, g.fit.chest - 0.03, 0.068, 0.072, lift=0.001, flap="PRIMARY", both_sides=False)
    fore = g.fore(pick(lod, 14, 8, 6))
    roll = fore.band(0.20, 0.05, 0.013, 0.006) if lod == 2 else merge(fore.band(0.21, 0.040, 0.013, 0.008), fore.band(0.135, 0.026, 0.010, 0.006))
    g.pair(lod, "PRIMARY", roll, "forearm", ("forearm", "upperarm"))


def shirt_striped(g, lod):
    shell, _ = shirt_base(g, "shirt_striped", 0.90, g.fit.neck)
    shaped = g.shaped(shell, lod, (900, 260, 130))
    if lod < 2:
        low, high = g.fit.waist - 0.02, g.fit.neck.top - 0.075
        base, stripes = striped(shaped, list(np.arange(low, high, 0.040)))
        g.soft(lod, "PRIMARY", base, SHIRT_REGION)
        g.soft(lod, "ACCENT", stripes, SHIRT_REGION)
    else:
        g.soft(lod, "PRIMARY", shaped, SHIRT_REGION)
    stand_collar(g, lod, g.fit.neck, "PRIMARY", gap=0.10, height=0.018, flare=0.004)
    cuffs(g, lod, "ACCENT", 0.85, 0.036, 0.014)


def blouse(g, lod):
    start, end = g.ref.joint("upperarm_l"), g.ref.joint("forearm_l")
    length = np.linalg.norm(end - start)
    axis = (end - start) / length

    def puff(p, base):
        mirrored = p.copy()
        mirrored[:, 0] = np.abs(mirrored[:, 0])
        share = np.clip((mirrored - start) @ axis / length, 0, 1)
        return np.where(base == "upperarm", 0.006 * np.clip(np.sin(share * math.pi * 1.1), 0, 1), 0.0)

    shell, surface = shirt_base(g, "blouse", 0.93, g.fit.neck, puff)
    g.soft(lod, "PRIMARY", g.shaped(shell, lod, SHIRT_TARGETS), SHIRT_REGION)
    hole = g.fit.neck
    stand_collar(g, lod, hole, "PRIMARY", gap=0.06, height=0.028, flare=0.004, piping="ACCENT")
    top_y = neck_drop(hole) - 0.01
    if lod < 2:
        n = pick(lod, 12, 6, 2)
        grid = []
        for k, y in enumerate(np.linspace(top_y, g.fit.chest - 0.09, n + 1)):
            half = 0.030 - 0.012 * k / n
            frill = 0.006 * (k % 2)
            grid.append([surface.front(s * half, y, 0.007 + (frill if abs(s) == 1 else 0.001) + LOD_INFLATE[lod])[0] for s in (-1.0, -0.5, 0.0, 0.5, 1.0)])
        g.soft(lod, "ACCENT", grid_mesh(grid, lambda p: np.tile(FRONT, (len(p), 1)), 0.003), ("chest", "spine", "neck"))
        buttons(g, lod, surface, "TRIM", (0.0,), np.linspace(top_y - 0.02, g.fit.waist + 0.02, pick(lod, 7, 4, 0)), 0.013, 0.0055)
    cuffs(g, lod, "PRIMARY", 0.89, 0.052, 0.013)
    cuffs(g, lod, "ACCENT", 0.94, 0.010, 0.014, 0.006)


def vest_grid(g, lod, top, bottom, lift, front=0.0):
    """The left half of a sleeveless front and back: columns round the body from `front` to the back middle, each
    running from top(angle) down to bottom(angle)."""
    trunk = g.chest_trunk()
    top_keys = [a for a, _ in top], [y for _, y in top]
    low_keys = [a for a, _ in bottom], [y for _, y in bottom]
    cols = pick(lod, 24, 13, 6)
    rows = pick(lod, 11, 6, 2)
    angles = np.linspace(front, math.pi, cols + 1)
    grid = np.zeros((rows + 1, len(angles), 3))
    for i, a in enumerate(angles):
        high = np.interp(a, *top_keys)
        low = np.interp(a, *low_keys)
        for j, y in enumerate(np.linspace(high, low, rows + 1)):
            grid[j, i] = trunk.point(y, a, lift + LOD_INFLATE[lod])
            if a <= 1e-4:
                grid[j, i, 0] = 0.0
    return grid, trunk.outward


def piping_line(g, lod, slot, line, outward, radius=0.0028, region=VEST_REGION):
    if lod == 2:
        return
    out = outward(line)
    out /= np.maximum(np.linalg.norm(out, axis=1, keepdims=True), 1e-9)
    g.soft(lod, slot, both(tube(line + out * 0.003, radius, pick(lod, 4, 3, 3), caps=False)), region)


def vest_shell(g, lod, slot, top, bottom, lift, front=0.0, trim=None):
    grid, outward = vest_grid(g, lod, top, bottom, lift, front)
    g.soft(lod, slot, both(grid_mesh(grid, outward, 0.004, rimless=lod == 2)), VEST_REGION)
    if trim:
        for line in (grid[0], grid[-1], grid[:, 0]):
            piping_line(g, lod, trim, line, outward)


def shoulder_straps(g, lod, slot, lift, width=0.050):
    body = g.body(("spine", "chest", "neck", "shoulder"))
    fit = g.fit
    guides = [(0.085, fit.shoulder - 0.060, 0.22), (0.105, fit.shoulder + 0.02, 0.16), (0.110, fit.shoulder + 0.035, 0.08),
              (0.100, fit.shoulder + 0.02, 0.0), (0.085, fit.shoulder - 0.025, -0.05)]
    points, normals = body.path(guides, lift + LOD_INFLATE[lod], pick(lod, 4, 2, 1))
    g.soft(lod, slot, both(ribbon(points, normals, width, 0.004)), ("chest", "neck", "shoulder", "spine"))


def vest_outline(g, front):
    shoulder, armpit = g.fit.shoulder - 0.012, g.fit.armpit
    return [(0.0, front), (0.22, min(front + 0.07, shoulder - 0.01)), (0.45, shoulder - 0.012), (0.70, shoulder + 0.008), (0.95, shoulder - 0.025), (1.20, armpit + 0.01),
            (1.75, armpit), (2.15, armpit + 0.06), (2.45, shoulder - 0.02), (math.pi, shoulder)]


def vest_hem(g, point_drop):
    w = g.fit.waist
    return [(0.0, w - 0.035 - point_drop), (0.22, w - 0.035 - point_drop), (0.55, w - 0.030), (1.5, w - 0.015), (math.pi, w - 0.025)]


def waistcoat(g, lod):
    vest_shell(g, lod, "PRIMARY", vest_outline(g, g.fit.chest - 0.09), vest_hem(g, 0.035), 0.012, trim="ACCENT")
    shoulder_straps(g, lod, "PRIMARY", 0.012)
    body = g.chest_trunk()
    if lod < 2:
        points = [body.point(y, 0.11, 0.019) for y in np.linspace(g.fit.chest - 0.11, g.fit.waist + 0.02, pick(lod, 5, 3, 0))]
        g.soft(lod, "TRIM", disc_studs(points, [FRONT] * len(points), 0.0075, 0.006, pick(lod, 6, 4, 4)), ("pelvis", "spine", "chest"))
        line = [body.point(g.fit.waist + 0.085 - 0.008 * k, 0.62 + 0.16 * k, 0.019) for k in (-1, 0, 1)]
        g.soft(lod, "ACCENT", both(tube(line, 0.0045, 4)), ("pelvis", "spine", "chest"))
    if lod == 0:
        chain = [body.point(g.fit.waist + 0.10 - 0.05 * math.sin(t * math.pi), 0.10 + 0.62 * t, 0.024) for t in np.linspace(0, 1, 10)]
        g.soft(lod, "TRIM", tube(chain, 0.0028, 4), ("pelvis", "spine", "chest"))


def waistcoat_high(g, lod):
    fit = g.fit
    vest_shell(g, lod, "PRIMARY", vest_outline(g, fit.shoulder - 0.05), vest_hem(g, 0.01), 0.0125, trim="TRIM")
    shoulder_straps(g, lod, "PRIMARY", 0.0135)
    stand_collar(g, lod, fit.neck, "ACCENT", gap=0.34, height=0.032, flare=0.014)
    body = g.chest_trunk()
    if lod < 2:
        ys = np.linspace(fit.shoulder - 0.09, fit.waist + 0.02, pick(lod, 6, 3, 0))
        points = [body.point(y, a, 0.020) for y in ys for a in (-0.30, 0.30)]
        normals = [np.array([math.sin(a), 0, math.cos(a)]) for _ in ys for a in (-0.30, 0.30)]
        g.soft(lod, "TRIM", disc_studs(points, normals, 0.008, 0.006, pick(lod, 6, 4, 4)), ("pelvis", "spine", "chest"))


def vest_work(g, lod):
    fit = g.fit
    vest_shell(g, lod, "PRIMARY", vest_outline(g, fit.chest - 0.05), [(0.0, fit.waist - 0.02), (math.pi, fit.waist - 0.02)], 0.013, front=0.16, trim="STRAP")
    shoulder_straps(g, lod, "PRIMARY", 0.013)
    if lod == 2:
        return
    body = g.chest_trunk()
    cols = pick(lod, 4, 2, 2)
    for a, y, w, h in ((0.55, fit.waist + 0.055, 0.34, 0.075), (0.62, fit.chest - 0.035, 0.30, 0.062)):
        grid = [[body.point(y + h / 2 - h * t, a + s * w / 2, 0.022 + LOD_INFLATE[lod]) for s in np.linspace(-1, 1, cols + 1)] for t in (0.0, 0.5, 1.0)]
        g.soft(lod, "ACCENT", both(panel(grid, 0.006, body.outward)), ("pelvis", "spine", "chest"))
        flap = [[body.point(y + h / 2 + 0.008 - 0.024 * t, a + s * w * 0.53, 0.028 + LOD_INFLATE[lod]) for s in np.linspace(-1, 1, cols + 1)] for t in (0.0, 1.0)]
        g.soft(lod, "STRAP", both(panel(flap, 0.004, body.outward)), ("pelvis", "spine", "chest"))
    for y in np.linspace(fit.chest - 0.09, fit.waist + 0.02, pick(lod, 3, 2, 0)):
        strap = [body.point(y, a, 0.021 + LOD_INFLATE[lod]) for a in np.linspace(-0.22, 0.22, 4)]
        g.soft(lod, "STRAP", tube(strap, (0.010, 0.003), 4), ("pelvis", "spine", "chest"))
        if lod == 0:
            points = [body.point(y, a, 0.027) for a in (-0.19, 0.19)]
            g.soft(lod, "METAL", disc_studs(points, [FRONT, FRONT], 0.0085, 0.007), ("pelvis", "spine", "chest"))


PIECES = {"shirt_plain": shirt_plain, "shirt_rolled": shirt_rolled, "shirt_striped": shirt_striped, "blouse": blouse,
          "waistcoat": waistcoat, "waistcoat_high": waistcoat_high, "vest_work": vest_work}

if __name__ == "__main__":
    run(PIECES)
