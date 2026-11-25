# MakeHuman assets (CC0)

Converted from the MakeHuman 1.x **assets**, released by their copyright holders under
[CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/) in September 2020
(Copyright (C) 2020 Data Collection AB, Joel Palmius, Jonas Hauquier; http://www.makehumancommunity.org).
No MakeHuman program code is used (that code is AGPL and is not part of this project).

| File | Source | Converter |
|---|---|---|
| `makehuman.mhb` | `data/3dobjs/base.obj`, `data/targets/**` (macro, proportion, breast and detail targets), `data/rigs/default.mhskel` + `default_weights.mhw`; lash UVs from the system asset `eyelashes/eyelashes01` | `tools/import_makehuman.py` |
| `skin.dds` | system assets `skins/young_caucasian_{female,male}` (diffuse), `eyebrows/eyebrow002`, `eyebrows/eyebrow001`, `eyelashes/eyelashes01` | `tools/bake_human_skin.py`, then `mm_texbake --rgba … --dds …` |
| `concept_fit.mhc` | not MakeHuman data: silhouette corrective per gender fitted to the Schuetze concept sheet (`docs/concept/schuetze_body_slots.png`): shoulder inset and arm length per gender (applied when the skeleton is built), then smooth cross-section profiles per body segment (`tools/body_segments.py`) with the bust kept out of them (the torso profiles act on the flat-chest wall, the tissue rides on it and has its own size, lift, firmness and inward parameters) and bounded bone-anchored muscle masses plus fixed neck and shoulder-girdle forms on top (`tools/body_masses.py`), then a post-fit shaping pass: researched torso widths for the male (`tools/torso_widths.py`), and for the female the rear contour held on its high round glute plus a refined bust with a round apex, a 1 % lift and a filled upper pole (`tools/rear_contour.py`, `tools/bust_form.py`), stored as an offset per body vertex in bind space plus a head translation, added after the morph targets (`applyConceptFit`) | `tools/fit_concept_body.py` |
| `skin_muscle.dds` | not MakeHuman data: procedural anatomical relief per gender (layer 0 female, layer 1 male): muscle bellies and the grooves between them (`tools/muscle_anatomy.py`), placed relative to the rig's joints and the measured cross-sections and limited to their body parts, evaluated per texel on the bind mesh and stored as metric slopes in the orthonormal frame of the smooth bind normal (`engine/render/surface_frame.hpp`, no UV derivatives, so the tilt is continuous across triangle edges), 1024^2, BC5; blended in by muscle and weight (`SlotMaterial::muscleRelief`) | `tools/bake_muscle_relief.py`, then `mm_texbake --rgba-normal … --dds …` |
| `skin_normal.dds` | relief derived from the same two skin photos (band-passed luminance -> height -> tangent-space normal, 2048^2, BC5, 10.7 MB) | `tools/bake_human_skin.py` (4th argument), then `mm_texbake --rgba-normal … --dds …` |

Regenerate (MakeHuman data checkout + extracted `makehuman-system-assets`, kept outside the repo):

    uv run -q --with numpy python -I tools/import_makehuman.py <makehuman/data> assets/human/makehuman.mhb <system-assets>/eyelashes/eyelashes01
    uv run -q --with numpy --with pillow python -I tools/bake_human_skin.py <makehuman/data> <system-assets> /tmp/skin.rgba /tmp/skin_normal.rgba
    build-check/mm_texbake --rgba /tmp/skin.rgba --dds assets/human/skin.dds
    build-check/mm_texbake --rgba-normal /tmp/skin_normal.rgba --dds assets/human/skin_normal.dds

Refit the concept corrective after changing the body pipeline, the turnaround pose or the concept masks (needs a GPU
build of `mm_charview`; writes `assets/human/concept_fit.mhc` and prints the per-view IoU in the poses of `docs/concept/targets.json`):

    uv run -q --with numpy --with pillow --with scipy python -I tools/consistent_concept_masks.py
    uv run -q --with numpy --with pillow --with scipy python -I tools/fit_concept_body.py build 9

Rebake the muscle relief after a refit or any change to the body shape or `tools/muscle_anatomy.py`, and check it next to the concept without the game client (CPU preview, writes `muskel_<w|m>*.png`; the optional strengths are the appearance's `muscleRelief` per gender):

    uv run -q --with numpy --with pillow --with scipy python -I tools/bake_muscle_relief.py build /tmp/muscle.rgba
    uv run -q --with numpy --with pillow --with scipy python -I tools/preview_muscle_relief.py build /tmp/muscle.rgba /tmp/muscle_preview [strength w] [strength m]
    build/mm_texbake --rgba-normal /tmp/muscle.rgba --dds assets/human/skin_muscle.dds
