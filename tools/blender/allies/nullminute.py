"""Wissenschaftsbezirk: the null minute. Forest green, ivory, brass instruments; the clock over three ticks is their mark."""
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ally_kit import *

FORCE = "nullminute"


def messwart_rahmen(g):
    x, y0, y1, z = 0.23, 1.12, 1.86, -0.19
    for a, b in (((-x, y0, z), (-x, y1, z)), ((x, y0, z), (x, y1, z)), ((-x, y0, z), (x, y0, z)), ((-x, y1, z), (x, y1, z))):
        g.tube("TRIM", a, b, 0.0165)
    for a, b in (((-x + 0.045, y0, z), (-x + 0.045, y1, z)), ((x - 0.045, y0, z), (x - 0.045, y1, z))):
        g.tube("CLOTH2", a, b, 0.008)
    for px in (-x, x):
        for y in (y0, y1):
            g.block("TRIM", (px, y, z), (0.036, 0.036, 0.026))
            g.add("METAL", rivet((px, y, z - 0.026), (0, 0, -1), 0.014, 8))
            g.add("METAL", rivet((px, y, z + 0.026), (0, 0, 1), 0.014, 8))
        for k in range(7 if g.d["small"] else 0):
            g.block("METAL", (px * 0.93, 1.2 + 0.09 * k, z - 0.014), (0.016 if k % 2 else 0.026, 0.003, 0.004), bevel=0)
    g.block("STRAP", (0, 1.27, -0.135), (0.13, 0.1, 0.03))
    g.block("TRIM", (0, 1.36, -0.175), (0.21, 0.014, 0.01))
    g.turned("TRIM", [(0, -0.012), (0.06, -0.012), (0.066, 0), (0.06, 0.012), (0, 0.012)], (0, 1.24, -0.18), (0, 0, -1))
    g.emblem(FORCE, (0, 1.24, -0.193), (0, 0, -1), 0.045, "PRIMARY")
    for side in (-1, 1):
        g.strap("STRAP", [(0.11 * side, 1.43), (0.115 * side, 1.25), (0.08 * side, 1.08)], 0.034, 0.016)
    g.collar("CLOTH2", 1.43, 1.51, 0.012, 0.03, 35, "TRIM")


def messwart_messlatte(g):
    g.tube("STRAP", (0, -0.85, 0), (0, 0.62, 0), 0.0155)
    for y in (-0.84, -0.45, -0.09, 0.09, 0.3, 0.6):
        g.hoop("TRIM", (0, y, 0), (0, 1, 0), 0.0215, 0.012, 0.03, g.d["fine"])
    s = 0.085
    c = vec((0, 0.74, 0))
    for a, b in (((-s, -s), (s, -s)), ((s, -s), (s, s)), ((s, s), (-s, s)), ((-s, s), (-s, -s))):
        g.tube("TRIM", c + vec((*a, 0)), c + vec((*b, 0)), 0.013)
    for x in (-s, s):
        for y in (-s, s):
            g.block("TRIM", c + vec((x, y, 0)), (0.02, 0.02, 0.018))
    g.tube("METAL", c + vec((-s, 0, 0)), c + vec((s, 0, 0)), 0.0035, 0, 4)
    g.tube("METAL", c + vec((0, -s, 0)), c + vec((0, s, 0)), 0.0035, 0, 4)
    g.torus("ACCENT", c, (0, 0, 1), 0.036, 0.005, 12)
    for k in range(8 if g.d["small"] else 0):
        g.block("PRIMARY", (0.0, 0.14 + 0.05 * k, 0.016), (0.011 if k % 2 else 0.018, 0.003, 0.003), bevel=0)


def messwart_koecher(g):
    g.belt("STRAP", 1.04, 0.05)
    base, up = vec((0.2, 0.86, -0.1)), vec((0.28, 1, -0.22)).normalized()
    g.turned("STRAP", [(0, 0), (0.045, 0), (0.055, 0.02), (0.06, 0.26), (0.048, 0.26), (0.048, 0.24), (0, 0.24)], base, up)
    for h in (0.04, 0.23):
        g.hoop("TRIM", base + up * h, up, 0.066, 0.05, 0.022)
    for k, (dx, dz, h) in enumerate(((0.018, 0.01, 0.42), (-0.02, 0.012, 0.38), (0.0, -0.022, 0.35))):
        a = base + vec((dx, 0, dz))
        g.tube("PRIMARY", a + up * 0.2, a + up * h, 0.017)
        g.hoop("ACCENT", a + up * (h - 0.03), up, 0.0195, 0.01, 0.012, g.d["fine"])
    g.pouch(-64, 0.99)


