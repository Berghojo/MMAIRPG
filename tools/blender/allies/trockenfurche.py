"""Aussenbezirk: the dry furrow. Cornflower blue, linen, terracotta, wood and wicker; mill sails over furrows are their mark."""
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ally_kit import *

FORCE = "trockenfurche"


def wicker(g, centre, axis, radii, slot="CLOTH2", stakes=14):
    """Woven rings on a round form: radii = [(radius, height)] along the axis, crossed by stakes."""
    m = frame(centre, axis)
    if not g.d["small"]:
        g.add(slot, lathe([(0, radii[0][1])] + radii + [(0, radii[-1][1])], g.d["round"], m))
        return
    g.add("STRAP", lathe([(r * 0.95, h) for r, h in radii] + [(r * 0.92, h) for r, h in reversed(radii)] + [(radii[0][0] * 0.95, radii[0][1])], g.d["round"], m))
    rows = max(3, int((radii[-1][1] - radii[0][1]) / 0.026))

    def at(h):
        for (ra, ha), (rb, hb) in zip(radii, radii[1:]):
            if h <= hb + 1e-6:
                return ra + (rb - ra) * (h - ha) / max(1e-6, hb - ha)
        return radii[-1][0]
    n = stakes + 6 if g.d is LODS[0] else stakes
    for row in range(rows + 1):
        h = radii[0][1] + (radii[-1][1] - radii[0][1]) * row / rows
        r = at(h)
        g.hose(slot, [m @ vec(((r + 0.004 * (1 if (k + row) % 2 else -1)) * math.cos(2 * math.pi * k / n), (r + 0.004 * (1 if (k + row) % 2 else -1)) * math.sin(2 * math.pi * k / n), h)) for k in range(n)], 0.0095, closed=True, segments=3)


def furchen_gabel(g):
    g.tube("STRAP", (0, -0.88, 0), (0, 0.62, 0), 0.0165)
    for y, h in ((-0.86, 0.07), (-0.35, 0.04), (0.45, 0.04), (0.62, 0.05)):
        g.hoop("TRIM", (0, y, 0), (0, 1, 0), 0.0235, 0.012, h, g.d["fine"])
    n = 8 if g.d["small"] else 4
    for side in (-1, 1):
        g.hose("METAL", [(0, 0.63, 0)] + [(side * 0.095 * math.sin(math.pi / 2 * k / n), 0.65 + 0.09 * (1 - math.cos(math.pi / 2 * k / n)), 0) for k in range(1, n + 1)] + [(0.098 * side, 0.9, 0)], 0.0145)
        g.turned("METAL", [(0, 0), (0.0145, 0), (0.009, 0.07), (0, 0.13)], (0.098 * side, 0.9, 0), (-0.12 * side, 1, 0), g.d["fine"])


def furchen_flechtschiene(g):
    m, r = g.limb("forearm_l", -0.12, 0.012)
    wicker(g, m.translation, m.to_3x3() @ vec((0, -1, 0)), [(r + 0.012, 0.03), (r + 0.004, 0.2)], "CLOTH2", 10)
    for y in (-0.03, -0.2):
        up = m @ rotate(-90.0, "X")
        g.add("STRAP", ring(r + 0.02, r - 0.004, y - 0.009, y + 0.009, g.d["round"], up))


def furchen_schurz(g):
    g.belt("STRAP", 1.04, 0.055)
    g.tabard("CLOTH2", 0.3, 1.03, 0.52, flare=1.25, hem="STRAP")
    g.panel("LEATHER", lambda v: (0.03, 0.15 + 0.02 * v), 0.66, 1.04, 0.052, follow=0.0, hem="CLOTH2", mark=(FORCE, 0.52, 0.05, "CLOTH2"))
    g.tabard("CLOTH2", 0.34, 1.03, 0.52, back=True, flare=1.25, hem="STRAP")
    g.pouch(-60, 0.99, (0.055, 0.06, 0.028))


def furchen_hut(g):
    c = g.body.at("head") + vec((0, 0.125, -0.012))
    n = g.d["round"] + 8

    def straw(u, v):
        a = 2 * math.pi * u
        r = 0.105 + 0.155 * v
        droop = -0.045 * v * v + 0.012 * math.sin(3 * a) * v
        return c + vec((math.sin(a) * r, 0.0 + droop, math.cos(a) * r * 1.04)), vec((0, 1, 0))
    g.add("CLOTH2", shell(straw, n, 4 if g.d["small"] else 2, 0.012))
    g.turned("CLOTH2", [(0.112, -0.005), (0.108, 0.06), (0.092, 0.1), (0.05, 0.118), (0, 0.12)], c)
    g.hoop("STRAP", c + vec((0, 0.022, 0)), (0, 1, 0), 0.117, 0.1, 0.03)
    if g.d["small"]:
        for r in (0.16, 0.205, 0.255):
            v = (r - 0.105) / 0.155
            g.hose("CLOTH2", [c + vec((math.sin(a) * r, 0.013 - 0.045 * v * v + 0.012 * math.sin(3 * a) * v, math.cos(a) * r * 1.04)) for a in [2 * math.pi * k / n for k in range(n)]], 0.004, closed=True, segments=4)


