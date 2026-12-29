"""Control rig for hand-keyed action clips: animate a few controls in Blender, bake them onto the engine rig.

Controls are empties: pelvis (offset + tilt), torso, head, two arms and two feet. Blender's F-curves interpolate the
authored keys; every sampled frame then solves the legs from the foot controls, so planted feet stay planted.
Angles are radians in the engine frame (+Y up, +Z forward, +X to the character's left): pitch + leans forward,
yaw + turns to the left, roll + lifts the left side. Arms: swing + forward, spread + away from the body.
"""
import math
import os
import sys

import bpy
import mathutils

ACTION_DIR = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(ACTION_DIR, ".."))

import mm_retarget
from mm_retarget import ENGINE_BONES, ENGINE_OFFSET, SAMPLE_FPS, Clip

ANIM_DIR = os.path.join(ACTION_DIR, "..", "..", "..", "..", "assets", "anims")
THIGH = 0.44
SHIN = 0.43
REACH = 0.985 * (THIGH + SHIN)
ANKLE = 0.08
TOE_ROLL = 0.13
HALF_CYCLE = 0.5
MIRRORED_AXES = {"pelvis": (0, 4, 5), "torso": (1, 2), "head": (1, 2)}


def pelvis(x=0.0, y=0.0, z=0.0, pitch=0.0, yaw=0.0, roll=0.0):
    return (x, y, z, pitch, yaw, roll)


def torso(spine_pitch=0.0, chest_pitch=0.0, yaw=0.0, roll=0.0, shrug=0.0):
    return (spine_pitch, yaw, roll, chest_pitch, shrug)


def head(pitch=0.0, yaw=0.0, roll=0.0):
    return (pitch, yaw, roll)


def arm(swing, spread, elbow, twist=0.0, wrist=0.0):
    return (swing, spread, elbow, twist, wrist)


def foot(x, z, lift=0.0, pitch=0.0):
    return (x, z, lift, pitch)


def rot(axis, angle):
    return mathutils.Quaternion(axis, angle)


def rx(angle):
    return rot((1, 0, 0), angle)


def ry(angle):
    return rot((0, 1, 0), angle)


def rz(angle):
    return rot((0, 0, 1), angle)


class Track:
    """Keys of one control: (phase, values). `planted` = phase range in which the foot travels at constant speed."""

    def __init__(self, keys, planted=None):
        self.keys = sorted(keys)
        self.planted = planted

    def shifted(self, phase):
        planted = None if self.planted is None else (self.planted[0] + phase, self.planted[1] + phase)
        return Track([(p + phase, v) for p, v in self.keys], planted)


def mirrored_half(control, keys):
    """Completes a gait control authored for the left step with its mirrored right step."""
    flipped = MIRRORED_AXES[control]
    other = [(p + HALF_CYCLE, tuple(-c if i in flipped else c for i, c in enumerate(v))) for p, v in keys]
    return Track(list(keys) + other)


def gait(pelvis_keys, torso_keys, head_keys, left_arm, left_foot, planted):
    """A symmetric gait from the left step: phase 0 = left foot contact, 0.5 = right foot contact."""
    arm_track, foot_track = Track(left_arm), Track(left_foot, planted)
    return {
        "pelvis": mirrored_half("pelvis", pelvis_keys), "torso": mirrored_half("torso", torso_keys),
        "head": mirrored_half("head", head_keys),
        "arm_l": arm_track, "arm_r": arm_track.shifted(HALF_CYCLE),
        "foot_l": foot_track, "foot_r": foot_track.shifted(HALF_CYCLE),
    }


def tracked(foot_keys, beside):
    """The same step with the planted foot `beside` metres from the middle line."""
    shift = beside - foot_keys[0][1][0]
    return [(phase, (x + shift, *rest)) for phase, (x, *rest) in foot_keys]


def fcurves_of(obj):
    action, slot = obj.animation_data.action, obj.animation_data.action_slot
    return action.layers[0].strips[0].channelbag(slot).fcurves


def key_control(name, track, frame_count):
    obj = bpy.data.objects.new(name, None)
    bpy.context.scene.collection.objects.link(obj)
    channels = len(track.keys[0][1])
    for channel in range(channels):
        obj[f"c{channel}"] = 0.0
    for cycle in (-2, -1, 0, 1, 2):
        for phase, values in track.keys:
            for channel, value in enumerate(values):
                obj[f"c{channel}"] = float(value)
                obj.keyframe_insert(f'["c{channel}"]', frame=(phase + cycle) * frame_count)
    if track.planted:
        make_travel_constant(obj, track.planted, frame_count)
    return obj, channels


