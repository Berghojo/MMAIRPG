"""Schmiedeherr (Forge Overlord, level 30, boss): a walking cathedral forge. Tower head between glowing chimneys, a pointed
gorget over the sun-shaped furnace heart, boiler drums on the shoulders, bladed gauntlet shields, claws and red banners."""
from ashcoil_common import *  # noqa: F403
from furnace_colossus import Figure_back
from true_form import LEFT, RIGHT, iron_gauntlet

LORD = {"chest": (1, 0.98, 1), "neck": (1, 0.6, 1)}
for arm, s in SIDES:
    LORD.update({f"thigh_{arm}": (1, 0.86, 1), f"shin_{arm}": (1, 0.92, 1), f"thigh_{arm}.shift": (0.062 * s, -0.02, 0), f"upperarm_{arm}": (1, 1.08, 1),
                 f"forearm_{arm}": (1, 1.06, 1), f"upperarm_{arm}.shift": (0.235 * s, 0.035, -0.02)})


def torso(fig):
    hips, chest = fig.joints["pelvis"].y, fig.joints["chest"].y
    hull = Hull((0, 0, 0.02), ((chest - 0.03, 0.120), (chest + 0.02, 0.175), (chest + 0.11, 0.245), (chest + 0.22, 0.312), (chest + 0.32, 0.330), (chest + 0.40, 0.290), (chest + 0.45, 0.200)), 0.82, 30)
    hull.body(fig, "gunmetal", "chest")
    for s in (1, -1):
        hull.patch(fig, s * 0.62, s * 1.50, chest + 0.05, chest + 0.21, "gunmetal", "chest", 0.004, 0.016, "bronze")
        hull.patch(fig, s * 1.75, s * 2.95, chest + 0.06, chest + 0.36, "gunmetal", "chest", 0.004, 0.016, "bronze")
    heart = Vector((0, chest + 0.165, 0.272))
    m = mk.frame(heart, (0, 0.03, 1))
    fig.add([mk.ring(0.160, 0.128, -0.10, 0.030, 28, m), mk.ring(0.176, 0.150, -0.12, 0.008, 28, m)], "bronze", "chest")
    fig.add(mk.tube(0.130, -0.10, -0.004, 24, 0, m), "furnace", "chest")
    fig.add([mk.ring(0.074, 0.058, -0.004, 0.018, 20, m)] + [mk.box((0.100, 0, 0.006), (0.030, 0.009, 0.011), 0.003, 1, m @ Matrix.Rotation(TURN * k / 8, 4, "Z")) for k in range(8)], "gunmetal", "chest")
    fig.add(mk.lathe([(0, -0.02), (0.050, -0.01), (0.044, 0.016), (0.024, 0.032), (0, 0.038)], 14, m), "furnace", "chest")
    for k, reach in enumerate((0.285, 0.235, 0.33, 0.235)):
        a = math.pi / 2 * k + math.pi / 2
        d = m.to_3x3() @ Vector((math.cos(a), math.sin(a), 0))
        fig.add(tapered([heart + d * 0.150 + Vector((0, 0, 0.022)), heart + d * 0.200 + Vector((0, 0, 0.034)), heart + d * reach + Vector((0, 0, 0.010 if k != 2 else 0.0))], [0.022, 0.016, 0.002], 5, 0.6), "bronze", "chest")
    fig.add([tapered([heart + (m.to_3x3() @ Vector((math.cos(a), math.sin(a), 0))) * r + Vector((0, 0, 0.02)) for r in (0.160, 0.215)], [0.013, 0.002], 5) for a in (math.pi / 4 + math.pi / 2 * k for k in range(4))], "bronze", "chest", max_lod=1)
    studs(fig, m, 0.156, 0.026, 16, 0.009, "chest", "gunmetal")
    fig.add(mk.lathe([(0, 0), (0.105, 0), (0.115, 0.03), (0.085, 0.07), (0.112, 0.11), (0.088, 0.15), (0.125, 0.20), (0, 0.20)], 16, Matrix.Translation((0, hips + 0.03, 0.02)) @ UPRIGHT), "iron_pale", "spine")
    keel = Matrix.Translation((0, chest - 0.05, 0.150))
    fig.add(mk.slab([(-0.02, 0.10), (0.075, 0.09), (0.090, 0.03), (0.055, -0.07), (0.0, -0.15)], 0.040, 0.010, 1, keel), "bronze", "chest")
    return hull, hips, chest


