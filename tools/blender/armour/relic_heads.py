"""Headgear of the legendary collections, one piece per class (docs/concept/legendaer_*.png), in the local frame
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
import hood as plain_hood
import open_helms
from face_helms import BarredHelm, CrossHelm, FaceParts, LeafHelm, OniHelm, PotHelm, ProwHelm, WelderHelm, crescent
from heavy_helm import HALF_DEPTH, DiverHelm, HeavyHelm, HeavyParts, heavy_face, height
from helm_fittings import SKIN, block, ring, rivet
from mm_steam import hex_bolt
from mm_export import export
from mm_kit import closed_volume_report
from mm_kit import ring as chamfered_ring
from plate_kit import Model, box, frame, lathe, lifted, new_scene, shell, smoothstep, surface_rim, sweep, translate, tube
from relic_badges import badge, facing, horn, leaf_plate

OUT_DIR = os.path.join(HERE, "..", "..", "..", "assets", "models", "armour")
CLOSE = (0, 1)


# ---- helms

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
        return (0.116 * reach * math.sin(a), y, -0.002 + 0.128 * reach * math.cos(a) + ridge), (math.sin(a), 0.35 if y > 0.15 else 0.0, math.cos(a))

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
    """A stiff mask with breathing slots: its edge crosses the bridge of the nose, it ends just below the chin."""
    rows = {0: (18, 6), 1: (12, 4), 2: (8, 2)}[lod]

    def surface(u, v):
        a = (2 * u - 1) * 1.42
        y = -0.052 + 0.105 * v
        front = max(math.cos(a), 0.0)
        r = 0.094 + 0.010 * math.sin(math.pi * v) - 0.012 * (1 - v)
        nose = 0.016 * front ** 22 * math.exp(-((v - 0.80) / 0.26) ** 2)
        return (r * 0.90 * math.sin(a), y + 0.022 * front ** 8 * v, 0.004 + r * 1.14 * math.cos(a) + 0.018 * front ** 6 * (0.6 + 0.4 * v) + nose), (math.sin(a), 0.0, math.cos(a))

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
    """A crusader's pot helm: one narrow sight under a great brass cross that covers the whole face."""
    h = CrossHelm()
    parts = FaceParts(model, lod, h)
    parts.body()
    parts.throat_guard(1, 0.052, 0.034, lambda a: 1.0 + 0.45 * max(0.0, 1.0 - abs(a) / 0.45))
    for side in (-1, 1):
        parts.slit(side * 0.10, side * 0.86, 0.050, 0.064, "GLOW")
    parts.far("TRIM", [shell(h.strip(-0.085, 0.085, lambda u: -0.160, lambda u: 0.200, SKIN + 0.003), 2, 8 if lod < 2 else 3, 0.007),
                       shell(h.strip(-1.10, 1.10, lambda u: 0.074, lambda u: 0.094, SKIN + 0.003), 12 if lod < 2 else 4, 1, 0.007)])
    if lod == 2:
        return
    parts.edge_line([(-1.10, 0.040), (1.10, 0.040)], 0.0052)
    parts.edge_line([(-math.pi, 0.196), (0.0, 0.196), (math.pi, 0.196)], 0.0070, count=26)
    parts.holes(0.26, -0.030, 5, 4)
    parts.rim()
    parts.rivets([(-1.05, 0.084), (1.05, 0.084)], 9, SKIN + 0.011)
    for side in (-1, 1):
        parts.seam(side * 1.62, -0.140, 0.180, 0.070, 8)
    model.add("fins", "TRIM", [leaf_plate((0, height(0.225), 0.045 - 0.045 * k), (0, height(0.225) + tall, 0.035 - 0.055 * k), 0.018, (1, 0, 0), 0.006) for k, tall in enumerate((0.060, 0.082, 0.060))])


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
    """A smith's welding shield bolted onto a forge: one burning slit, below it the grate of the furnace."""
    h = WelderHelm()
    parts = FaceParts(model, lod, h)
    parts.body()
    parts.throat_guard(1, 0.070, 0.050, lambda a: 1.0 if abs(a) < 0.62 else 0.62)
    parts.crown_plate(0.022)
    parts.slit(-0.42, 0.42, 0.040, 0.070, "GLOW", frame_radius=0.0060)
    parts.far("GLOW", [shell(h.strip(-0.34, 0.34, lambda u: -0.128, lambda u: -0.040, SKIN + 0.001), 6 if lod < 2 else 2, 2 if lod < 2 else 1, 0.002)])
    for side in (-1, 1):
        parts.far("TRIM", [sweep(0.016, [(side * 0.070, height(0.150), -0.060), (side * 0.096, height(0.235), -0.076), (side * 0.100, height(0.300), -0.086)], 8 if lod < 2 else 5),
                           tube(0.022, -0.008, 0.012, 9 if lod < 2 else 5, 0.0, frame((side * 0.100, height(0.296), -0.086), (0, 1, -0.1)))])
    if lod == 2:
        return
    bars = [shell(h.strip(a - 0.022, a + 0.022, lambda u: -0.134, lambda u: -0.034, SKIN + 0.004), 1, 3, 0.008) for a in (-0.30, -0.18, -0.06, 0.06, 0.18, 0.30)]
    bars += [shell(h.strip(-0.40, 0.40, lambda u, y=y: y, lambda u, y=y: y + 0.014, SKIN + 0.006), 6, 1, 0.009) for y in (-0.142, -0.036)]
    model.add("furnace_bars", "TRIM", bars)
    parts.edge_line([(-0.62, 0.100), (-0.62, -0.150)], 0.0075)
    parts.edge_line([(0.62, 0.100), (0.62, -0.150)], 0.0075)
    parts.edge_line([(-0.62, 0.100), (0.62, 0.100)], 0.0075)
    parts.rivets([(-0.52, 0.086), (0.52, 0.086)], 7)
    parts.rim()
    for side in (-1, 1):
        parts.hinge(side, 1.45, 0.056, 0.034, 9)
    parts.louvres(math.pi, -0.010, 4, 0.30)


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
    """A visor drawn out like a ship's prow, under a naval plume."""
    h = ProwHelm()
    parts = FaceParts(model, lod, h)
    parts.body()
    parts.throat_guard(2, 0.060, 0.040, lambda a: 0.72 + 0.50 * max(0.0, 1.0 - abs(a) / 1.1))
    for side in (-1, 1):
        parts.slit(side * 0.08, side * 0.74, lambda u: 0.054 + 0.006 * u, lambda u: 0.066 + 0.006 * u)
    plume = []
    count = (9, 5, 3)[lod]
    for k in range(count):
        t = k / (count - 1)
        root = (0, height(0.264 - 0.10 * t * t), 0.062 - 0.196 * t)
        plume.append(leaf_plate(root, (0, root[1] + 0.105 - 0.055 * t, root[2] - 0.075 - 0.040 * t), 0.026, (1, 0, 0), 0.016, 0.35))
    model.add("plume", "CLOTH2", plume)
    if lod == 2:
        return
    point, _ = h.spot(0.0, 0.158, 0.010)
    model.add("helm_anchor", "TRIM", badge("admiral", facing(point, (0, 0.5, 1)), 0.046, lod))
    model.add("plume_holder", "TRIM", [sweep(0.011, [(0, height(0.268 - 0.10 * t * t), 0.067 - 0.202 * t) for t in (0.0, 0.25, 0.5, 0.75, 1.0)], 6)])
    parts.edge_line([(0.0, 0.050), (0.0, -0.150)], 0.0060)
    parts.edge_line([(-1.35, 0.104), (0.0, 0.098), (1.35, 0.104)], 0.0070)
    parts.edge_line([(-1.35, -0.110), (0.0, -0.126), (1.35, -0.110)], 0.0060)
    parts.holes(0.16, -0.012, 5, 4)
    parts.rim()
    for side in (-1, 1):
        parts.hinge(side, 1.42, 0.060, 0.036, 8)
    parts.rivets([(-2.9, 0.104), (-1.6, 0.104)], 5)
    parts.rivets([(2.9, 0.104), (1.6, 0.104)], 5)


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
    """A welded bucket with a crooked slit, patched all over, a tap for a nose."""
    h = PotHelm()
    parts = FaceParts(model, lod, h)
    parts.body()
    parts.throat_guard(2, 0.056, 0.046, lambda a: 0.92 + 0.12 * math.sin(3 * a + 1.0) + 0.08 * math.sin(7 * a))
    parts.slit(-0.72, 0.10, lambda u: 0.034 + 0.014 * u, lambda u: 0.068 - 0.006 * u, "GLOW", frame_radius=0.0065)
    parts.lamp(-1, radius=0.031)
    scrap(model, h, lod, [(-0.30, 0.140, 0.40, 0.032), (0.55, 0.010, 0.34, 0.060), (2.30, 0.080, 0.40, 0.060), (-2.45, 0.000, 0.36, 0.050), (-0.62, -0.090, 0.30, 0.040)])
    if lod == 2:
        return
    parts.port(0.46, 0.070, 0.027, bars=1)
    parts.slit(-0.22, 0.34, lambda u: -0.112 + 0.010 * u, lambda u: -0.052 + 0.004 * u, "LEATHER", frame_radius=0.0060)
    parts.add("TRIM", [sweep(0.0050, h.line([(a, -0.122), (a + 0.02, -0.040)], SKIN + 0.006, 3), 5) for a in (-0.14, -0.04, 0.06, 0.16, 0.26)])
    parts.edge_line([(-math.pi, 0.176), (0.0, 0.184), (math.pi, 0.176)], 0.0085, count=26)
    parts.valve(1.70, 0.050, 0.030)
    parts.elbows(-1)
    parts.rim()
    jags = [leaf_plate((x, height(0.195), z), (x * 1.5, height(0.285) + rise, z - 0.02), 0.018, (0, 0, 1), 0.006) for x, z, rise in ((-0.050, 0.030, 0.0), (0.005, 0.040, 0.025), (0.055, 0.025, -0.012))]
    model.add("jags", "METAL", jags)


