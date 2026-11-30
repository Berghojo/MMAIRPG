"""The human body shapes, sculpted by hand on the MakeHuman base body to match docs/concept/schuetze_body_slots.png.

Reference bodies (bind pose, MakeHuman with only the skeleton proportions below):
    python -I tools/blender/bodies/human.py --proportions <dir>/proportions.mhc
    MM_HUMAN_BODY_SHAPE=<dir>/proportions.mhc build-check/mm_charview --archetype 0 --naked --body-obj <dir>/m/body.obj
    MM_HUMAN_BODY_SHAPE=<dir>/proportions.mhc build-check/mm_charview --archetype 4 --naked --body-obj <dir>/f/body.obj
    MM_HUMAN_BODY_SHAPE=<dir>/proportions.mhc build-check/mm_charview --archetype 4 --naked --slider 5,0 --body-obj <dir>/f_flat/body.obj
Run:  python -I tools/blender/bodies/human.py <dir>
Writes assets/models/bodies/human.mhc (the engine's body shape) and human_{female,male}.blend (reference body as the
basis shape key, the sculpt as the "concept" key)."""
import os
import sys

import numpy as np

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))

from mm_sculpt import Body, grab, inflate, landmark_front, limb, relax, smooth_falloff, smoothstep, torso, torso_centre, write_shape_table

HUMAN_RENDER_VERTICES = 14517
TORSO = ("pelvis", "spine", "chest")
TORSO_AND_GIRDLE = TORSO + ("shoulder_l", "shoulder_r", "neck")
SHOULDER_INSET = {"female": 0.0, "male": 0.054}
ARM_LENGTH = {"female": 0.97, "male": 0.975}
ARMS = ("upperarm_l", "upperarm_r", "forearm_l", "forearm_r")
BUST_NIPPLE_FROM_CHEST = np.array([0.088, 0.195])
BUST_PROJECTION = 0.082
BUST_LOWER_POLE_RADIUS = 0.073
BUST_NIPPLE_ELEVATION = -20.0
BUST_ROOT_ABOVE_NIPPLE = 0.1
BUST_ROOT_RADIUS = 0.03
BUST_ROOT_EMBEDDING = 0.006
BUST_WIDTH = 0.95
BUST_FOLD_BLEND_LOWER, BUST_FOLD_BLEND_UPPER = 0.025, 0.07
BUST_WRAP_REACH = (0.025, 0.06)
BUST_WRAP_ITERATIONS, BUST_PROJECTION_STEPS = 15, 2
BUST_EXIT_SEARCH, BUST_EXIT_STEPS = 0.2, 20
GRADIENT_STEP = 1e-4
TISSUE_REACH_ACROSS, TISSUE_REACH_DOWN, TISSUE_REACH_UP = 0.08, 0.1, 0.24
TISSUE_FRONT = (0.1, 0.5)
FRONT_SMOOTHING_PASSES = 4
CHEST_TOP_ABOVE_NECK = (-0.01, 0.03)
TISSUE_SMOOTHING_SHIFT = 0.01
MOUND_REACH_ACROSS, MOUND_REACH_DOWN, MOUND_REACH_UP = 0.1, 0.1, 0.12
MOUND_CORE = 0.6
RIBCAGE_FIT_HALF_WIDTH = 0.17
RIBCAGE_FIT_HEIGHTS = (-0.03, 0.3)
TISSUE_SMOOTHING_PASSES = 12
TAUBIN_FACTORS = (0.5, -0.53)
SURFACE_SAMPLES = 4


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
    slope = neck + (arm - neck) * 0.58
    grab(body, slope + (0, 0.005, -0.02), (0.07, 0.055, 0.08), (0, trapezius_lift, 0), not_head(body))
    inflate(body, neck + (0.055, -0.005, -0.01), (0.03, 0.04, 0.05), -neck_slimming, not_head(body))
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
    centre = np.array([arm[0] * 0.45, chest[1] + 0.18, 0.0])
    centre[2] = landmark_front(body, (centre[0] - 0.02, centre[0] + 0.02), (centre[1] - 0.02, centre[1] + 0.02))[2] - 0.03
    inflate(body, centre, (0.09, 0.075, 0.07), amount, body.weight(("chest", "shoulder_l", "shoulder_r")))
    inflate(body, centre + (0.0, -0.095, 0.0), (0.08, 0.025, 0.06), -amount * 0.35, body.weight(("chest", "spine")))


def sculpt_male(body):
    throat(body, 0.007)
    shoulders(body, trapezius_lift=0.016, deltoid=0.016, neck_slimming=0.006)
    arms(body, biceps=1.16, triceps=1.12, forearm=1.1)
    pectorals(body, 0.016)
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


def sculpt_female(body, flat_chest):
    throat(body, 0.005)
    shoulders(body, trapezius_lift=0.008, deltoid=0.007, neck_slimming=0.004)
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
    bust(body, flat_chest)
    relax(body, junction(body, ("thigh_l", "thigh_r"), body.joint("thigh_l")[1] - 0.15), 10)


