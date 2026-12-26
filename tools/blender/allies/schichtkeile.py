"""Industriebezirk: the shift wedges. Slate blue, ivory, cast iron and brass; the double wedge is their mark."""
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ally_kit import *

FORCE = "schichtkeile"


def vorschieber_joch(g):
    g.block("METAL", (0, 1.44, -0.12), (0.42, 0.055, 0.05), bevel=0.014)
    g.block("TRIM", (0, 1.44, -0.17), (0.2, 0.036, 0.014))
    g.emblem(FORCE, (0, 1.44, -0.186), (0, 0, -1), 0.03, "PRIMARY")
    for x in (-0.42, 0.42):
        g.turned("PRIMARY", [(0, -0.075), (0.062, -0.075), (0.075, -0.06), (0.075, 0.06), (0.062, 0.075), (0, 0.075)], (x, 1.44, -0.12), (1, 0, 0))
        for d in (-0.05, 0.05):
            g.hoop("TRIM", (x + d, 1.44, -0.12), (1, 0, 0), 0.081, 0.06, 0.018)
    g.pauldron(1, "PRIMARY", "TRIM", 1.05)
    g.pauldron(-1, "PRIMARY", "TRIM", 1.05)
    for side in (-1, 1):
        g.strap("STRAP", [(0.12 * side, 1.44), (0.1 * side, 1.26), (0.08 * side, 1.07)], 0.045, 0.022)
        g.hose("STRAP", [(0.13 * side, 1.40, -0.12), (0.115 * side, 1.25, -0.13), (0.09 * side, 1.08, -0.12)], 0.016)
    g.studs("TRIM", [(x, 1.485, -0.085) for x in (-0.3, -0.22, 0.22, 0.3)], (0, 0.7, 0.7), 0.011)


def vorschieber_platte(g):
    m, r = g.limb("forearm_l", -0.12, 0.03)
    out = (m.to_3x3() @ vec((1, 0, 0))).normalized()
    f = oriented(m @ vec((0, -0.12, 0)) + out * (r + 0.015), m.to_3x3() @ vec((0, 1, 0)), out)
    wedge = [(-0.13, 0.17), (0.13, 0.17), (0.15, 0.05), (0.07, -0.2), (-0.07, -0.2), (-0.15, 0.05)]
    g.plate("METAL", wedge, 0.018, f)
    g.plate("PRIMARY", [(0.84 * x, 0.84 * y) for x, y in wedge], 0.014, f @ translate(0, 0, 0.012))
    g.emblem(FORCE, f @ vec((0, 0.01, 0.027)), out, 0.08, "ACCENT")
    g.studs("TRIM", [f @ vec((0.93 * x, 0.92 * y, 0.018)) for x, y in wedge], out, 0.011)
    g.cuff("forearm_l", -0.18, -0.06, "STRAP", "METAL", 0.008)


def vorschieber_keil(g):
    g.add("STRAP", grip_wrap(-0.1, 0.12, 0.018, g.d["fine"], g.d["small"]))
    g.tube("METAL", (0, GRIP_Y, -0.16), (0, GRIP_Y, 0.42), 0.0155)
    g.turned("TRIM", [(0, 0), (0.028, 0), (0.028, 0.03), (0, 0.03)], (0, GRIP_Y, -0.18), (0, 0, 1), g.d["fine"])
    g.block("METAL", (0, GRIP_Y, 0.45), (0.055, 0.075, 0.07), bevel=0.012)
    g.add("PRIMARY", slab([(0.5, GRIP_Y + 0.085), (0.5, GRIP_Y - 0.085), (0.72, GRIP_Y - 0.02), (0.72, GRIP_Y + 0.02)], 0.045, g.d["bevel"], 1))
    g.add("TRIM", slab([(0.40, GRIP_Y + 0.095), (0.40, GRIP_Y - 0.095), (0.425, GRIP_Y - 0.095), (0.425, GRIP_Y + 0.095)], 0.066))
    g.add("TRIM", slab([(0.485, GRIP_Y + 0.095), (0.485, GRIP_Y - 0.095), (0.51, GRIP_Y - 0.092), (0.51, GRIP_Y + 0.092)], 0.066))
    g.emblem(FORCE, (0.047, GRIP_Y, 0.57), (1, 0, 0), 0.032, "ACCENT")


def vorschieber_schurz(g):
    g.belt("STRAP", 1.04, 0.065)
    g.tabard("LEATHER", 0.27, 1.03, 0.56, flare=1.15, hem="TRIM", mark=(FORCE, 0.5, 0.07, "CLOTH2"))
    for side in (-1, 1):
        g.pouch(74 * side, 0.99, (0.05, 0.055, 0.028))