def schrottbaron_feldscher(model, lod):
    head_band(model, lod, "LEATHER", 0.142, 0.020)
    places = goggles(model, lod, 0.023, 0.035)
    if lod in CLOSE:
        extra = chamfered_ring(0.022, 0.018, 0.0, 0.008, 14 if lod == 0 else 9, places[1] @ translate(0.012, 0.030, 0.024))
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
    """A king's tournament helm: gilded bars over a dark face in which two eyes burn, a crown above."""
    h = BarredHelm()
    parts = FaceParts(model, lod, h)
    parts.body()
    parts.throat_guard(3, 0.064, 0.040)
    parts.far("LEATHER", [shell(h.strip(-0.74, 0.74, lambda u: -0.098, lambda u: 0.088, SKIN + 0.001), 12 if lod < 2 else 4, 4 if lod < 2 else 2, 0.002)])
    for side in (-1, 1):
        parts.slit(side * 0.18, side * 0.46, lambda u: 0.044 + 0.006 * u, lambda u: 0.058 + 0.008 * u, "GLOW", SKIN + 0.004, 6, 0.0)
    bars = []
    for k in range(7 if lod < 2 else 3):
        a = (k - (3 if lod < 2 else 1)) * (0.235 if lod < 2 else 0.60)
        path = [h.spot(a, y, SKIN + 0.022 + 0.016 * math.sin(math.pi * (y + 0.112) / 0.212))[0] for y in (-0.112, -0.060, -0.010, 0.045, 0.100)]
        bars.append(sweep(0.0056, path, 6 if lod < 2 else 4))
    parts.far("TRIM", bars)
    crown = []
    for k in range(7 if lod < 2 else 5):
        middle = 3 if lod < 2 else 2
        a = (k - middle) * 1.44 / middle
        root, _ = h.spot(a, 0.108, 0.010)
        tall = 0.150 - 0.072 * abs(k - middle) / middle
        crown.append(leaf_plate(root, (root[0] * 1.10, root[1] + tall, root[2] * 1.02 - 0.012), 0.012 if lod < 2 else 0.020, (math.sin(a), 0, math.cos(a)), 0.006))
    model.add("crown", "TRIM", crown)
    if lod == 2:
        return
    parts.plate(-1.62, 1.62, 0.100, 0.122, SKIN + 0.001, "TRIM", 16, 2, 0.0)
    parts.edge_line([(-0.88, 0.100), (-0.88, -0.090), (-0.60, -0.118), (0.0, -0.122), (0.60, -0.118), (0.88, -0.090), (0.88, 0.100)], 0.0078, count=24)
    point, _ = h.spot(0.0, 0.150, 0.014)
    model.add("clock", "TRIM", badge("uhrwerkmonarch", facing(point, (0, 0.35, 1)), 0.042, lod))
    parts.rim()
    for side in (-1, 1):
        parts.hinge(side, 1.45, 0.040, 0.034, 12)
        parts.dial(side * 2.06, 0.018, 0.020, SKIN + 0.004, 0.4 if side > 0 else 2.2)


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
    """Two broad cheek plates like folded leaves leave a T-shaped opening."""
    h = LeafHelm()
    parts = FaceParts(model, lod, h)
    parts.body()
    parts.throat_guard(2, 0.066, 0.044, lambda a: 0.74 + 0.30 * abs(math.sin(4 * a)))
    for side in (-1, 1):
        parts.slit(side * 0.13, side * 0.74, lambda u: 0.036 + 0.016 * u, lambda u: 0.070 - 0.004 * u)
    parts.slit(-0.10, 0.10, -0.165, -0.022, "LEATHER", across=6)
    antlers = []
    for s in (-1, 1):
        antlers += horn([(s * 0.085, 0.160, 0.0), (s * 0.150, 0.225, -0.015), (s * 0.170, 0.310, -0.005), (s * 0.140, 0.390, 0.010)], 0.016, 7 if lod < 2 else 3)
        if lod < 2:
            antlers += horn([(s * 0.155, 0.245, -0.012), (s * 0.205, 0.285, 0.010), (s * 0.225, 0.335, 0.020)], 0.011, 6)
            antlers += horn([(s * 0.165, 0.320, -0.004), (s * 0.200, 0.360, -0.020), (s * 0.205, 0.405, -0.022)], 0.009, 5)
    model.add("antlers", "LEATHER", antlers)
    if lod == 2:
        return
    places = []
    for k in range(10):
        a = -2.4 + 4.8 * k / 9
        point, normal = h.spot(a, 0.150 + 0.015 * (k % 2), 0.008)
        places.append((point, (0.4 * math.sin(a), 0.15 - 0.8 * (k % 2), 0.4 * math.cos(a)), normal))
    leaves(model, lod, places, 0.060)
    parts.edge_line([(0.0, 0.036), (0.0, 0.130), (0.0, 0.240)], 0.0080)
    parts.rim()
    for side in (-1, 1):
        for k in range(4):
            parts.edge_line([(side * 0.16, -0.130 + 0.030 * k), (side * 0.55, -0.100 + 0.034 * k), (side * 1.05, -0.050 + 0.034 * k)], 0.0036, count=7)
        parts.pipe([(side * 1.70, -0.040), (side * 2.05, 0.060), (side * 2.55, 0.100), (side * 2.85, 0.010)], 0.0080, 0.010)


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
    h = DiverHelm()
    parts = HeavyParts(model, lod, h)
    parts.body()
    parts.crown_plate()
    parts.throat_guard()
    segments = (22, 14, 8)[lod]
    port = frame((0, height(0.040), HALF_DEPTH * 1.02 + 0.010), (0, 0.03, 1))
    model.add("porthole", "GLOW", lathe([(0, -0.010), (0.062, -0.010), (0.060, 0.014), (0.040, 0.026), (0, 0.032)], segments, port, False))
    if lod < 2:
        parts.add("METAL", [ring(0.088, 0.058, -0.030, 0.006, 11, port)])
        parts.add("TRIM", [ring(0.082, 0.058, 0.004, 0.026, 11, port)])
        parts.add("METAL", [block((x, 0, 0.032), (0.0055, 0.066, 0.0055), port) for x in (-0.024, 0.024)] + [block((0, 0, 0.030), (0.066, 0.0050, 0.0050), port)])
    for side in (-1, 1):
        parts.drum(side, 1.00, -0.088, 0.028, thick=0.017, loop=1.1)
        parts.lamp(side, 0.98, 0.158)
        parts.temple(side)
    if lod == 2:
        return
    bolts = []
    for k in range(10):
        a = 2 * math.pi * (k + 0.5) / 10
        bolts += hex_bolt(tuple(port @ mathutils.Vector((0.070 * math.cos(a), 0.070 * math.sin(a), 0.026))), (0, 0.03, 1), 0.0070, 0.006, False)
    parts.add("METAL", bolts)
    for side in (-1, 1):
        parts.seam(side * 2.10, -0.050, 0.200, 0.080, 8)
        parts.rivets([(side * 0.40, 0.140), (side * 0.52, 0.200)], 5)
    parts.dial(2.62, 0.070, 0.024)
    parts.valve(-2.62, 0.070, 0.026)


