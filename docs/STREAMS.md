# Running streams: status (2026-12-22)

All streams are merged into `master`; none is running. The sections per stream below record what each delivered up to
2026-12-02, the next section what came after. Open work across streams is collected in `docs/TODO.md`.

Rules for every stream: read CLAUDE.md; no code comments; German user strings and test names; build plus
`mm_tests` green before each commit.

## Since 2026-12-02

- **Districts** (`feat/districts`, `feat/organic-walled-cities`): all seven rebuilt from `tools/districts/*.py` at
  3.6 x 3.6 km with curved avenues, perimeter walls, courtyard alleys, doors and roof stairs. About 76,000 buildings,
  all enterable and lit inside. This replaced the earlier `sprawl.py` / `skybridges.py` layouts described below.
- **Doors** (`game/sim/doors.*`): swinging leaves, E to toggle, bots and townsfolk open them, collision while closed.
- **Flight** (`feat/flight`): turnable steam flight with bank and pitch pose, ceilings, own camera distance and FOV.
- **Animation** (`feat/animation`, `feat/anim-transitions`): CC0 Quaternius clips on the humanoid rig (`clip_anim.*`),
  hand-authored start and stop clips; draw reach, heavy swings and dual finishers stay procedural.
- **Combat**: perfect-dodge counter, skill and dodge buffering, hit-stop, projectile impacts, scope aim.
- **Townsfolk**: populated bubble around every player, 1000 by default.
- **Renderer**: art style E "Cyberpunk Overdrive" (SSR, GTAO, wide bloom, puddles), the default. Not yet measured with
  `tools/bench.sh` or judged on a real GPU.

## World (`feat/visual-world`)

Done:

- Optional flat playtest lighting toggle (`F12` / `--licht spieltest`).
- Train and lift links between districts.
- Innenstadt, Industriebezirk, Hafenviertel, Die Tiefe, Wissenschaftsbezirk, Aussenbezirk and Atoxic authored on
  terrain with walkable buildings.
- Every district grown to 3.5 x 2.5 km around its hand-placed core, with nested terrain grids, chunked meshes, tiered
  props, streaming per map, minimaps and instanced collision.
- **See-through windows** (`PBR_GLASS_FS`, `drawGlass`, `glassInteriorDistance`, RGBA `alphaMode BLEND` window glass
  with mullions, deterministic interior room lights per lit floor, unit test, street and interior screenshots).
- **Vertical multi-storey skylines** across all seven districts (4-8 storey urban cores and sprawl, rooftop crown kit
  modules `crown_spire`, `crown_dome`, `crown_turret`, `crown_cupola`, `crown_stack` rendered both up close and in
  distant chunk shells `shell_*.glb`, 96 MiB per-frame `RingBuffer`, skyline test and panorama screenshots).
- **Dense urban fabric & upper-storey skybridges**: tightened urban block spacing (`sprawl.py` arterials/rings/lanes +
  courtyard `infill()` raising dense districts to 5,000-6,370 buildings) and added `tools/mmworld/skybridges.py`
  (`connect_skybridges` wired into `District.weld`) connecting facing multi-storey buildings with arched/covered
  walkable skybridges, collision decks/guardrails, lanterns, and elevated nav links across all 7 districts; verified
  with unit test and dense skyline panoramas.
- **Concept-art visual overhaul**: switched default lighting to full sunset PBR (`playtestLighting = false`, `F12`
  toggles), raised `Stylized Atmospheric` bloom threshold to `1.65` with balanced exposure (`0.94`), composited sunlit
  volumetric clouds over outdoor authored skies (`shaders_post.hpp`), upgraded all 39 procedural architectural textures
  (tarnished antique brass, riveted gunmetal iron, deep mortar relief, wet reflective plaza flagstones), added
  Gothic-Baroque pilasters/pediments/keystones/corbels and curved brass dome ribs to `kit.py`, hollowed out dormer
  windows, and rebuilt dirigibles as brass-ribbed steampunk airships with lit cabin portholes (`scene.py`).
