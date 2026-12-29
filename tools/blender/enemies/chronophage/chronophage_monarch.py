"""Monarch der Chronophagen (Chronophage Monarch, level 60, boss): a footless floating sovereign; crowned prow helm before a
great clock halo, engraved ivory blades sweeping from the shoulders into violet crystal, pendulum crescents at both sides."""
from chronophage_common import *  # noqa: F403
from true_form import LEFT, RIGHT, iron_gauntlet

REGAL = {"chest": (0.96, 1.05, 0.92), "spine": (0.82, 1.06, 0.84), "pelvis": (0.88, 1, 0.9), "neck": (0.9, 1.2, 0.9)}
for arm, s in SIDES:
    REGAL.update({f"upperarm_{arm}.shift": (0.022 * s, 0.0, 0), f"upperarm_{arm}": (0.9, 1.06, 0.9), f"forearm_{arm}": (0.9, 1.10, 0.9)})
VIOLET = "void_crystal"


def crown_and_halo(fig):
    head = relic_helm(fig, 1.05, 0.150, 0.045, gem=(0.030, 0.074), material=VIOLET, crest=0.060)
    for s in (1, -1):
        for path, r in (([(0.050, 0.100, 0.030), (0.088, 0.165, 0.010), (0.070, 0.245, -0.010), (0.028, 0.285, -0.015)], 0.013), ([(0.075, 0.060, 0.000), (0.140, 0.105, -0.030), (0.150, 0.190, -0.050)], 0.011)):
            fig.add(tapered(curve([head + Vector((s * x, y, z)) for x, y, z in path], 9), [r * (1 - 0.88 * (k / 8) ** 1.5) for k in range(9)], 6), GILT, "head")
    c = head + Vector((0, 0.050, -0.150))
    fig.joint("orbit_z_chest_1", "chest", c)
    m = Matrix.Translation(c)
    hoop(fig, m, 0.385, 0.022, "orbit_z_chest_1", FRAME, 44, depth=0.012)
    for r in (0.410, 0.360):
        fig.add(mk.sweep(0.0080, [c + Vector((r * math.cos(a), r * math.sin(a), 0.006)) for a in (TURN * k / 44 for k in range(44))], 5, closed=True), GILT, "orbit_z_chest_1", max_lod=2 if r > 0.4 else 1)
    for k in range(12):
        a = TURN * k / 12
        d = Vector((math.cos(a), math.sin(a), 0))
        if k % 3 == 0:
            finial(fig, c + d * 0.405, d, 0.190, "orbit_z_chest_1")
        else:
            fig.add(tapered([c + d * 0.362, c + d * 0.385 + Vector((0, 0, 0.014)), c + d * 0.408], [0.003, 0.010, 0.003], 4), GILT, "orbit_z_chest_1", max_lod=1)
            finial(fig, c + d * 0.405, d, 0.080, "orbit_z_chest_1", max_lod=0)
    fig.joint("orbit_z_chest_2", "chest", c - Vector((0, 0, 0.045)))
    back = Matrix.Translation(c - Vector((0, 0, 0.045)))
    for a0 in (0.55, 0.55 + math.pi):
        crescent(fig, back, 0.545, a0, a0 + 2.05, 0.046, "orbit_z_chest_2", 0.022, tip=0.110, gem=VIOLET, bands=(0.22, 0.45, 0.68, 0.88), steps=20)
    fig.add(tapered([Vector((0, fig.joints["neck"].y - 0.10, -0.075)), Vector((0, head.y - 0.10, -0.120)), Vector((0, c.y - 0.350, c.z + 0.010))], [0.024, 0.018, 0.012], 7), GILT, "chest")


def pendulums(fig):
    y = fig.joints["neck"].y - 0.060
    for s, name in ((1, "float_chest_1"), (-1, "float_chest_2")):
        c = Vector((s * 0.690, y, -0.020))
        fig.joint(name, "chest", c)
        m = Matrix.Translation(c) @ Matrix.Rotation(0.62, 4, "X")
        crescent(fig, m, 0.165, -0.55, math.pi + 0.55, 0.036, name, 0.022, bands=(0.12, 0.37, 0.63, 0.88), steps=20)
        top = m @ Vector((0, 0.165, 0))
        finial(fig, top + Vector((0, 0.035, 0)), (0, 1, 0), 0.190, name)
        fig.add([tapered(curve([top + Vector((0, 0.07, 0)), top + Vector((t * 0.055, 0.080, 0)), top + Vector((t * 0.050, 0.150, 0))], 6), [0.008, 0.008, 0.007, 0.006, 0.004, 0.002], 5) for t in (1, -1)], GILT, name, max_lod=1)
        fig.add(mk.lathe([(0, -0.055), (0.010, -0.050), (0.026, -0.030), (0.012, -0.010), (0.018, 0.0), (0, 0.040)], 8, Matrix.Translation(top) @ UPRIGHT), GILT, name)
        crystal(fig, Matrix.Translation(top - Vector((0, 0.175, 0))), (0.034, 0.115, 0.030), name, VIOLET, waist=0.25)