def reaktorkoloss_feldscher(model, lod):
    head_band(model, lod, "METAL", 0.140, 0.020)
    goggles(model, lod, 0.024, 0.035)
    side_canister(model, lod, 0.116, 0.080, "TRIM")
    ear_discs(model, Helm(DOME, 0.0), lod, 0.026, glow=True)


def reaktorkoloss_klinge(model, lod):
    h = HeavyHelm()
    parts = heavy_face(model, lod, h, glow_eyes=True, glow_mouth=True)
    for side in (-1, 1):
        parts.drum(side, radius=0.028, thick=0.0145, loop=0.8)
    parts.sight(1)
    crest_fins(model, lod, (0.060, 0.075, 0.060), "TRIM", -0.010, 0.250, reach=0.050)
    if lod in CLOSE:
        for side in (-1, 1):
            parts.elbows(side)


# ---- Finsternis: closed helms for men, open crowns for women

def ray(point, tip, width, normal, thick=0.007):
    return leaf_plate(point, tip, width, normal, thick, 0.25)


def ray_crown(h, lod, rays, y, spread, tallest, drop, width=0.013, lean=0.03):
    """Rays that rise from a line over the brow, highest in the middle."""
    count = rays if lod < 2 else 5
    middle = (count - 1) / 2
    plates = []
    for k in range(count):
        share = (k - middle) / middle
        root, _ = h.spot(share * spread, y, 0.010)
        tall = tallest - drop * abs(share) - (0.030 if k % 2 != int(middle) % 2 else 0.0)
        plates.append(ray(root, (root[0] * (1.0 + 0.35 * abs(share)), root[1] + tall, root[2] - lean), width if lod < 2 else width * 1.6, (math.sin(share * spread), 0, math.cos(share * spread))))
    return plates