def messwart_schurz(g):
    g.tabard("CLOTH2", 0.25, 1.03, 0.5, flare=1.2, hem="ACCENT", mark=(FORCE, 0.5, 0.07, "CLOTH"))
    g.tabard("CLOTH", 0.32, 1.03, 0.52, back=True, flare=1.25, hem="TRIM")


def phasen_schiene(g):
    g.tube("STRAP", (-0.05, 0, 0), (0.05, 0, 0), 0.0175)
    g.block("TRIM", (0.13, 0.0, 0), (0.42, 0.017, 0.0065))
    for x in (-0.29, 0.55):
        g.hoop("TRIM", (x, 0, 0), (0, 0, 1), 0.075, 0.057, 0.036)
        g.turned("PRIMARY", [(0, -0.008), (0.057, -0.004), (0.057, 0.004), (0, 0.012)], (x, 0, 0), (0, 0, 1))
        g.torus("METAL", (x, 0, 0.014), (0, 0, 1), 0.03, 0.0035, 10)
        g.add("TRIM", rivet((x, 0.075, 0), (0, 1, 0), 0.012, 7))
    g.tube("TRIM", (0.13, 0.04, -0.06), (0.13, 0.04, 0.05), 0.023)
    g.hoop("METAL", (0.13, 0.04, -0.06), (0, 0, 1), 0.03, 0.015, 0.02, g.d["fine"])
    g.block("ACCENT", (0.33, 0, 0.01), (0.024, 0.026, 0.01))
    for k in range(17 if g.d["small"] else 0):
        g.block("METAL", (-0.19 + 0.04 * k, -0.007, 0.0075), (0.0015, 0.009 if k % 4 else 0.014, 0.001), bevel=0)


def phasen_stativ(g):
    g.belt("STRAP", 1.045, 0.04)
    top = g.body.round(math.radians(84), 1.0, 0.05, 0.34)
    for k, (dx, dz) in enumerate(((0, 0.022), (0.02, -0.014), (-0.02, -0.014))):
        g.tube("STRAP", top + vec((dx, 0.04, dz)), top + vec((dx * 1.4 + 0.02, -0.4, dz * 1.4 - 0.02)), 0.0115)
        g.hoop("TRIM", top + vec((dx * 1.4 + 0.02, -0.4, dz * 1.4 - 0.02)), (0, 1, 0), 0.016, 0.006, 0.03, g.d["fine"])
        g.hoop("TRIM", top + vec((dx * 1.2 + 0.01, -0.18, dz * 1.2 - 0.01)), (0, 1, 0), 0.0155, 0.006, 0.024, g.d["fine"])
    g.turned("TRIM", [(0, 0), (0.04, 0), (0.04, 0.03), (0.02, 0.045), (0, 0.045)], top + vec((0, 0.03, 0)))
    p = g.body.round(math.radians(-46), 0.96, 0.03, 0.34)
    g.chain(p + vec((0, 0.08, -0.005)), p + vec((0, 0.025, 0)), 0.0035)
    g.dial(p, (p.x, 0, p.z), 0.03)
    g.pouch(-74, 0.99)


def phasen_kragen(g):
    g.collar("CLOTH", 1.43, 1.56, 0.012, 0.045, 38, "TRIM")
    g.shoulders("CLOTH2", 1.455, 1.36, "TRIM", 0.014, 0.015, 58, 125)
    g.tabard("CLOTH2", 0.12, 1.40, 1.07, flare=0.8, hem="TRIM", lift=0.018)
    if g.d["small"]:
        for y in (1.34, 1.27, 1.2, 1.13):
            g.add("TRIM", rivet(g.body.front(0, y, 0.028), (0, 0, 1), 0.01, 8))


def phasen_schurz(g):
    g.tabard("CLOTH2", 0.18, 1.02, 0.32, flare=1.35, hem="TRIM", point=0.12, mark=(FORCE, 0.55, 0.06, "CLOTH"))
    g.tabard("CLOTH", 0.3, 1.02, 0.34, back=True, flare=1.5, hem="TRIM", point=0.08)