def cloak(g, room=0.0):
    g.cape("LEATHER", 14, 346, 1.49, 1.27, 0.022 + room, 0.035, "CLOTH2")
    g.collar("LEATHER", 1.44, 1.49, 0.02, 0.025, 14, "CLOTH2")
    p = g.body.front(0, 1.42, 0.045 + room)
    for side in (-1, 1):
        g.hose("LEATHER", [p, p + vec((0.03 * side, 0.012, 0.012)), p + vec((0.045 * side, -0.008, 0.008)), p + vec((0.008 * side, -0.004, 0.012))], 0.009)
        g.hose("LEATHER", [p, p + vec((0.012 * side, -0.035, 0.008)), p + vec((0.02 * side, -0.08, 0.004))], 0.008)
    a = math.radians(38)
    q = g.body.round(a, 1.35, 0.075 + room, 0.3)
    g.emblem(FORCE, q, (math.sin(a), 0.2, math.cos(a)), 0.034, "CLOTH2")


def graben_schuetz(g):
    z = -0.2
    for x in (-0.24, 0.24):
        g.block("STRAP", (x, 1.36, z), (0.026, 0.32, 0.028))
        for y in (1.08, 1.36, 1.64):
            g.add("TRIM", rivet((x, y, z - 0.028), (0, 0, -1), 0.014, 8))
    for y in (1.07, 1.65):
        g.block("STRAP", (0, y, z), (0.27, 0.026, 0.026))
    for k in range(5):
        g.block("CLOTH2", (0, 1.15 + 0.105 * k, z - 0.004), (0.22, 0.046, 0.013), bevel=0.004)
    g.block("TRIM", (0, 1.36, z - 0.026), (0.02, 0.17, 0.008))
    for k in range(6 if g.d["small"] else 0):
        g.block("METAL", (0, 1.23 + 0.052 * k, z - 0.036), (0.006, 0.014, 0.003), bevel=0)
    g.hoop("TRIM", (0.285, 1.42, z), (1, 0, 0), 0.034, 0.014, 0.04, g.d["fine"])
    g.hose("TRIM", [(0.24, 1.42, z), (0.35, 1.42, z), (0.37, 1.4, z), (0.37, 1.3, z), (0.385, 1.28, z), (0.42, 1.28, z)], 0.0125)
    g.turned("STRAP", [(0, 0), (0.02, 0), (0.026, 0.04), (0.02, 0.095), (0, 0.1)], (0.41, 1.28, z), (1, 0, 0), g.d["fine"])
    g.block("STRAP", (0, 1.3, -0.14), (0.1, 0.1, 0.03))
    for side in (-1, 1):
        g.strap("STRAP", [(0.12 * side, 1.43), (0.12 * side, 1.25), (0.08 * side, 1.08)], 0.036, 0.018)


def graben_spaten(g):
    g.tube("STRAP", (0, -0.55, 0), (0, 0.06, 0), 0.0185)
    g.tube("STRAP", (-0.055, 0.075, 0), (0.055, 0.075, 0), 0.017)
    for y, h in ((0.05, 0.03), (-0.47, 0.1)):
        g.hoop("TRIM", (0, y, 0), (0, 1, 0), 0.0255, 0.012, h, g.d["fine"])
    nu, nv = (8, 8) if g.d["small"] else (4, 4)

    def sheet(u, v):
        w = 0.105 * (1.0 if v < 0.55 else math.sqrt(max(0.0, 1 - ((v - 0.55) / 0.45) ** 2)) + 0.02)
        x = (2 * u - 1) * w
        return vec((x, -0.54 - 0.27 * v, 0.022 * (1 - (2 * u - 1) ** 2) + 0.02 * v)), vec((0, 0, 1))
    g.add("METAL", shell(sheet, nu, nv, 0.009))
    g.block("METAL", (0, -0.545, 0.012), (0.107, 0.009, 0.018))


def broad_cloak(g):
    cloak(g, 0.03)


def graben_schurz(g):
    g.belt("STRAP", 1.04, 0.055)
    g.tabard("CLOTH", 0.24, 1.03, 0.74, flare=1.2, hem="CLOTH2", mark=(FORCE, 0.55, 0.055, "CLOTH2"))
    for a in (58, -58, 100, -100):
        g.pouch(a, 0.99, (0.05, 0.05, 0.026))


