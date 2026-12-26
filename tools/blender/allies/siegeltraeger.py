"""Innenstadt: the seal bearers. Burgundy, ivory enamel, brass; the arch behind the neck is their mark."""
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ally_kit import *

FORCE = "siegeltraeger"


def arch(g, width, top, foot, slot, wire, depth=-0.17, lean=0.0):
    n = 16 if g.d["small"] else 8
    half = width / 2
    path = [(-half, foot, depth), (-half, top - half, depth)]
    path += [(half * math.cos(a), top - half + half * math.sin(a), depth + lean) for a in [math.pi - math.pi * k / n for k in range(1, n)]]
    path += [(half, top - half, depth), (half, foot, depth)]
    g.hose(slot, path, wire)
    return path


def gardist_mantel(g):
    g.cape("CLOTH2", 58, 302, 1.47, 1.33, 0.016, 0.03, "TRIM")
    g.collar("CLOTH", 1.44, 1.53, 0.012, 0.02, 25)
    g.pauldron(1, "PRIMARY", "TRIM", 0.95)
    g.pauldron(-1, "PRIMARY", "TRIM", 0.95)
    if g.d["small"]:
        for y in (1.38, 1.31, 1.24, 1.17):
            for x in (-0.05, 0.05):
                g.add("TRIM", rivet(g.body.front(x, y, 0.006), (0, 0, 1), 0.011, 8))


def gardist_bogen(g):
    arch(g, 0.35, 1.87, 1.40, "TRIM", 0.017)
    arch(g, 0.275, 1.825, 1.42, "CLOTH2", 0.010)
    g.block("TRIM", (0, 1.41, -0.17), (0.2, 0.018, 0.014))
    g.block("STRAP", (0, 1.33, -0.115), (0.09, 0.075, 0.03))
    for x in (-0.195, 0.195):
        g.tube("TRIM", (x, 1.40, -0.17), (x, 1.70, -0.17), 0.012)
        g.ball("TRIM", (x, 1.725, -0.17), 0.024)
        for y in (1.47, 1.62):
            g.hoop("TRIM", (x, y, -0.17), (0, 1, 0), 0.02, 0.01, 0.018, g.d["fine"])
    g.turned("TRIM", [(0, -0.014), (0.034, -0.014), (0.034, 0.012), (0.02, 0.022), (0, 0.022)], (0, 1.875, -0.17), (0, 0, 1), g.d["fine"])


def gardist_schild(g):
    m, r = g.limb("forearm_l", -0.13, 0.03)
    out = (m.to_3x3() @ vec((1, 0, 0))).normalized()
    centre = m @ vec((0, -0.13, 0)) + out * (r + 0.02)
    f = oriented(centre, m.to_3x3() @ vec((0, 1, 0)), out)
    eight = [(math.cos(math.radians(22.5 + 45 * k)), math.sin(math.radians(22.5 + 45 * k))) for k in range(8)]
    g.plate("TRIM", [(0.185 * x, 0.185 * y) for x, y in eight], 0.014, f)
    g.plate("PRIMARY", [(0.166 * x, 0.166 * y) for x, y in eight], 0.014, f @ translate(0, 0, 0.008))
    g.plate("ACCENT", [(0.108 * x, 0.108 * y) for x, y in eight], 0.012, f @ translate(0, 0, 0.014))
    g.emblem(FORCE, f @ vec((0, -0.004, 0.025)), out, 0.075, "TRIM")
    g.studs("TRIM", [f @ vec((0.176 * x, 0.176 * y, 0.013)) for x, y in eight], out, 0.007)
    g.cuff("forearm_l", -0.17, -0.09, "STRAP", "TRIM", 0.008)


def gardist_stab(g):
    g.add("STRAP", grip_wrap(-0.085, 0.085, 0.016, g.d["fine"], g.d["small"]))
    g.tube("METAL", (0, GRIP_Y, -0.13), (0, GRIP_Y, 0.38), 0.0125)
    g.turned("TRIM", [(0, 0), (0.024, 0), (0.028, 0.02), (0.018, 0.035), (0, 0.035)], (0, GRIP_Y, -0.155), (0, 0, 1), g.d["fine"])
    g.turned("TRIM", [(0.0125, 0), (0.026, 0.01), (0.026, 0.03), (0.016, 0.045), (0.016, 0.055), (0.036, 0.07), (0.042, 0.1), (0.042, 0.125), (0.034, 0.135), (0, 0.135)], (0, GRIP_Y, 0.33), (0, 0, 1))
    g.turned("ACCENT", [(0, 0), (0.033, 0), (0.033, 0.012), (0, 0.012)], (0, GRIP_Y, 0.463), (0, 0, 1))
    g.emblem(FORCE, (0, GRIP_Y, 0.474), (0, 0, 1), 0.026, "TRIM")
    if g.d["small"]:
        g.studs("TRIM", [(0.041 * math.cos(a), GRIP_Y + 0.041 * math.sin(a), 0.443) for a in [k * math.pi / 4 for k in range(8)]], (0, 0, 1), 0.006)


