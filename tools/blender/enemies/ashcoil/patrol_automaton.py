"""Patrouillenautomat (Patrol Automaton, level 25, specialist): a slim iron watchman; dome helmet with one glowing eye,
round furnace in the chest, valve wheels on the shoulders, an exhaust behind the right shoulder."""
from ashcoil_common import *  # noqa: F403

SLIM = {"chest": (1, 0.96, 1), "neck": (1, 0.7, 1)}
for arm, s in SIDES:
    SLIM.update({f"upperarm_{arm}.shift": (0.045 * s, 0.02, -0.03), f"thigh_{arm}.shift": (0.012 * s, 0, 0), f"thigh_{arm}": (1, 1.04, 1), f"shin_{arm}": (1, 1.05, 1)})


def torso(fig):
    hips, chest = fig.joints["pelvis"].y, fig.joints["chest"].y
    hull = Hull((0, 0, 0.025), ((chest + 0.00, 0.105), (chest + 0.035, 0.150), (chest + 0.10, 0.190), (chest + 0.19, 0.212), (chest + 0.27, 0.205), (chest + 0.33, 0.165), (chest + 0.36, 0.115)), 0.80, 26)
    hull.body(fig, "gunmetal", "chest")
    hull.hoop(fig, chest + 0.045, 0.013, "bronze", "chest", 14)
    for s in (1, -1):
        hull.patch(fig, s * 0.62, s * 1.45, chest + 0.075, chest + 0.300, "gunmetal", "chest", 0.006, 0.014, "bronze")
        hull.patch(fig, s * 1.75, s * 2.95, chest + 0.075, chest + 0.300, "gunmetal", "chest", 0.004, 0.012, "bronze", max_lod=1)
    p, n = hull.at(0.0, chest + 0.175)
    round_furnace(fig, mk.frame(p + n * 0.010, (0, 0.02, 1)), 0.092, "chest", 4)
    fig.add([mk.box((s * 0.155, chest + 0.325, 0.095), (0.030, 0.016, 0.034), 0.006, 1) for s in (1, -1)], "bronze_red", "chest", max_lod=1)
    fig.add(mk.lathe([(0, 0), (0.060, 0), (0.068, 0.03), (0.052, 0.06), (0.066, 0.09), (0.054, 0.12), (0.075, 0.16), (0, 0.16)], 14, Matrix.Translation((0, hips + 0.045, 0.02)) @ UPRIGHT), "iron_pale", "spine")
    fig.add([tapered(curve([(s * 0.075, hips + 0.05, 0.05), (s * 0.108, hips + 0.12, 0.055), (s * 0.095, chest + 0.03, 0.07)], 8), [0.013] * 8, 7) for s in (1, -1)], "bronze", "spine", max_lod=1)


