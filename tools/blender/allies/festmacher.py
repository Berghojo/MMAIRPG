"""Hafenviertel: the moorers. Ochre, sailcloth, rope and weathered leather; the hook in a ring is their mark."""
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ally_kit import *

FORCE = "festmacher"


def coil(g, slot, centre, axis, radius, wire, turns, pitch):
    n = 14 if g.d["small"] else 8
    m = frame(centre, axis)
    g.hose(slot, [m @ vec((radius * math.cos(2 * math.pi * k / n), radius * math.sin(2 * math.pi * k / n), pitch * (k / n - turns / 2))) for k in range(int(n * turns) + 1)], wire)


def kaihalter_schultern(g):
    g.pauldron(1, "LEATHER", "STRAP", 1.1)
    g.pauldron(-1, "LEATHER", "STRAP", 1.1)
    g.hood("CLOTH", "CLOTH2")
    for back in (False, True):
        g.strap("STRAP", [(-0.12, 1.42), (0.0, 1.25), (0.13, 1.08)], 0.045, 0.022, back)
    p = g.body.front(0, 1.26, 0.03)
    g.torus("TRIM", p, (0, 0, 1), 0.034, 0.008, 12)


def kaihalter_trommel(g):
    g.belt("STRAP", 1.04, 0.055)
    p = g.body.round(math.radians(95), 0.93, 0.1, 0.34)
    for x in (-0.055, 0.055):
        g.turned("TRIM", [(0, -0.008), (0.105, -0.008), (0.112, 0), (0.105, 0.008), (0, 0.008)], p + vec((x, 0, 0)), (1, 0, 0))
    coil(g, "CLOTH2", p, (1, 0, 0), 0.075, 0.0125, 5 if g.d["small"] else 3, 0.021 if g.d["small"] else 0.03)
    g.tube("METAL", p - vec((0.09, 0, 0)), p + vec((0.09, 0, 0)), 0.02)
    g.tube("TRIM", p + vec((0.075, 0, 0)), p + vec((0.09, 0.07, 0)), 0.009)
    g.tube("STRAP", p + vec((0.085, 0.07, 0)), p + vec((0.135, 0.07, 0)), 0.013)
    g.pouch(-66, 0.99, (0.045, 0.055, 0.026))


def kaihalter_haken(g):
    g.tube("STRAP", (0, -0.62, 0), (0, 0.55, 0), 0.0165)
    for y in (-0.6, -0.1, 0.12, 0.5):
        g.hoop("TRIM", (0, y, 0), (0, 1, 0), 0.0225, 0.012, 0.03, g.d["fine"])
    if g.d["small"]:
        coil(g, "CLOTH2", (0, 0.01, 0), (0, 1, 0), 0.018, 0.006, 9, 0.02)
    g.turned("TRIM", [(0, 0), (0.028, 0), (0.024, 0.07), (0.016, 0.09), (0, 0.09)], (0, 0.53, 0))
    n = 14 if g.d["small"] else 7
    g.hose("TRIM", [(0, 0.6, 0), (0, 0.74, 0)] + [(0.105 * math.cos(a) - 0.105, 0.76 + 0.105 * math.sin(a), 0) for a in [math.pi * 1.45 * k / n for k in range(1, n + 1)]], 0.0185)
    g.ball("TRIM", (0.105 * math.cos(math.pi * 1.45) - 0.105, 0.76 + 0.105 * math.sin(math.pi * 1.45), 0), 0.026)


def kaihalter_schurz(g):
    g.tabard("CLOTH2", 0.24, 1.03, 0.58, flare=1.15, hem="STRAP", mark=(FORCE, 0.5, 0.07, "CLOTH"))
    g.tabard("CLOTH", 0.3, 1.03, 0.6, back=True, flare=1.2, hem="STRAP")


