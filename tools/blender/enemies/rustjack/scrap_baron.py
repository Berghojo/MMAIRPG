"""Rustjack-Schrottbaron (Scrap Baron, level 10, boss): torn cream coat with a white fur collar, grey beard, a boiler
with pipes and valve wheel on the back and an oversized steam-driven right arm."""
import math
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
from rustjack_common import *  # noqa: E402,F403

STOUT = {"chest": (1.16, 1.02, 1.18), "spine": (1.20, 1.0, 1.26), "pelvis": (1.12, 1.0, 1.14), "neck": (1.12, 0.85, 1.1), "head": (1.0, 1.0, 1.0),
         "upperarm_l": (1.12, 1.0, 1.12), "forearm_l": (1.16, 1.0, 1.16), "hand_l": (1.15, 1.08, 1.15), "upperarm_r": (1.45, 1.04, 1.45),
         "forearm_r": (1.62, 1.08, 1.62), "hand_r": (1.72, 1.42, 1.72), "upperarm_r.shift": (-0.045, 0.0, 0.0)}
for limb in ("l", "r"):
    STOUT.update({f"thigh_{limb}": (1.12, 0.96, 1.12), f"shin_{limb}": (1.18, 0.98, 1.18), f"foot_{limb}": (1.14, 1.0, 1.10)})


def fur_collar(fig):
    """Broad fur roll over the shoulders that runs down both lapels, laid out tuft by tuft."""
    n = fig.joints["neck"]
    spine = []
    for k in range(29):
        a = -math.pi + 2 * math.pi * k / 28
        front = smooth(2.0, math.pi, abs(a))
        x = math.sin(a) * 0.185 * (1.0 - 0.35 * front) + math.copysign(0.030 * front, a)
        z = n.z - 0.012 - math.cos(a) * 0.150 - 0.012 * front
        y = n.y + 0.030 - 0.045 * abs(math.sin(a)) - 0.20 * front
        spine.append(Vector((x, y, z)))
    hold = {"chest": 0.85, "neck": 0.15}
    fig.add(tapered(spine, [0.018] + [0.046] * 27 + [0.018], 8, 0.9), "fur_white", weights=lambda p: hold)
    centre = Vector((0, n.y - 0.02, n.z))
    for row, (length, droop, size) in enumerate(((0.066, -0.050, 0.034), (0.058, 0.004, 0.032), (0.034, 0.040, 0.028))):
        for k in range(1, 28):
            p = spine[k] + (spine[min(k + 1, 28)] - spine[k]) * (0.33 * row)
            out = Vector((p.x - centre.x, 0, p.z - centre.z)).normalized()
            stretch = 1.0 + 0.16 * math.sin(k * 2.3 + row)
            tip = p + out * length * stretch + Vector((0, droop * stretch, 0))
            mid = p + out * length * 0.62 + Vector((0, droop * 0.25 + 0.012, 0))
            fig.add(tapered([p, mid, tip], [size, size * 0.9, 0.008], 6, 0.75), "fur_white", weights=lambda q: hold, max_lod=1 if row != 1 else 2)


