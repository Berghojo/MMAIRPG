"""Entergardist (Skybrass Boarding Guard, level 48, elite): bearded giant in a navy coat under ivory shoulder and skirt
plates, a violet tabard, and a steam engine on the back that drives the oversized brass gauntlet on the right arm."""
from skybrass_common import *  # noqa: F403
from ashcoil_common import Hull  # noqa: E402

GIANT = {"chest": (1.30, 1.02, 1.26), "spine": (1.26, 1.0, 1.26), "pelvis": (1.16, 1.0, 1.14), "neck": (1.20, 0.85, 1.18), "upperarm_l": (1.25, 1.02, 1.25), "forearm_l": (1.30, 1.02, 1.30),
         "hand_l": (1.20, 1.08, 1.20), "upperarm_r": (1.40, 1.04, 1.40), "forearm_r": (1.45, 1.06, 1.45), "hand_r": (1.45, 1.25, 1.45), "upperarm_l.shift": (0.050, 0.008, 0), "upperarm_r.shift": (-0.062, 0.010, 0)}
for leg, sign in SIDES:
    GIANT.update({f"thigh_{leg}": (1.15, 0.97, 1.15), f"shin_{leg}": (1.18, 0.98, 1.18), f"foot_{leg}": (1.15, 1.0, 1.10), f"thigh_{leg}.shift": (0.035 * sign, 0, 0)})


def engine(fig):
    """Upright boiler with funnel behind the right shoulder, pump cylinders below, pipes over the shoulder."""
    c = Vector(fig.joints["chest"])
    base = Vector((-0.120, c.y + 0.02, c.z - 0.275))
    m = Matrix.Translation(base) @ UPRIGHT
    fig.add(mk.lathe([(0, -0.10), (0.080, -0.095), (0.118, -0.060), (0.126, 0.0), (0.126, 0.30), (0.110, 0.36), (0.070, 0.395), (0, 0.40)], 20, m), "bronze", "chest")
    fig.add([mk.ring(0.136, 0.120, z, z + 0.024, 20, m) for z in (-0.01, 0.14, 0.28)], GOLD, "chest")
    fig.add([mk.lathe([(0, 0.38), (0.062, 0.38), (0.062, 0.50), (0.082, 0.515), (0.082, 0.545), (0.060, 0.555), (0.052, 0.60), (0.066, 0.62), (0.066, 0.645), (0.046, 0.645), (0.046, 0.56), (0, 0.55)], 16, m)], GOLD, "chest")
    fig.add(rivets([(base + Vector((0.128 * math.sin(a), y, 0.128 * math.cos(a))), Vector((math.sin(a), 0, math.cos(a)))) for y in (0.06, 0.22) for a in (TURN * k / 9 for k in range(9)) if math.cos(a) < 0.4], 0.009), GOLD, "chest", max_lod=0)
    gauge = on(base + Vector((-0.070, 0.09, -0.108)), (-0.5, 0.1, -0.86))
    fig.add(mk.ring(0.036, 0.026, -0.008, 0.014, 14, gauge), GOLD, "chest", max_lod=1)
    fig.add(dome(0.028, 0.006, 12, 2, gauge), "sky_orb", "chest")
    for k, (x, y, r, h) in enumerate(((-0.275, 0.02, 0.046, 0.24), (-0.262, -0.24, 0.052, 0.20))):
        p = Matrix.Translation(Vector((x, c.y + y, c.z - 0.225))) @ UPRIGHT
        fig.add(mk.lathe([(0, 0), (r * 0.8, 0), (r, 0.018), (r, h - 0.018), (r * 0.7, h), (0, h)], 14, p), "bronze", "chest")
        fig.add([mk.ring(r * 1.14, r * 0.9, z, z + 0.020, 14, p) for z in (0.02, h - 0.045)], GOLD, "chest", max_lod=1)
        fig.add(mk.sweep(0.016, [Vector((x, c.y + y + h - 0.01, c.z - 0.225)), Vector((x + 0.02, c.y + y + h + 0.045, c.z - 0.235)), base + Vector((-0.09, y + h * 0.7, 0))], 7), GOLD, "chest", max_lod=1)
    knob = Vector((-0.300, c.y + 0.37, c.z - 0.215))
    fig.add(mk.sweep(0.026, [base + Vector((-0.06, 0.30, 0.02)), Vector((-0.235, c.y + 0.35, c.z - 0.24)), knob], 9), GOLD, "chest")
    fig.add(ellipsoid(knob, (0.058, 0.058, 0.058), 14, 9), GOLD, "chest")
    fig.add(mk.sweep(0.019, [knob, Vector((-0.330, c.y + 0.24, c.z - 0.17)), Vector((-0.335, c.y + 0.11, c.z - 0.15)), Vector((-0.285, c.y + 0.05, c.z - 0.19))], 8), "leather_dark", "chest", max_lod=1)
    left = Vector((0.115, c.y - 0.03, c.z - 0.255))
    n = Matrix.Translation(left) @ UPRIGHT
    fig.add(mk.lathe([(0, -0.02), (0.060, -0.01), (0.070, 0.02), (0.070, 0.23), (0.045, 0.265), (0, 0.27)], 14, n), "bronze", "chest")
    fig.add([mk.ring(0.078, 0.064, z, z + 0.018, 14, n) for z in (0.03, 0.19)], GOLD, "chest", max_lod=1)
    fig.add(mk.box((0, c.y + 0.10, c.z - 0.170), (0.17, 0.19, 0.020), 0.008, 1), "leather_dark", "chest", max_lod=1)