def faengerin_takelung(g):
    top, left, right = (0, 1.72, -0.2), (-0.21, 1.14, -0.18), (0.21, 1.14, -0.18)
    for a, b in ((top, left), (top, right), (left, right)):
        g.tube("STRAP", a, b, 0.015)
    for p in (top, left, right):
        g.hoop("TRIM", p, (0, 0, 1), 0.036, 0.018, 0.04, g.d["fine"])
    g.plate("CLOTH2", [(-0.15, 1.18), (0.15, 1.18), (0.0, 1.6)], 0.008, translate(0, 0, -0.195))
    g.emblem(FORCE, (0, 1.32, -0.197), (0, 0, -1), 0.07, "CLOTH")
    for k in range(4 if g.d["small"] else 0):
        y = 1.22 + 0.11 * k
        w = 0.21 * (1.72 - y) / 0.58
        g.tube("CLOTH2", (-w, y, -0.215), (w, y + 0.02, -0.215), 0.0055, 0, 4)
    g.block("STRAP", (0, 1.28, -0.13), (0.08, 0.09, 0.035))
    for side in (-1, 1):
        g.strap("STRAP", [(0.1 * side, 1.43), (0.11 * side, 1.25), (0.07 * side, 1.08)], 0.028, 0.014)
    g.collar("CLOTH", 1.43, 1.51, 0.014, 0.03, 30, "CLOTH2")


def faengerin_reif(g):
    g.tube("STRAP", (0, -0.6, 0), (0, 0.42, 0), 0.014)
    for y in (-0.58, -0.09, 0.1, 0.4):
        g.hoop("TRIM", (0, y, 0), (0, 1, 0), 0.02, 0.01, 0.028, g.d["fine"])
    n = 18 if g.d["small"] else 9
    arc = [(0.0 + 0.155 * math.sin(a), 0.60 - 0.155 * math.cos(a), 0) for a in [math.radians(-155 + 310 * k / n) for k in range(n + 1)]]
    g.hose("TRIM", arc, 0.0125)
    for p in (arc[0], arc[-1]):
        g.ball("METAL", p, 0.02)
    if g.d["small"]:
        for x in (-0.09, -0.03, 0.03, 0.09):
            h = math.sqrt(max(0.0, 0.15 ** 2 - x * x))
            g.tube("CLOTH2", (x, 0.60 - h, 0), (x, 0.60 + min(h, 0.11), 0), 0.004, 0, 4)
        for y in (0.53, 0.60, 0.67):
            h = math.sqrt(max(0.0, 0.15 ** 2 - (y - 0.6) ** 2))
            g.tube("CLOTH2", (-h, y, 0), (h, y, 0), 0.004, 0, 4)


def faengerin_schurz(g):
    g.belt("STRAP", 1.04, 0.045)
    g.tabard("CLOTH", 0.2, 1.03, 0.6, flare=1.2, hem="CLOTH2", point=0.08, mark=(FORCE, 0.55, 0.055, "CLOTH2"))
    p = g.body.round(math.radians(78), 0.9, 0.05, 0.34)
    for k in range(3 if g.d["small"] else 1):
        g.torus("CLOTH2", p + vec((0.012 * k, -0.02 * k, 0)), (1, 0, 0.2), 0.085 - 0.008 * k, 0.012, 14)
    g.pouch(-64, 0.99)


def flickerin_rolle(g):
    g.tube("CLOTH2", (-0.33, 1.47, -0.13), (0.33, 1.47, -0.13), 0.078, 0.02, g.d["round"])
    for x in (-0.24, -0.08, 0.08, 0.24):
        g.hoop("STRAP" if abs(x) < 0.1 else "CLOTH", (x, 1.47, -0.13), (1, 0, 0), 0.084, 0.07, 0.035)
    for x in (-0.335, 0.335):
        coil(g, "CLOTH", (x, 1.47, -0.13), (1, 0, 0), 0.04, 0.007, 1, 0.001)
        g.tube("STRAP", (x - 0.03, 1.47, -0.13), (x + 0.03, 1.47, -0.13), 0.014)
    for side in (-1, 1):
        g.hose("STRAP", [(0.08 * side, 1.5, -0.06), (0.09 * side, 1.485, 0.05)] + [tuple(g.body.front(0.095 * side, y, 0.02)) for y in (1.4, 1.25, 1.08)], 0.0125)
    g.collar("CLOTH", 1.43, 1.5, 0.014, 0.03, 35, "CLOTH2")