def prueferin_roehren(g):
    g.block("STRAP", (0, 1.27, -0.125), (0.13, 0.13, 0.02))
    for x in (-0.085, 0.085):
        g.tube("GLOW" if x > 0 else "PRIMARY", (x, 1.12, -0.2), (x, 1.5, -0.2), 0.042)
        for y, h in ((1.1, 0.06), (1.31, 0.02), (1.51, 0.06)):
            g.hoop("TRIM", (x, y, -0.2), (0, 1, 0), 0.055, 0.03, h)
        g.turned("TRIM", [(0, 0), (0.05, 0), (0.03, 0.045), (0.014, 0.05), (0.014, 0.08), (0, 0.08)], (x, 1.53, -0.2))
        if g.d["small"]:
            for a in range(0, 360, 90):
                c, s = 0.05 * math.cos(math.radians(a)), 0.05 * math.sin(math.radians(a))
                g.tube("TRIM", (x + c, 1.12, -0.2 + s), (x + c, 1.5, -0.2 + s), 0.0045, 0, 4)
    n = 8 if g.d["small"] else 4
    g.hose("TRIM", [(-0.085 * math.cos(math.pi * k / n), 1.6 + 0.06 * math.sin(math.pi * k / n), -0.2) for k in range(n + 1)], 0.012)
    g.dial((0, 1.42, -0.24), (0, 0, -1), 0.042)
    for side in (-1, 1):
        g.strap("STRAP", [(0.1 * side, 1.43), (0.105 * side, 1.25), (0.07 * side, 1.08)], 0.03, 0.016)
    g.collar("CLOTH2", 1.43, 1.52, 0.012, 0.03, 40, "ACCENT")


def prueferin_hueftplatte(g):
    g.belt("STRAP", 1.04, 0.045)
    p = g.body.round(math.radians(78), 0.9, 0.05, 0.34)
    f = oriented(p, (0, 1, 0), (1, 0, 0.25))
    out = f.to_3x3() @ vec((0, 0, 1))
    shape = [(-0.095, 0.12), (0.095, 0.12), (0.115, 0.0), (0.07, -0.15), (-0.07, -0.15), (-0.115, 0.0)]
    g.plate("METAL", shape, 0.014, f)
    g.plate("ACCENT", [(0.85 * x, 0.85 * y) for x, y in shape], 0.01, f @ translate(0, 0, 0.01))
    g.emblem(FORCE, f @ vec((0, 0, 0.021)), out, 0.055, "PRIMARY")
    g.tabard("CLOTH2", 0.17, 1.03, 0.58, flare=1.1, hem="ACCENT", mark=(FORCE, 0.55, 0.05, "CLOTH"))
    g.pouch(-60, 0.99)
    g.pouch(-86, 0.99, (0.035, 0.06, 0.025))


def prueferin_zange(g):
    g.add("STRAP", grip_wrap(-0.08, 0.08, 0.016, g.d["fine"], g.d["small"]))
    g.tube("METAL", (0, GRIP_Y, -0.1), (0, GRIP_Y, 0.24), 0.0135)
    n = 9 if g.d["small"] else 5
    for side in (-1, 1):
        g.hose("TRIM", [(0, GRIP_Y + side * (0.02 + 0.12 * math.sin(math.pi * 0.93 * k / n)), 0.24 + 0.34 * k / n) for k in range(n + 1)], 0.0165)
        g.turned("METAL", [(0, 0), (0.02, 0), (0.012, 0.045), (0, 0.045)], (0, GRIP_Y + 0.05 * side, 0.565), (0, -side, 0.35), g.d["fine"])
    g.turned("TRIM", [(0, -0.026), (0.04, -0.026), (0.04, 0.026), (0, 0.026)], (0, GRIP_Y, 0.25), (1, 0, 0))
    g.dial((0.03, GRIP_Y, 0.25), (1, 0, 0), 0.04)
    g.tube("PRIMARY", (0, GRIP_Y - 0.13, 0.38), (0, GRIP_Y + 0.13, 0.38), 0.009)
    g.wheel("ACCENT", (0, GRIP_Y + 0.17, 0.38), (0, 1, 0), 0.032)


