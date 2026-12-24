"""Idle to run: a two-frame coil, then the upper body throws itself forward ahead of the legs and settles.

The clip is played additively over the locomotion blend (first frame = reference), so it only carries the authored
motion; the arm swing and the legs come from the run cycle. Run: python -I tools/blender/anims/transitions/start_run.py
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import mm_transition as mt

ROCK_BACK_SPINE = -0.03
ROCK_BACK_CHEST = -0.02
ROCK_BACK_ELBOW = -0.12
LEAN_SPINE = 0.20
LEAN_CHEST = 0.11
LEAN_HEAD = -0.16
SETTLE_SPINE = 0.03

KEY_ROCK = 0.03
KEY_LEAN = 0.17
KEY_SETTLE = 0.43


def author():
    base = mt.clip_frames("quaternius_ual1.mmc", "idle")[0]
    rock = (base.pitched("spine", ROCK_BACK_SPINE).pitched("chest", ROCK_BACK_CHEST)
            .pitched("forearm_l", ROCK_BACK_ELBOW).pitched("forearm_r", ROCK_BACK_ELBOW))
    lean = base.pitched("spine", LEAN_SPINE).pitched("chest", LEAN_CHEST).pitched("head", LEAN_HEAD)
    settle = base.pitched("spine", SETTLE_SPINE)
    return mt.bake("start_run", [(0.0, base), (KEY_ROCK, rock), (KEY_LEAN, lean), (KEY_SETTLE, settle)])


if __name__ == "__main__":
    mt.export(os.path.join(mt.ANIM_DIR, "transition_start_run.mmc"), author())