def drum(g, centre, axis, radius, length, bars=True):
    a = vec(axis).normalized()
    c = vec(centre)
    g.turned("CLOTH2", [(0, -length / 2), (radius, -length / 2), (radius, length / 2), (0, length / 2)], c, a)
    for e in (-1, 1):
        g.turned("TRIM", [(0, -0.012), (radius * 1.16, -0.012), (radius * 1.2, 0), (radius * 1.16, 0.012), (0, 0.012)], c + a * (length / 2 * e), a)
        g.turned("METAL", [(0, 0), (radius * 0.3, 0), (radius * 0.24, 0.026), (0, 0.03)], c + a * (length / 2 + 0.01) * e, a * e, g.d["fine"])
    if bars and g.d["small"]:
        for k in range(3):
            g.hoop("ACCENT", c + a * length * (-0.28 + 0.28 * k), a, radius * 1.012, radius * 0.9, length * 0.03)


def protokoll_walze(g):
    drum(g, (0, 1.4, -0.21), (1, 0, 0), 0.088, 0.48)
    for x in (-0.13, 0.13):
        g.block("STRAP", (x, 1.32, -0.13), (0.026, 0.09, 0.03))
    g.block("TRIM", (0, 1.27, -0.2), (0.24, 0.015, 0.05))

    def sheet(u, v):
        return vec((-0.16 + 0.32 * u, 1.36 - 0.3 * v, -0.3 - 0.03 * math.sin(v * 3.0))), vec((0, 0, -1))
    g.add("CLOTH2", shell(sheet, 2, 6 if g.d["small"] else 2, 0.004))
    for k in range(6 if g.d["small"] else 0):
        g.block("ACCENT", (-0.02 + 0.03 * (k % 2), 1.3 - 0.036 * k, -0.312 - 0.028 * math.sin((1.36 - 1.3 + 0.036 * k) / 0.3 * 3)), (0.1 - 0.02 * (k % 3), 0.004, 0.0035), bevel=0)
    g.collar("CLOTH2", 1.42, 1.5, 0.018, 0.055, 30, "ACCENT")
    p = g.body.front(0, 1.39, 0.03)
    g.turned("TRIM", [(0, -0.008), (0.022, -0.008), (0.024, 0.004), (0, 0.01)], p, (0, 0.3, 1))
    for side in (-1, 1):
        g.strap("STRAP", [(0.115 * side, 1.43), (0.12 * side, 1.25), (0.08 * side, 1.08)], 0.034, 0.016)


def protokoll_walzen(g):
    g.belt("STRAP", 1.04, 0.05)
    for side in (-1, 1):
        p = g.body.round(math.radians(84 * side), 0.94, 0.085, 0.34)
        drum(g, p, (0, 1, 0), 0.056, 0.15)
        g.tube("STRAP", p + vec((0, 0.09, 0)), g.body.round(math.radians(84 * side), 1.05, 0.0, 0.34), 0.012)
    g.tabard("CLOTH2", 0.19, 1.03, 0.6, flare=1.1, hem="ACCENT", mark=(FORCE, 0.55, 0.06, "CLOTH"))


def protokoll_register(g):
    m = translate(0, 0.03, 0.05)
    g.plate("STRAP", [(-0.125, 0.19), (0.125, 0.19), (0.125, -0.15), (-0.125, -0.15)], 0.02, m)
    g.plate("PRIMARY", [(-0.108, 0.165), (0.108, 0.165), (0.108, -0.135), (-0.108, -0.135)], 0.006, m @ translate(0, 0, 0.018))
    for k in range(7 if g.d["small"] else 0):
        w = (0.085, 0.07, 0.08, 0.05)[k % 4]
        g.block("ACCENT", m @ vec((-0.095 + w, 0.13 - 0.04 * k, 0.025)), (w, 0.005, 0.002), bevel=0)
    g.block("TRIM", m @ vec((0, 0.19, 0.016)), (0.055, 0.016, 0.016))
    g.tube("TRIM", m @ vec((0.14, -0.1, 0.02)), m @ vec((0.14, 0.13, 0.02)), 0.0075)
    g.studs("TRIM", [m @ vec((x, y, 0.019)) for x in (-0.116, 0.116) for y in (0.18, -0.142)], (0, 0, 1), 0.009)


def severin_revers(g):
    g.collar("CLOTH", 1.43, 1.56, 0.012, 0.045, 40, "TRIM")
    for side in (-1, 1):
        g.strap("CLOTH2", [(0.055 * side, 1.44), (0.09 * side, 1.34), (0.06 * side, 1.2), (0.03 * side, 1.08)], 0.055, 0.014)
    g.shoulders("CLOTH", 1.46, 1.34, "TRIM", 0.018, 0.022, 55, 128)
    p = g.body.front(0, 1.41, 0.02)
    g.turned("ACCENT", [(0, -0.008), (0.02, -0.008), (0.014, 0.008), (0, 0.01)], p, (0, 0.3, 1), g.d["fine"])
    a, b = g.body.front(-0.075, 1.13, 0.03), g.body.front(0.02, 1.16, 0.03)
    mid = (a + b) / 2 - vec((0, 0.05, -0.015))
    g.hose("TRIM", [a, (a + mid) / 2 - vec((0, 0.015, 0)), mid, (b + mid) / 2 - vec((0, 0.015, 0)), b], 0.004, segments=4)
    g.dial(a, (0, 0, 1), 0.024)


