"""Moorwaechter (Bog Guardian, level 18, elite): a sunken boiler golem; riveted barrel torso with a barred furnace mouth,
two stacks, one shoulder overgrown with moss and toadstools, a cask for a gauntlet, plated legs."""
from mirebound_common import *  # noqa: F403

GOLEM = {"pelvis": (1, 1, 1), "spine": (1, 1.0, 1), "chest": (1, 0.86, 1), "neck": (1, 0.5, 1)}
for arm in ("l", "r"):
    s = 1 if arm == "l" else -1
    GOLEM.update({f"thigh_{arm}": (1, 0.72, 1), f"shin_{arm}": (1, 0.78, 1), f"thigh_{arm}.shift": (0.075 * s, -0.02, 0), f"upperarm_{arm}": (1, 0.98, 1),
                  f"forearm_{arm}": (1, 1.02, 1), f"upperarm_{arm}.shift": (0.225 * s, 0.03, -0.02)})

UPRIGHT = Matrix.Rotation(-math.pi / 2, 4, "X")
SEGMENTS = 30


def barrel(fig):
    hips = fig.joints["pelvis"].y
    c = Vector((0, 0, 0.02))
    profile = ((hips + 0.05, 0.235), (hips + 0.09, 0.300), (hips + 0.17, 0.352), (hips + 0.30, 0.392), (hips + 0.42, 0.398), (hips + 0.54, 0.372), (hips + 0.64, 0.318), (hips + 0.72, 0.225), (hips + 0.755, 0.11))

    def hull(a, y, lift=0.0):
        for (ya, ra), (yb, rb) in zip(profile, profile[1:]):
            if y <= yb:
                t = max(0.0, (y - ya) / (yb - ya))
                r, slope = ra + (rb - ra) * t, (ra - rb) / (yb - ya)
                break
        else:
            r, slope = profile[-1][1], 2.0
        n = Vector((math.sin(a), slope, 0.88 * math.cos(a))).normalized()
        return c + Vector((r * math.sin(a), y, 0.88 * r * math.cos(a))) + n * lift, n

    fig.add(mk.lathe([(0, profile[0][0])] + [(r, y) for y, r in profile] + [(0, profile[-1][0] + 0.02)], SEGMENTS, Matrix.Translation(c) @ Matrix.Diagonal((1, 1, 0.88, 1)) @ UPRIGHT), "copper_aged", "chest")
    for y, lift, rad in ((hips + 0.115, 0.016, 0.022), (hips + 0.47, 0.008, 0.016), (hips + 0.645, 0.008, 0.013)):
        fig.add(mk.sweep(rad, [hull(2 * math.pi * k / SEGMENTS, y, lift * 0.4)[0] for k in range(SEGMENTS)], 7, closed=True), "copper_aged" if rad > 0.02 else "verdigris", "chest")
        fig.add(rivets([hull(2 * math.pi * (k + 0.5) / 18, y, rad * 0.9 + lift * 0.4) for k in range(18)], 0.013), "copper_aged", "chest", max_lod=0)

    def belt(u, v):
        return hull(2 * math.pi * u, hips + 0.165 + 0.070 * v, 0.010)

    fig.add(mk.shell(belt, SEGMENTS, 2, 0.022), "verdigris", "chest")
    for a in (-1.1, -0.55, 0.0, 0.55, 1.1, 2.0, 2.7, 3.6, 4.3):
        p, n = hull(a, hips + 0.20, 0.034)
        m = on(p, n)
        fig.add(mk.box((0, 0, 0), (0.034 if a else 0.060, 0.044, 0.012), 0.006, 1, m), "copper_aged", "chest")
        fig.add(mk.tube(0.015, 0.0, 0.026, 10, 0.004, m), "verdigris", "chest", max_lod=1)
    for a0, a1, y0, y1, material in ((-0.95, 0.95, 0.485, 0.63, "copper_aged"), (1.05, 2.0, 0.27, 0.46, "verdigris"), (-1.95, -1.05, 0.27, 0.46, "copper_aged"), (2.2, 3.05, 0.27, 0.62, "copper_aged"), (3.2, 4.1, 0.27, 0.62, "verdigris")):
        fig.add(mk.shell(lambda u, v, s=(a0, a1, y0, y1): hull(s[0] + (s[1] - s[0]) * u, hips + s[2] + (s[3] - s[2]) * v, 0.004), 8, 4, 0.014), material, "chest")
        fig.add(rivets([hull(a0 + (a1 - a0) * x, hips + y0 + (y1 - y0) * z, 0.018) for x in (0.07, 0.5, 0.93) for z in (0.09, 0.91)], 0.011), "copper_aged", "chest", max_lod=0)
    mouth, n = hull(0.0, hips + 0.375, 0.0)
    m = mk.frame(mouth, n)
    fig.add([mk.ring(0.150, 0.108, -0.05, 0.062, 26, m), mk.ring(0.164, 0.140, -0.05, 0.040, 26, m)], "copper_aged", "chest")
    fig.add(mk.tube(0.112, -0.03, 0.020, 20, 0, m), "bog_glow", "chest")
    fig.add([mk.box((x, 0, 0.040), (0.0095, math.sqrt(0.112 ** 2 - x * x), 0.011), 0.004, 1, m) for x in (-0.080, -0.040, 0.0, 0.040, 0.080)], "iron", "chest")
    fig.add([mk.box((0, 0.0, 0.038), (0.108, 0.0085, 0.008), 0.003, 1, m)], "iron", "chest", max_lod=1)
    fig.add(rivets([(m @ Vector((0.129 * math.cos(a), 0.129 * math.sin(a), 0.062)), n) for a in (2 * math.pi * k / 12 for k in range(12))], 0.011), "verdigris", "chest", max_lod=0)

    def brow(u, v):
        a = -0.62 + 1.24 * u
        p, q = hull(a, hips + 0.60 - 0.13 * v, 0.03 + 0.055 * v)
        return p, q

    fig.add(mk.shell(brow, 12, 4, 0.018), "copper_aged", "chest")
    fig.add(mk.sweep(0.012, [brow(k / 12, 1.0)[0] + Vector(brow(k / 12, 1.0)[1]) * 0.012 for k in range(13)], 7), "verdigris", "chest", max_lod=1)
    return hull, hips


