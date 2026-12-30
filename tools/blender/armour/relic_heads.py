"""Headgear of the seven world boss collections, one piece per class (docs/concept/legendaer_*.png), in the local frame
of the head (metres, face towards +Z). Writes assets/models/armour/<collection>_<class>_head.mmm; no .blend is kept.
MM_PIECES=admiral_klinge,... limits it, MM_SHARE=1/3 builds every third piece."""
import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.join(HERE, "..")]

import bpy  # noqa: F401 (makes mathutils importable)
import mathutils

import goggles as plain_goggles
import hat_gunner as hat
import helm_knight as knight
import hood as plain_hood
from helm_fittings import Fittings, rivet
from mm_export import export
from mm_kit import closed_volume_report, ring
from plate_kit import Model, box, frame, lathe, lifted, new_scene, shell, smoothstep, surface_rim, sweep, translate, tube
from relic_badges import badge, facing, horn, leaf_plate

OUT_DIR = os.path.join(HERE, "..", "..", "..", "assets", "models", "armour")
CLOSE = (0, 1)


# ---- helms

HELM = [{"round": 24, "rows": 10, "trim": 6}, {"round": 20, "rows": 8, "trim": 4}, {"round": 12, "rows": 6, "trim": 0}]
KEEL = knight.PROFILE
BUCKET = [(-0.128, 0.86), (-0.060, 0.97), (0.000, 1.03), (0.080, 1.04), (0.150, 1.00), (0.200, 0.88), (0.232, 0.60), (0.248, 0.30), (0.252, 0.012)]
MITRE = [(-0.118, 0.70), (-0.060, 0.92), (0.000, 1.01), (0.080, 1.02), (0.150, 0.98), (0.220, 0.86), (0.300, 0.58), (0.370, 0.26), (0.410, 0.012)]
DOME = [(-0.120, 0.78), (-0.060, 0.96), (0.000, 1.03), (0.080, 1.05), (0.150, 0.98), (0.200, 0.78), (0.232, 0.48), (0.246, 0.24), (0.250, 0.012)]


class Helm:
    """A closed helm turned from a height profile, with an optional keel down the face."""

    def __init__(self, profile, keel=1.0):
        self.profile, self.keel = profile, keel

    def at(self, a, y):
        reach = self.profile[-1][1]
        for (y0, r0), (y1, r1) in zip(self.profile, self.profile[1:]):
            if y <= y1:
                reach = r0 + (r1 - r0) * max(0.0, (y - y0) / (y1 - y0))
                break
        front = max(math.cos(a), 0.0)
        ridge = 0.026 * self.keel * front ** 7 * smoothstep(-0.13, 0.02, y) * (1.0 - smoothstep(0.16, 0.28, y))
        return (knight.HALF_WIDTH * reach * math.sin(a), y, knight.Z + knight.FRONT * reach * math.cos(a) + ridge), (math.sin(a), 0.35 if y > 0.15 else 0.0, math.cos(a))

    def surface(self, u, v):
        return self.at(2 * math.pi * u, self.profile[0][0] + (self.profile[-1][0] - self.profile[0][0]) * v)

    def strip(self, a0, a1, low, high, lift):
        def face(u, v):
            point, normal = self.at(a0 + (a1 - a0) * u, low(u) + (high(u) - low(u)) * v)
            return lifted(point, normal, lift), normal
        return face

    def line(self, stops, lift, count):
        path = []
        for k in range(count + 1):
            at = k / count * (len(stops) - 1)
            i = min(int(at), len(stops) - 2)
            a, y = (stops[i][j] + (stops[i + 1][j] - stops[i][j]) * (at - i) for j in (0, 1))
            path.append(lifted(*self.at(a, y), lift))
        return path

    def spot(self, a, y, lift=0.0):
        point, normal = self.at(a, y)
        return lifted(point, normal, lift), normal


def helm(model, lod, profile, keel=1.0, slits=True, slot="METAL", glow=False):
    d, h = HELM[lod], Helm(profile, keel)
    model.add("skull", slot, [shell(h.surface, d["round"], d["rows"] + (2 if profile is MITRE else 0), 0.006)])
    if slits:
        eyes = [shell(h.strip(side * 0.12, side * 0.80, lambda u: 0.046 + 0.010 * u, lambda u: 0.062 + 0.018 * u, 0.003), 8 if lod < 2 else 3, 1, 0.003) for side in (-1, 1)]
        model.add("slits", "GLOW" if glow else "LEATHER", eyes)
    if d["trim"]:
        rims = [sweep(0.0055, h.line([(-math.pi, profile[0][0] + 0.010), (0.0, profile[0][0] + 0.010), (math.pi, profile[0][0] + 0.010)], 0.004, 28), d["trim"])]
        if keel:
            rims.append(sweep(0.0058, h.line([(0.0, y) for y in (profile[0][0] + 0.02, 0.02, 0.12, 0.20, profile[-1][0] - 0.01)], 0.004, 14), d["trim"]))
        model.add("rims", "TRIM", rims)
    return h


