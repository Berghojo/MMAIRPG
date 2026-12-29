"""The human body shapes, on the MakeHuman base mesh: the anatomy of the CC0 bodies in
sources/ (borrowed_form.py), made stronger and curvier by hand.

Reference bodies (bind pose, MakeHuman with only the skeleton proportions below):
    python -I tools/blender/bodies/human.py --proportions <dir>/proportions.mhc
    MM_HUMAN_BODY_SHAPE=<dir>/proportions.mhc build-check/mm_charview --archetype 0 --naked --body-obj <dir>/m/body.obj
    MM_HUMAN_BODY_SHAPE=<dir>/proportions.mhc build-check/mm_charview --archetype 4 --naked --body-obj <dir>/f/body.obj
Run:  python -I tools/blender/bodies/human.py <dir>
Writes assets/models/bodies/human.mhc (the engine's body shape) and human_{female,male}.blend (reference body as the
basis shape key, the sculpt as the "concept" key), plus <dir>/authoring.mhc: the same sculpt without HEAD_SCALE and
TORSO_LENGTH, whose exported bodies (MM_HUMAN_BODY_SHAPE) are the references the garments are authored on."""
import os
import sys

import numpy as np
from scipy.interpolate import PchipInterpolator

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.join(HERE, "..")]

from borrowed_form import borrow_form
from mm_sculpt import Body, grab, inflate, landmark_front, limb, relax, smoothstep, torso, torso_centre, write_shape_table

HUMAN_RENDER_VERTICES = 14517
TORSO = ("pelvis", "spine", "chest")
TORSO_AND_GIRDLE = TORSO + ("shoulder_l", "shoulder_r", "neck")
SHOULDER_INSET = {"female": 0.026, "male": 0.020}
ARM_LENGTH = {"female": 0.93, "male": 0.91}
HEAD_SCALE = {"female": 1.0, "male": 0.97}
TORSO_LENGTH = {"female": 0.86, "male": 0.87}
ARMS = ("upperarm_l", "upperarm_r", "forearm_l", "forearm_r")
BUST_CENTRE, BUST_RADII = np.array((-0.004, 0.004, -0.045)), np.array((0.105, 0.105, 0.100))
ELBOW_ABOVE = 0.5
SEAT_PASSES = 8
SEAT_ACROSS = ((0.0, 0.02, 0.05, 0.10, 0.14, 0.19), (0.45, 0.75, 1.0, 1.0, 0.6, 0.0))
WOMANS_SEAT = ((0.74, 0.012), (0.78, 0.006), (0.80, -0.014), (0.82, -0.044), (0.84, -0.065), (0.87, -0.082), (0.90, -0.087), (0.93, -0.080), (0.96, -0.062),
               (1.00, -0.034), (1.04, 0.000), (1.08, 0.031), (1.11, 0.040))
MANS_SEAT = ((0.74, -0.016), (0.78, -0.020), (0.80, -0.032), (0.82, -0.050), (0.84, -0.063), (0.87, -0.076), (0.90, -0.079), (0.93, -0.073), (0.96, -0.058),
             (1.00, -0.034), (1.04, -0.012), (1.08, -0.002), (1.11, -0.003))


def not_head(body):
    return 1.0 - body.weight(("head",))


def junction(body, bones, above):
    """Where the skin blends between `bones` and the rest: the band a cross-section stroke can leave a step in."""
    share = body.weight(bones)
    return np.clip(4.0 * share * (1.0 - share), 0.0, 1.0) * smoothstep(above - 0.05, above, body.p[:, 1])


def throat(body, depth):
    """Pulls the front of the neck in under the jaw, so the throat reads below the chin (and a beard ends there)."""
    neck = body.joint("neck")
    front = landmark_front(body, (0.0, 0.02), (neck[1] - 0.035, neck[1] + 0.005))
    grab(body, (0.0, neck[1] - 0.017, front[2]), (0.04, 0.03, 0.035), (0.0, 0.0, -depth), not_head(body), symmetric=False)


def shoulders(body, trapezius_lift, deltoid, neck_slimming):
    """The trapezius rises from the shoulder towards the neck but stays below the jaw, so a neck column shows."""
    neck, arm = body.joint("neck"), body.joint("upperarm_l")
    slope = neck + (arm - neck) * 0.62
    grab(body, slope + (0, 0.032, -0.02), (0.115, 0.075, 0.105), (0, trapezius_lift, 0), not_head(body))
    if trapezius_lift > 0.03:
        inner_trap = neck + (arm - neck) * 0.34
        grab(body, inner_trap + (0, 0.028, -0.022), (0.065, 0.060, 0.075), (0, trapezius_lift * 0.48, 0), not_head(body))
    inflate(body, neck + (0.055, -0.005, -0.01), (0.035, 0.048, 0.052), -neck_slimming, not_head(body))
    inflate(body, arm + (0.026, -0.008, 0.0), (0.075, 0.090, 0.075), deltoid, body.weight(ARMS + ("shoulder_l", "shoulder_r", "chest")))