def glutes(body):
    hip = body.joint("thigh_l")
    mask = body.weight(TORSO + ("thigh_l", "thigh_r"))
    grab(body, hip + (-0.04, -0.11, -0.12), (0.08, 0.06, 0.07), (0.0, 0.022, -0.004), mask)
    inflate(body, hip + (-0.04, -0.03, -0.13), (0.08, 0.07, 0.06), 0.006, mask)
    inflate(body, hip + (-0.03, -0.15, -0.1), (0.08, 0.05, 0.06), -0.008, mask)


def bust(body, flat_chest):
    """The bust is modelled on the flat-chested base body (`flat_chest`: its render vertex positions): the base mesh's
    breasts are swapped for that flat wall, the chest skin with the nipple slides along the wall to the new nipple
    height, and the skin is wrapped onto one teardrop per side. As on a real breast the base runs from high on the upper
    chest down to the fold: a long, nearly straight upper pole falls from the root to the nipple, and the fuller, round
    lower pole carries most of the volume below the nipple line, hangs a little and curves back into the fold."""
    nipple = int(np.argmax(np.where(breast_region(body), body.rest[:, 2], -np.inf)))
    to_flat_chest(body, flat_chest)
    ribcage = Ribcage(body, body.p[nipple].copy())
    level_mounds(body, ribcage, body.p[nipple].copy())
    target = np.array([BUST_NIPPLE_FROM_CHEST[0], body.joint("chest")[1] + BUST_NIPPLE_FROM_CHEST[1]])
    slide_tissue(body, ribcage, body.p[nipple, :2].copy(), target)
    shapes = [teardrop(body, body.p[nipple] * (side, 1.0, 1.0) + (0.0, 0.0, BUST_PROJECTION)) for side in (1.0, -1.0)]
    shrink_wrap(body, shapes)


def teardrop(body, nipple):
    """The lower pole is a sphere whose front carries the nipple, raised by BUST_NIPPLE_ELEVATION as seen from the side;
    the root is a small sphere sunk into the wall above it. The breast is their round cone."""
    elevation = np.radians(BUST_NIPPLE_ELEVATION)
    lower = nipple - BUST_LOWER_POLE_RADIUS * np.array([0.0, np.sin(elevation), np.cos(elevation)])
    root_height = nipple[1] + BUST_ROOT_ABOVE_NIPPLE
    wall = wall_depth(body.p[front_of_chest(body) > 0.5], np.array([[nipple[0], root_height]]))[0]
    root = np.array([nipple[0], root_height, wall + BUST_ROOT_EMBEDDING - BUST_ROOT_RADIUS])
    return lower, root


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


def slide_tissue(body, ribcage, nipple, apex):
    """Moves the skin around each nipple to the apex within the chest wall: x and y shift with a soft falloff (longer
    above, so the upper chest gathers instead of folding), z follows the wall, and the moved skin is evened out without
    shrinking (a plain relax would sink the convex chest into a dent under the breasts)."""
    front = front_of_chest(body)
    before = body.p[:, :2].copy()
    for side in (1.0, -1.0):
        source, target = nipple * (side, 1.0), apex * (side, 1.0)
        across, up = body.p[:, 0] - source[0], body.p[:, 1] - source[1]
        reach = np.where(up > 0.0, TISSUE_REACH_UP, TISSUE_REACH_DOWN)
        share = smooth_falloff(np.hypot(across / TISSUE_REACH_ACROSS, up / reach)) * front
        body.p[:, :2] += share[:, None] * (target - source)
    shift = np.linalg.norm(body.p[:, :2] - before, axis=1)
    moved = shift > 1e-6
    body.p[moved, 2] += ribcage.depth(body.p[moved, :2]) - ribcage.depth(before[moved])
    smooth_without_shrinking(body, np.clip(shift / TISSUE_SMOOTHING_SHIFT, 0.0, 1.0) * front, TISSUE_SMOOTHING_PASSES)


def smooth_without_shrinking(body, weight, passes):
    """Taubin smoothing: a shrinking and an inflating Laplacian step per pass, so creases even out but the surface keeps
    its volume."""
    for _ in range(passes):
        for factor in TAUBIN_FACTORS:
            body.p += laplacian(body) * (factor * weight)[:, None]


def wall_depth(wall, points):
    distance = np.linalg.norm(points[:, None, :] - wall[None, :, :2], axis=2)
    nearest = np.argsort(distance, axis=1)[:, :SURFACE_SAMPLES]
    weight = 1.0 / np.maximum(np.take_along_axis(distance, nearest, axis=1), 1e-5)
    return (wall[nearest, 2] * weight).sum(axis=1) / weight.sum(axis=1)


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
    for _ in range(passes):
        values = (values + np.bincount(i, values[j], len(values)) + np.bincount(j, values[i], len(values))) / count
    return values


