"""Rustjack-Kesselbrecher (Boiler Bruiser, level 8, elite): a bare-armed giant with a copper boiler plate and chimney
on the right shoulder, riveted steam gauntlets, knee armour and a torn tabard."""
import math
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
from rustjack_common import *  # noqa: E402,F403

HULKING = {"chest": (1.28, 1.02, 1.26), "spine": (1.26, 1.0, 1.30), "pelvis": (1.16, 1.0, 1.18), "neck": (1.35, 0.72, 1.25), "head": (0.98, 0.98, 0.98)}
for limb in ("l", "r"):
    HULKING.update({f"upperarm_{limb}": (1.42, 1.0, 1.42), f"forearm_{limb}": (1.36, 1.02, 1.36), f"hand_{limb}": (1.38, 1.24, 1.38),
                    f"thigh_{limb}": (1.24, 0.94, 1.24), f"shin_{limb}": (1.30, 0.96, 1.30), f"foot_{limb}": (1.22, 1.0, 1.16), f"shoulder_{limb}": (1.12, 1.0, 1.0)})
HULKING.update({"thigh_l.shift": (0.022, 0, 0), "thigh_r.shift": (-0.022, 0, 0)})


def boiler_pauldron(fig):
    """A cut-open boiler shell as shoulder armour with a chimney behind it."""
    joint = fig.joints["upperarm_r"]
    centre = joint + Vector((-0.020, 0.020, -0.004))
    tilt = Matrix.Rotation(0.42, 4, "Z")
    hold = {"shoulder_r": 0.55, "upperarm_r": 0.45}

    def shell(u, v, grow=0.0):
        a, polar = 2 * math.pi * u, 1.50 * v
        r = 0.178 + grow
        d = tilt.to_3x3() @ Vector((math.sin(polar) * math.cos(a), math.cos(polar), math.sin(polar) * math.sin(a)))
        return centre + Vector((d.x * r * 0.98, d.y * r * 0.92, d.z * r)), d

    fig.add(mk.shell(shell, 26, 7, 0.012), "rust", weights=lambda p: hold)
    for v, r in ((0.55, 0.009), (0.98, 0.016)):
        ring = [shell(k / 26, v, 0.012)[0] for k in range(26)]
        fig.add(mk.sweep(r, ring, 6, closed=True), "brass", weights=lambda p: hold)
    fig.add(rivets([shell(k / 14, 0.76, 0.012) for k in range(14)], 0.010), "brass", weights=lambda p: hold, max_lod=1)
    for k in range(4):
        rib = [shell(k / 4 + 0.05, 0.10 + 0.88 * t / 6, 0.014)[0] for t in range(7)]
        fig.add(mk.sweep(0.008, rib, 5), "brass", weights=lambda p: hold, max_lod=1)
    p, n = shell(0.02 + 0.70, 0.40, 0.014)
    gauge = on(p, n)
    fig.add(mk.ring(0.036, 0.027, -0.008, 0.012, 14, gauge), "brass", weights=lambda q: hold)
    fig.add(dome(0.028, 0.005, 12, 2, gauge), "glass", weights=lambda q: hold, max_lod=1)
    base = centre + Vector((0.045, 0.10, -0.135))
    stack = Matrix.Translation(base) @ Matrix.Rotation(-math.pi / 2, 4, "X")
    fig.add([mk.tube(0.044, -0.05, 0.150, 14, 0.004, stack)], "iron", "shoulder_r")
    fig.add([mk.ring(0.056, 0.040, 0.0, 0.022, 14, stack), mk.ring(0.054, 0.040, 0.100, 0.118, 14, stack),
             mk.lathe([(0, 0.146), (0.066, 0.146), (0.072, 0.160), (0.060, 0.184), (0.030, 0.200), (0.018, 0.214), (0, 0.218)], 14, stack)], "brass", "shoulder_r")
    pipe = [base + Vector((0.0, 0.05, 0.03)), base + Vector((0.045, 0.06, 0.06)), base + Vector((0.075, -0.02, 0.05)), base + Vector((0.08, -0.12, 0.03))]
    fig.add(mk.sweep(0.014, pipe, 7), "brass", "shoulder_r", max_lod=1)


