"""Weapons of the legendary collections (docs/concept/legendaer_*.png), five per collection, in the frames of the
standard weapons (grip axis at y = -0.06 along +Z, edge towards -Y, shields facing +X).
Writes assets/models/weapons/<collection>_<rifle|steam_hammer|tower_shield|lantern_staff|cleaver>.mmm; no .blend is kept.
MM_PIECES=admiral_cleaver,... limits it, MM_SHARE=1/3 builds every third piece."""
import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.join(HERE, "..")]

import bpy  # noqa: F401 (makes mathutils importable)
import mathutils

from mm_export import export
from mm_blade import FAR_SECTION, MIDDLE_SECTION, NEAR_SECTION, forged
from mm_kit import Model, blade, box, closed_volume_report, frame, lathe, new_scene, ring, shell, slab, sweep, tube
from mm_steam import GRIP_Y, collar, gauge, gear, grip_wrap, pommel, rivet, valve_wheel
from relic_badges import badge, facing, horn, leaf_plate
from set_weapons import FACE_X, FORGED_HALF, HEAD_Z, LANTERN_Z, LODS, OUT_DIR, SHIELD_Y, along, both_sides, circle, feather, fuller_line, gem, smooth_line

BORE = 0.018


# ---- rifles: stock outline, glass body, muzzle and the collection's own furniture

PLAIN_STOCK = [(0.012, -0.024), (-0.10, -0.022), (-0.34, 0.004), (-0.36, -0.140), (-0.30, -0.140), (-0.16, -0.090), (-0.075, -0.122), (-0.030, -0.116), (-0.018, -0.070), (0.012, -0.05)]
SWEPT_STOCK = [(0.012, -0.022), (-0.10, -0.018), (-0.24, -0.002), (-0.37, 0.030), (-0.345, -0.060), (-0.375, -0.150), (-0.26, -0.120), (-0.14, -0.082), (-0.080, -0.118), (-0.030, -0.112), (-0.018, -0.070), (0.012, -0.05)]
CURLED_STOCK = [(0.012, -0.022), (-0.10, -0.020), (-0.22, -0.012), (-0.34, 0.020), (-0.385, -0.030), (-0.375, -0.110), (-0.330, -0.150), (-0.315, -0.105), (-0.24, -0.090), (-0.15, -0.080), (-0.085, -0.124), (-0.034, -0.112), (-0.018, -0.070), (0.012, -0.05)]
SKELETON_STOCK = [(0.012, -0.022), (-0.10, -0.024), (-0.36, -0.006), (-0.38, -0.150), (-0.345, -0.150), (-0.325, -0.045), (-0.16, -0.062), (-0.085, -0.126), (-0.034, -0.112), (-0.018, -0.070), (0.012, -0.05)]
STOCKS = {"finsternis": SWEPT_STOCK, "erzbischof": SWEPT_STOCK, "schmiedefuerst": PLAIN_STOCK, "admiral": CURLED_STOCK, "schrottbaron": SKELETON_STOCK, "uhrwerkmonarch": SWEPT_STOCK, "hueter": CURLED_STOCK, "reaktorkoloss": SKELETON_STOCK}
GLASS = {"finsternis": [(0, 0.20), (0.034, 0.20), (0.046, 0.26), (0.026, 0.38), (0.040, 0.50), (0.026, 0.60), (0, 0.60)], "erzbischof": [(0, 0.20), (0.030, 0.20), (0.042, 0.30), (0.030, 0.40), (0.042, 0.50), (0.030, 0.58), (0, 0.58)], "schmiedefuerst": [(0, 0.20), (0.046, 0.20), (0.050, 0.24), (0.050, 0.44), (0.046, 0.48), (0, 0.48)],
         "admiral": [(0, 0.20), (0.030, 0.20), (0.036, 0.26), (0.036, 0.56), (0.030, 0.60), (0, 0.60)], "schrottbaron": [(0, 0.22), (0.052, 0.22), (0.058, 0.27), (0.058, 0.38), (0.040, 0.44), (0, 0.44)],
         "uhrwerkmonarch": [(0, 0.20), (0.044, 0.20), (0.046, 0.24), (0.020, 0.36), (0.046, 0.50), (0.044, 0.54), (0, 0.54)], "hueter": [(0, 0.20), (0.028, 0.20), (0.050, 0.30), (0.054, 0.38), (0.040, 0.50), (0.026, 0.56), (0, 0.56)],
         "reaktorkoloss": [(0, 0.20), (0.050, 0.20), (0.054, 0.23), (0.054, 0.55), (0.050, 0.58), (0, 0.58)]}
CAGE = {"finsternis": 5, "erzbischof": 4, "schmiedefuerst": 6, "admiral": 3, "schrottbaron": 3, "uhrwerkmonarch": 4, "hueter": 0, "reaktorkoloss": 0}


def rifle(model, theme, d):
    fine, full = d["fine"], d["round"]
    wood = "LEATHER" if theme != "uhrwerkmonarch" else "METAL"
    model.add("stock", wood, slab(STOCKS[theme], 0.020, d["bevel"], 1))
    model.add("receiver", "METAL", [box((0, -0.010, 0.09), (0.030, 0.038, 0.095), d["bevel"], 1), box((0, -0.040, 0.42), (0.018, 0.016, 0.13), d["bevel"], 1)])
    glass = GLASS[theme]
    model.add("glass", "GLOW", lathe(glass, full, along(0, BORE)))
    model.add("barrel", "METAL", lathe([(0, glass[-1][1] - 0.02), (0.022, glass[-1][1] - 0.02), (0.022, 0.98), (0.017, 1.0), (0.017, 1.10), (0, 1.10)], fine, along(0, BORE)))
    widest = max(r for r, _ in glass)
    trim = [collar(widest + 0.004, z, 0.024, full, 0.0, BORE) for z in (0.20, glass[-1][1])]
    if d["mid"]:
        trim += [collar(0.0275, z, 0.018, fine, 0.0, BORE) for z in (0.70, 0.85, 0.98)]
        for k in range(CAGE[theme]):
            a = math.pi / 4 + 2 * math.pi * k / CAGE[theme]
            reach = widest + 0.004
            trim.append(sweep(0.0045, [(reach * math.cos(a), BORE + reach * math.sin(a), z) for z in (0.20, (0.20 + glass[-1][1]) / 2, glass[-1][1])], 5))
        trim.append(sweep(0.004, [(0, -0.044 - 0.036 * math.sin(math.pi * k / 8), 0.005 + 0.085 * k / 8) for k in range(9)], 5))
        size = 0.026 if theme != "uhrwerkmonarch" else 0.032
        trim += [p for s in (1, -1) for p in badge(theme, facing((s * 0.030, -0.008, 0.095), (s, 0, 0)), size, 0 if d["near"] else 1)]
    RIFLE_PARTS[theme](model, trim, d)
    model.add("trim", "TRIM", trim)


def bell_muzzle(d, radius, z=1.06):
    return lathe([(0.018, z), (radius * 0.86, z + 0.02), (radius, z + 0.10), (radius, z + 0.125), (radius * 0.56, z + 0.125), (0.020, z + 0.04)], d["fine"], along(0, BORE))


def soulpiercer(model, trim, d):
    trim.append(lathe([(0.018, 1.02), (0.030, 1.05), (0.022, 1.09), (0.040, 1.17), (0.034, 1.185), (0.016, 1.12)], d["fine"], along(0, BORE)))
    if d["mid"]:
        trim += [feather((0.60 + 0.12 * k, 0.040), 1.25, 0.080 - 0.012 * k, 0.018, 0.0, 0.006) for k in range(4)]
        trim += [feather((0.02, 0.012), 2.65 - 0.26 * k, 0.15 - 0.025 * k, 0.017, side * 0.032) for side in (1, -1) for k in range(2)]


def embercoil(model, trim, d):
    trim.append(bell_muzzle(d, 0.050))
    if d["mid"]:
        coil = [(0.034 * math.cos(a), BORE + 0.034 * math.sin(a), 0.52 + 0.17 * a / (10 * math.pi)) for a in [k * 10 * math.pi / (60 if d["near"] else 30) for k in range((60 if d["near"] else 30) + 1)]]
        model.add("coil", "GLOW", sweep(0.0065, coil, 5))
        trim += valve_wheel((0.034, -0.012, 0.19), (1, 0, 0), 0.026, 4, 10)


