"""Props of the Mirebound camps and abilities: the toadstool mound Mosslings sleep in, the root snare, the spore pod and
the bog-light bolt. `props.py <name>` builds one of them; they share the atlas `mirebound_props`."""
from mirebound_common import *  # noqa: F403


def toadstool(prop, base, up, height, radius, max_lod=2):
    mushroom(prop, base, up, height, radius, "root", max_lod=max_lod)


def moss_mound():
    prop = Prop("moss_mound")

    def hill(u, v, lift=0.0):
        a, r = 2 * math.pi * u, 0.95 * v * (1 + 0.10 * math.sin(3 * 2 * math.pi * u + 0.5) + 0.05 * math.sin(7 * 2 * math.pi * u))
        n = Vector((math.sin(a) * v, 1.2 - 0.5 * v, math.cos(a) * v)).normalized()
        return Vector((r * math.sin(a), 0.40 * (1 - v ** 2.2) + 0.03 * math.sin(4 * a + 6 * v), r * 0.9 * math.cos(a))) + n * lift, n

    prop.put(mat(hill, 30, 9, 0.035, 0.018), "moss")
    prop.put(sum((clump(hill(u, v, 0.035)[0], hill(u, v)[1], s) for u, v, s in ((0.05, 0.6, 0.15), (0.2, 0.75, 0.17), (0.36, 0.5, 0.14), (0.52, 0.8, 0.16), (0.68, 0.55, 0.15), (0.84, 0.72, 0.17), (0.94, 0.85, 0.12))), []), "moss_dark", 1)
    for a, bend, size in ((0.3, 0.5, 0.075), (1.5, -0.4, 0.085), (2.6, 0.6, 0.07), (3.7, -0.5, 0.085), (4.9, 0.4, 0.075), (5.7, -0.3, 0.06)):
        def at(r, y, off=0.0, a=a, bend=bend):
            q = a + bend * off
            return (r * math.sin(q), y, r * 0.9 * math.cos(q))
        prop.put(gnarled([at(0.25, 0.30), at(0.55, 0.36, 0.4), at(0.85, 0.12, 0.9), at(1.05, 0.05, 1.2), at(1.28, 0.01, 1.7)], size, 0.014, 18, 8), "bark")
    for x, z, h, r, lx, lz in ((-0.12, -0.05, 0.62, 0.34, -0.10, 0.04), (0.36, 0.14, 0.40, 0.24, 0.22, 0.10), (-0.45, 0.30, 0.28, 0.17, -0.3, 0.2), (0.10, -0.46, 0.33, 0.20, 0.05, -0.3), (0.10, 0.52, 0.16, 0.11, 0.1, 0.4),
                               (-0.62, -0.18, 0.18, 0.12, -0.4, 0.0), (0.66, -0.20, 0.17, 0.10, 0.4, -0.1)):
        toadstool(prop, (x, 0.28 if h > 0.2 else 0.17, z), (lx, 1, lz), h, r)
    for x, z, lean in ((-0.30, -0.42, -0.2), (-0.38, -0.50, 0.1), (0.52, -0.42, 0.25)):
        tip = Vector((x + lean, 1.05 + 0.3 * abs(lean), z - 0.06))
        prop.put(mk.sweep(0.009, curve([(x, 0.12, z), (x + lean * 0.3, 0.6, z - 0.02), tip], 6), 5), "reed_leaf")
        prop.put(mk.lathe([(0, 0), (0.024, 0.01), (0.024, 0.12), (0, 0.14)], 8, mk.frame(tip, (lean, 1, 0))), "cattail")
    for x, z in ((0.28, 0.42), (-0.20, 0.40), (-0.55, 0.05)):
        prop.put(ellipsoid((x, 0.33 - 0.25 * abs(x), z), (0.030, 0.036, 0.030), 8, 6), "bog_glow", 1)
    return prop, 0, (16250, 4160, 1600)