def gorget(fig, chest):
    """The pointed collar plate over the heart, rising to the shoulders."""
    def surface(u, v):
        a = -1.75 + 3.5 * u
        s = a / 1.75
        dip = 0.095 * max(0.0, 1 - abs(s) * 1.9) ** 1.2
        top, bottom = chest + 0.475 + 0.02 * s * s, chest + 0.352 - dip + 0.05 * s * s
        y = top + (bottom - top) * v
        r = 0.255 + 0.100 * v
        return Vector((r * 1.03 * math.sin(a), y, 0.03 + r * 0.86 * math.cos(a) + 0.028 * dip / 0.095)), Vector((math.sin(a), 0.35, math.cos(a)))

    lame(fig, surface, "bronze", "chest", "gunmetal", 0.022, 26, 4, False, rim=0.013)
    lame(fig, lambda u, v: (Vector(surface(u, 0.12 + 0.52 * v)[0]) + Vector(surface(u, 0.3)[1]).normalized() * 0.020, surface(u, 0.3)[1]), "gunmetal", "chest", None, 0.010, 24, 3, False)
    fig.add(rivets([(Vector(surface(u, 0.80)[0]) + Vector(surface(u, 0.8)[1]).normalized() * 0.024, surface(u, 0.8)[1]) for u in (k / 15 for k in range(1, 15))], 0.012), "gunmetal", "chest", max_lod=0)
    p, n = surface(0.5, 0.45)
    fig.add(tapered([Vector(p) + Vector((0, 0.13, 0.02)), Vector(p) + Vector((0, 0.02, 0.055)), Vector(p) + Vector((0, -0.10, 0.03))], [0.004, 0.034, 0.004], 6, 0.6), "bronze", "chest")
    fig.add(ellipsoid(Vector(p) + Vector((0, 0.02, 0.070)), (0.016, 0.022, 0.012), 8, 6), "furnace", "chest", max_lod=1)
    for s in (1, -1):
        for u in (0.12, 0.26):
            q, qn = surface(0.5 + s * (0.5 - u), 0.0)
            fig.add(tapered([Vector(q) - Vector((0, 0.02, 0)), Vector(q) + Vector((s * 0.018, 0.055, 0.01)), Vector(q) + Vector((s * 0.012, 0.115, 0))], [0.020, 0.014, 0.002], 6), "bronze", "chest", max_lod=1)


def tower(fig):
    """Three-tiered head with an eye slit, spires and the burning chimney."""
    neck = fig.joints["neck"]
    c = Vector((0, neck.y + 0.085, 0.080))
    up = Matrix.Translation(c) @ UPRIGHT
    fig.add(mk.lathe([(0, -0.20), (0.185, -0.20), (0.178, -0.02), (0.165, 0.055), (0, 0.06)], 20, up), "gunmetal", "neck")
    fig.add([mk.ring(0.196, 0.14, -0.045, -0.010, 20, up), mk.ring(0.186, 0.14, 0.045, 0.072, 20, up)], "bronze", "neck", max_lod=1)
    head = [(0, 0.05), (0.140, 0.05), (0.146, 0.10), (0.138, 0.19), (0.120, 0.21), (0, 0.21)]
    fig.add(mk.lathe(head, 20, up), "gunmetal", "head")
    fig.add([mk.ring(0.160, 0.11, 0.074, 0.096, 20, up), mk.ring(0.164, 0.10, 0.178, 0.206, 20, up)], "bronze", "head")
    face = Matrix.Translation(c + Vector((0, 0.137, 0.138)))
    for s in (1, -1):
        slot = [face @ Vector((s * x, y, z)) for x, y, z in ((0.016, 0.002, 0.002), (0.046, 0.002, -0.006), (0.080, -0.002, -0.026))]
        fig.add(tapered(slot, [0.010, 0.012, 0.008], 8), "furnace", "head")
        fig.add([tapered([p + Vector((0, h, 0.007)) for p in slot], [0.0055, 0.0065, 0.0045], 8) for h in (0.017, -0.015)], "bronze", "head")
    fig.add(tapered([face @ Vector((0, 0.055, 0.010)), face @ Vector((0, 0.0, 0.026)), face @ Vector((0, -0.060, 0.012))], [0.010, 0.013, 0.004], 6), "bronze", "head")
    fig.add([mk.box((s * 0.034, -0.044, 0.004), (0.006, 0.020, 0.008), 0.002, 1, face) for s in (1, 0, -1)], "bronze", "head", max_lod=0)
    for k in range(8):
        a = TURN * (k + 0.5) / 8
        base = c + Vector((0.148 * math.sin(a), 0.195, 0.148 * math.cos(a)))
        tall = 0.115 if k in (0, 7) else 0.075
        fig.add(tapered([base, base + Vector((0.016 * math.sin(a), tall * 0.45, 0.016 * math.cos(a))), base + Vector((0.004 * math.sin(a), tall, 0.004 * math.cos(a)))], [0.019, 0.014, 0.002], 6), "bronze", "head")
    chimney(fig, c + Vector((0, 0.20, 0)), (0, 1, 0), 0.34, 0.074, "head", True, 1, 1.42)
    fig.add([tapered([c + Vector((0.10 * math.sin(a), 0.19, 0.10 * math.cos(a))), c + Vector((0.105 * math.sin(a), 0.30, 0.105 * math.cos(a))), c + Vector((0.078 * math.sin(a), 0.42, 0.078 * math.cos(a)))], [0.010, 0.010, 0.006], 5) for a in (TURN * k / 4 + 0.785 for k in range(4))], "bronze", "head", max_lod=1)


