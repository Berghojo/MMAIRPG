"""Weapons of the extra class sets (docs/concept/set_{kupfer,koenigsgold,nachtstahl,rubinglut}.png), five per set:
kupfer - riveted copper with valve wheels, koenig - gold and ivory with suns and wings, nacht - faceted black steel with silver edges,
rubin - black lacquer with gold-edged crescents round glowing rubies,
herz - slim black steel with silver edges and slits that glow from inside.

Writes assets/models/weapons/<set>_<rifle|steam_hammer|tower_shield|lantern_staff|cleaver>.mmm in the frames of the
standard weapons (grip axis at y = -0.06 along +Z, edge towards -Y, shields facing +X). MM_PIECES=nacht_cleaver,... limits it."""
import math
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))

from mm_blade import FAR_SECTION, MIDDLE_SECTION, NEAR_SECTION, forged, lengths, point_at
from mm_kit import Model, blade, box, frame, lathe, new_scene, save_and_export, shell, slab, sweep, translate, tube
from mm_steam import GRIP_Y, collar, gauge, gear, grip_wrap, pommel, rivet, valve_wheel

LODS = [{"round": 20, "fine": 12, "bevel": 0.004, "near": True, "mid": True}, {"round": 12, "fine": 7, "bevel": 0.0, "near": False, "mid": True},
        {"round": 8, "fine": 5, "bevel": 0.0, "near": False, "mid": False}]
OUT_DIR = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "..", "assets", "models", "weapons")


def along(z=0.0, y=GRIP_Y, x=0.0):
    return translate(x, y, z)


def circle(centre, radius, count, side=(1, 0, 0), up=(0, 1, 0), start=0.0):
    return [tuple(c + radius * (math.cos(start + 2 * math.pi * k / count) * s + math.sin(start + 2 * math.pi * k / count) * u) for c, s, u in zip(centre, side, up)) for k in range(count)]


def both_sides(make):
    return [make(side) for side in (1, -1)]


def gem(centre, normal, radius, height, sides=6):
    return lathe([(0, 0), (radius, 0), (radius * 0.62, height * 0.75), (0, height)], sides, frame(centre, normal))


def feather(root, angle, length, width, x, thick=0.005):
    """A flat pointed feather in the z/y plane, `angle` from +Z towards +Y."""
    ca, sa = math.cos(angle), math.sin(angle)
    shape = [(0, -0.4), (0.30, -1.0), (0.72, -0.62), (1.0, 0.0), (0.66, 0.50), (0.28, 0.72), (0, 0.4)]
    return slab([(root[0] + ca * t * length - sa * w * width, root[1] + sa * t * length + ca * w * width) for t, w in shape], thick, 0.0, 1, translate(x, 0, 0))


def horn_outline(root, leans, length, width, steps):
    """A crescent in the z/y plane that leaves `root` at the first lean (from +Z towards +Y) and curves to the second."""
    at, outer, inner = root, [], []
    for k in range(steps + 1):
        t = k / steps
        lean = leans[0] + (leans[1] - leans[0]) * t ** 1.2
        half = width * (0.7 + 0.9 * t) * (1.0 - t) ** 0.75 + 0.0008
        outer.append((at[0] + math.sin(lean) * half, at[1] - math.cos(lean) * half))
        inner.append((at[0] - math.sin(lean) * half, at[1] + math.cos(lean) * half))
        at = (at[0] + math.cos(lean) * length / steps, at[1] + math.sin(lean) * length / steps)
    return outer + inner[::-1]


def horn(root, leans, length, width, x=0.0, thick=0.006, steps=12, side=1):
    outline = [(side * z, y) for z, y in horn_outline(root, leans, length, width, steps)]
    return slab(outline[::side], thick, 0.0, 1, translate(x, 0, 0))


def horns(model, name, specs, d, x=0.0, sides=(1,)):
    """Gold crescents with a slightly smaller, thicker blade of black lacquer inside. specs: (root, leans, length, width)"""
    steps = 14 if d["near"] else 8 if d["mid"] else 4
    model.add(name + "_edges", "TRIM", [horn(*spec, x, 0.006, steps, side) for spec in specs for side in sides])
    model.add(name, "METAL", [horn(root, leans, length * 0.95, width * 0.72, x, 0.0095, steps, side) for root, leans, length, width in specs for side in sides])


# ---- rifles

STOCKS = {
    "kupfer": [(0.012, -0.024), (-0.10, -0.022), (-0.34, 0.004), (-0.36, -0.140), (-0.30, -0.140), (-0.16, -0.090), (-0.075, -0.122), (-0.030, -0.116), (-0.018, -0.070), (0.012, -0.05)],
    "koenig": [(0.012, -0.022), (-0.10, -0.018), (-0.24, -0.002), (-0.37, 0.030), (-0.345, -0.060), (-0.375, -0.150), (-0.26, -0.120), (-0.14, -0.082), (-0.080, -0.118), (-0.030, -0.112), (-0.018, -0.070), (0.012, -0.05)],
    "nacht": [(0.012, -0.022), (-0.09, -0.026), (-0.20, 0.000), (-0.39, 0.020), (-0.30, -0.060), (-0.36, -0.155), (-0.17, -0.092), (-0.085, -0.128), (-0.040, -0.100), (-0.018, -0.070), (0.012, -0.05)],
    "rubin": [(0.012, -0.022), (-0.10, -0.016), (-0.22, -0.008), (-0.38, 0.045), (-0.350, -0.030), (-0.345, -0.090), (-0.385, -0.165), (-0.25, -0.128), (-0.14, -0.080), (-0.085, -0.124), (-0.035, -0.112), (-0.018, -0.070), (0.012, -0.05)],
    "herz": [(0.012, -0.024), (-0.09, -0.014), (-0.24, -0.014), (-0.36, 0.014), (-0.385, -0.010), (-0.360, -0.142), (-0.335, -0.150), (-0.290, -0.074), (-0.15, -0.062), (-0.085, -0.122), (-0.040, -0.118), (-0.018, -0.070), (0.012, -0.05)],
}


