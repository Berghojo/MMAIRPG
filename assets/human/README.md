# MakeHuman assets (CC0)

Converted from the MakeHuman 1.x **assets**, released by their copyright holders under
[CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/) in September 2020
(Copyright (C) 2020 Data Collection AB, Joel Palmius, Jonas Hauquier; http://www.makehumancommunity.org).
No MakeHuman program code is used (that code is AGPL and is not part of this project).

| File | Source | Converter |
|---|---|---|
| `makehuman.mhb` | `data/3dobjs/base.obj`, `data/targets/**` (macro, proportion, breast and detail targets), `data/rigs/default.mhskel` + `default_weights.mhw`; lash UVs from the system asset `eyelashes/eyelashes01` | `tools/import_makehuman.py` |
| `skin.dds` | system assets `skins/young_caucasian_{female,male}` (diffuse), `eyebrows/eyebrow002`, `eyebrows/eyebrow001`, `eyelashes/eyelashes01` | `tools/bake_human_skin.py`, then `mm_texbake --rgba … --dds …`, then `tools/regrade_human_skin.py` |
| `concept_fit.mhc` | superseded by the hand-sculpted `assets/models/bodies/human.mhc` (`tools/blender/bodies/human.py`, shape of two CC0 bodies, `tools/blender/bodies/sources/README.md`; reference bodies `m` and `f` exported as in its docstring), kept as the fallback; not MakeHuman data: silhouette corrective per gender fitted to the Schuetze concept sheet (`docs/concept/schuetze_body_slots.png`): shoulder inset and arm length per gender (applied when the skeleton is built), then smooth cross-section profiles per body segment (`tools/body_segments.py`) with the bust kept out of them (the torso profiles act on the flat-chest wall, the tissue rides on it and has its own size, lift, firmness and inward parameters) and bounded bone-anchored muscle masses plus fixed neck and shoulder-girdle forms on top (`tools/body_masses.py`), then a post-fit shaping pass: researched torso widths for the male (`tools/torso_widths.py`), and for the female the rear contour held on its high round glute plus a refined bust with a round apex, a 1 % lift and a filled upper pole (`tools/rear_contour.py`, `tools/bust_form.py`), stored as an offset per body vertex in bind space plus a head translation, added after the morph targets (`applyConceptFit`) | `tools/fit_concept_body.py` |
| `skin_muscle.dds` | not MakeHuman data: hand-laid anatomical relief per gender (layer 0 female, layer 1 male): muscle bellies, grooves and ridges placed stroke by stroke on the bind-pose skin of the hand-sculpted body (`tools/blender/bodies/muscles.py` writes them to `assets/models/bodies/human_muscles.json`), evaluated per texel on the bind mesh and stored as metric slopes (3D central differences) in the orthonormal frame of the smooth bind normal (`engine/render/surface_frame.hpp`, no UV derivatives, so the tilt is continuous across triangle edges and UV seams), 1024^2, BC5; blended in by muscle and weight (`SlotMaterial::muscleRelief`) | `tools/bake_muscle_relief.py`, then `mm_texbake --rgba-normal … --dds …` |
| `face_paint.dds` | not MakeHuman photo data: painted face layer per body (layer 0 female, layer 1 male), 1024^2, BC7 sRGB, 2.7 MB, covering only the face island of the body UVs: rgb = colour multiplier x0.5 (flush, lid folds, lip creases, pores), a = brow coverage hair by hair; brows and lips are placed with the masks in `skin.dds`; binding 24 | `tools/paint_face.py`, then `mm_texbake --rgba … --dds …` |
| `face_relief.dds` | not MakeHuman photo data: sculpted skin relief on the same canvas as `face_paint.dds` (pores, lines, lip creases as a height in mm, per body); binding 25 | `tools/sculpt_face_relief.py` |
| `skin_underwear.dds` | not MakeHuman data: painted underwear per body (layer 0 female: sports top and shorts, layer 1 male: plain short trunks) from cuts anchored to measured landmarks, evaluated per texel on the bind mesh, 2048^2, BC5, 10.7 MB (1024^2 ripples at the edges: BC4 keeps only 8 levels per block): r = signed distance to the garment edge (0.5 = edge, inside > 0.5, 12 mm either side), g = shade (below 0.6 fabric albedo x4, from 0.6 up metal albedo); binding 19 | `tools/bake_underwear.py` |
| `skin_underwear_normal.dds` | fabric relief of the same garments (seams, folds) as a tangent-space normal with metric slopes, 1024^2, BC5, 2.7 MB; binding 20 | `tools/bake_underwear.py` |
| `underwear.mhu` | one byte per body vertex: which garment edges run within 2 cm, so the skin simplifier keeps those triangles | `tools/bake_underwear.py` |
| `skin_normal.dds` | relief derived from the same two skin photos (band-passed luminance -> height -> tangent-space normal, 2048^2, BC5, 10.7 MB) | `tools/bake_human_skin.py` (4th argument), then `mm_texbake --rgba-normal … --dds …` |

Regenerate (MakeHuman data checkout + extracted `makehuman-system-assets`, kept outside the repo):

    uv run -q --with numpy python -I tools/import_makehuman.py <makehuman/data> assets/human/makehuman.mhb <system-assets>/eyelashes/eyelashes01
    uv run -q --with numpy --with pillow python -I tools/bake_human_skin.py <makehuman/data> <system-assets> /tmp/skin.rgba /tmp/skin_normal.rgba
    build-check/mm_texbake --rgba /tmp/skin.rgba --dds assets/human/skin.dds
    build-check/mm_texbake --rgba-normal /tmp/skin_normal.rgba --dds assets/human/skin_normal.dds

The MakeHuman diffuse is photo-sourced and carries large colour blotches, red knees and a stretched patch on the male sternum. `tools/regrade_human_skin.py` removes them from the two body layers: it splits log luminance and log chromaticity into bands per UV island, flattens the large colour bands, keeps a faint flush on lips, knuckles and knees, keeps pores and replaces fine detail only where the source has none. Body alpha (eyebrows) is carried through the encoder and the last layer (lashes, lip mask, fallback underwear masks) is spliced back byte for byte. The tool refuses input that is already regraded, so always start from the original bake:

    git show d5b6c1d:assets/human/skin.dds > build/skin_source.dds
    uv run -q --with numpy --with pillow --with scipy python -I tools/regrade_human_skin.py build-check build/skin_source.dds assets/human/skin.dds build/skin-report/regrade
    uv run -q --with numpy --with pillow --with scipy python -I tools/preview_human_skin.py build-check build/skin_source.dds assets/human/skin.dds build/skin-report/preview

The preview writes `haut_<w|m>_<front|ruecken>.png` (concept, before, after) with a CPU port of `shadeSkin`. Keep its `MATERIAL_AFTER` and `SKIN_TONE_AFTER` in step with `engine/render/glsl_material.hpp` and `SKIN_HUMAN` in `game/content/appearance.cpp`. After a new regrade whose last layer changed on purpose, update `SKIN_MASK_LAYER_HASH` in `tests/test_game.cpp`.

Refit the concept corrective after changing the body pipeline, the turnaround pose or the concept masks (needs a GPU
build of `mm_charview`; writes `assets/human/concept_fit.mhc` and prints the per-view IoU in the poses of `docs/concept/targets.json`):

    uv run -q --with numpy --with pillow --with scipy python -I tools/consistent_concept_masks.py
    uv run -q --with numpy --with pillow --with scipy python -I tools/fit_concept_body.py build 9

Re-lay the muscle strokes after any change to the body shape (they are picked on the bind-pose skin; `<dir>` holds `m/body.obj` and `f/body.obj` from `mm_charview --archetype 0|4 --naked --body-obj`), rebake the relief, and check it next to the concept without the game client (CPU preview, writes `muskel_<w|m>*.png`; the optional strengths are the appearance's `muscleRelief` per gender):

    python -I tools/blender/bodies/muscles.py <dir>
    uv run -q --with numpy --with pillow --with scipy python -I tools/bake_muscle_relief.py build /tmp/muscle.rgba
    uv run -q --with numpy --with pillow --with scipy python -I tools/preview_muscle_relief.py build /tmp/muscle.rgba /tmp/muscle_preview [strength w] [strength m]
    build/mm_texbake --rgba-normal /tmp/muscle.rgba --dds assets/human/skin_muscle.dds

Rebake the painted underwear after a refit or any change to the body shape, and rebake the muscle relief afterwards because it fades out under the garments. The CPU preview writes `unterwaesche_<w|m>*.png` next to the concept. `skin.dds` is only rewritten when a skin rebake left the fallback masks (g, b of the last layer) empty, so lips and lashes do not degrade from repeated BC7 encoding:

    cmake --build build -j8 --target mm_charview mm_texbake
    uv run -q --with numpy --with pillow --with scipy python -I tools/bake_underwear.py build [--write-skin-fallback]
    uv run -q --with numpy --with pillow --with scipy python -I tools/preview_underwear.py build /tmp/underwear_preview