def root_snare():
    """Coiled thorny roots around a glowing bud; 0.7 m across, lies open."""
    prop = Prop("root_snare")
    for k in range(3):
        a0 = 2 * math.pi * k / 3
        coil = [((0.33 - 0.035 * j / 9) * math.sin(a0 + 0.42 * j), 0.028 + 0.012 * (j % 2), (0.33 - 0.035 * j / 9) * math.cos(a0 + 0.42 * j)) for j in range(9)]
        prop.put(gnarled(coil, 0.032, 0.010, 20, 7), "bark")
    for k in range(7):
        a = 2 * math.pi * k / 7
        d = Vector((math.sin(a), 0, math.cos(a)))
        prop.put(gnarled([d * 0.30 + Vector((0, 0.01, 0)), d * 0.36 + Vector((0, 0.10, 0)), d * 0.28 + Vector((0, 0.21, 0)), d * 0.17 + Vector((0, 0.23, 0))], 0.024, 0.003, 10, 7), "bark_pale")
        prop.put([mk.lathe([(0, -0.004), (0.010, 0.0), (0, 0.045)], 5, mk.frame(d * r + Vector((0, y, 0)), d * -0.6 + Vector((0, 0.8, 0)))) for r, y in ((0.34, 0.10), (0.31, 0.18))], "bark", 1)
    prop.put(sum((clump((0.20 * math.sin(a), 0.02, 0.20 * math.cos(a)), (0, 1, 0), 0.085) for a in (0.4, 1.9, 3.3, 4.8)), []), "moss", 1)
    for k in range(5):
        a = 2 * math.pi * k / 5
        d = Vector((math.sin(a), 0, math.cos(a)))
        prop.put(tapered([d * 0.02 + Vector((0, 0.02, 0)), d * 0.080 + Vector((0, 0.065, 0)), d * 0.055 + Vector((0, 0.135, 0))], [0.030, 0.034, 0.004], 7, 0.5), "moss_dark", 1)
    prop.put(ellipsoid((0, 0.075, 0), (0.048, 0.062, 0.048), 10, 7), "bog_glow")
    return prop, 1, (8000, 2400, 900)


def spore_pod():
    prop = Prop("spore_pod")
    rows = []
    for y, r in ((-0.15, 0.03), (-0.12, 0.09), (-0.04, 0.145), (0.05, 0.140), (0.12, 0.085), (0.155, 0.03)):
        rows.append([Vector((r * (1 + 0.11 * math.cos(6 * a)) * math.cos(a), y, r * (1 + 0.11 * math.cos(6 * a)) * math.sin(a))) for a in (2 * math.pi * k / 24 for k in range(24))])
    prop.put(loft(rows), "mushroom_cap")
    for k in range(6):
        a = 2 * math.pi * (k + 0.5) / 6
        prop.put(ellipsoid((0.125 * math.cos(a), 0.01 + 0.04 * (k % 2), 0.125 * math.sin(a)), (0.028, 0.034, 0.028), 8, 5), "bog_glow")
    prop.put(clump((0, 0.145, 0), (0, 1, 0), 0.080) + fringe([(Vector((0.07 * math.cos(a), 0.14, 0.07 * math.sin(a))), Vector((math.cos(a), 0, math.sin(a)))) for a in (2 * math.pi * k / 9 for k in range(9))], 0.16, 0.014), "moss", 1)
    prop.put(gnarled([(0, 0.14, 0), (0.03, 0.20, 0.01), (0.01, 0.27, 0.05)], 0.020, 0.006, 7, 6), "bark", 1)
    return prop, 2, (4250, 1200, 520)


def bog_light():
    """The bolt of the lantern bearers: a shard of green light in a cage of roots, flying along +Z."""
    prop = Prop("bog_light")
    prop.put(mk.lathe([(0, -0.16), (0.040, -0.06), (0.058, 0.02), (0.036, 0.10), (0, 0.19)], 6), "bog_glow")
    for k in range(3):
        a = 2 * math.pi * k / 3
        turn = [(0.066 * math.cos(a + 0.5 * j), 0.066 * math.sin(a + 0.5 * j), -0.15 + 0.045 * j) for j in range(6)]
        prop.put(gnarled(turn, 0.014, 0.004, 12, 6), "bark_pale")
        prop.put(mk.lathe([(0, -0.10), (0.012, -0.02), (0, 0.06)], 4, Matrix.Translation((0.082 * math.cos(a + 1), 0.082 * math.sin(a + 1), -0.10))), "bog_glow", 1)
    return prop, 3, (2250, 720, 360)


BUILDERS = {f.__name__: f for f in (moss_mound, root_snare, spore_pod, bog_light)}

if __name__ == "__main__":
    for wanted in sys.argv[1:] or BUILDERS:
        mk.new_scene(1)
        prop, tile, budgets = BUILDERS[wanted]()
        finish(prop, tile, budgets, prefix="mirebound_props", tile_pixels=512, folder_name="mirebound")
