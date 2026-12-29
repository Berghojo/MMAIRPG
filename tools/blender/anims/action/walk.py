"""Purposeful walk (about 1.5 m/s): soft knees, chest over the leading leg, arms carried slightly bent.

Run: python -I tools/blender/anims/action/walk.py
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from mm_keyrig import arm, bake, export, foot, gait, head, pelvis, torso, tracked

NOMINAL_SECONDS = 32 / 30
TOE_OFF = 0.58

MAN_PELVIS = [
    (0.00, pelvis(0.0, -0.085, 0.0, 0.03, -0.13, 0.0)),
    (0.12, pelvis(0.026, -0.08, 0.0, 0.04, -0.08, 0.055)),
    (0.30, pelvis(0.034, -0.038, 0.0, 0.03, 0.04, 0.03)),
]
MAN_TORSO = [
    (0.00, torso(0.03, 0.01, 0.18, 0.0)),
    (0.12, torso(0.04, 0.03, 0.13, -0.055)),
    (0.30, torso(0.03, 0.01, -0.07, -0.02)),
]
MAN_LEFT_ARM = [
    (0.02, arm(-0.36, 0.3, 0.42)),
    (0.27, arm(0.06, 0.33, 0.46)),
    (0.52, arm(0.48, 0.24, 0.68, 0.12)),
    (0.77, arm(0.08, 0.32, 0.52)),
]
WOMAN_PELVIS = [
    (0.00, pelvis(0.004, -0.07, 0.0, 0.05, -0.2, 0.01)),
    (0.12, pelvis(0.034, -0.066, 0.0, 0.06, -0.13, 0.12)),
    (0.30, pelvis(0.042, -0.03, 0.0, 0.05, 0.05, 0.075)),
]
WOMAN_TORSO = [
    (0.00, torso(0.02, 0.02, 0.1, 0.0)),
    (0.12, torso(0.03, 0.03, 0.07, -0.07)),
    (0.30, torso(0.02, 0.02, -0.03, -0.045)),
]
WOMAN_LEFT_ARM = [
    (0.02, arm(-0.42, 0.22, 0.2)),
    (0.27, arm(0.02, 0.29, 0.26)),
    (0.52, arm(0.38, 0.2, 0.44, 0.1)),
    (0.77, arm(0.02, 0.29, 0.3)),
]
HEAD = [(0.00, head(0.02)), (0.12, head(0.04)), (0.30, head(0.01))]
LEFT_FOOT = [
    (0.00, foot(0.095, 0.380, 0.000, -0.32)),
    (0.10, foot(0.095, 0.247, 0.000, 0.00)),
    (0.38, foot(0.095, -0.126, 0.000, 0.08)),
    (0.48, foot(0.095, -0.259, 0.000, 0.38)),
    (TOE_OFF, foot(0.095, -0.390, 0.000, 0.85)),
    (0.70, foot(0.100, -0.190, 0.080, 0.75)),
    (0.82, foot(0.100, 0.170, 0.075, 0.10)),
    (0.94, foot(0.097, 0.400, 0.040, -0.30)),
]

if __name__ == "__main__":
    export(bake("action_walk", NOMINAL_SECONDS, gait(MAN_PELVIS, MAN_TORSO, HEAD, MAN_LEFT_ARM, tracked(LEFT_FOOT, 0.115), (0.0, TOE_OFF))))
    export(bake("action_walk_w", NOMINAL_SECONDS, gait(WOMAN_PELVIS, WOMAN_TORSO, HEAD, WOMAN_LEFT_ARM, tracked(LEFT_FOOT, 0.058), (0.0, TOE_OFF))))