def overgrowth(fig, hull, hips):
    """Moss over the right half of the crown and shoulder, with toadstools."""
    def carpet(u, v):
        a = -2.75 + 3.35 * u
        low = 0.40 + 0.16 * abs(math.sin(5 * u + 0.4)) + 0.10 * smooth(0.75, 1.0, u)
        return hull(a, hips + 0.752 - (0.752 - low) * v, 0.020)

    fig.add(mat(carpet, 26, 9, 0.030, 0.016), "moss", "chest")
    for v, length, dark in ((1.0, 0.25, False), (0.72, 0.17, True)):
        rim = [carpet(k / 33, v) for k in range(34)]
        rim = [(p + Vector(n) * 0.022, n) for p, n in rim if abs(math.atan2(p.x, p.z)) > 0.42 or p.y > hips + 0.56]
        fig.add(fringe(rim, length, 0.021, 3), "moss_dark" if dark else "moss", "chest", max_lod=1)
    fig.add(sum((clump(hull(a, hips + y, 0.045)[0], hull(a, hips + y)[1], s) for a, y, s in ((-1.4, 0.66, 0.11), (-2.2, 0.60, 0.10), (-0.7, 0.69, 0.09), (0.1, 0.72, 0.08), (-1.8, 0.45, 0.09))), []), "moss_dark", "chest", max_lod=1)
    p, _ = hull(-1.75, hips + 0.68, 0.0)
    mushroom(fig, p, (-0.42, 1, 0.08), 0.33, 0.185, "chest", bend=(-0.03, -0.01, 0.01))
    p, _ = hull(-0.95, hips + 0.70, 0.0)
    mushroom(fig, p, (-0.10, 1, 0.12), 0.20, 0.110, "chest", bend=(0.02, 0, 0))
    p, _ = hull(-2.5, hips + 0.64, 0.0)
    mushroom(fig, p, (-0.2, 1, -0.4), 0.17, 0.09, "chest", max_lod=1)

    shoulder = Vector(fig.joints["upperarm_r"])

    def pad(u, v):
        a, polar = 2 * math.pi * u, 0.05 + 1.55 * v
        d = Vector((math.sin(polar) * math.sin(a), math.cos(polar), math.sin(polar) * math.cos(a)))
        return shoulder + Vector((-0.035, -0.035, 0)) + Vector((d.x * 0.185, d.y * 0.165, d.z * 0.190)), d

    fig.add(mat(pad, 24, 7, 0.030, 0.015), "moss", "shoulder_r")
    for v, length, count in ((1.0, 0.28, 30), (0.80, 0.24, 24)):
        rim = [pad(k / count, v) for k in range(count)]
        fig.add(fringe([(p + n * 0.024, n) for p, n in rim if p.x < shoulder.x + 0.09], length, 0.023, count), "moss" if v == 1.0 else "moss_dark", "shoulder_r", max_lod=1 if v < 1 else 2)
    mushroom(fig, shoulder + Vector((-0.10, 0.11, 0.05)), (-0.35, 1, 0.1), 0.13, 0.095, "shoulder_r")
    mushroom(fig, shoulder + Vector((-0.02, 0.125, 0.10)), (0.0, 1, 0.3), 0.08, 0.055, "shoulder_r", max_lod=1)