def visor(model, h, lod, slits=True, low=-0.098, bars=4):
    """The layers every closed helm shares: face plate, brow plate, guarded eyes and cog hinges."""
    fit = Fittings(model, lod, h.at)
    if slits:
        fit.plate(-1.40, 1.40, lambda u: low + 0.018 * abs(2 * u - 1), lambda u: 0.040 + 0.014 * abs(2 * u - 1), 0.006, across=24, along=6)
        fit.eyes(0.12, 0.80, lambda t: 0.046 + 0.010 * t, lambda t: 0.062 + 0.018 * t, bars, 0.010)
    for side in (-1, 1):
        fit.hinge(side)
    return fit


def brow(model, h, lod, low=0.092, high=0.104):
    if lod in CLOSE:
        model.add("brow", "TRIM", [shell(h.strip(-1.9, 1.9, lambda u: low - 0.018 * abs(2 * u - 1), lambda u: high + 0.012 - 0.010 * abs(2 * u - 1), 0.005), 20 if lod == 0 else 12, 1, 0.006)])


def breaths(model, h, lod, slot="LEATHER"):
    if lod in CLOSE:
        model.add("breaths", slot, [shell(h.strip(side * (0.16 + 0.13 * k), side * (0.21 + 0.13 * k), lambda u: -0.066, lambda u: -0.008, 0.003), 1, 3, 0.003) for side in (-1, 1) for k in range(3)])


def ear_discs(model, h, lod, radius=0.034, slot="TRIM", glow=False):
    if lod not in CLOSE:
        return
    for name, side in (("l", 1), ("r", -1)):
        point, _ = h.spot(side * math.pi / 2, 0.040, 0.002)
        place = frame(point, (side, 0, 0))
        model.add(f"ear_{name}", slot, lathe([(0, 0), (radius, 0), (radius, 0.010), (radius * 0.72, 0.016), (radius * 0.40, 0.016), (0, 0.022)], 14 if lod == 0 else 9, place))
        if glow:
            model.add(f"ear_glow_{name}", "GLOW", tube(radius * 0.55, 0.014, 0.0185, 12 if lod == 0 else 8, 0.0, place))


def crest_fins(model, lod, heights, slot="TRIM", z=0.0, y=0.215, thick=0.005, reach=0.055):
    """Upright pointed fins along the middle of the skull."""
    if lod in CLOSE:
        fins = []
        for k, tall in enumerate(heights):
            offset = z + (k - (len(heights) - 1) / 2) * -0.042
            fins.append(leaf_plate((0, y - 0.02, offset), (0, y + tall, offset - 0.35 * tall), reach * 0.42, (1, 0, 0), thick))
        model.add("fins", slot, fins)


# ---- hoods

HOOD = [{"across": 30, "along": 14, "rim": 6}, {"across": 16, "along": 8, "rim": 4}, {"across": 10, "along": 5, "rim": 0}]


def hood(model, lod, slot="CLOTH", trim="TRIM", peak=0.0, brow_drop=0.0, back_tip=0.0):
    d = HOOD[lod]

    def surface(u, v):
        (x, y, z), normal = plain_hood.surface(u, v)
        middle = max(math.cos((2 * u - 1) * plain_hood.REACH_ROUND_FACE), 0.0)
        z += peak * middle ** 3 * (1 - v) ** 2
        y += -brow_drop * middle ** 6 * (1 - v) ** 3 + back_tip * middle ** 2 * math.exp(-((v - 0.70) / 0.16) ** 2)
        z -= back_tip * 0.6 * middle ** 2 * math.exp(-((v - 0.70) / 0.16) ** 2)
        return (x, y, z), normal

    model.add("hood", slot, [shell(surface, d["across"], d["along"], 0.0065)])
    if d["rim"] and trim:
        model.add("hood_rim", trim, [surface_rim(surface, 0.0, d["across"], 0.0045, 0.0052, d["rim"])])
        if lod == 0:
            model.add("hood_seam", trim, [surface_rim(surface, 0.16, d["across"], 0.0040, 0.0024, 4)])
    return surface


def hood_badge(model, lod, surface, kind, size, slot="TRIM", v=0.02, lift=0.006, name="badge"):
    if lod in CLOSE:
        point, _ = surface(0.5, v)
        model.add(name, slot, badge(kind, facing((point[0], point[1] + lift, point[2] + 0.002), (0, 0.45, 1)), size, lod))


def face_mask(model, lod, slot="LEATHER", trim="TRIM", glow=False):
    """A stiff mask over nose and mouth, with breathing slots."""
    rows = {0: (18, 6), 1: (12, 4), 2: (8, 2)}[lod]

    def surface(u, v):
        a = (2 * u - 1) * 1.42
        y = -0.072 + 0.098 * v
        front = max(math.cos(a), 0.0)
        r = 0.094 + 0.010 * math.sin(math.pi * v) - 0.012 * (1 - v)
        return (r * 0.90 * math.sin(a), y + 0.012 * front ** 6 * v, 0.004 + r * 1.14 * math.cos(a) + 0.020 * front ** 6 * (0.4 + 0.6 * v)), (math.sin(a), 0.0, math.cos(a))

    model.add("mask", slot, [shell(surface, rows[0], rows[1], 0.005)])
    if lod in CLOSE:
        model.add("mask_rim", trim, [surface_rim(surface, 1.0, rows[0], 0.004, 0.0034, 5)])
        slots = []
        for side in (-1, 1):
            for k in range(3):
                point, normal = surface(0.5 + side * (0.10 + 0.055 * k), 0.42)
                slots.append(box((0, 0, 0), (0.0030, 0.016, 0.0030), 0.0, 1, facing(lifted(point, normal, 0.006), normal)))
        model.add("mask_slots", "GLOW" if glow else trim, slots)


