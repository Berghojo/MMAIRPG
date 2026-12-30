"""What a world boss relic adds to the shoulders and the chest, in the local frame of the chest (origin 1.16 m above
the ground, +Y up, +Z forward, the back of the coat at z = -0.10). Three files per collection in assets/models/relics:
<collection>_ornament - the moving piece behind the shoulders (always with the pauldrons)
<collection>_finials  - emblems standing on both shoulders (upgrade level 3)
<collection>_medal    - a glowing brooch with a chain under the collar (upgrade level 5)
Moving parts turn all the time (motion spin: turns per second, needle: swing in radians, piston: stroke in metres).
MM_PIECES=hueter_ornament,... limits it. No .blend is kept."""
import math
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))

import bpy  # noqa: F401 (makes mathutils importable)

from mm_export import export
from mm_kit import Model, box, closed_volume_report, frame, lathe, new_scene, ring, sweep, tube
from relic_badges import badge, cog, facing, flat, horn, leaf_plate

OUT_DIR = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "..", "assets", "models", "relics")
ROUND = (32, 20, 10)
FINE = (12, 8, 5)
BACK = (0.0, 0.0, -1.0)


def halo(model, lod):
    """A gold sun disc behind the head with a ring of aether light."""
    at = frame((0, 0.500, -0.125), (0, 0, 1))
    n = ROUND[lod]
    model.add("light", "GLOW", ring(0.176, 0.166, -0.003, 0.003, n, at))
    turning = [ring(0.196, 0.180, -0.004, 0.004, n, at)]
    rays = 16 if lod < 2 else 8
    for k in range(rays):
        a = 2 * math.pi * k / rays
        long = 0.075 if k % 2 == 0 else 0.045
        c, s = math.cos(a), math.sin(a)
        turning.append(leaf_plate((0.186 * c, 0.500 + 0.186 * s, -0.125), ((0.196 + long) * c, 0.500 + (0.196 + long) * s, -0.125), 0.012, (0, 0, 1), 0.006, 0.12))
    model.add("rays", "TRIM", turning, motion="spin", pivot=(0, 0.500, -0.125), axis=(0, 0, 1), amount=0.05)
    if lod < 2:
        model.add("stem", "TRIM", [sweep(0.007, [(s * 0.045, 0.200, -0.100), (s * 0.085, 0.290, -0.128), (s * 0.120, 0.375, -0.125)], 5) for s in (-1, 1)])


def chimneys(model, lod):
    """Two furnace stacks behind the shoulders."""
    n = FINE[lod]
    for name, s in (("l", 1), ("r", -1)):
        base, up = (s * 0.120, 0.170, -0.118), (s * 0.16, 1.0, -0.14)
        at = frame(base, up)
        model.add(f"stack_{name}", "METAL", lathe([(0, -0.05), (0.034, -0.05), (0.038, 0.0), (0.026, 0.06), (0.026, 0.200), (0, 0.200)], n, at))
        model.add(f"ember_{name}", "GLOW", tube(0.021, 0.196, 0.206, n, 0.0, at))
        if lod < 2:
            model.add(f"bands_{name}", "TRIM", [ring(0.036, 0.024, z - 0.009, z + 0.009, n, at) for z in (0.075, 0.195)] + [ring(0.044, 0.030, -0.020, -0.004, n, at)])
            model.vent(f"smoke_{name}", (base[0] + s * 0.034, base[1] + 0.215, base[2] - 0.030), up, 0.085)
    if lod < 2:
        model.add("yoke", "TRIM", box((0, 0.150, -0.110), (0.125, 0.016, 0.014), 0.0, 1))
        model.add("bellows", "METAL", [tube(0.018, 0.0, 0.050, n, 0.0, frame((0, 0.165, -0.118), (0, 1, 0)))], motion="piston", pivot=(0, 0.165, -0.118), axis=(0, 1, 0), amount=0.022)


