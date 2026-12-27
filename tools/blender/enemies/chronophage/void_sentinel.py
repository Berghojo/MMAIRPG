"""Leerenwaechter (Void Sentinel, level 55, specialist): a slender ivory guardian; crystal instead of a face, a turning
clock halo, crystal knees, violet silk at the hips."""
from chronophage_common import *  # noqa: F403

SLIM = {"chest": (0.90, 1.0, 0.88), "spine": (0.80, 1.02, 0.82), "pelvis": (0.84, 1, 0.86), "neck": (0.9, 1.15, 0.9)}
for arm, s in SIDES:
    SLIM.update({f"upperarm_{arm}.shift": (0.006 * s, 0.0, 0), f"upperarm_{arm}": (0.85, 1.06, 0.85), f"forearm_{arm}": (0.85, 1.08, 0.85), f"thigh_{arm}": (0.85, 1.06, 0.85), f"shin_{arm}": (0.85, 1.12, 0.85),
                 f"thigh_{arm}.shift": (-0.014 * s, 0, 0)})


def halo(fig):
    head = plated.face_centre(fig)
    c = head + Vector((0, 0.060, -0.105))
    fig.joint("orbit_z_chest_1", "chest", c)
    m = Matrix.Translation(c)
    hoop(fig, m, 0.215, 0.0085, "orbit_z_chest_1", segments=40)
    for a0 in (0.95, 0.95 + math.pi):
        crescent(fig, m, 0.215, a0, a0 + 1.25, 0.027, "orbit_z_chest_1", 0.015, bands=(0.5,))
    for a in (0.0, math.pi / 2, math.pi, -math.pi / 2):
        d = Vector((math.cos(a), math.sin(a), 0))
        finial(fig, c + d * 0.215, d, 0.125 if abs(d.x) > 0.5 else 0.085, "orbit_z_chest_1")
    fig.add([mk.box((0.200 * math.cos(a), 0.200 * math.sin(a), 0), (0.010, 0.0035, 0.006), 0.001, 1, m) for a in (TURN * (k + 0.5) / 12 for k in range(12))], GILT, "orbit_z_chest_1", max_lod=0)
    fig.add(tapered([Vector((0, fig.joints["neck"].y - 0.05, -0.055)), Vector((0, head.y - 0.03, -0.075)), Vector((0, c.y - 0.205, c.z + 0.012))], [0.016, 0.011, 0.007], 6), FRAME, "chest", max_lod=1)


def silk(fig):
    hips = fig.joints["pelvis"].y
    for side in (1, -1):
        for angle, wide, low, bone in ((1.35 * side, 0.070, 0.30, "coat_l" if side > 0 else "coat_r"), (2.45 * side, 0.080, 0.26, "coat_back")):
            turn = Matrix.Rotation(angle, 4, "Y")

            def weights(p, bone=bone):
                hang = smooth(hips + 0.02, hips - 0.16, p.y)
                return {"pelvis": 1 - hang, bone: hang}

            banner(fig, "time_silk", [(hips + 0.03, wide * 0.55, 0.115), (hips - 0.12, wide * 0.85, 0.160), (hips - 0.30, wide * 1.15, 0.195), (low + 0.12, wide * 1.30, 0.225), (low - 0.06, wide * 0.10, 0.245)], GILT, weights, teeth=0.0, turn=turn, thick=0.007, rim=0.0055)