def sweeping_blades(fig):
    """The mantle: three engraved blades a side from the shoulder yoke outwards to the hem, violet silk between them."""
    neck, hips = fig.joints["neck"].y, fig.joints["pelvis"].y

    def weights(p):
        low = smooth(neck - 0.28, hips - 0.10, p.y)
        side = "coat_l" if p.x > 0 else "coat_r"
        out = smooth(0.10, 0.45, abs(p.x))
        return {"chest": 1 - low, side: low * out, "coat_back" if p.z < 0 else "coat_front": low * (1 - out)}

    yoke = neck - 0.085
    for path, widths, outward, tip, sign in (
            ([(0.185, yoke, -0.030), (0.330, yoke - 0.300, -0.030), (0.500, yoke - 0.640, 0.000), (0.640, yoke - 0.980, 0.030)], (0.030, 0.055, 0.078, 0.092, 0.080, 0.006), (0.55, 0.15, 1.0), 0.190, CLOCK_SIGN),
            ([(0.200, yoke + 0.010, -0.070), (0.400, yoke - 0.210, -0.090), (0.610, yoke - 0.460, -0.090), (0.790, yoke - 0.760, -0.080)], (0.028, 0.050, 0.070, 0.078, 0.066, 0.006), (0.60, 0.35, 1.0), 0.200, HAND_SIGN),
            ([(0.195, yoke + 0.015, -0.100), (0.400, yoke - 0.120, -0.140), (0.590, yoke - 0.270, -0.155), (0.750, yoke - 0.430, -0.160)], (0.024, 0.044, 0.056, 0.050, 0.006), (0.45, 0.75, 1.0), 0.0, None)):
        petal(fig, path, widths, outward, weights=weights, tip=tip, sign=sign, sign_at=0.66, sign_size=0.42, rim=0.0080, thick=0.011, ridge=0.016)
    petal(fig, [(0.150, yoke, -0.070), (0.260, yoke - 0.36, -0.080), (0.390, yoke - 0.74, -0.060), (0.480, yoke - 1.10, -0.040)], (0.050, 0.085, 0.110, 0.125, 0.085, 0.008), (0.45, 0.1, 1.0), "time_silk", weights=weights, rim=0.0060, thick=0.007, ridge=0.0, folds=0.010)
    for x0, x1, x2, low in ((0.060, 0.120, 0.150, 1.22), (0.130, 0.300, 0.420, 1.12)):
        petal(fig, [(x0, yoke + 0.02, -0.120), (x0 + 0.05, yoke - 0.40, -0.190), (x1, yoke - 0.80, -0.240), (x2, yoke - low, -0.270)], (0.060, 0.090, 0.115, 0.125, 0.080, 0.008), (0.25 if x0 > 0.1 else 0.0, 0.1, -1.0), "time_silk" if x0 > 0.1 else IVORY, weights=weights, sign=CLOCK_SIGN if x0 < 0.1 else None, rim=0.0070, thick=0.009, ridge=0.010, folds=0.006 if x0 > 0.1 else 0.0)