def horizon(model, trim, d):
    trim.append(bell_muzzle(d, 0.036))
    if d["mid"]:
        model.add("spyglass", "TRIM", [tube(0.017, 0.06, 0.20, d["fine"], 0.0, along(0, 0.076)), tube(0.022, 0.20, 0.32, d["fine"], 0.0, along(0, 0.076)), box((0, 0.044, 0.12), (0.006, 0.020, 0.010)), box((0, 0.044, 0.27), (0.006, 0.020, 0.010))])
        model.add("lens", "GLOW", tube(0.018, 0.318, 0.324, d["fine"], 0.0, along(0, 0.076)))
        model.add("wrap", "CLOTH", grip_wrap(-0.30, -0.16, 0.030, d["fine"], False))


def junkstorm(model, trim, d):
    trim.append(bell_muzzle(d, 0.058, 1.02))
    if d["mid"]:
        gear(model, "gear", (0.040, -0.010, 0.13), (1, 0, 0), 0.046, 10 if d["near"] else 0, 0.010, d["fine"], 1.0)
        model.add("strips", "METAL", [collar(0.030, z, 0.050, 6, 0.004 * s, BORE) for z, s in ((0.60, 1), (0.76, -1), (0.92, 1))])
        model.add("rag", "CLOTH2", [leaf_plate((0.0, -0.05, 0.40 + 0.02 * k), (0.012 * (k - 1), -0.19 + 0.02 * k, 0.38 + 0.03 * k), 0.018, (1, 0, 0), 0.005, 0.3) for k in range(3)])
        gauge(model, "pressure", (-0.031, 0.022, 0.16), (-1, 0, 0), 0.024, 2.0, d["fine"], d["near"])


def secondhand(model, trim, d):
    trim.append(lathe([(0.018, 1.03), (0.032, 1.05), (0.032, 1.07), (0.020, 1.09), (0.028, 1.17), (0.016, 1.18)], d["fine"], along(0, BORE)))
    trim += [ring(0.066, 0.056, z - 0.006, z + 0.006, d["round"], along(0, BORE)) for z in (0.30, 0.44)]
    if d["mid"]:
        trim += [feather((0.62, 0.040), 0.35, 0.36, 0.012, 0.0, 0.006), feather((0.20, 0.070), 0.20, 0.42, 0.007, 0.0, 0.004)]
        gear(model, "gear", (0.0, 0.066, 0.37), (1, 0, 0), 0.040, 12 if d["near"] else 0, 0.006, d["fine"], 1.0)


def rootcoil(model, trim, d):
    trim.append(bell_muzzle(d, 0.036))
    if d["mid"]:
        steps = 40 if d["near"] else 20
        for phase in (0.0, math.pi):
            root = [((0.034 + 0.026 * math.exp(-((t - 0.38) / 0.22) ** 2)) * math.cos(phase + 9 * t), BORE + (0.034 + 0.026 * math.exp(-((t - 0.38) / 0.22) ** 2)) * math.sin(phase + 9 * t), t) for t in [0.16 + 0.80 * k / steps for k in range(steps + 1)]]
            model.add(f"root_{int(phase)}", "LEATHER", sweep(0.0085, root, 5))
        model.add("leaves", "CLOTH2", [leaf_plate((0.02, 0.05, z), (0.05 * s, 0.10, z + 0.05), 0.016, (s, 0.4, 0), 0.004, 0.4) for z, s in ((0.24, 1), (0.50, -1), (0.66, 1), (0.80, -1))])


def critical_coil(model, trim, d):
    trim.append(lathe([(0.018, 1.02), (0.044, 1.03), (0.044, 1.07), (0.026, 1.09), (0.044, 1.11), (0.044, 1.15), (0.018, 1.16)], d["fine"], along(0, BORE)))
    trim += [collar(0.059, z, 0.012, d["round"], 0.0, BORE) for z in ((0.27, 0.34, 0.41, 0.48) if d["mid"] else (0.38,))]
    if d["mid"]:
        model.add("hose", "GLOW", sweep(0.010, [(0.030, -0.02, 0.12), (0.075, -0.06, 0.20), (0.080, -0.075, 0.36), (0.060, -0.05, 0.50), (0.024, -0.02, 0.60)], 6))
        gauge(model, "pressure", (-0.031, 0.022, 0.16), (-1, 0, 0), 0.024, 2.0, d["fine"], d["near"])


def sunpiercer(model, trim, d):
    trim.append(lathe([(0.018, 1.02), (0.034, 1.04), (0.034, 1.07), (0.022, 1.09), (0.030, 1.14), (0.018, 1.15)], d["fine"], along(0, BORE)))
    if d["mid"]:
        for k in range(5):
            a = math.pi / 2 + 2 * math.pi * k / 5
            c, s = math.cos(a), math.sin(a)
            trim.append(leaf_plate((0.028 * c, BORE + 0.028 * s, 1.06), (0.058 * c, BORE + 0.058 * s, 1.24), 0.012, (c, s, 0), 0.007, 0.3))
        trim += [feather((0.62 + 0.10 * k, 0.038), 0.62, 0.105 - 0.015 * k, 0.016, 0.0, 0.006) for k in range(3)]
        model.add("ember_line", "GLOW", both_sides(lambda s: sweep(0.0034, [(s * 0.0305, 0.004, 0.02), (s * 0.0312, 0.016, 0.09), (s * 0.0305, 0.002, 0.17)], 4)))


RIFLE_PARTS = {"finsternis": sunpiercer, "erzbischof": soulpiercer, "schmiedefuerst": embercoil, "admiral": horizon, "schrottbaron": junkstorm, "uhrwerkmonarch": secondhand, "hueter": rootcoil, "reaktorkoloss": critical_coil}


# ---- hammers

HEAD = (0.0, GRIP_Y, HEAD_Z)


def hammer(model, theme, d):
    haft = "LEATHER" if theme == "hueter" else "METAL"
    model.add("haft", haft, tube(0.019, -0.24, 0.84, d["fine"], 0.0, along()))
    model.add("grip", "LEATHER", grip_wrap(-0.21, 0.04, 0.0235, d["fine"], d["near"], 0.03))
    trim = [collar(0.028, z, 0.026, d["fine"]) for z in (0.08, 0.40, 0.72)] + [pommel(-0.25, 0.030, d["fine"])]
    HAMMER_HEADS[theme](model, trim, d)
    model.add("trim", "TRIM", trim)


def side_badges(theme, trim, d, x, size, y=GRIP_Y, z=HEAD_Z):
    if d["mid"]:
        trim += [p for s in (1, -1) for p in badge(theme, facing((s * x, y, z), (s, 0, 0), (0, 0, 1)), size, 0 if d["near"] else 1)]


def absolution(model, trim, d):
    model.add("head", "METAL", [box(HEAD, (0.080, 0.150, 0.085))] + [lathe([(0, 0), (0.092, 0), (0.110, 0.03), (0.110, 0.06), (0.086, 0.075), (0, 0.075)], 8, frame((0, GRIP_Y + s * 0.145, HEAD_Z), (0, s, 0))) for s in (1, -1)])
    model.add("windows", "GLOW", [box((s * 0.079, GRIP_Y + y, HEAD_Z), (0.005, 0.030, 0.052)) for s in (1, -1) for y in (-0.085, 0.085)])
    trim += [box((0, GRIP_Y + y, HEAD_Z), (0.087, 0.012, 0.092)) for y in ((-0.130, -0.042, 0.042, 0.130) if d["mid"] else (-0.130, 0.130))]
    side_badges("erzbischof", trim, d, 0.084, 0.075)
    if d["mid"]:
        trim += [leaf_plate((0, GRIP_Y + y, HEAD_Z + 0.08), (0, GRIP_Y + y * 1.25, HEAD_Z + 0.08 + tall), 0.022, (1, 0, 0), 0.012, 0.3) for y, tall in ((-0.09, 0.075), (0.0, 0.120), (0.09, 0.075))]