def rifle(model, theme, d):
    model.add("stock", "METAL" if theme == "nacht" else "LEATHER", slab(STOCKS[theme], 0.020, d["bevel"], 1))
    model.add("receiver", "METAL", [box((0, -0.010, 0.09), (0.030, 0.038, 0.095), d["bevel"], 1), box((0, -0.040, 0.42), (0.018, 0.016, 0.13), d["bevel"], 1)])
    glass = {"kupfer": [(0, 0.20), (0.044, 0.20), (0.048, 0.23), (0.048, 0.35), (0.044, 0.38), (0, 0.38)], "koenig": [(0, 0.20), (0.030, 0.20), (0.042, 0.30), (0.030, 0.40), (0, 0.40)],
             "nacht": [(0, 0.19), (0.026, 0.20), (0.050, 0.28), (0.032, 0.42), (0, 0.43)], "rubin": [(0, 0.20), (0.022, 0.20), (0.044, 0.27), (0.046, 0.31), (0.036, 0.37), (0.022, 0.42), (0, 0.42)],
             "herz": [(0, 0.21), (0.030, 0.21), (0.034, 0.24), (0.034, 0.36), (0.030, 0.39), (0, 0.39)]}[theme]
    facets = 6 if theme == "nacht" else d["round"]
    model.add("glass", "GLOW", lathe(glass, facets, along(0, 0.018)))
    model.add("barrel", "METAL", lathe([(0, 0.36), (0.030, 0.36), (0.030, 0.60), (0.024, 0.62), (0.024, 0.98), (0.017, 1.0), (0.017, 1.10), (0, 1.10)], d["fine"], along(0, 0.018)))
    trim = [collar(0.052, z, 0.026, facets, 0.0, 0.018) for z in (0.20, 0.405)]
    if d["mid"]:
        trim += [collar(0.0275, z, 0.018, d["fine"], 0.0, 0.018) for z in (0.68, 0.84, 0.98)]
        for k in range(4 if theme != "nacht" else 3):
            a = math.pi / 4 + k * (math.pi / 2 if theme != "nacht" else 2 * math.pi / 3)
            reach = 0.053 if theme != "nacht" else 0.050
            trim.append(sweep(0.0045, [(reach * math.cos(a), 0.018 + reach * math.sin(a), 0.20), (1.05 * reach * math.cos(a), 0.018 + 1.05 * reach * math.sin(a), 0.30), (reach * math.cos(a), 0.018 + reach * math.sin(a), 0.405)], 5))
        trim.append(sweep(0.004, [(0, -0.044 - 0.036 * math.sin(math.pi * k / 8), 0.005 + 0.085 * k / 8) for k in range(9)], 5))
    if theme == "kupfer":
        trim.append(lathe([(0.018, 1.06), (0.040, 1.08), (0.046, 1.16), (0.046, 1.185), (0.026, 1.185), (0.020, 1.10)], d["fine"], along(0, 0.018)))
        if d["mid"]:
            hose = [(0.030, -0.02, 0.12), (0.075, -0.06, 0.20), (0.080, -0.075, 0.36), (0.060, -0.05, 0.50), (0.024, -0.02, 0.56)]
            model.add("hose", "LEATHER", sweep(0.010, hose, 6))
            gauge(model, "pressure", (-0.031, 0.0, 0.09), (-1, 0, 0), 0.030, 2.0, d["fine"] + 2, d["near"])
    elif theme == "koenig":
        trim.append(lathe([(0.018, 1.02), (0.030, 1.05), (0.022, 1.09), (0.044, 1.17), (0.036, 1.185), (0.016, 1.12)], d["fine"], along(0, 0.018)))
        if d["mid"]:
            wings = [feather((0.02, 0.012), 2.65 - 0.26 * k, 0.17 - 0.028 * k, 0.018, side * 0.032) for side in (1, -1) for k in range(3)]
            trim += wings
            model.add("stones", "GLOW", both_sides(lambda s: gem((s * 0.030, -0.008, 0.12), (s, 0, 0), 0.018, 0.012, 8)))
    elif theme == "herz":
        drum = [(0.036, 0.215), (0.050, 0.225), (0.050, 0.375), (0.036, 0.385)]
        model.add("drum_ribs", "METAL", [box((0.045 * math.cos(a), 0.018 + 0.045 * math.sin(a), 0.30), (0.009, 0.009, 0.082), 0.0, 1) for a in (math.pi / 6 + math.pi / 3 * k for k in range(6))])
        trim += [collar(drum[1][0] + 0.004, z, 0.012, d["round"], 0.0, 0.018) for z in (0.225, 0.375)]
        model.add("lower_barrel", "METAL", lathe([(0, 0.42), (0.014, 0.42), (0.014, 1.06), (0, 1.06)], d["fine"], along(0, -0.022)))
        trim += [box((0, -0.002, z), (0.022, 0.034, 0.010), 0.0, 1) for z in (0.66, 0.90, 1.05)]
        if d["mid"]:
            model.add("vents", "GLOW", [box((s * 0.0245, 0.018, z), (0.0012, 0.004, 0.017), 0.0, 1) for s in (1, -1) for z in (0.72, 0.77, 0.82)])
            trim.append(sweep(0.0050, [(0, 0.034, 0.02), (0, 0.062, -0.012), (0, 0.066, -0.034)], 5))
            trim += [box((s * 0.031, -0.010, 0.10), (0.0015, 0.020, 0.060), 0.0, 1) for s in (1, -1)]
    elif theme == "rubin":
        horns(model, "muzzle_horns", [((0.94, 0.034), (0.75, -0.10), 0.26, 0.020), ((0.94, 0.002), (-0.75, 0.10), 0.22, 0.018)], d)
        if d["mid"]:
            horns(model, "sight_horn", [((0.16, 0.030), (2.40, 1.25), 0.13, 0.015)], d)
            model.add("stones", "GLOW", both_sides(lambda s: gem((s * 0.030, -0.008, 0.10), (s, 0, 0), 0.020, 0.013, 6)))
            trim += [box((s * 0.031, -0.008, z), (0.003, 0.004, 0.030), 0.0, 1) for s in (1, -1) for z in (0.045, 0.155)]
    else:
        spike = [(1.02, 0.030), (1.10, 0.046), (1.34, 0.018), (1.10, -0.010), (1.02, 0.006)]
        model.add("spike", "METAL", blade(spike, (), lambda z, y: 0.0075 if abs(y - 0.018) < 0.012 else 0.0015))
        if d["mid"]:
            trim += [feather((0.98, 0.030), 2.4, 0.085, 0.014, 0.0), feather((0.98, 0.006), -2.4, 0.085, 0.014, 0.0)]
    model.add("trim", "TRIM", trim)


