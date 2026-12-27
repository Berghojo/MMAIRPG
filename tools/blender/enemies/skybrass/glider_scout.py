"""Gleiter-Spaeher (Skybrass Glider Scout, level 45): flying cap and goggles, red scarf, navy flight armour with ivory
shoulders and split coat skirts; two mechanical sail wings on brass hubs fold and spread on their own bones."""
from skybrass_common import *  # noqa: F403

SLIM = {"chest": (0.92, 1.0, 0.94), "spine": (0.92, 1.0, 0.94), "upperarm_l": (0.90, 1.0, 0.90), "upperarm_r": (0.90, 1.0, 0.90),
        "thigh_l": (0.94, 1.0, 0.94), "thigh_r": (0.94, 1.0, 0.94)}
RIBS = (((0.16, 0.115), (0.40, 0.075), (0.70, -0.070)), ((0.13, 0.03), (0.33, -0.12), (0.535, -0.330)), ((0.09, -0.04), (0.21, -0.24), (0.330, -0.500)), ((0.045, -0.10), (0.090, -0.32), (0.115, -0.590)))


def rib_point(k, t):
    a, b, c = (Vector((x, y, 0)) for x, y in RIBS[k])
    hub = Vector((0, 0, 0))
    points = [hub, a, b, c]
    x = min(t * 3, 2.9999)
    i = int(x)
    p = points[i].lerp(points[i + 1], x - i)
    return p + Vector((0, 0, -0.10 * t * t))


def wings(fig):
    """Bat-like sails spread sideways in the bind pose; the engine folds them against the back on the ground."""
    c = Vector(fig.joints["chest"])
    for side in (1, -1):
        s = "l" if side > 0 else "r"
        hub = Vector((side * 0.165, c.y + 0.195, c.z - 0.185))
        fig.joint(f"wing_{s}", "chest", hub)
        bone = f"wing_{s}"

        def at(p, side=side, hub=hub):
            return hub + Vector((side * p.x, p.y, p.z))

        fig.add([mk.tube(0.046, -0.034, 0.034, 14, 0.008, mk.frame(hub, (0, 0, 1))), mk.ring(0.056, 0.040, -0.012, 0.012, 14, mk.frame(hub, (0, 0, 1)))], GOLD, bone)
        fig.add(gear(0.040, 10, 0.008, on(hub + Vector((0, 0, 0.040)), (0, 0, 1))), "bronze", bone, max_lod=1)
        fig.add(mk.sweep(0.017, [hub, Vector((side * 0.10, c.y + 0.16, c.z - 0.170)), Vector((0, c.y + 0.13, c.z - 0.165))], 8), GOLD, "chest")
        for k in range(4):
            path = [at(rib_point(k, t / 9)) for t in range(10)]
            fig.add(tapered(path, [(0.0165 if k == 0 else 0.0115) * (1 - 0.66 * t / 9) for t in range(10)], 6), "spar", bone)
            tip = path[-1]
            fig.add(tapered([path[-2].lerp(tip, 0.4), tip, tip + (tip - path[-2]).normalized() * 0.055], [0.0095, 0.0085, 0.001], 6), GOLD, bone)
            fig.add([mk.ring(0.022 if k == 0 else 0.017, 0.006, -0.009, 0.009, 9, mk.frame(at(rib_point(k, t)), at(rib_point(k, t + 0.02)) - at(rib_point(k, t)))) for t in (0.333, 0.667)], GOLD, bone, max_lod=1)
        for k in range(3):
            def sail(u, v, k=k):
                t = 0.10 + 0.88 * v
                a, b = rib_point(k, t), rib_point(k + 1, t)
                p = a.lerp(b, u)
                p *= 1 - 0.20 * math.sin(math.pi * u) * v ** 3
                return at(p + Vector((0, 0, -0.045 * math.sin(math.pi * u) * v)))
            fig.add(mk.shell(solved(sail, hub + Vector((side * 0.2, -0.2, 0.6))), 6, 9, 0.006), "wing_sail", bone)
        def rootward(u, v):
            return at(rib_point(3, 0.12 + 0.70 * v).lerp(Vector((-0.050, -0.06 - 0.30 * v, -0.02)), u))
        fig.add(mk.shell(solved(rootward, hub + Vector((0, -0.2, 0.6))), 3, 6, 0.006), "wing_sail", bone, max_lod=1)
    m = Matrix.Translation(Vector((0, c.y - 0.02, c.z - 0.175))) @ UPRIGHT
    fig.add(mk.lathe([(0, -0.06), (0.040, -0.055), (0.052, -0.02), (0.052, 0.17), (0.036, 0.205), (0, 0.21)], 14, m), "bronze", "chest")
    fig.add([mk.ring(0.058, 0.048, z, z + 0.016, 14, m) for z in (0.0, 0.13)], GOLD, "chest", max_lod=1)
    for s in (1, -1):
        fig.add(mk.lathe([(0, -0.02), (0.020, -0.02), (0.026, -0.08), (0.019, -0.085), (0, -0.05)], 10, Matrix.Translation(Vector((s * 0.052, c.y - 0.06, c.z - 0.180))) @ UPRIGHT), GOLD, "chest", max_lod=1)


