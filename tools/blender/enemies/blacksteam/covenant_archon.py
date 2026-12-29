"""Erzbischof des Bundes (Covenant Archon, level 40, boss): masked high priest in black and violet vestments under a gilded
clockwork halo, candle pylons on the pauldrons, and a lantern staff in the raised left hand."""
from blacksteam_common import *  # noqa: F403
from true_form import LEFT, RIGHT, fallen, iron_gauntlet, grip_in_palm

REGAL = {"chest": (1.08, 1.02, 1.04), "neck": (1, 1.0, 1)}
for arm, s in SIDES:
    REGAL.update({f"upperarm_{arm}.shift": (0.040 * s, 0.005, 0), f"thigh_{arm}": (1, 1.04, 1), f"shin_{arm}": (1, 1.04, 1)})
GOLD = "gilt"
HAND = 0.205


def halo(fig):
    neck = fig.joints["neck"].y
    c = Vector((0, neck + 0.235, -0.085))

    def arc(radius, half, count, thick, z=0.0):
        return mk.sweep(thick, [c + Vector((radius * math.sin(a), radius * math.cos(a), z)) for a in (-half + 2 * half * k / (count - 1) for k in range(count))], 8)

    fig.add([arc(0.300, 1.95, 36, 0.0155), arc(0.205, 1.95, 28, 0.0130)], GOLD, "chest")
    fig.add(arc(0.252, 1.95, 32, 0.0060, 0.004), "steel_trim", "chest", max_lod=1)
    for k in range(-4, 5):
        a = k * 0.4875
        d = Vector((math.sin(a), math.cos(a), 0))
        fig.add(mk.box((0, 0, 0), (0.0095, 0.062, 0.010), 0.003, 1, Matrix.Translation(c + d * 0.252) @ Matrix.Rotation(-a, 4, "Z")), GOLD, "chest", max_lod=1)
        if abs(k) == 3:
            spike(fig, c + d * 0.312, d, 0.170, 0.024, GOLD, "chest")
        elif k and abs(k) != 4:
            spike(fig, c + d * 0.312, d, 0.075, 0.014, GOLD, "chest", max_lod=1)
    spike(fig, c + Vector((0, 0.385, 0)), (0, 1, 0), 0.090, 0.018, GOLD, "chest")
    fig.add(mk.lathe([(0, -0.052), (0.026, 0), (0, 0.062)], 6, Matrix.Translation(c + Vector((0, 0.322, 0.010))) @ UPRIGHT), "arcane", "chest")
    fig.add(mk.sweep(0.008, [c + Vector((x, y, 0.012)) for x, y in ((0.036, 0.322), (0, 0.395), (-0.036, 0.322), (0, 0.255))], 5, closed=True), GOLD, "chest")
    fig.add([tapered([c + Vector((s * 0.075, -0.34, 0.070)), c + Vector((s * 0.100, -0.21, 0.0)), c + Vector((s * 0.150, -0.140, 0.0))], [0.017, 0.015, 0.012], 7) for s in (1, -1)], GOLD, "chest")


def pylon(fig):
    """Floating rod beside each pauldron: glass candle between two gilded spear points."""
    at = Vector(fig.joints["upperarm_l"]) + Vector((0.185, 0.160, -0.030))
    m = Matrix.Translation(at) @ UPRIGHT
    fig.add(mk.tube(0.019, -0.045, 0.060, 10, 0, m), "arcane_pane", "shoulder_l", mirror=True)
    fig.add(mk.tube(0.008, -0.045, 0.060, 6, 0, m), "arcane", "shoulder_l", mirror=True, max_lod=1)
    fig.add([mk.lathe([(0, z), (0.028, z), (0.030, z + 0.012), (0.016, z + 0.030), (0, z + 0.030)], 10, m) for z in (0.058, -0.078)], GOLD, "shoulder_l", mirror=True)
    for sign in (1, -1):
        d = Vector((0, sign, 0))
        base = at + d * 0.085
        f = mk.frame(base, d)
        fig.add(mk.lathe([(0, -0.01), (0.012, 0), (0.012, 0.030), (0.026, 0.045), (0.008, 0.066), (0, 0.150)], 8, f), GOLD, "shoulder_l", mirror=True)
    fig.add(tapered([at + Vector((0, -0.066, 0)), at + Vector((-0.045, -0.070, 0.010)), at + Vector((-0.085, -0.100, 0.020))], [0.010, 0.010, 0.012], 6), GOLD, "shoulder_l", mirror=True)