def collar_and_head(fig):
    neck, head = fig.joints["neck"], fig.joints["head"]
    base = Vector((0, neck.y - 0.035, 0.035))
    for y, r, thick, material in ((0.0, 0.150, 0.026, "gunmetal"), (0.040, 0.138, 0.014, "bronze_red")):
        path = [base + Vector((r * math.sin(a), y + 0.018 * -math.cos(a), r * 0.86 * math.cos(a))) for a in (TURN * k / 24 for k in range(24))]
        fig.add(mk.sweep(thick, path, 8, closed=True), material, "chest")
    fig.add(rivets([(base + Vector((0.164 * math.sin(a), 0.004 - 0.018 * math.cos(a), 0.141 * math.cos(a))), Vector((math.sin(a), 0.4, math.cos(a)))) for a in (TURN * k / 12 for k in range(12))], 0.010), "bronze", "chest", max_lod=0)
    fig.add(mk.lathe([(0, 0), (0.048, 0), (0.040, 0.03), (0.050, 0.05), (0.038, 0.08), (0, 0.085)], 12, Matrix.Translation((0, neck.y - 0.01, 0.045)) @ UPRIGHT), "iron_pale", "neck")
    c = Vector((0, head.y + 0.095, 0.070))
    up = Matrix.Translation(c) @ UPRIGHT
    fig.add(mk.lathe([(0, -0.078), (0.060, -0.074), (0.082, -0.050), (0.088, -0.005), (0.084, 0.035), (0.066, 0.070), (0.036, 0.092), (0, 0.098)], 20, up), "gunmetal", "head")
    fig.add([mk.ring(0.094, 0.07, -0.050, -0.032, 20, up), mk.ring(0.090, 0.07, 0.036, 0.048, 20, up)], "bronze", "head", max_lod=1)
    eye = mk.frame(c + Vector((0.012, 0.010, 0.070)), (0.06, 0.02, 1))
    fig.add([mk.ring(0.062, 0.043, -0.02, 0.034, 18, eye), mk.ring(0.070, 0.050, -0.02, 0.012, 18, eye)], "bronze", "head")
    fig.add(mk.lathe([(0, -0.02), (0.044, -0.02), (0.044, 0.012), (0.030, 0.026), (0, 0.032)], 16, eye), "furnace", "head")
    fig.add([mk.box((0, -0.054, 0.004), (0.036, 0.012, 0.018), 0.004, 1, eye), mk.box((0, 0, 0.003), (0.012, 0.030, 0.030), 0.005, 1, Matrix.Translation(c + Vector((0.088, 0.0, 0.0))))], "bronze", "head", max_lod=1)
    fig.add(tapered([c + Vector((-0.030, 0.085, 0)), c + Vector((-0.032, 0.150, -0.002)), c + Vector((-0.034, 0.235, -0.004))], [0.008, 0.005, 0.002], 6), "iron_pale", "head")
    fig.add([ellipsoid(c + Vector((-0.032, 0.135, -0.002)), (0.009,) * 3, 7, 5), mk.tube(0.016, 0, 0.018, 8, 0.003, mk.frame(c + Vector((-0.030, 0.082, 0)), (0, 1, 0)))], "bronze", "head", max_lod=1)
    pipe = curve([(-0.13, neck.y - 0.12, -0.12), (-0.15, neck.y - 0.02, -0.17), (-0.155, neck.y + 0.12, -0.175), (-0.155, neck.y + 0.24, -0.175)], 12)
    fig.add(tapered(pipe, [0.036] * 12, 12), "gunmetal", "chest")
    m = mk.frame((-0.155, neck.y + 0.235, -0.175), (0, 1, 0))
    fig.add([mk.ring(0.052, 0.022, 0.0, 0.030, 14, m), mk.ring(0.046, 0.03, -0.11, -0.090, 14, m), mk.ring(0.046, 0.03, -0.24, -0.220, 14, m)], "bronze", "chest")
    fig.add(mk.tube(0.030, 0.0, 0.012, 10, 0, m), "furnace", "chest", max_lod=1)


def arms(fig):
    shoulder = Vector(fig.joints["upperarm_l"])
    ball(fig, "upperarm_l", 0.066, "iron_pale")
    lame(fig, bowl(shoulder + Vector((0.000, 0.000, 0.0)), (0.120, 0.115, 0.118), -0.35, math.pi + 0.35, 0.10, 1.30), "gunmetal", "shoulder_l", "bronze", 0.016, 14, 5, True, mirror=True, rim=0.010)
    lame(fig, bowl(shoulder + Vector((0.026, -0.052, 0.0)), (0.115, 0.115, 0.112), -0.15, math.pi + 0.15, 0.75, 1.62), "gunmetal", "upperarm_l", "bronze", 0.012, 12, 3, True, mirror=True)
    valve(fig, shoulder + Vector((-0.015, 0.195, -0.020)), (0.42, 1, 0.42), 0.082, "shoulder_l", True)
    limb(fig, "upperarm_l", "forearm_l", [(0, 0.10), (0.040, 0.12), (0.050, 0.35), (0.046, 0.80), (0, 0.85)], "gunmetal", 14)
    cuff(fig, "upperarm_l", "forearm_l", 0.76, 0.056, 0.020, "bronze", 0.010)
    ball(fig, "forearm_l", 0.052, "iron_pale")
    m, length = gauntlet(fig, "forearm_l", "hand_l", 0.062, 0.076, 0.14, 0.94, True, (0.08, 0.92), 0.026)
    for a, w in ((1.57, 0.042), (0.35, 0.034)):
        axis = Matrix.Rotation(a, 4, "Z")
        fig.add(mk.box((0.080, 0, length * 0.53), (0.010, w, length * 0.30), 0.006, 1, m @ axis), "iron_pale", "forearm_l", mirror=True, max_lod=1)
        fig.add([mk.box((0.086, 0, length * t), (0.012, w + 0.006, 0.012), 0.004, 1, m @ axis) for t in (0.26, 0.80)], "bronze", "forearm_l", mirror=True, max_lod=1)
    ball(fig, "hand_l", 0.040, "iron_pale", max_lod=1)
    iron_hand(fig, 1.10, 4, 0.32)