def helmsman(model, lod):
    """A ship's wheel between the shoulder blades that never quite holds its course."""
    centre = (0, 0.215, -0.175)
    at, n = frame(centre, BACK), ROUND[lod]
    spokes = 8 if lod < 2 else 4
    wheel = [ring(0.112, 0.094, -0.008, 0.008, n, at), ring(0.034, 0.012, -0.012, 0.012, FINE[lod], at)]
    for k in range(spokes):
        a = 2 * math.pi * k / spokes
        c, s = math.cos(a), math.sin(a)
        wheel.append(lathe([(0, 0.026), (0.0055, 0.026), (0.0055, 0.112), (0.0095, 0.125), (0.0075, 0.150), (0, 0.156)], 6, frame(centre, (c, s, 0))))
    model.add("wheel", "TRIM", wheel, motion="needle", pivot=centre, axis=(0, 0, 1), amount=1.2)
    model.add("hub", "GLOW", lathe([(0, -0.014), (0.022, -0.014), (0.020, 0.016), (0, 0.022)], FINE[lod], at))
    if lod < 2:
        model.add("mount", "METAL", [box((0, 0.215, -0.135), (0.022, 0.060, 0.030)), box((0, 0.160, -0.108), (0.075, 0.014, 0.010))])


def scrap_engine(model, lod):
    """A coughing two-cog engine on the back with a bent exhaust."""
    n = FINE[lod]
    model.add("block", "METAL", [box((0.005, 0.185, -0.122), (0.082, 0.072, 0.026), 0.0, 1), box((0.045, 0.100, -0.120), (0.040, 0.034, 0.020), 0.0, 1)])
    model.add("fire", "GLOW", box((0.050, 0.100, -0.137), (0.024, 0.016, 0.005)))
    for name, x, y, radius, teeth, turns in (("big", -0.030, 0.215, 0.066, 12, 0.35), ("small", 0.058, 0.186, 0.038, 7, -0.60)):
        at = frame((x, y, -0.150), BACK)
        parts = cog(radius, teeth if lod < 2 else 6, 0.012, ROUND[lod])
        for part in parts:
            part.transform(at)
        parts += [box((0, 0, 0.006), (radius * 0.68, radius * 0.11, 0.005), 0.0, 1, at), box((0, 0, 0.006), (radius * 0.11, radius * 0.68, 0.005), 0.0, 1, at)]
        model.add(f"cog_{name}", "TRIM", parts, motion="spin", pivot=(x, y, -0.150), axis=(0, 0, 1), amount=turns)
    model.add("exhaust", "METAL", sweep(0.017, [(-0.075, 0.170, -0.118), (-0.125, 0.205, -0.128), (-0.140, 0.290, -0.132), (-0.165, 0.345, -0.136)], n))
    model.vent("smoke", (-0.170, 0.360, -0.137), (-0.3, 1.0, 0.0), 0.09)


def armillary(model, lod):
    """Two clock rings turning against each other behind the shoulders."""
    centre = (0, 0.330, -0.150)
    n = ROUND[lod]
    outer, inner = frame(centre, (0, 0, 1)), frame(centre, (0, 0.30, 1))
    model.add("dial", "GLOW", ring(0.232, 0.224, -0.002, 0.002, n, outer))
    teeth = [ring(0.258, 0.236, -0.005, 0.005, n, outer)]
    marks = 12 if lod < 2 else 6
    for k in range(marks):
        a = 2 * math.pi * k / marks
        teeth.append(box((0.268 * math.cos(a), 0.268 * math.sin(a), 0), (0.012, 0.012, 0.004), 0.0, 1, outer) if k % 3 else leaf_plate((0.250 * math.cos(a), centre[1] + 0.250 * math.sin(a), centre[2]), (0.315 * math.cos(a), centre[1] + 0.315 * math.sin(a), centre[2]), 0.014, (0, 0, 1), 0.006, 0.15))
    model.add("hours", "TRIM", teeth, motion="spin", pivot=centre, axis=(0, 0, 1), amount=0.04)
    if lod < 2:
        second = [ring(0.206, 0.194, -0.004, 0.004, n, inner)] + [box((0.200 * math.cos(a), 0.200 * math.sin(a), 0), (0.010, 0.010, 0.006), 0.0, 1, inner) for a in (2 * math.pi * k / 8 for k in range(8))]
        model.add("minutes", "METAL", second, motion="spin", pivot=centre, axis=(0, 0.30, 1), amount=-0.12)
        model.add("arms", "TRIM", [sweep(0.007, [(s * 0.040, 0.150, -0.102), (s * 0.120, 0.170, -0.140), (s * 0.190, 0.185, -0.150)], 5) for s in (-1, 1)])


