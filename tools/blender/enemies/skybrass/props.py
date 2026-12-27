"""Skybrass props (one shared atlas): cargo pod under a folded balloon, grapnel on its rope, flash bomb, storm anchor."""
from skybrass_common import *  # noqa: F403
from deckhand import grapnel


class Hung:
    """Lets pieces written for a Figure land in a Prop."""

    def __init__(self, prop):
        self.prop = prop

    def add(self, bm, material, bone=None, weights=None, max_lod=2, mirror=False):
        self.prop.put(bm, material, max_lod)


def cargo_pod():
    prop = Prop("cargo_pod")
    prop.put(mk.box((0, 0.42, 0), (0.44, 0.36, 0.34), 0.020, 1), "spar")
    for y in (0.10, 0.42, 0.74):
        prop.put(mk.box((0, y, 0), (0.462, 0.030, 0.362), 0.008, 1), "leather_dark" if y == 0.42 else GOLD)
    for x in (1, -1):
        for z in (1, -1):
            prop.put(mk.box((x * 0.425, 0.42, z * 0.325), (0.036, 0.385, 0.036), 0.010, 1), GOLD)
            prop.put(mk.lathe([(0, 0), (0.050, 0), (0.044, 0.05), (0, 0.055)], 8, Matrix.Translation((x * 0.40, 0.0, z * 0.30)) @ UPRIGHT), "bronze", 1)
            prop.put(mk.sweep(0.012, [(x * 0.42, 0.79, z * 0.32), (x * 0.30, 0.98, z * 0.23), (x * 0.10, 1.12, z * 0.08)], 6), "rope", 1)
        prop.put(mk.box((x * 0.21, 0.42, 0.345), (0.010, 0.29, 0.006), 0.002, 1), "leather_dark", 0)
    ship_wheel(Hung(prop), on(Vector((0, 0.44, 0.352)), (0, 0, 1)), 0.165, GOLD, None)

    def sail(u, v):
        a, p = TURN * u, 0.06 + 1.62 * v
        lobe = 1 - 0.075 * abs(math.sin(4 * a)) * math.sin(p)
        return Vector((0.47 * lobe * math.sin(p) * math.sin(a), 1.24 + 0.40 * math.cos(p) - 0.05 * v ** 3, 0.47 * lobe * math.sin(p) * math.cos(a)))

    prop.put(mk.shell(solved(sail, Vector((0, 1.2, 0))), 32, 9, 0.012), "sail_white")
    prop.put([mk.sweep(0.010, [sail(k / 8, j / 9) for j in range(10)], 5) for k in range(8)], GOLD, 1)
    prop.put(mk.sweep(0.014, [sail(k / 32, 1.0) for k in range(32)], 6, closed=True), GOLD)
    prop.put(mk.lathe([(0, 0), (0.060, 0), (0.050, 0.035), (0.016, 0.05), (0.020, 0.10), (0, 0.13)], 10, Matrix.Translation((0, 1.63, 0)) @ UPRIGHT), GOLD)
    prop.put(ellipsoid((0, 1.02, 0), (0.060, 0.080, 0.060), 12, 7), "sky_orb")
    return prop, 0, (13000, 3520, 1200)


def boarding_hook():
    """Flies along +Z, a length of rope trailing behind."""
    prop = Prop("boarding_hook")
    grapnel(Hung(prop), Matrix.Rotation(-math.pi / 2, 4, "X"), 2.0, None)
    trail = [Vector(p) for p in ((0, 0, -0.03), (0.020, 0.014, -0.16), (-0.024, 0.024, -0.34), (0.026, -0.012, -0.54), (-0.012, -0.040, -0.76), (0.018, -0.060, -0.98))]
    prop.put(mk.sweep(0.014, trail, 7), "rope")
    return prop, 1, (3250, 960, 400)