def lats(body, amount):
    """The broad back muscle that spreads from the waist up to the armpit and gives the trunk its V."""
    arm = body.joint("upperarm_l")
    inflate(body, (arm[0] - 0.005, arm[1] - 0.150, arm[2] - 0.045), (0.060, 0.130, 0.080), amount, body.weight(("chest", "spine", "shoulder_l", "shoulder_r")))


def pectorals(body, amount):
    chest = body.joint("chest")
    arm = body.joint("upperarm_l")
    centre = np.array([arm[0] * 0.45, chest[1] + 0.18, 0.0])
    centre[2] = landmark_front(body, (centre[0] - 0.02, centre[0] + 0.02), (centre[1] - 0.02, centre[1] + 0.02))[2] - 0.03
    inflate(body, centre, (0.095, 0.078, 0.072), amount, body.weight(("chest", "shoulder_l", "shoulder_r")))
    inflate(body, centre + (0.0, -0.095, 0.0), (0.085, 0.025, 0.062), -amount * 0.40, body.weight(("chest", "spine")))


def nose_tip(body):
    head = body.joint("head")
    return landmark_front(body, (0.0, 0.006), (head[1] - 0.05, head[1] + 0.10))


class FaceBrush:
    """Strokes placed in millimetres from the nose tip (x outward, y up, z forward), so they stay on their feature."""

    def __init__(self, body):
        self.body = body
        self.mask = body.weight(("head",))
        self.tip = nose_tip(body) * np.array([0.0, 1.0, 1.0])

    def pull(self, at, radii, move):
        centre = self.tip + np.array(at) * 0.001
        grab(self.body, centre, np.array(radii) * 0.001, np.array(move) * 0.001, self.mask, symmetric=at[0] > 0)


def sculpt_nose(face, wings, bridge, tip_lift):
    face.pull((15, -5, -16), (10, 11, 15), (-wings, 0.3, 0.0))
    face.pull((9, 18, -16), (8, 18, 12), (-bridge, 0.0, 0.4))
    face.pull((0, -2, -2), (13, 9, 12), (0.0, tip_lift, 0.0))


def sculpt_mouth(face, line, bow, upper, lower, corners):
    """`line` is where the lips meet below the nose tip; the bow peaks, lip volumes and corners hang off it."""
    face.pull((6, line + 9, -9), (6, 5, 10), (0.0, bow, 0.4))
    face.pull((0, line + 9, -9), (3.5, 4, 8), (0.0, -bow * 0.5, -0.3))
    face.pull((7, line + 4.5, -10), (12, 5, 9), (0.0, 0.0, upper))
    face.pull((0, line - 7, -12), (15, 6, 9), (0.0, 0.0, lower))
    face.pull((25, line, -23), (9, 8, 12), (-0.6, corners, 0.0))
    face.pull((0, line, -12), (6, 5, 10), (0.0, -0.9, 0.2))
    face.pull((11, line, -13), (7, 5, 10), (0.0, 0.7, 0.0))


def sculpt_face_male(body):
    face = FaceBrush(body)
    face.pull((22, 47, -24), (24, 11, 18), (0.0, -0.8, 2.2))
    face.pull((47, 8, -38), (20, 15, 22), (1.6, 1.5, 2.4))
    face.pull((42, -24, -44), (20, 17, 24), (-2.4, 0.0, -0.8))
    face.pull((55, -42, -72), (22, 20, 28), (3.4, -1.5, 0.5))
    face.pull((13, -62, -24), (14, 13, 18), (1.6, 0.0, 1.4))
    face.pull((0, -60, -18), (18, 13, 18), (0.0, -0.8, 2.6))
    sculpt_nose(face, wings=1.8, bridge=0.8, tip_lift=1.2)
    sculpt_mouth(face, line=-30.5, bow=0.8, upper=0.8, lower=0.3, corners=1.6)


