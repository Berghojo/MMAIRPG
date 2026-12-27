"""Bundwaechter (Covenant Sentinel, level 38, elite): broad black plate with flared pauldrons and a low horned helm, violet
tabard between split coat blades, and a man-high star shield on the left forearm."""
from blacksteam_common import *  # noqa: F403

BROAD = {"chest": (1.30, 1.0, 1.22), "spine": (1.22, 1.0, 1.18), "pelvis": (1.16, 1, 1.12), "neck": (1.1, 0.9, 1.1)}
for arm, s in SIDES:
    BROAD.update({f"upperarm_{arm}.shift": (0.050 * s, 0.010, 0), f"thigh_{arm}.shift": (0.035 * s, 0, 0), f"upperarm_{arm}": (1.2, 1.04, 1.2), f"forearm_{arm}": (1.25, 1.02, 1.25),
                  f"thigh_{arm}": (1.15, 0.98, 1.15), f"shin_{arm}": (1.15, 0.98, 1.15)})


def tower_shield(fig):
    """Eight-cornered kite of black panes around a compass star; its own bone keeps it upright, facing outwards and to the front."""
    a, b = Vector(fig.joints["forearm_l"]), Vector(fig.joints["hand_l"])
    fig.joint("hold_hand_l", "hand_l", b)
    normal = Vector((0.62, 0.0, 0.78)).normalized()
    m = on(a.lerp(b, 0.86) + normal * 0.135 + Vector((0.045, 0, 0)), normal)
    half = [(0.0, 0.660), (0.175, 0.520), (0.265, 0.545), (0.232, 0.330), (0.250, -0.270), (0.0, -0.760)]
    outline = half + [(-x, y) for x, y in reversed(half[1:-1])]
    bow = lambda x: -0.75 * x * x  # noqa: E731

    def ring(scale, z):
        return [m @ Vector((x * scale, y * scale, z + bow(x * scale))) for x, y in outline]

    fig.add(loft([ring(1.0, -0.016), ring(1.0, 0.008), ring(0.86, 0.014), ring(0.45, 0.022)]), "black_plate", "hold_hand_l")
    fig.add(mk.sweep(0.020, ring(0.985, 0.004), 7, closed=True), "steel_trim", "hold_hand_l")
    fig.add(mk.sweep(0.008, ring(0.80, 0.022), 5, closed=True), "steel_trim", "hold_hand_l", max_lod=1)
    for y0, y1, w in ((0.19, 0.47, 0.022), (-0.20, -0.56, 0.022)):
        fig.add(mk.box((0, (y0 + y1) / 2, 0.020), (w, abs(y1 - y0) / 2, 0.012), 0.004, 1, m), "arcane_pane", "hold_hand_l")
        fig.add(mk.box((0, (y0 + y1) / 2, 0.026), (w * 0.16, abs(y1 - y0) / 2 * 0.86, 0.010), 0.002, 1, m), "arcane", "hold_hand_l", max_lod=1)
        fig.add([mk.sweep(0.0085, [m @ Vector((s * w * 1.35, y0, 0.026)), m @ Vector((s * w * 1.35, y1, 0.022))], 5) for s in (1, -1)], "steel_trim", "hold_hand_l")
    fig.add([mk.ring(0.110, 0.094, 0.008, 0.040, 24, m), mk.ring(0.064, 0.046, 0.012, 0.050, 18, m)], "steel_trim", "hold_hand_l")
    fig.add(mk.lathe([(0, 0.01), (0.046, 0.02), (0.030, 0.048), (0, 0.060)], 8, m), "arcane_pane", "hold_hand_l")
    for k in range(8):
        t = TURN * k / 8 + math.pi / 2
        d = Vector((math.cos(t), math.sin(t), 0))
        far = (0.235 if k in (2, 6) else 0.27 if k in (0, 4) else 0.150) + (0.09 if k == 4 else 0)
        fig.add(tapered([m @ (d * r + Vector((0, 0, z + bow((d * r).x)))) for r, z in ((0.050, 0.046), (0.125, 0.040), (far, 0.022))], [0.012, 0.018, 0.003], 5, 0.7), "steel_trim", "hold_hand_l", max_lod=2 if k % 2 == 0 else 1)
    for x, y, tx, ty in ((0.07, 0.24, 0.20, 0.44), (0.09, 0.14, 0.205, 0.22), (0.08, -0.16, 0.205, -0.30), (0.05, -0.28, 0.13, -0.50)):
        fig.add([tapered([m @ Vector((s * x, y, 0.018)), m @ Vector((s * (x + tx) / 2, (y + ty) / 2 + 0.012, 0.018 + bow((x + tx) / 2))), m @ Vector((s * tx, ty, 0.014 + bow(tx)))], [0.0065, 0.005, 0.002], 4) for s in (1, -1)], "steel_trim", "hold_hand_l", max_lod=0)
    fig.add([mk.box((0, y, -0.050), (0.075, 0.018, 0.010), 0.004, 1, m) for y in (0.16, -0.05)], "leather_dark", "hold_hand_l", max_lod=1)
    fig.add([mk.box((s * 0.075, y, -0.032), (0.010, 0.018, 0.026), 0.003, 1, m) for y in (0.16, -0.05) for s in (1, -1)], "steel_trim", "hold_hand_l", max_lod=1)