def lanterns(model, lod):
    """Two bent branches over the shoulders with swinging lanterns."""
    n = FINE[lod]
    for name, s in (("l", 1), ("r", -1)):
        rise = 0.030 if s > 0 else 0.0
        branch = [(s * 0.040, 0.080, -0.105), (s * 0.095, 0.230, -0.135), (s * 0.170, 0.355 + rise, -0.150), (s * 0.255, 0.375 + rise, -0.140)]
        model.add(f"branch_{name}", "LEATHER", horn(branch, 0.019, 6 if lod < 2 else 4))
        hook = (s * 0.246, 0.372 + rise, -0.140)
        lamp = frame(hook, (0, -1, 0))
        model.add(f"lamp_{name}", "GLOW", [lathe([(0, 0.044), (0.021, 0.046), (0.026, 0.068), (0.021, 0.094), (0, 0.096)], n, lamp)], motion="needle", pivot=hook, axis=(0, 0, 1), amount=0.35 * s)
        brass = [lathe([(0, 0.022), (0.012, 0.028), (0.032, 0.044), (0.030, 0.050), (0, 0.050)], n, lamp), lathe([(0, 0.092), (0.029, 0.092), (0.026, 0.104), (0, 0.112)], n, lamp), tube(0.0025, 0.0, 0.026, 4, 0.0, lamp)]
        if lod < 2:
            brass += [sweep(0.0028, [(hook[0] + 0.029 * math.cos(a), hook[1] - y, hook[2] + 0.029 * math.sin(a)) for y in (0.046, 0.070, 0.096)], 4) for a in (math.pi / 4 + math.pi / 2 * k for k in range(4))]
            spots = [(s * 0.100, 0.245, -0.130), (s * 0.150, 0.325, -0.145), (s * 0.205, 0.372 + rise, -0.146), (s * 0.070, 0.165, -0.125)]
            model.add(f"leaves_{name}", "CLOTH2", [leaf_plate(p, (p[0] + 0.035 * s * (1 if k % 2 else -1), p[1] + 0.035, p[2] - 0.020), 0.015, (0, 0.3, -1), 0.004, 0.4) for k, p in enumerate(spots)])
        model.add(f"cage_{name}", "TRIM", brass, motion="needle", pivot=hook, axis=(0, 0, 1), amount=0.35 * s)


def coolant_tanks(model, lod):
    """Two glowing coolant bottles with a pump between them."""
    n = ROUND[lod] // 2
    for name, s in (("l", 1), ("r", -1)):
        at = frame((s * 0.072, 0.055, -0.150), (s * 0.04, 1, 0))
        model.add(f"glass_{name}", "GLOW", tube(0.036, 0.030, 0.215, n, 0.0, at))
        caps = [lathe([(0, 0.0), (0.030, 0.0), (0.044, 0.012), (0.044, 0.036), (0, 0.036)], n, at), lathe([(0, 0.208), (0.044, 0.208), (0.044, 0.232), (0.026, 0.252), (0.013, 0.256), (0.013, 0.278), (0, 0.278)], n, at)]
        if lod < 2:
            caps += [ring(0.041, 0.030, z - 0.005, z + 0.005, n, at) for z in (0.090, 0.150)]
            model.add(f"pipe_{name}", "LEATHER", sweep(0.009, [(s * 0.082, 0.320, -0.152), (s * 0.105, 0.350, -0.135), (s * 0.135, 0.330, -0.090)], 6))
        model.add(f"caps_{name}", "TRIM", caps)
    if lod < 2:
        model.add("rail", "METAL", [box((0, 0.120, -0.118), (0.085, 0.014, 0.012)), box((0, 0.235, -0.118), (0.085, 0.014, 0.012))])
        model.add("pump", "METAL", [tube(0.013, 0.0, 0.085, 8, 0.0, frame((0, 0.130, -0.152), (0, 1, 0)))], motion="piston", pivot=(0, 0.130, -0.152), axis=(0, 1, 0), amount=0.040)
        model.vent("valve", (0, 0.265, -0.150), (0, 1, -0.4), 0.06)


