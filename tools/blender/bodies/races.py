"""What ratfolk and automatons wear of their own over the shared body: tail and claws, brass plates.

    python -I tools/blender/bodies/races.py <dir> [ratfolk|automaton]

<dir> holds the naked reference bodies `ratte.obj`, `ratte-w.obj`, `automat.obj`, `automat-w.obj` written by
`mm_charview --look <name> --body-obj <dir>/<name>.obj`; writes assets/models/bodies/{ratfolk,automaton}_{m,f}.mmh."""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.dirname(HERE)]

import numpy as np  # noqa: E402

from plates import EYES, FLESH, LIPS, METAL, SKIN, TRIM, Kit, Reference, write  # noqa: E402

OUTPUT = os.path.join(HERE, "..", "..", "..", "assets", "models", "bodies")
LEVELS = 3


def tail(kit, body):
    hips = body.around("pelvis", ("spine", "thigh_l", "thigh_r"), 0.8)
    back = hips.on(np.array([np.pi]), np.array([3.0]), 0.0)[0, 2]
    kit.tube(FLESH, "pelvis", [(0, 4.0, back + 3.5, 3.0), (0, 1.0, back - 2.5, 2.9), (1, -7, back - 9, 2.6), (5, -20, back - 15, 2.35), (13, -36, back - 18, 2.05),
                               (23, -51, back - 18, 1.7), (33, -63, back - 16, 1.3), (42, -69, back - 13, 0.9), (50, -68, back - 11, 0.4)], 7, 14, 0.06)


def claws(kit, body):
    foot = body.local("foot_l", body.points[body.weight[:, body.bones["foot_l"]] > 0.6])
    front = foot[foot[:, 2] > foot[:, 2].max() - 5.5]
    span = np.linspace(front[:, 0].min(), front[:, 0].max(), 6)
    for inner, outer in zip(span, span[1:]):
        toe = front[(front[:, 0] >= inner) & (front[:, 0] <= outer)]
        tip = toe[np.argmax(toe[:, 2])]
        size = 0.62 if inner == span[0] else 0.46
        kit.lathe(LIPS, "foot_l", (tip[0], tip[1] + 0.25, tip[2] - 0.7), (0, -0.42, 1), [(0, size), (1.0, size * 0.85), (1.9, size * 0.45), (2.6, 0.06)], 8)


def ratfolk(kit, body, feminine):
    tail(kit, body)
    claws(kit, body)


