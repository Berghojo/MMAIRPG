"""Lions, bulls and skulls cast in metal, on shoulder caps, breastplates and belts."""
import math
import os
import sys

sys.path.append(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))

import bpy
import mathutils
import numpy as np
from mm_castings import casting
from set_kit import FRONT, OUT, UP, Mesh, unit

"""Share of its height by which a casting sinks into the plate."""
SUNK = -0.05
SHOULDER, TORSO = ("shoulder", "upperarm"), ("chest", "spine")


def cap_height(origin, direction, fallback):
    """How far the modelled shoulder cap reaches from the joint in this direction."""
    reach = []
    for mesh in bpy.data.meshes:
        if mesh.name.split("@")[0] not in ("lames", "inlay") or not mesh.name.endswith("@0"):
            continue
        mesh.calc_loop_triangles()
        for t in mesh.loop_triangles:
            hit = mathutils.geometry.intersect_ray_tri(*(mesh.vertices[k].co for k in t.vertices), mathutils.Vector(direction), mathutils.Vector(origin), True)
            if hit is not None and np.dot(np.array(hit) - origin, direction) > 0:
                reach.append(np.linalg.norm(np.array(hit) - origin))
    return max(reach, default=fallback)


def shoulder_place(g, fit, up=0.60, lift=0.0, forward=0.0):
    """A place on the modelled shoulder cap, `lift` above it; `up` is the angle from the outside to the top."""
    ball = g.ref.joint("upperarm_l")
    normal = unit(OUT * math.cos(up) + UP * math.sin(up) + FRONT * forward)
    across = unit(np.cross(UP, normal))
    return ball + normal * (cap_height(ball, normal, 0.130 * fit.pauldron) + lift), (across, unit(np.cross(normal, across)), normal)


def on_shoulders(g, lod, fit, name, size=0.180, up=0.50, forward=0.35, slot="TRIM"):
    place = shoulder_place(g, fit, up, SUNK * size * fit.pauldron, forward)
    g.rigid(lod, "cast_shoulder", slot, Mesh(*casting(name, place, size * fit.pauldron, depth=0.85)), "upperarm", SHOULDER)


def on_chest(g, lod, chest, name, y=1.32, ease=0.052, size=0.105, slot="TRIM"):
    g.rigid(lod, "cast_chest", slot, Mesh(*casting(name, chest.frame(y, 0.0, ease), size, depth=0.75)), "chest", TORSO, mirrored=False)


def on_belt(g, lod, fit, hips, name, size=0.090, ease=0.036, slot="TRIM"):
    g.rigid(lod, "cast_belt", slot, Mesh(*casting(name, hips.frame(fit.waist, 0.0, ease), size, depth=0.75)), "pelvis", ("pelvis", "spine"), mirrored=False)


def with_badge(make, name, size, up, forward):
    """The pauldrons of `make` with a casting on each cap."""
    def badged(g, fit):
        make(g, fit)
        for lod in range(3):
            on_shoulders(g, lod, fit, name, size, up, forward)
    return badged