# ---- hats, caps and goggles

def tricorn(model, lod, slot="CLOTH", low=0.0, scale=1.0, plume=False):
    """A cocked hat: the brim folded up on three sides."""
    around, rows = ((36, 6), (21, 3), (12, 2))[lod]
    y0 = hat.BASE_Y - 0.026 + low

    def brim(u, v):
        a = 2 * math.pi * u
        corner = 0.5 + 0.5 * math.cos(3 * a)
        reach = 0.100 + (0.062 + 0.070 * corner) * v
        lift = 0.105 * (1 - corner) ** 1.2 * smoothstep(0.15, 1.0, v) + 0.020 * v
        pull = 1.0 - 0.30 * (1 - corner) * smoothstep(0.35, 1.0, v)
        r = (0.100 + (reach - 0.100) * pull) * scale
        return (r * math.sin(a), y0 + lift, r * 1.12 * math.cos(a) - 0.010), (0.0, 1.0, 0.0)

    def crown(u, v):
        a = 2 * math.pi * u
        r = 0.103 * scale * (math.cos(0.5 * math.pi * v ** 2.2) * 0.985 + 0.015)
        return (r * math.sin(a), y0 + 0.092 * v ** 0.75, r * 1.12 * math.cos(a) - 0.010), (math.sin(a), 0.6 * v, math.cos(a))

    model.add("brim", slot, [shell(brim, around, rows, 0.0055)])
    model.add("crown", slot, [shell(crown, around, 5 if lod < 2 else 3, 0.005)])
    if lod in CLOSE:
        edge = [lifted(brim(k / around, 1.0)[0], (0, 1, 0), 0.002) for k in range(around)]
        band = [(0.106 * scale * math.sin(2 * math.pi * k / 20), y0 + 0.016, 0.106 * scale * 1.12 * math.cos(2 * math.pi * k / 20) - 0.010) for k in range(20)]
        model.add("hat_trim", "TRIM", [sweep(0.0055, edge, 5, closed=True), sweep(0.0080, band, 5, closed=True)])
        if plume:
            feathers(model, lod, (0.070 * scale, y0 + 0.075, -0.010))
    return y0


def feathers(model, lod, root, slot="CLOTH2", spread=5):
    plumes = []
    for k in range(spread if lod == 0 else 3):
        t = k / max(spread - 1, 1)
        path = [(root[0] + 0.020 * s + 0.03 * t * s * s, root[1] + (0.080 - 0.018 * t) * s - 0.050 * s * s * (0.6 + t), root[2] - (0.070 + 0.035 * t) * s) for s in (0.0, 0.7, 1.4, 2.0)]
        plumes += [leaf_plate(a, b, w, (1, 0.2, 0), 0.006, 0.35) for a, b, w in zip(path, path[1:], (0.012, 0.019, 0.015))]
    model.add("feathers", slot, plumes)


def pointed_hat(model, lod):
    """The Vesper Marksman's wide hat with a tall bent crown."""
    around = (34, 20, 12)[lod]

    def brim(u, v):
        a = 2 * math.pi * u
        r = 0.102 + 0.150 * v
        wave = -0.030 * v ** 1.5 * math.cos(a) ** 2 + 0.016 * v * v * math.sin(a) ** 2
        return (r * math.sin(a), hat.BASE_Y - 0.020 + wave, r * 1.10 * math.cos(a) - 0.012), (0.0, 1.0, 0.0)

    def crown(u, v):
        a = 2 * math.pi * u
        r = 0.104 * (1 - v) ** 0.80 + 0.006
        fold = 0.006 * math.sin(3 * a + 9 * v) * math.sin(math.pi * v)
        return ((r + fold) * math.sin(a), hat.BASE_Y - 0.020 + 0.245 * v - 0.040 * v ** 3, (r + fold) * 1.10 * math.cos(a) - 0.012 - 0.110 * v ** 2.2), (math.sin(a), 0.4, math.cos(a))

    model.add("hat", "LEATHER", [shell(brim, around, 5 if lod < 2 else 2, 0.0055), shell(crown, around, (10, 6, 4)[lod], 0.005)])
    if lod in CLOSE:
        rim = [brim(k / around, 1.0)[0] for k in range(around)]
        band = [lifted(*crown(k / 24, 0.09), 0.004) for k in range(24)]
        model.add("hat_trim", "TRIM", [sweep(0.0055, rim, 5, closed=True), sweep(0.0085, band, 5, closed=True)])
        point, _ = crown(0.0, 0.20)
        model.add("hat_cross", "TRIM", badge("erzbischof", facing((point[0], point[1] + 0.004, point[2] + 0.010), (0, 0.35, 1)), 0.044, lod))


