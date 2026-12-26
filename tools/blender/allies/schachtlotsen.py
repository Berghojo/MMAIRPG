"""Die Tiefe: the shaft pilots. Patched olive cloth, ivory, blackened iron and warm lamps; the bell under an arch is their mark."""
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ally_kit import *

FORCE = "schachtlotsen"


def gooseneck(g, foot, height, reach, lamp, side=1):
    """A lamp on a bent pipe rising from the back over one shoulder."""
    x, y, z = foot
    n = 8 if g.d["small"] else 4
    path = [(x, y, z), (x, y + height, z)]
    path += [(x + reach * side * 0.55 * k / n, y + height + reach * 0.5 * math.sin(math.pi * k / n), z + reach * (1 - math.cos(math.pi * k / n)) / 2) for k in range(1, n + 1)]
    g.hose("TRIM", path, 0.0135)
    for v in (0.15, 0.7):
        g.hoop("METAL", (x, y + height * v, z), (0, 1, 0), 0.022, 0.01, 0.025, g.d["fine"])
    end = vec(path[-1])
    g.torus("METAL", end - vec((0, 0.018, 0)), (0, 0, 1), 0.016, 0.004, 8)
    g.lantern(end - vec((0, 0.032, 0)), lamp)


def gassenhalter_schulter(g):
    g.pauldron(1, "LEATHER", "TRIM", 1.25, 2)
    g.cape("CLOTH", 90, 300, 1.48, 1.32, 0.018, 0.03, "STRAP", ragged=0.03)
    g.collar("CLOTH2", 1.43, 1.5, 0.012, 0.03, 40, "STRAP")
    for back in (False, True):
        g.strap("STRAP", [(0.13, 1.42), (0.0, 1.25), (-0.12, 1.08)], 0.045, 0.024, back)


def gassenhalter_laterne(g):
    g.block("STRAP", (-0.06, 1.28, -0.13), (0.07, 0.1, 0.03))
    gooseneck(g, (-0.09, 1.2, -0.18), 0.56, 0.3, 0.12, -1)
    g.turned("TRIM", [(0, -0.09), (0.045, -0.09), (0.05, -0.075), (0.05, 0.06), (0.03, 0.085), (0, 0.085)], (0.03, 1.27, -0.19))
    g.hoop("METAL", (0.03, 1.27, -0.19), (0, 1, 0), 0.055, 0.04, 0.02)


def gassenhalter_gitter(g):
    m, r = g.limb("forearm_l", -0.12, 0.04)
    up = m @ rotate(-90.0, "X")
    for y in (-0.22, -0.13, -0.04):
        g.add("TRIM" if y != -0.13 else "METAL", ring(r + 0.012, r - 0.004, y - 0.008, y + 0.008, g.d["round"], up))
    for k in range(9 if g.d["small"] else 5):
        a = 2 * math.pi * k / (9 if g.d["small"] else 5)
        c, s = math.cos(a) * (r + 0.004), math.sin(a) * (r + 0.004)
        g.tube("METAL", up @ vec((c, s, -0.22)), up @ vec((c, s, -0.04)), 0.0065, 0, 5)
    g.cuff("forearm_l", -0.21, -0.05, "STRAP", "STRAP", 0.006)


def gassenhalter_brecheisen(g):
    g.add("STRAP", grip_wrap(-0.09, 0.09, 0.0165, g.d["fine"], g.d["small"]))
    n = 7 if g.d["small"] else 4
    g.hose("METAL", [(0, GRIP_Y, -0.38), (0, GRIP_Y, 0.52)] + [(0, GRIP_Y - 0.07 * (1 - math.cos(a)), 0.52 + 0.07 * math.sin(a)) for a in [math.radians(125) * k / n for k in range(1, n + 1)]], 0.0145)
    tip = vec((0, GRIP_Y - 0.07 * (1 - math.cos(math.radians(125))), 0.52 + 0.07 * math.sin(math.radians(125))))
    for x in (-0.012, 0.012):
        g.tube("METAL", tip + vec((x * 0.5, 0, 0)), tip + vec((x * 1.7, -0.045, -0.05)), 0.009)
    g.add("METAL", slab([(-0.38, GRIP_Y - 0.014), (-0.38, GRIP_Y + 0.014), (-0.46, GRIP_Y + 0.004), (-0.46, GRIP_Y - 0.004)], 0.02))
    for z in (-0.2, 0.2, 0.44):
        g.hoop("TRIM", (0, GRIP_Y, z), (0, 0, 1), 0.021, 0.01, 0.03, g.d["fine"])


