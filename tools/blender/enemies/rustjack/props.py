"""Props of the Rustjack camps and abilities: the junk pile they ambush from, the snap trap, a flung lump of scrap and
the signal crystal. `props.py <name>` builds one of them; they share the atlas `rustjack_props`."""
import math
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
from enemy_kit import (Matrix, Prop, Vector, dome, ellipsoid, finish, gear, loft, mk, on, rivets, valve_wheel)  # noqa: E402
from rustjack_common import crystal_shards, torn  # noqa: E402

UP = Matrix.Rotation(-math.pi / 2, 4, "X")


def turned(x, y, z, yaw=0.0, pitch=0.0, roll=0.0):
    return Matrix.Translation((x, y, z)) @ Matrix.Rotation(yaw, 4, "Y") @ Matrix.Rotation(pitch, 4, "X") @ Matrix.Rotation(roll, 4, "Z")


def junk_pile():
    prop = Prop("junk_pile")
    rows = []
    for y, r in ((0.0, 0.92), (0.12, 0.86), (0.27, 0.68), (0.42, 0.44), (0.52, 0.18)):
        rows.append([Vector((math.cos(a) * r * (1 + 0.13 * math.sin(3 * a + y * 7) + 0.07 * math.sin(7 * a)), y,
                             math.sin(a) * r * 0.86 * (1 + 0.10 * math.sin(4 * a + 1.3)))) for a in (2 * math.pi * k / 22 for k in range(22))])
    prop.put(loft(rows), "rust")
    barrel = turned(-0.42, 0.10, 0.16, 0.3, -0.16, 0.1) @ UP
    prop.put(mk.lathe([(0, 0), (0.20, 0), (0.225, 0.08), (0.235, 0.30), (0.225, 0.54), (0.20, 0.62), (0.18, 0.62), (0.18, 0.50), (0, 0.50)], 16, barrel), "iron")
    prop.put([mk.ring(0.244, 0.222, z, z + 0.035, 16, barrel) for z in (0.09, 0.30, 0.50)], "rust")
    prop.put(mk.tube(0.178, 0.49, 0.515, 14, 0.0, barrel), "ember")
    cask = turned(0.52, 0.30, -0.12, 0.7, 0.2, 0.0)
    prop.put(mk.lathe([(0, -0.30), (0.17, -0.30), (0.215, -0.10), (0.215, 0.10), (0.17, 0.30), (0, 0.30)], 14, cask), "leather_patch")
    prop.put([mk.ring(0.222, 0.190, z, z + 0.04, 14, cask) for z in (-0.14, 0.10)], "iron", 1)
    for x, y, z, r, teeth, d, m in ((0.10, 0.42, 0.42, 0.21, 12, (0.1, 0.5, 1.0), "rust"), (0.55, 0.16, 0.55, 0.15, 10, (0.6, 0.35, 1.0), "brass"),
                                    (-0.14, 0.60, -0.10, 0.17, 11, (-0.4, 0.9, 0.3), "iron"), (-0.66, 0.20, -0.34, 0.16, 10, (-1.0, 0.4, -0.5), "rust")):
        prop.put(gear(r, teeth, 0.022, on((x, y, z), d)), m)
    prop.put(valve_wheel(0.17, on((0.26, 0.58, 0.10), (0.35, 0.8, 0.5)), 5, 0.017), "brass")
    for path, r, m in ((((-0.05, 0.10, 0.72), (0.02, 0.44, 0.34), (0.05, 0.86, 0.02), (0.20, 0.98, -0.06)), 0.040, "brass"),
                       (((0.78, 0.05, 0.05), (0.42, 0.42, -0.30), (0.10, 0.80, -0.46)), 0.034, "iron"),
                       (((-0.80, 0.04, 0.30), (-0.42, 0.44, -0.30), (-0.30, 0.74, -0.52)), 0.030, "rust")):
        prop.put(mk.sweep(r, path, 9), m)
        tip = Vector(path[-1])
        prop.put(mk.ring(r * 1.45, r * 0.7, -0.03, 0.03, 10, mk.frame(tip, tip - Vector(path[-2]))), m, 1)
    for x, y, z, yaw, pitch, roll, half in ((0.0, 0.34, -0.58, 0.3, 0.5, 0.1, (0.34, 0.012, 0.22)), (-0.35, 0.40, 0.48, -0.4, 0.75, 0.25, (0.24, 0.010, 0.18)),
                                            (0.74, 0.12, 0.30, 0.9, 0.35, -0.4, (0.22, 0.010, 0.16))):
        sheet = turned(x, y, z, yaw, pitch, roll)
        prop.put(mk.box((0, 0, 0), half, 0.006, 1, sheet), "rust")
        prop.put(rivets([(sheet @ Vector((sx * half[0] * 0.85, half[1], sz * half[2] * 0.8)), sheet.to_3x3() @ Vector((0, 1, 0))) for sx in (-1, 0, 1) for sz in (-1, 1)], 0.014), "brass", 0)
    for x, y, z, yaw, pitch, roll, length in ((-0.22, 0.44, 0.10, 0.5, 0.2, 0.9, 0.52), (0.30, 0.30, 0.36, -0.7, 0.3, 0.35, 0.46), (0.36, 0.52, -0.36, 1.9, 0.1, 0.7, 0.42)):
        prop.put(mk.box((0, 0, 0), (length, 0.018, 0.065), 0.006, 1, turned(x, y, z, yaw, pitch, roll)), "leather_brown")
    pole = [(-0.10, 0.0, -0.30), (-0.13, 1.72, -0.36)]
    prop.put(mk.sweep(0.024, pole, 8), "leather_dark")
    jag = torn(0.16)
    flag = mk.shell(lambda u, v: (Vector((-0.12 + 0.62 * u + 0.0 * v, 1.62 - (0.46 - jag(round(u * 8))) * v - 0.05 * u, -0.355 + 0.05 * math.sin(u * 5.0 + v))), Vector((0, 0, 1))), 8, 4, 0.008)
    prop.put(flag, "cloth_red")
    prop.put(gear(0.10, 9, 0.010, on((0.16, 1.42, -0.300), (0, 0, 1))), "brass", 1)
    return prop, 0, (13000, 3520, 1400)


