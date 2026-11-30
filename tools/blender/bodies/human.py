"""The human body shapes, sculpted by hand on the MakeHuman base body to match docs/concept/schuetze_body_slots.png.

Reference bodies (bind pose, MakeHuman with only the skeleton proportions below):
    python -I tools/blender/bodies/human.py --proportions <dir>/proportions.mhc
    MM_HUMAN_BODY_SHAPE=<dir>/proportions.mhc build-check/mm_charview --archetype 0 --naked --body-obj <dir>/m/body.obj
    MM_HUMAN_BODY_SHAPE=<dir>/proportions.mhc build-check/mm_charview --archetype 4 --naked --body-obj <dir>/f/body.obj
Run:  python -I tools/blender/bodies/human.py <dir>
Writes assets/models/bodies/human.mhc (the engine's body shape) and human_{female,male}.blend (reference body as the
basis shape key, the sculpt as the "concept" key)."""
import os
import sys

import numpy as np

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))

from mm_sculpt import Body, grab, inflate, landmark_front, limb, relax, smoothstep, torso, torso_centre, write_shape_table

HUMAN_RENDER_VERTICES = 14517
TORSO = ("pelvis", "spine", "chest")
TORSO_AND_GIRDLE = TORSO + ("shoulder_l", "shoulder_r", "neck")
SHOULDER_INSET = {"female": 0.0, "male": 0.054}
ARM_LENGTH = {"female": 0.97, "male": 0.975}
ARMS = ("upperarm_l", "upperarm_r", "forearm_l", "forearm_r")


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


def shoulders(body, trapezius_lift, deltoid):
    neck, arm = body.joint("neck"), body.joint("upperarm_l")
    slope = neck + (arm - neck) * 0.45
    grab(body, slope + (0, 0.02, -0.01), (0.075, 0.06, 0.08), (0, trapezius_lift, 0), not_head(body))
    inflate(body, arm + (0.025, -0.01, 0.0), (0.07, 0.085, 0.07), deltoid, body.weight(ARMS + ("shoulder_l", "shoulder_r", "chest")))


def calves(body, back, out, inward):
    limb(body, "shin_l", "foot_l", [(0.02, 1, 1, 1, 1), (0.22, 1.02, out, back, inward), (0.4, 1.01, out * 0.98, back * 0.97, inward),
                                    (0.62, 1, 1.01, 1.02, 1.0), (0.85, 1, 1, 1, 1)], ("shin_l",))


def arms(body, biceps, triceps, forearm):
    limb(body, "upperarm_l", "forearm_l", [(0.1, 1.0, 1.0, 1.0, 1.0), (0.35, biceps, (biceps + triceps) / 2, triceps, 1.0),
                                           (0.6, biceps, (biceps + triceps) / 2, triceps, 1.0), (0.85, 1.0, 1.0, 1.0, 1.0)],
         ("upperarm_l",))
    limb(body, "forearm_l", "hand_l", [(0.05, 1.0, 1.0, 1.0, 1.0), (0.25, forearm, forearm, forearm, forearm),
                                       (0.6, (forearm + 1) / 2, (forearm + 1) / 2, (forearm + 1) / 2, (forearm + 1) / 2), (0.9, 1.0, 1.0, 1.0, 1.0)],
         ("forearm_l",))


def pectorals(body, amount):
    chest = body.joint("chest")
    arm = body.joint("upperarm_l")
    centre = np.array([arm[0] * 0.45, chest[1] + 0.13, 0.0])
    centre[2] = landmark_front(body, (centre[0] - 0.02, centre[0] + 0.02), (centre[1] - 0.02, centre[1] + 0.02))[2] - 0.03
    inflate(body, centre, (0.08, 0.06, 0.06), amount, body.weight(("chest",)))
    inflate(body, centre + (0.0, -0.075, 0.0), (0.08, 0.025, 0.06), -amount * 0.4, body.weight(("chest", "spine")))


def sculpt_male(body):
    throat(body, 0.007)
    shoulders(body, trapezius_lift=0.03, deltoid=0.016)
    arms(body, biceps=1.16, triceps=1.12, forearm=1.1)
    pectorals(body, 0.012)
    centre = torso_centre(body, TORSO)
    torso(body, [(0.86, 1.0, 1.0, 1.0), (0.92, 1.0, 1.05, 1.0), (0.98, 0.97, 1.07, 1.0), (1.06, 0.95, 1.1, 0.98), (1.13, 0.96, 1.13, 0.95),
                 (1.2, 0.93, 0.98, 0.92), (1.28, 0.92, 0.95, 0.93), (1.36, 1.0, 1.0, 1.0)], TORSO, centre)
    hip = body.joint("thigh_l")
    inflate(body, hip + (-0.035, -0.06, -0.12), (0.09, 0.08, 0.07), 0.01, body.weight(TORSO + ("thigh_l", "thigh_r")))
    limb(body, "thigh_l", "shin_l", [(0.0, 1.0, 0.97, 1.0, 0.9), (0.3, 0.97, 0.95, 0.95, 0.95), (0.55, 0.92, 0.9, 0.9, 0.92),
                                     (0.75, 0.92, 0.88, 0.9, 0.9), (0.92, 0.97, 0.95, 0.97, 0.95), (1.0, 1.0, 1.0, 1.0, 1.0)],
         ("thigh_l",))
    calves(body, back=1.22, out=1.16, inward=1.12)
    limb(body, "shin_l", "foot_l", [(0.45, 1.0, 1.0, 1.0, 1.0), (0.7, 1.08, 1.12, 1.1, 1.1), (0.92, 1.03, 1.05, 1.03, 1.05)],
         ("shin_l",), fade=0.1)
    relax(body, junction(body, ("thigh_l", "thigh_r"), body.joint("thigh_l")[1] - 0.15), 10)