# ---- hammers

HEAD_Z = 0.90


def hammer(model, theme, d):
    head = (0.0, GRIP_Y, HEAD_Z)
    model.add("haft", "METAL", tube(0.019, -0.24, 0.84, 6 if theme == "nacht" else d["fine"], 0.0, along()))
    model.add("grip", "LEATHER", grip_wrap(-0.21, 0.04, 0.0235, d["fine"], d["near"], 0.03))
    trim = [collar(0.028, z, 0.026, d["fine"]) for z in (0.08, 0.40, 0.72)] + [pommel(-0.25, 0.030, d["fine"])]
    if theme == "kupfer":
        for s in (1, -1):
            trim.append(box((0, GRIP_Y + s * 0.175, HEAD_Z), (0.118, 0.032, 0.118), 0.016 if d["mid"] else 0.0, 1))
        trim.append(box((0, GRIP_Y, HEAD_Z), (0.108, 0.020, 0.108), 0.0, 1))
        model.add("head", "METAL", box(head, (0.100, 0.185, 0.100), 0.0, 1))
        if d["near"]:
            rivets = [rivet((s * 0.100, GRIP_Y + y, HEAD_Z + z), (s, 0, 0), 0.010, 6) for s in (1, -1) for y in (-0.10, -0.045, 0.045, 0.10) for z in (-0.078, 0.078)]
            rivets += [rivet((x, GRIP_Y + s * 0.207, HEAD_Z + z), (0, s, 0), 0.012, 6) for s in (1, -1) for x in (-0.08, 0.08) for z in (-0.08, 0.08)]
            trim += rivets
        if d["mid"]:
            for s in (1, -1):
                trim += valve_wheel((s * 0.104, GRIP_Y + 0.085, HEAD_Z), (s, 0, 0), 0.040, 4, 12)
            model.add("windows", "GLOW", both_sides(lambda s: box((s * 0.100, GRIP_Y - 0.085, HEAD_Z), (0.006, 0.030, 0.040), 0.0, 1)))
    elif theme == "koenig":
        place = frame(head, (0, 1, 0))
        model.add("core", "GLOW", tube(0.092, -0.13, 0.13, d["round"], 0.0, place))
        cap = [(0, 0.10), (0.104, 0.10), (0.126, 0.125), (0.126, 0.175), (0.100, 0.215), (0.060, 0.225), (0, 0.225)]
        model.add("caps", "METAL", [lathe(cap, 8, frame(head, (0, s, 0))) for s in (1, -1)])
        trim += [tube(0.131, s * 0.150 - 0.012, s * 0.150 + 0.012, 8, 0.0, place) for s in (1, -1)]
        trim.append(tube(0.102, -0.016, 0.016, d["round"], 0.0, place))
        if d["mid"]:
            for k in range(6):
                a = 2 * math.pi * k / 6
                x, z = 0.098 * math.cos(a), HEAD_Z + 0.098 * math.sin(a)
                trim.append(sweep(0.0075, [(x, GRIP_Y - 0.13, z), (x * 1.06, GRIP_Y, HEAD_Z + (z - HEAD_Z) * 1.06), (x, GRIP_Y + 0.13, z)], 5))
            trim += [feather((0.80, GRIP_Y), 0.55 + 0.35 * k, 0.12 - 0.02 * k, 0.020, 0.0) for k in range(3)] + [feather((0.80, GRIP_Y), -0.55 - 0.35 * k, 0.12 - 0.02 * k, 0.020, 0.0) for k in range(3)]
            model.add("finial", "GLOW", gem((0, GRIP_Y, HEAD_Z + 0.100), (0, 0, 1), 0.030, 0.060, 6))
    elif theme == "herz":
        model.add("core", "GLOW", box(head, (0.074, 0.150, 0.074), 0.0, 1))
        model.add("grille", "METAL", [box((0, GRIP_Y + y, HEAD_Z), (0.092, 0.012, 0.092), 0.004 if d["mid"] else 0.0, 1) for y in (-0.078, -0.039, 0.0, 0.039, 0.078)])
        face = [(0, 0.105), (0.094, 0.105), (0.120, 0.128), (0.120, 0.185), (0.104, 0.205), (0, 0.205)]
        model.add("faces", "METAL", [lathe(face, 8, frame(head, (0, s, 0))) for s in (1, -1)])
        trim += [tube(0.125, s * 0.156 - 0.009, s * 0.156 + 0.009, 8, 0.0, frame(head, (0, 1, 0))) for s in (1, -1)]
        trim += [box((sx * 0.084, GRIP_Y, HEAD_Z + sz * 0.084), (0.013, 0.112, 0.013), 0.0, 1) for sx in (1, -1) for sz in (1, -1)]
        trim.append(lathe([(0, 0.72), (0.028, 0.72), (0.050, 0.80), (0, 0.81)], 8, along()))
        if d["near"]:
            trim += [rivet((x, GRIP_Y + s * 0.205, HEAD_Z + z), (0, s, 0), 0.011, 6) for s in (1, -1) for x in (-0.06, 0.06) for z in (-0.06, 0.06)]
            model.add("chain", "TRIM", [sweep(0.0042, circle((0.0, GRIP_Y - 0.030, z), 0.013, 8, (1, 0, 0) if k % 2 else (0, 1, 0), (0, 0, 1)), 5, closed=True) for k, z in enumerate(0.44 + 0.019 * n for n in range(14))])
    elif theme == "rubin":
        model.add("core", "METAL", box(head, (0.080, 0.110, 0.086), 0.018 if d["mid"] else 0.0, 1))
        face = [(0, 0.10), (0.086, 0.10), (0.112, 0.130), (0.112, 0.175), (0.092, 0.200), (0, 0.200)]
        model.add("faces", "METAL", [lathe(face, 8, frame(head, (0, s, 0))) for s in (1, -1)])
        trim += [tube(0.116, s * 0.152 - 0.010, s * 0.152 + 0.010, 8, 0.0, frame(head, (0, 1, 0))) for s in (1, -1)]
        horns(model, "crown", [((HEAD_Z + 0.075, GRIP_Y + 0.045), (1.15, -0.10), 0.27, 0.030), ((HEAD_Z + 0.075, GRIP_Y - 0.045), (-1.15, 0.10), 0.27, 0.030)], d)
        model.add("ruby", "GLOW", both_sides(lambda s: gem((s * 0.082, GRIP_Y, HEAD_Z), (s, 0, 0), 0.046, 0.030, 6)))
        if d["mid"]:
            trim += [lathe([(0.044, 0.0), (0.062, 0.0), (0.056, 0.014), (0.046, 0.016)], 6, frame((s * 0.078, GRIP_Y, HEAD_Z), (s, 0, 0))) for s in (1, -1)]
            horns(model, "beard", [((HEAD_Z - 0.075, GRIP_Y + 0.030), (1.75, 2.90), 0.16, 0.018), ((HEAD_Z - 0.075, GRIP_Y - 0.030), (-1.75, -2.90), 0.16, 0.018)], d)
    else:
        steel, edges = [], []
        directions = [(0, 1, 0), (0, -1, 0), (1, 0, 0), (-1, 0, 0), (0, 0, 1)]
        steel.append(lathe([(0, -0.105), (0.070, -0.085), (0.108, 0.0), (0.070, 0.085), (0, 0.105)], 8, frame(head, (0, 0, 1))))
        for n in directions:
            main = abs(n[1]) > 0.5
            reach = 0.165 if main else 0.075
            base = tuple(h + c * (0.055 if main else 0.05) for h, c in zip(head, n))
            steel.append(lathe([(0, 0), (0.074, 0), (0.088, reach * 0.35), (0.070, reach * 0.72), (0.030 if main else 0.0, reach), (0, reach)], 6 if main else 4, frame(base, n)))
            if d["mid"]:
                edges.append(lathe([(0.078, reach * 0.24), (0.094, reach * 0.35), (0.082, reach * 0.48), (0.070, reach * 0.35)], 6 if main else 4, frame(base, n)))
        model.add("mace", "METAL", steel)
        trim += edges
        trim.append(lathe([(0, 0.70), (0.030, 0.70), (0.054, 0.80), (0, 0.82)], 6, along()))
    model.add("trim", "TRIM", trim)


