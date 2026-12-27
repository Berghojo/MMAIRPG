"""Hochofenkoloss (Furnace Colossus, level 28, elite): a headless walking blast furnace; barrel torso with an arched barred
mouth, three chimneys, a copper cowl on the right shoulder, drum gauntlets with a gear crest, plated legs."""
from ashcoil_common import *  # noqa: F403

GIANT = {"chest": (1, 0.86, 1), "neck": (1, 0.5, 1)}
for arm, s in SIDES:
    GIANT.update({f"thigh_{arm}": (1, 0.70, 1), f"shin_{arm}": (1, 0.76, 1), f"thigh_{arm}.shift": (0.085 * s, -0.02, 0), f"upperarm_{arm}": (1, 0.94, 1),
                  f"forearm_{arm}": (1, 1.02, 1), f"upperarm_{arm}.shift": (0.255 * s, 0.035, -0.02)})


def furnace_body(fig):
    hips = fig.joints["pelvis"].y
    hull = Hull((0, 0, 0.02), ((hips + 0.07, 0.250), (hips + 0.11, 0.310), (hips + 0.20, 0.372), (hips + 0.32, 0.412), (hips + 0.44, 0.412), (hips + 0.55, 0.380), (hips + 0.65, 0.315), (hips + 0.72, 0.225), (hips + 0.75, 0.120)), 0.88, 32)
    hull.body(fig, "gunmetal", "chest")
    hull.hoop(fig, hips + 0.655, 0.014, "bronze", "chest", 18)
    for a0, a1, y0, y1, material in ((0.92, 1.85, 0.19, 0.42, "gunmetal"), (-1.85, -0.92, 0.19, 0.42, "gunmetal"), (0.78, 1.95, 0.44, 0.63, "gunmetal"), (-1.95, -0.78, 0.44, 0.63, "gunmetal"),
                                     (2.0, 3.05, 0.19, 0.42, "gunmetal"), (3.23, 4.28, 0.19, 0.42, "gunmetal"), (2.05, 4.23, 0.45, 0.63, "enamel_red")):
        hull.patch(fig, a0, a1, hips + y0, hips + y1, material, "chest", 0.004, 0.016, "bronze")
    p, n = hull.at(0.0, hips + 0.36)
    m = Matrix.Translation(p + Vector((0, 0.0, 0.006)))
    arched_furnace(fig, m, 0.178, -0.125, 0.035, "chest", 5, 0.075)

    def arch(u, v):
        a = math.pi * (-0.08 + 1.16 * u)
        r = 0.235 + 0.060 * v
        x, y = r * math.cos(a), 0.035 + r * 0.92 * math.sin(a)
        q, qn = hull.at(math.asin(max(-0.95, min(0.95, x / 0.41))), hips + 0.36 + y, 0.030)
        return q, qn

    lame(fig, arch, "bronze", "chest", "gunmetal", 0.018, 20, 2, False, rim=0.009)
    fig.add(rivets([(Vector(arch(k / 13, 0.5)[0]) + Vector(arch(k / 13, 0.5)[1]) * 0.018, arch(k / 13, 0.5)[1]) for k in range(1, 13)], 0.012), "gunmetal", "chest", max_lod=0)

    def girdle(u, v):
        return hull.at(TURN * u, hips + 0.105 + 0.075 * v, 0.016)

    fig.add(mk.shell(girdle, 32, 2, 0.024), "bronze", "chest")
    for a in (-1.35, -0.85, -0.45, 0.45, 0.85, 1.35, 2.1, 2.7, 3.55, 4.2):
        p, n = hull.at(a, hips + 0.142, 0.042)
        fig.add(mk.box((0, 0, 0), (0.026, 0.036, 0.010), 0.005, 1, on(p, n)), "gunmetal", "chest", max_lod=1)
        fig.add(rivets([(p + n * 0.012, n)], 0.013), "bronze", "chest", max_lod=0)
    p, n = hull.at(0.0, hips + 0.142, 0.048)
    buckle(fig, p, (0, 0, 1), 0.066, "chest")
    return hull, hips