def gardist_schurz(g):
    g.belt("STRAP", 1.04, 0.05)
    g.tabard("CLOTH", 0.2, 1.03, 0.56, flare=1.15, hem="TRIM", point=0.1, mark=(FORCE, 0.62, 0.055, "CLOTH2"))
    g.tabard("CLOTH", 0.22, 1.03, 0.56, back=True, flare=1.2, hem="TRIM", point=0.1)
    g.pouch(62, 1.0)
    g.pouch(-68, 1.0, (0.036, 0.05, 0.022))


def prueferin_kragen(g):
    g.collar("LEATHER", 1.43, 1.56, 0.012, 0.045, 38, "TRIM")
    g.shoulders("CLOTH2", 1.455, 1.37, "TRIM", 0.014, 0.012, 58, 128)
    for side in (-1, 1):
        g.strap("CLOTH", [(0.05 * side, 1.43), (0.085 * side, 1.33), (0.04 * side, 1.2), (0.02 * side, 1.08)], 0.045, 0.014)
    p = g.body.front(0, 1.41, 0.02)
    g.turned("TRIM", [(0, -0.008), (0.018, -0.008), (0.02, 0.004), (0, 0.008)], p, (0, 0.3, 1))


def prueferin_zirkel(g):
    g.ball("TRIM", (0, 0.055, 0), 0.026)
    g.tube("STRAP", (0, -0.06, 0), (0, 0.04, 0), 0.015)
    g.tube("TRIM", (0, -0.2, 0), (0, -0.05, 0), 0.02)
    g.turned("TRIM", [(0, -0.03), (0.085, -0.03), (0.092, -0.018), (0.092, 0.018), (0.085, 0.03), (0, 0.03)], (0, -0.27, 0), (0, 0, 1))
    for f in (-1, 1):
        g.hoop("CLOTH2", (0, -0.27, 0.031 * f), (0, 0, 1), 0.07, 0.052, 0.012)
        g.turned("ACCENT", [(0, 0), (0.05, 0), (0.05, 0.006), (0.02, 0.014), (0, 0.014)], (0, -0.27, 0.028 * f), (0, 0, f))
    for side in (-1, 1):
        g.block("TRIM", (0.052 * side, -0.375, 0), (0.024, 0.04, 0.02))
        g.turned("TRIM", [(0, 0), (0.017, 0), (0.0135, 0.2), (0.004, 0.42), (0, 0.42)], (0.052 * side, -0.4, 0), (-0.05 * side, -1, 0), g.d["fine"])
        g.hoop("METAL", (0.05 * side, -0.48, 0), (0, 1, 0), 0.022, 0.012, 0.02, g.d["fine"])


def prueferin_patronen(g):
    g.belt("STRAP", 1.045, 0.04)
    for k, angle in enumerate((-34, -46, -58)):
        p = g.body.round(math.radians(angle), 0.985, 0.04, 0.32)
        g.turned("ACCENT", [(0, -0.065), (0.02, -0.065), (0.023, -0.055), (0.023, 0.045), (0, 0.045)], p, (0, 1, 0), g.d["fine"])
        for y in (-0.055, 0.045):
            g.hoop("TRIM", p + vec((0, y, 0)), (0, 1, 0), 0.026, 0.012, 0.018, g.d["fine"])
    g.pouch(-84, 0.99, (0.045, 0.05, 0.024))
    g.pouch(66, 0.99, (0.04, 0.05, 0.024))


def prueferin_schurz(g):
    g.tabard("CLOTH2", 0.17, 1.02, 0.42, flare=1.25, hem="TRIM", point=0.16, mark=(FORCE, 0.6, 0.05, "CLOTH"))
    g.tabard("CLOTH", 0.3, 1.02, 0.44, back=True, flare=1.45, hem="TRIM", point=0.1)
    g.tabard("CLOTH2", 0.18, 1.02, 0.38, back=True, flare=1.3, lift=0.062, hem="TRIM", point=0.16, mark=(FORCE, 0.6, 0.05, "CLOTH"))


def versorger_kapuze(g):
    g.shoulders("CLOTH2", 1.46, 1.29, "STRAP", 0.02, 0.03, 48, 140)
    g.hood("CLOTH", "CLOTH")
    p = g.body.front(0, 1.40, 0.035)
    g.turned("TRIM", [(0, -0.01), (0.03, -0.01), (0.032, 0.004), (0.02, 0.012), (0, 0.012)], p, (0, 0.2, 1))
    for back in (False, True):
        g.strap("STRAP", [(-0.12, 1.42), (0.0, 1.24), (0.13, 1.07)], 0.034, 0.034, back)
    g.strap("STRAP", [(0.12, 1.42), (0.0, 1.24), (-0.13, 1.07)], 0.034, 0.03, True)