def flickerin_tasche(g):
    g.belt("STRAP", 1.045, 0.045)
    p = g.body.round(math.radians(82), 0.9, 0.07, 0.34)
    turn = rotate(82, "Y")
    g.block("LEATHER", p, (0.105, 0.1, 0.045), turn, 0.02 if g.d["small"] else 0)
    g.block("CLOTH2", p + turn @ vec((0, 0.04, 0.03)), (0.108, 0.065, 0.024), turn)
    g.emblem(FORCE, p + turn @ vec((0, 0.035, 0.056)), turn.to_3x3() @ vec((0, 0, 1)), 0.045, "CLOTH")
    g.tube("CLOTH", p + turn @ vec((-0.07, 0.12, 0)), p + turn @ vec((0.05, 0.14, 0)), 0.028)
    g.tube("CLOTH2", p + turn @ vec((-0.05, 0.13, -0.03)), p + turn @ vec((0.07, 0.13, -0.03)), 0.022)
    g.pouch(-62, 0.99, (0.045, 0.045, 0.022))
    for k in range(3 if g.d["small"] else 0):
        q = g.body.round(math.radians(-88 - 8 * k), 0.98, 0.035, 0.34)
        g.turned("CLOTH" if k % 2 else "CLOTH2", [(0, -0.025), (0.02, -0.025), (0.012, -0.015), (0.012, 0.015), (0.02, 0.025), (0, 0.025)], q, (0, 1, 0), 7)


def flickerin_faecher(g):
    g.add("STRAP", grip_wrap(-0.07, 0.07, 0.014, g.d["fine"], g.d["small"]))
    g.turned("TRIM", [(0, -0.02), (0.026, -0.02), (0.026, 0.02), (0, 0.02)], (0, GRIP_Y, 0.09), (1, 0, 0))
    folds = 8 if g.d["small"] else 4
    for k in range(folds):
        a0, a1 = (math.radians(-46 + 92 * (k + e) / folds) for e in (0, 1))
        point = lambda a, r: vec((0.012 * (1 if k % 2 else -1), GRIP_Y + r * math.sin(a), 0.09 + r * math.cos(a)))
        mid = (a0 + a1) / 2
        for u, v, sx in ((a0, mid, -1), (mid, a1, 1)):
            quad = lambda s, t, u=u, v=v, sx=sx: (vec(((-0.012 if (s < 0.5) == (sx < 0) else 0.012), 0, 0)) + vec((0, GRIP_Y + (0.09 + 0.3 * t) * math.sin(u + (v - u) * s), 0.09 + (0.09 + 0.3 * t) * math.cos(u + (v - u) * s))), vec((1, 0, 0)))
            g.add("CLOTH2" if k % 3 else "CLOTH", shell(quad, 1, 2 if g.d["small"] else 1, 0.005))
        g.tube("STRAP", (0, GRIP_Y, 0.09), (0.004, GRIP_Y + 0.4 * math.sin(a0), 0.09 + 0.4 * math.cos(a0)), 0.0055, 0, 4)
    g.tube("STRAP", (0, GRIP_Y, 0.09), (0.004, GRIP_Y + 0.4 * math.sin(math.radians(46)), 0.09 + 0.4 * math.cos(math.radians(46))), 0.0055, 0, 4)