HALF_WIDTH_BRIM = 0.130


def cone(root, tip, radius):
    way = mathutils.Vector(tip) - mathutils.Vector(root)
    return lathe([(0, 0), (radius, 0), (radius * 0.72, way.length * 0.55), (0, way.length)], 8, frame(root, tuple(way)), False)


def finsternis_bollwerk(model, lod):
    """The oni general: a ribbed samurai bowl with a great lying moon over a grinning demon mask."""
    h = OniHelm()
    parts = FaceParts(model, lod, h)
    parts.body()
    parts.eyes(True)
    parts.slit(-0.46, 0.46, lambda u: -0.092 + 0.010 * abs(2 * u - 1), lambda u: -0.052 + 0.012 * abs(2 * u - 1), "GLOW", SKIN + 0.0005, 14, 0.0)
    parts.neck_lames(3 if lod < 2 else 2)
    parts.throat_guard(2, 0.066, 0.046, lambda a: 0.86 + 0.22 * abs(math.cos(1.5 * a)))

    def brim(u, v):
        a = (2 * u - 1) * 1.25
        front = max(math.cos(a), 0.0)
        return ((HALF_WIDTH_BRIM + 0.036 * v * front) * math.sin(a), height(0.108 - 0.016 * v * front), 0.010 + (0.160 + 0.050 * v * front) * math.cos(a)), (0.3 * math.sin(a), 1.0, 0.3 * math.cos(a))

    parts.far("METAL", [shell(brim, 10 if lod < 2 else 6, 1 if lod < 2 else 1, 0.006)])
    moon, _ = h.spot(0.0, 0.128, 0.016)
    model.add("moon", "TRIM", crescent((moon[0], moon[1] - 0.006, moon[2]), 0.128, 0.250, 0.050, lod))
    if lod == 2:
        return
    model.add("brow_sun", "TRIM", badge("finsternis", facing((moon[0], moon[1] + 0.022, moon[2] + 0.006), (0, 0.25, 1)), 0.040, lod))
    model.add("brow_fire", "GLOW", lathe([(0, 0), (0.015, 0.0), (0.012, 0.004), (0, 0.006)], 12, facing((moon[0], moon[1] + 0.022, moon[2] + 0.002), (0, 0.25, 1))))
    model.add("brim_edge", "TRIM", [sweep(0.0045, [brim(k / 10, 1.0)[0] for k in range(11)], 5)])
    parts.ribs(6, 0.118, 0.248)
    teeth = []
    for k in range(9):
        a = -0.40 + 0.10 * k
        fang = abs(k - 4) == 3
        for low, rise in ((True, 0.026 if fang else 0.013), (False, 0.020 if fang else 0.013)):
            y = -0.090 if low else -0.054
            root, normal = h.spot(a, y, SKIN + 0.004)
            tip, _ = h.spot(a, y + (rise if low else -rise), SKIN + 0.006)
            teeth.append(cone(root, tip, 0.0062))
    model.add("teeth", "TRIM", teeth)
    lips = [sweep(0.0060, h.line([(-0.50, -0.070), (-0.30, y), (0.0, y - 0.002), (0.30, y), (0.50, -0.070)], SKIN + 0.002, 8), 5) for y in (-0.044, -0.101)]
    model.add("lips", "CLOTH2", lips)
    whiskers = []
    for s in (-1, 1):
        for k in range(4):
            root, normal = h.spot(s * (0.10 + 0.12 * k), -0.036 - 0.003 * k, SKIN + 0.004)
            whiskers.append(leaf_plate(root, (root[0] + s * (0.045 + 0.012 * k), root[1] - 0.030 - 0.004 * k, root[2] + 0.018 - 0.010 * k), 0.0075, normal, 0.005))
    beard = [leaf_plate(h.spot(a, -0.138, SKIN + 0.002)[0], (0.16 * a, height(-0.138) - 0.040 + 0.08 * abs(a), 0.180 - 0.05 * abs(a)), 0.012, (0, 0, 1), 0.006) for a in (-0.22, -0.08, 0.08, 0.22)]
    model.add("whiskers", "CLOTH2", whiskers + beard)
    wrinkles = [sweep(0.0034, h.line([(s * 0.10, 0.086 + 0.010 * k), (s * 0.40, 0.092 + 0.011 * k), (s * 0.80, 0.104 + 0.009 * k)], SKIN, 7), 5) for s in (-1, 1) for k in range(1)]
    parts.add("TRIM", wrinkles)
    for side in (-1, 1):
        ear, _ = h.spot(side * 1.05, 0.066, 0.020)
        model.add(f"turnback_{'l' if side > 0 else 'r'}", "METAL", [leaf_plate(ear, (ear[0] + side * 0.070, ear[1] + 0.060, ear[2] - 0.010), 0.036, (side * 0.3, 0, 1), 0.007, 0.40)])


