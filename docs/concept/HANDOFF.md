# Handoff: concept-art pass (status 2026-11-18)

Branch `ccr-237d37b4-o3s3s7` (push only there, no PRs unless asked). Last pushed commit `9eba77d`
"Grow beards as procedural hair cards on MakeHuman faces".

## User requests (in order) and status

| # | Request | Status |
|---|---------|--------|
| 1 | Bring graphics towards docs/concept/classes_*.png, proof of concept first | done: `--style konzept` / F4 (tonemap `u_look`, `u_fogTint.w`, DYNAMIC_FS `conceptWear`/`conceptLight`) |
| 2 | Fetch CC0 assets/textures | done (ambientCG, Poly Haven, struffel; `tools/fetch_textures.py`, manifest) |
| 3 | Custom-modelled armour + weapons, rendering upgrades | armour/weapons done (`engine/render/hardsurface.*`, `game/content/weapons.*`, `armour_heavy.cpp`); rendering upgrades open |
| 4 | Model buildings, redo map like the concept art | first pass done (`buildings_modelled.cpp`, turrets, spire, clock tower, bridges, airships) |
| 5 | Procedural houses with walkable interiors | planning done (`interior.*`), rendering missing, `HOUSES_WALKABLE=false` |
| 6 | No open world: maps linked by elevators (hidden loading screens) | design noted, not built |
| 7 | Huge terraced procedural city on a plateau | open (terraces need C++/GLSL `plateau` equivalence, ramps) |
| 8 | Huge steam-robot walker patrolling the city | open |
| 9 | Bollwerk armour: rigid, edgy, concept proportions | done for now (faceted pauldrons, great helm, chest, belt; sliders) |
| 10 | Same treatment for Klinge, Schuetze, Feldscherin | open: modelled pauldrons for all, segmented bracers/shin lames, knee cops, buckled harness, boiler tank + medkit, open coat fronts, Feldscherin brass shoulder plate/cuffs/gear knee |
| 11 | NPCs: random clothing/armour pieces for the generator | open: seeded parametric piece library |
| 12 | Beards look goofy | in progress (see below) |
| 13 | Each armour piece: palette of max 4 colours, changeable; NPCs semi-random | open: plan = per-vertex palette index in free MeshVertex bytes (g/b/a; `r` is now beard density on skin!), palette per equipped item in Appearance |
| 14 | All armour "way more detailed" | open: panel lines, sub-plates, straps, buckles, rivets, bevels |

## Beard work in progress

Committed: beard cards (`game/content/humanbeard.*`, u >= `BEARD_CARD_U`=16), appended to HAIR slot in
`characters.cpp`, LODs keep every 1/2/4th card, test "Bart: ...".

Second commit on top (builds, 196/196 tests pass; shader not yet verified in a render):
- Card winding fixed: `across = cross(dir, n)` so the front face points out of the skin (was the cause of the black patches).
- Denser cards (1 per 0.4 cm^2), narrower (5.5-8.5 mm), rooted 0.4 mm under the skin, steeper rise then lying down.
- Moustache length 11 mm (full beard) / 13 mm (moustache) so it no longer hangs over the lips.
- **Stubble**: `beardShadow()` writes growth density into the free `MeshVertex::r` byte of the MakeHuman skin
  (before `fitMakeHumanMesh`); DYNAMIC VS passes `a_color.z` as `v_beard`; skin branch (type 4) mixes towards
  `v_browCol * 0.6`. Test checks the mask reaches the SKIN slot. `MODEL_FILE_VERSION` = 6.
- Shader: strand pattern moved to `beardStrands(uv)` (returns hair-texture-like r lum, gb dir, a cover).
  Type 12 (MakeHuman hair slot) beard cards now use the Kajiya-Kay hair lighting branch; type 9 keeps plain
  shading. `DYNAMIC_SHADOW_FS` discards u >= 12 (no beard shadows). Fringe pass discards beard cards.
- Last render (background job, may not have finished) used `$SP/beard.sh _v5` and `_std5 standard`,
  comparison crop `$SP/beard/cmp5.png` (SP = session scratchpad, may be gone after a reset).

Render helper (re-create if the scratchpad is gone):
```
cmake --build build -j8
LOOK_FULL=02002fb314797d6697a77e7085689530a7757653a38c779882878882795d8d759f876b75a19e64791ebf88a4791b8b6364830a0000000000000000000002060208020a0d191e00260006000000000000
# mutton chops: same hex with ...02060108... instead of ...02060208...
xvfb-run -a -s "-screen 0 1280x720x24" ./build/mmairpg --seed 1337 --size 900x900 --frames 20 --no-hud --no-audio \
  --time 14 --style konzept --showcase 9 --look $LOOK_FULL --camera 20,-2,0.55 --screenshot out.png
# crop the face: (230,400)-(600,800); also try --style standard
```

Next steps for beards:
1. Look at the v5 renders. Still to judge: chunky "shard" look of the cards, how dark the beard reads in the standard style, ragged edge of the beard line on the cheeks.
2. Run `tools/check.sh --static`. The 6 cppcheck findings (shader.cpp, atmosphere.cpp, texcodec.cpp x2, test_anim.cpp; one more is truncated in the output) are pre-existing baseline mismatches from apt cppcheck 2.13, not from this work.
3. Commit fixes (English, why in the body, trailer lines below) and push.

Then continue in this order: #10 other classes, then #13 palettes, then #14 detail.

## Notes
- Build dir for the game: `build/` (llvmpipe via xvfb, no GPU). `build-check/` for check.sh.
- `mm_charview --npc <role>,<i> --facial <n>` prints `Look: <hex>` for `--showcase 9 --look`.
- Commit trailer:
  `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>` and
  `Claude-Session: https://claude.ai/code/session_018R6HPVYnBRpusU9D8DueTX`
