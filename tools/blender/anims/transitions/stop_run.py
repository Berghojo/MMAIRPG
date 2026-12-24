"""Run to idle: the upper body brakes back with the arms thrown forward, rebounds past upright and settles.

The clip is played additively over the locomotion blend (first frame = reference), so it only carries the authored
motion. Run: python -I tools/blender/anims/transitions/stop_run.py
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import mm_transition as mt

BRAKE_SPINE = -0.06
BRAKE_CHEST = -0.03
BRAKE_ARM = -0.24
REBOUND_SPINE = 0.09
REBOUND_CHEST = 0.04

KEY_BRAKE = 0.10
KEY_REBOUND = 0.25
KEY_SETTLE = 0.47


def author():
    base = mt.clip_frames("quaternius_ual1.mmc", "idle")[0]
    brake = (base.pitched("spine", BRAKE_SPINE).pitched("chest", BRAKE_CHEST)
             .pitched("upperarm_l", BRAKE_ARM).pitched("upperarm_r", BRAKE_ARM))
    rebound = base.pitched("spine", REBOUND_SPINE).pitched("chest", REBOUND_CHEST)
    return mt.bake("stop_run", [(0.0, base), (KEY_BRAKE, brake), (KEY_REBOUND, rebound), (KEY_SETTLE, base)])


if __name__ == "__main__":
    mt.export(os.path.join(mt.ANIM_DIR, "transition_stop_run.mmc"), author())
