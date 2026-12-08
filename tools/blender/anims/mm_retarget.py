"""Retargets glTF animation clips onto the engine's humanoid rig and writes an engine clip set (.mmc).

The engine rig (game/sim/character.cpp humanoidRig) has every bone's world rotation at identity in its rest pose:
arms hang straight down, +Y up, +Z forward, +X to the character's left. A source bone's motion is taken as its
world-space rotation relative to its own rest pose, applied on top of the rotation that lays the engine bone along
the source bone in that rest pose (shortest arc, so a T-pose arm keeps its palm down and thumb forward).
"""
import math
import struct

import bpy
import mathutils

ENGINE_BONES = [
    "pelvis", "spine", "chest", "neck", "head",
    "shoulder_l", "upperarm_l", "forearm_l", "hand_l", "thigh_l", "shin_l", "foot_l",
    "shoulder_r", "upperarm_r", "forearm_r", "hand_r", "thigh_r", "shin_r", "foot_r",
]
ENGINE_PARENT = {
    "pelvis": None, "spine": "pelvis", "chest": "spine", "neck": "chest", "head": "neck",
    "shoulder_l": "chest", "upperarm_l": "shoulder_l", "forearm_l": "upperarm_l", "hand_l": "forearm_l",
    "thigh_l": "pelvis", "shin_l": "thigh_l", "foot_l": "shin_l",
    "shoulder_r": "chest", "upperarm_r": "shoulder_r", "forearm_r": "upperarm_r", "hand_r": "forearm_r",
    "thigh_r": "pelvis", "shin_r": "thigh_r", "foot_r": "shin_r",
}
UP = mathutils.Vector((0, 1, 0))
DOWN = mathutils.Vector((0, -1, 0))
ENGINE_DIRECTION = {
    "pelvis": UP, "spine": UP, "chest": UP, "neck": UP, "head": UP,
    "shoulder_l": mathutils.Vector((1, 0, 0)), "shoulder_r": mathutils.Vector((-1, 0, 0)),
    "upperarm_l": DOWN, "forearm_l": DOWN, "hand_l": DOWN, "thigh_l": DOWN, "shin_l": DOWN,
    "upperarm_r": DOWN, "forearm_r": DOWN, "hand_r": DOWN, "thigh_r": DOWN, "shin_r": DOWN,
}
FOOT_BONES = ("foot_l", "foot_r")
ENGINE_HIP_HEIGHT = 0.95
SAMPLE_FPS = 30.0
MAGIC = b"MMAC"
VERSION = 1
BLENDER_TO_ENGINE = mathutils.Matrix(((1, 0, 0), (0, 0, 1), (0, -1, 0)))


class SourceBone:
    def __init__(self, bones, head, tail):
        self.bones = bones
        self.head = head
        self.tail = tail


def to_engine_rotation(matrix3):
    return (BLENDER_TO_ENGINE @ matrix3 @ BLENDER_TO_ENGINE.transposed()).to_quaternion().normalized()


def to_engine_point(vector):
    return BLENDER_TO_ENGINE @ vector


def import_armature(path):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.gltf(filepath=path)
    return next(o for o in bpy.data.objects if o.type == "ARMATURE")


def rest_rotation(armature, bone_name):
    bone = armature.data.bones[bone_name]
    return to_engine_rotation(armature.matrix_world.to_3x3() @ bone.matrix_local.to_3x3())


def rest_head(armature, bone_name):
    return to_engine_point(armature.matrix_world @ armature.data.bones[bone_name].head_local)


def pose_rotation(armature, bone_name):
    return to_engine_rotation(armature.matrix_world.to_3x3() @ armature.pose.bones[bone_name].matrix.to_3x3())


def pose_head(armature, bone_name):
    return to_engine_point(armature.matrix_world @ armature.pose.bones[bone_name].head)


def shortest_arc(a, b):
    return a.normalized().rotation_difference(b.normalized())


def average_rotation(quaternions):
    total = quaternions[0].copy()
    for count, q in enumerate(quaternions[1:], start=2):
        total = total.slerp(q, 1.0 / count)
    return total