def crescent_plate(centre, radius, thickest, thinnest, half_thick, count, turned=0.0):
    """A flat moon round `centre` in the XY plane: thickest below, thin above."""
    outer, inner = [], []
    for k in range(count + 1):
        a = -2.75 + 5.5 * k / count
        wide = thinnest + (thickest - thinnest) * (0.5 + 0.5 * math.cos(a)) ** 1.5
        s, c = math.sin(a + turned), -math.cos(a + turned)
        outer.append((centre[0] + (radius + wide * 0.35) * s, centre[1] + (radius + wide * 0.35) * c))
        inner.append((centre[0] + (radius - wide * 0.65) * s, centre[1] + (radius - wide * 0.65) * c))
    piece = flat(outer + inner[::-1], half_thick)
    for v in piece.verts:
        v.co.z += centre[2]
    return piece


def eclipse_wings(model, lod):
    """A black moon behind the shoulders with a burning edge, and long rays fanned out on both sides that slowly breathe."""
    centre = (0, 0.300, -0.170)
    count = (40, 20, 10)[lod]
    model.add("moon", "METAL", crescent_plate(centre, 0.170, 0.075, 0.018, 0.006, count))
    n = ROUND[lod]
    model.add("corona", "GLOW", ring(0.150, 0.138, 0.007, 0.012, n, frame(centre, BACK)))
    model.add("corona_front", "GLOW", ring(0.196, 0.189, -0.003, 0.003, n, frame(centre, BACK)))
    teeth = 16 if lod == 0 else 8
    small = [leaf_plate((centre[0] + 0.196 * math.sin(a), centre[1] + 0.196 * math.cos(a), centre[2]), (centre[0] + r * math.sin(a), centre[1] + r * math.cos(a), centre[2]), 0.010, (0, 0, -1), 0.005, 0.2)
             for a, r in ((2 * math.pi * k / teeth, 0.245 if k % 2 else 0.225) for k in range(teeth))]
    model.add("teeth", "TRIM", small, motion="spin", pivot=centre, axis=(0, 0, 1), amount=0.03)
    for name, s in (("l", 1), ("r", -1)):
        blades, embers = [], []
        for k, (lean, long) in enumerate(((0.95, 0.36), (0.66, 0.43), (0.36, 0.45), (0.05, 0.40), (-0.26, 0.31))):
            if lod == 2 and k % 2:
                continue
            way = (s * math.cos(lean), math.sin(lean))
            root = (centre[0] + way[0] * 0.150, centre[1] + way[1] * 0.150, centre[2] - 0.008 - 0.004 * k)
            tip = (centre[0] + way[0] * (0.150 + long), centre[1] + way[1] * (0.150 + long), root[2] - 0.075)
            blades.append(leaf_plate(root, tip, 0.026, (0, 0, -1), 0.007, 0.30))
            if lod < 2:
                at = lambda t: tuple(a + (b - a) * t for a, b in zip(root, tip))
                embers += [sweep(0.0032, [(x, y, z + side * 0.005) for x, y, z in (at(0.12), at(0.45), at(0.78))], 4) for side in (-1, 1)]
        model.add(f"rays_{name}", "METAL", blades, motion="needle", pivot=centre, axis=(0, 0, 1), amount=0.05 * s)
        if embers:
            model.add(f"ray_embers_{name}", "GLOW", embers, motion="needle", pivot=centre, axis=(0, 0, 1), amount=0.05 * s)
    if lod < 2:
        model.add("mount", "TRIM", [box((0, 0.200, -0.135), (0.020, 0.040, 0.034)), box((0, 0.160, -0.108), (0.070, 0.013, 0.010))])