def finsternis_schuetze(model, lod):
    """The tengu hunter: a dark hood, a raven's beak over nose and mouth, feathers swept back from the temples. The eyes stay free."""
    s = hood(model, lod, "CLOTH", peak=0.022, brow_drop=0.016, back_tip=0.030)
    rows = {0: (24, 10), 1: (14, 6), 2: (8, 3)}[lod]

    def beak(u, v):
        across = 2 * u - 1
        a = math.copysign(abs(across) ** 1.7, across) * 1.35
        front = max(math.cos(a), 0.0)
        reach = 0.120 * front ** 26 * (((1.0 - v) / 0.70) ** 0.75 if v > 0.30 else 0.30 + 0.70 * (v / 0.30) ** 2)
        r = 0.094 + 0.010 * math.sin(math.pi * v)
        y = -0.050 + 0.106 * v + 0.020 * front ** 6 * v
        return (r * 0.92 * math.sin(a), y - reach * 0.42 * (1.0 - v), 0.006 + r * 1.16 * math.cos(a) + reach), (math.sin(a), 0.15, math.cos(a))

    model.add("beak", "METAL", [shell(beak, rows[0], rows[1], 0.005)])
    plumes = []
    for side in (-1, 1):
        for k in range(5 if lod < 2 else 2):
            root = (side * (0.098 - 0.004 * k), 0.130 + 0.020 * k, 0.040 - 0.010 * k)
            plumes.append(leaf_plate(root, (side * (0.150 + 0.012 * k), 0.170 + 0.042 * k, -0.120 - 0.012 * k), 0.017 if lod < 2 else 0.030, (side, 0.3, 0.2), 0.005, 0.45))
    model.add("plumes", "METAL", plumes)
    if lod == 2:
        return
    ridge = [lifted(*beak(0.5, v), 0.004) for v in (1.0, 0.85, 0.70, 0.55, 0.42, 0.30, 0.18)]
    model.add("beak_ridge", "TRIM", [sweep(0.0050, ridge, 6), surface_rim(beak, 1.0, rows[0], 0.004, 0.0040, 5)])
    split = [lifted(*beak(0.5 + 0.5 * x, 0.33 + 0.22 * abs(x)), 0.004) for x in (-0.62, -0.40, -0.22, -0.10, -0.03, 0.03, 0.10, 0.22, 0.40, 0.62)]
    model.add("beak_split", "GLOW", [sweep(0.0034, split, 5)])
    quills = [sweep(0.0026, [(side * (0.103 - 0.004 * k), 0.133 + 0.020 * k, 0.034 - 0.010 * k), (side * (0.143 + 0.010 * k), 0.158 + 0.034 * k, -0.075 - 0.010 * k)], 5) for side in (-1, 1) for k in range(5)]
    model.add("quills", "TRIM", quills)
    hood_badge(model, lod, s, "finsternis", 0.028, v=0.06)