def gauntlet(fig, side, size, engine_arm):
    """Barrel-shaped plate forearm: ivory cuff, brass hoops, for the engine arm pistons and a pressure window."""
    s = 1 if side == "l" else -1
    a, b = Vector(fig.joints[f"forearm_{side}"]), Vector(fig.joints[f"hand_{side}"])
    length = (b - a).length
    m = mk.frame(a, b - a)
    r = 0.074 * size
    bone = f"forearm_{side}"
    fig.add(mk.lathe([(0, 0.02 * length), (r * 0.92, 0.03 * length), (r * 1.12, 0.20 * length), (r * 1.10, 0.52 * length), (r * 1.22, 0.60 * length), (r * 1.30, 0.94 * length), (r * 1.08, 0.94 * length), (0, 0.75 * length)], 20, m), "bronze", bone)
    fig.add(mk.ring(r * 1.36, r * 1.10, 0.62 * length, 0.89 * length, 20, m), "ivory_enamel", bone)
    fig.add([mk.ring(r * k, r * 0.9, (t - 0.030) * length, (t + 0.030) * length, 20, m) for t, k in ((0.10, 1.10), (0.35, 1.22), (0.61, 1.44), (0.91, 1.44))], GOLD, bone)
    fig.add(mk.tube(r * 0.80, -r * 0.98, r * 0.98, 16, 0.010, mk.frame(a, (1, 0, 0.15))), "bronze", bone)
    fig.add(gear(r * 0.72, 11, 0.010, on(a + Vector((s * r * 1.02, 0, 0)), (s, 0, 0.15))), GOLD, bone, max_lod=1)
    if not engine_arm:
        return
    d = (b - a).normalized()
    for ang in (0.6, 2.2, 3.8):
        out = m.to_3x3() @ Vector((math.cos(ang), math.sin(ang), 0))
        fig.add(mk.sweep(0.016, [a + out * r * 1.25 + d * 0.02, a + out * r * 1.42 + d * 0.60 * length], 7), "steel_trim", bone, max_lod=1)
        fig.add(mk.sweep(0.024, [a + out * r * 1.26 + d * 0.10 * length, a + out * r * 1.32 + d * 0.34 * length], 8), GOLD, bone, max_lod=1)
    window = on(a + Vector((-r * 1.12, 0, 0.02)) + d * 0.46 * length, (-1, 0, 0.35), -d)
    fig.add(mk.box((0, 0, 0), (0.030, 0.034, 0.012), 0.004, 1, window), "sky_orb", bone)
    fig.add([mk.box((0, y, 0.008), (0.036, 0.0055, 0.010), 0.002, 1, window) for y in (-0.036, 0.0, 0.036)], GOLD, bone, max_lod=1)
    hand, down = b, (fig.rot["hand_r"] @ Vector((0, -1, 0))).normalized()
    out = Vector((-1, 0.25, 0)).normalized()
    plate = on(hand + down * 0.075 + out * 0.050, out, -down)
    fig.add(mk.box((0, 0, 0), (0.076, 0.058, 0.016), 0.009, 1, plate), "bronze", "hand_r")
    fig.add([mk.box((x, -0.080, 0.004), (0.0160, 0.026, 0.016), 0.007, 1, plate) for x in (-0.056, -0.019, 0.019, 0.056)], GOLD, "hand_r", max_lod=1)