def gassenhalter_schurz(g):
    g.belt("STRAP", 1.04, 0.06)
    g.tabard("CLOTH2", 0.24, 1.03, 0.55, flare=1.15, hem="STRAP", mark=(FORCE, 0.5, 0.07, "LEATHER"))
    g.tabard("CLOTH", 0.3, 1.03, 0.58, back=True, flare=1.2, hem="STRAP")
    g.pouch(70, 0.99, (0.05, 0.055, 0.028))
    g.pouch(-70, 0.99, (0.05, 0.055, 0.028))


def leserin_rechen(g):
    g.tube("TRIM", (-0.03, -0.01, 0), (0.62, -0.01, 0), 0.0135)
    g.tube("STRAP", (-0.05, -0.01, 0), (0.05, -0.01, 0), 0.018)
    for x in (0.12, 0.3, 0.48):
        g.hoop("METAL", (x, -0.01, 0), (1, 0, 0), 0.02, 0.01, 0.022, g.d["fine"])
    for x in (0.02, 0.58):
        g.torus("METAL", (x, -0.04, 0), (0, 0, 1), 0.018, 0.0045, 8)
    g.lantern((0.58, -0.055, 0), 0.105)
    for s in (-1, 1):
        g.hose("METAL", [(0.3, -0.02, 0), (0.3 + 0.03 * s, -0.09, 0), (0.3 + 0.036 * s, -0.24, 0), (0.3 + 0.02 * s, -0.3, 0)], 0.0085)
    g.tube("TRIM", (0.255, -0.09, 0), (0.345, -0.09, 0), 0.0075)
    g.dial((0.3, -0.045, 0.012), (0, 0, 1), 0.024)


def leserin_schurz(g):
    g.belt("STRAP", 1.04, 0.045)
    g.tabard("CLOTH2", 0.19, 1.03, 0.55, flare=1.2, hem="STRAP", mark=(FORCE, 0.55, 0.06, "LEATHER"))
    g.tabard("CLOTH", 0.28, 1.03, 0.5, back=True, flare=1.3, hem="STRAP")
    g.pouch(-64, 0.99)


def leserin_raeder(g):
    p = g.body.round(math.radians(72), 0.95, 0.055, 0.34)
    f = oriented(p, (0, 1, 0), (1, 0, 0.35))
    out = f.to_3x3() @ vec((0, 0, 1))
    points = [f @ vec(q) for q in ((0, 0.055, 0), (-0.065, -0.05, 0), (0.065, -0.05, 0))]
    for a, b in ((0, 1), (1, 2), (2, 0)):
        g.tube("METAL", points[a], points[b], 0.008)
    for k, (p, r) in enumerate(zip(points, (0.036, 0.044, 0.028))):
        g.turned("TRIM", [(0, -0.008), (r, -0.008), (r, 0.008), (0, 0.008)], p + out * 0.012, out)
        for t in range(10 if g.d["small"] else 0):
            a = 2 * math.pi * t / 10
            q = f.to_3x3() @ vec((math.cos(a) * r, math.sin(a) * r, 0.012))
            g.block("TRIM", p + q, (0.006, 0.006, 0.007), f.to_3x3().to_4x4() @ rotate(math.degrees(a), "Z"), 0)
        g.add("METAL", rivet(p + out * 0.02, out, 0.011, 8))


