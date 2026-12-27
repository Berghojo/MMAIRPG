"""Matrose (Skybrass Deckhand, level 42): short navy jacket over an open cream shirt, red neckerchief, flying cap with
goggles, baggy trousers gathered below the knee and a coil of boarding rope with a brass grapnel in the right hand."""
from skybrass_common import *  # noqa: F403

LEAN = {"chest": (0.93, 1.0, 0.94), "spine": (0.94, 1.0, 0.95), "upperarm_l": (0.90, 1.0, 0.90), "upperarm_r": (0.90, 1.0, 0.90)}


def grapnel(fig, m, size, bone):
    """Four-armed brass hook hanging along local -Y."""
    fig.add(mk.lathe([(0, 0.010), (0.010, 0.008), (0.012, -0.10), (0.018, -0.115), (0, -0.130)], 8, m @ Matrix.Scale(size, 4) @ UPRIGHT @ Matrix.Rotation(0, 4, "X")), GOLD, bone)
    fig.add(mk.sweep(0.0055 * size, [m @ (Vector((0.018 * math.cos(a), 0.022 + 0.018 * math.sin(a), 0)) * size) for a in (TURN * k / 10 for k in range(10))], 5, closed=True), GOLD, bone, max_lod=1)
    for k in range(4):
        d = Vector((math.cos(TURN * k / 4 + 0.4), 0, math.sin(TURN * k / 4 + 0.4)))
        path = [m @ ((d * r + Vector((0, y, 0))) * size) for r, y in ((0.004, -0.112), (0.034, -0.128), (0.062, -0.108), (0.070, -0.066))]
        fig.add(tapered(path, [0.010 * size, 0.010 * size, 0.0085 * size, 0.001], 6), GOLD, bone)


def rope_coil(fig):
    down = (fig.rot["hand_r"] @ Vector((0, -1, 0))).normalized()
    grip = Vector(fig.joints["hand_r"]) + down * 0.095 + Vector((0, 0, 0.010))
    fig.joint("dangle_hand_r", "hand_r", grip)
    for k, (tall, wide, turn, x) in enumerate(((0.170, 0.092, -0.20, 0.0), (0.186, 0.100, 0.02, -0.016), (0.176, 0.106, 0.20, 0.014), (0.196, 0.090, 0.36, -0.004), (0.160, 0.098, -0.36, 0.010))):
        r = Matrix.Translation(grip + Vector((x, 0, 0))) @ Matrix.Rotation(turn + 0.25, 4, "Y")
        loop = [r @ Vector((0.012 * math.sin(2 * a + k), -tall + tall * math.cos(a), wide * math.sin(a) * (1.15 - 0.35 * math.cos(a)))) for a in (TURN * j / 22 for j in range(22))]
        fig.add(mk.sweep(0.0135, loop, 7, closed=True), "rope", "dangle_hand_r", max_lod=2 if k < 4 else 1)
    wrap = Matrix.Translation(grip + Vector((0, -0.030, 0)))
    fig.add([mk.ring(0.036, 0.018, y - 0.010, y + 0.010, 10, wrap @ UPRIGHT) for y in (0.0, -0.022, 0.022)], "rope", "dangle_hand_r", max_lod=1)
    tail = [grip + Vector(p) for p in ((0.02, -0.02, 0.05), (0.045, -0.12, 0.085), (0.040, -0.25, 0.095), (0.030, -0.36, 0.090))]
    fig.add(mk.sweep(0.0095, tail, 6), "rope", "dangle_hand_r")
    grapnel(fig, Matrix.Translation(tail[-1] + Vector((0, -0.018, 0))), 1.25, "dangle_hand_r")


