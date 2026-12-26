"""Atoxic: the last line. Ivory enamel, crimson, cast iron and brass pipework; the valve between two pipes is their mark."""
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ally_kit import *

FORCE = "letzte_leitung"


def pipe_loop(g, points, radius, cuffs=(0, -1)):
    g.hose("METAL", points, radius, segments=g.d["fine"])
    pts = [vec(p) for p in points]
    if g.d["small"]:
        for a, b in zip(pts, pts[1:]):
            if (b - a).length > radius * 0.8:
                g.torus("METAL", (a + b) / 2, b - a, radius, radius * 0.16, 9)
    for k in cuffs:
        near = pts[1] if k == 0 else pts[k - 1]
        g.hoop("TRIM", pts[k], pts[k] - near, radius * 1.32, radius * 0.8, radius * 1.1)


def leitungswart_schale(g):
    nu, nv = (14, 7) if g.d["small"] else (7, 3)

    def chestplate(u, v):
        a = math.radians(-78 + 156 * u)
        y = 1.42 - 0.27 * v
        p = g.body.round(a, y, 0.022, 0.24)
        c = vec((0, y, g.body.at("spine").z))
        r = min(0.225, max(0.168, (p - c).length + 0.008))
        return c + vec((math.sin(a) * r * 1.02, 0, math.cos(a) * r)), vec((math.sin(a), 0.1, math.cos(a)))
    g.add("PRIMARY", shell(chestplate, nu, nv, 0.012))

    def backplate(u, v):
        p, out = chestplate(u, v)
        z = 2 * g.body.at("spine").z - p.z
        return vec((-p.x * 1.04, p.y, z - 0.028)), vec((-out.x, out.y, -out.z))
    g.add("PRIMARY", shell(backplate, nu, nv, 0.012))
    for v in (0, 1):
        g.hose("TRIM", [chestplate(k / nu, v)[0] + chestplate(k / nu, v)[1] * 0.01 for k in range(nu + 1)], 0.0085, segments=5)
    p = chestplate(0.5, 0.42)[0] + vec((0, 0, 0.018))
    g.turned("METAL", [(0, -0.01), (0.088, -0.01), (0.092, 0.0), (0.08, 0.006), (0, 0.006)], p, (0, 0, 1))
    g.wheel("ACCENT", p + vec((0, 0, 0.024)), (0, 0, 1), 0.078, 5)
    g.ball("TRIM", p + vec((0, 0, 0.03)), 0.019)
    b = backplate(0.5, 0.5)[0]
    g.block("ACCENT", b - vec((0, 0, 0.014)), (0.034, 0.13, 0.005), bevel=0.002)
    g.pauldron(1, "PRIMARY", "TRIM", 1.12)
    g.pauldron(-1, "PRIMARY", "TRIM", 1.12)
    g.studs("TRIM", [chestplate(u, v)[0] + chestplate(u, v)[1] * 0.012 for u in (0.12, 0.88) for v in (0.12, 0.88)], (0, 0, 1), 0.01)


def leitungswart_rohr(g):
    pipe_loop(g, [(0.17, 1.42, -0.17), (0.17, 1.6, -0.17), (0.18, 1.7, -0.16), (0.215, 1.75, -0.14), (0.26, 1.74, -0.12), (0.29, 1.68, -0.11), (0.295, 1.6, -0.11), (0.29, 1.5, -0.11)], 0.032)
    g.block("STRAP", (0.13, 1.33, -0.14), (0.06, 0.09, 0.03))
    g.turned("TRIM", [(0, -0.05), (0.048, -0.05), (0.052, 0), (0.046, 0.03), (0, 0.03)], (0.17, 1.4, -0.17))