def kraeuter_kiepe(g):
    c = vec((0, 1.2, -0.27))
    wicker(g, c, (0, 1, 0), [(0.1, 0.0), (0.125, 0.1), (0.15, 0.24)], "CLOTH2")
    g.hoop("STRAP", c + vec((0, 0.25, 0)), (0, 1, 0), 0.165, 0.142, 0.022)
    stems = 13 if g.d["small"] else 6
    for k in range(stems):
        a = 2.4 * k
        r = 0.022 + 0.09 * ((k * 5) % 13) / 13
        foot = c + vec((r * math.cos(a), 0.2, r * math.sin(a)))
        top = foot + vec((0.07 * math.cos(a), 0.22 + 0.045 * (k % 3), 0.07 * math.sin(a)))
        g.tube("CLOTH2", foot, top, 0.0045, 0, 4)
        colour = "ACCENT" if k % 3 else "TRIM"
        for h in range(3 if g.d["small"] else 1):
            g.turned(colour, [(0, -0.03), (0.021 - 0.0045 * h, 0), (0, 0.03)], foot + (top - foot) * (0.72 + 0.17 * h), top - foot, 5)
    for side in (-1, 1):
        g.strap("STRAP", [(0.11 * side, 1.43), (0.11 * side, 1.25), (0.08 * side, 1.08)], 0.03, 0.014)
    g.block("STRAP", (0, 1.3, -0.145), (0.09, 0.09, 0.025))


def kraeuter_korb(g):
    c = vec((0, -0.33, 0))
    wicker(g, c, (0, 1, 0), [(0.115, 0.0), (0.15, 0.07), (0.16, 0.14)], "CLOTH2")
    g.turned("CLOTH2", [(0.166, 0.14), (0.15, 0.175), (0.08, 0.2), (0, 0.205)], c)
    g.hoop("STRAP", c + vec((0, 0.145, 0)), (0, 1, 0), 0.172, 0.15, 0.02)
    n = 10 if g.d["small"] else 5
    g.hose("STRAP", [(0.0, -0.19 + 0.19 * math.sin(math.pi * k / n) , 0.15 * math.cos(math.pi * k / n)) for k in range(n + 1)], 0.0125)
    g.block("STRAP", c + vec((0.15, 0.13, 0)), (0.014, 0.05, 0.02))
    g.add("TRIM", rivet(c + vec((0.166, 0.11, 0)), (1, 0, 0), 0.012, 8))


def kraeuter_zerstaeuber(g):
    g.turned("TRIM", [(0, -0.17), (0.05, -0.17), (0.064, -0.15), (0.066, -0.11), (0.045, -0.07), (0.02, -0.055), (0.018, 0.0), (0.03, 0.01), (0.03, 0.03), (0.01, 0.04), (0.008, 0.08), (0, 0.08)], (0, 0, 0))
    g.ball("STRAP", (0, 0.095, 0), 0.024)
    g.hose("TRIM", [(0, 0.015, 0.02), (0, 0.03, 0.07), (0, 0.055, 0.1), (0, 0.055, 0.13)], 0.0085)
    g.turned("TRIM", [(0, 0), (0.01, 0), (0.017, 0.022), (0, 0.022)], (0, 0.055, 0.125), (0, 0, 1), g.d["fine"])
    g.hoop("METAL", (0, -0.11, 0), (0, 1, 0), 0.0695, 0.05, 0.014)


def kraeuter_schurz(g):
    g.belt("STRAP", 1.04, 0.045)
    g.tabard("CLOTH2", 0.3, 1.03, 0.36, flare=1.4, hem="STRAP")
    g.panel("LEATHER", lambda v: (0.02, 0.13 + 0.03 * v), 0.6, 1.04, 0.055, follow=0.0, hem="CLOTH2", mark=(FORCE, 0.55, 0.05, "CLOTH2"))
    g.pouch(-60, 0.99, (0.05, 0.05, 0.026))
    p = g.body.round(math.radians(64), 0.97, 0.06, 0.34)
    g.bottle("PRIMARY", p, 0.036, 0.11, 0.6, "STRAP", "STRAP")


def hilda_schaerpe(g):
    for back in (False, True):
        g.strap("STRAP", [(0.13, 1.42), (0.0, 1.24), (-0.14, 1.06)], 0.045, 0.018, back)
    p = g.body.front(0, 1.24, 0.028)
    g.block("TRIM", p, (0.026, 0.03, 0.005), rotate(-40, "Z"))
    g.shoulders("CLOTH2", 1.45, 1.38, "STRAP", 0.012, 0.012, 60, 120)
    q = g.body.round(math.radians(-72), 1.0, 0.055, 0.34)
    g.block("STRAP", q, (0.06, 0.062, 0.032), rotate(-72, "Y"), 0.014 if g.d["small"] else 0)