def trunk(kit, body, feminine):
    form = body.around("chest", ("spine", "pelvis"), 0.62, (3.2, 0.26), ("shoulder_l", "shoulder_r", "thigh_l", "thigh_r"))
    neck_y = body.local("chest", body.frames["neck"][1][None])[0, 1]
    waist = body.local("chest", body.frames["spine"][1][None])[0, 1]
    hip = body.local("chest", body.frames["pelvis"][1][None])[0, 1]

    def on(bone, slot, angles, top, bottom, paired=True, **options):
        shift = {"chest": 0.0, "spine": waist, "pelvis": hip}[bone]
        kit.plate(slot, bone, Shifted(form, shift, body.frames[bone][1][2] - body.frames["chest"][1][2]), angles, np.array(top) - shift, np.array(bottom) - shift, paired=paired, **options)

    n = neck_y
    if feminine:
        on("chest", SKIN, (3, 18, 36, 56, 78), (n - 7.0, n - 4.6, n - 3.4, n - 5.0, n - 13), (n - 24.5, n - 24.0, n - 23.0, n - 21.5, n - 20.0), rows=3, lift=0.9)
    else:
        on("chest", SKIN, (3, 24, 46, 74), (n - 7.0, n - 4.2, n - 3.6, n - 11), (n - 24.0, n - 23.2, n - 21.5, n - 18.0), rows=2, lift=1.0, bevel=0.5)
    yoke = body.around("chest", ("shoulder_l", "shoulder_r", "neck", "upperarm_l", "upperarm_r"), 0.8, (1.6, 0.25), ("head",))
    kit.plate(SKIN, "chest", yoke, (44, 68, 92, 116, 140), (n - 0.4, n - 0.8, n - 0.8, n - 0.6, n - 0.4), (n - 4.2, n - 5.0, n - 5.2, n - 4.6, n - 4.0), lift=0.7, rows=2, paired=True)
    on("chest", SKIN, (104, 122, 140, 158, 176), (n - 11, n - 5.4, n - 4.6, n - 4.6, n - 4.6), (n - 21, n - 23.5, n - 25.0, n - 26.0, n - 28.5), rows=2, lift=0.8)
    on("chest", METAL, (80, 90, 100), (n - 17.5, n - 17, n - 17.5), (n - 24.5, n - 25.5, n - 25.0), rows=1, lift=0.35)
    front = form.on(np.array([0.0]), np.array([n - 14.5]), 0.0)[0]
    kit.lathe(TRIM, "chest", (0, front[1], front[2] - 1.6), (0, 0, 1), [(0, 3.5), (2.2, 3.5), (2.8, 3.0), (2.8, 2.2), (2.0, 2.1)], 24, teeth=0.45)
    kit.lathe(EYES, "chest", (0, front[1], front[2] - 1.0), (0, 0, 1), [(0, 2.1), (1.5, 2.0), (1.9, 1.1)], 12)
    first, last = n - 25.5, hip + 7.5
    step = (first - last) / 4
    for k in range(4):
        y = first - k * step
        reach = (52, 48, 44, 44)[k]
        angles = (0.0, reach * 0.45, reach)
        on("spine", SKIN if k % 2 == 0 else METAL, angles, (y - 0.3, y, y + 0.7), (y - step + 0.3, y - step + 0.8, y - step + 1.8), rows=1, lift=0.45, bevel=0.3)
        on("spine", METAL if k % 2 == 0 else SKIN, (150, 164, 180), (y - 1.2, y - 1.6, y - 1.8), (y - step + 0.2, y - step - 0.8, y - step - 1.2), rows=1, lift=0.4, bevel=0.3)
    h = hip
    on("pelvis", SKIN, (0, 16, 32, 50), (h + 5.2, h + 5.6, h + 6.6, h + 8.0), (h - 7.5, h - 4.5, h + 0.0, h + 4.0), rows=3, lift=0.6)
    on("pelvis", TRIM, (58, 76, 94, 112), (h + 8.4, h + 9.0, h + 9.0, h + 8.4), (h + 2.6, h + 0.0, h - 0.4, h + 2.0), rows=2, lift=0.7)
    on("pelvis", SKIN, (120, 138, 158, 178), (h + 8.0, h + 7.4, h + 6.6, h + 6.0), (h + 1.5, h - 4.0, h - 6.5, h - 5.0), rows=3, lift=0.55)
    ring = body.around("neck", (), 0.6, (3.0, 0.9))
    kit.plate(TRIM, "neck", ring, tuple(range(-180, 181, 30)), (2.6,) * 13, (-0.8,) * 13, lift=1.0, rows=1, bevel=0.5)


class Shifted:
    """The trunk's form seen from another bone of the spine."""

    def __init__(self, form, up, forward):
        self.form, self.offset = form, np.array((0.0, up, -forward))

    def radius(self, angle, y):
        return self.form.radius(angle, y + self.offset[1])

    def on(self, angle, y, lift):
        return self.form.on(angle, y + self.offset[1], lift) - self.offset * (1, 1, -1)


def shoulder_guard(kit, r, feminine):
    """A broad, rounded cap over the ball of the shoulder with a brass-edged lame below it."""
    wide, top = (r + 2.3, 5.2) if feminine else (r + 3.4, 6.2)
    kit.lathe(SKIN, "upperarm_l", (1.1, -6.6 if feminine else -7.4, 0), (0.42, 1, 0),
              [(0, wide * 0.97), (0.6, wide * 1.03), (2.6, wide), (5.0, wide * 0.88), (7.4, wide * 0.68), (9.2 + 0.2 * top, wide * 0.40), (10.0 + 0.3 * top, wide * 0.12)], 14, squash=1.10)
    kit.lathe(TRIM, "upperarm_l", (0.9, -7.2 if feminine else -8.0, 0), (0.42, 1, 0), [(0, wide * 0.98), (0.3, wide * 1.06), (1.0, wide * 1.06), (1.3, wide * 0.98)], 14, squash=1.10)