def hips_and_legs(fig):
    hips = fig.joints["pelvis"]
    rows = [[Vector((p.x, hips.y + y, 0.015 + (p.y - hips.y - y))) for p in oval((0, hips.y + y, 0.015), w, d, d, 14, 0.9)] for y, w, d in ((0.075, 0.085, 0.070), (0.03, 0.128, 0.095), (-0.05, 0.118, 0.090), (-0.12, 0.050, 0.055))]
    fig.add(loft(rows), FRAME, "pelvis")

    def girdle(u, v):
        s = 2 * u - 1
        a = s * 1.75
        y = hips.y + 0.085 - 0.070 * v - 0.060 * (1 - abs(s)) ** 2 * (0.5 + v)
        return Vector((0.146 * math.sin(a), y, 0.015 + (0.112 + 0.026 * (1 - abs(s)) ** 2) * math.cos(a)))

    plate_on(fig, solved(girdle, hips), "pelvis", nu=18, nv=3, thick=0.012, rim=0.0075)
    crystal(fig, Matrix.Translation((0, hips.y - 0.020, 0.160)), (0.017, 0.034, 0.013), "pelvis")
    for angle, width in ((1.25, 0.074), (0.45, 0.056)):
        blade_plate(fig, "thigh_l", "shin_l", 0.00, 0.62, angle, width, 0.090, (0.62, 1.0, 0.80, 0.42, 0.03), flare=0.020, sign=angle > 1)
    blade_plate(fig, "thigh_l", "shin_l", 0.34, 0.86, 0.10, 0.044, 0.060, (0.10, 0.9, 1.0, 0.7, 0.2))
    knee = Vector(fig.joints["shin_l"])
    m = on(knee + Vector((0.004, 0.012, 0.058)), (0.10, 0, 1))
    corners = [(0.040, 0), (0, 0.076), (-0.040, 0), (0, -0.076)]
    fig.add(loft([[m @ Vector((x * k, y * k, z)) for x, y in corners] for k, z in ((1.05, -0.030), (1.05, 0.0), (0.88, 0.008))]), IVORY, "shin_l", mirror=True)
    fig.add(mk.sweep(0.0060, [m @ Vector((x, y, 0.004)) for x, y in corners], 5, closed=True), GILT, "shin_l", mirror=True)
    crystal(fig, m @ Matrix.Translation((0, 0, 0.004)), (0.027, 0.056, 0.020), "shin_l", mirror=True)
    blade_plate(fig, "shin_l", "foot_l", 0.13, 1.00, 0.05, 0.046, 0.052, (0.35, 1.0, 0.92, 0.72, 0.60), bend=0.016, ridge=0.016)
    blade_plate(fig, "shin_l", "foot_l", 0.10, 0.88, math.pi, 0.044, 0.044, (0.5, 1.0, 0.85, 0.35), bend=0.018, max_lod=1)
    plated.sabaton(fig, 0.82)


def arms(fig):
    plated.pauldron(fig, 0.72, 0.120, 0.050, 0.02, 2, guard=0.0, droop=0.11)
    blade_plate(fig, "upperarm_l", "forearm_l", 0.30, 0.86, 1.3, 0.036, 0.044, (0.5, 1.0, 0.8, 0.3))
    blade_plate(fig, "forearm_l", "hand_l", -0.12, 0.92, 1.35, 0.050, 0.050, (0.04, 0.72, 1.0, 0.82, 0.62), flare=0.030, sign=True)
    blade_plate(fig, "forearm_l", "hand_l", 0.22, 0.92, 0.0, 0.034, 0.046, (0.2, 1.0, 0.85, 0.7))
    iron_hand(fig, 0.86, 4, 0.30, 0.020)


def build():
    fig = Relic("void_sentinel", body_path(), SLIM)
    framed_limbs(fig, 0.95)
    lattice_waist(fig, 0.066, 0.052)
    front = plated.cuirass(fig, keel=0.040, gem=(0.001, 0.001))
    p, n = front(0.5, 0.46)
    star_mount(fig, p + n * 0.012, n + Vector((0, 0.05, 0)), (0.050, 0.078), "chest")
    relic_helm(fig, 0.92, 0.085, 0.035)
    halo(fig)
    arms(fig)
    hips_and_legs(fig)
    silk(fig)
    return fig


if __name__ == "__main__":
    mk.new_scene(1)
    done(build(), 1, (55000, 12800, 4400))