def flickerin_schurz(g):
    g.tabard("CLOTH2", 0.23, 1.03, 0.5, flare=1.3, hem="CLOTH", mark=(FORCE, 0.6, 0.065, "CLOTH"))
    if g.d["small"]:
        for x, y, s in ((-0.07, 0.8, 0.032), (0.08, 0.66, 0.038)):
            p = g.body.front(x, y, 0.075)
            g.block("CLOTH", p, (s, s * 1.1, 0.004), rotate(12 if x > 0 else -9, "Z"), 0)


BAG = vec((0, 1.72, 0))


def bag_radius(z):
    t = max(-1.0, min(1.0, z / 0.95))
    return 0.52 * (1 - abs(t) ** 2.1) ** 0.52


def knoten_rumpf(g):
    n = 14 if g.d["small"] else 8
    zs = [-0.95 * math.cos(math.pi * k / n) for k in range(n + 1)]
    g.turned("CLOTH2", [(bag_radius(z) if 0 < k < n else 0.0, z) for k, z in enumerate(zs)], BAG, (0, 0, 1), g.d["round"] + 6)
    for z in (-0.62, -0.2, 0.22, 0.64):
        g.hoop("CLOTH" if abs(z) < 0.5 else "STRAP", BAG + vec((0, 0, z)), (0, 0, 1), bag_radius(z) + 0.012, bag_radius(z) - 0.02, 0.045, g.d["round"] + 6)
    g.turned("TRIM", [(0, 0), (0.12, 0), (0.09, 0.05), (0.03, 0.08), (0.02, 0.14), (0, 0.15)], BAG + vec((0, 0, 0.92)), (0, 0, 1))
    if g.d["small"]:
        for a in range(-150, 151, 30):
            ang = math.radians(a)
            g.hose("TRIM", [BAG + vec((math.sin(ang) * (bag_radius(z) + 0.008), math.cos(ang) * (bag_radius(z) + 0.008), z)) for z in [-0.8 + 0.16 * k for k in range(11)]], 0.0095, segments=4)
    for side in (-1, 1):
        def panel(u, v, side=side):
            z = -0.28 + 0.56 * u
            a = math.radians(62 + 56 * v) * side
            return BAG + vec((math.sin(a) * (bag_radius(z) + 0.004), math.cos(a) * (bag_radius(z) + 0.004), z)), vec((math.sin(a), math.cos(a), 0))
        g.add("CLOTH", shell(panel, 6 if g.d["small"] else 3, 6 if g.d["small"] else 3, 0.012))
        g.emblem(FORCE, BAG + vec(((bag_radius(0) + 0.018) * side, 0, 0)), (side, 0, 0), 0.17, "CLOTH2")
        g.plate("CLOTH", [(0, 0), (0.02, 0.24), (0.2, 0.32), (0.3, 0.04)], 0.012, oriented(BAG + vec((bag_radius(-0.7) * 0.85 * side, 0, -0.72)), (side, 0, 0), (0, 1, 0)))
        for z in (-0.24, 0.24):
            g.hose("STRAP", [BAG + vec((0.34 * side, -0.36, z * 1.3)), vec((0.25 * side, 1.22, z)), vec((0.23 * side, 1.08, z * 0.8))], 0.014, segments=4)
        g.hose("TRIM", [vec((0.24 * side, 1.12, -0.06)), vec((0.42 * side, 1.1, -0.06)), vec((0.58 * side, 1.12, -0.06))], 0.019)
        g.hoop("TRIM", vec((0.68 * side, 1.12, -0.06)), (0, 0, 1), 0.185, 0.165, 0.09)
    g.turned("STRAP", [(0, 0), (0.2, 0), (0.27, 0.12), (0.29, 0.25), (0.27, 0.38), (0.25, 0.42), (0.22, 0.42), (0.22, 0.4), (0, 0.4)], (0, 0.72, 0))
    for y in (0.8, 1.05):
        g.hoop("TRIM", (0, y, 0), (0, 1, 0), 0.287 if y < 1 else 0.292, 0.24, 0.032)
    if g.d["small"]:
        for k in range(12):
            a = 2 * math.pi * k / 12
            g.hose("LEATHER", [vec((r * math.cos(a), y, r * math.sin(a))) for r, y in ((0.225, 0.75), (0.274, 0.86), (0.292, 0.97), (0.276, 1.1))], 0.005, segments=4)
    g.tube("METAL", (-0.16, 1.1, 0.2), (0.16, 1.1, 0.2), 0.016)
    for x in (-0.16, 0.16):
        g.tube("TRIM", (x, 1.02, 0.2), (x, 1.14, 0.2), 0.017)
    g.tube("TRIM", (-0.14, 1.12, 0.2), (-0.14, 1.2, 0.36), 0.012)
    g.lantern((-0.14, 1.2, 0.37), 0.12)