def make_travel_constant(obj, planted, frame_count):
    travel = next(c for c in fcurves_of(obj) if c.data_path == '["c1"]')
    start, end = planted
    for point in travel.keyframe_points:
        phase = (point.co.x / frame_count - start) % 1.0
        if phase < end - start - 1e-4 or phase > 1.0 - 1e-4:
            point.interpolation = "LINEAR"


def solve_leg(side, pelvis_rotation, pelvis_position, control):
    x, z, lift, pitch = control
    sign = 1.0 if side == "l" else -1.0
    ankle = mathutils.Vector((sign * x, ANKLE + lift + TOE_ROLL * math.sin(abs(pitch)), z))
    hip = pelvis_position + pelvis_rotation @ mathutils.Vector(ENGINE_OFFSET[f"thigh_{side}"])
    local = pelvis_rotation.inverted() @ (ankle - hip)
    down = max(-local.y, 0.05)
    roll = math.atan2(local.x, down)
    forward, depth = local.z, math.hypot(down, local.x)
    distance = min(math.hypot(forward, depth), REACH)
    knee = math.pi - math.acos((THIGH ** 2 + SHIN ** 2 - distance ** 2) / (2 * THIGH * SHIN))
    hip_angle = math.atan2(forward, depth) + math.acos((THIGH ** 2 + distance ** 2 - SHIN ** 2) / (2 * THIGH * distance))
    thigh, shin = rz(roll) @ rx(-hip_angle), rx(knee)
    return thigh, shin, (pelvis_rotation @ thigh @ shin).inverted() @ rx(pitch)


def solve_arm(side, control, shrug):
    swing, spread, elbow, twist, wrist = control
    sign = 1.0 if side == "l" else -1.0
    return rz(sign * shrug), rz(sign * spread) @ rx(-swing) @ ry(sign * twist), rx(-elbow), rx(-wrist)


def solve_frame(controls):
    px, py, pz, pitch, yaw, roll = controls["pelvis"]
    spine_pitch, torso_yaw, torso_roll, chest_pitch, shrug = controls["torso"]
    offset = mathutils.Vector((px, py, pz))
    r = {"pelvis": ry(yaw) @ rx(pitch) @ rz(roll)}
    spine_world = ry(0.5 * (yaw + torso_yaw)) @ rx(pitch + spine_pitch) @ rz(0.5 * (roll + torso_roll))
    chest_world = ry(torso_yaw) @ rx(pitch + spine_pitch + chest_pitch) @ rz(torso_roll)
    head_pitch, head_yaw, head_roll = controls["head"]
    head_world = ry(head_yaw) @ rx(head_pitch) @ rz(head_roll)
    r["spine"] = r["pelvis"].inverted() @ spine_world
    r["chest"] = spine_world.inverted() @ chest_world
    chest_to_head = chest_world.inverted() @ head_world
    r["neck"] = mathutils.Quaternion().slerp(chest_to_head, 0.5)
    r["head"] = r["neck"].inverted() @ chest_to_head
    pelvis_position = mathutils.Vector(ENGINE_OFFSET["pelvis"]) + offset
    for side in ("l", "r"):
        limbs = solve_arm(side, controls[f"arm_{side}"], shrug)
        for bone, q in zip(("shoulder", "upperarm", "forearm", "hand"), limbs):
            r[f"{bone}_{side}"] = q
        for bone, q in zip(("thigh", "shin", "foot"), solve_leg(side, r["pelvis"], pelvis_position, controls[f"foot_{side}"])):
            r[f"{bone}_{side}"] = q
    return offset, [r[bone].normalized() for bone in ENGINE_BONES]


def bake(name, seconds, tracks):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.render.fps = int(SAMPLE_FPS)
    scene.render.fps_base = 1.0
    frame_count = round(seconds * SAMPLE_FPS)
    rig = {control: key_control(control, track, frame_count) for control, track in tracks.items()}
    frames = []
    for frame in range(frame_count + 1):
        scene.frame_set(frame)
        depsgraph = bpy.context.evaluated_depsgraph_get()
        controls = {name: tuple(obj.evaluated_get(depsgraph)[f"c{i}"] for i in range(count)) for name, (obj, count) in rig.items()}
        frames.append(solve_frame(controls))
    return Clip(name, frames, True)


def export(clip):
    mm_retarget.write_clip_set(os.path.join(ANIM_DIR, f"{clip.name}.mmc"), [clip])