# ---- shields

SHIELD_Y, FACE_X = -0.20, 0.115


def shield_outline(theme, a):
    """(z, y) of the border at angle a, measured from the top."""
    c, s = math.cos(a), math.sin(a)
    if theme == "kupfer":
        return 0.400 * s, 0.400 * c
    if theme == "koenig":
        return 0.335 * math.copysign(abs(s) ** 0.92, s), (0.480 if c > 0 else 0.600) * c * (1.0 + 0.10 * abs(c) ** 6)
    if theme == "rubin":
        return 0.325 * math.copysign(abs(s) ** 0.80, s) * (1.0 if c > 0 else 1.0 - 0.55 * abs(c) ** 2.2), (0.400 if c > 0 else 0.660) * c
    if theme == "herz":
        return 0.345 * math.copysign(abs(s) ** 0.72, s) * (1.0 if c > 0 else 1.0 - 0.80 * abs(c) ** 1.8), (0.430 * c - 0.110 * max(c, 0.0) ** 14 if c > 0 else 0.680 * c)
    width = 0.330 * math.copysign(min(1.0, abs(s) ** 0.60), s) * (1.0 if c > 0 else (1.0 - abs(c) ** 1.6))
    return width, 0.430 * c + 0.05 * max(c, 0.0) ** 8 if c > 0 else 0.700 * c


BULGE = {"kupfer": 0.085, "koenig": 0.070, "nacht": 0.060, "rubin": 0.075, "herz": 0.070}


def shield_point(theme, a, r, lift=0.0):
    z, y = shield_outline(theme, a)
    dome = 1.0 - r * r if theme != "nacht" else 1.0 - abs(z * r) / 0.34
    return (FACE_X + BULGE[theme] * dome - 0.030 * (r if theme != "nacht" else r * r) + lift, SHIELD_Y + y * r, z * r)


def shield_ring(theme, r, count, lift):
    return [shield_point(theme, 2 * math.pi * k / count, r, lift) for k in range(count)]