def leitungswart_klemme(g):
    g.tube("STRAP", (0, -0.02, -0.05), (0, -0.02, 0.05), 0.016)
    g.torus("TRIM", (0, -0.055, 0), (1, 0, 0), 0.036, 0.009, 12)
    c = vec((0.0, -0.24, 0))
    outline = [(-0.13, 0.13), (0.075, 0.13), (0.075, 0.075), (-0.065, 0.075), (-0.065, -0.115), (0.075, -0.115), (0.075, -0.17), (-0.13, -0.17), (-0.15, -0.14), (-0.15, 0.1)]
    g.add("PRIMARY", blade([(x, y) for x, y in outline], (), 0.027, translate(*c)))
    for y in (0.1, -0.14):
        for z in (-0.105, 0.045):
            g.add("TRIM", rivet(c + vec((0.027, y, z)), (1, 0, 0), 0.013, 8))
            g.add("TRIM", rivet(c + vec((-0.027, y, z)), (-1, 0, 0), 0.013, 8))
    g.block("METAL", c + vec((0, -0.02, -0.11)), (0.031, 0.06, 0.045))
    g.tube("METAL", c + vec((0, -0.21, 0.04)), c + vec((0, 0.03, 0.04)), 0.014)
    if g.d["small"]:
        for k in range(8):
            g.torus("TRIM", c + vec((0, -0.1 + 0.015 * k, 0.04)), (0.05, 1, 0), 0.015, 0.003, 8)
    g.turned("TRIM", [(0, 0), (0.028, 0), (0.028, 0.016), (0, 0.022)], c + vec((0, 0.028, 0.04)))
    g.tube("TRIM", c + vec((-0.05, -0.205, 0.04)), c + vec((0.05, -0.205, 0.04)), 0.008)


def leitungswart_schurz(g):
    g.belt("STRAP", 1.04, 0.05)
    g.tabard("ACCENT", 0.17, 1.03, 0.6, flare=1.1, hem="TRIM", lift=0.045, mark=(FORCE, 0.55, 0.065, "CLOTH2"))
    for side in (-1, 1):
        def hip(u, v, side=side):
            a = math.radians(28 + 72 * u) * side
            p = g.body.round(a, 1.0 - 0.2 * v, 0.03 + 0.045 * v, 0.34)
            return p, vec((math.sin(a), 0.1, math.cos(a)))
        g.add("PRIMARY", shell(hip, 6 if g.d["small"] else 3, 3, 0.011))
        g.hose("TRIM", [hip(k / 6, 1)[0] for k in range(7)], 0.007, segments=5)
        g.pouch(66 * side, 0.99, (0.045, 0.045, 0.026), lift=0.06)
    g.tabard("ACCENT", 0.17, 1.03, 0.62, back=True, flare=1.1, hem="TRIM")


def huelse(bone):
    def build(g):
        up, ra, rb = g.cuff(bone, -0.21, -0.05, "PRIMARY", "TRIM", 0.02)
        g.cuff(bone, -0.145, -0.12, "ACCENT", "ACCENT", 0.025)
        for k in range(6 if g.d["small"] else 0):
            a = math.pi / 3 * k
            r = (ra + rb) / 2
            for y in (-0.19, -0.07):
                g.add("TRIM", rivet(up @ vec((r * math.cos(a), r * math.sin(a), y)), up.to_3x3() @ vec((math.cos(a), math.sin(a), 0)), 0.007, 6))
    return build


def trennerin_kragen(g):
    c = g.body.at("neck")
    g.torus("CLOTH2", (0, 1.475, c.z - 0.012), (0, 1, -0.12), 0.105, 0.032, 18)
    g.torus("CLOTH2", (0, 1.44, c.z - 0.014), (0, 1, -0.12), 0.125, 0.027, 18)
    g.pauldron(-1, "PRIMARY", "TRIM", 1.12)
    for side in (-1, 1):
        g.strap("STRAP", [(0.1 * side, 1.42), (0.105 * side, 1.25), (0.075 * side, 1.07)], 0.032, 0.014)
    g.strap("STRAP", [(-0.1, 1.22), (0.1, 1.22)], 0.026, 0.018)