def sculpt_female(body):
    throat(body, 0.005)
    shoulders(body, trapezius_lift=0.02, deltoid=0.007)
    centre = torso_centre(body, TORSO)
    torso(body, [(0.9, 1.0, 1.0, 1.0), (0.98, 0.93, 1.0, 1.0), (1.04, 0.94, 1.0, 1.0), (1.1, 0.98, 1.05, 1.0), (1.16, 1.0, 1.06, 1.0),
                 (1.24, 1.0, 1.0, 1.0)], TORSO, centre)
    hip = body.joint("thigh_l")
    glutes(body)
    limb(body, "thigh_l", "shin_l", [(0.0, 1.0, 1.0, 1.0, 0.94), (0.2, 0.95, 0.93, 0.93, 0.88), (0.42, 0.88, 0.84, 0.86, 0.84),
                                     (0.66, 0.86, 0.82, 0.86, 0.82), (0.88, 0.9, 0.86, 0.92, 0.86), (1.0, 0.95, 0.92, 0.97, 0.92)],
         ("thigh_l",))
    limb(body, "shin_l", "foot_l", [(0.0, 0.95, 0.92, 0.97, 0.92), (0.12, 1.0, 1.0, 1.0, 1.0)], ("shin_l",), fade=0.08)
    calves(body, back=1.18, out=1.08, inward=1.06)
    bust(body)
    relax(body, junction(body, ("thigh_l", "thigh_r"), body.joint("thigh_l")[1] - 0.15), 10)


def glutes(body):
    hip = body.joint("thigh_l")
    mask = body.weight(TORSO + ("thigh_l", "thigh_r"))
    grab(body, hip + (-0.04, -0.11, -0.12), (0.08, 0.06, 0.07), (0.0, 0.022, -0.004), mask)
    inflate(body, hip + (-0.04, -0.03, -0.13), (0.08, 0.07, 0.06), 0.006, mask)
    inflate(body, hip + (-0.03, -0.15, -0.1), (0.08, 0.05, 0.06), -0.008, mask)


def bust(body):
    chest = body.joint("chest")
    apex = landmark_front(body, (0.04, 0.15), (chest[1] + 0.02, chest[1] + 0.2))
    mask = body.weight(("chest", "spine"))
    grab(body, apex + (0, -0.02, -0.02), (0.1, 0.1, 0.1), (0.0, 0.016, 0.0), mask)
    inflate(body, apex + (-0.005, 0.07, -0.035), (0.07, 0.05, 0.06), 0.007, mask)
    for side in (1.0, -1.0):
        tip = np.linalg.norm((body.p - apex * (side, 1, 1)) / 0.03, axis=1)
        relax(body, np.clip(1.5 * (1.0 - tip), 0.0, 1.0) * mask, 6)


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
    write_shape_table(path, [(SHOULDER_INSET[g], ARM_LENGTH[g], zero) for g in ("female", "male")])


def main():
    here = os.path.dirname(os.path.abspath(__file__))
    if sys.argv[1:2] == ["--proportions"]:
        proportions_only(sys.argv[2], HUMAN_RENDER_VERTICES)
        return
    args = [a for a in sys.argv[1:] if not a.startswith("-")]
    reference = args[0] if args else os.environ.get("MM_BODY_REFERENCE", "")
    out_dir = args[1] if len(args) > 1 else os.path.join(here, "..", "..", "..", "assets", "models", "bodies")
    os.makedirs(out_dir, exist_ok=True)
    female = Body(os.path.join(reference, "f", "body.obj"))
    male = Body(os.path.join(reference, "m", "body.obj"))
    sculpt_female(female)
    sculpt_male(male)
    write_shape_table(os.path.join(out_dir, "human.mhc"), [(SHOULDER_INSET[name], ARM_LENGTH[name], body.offsets())
                                                           for name, body in (("female", female), ("male", male))])
    for name, body in (("female", female), ("male", male)):
        moved = np.linalg.norm(body.p - body.rest, axis=1)
        print(f"{name}: {len(body.rest)} vertices, largest move {moved.max() * 100:.1f} cm, mean {moved.mean() * 1000:.1f} mm")
    if os.environ.get("MM_BODY_BLEND", "1") != "0":
        for name, body in (("female", female), ("male", male)):
            save_blend(os.path.join(out_dir, f"human_{name}.blend"), body)


if __name__ == "__main__":
    main()
