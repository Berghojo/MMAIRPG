# Running streams: status (2026-12-02)

The unfinished WIP commits from the previous handoff (`5fcdb5c`, `e838342`, `266c2fe`) have been completed, verified
with unit tests, shader validation, and screenshots, together with vertical multi-storey skylines and the steam boost
traversal mechanic.

Rules for every stream: read CLAUDE.md; no code comments; German user strings and test names; build plus
`mm_tests` green before each commit.

## World (`feat/visual-world`)

Done:

- Flat playtest lighting by default.
- Train and lift links between districts.
- Innenstadt, Industriebezirk, Hafenviertel, Die Tiefe, Wissenschaftsbezirk, Aussenbezirk and Atoxic authored on
  terrain with walkable buildings.
- Every district grown to 3.5 x 2.5 km around its hand-placed core, with nested terrain grids, chunked meshes, tiered
  props, streaming per map, minimaps and instanced collision.
- **See-through windows** (`PBR_GLASS_FS`, `drawGlass`, `glassInteriorDistance`, RGBA `alphaMode BLEND` window glass
  with mullions, deterministic interior room lights per lit floor, unit test, street and interior screenshots).
- **Vertical multi-storey skylines** across all seven districts (4-8 storey urban cores and sprawl, rooftop crown kit
  modules `crown_spire`, `crown_dome`, `crown_turret`, `crown_cupola`, `crown_stack` rendered both up close and in
  distant chunk shells `shell_*.glb`, 64 MiB per-frame `RingBuffer`, skyline test and panorama screenshots).
- **Steam boost traversal** (holding Space while airborne applies upward steam thrust, depletes the HUD `Dampf` bar
  beside `Energie`, emits steam plumes, preserves airborne altitude over walls/water for rooftop landing, and refills
  after landing; unit-tested).

Open:

- **More detailed houses** with an LOD chain: not started.
- **Texture upgrade**: not started.
- `assets/maps/*/navmesh.bin` files are generated locally and stay untracked.

## Armour (`feat/model-armour`)

Done:

- Holsters, apron, harness, bandolier, three pauldrons, thigh guard, goggles, plague mask and packs.
- Boot toecap, shin plate, boot straps, lantern hook, aether pack and the valkyrie circlet.
- **Hats and headwear**: `hat_gunner`, `hat_wide`, `hat_top`, `hat_bowler`, `cap_flat`, `hood`, and `plague_mask`
  refit in sculptor head-local space (0-1% sink across all 8 archetypes and all 8 modelled headwear pieces). Extended
  `"Ruestung: Einsinktiefe"` test and `"ein modellierter Hut behaelt sein Hutvolumen"` are green; visually checked in
  `mm_charview` closeups.
- **Boot sole slabs**: clamped to floor level (`armour_gear.cpp`, `sculpt_outfit.cpp`) with unit test
  `"Ruestung: Stiefelsohlen sinken nicht in den Boden"`.

Open:

- **Tassets and the coat collar**: not started. They span two bones, so they go through the skinned garment pipeline
  (`tools/blender/outfits/mm_garment.py`, `.mmb`, one `GARMENTS` entry each in `garment_asset.cpp`), not
  `emitArmourAsset`. The collar includes the neck bone again and must pass the sink test.
- **Bracer refresh**: not started.
- Run `tools/concept_compare.sh` after the next armour/back-view batch and record the IoU numbers.

## Characters (`feat/model-characters`)

Done:

- Skinned class garments (`.mmm` + `.mmb`, `fitGarment`), which raised concept IoU from 0.569 to 0.616.
- District wardrobes: 22 looks in `npc_wardrobe.*`.
- Hair clipping under modelled hats (`clipsHairUnderHat`).
- **Female class garments**: added `export_sculpt` helper in `tools/blender/outfits/mm_garment.py` (with Blender 4.0
  compatibility fallback), exported female assets `*_f.{mmm,mmb,blend}` for `bollwerk_undersuit`, `feldscher_coat`,
  `klinge_leathers`, and `schuetze_duster`, wired `Fit::Feminine` entries in `garment_asset.cpp`, and verified with
  unit tests.
- **Content-based model cache stamp**: `cmake/character_stamp.cmake` hashes all character sculpt/outfit/armour sources
  into `character_code_stamp.hpp`; `model_cache.cpp` combines it with asset hashes and `MODEL_FILE_VERSION` instead of
  executable mtime/size.
- **`NpcRoleMix`**: wired into `NpcSim::populate` per district (`game/sim/npc.*`, `game/game.cpp`) with unit test.
- **Skin culling under modelled hats and hoods**: `cullSkinUnderModelledHeadwear` in `game/content/characters.cpp`
  with unit test.

Open:

- **Back views**: not started. They match the concept worst (Schuetze back IoU 0.36/0.43); the target is the duster
  and coat back silhouette.