def severin_schurz(g):
    g.belt("STRAP", 1.05, 0.04)
    for side in (-1, 1):
        g.panel("CLOTH", lambda v, side=side: tuple(sorted((0.015 * side + 0.01 * side * v, (0.15 + 0.06 * v) * side))), 0.28, 1.04, 0.034, back=True, follow=0.0, hem="TRIM", point=0.05)
    g.tabard("CLOTH2", 0.16, 1.03, 0.52, flare=1.1, hem="TRIM", point=0.1, mark=(FORCE, 0.5, 0.055, "CLOTH"))


def severin_uhrwerk(g):
    c = vec((-0.6, 0, 0.18))
    g.turned("STRAP", [(0, 0), (0.2, 0), (0.21, 0.02), (0.19, 0.05), (0.15, 0.08), (0.14, 0.36), (0.17, 0.4), (0.19, 0.42), (0.19, 0.45), (0, 0.45)], c)
    for y, r in ((0.05, 0.205), (0.21, 0.152), (0.43, 0.2)):
        g.hoop("TRIM", c + vec((0, y, 0)), (0, 1, 0), r, 0.12, 0.024)
    g.emblem(FORCE, c + vec((0, 0.29, 0.148)), (0, 0, 1), 0.055, "PRIMARY")
    o = c + vec((0, 0.72, 0))
    g.tube("TRIM", c + vec((0, 0.45, 0)), o - vec((0, 0.2, 0)), 0.02)
    g.torus("TRIM", o, (0, 0, 1), 0.245, 0.013)
    g.torus("TRIM", o, (0.3, 1, 0.25), 0.225, 0.0105)
    g.torus("ACCENT", o, (-0.5, 0.8, 0.4), 0.205, 0.009)
    g.torus("METAL", o, (1, 0.2, 0.4), 0.215, 0.0075)
    g.tube("METAL", o - vec((0, 0.26, 0)), o + vec((0, 0.26, 0)), 0.0075)
    g.ball("TRIM", o + vec((0, 0.27, 0)), 0.024)
    g.turned("TRIM", [(0, -0.026), (0.1, -0.026), (0.112, -0.012), (0.112, 0.012), (0.1, 0.026), (0, 0.026)], o, (0, 0, 1))
    g.turned("PRIMARY", [(0, 0), (0.095, 0), (0.095, 0.005), (0, 0.005)], o + vec((0, 0, 0.026)), (0, 0, 1))
    if g.d["small"]:
        for k in range(12):
            a = math.pi * k / 6
            g.block("METAL", o + vec((0.08 * math.cos(a), 0.08 * math.sin(a), 0.033)), (0.009, 0.0025, 0.002), rotate(30 * k, "Z"), 0)
    g.block("METAL", o + vec((0, 0.028, 0.034)), (0.005, 0.034, 0.002), bevel=0)
    g.block("ACCENT", o + vec((0.02, 0.0, 0.036)), (0.026, 0.004, 0.002), bevel=0)
    for angle, r in ((40, 0.245), (200, 0.245)):
        a = math.radians(angle)
        g.ball("GLOW", o + vec((r * math.cos(a), r * math.sin(a), 0)), 0.022)


run(FORCE, {
    "messwart": [("rahmen", "chest", None, messwart_rahmen), ("messlatte", "hand_r", PLUMB, messwart_messlatte), ("koecher", "pelvis", None, messwart_koecher), ("schurz", "pelvis", None, messwart_schurz)],
    "phasenvermesserin": [("schiene", "hand_r", PLUMB, lambda g: g.turned_about(rotate(-90, "Y"), phasen_schiene)), ("stativ", "pelvis", None, phasen_stativ), ("kragen", "chest", None, phasen_kragen), ("schurz", "pelvis", None, phasen_schurz)],
    "protokollantin": [("walze", "chest", None, protokoll_walze), ("walzen", "pelvis", None, protokoll_walzen), ("register", "hand_r", PLUMB, protokoll_register)],
    "professor_severin_null": [("revers", "chest", None, severin_revers), ("schurz", "pelvis", None, severin_schurz), ("uhrwerk", "ground", None, severin_uhrwerk)],
})
