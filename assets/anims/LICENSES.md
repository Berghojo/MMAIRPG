# Animation clips

Engine clip sets (`.mmc`, written by `tools/blender/anims/*.py`) retargeted onto the humanoid rig. Every source is
CC0 1.0 Universal (public domain dedication, https://creativecommons.org/publicdomain/zero/1.0/); the licence text
ships in each download as `License.txt`. Attribution is not required; it is given anyway.

| Engine file | Source | Author | Download | Licence |
| --- | --- | --- | --- | --- |
| `quaternius_ual1.mmc` | Universal Animation Library [Standard], `Godot/AnimationLibrary_Godot_Standard.glb` | Quaternius | https://opengameart.org/content/universal-animation-library (also https://quaternius.itch.io/universal-animation-library) | CC0 1.0 |
| `quaternius_ual2.mmc` | Universal Animation Library 2 [Standard], `Unreal-Godot/UAL2_Standard.glb` | Quaternius | https://opengameart.org/content/universal-animation-library-2 (also https://quaternius.itch.io/universal-animation-library-2) | CC0 1.0 |

## Hand-authored transition clips

Neither Universal Animation Library set contains start, stop, turn-in-place or run-attack link clips, so these are
keyed by hand on the humanoid rig (fixed key poses from the frames of the clips they bridge plus authored
anticipation, overshoot and settle; no seeds, no randomness). They are played additively over the locomotion blend
(`game/sim/character.cpp`, `layerTransition`). Licence: hand-authored, this project.

| Engine file | Clip | Source | Script |
| --- | --- | --- | --- |
| `transition_start_run.mmc` | `start_run` | hand-authored, this project (base pose: `idle` frame 0) | `tools/blender/anims/transitions/start_run.py` |
| `transition_stop_run.mmc` | `stop_run` | hand-authored, this project (base pose: `idle` frame 0) | `tools/blender/anims/transitions/stop_run.py` |

Rebuild: `python -I tools/blender/anims/transitions/start_run.py` (and `stop_run.py`); they read the committed
`quaternius_ual1.mmc`.

## Hand-keyed action clips

The fighters' locomotion and idles are keyed by hand on a small control rig (`tools/blender/anims/action/mm_keyrig.py`:
pelvis, torso, head, arms, feet; legs solved from the feet). Licence: hand-authored, this project. The Quaternius clip
in the last column is only used when the action clip is missing.

| Engine file | Script (`tools/blender/anims/action/`) | Fallback clip |
| --- | --- | --- |
| `action_walk.mmc` | `walk.py` | `walk` |
| `action_run.mmc` | `run.py` | `run` |
| `action_sprint.mmc` | `sprint.py` | `sprint` |
| `action_idle.mmc` | `idle_ready.py` | `idle` |
| `action_idle_combat.mmc` | `idle_combat.py` | `idle_sword` |
| `action_idle_guard.mmc` | `idle_guard.py` | `idle_shield` |

## Clips
| Clip | Source animation | File |
| --- | --- | --- |
| `idle` | `Idle_Loop` | ual1 |
| `walk` | `Walk_Loop` | ual1 |
| `run` | `Jog_Fwd_Loop` | ual1 |
| `sprint` | `Sprint_Loop` | ual1 |
| `idle_sword` | `Sword_Idle` | ual1 |
| `jump_start` | `Jump_Start` | ual1 |
| `jump_air` | `Jump_Loop` | ual1 |
| `jump_land` | `Jump_Land` | ual1 |
| `roll` | `Roll` | ual1 |
| `hit_front` | `Hit_Chest` | ual1 |
| `hit_head` | `Hit_Head` | ual1 |
| `death` | `Death01` | ual1 |
| `attack_heavy` | `Sword_Attack` | ual1 |
| `punch_jab` | `Punch_Jab` | ual1 |
| `punch_cross` | `Punch_Cross` | ual1 |
| `cast` | `Spell_Simple_Shoot` | ual1 |
| `attack_a` | `Sword_Regular_A` + `Sword_Regular_A_Rec` | ual2 |
| `attack_b` | `Sword_Regular_B` + `Sword_Regular_B_Rec` | ual2 |
| `attack_c` | `Sword_Regular_C` | ual2 |
| `block` | `Sword_Block` | ual2 |
| `hit_back` | `Hit_Knockback` | ual2 |
| `shield_bash` | `Shield_OneShot` | ual2 |
| `idle_shield` | `Idle_Shield_Loop` | ual2 |
| `throw` | `OverhandThrow` | ual2 |

## Rebuilding

Download the two Standard zips into a fresh directory, unpack them there and run (Blender's Python module,
`pip install bpy==5.3.0`, Python 3.13):

    python -I tools/blender/anims/quaternius_ual1.py <dir>/Animation\ Library[Standard]/Godot/AnimationLibrary_Godot_Standard.glb
    python -I tools/blender/anims/quaternius_ual2.py "<dir>/Universal Animation Library 2 [Standard]/Unreal-Godot/UAL2_Standard.glb"