class ChestSurface:
    """Signed distance to the chest with its bust for the skin vertices in `moving`: the smooth union of each vertex's
    own wall (the tangent plane at its starting point) and the teardrops."""

    def __init__(self, body, shapes, moving):
        self.shapes = shapes
        self.wall_point = body.p[moving].copy()
        self.wall_normal = body.normals()[moving]

    def distance(self, points):
        wall = np.sum((points - self.wall_point) * self.wall_normal, axis=1)
        return smooth_minimum(wall, breast_distance(points, self.shapes), self.fold_blend(points))

    def fold_blend(self, points):
        """Tight at the fold under the lower pole, soft where the upper pole runs into the upper chest."""
        lower, root = self.shapes[0]
        height = smoothstep(lower[1] - BUST_LOWER_POLE_RADIUS, root[1], points[:, 1])
        return BUST_FOLD_BLEND_LOWER + (BUST_FOLD_BLEND_UPPER - BUST_FOLD_BLEND_LOWER) * height

    def gradient(self, points):
        steps = np.eye(3) * GRADIENT_STEP
        return np.stack([(self.distance(points + step) - self.distance(points - step)) / (2 * GRADIENT_STEP)
                         for step in steps], 1)


def breast_distance(points, shapes):
    return np.min([round_cone_distance(narrowed(points, lower), lower, root, BUST_LOWER_POLE_RADIUS, BUST_ROOT_RADIUS)
                   for lower, root in shapes], axis=0)


def narrowed(points, centre):
    return centre + (points - centre) * np.array([1.0 / BUST_WIDTH, 1.0, 1.0])


def round_cone_distance(points, a, b, radius_a, radius_b):
    """Signed distance to the hull of two spheres (centre a with radius_a, centre b with radius_b)."""
    axis = b - a
    length2 = axis @ axis
    radius_step = radius_a - radius_b
    slant2 = length2 - radius_step * radius_step
    offset = points - a
    along = offset @ axis
    beyond = along - length2
    across2 = np.sum((offset * length2 - along[:, None] * axis) ** 2, axis=1)
    along2, beyond2 = along * along * length2, beyond * beyond * length2
    k = np.sign(radius_step) * radius_step * radius_step * across2
    near_b = np.sign(beyond) * slant2 * beyond2 > k
    near_a = np.sign(along) * slant2 * along2 < k
    on_b = np.sqrt(across2 + beyond2) / length2 - radius_b
    on_a = np.sqrt(across2 + along2) / length2 - radius_a
    on_side = (np.sqrt(across2 * slant2 / length2) + along * radius_step) / length2 - radius_a
    return np.where(near_b, on_b, np.where(near_a, on_a, on_side))


def smooth_minimum(a, b, blend):
    overlap = np.maximum(blend - np.abs(a - b), 0.0) / blend
    return np.minimum(a, b) - overlap * overlap * blend * 0.25


def shrink_wrap(body, shapes):
    """Lifts the skin out of the breasts along the wall normal (so each point keeps its place as seen from the front),
    then alternates projecting it onto the chest surface with relaxing it along that surface, so the vertices spread
    over the round lower pole instead of stretching or folding at the fold."""
    share = smoothstep(BUST_WRAP_REACH[1], BUST_WRAP_REACH[0], breast_distance(body.p, shapes)) * front_of_chest(body)
    moving = np.where(share > 0.0)[0]
    share = share[moving]
    chest = ChestSurface(body, shapes, moving)
    lift_out_along_wall(body, chest, moving, share)
    for _ in range(BUST_WRAP_ITERATIONS):
        project_onto(body, chest, moving, share)
        shift = laplacian(body)[moving]
        normal = chest.gradient(body.p[moving])
        normal /= np.maximum(np.linalg.norm(normal, axis=1), 1e-9)[:, None]
        shift -= normal * np.sum(shift * normal, axis=1)[:, None]
        body.p[moving] += shift * (0.5 * share)[:, None]
    project_onto(body, chest, moving, share)


def lift_out_along_wall(body, chest, moving, share):
    points, normal = body.p[moving], chest.wall_normal
    inside = breast_distance(points, chest.shapes) < 0.0
    near, far = np.zeros(len(points)), np.full(len(points), BUST_EXIT_SEARCH)
    for _ in range(BUST_EXIT_STEPS):
        middle = (near + far) * 0.5
        still_inside = breast_distance(points + normal * middle[:, None], chest.shapes) < 0.0
        near, far = np.where(still_inside, middle, near), np.where(still_inside, far, middle)
    body.p[moving] += normal * (np.where(inside, far, 0.0) * share)[:, None]


def laplacian(body):
    """Each vertex's offset to the average of its neighbours (its share of the surface's detail)."""
    i, j = body.edges[:, 0], body.edges[:, 1]
    count = np.maximum(np.bincount(np.concatenate([i, j]), minlength=len(body.p)), 1).astype(float)
    total = np.zeros_like(body.p)
    np.add.at(total, i, body.p[j])
    np.add.at(total, j, body.p[i])
    return total / count[:, None] - body.p


def project_onto(body, chest, moving, share):
    for _ in range(BUST_PROJECTION_STEPS):
        points = body.p[moving]
        gradient = chest.gradient(points)
        step = chest.distance(points) / np.maximum(np.sum(gradient * gradient, axis=1), 1e-9)
        body.p[moving] -= gradient * (step * share)[:, None]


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
    sculpt_female(female, read_positions(os.path.join(reference, "f_flat", "body.obj")))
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
