"""The human body shapes, sculpted by hand on the MakeHuman base body to match docs/concept/koerper_ruestungsbasis.png.

Reference bodies (bind pose, MakeHuman with only the skeleton proportions below):
    python -I tools/blender/bodies/human.py --proportions <dir>/proportions.mhc
    MM_HUMAN_BODY_SHAPE=<dir>/proportions.mhc build-check/mm_charview --archetype 0 --naked --body-obj <dir>/m/body.obj
    MM_HUMAN_BODY_SHAPE=<dir>/proportions.mhc build-check/mm_charview --archetype 4 --naked --body-obj <dir>/f/body.obj
    MM_HUMAN_BODY_SHAPE=<dir>/proportions.mhc build-check/mm_charview --archetype 4 --naked --slider 5,0 --body-obj <dir>/f_flat/body.obj
Run:  python -I tools/blender/bodies/human.py <dir>
Writes assets/models/bodies/human.mhc (the engine's body shape) and human_{female,male}.blend (reference body as the
basis shape key, the sculpt as the "concept" key), plus <dir>/authoring.mhc: the same sculpt without HEAD_SCALE and
TORSO_LENGTH, whose exported bodies (MM_HUMAN_BODY_SHAPE) are the references the garments are authored on."""
import os
import sys

import numpy as np

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))

from mm_sculpt import Body, grab, inflate, landmark_front, limb, relax, smoothstep, torso, torso_centre, write_shape_table

HUMAN_RENDER_VERTICES = 14517
TORSO = ("pelvis", "spine", "chest")
TORSO_AND_GIRDLE = TORSO + ("shoulder_l", "shoulder_r", "neck")
SHOULDER_INSET = {"female": 0.026, "male": 0.020}
ARM_LENGTH = {"female": 0.93, "male": 0.91}
HEAD_SCALE = {"female": 1.0, "male": 0.97}
TORSO_LENGTH = {"female": 0.86, "male": 0.87}
ARMS = ("upperarm_l", "upperarm_r", "forearm_l", "forearm_r")
NIPPLE_LIFT = 0.028
NIPPLE_LIFT_REACH = (0.1, 0.1, 0.2)
BUST_PROJECTION = 0.072
BUST_UPPER, BUST_LOWER, BUST_MEDIAL, BUST_LATERAL = 0.125, 0.074, 0.086, 0.078
BUST_PROFILE_EXPONENTS = np.array([[1.50, 1.48], [2.1, 0.72], [1.85, 1.55], [1.8, 1.6]])
BUST_HANG = 0.042
BUST_HANG_FROM_TO = (0.4, -0.6)
BUST_MEDIAL_SHIFT = 0.018
NORMAL_SMOOTHING_PASSES = 6
TISSUE_FRONT = (0.1, 0.5)
FRONT_SMOOTHING_PASSES = 4
ELBOW_ABOVE = 0.5
CHEST_TOP_ABOVE_NECK = (-0.01, 0.03)
MOUND_REACH_ACROSS, MOUND_REACH_DOWN, MOUND_REACH_UP = 0.1, 0.1, 0.12
MOUND_CORE = 0.6
RIBCAGE_FIT_HALF_WIDTH = 0.17
RIBCAGE_FIT_HEIGHTS = (-0.03, 0.3)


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


def clavicles(body, depth):
    """Subtle suprasternal notch and infraclavicular hollows so the collarbones catch directional light naturally."""
    neck, arm = body.joint("neck"), body.joint("upperarm_l")
    mask = body.weight(TORSO_AND_GIRDLE) * (1.0 - body.weight(ARMS)) * not_head(body)
    notch_y = neck[1] - 0.055
    front = landmark_front(body, (0.0, 0.025), (notch_y - 0.02, notch_y + 0.02))
    grab(body, (0.0, notch_y, front[2]), (0.032, 0.022, 0.035), (0.0, 0.0, -depth * 1.15), mask, symmetric=False)
    cx = arm[0] * 0.48
    cfront = landmark_front(body, (cx - 0.02, cx + 0.02), (notch_y - 0.025, notch_y + 0.015))
    grab(body, (cx, notch_y - 0.015, cfront[2]), (0.052, 0.018, 0.032), (0.0, 0.0, -depth * 0.85), mask)
    grab(body, (cx, notch_y + 0.012, cfront[2]), (0.058, 0.014, 0.028), (0.0, 0.0, depth * 0.45), mask)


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


def calves(body, back, out, inward):
    limb(body, "shin_l", "foot_l", [(0.02, 1, 1, 1, 1), (0.22, 1.02, out, back, inward), (0.4, 1.01, out * 0.98, back * 0.97, inward),
                                    (0.62, 1.08, 1.18, 1.14, 1.18), (0.85, 1.12, 1.18, 1.12, 1.18)], ("shin_l",))