def hips_and_legs(fig):
    hips = fig.joints["pelvis"]
    rows = [oval((0, hips.y + y, 0.02), w, d, d, 18, 0.85) for y, w, d in ((0.07, 0.125, 0.100), (0.04, 0.165, 0.128), (-0.02, 0.160, 0.124), (-0.08, 0.100, 0.095), (-0.13, 0.050, 0.060))]
    rows = [[Vector((p.x, hips.y + y, 0.02 + (p.y - hips.y - y))) for p in row] for row, y in zip(rows, (0.07, 0.04, -0.02, -0.08, -0.13))]
    fig.add(loft(rows), "gunmetal", "pelvis")
    belt = [Vector((0.176 * math.sin(a), hips.y + 0.030, 0.02 + 0.140 * math.cos(a))) for a in (TURN * k / 24 for k in range(24))]
    fig.add(mk.sweep(0.019, belt, 7, closed=True), "bronze", "pelvis")
    fig.add([mk.box((0, 0, 0), (0.020, 0.030, 0.011), 0.005, 1, on((0.182 * math.sin(a), hips.y + 0.03, 0.02 + 0.146 * math.cos(a)), (math.sin(a), 0, math.cos(a)))) for a in (0.75, -0.75, 1.5, -1.5, 2.4, -2.4)], "bronze_red", "pelvis", max_lod=1)
    buckle(fig, (0, hips.y + 0.025, 0.172), (0, 0, 1), 0.048)
    fig.add(mk.slab([(0.0, 0.0), (0.022, -0.01), (0.026, -0.10), (0.0, -0.16)], 0.050, 0.008, 1, Matrix.Translation((0, hips.y - 0.02, 0.125))), "gunmetal", "pelvis")
    ball(fig, "thigh_l", 0.068, "iron_pale")
    limb(fig, "thigh_l", "shin_l", [(0, 0.06), (0.046, 0.08), (0.056, 0.30), (0.048, 0.85), (0, 0.90)], "gunmetal", 14)
    plate(fig, "thigh_l", "shin_l", 0.40, 0.15, (0.058, 0.135, 0.022), "gunmetal", 0.056, "bronze")
    plate(fig, "thigh_l", "shin_l", 0.40, 1.60, (0.048, 0.125, 0.020), "gunmetal", 0.058, "bronze", max_lod=1)
    ball(fig, "shin_l", 0.056, "iron_pale")
    plate(fig, "thigh_l", "shin_l", 0.42, math.pi, (0.046, 0.110, 0.012), "gunmetal", 0.052, "bronze", max_lod=1)
    plate(fig, "shin_l", "foot_l", 0.44, math.pi, (0.044, 0.120, 0.012), "gunmetal", 0.066, "bronze", max_lod=1)
    plate(fig, "shin_l", "foot_l", 0.02, 0.0, (0.052, 0.062, 0.024), "bronze_red", 0.066, "bronze")
    limb(fig, "shin_l", "foot_l", [(0, 0.08), (0.048, 0.10), (0.066, 0.30), (0.060, 0.70), (0.070, 0.93), (0, 0.97)], "gunmetal", 14)
    plate(fig, "shin_l", "foot_l", 0.48, 0.0, (0.044, 0.110, 0.012), "bronze_red", 0.068, "bronze", max_lod=1)
    cuff(fig, "shin_l", "foot_l", 0.86, 0.078, 0.034, "bronze", 0.012)
    boot(fig, 0.068, 0.27, 0.080, 3)


def build():
    fig = Figure("patrol_automaton", body_path(), SLIM)
    torso(fig)
    collar_and_head(fig)
    arms(fig)
    hips_and_legs(fig)
    return fig


if __name__ == "__main__":
    mk.new_scene(1)
    done(build(), 1, (45000, 10400, 4000))