def pistonbreaker(model, trim, d):
    model.add("head", "METAL", box(HEAD, (0.095, 0.120, 0.100), 0.010 if d["near"] else 0.0, 1))
    trim += [tube(0.088, 0.100, 0.150, d["round"], 0.0, frame(HEAD, (0, s, 0))) for s in (1, -1)]
    model.add("faces", "METAL", [tube(0.108, 0.165, 0.225, d["round"], 0.008 if d["near"] else 0.0, frame(HEAD, (0, s, 0))) for s in (1, -1)])
    model.add("fire", "GLOW", [box((s * 0.094, GRIP_Y, HEAD_Z), (0.005, 0.078, 0.062)) for s in (1, -1)])
    if d["mid"]:
        trim += [box((s * 0.098, GRIP_Y + y, HEAD_Z), (0.007, 0.007, 0.070)) for s in (1, -1) for y in (-0.052, 0.0, 0.052)] + [box((s * 0.098, GRIP_Y, HEAD_Z + z), (0.008, 0.090, 0.010)) for s in (1, -1) for z in (-0.072, 0.072)]
        trim += [sweep(0.015, [(s * 0.050, GRIP_Y, HEAD_Z + 0.09), (s * 0.060, GRIP_Y + 0.01, HEAD_Z + 0.17)], 7) for s in (1, -1)]
        model.add("ram", "TRIM", [tube(0.045, 0.215, 0.240, d["fine"], 0.0, frame(HEAD, (0, -1, 0)))], motion="piston", pivot=(0, GRIP_Y - 0.225, HEAD_Z), axis=(0, -1, 0), amount=0.045)
        model.vent("chimney", (0.060, GRIP_Y + 0.01, HEAD_Z + 0.18), (0.1, 0, 1), 0.10)


def anchorfall(model, trim, d):
    arms = [(0, GRIP_Y + s * r * math.sin(a), HEAD_Z + 0.120 - r * math.cos(a)) for s in (1,) for r in (0.210,) for a in [-1.60 + 3.2 * k / (12 if d["near"] else 8) for k in range((12 if d["near"] else 8) + 1)]]
    model.add("head", "METAL", [box((0, GRIP_Y, HEAD_Z + 0.02), (0.040, 0.050, 0.170), 0.008 if d["near"] else 0.0, 1), sweep(0.034, arms, 6 if d["mid"] else 5)])
    flukes = [leaf_plate((0, GRIP_Y + s * 0.205, HEAD_Z + 0.030), (0, GRIP_Y + s * 0.235, HEAD_Z + 0.255), 0.075, (0, s, 0.1), 0.055, 0.35) for s in (1, -1)]
    model.add("flukes", "METAL", flukes)
    trim += [box((0, GRIP_Y, HEAD_Z + 0.115), (0.034, 0.150, 0.018)), box((0, GRIP_Y, HEAD_Z - 0.080), (0.050, 0.062, 0.022))]
    trim.append(sweep(0.014, circle((0, GRIP_Y, HEAD_Z + 0.235), 0.044, d["fine"] + 2, (0, 1, 0), (0, 0, 1)), 6, closed=True))
    if d["mid"]:
        model.add("stones", "GLOW", both_sides(lambda s: gem((s * 0.040, GRIP_Y, HEAD_Z + 0.02), (s, 0, 0), 0.034, 0.020, 8)))
        model.add("rope", "CLOTH2", grip_wrap(0.56, 0.70, 0.026, d["fine"], d["near"], 0.022))


def gearcrusher(model, trim, d):
    teeth = 10 if d["mid"] else 6
    for s in (1, -1):
        place = frame((0, GRIP_Y + s * 0.100, HEAD_Z), (0, s, 0))
        cog = [tube(0.112, 0.0, 0.090, d["round"], 0.0, place)] + [box((0.122 * math.cos(2 * math.pi * k / teeth), 0.122 * math.sin(2 * math.pi * k / teeth), 0.045), (0.022, 0.022, 0.045), 0.0, 1, place) for k in range(teeth)]
        model.add(f"cog_{s}", "METAL", cog)
        trim.append(tube(0.060, 0.080, 0.104, d["fine"], 0.0, place))
    model.add("core", "LEATHER", box(HEAD, (0.072, 0.110, 0.072), 0.0, 1))
    if d["mid"]:
        gear(model, "gear", (0.082, GRIP_Y, HEAD_Z), (1, 0, 0), 0.066, 9 if d["near"] else 0, 0.014, d["fine"], 0.5)
        model.add("cinder", "GLOW", [box((s * 0.071, GRIP_Y, HEAD_Z), (0.004, 0.060, 0.040)) for s in (-1,)])
        trim += [leaf_plate((0.02 * k, GRIP_Y + 0.05 * k, HEAD_Z + 0.06), (0.03 * k, GRIP_Y + 0.07 * k, HEAD_Z + 0.17 - 0.02 * abs(k)), 0.022, (1, 0, 0), 0.010, 0.3) for k in (-1, 0, 1)]


def pendulum(model, trim, d):
    disc = frame((0, GRIP_Y, HEAD_Z + 0.02), (1, 0, 0))
    model.add("disc", "METAL", lathe([(0, -0.052), (0.120, -0.052), (0.150, -0.030), (0.150, 0.030), (0.120, 0.052), (0, 0.052)], d["round"] + 4, disc))
    trim.append(ring(0.170, 0.142, -0.022, 0.022, d["round"] + 4, disc))
    model.add("dial", "GLOW", [tube(0.090, s * 0.054 - 0.004, s * 0.054 + 0.004, d["round"], 0.0, disc) for s in (1, -1)])
    trim += [lathe([(0, 0), (0.062, 0), (0.078, 0.028), (0.050, 0.060), (0, 0.066)], 8, frame((0, GRIP_Y + s * 0.155, HEAD_Z + 0.02), (0, s, 0))) for s in (1, -1)]
    if d["mid"]:
        trim += [ring(0.104, 0.090, s * 0.056 - 0.006, s * 0.056 + 0.006, d["round"], disc) for s in (1, -1)]
        hand = [box((0.062, GRIP_Y + 0.034, HEAD_Z + 0.02), (0.004, 0.036, 0.006)), box((0.062, GRIP_Y, HEAD_Z + 0.046), (0.004, 0.006, 0.028))]
        model.add("hands", "METAL", hand, motion="needle", pivot=(0.062, GRIP_Y, HEAD_Z + 0.02), axis=(1, 0, 0), amount=3.0)
        trim += [feather((HEAD_Z + 0.17, GRIP_Y + y), a, 0.095, 0.018, 0.0, 0.010) for y, a in ((0.0, 0.0), (0.045, 0.5), (-0.045, -0.5))]


def wildroot(model, trim, d):
    segments = d["fine"]
    model.add("burl", "LEATHER", [lathe([(0, -0.200), (0.072, -0.190), (0.104, -0.110), (0.070, -0.020), (0.092, 0.060), (0.112, 0.130), (0.080, 0.200), (0, 0.215)], segments, frame(HEAD, (0, 1, 0)))])
    trim += [ring(0.112, 0.060, y - 0.014, y + 0.014, segments, frame(HEAD, (0, 1, 0))) for y in (-0.130, 0.140)]
    if d["mid"]:
        roots = []
        for k in range(5 if d["near"] else 3):
            a = 2 * math.pi * k / 5
            roots += horn([(0.022 * math.cos(a), GRIP_Y + 0.022 * math.sin(a), 0.52), (0.055 * math.cos(a + 0.5), GRIP_Y + 0.055 * math.sin(a + 0.5), 0.72), (0.085 * math.cos(a + 0.9), GRIP_Y + 0.11 * math.sin(a + 0.9), 0.88), (0.060 * math.cos(a + 1.3), GRIP_Y + 0.17 * math.sin(a + 1.3), 1.00)], 0.016, 5)
        model.add("roots", "LEATHER", roots)
        model.add("heart", "GLOW", both_sides(lambda s: lathe([(0, 0), (0.044, 0), (0.036, 0.022), (0, 0.032)], segments, frame((s * 0.078, GRIP_Y, HEAD_Z), (s, 0, 0)))))
        trim += [ring(0.058, 0.044, 0.0, 0.016, segments, frame((s * 0.076, GRIP_Y, HEAD_Z), (s, 0, 0))) for s in (1, -1)]
        model.add("leaves", "CLOTH2", [leaf_plate((0.04 * s, GRIP_Y + y, HEAD_Z + 0.08), (0.09 * s, GRIP_Y + y * 1.4, HEAD_Z + 0.15), 0.024, (0, 0.3, 1), 0.006, 0.4) for s in (1, -1) for y in (-0.10, 0.02, 0.13)])