def build():
    fig = Figure("glider_scout", body_path(), SLIM)
    human_head(fig)
    hips, neck = fig.joints["pelvis"].y, fig.joints["neck"].y
    trousers(fig, "cloth_black", lift=0.011)
    jacket(fig, "navy", lift=0.012, sleeve_end=0.9)
    gown(fig, "navy", GOLD, hips + 0.05, lambda a: 0.56 + 0.05 * math.cos(a), (0.34, 2.75), 0.13, 0.018, 5, 0.012, None, 22, 8, 0.010, 0.0085)
    gown(fig, "navy", GOLD, hips + 0.05, lambda a: 0.56 + 0.05 * math.cos(a), (TURN - 2.75, TURN - 0.34), 0.13, 0.018, 5, 0.012, None, 22, 8, 0.010, 0.0085)
    axis = fig.torso()

    def breast(u, v):
        s = 2 * u - 1
        top, low = neck - 0.075 - 0.020 * (1 - abs(s)), 1.13 + 0.05 * abs(s)
        p, d = fig.surface(axis, top + (low - top) * v, s * 1.15, 0.020)
        return p + d * 0.012 * (1 - abs(s)) * math.sin(math.pi * v)

    front = solved(breast, Vector((0, 1.25, axis[0].z)))
    plate_on(fig, front, "chest", "navy", GOLD, 0.011, 16, 7, 0.0065)
    ship_wheel(fig, on(front(0.5, 0.42)[0] + front(0.5, 0.42)[1] * 0.018, front(0.5, 0.42)[1]), 0.036, GOLD, "chest")
    torso_strap(fig, [(1.06, -0.95), (1.22, -0.35), (1.36, 0.30), (neck - 0.05, 0.85)], "leather_brown", 0.034, 0.038)
    torso_strap(fig, [(1.06, 0.95), (1.22, 0.35), (1.36, -0.30), (neck - 0.05, -0.85)], "leather_brown", 0.034, 0.034)
    belt(fig, hips + 0.075, "leather_brown", GOLD, 0.055, 1.35, 0.030)
    pouch(fig, 0.80, hips + 0.02, "leather_brown", 1.15, GOLD)
    pouch(fig, -0.80, hips + 0.02, "leather_brown", 1.15, GOLD)
    round_pauldron(fig, 0.86, emblem=None, mirror=True, spread=1.45)
    limb(fig, "forearm_l", "hand_l", [(0, 0.10), (0.050, 0.12), (0.056, 0.34), (0.046, 0.92), (0, 0.96)], "leather_dark", 14)
    m, length = along(fig, "forearm_l", "hand_l")
    fig.add([mk.ring(r, 0.040, (t - 0.022) * length, (t + 0.022) * length, 14, m) for t, r in ((0.18, 0.058), (0.55, 0.058), (0.90, 0.053))], GOLD, "forearm_l", mirror=True, max_lod=1)
    gloves(fig, "leather_dark")
    boots(fig, "leather_brown", top=0.40, trim=GOLD, cuff="leather_dark", cap="bronze", size=0.96)
    greaves(fig, 0.98)
    scarf(fig, "cloth_red")
    aviator_hood(fig, "leather_brown")
    goggles(fig, on_brow=True)
    eye_glasses(fig)
    wings(fig)
    return fig


def eye_glasses(fig):
    """Dark flight lenses over the eyes."""
    for side in (1, -1):
        eye, _ = eye_point(fig, side)
        frame = on(eye + Vector((side * 0.002, 0.002, 0.014)), (side * 0.22, 0, 1))
        fig.add(mk.ring(0.0215, 0.0165, -0.004, 0.006, 12, frame), "leather_dark", "head", max_lod=1)
        fig.add(dome(0.0185, 0.006, 10, 2, frame), "eye_dark", "head")
    a, _ = eye_point(fig, 1)
    b, _ = eye_point(fig, -1)
    fig.add(mk.sweep(0.0035, [a + Vector((-0.018, 0.004, 0.020)), (a + b) / 2 + Vector((0, 0.006, 0.026)), b + Vector((0.018, 0.004, 0.020))], 5), "leather_dark", "head", max_lod=1)


if __name__ == "__main__":
    mk.new_scene(1)
    done(build(), 1, (55000, 12800, 4400))