def mace(fig):
    """Flanged hammer mace in the right hand, head along the bind-pose +Z."""
    down = (fig.rot["hand_r"] @ Vector((0, -1, 0))).normalized()
    m = Matrix.Translation(Vector(fig.joints["hand_r"]) + down * 0.10) @ Matrix.Rotation(0.80, 4, "X")
    fig.add(mk.lathe([(0, -0.22), (0.020, -0.215), (0.026, -0.19), (0.016, -0.17), (0.016, 0.52), (0, 0.52)], 10, m), "black_plate", "hand_r")
    fig.add([mk.ring(0.026, 0.012, z, z + 0.022, 10, m) for z in (-0.12, 0.10, 0.40)], "steel_trim", "hand_r", max_lod=1)
    fig.add(mk.lathe([(0, 0.48), (0.034, 0.49), (0.044, 0.58), (0.034, 0.68), (0.010, 0.74), (0, 0.80)], 10, m), "arcane_pane", "hand_r")
    for k in range(6):
        r = m @ Matrix.Rotation(TURN * k / 6, 4, "Z")
        fig.add(mk.slab([(0.47, 0.018), (0.50, 0.052), (0.575, 0.110), (0.650, 0.060), (0.72, 0.020)], 0.008, 0.003, 1, r), "steel_trim", "hand_r")


def build():
    fig = Figure("covenant_sentinel", body_path(), BROAD)
    jacket(fig, "robe_dark", lift=0.010, sleeve_end=0.9)
    trousers(fig, "robe_dark", lift=0.012)
    hips = fig.joints["pelvis"].y
    cuirass(fig, keel=0.040, gem=(0.040, 0.070))
    leg_plate(fig, 1.22)
    for a, b in ((0.95, 1.85), (TURN - 1.85, TURN - 0.95)):
        blade = lambda i: 0.34 * abs(i / 14 - (0.72 if a < 3 else 0.28))  # noqa: E731
        gown(fig, "robe_black", "steel_trim", hips + 0.045, lambda t: 0.30, (a, b), 0.26, 0.026, 5, 0.012, blade, 14, 9, 0.012, 0.0095)
    gown(fig, "robe_black", "steel_trim", hips + 0.045, lambda a: 0.36, (2.05, TURN - 2.05), 0.16, 0.022, 7, 0.020, torn(0.12), 20, 9, 0.010, 0.006)
    weights = lambda p: fig.coat_weights(p, hips + 0.05)  # noqa: E731
    front = fig.surface(fig.torso(), hips - 0.02, 0.0, 0.0)[0].z
    banner(fig, "violet", [(hips + 0.05, 0.110, front + 0.020), (hips - 0.16, 0.122, front + 0.048), (hips - 0.40, 0.128, front + 0.062)], None, weights, teeth=0.08, max_lod=1)
    banner(fig, "violet", [(hips + 0.06, 0.080, front + 0.038), (hips - 0.16, 0.088, front + 0.066), (hips - 0.40, 0.092, front + 0.080), (hips - 0.62, 0.090, front + 0.080)], "steel_trim", weights, teeth=0.10, rim=0.008)
    sigil(fig, Matrix.Translation((0, hips - 0.17, front + 0.078)) @ Matrix.Rotation(-0.08, 4, "X"), 0.034, "gilt", weights=weights)
    fig.add([mk.sweep(0.0035, [(x0, hips - 0.40, front + 0.089), (x1, hips - 0.50, front + 0.090)], 4) for x0, x1 in ((-0.03, 0.0), (0.03, 0.0), (0, 0))][:2], "gilt", weights=weights, max_lod=0)
    belt(fig, hips + 0.080, "leather_brown", "steel_trim", 0.062, 0.6, 0.026)
    p, n = fig.surface(fig.torso(), hips + 0.060, 0.0, 0.058)
    diamond(fig, p, n, (0.078, 0.108), "pelvis", depth=0.022)
    tasset(fig, 0.98, (0.095, 0.120))
    vambrace(fig, 0.17, 0.068, 0.056)
    iron_hand(fig, 1.22, 4, 0.48, knuckle="black_plate")
    pauldron(fig, 1.28, 0.195, 0.090, 0.055, 2, guard=0.135)
    neck = Vector(fig.joints["neck"])
    collar = [neck + Vector((0.128 * math.sin(a), 0.020 - 0.030 * math.cos(a), 0.004 + 0.112 * math.cos(a))) for a in (TURN * k / 24 for k in range(24))]
    fig.add(loft([[p + Vector((0, -0.075, 0)) + (p - neck) * 0.30 for p in collar], collar, [neck + (p - neck) * 0.86 + Vector((0, 0.004, 0)) for p in collar]]), "black_plate", "chest")
    fig.add(mk.sweep(0.012, collar, 6, closed=True), "steel_trim", "chest")
    spired_helm(fig, 0.170, 0.205, 1.10, 0.012)
    tower_shield(fig)
    mace(fig)
    return fig


if __name__ == "__main__":
    mk.new_scene(1)
    done(build(), 2, (62500, 14080, 5000))