def corebreaker(model, trim, d):
    core = frame(HEAD, (0, 1, 0))
    model.add("core", "GLOW", tube(0.080, -0.130, 0.130, d["round"], 0.0, core))
    model.add("caps", "METAL", [lathe([(0, 0.105), (0.112, 0.105), (0.120, 0.120), (0.120, 0.190), (0.104, 0.215), (0, 0.215)], d["round"], frame(HEAD, (0, s, 0))) for s in (1, -1)])
    trim += [ring(0.098, 0.070, y - 0.011, y + 0.011, d["round"], core) for y in ((-0.060, 0.0, 0.060) if d["mid"] else (0.0,))]
    if d["mid"]:
        trim += [box((0.090 * math.cos(a), GRIP_Y, HEAD_Z + 0.090 * math.sin(a)), (0.009, 0.115, 0.009)) for a in (math.pi / 4 + math.pi / 2 * k for k in range(4))]
        trim += [ring(0.126, 0.110, 0.140, 0.160, d["round"], frame(HEAD, (0, s, 0))) for s in (1, -1)]
        model.add("coolant", "GLOW", sweep(0.009, [(0.020, GRIP_Y, 0.46), (0.062, GRIP_Y, 0.54), (0.066, GRIP_Y, 0.70), (0.040, GRIP_Y, 0.82)], 6))
        side = [rivet((0.120 * math.cos(2 * math.pi * k / 8), GRIP_Y + s * 0.175, HEAD_Z + 0.120 * math.sin(2 * math.pi * k / 8)), (math.cos(2 * math.pi * k / 8), 0, math.sin(2 * math.pi * k / 8)), 0.010, 6) for s in (1, -1) for k in range(8)] if d["near"] else []
        trim += side


def sunfall(model, trim, d):
    """A black sun on a haft: two striking faces and a crown of rays round the burning edge."""
    disc = frame((0, GRIP_Y, HEAD_Z + 0.02), (1, 0, 0))
    n = d["round"] + 4
    model.add("sun", "METAL", lathe([(0, -0.050), (0.108, -0.050), (0.132, -0.026), (0.132, 0.026), (0.108, 0.050), (0, 0.050)], n, disc))
    model.add("corona", "GLOW", [ring(0.092, 0.076, s * 0.052 - 0.004, s * 0.052 + 0.004, n, disc) for s in (1, -1)])
    model.add("faces", "METAL", [lathe([(0, 0), (0.070, 0), (0.092, 0.030), (0.092, 0.075), (0.074, 0.092), (0, 0.092)], 8, frame((0, GRIP_Y + s * 0.118, HEAD_Z + 0.02), (0, s, 0))) for s in (1, -1)])
    trim += [ring(0.098, 0.060, 0.030, 0.048, 8, frame((0, GRIP_Y + s * 0.118, HEAD_Z + 0.02), (0, s, 0))) for s in (1, -1)]
    if d["mid"]:
        rays = [-1.05, -0.70, -0.35, 0.0, 0.35, 0.70, 1.05]
        trim += [feather((HEAD_Z + 0.02 + 0.124 * math.cos(a), GRIP_Y + 0.124 * math.sin(a)), a, 0.135 if k % 2 else 0.090, 0.017, 0.0, 0.010) for k, a in enumerate(rays) if abs(a) < 0.9]
        side_badges("finsternis", trim, d, 0.052, 0.040, z=HEAD_Z + 0.02)


HAMMER_HEADS = {"finsternis": sunfall, "erzbischof": absolution, "schmiedefuerst": pistonbreaker, "admiral": anchorfall, "schrottbaron": gearcrusher, "uhrwerkmonarch": pendulum, "hueter": wildroot, "reaktorkoloss": corebreaker}


# ---- shields: border (z, y) at angle a from the top, bulge and face

def power(value, exponent):
    return math.copysign(abs(value) ** exponent, value)


def outline(theme, a):
    c, s = math.cos(a), math.sin(a)
    if theme == "erzbischof":
        return 0.330 * power(s, 0.70) * (1.0 if c > 0 else 1.0 - abs(c) ** 2.0), 0.450 * c + 0.07 * max(c, 0.0) ** 10 if c > 0 else 0.700 * c
    if theme == "schmiedefuerst":
        return 0.330 * power(s, 0.35), 0.520 * power(c, 0.35)
    if theme == "admiral":
        return 0.340 * power(s, 0.55) * (1.0 - 0.45 * max(-c, 0.0) ** 1.6), 0.460 * power(c, 0.55) - 0.12 * max(-c, 0.0) ** 6
    if theme == "schrottbaron":
        jag = 1.0 + 0.055 * math.sin(5 * a + 0.7) + 0.035 * math.sin(11 * a)
        return 0.345 * power(s, 0.45) * jag, 0.500 * power(c, 0.45) * jag
    if theme == "uhrwerkmonarch":
        return 0.405 * s, 0.405 * c - 0.12 * max(-c, 0.0) ** 12 + 0.07 * max(c, 0.0) ** 16
    if theme == "hueter":
        return 0.330 * power(s, 0.85) * (1.0 + 0.05 * math.cos(6 * a)), (0.420 if c > 0 else 0.640) * c
    if theme == "finsternis":
        return 0.330 * power(s, 0.80) * (1.0 - 0.35 * max(-c, 0.0) ** 1.8), 0.430 * c + 0.10 * max(c, 0.0) ** 12 if c > 0 else 0.680 * c
    corner = 0.400 / max(abs(math.cos((a + math.pi / 6) % (math.pi / 3) - math.pi / 6)), 0.5)
    return 0.86 * corner * s, 1.12 * corner * c


BULGE = {"finsternis": 0.070, "erzbischof": 0.065, "schmiedefuerst": 0.050, "admiral": 0.080, "schrottbaron": 0.045, "uhrwerkmonarch": 0.075, "hueter": 0.085, "reaktorkoloss": 0.055}
BOARD = {"finsternis": "METAL", "erzbischof": "CLOTH", "schmiedefuerst": "METAL", "admiral": "CLOTH", "schrottbaron": "METAL", "uhrwerkmonarch": "METAL", "hueter": "LEATHER", "reaktorkoloss": "METAL"}


def face_point(theme, a, r, lift=0.0):
    z, y = outline(theme, a)
    return (FACE_X + BULGE[theme] * (1.0 - r * r) - 0.030 * r + lift, SHIELD_Y + y * r, z * r)


def at_face(theme, y, z, lift=0.0):
    """The point of the board at height y (from its middle) and side z."""
    a = math.atan2(z / 0.34, y / 0.50)
    oz, oy = outline(theme, a)
    r = min(1.0, math.hypot(y, z) / max(math.hypot(oy, oz), 1e-6))
    return (FACE_X + BULGE[theme] * (1.0 - r * r) - 0.030 * r + lift, SHIELD_Y + y, z)


def face_ring(theme, r, count, lift):
    return [face_point(theme, 2 * math.pi * k / count, r, lift) for k in range(count)]


def shield(model, theme, d):
    count = (40 if d["near"] else 20) if d["mid"] else 14
    model.add("board", BOARD[theme], shell(lambda u, v: (face_point(theme, 2 * math.pi * u, max(v, 0.002)), (1.0, 0.0, 0.0)), count, 5 if d["mid"] else 2, 0.014))
    trim = [sweep(0.020, face_ring(theme, 1.0, count, 0.0), 6 if d["mid"] else 4, closed=True)]
    SHIELD_FACES[theme](model, trim, d, count)
    if d["near"]:
        trim += [rivet(face_point(theme, 2 * math.pi * k / 16, 0.90, 0.004), (1, 0, 0), 0.011, 5) for k in range(16)]
    model.add("trim", "TRIM", trim)
    if d["mid"]:
        model.add("arm_straps", "LEATHER", [box((0.104, y, 0.0), (0.006, 0.022, 0.09)) for y in (-0.16, 0.08)])


def middle(theme, lift=0.0):
    return frame((FACE_X + BULGE[theme] + lift, SHIELD_Y, 0.0), (1, 0, 0))


def big_badge(theme, d, size, y=0.0, lift=0.004):
    return badge(theme, facing((FACE_X + BULGE[theme] + lift, SHIELD_Y + y, 0.0), (1, 0, 0)), size, 0 if d["near"] else 1)


def sanctum(model, trim, d, count):
    bar = 0.024
    trim += [box((FACE_X + 0.044, SHIELD_Y - 0.10, 0.0), (0.030, 0.480, bar)), box((FACE_X + 0.044, SHIELD_Y + 0.09, 0.0), (0.026, bar, 0.235))]
    trim.append(ring(0.115, 0.090, 0.0, 0.024, d["round"], frame((FACE_X + 0.060, SHIELD_Y + 0.09, 0), (1, 0, 0))))
    model.add("rose", "GLOW", tube(0.092, 0.0, 0.016, d["round"], 0.0, frame((FACE_X + 0.060, SHIELD_Y + 0.09, 0), (1, 0, 0))))
    if d["mid"]:
        trim += [box((0, 0.048, 0.018), (0.006, 0.044, 0.006), 0.0, 1, facing((FACE_X + 0.060, SHIELD_Y + 0.09, 0), (1, 0, 0)) @ turn(k * math.pi / 4)) for k in range(8)]
        model.add("inner_rim", "TRIM", sweep(0.009, face_ring(theme="erzbischof", r=0.84, count=count, lift=0.004), 5, closed=True))