def arms(body, biceps, triceps, forearm, wrist=1.0):
    limb(body, "upperarm_l", "forearm_l", [(0.1, 1.0, 1.0, 1.0, 1.0), (0.35, biceps, (biceps + triceps) / 2, triceps, 1.0),
                                           (0.6, biceps, (biceps + triceps) / 2, triceps, 1.0), (0.85, 1.0, 1.0, 1.0, 1.0)],
         ("upperarm_l",))
    limb(body, "forearm_l", "hand_l", [(0.05, 1.0, 1.0, 1.0, 1.0), (0.25, forearm, forearm, forearm, forearm),
                                       (0.6, (forearm + wrist) / 2, (forearm + wrist) / 2, (forearm + wrist) / 2, (forearm + wrist) / 2),
                                       (0.9, wrist, wrist, wrist, wrist)],
         ("forearm_l",))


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
    throat(body, 0.007)
    shoulders(body, trapezius_lift=0.040, deltoid=0.044, neck_slimming=-0.012)
    shoulder_line(body, lift=0.026, upper_chest=0.024)
    clavicles(body, 0.0065)
    arms(body, biceps=1.50, triceps=1.54, forearm=1.56, wrist=1.24)
    pectorals(body, 0.032)
    centre = torso_centre(body, TORSO)
    torso(body, [(0.84, 1.24, 1.08, 1.36), (0.90, 1.38, 1.08, 1.42), (0.96, 1.44, 1.09, 1.40), (1.02, 1.44, 1.11, 1.40), (1.08, 1.43, 1.10, 1.40),
                 (1.13, 1.44, 1.11, 1.40), (1.18, 1.46, 1.12, 1.40), (1.23, 1.48, 1.12, 1.38), (1.28, 1.48, 1.09, 1.36), (1.33, 1.42, 1.06, 1.32),
                 (1.38, 1.26, 1.06, 1.24), (1.43, 1.10, 1.04, 1.12)], TORSO, centre)
    lats(body, 0.030)
    ribs = smoothstep(1.16, 1.24, body.p[:, 1]) * (1.0 - smoothstep(1.40, 1.46, body.p[:, 1]))
    relax(body, 0.8 * ribs * body.weight(("chest", "spine", "shoulder_l", "shoulder_r")), 9)
    abdominals(body, 0.0018)
    hip = body.joint("thigh_l")
    inflate(body, hip + (-0.035, -0.06, -0.12), (0.09, 0.08, 0.07), 0.020, body.weight(TORSO + ("thigh_l", "thigh_r")))
    limb(body, "thigh_l", "shin_l", [(0.0, 1.16, 1.18, 1.20, 1.02), (0.20, 1.30, 1.46, 1.28, 1.08), (0.38, 1.36, 1.54, 1.30, 1.14), (0.55, 1.28, 1.36, 1.22, 1.16),
                                     (0.72, 1.18, 1.22, 1.12, 1.16), (0.88, 1.12, 1.18, 1.10, 1.18), (1.0, 1.10, 1.18, 1.10, 1.18)],
         ("thigh_l",))
    limb(body, "shin_l", "foot_l", [(0.02, 1.06, 1.12, 1.08, 1.12), (0.20, 1.10, 1.40, 1.26, 1.44), (0.38, 1.12, 1.42, 1.26, 1.44), (0.55, 1.14, 1.36, 1.20, 1.36),
                                    (0.72, 1.20, 1.46, 1.24, 1.46), (0.90, 1.24, 1.56, 1.24, 1.56)], ("shin_l",))
    sculpt_face_male(body)
    relax(body, junction(body, ("thigh_l", "thigh_r"), body.joint("thigh_l")[1] - 0.15), 10)
    for elbow in (("forearm_l",), ("forearm_r",)):
        relax(body, junction(body, elbow, ELBOW_ABOVE), 6)