def goggles(model, lod, radius=0.024, eye_x=0.035, y=0.150, tilt=-22.0, slot="TRIM", strap="LEATHER", left=True):
    d = plain_goggles.LODS[lod]
    reach = 0.096
    rims, glass = [], []
    places = []
    for sx in ((-1.0, 1.0) if left else (-1.0,)):
        at = translate(sx * eye_x, y, reach - 0.006) @ mathutils.Matrix.Rotation(math.radians(tilt), 4, "X") @ mathutils.Matrix.Rotation(math.radians(-sx * 14.0), 4, "Y")
        places.append(at)
        r = radius
        rims.append(lathe([(r + 0.007, -0.003), (r + 0.009, 0.006), (r + 0.007, 0.016), (r + 0.002, 0.021), (r - 0.002, 0.021), (r - 0.002, 0.009), (r + 0.003, 0.004), (r + 0.003, -0.003)], d["round"], at))
        glass.append(lathe([(0, 0.010), (r - 0.001, 0.010), (r - 0.001, 0.015), (0, 0.020)], d["round"], at))
        if lod == 0:
            for k in range(6):
                a = 2 * math.pi * k / 6
                bolt = rivet((0, 0, 0), (0, 0, 1), 0.0026, 6)
                bolt.transform(at @ translate((r + 0.0045) * math.cos(a), (r + 0.0045) * math.sin(a), 0.018))
                rims.append(bolt)
    model.add("rims", slot, rims)
    model.add("lenses", "GLOW", glass)
    if lod in CLOSE:
        rings = d["strap"]
        around = [(0.099 * math.sin(2 * math.pi * k / rings), y - 0.007 * (1.0 - math.cos(2 * math.pi * k / rings)), 0.109 * math.cos(2 * math.pi * k / rings) - 0.010) for k in range(rings)]
        model.add("strap", strap, [sweep(0.0090, around, 5, closed=True)])
    return places


def head_band(model, lod, slot, y=0.128, half=0.018, lift=0.0, arc=math.pi):
    count = (26, 16, 9)[lod]

    def surface(u, v):
        a = (2 * u - 1) * arc
        return ((0.100 + lift) * math.sin(a), y - half + 2 * half * v - 0.010 * (1.0 - math.cos(a)), (0.111 + lift) * math.cos(a) - 0.010), (math.sin(a), 0.0, math.cos(a))

    model.add("band", slot, [shell(surface, count, 1, 0.006)])
    return surface


def side_canister(model, lod, x, y=0.030, slot="METAL", glow=True):
    """A small bottle at the temple with a pipe to the mouth or goggles."""
    if lod not in CLOSE:
        return
    side = math.copysign(1.0, x)
    model.add(f"canister_{'l' if side > 0 else 'r'}", slot, [tube(0.018, -0.040, 0.040, 10, 0.004, frame((x, y, -0.006), (0, 1, 0)))])
    if glow:
        model.add(f"canister_glow_{'l' if side > 0 else 'r'}", "GLOW", tube(0.0192, -0.018, 0.018, 10, 0.0, frame((x, y, -0.006), (0, 1, 0))))


# ---- the pieces

def erzbischof_schuetze(model, lod):
    pointed_hat(model, lod)


def erzbischof_bollwerk(model, lod):
    h = helm(model, lod, MITRE)
    brow(model, h, lod)
    if lod in CLOSE:
        point, normal = h.spot(0.0, 0.215, 0.010)
        model.add("mitre_cross", "TRIM", badge("erzbischof", facing(point, (0, 0.25, 1)), 0.070, lod))
        wings = [leaf_plate((s * 0.108, 0.080, -0.010), (s * (0.150 + 0.010 * k), 0.220 - 0.050 * k, -0.050 - 0.020 * k), 0.016, (s, 0, 0.3), 0.005) for s in (-1, 1) for k in range(3)]
        model.add("wings", "TRIM", wings)
        fit = visor(model, h, lod, low=-0.092)
        for side in (-1, 1):
            fit.sieve(side, 0.16, 0.010, 4, 3)
            fit.filter(side, 0.90, -0.046, 0.027)
            fit.seam(side * 0.78, 0.130, 0.330, 0.085, 9)
            for k in range(3):
                fit.pipe([(side * (1.95 + 0.26 * k), -0.070), (side * (1.95 + 0.26 * k), 0.120 + 0.050 * k)], 0.0095, 0.014)
        fit.neck_ring(-0.112, 0.020)
        fit.dial(math.pi, 0.215, 0.022)


def erzbischof_feldscher(model, lod):
    s = hood(model, lod, "CLOTH", peak=0.020, back_tip=0.030)
    hood_badge(model, lod, s, "erzbischof", 0.034)


def erzbischof_klinge(model, lod):
    s = hood(model, lod, "LEATHER", peak=0.030, brow_drop=0.026)
    face_mask(model, lod, "CLOTH2")
    hood_badge(model, lod, s, "erzbischof", 0.022, v=0.05)


def schmiedefuerst_schuetze(model, lod):
    head_band(model, lod, "LEATHER", 0.150, 0.026)
    goggles(model, lod, 0.028, 0.038)
    side_canister(model, lod, -0.112, 0.090, "TRIM")