def crown(fig, hull, hips):
    chimney(fig, (0.0, hips + 0.70, -0.06), (0, 1, -0.03), 0.40, 0.074, "chest", True, 2)
    chimney(fig, (0.185, hips + 0.645, -0.08), (0.20, 1, -0.05), 0.35, 0.062, "chest", True, 2)
    chimney(fig, (-0.185, hips + 0.645, -0.10), (-0.16, 1, -0.05), 0.42, 0.062, "chest", True, 2)
    for x, y, lean in ((-0.30, 0.62, -0.5), (0.33, 0.56, 0.6)):
        fig.add(mk.lathe([(0, -0.04), (0.018, -0.04), (0.016, 0.07), (0.034, 0.08), (0.038, 0.105), (0, 0.115)], 10, mk.frame((x, hips + y, 0.10), (lean, 1, 0.2))), "bronze", "chest", max_lod=1)
    tank = mk.frame((0, hips + 0.32, -0.38), (0, 1, 0))
    fig.add(mk.lathe([(0, -0.17), (0.075, -0.16), (0.10, -0.12), (0.10, 0.14), (0.075, 0.18), (0, 0.19)], 16, tank), "bronze_red", "chest")
    fig.add([mk.ring(0.110, 0.09, z - 0.014, z + 0.014, 16, tank) for z in (-0.10, 0.12)], "bronze", "chest", max_lod=1)
    fig.add([tapered(curve([(s * 0.07, hips + 0.48, -0.38), (s * 0.15, hips + 0.60, -0.36), (s * 0.17, hips + 0.68, -0.20)], 9), [0.022] * 9, 8) for s in (1, -1)], "bronze", "chest", max_lod=1)


def shoulders(fig):
    left, right = Vector(fig.joints["upperarm_l"]), Vector(fig.joints["upperarm_r"])
    for centre, s, side in ((left, 1, "l"), (right, -1, "r")):
        def around(a0, a1, p0, p1, grow, drop, s=s, centre=centre):
            base = bowl((0, 0, 0), (0.172 + grow, 0.160 + grow, 0.180 + grow), a0, a1, p0, p1)

            def surface(u, v):
                p, n = base(u, v)
                return centre + Vector((s * (p.x - 0.005), p.y - drop, p.z)), Vector((s * n.x, n.y, n.z))
            return surface

        lame(fig, around(-0.45, math.pi + 0.45, 0.05, 1.12, 0.0, 0.0), "gunmetal", f"shoulder_{side}", "bronze", 0.020, 16, 5, True, rim=0.013)
        lame(fig, around(0.0, math.pi, 1.00, 1.72, 0.012, 0.030), "gunmetal", f"upperarm_{side}", "bronze", 0.018, 14, 4, True, rim=0.012)
        lame(fig, around(0.95, math.pi - 0.95, 0.38, 0.95, 0.018, 0.0), "bronze_red" if s > 0 else "bronze", f"shoulder_{side}", "bronze", 0.014, 6, 3, False)
    valve(fig, left + Vector((0.05, 0.165, 0.055)), (0.75, 0.75, 0.45), 0.098, "shoulder_l")
    stalk = curve([right + Vector((0.02, 0.13, 0.02)), right + Vector((-0.02, 0.21, 0.03)), right + Vector((-0.05, 0.27, 0.05))], 7)
    fig.add(tapered(stalk, [0.052, 0.046, 0.042, 0.040, 0.040, 0.044, 0.050], 12), "bronze", "shoulder_r")
    cowl = mk.frame(right + Vector((-0.05, 0.265, 0.05)), (-0.30, 1, 0.10))
    fig.add(mk.lathe([(0, 0.0), (0.06, 0.005), (0.175, -0.012), (0.190, 0.004), (0.180, 0.024), (0.120, 0.062), (0.060, 0.086), (0.045, 0.110), (0.0, 0.118)], 20, cowl), "bronze_red", "shoulder_r")
    fig.add([mk.sweep(0.0065, [cowl @ Vector((r * math.cos(a), r * math.sin(a), z)) for r, z in ((0.050, 0.095), (0.120, 0.064), (0.182, 0.026))], 5) for a in (TURN * k / 10 for k in range(10))], "bronze", "shoulder_r", max_lod=1)
    fig.add(mk.sweep(0.011, [cowl @ Vector((0.188 * math.cos(a), 0.188 * math.sin(a), 0.004)) for a in (TURN * k / 20 for k in range(20))], 6, closed=True), "bronze", "shoulder_r")
    fig.add([tapered([right + Vector((-0.13, 0.02 + 0.07 * k, 0.10 - 0.03 * k)), right + Vector((-0.215, 0.045 + 0.075 * k, 0.12 - 0.03 * k))], [0.014, 0.012], 8) for k in range(2)], "bronze", "shoulder_r", max_lod=1)