class Retargeter:
    def __init__(self, armature, mapping, hip_bones):
        self.armature = armature
        self.mapping = mapping
        self.hip_bones = hip_bones
        self.rest = {}
        self.align = {}
        for name in ENGINE_BONES:
            src = mapping[name]
            self.rest[name] = [rest_rotation(armature, b).inverted() for b in src.bones]
            direction = rest_head(armature, src.tail) - rest_head(armature, src.head)
            target = direction if name in FOOT_BONES else ENGINE_DIRECTION[name]
            self.align[name] = shortest_arc(target, direction)
        self.rest_hip = self.hip_centre(rest_head)
        self.scale = ENGINE_HIP_HEIGHT / self.rest_hip.y

    def hip_centre(self, head_of):
        points = [head_of(self.armature, b) for b in self.hip_bones]
        return sum(points, mathutils.Vector()) / len(points)

    def world_rotations(self):
        out = {}
        for name in ENGINE_BONES:
            src = self.mapping[name]
            deltas = [pose_rotation(self.armature, b) @ rest for b, rest in zip(src.bones, self.rest[name])]
            out[name] = average_rotation(deltas) @ self.align[name]
        return out

    def frame(self):
        world = self.world_rotations()
        local = []
        for name in ENGINE_BONES:
            parent = ENGINE_PARENT[name]
            q = world[name] if parent is None else world[parent].inverted() @ world[name]
            local.append(q.normalized())
        offset = (self.hip_centre(pose_head) - self.rest_hip) * self.scale
        return offset, local


def set_time(seconds):
    scene = bpy.context.scene
    frame = seconds * scene.render.fps / scene.render.fps_base
    whole = math.floor(frame)
    scene.frame_set(int(whole), subframe=frame - whole)


def action_length(action):
    scene = bpy.context.scene
    start, end = action.frame_range
    return (end - start) / (scene.render.fps / scene.render.fps_base)


def sample_action(retargeter, action_name):
    action = bpy.data.actions[action_name]
    retargeter.armature.animation_data.action = action
    length = action_length(action)
    count = max(2, int(round(length * SAMPLE_FPS)) + 1)
    frames = []
    for i in range(count):
        set_time(min(i / SAMPLE_FPS, length))
        frames.append(retargeter.frame())
    return frames


def remove_drift(frames, looping):
    if not looping or len(frames) < 2:
        return frames
    drift = frames[-1][0] - frames[0][0]
    n = len(frames) - 1
    out = []
    for i, (offset, rotations) in enumerate(frames):
        corrected = offset - drift * (i / n)
        corrected.y = offset.y
        out.append((corrected, rotations))
    return out


def centre_horizontally(frames):
    mean = sum((f[0] for f in frames), mathutils.Vector()) / len(frames)
    return [(mathutils.Vector((o.x - mean.x, o.y, o.z - mean.z)), r) for o, r in frames]


ENGINE_OFFSET = {
    "pelvis": (0, 1.0, 0), "spine": (0, 0.12, 0), "chest": (0, 0.2, 0), "neck": (0, 0.24, 0), "head": (0, 0.08, 0),
    "shoulder_l": (0.19, 0.19, 0), "upperarm_l": (0.03, 0, 0), "forearm_l": (0, -0.29, 0), "hand_l": (0, -0.26, 0),
    "thigh_l": (0.1, -0.05, 0), "shin_l": (0, -0.44, 0), "foot_l": (0, -0.43, 0),
    "shoulder_r": (-0.19, 0.19, 0), "upperarm_r": (-0.03, 0, 0), "forearm_r": (0, -0.29, 0), "hand_r": (0, -0.26, 0),
    "thigh_r": (-0.1, -0.05, 0), "shin_r": (0, -0.44, 0), "foot_r": (0, -0.43, 0),
}
HAND_REACH = mathutils.Vector((0, -0.1, 0))


def forward_kinematics(offset, rotations):
    world, position = {}, {}
    for name, q in zip(ENGINE_BONES, rotations):
        parent = ENGINE_PARENT[name]
        local = mathutils.Vector(ENGINE_OFFSET[name])
        if parent is None:
            world[name], position[name] = q, local + offset
        else:
            world[name] = world[parent] @ q
            position[name] = position[parent] + world[parent] @ local
    return world, position