def flicker_balg(g):
    g.block("STRAP", (0, 1.27, -0.12), (0.15, 0.14, 0.018))
    for x in (-0.1, 0.1):
        folds = 5 if g.d["small"] else 3
        for k in range(folds):
            y = 1.15 + 0.26 * k / (folds - 1)
            g.turned("LEATHER", [(0, -0.03), (0.055, -0.024), (0.082, 0.0), (0.055, 0.024), (0, 0.03)], (x, y, -0.21))
        for y in (1.105, 1.455):
            g.turned("PRIMARY", [(0, -0.016), (0.08, -0.016), (0.088, 0), (0.08, 0.016), (0, 0.016)], (x, y, -0.21))
            g.hoop("TRIM", (x, y, -0.21), (0, 1, 0), 0.094, 0.07, 0.014)
        g.tube("TRIM", (x, 1.45, -0.21), (x, 1.52, -0.21), 0.018)
    g.hose("TRIM", [(-0.1, 1.51, -0.21), (-0.07, 1.56, -0.21), (0.07, 1.56, -0.21), (0.1, 1.51, -0.21)], 0.014)
    g.hose("STRAP", [(0.0, 1.55, -0.21), (-0.12, 1.53, -0.17), (-0.2, 1.44, -0.09), (-0.24, 1.3, 0.02)], 0.014)
    g.shoulders("CLOTH2", 1.46, 1.34, "ACCENT", 0.018, 0.022, 55, 125)
    for side in (-1, 1):
        g.strap("STRAP", [(0.11 * side, 1.43), (0.11 * side, 1.25), (0.09 * side, 1.08)], 0.034, 0.02)


def flicker_kaesten(g):
    g.belt("STRAP", 1.04, 0.05)
    for side in (-1, 1):
        a = 66 * side
        p = g.body.round(math.radians(a), 0.95, 0.075, 0.34)
        turn = rotate(a, "Y")
        g.block("PRIMARY", p, (0.075, 0.045, 0.045), turn)
        g.block("TRIM", p + vec((0, 0.043, 0)), (0.08, 0.008, 0.05), turn)
        if g.d["small"]:
            for k in (-0.045, -0.015, 0.015, 0.045):
                q = p + turn @ vec((k, 0.05, 0))
                g.tube("METAL" if k < 0 else "TRIM", q, q + vec((0, 0.05 + 0.6 * abs(k), 0)), 0.009, 0, 6)
    g.tabard("LEATHER", 0.25, 1.03, 0.52, flare=1.15, hem="TRIM", mark=(FORCE, 0.5, 0.065, "CLOTH2"))


def flicker_manometer(g):
    m, r = g.limb("forearm_r", -0.12, 0.012)
    g.cuff("forearm_r", -0.17, -0.07, "STRAP", "TRIM", 0.01)
    out = (m.to_3x3() @ vec((-0.7, 0, 0.7))).normalized()
    g.dial(m @ vec((0, -0.12, 0)) + out * (r + 0.02), out, 0.042)


def flicker_pumpe(g):
    g.add("STRAP", grip_wrap(-0.07, 0.07, 0.016, g.d["fine"], g.d["small"]))
    g.tube("TRIM", (0, GRIP_Y, -0.09), (0, GRIP_Y, 0.12), 0.012)
    g.turned("TRIM", [(0, 0), (0.03, 0), (0.048, 0.03), (0.048, 0.2), (0.036, 0.235), (0.02, 0.25), (0.014, 0.36), (0.022, 0.39), (0, 0.39)], (0, GRIP_Y, 0.1), (0, 0, 1))
    for z in (0.15, 0.28):
        g.hoop("METAL", (0, GRIP_Y, z), (0, 0, 1), 0.053, 0.04, 0.016)
    g.turned("PRIMARY", [(0, 0), (0.05, 0), (0.05, 0.05), (0, 0.05)], (0, GRIP_Y, 0.19), (0, 0, 1))
    g.tube("METAL", (0, GRIP_Y - 0.05, 0.13), (0, GRIP_Y - 0.13, 0.02), 0.009)
    g.tube("STRAP", (-0.04, GRIP_Y - 0.13, 0.02), (0.04, GRIP_Y - 0.13, 0.02), 0.013)


def berta_schulter(g):
    g.pauldron(1, "PRIMARY", "TRIM", 1.25, 2)
    g.collar("CLOTH2", 1.43, 1.52, 0.014, 0.03, 38, "ACCENT")
    g.block("METAL", (0.0, 1.33, -0.14), (0.15, 0.1, 0.03), bevel=0.01)
    g.turned("PRIMARY", [(0, -0.08), (0.05, -0.08), (0.055, -0.06), (0.055, 0.1), (0.035, 0.13), (0, 0.13)], (-0.09, 1.33, -0.2))
    g.hoop("TRIM", (-0.09, 1.33, -0.2), (0, 1, 0), 0.061, 0.045, 0.02)
    g.dial((0.07, 1.35, -0.175), (0, 0, -1), 0.045)
    g.hose("TRIM", [(-0.09, 1.46, -0.2), (-0.15, 1.52, -0.17), (-0.2, 1.46, -0.07)], 0.014)
    for back in (False, True):
        g.strap("STRAP", [(0.12, 1.42), (0.0, 1.25), (-0.12, 1.08)], 0.045, 0.02, back)