def weiserin_schilder(g):
    g.tube("STRAP", (0.05, 1.06, -0.17), (0.05, 2.02, -0.17), 0.0165)
    g.hoop("TRIM", (0.05, 2.02, -0.17), (0, 1, 0), 0.024, 0.0, 0.03, g.d["fine"])
    for y, s, tilt, slot in ((1.93, -1, 4, "CLOTH2"), (1.78, 1, -5, "CLOTH"), (1.63, -1, -3, "CLOTH2")):
        shape = [(-0.12 * s, 0.05), (0.13 * s, 0.05), (0.205 * s, 0.0), (0.13 * s, -0.05), (-0.12 * s, -0.05), (-0.09 * s, 0)]
        m = translate(0.05, y, -0.2) @ rotate(tilt, "Z")
        g.plate("PRIMARY" if slot == "CLOTH2" else "ACCENT", shape, 0.018, m)
        g.studs("METAL", [m @ vec((0, 0.03, -0.002)), m @ vec((0, -0.03, -0.002))], (0, 0, -1), 0.008)
        for face, dz in ((-1, -0.004), (1, 0.018)):
            mm = m @ translate(0, 0, dz)
            for k in (0, 1):
                x = (0.02 + 0.06 * k) * s
                g.plate("LEATHER", [(x, 0.028), (x + 0.022 * s, 0.028), (x + 0.05 * s, 0), (x + 0.022 * s, -0.028), (x, -0.028), (x + 0.028 * s, 0)], 0.004, mm)
    g.block("STRAP", (0.05, 1.2, -0.14), (0.055, 0.1, 0.03))
    g.collar("CLOTH2", 1.43, 1.52, 0.014, 0.035, 35, "STRAP")
    for side in (-1, 1):
        g.strap("STRAP", [(0.11 * side, 1.43), (0.11 * side, 1.25), (0.08 * side, 1.08)], 0.03, 0.018)


def weiserin_tafel(g):
    m = translate(0, 0.02, 0.05)
    g.plate("STRAP", [(-0.12, 0.2), (0.12, 0.2), (0.12, -0.11), (-0.12, -0.11)], 0.014, m)
    g.plate("PRIMARY", [(-0.105, 0.185), (0.105, 0.185), (0.105, -0.095), (-0.105, -0.095)], 0.008, m @ translate(0, 0, 0.012))
    for k in range(3):
        y = 0.12 - 0.075 * k
        g.plate("ACCENT", [(-0.07, y - 0.02), (0, y + 0.04), (0.07, y - 0.02), (0.07, y - 0.045), (0, y + 0.015), (-0.07, y - 0.045)], 0.005, m @ translate(0, 0, 0.02))
    g.tube("TRIM", (-0.06, 0.225, 0.057), (0.06, 0.225, 0.057), 0.013)
    g.studs("TRIM", [m @ vec((x, y, 0.014)) for x in (-0.112, 0.112) for y in (0.19, -0.1)], (0, 0, 1), 0.009)


def weiserin_taschen(g):
    g.belt("STRAP", 1.04, 0.045)
    for side in (-1, 1):
        p = g.body.round(math.radians(80 * side), 0.89, 0.075, 0.34)
        turn = rotate(80 * side, "Y")
        g.block("STRAP", p, (0.095, 0.085, 0.042), turn, 0.016 if g.d["small"] else 0)
        g.block("LEATHER", p + turn @ vec((0, 0.035, 0.026)), (0.098, 0.055, 0.024), turn)
        g.block("TRIM", p + turn @ vec((0, -0.012, 0.052)), (0.018, 0.016, 0.005), turn)
        g.tube("CLOTH2", p + turn @ vec((-0.05, 0.1, 0)), p + turn @ vec((0.06, 0.115, 0)), 0.02)
    g.tabard("CLOTH2", 0.15, 1.03, 0.62, flare=1.1, hem="STRAP", mark=(FORCE, 0.55, 0.05, "LEATHER"))


def mara_umhang(g):
    g.cape("CLOTH", 40, 320, 1.49, 0.98, 0.022, 0.07, "STRAP", ragged=0.06)
    g.hood("CLOTH", "STRAP")
    if g.d["small"]:
        for angle, y, s, slot in ((160, 1.2, 0.055, "CLOTH2"), (205, 1.1, 0.045, "LEATHER"), (120, 1.12, 0.045, "CLOTH2"), (238, 1.24, 0.04, "CLOTH2")):
            a = math.radians(angle)

            def patch(u, v, a=a, y=y, s=s):
                out = vec((math.sin(a + (u - 0.5) * s * 7), 0, math.cos(a + (u - 0.5) * s * 7)))
                reach = max(((g.body.round(a, h, 0.0) - vec((0, h, g.body.at("spine").z))).length for h in (1.35, 1.25, y)))
                return vec((0, y + (v - 0.5) * 2 * s, g.body.at("spine").z)) + out * (reach + 0.075 - 0.05 * (v - 0.2)), out
            g.add(slot, shell(patch, 3, 2, 0.006))
    p = g.body.front(0, 1.40, 0.05)
    g.turned("TRIM", [(0, -0.01), (0.034, -0.01), (0.036, 0.004), (0, 0.012)], p, (0, 0.2, 1))
    g.emblem(FORCE, p + vec((0, 0, 0.012)), (0, 0.2, 1), 0.022, "PRIMARY")


