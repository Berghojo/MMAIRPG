"""Zeitirrlicht (Time Wisp, level 52, common): no body, only a crystal star floating inside two broken clockwork rings
between two gilt clock-hand points. The whole relic hangs on the joint `core`."""
from chronophage_common import *  # noqa: F403

HEIGHT = 1.12


def build():
    fig = Relic("time_wisp", body_path())
    c = Vector((0, HEIGHT, 0))
    fig.joint("core", "pelvis", c)
    for name in ("orbit_y_core_1", "orbit_z_core_2", "orbit_x_core_3"):
        fig.joint(name, "core", c)
    fig.joint("float_core_1", "core", c + Vector((0, 0.33, 0)))
    fig.joint("float_core_2", "core", c - Vector((0, 0.33, 0)))
    here = Matrix.Translation(c)
    star(fig, here, (0.175, 0.205, 0.092), "core")
    fig.add(tapered([c + Vector((0, 0, -0.165)), c + Vector((0, 0, -0.04)), c + Vector((0, 0, 0.04)), c + Vector((0, 0, 0.165))], [0.002, 0.026, 0.026, 0.002], 4), "time_crystal", "core")
    for k, (x, y, z, h) in enumerate(((0.115, 0.125, 0.03, 0.030), (-0.130, 0.105, -0.05, 0.024), (0.095, -0.145, -0.04, 0.022), (-0.085, -0.135, 0.06, 0.028))):
        crystal(fig, Matrix.Translation(c + Vector((x, y, z))) @ Matrix.Rotation(0.5 * k + 0.3, 4, "Z"), (h * 0.5, h, h * 0.4), "core", max_lod=1)

    flat = here @ Matrix.Rotation(math.pi / 2, 4, "X")
    lean = here @ Matrix.Rotation(1.20, 4, "X") @ Matrix.Rotation(0.30, 4, "Y")
    for a0 in (0.10, 0.10 + TURN / 3, 0.10 + 2 * TURN / 3):
        crescent(fig, lean, 0.335, a0, a0 + 1.72, 0.050, "orbit_y_core_1", 0.024, bands=(0.22, 0.5, 0.78))
    hoop(fig, lean, 0.292, 0.0085, "orbit_y_core_1", segments=40)
    fig.add([mk.box((0.292 * math.cos(a), 0.292 * math.sin(a), 0), (0.020, 0.006, 0.013), 0.002, 1, lean @ Matrix.Rotation(0, 4, "Z")) for a in (TURN * k / 12 for k in range(12))], GILT, "orbit_y_core_1", max_lod=0)

    for a0 in (0.45, 0.45 + math.pi):
        crescent(fig, here, 0.262, a0, a0 + 2.0, 0.034, "orbit_z_core_2", 0.018, bands=(0.3, 0.7))
        for a in (a0 - 0.42, a0 + 2.42):
            d = Vector((math.cos(a), math.sin(a), 0))
            finial(fig, c + d * 0.255, d, 0.070, "orbit_z_core_2", max_lod=1)
    hoop(fig, here, 0.262, 0.0065, "orbit_z_core_2", segments=36)

    side = here @ Matrix.Rotation(math.pi / 2, 4, "Y")
    for a0 in (0.30, 0.30 + math.pi):
        crescent(fig, side, 0.395, a0, a0 + 1.15, 0.038, "orbit_x_core_3", 0.018, tip=0.070, bands=(0.35,))

    for sign, bone in ((1, "float_core_1"), (-1, "float_core_2")):
        d = Vector((0, sign, 0))
        finial(fig, c + d * 0.345, d, 0.300, bone)
        m = mk.frame(c + d * 0.350, d)
        fig.add([mk.ring(0.052, 0.020, -0.012, 0.010, 14, m), mk.ring(0.036, 0.012, -0.050, -0.034, 12, m)], GILT, bone)
        fig.add([tapered([m @ Vector((0.030 * math.cos(a), 0.030 * math.sin(a), 0.01)), m @ Vector((0.075 * math.cos(a), 0.075 * math.sin(a), -0.014)), m @ Vector((0.092 * math.cos(a), 0.092 * math.sin(a), 0.036))], [0.011, 0.010, 0.002], 6) for a in (TURN * (k + 0.5) / 4 for k in range(4))], IVORY, bone, max_lod=1)
        crystal(fig, Matrix.Translation(c + d * 0.290), (0.016, 0.034, 0.016), bone, max_lod=1)
    return fig


if __name__ == "__main__":
    mk.new_scene(1)
    done(build(), 0, (19750, 4800, 2400))