def berta_kolben(g):
    m = g.body.frames["upperarm_r"]
    down = (m.to_3x3() @ vec((0, -1, 0))).normalized()
    top = m.translation
    f = lambda s, x=0.0, z=0.0: top + down * s + m.to_3x3() @ vec((x, 0, z))
    g.ball("PRIMARY", f(-0.01), 0.112)
    g.hoop("TRIM", f(0.05), down, 0.105, 0.07, 0.03)
    g.turned("METAL", [(0, 0), (0.082, 0), (0.088, 0.02), (0.088, 0.13), (0.075, 0.15), (0, 0.15)], f(0.05), down)
    g.hoop("TRIM", f(0.12), down, 0.096, 0.08, 0.03)
    for x, z in ((-0.085, 0.03), (-0.085, -0.03)):
        g.tube("TRIM", f(0.02, x, z), f(0.23, x, z), 0.013)
    g.studs("TRIM", [f(0.17, 0.09 * math.cos(a), 0.09 * math.sin(a)) for a in [k * math.pi / 4 for k in range(8)]], down, 0.009)


def berta_schurz(g):
    g.belt("TRIM", 1.04, 0.06)
    g.tabard("LEATHER", 0.3, 1.03, 0.5, flare=1.15, hem="TRIM", mark=(FORCE, 0.5, 0.08, "CLOTH2"))
    g.tabard("CLOTH", 0.34, 1.03, 0.52, back=True, flare=1.25, hem="ACCENT")
    g.pouch(72, 0.98, (0.055, 0.06, 0.03))


def berta_spindel(g):
    c = vec((-0.62, 0, 0.18))
    g.block("METAL", c + vec((0, 0.05, 0)), (0.24, 0.05, 0.17), bevel=0.014)
    g.block("TRIM", c + vec((0, 0.115, 0)), (0.17, 0.018, 0.12))
    for x in (-0.19, 0.19):
        g.tube("PRIMARY", c + vec((x, 0.1, 0)), c + vec((x, 0.74, 0)), 0.034)
        for y in (0.15, 0.43, 0.7):
            g.hoop("TRIM", c + vec((x, y, 0)), (0, 1, 0), 0.045, 0.03, 0.03)
    g.block("METAL", c + vec((0, 0.75, 0)), (0.24, 0.05, 0.07), bevel=0.012)
    g.emblem(FORCE, c + vec((0, 0.75, 0.071)), (0, 0, 1), 0.038, "TRIM")
    g.tube("TRIM", c + vec((0, 0.3, 0)), c + vec((0, 0.98, 0)), 0.028)
    if g.d["small"]:
        for k in range(12):
            g.torus("METAL", c + vec((0, 0.36 + 0.027 * k, 0)), (0.06, 1, 0), 0.029, 0.005, 9)
    g.add("ACCENT", slab([(-0.1, 0.32), (0.1, 0.32), (0.1, 0.27), (0.02, 0.15), (-0.02, 0.15), (-0.1, 0.27)], 0.11, g.d["bevel"], 1, translate(*c)))
    g.wheel("PRIMARY", c + vec((0, 0.98, 0)), (0, 1, 0), 0.17, 4)


run(FORCE, {
    "vorschieber": [("joch", "chest", None, vorschieber_joch), ("platte", "forearm_l", None, vorschieber_platte), ("keil", "hand_r", GRIP, vorschieber_keil), ("schurz", "pelvis", None, vorschieber_schurz)],
    "druckprueferin": [("roehren", "chest", None, prueferin_roehren), ("hueftplatte", "pelvis", None, prueferin_hueftplatte), ("zange", "hand_r", GRIP, prueferin_zange)],
    "schichtflicker": [("balg", "chest", None, flicker_balg), ("kaesten", "pelvis", None, flicker_kaesten), ("manometer", "forearm_r", None, flicker_manometer), ("pumpe", "hand_r", GRIP, flicker_pumpe)],
    "vorarbeiterin_berta_keil": [("schulter", "chest", None, berta_schulter), ("kolben", "upperarm_r", None, berta_kolben), ("schurz", "pelvis", None, berta_schurz), ("spindel", "ground", None, berta_spindel)],
})