def finsternis_feldscher(model, lod):
    """The shrine priest: a wide lacquered straw hat hung with paper seals, below it the smooth mask of a fox."""
    around = (40, 24, 12)[lod]
    foot = 0.128

    def cone(u, v):
        a = 2 * math.pi * u
        r = 0.318 * (1.0 - v) + 0.004
        return (r * math.sin(a), foot - 0.034 * (1.0 - v) ** 2 - 0.012 * math.sin(math.pi * v) + 0.150 * v ** 0.92, r * math.cos(a) - 0.004), (math.sin(a) * 0.5, 0.86, math.cos(a) * 0.5)

    model.add("straw_hat", "LEATHER", [shell(cone, around, (8, 5, 2)[lod], 0.006)])

    def fox(u, v):
        a = (2 * u - 1) * 1.45
        front = max(math.cos(a), 0.0)
        muzzle = 0.046 * front ** 10 * math.exp(-((v - 0.34) / 0.20) ** 2)
        brow = 0.008 * math.exp(-((v - 0.86) / 0.10) ** 2) * front
        r = 0.093 + 0.014 * math.sin(math.pi * min(v * 0.9 + 0.12, 1.0)) - 0.014 * (1.0 - v) ** 2
        return (r * 0.94 * math.sin(a), -0.092 + 0.200 * v, 0.004 + (r * 1.16 + muzzle + brow) * math.cos(a)), (math.sin(a), 0.0, math.cos(a))

    model.add("fox_mask", "TRIM", [shell(fox, *((26, 14), (16, 8), (8, 4))[lod], 0.005)])

    def painted(stops, radius, lift=0.0045):
        return sweep(radius, [lifted(*fox(0.5 + x, v), lift) for x, v in stops], 5)

    model.add("fox_eyes", "GLOW", [painted([(s * 0.075, 0.665), (s * 0.13, 0.700), (s * 0.195, 0.755)], 0.0070 if lod < 2 else 0.010) for s in (-1, 1)])
    if lod == 2:
        return
    marks = [painted([(s * x0, v0), (s * x1, v1)], 0.0034) for s in (-1, 1) for x0, v0, x1, v1 in ((0.17, 0.42, 0.30, 0.50), (0.16, 0.34, 0.29, 0.39), (0.030, 0.88, 0.060, 0.98))]
    marks += [painted([(0.0, 0.47), (0.0, 0.42)], 0.0100), painted([(-0.09, 0.27), (-0.03, 0.235), (0.0, 0.26), (0.03, 0.235), (0.09, 0.27)], 0.0030)]
    model.add("fox_marks", "CLOTH2", marks)
    ribs = [sweep(0.0030, [lifted(*cone(k / 16, v), 0.004) for v in (0.0, 0.3, 0.6, 0.95)], 5) for k in range(16)]
    model.add("hat_edge", "TRIM", [sweep(0.0062, [cone(k / around, 0.0)[0] for k in range(around)], 6, closed=True), sweep(0.0042, [lifted(*cone(k / 24, 0.45), 0.003) for k in range(24)], 5, closed=True)] + (ribs if lod == 0 else ribs[::2]))
    model.add("hat_fire", "GLOW", [lathe([(0, 0), (0.016, 0), (0.012, 0.010), (0, 0.016)], 8, frame((0, foot + 0.150, -0.004), (0, 1, 0)))])
    seals = []
    for a in (0.85, 1.35, 1.85, 2.5, -0.85, -1.35, -1.85, -2.5):
        x, z = 0.306 * math.sin(a), 0.306 * math.cos(a) - 0.004
        place = facing((x, foot - 0.082, z), (math.sin(a), 0, math.cos(a)))
        seals.append(box((0, 0, 0), (0.017, 0.048, 0.0016), 0.0, 1, place))
    model.add("seals", "CLOTH2", seals)