def skirt_of_blades(fig):
    hips = fig.joints["pelvis"].y

    def hanging(p):
        k = smooth(hips + 0.02, hips - 0.25, p.y)
        side = smooth(0.08, 0.26, abs(p.x))
        return {"pelvis": 1 - k, "coat_l" if p.x > 0 else "coat_r": k * side, "coat_front" if p.z > 0 else "coat_back": k * (1 - side)}

    rows = [[Vector((p.x, y, 0.010 + (p.y - y))) for p in oval((0, y, 0.010), w, d, d, 20, 0.95)] for y, w, d in ((hips + 0.10, 0.092, 0.075), (hips + 0.02, 0.128, 0.098), (hips - 0.20, 0.150, 0.115), (hips - 0.50, 0.175, 0.135), (hips - 0.74, 0.185, 0.145))]
    rows.append([Vector((p.x * 0.90, p.y + 0.06, 0.010 + (p.z - 0.010) * 0.90)) for p in rows[-1]])
    fig.add(loft(rows), FRAME, weights=hanging)
    petal(fig, [(0, hips + 0.060, 0.135), (0, hips - 0.20, 0.175), (0, hips - 0.52, 0.215), (0, hips - 0.84, 0.225)], (0.040, 0.070, 0.088, 0.100, 0.088, 0.004), (0, 0, 1), weights=hanging, rim=0.0090, thick=0.012, ridge=0.018, sign=CLOCK_SIGN, sign_at=0.64, sign_size=0.52, mirror=False)
    petal(fig, [(0.075, hips + 0.07, 0.110), (0.155, hips - 0.10, 0.150), (0.265, hips - 0.28, 0.150), (0.375, hips - 0.42, 0.130)], (0.045, 0.080, 0.090, 0.070, 0.004), (0.55, 0.2, 1.0), weights=hanging, rim=0.0085, thick=0.012, ridge=0.018, sign=HAND_SIGN, sign_at=0.45, sign_size=0.36)
    petal(fig, [(0.080, hips + 0.05, 0.090), (0.140, hips - 0.24, 0.150), (0.215, hips - 0.52, 0.175), (0.290, hips - 0.80, 0.185)], (0.040, 0.066, 0.084, 0.086, 0.004), (0.35, 0.05, 1.0), "time_silk", weights=hanging, rim=0.0065, thick=0.007, ridge=0.0, folds=0.008)
    petal(fig, [(0.045, hips + 0.04, 0.100), (0.090, hips - 0.30, 0.150), (0.120, hips - 0.82, 0.180)], (0.030, 0.052, 0.062, 0.060, 0.056), (0.2, 0.0, 1.0), FRAME, weights=hanging, rim=0.0065, thick=0.007, ridge=0.0, folds=0.008, max_lod=1)
    for x, a in ((0.120, (0.9, 0.0, -0.35)), (0.050, (0.2, 0.0, -1.0))):
        z = 0.0 if x > 0.1 else -0.10
        petal(fig, [(x, hips + 0.05, z - 0.02), (x * 1.55, hips - 0.30, z * 1.45 - 0.04), (x * 2.0, hips - 0.78, z * 1.8 - 0.06)], (0.050, 0.080, 0.095, 0.070, 0.004), a, "time_silk" if x > 0.1 else IVORY, weights=hanging, rim=0.0070, thick=0.009, ridge=0.006, folds=0.005)

    def girdle(u, v):
        s = 2 * u - 1
        a = s * 2.2
        y = hips + 0.120 - 0.060 * v - 0.085 * (1 - abs(s)) ** 1.8 * (0.35 + v) + 0.040 * abs(s) ** 2
        return Vector((0.140 * math.sin(a), y, 0.012 + (0.112 + 0.034 * (1 - abs(s)) ** 2) * math.cos(a)))

    plate_on(fig, solved(girdle, (0, hips + 0.05, 0.01)), "pelvis", nu=24, nv=3, thick=0.013, rim=0.0085)
    fig.joint("float_pelvis_1", "pelvis", Vector((0, hips - 0.80, 0.01)))
    crystal(fig, Matrix.Translation((0, hips - 0.800, 0.010)), (0.044, 0.145, 0.040), "float_pelvis_1", VIOLET, 6, waist=0.35)
    fig.add(mk.ring(0.052, 0.034, -0.012, 0.012, 14, Matrix.Translation((0, hips - 0.750, 0.010)) @ UPRIGHT), GILT, "float_pelvis_1", max_lod=1)


def build():
    fig = Relic("chronophage_monarch", body_path(), REGAL)
    framed_limbs(fig, 1.0, legs=False)
    lattice_waist(fig, 0.068, 0.054)
    front = plated.cuirass(fig, keel=0.044, gem=(0.001, 0.001))
    p, n = front(0.5, 0.42)
    star_mount(fig, p + n * 0.014, n + Vector((0, 0.05, 0)), (0.064, 0.096), "chest", VIOLET)
    crown_and_halo(fig)
    plated.pauldron(fig, 0.95, 0.170, 0.100, 0.07, 2, guard=0.10, droop=0.06)
    blade_plate(fig, "upperarm_l", "forearm_l", 0.30, 0.88, 1.3, 0.038, 0.046, (0.5, 1.0, 0.8, 0.3))
    blade_plate(fig, "forearm_l", "hand_l", -0.18, 0.95, 1.35, 0.052, 0.052, (0.04, 0.60, 1.0, 0.85, 0.62), flare=0.040)
    blade_plate(fig, "forearm_l", "hand_l", 0.20, 0.95, 0.0, 0.036, 0.046, (0.2, 1.0, 0.85, 0.7))
    for side in (LEFT, RIGHT):
        iron_gauntlet(fig, 0.205, [0.20, 0.24, 0.32, 0.42], IVORY, GILT, FRAME, side, 0.06, 0.15, 1.0)
    sweeping_blades(fig)
    skirt_of_blades(fig)
    pendulums(fig)
    return fig


if __name__ == "__main__":
    mk.new_scene(1)
    done(build(), 3, (30000, 10500, 3000))