def turn(angle):
    return mathutils.Matrix.Rotation(angle, 4, "Z")


def furnace_bulwark(model, trim, d, count):
    x = FACE_X + BULGE["schmiedefuerst"]
    model.add("fire", "GLOW", [box((x + 0.004, SHIELD_Y + 0.06, 0), (0.008, 0.150, 0.165)), box((x - 0.004, SHIELD_Y - 0.27, 0), (0.008, 0.060, 0.130))])
    trim += [box((x + 0.010, SHIELD_Y + 0.06 + s * 0.158, 0), (0.014, 0.016, 0.182)) for s in (1, -1)] + [box((x + 0.010, SHIELD_Y + 0.06, s * 0.172), (0.014, 0.170, 0.016)) for s in (1, -1)]
    if d["mid"]:
        trim += [box((x + 0.012, SHIELD_Y + 0.06, z), (0.010, 0.150, 0.009)) for z in (-0.105, -0.035, 0.035, 0.105)]
        trim += [box((x + 0.004, SHIELD_Y - 0.27, z), (0.010, 0.066, 0.008)) for z in (-0.130, -0.065, 0.0, 0.065, 0.130)] + [box((x + 0.004, SHIELD_Y - 0.27 + s * 0.066, 0), (0.012, 0.010, 0.140)) for s in (1, -1)]
        trim += [sweep(0.022, [at_face("schmiedefuerst", -0.46, s * 0.245, 0.020), at_face("schmiedefuerst", 0.0, s * 0.250, 0.024), at_face("schmiedefuerst", 0.44, s * 0.245, 0.020), (FACE_X + 0.06, SHIELD_Y + 0.60, s * 0.245)], 7) for s in (1, -1)]
        for s in (1, -1):
            model.vent(f"pipe_{s}", (FACE_X + 0.06, SHIELD_Y + 0.62, s * 0.245), (0, 1, 0), 0.09)


def tidewall(model, trim, d, count):
    trim += big_badge("admiral", d, 0.250, -0.02, -0.004)
    if d["mid"]:
        trim.append(sweep(0.010, face_ring("admiral", 0.82, count, 0.004), 5, closed=True))
        for y, lift in ((-0.30, 0.014), (-0.37, 0.018)):
            wave = [at_face("admiral", y + 0.022 * math.sin(26 * z), z, lift) for z in [-0.20 + 0.40 * k / 14 for k in range(15)]]
            model.add(f"wave_{int(-y * 100)}", "GLOW", sweep(0.009, wave, 5))
        trim += [feather((s * 0.05, SHIELD_Y + 0.40), math.pi / 2 - s * 0.55, 0.15, 0.024, FACE_X + 0.02, 0.012) for s in (1, -1)] + [feather((0.0, SHIELD_Y + 0.40), math.pi / 2, 0.18, 0.026, FACE_X + 0.02, 0.012)]


def salvaged_fortress(model, trim, d, count):
    if not d["mid"]:
        return
    spots = [(0.27, -0.13, 0.135, 0.120, 0.12), (0.24, 0.16, 0.120, 0.140, -0.09), (-0.05, 0.17, 0.125, 0.115, 0.07), (-0.10, -0.16, 0.140, 0.130, -0.10), (-0.34, 0.05, 0.180, 0.095, 0.05)]
    plates, bolts = [], []
    for k, (y, z, w, tall, lean) in enumerate(spots):
        x, py, pz = at_face("schrottbaron", y, z, 0.012 + 0.004 * (k % 2))
        place = facing((x, py, pz), (1, 0.10 * y, 0.5 * z)) @ turn(lean)
        plates.append(box((0, 0, 0), (w, tall, 0.006), 0.0, 1, place))
        bolts += [rivet((0, 0, 0), (0, 0, 1), 0.012, 6) for _ in range(4)]
        for bolt, (sx, sy) in zip(bolts[-4:], ((1, 1), (1, -1), (-1, 1), (-1, -1))):
            bolt.transform(place @ along_xy(sx * w * 0.82, sy * tall * 0.82, 0.006))
    model.add("plates", "LEATHER", plates[::2])
    model.add("plates_iron", "METAL", plates[1::2])
    if d["near"]:
        trim += bolts
    gear(model, "gear", (FACE_X + 0.074, SHIELD_Y + 0.06, 0.0), (1, 0, 0), 0.130, 12 if d["near"] else 0, 0.018, d["round"], 0.25)
    model.add("cinder", "GLOW", tube(0.040, 0.0, 0.028, d["fine"], 0.0, middle("schrottbaron", 0.012)))


def along_xy(x, y, z):
    return mathutils.Matrix.Translation((x, y, z))


def epoch(model, trim, d, count):
    disc = middle("uhrwerkmonarch", -0.012)
    model.add("dial", "CLOTH", tube(0.255, 0.0, 0.010, d["round"] + 4, 0.0, disc))
    trim += [ring(0.275, 0.250, -0.004, 0.022, d["round"] + 4, disc), ring(0.110, 0.092, 0.0, 0.020, d["round"], disc)]
    model.add("heart", "GLOW", tube(0.092, 0.006, 0.016, d["round"], 0.0, disc))
    if d["mid"]:
        up = facing((FACE_X + BULGE["uhrwerkmonarch"], SHIELD_Y, 0), (1, 0, 0))
        trim += [box((0, 0.215, 0.004), (0.010 if k % 3 else 0.016, 0.030, 0.006), 0.0, 1, up @ turn(math.pi / 6 * k)) for k in range(12)]
        pivot = (FACE_X + BULGE["uhrwerkmonarch"] + 0.012, SHIELD_Y, 0.0)
        hands = [leaf_plate((pivot[0], SHIELD_Y - 0.03, 0), (pivot[0], SHIELD_Y + 0.220, 0), 0.016, (1, 0, 0), 0.010, 0.75), leaf_plate((pivot[0], SHIELD_Y, 0), (pivot[0], SHIELD_Y - 0.080, 0.110), 0.016, (1, 0, 0), 0.010, 0.75)]
        model.add("hands", "TRIM", hands, motion="spin", pivot=pivot, axis=(1, 0, 0), amount=0.5)
        trim.append(sweep(0.008, face_ring("uhrwerkmonarch", 0.86, count, 0.004), 5, closed=True))


def copperbark(model, trim, d, count):
    if not d["mid"]:
        return
    ribs = []
    for z in (-0.20, -0.10, 0.0, 0.10, 0.20):
        long = 0.40 - 0.9 * abs(z)
        ribs.append(sweep(0.016, [at_face("hueter", long * (1 - 1.9 * t) - 0.05 * t, z * (1 - 0.35 * t * t) + 0.012 * math.sin(6 * t + 20 * z), 0.010) for t in [k / 8 for k in range(9)]], 5))
    model.add("ribs", "LEATHER", ribs)
    trim += [ring(0.120, 0.092, 0.0, 0.026, d["round"], middle("hueter", 0.004)), *[box((0, 0, 0.018), (0.110, 0.010, 0.008), 0.0, 1, middle("hueter", 0.004) @ turn(math.pi / 3 * k)) for k in range(3)]]
    model.add("lantern", "GLOW", lathe([(0, 0.0), (0.090, 0.0), (0.080, 0.018), (0.040, 0.034), (0, 0.038)], d["round"], middle("hueter")))
    model.add("leaves", "CLOTH2", [leaf_plate(face_point("hueter", a, 0.86, 0.012), face_point("hueter", a + 0.10, 1.16, 0.020), 0.034, (1, 0, 0), 0.007, 0.4) for a in [0.2 + k * 0.52 for k in range(12)]])


def reactor_shield(model, trim, d, count):
    model.add("core", "GLOW", lathe([(0, 0), (0.110, 0), (0.104, 0.016), (0.060, 0.034), (0, 0.040)], d["round"], middle("reaktorkoloss", -0.004)))
    trim += [ring(0.150, 0.108, -0.006, 0.030, d["round"], middle("reaktorkoloss", -0.004))]
    if d["mid"]:
        spokes = [k * math.pi / 3 + math.pi / 6 for k in range(6)]
        model.add("conduits", "GLOW", [sweep(0.011, [face_point("reaktorkoloss", a, r, 0.010) for r in (0.34, 0.58, 0.82)], 5) for a in spokes])
        trim += [sweep(0.017, [face_point("reaktorkoloss", a + math.pi / 6, r, 0.006) for r in (0.34, 0.60, 0.98)], 5) for a in spokes]
        trim.append(sweep(0.011, face_ring("reaktorkoloss", 0.84, count, 0.006), 5, closed=True))
        trim += [box((0, 0, 0.030), (0.110, 0.010, 0.008), 0.0, 1, middle("reaktorkoloss", -0.004) @ turn(math.pi / 3 * k)) for k in range(3)]