def arms(kit, body, feminine):
    upper = body.around("upperarm_l", ("forearm_l",), 0.7)
    lower = body.around("forearm_l", ("hand_l", "upperarm_l"), 0.7)
    length = -body.local("upperarm_l", body.frames["forearm_l"][1][None])[0, 1]
    fore = -body.local("forearm_l", body.frames["hand_l"][1][None])[0, 1]
    r = 5.6 if feminine else 7.4
    kit.lathe(SKIN, "upperarm_l", (0.4, -7.2 if feminine else -8.4, 0), (0.24, 1, 0), [(0, r * 0.86), (0.5, r * 0.98), (1.6, r), (4.4, r * 0.97), (7.0, r * 0.80), (9.0, r * 0.50), (9.9, r * 0.14)], 12,
              squash=1.04)
    kit.lathe(TRIM, "upperarm_l", (0.2, -8.0 if feminine else -9.2, 0), (0.24, 1, 0), [(0, r * 0.98), (0.3, r * 1.06), (1.1, r * 1.06), (1.4, r * 0.98)], 12, squash=1.04)
    shoulder_guard(kit, r, feminine)
    for start in (-86, 94):
        angles = np.linspace(start, start + 172, 6)
        kit.plate(SKIN, "upperarm_l", upper, angles, (-length * 0.44,) * 6, np.array((-0.80, -0.83, -0.86, -0.86, -0.83, -0.80)) * length, lift=0.5, rows=2)
    kit.lathe(TRIM, "forearm_l", (2.0, 0, 0), (1, 0, 0), [(0, 2.9), (2.0, 2.9), (2.5, 2.4), (2.5, 1.4), (3.0, 1.2), (3.3, 0.7)], 20, teeth=0.4)
    kit.lathe(TRIM, "forearm_l", (-2.0, 0, 0), (-1, 0, 0), [(0, 2.6), (1.7, 2.6), (2.1, 2.0)], 12)
    kit.plate(SKIN, "forearm_l", lower, (-30, 10, 50, 90, 130, 170, 210), np.array((-0.20, -0.17, -0.11, -0.02, -0.11, -0.17, -0.20)) * fore,
              np.array((-0.80, -0.82, -0.85, -0.87, -0.85, -0.82, -0.80)) * fore, lift=0.75, rows=3, keel=0.55, bow=0.2)
    kit.plate(METAL, "forearm_l", lower, (218, 240, 270, 300, 322), (-fore * 0.26,) * 5, (-fore * 0.78,) * 5, lift=0.35, rows=2)
    kit.plate(TRIM, "forearm_l", lower, tuple(range(-180, 181, 36)), (-fore * 0.88,) * 11, (-fore * 0.98,) * 11, lift=0.8, rows=1, bevel=0.45)
    hand = body.around("hand_l", (), 0.8, (0.8, 0.35))
    kit.plate(SKIN, "hand_l", hand, (50, 70, 90, 110, 130), (-1.6, -1.2, -1.0, -1.2, -1.6), (-7.2, -8.4, -8.8, -8.4, -7.2), lift=0.35, rows=2, bevel=0.25, depth=0.6)
    for y in ((-9.6, -12.0), (-12.5, -14.6)):
        kit.plate(METAL, "hand_l", hand, (58, 74, 90, 106, 122), (y[0],) * 5, (y[1],) * 5, lift=0.30, rows=1, bevel=0.2, depth=0.6)