def versorger_kanister(g):
    g.belt("STRAP", 1.05, 0.05)
    for angle in (52, -52, 140, -140):
        side = 1 if angle > 0 else -1
        p = g.body.round(math.radians(angle), 0.965, 0.075, 0.34)
        g.bottle("TRIM", p, 0.07, 0.2, 0.32, "LEATHER", "TRIM")
        g.hose("STRAP", [p + vec((0, 0.1, 0)), g.body.round(math.radians(angle), 1.05, 0.02, 0.32)], 0.008)


def versorger_schurz(g):
    g.panel("CLOTH2", lambda v: (-0.1 - 0.06 * min(1, v * 2.2), 0.1 + 0.06 * min(1, v * 2.2)), 0.5, 1.33, 0.026, follow=0.0, hem="STRAP")
    p = g.body.front(0, 0.84, 0.07)
    g.block("CLOTH2", p, (0.085, 0.105, 0.006))
    g.emblem(FORCE, p + vec((0, 0, 0.006)), (0, 0, 1), 0.065, "CLOTH")
    if g.d["small"]:
        g.hose("STRAP", [p + vec((x, y, 0.005)) for x, y in ((-0.085, -0.105), (0.085, -0.105), (0.085, 0.105), (-0.085, 0.105))], 0.003, closed=True, segments=4)
        q = g.body.front(0, 1.05, 0.05, True)
        for side in (-1, 1):
            g.torus("CLOTH2", q + vec((0.045 * side, 0.01, 0)), (0.2 * side, 0.1, 1), 0.035, 0.013, 9)
            g.plate("CLOTH2", [(0, 0), (0.05 * side, -0.02), (0.09 * side, -0.3), (0.03 * side, -0.32)], 0.008, translate(*q))


def versorger_laterne(g):
    n = 14 if g.d["small"] else 7
    outer = [(-0.12 + 0.165 * math.cos(a), -0.17 + 0.165 * math.sin(a)) for a in [math.radians(65 + 235 * k / n) for k in range(n + 1)]]
    inner = [(-0.105 + 0.125 * math.cos(a), -0.17 + 0.128 * math.sin(a)) for a in [math.radians(300 - 235 * k / n) for k in range(n + 1)]]
    g.plate("TRIM", outer + inner, 0.024, translate(0.06, 0, -0.012))
    g.tube("STRAP", (0, -0.01, -0.05), (0, -0.01, 0.05), 0.014)
    g.hose("TRIM", [(0, -0.01, 0), (0.0, -0.035, 0), (0.012, -0.06, 0)], 0.007)
    g.torus("METAL", (0.012, -0.075, 0), (0, 0, 1), 0.018, 0.004, 8)
    g.lantern((0.012, -0.09, 0), 0.11)


def adelheid_rahmen(g):
    arch(g, 0.36, 1.93, 1.42, "TRIM", 0.019)
    arch(g, 0.275, 1.88, 1.44, "CLOTH2", 0.011)
    g.block("TRIM", (0, 1.43, -0.17), (0.21, 0.02, 0.015))
    g.block("STRAP", (0, 1.35, -0.115), (0.08, 0.075, 0.03))
    for x in (-0.205, 0.205):
        g.tube("TRIM", (x, 1.42, -0.17), (x, 1.70 if x < 0 else 1.79, -0.17), 0.013)
        g.ball("TRIM", (x, 1.73 if x < 0 else 1.82, -0.17), 0.027)
        for y in (1.5, 1.65):
            g.hoop("TRIM", (x, y, -0.17), (0, 1, 0), 0.023, 0.01, 0.02, g.d["fine"])
    g.turned("TRIM", [(0, -0.016), (0.042, -0.016), (0.042, 0.014), (0.026, 0.026), (0, 0.026)], (0, 1.94, -0.17), (0, 0, 1), g.d["fine"])
    g.ball("GLOW", (0, 1.94, -0.145), 0.017)


def adelheid_mantel(g):
    g.collar("CLOTH2", 1.42, 1.55, 0.012, 0.045, 40, "TRIM")
    g.cape("CLOTH", 48, 262, 1.47, 1.2, 0.018, 0.04, "TRIM", slope=0.08)
    g.pauldron(-1, "PRIMARY", "TRIM", 0.95)
    p = g.body.front(0, 1.40, 0.022)
    g.turned("TRIM", [(0, -0.01), (0.028, -0.01), (0.03, 0.002), (0, 0.008)], p, (0, 0.3, 1))
    g.turned("ACCENT", [(0, 0), (0.018, 0), (0.012, 0.01), (0, 0.012)], p + vec((0, 0.002, 0.004)), (0, 0.3, 1), g.d["fine"])
    for side in (-1, 1):
        g.strap("CLOTH2", [(0.035 * side, 1.38), (0.04 * side, 1.25), (0.03 * side, 1.08)], 0.05, 0.012)


