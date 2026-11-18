# Handoff: concept-art pass (status 2026-11-18)

Branch `ccr-237d37b4-o3s3s7` (push only there, no PRs unless asked). See `git log` for the last pushed commit.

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
| 10 | Same treatment for Klinge, Schuetze, Feldscherin | first pass done (see below); coat fronts open (#15) |
| 11 | NPCs: random clothing/armour pieces for the generator | open: seeded parametric piece library |
| 12 | Beards look goofy | done: fine dense cards with soft edges, stubble, strand lighting; charview draws them |
| 13 | Each armour piece: palette of max 4 colours, changeable; NPCs semi-random | done (see below); open: editor UI (no character editor exists yet) |
| 14 | All armour "way more detailed" | in progress: boots, tassets, thigh rig, Klinge cuirass (+ back plate), Bollwerk legs + gorget, Schuetze pockets/cape done (see below) |
| 15 | Long coats open at the front, more revealing female armour | done: hollow coat shells open from the belt down (legs show), Feldscherin bodice under a chest V, Klinge V neckline; see the notes below |
| 16 | Slimmer bodies like the concept art | done: weight slider reaches MakeHuman minweight, lean class looks, coat skirts fitted to the hips (no bustle) |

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

Open / ideas for #14: knee cops are still a bit boxy. The Feldscherin's feet read as bare skin in charview (not checked whether that predates this work).

## Piece colours (#13)

- Data: `Appearance::pieceColours[EQ_ARMOUR_SLOTS][PIECE_COLOURS = 4]`, 0 = the wearer's colour, k = palette entry
  k - 1. The channels map to material slots via `pieceChannels(item)` (items.cpp): own material, TRIM, accent
  cloth, the leather/metal that is left. Encoding v3 adds a sparse section of (slot*4+channel, value) pairs; v1/v2
  still decode. `Appearance::hash()` (sculpt seed, mesh key) leaves the piece colours out and equals the v2 hash.
- Mesh: vertex byte `g` = armour slot + 1 (`pieceTag` in characters.cpp) on layers and modelled plates; `tag()` in
  `dressOutfit` also tags `S.modelled` / rivets, and `finishModelledArmour` merges per (bone, slot, piece).
  `MODEL_FILE_VERSION` = 8.
- Render: `SlotMaterial::piece/pieceMask` (filled in `slotMaterials`) -> `DynamicInstance::pieceColours/pieceMask`
  (game.cpp, crowd.cpp). The renderer packs them as sqrt-rgb24 + 1 floats into `i_lips.xyzw` + `i_skin.zw` (only
  without a skin detail layer) and flags `i_surface.w = -1`; the dynamic VS swaps `v_albedoRough.rgb` per piece.
  Roughness stays the wearer's (METAL/TRIM roughness depends on the base colour index).
- NPCs: `npcLook` gives ~45 % of a civilian's pieces their own main colour (12 % also their own fittings);
  guards and lamplighters stay uniform. Crowd meshes stay shared (`meshKey`).
- Try it: `./build/mm_charview --archetype 1 --piece 2,0,4 --piece 1,0,6` (slot, channel, value).

Next: #14 detail.

## Hip, thigh and chest detail (#14, armour_hips.cpp)

Probe-based like the boots (`armour_kit.hpp`: rays onto the current layers, smoothed grids, `clearOf`). New bits:
`TV_TASSETS`, `TV_CUIRASS`, `TV_POCKETS`, `TV_CAPE` (items.hpp, top) and `LV_THIGHS` (hose). `MODEL_FILE_VERSION` = 11.
- `tassets(TassetSpec)`: shingled lames over front + outside of each thigh, bound to the thigh, each lower lame further
  out. Klinge: leather top lame + 2 metal, hanger straps with buckles. Bollwerk (`o.heavy`): 4 brass-edged lames
  replacing the SDF thigh tasset of `faulds(..., thighs=false)`.
- `thighRig`: two buckled straps round each thigh (limb loft) and a flapped pouch on the outside (Klinge leggings).
- `leatherCuirass` (Klinge): pectoral plates (stop short of the arm: rays at the side hit the A-pose arm), 3 belly
  lames on the spine, a GLOW gauge on the sternum. `chestStraps(..., lift)` rides over it.
- `coatPockets` (Schuetze): patch pockets with leather flaps and brass buttons; the cape is an SDF layer in
  `dressOutfit` (TV_CAPE: torso + upper arms wrap plus the coat's lofts a bit further out, cut at the chest).
- `heavyLegs` (Bollwerk greaves): rivet rows on cuisses/greaves, a knee lame with a brass bar, gear bosses on the
  knee cops, rim and keel on the greaves.
- Klinge back plate (`leatherCuirass`, `MODEL_FILE_VERSION` = 12): a shoulder-blade shield with a riveted spine bar,
  3 lames down to the belt, buckled flank straps (rays from 0.24 m: the A-pose arm hangs out at the side).
- `heavyGorget` (Bollwerk, replaces the SDF `Outfit::gorget` for `o.heavy`): 4 shingled lames fitted to a probed,
  monotone (cone-like), ring-smoothed radius from the breastplate's shoulder line up under the helm rim; brass
  bottom edges and rivets. Bound to the neck and blended into the chest.
- Blended modelled pieces: `Sculptor::Modelled::bone2/w2a/w2b/ga/gb` (second bone weight, linear between two bind
  points; skinned in `buildCharacter`). Tassets: pelvis 0.85 at the belt down to 0.1 at the hem.
Open: a sliver of the tunic collar shows under the helm at the back; check tassets and the gorget in deep lunges and
head turns in game.

## Notes
- Open coats (#15), as built: hollow the coat layer (`Shape::hollow(t)` after the Add shapes, before the split/hem
  cuts: keeps the outer `t` of the volume so cuts show what is under it), then V cone subs from the belt to the
  hem (and to the collar on the feminine field coat: a chain of cone subs on probed chest knots up to the throat, with a
  leather bodice under it). Klinge: `Outfit::vNeck` cuts jerkin, collar and scarf alike; pecs' inner edge wider,
  gauge lower. Test "Lange Maentel offen" guards legs in front of the coat, the bodice and the V.
- Slim bodies (#16): `SL_WEIGHT` maps 0..1 straight onto MakeHuman's min/average/max weight (it stopped at 5 % / 95 %
  before). Klinge 0.05, Feldscherin 0.08, Schuetze 0.22, boss 0.3 (leaner breaks her mantle-over-corset layering),
  Bollwerk 0.59 (= his old look). Long coats: the skirt was one round cone of fixed radius round the pelvis joint,
  which sits at the back of the MakeHuman hips, so it stood ~19 cm behind the seat. `Outfit::hipFit` now measures
  the pelvis skin and fits two side-by-side cones (a stadium) centred on seat and belly; `coverThigh` widens the
  coat over thigh straps/pouches. `mm_charview --naked` and `--slider k,v` judge body shapes without clothes.
- Build dir for the game: `build/` (llvmpipe via xvfb, no GPU). `build-check/` for check.sh.
- `mm_charview --npc <role>,<i> --facial <n>` prints `Look: <hex>` for `--showcase 9 --look`.
- Commit trailer:
  `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>` and
  `Claude-Session: https://claude.ai/code/session_018R6HPVYnBRpusU9D8DueTX`