def sculpt_face_female(body):
    face = FaceBrush(body)
    face.pull((34, 48, -28), (18, 10, 18), (0.0, 1.4, 0.8))
    face.pull((44, 6, -37), (19, 15, 21), (1.0, 2.0, 2.4))
    face.pull((41, -26, -44), (19, 17, 23), (-1.8, 0.0, 0.0))
    face.pull((50, -44, -68), (22, 20, 28), (-2.6, 1.5, 0.0))
    face.pull((0, -62, -21), (14, 12, 16), (0.0, 0.6, 1.4))
    sculpt_nose(face, wings=2.2, bridge=1.0, tip_lift=1.8)
    sculpt_mouth(face, line=-33.5, bow=1.6, upper=1.7, lower=1.2, corners=1.8)


def shoulder_line(body, lift, upper_chest):
    """Carries the deltoids and collarbones up to a high, square shoulder line and fills the chest right below it."""
    arm = body.joint("upperarm_l")
    girdle = body.weight(TORSO_AND_GIRDLE + ARMS) * not_head(body)
    grab(body, arm + (-0.005, 0.035, -0.005), (0.115, 0.095, 0.110), (0.0, lift, 0.0), girdle)
    grab(body, arm + (-0.090, 0.030, -0.010), (0.095, 0.080, 0.110), (0.0, lift * 0.42, 0.0), girdle)
    front = landmark_front(body, (0.06, 0.10), (arm[1] - 0.03, arm[1] + 0.01))
    grab(body, (0.078, arm[1] - 0.012, front[2]), (0.095, 0.085, 0.070), (0.0, 0.0, upper_chest), body.weight(("chest", "shoulder_l", "shoulder_r")))


def abdominals(body, relief):
    """The straight abdominal wall: three rows of paired blocks, the groove between them and the edge of the obliques."""
    wall = body.weight(("pelvis", "spine", "chest"))
    for y, width in ((1.225, 0.034), (1.155, 0.036), (1.085, 0.036)):
        front = landmark_front(body, (0.02, 0.05), (y - 0.01, y + 0.01))
        inflate(body, (width, y, front[2]), (0.036, 0.036, 0.05), relief, wall)
    for y in (1.19, 1.12, 1.05):
        front = landmark_front(body, (0.02, 0.05), (y - 0.01, y + 0.01))
        inflate(body, (0.036, y, front[2]), (0.045, 0.012, 0.05), -relief * 0.8, wall)
    front = landmark_front(body, (0.0, 0.02), (1.13, 1.17))
    inflate(body, (0.0, 1.14, front[2]), (0.012, 0.15, 0.05), -relief, wall, symmetric=False)


def sculpt_male(body):
    borrow_form(body, "male")
    throat(body, 0.004)
    shoulders(body, trapezius_lift=0.034, deltoid=0.040, neck_slimming=-0.014)
    shoulder_line(body, lift=0.016, upper_chest=0.012)
    limb(body, "upperarm_l", "forearm_l", [(0.08, 1.12, 1.20, 1.12, 1.10), (0.32, 1.48, 1.54, 1.46, 1.38), (0.55, 1.52, 1.52, 1.52, 1.40), (0.85, 1.18, 1.22, 1.18, 1.20)],
         ("upperarm_l",))
    limb(body, "forearm_l", "hand_l", [(0.05, 1.22, 1.26, 1.22, 1.24), (0.25, 1.44, 1.52, 1.40, 1.46), (0.6, 1.26, 1.28, 1.26, 1.26), (0.9, 1.16, 1.14, 1.16, 1.14)],
         ("forearm_l",))
    pectorals(body, 0.026)
    torso(body, [(0.84, 1.08, 1.00, 1.10), (0.92, 1.08, 0.99, 1.12), (1.00, 1.08, 1.00, 1.12), (1.08, 1.08, 0.97, 1.13), (1.14, 1.08, 0.98, 1.14),
                 (1.22, 1.10, 1.05, 1.15), (1.30, 1.11, 1.08, 1.14), (1.38, 1.08, 1.06, 1.10), (1.43, 1.04, 1.04, 1.06)], TORSO, torso_centre(body, TORSO))
    lats(body, 0.010)
    abdominals(body, 0.0016)
    limb(body, "thigh_l", "shin_l", [(0.0, 1.10, 1.03, 1.12, 1.0), (0.20, 1.28, 1.30, 1.24, 1.10), (0.38, 1.33, 1.45, 1.28, 1.16), (0.55, 1.26, 1.34, 1.22, 1.20),
                                     (0.74, 1.20, 1.24, 1.16, 1.26), (0.88, 1.12, 1.14, 1.12, 1.18), (1.0, 1.12, 1.14, 1.12, 1.14)], ("thigh_l",))
    limb(body, "shin_l", "foot_l", [(0.02, 1.12, 1.16, 1.14, 1.16), (0.20, 1.12, 1.40, 1.32, 1.42), (0.38, 1.14, 1.42, 1.34, 1.44), (0.55, 1.16, 1.36, 1.28, 1.36),
                                    (0.72, 1.20, 1.32, 1.24, 1.32), (0.90, 1.20, 1.30, 1.20, 1.30)], ("shin_l",))
    sculpt_face_male(body)
    smooth_junctions(body)
    glutes(body, MANS_SEAT)
    hip_front(body, 0.018)