def adelheid_schurz(g):
    g.belt("TRIM", 1.05, 0.04)
    g.panel("CLOTH2", lambda v: (-0.1 - 0.02 * v, 0.02 + 0.2 * v), 0.26, 1.04, 0.032, follow=0.0, hem="TRIM", point=0.12)
    g.tabard("CLOTH", 0.4, 1.04, 0.2, back=True, flare=1.75, hem="TRIM", point=0.08)
    g.tabard("CLOTH2", 0.2, 1.04, 0.24, back=True, flare=1.6, lift=0.07, hem="TRIM", point=0.16, mark=(FORCE, 0.55, 0.07, "CLOTH"))


def adelheid_armschienen(g):
    g.cuff("forearm_l", -0.2, -0.05, "PRIMARY", "TRIM", 0.012)


def adelheid_presse(g):
    c = vec((-0.46, 0.36, 0.16))
    for z in (-0.07, 0.07):
        for x in (-0.17, 0.17):
            g.block("TRIM", c + vec((x, -0.325, z)), (0.045, 0.03, 0.03))
        g.block("TRIM", c + vec((0, -0.3, z)), (0.2, 0.022, 0.02))
    g.turned("METAL", [(0, -0.09), (0.225, -0.09), (0.25, -0.07), (0.25, 0.07), (0.225, 0.09), (0, 0.09)], c, (0, 0, 1), g.d["round"] + 6)
    for f in (-1, 1):
        g.hoop("TRIM", c + vec((0, 0, 0.09 * f)), (0, 0, 1), 0.265, 0.2, 0.045, g.d["round"] + 6)
        g.turned("ACCENT", [(0, 0), (0.2, 0), (0.2, 0.012), (0, 0.012)], c + vec((0, 0, 0.09 * f)), (0, 0, f), g.d["round"] + 6)
        g.emblem(FORCE, c + vec((0, 0, 0.102 * f)), (0, 0, f), 0.12, "CLOTH2")
        g.studs("TRIM", [c + vec((0.232 * math.cos(a), 0.232 * math.sin(a), 0.112 * f)) for a in [k * math.pi / 6 for k in range(12)]], (0, 0, f), 0.011)
    for x in (-0.255, 0.255):
        g.block("TRIM", c + vec((x, 0, 0)), (0.03, 0.06, 0.05))
    for x in (-0.115, 0.115):
        g.tube("TRIM", c + vec((x, 0.2, 0)), c + vec((x, 0.44, 0)), 0.021)
        g.hoop("TRIM", c + vec((x, 0.3, 0)), (0, 1, 0), 0.032, 0.015, 0.03, g.d["fine"])
        g.block("TRIM", c + vec((x, 0.45, 0)), (0.032, 0.026, 0.032))
    g.tube("TRIM", c + vec((-0.16, 0.45, 0)), c + vec((0.16, 0.45, 0)), 0.017)
    g.turned("TRIM", [(0, 0), (0.075, 0), (0.06, 0.03), (0.032, 0.05), (0.03, 0.17), (0, 0.17)], c + vec((0, 0.24, 0)))


run(FORCE, {
    "siegelgardist": [("mantel", "chest", None, gardist_mantel), ("bogen", "chest", None, gardist_bogen), ("schild", "forearm_l", None, gardist_schild), ("stab", "hand_r", GRIP, gardist_stab), ("schurz", "pelvis", None, gardist_schurz)],
    "siegelprueferin": [("kragen", "chest", None, prueferin_kragen), ("zirkel", "hand_r", PLUMB, prueferin_zirkel), ("patronen", "pelvis", None, prueferin_patronen), ("schurz", "pelvis", None, prueferin_schurz)],
    "stadtversorger": [("kapuze", "chest", None, versorger_kapuze), ("kanister", "pelvis", None, versorger_kanister), ("schurz", "pelvis", None, versorger_schurz), ("laterne", "hand_r", PLUMB, versorger_laterne)],
    "siegelmeisterin_adelheid_voss": [("rahmen", "chest", None, adelheid_rahmen), ("mantel", "chest", None, adelheid_mantel), ("schurz", "pelvis", None, adelheid_schurz), ("armschienen", "forearm_l", None, adelheid_armschienen), ("presse", "ground", None, adelheid_presse)],
})
