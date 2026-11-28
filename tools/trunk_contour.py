"""Front and rear contour of the trunk mesh in a side pose, in percent of stature from the thigh axis.

Cuts only head, torso and leg triangles, so a hanging arm or hand in front of the hip cannot pass for body volume.
"""
import numpy as np

from muscle_anatomy import HEAD, LEG_L, LEG_R, TORSO

TRUNK_SHARE = 0.5
THIGH_AXIS_PERCENT = 72.0


def trunk_faces(faces, parts):
    trunk = parts[:, [TORSO, HEAD, LEG_L, LEG_R]].sum(1) > TRUNK_SHARE
    return faces[trunk[faces].all(1)]


def section_depth(points, faces, height):
    corners = points[faces]
    above = corners[:, :, 1] - height
    starts, ends = above, np.roll(above, -1, axis=1)
    crossing = starts * ends < 0
    fraction = np.divide(starts, starts - ends, out=np.zeros_like(starts), where=crossing)
    depth = corners[:, :, 2] + fraction * (np.roll(corners[:, :, 2], -1, axis=1) - corners[:, :, 2])
    hits = depth[crossing]
    return hits.min(), hits.max()


def contours(points, faces, parts, crown, stature, levels):
    body = trunk_faces(faces, parts)
    back, front = section_depth(points, body, crown - THIGH_AXIS_PERCENT / 100 * stature)
    axis = 0.5 * (back + front)
    depths = np.array([section_depth(points, body, crown - level / 100 * stature) for level in levels])
    return 100 * (depths[:, 1] - axis) / stature, 100 * (axis - depths[:, 0]) / stature