def black_sun(model, lod, radius=0.110):
    """The burning ring all Finsternis ornaments share, at the place where the light show sets its fire."""
    centre, n = (0, 0.300, -0.170), ROUND[lod]
    model.add("disc", "METAL", ring(radius, radius * 0.55, -0.006, 0.006, n, frame(centre, BACK)))
    model.add("corona", "GLOW", [ring(radius * 0.86, radius * 0.76, 0.006, 0.010, n, frame(centre, BACK)), ring(radius * 1.06, radius, -0.003, 0.003, n, frame(centre, BACK))])
    if lod < 2:
        model.add("mount", "TRIM", [box((0, 0.200, -0.135), (0.018, 0.036, 0.034)), box((0, 0.160, -0.108), (0.060, 0.012, 0.010))])
    return centre


def way_from(centre, angle, reach, back=0.0):
    return (centre[0] + reach * math.sin(angle), centre[1] + reach * math.cos(angle), centre[2] - back)


def half_sun(model, lod):
    """The hunter's: a sun rising behind the left shoulder only, its rays swept back out of the way of the rifle."""
    centre = black_sun(model, lod)
    blades, embers = [], []
    for k, (angle, long) in enumerate(((0.20, 0.26), (0.52, 0.36), (0.84, 0.44), (1.16, 0.46), (1.48, 0.38), (1.80, 0.27))):
        if lod == 2 and k % 2:
            continue
        root, tip = way_from(centre, angle, 0.118, 0.006), way_from(centre, angle, 0.118 + long * 0.85, 0.150 + 0.10 * long)
        blades.append(leaf_plate(root, tip, 0.024, (0, 0, -1), 0.007, 0.35))
        if lod < 2:
            embers.append(sweep(0.0032, [tuple(a + (b - a) * t + (0, 0, -0.006)[i] for i, (a, b) in enumerate(zip(root, tip))) for t in (0.12, 0.45, 0.76)], 4))
    model.add("rays", "METAL", blades, motion="needle", pivot=centre, axis=(0, 0, 1), amount=0.04)
    if embers:
        model.add("ray_embers", "GLOW", embers, motion="needle", pivot=centre, axis=(0, 0, 1), amount=0.04)


def mourning_halo(model, lod):
    """The mourner's: two great thin rings behind head and shoulders that turn against each other, set with fine rays."""
    centre = black_sun(model, lod, 0.085)
    n = (48, 28, 14)[lod]
    rays = 18 if lod == 0 else 12 if lod == 1 else 6
    model.add("halo", "TRIM", [ring(0.300, 0.288, -0.004, 0.004, n, frame(centre, BACK))]
              + [leaf_plate(way_from(centre, a, 0.294), way_from(centre, a, 0.40 if k % 3 == 0 else 0.345), 0.009, (0, 0, -1), 0.005, 0.2) for k, a in ((k, 2 * math.pi * k / rays) for k in range(rays))],
              motion="spin", pivot=centre, axis=(0, 0, 1), amount=0.05)
    model.add("inner_halo", "METAL", [ring(0.232, 0.212, 0.008, 0.014, n, frame(centre, BACK))]
              + [leaf_plate(way_from(centre, a, 0.224, 0.011), way_from(centre, a, 0.120, 0.011), 0.013, (0, 0, -1), 0.005, 0.2) for a in (2 * math.pi * k / 6 for k in range(6))],
              motion="spin", pivot=centre, axis=(0, 0, 1), amount=-0.08)
    model.add("halo_fire", "GLOW", ring(0.286, 0.281, -0.003, 0.003, n, frame(centre, BACK)))


