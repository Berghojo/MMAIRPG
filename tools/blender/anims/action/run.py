"""Combat run (about 6.6 m/s): compact forward lean, folded recovery leg, driving knees, short sharp arm pump.

Run: python -I tools/blender/anims/action/run.py
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from mm_keyrig import arm, bake, export, foot, gait, head, pelvis, torso

NOMINAL_SECONDS = 32 / 30
TOE_OFF = 0.22

PELVIS = [
    (0.00, pelvis(0.010, -0.085, 0.0, 0.10, -0.15, 0.00)),
    (0.10, pelvis(0.020, -0.125, 0.0, 0.13, -0.05, 0.06)),
    (0.22, pelvis(0.012, -0.065, 0.0, 0.10, 0.10, 0.03)),
    (0.36, pelvis(0.000, -0.025, 0.0, 0.08, 0.16, 0.00)),
]
TORSO = [
    (0.00, torso(0.11, 0.12, 0.24, 0.00)),
    (0.10, torso(0.14, 0.15, 0.12, -0.04)),
    (0.22, torso(0.11, 0.12, -0.10, -0.02)),
    (0.36, torso(0.09, 0.11, -0.24, 0.00)),
]
HEAD = [(0.00, head(0.04, 0.03)), (0.10, head(0.08, 0.02)), (0.25, head(0.03, -0.02))]
LEFT_ARM = [
    (0.02, arm(-0.62, 0.24, 1.35)),
    (0.26, arm(0.20, 0.16, 1.55, 0.10)),
    (0.52, arm(1.05, 0.02, 1.85, 0.25)),
    (0.76, arm(0.24, 0.18, 1.50, 0.10)),
]
LEFT_FOOT = [
    (0.00, foot(0.085, 0.345, 0.010, -0.10)),
    (0.08, foot(0.080, 0.045, 0.000, 0.02)),
    (0.15, foot(0.080, -0.215, 0.000, 0.30)),
    (TOE_OFF, foot(0.080, -0.480, 0.010, 0.95)),
    (0.33, foot(0.085, -0.600, 0.200, 1.35)),
    (0.46, foot(0.090, -0.390, 0.330, 1.35)),
    (0.58, foot(0.090, 0.010, 0.330, 0.80)),
    (0.72, foot(0.090, 0.360, 0.320, 0.30)),
    (0.87, foot(0.088, 0.445, 0.145, -0.12)),
]

if __name__ == "__main__":
    export(bake("action_run", NOMINAL_SECONDS, gait(PELVIS, TORSO, HEAD, LEFT_ARM, LEFT_FOOT, (0.0, TOE_OFF))))