- **Steam boost traversal** (holding Space while airborne applies upward steam thrust, renders a vertical curved
  tachometer-style `Dampf` gauge next to the character only during flight, emits steam plumes, preserves airborne
  altitude over walls/water for rooftop landing, and refills after landing; unit-tested).
- **District-fitting vegetation** across all 7 districts: 10 new botanical procedural materials (`bark`, `bark_birch`,
  `bark_soot`, `foliage_lush`, `foliage_pine`, `foliage_autumn`, `foliage_soot`, `foliage_blossom`, `fungus_cap`,
  `fungus_glow`), 19 botanical prop GLBs (baroque cypresses/topiary planters/hedges in `Innenstadt`, aether-blossom
  conservatory trees/copper planters in `Wissenschaftsbezirk`, golden-autumn birches/oaks/wildflower shrubs in
  `Aussenbezirk`, windswept coastal umbrella pines/scrub in `Hafenviertel`, iron-grate soot-barked trees/iron troughs
  in `Industriebezirk`, damp canyon moss/crevice fungi in `Die Tiefe`, and bioluminescent giant cavern
  mushrooms/hydroponic basins in `Atoxic`), matching far-chunk `trees_*.glb` silhouettes, and unit test
  `"Karten: jeder Bezirk traegt passende Vegetation"`.
- **Specially designed district landmarks (~100 per map, 700 total)**: authored 36 unique bespoke architectural
  monuments in `tools/mmworld/landmarks.py` — 7 colossal centerpieces (`clocktower_imperial`, `blast_furnace_titan`,
  `lighthouse_harbor`, `aether_observatory`, `viaduct_arch_gate`, `grand_wind_mill`, `reactor_cathedral`) plus 29
  themed regional monuments (`triumphal_arch`, `rotunda_pavilion`, `bell_campanile`, `obelisk_monument`,
  `airship_mooring_mast`, `statue_colossus`, `tesla_spire`, `glass_conservatory`, `celestial_armillary`,
  `alchemical_alembic`, `gasholder_frame`, `steam_hammer_gantry`, `cooling_tower_hyper`, `cogwheel_monument`,
  `harbor_gantry_crane`, `sea_watch_bastion`, `maritime_signal_mast`, `drydock_arch`, `stone_watch_keep`,
  `chapel_bell_gable`, `granary_silo_pair`, `wooden_wind_pump`, `canyon_lift_tower`, `sewer_siphon_dome`,
  `hanging_lantern_pylon`, `aether_condenser_tower`, `cavern_drill_rig`, `spore_cultivation_vat`,
  `subterranean_relay_arch`) — all registered as `LOD_ALWAYS` skyline landmarks, spatially distributed across every
  `8.75 km²` district by `Grower.place_landmarks` before building fill, and verified by
  `"Karten: jeder Bezirk besitzt etwa 100 eigene Wahrzeichen"`.
- **Retired procedural generation in favor of real CC0-1.0 assets**:
  - **Photo-scanned PBR textures**: baked all 5 real CC0-1.0 ambientCG photo-scanned DDS arrays
    (`assets/textures/scans/scan_{terrain,vegetation,character,city,undercity}_{albedo,normal,aux}.dds`), replaced all
    41 procedural environment textures in `assets/models/env/tex/*.png` (`bc/nm/orm`) with real CC0 ambientCG & Poly
    Haven photo-scans (`assets/models/env/tex/LICENSES.md`), retired procedural `mm_texbake` from the default build
    (`CMakeLists.txt`), and removed runtime procedural texture synthesis fallbacks in `game/game.cpp`.
  - **100% real CC0 audio (54/54 `Sfx`)**: produced 66 new mono 48 kHz CC0 WAV files from verified OpenGameArt packs
    covering all 30 previously synthesized sounds including all 5 seamless equal-power crossfaded loops
    (`grenade_fuse_loop`, `loop_world`, `loop_city`, `loop_undercity`, `loop_vent`), enabled loop WAV loading in
    `engine/audio/sounds.cpp`, updated `assets/audio/LICENSES.md`, and verified 54/54 recorded coverage in
    `"Audio: alle 54 Spielklaenge liegen als echte CC0-WAV-Aufnahmen vor"`.
  - **Downloaded CC0 3D kit models (25 GLBs)**: imported, scale-normalized, decimated, and packed 25 artist-modelled
    CC0-1.0 Poly Haven glTF models into `assets/models/env/kit/any/` and `assets/models/env/kit/furniture/` (street
    lamps, benches, barrels, crates, Gothic statue, ferns, moss, planters, stove, brass lantern, Gothic cabinet,
    shelves, tables, counters, chemistry lab bench, bench-vice workbench, Gothic bed, chairs, desks, sacks) with
    `assets/models/env/kit/LICENSES.md`.
  - **Retired runtime procedural world/city/vegetation fallbacks**: removed `buildVegetationMeshes`, `buildCityKit`,
    `cityInstances`, and `planMap` fallbacks from `game/game.cpp`; all 7 districts load strictly from authored scenes
    and CC0 assets, verified by `"Assets: CC0-Fotoscans und echte 3D-Kit-Modelle vollstaendig ladbar"`.