def stacks(fig, hull, hips):
    for x, z, height, radius, lean in ((0.105, -0.11, 0.42, 0.062, 0.06), (0.235, -0.09, 0.33, 0.068, 0.14)):
        base = Vector((x, hips + 0.60, z))
        m = mk.frame(base, (lean, 1, -0.05))
        fig.add(mk.lathe([(0, -0.06), (radius, -0.06), (radius, height * 0.70), (radius * 0.94, height * 0.72), (radius * 0.94, height), (radius * 0.72, height), (radius * 0.72, height - 0.10), (0, height - 0.10)], 16, m), "copper_aged", "chest")
        fig.add([mk.ring(radius * 1.32, radius * 0.9, 0.10, 0.145, 16, m), mk.ring(radius * 1.22, radius * 0.9, height * 0.68, height * 0.68 + 0.030, 16, m), mk.ring(radius * 1.35, radius * 0.72, height - 0.040, height + 0.012, 16, m)], "verdigris", "chest")
        fig.add(rivets([(m @ Vector((radius * math.cos(a), radius * math.sin(a), height * 0.5)), m.to_3x3() @ Vector((math.cos(a), math.sin(a), 0))) for a in (2 * math.pi * k / 7 for k in range(7))], 0.010), "copper_aged", "chest", max_lod=0)
    pipe = curve([(0.17, hips + 0.70, -0.20), (0.16, hips + 0.84, -0.24), (0.04, hips + 0.85, -0.26), (0.02, hips + 0.70, -0.27), (0.05, hips + 0.45, -0.36)], 12)
    fig.add(tapered(pipe, [0.026] * 12, 10), "copper_aged", "chest")
    shoulder = Vector(fig.joints["upperarm_l"])
    for k, (lift, size, y) in enumerate(((0.02, 0.185, 0.075), (0.075, 0.160, -0.030))):
        m = mk.frame(shoulder + Vector((lift - 0.02, y, 0.0)), (0.62, 0.80, 0.02))

        def lame(u, v, m=m, size=size):
            a, r = math.pi * 2 * u, size * (0.02 + 0.98 * v)
            return m @ Vector((r * math.cos(a), r * 1.05 * math.sin(a), 0.075 * (1 - v * v) - 0.02 * v)), m.to_3x3() @ Vector((0.6 * v * math.cos(a), 0.6 * v * math.sin(a), 1))

        fig.add(mk.shell(lame, 18, 4, 0.016), "copper_aged" if k else "verdigris", "shoulder_l")
        fig.add(mk.sweep(0.013, [lame(j / 18, 1.0)[0] for j in range(18)], 6, closed=True), "copper_aged", "shoulder_l")
        fig.add(rivets([(lame((j + 0.5) / 9, 0.80)[0] + m.to_3x3() @ Vector((0, 0, 0.018)), m.to_3x3() @ Vector((0, 0, 1))) for j in range(9)], 0.012), "copper_aged", "shoulder_l", max_lod=0)