def sculpt_female(body, flat_chest):
    throat(body, 0.0065)
    shoulders(body, trapezius_lift=0.020, deltoid=0.012, neck_slimming=0.006)
    clavicles(body, 0.0085)
    arms(body, biceps=1.24, triceps=1.28, forearm=1.32, wrist=1.16)
    centre = torso_centre(body, TORSO)
    torso(body, [(0.86, 1.16, 1.20, 1.14), (0.92, 1.34, 1.25, 1.18), (0.98, 1.28, 1.10, 1.14), (1.04, 1.08, 0.90, 1.06), (1.10, 1.06, 0.85, 1.05),
                 (1.17, 1.0, 0.98, 1.0), (1.25, 1.0, 1.0, 1.0)], TORSO, centre)
    glutes(body)
    limb(body, "thigh_l", "shin_l", [(0.0, 1.14, 1.22, 1.16, 1.02), (0.20, 1.26, 1.34, 1.20, 1.12), (0.44, 1.26, 1.32, 1.18, 1.18),
                                     (0.68, 1.16, 1.20, 1.12, 1.14), (0.88, 1.06, 1.08, 1.06, 1.08), (1.0, 1.0, 1.0, 1.02, 1.0)],
         ("thigh_l",))
    limb(body, "shin_l", "foot_l", [(0.0, 0.95, 0.92, 0.97, 0.92), (0.12, 1.0, 1.0, 1.0, 1.0)], ("shin_l",), fade=0.08)
    calves(body, back=1.32, out=1.36, inward=1.32)
    bust(body, flat_chest)
    sculpt_face_female(body)
    relax(body, junction(body, ("thigh_l", "thigh_r"), body.joint("thigh_l")[1] - 0.15), 10)
    for elbow in (("forearm_l",), ("forearm_r",)):
        relax(body, junction(body, elbow, ELBOW_ABOVE), 6)


def glutes(body):
    hip = body.joint("thigh_l")
    mask = body.weight(TORSO + ("thigh_l", "thigh_r"))
    grab(body, hip + (-0.04, -0.11, -0.12), (0.085, 0.065, 0.075), (0.0, 0.026, -0.012), mask)
    inflate(body, hip + (-0.04, -0.04, -0.13), (0.105, 0.095, 0.080), 0.026, mask)
    inflate(body, hip + (-0.03, -0.15, -0.1), (0.08, 0.05, 0.06), -0.009, mask)


def bust(body, flat_chest):
    """The bust is modelled on the flat-chested base body (`flat_chest`: its render vertex positions), whose nipple sits
    where anatomy puts it (about 19 cm below the sternal notch, the nipples about as far apart). Its small mound is
    pressed onto the ribcage, and each breast is raised from there as a height over the chest wall."""
    nipple = int(np.argmax(np.where(breast_region(body), body.rest[:, 2], -np.inf)))
    to_flat_chest(body, flat_chest)
    ribcage = Ribcage(body, body.p[nipple].copy())
    level_mounds(body, ribcage, body.p[nipple].copy())
    lift_nipples(body, ribcage, body.p[nipple].copy())
    raise_breasts(body, body.p[nipple].copy())


def lift_nipples(body, ribcage, nipple):
    """Moves the skin around each nipple up the ribcage to the height of a young, firm breast; the skin above gathers
    over a long reach so it does not fold."""
    front = front_of_chest(body)
    before = body.p[:, :2].copy()
    for side in (1.0, -1.0):
        across, rise = body.p[:, 0] - nipple[0] * side, body.p[:, 1] - nipple[1]
        reach = np.where(rise > 0.0, NIPPLE_LIFT_REACH[2], NIPPLE_LIFT_REACH[1])
        distance = np.hypot(across / NIPPLE_LIFT_REACH[0], rise / reach)
        body.p[:, 1] += NIPPLE_LIFT * smoothstep(1.0, 0.0, distance) ** 2 * front
    body.p[:, 2] += ribcage.depth(body.p[:, :2]) - ribcage.depth(before)


def raise_breasts(body, nipple):
    """Lifts the skin off the chest wall along its smoothed normal and lets the lower pole hang a little."""
    front = front_of_chest(body)
    normal = evened_out(body, body.normals(), NORMAL_SMOOTHING_PASSES)
    normal /= np.maximum(np.linalg.norm(normal, axis=1), 1e-9)[:, None]
    apex = np.array([max(nipple[0] - BUST_MEDIAL_SHIFT, 0.072), nipple[1], nipple[2]])
    for side in (1.0, -1.0):
        height, up = breast_height(body.p, apex * (side, 1.0, 1.0), side)
        height *= front
        hang = BUST_HANG * height * smoothstep(*BUST_HANG_FROM_TO, up)
        body.p += normal * height[:, None] - np.array([0.0, 1.0, 0.0]) * hang[:, None]


