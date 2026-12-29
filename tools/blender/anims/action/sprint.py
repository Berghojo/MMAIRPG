"""Full sprint (about 10 m/s): body thrown forward, high knees, heels to the seat, arms sawing from hip to chin.

Run: python -I tools/blender/anims/action/sprint.py
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from mm_keyrig import arm, bake, export, foot, gait, head, pelvis, torso, tracked

NOMINAL_SECONDS = 32 / 30
TOE_OFF = 0.20

MAN_PELVIS = [
    (0.00, pelvis(0.01, -0.105, 0.0, 0.2, -0.19, 0.0)),
    (0.09, pelvis(0.02, -0.135, 0.0, 0.23, -0.06, 0.06)),
    (0.20, pelvis(0.012, -0.085, 0.0, 0.2, 0.13, 0.03)),
    (0.35, pelvis(0.0, -0.042, 0.0, 0.18, 0.2, 0.0)),
]
MAN_TORSO = [
    (0.00, torso(0.17, 0.16, 0.34, 0.0)),
    (0.09, torso(0.2, 0.2, 0.17, -0.05)),
    (0.20, torso(0.17, 0.16, -0.15, -0.02)),
    (0.35, torso(0.15, 0.15, -0.34, 0.0)),
]
MAN_LEFT_ARM = [
    (0.02, arm(-0.64, 0.4, 1.12)),
    (0.26, arm(0.35, 0.29, 1.4, 0.1)),
    (0.52, arm(1.36, 0.11, 1.75, 0.25)),
    (0.76, arm(0.4, 0.3, 1.36, 0.1)),
]
WOMAN_PELVIS = [
    (0.00, pelvis(0.01, -0.09, 0.0, 0.21, -0.25, 0.01)),
    (0.09, pelvis(0.024, -0.115, 0.0, 0.24, -0.09, 0.09)),
    (0.20, pelvis(0.015, -0.076, 0.0, 0.21, 0.16, 0.05)),
    (0.35, pelvis(0.0, -0.045, 0.0, 0.19, 0.25, 0.0)),
]
WOMAN_TORSO = [
    (0.00, torso(0.15, 0.15, 0.23, 0.0)),
    (0.09, torso(0.18, 0.18, 0.12, -0.05)),
    (0.20, torso(0.15, 0.15, -0.1, -0.03)),
    (0.35, torso(0.13, 0.14, -0.23, 0.0)),
]
WOMAN_LEFT_ARM = [
    (0.02, arm(-0.72, 0.31, 1.4)),
    (0.26, arm(0.3, 0.26, 1.65, 0.1)),
    (0.52, arm(1.3, 0.09, 1.9, 0.28)),
    (0.76, arm(0.36, 0.27, 1.6, 0.1)),
]
HEAD = [(0.00, head(0.06, 0.03)), (0.10, head(0.10, 0.02)), (0.25, head(0.05, -0.02))]
LEFT_FOOT = [
    (0.00, foot(0.080, 0.360, 0.010, 0.02)),
    (0.07, foot(0.075, 0.059, 0.000, 0.10)),
    (0.14, foot(0.075, -0.242, 0.000, 0.42)),
    (TOE_OFF, foot(0.075, -0.500, 0.010, 1.05)),
    (0.31, foot(0.080, -0.620, 0.250, 1.50)),
    (0.43, foot(0.085, -0.400, 0.400, 1.50)),
    (0.55, foot(0.090, 0.030, 0.440, 0.95)),
    (0.70, foot(0.090, 0.400, 0.430, 0.40)),
    (0.86, foot(0.085, 0.480, 0.190, -0.05)),
]

if __name__ == "__main__":
    export(bake("action_sprint", NOMINAL_SECONDS, gait(MAN_PELVIS, MAN_TORSO, HEAD, MAN_LEFT_ARM, tracked(LEFT_FOOT, 0.092), (0.0, TOE_OFF))))
    export(bake("action_sprint_w", NOMINAL_SECONDS, gait(WOMAN_PELVIS, WOMAN_TORSO, HEAD, WOMAN_LEFT_ARM, tracked(LEFT_FOOT, 0.058), (0.0, TOE_OFF))))
