"""Schattenritter (Shadow Knight, level 35): slender black plate under a tall spired helm, violet cowl and tabard, torn
coat tails, winged vambraces and pointed sabatons. A narrow arcane-fuller sword in the right hand."""
from blacksteam_common import *  # noqa: F403

TALL = {"chest": (1.04, 1.0, 1.0), "neck": (1, 1.05, 1)}
for arm, s in SIDES:
    TALL.update({f"thigh_{arm}": (1, 1.05, 1), f"shin_{arm}": (1, 1.05, 1), f"upperarm_{arm}.shift": (0.030 * s, 0.005, 0), f"thigh_{arm}.shift": (0.012 * s, 0, 0)})


def sword(fig):
    """Held with the thumb towards the front: the blade runs along the hand's bind-pose +Z, tip lowered."""
    down = (fig.rot["hand_r"] @ Vector((0, -1, 0))).normalized()
    grip = Vector(fig.joints["hand_r"]) + down * 0.085
    m = Matrix.Translation(grip) @ Matrix.Rotation(0.75, 4, "X")
    fig.add(mk.tube(0.014, -0.075, 0.075, 9, 0.003, m), "leather_dark", "hand_r")
    fig.add(ellipsoid((0, 0, -0.092), (0.022, 0.022, 0.024), 8, 6, m), "steel_trim", "hand_r")
    guard = [(-0.012, 0.0), (0.015, 0.045), (0.050, 0.125), (0.036, 0.135), (0.010, 0.075), (0.034, 0.018), (0.050, 0.0)]
    outline = [(z + 0.080, y) for z, y in guard] + [(z + 0.080, -y) for z, y in reversed(guard[1:-1])]
    fig.add(mk.slab(outline, 0.013, 0.004, 1, m), "steel_trim", "hand_r")
    edge = [(0.10, 0.030), (0.30, 0.024), (0.70, 0.024), (0.86, 0.034), (0.90, 0.026), (1.12, 0.0)]
    loops = []
    for z, w in edge:
        t = 0.0085 if w else 0.0
        loops.append([m @ Vector((x, y, z)) for x, y in ((0, max(w, 0.0008)), (t + 0.0004, 0), (0, -max(w, 0.0008)), (-t - 0.0004, 0))])
    fig.add(loft(loops), "black_plate", "hand_r")
    fig.add([mk.sweep(0.0042, [m @ Vector((0, s * w, z)) for z, w in edge], 5) for s in (1, -1)], "steel_trim", "hand_r", max_lod=1)
    fig.add([mk.box((x, 0, 0.48), (0.0022, 0.0065, 0.30), 0.001, 1, m) for x in (0.0085, -0.0085)], "arcane", "hand_r")


def build():
    fig = Figure("shadow_knight", body_path(), TALL)
    jacket(fig, "robe_dark", lift=0.010, sleeve_end=0.9)
    trousers(fig, "robe_dark", lift=0.012)
    hips = fig.joints["pelvis"].y
    cuirass(fig)
    leg_plate(fig, 0.96)
    gown(fig, "robe_black", "steel_trim", hips + 0.055, lambda a: 0.42, (0.50, 1.95), 0.15, 0.020, 7, 0.022, torn(0.16), 18, 9, 0.010, 0.0055)
    gown(fig, "robe_black", "steel_trim", hips + 0.055, lambda a: 0.42, (TURN - 1.95, TURN - 0.50), 0.15, 0.020, 7, 0.022, torn(0.16), 18, 9, 0.010, 0.0055)
    gown(fig, "robe_black", None, hips + 0.055, lambda a: 0.38, (2.05, TURN - 2.05), 0.13, 0.018, 7, 0.022, torn(0.15), 20, 9, 0.010)
    weights = lambda p: fig.coat_weights(p, hips + 0.05)  # noqa: E731
    banner(fig, "violet", [(hips + 0.06, 0.066, 0.205), (hips - 0.16, 0.080, 0.232), (hips - 0.40, 0.088, 0.248), (hips - 0.60, 0.086, 0.250)], "steel_trim", weights, teeth=0.11, rim=0.0055)
    sigil(fig, Matrix.Translation((0, hips - 0.29, 0.254)) @ Matrix.Rotation(-0.05, 4, "X"), 0.030, "gilt", weights=weights)
    belt(fig, hips + 0.075, "leather_brown", "steel_trim", 0.055, 0.6, 0.026)
    p, n = fig.surface(fig.torso(), hips + 0.060, 0.0, 0.052)
    diamond(fig, p, n, (0.058, 0.086), "pelvis", depth=0.018)
    for a in (1.10, -1.10):
        pouch(fig, a, hips + 0.010, "leather_brown", 1.25, "steel_trim")
    vambrace(fig, 0.13, 0.052, 0.043)
    iron_hand(fig, 0.98, 4, 0.50, knuckle="black_plate")
    pauldron(fig, 0.95, 0.145, 0.045, 0.0, 2)
    cowl(fig, "violet", 0.05, 1.0)
    spired_helm(fig, 0.36, 0.142, 1.0)
    sword(fig)
    return fig


if __name__ == "__main__":
    mk.new_scene(1)
    done(build(), 1, (55000, 12800, 4400))