def last_light(model, trim, d, count):
    disc = middle("finsternis", -0.010)
    model.add("corona", "GLOW", tube(0.148, 0.0, 0.010, d["round"] + 4, 0.0, disc))
    model.add("sun", "METAL", lathe([(0, 0.004), (0.122, 0.004), (0.116, 0.024), (0.060, 0.040), (0, 0.044)], d["round"] + 4, disc))
    trim.append(ring(0.166, 0.147, -0.004, 0.020, d["round"] + 4, disc))
    rays = 8 if d["mid"] else 4
    for k in range(rays):
        a = 2 * math.pi * k / rays
        reach = 0.90 if k % (rays // 4) == 0 else 0.70
        z, y = outline("finsternis", a)
        start = 0.172 / math.hypot(z, y)
        trim.append(leaf_plate(face_point("finsternis", a, start, 0.012), face_point("finsternis", a, reach, 0.016), 0.024, (1, 0, 0), 0.012, 0.2))
    if d["mid"]:
        trim.append(sweep(0.009, face_ring("finsternis", 0.86, count, 0.004), 5, closed=True))
        model.add("embers", "GLOW", [sweep(0.0055, [face_point("finsternis", a, r, 0.007) for r in (0.46, 0.62, 0.80)], 4) for a in (math.pi / 8 + math.pi / 4 * k for k in range(8))])


SHIELD_FACES = {"finsternis": last_light, "erzbischof": sanctum, "schmiedefuerst": furnace_bulwark, "admiral": tidewall, "schrottbaron": salvaged_fortress, "uhrwerkmonarch": epoch, "hueter": copperbark, "reaktorkoloss": reactor_shield}


# ---- staffs

def staff(model, theme, d):
    model.add("shaft", "LEATHER" if theme in ("hueter", "admiral", "schrottbaron") else "METAL", tube(0.017, -0.47, 0.90, d["fine"], 0.0, along()))
    model.add("grip", "CLOTH2", grip_wrap(-0.10, 0.09, 0.022, d["fine"], d["near"]))
    trim = [collar(0.024, z, 0.024, d["fine"]) for z in ((-0.42, -0.13, 0.12, 0.46, 0.74) if d["mid"] else (-0.42, 0.46))]
    trim.append(lathe([(0, -0.52), (0.006, -0.52), (0.022, -0.47), (0.022, -0.45), (0, -0.45)], d["fine"], along()))
    STAFF_HEADS[theme](model, trim, d)
    model.add("trim", "TRIM", trim)


def lamp(model, trim, d, low, high, radius, glass=None):
    """A caged lamp on the shaft between two caps."""
    full = d["round"]
    trim += [lathe([(0, low - 0.06), (0.028, low - 0.06), (radius * 1.25, low - 0.02), (radius * 1.25, low), (0, low)], full, along()), lathe([(0, high), (radius * 1.30, high), (radius * 1.30, high + 0.016), (radius * 0.70, high + 0.055), (0.014, high + 0.085), (0, high + 0.12)], full, along())]
    model.add("glass", "GLOW", lathe(glass or [(0, low), (radius * 0.90, low), (radius, (low + high) / 2), (radius * 0.90, high), (0, high)], full, along()))
    if d["mid"]:
        trim += [sweep(0.006, [(radius * 1.16 * math.cos(a), GRIP_Y + radius * 1.16 * math.sin(a), z) for z in (low - 0.01, (low + high) / 2, high + 0.01)], 5) for a in (2 * math.pi * k / 6 for k in range(6))]


def redeemer(model, trim, d):
    lamp(model, trim, d, 0.95, 1.14, 0.054)
    halo = circle((0, GRIP_Y, 1.06), 0.160, d["round"] * 2, (0, 1, 0), (0, 0, 1))
    trim.append(sweep(0.010, halo, 6 if d["mid"] else 4, closed=True))
    if d["mid"]:
        trim += badge("erzbischof", facing((0, GRIP_Y, 1.335), (1, 0, 0), (0, 0, 1)), 0.090, 0 if d["near"] else 1)
        trim += [feather((1.06 + 0.165 * math.cos(a), GRIP_Y + 0.165 * math.sin(a)), a, 0.060, 0.014, 0.0, 0.007) for a in (0.7, 1.25, 1.8, 2.35, -0.7, -1.25, -1.8, -2.35)]


def cooling_rod(model, trim, d):
    low, high, r = 0.90, 1.22, 0.052
    lamp(model, trim, d, low, high, r)
    trim += [ring(r * 1.35, r * 0.95, z - 0.007, z + 0.007, d["round"], along()) for z in ((0.96, 1.02, 1.10, 1.16) if d["mid"] else (1.06,))]
    if d["mid"]:
        trim += valve_wheel((0, GRIP_Y, 1.35), (0, 0, 1), 0.058, 4, 12) + valve_wheel((0, GRIP_Y - 0.030, 0.66), (0, -1, 0), 0.034, 4, 10)
        model.add("hose", "LEATHER", sweep(0.011, [(0.020, GRIP_Y, 0.56), (0.085, GRIP_Y, 0.66), (0.100, GRIP_Y, 0.80), (0.066, GRIP_Y, 0.90)], 6))
        model.vent("steam", (0, GRIP_Y, 1.36), (0, 0, 1), 0.08)


def compass(model, trim, d):
    disc = frame((0, GRIP_Y, 1.10), (1, 0, 0))
    trim += [ring(0.150, 0.128, -0.014, 0.014, d["round"] + 4, disc), lathe([(0, 0.86), (0.026, 0.86), (0.046, 0.92), (0.030, 0.965), (0, 0.965)], d["round"], along())]
    model.add("card", "GLOW", tube(0.100, -0.006, 0.006, d["round"], 0.0, disc))
    trim += [feather((1.10 + 0.095 * math.cos(a), GRIP_Y + 0.095 * math.sin(a)), a, 0.130 if k % 2 == 0 else 0.080, 0.022, 0.0, 0.010) for k, a in enumerate([math.pi / 4 * j for j in range(8 if d["mid"] else 4)])]
    if d["mid"]:
        needle = [leaf_plate((x, GRIP_Y, 1.10), (x, GRIP_Y, 1.10 + s * 0.090), 0.014, (1, 0, 0), 0.006, 0.12) for x in (0.012, -0.012) for s in (1, -1)]
        model.add("needle", "METAL", needle, motion="spin", pivot=(0, GRIP_Y, 1.10), axis=(1, 0, 0), amount=1.0)
        model.add("pennant", "CLOTH", [leaf_plate((0, GRIP_Y, 0.80), (0.0, GRIP_Y - 0.17, 0.74 - 0.05 * k), 0.030, (1, 0, 0), 0.005, 0.2) for k in range(2)])


def life_engine(model, trim, d):
    lamp(model, trim, d, 0.95, 1.15, 0.058, [(0, 0.95), (0.050, 0.95), (0.058, 1.00), (0.050, 1.06), (0.030, 1.09), (0.030, 1.15), (0, 1.15)])
    if d["mid"]:
        gear(model, "gear_big", (0.066, GRIP_Y, 1.02), (1, 0, 0), 0.066, 12 if d["near"] else 0, 0.010, d["fine"], 1.0)
        gear(model, "gear_small", (0.066, GRIP_Y + 0.090, 1.09), (1, 0, 0), 0.040, 8 if d["near"] else 0, 0.010, d["fine"], -1.5)
        model.add("bent", "METAL", [leaf_plate((0, GRIP_Y - 0.06, 1.18), (0.01, GRIP_Y - 0.17, 1.30), 0.034, (1, 0, 0), 0.008, 0.4), leaf_plate((0, GRIP_Y + 0.06, 1.18), (-0.01, GRIP_Y + 0.13, 1.34), 0.028, (1, 0, 0), 0.008, 0.4)])
        model.add("rag", "CLOTH2", [leaf_plate((0, GRIP_Y, 0.80), (0.02 * k, GRIP_Y - 0.13, 0.70 - 0.04 * k), 0.024, (1, 0, 0), 0.005, 0.3) for k in range(3)])
        gauge(model, "pressure", (0, GRIP_Y - 0.021, 0.70), (0, -1, 0), 0.030, 2.0, d["fine"], d["near"])


def returning_hour(model, trim, d):
    glass = [(0, 0.95), (0.056, 0.95), (0.056, 0.985), (0.012, 1.055), (0.056, 1.125), (0.056, 1.16), (0, 1.16)]
    lamp(model, trim, d, 0.95, 1.16, 0.060, glass)
    halo = frame((0, GRIP_Y, 1.055), (1, 0, 0))
    trim.append(ring(0.186, 0.164, -0.008, 0.008, d["round"] + 6, halo))
    if d["mid"]:
        trim += [box((0, 0.176, 0.0), (0.006, 0.020, 0.012), 0.0, 1, facing((0, GRIP_Y, 1.055), (1, 0, 0)) @ turn(math.pi / 6 * k)) for k in range(12)]
        hands = [leaf_plate((0.070, GRIP_Y, 1.055), (0.070, GRIP_Y, 1.215), 0.011, (1, 0, 0), 0.006, 0.8), leaf_plate((0.070, GRIP_Y, 1.055), (0.070, GRIP_Y + 0.105, 1.055), 0.011, (1, 0, 0), 0.006, 0.8)]
        model.add("hands", "TRIM", hands, motion="spin", pivot=(0.070, GRIP_Y, 1.055), axis=(1, 0, 0), amount=1.0)
        trim += [feather((1.27, GRIP_Y + y), a, 0.090, 0.015, 0.0, 0.008) for y, a in ((0.0, 0.0), (0.040, 0.45), (-0.040, -0.45))]


def evergrowth(model, trim, d):
    lamp(model, trim, d, 0.97, 1.12, 0.050)
    steps = 26 if d["near"] else 14
    vines = []
    for phase in ((0.0, 2.1, 4.2) if d["mid"] else (0.0,)):
        vines.append(sweep(0.0110, [((0.022 + 0.085 * max(0.0, math.sin(math.pi * (t - 0.42) / 0.62)) if t > 0.42 else 0.022) * math.cos(phase + 7 * t), GRIP_Y + (0.022 + 0.085 * max(0.0, math.sin(math.pi * (t - 0.42) / 0.62)) if t > 0.42 else 0.022) * math.sin(phase + 7 * t), 0.30 + t) for t in [0.98 * k / steps for k in range(steps + 1)]], 5))
    model.add("vines", "LEATHER", vines)
    if d["mid"]:
        model.add("branches", "LEATHER", horn([(0, GRIP_Y, 1.22), (0, GRIP_Y + 0.050, 1.31), (0, GRIP_Y + 0.030, 1.40), (0, GRIP_Y - 0.050, 1.43)], 0.014, 6) + horn([(0, GRIP_Y + 0.045, 1.30), (0, GRIP_Y + 0.115, 1.36), (0, GRIP_Y + 0.120, 1.42)], 0.009, 5))
        leaves = [leaf_plate((0.02 * s, GRIP_Y + y, z), (0.055 * s, GRIP_Y + y * 1.8 + 0.01, z + 0.065), 0.020, (s, 0, 0.3), 0.005, 0.4) for y, z, s in ((0.05, 1.28, 1), (0.03, 1.37, -1), (-0.04, 1.40, 1), (0.10, 1.34, -1), (-0.08, 1.14, 1), (0.09, 1.08, -1), (-0.03, 0.72, 1), (0.03, 0.56, -1))]
        model.add("leaves", "CLOTH2", leaves)


def condenser(model, trim, d):
    lamp(model, trim, d, 0.93, 1.21, 0.058)
    trim += [ring(0.080, 0.056, z - 0.009, z + 0.009, d["round"], along()) for z in ((1.00, 1.07, 1.14) if d["mid"] else (1.07,))]
    if d["mid"]:
        for s in (1, -1):
            model.add(f"bottle_{s}", "METAL", tube(0.022, 0.96, 1.18, d["fine"], 0.006 if d["near"] else 0.0, along(0, GRIP_Y + s * 0.112)))
            model.add(f"bottle_glow_{s}", "GLOW", tube(0.0235, 1.02, 1.12, d["fine"], 0.0, along(0, GRIP_Y + s * 0.112)))
            trim.append(sweep(0.008, [(0, GRIP_Y + s * 0.112, 1.18), (0, GRIP_Y + s * 0.105, 1.245), (0, GRIP_Y + s * 0.050, 1.265), (0, GRIP_Y, 1.27)], 5))
        trim.append(tube(0.030, 1.29, 1.33, d["fine"], 0.0, along()))
        model.add("spark", "GLOW", lathe([(0, 1.33), (0.022, 1.34), (0.012, 1.40), (0, 1.42)], 8, along()))
        gauge(model, "pressure", (0, GRIP_Y - 0.021, 0.70), (0, -1, 0), 0.030, 2.0, d["fine"], d["near"])


def black_dawn(model, trim, d):
    """A black sun floating in an open ring of rays."""
    disc = frame((0, GRIP_Y, 1.10), (1, 0, 0))
    n = d["round"] + 6
    trim += [ring(0.150, 0.134, -0.009, 0.009, n, disc), lathe([(0, 0.84), (0.026, 0.84), (0.040, 0.90), (0.024, 0.962), (0, 0.962)], d["round"], along())]
    model.add("corona", "GLOW", ring(0.094, 0.078, -0.007, 0.007, n, disc))
    model.add("sun", "METAL", lathe([(0, -0.024), (0.050, -0.018), (0.078, -0.004), (0.078, 0.004), (0.050, 0.018), (0, 0.024)], n, disc))
    rays = 10 if d["mid"] else 4
    for k in range(rays):
        a = -2.2 + 4.4 * k / (rays - 1)
        trim.append(feather((1.10 + 0.142 * math.cos(a), GRIP_Y + 0.142 * math.sin(a)), a, 0.130 if k % 2 else 0.080, 0.016, 0.0, 0.008))
    if d["mid"]:
        trim += [sweep(0.0055, [(0, GRIP_Y + 0.090 * math.sin(a), 1.10 + 0.090 * math.cos(a)), (0, GRIP_Y + 0.140 * math.sin(a), 1.10 + 0.140 * math.cos(a))], 5) for a in (0.9, -0.9, 2.3, -2.3)]
        model.add("shaft_embers", "GLOW", [collar(0.0195, z, 0.010, d["fine"]) for z in (0.56, 0.62, 0.68)])


STAFF_HEADS = {"finsternis": black_dawn, "erzbischof": redeemer, "schmiedefuerst": cooling_rod, "admiral": compass, "schrottbaron": life_engine, "uhrwerkmonarch": returning_hour, "hueter": evergrowth, "reaktorkoloss": condenser}


# ---- blades: edge from guard to tip, back from tip to guard

BLADES = {
    "finsternis": ([(0.07, -0.086), (0.18, -0.106), (0.34, -0.126), (0.50, -0.128), (0.66, -0.100), (0.80, -0.044), (0.92, 0.046)], [(0.74, 0.006), (0.56, -0.040), (0.38, -0.054), (0.20, -0.046), (0.07, -0.034)]),
    "erzbischof": ([(0.07, -0.086), (0.18, -0.094), (0.34, -0.104), (0.50, -0.112), (0.66, -0.096), (0.86, -0.030)], [(0.70, -0.024), (0.50, -0.034), (0.30, -0.032), (0.07, -0.034)]),
    "schmiedefuerst": ([(0.07, -0.090), (0.20, -0.118), (0.38, -0.140), (0.56, -0.156), (0.70, -0.146), (0.77, -0.060)], [(0.66, -0.040), (0.48, -0.048), (0.28, -0.038), (0.07, -0.034)]),
    "admiral": ([(0.07, -0.084), (0.20, -0.112), (0.38, -0.130), (0.56, -0.116), (0.72, -0.066), (0.86, 0.030)], [(0.72, -0.004), (0.54, -0.056), (0.36, -0.066), (0.20, -0.052), (0.07, -0.034)]),
    "schrottbaron": ([(0.07, -0.094), (0.13, -0.140), (0.18, -0.110), (0.25, -0.160), (0.30, -0.122), (0.38, -0.176), (0.43, -0.134), (0.52, -0.182), (0.57, -0.138), (0.68, -0.160), (0.74, -0.066)], [(0.60, -0.046), (0.46, -0.024), (0.30, -0.046), (0.18, -0.024), (0.07, -0.034)]),
    "uhrwerkmonarch": ([(0.07, -0.082), (0.16, -0.100), (0.32, -0.094), (0.48, -0.106), (0.66, -0.092), (0.92, -0.050)], [(0.68, -0.026), (0.50, -0.014), (0.32, -0.030), (0.16, -0.022), (0.07, -0.034)]),
    "hueter": ([(0.07, -0.090), (0.16, -0.134), (0.30, -0.152), (0.46, -0.146), (0.62, -0.104), (0.76, -0.030), (0.82, 0.040)], [(0.68, 0.000), (0.52, -0.050), (0.36, -0.070), (0.20, -0.054), (0.07, -0.034)]),
    "reaktorkoloss": ([(0.07, -0.096), (0.22, -0.128), (0.30, -0.112), (0.46, -0.134), (0.54, -0.118), (0.80, -0.070)], [(0.60, -0.026), (0.40, -0.020), (0.30, -0.036), (0.07, -0.034)]),
}
ANGULAR = ("schrottbaron", "reaktorkoloss", "uhrwerkmonarch")
GLOWING_EDGE = ("finsternis", "schmiedefuerst", "reaktorkoloss", "erzbischof", "uhrwerkmonarch")


def cleaver(model, theme, d):
    edge, spine = BLADES[theme]
    steps = 1 if theme in ANGULAR else 4 if d["near"] else 2 if d["mid"] else 1
    edge_line, spine_line = smooth_line(edge, steps), smooth_line(spine, steps)
    section = NEAR_SECTION if d["near"] else MIDDLE_SECTION if d["mid"] else FAR_SECTION
    back = [*reversed(spine_line)]
    model.add("blade", "METAL", forged(edge_line, back, FORGED_HALF, section))
    if theme in GLOWING_EDGE and d["mid"]:
        model.add("fuller_light", "GLOW", fuller_line(edge_line, back))
    model.add("grip", "LEATHER", grip_wrap(-0.080, 0.050, 0.0165, d["fine"], d["near"]))
    trim = [pommel(-0.090, 0.020, d["fine"]), box((0, GRIP_Y, 0.060), (0.014, 0.036, 0.011), d["bevel"], 1)]
    HILTS[theme](model, trim, d)
    model.add("trim", "TRIM", trim)


def flat_badges(theme, d, z, y, size):
    return [p for s in (1, -1) for p in badge(theme, facing((s * 0.0070, y, z), (s, 0, 0), (0, 0, 1)), size, 0 if d["near"] else 1)] if d["mid"] else []


def penance_hilt(model, trim, d):
    trim += [feather((0.060, GRIP_Y - 0.010), -1.35, 0.110, 0.015, 0.0, 0.009), feather((0.060, GRIP_Y + 0.010), 1.35, 0.110, 0.015, 0.0, 0.009)]
    trim += flat_badges("erzbischof", d, 0.22, -0.064, 0.036)


def crucible_hilt(model, trim, d):
    trim += flat_badges("schmiedefuerst", d, 0.125, -0.066, 0.024)
    if d["mid"]:
        model.add("vents", "GLOW", [box((0, -0.075 - 0.022 * k, 0.24 + 0.10 * k), (0.0092, 0.010, 0.034)) for k in range(3)])
        trim += [box((0, GRIP_Y, 0.062), (0.018, 0.050, 0.008))]


def cutlass_hilt(model, trim, d):
    knuckle = [(0, GRIP_Y - 0.020, 0.060), (0, GRIP_Y - 0.085, 0.040), (0, GRIP_Y - 0.092, -0.030), (0, GRIP_Y - 0.050, -0.085), (0, GRIP_Y - 0.010, -0.095)]
    trim.append(sweep(0.0085, knuckle, 6 if d["mid"] else 4))
    trim += [feather((0.060, GRIP_Y + 0.010), 1.9, 0.075, 0.016, 0.0, 0.009)] + flat_badges("admiral", d, 0.15, -0.070, 0.030)
    if d["mid"]:
        model.add("stones", "GLOW", both_sides(lambda s: gem((s * 0.014, GRIP_Y, 0.060), (s, 0, 0), 0.013, 0.009, 8)))


def cogfang_hilt(model, trim, d):
    if d["mid"]:
        gear(model, "gear", (0.012, -0.070, 0.120), (1, 0, 0), 0.040, 10 if d["near"] else 0, 0.008, d["fine"], 1.0)
        trim += [rivet((s * 0.0078, y, z), (s, 0, 0), 0.0075, 6) for s in (1, -1) for z, y in ((0.22, -0.072), (0.33, -0.086), (0.45, -0.080), (0.56, -0.090))]
        model.add("rag", "CLOTH2", [leaf_plate((0, GRIP_Y, -0.090), (0.02 * k, GRIP_Y - 0.07 - 0.03 * k, -0.15 + 0.02 * k), 0.013, (1, 0, 0), 0.004, 0.3) for k in range(2)])


def meridian_hilt(model, trim, d):
    trim += [ring(0.040, 0.030, -0.006, 0.006, d["fine"] + 4, frame((0, GRIP_Y, 0.095), (1, 0, 0)))] + flat_badges("uhrwerkmonarch", d, 0.095, GRIP_Y, 0.027)
    trim += [feather((0.060, GRIP_Y - 0.020), -1.1, 0.085, 0.013, 0.0, 0.008), feather((0.060, GRIP_Y + 0.020), 1.1, 0.085, 0.013, 0.0, 0.008)]


def briar_hilt(model, trim, d):
    if d["mid"]:
        thorns = [leaf_plate((0, y, z), (0, y + 0.050, z + 0.028), 0.011, (1, 0, 0), 0.008, 0.2) for z, y in ((0.16, -0.050), (0.30, -0.066), (0.44, -0.064), (0.57, -0.036))]
        model.add("thorns", "LEATHER", thorns)
        model.add("vine", "LEATHER", sweep(0.006, [(0.0125 * math.cos(5 * t * math.pi), -0.060 - 0.040 * math.sin(math.pi * t), 0.06 + 0.50 * t) for t in [k / 16 for k in range(17)]], 5))
        model.add("leaves", "CLOTH2", [leaf_plate((0, GRIP_Y + 0.02, 0.055), (s * 0.03, GRIP_Y + 0.07, 0.085), 0.013, (1, 0, 0.3), 0.004, 0.4) for s in (1, -1)])
        model.add("sap", "GLOW", both_sides(lambda s: gem((s * 0.013, GRIP_Y, 0.060), (s, 0, 0), 0.014, 0.009, 8)))


def fusion_hilt(model, trim, d):
    model.add("cell", "GLOW", box((0, -0.066, 0.17), (0.0115, 0.013, 0.070)))
    if d["mid"]:
        trim += [box((0, -0.066, z), (0.0135, 0.022, 0.007)) for z in (0.095, 0.145, 0.195, 0.245)]
        model.add("line", "GLOW", sweep(0.0045, [(0.0, GRIP_Y - 0.018, 0.062), (0.0, GRIP_Y - 0.052, 0.030), (0.0, GRIP_Y - 0.050, -0.050), (0.0, GRIP_Y - 0.012, -0.090)], 5))


def corona_hilt(model, trim, d):
    trim += [feather((0.060, GRIP_Y - 0.014), -1.25, 0.100, 0.015, 0.0, 0.009), feather((0.060, GRIP_Y + 0.014), 1.25, 0.075, 0.014, 0.0, 0.009)]
    trim += flat_badges("finsternis", d, 0.150, -0.066, 0.024)


HILTS = {"finsternis": corona_hilt, "erzbischof": penance_hilt, "schmiedefuerst": crucible_hilt, "admiral": cutlass_hilt, "schrottbaron": cogfang_hilt, "uhrwerkmonarch": meridian_hilt, "hueter": briar_hilt, "reaktorkoloss": fusion_hilt}

KINDS = {"rifle": rifle, "steam_hammer": hammer, "tower_shield": shield, "lantern_staff": staff, "cleaver": cleaver}


def main():
    wanted = [p for p in os.environ.get("MM_PIECES", "").split(",") if p] or [f"{t}_{k}" for k in KINDS for t in STOCKS]
    first, step = (int(x) for x in os.environ.get("MM_SHARE", "0/1").split("/"))
    failed = []
    for name in wanted[first::step]:
        theme, kind = name.split("_", 1)
        new_scene(len(LODS))
        for lod, d in enumerate(LODS):
            KINDS[kind](Model(lod), theme, d)
        inward = [(part, v) for part, v in closed_volume_report() if v < 0]
        if inward:
            failed.append(f"{name}: inward-facing meshes: {inward}")
            continue
        print(name + ".mmm", export(os.path.join(OUT_DIR, name + ".mmm")))
    if failed:
        raise SystemExit("\n".join(failed))


if __name__ == "__main__":
    main()