def arms(fig):
    ball(fig, "upperarm_l", 0.100, "iron")
    ball(fig, "forearm_l", 0.082, "iron")
    ball(fig, "hand_l", 0.062, "iron")
    limb(fig, "upperarm_l", "forearm_l", [(0, 0.08), (0.070, 0.10), (0.092, 0.24), (0.096, 0.60), (0.080, 0.86), (0, 0.88)], "copper_aged", 16)
    cuff(fig, "upperarm_l", "forearm_l", 0.30, 0.106, 0.030, "verdigris", 0.012, 16)
    cuff(fig, "upperarm_l", "forearm_l", 0.76, 0.098, 0.030, "verdigris", 0.012, 16)
    m, length = along(fig, "forearm_r", "hand_r")
    fig.add(mk.lathe([(0, 0.02), (0.110, 0.02), (0.128, 0.08), (0.140, length * 0.52), (0.130, length * 0.92), (0.112, length * 1.0), (0, length * 1.0)], 16, m), "bark", "forearm_r")
    fig.add([mk.box((0.128, 0, length * 0.5), (0.013, 0.021, length * 0.45), 0.006, 1, m @ Matrix.Rotation(a, 4, "Z")) for a in (2 * math.pi * k / 16 for k in range(16))], "bark", "forearm_r", max_lod=1)
    fig.add([mk.ring(0.152, 0.128, length * t, length * t + 0.040, 18, m) for t in (0.10, 0.72)], "copper_aged", "forearm_r")
    fig.add(rivets([(m @ Vector((0.152 * math.cos(a), 0.152 * math.sin(a), length * t + 0.02)), m.to_3x3() @ Vector((math.cos(a), math.sin(a), 0))) for t in (0.10, 0.72) for a in (2 * math.pi * k / 8 for k in range(8))], 0.011), "verdigris", "forearm_r", max_lod=0)
    fig.add(clump(m @ Vector((-0.11, 0.06, 0.04)), (-0.8, 0.8, 0.2), 0.080, 5, 0.18), "moss", "forearm_r")
    mushroom(fig, m @ Vector((-0.13, 0.04, length * 0.40)), (-1, 0.45, 0.2), 0.07, 0.075, "forearm_r")
    mushroom(fig, m @ Vector((-0.12, 0.07, length * 0.72)), (-0.8, 0.4, 0.6), 0.055, 0.055, "forearm_r", max_lod=1)
    m, length = along(fig, "forearm_l", "hand_l")
    fig.add(mk.lathe([(0, 0.02), (0.100, 0.02), (0.118, 0.06), (0.122, length * 0.45), (0.104, length * 0.90), (0, length * 0.95)], 16, m), "copper_aged", "forearm_l")
    fig.add([mk.ring(0.136, 0.110, length * t, length * t + 0.034, 18, m) for t in (0.10, 0.80)], "verdigris", "forearm_l")

    def sleeve(u, v):
        a = 2 * math.pi * u
        r = 0.128 + 0.012 * math.sin(3 * a)
        return m @ Vector((r * math.cos(a), r * math.sin(a), length * (0.08 + (0.40 + 0.14 * math.sin(2 * a + 1)) * v))), m.to_3x3() @ Vector((math.cos(a), math.sin(a), 0))

    fig.add(mat(sleeve, 20, 5, 0.024, 0.012), "moss", "forearm_l")
    fig.add(fringe([(sleeve(k / 20, 0.95)[0] + sleeve(k / 20, 0.95)[1] * 0.02, sleeve(k / 20, 0.95)[1]) for k in range(20)], 0.20, 0.019, 6), "moss_dark", "forearm_l", max_lod=1)
    mushroom(fig, m @ Vector((0.08, 0.02, 0.0)), (0.7, 1, 0.1), 0.08, 0.075, "forearm_l", max_lod=1)
    hand(fig, 1.75, 4, 0.95, 0.42, 0.021, "iron", "copper_aged")