def build():
    fig = Figure("deckhand", body_path(), LEAN)
    human_head(fig)
    hair_cap(fig, "hair_dark", 0.006)
    fig.body(lambda p, w: w("forearm_l") + w("forearm_r") > 0.35 and w("hand_l") + w("hand_r") < 0.7, "skin")
    knee = fig.joints["shin_l"].y
    trousers(fig, "slops", lift=0.032, end=knee - 0.13)
    axis = (Vector(fig.joints["shin_l"]), Vector(fig.joints["foot_l"]))
    fig.band(axis, 0.16, 0.36, "slops", lift=0.024, thickness=0.012, nu=18, nv=4, bone="shin_l", mirror=True, bulge=0.020)
    fig.band(axis, 0.35, 0.41, "leather_dark", lift=0.018, thickness=0.010, nu=18, nv=1, bone="shin_l", mirror=True, max_lod=1)
    boots(fig, "leather_brown", top=0.44, trim=GOLD, cuff="leather_dark", cap="leather_dark")
    jacket(fig, "sail_white", lift=0.010, sleeve_end=-0.10, hem=0.96)
    neck = fig.joints["neck"].y
    fig.body(lambda p, w: 1.05 < p[1] < neck + 0.035 and (p[2] < 0.05 or abs(p[0]) > 0.085) and w("head") < 0.05 and w("forearm_l") + w("forearm_r") + w("hand_l") + w("hand_r") < 0.12, "navy", lift=lambda p: 0.021 + 0.008 * max(0.0, min(1.0, (p[1] - neck + 0.12) / 0.06)), drape=22)
    fig.band(fig.torso(), 1.045, 1.085, "navy", lift=0.026, thickness=0.010, angles=(0.32, TURN - 0.32), nu=34, nv=1, torso=True, bulge=0.003)
    open_front(fig, "navy", "sail_white", 1.05, 0.30, 0.62, 0.022, 0.02, 4)
    arm = (Vector(fig.joints["upperarm_l"]), Vector(fig.joints["forearm_l"]))
    fig.band(arm, 0.70, 0.90, "navy", lift=0.028, thickness=0.011, nu=18, nv=2, bone="upperarm_l", mirror=True)
    fig.band(arm, 0.86, 1.03, "sail_white", lift=0.030, thickness=0.013, nu=18, nv=2, bone="upperarm_l", mirror=True, bulge=0.007)
    for t in (0.36, 0.44):
        fig.band(arm, t, t + 0.035, GOLD, lift=0.028, thickness=0.004, angles=(0.2, 2.6), nu=10, nv=1, bone="upperarm_l", mirror=True, max_lod=0)
    collar(fig, "sail_white", None, reach=0.128, drop=0.055)
    scarf(fig, "cloth_red")
    gloves(fig, "leather_dark")
    fore = (Vector(fig.joints["forearm_l"]), Vector(fig.joints["hand_l"]))
    fig.band(fore, 0.76, 1.02, "leather_dark", lift=0.010, thickness=0.009, nu=16, nv=2, bone="forearm_l", mirror=True, bulge=0.004)
    fig.band(fore, 0.86, 0.92, GOLD, lift=0.020, thickness=0.005, nu=16, nv=1, bone="forearm_l", mirror=True, max_lod=1)
    belt(fig, 1.01, "leather_brown", GOLD, 0.058, 1.35)
    pouch(fig, -0.72, 0.95, "leather_brown", 1.25, GOLD)
    pouch(fig, -1.40, 0.95, "leather_dark", 1.0, GOLD)
    pouch(fig, 1.05, 0.94, "leather_brown", 1.15, GOLD)
    p, _ = fig.surface(fig.torso(), 0.98, 1.65, 0.045)
    fig.add(tapered([p, p + Vector((0.012, -0.10, 0)), p + Vector((0.020, -0.24, 0.004))], [0.020, 0.018, 0.011], 8, 0.55), "leather_dark", "pelvis", max_lod=1)
    fig.add(tapered([p + Vector((0, 0.05, 0)), p + Vector((0, -0.005, 0))], [0.013, 0.010], 7), "spar", "pelvis", max_lod=1)
    aviator_hood(fig, "leather_brown")
    goggles(fig, on_brow=True)
    rope_coil(fig)
    return fig


if __name__ == "__main__":
    mk.new_scene(1)
    done(build(), 0, (45000, 10400, 3600))