def trennerin_kartuschen(g):
    g.block("STRAP", (0, 1.3, -0.13), (0.12, 0.13, 0.025))
    for x in (-0.068, 0.068):
        c = vec((x, 1.33, -0.21))
        g.turned("PRIMARY", [(0, -0.15), (0.05, -0.15), (0.06, -0.135), (0.06, 0.135), (0.05, 0.15), (0, 0.15)], c)
        g.hoop("ACCENT", c, (0, 1, 0), 0.0625, 0.05, 0.06)
        for y in (-0.13, 0.13):
            g.hoop("TRIM", c + vec((0, y, 0)), (0, 1, 0), 0.066, 0.05, 0.022)
        g.turned("TRIM", [(0, 0), (0.032, 0), (0.032, 0.025), (0.018, 0.032), (0.018, 0.05), (0, 0.05)], c + vec((0, 0.15, 0)))
    g.tube("TRIM", (-0.068, 1.52, -0.21), (0.068, 1.52, -0.21), 0.01)
    g.block("STRAP", (0, 1.33, -0.275), (0.135, 0.014, 0.008))


def trennerin_verteiler(g):
    top, left, right = vec((0, -0.16, -0.0)), vec((0, -0.44, -0.165)), vec((0, -0.44, 0.165))
    g.hose("TRIM", [(0, -0.12, -0.05), (0, -0.02, -0.045), (0, 0.0, 0), (0, -0.02, 0.045), (0, -0.12, 0.05)], 0.0115)
    for a, b in ((top, left), (left, right), (right, top)):
        g.tube("PRIMARY", a, b, 0.047)
        for t in (0.34, 0.66):
            g.hoop("TRIM", a + (b - a) * t, b - a, 0.055, 0.04, 0.022)
    for p in (top, left, right):
        g.ball("PRIMARY", p, 0.066)
        for side in (-1, 1):
            g.turned("TRIM", [(0, 0), (0.03, 0), (0.026, 0.02), (0.012, 0.024), (0.012, 0.045), (0, 0.045)], p + vec((0.05 * side, 0, 0)), (side, 0, 0), g.d["fine"])
        g.wheel("ACCENT", p + vec((0.09, 0, 0)), (1, 0, 0), 0.056, 5)


def trennerin_schurz(g):
    g.belt("STRAP", 1.04, 0.05)
    g.tabard("ACCENT", 0.17, 1.03, 0.54, flare=1.1, hem="CLOTH2", mark=(FORCE, 0.5, 0.065, "CLOTH2"))
    g.tabard("CLOTH2", 0.2, 1.03, 0.54, back=True, flare=1.2, hem="ACCENT")
    for a, half in ((62, (0.05, 0.055, 0.028)), (-62, (0.05, 0.06, 0.028)), (-95, (0.045, 0.05, 0.026))):
        g.pouch(a, 0.98, half)


def kuehlwart_kondensator(g):
    c = vec((0, 1.28, -0.33))
    g.ball("PRIMARY", c, 0.215)
    g.hoop("ACCENT", c, (0, 1, 0), 0.2185, 0.19, 0.06, g.d["round"] + 6)
    for axis in ((1, 0, 0), (0.0, 0, 1)):
        if axis[0]:
            g.torus("METAL", c, axis, 0.2165, 0.011)
    for y in (0.036, -0.036):
        g.torus("TRIM", c + vec((0, y, 0)), (0, 1, 0), 0.2145, 0.006)
    g.turned("TRIM", [(0, 0), (0.07, 0), (0.07, 0.02), (0.045, 0.03), (0.04, 0.06), (0, 0.06)], c + vec((0, 0.2, 0)))
    g.turned("TRIM", [(0, 0), (0.055, 0), (0.05, 0.03), (0, 0.04)], c + vec((0, -0.2, 0)), (0, -1, 0))
    pipe_loop(g, [tuple(c + vec((0.0, 0.25, 0))), tuple(c + vec((0.02, 0.31, 0.03))), tuple(c + vec((0.08, 0.32, 0.09))), tuple(c + vec((0.13, 0.27, 0.15)))], 0.022)
    g.hose("METAL", [c + vec((-0.05, -0.21, 0)), c + vec((-0.13, -0.27, 0.05)), c + vec((-0.22, -0.26, 0.16)), c + vec((-0.27, -0.2, 0.28))], 0.02)
    g.block("STRAP", (0, 1.3, -0.13), (0.11, 0.12, 0.03))
    if g.d["small"]:
        for k in range(8):
            a = math.pi / 4 * k + 0.2
            for lat in (0.6, -0.6):
                o = vec((math.cos(a) * math.cos(lat), math.sin(lat), math.sin(a) * math.cos(lat)))
                g.add("TRIM", rivet(c + o * 0.215, o, 0.009, 6))