def legs(fig):
    hips = fig.joints["pelvis"]
    rows = [[Vector((w * math.sin(a), hips.y + y, 0.02 + d * math.cos(a))) for a in (2 * math.pi * k / 18 for k in range(18))] for y, w, d in ((0.09, 0.225, 0.17), (0.02, 0.205, 0.165), (-0.06, 0.140, 0.135), (-0.13, 0.060, 0.075))]
    fig.add(loft(rows), "iron", "pelvis")
    front = on(hips + Vector((0, -0.005, 0.165)), (0, -0.18, 1))
    fig.add(mk.slab([(0.0, 0.085), (0.030, 0.075), (0.034, -0.03), (0.018, -0.135), (0.0, -0.15)], 0.098, 0.010, 1, front), "copper_aged", "pelvis")
    fig.add(rivets([(front @ Vector((x, y, 0.033)), front.to_3x3() @ Vector((0, 0, 1))) for x in (-0.075, 0.075) for y in (0.05, -0.05)], 0.012), "verdigris", "pelvis", max_lod=0)
    rim = [(Vector((x, hips.y - 0.10, 0.13)), Vector((x, 0, 1))) for x in (-0.07 + 0.0156 * k for k in range(10))]
    fig.add(fringe(rim, 0.30, 0.021, 2), "moss", weights=lambda p: fig.coat_weights(p, hips.y - 0.02), max_lod=1)
    ball(fig, "thigh_l", 0.105, "iron")
    ball(fig, "shin_l", 0.090, "iron")
    ball(fig, "foot_l", 0.070, "iron")
    limb(fig, "thigh_l", "shin_l", [(0, 0.12), (0.095, 0.14), (0.108, 0.40), (0.096, 0.84), (0, 0.86)], "copper_aged", 16)
    plate(fig, "thigh_l", "shin_l", 0.46, 0.15, (0.088, 0.100, 0.014), "verdigris", 0.118, "copper_aged")
    plate(fig, "thigh_l", "shin_l", 0.46, 1.65, (0.075, 0.090, 0.014), "copper_aged", 0.112, "verdigris", max_lod=1)
    limb(fig, "shin_l", "foot_l", [(0, 0.10), (0.092, 0.12), (0.118, 0.28), (0.128, 0.65), (0.142, 0.98), (0.10, 1.10), (0, 1.12)], "copper_aged", 16)
    for t, r in ((0.40, 0.134), (0.90, 0.152)):
        cuff(fig, "shin_l", "foot_l", t, r, 0.032, "verdigris", 0.014, 16)
    plate(fig, "shin_l", "foot_l", 0.10, 0.0, (0.100, 0.090, 0.020), "copper_aged", 0.122, "verdigris")
    plate(fig, "shin_l", "foot_l", 0.66, 0.05, (0.066, 0.060, 0.012), "verdigris", 0.142, "copper_aged", max_lod=1)
    knee = Vector(fig.joints["shin_l"])
    fig.add(clump(knee + Vector((0.055, 0.055, 0.09)), (0.4, 1, 0.5), 0.095, 6, 0.20), "moss", "shin_l", mirror=True)
    rim = [(knee + Vector((0.135 * math.sin(a), -0.02, 0.125 * math.cos(a))), Vector((math.sin(a), 0, math.cos(a)))) for a in (0.6 + 0.24 * k for k in range(16))]
    fig.add(fringe(rim, 0.26, 0.021, 7), "moss_dark", "shin_l", mirror=True, max_lod=1)
    foot = Vector(fig.joints["foot_l"])
    toes(fig, 4, 0.115, 0.046, "copper_aged", None, 0.112, 0.105)
    fig.add(mk.sweep(0.022, [Vector((foot.x + 0.142 * math.sin(a), 0.036, foot.z + 0.015 + 0.140 * math.cos(a))) for a in (2 * math.pi * k / 18 for k in range(18))], 7, closed=True), "verdigris", "foot_l", mirror=True)
    fig.add(clump(foot + Vector((0.10, 0.075, 0.03)), (0.8, 0.8, 0.3), 0.070, 4, 0.08), "moss", "foot_l", mirror=True, max_lod=1)


def build():
    fig = Figure("bog_guardian", body_path(), GOLEM)
    hull, hips = barrel(fig)
    overgrowth(fig, hull, hips)
    stacks(fig, hull, hips)
    arms(fig)
    legs(fig)
    return fig


if __name__ == "__main__":
    mk.new_scene(1)
    done(build(), 2, (62500, 14080, 5000))
