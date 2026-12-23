"""Purposeful walk (about 1.5 m/s): soft knees, chest over the leading leg, arms carried slightly bent.

Run: python -I tools/blender/anims/action/walk.py
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from mm_keyrig import arm, bake, export, foot, gait, head, pelvis, torso

NOMINAL_SECONDS = 32 / 30
TOE_OFF = 0.58

PELVIS = [
    (0.00, pelvis(0.000, -0.075, 0.0, 0.04, -0.12, 0.00)),
    (0.12, pelvis(0.018, -0.070, 0.0, 0.05, -0.08, 0.05)),
    (0.30, pelvis(0.024, -0.035, 0.0, 0.04, 0.03, 0.03)),
]
TORSO = [
    (0.00, torso(0.05, 0.05, 0.12, 0.00)),
    (0.12, torso(0.06, 0.06, 0.09, -0.03)),
    (0.30, torso(0.05, 0.05, -0.04, -0.01)),
]
HEAD = [(0.00, head(0.02)), (0.12, head(0.04)), (0.30, head(0.01))]
LEFT_ARM = [
    (0.02, arm(-0.34, 0.16, 0.40)),
    (0.52, arm(0.50, 0.10, 0.75, 0.10)),
]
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
    export(bake("action_walk", NOMINAL_SECONDS, gait(PELVIS, TORSO, HEAD, LEFT_ARM, LEFT_FOOT, (0.0, TOE_OFF))))