def ray(theme, a, r0, r1, width, lift, thick=0.007):
    def surface(u, v):
        r = r0 + (r1 - r0) * v
        half = width * (1.0 - v) * (2 * u - 1)
        x, y, z = shield_point(theme, a + half / max(r, 0.12), r, lift + 0.006 * (1.0 - abs(2 * u - 1)))
        return (x, y, z), (1.0, 0.0, 0.0)
    return shell(surface, 2, 4, thick)


SHIELD_SCROLLS = ([(0.25, 0.30), (0.45, 0.55), (0.75, 0.70), (1.05, 0.62), (1.10, 0.44), (0.88, 0.40)],
                  [(2.95, 0.24), (2.55, 0.46), (2.05, 0.66), (1.65, 0.70), (1.50, 0.54), (1.72, 0.46)],
                  [(3.06, 0.36), (2.92, 0.62), (2.72, 0.84)])


def scroll(theme, side, points, d):
    """A raised gold line on the shield's face through (angle from the top, share of the radius)."""
    line = [shield_point(theme, side * a, r, 0.017) for a, r in smooth_line(points, 4 if d["near"] else 2)]
    return sweep(0.0085, line, 5)


SHIELD_HORNS = (((0.055, 0.165), (0.55, 1.95), 0.27, 0.034), ((0.190, 0.090), (0.45, 1.85), 0.24, 0.030))


def shield(model, theme, d):
    count = {True: 40, False: 20}[d["near"]] if d["mid"] else 14
    face = shell(lambda u, v: (shield_point(theme, 2 * math.pi * u, max(v, 0.002)), (1.0, 0.0, 0.0)), count, 5 if d["mid"] else 2, 0.014)
    model.add("board", {"kupfer": "METAL", "koenig": "CLOTH2", "nacht": "LEATHER", "rubin": "METAL", "herz": "METAL"}[theme], face)
    trim = [sweep(0.021 if theme != "nacht" else 0.017, shield_ring(theme, 1.0, count, 0.0), 6 if d["mid"] else 4, closed=True)]
    centre = shield_point(theme, 0.0, 0.0)
    if theme == "kupfer":
        trim.append(sweep(0.013, shield_ring(theme, 0.74, count, 0.016), 5, closed=True))
        trim.append(lathe([(0, 0), (0.095, 0), (0.090, 0.016), (0.045, 0.026), (0, 0.030)], d["round"], frame(centre, (1, 0, 0))))
        if d["mid"]:
            trim += valve_wheel((centre[0] + 0.045, centre[1], centre[2]), (1, 0, 0), 0.105, 5, d["round"], 0.011)
            straps = [sweep(0.022, [shield_point(theme, 2 * math.pi * k / 6 + 0.26, r, 0.006) for r in (0.30, 0.50, 0.72, 0.96)], 4) for k in range(6)]
            model.add("straps", "LEATHER", straps)
        if d["near"]:
            trim += [rivet(shield_point(theme, 2 * math.pi * k / 18, 0.87, 0.013), (1, 0, 0), 0.018, 6) for k in range(18)]
    elif theme == "koenig":
        rays = 16 if d["mid"] else 8
        trim += [ray(theme, 2 * math.pi * k / rays, 0.16, 0.80 if k % 2 == 0 else 0.55, 0.042, 0.005) for k in range(rays)]
        trim.append(lathe([(0, 0), (0.092, 0), (0.096, 0.014), (0.070, 0.026), (0, 0.026)], d["round"], frame(centre, (1, 0, 0))))
        model.add("stone", "GLOW", lathe([(0, 0.022), (0.062, 0.024), (0.050, 0.046), (0.026, 0.058), (0, 0.060)], d["fine"], frame(centre, (1, 0, 0))))
        if d["mid"]:
            model.add("inner_rim", "METAL", sweep(0.012, shield_ring(theme, 0.90, count, 0.003), 5, closed=True))
    elif theme == "herz":
        crack = [(0.05, 0.62), (0.32, 0.44), (-0.60, 0.22), (1.40, 0.16), (2.60, 0.30), (-2.95, 0.46), (3.02, 0.66), (-3.10, 0.84)]
        model.add("crack", "GLOW", sweep(0.0125, [shield_point(theme, a, r, 0.012) for a, r in crack], 5))
        if d["mid"]:
            model.add("inner_rim", "TRIM", sweep(0.0075, shield_ring(theme, 0.86, count, 0.014), 5, closed=True))
            straps = [[(1.15, 0.92), (0.95, 0.52), (0.50, 0.26)], [(1.95, 0.90), (2.12, 0.60), (2.40, 0.36)]]
            model.add("straps", "LEATHER", [sweep(0.021, [shield_point(theme, side * a, r, 0.006) for a, r in line], 4) for side in (1, -1) for line in straps])
        if d["near"]:
            trim += [rivet(shield_point(theme, side * a, r, 0.024), (1, 0, 0), 0.013, 6) for side in (1, -1) for a, r in ((1.10, 0.82), (0.95, 0.52), (1.98, 0.82), (2.14, 0.58))]
    elif theme == "rubin":
        horns(model, "horns", SHIELD_HORNS, d, FACE_X + 0.006, sides=(1, -1))
        trim += [scroll(theme, side, points, d) for side in (1, -1) for points in SHIELD_SCROLLS] if d["mid"] else []
        trim.append(lathe([(0, 0), (0.090, 0), (0.094, 0.016), (0.066, 0.028), (0, 0.028)], 6, frame(centre, (1, 0, 0))))
        model.add("ruby", "GLOW", lathe([(0, 0.022), (0.062, 0.026), (0.040, 0.054), (0, 0.066)], 6, frame(centre, (1, 0, 0))))
    else:
        sword = lambda s, y0, w0, y1, w1, lift: shell(lambda u, v: ((FACE_X + BULGE[theme] + lift + 0.012 * (1.0 - abs(2 * u - 1)), y0 + (y1 - y0) * v, s + (2 * u - 1) * (w0 + (w1 - w0) * v)), (1.0, 0.0, 0.0)), 2, 3, 0.010)
        trim.append(sword(0.0, 0.05, 0.024, -0.62, 0.002, 0.000))
        trim.append(sword(0.0, 0.05, 0.016, 0.13, 0.030, 0.000))
        for s in (1, -1):
            def arm(u, v, s=s):
                z = s * 0.165 * v
                return (FACE_X + BULGE[theme] * (1.0 - abs(z) / 0.34) + 0.004 + 0.010 * (1.0 - abs(2 * u - 1)), 0.02 + 0.010 * v + (2 * u - 1) * (0.022 + 0.018 * v * v), z), (1.0, 0.0, 0.0)
            trim.append(shell(arm, 2, 4, 0.010))
        model.add("inner_rim", "METAL", sweep(0.013, shield_ring(theme, 0.90, count, 0.004), 5 if d["mid"] else 4, closed=True))
        if d["near"]:
            trim += [rivet(shield_point(theme, a, 0.82, 0.004), (1, 0, 0), 0.010, 5) for a in (0.75, 1.25, 1.75, 2.15, -0.75, -1.25, -1.75, -2.15)]
    model.add("trim", "TRIM", trim)
    if d["mid"]:
        model.add("arm_straps", "LEATHER", [box((0.108, y, 0.0), (0.006, 0.022, 0.09), 0.0, 1) for y in (-0.16, 0.08)])