def finsternis_klinge(model, lod):
    """The shinobi: head and mouth wrapped in dark cloth, a steel brow plate with two thin blades; only the eyes are free."""
    hood(model, lod, "LEATHER", trim="", peak=0.006, brow_drop=0.022)
    wrap = {0: (18, 7), 1: (12, 4), 2: (8, 2)}[lod]

    def cloth(u, v):
        a = (2 * u - 1) * 1.52
        front = max(math.cos(a), 0.0)
        fold = 0.0035 * math.sin(16 * v + 2.2 * a)
        r = 0.095 + 0.010 * math.sin(math.pi * v) - 0.014 * (1 - v) + fold
        return (r * 0.92 * math.sin(a), -0.078 + 0.104 * v + 0.010 * front ** 6 * v, 0.004 + r * 1.14 * math.cos(a) + 0.018 * front ** 6 * (0.4 + 0.6 * v)), (math.sin(a), 0.0, math.cos(a))

    model.add("mouth_cloth", "CLOTH2", [shell(cloth, wrap[0], wrap[1], 0.005)])
    count = (22, 14, 7)[lod]

    def brow(u, v):
        a = (2 * u - 1) * 1.05
        front = max(math.cos(a), 0.0)
        return (0.112 * math.sin(a), 0.098 + 0.040 * v + 0.012 * front ** 8 * v - 0.012 * front ** 10 * (1 - v), 0.131 * math.cos(a) + 0.004 * front ** 8), (math.sin(a), 0.1, math.cos(a))

    model.add("brow_plate", "METAL", [shell(brow, count, 2, 0.007)])
    blades = []
    for s in (-1, 1):
        root, _ = brow(0.5 + s * 0.13, 0.8)
        blades += [leaf_plate(root, (s * 0.090, 0.330, 0.050), 0.013, (0, 0, 1), 0.006, 0.30)]
    model.add("brow_blades", "TRIM", blades)
    ends = [[(s * 0.030, 0.105, -0.128), (s * 0.055, 0.060, -0.170), (s * 0.048, -0.020, -0.196), (s * 0.075, -0.110, -0.205)] for s in (-1, 1)]
    model.add("knot", "CLOTH2", [box((0, 0, 0), (0.030, 0.018, 0.014), 0.3, 1, translate(0, 0.108, -0.132))] + [leaf_plate(a, b, w, (0.15, 0, -1), 0.005, 0.4) for line in ends for a, b, w in zip(line, line[1:], (0.013, 0.018, 0.021))])
    if lod == 2:
        return
    model.add("brow_edge", "TRIM", [sweep(0.0036, [lifted(*brow(k / 20, v), 0.004) for k in range(21)], 5) for v in (0.0, 1.0)])
    middle, _ = brow(0.5, 0.5)
    model.add("brow_sun", "TRIM", badge("finsternis", facing((middle[0], middle[1], middle[2] + 0.006), (0, 0.1, 1)), 0.026, lod))
    model.add("brow_embers", "GLOW", [sweep(0.0026, [lifted(*brow(0.5 + s * x, v), 0.005) for x, v in ((0.17, 0.35), (0.27, 0.65), (0.36, 0.35), (0.45, 0.60))], 4) for s in (-1, 1)])
    model.add("cloth_edge", "LEATHER", [surface_rim(cloth, 1.0, wrap[0], 0.003, 0.0040, 5)])


def crown_band(model, lod, dip=0.014, arc=1.75):
    """A narrow open circlet that dips in a point over the brow and ends behind the temples."""
    count = (30, 18, 9)[lod]

    def surface(u, v):
        a = (2 * u - 1) * arc
        front = max(math.cos(a), 0.0)
        y = 0.146 - dip * front ** 14 - 0.016 * (1.0 - front) + (0.011 + 0.010 * front ** 8) * v
        return (0.104 * math.sin(a), y, 0.121 * math.cos(a) - 0.010), (math.sin(a), 0.1, math.cos(a))

    model.add("band", "TRIM", [shell(surface, count, 1, 0.0055)])
    if lod < 2:
        model.add("brow_stone", "GLOW", lathe([(0, 0), (0.0085, 0.0), (0.0065, 0.005), (0, 0.009)], 6, frame(lifted(*surface(0.5, 0.45), 0.004), (0, 0.1, 1))))
    return surface