def boiler(fig):
    """Upright boiler on the right half of the back: safety valve, pressure pipes and the valve wheel at the side."""
    c = fig.joints["chest"]
    base = Vector((-0.115, c.y - 0.02, c.z - 0.245))
    m = Matrix.Translation(base) @ Matrix.Rotation(-math.pi / 2, 4, "X")
    fig.add(mk.lathe([(0, -0.09), (0.060, -0.085), (0.098, -0.055), (0.112, 0.0), (0.112, 0.34), (0.098, 0.39), (0.055, 0.42), (0, 0.425)], 18, m), "rust", "chest")
    fig.add([mk.ring(0.121, 0.108, z, z + 0.022, 18, m) for z in (0.0, 0.155, 0.315)], "brass", "chest")
    fig.add(rivets([(base + Vector((0.114 * math.sin(a), y, 0.114 * math.cos(a))), Vector((math.sin(a), 0, math.cos(a)))) for y in (0.05, 0.13, 0.21, 0.29)
                    for a in (2 * math.pi * k / 8 + 0.2 for k in range(8)) if math.cos(a) < 0.5], 0.008), "brass", "chest", max_lod=0)
    fig.add([mk.tube(0.050, 0.41, 0.50, 14, 0.004, m), mk.ring(0.062, 0.046, 0.425, 0.445, 14, m),
             mk.lathe([(0, 0.496), (0.066, 0.498), (0.072, 0.512), (0.066, 0.545), (0.044, 0.574), (0.018, 0.588), (0.014, 0.602), (0, 0.606)], 14, m)], "brass", "chest")
    grate = on(base + Vector((0, 0.07, -0.113)), (0, 0, -1))
    fig.add(mk.box((0, 0, -0.002), (0.046, 0.032, 0.006), 0.004, 1, grate), "ember", "chest")
    fig.add([mk.box((0, s * 0.036, 0.004), (0.056, 0.008, 0.012), 0.003, 1, grate) for s in (1, -1)] +
            [mk.box((x, 0, 0.004), (0.005, 0.036, 0.010), 0.002, 1, grate) for x in (-0.052, -0.026, 0, 0.026, 0.052)], "iron", "chest", max_lod=1)
    side = base + Vector((-0.150, 0, 0.0))
    fig.add([mk.sweep(0.026, [base + Vector((-0.02, 0.30, -0.02)), side + Vector((0.0, 0.33, 0)), side + Vector((-0.012, 0.42, 0)), side + Vector((-0.012, 0.50, 0)),
                              side + Vector((0.03, 0.545, 0)), side + Vector((0.075, 0.53, 0))], 9)], "brass", "chest")
    fig.add([mk.sweep(0.022, [side + Vector((-0.010, 0.36, 0)), side + Vector((-0.020, 0.16, -0.01)), side + Vector((-0.020, -0.16, -0.01)),
                              side + Vector((0.02, -0.26, 0.0)), base + Vector((0.0, -0.22, 0.02)), base + Vector((0.0, -0.05, 0.0))], 9)], "brass", "chest")
    for y in (0.24, 0.04, -0.12):
        fig.add(mk.ring(0.032, 0.020, -0.012, 0.012, 12, Matrix.Translation(side + Vector((-0.018, y, -0.008))) @ Matrix.Rotation(-math.pi / 2, 4, "X")), "iron", "chest", max_lod=1)
    hub = mk.frame(side + Vector((-0.068, 0.14, -0.02)), (-0.85, 0.0, 0.53))
    fig.add(valve_wheel(0.088, hub, 5, 0.012), "rust", "chest")
    fig.add(mk.tube(0.012, -0.06, 0.0, 8, 0.002, hub), "iron", "chest", max_lod=1)
    left = Vector((0.085, c.y - 0.06, c.z - 0.205))
    fig.add([mk.lathe([(0, -0.02), (0.046, -0.01), (0.056, 0.02), (0.056, 0.24), (0.040, 0.275), (0, 0.285)], 12, Matrix.Translation(left) @ Matrix.Rotation(-math.pi / 2, 4, "X"))],
            "iron", "chest")
    fig.add([mk.ring(0.063, 0.052, z, z + 0.016, 12, Matrix.Translation(left) @ Matrix.Rotation(-math.pi / 2, 4, "X")) for z in (0.03, 0.20)], "brass", "chest", max_lod=1)
    fig.add(mk.sweep(0.013, [left + Vector((0, 0.27, 0)), left + Vector((-0.02, 0.35, 0)), left + Vector((-0.10, 0.36, 0)), base + Vector((0.05, 0.36, 0))], 7), "brass", "chest", max_lod=1)
    for x in (-0.135, 0.105):
        fig.add(mk.box((x, c.y + 0.10, c.z - 0.13), (0.022, 0.17, 0.018), 0.004, 1), "leather_dark", "chest", max_lod=1)


