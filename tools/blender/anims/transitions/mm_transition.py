"""Helpers for hand-authored transition clips: fixed key poses on the engine humanoid rig, keyed in Blender.

Key poses are taken from frames of committed clip sets (assets/anims/*.mmc) and shaped with authored deltas
(lean, anticipation, overshoot). Blender's Bezier F-curves on one quaternion per bone interpolate between the keys,
and the sampled result is written through mm_retarget.write_clip_set.
"""
import math
import os
import struct
import sys

import bpy
import mathutils

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))

import mm_retarget
from mm_retarget import ENGINE_BONES, SAMPLE_FPS, Clip

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "..", "..")
ANIM_DIR = os.path.join(ROOT, "assets", "anims")
UPPER_BODY = ("spine", "chest", "neck", "head", "shoulder_l", "upperarm_l", "forearm_l", "hand_l",
              "shoulder_r", "upperarm_r", "forearm_r", "hand_r")


class Pose:
    def __init__(self, offset, rotations):
        self.offset = mathutils.Vector(offset)
        self.rotations = {name: mathutils.Quaternion((q[3], q[0], q[1], q[2])) if not isinstance(q, mathutils.Quaternion) else q.copy()
                          for name, q in rotations.items()}

    def copy(self):
        return Pose(self.offset, self.rotations)

    def pitched(self, bone, radians):
        out = self.copy()
        out.rotations[bone] = out.rotations[bone] @ mathutils.Quaternion((1, 0, 0), radians)
        return out

    def yawed(self, bone, radians):
        out = self.copy()
        out.rotations[bone] = out.rotations[bone] @ mathutils.Quaternion((0, 1, 0), radians)
        return out

    def towards(self, other, amount):
        rotations = {name: self.rotations[name].slerp(other.rotations[name], amount) for name in ENGINE_BONES}
        return Pose(self.offset.lerp(other.offset, amount), rotations)

    def upper_body_towards(self, other, amount):
        out = self.copy()
        for name in UPPER_BODY:
            out.rotations[name] = self.rotations[name].slerp(other.rotations[name], amount)
        return out


def read_clip_set(path):
    data = open(path, "rb").read()
    offset = 8
    bone_count = struct.unpack_from("<I", data, offset)[0]
    offset += 4
    bones = []
    for _ in range(bone_count):
        length = data[offset]
        bones.append(data[offset + 1:offset + 1 + length].decode())
        offset += 1 + length
    clip_count = struct.unpack_from("<I", data, offset)[0]
    offset += 4
    clips = {}
    for _ in range(clip_count):
        length = data[offset]
        name = data[offset + 1:offset + 1 + length].decode()
        offset += 1 + length
        _, _, frame_count = struct.unpack_from("<fBI", data, offset)
        offset += 9
        event_count = struct.unpack_from("<I", data, offset)[0]
        offset += 4
        for _ in range(event_count):
            offset += 1 + data[offset] + 4
        frames = []
        for _ in range(frame_count):
            root = struct.unpack_from("<3f", data, offset)
            offset += 12
            rotations = {}
            for bone in bones:
                rotations[bone] = struct.unpack_from("<4f", data, offset)
                offset += 16
            frames.append(Pose(root, rotations))
        clips[name] = frames
    return clips


def clip_frames(file_name, clip_name):
    return read_clip_set(os.path.join(ANIM_DIR, file_name))[clip_name]


def cycle_mean(frames):
    total = frames[0].copy()
    for count, pose in enumerate(frames[1:], start=2):
        total = total.towards(pose, 1.0 / count)
    return total


def bake(name, keys):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.render.fps = int(SAMPLE_FPS)
    scene.render.fps_base = 1.0
    bone_objects = {bone: bpy.data.objects.new(bone, None) for bone in ENGINE_BONES}
    root_object = bpy.data.objects.new("root", None)
    for obj in [*bone_objects.values(), root_object]:
        scene.collection.objects.link(obj)
        obj.rotation_mode = "QUATERNION"
    previous = {}
    for seconds, pose in keys:
        frame = round(seconds * SAMPLE_FPS)
        root_object.location = pose.offset
        root_object.keyframe_insert("location", frame=frame)
        for bone in ENGINE_BONES:
            q = pose.rotations[bone].normalized()
            if bone in previous and previous[bone].dot(q) < 0:
                q.negate()
            previous[bone] = q
            bone_objects[bone].rotation_quaternion = q
            bone_objects[bone].keyframe_insert("rotation_quaternion", frame=frame)
    last = round(keys[-1][0] * SAMPLE_FPS)
    frames = []
    for frame in range(last + 1):
        scene.frame_set(frame)
        rotations = [bone_objects[bone].rotation_quaternion.normalized() for bone in ENGINE_BONES]
        frames.append((root_object.location.copy(), rotations))
    return Clip(name, frames, False)


def export(path, clip):
    mm_retarget.write_clip_set(path, [clip])