def chimneys(fig, chest):
    for s in (1, -1):
        chimney(fig, (s * 0.285, chest + 0.37, -0.10), (s * 0.10, 1, -0.05), 0.50, 0.064, "chest", True, 1, 1.5)
        chimney(fig, (s * 0.135, chest + 0.39, -0.20), (s * 0.03, 1, -0.16), 0.38, 0.046, "chest", False, 3)


def shoulders(fig):
    for side, s in SIDES:
        at = Vector(fig.joints[f"upperarm_{side}"])
        c = at + Vector((s * 0.035, 0.055, 0))
        up = Matrix.Translation(c) @ UPRIGHT
        bone = f"shoulder_{side}"
        fig.add(mk.lathe([(0, -0.10), (0.140, -0.10), (0.152, -0.07), (0.150, 0.085), (0.120, 0.120), (0.060, 0.135), (0, 0.135)], 20, up), "gunmetal", bone)
        fig.add(mk.ring(0.166, 0.13, 0.070, 0.098, 20, up), "bronze", bone)
        studs(fig, up, 0.166, 0.084, 12, 0.010, bone, "gunmetal")

        def skirt(u, v, c=c, s=s):
            a = -0.65 + (math.pi + 1.3) * u
            wave = 0.030 * abs(math.sin(2 * a))
            r = 0.158 + 0.045 * v
            return c + Vector((s * r * math.sin(a), -0.035 - (0.110 + wave) * v, r * math.cos(a))), Vector((s * math.sin(a), 0.3, math.cos(a)))

        lame(fig, skirt, "gunmetal", bone, "bronze", 0.018, 20, 3, True, rim=0.013)
        for a in (0.5, 1.57, 2.64):
            p = c + Vector((s * 0.165 * math.sin(a), 0.02, 0.165 * math.cos(a)))
            n = Vector((s * math.sin(a), 0, math.cos(a)))
            fig.add(mk.slab([(0, 0.055), (0.018, 0.045), (0.022, -0.02), (0.0, -0.060)], 0.024, 0.006, 1, on(p, n)), "bronze", bone, max_lod=1)
        chimney(fig, c + Vector((s * 0.015, 0.12, 0)), (s * 0.03, 1, 0), 0.27, 0.050, bone, False, 3, 1.5)