def smooth_junctions(body):
    relax(body, junction(body, ("thigh_l", "thigh_r"), body.joint("thigh_l")[1] - 0.15), 8)
    for elbow in (("forearm_l",), ("forearm_r",)):
        relax(body, junction(body, elbow, ELBOW_ABOVE), 6)


def sculpt_female(body):
    """An athletic hourglass: full bust, narrow waist, round wide hips and strong thighs."""
    borrow_form(body, "female")
    throat(body, 0.004)
    shoulders(body, trapezius_lift=0.010, deltoid=0.012, neck_slimming=0.004)
    limb(body, "upperarm_l", "forearm_l", [(0.08, 1.04, 1.08, 1.04, 1.02), (0.32, 1.16, 1.20, 1.14, 1.10), (0.55, 1.18, 1.18, 1.18, 1.10), (0.85, 1.04, 1.04, 1.04, 1.04)],
         ("upperarm_l",))
    limb(body, "forearm_l", "hand_l", [(0.05, 1.05, 1.06, 1.05, 1.05), (0.25, 1.12, 1.18, 1.12, 1.14), (0.6, 1.05, 1.06, 1.05, 1.05), (0.9, 1.0, 1.0, 1.0, 1.0)],
         ("forearm_l",))
    torso(body, [(0.84, 1.04, 1.26, 1.14), (0.90, 1.05, 1.30, 1.22), (0.96, 1.00, 1.22, 1.20), (1.02, 0.94, 0.98, 1.04), (1.08, 0.86, 0.76, 0.90), (1.14, 0.86, 0.74, 0.88),
                 (1.20, 0.93, 0.85, 0.94), (1.27, 1.0, 0.98, 1.0), (1.33, 1.0, 1.0, 1.0)], TORSO, torso_centre(body, TORSO))
    limb(body, "thigh_l", "shin_l", [(0.0, 1.10, 1.32, 1.28, 1.0), (0.18, 1.18, 1.36, 1.34, 1.08), (0.40, 1.20, 1.26, 1.24, 1.14), (0.65, 1.14, 1.14, 1.12, 1.14),
                                     (0.85, 1.05, 1.05, 1.05, 1.06), (1.0, 1.02, 1.02, 1.02, 1.02)], ("thigh_l",))
    limb(body, "shin_l", "foot_l", [(0.02, 1.02, 1.02, 1.02, 1.02), (0.20, 1.03, 1.18, 1.20, 1.18), (0.38, 1.03, 1.18, 1.20, 1.18), (0.62, 1.04, 1.10, 1.10, 1.10), (0.88, 1.04, 1.06, 1.05, 1.06)],
         ("shin_l",))
    bust(body, 0.048)
    sculpt_face_female(body)
    smooth_junctions(body)
    glutes(body, WOMANS_SEAT)
    hip_front(body, 0.008)


def hip_front(body, fullness):
    """Bridges the hollow between the belly and the front of the thigh."""
    skin = body.weight(TORSO + ("thigh_l", "thigh_r")) * smoothstep(0.0, 0.5, body.normals()[:, 2])
    grab(body, body.joint("thigh_l") + (0.0, -0.045, 0.09), (0.10, 0.085, 0.09), (0.0, 0.0, fullness), skin)


def back_line(body, heights):
    """How far back each cheek reaches at each height."""
    side = np.abs(body.p[:, 0])
    cheek = (side > 0.035) & (side < 0.125) & (body.weight(ARMS) < 0.05)
    reach = [body.p[cheek & (np.abs(body.p[:, 1] - y) < 0.014), 2].min() for y in heights]
    return np.convolve(np.pad(reach, 1, mode="edge"), (0.25, 0.5, 0.25), mode="valid")