def crown_rays(surface, lod, spots, width=0.0095):
    plates = []
    for a_share, tall, out, back in spots if lod < 2 else spots[::2]:
        root, normal = surface(0.5 + 0.5 * a_share, 0.7)
        plates.append(ray(root, (root[0] + math.copysign(out, a_share) * (a_share != 0), root[1] + tall, root[2] - back), width if lod < 2 else width * 1.8, normal, 0.0055))
    return plates


def finsternis_bollwerk_crown(model, lod):
    s = crown_band(model, lod)
    fan = [(0.0, 0.135, 0.0, 0.020)]
    for side in (-1, 1):
        fan += [(side * 0.15, 0.080, 0.008, 0.015), (side * 0.29, 0.115, 0.020, 0.020), (side * 0.43, 0.070, 0.024, 0.020), (side * 0.57, 0.092, 0.036, 0.026), (side * 0.72, 0.055, 0.036, 0.030)]
    model.add("rays", "TRIM", crown_rays(s, lod, fan))


def finsternis_schuetze_crown(model, lod):
    s = crown_band(model, lod)
    model.add("rays", "TRIM", crown_rays(s, lod, [(0.0, 0.062, 0.0, 0.010)] + [(side * a, tall, out, back) for side in (-1, 1) for a, tall, out, back in ((0.66, 0.078, 0.040, 0.075), (0.80, 0.055, 0.052, 0.095), (0.92, 0.024, 0.056, 0.105))], 0.0115))


def finsternis_feldscher_crown(model, lod):
    crown_band(model, lod)
    centre = (0, 0.150, -0.130)
    n = (40, 22, 11)[lod]
    halo = [ring(0.166, 0.158, -0.003, 0.003, n, frame(centre, (0, 0, 1)))]
    for k in range(13 if lod < 2 else 5):
        a = -1.70 + 3.4 * k / (12 if lod < 2 else 4)
        way, long = (math.sin(a), math.cos(a)), 0.088 if k % 2 == 0 else 0.046
        halo.append(ray((centre[0] + 0.160 * way[0], centre[1] + 0.160 * way[1], centre[2]), (centre[0] + (0.162 + long) * way[0], centre[1] + (0.162 + long) * way[1], centre[2] - 0.008), 0.0095, (0, 0, 1), 0.0055))
    if lod < 2:
        halo += [sweep(0.0045, [(side * 0.101, 0.135, -0.030), (side * 0.128, 0.140, -0.090), (side * 0.158, 0.150, -0.130)], 5) for side in (-1, 1)]
    model.add("halo", "TRIM", halo)
    model.add("halo_fire", "GLOW", ring(0.156, 0.151, -0.002, 0.002, n, frame(centre, (0, 0, 1))))


def finsternis_klinge_crown(model, lod):
    s = crown_band(model, lod, dip=0.024)
    model.add("rays", "TRIM", crown_rays(s, lod, [(side * a, tall, out, back) for side in (-1, 1) for a, tall, out, back in ((0.40, 0.118, 0.026, 0.055), (0.62, 0.070, 0.040, 0.085), (0.84, 0.020, 0.040, 0.100))], 0.0125))


ECLIPSE = {f"finsternis_{c}{kind}": globals()[f"finsternis_{c}{kind}"] for c in ("schuetze", "bollwerk", "feldscher", "klinge") for kind in ("", "_crown")}
PIECES = {f"{t}_{c}": globals()[f"{t}_{c}"] for t in ("erzbischof", "schmiedefuerst", "admiral", "schrottbaron", "uhrwerkmonarch", "hueter", "reaktorkoloss") for c in ("schuetze", "bollwerk", "feldscher", "klinge")} | ECLIPSE
PIECES |= {f"{t}_bollwerk_open": build for t, build in open_helms.RELICS.items()} | open_helms.CLASSIC
NAMED_IN_FULL = ("_crown", "_open")


def write(build, path):
    new_scene(3)
    for lod in range(3):
        build(Model(lod), lod)
    inward = [(name, v) for name, v in closed_volume_report() if v < 0]
    if inward:
        raise SystemExit(f"{path}: inward-facing meshes: {inward}")
    print(os.path.basename(path), export(path))


def main():
    out_dir = os.environ.get("MM_OUT_DIR", OUT_DIR)
    wanted = [p for p in os.environ.get("MM_PIECES", "").split(",") if p] or list(PIECES)
    first, step = (int(x) for x in os.environ.get("MM_SHARE", "0/1").split("/"))
    for name in wanted[first::step]:
        write(PIECES[name], os.path.join(out_dir, name + ("" if name.endswith(NAMED_IN_FULL) else "_head") + ".mmm"))


if __name__ == "__main__":
    main()