def arms(fig):
    ball(fig, "upperarm_l", 0.088, "iron_pale")
    limb(fig, "upperarm_l", "forearm_l", [(0, 0.10), (0.060, 0.12), (0.072, 0.40), (0.062, 0.86), (0, 0.90)], "gunmetal", 14)
    for t in (0.50, 0.66):
        cuff(fig, "upperarm_l", "forearm_l", t, 0.078, 0.020, "bronze", 0.010)
    fig.add([tapered([Vector(fig.joints["upperarm_l"]).lerp(fig.joints["forearm_l"], t) + Vector((0, 0, z)) for t in (0.15, 0.95)], [0.014, 0.014], 7) for z in (0.074, -0.074)], "bronze", "upperarm_l", mirror=True, max_lod=1)
    ball(fig, "forearm_l", 0.074, "iron_pale")
    m, length = gauntlet(fig, "forearm_l", "hand_l", 0.094, 0.108, 0.06, 0.95, True, (0.08, 0.90), 0.036)
    out = m.to_3x3().inverted() @ Vector((1, 0, 0.10))
    shield = m @ Matrix.Rotation(math.atan2(out.y, out.x), 4, "Z") @ Matrix.Translation((0.125, 0, 0))
    outline = [(-0.36, 0.030), (-0.26, 0.105), (-0.14, 0.085), (0.00, 0.128), (0.16, 0.110), (0.24, 0.145), (0.36, 0.080), (0.50, 0.0)]
    outline = outline + [(z, -y) for z, y in reversed(outline[:-1])]
    slab = [(z + length * 0.45, y) for z, y in outline]
    fig.add(mk.slab(slab, 0.013, 0.004, 1, shield), "gunmetal", "forearm_l", mirror=True)
    fig.add(mk.sweep(0.013, [shield @ Vector((0.004, y, z)) for z, y in slab], 6, closed=True), "bronze", "forearm_l", mirror=True)
    inner = [(length * 0.45 + z * 0.62, y * 0.58) for z, y in outline]
    fig.add(mk.slab(inner, 0.010, 0.004, 1, shield @ Matrix.Translation((0.014, 0, 0))), "iron_pale", "forearm_l", mirror=True, max_lod=1)
    fig.add(tapered([shield @ Vector((0.030, 0, length * 0.45 + z)) for z in (-0.22, 0.02, 0.32)], [0.004, 0.018, 0.003], 5), "bronze", "forearm_l", mirror=True, max_lod=1)
    normal = shield.to_3x3() @ Vector((1, 0, 0))
    fig.add(rivets([(shield @ Vector((0.016, y * 0.80, length * 0.45 + z * 0.84)), normal) for z, y in outline if abs(y) > 0.07], 0.011), "bronze", "forearm_l", mirror=True, max_lod=0)
    ball(fig, "hand_l", 0.056, "iron_pale", max_lod=1)
    for side in (LEFT, RIGHT):
        iron_gauntlet(fig, 0.36, [0.30, 0.36, 0.42, 0.5], "gunmetal", "bronze", "iron_pale", side, 0.08, 0.25, 1.3)