def steam_arm(fig):
    """The right arm: a brass and iron exoskeleton as thick as a thigh with a fist of plates."""
    shoulder, elbow, wrist = fig.joints["upperarm_r"], fig.joints["forearm_r"], fig.joints["hand_r"]
    upper, fore = (Vector(shoulder), Vector(elbow)), (Vector(elbow), Vector(wrist))
    hold = {"shoulder_r": 0.5, "upperarm_r": 0.5}
    tilt = Matrix.Rotation(0.38, 4, "Z").to_3x3()

    def cop(u, v, grow=0.0, drop=0.0, r=0.158):
        a, polar = 2 * math.pi * u, 1.42 * v
        d = tilt @ Vector((math.sin(polar) * math.cos(a), math.cos(polar), math.sin(polar) * math.sin(a)))
        return shoulder + Vector((-0.012 - drop * 0.4, 0.016 - drop, 0)) + d * (r + grow), d

    fig.add(mk.shell(cop, 24, 6, 0.011), "rust", weights=lambda p: hold)
    fig.add(mk.shell(lambda u, v: cop(u, 0.55 + 0.45 * v, 0.010, 0.062), 24, 3, 0.011), "iron", weights=lambda p: {"shoulder_r": 0.25, "upperarm_r": 0.75})
    for drop, grow, r in ((0.0, 0.012, 0.012), (0.062, 0.022, 0.012)):
        fig.add(mk.sweep(r, [cop(k / 24, 1.0, grow, drop)[0] for k in range(24)], 6, closed=True), "brass", weights=lambda p, d=drop: hold if d == 0 else {"upperarm_r": 0.75, "shoulder_r": 0.25})
    fig.add(rivets([cop(k / 12, 0.80, 0.010) for k in range(12)], 0.009), "brass", weights=lambda p: hold, max_lod=0)
    p, n = cop(0.72, 0.5, 0.010)
    fig.add([mk.ring(0.040, 0.028, -0.006, 0.014, 14, on(p, n))], "brass", weights=lambda q: hold, max_lod=1)
    fig.add(dome(0.030, 0.008, 12, 2, on(p, n)), "ember", weights=lambda q: hold)

    fig.band(upper, 0.30, 1.02, "leather_dark", lift=0.012, thickness=0.012, nu=16, nv=3, bone="upperarm_r")
    for t in (0.62, 0.86):
        fig.band(upper, t - 0.05, t + 0.05, "iron", lift=0.026, thickness=0.010, nu=16, nv=1, bone="upperarm_r", max_lod=1)
    fig.add(mk.tube(0.062, -0.085, 0.085, 14, 0.008, mk.frame(elbow, (0, 0, 1))), "brass", "forearm_r")
    fig.add(gear(0.072, 11, 0.012, on(elbow + Vector((0, 0, 0.092)), (0, 0, 1))), "rust", "forearm_r", max_lod=1)

    along = (wrist - elbow).normalized()
    drum = mk.frame(elbow, along)
    reach = (wrist - elbow).length
    fig.add(mk.lathe([(0, 0.05), (0.082, 0.05), (0.112, 0.085), (0.118, reach * 0.55), (0.128, reach * 0.62), (0.128, reach * 0.90), (0.104, reach * 0.98), (0, reach * 0.98)], 18, drum),
            "rust", "forearm_r")
    fig.add([mk.ring(0.128, 0.108, 0.085, 0.112, 18, drum), mk.ring(0.139, 0.120, reach * 0.60, reach * 0.60 + 0.026, 18, drum),
             mk.ring(0.139, 0.120, reach * 0.86, reach * 0.86 + 0.028, 18, drum)], "brass", "forearm_r")
    for a in (0.5, 2.1, 3.6, 5.2):
        d = drum.to_3x3() @ Vector((math.cos(a), math.sin(a), 0))
        start = elbow + d * 0.128
        fig.add([mk.sweep(0.015, [start + along * 0.10, start + along * reach * 0.56], 7)], "iron", "forearm_r", max_lod=1)
        plate = on(elbow + d * 0.130 + along * reach * 0.76, d, -along)
        fig.add(mk.box((0, 0, 0), (0.044, 0.030, 0.012), 0.006, 1, plate), "iron", "forearm_r", max_lod=1)
        fig.add(mk.ring(0.017, 0.009, 0.008, 0.022, 9, plate), "brass", "forearm_r", max_lod=0)
    vent = on(elbow + Vector((-0.115, 0.0, 0.05)) + along * reach * 0.34, (-0.92, 0.1, 0.4), -along)
    fig.add(mk.box((0, 0, 0), (0.030, 0.050, 0.010), 0.004, 1, vent), "ember", "forearm_r")
    fig.add([mk.box((0, y, 0.006), (0.036, 0.0055, 0.010), 0.002, 1, vent) for y in (-0.052, -0.026, 0, 0.026, 0.052)], "brass", "forearm_r", max_lod=1)

    fig.body(lambda q, w: w("hand_r") > 0.35, "iron", lift=0.006, drape=4)
    down = (fig.rot["hand_r"] @ Vector((0, -1, 0))).normalized()
    out = Vector((-1, 0.25, 0)).normalized()
    plate = on(wrist + down * 0.075 + out * 0.052, out, -down)
    fig.add(mk.box((0, 0, 0), (0.082, 0.066, 0.016), 0.009, 1, plate), "rust", "hand_r")
    fig.add([mk.box((0, -0.060, 0.006), (0.088, 0.013, 0.018), 0.005, 1, plate), mk.box((0, 0.058, 0.006), (0.088, 0.011, 0.018), 0.005, 1, plate)], "brass", "hand_r")
    for x in (-0.060, -0.020, 0.020, 0.060):
        fig.add(mk.box((x, -0.100, 0.004), (0.0165, 0.026, 0.014), 0.007, 1, plate), "brass", "hand_r", max_lod=1)
    fig.add(rivets([(plate @ Vector((x, y, 0.016)), out) for x in (-0.055, 0.055) for y in (-0.028, 0.028)], 0.008), "brass", "hand_r", max_lod=0)