# ---- staffs

LANTERN_Z = 1.04


def staff(model, theme, d):
    model.add("shaft", "LEATHER" if theme == "kupfer" else "METAL", tube(0.017, -0.47, 0.90, 6 if theme == "nacht" else d["fine"], 0.0, along()))
    model.add("grip", "CLOTH2", grip_wrap(-0.10, 0.09, 0.022, d["fine"], d["near"]))
    trim = [collar(0.024, z, 0.024, d["fine"]) for z in ((-0.42, -0.13, 0.12, 0.46, 0.74) if d["mid"] else (-0.42, 0.46))]
    trim.append(lathe([(0, -0.52), (0.006, -0.52), (0.022, -0.47), (0.022, -0.45), (0, -0.45)], d["fine"], along()))
    if theme == "kupfer":
        trim += [lathe([(0, 0.88), (0.034, 0.88), (0.078, 0.92), (0.078, 0.945), (0, 0.945)], d["round"], along()),
                 lathe([(0, 1.165), (0.080, 1.165), (0.084, 1.185), (0.050, 1.23), (0.020, 1.255), (0.012, 1.30), (0, 1.30)], d["round"], along())]
        model.add("glass", "GLOW", lathe([(0, 0.94), (0.054, 0.945), (0.060, 1.05), (0.054, 1.165), (0, 1.17)], d["round"], along()))
        bars = [sweep(0.0065, [(0.070 * math.cos(a), GRIP_Y + 0.070 * math.sin(a), 0.93), (0.078 * math.cos(a), GRIP_Y + 0.078 * math.sin(a), 1.05), (0.070 * math.cos(a), GRIP_Y + 0.070 * math.sin(a), 1.18)], 5)
                for a in (2 * math.pi * k / 6 for k in range(6 if d["mid"] else 3))]
        model.add("cage", "METAL", bars + [sweep(0.007, circle((0, GRIP_Y, 1.05), 0.079, d["round"]), 5, closed=True)])
        if d["mid"]:
            model.add("hose", "LEATHER", sweep(0.010, [(0.020, GRIP_Y, 0.60), (0.080, GRIP_Y, 0.68), (0.095, GRIP_Y, 0.80), (0.066, GRIP_Y, 0.92)], 6))
            trim += valve_wheel((0, GRIP_Y - 0.030, 0.66), (0, -1, 0), 0.034, 4, 10)
    elif theme == "koenig":
        halo = circle((0, GRIP_Y, LANTERN_Z), 0.165, d["round"] * 2, (0, 1, 0), (0, 0, 1))
        trim.append(sweep(0.012, halo, 6 if d["mid"] else 4, closed=True))
        points = 8 if d["mid"] else 4
        for k in range(points):
            a = 2 * math.pi * k / points
            trim.append(feather((LANTERN_Z + 0.165 * math.sin(a), GRIP_Y + 0.165 * math.cos(a)), math.pi / 2 - a, 0.075 if k % 2 else 0.115, 0.018, 0.0, 0.006))
        model.add("gem", "GLOW", lathe([(0, 0.925), (0.030, 0.95), (0.066, 1.02), (0.066, 1.06), (0.030, 1.13), (0, 1.155)], 8, along()))
        model.add("claws", "METAL", [sweep(0.0085, [(0, GRIP_Y, 0.87), (0.075 * math.cos(a), GRIP_Y + 0.075 * math.sin(a), 0.96), (0.080 * math.cos(a), GRIP_Y + 0.080 * math.sin(a), 1.05)], 5) for a in (math.pi / 4 + math.pi / 2 * k for k in range(4))])
        trim.append(lathe([(0, 0.84), (0.026, 0.84), (0.046, 0.89), (0.024, 0.91), (0, 0.91)], d["round"], along()))
    elif theme == "herz":
        vial = [(0, 0.955), (0.026, 0.960), (0.040, 0.985), (0.040, 1.105), (0.026, 1.130), (0, 1.135)]
        model.add("vial", "GLOW", lathe(vial, d["round"], along()))
        trim += [lathe([(0, z), (0.050, z), (0.050, z + 0.020), (0, z + 0.020)], d["round"], along()) for z in (0.940, 1.125)]
        turns = 24 if d["near"] else 12 if d["mid"] else 6
        for s in (1, -1):
            coil = [(s * (0.024 + 0.036 * k / turns) * math.cos(3.2 * math.pi * k / turns), GRIP_Y + s * (0.024 + 0.036 * k / turns) * math.sin(3.2 * math.pi * k / turns), 0.62 + 0.56 * k / turns) for k in range(turns + 1)]
            model.add(f"serpent{s}", "METAL", sweep(0.0085, coil + [(s * 0.034, GRIP_Y + 0.010, 1.225), (s * 0.010, GRIP_Y - 0.004, 1.245)], 6 if d["mid"] else 4))
        trim.append(lathe([(0, 1.14), (0.018, 1.145), (0.010, 1.20), (0.015, 1.24), (0.0, 1.335)], 6, along()))
        if d["mid"]:
            trim += [feather((1.150, GRIP_Y + s * 0.040), s * (0.55 + 0.42 * k), 0.150 - 0.030 * k, 0.020, 0.0, 0.006) for s in (1, -1) for k in range(3)]
    elif theme == "rubin":
        horns(model, "moon", [((0.90, GRIP_Y + 0.016), (1.35, -0.55), 0.40, 0.028), ((0.90, GRIP_Y - 0.016), (-1.35, 0.55), 0.40, 0.028)], d)
        model.add("ruby", "GLOW", lathe([(0, 0.955), (0.030, 0.985), (0.056, 1.05), (0.030, 1.125), (0, 1.160)], 6, along()))
        trim.append(lathe([(0, 0.84), (0.024, 0.84), (0.044, 0.885), (0.026, 0.930), (0.036, 0.965), (0, 0.965)], d["round"], along()))
        if d["mid"]:
            horns(model, "leaves", [((0.80, GRIP_Y + 0.014), (1.20, 0.10), 0.15, 0.015), ((0.80, GRIP_Y - 0.014), (-1.20, -0.10), 0.15, 0.015)], d)
            trim += [sweep(0.0045, [(s * 0.030, GRIP_Y, 0.955), (s * 0.062, GRIP_Y, 1.05), (s * 0.012, GRIP_Y, 1.165)], 5) for s in (1, -1)]
    else:
        hook = [(0, GRIP_Y, 0.88), (0, GRIP_Y + 0.030, 1.02), (0, GRIP_Y + 0.020, 1.20), (0, GRIP_Y - 0.060, 1.32), (0, GRIP_Y - 0.155, 1.30), (0, GRIP_Y - 0.190, 1.215)]
        model.add("hook", "METAL", sweep(0.014, hook, 6 if d["mid"] else 4))
        lamp = translate(0, GRIP_Y - 0.190, 0.0)
        model.add("glass", "GLOW", lathe([(0, 0.945), (0.034, 0.97), (0.050, 1.05), (0.040, 1.11), (0, 1.115)], 6, lamp))
        trim += [lathe([(0, 1.105), (0.064, 1.105), (0.058, 1.125), (0.018, 1.18), (0.008, 1.225), (0, 1.225)], 6, lamp), lathe([(0, 0.86), (0.010, 0.90), (0.052, 0.955), (0.052, 0.970), (0, 0.970)], 6, lamp)]
        if d["mid"]:
            trim += [sweep(0.005, [(0.050 * math.cos(a), GRIP_Y - 0.190 + 0.050 * math.sin(a), 0.965), (0.058 * math.cos(a), GRIP_Y - 0.190 + 0.058 * math.sin(a), 1.045), (0.056 * math.cos(a), GRIP_Y - 0.190 + 0.056 * math.sin(a), 1.11)], 4) for a in (2 * math.pi * k / 6 for k in range(6))]
            trim += [feather((1.10, GRIP_Y + 0.036), 1.05, 0.13, 0.022, 0.0, 0.006), feather((0.98, GRIP_Y + 0.026), 1.25, 0.09, 0.018, 0.0, 0.006), feather((1.30, GRIP_Y - 0.030), 0.35, 0.12, 0.020, 0.0, 0.006)]
    model.add("trim", "TRIM", trim)