def hips_and_legs(fig, hips):
    rows = [[Vector((w * math.sin(a), hips + y, 0.02 + d * math.cos(a))) for a in (TURN * k / 18 for k in range(18))] for y, w, d in ((0.07, 0.175, 0.145), (0.02, 0.235, 0.175), (-0.05, 0.205, 0.160), (-0.13, 0.080, 0.090))]
    fig.add(loft(rows), "gunmetal", "pelvis")
    fig.add(mk.sweep(0.022, [Vector((0.243 * math.sin(a), hips + 0.030, 0.02 + 0.184 * math.cos(a))) for a in (TURN * k / 26 for k in range(26))], 7, closed=True), "bronze", "pelvis")
    weights = lambda p: fig.coat_weights(p, hips + 0.03)  # noqa: E731
    front = [(hips + 0.12, 0.092, 0.225), (hips - 0.10, 0.104, 0.252), (hips - 0.32, 0.112, 0.262), (hips - 0.52, 0.108, 0.262), (hips - 0.68, 0.020, 0.255)]
    tabard(fig, front, "banner_red", weights, "bronze", 0.05, 0.012, settled=0.009)
    crest = Matrix.Translation((0, hips - 0.27, 0.296)) @ Matrix.Rotation(-0.03, 4, "X")
    fig.add(gear(0.066, 10, 0.006, crest, 0.62, 0.20), "bronze", weights=weights, max_lod=1)
    fig.add([mk.box((0, -0.005, 0), (0.008, 0.095, 0.005), 0.002, 1, crest), mk.box((0, 0.012, 0), (0.044, 0.007, 0.005), 0.002, 1, crest)], "bronze", weights=weights, max_lod=1)
    tabard(Figure_back(fig), [(hips + 0.06, 0.120, 0.170), (hips - 0.16, 0.130, 0.200), (hips - 0.46, 0.105, 0.205)], "banner_red", weights, "bronze", 0.10, settled=0.012)
    for s in (1, -1):
        side = Matrix.Translation((s * 0.205, 0, 0.03)) @ Matrix.Rotation(s * 0.62, 4, "Y")
        turned = Turned(fig, side)
        tabard(turned, [(hips - 0.02, 0.080, 0.150), (hips - 0.22, 0.098, 0.180), (hips - 0.47, 0.094, 0.185)], "banner_red", lambda p, s=s: hip_cloth(p, hips, s), "bronze", 0.10)
        plate_frame = side @ Matrix.Translation((0, hips - 0.095, 0.172)) @ Matrix.Rotation(-0.10, 4, "X")
        bone = "thigh_l" if s > 0 else "thigh_r"
        fig.add(mk.box((0, 0, 0), (0.088, 0.105, 0.016), 0.008, 1, plate_frame), "gunmetal", bone)
        fig.add([mk.box((0, t * 0.100, 0.010), (0.094, 0.013, 0.016), 0.005, 1, plate_frame) for t in (1, -1)] + [mk.box((t * 0.084, 0, 0.010), (0.011, 0.100, 0.014), 0.004, 1, plate_frame) for t in (1, -1)], "bronze", bone)
        fig.add(rivets([(plate_frame @ Vector((x, y, 0.027)), plate_frame.to_3x3() @ Vector((0, 0, 1))) for x in (-0.07, 0.07) for y in (-0.1, 0.1)], 0.011), "gunmetal", bone, max_lod=0)
    ball(fig, "thigh_l", 0.098, "iron_pale")
    limb(fig, "thigh_l", "shin_l", [(0, 0.10), (0.082, 0.12), (0.094, 0.40), (0.080, 0.88), (0, 0.92)], "gunmetal", 16)
    ball(fig, "shin_l", 0.082, "iron_pale")
    knee = Vector(fig.joints["shin_l"])
    lame(fig, bowl(knee + Vector((0, -0.01, 0.005)), (0.108, 0.125, 0.118), -1.15, 1.15, 0.75, 2.25), "gunmetal", "shin_l", "bronze", 0.016, 10, 6, False, mirror=True, rim=0.010)
    fig.add(tapered([knee + Vector((0, 0.10, 0.085)), knee + Vector((0, 0.03, 0.150)), knee + Vector((0, -0.07, 0.115))], [0.005, 0.022, 0.004], 6), "bronze", "shin_l", mirror=True, max_lod=1)
    limb(fig, "shin_l", "foot_l", [(0, 0.10), (0.080, 0.12), (0.112, 0.34), (0.106, 0.70), (0.122, 0.96), (0, 1.0)], "gunmetal", 18)
    plate(fig, "shin_l", "foot_l", 0.55, 0.0, (0.066, 0.125, 0.018), "gunmetal", 0.118, "bronze")
    plate(fig, "shin_l", "foot_l", 0.55, 1.65, (0.056, 0.115, 0.014), "gunmetal", 0.110, "bronze", max_lod=1)
    plate(fig, "shin_l", "foot_l", 0.55, math.pi, (0.060, 0.115, 0.014), "gunmetal", 0.108, "bronze", max_lod=1)
    cuff(fig, "shin_l", "foot_l", 0.90, 0.136, 0.040, "bronze", 0.016, 18)
    boot(fig, 0.105, 0.36, 0.110, 3)


def hip_cloth(p, hips, s):
    free = smooth(0.05, 0.35, hips - p.y)
    cloth, thigh = ("coat_l", "thigh_l") if s > 0 else ("coat_r", "thigh_r")
    return {thigh: 1.0 - 0.45 * free, cloth: 0.45 * free} if free > 0.01 else {thigh: 1.0}


class Turned(Figure_back):
    """Adds pieces moved by a matrix."""

    def __init__(self, fig, matrix):
        super().__init__(fig)
        self.matrix = matrix

    def add(self, bm, material, weights=None, max_lod=2):
        pieces = bm if isinstance(bm, list) else [bm]
        for piece in pieces:
            for v in piece.verts:
                v.co = self.matrix @ v.co
        self.fig.add(pieces, material, weights=weights, max_lod=max_lod)


def build():
    fig = Figure("forge_overlord", body_path(), LORD)
    _, hips, chest = torso(fig)
    gorget(fig, chest)
    tower(fig)
    chimneys(fig, chest)
    shoulders(fig)
    arms(fig)
    hips_and_legs(fig, hips)
    return fig


if __name__ == "__main__":
    mk.new_scene(1)
    done(build(), 3, (30000, 10500, 3000))