def schmiedefuerst_bollwerk(model, lod):
    h = helm(model, lod, BUCKET, keel=0.0, slits=False)
    if lod < 2:
        model.add("furnace", "GLOW", [shell(h.strip(-0.72, 0.72, lambda u: -0.060, lambda u: 0.072, 0.002), 14, 2, 0.003)])
        bars = [shell(h.strip(a - 0.045, a + 0.045, lambda u: -0.068, lambda u: 0.080, 0.006), 1, 3, 0.006) for a in (-0.60, -0.36, -0.12, 0.12, 0.36, 0.60)]
        bars += [shell(h.strip(-0.78, 0.78, lambda u, y=y: y, lambda u, y=y: y + 0.014, 0.007), 14, 1, 0.006) for y in (-0.078, 0.074)]
        model.add("furnace_bars", "TRIM", bars)
        pipes = [sweep(0.014, [(s * 0.075, 0.170, -0.050), (s * 0.095, 0.235, -0.070), (s * 0.098, 0.295, -0.080)], 8) for s in (-1, 1)]
        pipes += [tube(0.019, -0.006, 0.010, 8, 0.0, frame((s * 0.098, 0.292, -0.080), (0, 1, -0.1))) for s in (-1, 1)]
        model.add("chimneys", "TRIM", pipes)
        fit = visor(model, h, lod, slits=False)
        fit.eyes(0.02, 0.78, lambda t: 0.088, lambda t: 0.112, 0, 0.010)
        fit.rivets([(-1.20, 0.128), (0.0, 0.128), (1.20, 0.128)], 16)
        fit.rivets([(-0.78, -0.098), (0.0, -0.098), (0.78, -0.098)], 10)
        fit.neck_ring(-0.126, 0.020)
        fit.dial(2.02, 0.120, 0.024)
        fit.valve(-2.02, 0.120, 0.024)
        for side in (-1, 1):
            fit.seam(side * 1.05, 0.128, 0.215, 0.09, 5)
            fit.hose([(side * 1.00, -0.050), (side * 1.60, -0.060), (side * 2.30, -0.020), (side * 2.60, 0.140)], 0.011)
            fit.louvres(side * 2.62, 0.020, 4, 0.20)
    else:
        model.add("furnace", "GLOW", [shell(h.strip(-0.72, 0.72, lambda u: -0.050, lambda u: 0.062, 0.003), 4, 1, 0.003)])


def schmiedefuerst_feldscher(model, lod):
    head_band(model, lod, "METAL", 0.135, 0.022)
    goggles(model, lod, 0.022, 0.034)
    ear_discs(model, Helm(DOME, 0.0), lod, 0.030)


def schmiedefuerst_klinge(model, lod):
    s = hood(model, lod, "CLOTH2", trim="TRIM", peak=0.022, brow_drop=0.012)
    face_mask(model, lod, "METAL", glow=True)
    hood_badge(model, lod, s, "schmiedefuerst", 0.018)


def admiral_schuetze(model, lod):
    y = tricorn(model, lod, "CLOTH", plume=True)
    if lod in CLOSE:
        model.add("cockade", "TRIM", badge("admiral", facing((-0.052, y + 0.058, 0.100), (-0.45, 0.35, 1)), 0.032, lod))


def admiral_bollwerk(model, lod):
    h = helm(model, lod, DOME, keel=0.8)
    brow(model, h, lod)
    if lod in CLOSE:
        point, _ = h.spot(0.0, 0.155, 0.006)
        model.add("helm_anchor", "TRIM", badge("admiral", facing(point, (0, 0.5, 1)), 0.040, lod))
        plume = []
        for k in range(9 if lod == 0 else 5):
            t = k / (8 if lod == 0 else 4)
            root = (0, 0.246 - 0.10 * t * t, 0.050 - 0.170 * t)
            plume.append(leaf_plate(root, (0, root[1] + 0.105 - 0.055 * t, root[2] - 0.075 - 0.040 * t), 0.026, (1, 0, 0), 0.016, 0.35))
        model.add("plume", "CLOTH2", plume)
        fit = visor(model, h, lod)
        fit.neck_ring(-0.118, 0.026, 16)
        fit.port(2.10, 0.085, 0.024)
        fit.port(-2.10, 0.085, 0.024)
        fit.dial(math.pi, 0.020, 0.024)
        for side in (-1, 1):
            fit.sieve(side, 0.16, 0.012, 4, 3)
            fit.filter(side, 0.90, -0.044, 0.028)
            fit.hose([(side * 1.14, -0.050), (side * 1.70, -0.058), (side * 2.30, -0.050), (side * 2.74, -0.030)])
            fit.seam(side * 0.80, 0.126, 0.215, 0.085, 5)
        model.add("plume_holder", "TRIM", [sweep(0.010, [(0, 0.250 - 0.10 * t * t, 0.055 - 0.175 * t) for t in (0.0, 0.25, 0.5, 0.75, 1.0)], 6)])


def admiral_feldscher(model, lod):
    y = tricorn(model, lod, "CLOTH")
    if lod in CLOSE:
        model.add("cockade", "TRIM", badge("admiral", facing((0.050, y + 0.058, 0.100), (0.45, 0.35, 1)), 0.030, lod))


def admiral_klinge(model, lod):
    hood(model, lod, "CLOTH2", trim=None)
    tricorn(model, lod, "CLOTH", low=0.038, scale=1.12)