def crossed_crescents(model, lod):
    """The shadow's: two sickle blades crossed behind the shoulders, points up and outwards."""
    centre = black_sun(model, lod, 0.080)
    count = (22, 11, 6)[lod]
    for name, s in (("l", 1), ("r", -1)):
        outer, inner, edge = [], [], []
        for k in range(count + 1):
            t = k / count
            a = -0.55 + 1.95 * t
            wide = 0.052 * math.sin(math.pi * min(t * 0.92 + 0.08, 1.0)) ** 0.8
            middle = (s * (0.36 * math.cos(a) - 0.20), 0.30 + 0.40 * math.sin(a) - 0.02)
            out = (s * math.cos(a), math.sin(a))
            outer.append((middle[0] + out[0] * wide, middle[1] + out[1] * wide))
            inner.append((middle[0] - out[0] * wide * 0.45, middle[1] - out[1] * wide * 0.45))
            edge.append((outer[-1][0], outer[-1][1], centre[2] - 0.012 * (1 if s > 0 else 2)))
        blade = flat(outer + inner[::-1], 0.0055)
        for v in blade.verts:
            v.co.z += centre[2] - 0.012 * (1 if s > 0 else 2)
        model.add(f"sickle_{name}", "METAL", blade, motion="needle", pivot=centre, axis=(0, 0, 1), amount=0.05 * s)
        model.add(f"sickle_edge_{name}", "GLOW", sweep(0.0036, edge[1:-1], 5 if lod < 2 else 3), motion="needle", pivot=centre, axis=(0, 0, 1), amount=0.05 * s)


ORNAMENTS = {"finsternis_bollwerk": eclipse_wings, "finsternis_schuetze": half_sun, "finsternis_feldscher": mourning_halo, "finsternis_klinge": crossed_crescents, "erzbischof": halo, "schmiedefuerst": chimneys, "admiral": helmsman, "schrottbaron": scrap_engine, "uhrwerkmonarch": armillary, "hueter": lanterns, "reaktorkoloss": coolant_tanks}


def finials(theme):
    def build(model, lod):
        for name, s in (("l", 1), ("r", -1)):
            foot = (s * 0.115, 0.330, -0.055)
            model.add(f"post_{name}", "TRIM", lathe([(0, -0.030), (0.017, -0.030), (0.010, 0.0), (0.006, 0.030), (0, 0.036)], FINE[lod], frame(foot, (s * 0.25, 1, 0))))
            if lod < 2:
                top = (foot[0] + s * 0.020, foot[1] + 0.066, foot[2])
                for side, facing_way in (("front", 1), ("back", -1)):
                    model.add(f"mark_{side}_{name}", "TRIM", badge(theme, facing(top, (s * 0.15 * facing_way, 0, facing_way), (s * 0.25, 1, 0)), 0.036, lod))
    return build


def medal(theme):
    def build(model, lod):
        for s in (1, -1):
            if lod < 2:
                links = [(s * 0.100 * (1 - t), 0.300 - 0.105 * t ** 1.5, 0.150 + 0.070 * t) for t in [k / 5 for k in range(6)]]
                model.add(f"chain_{'l' if s > 0 else 'r'}", "TRIM", sweep(0.0045, links, 5))
        at = facing((0, 0.180, 0.226), (0, 0.12, 1))
        model.add("disc", "TRIM", lathe([(0, 0), (0.038, 0), (0.036, 0.008), (0, 0.010)], ROUND[lod] // 2, at))
        model.add("light", "GLOW", ring(0.036, 0.029, 0.006, 0.013, ROUND[lod] // 2, at))
        if lod < 2:
            model.add("mark", "METAL", badge(theme, facing((0, 0.180, 0.235), (0, 0.12, 1)), 0.024, lod))
    return build


def main():
    os.makedirs(OUT_DIR, exist_ok=True)
    pieces = {f"{theme}_{kind}": build for theme, ornament in ORNAMENTS.items() for kind, build in (("ornament", ornament), ("finials", finials(theme)), ("medal", medal(theme)))}
    for name in [p for p in os.environ.get("MM_PIECES", "").split(",") if p] or pieces:
        new_scene(3)
        for lod in range(3):
            pieces[name](Model(lod), lod)
        inward = [(part, v) for part, v in closed_volume_report() if v < 0]
        if inward:
            raise SystemExit(f"{name}: inward-facing meshes: {inward}")
        print(name + ".mmm", export(os.path.join(OUT_DIR, name + ".mmm")))


if __name__ == "__main__":
    main()