def arms(fig):
    ball(fig, "upperarm_l", 0.105, "iron_pale")
    limb(fig, "upperarm_l", "forearm_l", [(0, 0.10), (0.078, 0.12), (0.094, 0.35), (0.084, 0.84), (0, 0.88)], "gunmetal", 16)
    for t in (0.55, 0.80):
        cuff(fig, "upperarm_l", "forearm_l", t, 0.100, 0.026, "bronze", 0.012, 16)
    ball(fig, "forearm_l", 0.088, "iron_pale")
    m, length = gauntlet(fig, "forearm_l", "hand_l", 0.150, 0.158, 0.02, 0.98, True, (0.10, 0.90), 0.046, segments=20)
    for a in (0.55, 1.85, 3.1, 4.4):
        axis = m @ Matrix.Rotation(a, 4, "Z")
        fig.add(mk.box((0.158, 0, length * 0.5), (0.012, 0.030, length * 0.36), 0.006, 1, axis), "iron_pale", "forearm_l", mirror=True, max_lod=1)
    out = m.to_3x3().inverted() @ Vector((1, 0, 0.25))
    crest = m @ Matrix.Rotation(math.atan2(out.y, out.x), 4, "Z") @ Matrix.Translation((0.160, 0, length * 0.5)) @ Matrix.Rotation(math.pi / 2, 4, "Y")
    fig.add(mk.tube(0.074, -0.01, 0.014, 20, 0.004, crest), "gunmetal", "forearm_l", mirror=True, max_lod=1)
    fig.add(gear(0.066, 8, 0.009, crest @ Matrix.Translation((0, 0, 0.022)), 0.42, 0.24), "bronze", "forearm_l", mirror=True, max_lod=1)
    fig.add([mk.box((0, 0, 0.022), (0.030, 0.007, 0.007), 0.002, 1, crest @ Matrix.Rotation(r, 4, "Z")) for r in (0, math.pi / 2)], "bronze", "forearm_l", mirror=True, max_lod=0)
    top = [tapered([m @ Vector((0.150 * math.cos(a), 0.150 * math.sin(a), 0.03)), m @ Vector((0.176 * math.cos(a), 0.176 * math.sin(a), -0.045))], [0.026, 0.010], 6) for a in (0.2, 1.25, 2.3, 3.4, 4.5, 5.5)]
    fig.add(top, "bronze", "forearm_l", mirror=True, max_lod=1)
    iron_hand(fig, 2.05, 4, 0.50, knuckle="iron_pale")