# ---- blades

BLADES = {
    "kupfer": ([(0.07, -0.082), (0.16, -0.104), (0.30, -0.128), (0.46, -0.165), (0.60, -0.170), (0.70, -0.130), (0.78, -0.040)], [(0.70, -0.052), (0.58, -0.078), (0.42, -0.070), (0.24, -0.042), (0.07, -0.034)]),
    "koenig": ([(0.07, -0.088), (0.14, -0.120), (0.24, -0.112), (0.40, -0.130), (0.56, -0.126), (0.70, -0.084), (0.84, 0.010)], [(0.70, -0.010), (0.52, -0.036), (0.34, -0.030), (0.18, -0.020), (0.07, -0.034)]),
    "nacht": ([(0.07, -0.086), (0.15, -0.130), (0.20, -0.106), (0.36, -0.124), (0.42, -0.104), (0.60, -0.112), (0.88, -0.060)], [(0.62, -0.024), (0.50, -0.034), (0.44, -0.006), (0.36, -0.032), (0.20, -0.028), (0.07, -0.034)]),
    "rubin": ([(0.07, -0.086), (0.16, -0.128), (0.30, -0.160), (0.46, -0.166), (0.62, -0.130), (0.76, -0.050), (0.86, 0.060)], [(0.76, 0.012), (0.64, -0.036), (0.50, -0.064), (0.34, -0.062), (0.18, -0.040), (0.07, -0.034)]),
    "herz": ([(0.07, -0.084), (0.16, -0.106), (0.30, -0.140), (0.46, -0.160), (0.62, -0.150), (0.76, -0.096), (0.90, 0.020)], [(0.72, -0.040), (0.60, -0.082), (0.50, -0.090), (0.40, -0.082), (0.24, -0.050), (0.07, -0.034)]),
}