def schrottbaron_schuetze(model, lod):
    head_band(model, lod, "CLOTH2", 0.140, 0.024, 0.002)
    goggles(model, lod, 0.025, 0.036)
    if lod in CLOSE:
        tails = [leaf_plate((s * 0.018, 0.128, -0.118), (s * 0.052 + 0.02, 0.020 - 0.03 * (s > 0), -0.165), 0.022, (0.1, 0.1, -1), 0.005, 0.3) for s in (-1, 1)]
        model.add("rag_tails", "CLOTH2", tails)


def scrap(model, h, lod, spots):
    if lod not in CLOSE:
        return
    plates, bolts = [], []
    for k, (a, y, w, tall) in enumerate(spots):
        plates.append(shell(h.strip(a - w, a + w, lambda u, y=y, tall=tall, k=k: y - tall + 0.012 * math.sin(k + 2 * u), lambda u, y=y, tall=tall, k=k: y + tall + 0.010 * math.sin(2 * k - 2 * u), 0.006), 4, 2, 0.005))
        bolts += [rivet(*h.spot(a + sx * w * 0.78, y + sy * tall * 0.70, 0.011), 0.0055, 6) for sx in (-1, 1) for sy in (-1, 1)]
    model.add("scrap", "METAL", plates)
    if lod == 0:
        model.add("scrap_bolts", "TRIM", bolts)


def schrottbaron_bollwerk(model, lod):
    h = helm(model, lod, BUCKET, keel=0.0)
    scrap(model, h, lod, [(-0.90, 0.130, 0.34, 0.040), (0.55, 0.150, 0.40, 0.036), (1.20, 0.010, 0.32, 0.052), (-1.35, -0.010, 0.30, 0.046), (2.40, 0.060, 0.45, 0.060)])
    if lod in CLOSE:
        point, _ = h.spot(1.45, 0.110, 0.010)
        model.add("temple_gear", "TRIM", badge("schrottbaron", facing(point, (1, 0.1, 0.15)), 0.044, lod))
        horns = [leaf_plate((x, 0.225, z), (x * 1.5, 0.305 + rise, z - 0.02), 0.018, (0, 0, 1), 0.006) for x, z, rise in ((-0.050, 0.030, 0.0), (0.005, 0.040, 0.025), (0.055, 0.025, -0.012))]
        model.add("jags", "METAL", horns)
        fit = visor(model, h, lod, slits=False)
        fit.port(-0.42, 0.058, 0.033, bars=1)
        fit.eyes(0.12, 0.80, lambda t: 0.046 + 0.010 * t, lambda t: 0.062 + 0.018 * t, 2, 0.008)
        fit.filter(1, 0.46, -0.052, 0.034)
        fit.filter(-1, 0.86, -0.066, 0.020, lift=0.006)
        fit.hose([(0.84, -0.060), (1.50, -0.080), (2.30, -0.060), (2.90, 0.050), (3.05, 0.170)], 0.011)
        fit.pipe([(-0.92, -0.020), (-1.05, 0.060), (-1.75, 0.100), (-2.30, 0.040), (-2.40, -0.090)], 0.0075, 0.014)
        fit.valve(-2.55, 0.130, 0.024)
        fit.dial(2.30, 0.150, 0.019, 0.010)


def schrottbaron_feldscher(model, lod):
    head_band(model, lod, "LEATHER", 0.142, 0.020)
    places = goggles(model, lod, 0.023, 0.035)
    if lod in CLOSE:
        extra = ring(0.022, 0.018, 0.0, 0.008, 14 if lod == 0 else 9, places[1] @ translate(0.012, 0.030, 0.024))
        model.add("loupe", "TRIM", [extra, sweep(0.0028, [tuple(places[1] @ mathutils.Vector(p)) for p in ((0.028, 0.0, 0.012), (0.034, 0.018, 0.022), (0.030, 0.030, 0.027))], 4)])
    side_canister(model, lod, 0.114, 0.080, "METAL")


def schrottbaron_klinge(model, lod):
    hood(model, lod, "CLOTH2", trim="LEATHER", peak=0.012, back_tip=0.020)
    face_mask(model, lod, "METAL")


def uhrwerkmonarch_schuetze(model, lod):
    head_band(model, lod, "TRIM", 0.150, 0.012)
    places = goggles(model, lod, 0.026, 0.037)
    if lod in CLOSE:
        hands = []
        for at in places:
            for angle, long in ((0.4, 0.016), (-1.2, 0.011)):
                hands.append(box((0, long * 0.5, 0.0215), (0.0014, long * 0.5, 0.0010), 0.0, 1, at @ mathutils.Matrix.Rotation(angle, 4, "Z")))
        model.add("hands", "TRIM", hands)
        spikes = [leaf_plate((0.104 * math.sin(a), 0.158, 0.114 * math.cos(a) - 0.010), (0.112 * math.sin(a), 0.158 + tall, 0.122 * math.cos(a) - 0.014), 0.009, (math.sin(a), 0, math.cos(a)), 0.004) for a, tall in ((0.0, 0.070), (0.42, 0.046), (-0.42, 0.046), (0.84, 0.034), (-0.84, 0.034))]
        model.add("spikes", "TRIM", spikes)


