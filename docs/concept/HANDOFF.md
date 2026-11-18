# Handoff: concept-art pass (status 2026-11-18)

Branch `ccr-237d37b4-o3s3s7` (push only there, no PRs unless asked). Last pushed commit: "Model light armour for the
Klinge, Schuetze and Feldscherin" (on top of `ab15eee`, beards).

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
| 10 | Same treatment for Klinge, Schuetze, Feldscherin | first pass done (see below); open: open coat fronts |
| 11 | NPCs: random clothing/armour pieces for the generator | open: seeded parametric piece library |
| 12 | Beards look goofy | done: fine dense cards with soft edges, stubble, strand lighting; charview draws them |
| 13 | Each armour piece: palette of max 4 colours, changeable; NPCs semi-random | open: plan = per-vertex palette index in free MeshVertex bytes (g/b/a; `r` is now beard density on skin!), palette per equipped item in Appearance |
| 14 | All armour "way more detailed" | open: panel lines, sub-plates, straps, buckles, rivets, bevels |

## Light armour (#10), first pass

`game/content/armour_light.cpp` (same pattern as `armour_heavy.cpp`, hard-surface soups into `Sculptor::modelled`),
behind new item variant bits (`items.hpp`: `TV_BRACERS/STRAPS/SHOULDER/CUFFS`, `LV_KNEES/SHINS`), hooked in
`dressOutfit`. `MODEL_FILE_VERSION` = 7.
- `lightPauldron`: faceted shingled lames (bar rims, rivets, ridge). Every non-heavy `Shoulders::Pauldrons` (Klinge,
  NPCs) now uses it instead of the SDF `Outfit::pauldrons`. `TV_SHOULDER` = one 2-lame plate on the right
  shoulder: brass on the field coat (Feldscherin), leather on the duster (Schuetze).
- `lamedBracers` (Klinge, `TV_BRACERS` replaces the gauntlets' vambraces): 4 forearm lames + leather straps, buckles.
- `brassCuffs` (Feldscherin): band over the sleeve end; it follows `Outfit::sleeves`' bell cone, which the anatomy
  loft does not see (`sleeveEnd`/`sleeveBell` in `dressOutfit`).
- `kneeCops` (`LV_KNEES`, leather trousers/leggings): domed cop, side wing, straps; gear boss on trousers, plain
  boss on leggings. `shinLames` (`LV_SHINS`, leggings): 3 lames over the shin. The long coats hide the knees.
- `chestStraps` (`TV_STRAPS`): path from ray hits on the layers (`surfaceHit`, front/back columns + a fan over the
  shoulder), swept with up = +X (so N is the surface normal all along). Klinge: one diagonal; Feldscherin: X with
  a ring and buckles. Laid before armband/scarf (else the rays hit the scarf).
- Judge with `./build/mm_charview --archetype {0,2,3} --size 700 --out f.png` (`--zoom y0,y1` for close-ups).

Open / ideas for #14: open coat fronts were dropped. Garment layers are solid volumes, so a cut shows coat
material instead of the trousers. It needs a shell coat or a trouser-coloured inner face. Knee cops are still a bit
boxy. The Feldscherin's feet read as bare skin in charview (not checked whether that predates this work).

Then continue in this order: #13 palettes, then #14 detail.

## Notes
- Build dir for the game: `build/` (llvmpipe via xvfb, no GPU). `build-check/` for check.sh.
- `mm_charview --npc <role>,<i> --facial <n>` prints `Look: <hex>` for `--showcase 9 --look`.
- Commit trailer:
  `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>` and
  `Claude-Session: https://claude.ai/code/session_018R6HPVYnBRpusU9D8DueTX`
