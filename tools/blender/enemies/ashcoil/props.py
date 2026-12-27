"""Ashcoil props (one shared atlas): slag heap the crawlers sleep under, ember slug, slag bomb, coal mine."""
from ashcoil_common import *  # noqa: F403


def lump(centre, size, turn):
    """A hand-shaped faceted clinker."""
    corners = [(-0.9, -0.5, -0.7), (0.8, -0.6, -0.8), (1.0, -0.4, 0.7), (-0.7, -0.6, 0.9), (-0.7, 0.45, -0.5), (0.55, 0.75, -0.55), (0.7, 0.5, 0.5), (-0.5, 0.8, 0.6)]
    m = Matrix.Translation(centre) @ Matrix.Rotation(turn, 4, "Y") @ Matrix.Rotation(turn * 0.37, 4, "X")
    low, high = [[m @ (Vector(c) * size) for c in ring] for ring in (corners[:4], corners[4:])]
    return loft([[p for p in low], [p for p in high]])


def slag_heap():
    prop = Prop("slag_heap")
    rows = []
    for y, r in ((0.0, 0.62), (0.10, 0.56), (0.24, 0.40), (0.36, 0.22), (0.42, 0.08)):
        rows.append([Vector((r * (1 + 0.12 * math.sin(3 * a + 5 * y) + 0.05 * math.sin(7 * a)) * math.cos(a), y, r * (1 + 0.10 * math.cos(2 * a - 4 * y)) * math.sin(a))) for a in (TURN * k / 22 for k in range(22))])
    prop.put(loft(rows), "slag")
    spots = ((0.42, 0.10, 0.30, 0.13, 0.4), (-0.38, 0.12, 0.36, 0.12, 1.7), (0.10, 0.30, 0.24, 0.11, 2.8), (-0.20, 0.32, -0.12, 0.13, 0.9), (0.30, 0.24, -0.26, 0.12, 2.2), (-0.50, 0.07, -0.18, 0.11, 3.4), (0.02, 0.40, 0.0, 0.10, 1.2), (0.58, 0.05, -0.08, 0.09, 0.2), (0.05, 0.08, 0.56, 0.11, 2.0), (-0.05, 0.10, -0.54, 0.12, 1.1))
    prop.put([lump((x, y, z), s, t) for x, y, z, s, t in spots], "slag", 1)
    prop.put([lump((x * 0.86, y + 0.015, z * 0.86), s * 0.62, t + 0.8) for x, y, z, s, t in spots[:6]], "furnace", 1)
    prop.put(mk.ring(0.10, 0.078, -0.02, 0.26, 14, mk.frame((-0.30, 0.22, 0.20), (-0.5, 0.6, 0.5))), "gunmetal")
    prop.put(gear(0.15, 9, 0.016, Matrix.Translation((0.28, 0.34, 0.16)) @ Matrix.Rotation(1.0, 4, "X") @ Matrix.Rotation(0.5, 4, "Y")), "bronze")
    prop.put(mk.box((0, 0, 0), (0.12, 0.010, 0.09), 0.004, 1, Matrix.Translation((0.0, 0.30, -0.34)) @ Matrix.Rotation(-0.8, 4, "X")), "enamel_red", 1)
    return prop, 0, (7500, 2240, 840)


def ember_slug():
    """Bolt of the automaton: a finned iron shell with a burning core, flying along +Z."""
    prop = Prop("ember_slug")
    prop.put(mk.lathe([(0, -0.15), (0.038, -0.15), (0.046, -0.10), (0.046, 0.04), (0.032, 0.11), (0, 0.17)], 14), "gunmetal")
    prop.put([mk.ring(0.053, 0.040, z - 0.010, z + 0.010, 14) for z in (-0.105, 0.035)], "bronze")
    prop.put(mk.tube(0.049, -0.075, 0.010, 14), "furnace")
    prop.put([mk.box((0.047 * math.cos(a), 0.047 * math.sin(a), -0.033), (0.006, 0.006, 0.045), 0.002, 1) for a in (TURN * k / 7 for k in range(7))], "gunmetal", 1)
    prop.put(mk.lathe([(0, -0.24), (0.018, -0.18), (0.028, -0.15), (0, -0.148)], 8), "furnace")
    return prop, 1, (2500, 768, 340)


def slag_bomb():
    prop = Prop("slag_bomb")
    prop.put(ellipsoid((0, 0, 0), (0.135, 0.135, 0.135), 16, 10), "furnace")
    for a, b in ((0.0, 0.0), (0.0, math.pi / 2), (math.pi / 2, 0.0)):
        prop.put(mk.ring(0.150, 0.122, -0.016, 0.016, 20, Matrix.Rotation(a, 4, "X") @ Matrix.Rotation(b, 4, "Y")), "gunmetal")
    prop.put([mk.tube(0.034, 0.128, 0.156, 10, 0.004, mk.frame((0, 0, 0), d)) for d in ((1, 0, 0), (-1, 0, 0), (0, 1, 0), (0, -1, 0), (0, 0, 1), (0, 0, -1))], "bronze", 1)
    return prop, 2, (3750, 1040, 480)


def coal_mine():
    """Pressure mine: a squat iron pot with a glowing grate and four feet."""
    prop = Prop("coal_mine")
    up = UPRIGHT
    prop.put(mk.lathe([(0, 0.02), (0.19, 0.02), (0.225, 0.05), (0.215, 0.10), (0.150, 0.135), (0, 0.135)], 20, up), "gunmetal")
    prop.put([mk.ring(0.236, 0.20, 0.050, 0.072, 20, up), mk.ring(0.160, 0.115, 0.125, 0.150, 18, up)], "bronze")
    prop.put(mk.tube(0.118, 0.10, 0.142, 16, 0, up), "furnace")
    prop.put([mk.box((0.118 * t, 0.146, 0), (0.008, 0.007, 0.118 * math.sqrt(1 - t * t)), 0.002, 1) for t in (-0.6, -0.2, 0.2, 0.6)], "gunmetal")
    for k in range(4):
        a = TURN * (k + 0.5) / 4
        d = Vector((math.cos(a), 0, math.sin(a)))
        prop.put(tapered([d * 0.19 + Vector((0, 0.07, 0)), d * 0.30 + Vector((0, 0.10, 0)), d * 0.34 + Vector((0, 0.0, 0))], [0.026, 0.024, 0.010], 7), "iron_pale")
    return prop, 3, (3750, 1120, 500)


BUILDERS = {f.__name__: f for f in (slag_heap, ember_slug, slag_bomb, coal_mine)}

if __name__ == "__main__":
    for wanted in sys.argv[1:] or BUILDERS:
        mk.new_scene(1)
        prop, tile, budgets = BUILDERS[wanted]()
        finish(prop, tile, budgets, prefix="ashcoil_props", tile_pixels=512, folder_name="ashcoil")
