# Running streams: handoff (2026-12-02)

All three modelling streams stopped at the same moment because the account usage limit was reached. Their unfinished
work was committed as `WIP:` commits and merged into `master` together with everything finished, so `master` holds
the whole state. The WIP commits are unreviewed. Continue each stream from `master`, finish the open items below and
replace the WIP state with proper commits.

Worktrees (local only, can be recreated from `master`): `../MMAIRPG-visuals` (`feat/visual-world`),
`../MMAIRPG-armour` (`feat/model-armour`), `../MMAIRPG-characters` (`feat/model-characters`).

Rules for every stream: read CLAUDE.md; no code comments; German user strings and test names; merge `master` before
each commit; build plus `build/mm_tests.exe` green before each commit; agents never push, the coordinator merges with
`--no-ff`, tests and pushes.

## World (`feat/visual-world`)

Done:

- Flat playtest lighting by default.
- Train and lift links between districts.
- Innenstadt, Industriebezirk, Hafenviertel, Die Tiefe, Wissenschaftsbezirk, Aussenbezirk and Atoxic authored on
  terrain with walkable buildings.
- Every district grown to 3.5 x 2.5 km around its hand-placed core, with nested terrain grids, chunked meshes, tiered
  props, streaming per map, minimaps and instanced collision.

Unfinished:

- **See-through windows, WIP 5fcdb5c.** This is a glass pass in the renderer (`PbrPass::Glass`, `drawGlass`, `pbrGlass_`,
  dual-source blending with `SRC1_COLOR`, `RenderSettings::glassInteriorDistance` = 80 m). Glass shows the streamed
  interior behind it up to that distance and an interior-mapped room further out. It was mid-implementation: the
  shader was being inserted into `shaders_post.hpp`. Still to do:
  - Check `drawGlass` end to end.
  - Mark window glass in the building assets as glTF `alphaMode BLEND`.
  - Add an interior light source per lit room so windows glow from inside.
  - Write tests and take screenshots from the street and from inside.
- **More detailed houses** with an LOD chain: not started.
- **Texture upgrade**: not started.
- `assets/maps/*/navmesh.bin` files are generated locally and stay untracked.

## Armour (`feat/model-armour`)

Done:

- Holsters, apron, harness, bandolier, three pauldrons, thigh guard, goggles, plague mask and packs.
- Boot toecap, shin plate, boot straps, lantern hook, aether pack and the valkyrie circlet.
- The sink test "Ruestung: Einsinktiefe" (`MM_FIT_REPORT=1`).

Unfinished:

- **Hats, WIP e838342.**
  - Already in the WIP: `emitHeadwearAsset` wiring in `game/content/armour_assets.cpp` (GunnerHat to `hat_gunner`,
    WideHat to `hat_wide`, TopHat to `hat_top`, Hood to `hood`), new `hat_bowler` and `cap_flat` models, and
    re-exported gunner, wide and top hats.
  - **Failing test:** since the merge, "Ruestung: Einsinktiefe" fails (`tests/test_game.cpp:1324`, `CHECK(allFit)`).
    Run it with `MM_FIT_REPORT=1` to see which piece sinks too deep; most likely it's one of the new or re-exported
    hats.
  - Still to do:
    - Check that the hats sit right in renders.
    - Finish the extended test list in `tests/test_game.cpp`. "ein modellierter Hut behaelt sein Hutvolumen" must
      stay green.
- **Tassets and the coat collar:** not started. They span two bones, so they go through the skinned garment pipeline
  (`tools/blender/outfits/mm_garment.py`, .mmb, one `GARMENTS` entry each in `garment_asset.cpp`), not
  `emitArmourAsset`. The collar includes the neck bone again and must pass the sink test.
- **Bracer refresh:** not started.
- **Boot sole slabs** sink into the floor: not fixed.
- Run `tools/concept_compare.sh` after the batch and record the numbers.

## Characters (`feat/model-characters`)

Done:

- Skinned class garments (.mmm + .mmb, `fitGarment`), which raised concept IoU from 0.569 to 0.616.
- District wardrobes: 22 looks in `npc_wardrobe.*`.
- Hair clipping under modelled hats (`clipsHairUnderHat`).

Unfinished:

- **Female class garments, WIP 266c2fe.** The garment scripts were renamed from `*_m.py` to shared scripts
  (`bollwerk_undersuit.py`, `feldscher_coat.py`, `klinge_leathers.py`, `schuetze_duster.py`) so one script builds the
  male and the female version. `mm_garment.py` was being extended at the time: an `export_sculpt` helper that every
  script should call, which is not written yet.
  - **Warning:** the renamed scripts may not run in Blender until that helper exists.
  - The shipped .mmm/.mmb assets are unchanged.
  - Still to do: the helper, female exports of feldscher_coat, klinge_leathers and bollwerk_undersuit, and a proper
    female fit of schuetze_duster. Then run concept_compare per female class; klinge_w is at 0.546.
- **Model cache stamp:** not started. Key it on content (hashes of the sculpt, outfit and armour sources and assets plus
  a format version) instead of the executable. Cold model builds take 27-46 s after every rebuild.
- **`NpcRoleMix`:** not started. Wire it into `NpcSim::populate` per district.
- **Skin culling** under modelled hats and hoods: not started.
- **Back views:** not started. They match the concept worst (Schuetze back IoU 0.36/0.43); the target is the duster
  and coat back silhouette.
- `tools/blender/mm_gltf.py` is left untracked in that worktree on purpose: the glb export plan was dropped.

## Merge order next time

World, then armour, then characters. Armour's tassets and collar add entries to `GARMENTS`, which belongs to the
characters stream.