def kuehlwart_schultern(g):
    g.pauldron(1, "PRIMARY", "TRIM", 1.0, 1)
    g.pauldron(-1, "PRIMARY", "TRIM", 1.0, 1)
    c = g.body.at("neck")
    g.torus("ACCENT", (0, 1.475, c.z - 0.008), (0, 1, -0.15), 0.098, 0.033, 16)
    g.torus("ACCENT", (0, 1.44, c.z - 0.008), (0.08, 1, -0.2), 0.115, 0.027, 16)
    for x, y in ((0.02, 1.27), (-0.035, 1.24)):
        p, q = g.body.front(x * 0.5, 1.41, 0.04), g.body.front(x, y, 0.03)
        f = oriented((p + q) / 2, p - q, (0, 0, 1))
        h = (p - q).length / 2
        g.plate("ACCENT", [(-0.022, h), (0.022, h), (0.034, -h), (0, -h - 0.02), (-0.034, -h)], 0.012, f)
    for side in (-1, 1):
        g.strap("STRAP", [(0.11 * side, 1.42), (0.11 * side, 1.25), (0.08 * side, 1.07)], 0.032, 0.014)


def kuehlwart_brause(g):
    g.add("STRAP", grip_wrap(-0.07, 0.07, 0.0165, g.d["fine"], g.d["small"]))
    g.tube("TRIM", (0, GRIP_Y, -0.1), (0, GRIP_Y, 0.17), 0.0135)
    g.wheel("ACCENT", (0, GRIP_Y + 0.045, 0.1), (0, 1, 0), 0.03, 4)
    g.turned("TRIM", [(0.0135, 0), (0.024, 0.0), (0.03, 0.03), (0.045, 0.055), (0.1, 0.1), (0.112, 0.125), (0.112, 0.15), (0.098, 0.155), (0, 0.155)], (0, GRIP_Y, 0.16), (0, 0, 1))
    g.turned("METAL", [(0, 0), (0.092, 0), (0.08, 0.012), (0, 0.02)], (0, GRIP_Y, 0.314), (0, 0, 1))
    if g.d["small"]:
        for r, n in ((0.0, 1), (0.03, 6), (0.06, 11)):
            for k in range(n):
                a = 2 * math.pi * k / n
                g.add("PRIMARY", rivet((r * math.cos(a), GRIP_Y + r * math.sin(a), 0.331 - 0.1 * r), (0, 0, 1), 0.006, 5))
    g.hose("METAL", [(0, GRIP_Y, -0.1), (0, GRIP_Y - 0.03, -0.17), (0, GRIP_Y - 0.1, -0.2)], 0.0155)


def kuehlwart_schurz(g):
    g.belt("STRAP", 1.04, 0.055)
    g.tabard("ACCENT", 0.2, 1.03, 0.6, flare=1.15, hem="CLOTH2", mark=(FORCE, 0.5, 0.07, "CLOTH2"))
    g.tabard("ACCENT", 0.24, 1.03, 0.66, back=True, flare=1.2, hem="CLOTH2")
    g.pouch(64, 0.99)
    g.pouch(-64, 0.99)
    p = g.body.front(-0.1, 0.95, 0.045)
    g.torus("TRIM", p, (0, 0, 1), 0.03, 0.0065, 12)


DOME = 0.98
CORNERS = {"fl": (1, 1), "fr": (-1, 1), "bl": (1, -1), "br": (-1, -1)}