def hand_point(frame, side):
    world, position = forward_kinematics(*frame)
    return position[f"hand_{side}"] + world[f"hand_{side}"] @ HAND_REACH


def strike_peak(frames, start, side):
    best, best_time = -1.0, start
    for i in range(1, len(frames)):
        t = i / SAMPLE_FPS
        if t < start:
            continue
        speed = (hand_point(frames[i], side) - hand_point(frames[i - 1], side)).length
        if speed > best:
            best, best_time = speed, t
    return best_time


def feet_centre(frame):
    _, position = forward_kinematics(*frame)
    centre = (position["foot_l"] + position["foot_r"]) * 0.5
    return mathutils.Vector((centre.x, 0, centre.z))


def anchor_to_feet(frames):
    return [(offset - feet_centre((offset, rotations)), rotations) for offset, rotations in frames]


class Clip:
    def __init__(self, name, frames, looping, events=None):
        self.name = name
        self.frames = frames
        self.looping = looping
        self.events = events or []


def write_string(out, text):
    data = text.encode("ascii")
    out += struct.pack("<B", len(data)) + data


def write_clip_set(path, clips):
    out = bytearray()
    out += MAGIC + struct.pack("<I", VERSION)
    out += struct.pack("<I", len(ENGINE_BONES))
    for name in ENGINE_BONES:
        write_string(out, name)
    out += struct.pack("<I", len(clips))
    for clip in clips:
        frames = clip.frames[:-1] if clip.looping else clip.frames
        write_string(out, clip.name)
        out += struct.pack("<fBI", SAMPLE_FPS, 1 if clip.looping else 0, len(frames))
        out += struct.pack("<I", len(clip.events))
        for event, seconds in clip.events:
            write_string(out, event)
            out += struct.pack("<f", seconds)
        for offset, rotations in frames:
            out += struct.pack("<3f", offset.x, offset.y, offset.z)
            for q in rotations:
                out += struct.pack("<4f", q.x, q.y, q.z, q.w)
    with open(path, "wb") as f:
        f.write(out)
    print(f"wrote {path}: {len(clips)} clips, {len(out)} bytes")


def chain_mapping(names):
    return {
        "pelvis": SourceBone([names["hips"]], names["hips"], names["spine1"]),
        "spine": SourceBone([names["spine1"], names["spine2"]], names["spine1"], names["spine3"]),
        "chest": SourceBone([names["spine3"]], names["spine3"], names["neck"]),
        "neck": SourceBone([names["neck"]], names["neck"], names["head"]),
        "head": SourceBone([names["head"]], names["neck"], names["head"]),
        **{f"{engine}_{side}": SourceBone([names[f"{part}_{side}"]], names[f"{part}_{side}"], names[f"{child}_{side}"])
           for side in ("l", "r")
           for engine, part, child in (("shoulder", "clavicle", "upperarm"), ("upperarm", "upperarm", "forearm"),
                                       ("forearm", "forearm", "hand"), ("hand", "hand", "finger"),
                                       ("thigh", "thigh", "shin"), ("shin", "shin", "foot"), ("foot", "foot", "toe"))},
    }


def build_clip(retargeter, spec):
    frames = []
    for part in spec["actions"]:
        sampled = sample_action(retargeter, part)
        frames.extend(sampled if not frames else sampled[1:])
    looping = spec.get("loop", False)
    frames = centre_horizontally(remove_drift(frames, looping)) if looping or spec.get("in_place", False) else frames
    if spec.get("feet_anchored"):
        frames = anchor_to_feet(frames)
    events = []
    if spec.get("strike"):
        events.append(("hit", strike_peak(frames, spec.get("strike_after", 0.0), spec.get("hand", "r"))))
    return Clip(spec["name"], frames, looping, events)


def export_clip_set(glb_path, out_path, names, specs):
    armature = import_armature(glb_path)
    if armature.animation_data is None:
        armature.animation_data_create()
    retargeter = Retargeter(armature, chain_mapping(names), [names["thigh_l"], names["thigh_r"]])
    write_clip_set(out_path, [build_clip(retargeter, spec) for spec in specs])
