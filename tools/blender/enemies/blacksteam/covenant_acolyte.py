"""Akolyth (Covenant Acolyte, level 32): hooded cultist with a bone plague mask, violet cowl over a grey shoulder cape,
torn black coat, wide cuffs and an arcane lantern swinging from the left hand."""
from blacksteam_common import *  # noqa: F403

GAUNT = {"chest": (0.95, 1.0, 0.95), "spine": (0.95, 1.0, 0.95)}
for arm, _ in SIDES:
    GAUNT.update({f"upperarm_{arm}": (0.90, 1.0, 0.90), f"thigh_{arm}": (0.95, 1.0, 0.95)})


def coat(fig):
    ragged = torn(0.075)
    gown(fig, "robe_black", "leather_brown", 1.03, lambda a: 0.34 + 0.05 * max(0.0, math.cos(a)), (0.34, TURN - 0.34), 0.13, 0.018, 7, 0.024, ragged, 44, 9, 0.010, 0.0065)
    axis = fig.torso()
    neck = fig.joints["neck"].y
    for s in (1, -1):
        def front(u, v, s=s):
            y = 1.02 + (neck - 0.05 - 1.02) * v
            return fig.surface(axis, y, s * (0.30 + 0.05 * math.sin(math.pi * v) + 0.62 * u), 0.020 + 0.010 * (1 - u))
        fig.add(mk.shell(front, 8, 9, 0.010), "robe_black")
        fig.add(mk.sweep(0.0085, [front(0, k / 10)[0] for k in range(11)], 6), "leather_brown", max_lod=1)
        fig.add(rivets([front(0.20, k / 5 + 0.1) for k in range(4)], 0.008), "gilt", max_lod=0)
    hips = fig.joints["pelvis"].y
    banner(fig, "violet", [(hips + 0.05, 0.052, 0.200), (hips - 0.12, 0.060, 0.222), (hips - 0.31, 0.060, 0.226)], None, lambda p: fig.coat_weights(p, hips + 0.05), teeth=0.05)


def shirt(fig):
    axis, neck = fig.torso(), fig.joints["neck"].y
    fig.add(mk.shell(lambda u, v: fig.surface(axis, 1.01 + (neck - 0.05 - 1.01) * v, (u - 0.5) * 0.84, 0.015 + 0.004 * math.sin(7 * v + 9 * u)), 8, 9, 0.006), "coat_cream")
    fig.add([mk.sweep(0.004, [fig.surface(axis, y, a, 0.025)[0] for a in (-0.16, 0.0, 0.16)], 4) for y in (1.13, 1.19, 1.25)], "leather_dark", max_lod=0)


def sleeves(fig):
    rows = bell_sleeve(fig, "robe_black", "leather_brown", 0.90, 0.088, 0.055, 0.064, 16)
    outer = [q.lerp(sum(rows[-1], Vector()) / len(rows[-1]), -0.07) for q in rows[-1]]
    inner = [q.lerp(sum(rows[-2], Vector()) / len(rows[-2]), -0.07) for q in rows[-2]]
    fig.add(loft([inner, outer]), "leather_brown", "forearm_l", mirror=True)
    d = (Vector(fig.joints["hand_l"]) - Vector(fig.joints["forearm_l"])).normalized()
    middle = sum(inner, Vector()) / len(inner)
    fig.add(rivets([(inner[k].lerp(outer[k], 0.25) + (inner[k] - middle).normalized() * 0.002, (inner[k] - middle - d * (inner[k] - middle).dot(d)).normalized()) for k in range(0, 16, 4)], 0.010), "gilt", "forearm_l", mirror=True, max_lod=1)


def hand_lantern(fig):
    down = (fig.rot["hand_l"] @ Vector((0, -1, 0))).normalized()
    grip = Vector(fig.joints["hand_l"]) + down * 0.100 + Vector((0, 0, 0.012))
    fig.add(mk.sweep(0.0075, [grip + Vector((0.026 * math.sin(a), -0.012 + 0.030 * math.cos(a), 0)) for a in (TURN * k / 14 for k in range(14))], 6, closed=True), "gilt", "hand_l")
    hook = grip + Vector((0, -0.040, 0))
    fig.joint("dangle_hand_l", "hand_l", hook)
    fig.add([mk.sweep(0.0042, [hook + Vector((0.010 * math.cos(a) * (k % 2), -0.012 - 0.022 * k + 0.015 * math.sin(a), 0.010 * math.cos(a) * ((k + 1) % 2))) for a in (TURN * j / 8 for j in range(8))], 4, closed=True) for k in range(3)], "gilt", "dangle_hand_l", max_lod=1)
    lamp(fig, Matrix.Translation(hook + Vector((0, -0.205, 0))) @ UPRIGHT, 1.42, "dangle_hand_l")


def build():
    fig = Figure("covenant_acolyte", body_path(), GAUNT)
    trousers(fig, "leather_dark", lift=0.014)
    boots(fig, "leather_brown", top=0.38, trim="gilt", cuff="leather_dark")
    jacket(fig, "robe_black", lift=0.010, sleeves=False)
    shirt(fig)
    coat(fig)
    sleeves(fig)
    gloves(fig, "leather_dark")
    belt(fig, 1.02, "leather_brown", "gilt", 0.055, 1.25)
    pouch(fig, 0.95, 0.97, "leather_brown", 1.05, "gilt")
    pouch(fig, -1.15, 0.96, "leather_dark", 0.9, "gilt")
    p, _ = fig.surface(fig.torso(), 1.0, -0.62, 0.045)
    fig.add(tapered([p, p + Vector((0, -0.05, 0.012)), p + Vector((0, -0.15, 0.012))], [0.010, 0.012, 0.024], 7, 0.6), "gilt", "pelvis", max_lod=1)
    mantle(fig, "robe_black", "leather_brown", 0.268, 0.165, 0.17, 0.42, torn(0.02))
    cowl(fig, "violet", 0.15, 1.02)
    bone_mask(fig)
    hood(fig, "robe_black", 1.06)
    hand_lantern(fig)
    return fig


if __name__ == "__main__":
    mk.new_scene(1)
    done(build(), 0, (45000, 10400, 3600))
