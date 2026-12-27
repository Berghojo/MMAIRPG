"""Blacksteam props (one shared atlas): wayside soul shrine the acolytes gather at, soul bolt, soul lantern, rune seal."""
from blacksteam_common import *  # noqa: F403


def arch(width, height, spring, count=8):
    """Pointed gothic outline from the left foot over the tip to the right foot."""
    side = [(-width, 0.0), (-width, spring)]
    side += [(-width * math.cos(math.pi / 2 * k / count) ** 0.75, spring + (height - spring) * math.sin(math.pi / 2 * k / count)) for k in range(1, count)]
    return side + [(0.0, height)] + [(-x, y) for x, y in reversed(side)]


def slab_of(outline, z0, z1, matrix=None):
    m = matrix or Matrix()
    return loft([[m @ Vector((x, y, z)) for x, y in outline] for z in (z0, z1)])


def soul_shrine():
    prop = Prop("soul_shrine")
    for half, y0, y1 in ((0.42, 0.0, 0.10), (0.34, 0.10, 0.20)):
        prop.put(mk.box((0, (y0 + y1) / 2, 0), (half, (y1 - y0) / 2, half * 0.72), 0.014, 1), "slag")
    prop.put(slab_of(arch(0.25, 1.22, 0.70), -0.120, 0.080, Matrix.Translation((0, 0.18, 0))), "black_plate")
    frame = [Vector((x, y + 0.18, 0.092)) for x, y in arch(0.232, 1.18, 0.68)]
    prop.put(mk.sweep(0.024, frame, 7), "gilt")
    prop.put(slab_of(arch(0.160, 0.92, 0.55), 0.06, 0.092, Matrix.Translation((0, 0.28, 0))), "void")
    prop.put(mk.sweep(0.013, [Vector((x, y + 0.28, 0.094)) for x, y in arch(0.165, 0.93, 0.55)], 6), "steel_trim", 1)
    lamp(Hung(prop), Matrix.Translation((0, 0.72, 0.135)) @ UPRIGHT, 1.75, None)
    prop.put(mk.sweep(0.006, [(0, 0.88, 0.135), (0, 0.98, 0.120), (0, 1.10, 0.09)], 5), "gilt", 1)
    prop.put(mk.lathe([(0, 0), (0.035, 0), (0.050, 0.03), (0.018, 0.075), (0, 0.20)], 6, Matrix.Translation((0, 1.38, -0.02)) @ UPRIGHT), "gilt")
    for s in (1, -1):
        prop.put(mk.box((s * 0.285, 0.52, -0.02), (0.045, 0.34, 0.070), 0.012, 1), "black_plate")
        prop.put(mk.lathe([(0, 0), (0.062, 0), (0.050, 0.04), (0.020, 0.10), (0, 0.24)], 6, Matrix.Translation((s * 0.285, 0.85, -0.02)) @ UPRIGHT), "gilt")
    for x, z, h in ((-0.27, 0.16, 0.16), (-0.19, 0.20, 0.10), (0.25, 0.18, 0.13), (0.18, 0.21, 0.07), (0.31, 0.12, 0.08)):
        prop.put(mk.lathe([(0, 0), (0.026, 0), (0.024, h), (0, h - 0.008)], 9, Matrix.Translation((x, 0.20, z)) @ UPRIGHT), "bone_mask", 1)
        prop.put(ellipsoid((x, 0.20 + h + 0.022, z), (0.009, 0.024, 0.009), 6, 5), "arcane", 1)
    for s in (1, -1):
        def strip(u, v, s=s):
            y = 0.86 - 0.62 * v + 0.05 * v ** 5 * abs(math.sin(9 * u))
            return Vector((s * (0.236 + 0.095 * u), y, 0.062 + 0.012 * math.cos(9 * u) * v)), Vector((0, 0, 1))
        prop.put(mk.shell(strip, 8, 8, 0.010), "violet")
    return prop, 0, (11250, 3200, 1040)


class Hung:
    """Lets pieces written for a Figure land in a Prop."""

    def __init__(self, prop):
        self.prop = prop

    def add(self, bm, material, bone=None, weights=None, max_lod=2, mirror=False):
        self.prop.put(bm, material, max_lod)


def soul_bolt():
    """Arcane splinter wrapped in two violet tongues, flying along +Z."""
    prop = Prop("soul_bolt")
    prop.put(mk.lathe([(0, -0.24), (0.020, -0.12), (0.040, 0.02), (0.026, 0.12), (0, 0.22)], 7), "arcane")
    for k in range(3):
        a = TURN * k / 3
        path = [Vector((r * math.cos(a + t), r * math.sin(a + t), z)) for r, t, z in ((0.030, 0.0, 0.12), (0.056, 0.5, 0.02), (0.050, 1.1, -0.10), (0.022, 1.7, -0.24), (0.004, 2.2, -0.34))]
        prop.put(tapered(path, [0.005, 0.013, 0.014, 0.010, 0.002], 6), "violet")
    prop.put(mk.ring(0.056, 0.042, -0.010, 0.010, 12), "gilt", 1)
    return prop, 1, (2250, 672, 300)


def soul_lantern():
    prop = Prop("soul_lantern")
    lamp(Hung(prop), UPRIGHT.copy(), 1.9, None)
    prop.put(mk.ring(0.030, 0.018, -0.006, 0.006, 10, Matrix.Translation((0, 0.205, 0))), "gilt", 1)
    for k in range(4):
        d = Vector((math.cos(TURN * k / 4), 0, math.sin(TURN * k / 4)))
        prop.put(mk.lathe([(0, 0), (0.014, 0), (0.018, 0.018), (0, 0.075)], 5, mk.frame(d * 0.110 + Vector((0, -0.10, 0)), d + Vector((0, -0.6, 0)))), "gilt", 1)
    return prop, 2, (4000, 1120, 520)


def rune_seal():
    """Curse rune lying on the ground: three gilded rings around a glowing star."""
    prop = Prop("rune_seal")
    up = UPRIGHT
    prop.put(mk.lathe([(0, 0.0), (0.30, 0.0), (0.285, 0.022), (0, 0.022)], 24, up), "black_plate")
    prop.put([mk.ring(outer, outer - 0.022, 0.012, 0.036, 28, up) for outer in (0.305, 0.205)], "gilt")
    prop.put(mk.tube(0.070, 0.010, 0.040, 12, 0.006, up), "arcane")
    for k in range(8):
        a = TURN * k / 8
        d = Vector((math.cos(a), 0, math.sin(a)))
        lift = Vector((0, 0.030, 0))
        prop.put(tapered([d * 0.085 + lift, d * 0.130 + lift, d * (0.275 if k % 2 == 0 else 0.180) + lift], [0.012, 0.018, 0.003], 5, 0.5), "arcane" if k % 2 == 0 else "gilt")
    for k in range(4):
        a = TURN * (k + 0.5) / 4
        d = Vector((math.cos(a), 0, math.sin(a)))
        prop.put(mk.lathe([(0, 0), (0.018, 0), (0.022, 0.03), (0, 0.13)], 6, mk.frame(d * 0.292, d * 0.35 + Vector((0, 1, 0)))), "gilt", 1)
    return prop, 3, (3250, 960, 440)


BUILDERS = {f.__name__: f for f in (soul_shrine, soul_bolt, soul_lantern, rune_seal)}

if __name__ == "__main__":
    for wanted in sys.argv[1:] or BUILDERS:
        mk.new_scene(1)
        prop, tile, budgets = BUILDERS[wanted]()
        finish(prop, tile, budgets, prefix="blacksteam_props", tile_pixels=512, folder_name="blacksteam")