def uhrwerkmonarch_bollwerk(model, lod):
    h = helm(model, lod, KEEL)
    brow(model, h, lod)
    if lod in CLOSE:
        point, _ = h.spot(0.0, 0.150, 0.010)
        model.add("clock", "TRIM", badge("uhrwerkmonarch", facing(point, (0, 0.35, 1)), 0.040, lod))
        crown = []
        for k in range(9):
            a = (k - 4) * 0.36
            root, _ = h.spot(a, 0.110, 0.008)
            tall = 0.150 - 0.018 * abs(k - 4)
            crown.append(leaf_plate(root, (root[0] * 1.10, root[1] + tall, root[2] * 1.02 - 0.012), 0.012, (math.sin(a), 0, math.cos(a)), 0.005))
        model.add("crown", "TRIM", crown)
        fit = visor(model, h, lod)
        for side in (-1, 1):
            fit.sieve(side, 0.18, 0.006, 4, 3)
            fit.hinge(side, 1.98, 0.092, 0.020, 10)
            fit.hinge(side, 1.90, 0.018, 0.024, 12)
            fit.hinge(side, 2.42, 0.040, 0.030, 16)
            fit.pipe([(side * 0.86, -0.070), (side * 1.40, -0.052), (side * 1.95, -0.060), (side * 2.60, -0.040)])
        fit.dial(0.92, -0.040, 0.019, 0.012, 0.4)
        fit.dial(-0.92, -0.040, 0.019, 0.012, 2.2)
        fit.nape(-0.020)


def uhrwerkmonarch_feldscher(model, lod):
    s = hood(model, lod, "CLOTH", peak=0.022, back_tip=0.036)
    hood_badge(model, lod, s, "uhrwerkmonarch", 0.026)


def uhrwerkmonarch_klinge(model, lod):
    s = hood(model, lod, "CLOTH2", peak=0.034, brow_drop=0.030, back_tip=0.022)
    face_mask(model, lod, "METAL")
    if lod in CLOSE:
        point, _ = s(0.5, 0.0)
        model.add("brow_spike", "TRIM", [leaf_plate((0, point[1] + 0.012, point[2] + 0.002), (0, point[1] + 0.090, point[2] - 0.032), 0.013, (0, 0.4, 1), 0.006)])


def leaves(model, lod, places, size, slot="CLOTH2", name="leaves"):
    if lod not in CLOSE:
        return
    plates = []
    for k, (root, way, normal) in enumerate(places if lod == 0 else places[::2]):
        plates.append(leaf_plate(root, tuple(r + w * size * (0.85 + 0.2 * math.sin(1.9 * k)) for r, w in zip(root, way)), size * 0.30, normal, 0.004, 0.4))
    model.add(name, slot, plates)


def hood_leaves(model, lod, s, name="leaves"):
    places = []
    for k in range(10):
        u = 0.12 + 0.76 * k / 9
        point, normal = s(u, 0.10 + 0.08 * (k % 2))
        side = math.sin((2 * u - 1) * 2.4)
        places.append((lifted(point, normal, 0.005), (0.5 * side, 0.55 - 0.9 * abs(side), 0.30), (side, max(0.2, 1 - abs(side)), 0.6)))
    leaves(model, lod, places, 0.052, name=name)


def hueter_schuetze(model, lod):
    s = hood(model, lod, "CLOTH", trim="LEATHER", peak=0.018, brow_drop=0.012, back_tip=0.026)
    hood_leaves(model, lod, s)


def hueter_bollwerk(model, lod):
    h = helm(model, lod, DOME, keel=0.6, glow=True)
    brow(model, h, lod)
    if lod in CLOSE:
        antlers = []
        for s in (-1, 1):
            antlers += horn([(s * 0.085, 0.160, 0.0), (s * 0.150, 0.225, -0.015), (s * 0.170, 0.310, -0.005), (s * 0.140, 0.390, 0.010)], 0.014, 7)
            antlers += horn([(s * 0.155, 0.245, -0.012), (s * 0.205, 0.285, 0.010), (s * 0.225, 0.335, 0.020)], 0.010, 6)
            antlers += horn([(s * 0.165, 0.320, -0.004), (s * 0.200, 0.360, -0.020), (s * 0.205, 0.405, -0.022)], 0.008, 5)
        model.add("antlers", "LEATHER", antlers)
        places = []
        for k in range(12):
            a = -2.4 + 4.8 * k / 11
            point, normal = h.spot(a, 0.150 + 0.015 * (k % 2), 0.006)
            places.append((point, (0.4 * math.sin(a), 0.15 - 0.8 * (k % 2), 0.4 * math.cos(a)), normal))
        leaves(model, lod, places, 0.060)
        fit = visor(model, h, lod, bars=3)
        for side in (-1, 1):
            fit.sieve(side, 0.16, 0.010, 4, 3)
            fit.filter(side, 0.90, -0.046, 0.028, glow=True)
            fit.pipe([(side * 1.14, -0.050), (side * 1.70, -0.030), (side * 2.05, 0.050), (side * 2.55, 0.090), (side * 2.85, 0.010)], 0.0072)
            fit.seam(side * 2.30, 0.110, 0.215, 0.085, 5)
        fit.nape(-0.010)


def hueter_feldscher(model, lod):
    s = hood(model, lod, "CLOTH", trim="LEATHER", peak=0.022, back_tip=0.034)
    hood_badge(model, lod, s, "hueter", 0.034)