def legs(fig, hips):
    pelvis = fig.joints["pelvis"]
    rows = [[Vector((w * math.sin(a), hips + y, 0.02 + d * math.cos(a))) for a in (TURN * k / 18 for k in range(18))] for y, w, d in ((0.10, 0.245, 0.19), (0.02, 0.225, 0.18), (-0.06, 0.150, 0.14), (-0.13, 0.070, 0.08))]
    fig.add(loft(rows), "gunmetal", "pelvis")
    weights = lambda p: fig.coat_weights(p, hips + 0.02)  # noqa: E731
    tabard(fig, [(hips + 0.05, 0.100, 0.215), (hips - 0.10, 0.094, 0.235), (hips - 0.27, 0.084, 0.232), (hips - 0.42, 0.050, 0.222)], "cloth_black", weights, "bronze", 0.10)
    tabard(fig, [(hips + 0.03, 0.070, 0.228), (hips - 0.06, 0.066, 0.250), (hips - 0.16, 0.046, 0.250)], "gunmetal", weights, "bronze", 0.0, 0.012, 1)
    back = tabard(Figure_back(fig), [(hips + 0.05, 0.110, 0.175), (hips - 0.12, 0.100, 0.205), (hips - 0.34, 0.070, 0.205)], "cloth_black", weights, None, 0.10)
    del back
    ball(fig, "thigh_l", 0.112, "iron_pale")
    limb(fig, "thigh_l", "shin_l", [(0, 0.10), (0.100, 0.12), (0.116, 0.40), (0.104, 0.86), (0, 0.90)], "gunmetal", 16)
    thigh = Vector(fig.joints["thigh_l"])
    lame(fig, bowl(thigh + Vector((0.01, -0.02, 0.0)), (0.165, 0.150, 0.160), -0.55, 2.3, 0.85, 1.75), "gunmetal", "thigh_l", "bronze", 0.018, 14, 4, True, mirror=True, rim=0.012)
    plate(fig, "thigh_l", "shin_l", 0.62, 0.15, (0.090, 0.070, 0.016), "gunmetal", 0.122, "bronze")
    ball(fig, "shin_l", 0.095, "iron_pale")
    plate(fig, "shin_l", "foot_l", 0.04, 0.05, (0.092, 0.080, 0.030), "iron_pale", 0.128, "bronze_red")
    limb(fig, "shin_l", "foot_l", [(0, 0.12), (0.098, 0.14), (0.126, 0.34), (0.142, 0.80), (0.150, 1.02), (0, 1.06)], "gunmetal", 18)
    plate(fig, "shin_l", "foot_l", 0.58, 0.05, (0.092, 0.092, 0.020), "gunmetal", 0.142, "bronze")
    plate(fig, "shin_l", "foot_l", 0.55, 1.65, (0.080, 0.100, 0.018), "gunmetal", 0.136, "bronze", max_lod=1)
    plate(fig, "shin_l", "foot_l", 0.55, math.pi, (0.080, 0.100, 0.016), "gunmetal", 0.132, "bronze", max_lod=1)
    cuff(fig, "shin_l", "foot_l", 0.98, 0.166, 0.045, "bronze", 0.016, 18)
    boot(fig, 0.125, 0.40, 0.125, 3)


class Figure_back:
    """Adds pieces turned half way round, so a tabard written for the front hangs behind."""

    def __init__(self, fig):
        self.fig = fig

    def add(self, bm, material, weights=None, max_lod=2):
        turn = Matrix.Rotation(math.pi, 4, "Y")
        pieces = bm if isinstance(bm, list) else [bm]
        for piece in pieces:
            for v in piece.verts:
                v.co = turn @ v.co
        self.fig.add(pieces, material, weights=weights, max_lod=max_lod)


def build():
    fig = Figure("furnace_colossus", body_path(), GIANT)
    hull, hips = furnace_body(fig)
    crown(fig, hull, hips)
    shoulders(fig)
    arms(fig)
    legs(fig, hips)
    return fig


if __name__ == "__main__":
    mk.new_scene(1)
    done(build(), 2, (60000, 13760, 5000))
