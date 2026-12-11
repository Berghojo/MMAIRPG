# Animation clips

Engine clip sets (`.mmc`, written by `tools/blender/anims/*.py`) retargeted onto the humanoid rig. Every source is
CC0 1.0 Universal (public domain dedication, https://creativecommons.org/publicdomain/zero/1.0/); the licence text
ships in each download as `License.txt`. Attribution is not required; it is given anyway.

| Engine file | Source | Author | Download | Licence |
| --- | --- | --- | --- | --- |
| `quaternius_ual1.mmc` | Universal Animation Library [Standard], `Godot/AnimationLibrary_Godot_Standard.glb` | Quaternius | https://opengameart.org/content/universal-animation-library (also https://quaternius.itch.io/universal-animation-library) | CC0 1.0 |
| `quaternius_ual2.mmc` | Universal Animation Library 2 [Standard], `Unreal-Godot/UAL2_Standard.glb` | Quaternius | https://opengameart.org/content/universal-animation-library-2 (also https://quaternius.itch.io/universal-animation-library-2) | CC0 1.0 |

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