def vestments(fig):
    hips = fig.joints["pelvis"].y
    top = hips + 0.060
    gown(fig, "robe_dark", GOLD, top, lambda a: 0.10, (0.26, 1.50), 0.24, 0.022, 6, 0.018, None, 18, 10, 0.012, 0.012, settled=True)
    gown(fig, "robe_dark", GOLD, top, lambda a: 0.10, (TURN - 1.50, TURN - 0.26), 0.24, 0.022, 6, 0.018, None, 18, 10, 0.012, 0.012, settled=True)
    gown(fig, "robe_dark", GOLD, top, lambda a: 0.09, (1.56, TURN - 1.56), 0.24, 0.018, 7, 0.024, None, 26, 10, 0.012, 0.010, settled=True)
    for a, b in ((0.95, 1.50), (TURN - 1.50, TURN - 0.95)):
        gown(fig, "robe_black", GOLD, top + 0.01, lambda t: 0.46, (a, b), 0.20, 0.044, 6, 0.008, torn(0.06), 8, 7, 0.011, 0.007, max_lod=1)
    weights = lambda p: fig.coat_weights(p, top)  # noqa: E731
    rows = [(hips + 0.06, 0.066, 0.212), (hips - 0.20, 0.078, 0.262), (hips - 0.46, 0.090, 0.310), (hips - 0.72, 0.098, 0.352), (hips - 0.86, 0.098, 0.370)]
    surface = banner(fig, "violet", rows, GOLD, weights, teeth=0.10, rim=0.009)
    for v, size in ((0.30, 0.030), (0.62, 0.036)):
        p, n = surface(0.5, v)
        sigil(fig, on(Vector(p) + Vector(n) * 0.012, Vector(n) + Vector((0, 0.18, 0))), size, GOLD, weights=weights)
    tasset(fig, 0.86, (0.070, 0.092), trim=GOLD)
    belt(fig, hips + 0.078, "leather_brown", GOLD, 0.055, 0.6, 0.026)
    p, n = fig.surface(fig.torso(), hips + 0.060, 0.0, 0.056)
    diamond(fig, p, n, (0.062, 0.094), "pelvis", trim=GOLD, depth=0.018)


def cape(fig):
    """Violet mantle down the back, swinging with the coat bones."""
    neck, hips = fig.joints["neck"].y, fig.joints["pelvis"].y
    centre = Vector((0, 0, 0.05))

    def weights(p):
        cloth = fig.coat_weights(p, hips + 0.10)
        out = {k: v * smooth(hips + 0.25, hips - 0.05, p.y) for k, v in cloth.items()}
        out["chest"] = max(0.0, 1.0 - sum(out.values()))
        return out

    for a0, a1 in ((1.42, TURN - 1.42),):
        def surface(u, v, a0=a0, a1=a1):
            a = a0 + (a1 - a0) * u
            r = 0.200 + 0.30 * v ** 1.2
            y = neck - 0.06 + (0.06 + 0.16 * abs(math.sin(7 * a)) ** 2 - neck + 0.06) * v
            return centre + Vector((r * 1.18 * math.sin(a), y, r * 0.86 * math.cos(a)))
        surface = fallen(surface, 0.045, inside=(0, 0.8, 0.05), held=0.06, holds=0.07)
        s = solved(surface, (0, 0.8, 0.05))
        fig.add(mk.shell(s, 48, 26, 0.006), "violet", weights=weights)
        edge = [Vector(surface(u, v)) for u, v in [(0, k / 26) for k in range(26)] + [(k / 48, 1) for k in range(48)] + [(1, 1 - k / 26) for k in range(27)]]
        fig.add(mk.sweep(0.0095, edge, 5), GOLD, weights=weights, max_lod=1)


