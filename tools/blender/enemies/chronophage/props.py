"""Chronophage props (one shared atlas): the standing rift ring wisps sleep in, a time shard, a falling clock hand, the
ward shard that circles a barrier."""
from chronophage_common import *  # noqa: F403


def time_rift():
    """A broken clock ring half sunk into the ground with a sleeping crystal."""
    prop = Prop("time_rift")
    m = Matrix.Translation((0, 0.34, 0)) @ Matrix.Rotation(0.22, 4, "Z")
    for a0 in (0.20, 2.35, 4.45):
        crescent(prop, m, 0.50, a0, a0 + 1.75, 0.075, "root", 0.045, bands=(0.25, 0.75))
    hoop(prop, m, 0.415, 0.012, "root")
    for k in range(12):
        a = TURN * k / 12
        d = m.to_3x3() @ Vector((math.cos(a), math.sin(a), 0))
        prop.put(tapered([m @ Vector((0.360 * math.cos(a), 0.360 * math.sin(a), 0)), m @ Vector((0.0, 0.0, 0)) + d * 0.405], [0.004, 0.011 if k % 3 == 0 else 0.007], 5), GILT, 1)
    crystal(prop, Matrix.Translation((0, 0.36, 0)) @ Matrix.Rotation(0.3, 4, "Z"), (0.095, 0.230, 0.080), "root")
    for x, z, h, t in ((0.42, 0.14, 0.14, 0.3), (-0.40, 0.18, 0.12, -0.4), (0.30, -0.20, 0.10, 0.5), (-0.28, -0.16, 0.15, -0.2)):
        crystal(prop, Matrix.Translation((x, h * 0.5, z)) @ Matrix.Rotation(t, 4, "Z"), (h * 0.34, h, h * 0.30), "root", "void_crystal", 5, waist=0.2, max_lod=1)
    return prop, 0, (7000, 2240, 840)


def time_shard():
    """Bolt of the wisp: a crystal splinter in a small gilt ring, flying along +Z."""
    prop = Prop("time_shard")
    crystal(prop, Matrix.Rotation(math.pi / 2, 4, "X"), (0.042, 0.200, 0.042), "root", facets=6, waist=0.3)
    prop.put([mk.ring(0.074, 0.060, -0.010, 0.010, 20), mk.ring(0.060, 0.040, 0.070, 0.082, 16)], GILT)
    prop.put([tapered([Vector((0.064 * math.cos(a), 0.064 * math.sin(a), 0.02)), Vector((0.092 * math.cos(a), 0.092 * math.sin(a), -0.03)), Vector((0.060 * math.cos(a), 0.060 * math.sin(a), -0.13))], [0.010, 0.012, 0.002], 5) for a in (TURN * k / 3 for k in range(3))], IVORY)
    return prop, 1, (1050, 448, 280)


def clock_hand():
    """A clock hand as long as a man that falls point first (+Y up)."""
    prop = Prop("clock_hand")
    prop.put(mk.blade([(0.0, -0.62), (0.075, -0.26), (0.030, -0.12), (0.030, 0.10), (0.085, 0.22), (0.030, 0.34), (0.022, 0.56), (0.0, 0.66), (-0.022, 0.56), (-0.030, 0.34), (-0.085, 0.22), (-0.030, 0.10), (-0.030, -0.12), (-0.075, -0.26)], (), 0.016, Matrix.Rotation(math.pi / 2, 4, "Y")), GILT)
    here = Matrix.Translation((0, 0.22, 0))
    prop.put(mk.ring(0.135, 0.105, -0.022, 0.022, 26, here), IVORY)
    prop.put([mk.ring(0.143, 0.128, -0.010, 0.010, 26, here), mk.ring(0.110, 0.098, -0.026, 0.026, 26, here)], GILT, 1)
    crystal(prop, here, (0.050, 0.085, 0.040), "root", "void_crystal")
    crystal(prop, Matrix.Translation((0, -0.42, 0)), (0.052, 0.245, 0.034), "root", "void_crystal", waist=0.35)
    return prop, 2, (1850, 704, 400)


def ward_shard():
    """Plate of the time shield, lying flat along +Z like the other factions' shards."""
    prop = Prop("ward_shard")
    outline = [(0.075, 0.03), (0.045, 0.140), (0.0, 0.200), (-0.045, 0.140), (-0.075, 0.03), (-0.040, -0.120), (0.0, -0.190), (0.040, -0.120)]
    prop.put(loft([[Vector((x * k, y, z * k)) for x, z in outline] for k, y in ((0.86, -0.012), (1.0, 0.0), (0.86, 0.012))]), IVORY)
    prop.put(mk.sweep(0.0080, [Vector((x * 1.01, 0, z * 1.01)) for x, z in outline], 5, closed=True), GILT)
    crystal(prop, Matrix.Rotation(math.pi / 2, 4, "X"), (0.034, 0.105, 0.024), "root")
    return prop, 3, (160, 120, 76)


BUILDERS = {f.__name__: f for f in (time_rift, time_shard, clock_hand, ward_shard)}

if __name__ == "__main__":
    for wanted in sys.argv[1:] or BUILDERS:
        mk.new_scene(1)
        prop, tile, budgets = BUILDERS[wanted]()
        finish(prop, tile, budgets, prefix="chronophage_props", tile_pixels=512, folder_name="chronophage")