def hilda_schurz(g):
    g.belt("STRAP", 1.05, 0.05)
    g.tabard("CLOTH2", 0.2, 1.04, 0.4, flare=1.3, hem="STRAP")
    g.panel("LEATHER", lambda v: (0.01, 0.135 + 0.02 * v), 0.62, 1.05, 0.055, follow=0.0, hem="CLOTH2", mark=(FORCE, 0.55, 0.05, "CLOTH2"))
    g.tabard("CLOTH", 0.34, 1.04, 0.46, back=True, flare=1.45, hem="CLOTH2")


def hilda_windmuehle(g):
    c = vec((0.72, 0, 0.16))
    for x in (-0.2, 0.2):
        g.block("STRAP", c + vec((x, 0.035, 0)), (0.034, 0.035, 0.2))
        g.add("TRIM", rivet(c + vec((x, 0.035, 0.2)), (0, 0, 1), 0.014, 8))
    g.block("STRAP", c + vec((0, 0.05, 0.12)), (0.25, 0.026, 0.028))
    g.block("STRAP", c + vec((0, 0.05, -0.12)), (0.25, 0.026, 0.028))
    for x, z in ((-0.17, 0.1), (0.17, 0.1), (-0.17, -0.1), (0.17, -0.1)):
        g.tube("STRAP", c + vec((x, 0.06, z)), c + vec((x * 0.35, 0.92, z * 0.45)), 0.021)
    for y, w in ((0.35, 0.15), (0.62, 0.11)):
        for z in (-0.075, 0.075):
            g.block("STRAP", c + vec((0, y, z)), (w, 0.02, 0.013))
            g.add("TRIM", rivet(c + vec((0, y, z + (0.013 if z > 0 else -0.013))), (0, 0, 1 if z > 0 else -1), 0.015, 8))
    g.block("STRAP", c + vec((0, 0.95, 0)), (0.08, 0.036, 0.07))
    g.tube("METAL", c + vec((0, 0.72, -0.12)), c + vec((0, 0.72, 0.2)), 0.019)
    hub = c + vec((0, 0.72, 0.17))
    g.turned("TRIM", [(0, -0.02), (0.066, -0.02), (0.072, 0), (0.05, 0.026), (0.03, 0.045), (0, 0.05)], hub, (0, 0, 1))
    for k in range(4):
        a = math.radians(45 + 90 * k)
        f = oriented(hub, (math.cos(a), math.sin(a), 0), (-0.22 * math.sin(a), 0.22 * math.cos(a), 1))
        g.tube("STRAP", hub, f @ vec((0, 0.47, 0)), 0.0125)
        rim = [(-0.045, 0.1), (-0.105, 0.46), (0.105, 0.46), (0.045, 0.1)]
        g.plate("CLOTH2", rim, 0.007, f @ translate(0, 0, -0.004))
        g.hose("STRAP", [f @ vec((*p, 0)) for p in rim], 0.0095, closed=True, segments=3)
        for y in ((0.19, 0.28, 0.37) if g.d["small"] else ()):
            w = 0.045 + 0.06 * (y - 0.1) / 0.36
            g.tube("STRAP", f @ vec((-w, y, 0.004)), f @ vec((w, y, 0.004)), 0.006, 0, 4)
    g.hose("TRIM", [c + vec((0.05, 0.35, 0.0)), c + vec((0.24, 0.35, 0)), c + vec((0.25, 0.33, 0)), c + vec((0.25, 0.24, 0)), c + vec((0.33, 0.24, 0))], 0.0125)
    g.turned("STRAP", [(0, 0), (0.02, 0), (0.024, 0.05), (0.018, 0.09), (0, 0.09)], c + vec((0.31, 0.24, 0)), (1, 0, 0), g.d["fine"])


run(FORCE, {
    "furchenhalter": [("gabel", "hand_r", PLUMB, furchen_gabel), ("flechtschiene", "forearm_l", None, furchen_flechtschiene), ("schurz", "pelvis", None, furchen_schurz), ("hut", "head", None, furchen_hut)],
    "grabenmeisterin": [("schuetz", "chest", None, graben_schuetz), ("umhang", "chest", None, broad_cloak), ("spaten", "hand_r", PLUMB, graben_spaten), ("schurz", "pelvis", None, graben_schurz)],
    "kraeuterkundige": [("kiepe", "chest", None, kraeuter_kiepe), ("umhang", "chest", None, cloak), ("korb", "hand_r", PLUMB, kraeuter_korb), ("zerstaeuber", "hand_l", PLUMB, kraeuter_zerstaeuber), ("schurz", "pelvis", None, kraeuter_schurz)],
    "muehlenmeisterin_hilda_korn": [("schaerpe", "chest", None, hilda_schaerpe), ("schurz", "pelvis", None, hilda_schurz), ("windmuehle", "ground", None, hilda_windmuehle)],
})