def glutes(body, outline):
    """Lays the seat onto a side outline (height, depth): it leaves the small of the back in one curve, is fullest low down
    and rounds under into the thigh. The two cheeks fall away towards the cleft and the hip."""
    heights, depths = np.array(sorted(outline)).T
    fine = np.arange(heights[0], heights[-1], 0.01)
    wanted = PchipInterpolator(heights, depths)(fine)
    skin = body.weight(TORSO + ("thigh_l", "thigh_r"))
    for _ in range(SEAT_PASSES):
        missing = np.interp(body.p[:, 1], fine, wanted - back_line(body, fine), left=0.0, right=0.0)
        side = np.abs(body.p[:, 0])
        across = np.interp(side, SEAT_ACROSS[0], SEAT_ACROSS[1])
        behind = smoothstep(0.05, 0.6, -body.normals()[:, 2])
        height = smoothstep(fine[0], fine[0] + 0.04, body.p[:, 1]) * smoothstep(fine[-1], fine[-1] - 0.04, body.p[:, 1])
        body.p[:, 2] += missing * across * behind * skin * height
        relax(body, skin * height * smoothstep(0.0, 0.3, -body.normals()[:, 2]), 2)


def bust(body, fullness):
    """Fills the breasts of the borrowed body evenly, so they keep their natural slope above and their fold below."""
    chest = body.joint("chest")
    region = (body.p[:, 0] > 0.04) & (body.rest[:, 1] > chest[1]) & (body.rest[:, 1] < chest[1] + 0.2) & (body.weight(ARMS) < 0.1)
    apex = body.p[np.argmax(np.where(region, body.p[:, 2], -np.inf))]
    trunk = body.weight(("spine", "chest", "shoulder_l", "shoulder_r"))
    inflate(body, apex + BUST_CENTRE, BUST_RADII, fullness, trunk)
    grab(body, apex + BUST_CENTRE, BUST_RADII, (-0.004, 0.012, fullness * 0.35), trunk)
    relax(body, trunk * smoothstep(1.0, 0.6, np.linalg.norm((np.abs(body.p) * (1, 0, 0) + body.p * (0, 1, 1) - apex) / BUST_RADII, axis=1)), 3)


def save_blend(path, body):
    import bpy
    bpy.ops.wm.read_factory_settings(use_empty=True)
    mesh = bpy.data.meshes.new("body")
    mesh.from_pydata(body.rest.tolist(), [], body.faces.tolist())
    obj = bpy.data.objects.new("body", mesh)
    bpy.context.scene.collection.objects.link(obj)
    obj.shape_key_add(name="reference")
    concept = obj.shape_key_add(name="concept")
    concept.data.foreach_set("co", body.p.astype(np.float32).ravel())
    concept.value = 1.0
    mesh.shade_smooth()
    bpy.context.preferences.filepaths.save_version = 0
    bpy.ops.wm.save_as_mainfile(filepath=path, compress=True)


def proportions_only(path, vertex_count):
    zero = np.zeros((vertex_count, 3))
    write_shape_table(path, [(SHOULDER_INSET[g], ARM_LENGTH[g], 1.0, 1.0, zero) for g in ("female", "male")])


def main():
    here = os.path.dirname(os.path.abspath(__file__))
    raw = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else sys.argv[1:]
    if raw[:1] == ["--proportions"]:
        proportions_only(raw[1], HUMAN_RENDER_VERTICES)
        return
    args = [a for a in raw if not a.startswith("-")]
    reference = args[0] if args else os.environ.get("MM_BODY_REFERENCE", "")
    out_dir = args[1] if len(args) > 1 else os.path.join(here, "..", "..", "..", "assets", "models", "bodies")
    os.makedirs(out_dir, exist_ok=True)
    female = Body(os.path.join(reference, "f", "body.obj"))
    male = Body(os.path.join(reference, "m", "body.obj"))
    sculpt_female(female)
    sculpt_male(male)
    write_shape_table(os.path.join(out_dir, "human.mhc"), [(SHOULDER_INSET[name], ARM_LENGTH[name], HEAD_SCALE[name], TORSO_LENGTH[name], body.offsets())
                                                           for name, body in (("female", female), ("male", male))])
    write_shape_table(os.path.join(reference, "authoring.mhc"), [(SHOULDER_INSET[name], ARM_LENGTH[name], 1.0, 1.0, body.offsets())
                                                           for name, body in (("female", female), ("male", male))])
    for name, body in (("female", female), ("male", male)):
        moved = np.linalg.norm(body.p - body.rest, axis=1)
        print(f"{name}: {len(body.rest)} vertices, largest move {moved.max() * 100:.1f} cm, mean {moved.mean() * 1000:.1f} mm")
    if os.environ.get("MM_BODY_BLEND", "1") != "0":
        for name, body in (("female", female), ("male", male)):
            save_blend(os.path.join(out_dir, f"human_{name}.blend"), body)


if __name__ == "__main__":
    main()