def build():
    fig = Figure("boarding_guard", body_path(), GIANT)
    human_head(fig)
    hair_cap(fig, "hair_dark", 0.007)
    beard(fig, "hair_dark", length=0.040, width=1.1)
    hips, neck = fig.joints["pelvis"].y, fig.joints["neck"].y
    trousers(fig, "cloth_black", lift=0.013)
    jacket(fig, "navy", lift=0.013, sleeve_end=0.6)
    boots(fig, "leather_dark", top=0.42, trim=GOLD, cuff="leather_brown", cap="bronze", size=1.16)
    greaves(fig, 1.18, cop="bronze")
    axis = fig.torso()

    def breast(u, v):
        s = 2 * u - 1
        top, low = neck - 0.070 - 0.030 * (1 - abs(s)), fig.joints["spine"].y + 0.10 + 0.05 * abs(s)
        p, d = fig.surface(axis, top + (low - top) * v, s * 1.30, 0.020)
        return p + d * 0.020 * (1 - abs(s)) * math.sin(math.pi * v)

    plate_on(fig, solved(breast, Vector((0, 1.25, axis[0].z))), "chest", "navy", GOLD, 0.013, 20, 8, 0.0085)
    waist = fig.joints["spine"].y
    torso_strap(fig, [(waist + 0.02, -1.0), (waist + 0.16, -0.40), (waist + 0.30, 0.25), (neck - 0.05, 0.80)], "leather_brown", 0.045, 0.044)
    torso_strap(fig, [(waist + 0.02, 1.0), (waist + 0.16, 0.45), (waist + 0.30, -0.20), (neck - 0.05, -0.80)], "leather_brown", 0.038, 0.038)
    for a, b in ((0.52, 1.75), (TURN - 1.75, TURN - 0.52)):
        cut = lambda i: 0.10 * abs(i / 14 - 0.5)  # noqa: E731
        gown(fig, "ivory_enamel", GOLD, hips + 0.03, lambda t: 0.44, (a, b), 0.22, 0.034, 5, 0.008, cut, 14, 8, 0.013, 0.010)
    gown(fig, "navy", GOLD, hips + 0.04, lambda a: 0.40, (1.70, TURN - 1.70), 0.18, 0.024, 7, 0.016, None, 26, 8, 0.011, 0.008)
    for a, b in ((0.60, 1.55), (TURN - 1.55, TURN - 0.60)):
        gown(fig, "navy", GOLD, hips + 0.05, lambda t: 0.70, (a, b), 0.16, 0.050, 3, 0.004, None, 10, 4, 0.012, 0.0085, max_lod=1)
    weights = lambda p: fig.coat_weights(p, hips + 0.05)  # noqa: E731
    front = fig.surface(axis, hips - 0.02, 0.0, 0.0)[0].z
    banner(fig, "violet", [(hips + 0.05, 0.095, front + 0.030), (hips - 0.16, 0.102, front + 0.060), (hips - 0.42, 0.105, front + 0.074)], GOLD, weights, teeth=0.0, rim=0.009)
    ship_wheel(fig, Matrix.Translation((0, hips - 0.20, front + 0.080)) @ Matrix.Rotation(-0.08, 4, "X"), 0.046, GOLD, None, weights=weights)
    belt(fig, hips + 0.085, "leather_brown", GOLD, 0.078, 1.9, 0.034)
    pouch(fig, 1.05, hips + 0.02, "leather_brown", 1.35, GOLD)
    pouch(fig, -1.05, hips + 0.02, "leather_brown", 1.35, GOLD)
    round_pauldron(fig, 1.42, side="r", emblem="navy", layers=2)
    round_pauldron(fig, 1.12, side="l", emblem=None, layers=2)
    gauntlet(fig, "r", 1.42, True)
    gauntlet(fig, "l", 1.16, False)
    gloves(fig, "leather_dark", lift=0.007)
    cowl(fig, "sail_white", 0.12, 1.16)
    aviator_hood(fig, "leather_brown")
    goggles(fig, on_brow=True)
    engine(fig)
    return fig


if __name__ == "__main__":
    mk.new_scene(1)
    done(build(), 2, (62500, 14080, 5000))