def smooth_line(points, steps):
    if steps <= 1:
        return list(points)
    line = []
    for k in range(len(points) - 1):
        p0, p1, p2, p3 = points[max(k - 1, 0)], points[k], points[k + 1], points[min(k + 2, len(points) - 1)]
        for s in range(steps):
            t = s / steps
            line.append(tuple(0.5 * (2 * b + (c - a) * t + (2 * a - 5 * b + 4 * c - e) * t * t + (3 * b - a - 3 * c + e) * t ** 3) for a, b, c, e in zip(p0, p1, p2, p3)))
    return line + [points[-1]]


FORGED_HALF = 0.0098


def fuller_line(edge, back):
    """A thin glowing inlay in the fuller of both flanks."""
    shares, back_shares = lengths(edge), lengths(back)
    line = []
    for k in range(9):
        t = 0.10 + 0.56 * k / 8
        (ez, ey), (sz, sy) = point_at(edge, shares, t), point_at(back, back_shares, t)
        line.append((ey + (sy - ey) * 0.59, ez + (sz - ez) * 0.59))
    return both_sides(lambda s: sweep(0.0030, [(s * FORGED_HALF * 0.45, y, z) for y, z in line], 4))


def cleaver(model, theme, d):
    edge, spine = BLADES[theme]
    steps = (4 if d["near"] else 2 if d["mid"] else 1) if theme != "nacht" else 1
    edge_line, spine_line = smooth_line(edge, steps), smooth_line(spine, steps)
    section = NEAR_SECTION if d["near"] else MIDDLE_SECTION if d["mid"] else FAR_SECTION
    back = [*reversed(spine_line)]
    model.add("blade", "METAL", forged(edge_line, back, FORGED_HALF, section))
    if theme in ("koenig", "rubin", "herz") and d["mid"]:
        model.add("fuller_light", "GLOW", fuller_line(edge_line, back))
    model.add("grip", "LEATHER", grip_wrap(-0.080, 0.050, 0.0165, d["fine"], d["near"]))
    ring_pommel = theme == "herz"
    trim = [sweep(0.0062, circle((0, GRIP_Y, -0.112), 0.024, 12 if d["mid"] else 6, (0, 1, 0), (0, 0, 1)), 6 if d["mid"] else 4, closed=True) if ring_pommel else pommel(-0.090, 0.020, d["fine"])]
    if theme == "kupfer":
        trim.append(box((0, GRIP_Y, 0.062), (0.014, 0.040, 0.011), d["bevel"], 1))
        if d["mid"]:
            gear(model, "gear", (0.012, -0.075, 0.125), (1, 0, 0), 0.030, 10 if d["near"] else 0, 0.006, d["fine"], 1.0)
            trim += [rivet((s * 0.0078, y, z), (s, 0, 0), 0.0065, 6) for s in (1, -1) for z, y in ((0.20, -0.070), (0.29, -0.080), (0.38, -0.098))]
    elif theme == "koenig":
        trim += [feather((0.055, GRIP_Y - 0.010), -1.05, 0.105, 0.020, 0.0, 0.008), feather((0.055, GRIP_Y - 0.004), -1.60, 0.080, 0.017, 0.0, 0.008), feather((0.055, GRIP_Y + 0.010), 1.10, 0.090, 0.018, 0.0, 0.008)]
        trim.append(box((0, GRIP_Y, 0.058), (0.015, 0.032, 0.013), d["bevel"], 1))
        if d["mid"]:
            model.add("stones", "GLOW", both_sides(lambda s: gem((s * 0.014, GRIP_Y, 0.058), (s, 0, 0), 0.013, 0.009, 8)))
    elif theme == "herz":
        trim += [feather((0.060, GRIP_Y - 0.008), -1.90, 0.090, 0.012, 0.0, 0.008), feather((0.056, GRIP_Y + 0.010), 0.85, 0.105, 0.013, 0.0, 0.008)]
        trim.append(box((0, GRIP_Y, 0.058), (0.012, 0.028, 0.012), d["bevel"], 1))
    elif theme == "rubin":
        horns(model, "guard", [((0.050, GRIP_Y - 0.008), (-1.75, -0.35), 0.125, 0.014), ((0.050, GRIP_Y + 0.008), (1.75, 0.35), 0.100, 0.013)], d)
        trim.append(box((0, GRIP_Y, 0.058), (0.014, 0.030, 0.013), d["bevel"], 1))
        if d["mid"]:
            model.add("stones", "GLOW", both_sides(lambda s: gem((s * 0.013, GRIP_Y, 0.058), (s, 0, 0), 0.012, 0.009, 6)))
    else:
        trim += [feather((0.060, GRIP_Y - 0.010), -1.25, 0.110, 0.015, 0.0, 0.008), feather((0.060, GRIP_Y + 0.010), 1.25, 0.080, 0.014, 0.0, 0.008)]
        trim.append(box((0, GRIP_Y, 0.058), (0.012, 0.028, 0.011), 0.0, 1))
    model.add("trim", "TRIM", trim)


KINDS = {"rifle": rifle, "steam_hammer": hammer, "tower_shield": shield, "lantern_staff": staff, "cleaver": cleaver}


def main():
    wanted = [p for p in os.environ.get("MM_PIECES", "").split(",") if p] or [f"{t}_{k}" for t in STOCKS for k in KINDS]
    for name in wanted:
        theme, kind = name.split("_", 1)
        new_scene(len(LODS))
        for lod, d in enumerate(LODS):
            KINDS[kind](Model(lod), theme, d)
        stem = os.path.join(OUT_DIR, name)
        save_and_export(stem + ".blend", stem + ".mmm")


if __name__ == "__main__":
    main()