Open:

- **More detailed houses** with an LOD chain per module: facades were rebuilt since, the LOD chain is not started.
- `assets/maps/*/navmesh.bin` files are generated locally and stay untracked.

## Armour (`feat/model-armour`)

Done:

- Holsters, apron, harness, bandolier, three pauldrons, thigh guard, goggles, plague mask and packs.
- Boot toecap, shin plate, boot straps, lantern hook, aether pack and the valkyrie circlet.
- **Hats and headwear**: `hat_gunner` (now with twin brass goggles on the band), `hat_wide`, `hat_top`, `hat_bowler`,
  `cap_flat`, `hood`, and `plague_mask` refit in sculptor head-local space (0-1% sink across all 8 archetypes and all
  8 modelled headwear pieces). Extended `"Ruestung: Einsinktiefe"` test and `"ein modellierter Hut behaelt sein
  Hutvolumen"` are green; visually checked in `mm_charview` closeups.
- **Boot sole slabs**: clamped to floor level and trimmed to sleeker silhouettes (`armour_gear.cpp`, `sculpt_outfit.cpp`)
  with unit test `"Ruestung: Stiefelsohlen sinken nicht in den Boden"`.
- **Concept-art armour & weapon refresh**: sleek tapered chevron `bracer_lamed`, gothic bevel `cuff_heavy`, refined
  `elbow_cop_heavy`, eye-fitted `goggles`, brow-fitted `circlet_valkyrie`, surface-snapped `cleaver_holster`, sculpted
  gothic `helm_great` and compact `pauldron_wing`, sweeping crescent `cleaver`, and tapered gothic kite `tower_shield`
  with oversized brass cogwheel — all passing `"Ruestung: Einsinktiefe"` and triangle budgets.

Open:

- **Tassets and the coat collar**: not started. They span two bones, so they go through the skinned garment pipeline
  (`tools/blender/outfits/mm_garment.py`, `.mmb`, one `GARMENTS` entry each in `garment_asset.cpp`), not
  `emitArmourAsset`. The collar includes the neck bone again and must pass the sink test.
- Run `tools/concept_compare.sh` to record updated silhouette IoU numbers.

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
- **Concept-art palettes, looks & silhouettes**: deepened blackened bronze, gunmetal steel, antique gold, and oxblood
  leather swatches (`appearance.cpp`), assigned luminous cyan aether glow (`GLOW_AETHER`) to Schuetze/Bollwerk/Feldscher
  weapons and cores, switched Schuetze male to open-face bearded look under `IT_GUNNER_HAT`, tailored A-line flare and
  back-vent piping on `schuetze_duster` and `feldscher_coat`, expanded `bollwerk_undersuit` back panel into sweeping
  brass-trimmed split war-skirt coattails, and tailored Feldscher female's `IT_SHORT_FIELD_COAT` into a swallowtail
  battle-skirt with crimson inner lining and back vent (`sculpt_outfit.cpp`).

Open:

- Re-run `tools/concept_compare.sh` to measure updated back-view and overall class IoU scores.