def build():
    fig = Figure("scrap_baron", body_path(), STOUT)
    waist, neck = fig.joints["spine"].y - 0.02, fig.joints["neck"].y
    human_head(fig)
    beard(fig, "hair_grey", length=0.075, width=1.3)
    trousers(fig, "cloth_black", lift=0.013)
    boots(fig, "leather_dark", top=0.42, cap="leather_brown")
    jacket(fig, "leather_dark", lift=0.014, sleeves=False, hem=0.96)
    fig.body(lambda p, w: w("upperarm_l") + w("forearm_l") + w("shoulder_l") > 0.5 and w("hand_l") < 0.3, "coat_cream", lift=0.018, drape=14)
    fig.body(lambda p, w: 1.0 < p[1] < neck + 0.01 and p[2] < 0.035 and w("upperarm_l") + w("upperarm_r") + w("head") < 0.6, "coat_cream", lift=0.024, drape=14)
    fig.body(lambda p, w: w("upperarm_r") + w("forearm_r") > 0.4 and w("hand_r") < 0.6, "leather_dark", lift=0.006, drape=6)
    gloves(fig, "leather_dark", lift=0.005)
    lapels(fig, waist, neck, "coat_cream", "leather_patch")
    turn = 2 * math.pi
    coat_tails(fig, "coat_cream", top=waist + 0.03, hem=0.22, gap=0.50, ragged=0.07, nu=52, flare=0.17, folds=8,
               panels=[(0.50, 0.95, "coat_cream"), (0.95, 1.45, "coat_brown"), (1.45, 2.75, "coat_cream"), (2.75, 3.35, "canvas"), (3.35, 4.6, "coat_cream"),
                       (4.6, 5.1, "canvas"), (5.1, turn - 0.50, "coat_cream")], settled=True)
    tabard(fig, "cloth_red", waist - 0.03, 0.50, 0.30, 0.08, lift=0.022, settled=True)
    belt(fig, waist, "leather_dark", width=0.07, big=1.6, lift=0.036)
    torso_strap(fig, [(waist, -0.6), (waist + 0.16, -0.18), (waist + 0.30, 0.30)], "leather_brown", 0.045, 0.018)
    pouch(fig, 0.85, waist - 0.03, "leather_brown", size=1.35)
    pouch(fig, -0.85, waist - 0.03, "leather_patch", size=1.35)
    bracers(fig_left_only(fig), "leather_dark", "brass")
    scarf(fig, "cloth_red")
    fur_collar(fig)
    aviator_hood(fig, "leather_brown")
    goggles(fig, on_brow=True)
    boiler(fig)
    steam_arm(fig)
    return fig


def fig_left_only(fig):
    """Adds pieces without their mirrored twin: the right forearm belongs to the machine."""
    class LeftOnly:
        def __getattr__(self, name):
            return getattr(fig, name)

        def add(self, *args, **options):
            fig.add(*args, **{**options, "mirror": False})

        def band(self, *args, **options):
            fig.band(*args, **{**options, "mirror": False})
    return LeftOnly()


if __name__ == "__main__":
    mk.new_scene(1)
    finish(build(), tile=3, budgets=(28000, 9500, 2800))