def staff(fig):
    """Held in the left hand by a bone of its own that stays upright whatever the arm does."""
    grip = grip_in_palm(fig, HAND)
    fig.joint("hold_hand_l", "hand_l", grip)
    m = Matrix.Translation(grip) @ UPRIGHT
    fig.add(mk.lathe([(0, -0.86), (0.013, -0.84), (0.013, 0.44), (0, 0.45)], 10, m), "leather_dark", "hold_hand_l")
    for z in (-0.62, -0.30, 0.16, 0.40):
        fig.add(mk.lathe([(0, z - 0.032), (0.016, z - 0.030), (0.027, z - 0.006), (0.020, z + 0.004), (0.026, z + 0.014), (0.015, z + 0.034), (0, z + 0.034)], 10, m), GOLD, "hold_hand_l", max_lod=2 if z in (-0.62, 0.40) else 1)
    fig.add(mk.lathe([(0, -1.06), (0.030, -0.90), (0.034, -0.86), (0.018, -0.81), (0, -0.81)], 6, m), GOLD, "hold_hand_l")
    head = m @ Matrix.Translation((0, 0, 0.605))
    lamp(fig, head, 1.45, "hold_hand_l", GOLD, 6)
    circle = m @ Matrix.Translation((0, 0, 0.650))
    ring = [circle @ Vector((0.150 * math.cos(a), 0, 0.150 * math.sin(a))) for a in (TURN * k / 28 for k in range(28))]
    fig.add(mk.sweep(0.0095, ring, 7, closed=True), GOLD, "hold_hand_l")
    for k in range(8):
        a = TURN * k / 8 + math.pi / 2
        d = Vector((math.cos(a), 0, math.sin(a)))
        if k == 4:
            continue
        spike(fig, circle @ (d * 0.158), circle.to_3x3() @ d, 0.105 if k == 0 else 0.055, 0.017 if k == 0 else 0.011, GOLD, "hold_hand_l", max_lod=2 if k % 2 == 0 else 1)
    for s in (1, -1):
        fig.add(tapered([m @ Vector((0, 0, 0.430)), m @ Vector((s * 0.080, 0, 0.440)), m @ Vector((s * 0.118, 0, 0.500)), m @ Vector((s * 0.112, 0, 0.555))], [0.010, 0.012, 0.010, 0.007], 6), GOLD, "hold_hand_l")
        spike(fig, m @ Vector((s * 0.105, 0, 0.452)), m.to_3x3() @ Vector((0, 0, -1)), 0.060, 0.011, GOLD, "hold_hand_l", max_lod=1)


def build():
    fig = Figure("covenant_archon", body_path(), REGAL)
    jacket(fig, "robe_dark", lift=0.012, sleeve_end=0.9)
    trousers(fig, "robe_dark", lift=0.010)
    cuirass(fig, GOLD, 0.028, (0.036, 0.062))
    vestments(fig)
    cape(fig)
    bell_sleeve(fig, "violet", GOLD, 0.78, 0.150, 0.15, 0.076, 18)
    limb(fig, "forearm_l", "hand_l", [(0, 0.10), (0.046, 0.12), (0.052, 0.60), (0.050, 0.98), (0, 1.0)], "black_plate", 14)
    m, length = along(fig, "forearm_l", "hand_l")
    fig.add([mk.ring(0.060, 0.042, z * length, z * length + 0.016, 14, m) for z in (0.66, 0.93)], GOLD, "forearm_l", mirror=True, max_lod=1)
    iron_gauntlet(fig, HAND, 1.0, "black_plate", GOLD, "iron_pale", LEFT, 0.0, 0.8)
    iron_gauntlet(fig, HAND, [0.35, 0.42, 0.5, 0.6], "black_plate", GOLD, "iron_pale", RIGHT)
    sabaton(fig, 1.0, GOLD)
    limb(fig, "shin_l", "foot_l", [(0, 0.40), (0.056, 0.42), (0.050, 0.96), (0, 1.0)], "black_plate", 12, 1)
    pauldron(fig, 1.06, 0.180, 0.080, 0.070, 2, GOLD, guard=0.110, droop=0.085)
    halo(fig)
    pylon(fig)
    cowl(fig, "robe_dark", 0.05, 0.98, GOLD)
    bone_mask(fig, 1.02, face=1.0)
    hood(fig, "robe_dark", 0.96, 0.012, "violet", 0.92)
    staff(fig)
    return fig


if __name__ == "__main__":
    mk.new_scene(1)
    done(build(), 3, (30000, 10500, 3000))