def ventil_rumpf(g):
    n = g.d["round"] + 8
    c = vec((0, DOME, 0))
    profile = [(0.66, 0.0), (0.69, 0.04), (0.66, 0.1), (0.56, 0.2), (0.42, 0.28), (0.25, 0.325), (0, 0.335)]
    g.turned("PRIMARY", profile + [], c, (0, 1, 0), n)
    g.turned("METAL", [(0, -0.2), (0.4, -0.2), (0.56, -0.14), (0.66, -0.02), (0.68, 0.02), (0, 0.02)], c, (0, 1, 0), n)
    g.hoop("TRIM", c + vec((0, 0.012, 0)), (0, 1, 0), 0.705, 0.66, 0.035, n)

    def stripe(angle, half):
        def surface(u, v):
            k = min(int(v * 5.999), 5)
            f = v * 6 - k
            (ra, ya), (rb, yb) = profile[k], profile[min(k + 1, 6)]
            r, y = ra + (rb - ra) * f, ya + (yb - ya) * f
            side = (2 * u - 1) * half
            d, w = vec((math.sin(angle), 0, math.cos(angle))), vec((math.cos(angle), 0, -math.sin(angle)))
            along = math.sqrt(max(0.0, r * r - side * side)) if r > half else r * 0.0 + max(0.0, r)
            return c + d * along + w * side + vec((0, y + 0.002, 0)), d * (0.4 + r) + vec((0, 1.0 - r, 0))
        return surface
    for angle in (35, -35, 145, -145):
        g.add("ACCENT", shell(stripe(math.radians(angle), 0.055), 2, 12 if g.d["small"] else 6, 0.008))
    g.turned("TRIM", [(0, 0), (0.17, 0), (0.17, 0.035), (0.13, 0.045), (0.12, 0.085), (0.07, 0.095), (0, 0.095)], c + vec((0, 0.32, 0)))
    g.dial(vec((0, DOME + 0.0, 0.69)), (0, 0.12, 1), 0.105)
    for x in (-0.33, 0.33):
        g.tube("TRIM", (x, DOME + 0.06, 0.55), (x, DOME + 0.1, 0.7), 0.014)
        g.lantern((x, DOME + 0.095, 0.705), 0.125)
    for side in (-1, 1):
        x = 0.56 * side
        pipe_loop(g, [(0.42 * side, DOME + 0.2, 0), (0.46 * side, DOME + 0.33, 0), (0.55 * side, DOME + 0.4, 0), (0.7 * side, DOME + 0.4, 0), (0.79 * side, DOME + 0.33, 0), (0.81 * side, DOME + 0.2, 0), (0.77 * side, DOME + 0.07, 0), (0.66 * side, DOME - 0.02, 0)], 0.05)
    for key, (sx, sz) in CORNERS.items():
        h = vec((0.47 * sx, 0.84, 0.42 * sz))
        out = vec((sx, 0, sz)).normalized()
        g.turned("METAL", [(0, -0.1), (0.1, -0.1), (0.12, -0.07), (0.12, 0.07), (0.1, 0.1), (0, 0.1)], h, vec((-out.z, 0, out.x)))
        for e in (-1, 1):
            g.turned("TRIM", [(0, 0), (0.075, 0), (0.06, 0.02), (0, 0.025)], h + vec((-out.z, 0, out.x)) * 0.1 * e, vec((-out.z, 0, out.x)) * e)
    for x in (-0.18, 0.18):
        g.block("TRIM", (x, DOME - 0.08, 0.62), (0.03, 0.06, 0.02))
    g.block("PRIMARY", (0, DOME + 0.02, -0.66), (0.16, 0.09, 0.03))
    g.block("ACCENT", (0, DOME + 0.02, -0.692), (0.045, 0.09, 0.005), bevel=0)
    for k in range(20 if g.d["small"] else 0):
        a = 2 * math.pi * k / 20
        g.add("TRIM", rivet(c + vec((0.675 * math.sin(a), 0.075, 0.675 * math.cos(a))), (math.sin(a), 0.5, math.cos(a)), 0.013, 6))


def ventil_rad(g):
    c = vec((0, DOME + 0.4, 0))
    g.tube("TRIM", c, c + vec((0, 0.14, 0)), 0.045)
    g.torus("ACCENT", c + vec((0, 0.13, 0)), (0, 1, 0), 0.36, 0.036, g.d["round"] + 10)
    for k in range(5):
        a = 2 * math.pi * k / 5
        g.tube("ACCENT", c + vec((0, 0.13, 0)), c + vec((0.35 * math.cos(a), 0.13, 0.35 * math.sin(a))), 0.024)
    g.turned("TRIM", [(0, 0), (0.075, 0), (0.08, 0.03), (0.05, 0.055), (0, 0.065)], c + vec((0, 0.13, 0)))


