import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from mm_retarget import export_clip_set

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "..")
OUT = os.path.join(ROOT, "assets", "anims", "quaternius_ual1.mmc")

NAMES = {
    "hips": "DEF-hips", "spine1": "DEF-spine.001", "spine2": "DEF-spine.002", "spine3": "DEF-spine.003",
    "neck": "DEF-neck", "head": "DEF-head",
    **{f"{part}_{side}": f"DEF-{bone}.{side.upper()}"
       for side in ("l", "r")
       for part, bone in (("clavicle", "shoulder"), ("upperarm", "upper_arm"), ("forearm", "forearm"),
                          ("hand", "hand"), ("finger", "f_middle.01"), ("thigh", "thigh"), ("shin", "shin"),
                          ("foot", "foot"), ("toe", "toe"))},
}

CLIPS = [
    {"name": "idle", "actions": ["Idle_Loop"], "loop": True},
    {"name": "walk", "actions": ["Walk_Loop"], "loop": True},
    {"name": "run", "actions": ["Jog_Fwd_Loop"], "loop": True},
    {"name": "sprint", "actions": ["Sprint_Loop"], "loop": True},
    {"name": "idle_sword", "actions": ["Sword_Idle"], "loop": True},
    {"name": "jump_start", "actions": ["Jump_Start"]},
    {"name": "jump_air", "actions": ["Jump_Loop"], "loop": True},
    {"name": "jump_land", "actions": ["Jump_Land"]},
    {"name": "roll", "actions": ["Roll"], "in_place": True},
    {"name": "hit_front", "actions": ["Hit_Chest"]},
    {"name": "hit_head", "actions": ["Hit_Head"]},
    {"name": "death", "actions": ["Death01"]},
    {"name": "attack_heavy", "feet_anchored": True, "actions": ["Sword_Attack"], "strike": True},
    {"name": "punch_jab", "feet_anchored": True, "actions": ["Punch_Jab"], "strike": True},
    {"name": "punch_cross", "feet_anchored": True, "actions": ["Punch_Cross"], "strike": True},
    {"name": "cast", "actions": ["Spell_Simple_Shoot"]},
]

if __name__ == "__main__":
    export_clip_set(sys.argv[-1], OUT, NAMES, CLIPS)