def mara_schulter(g):
    g.pauldron(1, "LEATHER", "TRIM", 1.3, 2)
    g.block("STRAP", (0.1, 1.3, -0.17), (0.06, 0.08, 0.03))
    gooseneck(g, (0.12, 1.24, -0.22), 0.6, 0.36, 0.13, 1)


def mara_scheinwerfer(g):
    c = vec((0, -0.2, 0.03))
    n = 9 if g.d["small"] else 5
    g.hose("TRIM", [(0.12 * math.cos(math.pi * k / n), -0.13 + 0.12 * math.sin(math.pi * k / n), 0.03) for k in range(n + 1)], 0.0125)
    g.tube("STRAP", (-0.045, -0.01, 0.03), (0.045, -0.01, 0.03), 0.019)
    g.turned("METAL", [(0, -0.12), (0.05, -0.12), (0.1, -0.085), (0.145, -0.03), (0.15, 0.05), (0.13, 0.05), (0.125, 0.02), (0, 0.0)], c, (0, 0, 1))
    g.turned("GLOW", [(0, 0.0), (0.12, 0.012), (0.09, 0.035), (0, 0.05)], c, (0, 0, 1))
    g.hoop("TRIM", c + vec((0, 0, 0.05)), (0, 0, 1), 0.158, 0.13, 0.03)
    for k in range(4 if g.d["small"] else 2):
        a = math.pi * k / (4 if g.d["small"] else 2)
        d = vec((math.cos(a), math.sin(a), 0)) * 0.145
        g.hose("METAL", [c + d + vec((0, 0, 0.06)), c + d * 0.6 + vec((0, 0, 0.095)), c - d * 0.6 + vec((0, 0, 0.095)), c - d + vec((0, 0, 0.06))], 0.006, segments=4)
    for k in range(5):
        a0 = math.radians(100 + 32 * k)
        blade_at = lambda u, v, a0=a0: (c + vec((math.cos(a0 + 0.5 * u) * (0.155 + 0.09 * v), math.sin(a0 + 0.5 * u) * (0.155 + 0.09 * v), 0.045 + 0.05 * v + 0.006 * u)), vec((0, 0, 1)))
        g.add("PRIMARY" if k % 2 else "ACCENT", shell(blade_at, 3 if g.d["small"] else 1, 1, 0.006))
    g.turned("TRIM", [(0, 0), (0.035, 0), (0.035, 0.03), (0, 0.04)], c + vec((0, 0, -0.115)), (0, 0, -1), g.d["fine"])


def mara_schurz(g):
    g.belt("STRAP", 1.04, 0.05)
    g.tabard("CLOTH2", 0.22, 1.03, 0.42, flare=1.25, hem="STRAP", mark=(FORCE, 0.5, 0.075, "LEATHER"))
    g.pouch(62, 0.99)
    for k in range(2):
        p = g.body.round(math.radians(-58 - 20 * k), 0.95, 0.05, 0.34)
        g.bottle("TRIM", p, 0.026, 0.1)


run(FORCE, {
    "gassenhalter": [("schulter", "chest", None, gassenhalter_schulter), ("laterne", "chest", None, gassenhalter_laterne), ("gitter", "forearm_l", None, gassenhalter_gitter), ("brecheisen", "hand_r", GRIP, gassenhalter_brecheisen), ("schurz", "pelvis", None, gassenhalter_schurz)],
    "fallenleserin": [("rechen", "hand_r", PLUMB, lambda g: g.turned_about(rotate(-90, "Y") @ translate(-0.22, 0, 0), leserin_rechen)), ("schurz", "pelvis", None, leserin_schurz), ("raeder", "pelvis", None, leserin_raeder)],
    "wegweiserin": [("schilder", "chest", None, weiserin_schilder), ("tafel", "hand_r", PLUMB, weiserin_tafel), ("taschen", "pelvis", None, weiserin_taschen)],
    "mara_schachtlicht_rinne": [("umhang", "chest", None, mara_umhang), ("schulter", "chest", None, mara_schulter), ("scheinwerfer", "hand_r", PLUMB, mara_scheinwerfer), ("schurz", "pelvis", None, mara_schurz)],
})
