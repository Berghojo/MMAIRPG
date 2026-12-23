"""Full sprint (about 10 m/s): body thrown forward, high knees, heels to the seat, arms sawing from hip to chin.

Run: python -I tools/blender/anims/action/sprint.py
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from mm_keyrig import arm, bake, export, foot, gait, head, pelvis, torso

NOMINAL_SECONDS = 32 / 30
TOE_OFF = 0.20

PELVIS = [
    (0.00, pelvis(0.008, -0.095, 0.0, 0.20, -0.18, 0.00)),
    (0.09, pelvis(0.015, -0.120, 0.0, 0.23, -0.06, 0.05)),
    (0.20, pelvis(0.010, -0.080, 0.0, 0.20, 0.12, 0.03)),
    (0.35, pelvis(0.000, -0.045, 0.0, 0.18, 0.19, 0.00)),
]
TORSO = [
    (0.00, torso(0.17, 0.17, 0.28, 0.00)),
    (0.09, torso(0.20, 0.20, 0.14, -0.04)),
    (0.20, torso(0.17, 0.17, -0.12, -0.02)),
    (0.35, torso(0.15, 0.16, -0.28, 0.00)),
]
HEAD = [(0.00, head(0.06, 0.03)), (0.10, head(0.10, 0.02)), (0.25, head(0.05, -0.02))]
LEFT_ARM = [
    (0.02, arm(-0.62, 0.28, 1.15)),
    (0.26, arm(0.35, 0.16, 1.45, 0.10)),
    (0.52, arm(1.38, 0.02, 1.80, 0.25)),
    (0.76, arm(0.40, 0.18, 1.40, 0.10)),
]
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
    export(bake("action_sprint", NOMINAL_SECONDS, gait(PELVIS, TORSO, HEAD, LEFT_ARM, LEFT_FOOT, (0.0, TOE_OFF))))
