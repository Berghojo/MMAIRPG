"""Fighting stance, weapon drawn: deep bladed stance, quick bounce on bent knees, free hand up in front.

Two bounces per loop, the second one rocks onto the back foot, so the rhythm does not read as a metronome.
Run: python -I tools/blender/anims/action/idle_combat.py
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from mm_keyrig import Track, arm, bake, export, foot, head, pelvis, torso

SECONDS = 1.4

MAN = {
    "pelvis": Track([
        (0.00, pelvis(0.016, -0.059, 0.030, 0.00, -0.34, 0.020)),
        (0.22, pelvis(0.006, -0.049, 0.016, -0.02, -0.31, 0.005)),
        (0.50, pelvis(-0.018, -0.060, -0.026, 0.00, -0.38, -0.020)),
        (0.74, pelvis(-0.004, -0.050, -0.004, -0.02, -0.34, -0.005)),
    ]),
    "torso": Track([
        (0.06, torso(0.245, 0.07, -0.24, -0.020, -0.01)),
        (0.29, torso(0.205, 0.01, -0.20, 0.000, 0.04)),
        (0.56, torso(0.225, 0.06, -0.32, 0.020, -0.01)),
        (0.80, torso(0.205, 0.01, -0.27, 0.000, 0.04)),
    ]),
    "head": Track([
        (0.08, head(0.05, 0.00, 0.010)), (0.31, head(0.02, 0.01)),
        (0.58, head(0.05, -0.02, -0.010)), (0.82, head(0.02, 0.00)),
    ]),
    "arm_l": Track([
        (0.10, arm(0.92, 0.17, 1.35, 0.20, 0.15)), (0.34, arm(0.80, 0.23, 1.22, 0.20, 0.10)),
        (0.60, arm(0.98, 0.15, 1.45, 0.20, 0.15)), (0.85, arm(0.84, 0.23, 1.26, 0.20, 0.10)),
    ]),
    "arm_r": Track([
        (0.10, arm(0.30, 0.41, 1.10, 0.20, 0.10)), (0.34, arm(0.22, 0.47, 1.00, 0.20, 0.05)),
        (0.60, arm(0.32, 0.40, 1.16, 0.20, 0.10)), (0.85, arm(0.24, 0.47, 1.02, 0.20, 0.05)),
    ]),
    "foot_l": Track([(0.0, foot(0.215, 0.199))]),
    "foot_r": Track([(0.0, foot(0.235, -0.199, 0.0, 0.32)), (0.5, foot(0.235, -0.199, 0.0, 0.18))]),
}

"""Lighter and springier than the man's: narrower stance, more turned in, weight over the back leg, hips leading."""
WOMAN_SECONDS = 1.6
WOMAN = {
    "pelvis": Track([
        (0.00, pelvis(-0.020, -0.043, 0.010, -0.02, -0.48, -0.050)),
        (0.22, pelvis(-0.026, -0.033, 0.002, -0.04, -0.44, -0.070)),
        (0.50, pelvis(0.012, -0.045, 0.052, -0.02, -0.52, 0.010)),
        (0.74, pelvis(-0.006, -0.034, 0.030, -0.04, -0.48, -0.030)),
    ]),
    "torso": Track([
        (0.06, torso(0.195, 0.05, -0.34, 0.035, -0.01)),
        (0.29, torso(0.155, -0.02, -0.29, 0.045, 0.04)),
        (0.56, torso(0.185, 0.04, -0.42, 0.000, -0.01)),
        (0.80, torso(0.155, -0.02, -0.36, 0.025, 0.04)),
    ]),
    "head": Track([(0.08, head(0.04, 0.02, -0.02)), (0.31, head(0.00, 0.03, -0.03)), (0.58, head(0.04, -0.02, 0.00)), (0.82, head(0.00, 0.00, -0.02))]),
    "arm_l": Track([(0.10, arm(0.86, 0.14, 1.48, 0.20, 0.15)), (0.34, arm(0.74, 0.20, 1.34, 0.20, 0.08)), (0.60, arm(0.92, 0.13, 1.56, 0.20, 0.15)), (0.85, arm(0.78, 0.20, 1.38, 0.20, 0.08))]),
    "arm_r": Track([(0.10, arm(0.20, 0.36, 1.24, 0.20, 0.10)), (0.34, arm(0.12, 0.42, 1.10, 0.20, 0.04)), (0.60, arm(0.24, 0.35, 1.30, 0.20, 0.10)), (0.85, arm(0.14, 0.42, 1.14, 0.20, 0.04))]),
    "foot_l": Track([(0.0, foot(0.125, 0.207))]),
    "foot_r": Track([(0.0, foot(0.165, -0.176, 0.0, 0.34)), (0.5, foot(0.165, -0.176, 0.0, 0.16))]),
}

if __name__ == "__main__":
    export(bake("action_idle_combat", SECONDS, MAN))
    export(bake("action_idle_combat_w", WOMAN_SECONDS, WOMAN))