def legs(kit, body, feminine):
    thigh = body.around("thigh_l", ("shin_l", "pelvis"), 0.7)
    shin = body.around("shin_l", ("foot_l", "thigh_l"), 0.7)
    length = -body.local("thigh_l", body.frames["shin_l"][1][None])[0, 1]
    calf = -body.local("shin_l", body.frames["foot_l"][1][None])[0, 1]
    kit.plate(SKIN, "thigh_l", thigh, (-52, -22, 8, 38, 68, 98, 126), np.array((-0.30, -0.22, -0.17, -0.12, -0.07, -0.06, -0.10)) * length,
              np.array((-0.74, -0.78, -0.81, -0.80, -0.76, -0.72, -0.68)) * length, lift=0.65, rows=3, bow=0.2)
    kit.plate(SKIN, "thigh_l", thigh, (138, 162, 188, 214, 238), np.array((-0.22, -0.21, -0.23, -0.27, -0.31)) * length, np.array((-0.72, -0.76, -0.78, -0.76, -0.72)) * length, lift=0.5, rows=2)
    kit.plate(TRIM, "thigh_l", thigh, (-60, -30, 0, 30, 60, 90, 120), (-length * 0.845,) * 7, (-length * 0.89,) * 7, lift=0.6, rows=1)
    knee = body.around("shin_l", ("thigh_l",), 0.7, (2.4, 0.3))
    kit.plate(SKIN, "shin_l", knee, (-64, -32, 0, 32, 64), (3.0, 5.8, 7.6, 5.8, 3.0), (-3.0, -4.6, -6.2, -4.6, -3.0), lift=1.0, rows=3, keel=0.9, bow=0.5)
    for side in (1, -1):
        c = knee.centre(np.array(0.0))
        kit.lathe(TRIM, "shin_l", (c[0] + side * (4.0 if feminine else 4.4), 0, c[1]), (side, 0, 0), [(0, 2.7), (1.7, 2.7), (2.2, 2.1), (2.2, 1.2), (2.6, 1.0)], 16, teeth=0.35)
    kit.plate(SKIN, "shin_l", shin, (-96, -64, -32, 0, 32, 64, 96), np.array((-0.20, -0.18, -0.17, -0.165, -0.17, -0.18, -0.20)) * calf,
              np.array((-0.80, -0.83, -0.86, -0.88, -0.86, -0.83, -0.80)) * calf, lift=0.75, rows=4, keel=0.8)
    kit.plate(METAL, "shin_l", shin, (108, 132, 156, 180, 204, 228, 252), np.array((-0.17, -0.14, -0.12, -0.11, -0.12, -0.14, -0.17)) * calf,
              np.array((-0.62, -0.66, -0.70, -0.72, -0.70, -0.66, -0.62)) * calf, lift=0.5, rows=3)
    kit.plate(TRIM, "shin_l", shin, tuple(range(-180, 181, 36)), (-calf * 0.90,) * 11, (-calf * 0.965,) * 11, lift=1.0, rows=1, bevel=0.45)
    foot = body.local("foot_l", body.points[body.weight[:, body.bones["foot_l"]] > 0.6])
    sole, heel, toe = foot[:, 1].min(), foot[:, 2].min(), foot[:, 2].max()
    middle, wide = (foot[:, 0].min() + foot[:, 0].max()) / 2, (foot[:, 0].max() - foot[:, 0].min()) / 2 + 0.6
    at = lambda share: heel - 0.8 + (toe - heel + 1.8) * share
    kit.block(METAL, "foot_l", [(at(0), middle - 0.6, wide * 0.62, wide * 0.55, sole - 0.4, sole + 5.2), (at(0.10), middle - 0.6, wide * 0.76, wide * 0.62, sole - 0.4, sole + 6.6),
                                (at(0.30), middle - 0.5, wide * 0.80, wide * 0.60, sole - 0.4, sole + 6.0)])
    kit.block(SKIN, "foot_l", [(at(0.27), middle - 0.4, wide * 0.84, wide * 0.62, sole - 0.4, sole + 8.2), (at(0.40), middle - 0.2, wide * 0.90, wide * 0.66, sole - 0.4, sole + 7.8),
                               (at(0.66), middle, wide * 1.0, wide * 0.72, sole - 0.4, sole + 5.4)])
    kit.block(SKIN, "foot_l", [(at(0.64), middle, wide * 1.06, wide * 0.80, sole - 0.4, sole + 5.8), (at(0.72), middle, wide * 1.08, wide * 0.82, sole - 0.4, sole + 5.6),
                               (at(0.92), middle, wide * 0.98, wide * 0.72, sole - 0.4, sole + 4.2), (at(1.0), middle, wide * 0.80, wide * 0.60, sole - 0.2, sole + 2.8)])


def automaton(kit, body, feminine):
    trunk(kit, body, feminine)
    arms(kit, body, feminine)
    legs(kit, body, feminine)


BODIES = {"ratfolk": (ratfolk, "ratte", (FLESH, LIPS)), "automaton": (automaton, "automat", ())}


def main():
    folder, *names = sys.argv[1:]
    for name in names or BODIES:
        build, look, smooth = BODIES[name]
        for suffix, ending in (("m", ""), ("f", "-w")):
            body = Reference(os.path.join(folder, look + ending + ".obj"))
            kits = [Kit(body, level) for level in range(LEVELS)]
            for kit in kits:
                build(kit, body, suffix == "f")
            write(os.path.join(OUTPUT, f"{name}_{suffix}.mmh"), kits, smooth)


if __name__ == "__main__":
    main()
