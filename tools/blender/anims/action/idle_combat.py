"""Fighting stance, weapon drawn: deep bladed stance, quick bounce on bent knees, free hand up in front.

Two bounces per loop, the second one rocks onto the back foot, so the rhythm does not read as a metronome.
Run: python -I tools/blender/anims/action/idle_combat.py
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from mm_keyrig import Track, arm, bake, export, foot, head, pelvis, torso

SECONDS = 1.4

TRACKS = {
    "pelvis": Track([
        (0.00, pelvis(0.016, -0.180, 0.030, 0.10, -0.34, 0.020)),
        (0.22, pelvis(0.006, -0.145, 0.016, 0.08, -0.31, 0.005)),
        (0.50, pelvis(-0.018, -0.185, -0.026, 0.10, -0.38, -0.020)),
        (0.74, pelvis(-0.004, -0.150, -0.004, 0.08, -0.34, -0.005)),
    ]),
    "torso": Track([
        (0.06, torso(0.17, 0.17, -0.24, -0.020, -0.01)),
        (0.29, torso(0.13, 0.11, -0.20, 0.000, 0.04)),
        (0.56, torso(0.15, 0.16, -0.32, 0.020, -0.01)),
        (0.80, torso(0.13, 0.11, -0.27, 0.000, 0.04)),
    ]),
    "head": Track([
        (0.08, head(0.05, 0.00, 0.010)), (0.31, head(0.02, 0.01)),
        (0.58, head(0.05, -0.02, -0.010)), (0.82, head(0.02, 0.00)),
    ]),
    "arm_l": Track([
        (0.10, arm(0.92, 0.10, 1.35, 0.20, 0.15)), (0.34, arm(0.80, 0.16, 1.22, 0.20, 0.10)),
        (0.60, arm(0.98, 0.08, 1.45, 0.20, 0.15)), (0.85, arm(0.84, 0.16, 1.26, 0.20, 0.10)),
    ]),
    "arm_r": Track([
        (0.10, arm(0.30, 0.34, 1.10, 0.20, 0.10)), (0.34, arm(0.22, 0.40, 1.00, 0.20, 0.05)),
        (0.60, arm(0.32, 0.33, 1.16, 0.20, 0.10)), (0.85, arm(0.24, 0.40, 1.02, 0.20, 0.05)),
    ]),
    "foot_l": Track([(0.0, foot(0.195, 0.255))]),
    "foot_r": Track([(0.0, foot(0.215, -0.255, 0.0, 0.32)), (0.5, foot(0.215, -0.255, 0.0, 0.18))]),
}

if __name__ == "__main__":
    export(bake("action_idle_combat", SECONDS, TRACKS))