def breast_height(points, nipple, side):
    """The breast seen as a height over its base on the chest wall, measured from the nipple. The base reaches from the
    2nd rib down to the fold at the 6th, and from the edge of the sternum out to the front of the armpit. Along each
    direction the profile is (1 - r^a)^b: towards the 2nd rib a long, almost straight upper pole that sets in softly;
    towards the fold the full, round lower pole that turns back into the fold; medially and laterally in between.
    Returns the height and the relative height above the nipple (negative below it)."""
    outward = (points[:, 0] - nipple[0]) * side
    rise = points[:, 1] - nipple[1]
    across = outward / np.where(outward > 0.0, BUST_LATERAL, BUST_MEDIAL)
    up = rise / np.where(rise > 0.0, BUST_UPPER, BUST_LOWER)
    radius2 = np.maximum(across * across + up * up, 1e-12)
    shares = np.stack([np.maximum(up, 0.0) ** 2, np.minimum(up, 0.0) ** 2, np.minimum(across, 0.0) ** 2,
                       np.maximum(across, 0.0) ** 2], 1) / radius2[:, None]
    exponents = shares @ BUST_PROFILE_EXPONENTS
    radius = np.minimum(np.sqrt(radius2), 1.0)
    height = BUST_PROJECTION * (1.0 - radius ** exponents[:, 0]) ** exponents[:, 1]
    return height, up


class Ribcage:
    """The chest wall without breasts: a smooth surface z(x, y) fitted to the front of the chest around the mounds."""

    def __init__(self, body, nipple):
        self.chest = body.joint("chest")[1]
        front = front_of_chest(body)
        x, y = self.relative(body.p[:, :2])
        around = (front > 0.5) & (mound_share(body.p, nipple) < 0.01) & (x < RIBCAGE_FIT_HALF_WIDTH) & \
                 (y > RIBCAGE_FIT_HEIGHTS[0]) & (y < RIBCAGE_FIT_HEIGHTS[1])
        self.coefficients = np.linalg.lstsq(ribcage_basis(x[around], y[around]), body.p[around, 2], rcond=None)[0]

    def relative(self, points):
        return np.abs(points[:, 0]), points[:, 1] - self.chest

    def depth(self, points):
        return ribcage_basis(*self.relative(points)) @ self.coefficients


def level_mounds(body, ribcage, nipple):
    """The flat-chested base body still has a small mound per side with its own fold: it is pressed onto the ribcage."""
    share = mound_share(body.p, nipple) * front_of_chest(body)
    body.p[:, 2] += share * (ribcage.depth(body.p[:, :2]) - body.p[:, 2])


def mound_share(points, nipple):
    distance = np.min([mound_distance(points, nipple * (side, 1.0, 1.0)) for side in (1.0, -1.0)], axis=0)
    return smoothstep(1.0, MOUND_CORE, distance)


def mound_distance(points, nipple):
    across, up = points[:, 0] - nipple[0], points[:, 1] - nipple[1]
    return np.hypot(across / MOUND_REACH_ACROSS, up / np.where(up > 0.0, MOUND_REACH_UP, MOUND_REACH_DOWN))


def ribcage_basis(x, y):
    return np.stack([np.ones_like(x), x * x, x ** 4, y, y * y, y ** 3, x * x * y], 1)


def breast_region(body):
    chest = body.joint("chest")
    x, y = body.rest[:, 0], body.rest[:, 1]
    return (x > 0.04) & (y > chest[1]) & (y < chest[1] + 0.2)


def to_flat_chest(body, flat_chest):
    flat = np.zeros_like(body.rest)
    flat[body.welded] = flat_chest
    body.p += flat - body.rest


def front_of_chest(body):
    """Skin of the chest that faces forward, below the throat and off the arms: where the wall is a height field. Evened
    out over the neighbours, so a small bump such as the nipple moves along with the skin around it."""
    below_throat = smoothstep(body.joint("neck")[1] - CHEST_TOP_ABOVE_NECK[0], body.joint("neck")[1] - CHEST_TOP_ABOVE_NECK[1],
                              body.p[:, 1])
    torso = body.weight(TORSO_AND_GIRDLE) * (1.0 - body.weight(ARMS))
    return evened_out(body, smoothstep(*TISSUE_FRONT, body.normals()[:, 2]) * below_throat * torso, FRONT_SMOOTHING_PASSES)


def evened_out(body, values, passes):
    i, j = body.edges[:, 0], body.edges[:, 1]
    count = np.bincount(np.concatenate([i, j]), minlength=len(values)) + 1.0
    count = count.reshape((-1,) + (1,) * (values.ndim - 1))
    for _ in range(passes):
        total = values.copy()
        np.add.at(total, i, values[j])
        np.add.at(total, j, values[i])
        values = total / count
    return values


def read_positions(obj_path):
    return np.array([[float(x) for x in line.split()[1:4]] for line in open(obj_path) if line.startswith("v ")])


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
    sculpt_female(female, read_positions(os.path.join(reference, "f_flat", "body.obj")))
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
