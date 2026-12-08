import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from mm_retarget import export_clip_set

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "..")
OUT = os.path.join(ROOT, "assets", "anims", "quaternius_ual2.mmc")

NAMES = {
    "hips": "pelvis", "spine1": "spine_01", "spine2": "spine_02", "spine3": "spine_03", "neck": "neck_01", "head": "Head",
    **{f"{part}_{side}": f"{bone}_{side}"
       for side in ("l", "r")
       for part, bone in (("clavicle", "clavicle"), ("upperarm", "upperarm"), ("forearm", "lowerarm"), ("hand", "hand"),
                          ("finger", "middle_01"), ("thigh", "thigh"), ("shin", "calf"), ("foot", "foot"),
                          ("toe", "ball"))},
}

CLIPS = [
    {"name": "attack_a", "feet_anchored": True, "actions": ["Sword_Regular_A", "Sword_Regular_A_Rec"], "strike": True},
    {"name": "attack_b", "feet_anchored": True, "actions": ["Sword_Regular_B", "Sword_Regular_B_Rec"], "strike": True},
    {"name": "attack_c", "feet_anchored": True, "actions": ["Sword_Regular_C"], "strike": True, "strike_after": 0.4},
    {"name": "block", "actions": ["Sword_Block"]},
    {"name": "hit_back", "actions": ["Hit_Knockback"]},
    {"name": "shield_bash", "feet_anchored": True, "actions": ["Shield_OneShot"], "strike": True, "hand": "l"},
    {"name": "idle_shield", "actions": ["Idle_Shield_Loop"], "loop": True},
    {"name": "throw", "feet_anchored": True, "actions": ["OverhandThrow"], "strike": True},
]

if __name__ == "__main__":
    export_clip_set(sys.argv[-1], OUT, NAMES, CLIPS)