def snap_trap():
    """Spring jaws around a charged crystal: lies open, 0.7 m across."""
    prop = Prop("snap_trap")
    prop.put(mk.ring(0.36, 0.30, 0.0, 0.028, 22, UP), "iron")
    prop.put([mk.box((0, 0.014, 0), (0.33, 0.010, 0.032), 0.004, 1), mk.box((0, 0.014, 0), (0.032, 0.010, 0.33), 0.004, 1)], "rust")
    for side in (1, -1):
        arc = [Vector((math.cos(a) * 0.33, 0.045 + 0.085 * math.sin(a), side * math.sin(a) * 0.30)) for a in (math.pi * k / 10 for k in range(11))]
        prop.put(mk.sweep(0.015, arc, 6), "rust")
        for k in range(1, 10):
            p = arc[k]
            inward = Vector((-p.x * 0.25, 0.075, -p.z * 0.18))
            prop.put(mk.lathe([(0, 0), (0.017, 0.0), (0, inward.length)], 5, mk.frame(p, inward)), "iron", 1)
        prop.put(mk.tube(0.030, -0.045, 0.045, 10, 0.004, mk.frame((side * 0.34, 0.045, 0), (0, 0, 1))), "brass")
        coil = [Vector((side * (0.40 + 0.030 * math.cos(t * 1.9)), 0.040 + 0.030 * math.sin(t * 1.9), -0.06 + 0.012 * t)) for t in range(11)]
        prop.put(mk.sweep(0.008, coil, 5), "brass", 0)
    prop.put(mk.lathe([(0, 0.0), (0.105, 0.0), (0.105, 0.030), (0.075, 0.048), (0, 0.048)], 14, UP), "brass")
    prop.put(crystal_shards(0.62, Matrix.Translation((0, 0.040, 0))), "crystal")
    return prop, 1, (7500, 2240, 840)


def scrap_lump():
    prop = Prop("scrap_lump")
    prop.put(gear(0.15, 9, 0.030, on((0, 0, 0), (0.2, 0.3, 1))), "rust")
    prop.put(gear(0.10, 8, 0.024, on((0.05, 0.04, 0.05), (1, 0.4, 0.2))), "brass")
    prop.put(ellipsoid((0, 0, 0), (0.085, 0.075, 0.080), 9, 6), "iron")
    for d in ((1, 0.5, 0.1), (-0.8, 0.7, 0.4), (0.1, -1, 0.5), (-0.4, 0.2, -1.0), (0.5, 0.6, -0.6)):
        prop.put([mk.tube(0.020, 0.0, 0.150, 6, 0.0, mk.frame((0, 0, 0), d)), mk.tube(0.034, 0.140, 0.170, 6, 0.004, mk.frame((0, 0, 0), d))], "iron", 1)
    return prop, 2, (4000, 1120, 480)


def signal_crystal():
    """Lookout's lobbed charge: crystal cluster in a brass cage."""
    prop = Prop("signal_crystal")
    prop.put(mk.lathe([(0, -0.13), (0.05, -0.12), (0.085, -0.07), (0.090, -0.04), (0.070, -0.04), (0, -0.06)], 12, UP), "brass")
    prop.put(mk.ring(0.105, 0.088, 0.03, 0.05, 14, UP), "brass", 1)
    for k in range(5):
        a = 2 * math.pi * k / 5
        d = Vector((math.cos(a), 0, math.sin(a)))
        prop.put(mk.sweep(0.009, [d * 0.080 + Vector((0, -0.05, 0)), d * 0.102 + Vector((0, 0.04, 0)), d * 0.070 + Vector((0, 0.12, 0))], 5), "brass", 1)
    prop.put(crystal_shards(1.55, Matrix.Translation((0, -0.06, 0))), "crystal")
    return prop, 3, (3000, 960, 440)


BUILDERS = {f.__name__: f for f in (junk_pile, snap_trap, scrap_lump, signal_crystal)}

if __name__ == "__main__":
    for wanted in sys.argv[1:] or BUILDERS:
        mk.new_scene(1)
        prop, tile, budgets = BUILDERS[wanted]()
        finish(prop, tile, budgets, prefix="rustjack_props", tile_pixels=512, folder_name="rustjack")