def flash_bomb():
    prop = Prop("flash_bomb")
    prop.put(ellipsoid((0, 0, 0), (0.088, 0.088, 0.088), 16, 10), "sky_orb")
    for turn in (Matrix.Identity(3), Matrix.Rotation(math.pi / 2, 3, "X"), Matrix.Rotation(math.pi / 2, 3, "Y")):
        prop.put(mk.sweep(0.0125, [turn @ Vector((0.095 * math.cos(a), 0.095 * math.sin(a), 0)) for a in (TURN * k / 20 for k in range(20))], 6, closed=True), GOLD)
    for s in (1, -1):
        prop.put(mk.lathe([(0, 0), (0.034, 0), (0.030, 0.022), (0.012, 0.030), (0, 0.055)], 10, mk.frame(Vector((0, s * 0.088, 0)), (0, s, 0))), "bronze", 1)
    return prop, 2, (3750, 1024, 440)


def sky_anchor():
    """A ship's anchor as tall as a house door, flukes down, a blue lamp in the stock."""
    prop = Prop("sky_anchor")
    prop.put(mk.lathe([(0, 0.10), (0.085, 0.12), (0.070, 0.60), (0.058, 1.62), (0.080, 1.70), (0.060, 1.80), (0, 1.82)], 12, UPRIGHT), "bronze")
    arms = [Vector((0.70 * math.sin(a), 0.78 - 0.70 * math.cos(a), 0)) for a in (-1.25 + 2.5 * k / 14 for k in range(15))]
    prop.put(tapered(arms, [0.034 + 0.058 * math.sin(math.pi * k / 14) for k in range(15)], 9), "bronze")
    for s in (1, -1):
        tip = arms[-1] if s > 0 else arms[0]
        d = Vector((s * 0.32, 0.95, 0)).normalized()
        across = Vector((0, 0, 1))
        side = Vector((s * 0.95, -0.32, 0)).normalized()
        plate = [tip + d * 0.30, tip + across * 0.17 - d * 0.10, tip - d * 0.02 + side * 0.02, tip - across * 0.17 - d * 0.10]
        prop.put(loft([[p - side * 0.022 for p in plate], [p + side * 0.022 for p in plate]]), GOLD)
    prop.put(mk.lathe([(0, 0), (0.075, 0.02), (0.050, 0.14), (0, 0.24)], 8, Matrix.Translation((0, 0.14, 0)) @ Matrix.Rotation(math.pi / 2, 4, "X")), GOLD)
    prop.put(tapered([(-0.50, 1.50, 0), (-0.25, 1.52, 0), (0, 1.53, 0), (0.25, 1.52, 0), (0.50, 1.50, 0)], [0.034, 0.050, 0.060, 0.050, 0.034], 9), "spar")
    for x in (-0.50, -0.20, 0.20, 0.50):
        prop.put(mk.ring(0.066, 0.030, -0.022, 0.022, 12, mk.frame(Vector((x, 1.51, 0)), (1, 0, 0))), GOLD, 1)
    prop.put(ellipsoid((0, 1.53, 0.055), (0.052, 0.052, 0.040), 12, 7), "sky_orb", 1)
    prop.put(mk.sweep(0.026, [Vector((0.115 * math.cos(a), 1.91 + 0.115 * math.sin(a), 0)) for a in (TURN * k / 18 for k in range(18))], 7, closed=True), GOLD)
    for k in range(4):
        turn = Matrix.Translation((0, 2.07 + 0.125 * k, 0)) @ Matrix.Rotation(math.pi / 2 * (k % 2), 4, "Y")
        prop.put(mk.sweep(0.016, [turn @ Vector((0.045 * math.cos(a), 0.085 * math.sin(a), 0)) for a in (TURN * j / 12 for j in range(12))], 6, closed=True), "bronze", 1)
    return prop, 3, (6500, 1760, 720)


BUILDERS = {f.__name__: f for f in (cargo_pod, boarding_hook, flash_bomb, sky_anchor)}

if __name__ == "__main__":
    for wanted in sys.argv[1:] or BUILDERS:
        mk.new_scene(1)
        prop, tile, budgets = BUILDERS[wanted]()
        finish(prop, tile, budgets, prefix="skybrass_props", tile_pixels=512, folder_name="skybrass")