def knoten_propeller(side):
    def build(g):
        c = vec((0.68 * side, 1.12, -0.06))
        g.turned("TRIM", [(0, -0.05), (0.03, -0.04), (0.034, 0.03), (0, 0.06)], c, (0, 0, 1), g.d["fine"])
        for k in range(3):
            a = 2 * math.pi * k / 3
            f = oriented(c, (math.cos(a), math.sin(a), 0), (-0.4 * math.sin(a), 0.4 * math.cos(a), 1))
            g.plate("PRIMARY", [(-0.018, 0.02), (0.018, 0.02), (0.04, 0.09), (0.03, 0.155), (-0.03, 0.155), (-0.04, 0.09)], 0.008, f)
    return build


def knoten_trommel(g):
    c = vec((0, 1.1, 0.2))
    for x in (-0.12, 0.12):
        g.turned("TRIM", [(0, -0.007), (0.1, -0.007), (0.1, 0.007), (0, 0.007)], c + vec((x, 0, 0)), (1, 0, 0))
    coil(g, "CLOTH2", c, (1, 0, 0), 0.068, 0.013, 8 if g.d["small"] else 4, 0.026 if g.d["small"] else 0.05)


def knoten_ring(g):
    g.hose("CLOTH2", [(0, 0.72, 0), (0, 0.6, 0.01), (0, 0.5, 0)], 0.013)
    g.torus("TRIM", (0, 0.38, 0), (0, 0, 1), 0.115, 0.022)
    g.hoop("METAL", (0, 0.5, 0), (0, 1, 0), 0.03, 0.01, 0.045, g.d["fine"])


def knoten_glocke(g):
    c = vec((0.2, 1.02, 0.3))
    g.tube("TRIM", c + vec((-0.05, 0.07, -0.1)), c + vec((0, 0.07, 0)), 0.01)
    g.turned("TRIM", [(0, 0.06), (0.02, 0.055), (0.04, 0.02), (0.048, -0.035), (0.068, -0.06), (0.06, -0.064), (0, -0.04)], c)
    g.ball("METAL", c + vec((0, -0.066, 0)), 0.015)


run(FORCE, {
    "kaihalter": [("schultern", "chest", None, kaihalter_schultern), ("trommel", "pelvis", None, kaihalter_trommel), ("haken", "hand_r", PLUMB, kaihalter_haken), ("schurz", "pelvis", None, kaihalter_schurz)],
    "trossenfaengerin": [("takelung", "chest", None, faengerin_takelung), ("reif", "hand_r", PLUMB, faengerin_reif), ("schurz", "pelvis", None, faengerin_schurz)],
    "segelflickerin": [("rolle", "chest", None, flickerin_rolle), ("tasche", "pelvis", None, flickerin_tasche), ("faecher", "hand_r", GRIP, flickerin_faecher), ("schurz", "pelvis", None, flickerin_schurz)],
    "kapitaen_knoten": [("rumpf", "body", None, knoten_rumpf), ("propeller_l", "propeller_l", None, knoten_propeller(1)), ("propeller_r", "propeller_r", None, knoten_propeller(-1)), ("trommel", "drum", None, knoten_trommel), ("ring", "ring", None, knoten_ring), ("glocke", "bell", None, knoten_glocke)],
})