def steam_gauntlets(fig, mirror=True, bone="forearm_l", hand="hand_l", scale=1.0):
    """Boxy riveted forearm armour with a brass frame, a piston and knuckle plates."""
    axis = (Vector(fig.joints[bone]), Vector(fig.joints[hand]))
    fig.band(axis, 0.18, 0.96, "leather_dark", lift=0.010, thickness=0.010, nu=18, nv=4, bone=bone, mirror=mirror)
    for t, w in ((0.24, 0.05), (0.60, 0.035), (0.95, 0.05)):
        fig.band(axis, t - w, t + w, "brass", lift=0.028, thickness=0.012, nu=18, nv=1, bone=bone, mirror=mirror)
    along = (axis[1] - axis[0]).normalized()
    for angle, half_width in ((1.25, 0.060), (-0.25, 0.046), (2.75, 0.046)):
        for t in (0.42, 0.78):
            p, n = fig.limb_surface(axis, t, angle, 0.034)
            frame = on(p, n, -along)
            fig.add(mk.box((0, 0, 0), (half_width * scale, 0.040 * scale, 0.013), 0.007, 1, frame), "rust" if t < 0.5 else "iron", bone, mirror=mirror)
            fig.add(mk.ring(0.016, 0.009, 0.010, 0.022, 10, frame), "brass", bone, mirror=mirror, max_lod=1)
            fig.add(rivets([(frame @ Vector((sx * half_width * 0.8, sy * 0.030, 0.013)), n) for sx in (1, -1) for sy in (1, -1)], 0.006), "brass", bone, mirror=mirror, max_lod=0)
    a, na = fig.limb_surface(axis, 0.30, 0.55, 0.052)
    b, _ = fig.limb_surface(axis, 0.90, 0.55, 0.050)
    fig.add([mk.sweep(0.013, [a, a.lerp(b, 0.55)], 8)], "iron", bone, mirror=mirror)
    fig.add([mk.sweep(0.007, [a.lerp(b, 0.5), b], 6)], "brass", bone, mirror=mirror, max_lod=1)
    wrist = fig.joints[hand]
    down = (fig.rot[hand] @ Vector((0, -1, 0))).normalized()
    out = Vector((1 if wrist.x > 0 else -1, 0.25, 0)).normalized()
    back = wrist + down * 0.055 * scale + out * 0.034 * scale
    plate = on(back, out, -down)
    fig.add(mk.box((0, 0, 0), (0.060 * scale, 0.050 * scale, 0.012), 0.007, 1, plate), "iron", hand, mirror=mirror)
    fig.add(mk.box((0, -0.044 * scale, 0.004), (0.064 * scale, 0.010, 0.014), 0.004, 1, plate), "brass", hand, mirror=mirror)
    fig.add(rivets([(plate @ Vector((x * scale, 0.018, 0.012)), out) for x in (-0.04, 0.0, 0.04)], 0.007), "brass", hand, mirror=mirror, max_lod=0)
    for x in (-0.042, -0.014, 0.014, 0.042):
        fig.add(mk.box((x * scale, -0.070 * scale, 0.002), (0.0115 * scale, 0.018 * scale, 0.010), 0.005, 1, plate), "rust", hand, mirror=mirror, max_lod=1)


def build():
    fig = Figure("boiler_bruiser", body_path(), HULKING)
    waist, neck = fig.joints["spine"].y - 0.02, fig.joints["neck"].y
    human_head(fig)
    beard(fig, "hair_dark", length=0.022, width=0.6)
    hair_cap(fig, "hair_dark", lift=0.004)
    goggles(fig, on_brow=True)
    fig.body(lambda p, w: w("upperarm_l") + w("upperarm_r") + w("forearm_l") + w("forearm_r") > 0.35 and w("hand_l") + w("hand_r") < 0.6, "skin", lift=0.0)
    trousers(fig, "cloth_black", lift=0.014)
    boots(fig, "leather_dark", top=0.40, cap="rust")
    jacket(fig, "leather_brown", lift=0.014, sleeves=False, hem=0.96)
    gloves(fig, "leather_dark", lift=0.005)
    knee_plate(fig, "rust", size=1.25)
    steam_gauntlets(fig, scale=1.25)
    coat_tails(fig, "leather_brown", top=waist + 0.02, hem=0.60, gap=0.55, ragged=0.05, nu=30, flare=0.06,
               panels=[(0.55, 1.9, "leather_brown"), (1.9, 4.3, "leather_patch"), (4.3, 2 * math.pi - 0.55, "leather_brown")])
    tabard(fig, "cloth_red", waist - 0.035, 0.46, 0.34, 0.07, lift=0.020)
    tabard(fig, "leather_brown", waist - 0.035, 0.60, 0.22, 0.05, lift=0.030)
    belt(fig, waist - 0.01, "leather_dark", width=0.075, big=1.7, lift=0.030)
    harness(fig, "leather_dark")
    scrap_patch(fig, 1.20, 0.70, (0.045, 0.04), "leather_patch", turn=0.1)
    scrap_patch(fig, 1.26, 3.5, (0.06, 0.055), "leather_patch", turn=-0.2)
    pouch(fig, 0.95, waist - 0.02, "leather_patch", size=1.5)
    pouch(fig, -0.95, waist - 0.02, "leather_brown", size=1.5)
    boiler_pauldron(fig)
    shoulder_cap(fig, 1, "leather_patch", size=1.40)
    return fig


if __name__ == "__main__":
    mk.new_scene(1)
    finish(build(), tile=2, budgets=(60000, 13600, 4800))