def hueter_klinge(model, lod):
    s = hood(model, lod, "CLOTH", trim="TRIM", peak=0.032, brow_drop=0.028)
    face_mask(model, lod, "LEATHER")
    hood_leaves(model, lod, s)


def reaktorkoloss_schuetze(model, lod):
    head_band(model, lod, "LEATHER", 0.146, 0.020)
    goggles(model, lod, 0.026, 0.037)
    face_mask(model, lod, "METAL", glow=True)
    side_canister(model, lod, 0.104, -0.030)
    side_canister(model, lod, -0.104, -0.030)


def reaktorkoloss_bollwerk(model, lod):
    h = helm(model, lod, DOME, keel=0.0, slits=False)
    segments = (22, 14, 8)[lod]
    port = frame((0, 0.045, knight.FRONT * 0.985), (0, 0.05, 1))
    model.add("porthole", "GLOW", lathe([(0, -0.010), (0.062, -0.010), (0.060, 0.012), (0.040, 0.026), (0, 0.032)], segments, port))
    model.add("porthole_ring", "TRIM", lathe([(0.060, -0.016), (0.080, -0.016), (0.080, 0.012), (0.070, 0.022), (0.058, 0.018)], segments, port))
    if lod in CLOSE:
        bars = [box((x, 0, 0.026), (0.0045, 0.062, 0.005), 0.0, 1, port) for x in (-0.024, 0.024)] + [rivet(tuple(port @ mathutils.Vector((0.071 * math.cos(2 * math.pi * k / 10), 0.071 * math.sin(2 * math.pi * k / 10), 0.019))), (0, 0, 1), 0.006, 6) for k in range(10)]
        model.add("porthole_bars", "TRIM", bars)
        hoses = [sweep(0.013, [(s * 0.080, 0.000, 0.095), (s * 0.125, -0.020, 0.055), (s * 0.130, -0.030, -0.020), (s * 0.095, -0.050, -0.090)], 7) for s in (-1, 1)]
        model.add("helm_hoses", "LEATHER", hoses)
        fit = Fittings(model, lod, h.at)
        fit.neck_ring(-0.112, 0.030, 16)
        for side in (-1, 1):
            fit.port(side * 1.52, 0.082, 0.026)
            fit.seam(side * 0.98, 0.128, 0.222, 0.085, 5)
            fit.pipe([(side * 1.98, -0.070), (side * 2.05, 0.060), (side * 2.30, 0.150), (side * 2.80, 0.190)], 0.0085)
        fit.rivets([(-0.60, 0.150), (0.0, 0.166), (0.60, 0.150)], 9)
        fit.dial(2.62, 0.060, 0.024)
        fit.valve(-2.62, 0.060, 0.025)
        model.add("top_ring", "TRIM", lathe([(0, 0.236), (0.040, 0.240), (0.046, 0.252), (0.030, 0.268), (0, 0.270)], segments, frame((0, 0, knight.Z), (0, 1, 0))))
        model.add("top_lamp", "GLOW", lathe([(0, 0.262), (0.026, 0.266), (0.018, 0.284), (0, 0.290)], 10, frame((0, 0, knight.Z), (0, 1, 0))))


def reaktorkoloss_feldscher(model, lod):
    head_band(model, lod, "METAL", 0.140, 0.020)
    goggles(model, lod, 0.024, 0.035)
    side_canister(model, lod, 0.116, 0.080, "TRIM")
    ear_discs(model, Helm(DOME, 0.0), lod, 0.026, glow=True)


def reaktorkoloss_klinge(model, lod):
    h = helm(model, lod, KEEL, glow=True)
    brow(model, h, lod)
    breaths(model, h, lod, "GLOW")
    crest_fins(model, lod, (0.060, 0.075, 0.060), "TRIM", -0.010, 0.250, reach=0.050)
    if lod in CLOSE:
        fit = visor(model, h, lod)
        for side in (-1, 1):
            fit.filter(side, 0.86, -0.046, 0.028, glow=True)
            fit.hose([(side * 1.12, -0.052), (side * 1.70, -0.050), (side * 2.30, 0.000), (side * 2.62, 0.090)])
        fit.nape(-0.010)


PIECES = {f"{t}_{c}": globals()[f"{t}_{c}"] for t in ("erzbischof", "schmiedefuerst", "admiral", "schrottbaron", "uhrwerkmonarch", "hueter", "reaktorkoloss") for c in ("schuetze", "bollwerk", "feldscher", "klinge")}


def write(build, path):
    new_scene(3)
    for lod in range(3):
        build(Model(lod), lod)
    inward = [(name, v) for name, v in closed_volume_report() if v < 0]
    if inward:
        raise SystemExit(f"{path}: inward-facing meshes: {inward}")
    print(os.path.basename(path), export(path))


def main():
    wanted = [p for p in os.environ.get("MM_PIECES", "").split(",") if p] or list(PIECES)
    first, step = (int(x) for x in os.environ.get("MM_SHARE", "0/1").split("/"))
    for name in wanted[first::step]:
        write(PIECES[name], os.path.join(OUT_DIR, name + "_head.mmm"))


if __name__ == "__main__":
    main()