def ventil_oberbein(key):
    sx, sz = CORNERS[key]

    def build(g):
        hip, ankle = vec((0.47 * sx, 0.84, 0.42 * sz)), vec((0.82 * sx, 0.22, 0.74 * sz))
        out = vec((sx, 0, sz)).normalized()
        knee = vec((0.73 * sx, 0.76, 0.66 * sz))
        g.hose("METAL", [hip, (hip + knee) / 2 + vec((0, 0.045, 0)), knee, (knee * 0.6 + ankle * 0.4) + out * 0.045, ankle], 0.075, segments=g.d["fine"])
        g.ball("METAL", knee, 0.092)
        for t in (0.22, 0.86):
            p = knee + (ankle - knee) * t + out * (0.04 if t < 0.5 else 0.012)
            g.hoop("TRIM", p, ankle - knee, 0.093, 0.06, 0.03)
        f = oriented(knee + (ankle - knee) * 0.5 + out * 0.1, knee - ankle, out)
        g.plate("PRIMARY", [(-0.06, 0.15), (0.06, 0.15), (0.075, -0.14), (-0.075, -0.14)], 0.022, f)
        g.studs("TRIM", [f @ vec((x, y, 0.022)) for x in (-0.045, 0.045) for y in (0.12, -0.11)], out, 0.011)
    return build


def ventil_fuss(key):
    sx, sz = CORNERS[key]

    def build(g):
        c = vec((0.82 * sx, 0, 0.74 * sz))
        g.turned("PRIMARY", [(0, 0.05), (0.195, 0.05), (0.19, 0.1), (0.14, 0.17), (0.1, 0.19), (0, 0.19)], c)
        g.turned("METAL", [(0, 0), (0.2, 0), (0.21, 0.015), (0.21, 0.05), (0, 0.05)], c)
        g.hoop("ACCENT", c + vec((0, 0.082, 0)), (0, 1, 0), 0.2, 0.17, 0.03)
        g.turned("TRIM", [(0, 0), (0.105, 0), (0.105, 0.03), (0.085, 0.045), (0, 0.045)], c + vec((0, 0.185, 0)))
        g.studs("TRIM", [c + vec((0.207 * math.cos(a), 0.03, 0.207 * math.sin(a))) for a in [k * math.pi / 5 for k in range(10)]], (0, 1, 0), 0.009)
    return build


legs = [part for key in CORNERS for part in ((f"oberbein_{key}", f"upper_{key}", None, ventil_oberbein(key)), (f"fuss_{key}", f"foot_{key}", None, ventil_fuss(key)))]
run(FORCE, {
    "leitungswart": [("schale", "chest", None, leitungswart_schale), ("rohr", "chest", None, leitungswart_rohr), ("klemme", "hand_r", PLUMB, lambda g: g.turned_about(rotate(90, "Y"), leitungswart_klemme)), ("schurz", "pelvis", None, leitungswart_schurz), ("huelse_l", "forearm_l", None, huelse("forearm_l")), ("huelse_r", "forearm_r", None, huelse("forearm_r"))],
    "sektortrennerin": [("kragen", "chest", None, trennerin_kragen), ("kartuschen", "chest", None, trennerin_kartuschen), ("verteiler", "hand_l", PLUMB, trennerin_verteiler), ("schurz", "pelvis", None, trennerin_schurz)],
    "kuehlwart": [("kondensator", "chest", None, kuehlwart_kondensator), ("schultern", "chest", None, kuehlwart_schultern), ("brause", "hand_r", GRIP, kuehlwart_brause), ("schurz", "pelvis", None, kuehlwart_schurz)],
    "mutterventil": [("rumpf", "body", None, ventil_rumpf), ("rad", "wheel", None, ventil_rad)] + legs,
})
