# MMAIRPG – notes for Claude

Third-person action RPG on a custom C++20 / OpenGL 4.5 engine. External dependencies: GLFW, stb_truetype (vendored in
`third_party/stb/`, reads the OFL UI fonts in `assets/fonts/`), and miniaudio (vendored single header in `third_party/miniaudio/`, audio device only; sounds are CC0 recordings in `assets/audio/` with procedural synthesis in `engine/audio/` as fallback (rules and sources in `assets/audio/LICENSES.md`; a missing file falls back to synthesis); music is CC0 Ogg Vorbis in `assets/music/` (`titan_*.ogg` and the district pieces `bezirk_*.ogg` are AI-composed), decoded by stb_vorbis in `third_party/stb/`).
README.md (German) describes features and architecture; this file covers how to work on it.

## Art direction: hand-modelled, not procedural

- Visible content (characters, outfits, armour, weapons, buildings, props, map layouts) is modelled by hand in a DCC
  tool (Blender) to match the concept art in `docs/concept/`; the engine only imports it. Do not write new procedural
  generators, and do not extend the SDF sculptor (`sculpt_*.cpp`, `armour_*.cpp`), the code-built buildings or the
  recipe meshes to get closer to the concept: they are placeholders until a hand-made asset replaces them.
- Hand-made assets bring their own LOD chain (any number of levels) and may be open meshes (coats open at the front or
  back, single-sided cloth). Tests check validity and budgets (indices, skin weights, every LOD cheaper than the nearer
  one, triangle budgets), never a fixed LOD count or a garment shape a generator happened to produce.
- Seeded determinism (invariant 4) still holds for the sim and whatever world generation remains.
- Blender workflow: one authored script per asset under `tools/blender/<kind>/` (a fixed model, no seeds or random
  variation) builds the scene with `tools/blender/mm_kit.py` and writes the committed `.blend` plus the engine file
  `.mmm` under `assets/models/<kind>/` (`tools/blender/mm_export.py`: collections `LOD0..LODn`, material name = engine
  slot, moving parts = objects with `mm_motion`/`mm_amount` (pivot = origin, axis = local +Z), vents = empties with
  `mm_vent`). Run with Blender's Python module (`pip install bpy==5.3.0`, Python 3.13): `python -I tools/blender/weapons/rifle.py`;
  `MM_PREVIEW=<dir>` adds Cycles CPU renders per LOD. Coordinates are engine metres, no axis conversion. Weapons load
  through `game/content/model_asset.*` (`weaponAssetName`); a missing `.mmm` falls back to the code model, and the
  asset hash is part of the model cache stamp. Every weapon and shield is hand-made now; shared steam parts (grip,
  pommel, cylinder, gear, gauge, stack) live in `tools/blender/mm_steam.py`, grip axis at y = -0.06 along +Z, edge
  towards -Y, shields in the left forearm frame facing +X. A character's weapons together stay within
  2 x `weaponTriangles` + 32 per LOD (hammer + tower shield is the tightest pair).
- Blades are forged, not extruded: `forged(edge, spine, half_thickness, section)` (`mm_blade.py`) runs one cross section with bevel, flat and spine along two outlines, one section per LOD.
  Weapons must look usable: slim grips, one or two steam parts, short glowing vials, wear instead of polish. Compare them in the hand with `--studio --gezogen --showcase <n>`.
- Hands close around what they hold (`game/content/hand_grip.hpp`: `gripOf` = how far each hand is closed, `gripInPalm` = how far the grip axis is moved from the hand bone into the palm). `closedFinger` (humanbody.cpp)
  bends the fingers of the bind pose, `layInPalm` (sculpt_outfit.cpp) moves the weapon, the left hand of a two-handed grip is corrected in character.cpp: change them together. The rifle has its own hold.
- Wear on armour and weapons is painted by the shader for every metal of heroes and enemies alike (`engine/render/beaten_metal.hpp`: `wearMetal` = tarnish, verdigris on brass, nicks, rubbed edges; `dentedNormal` = hammer marks and dents), so models stay clean.
  Enemies go through `wearFigure` (shaders_pbr.hpp), which also puts grime on everything that does not glow. `bentGear` bends worn gear by about 3 mm in both the picture and the shadow pass; what hangs on the head or hand bones stays straight (`HEAD_BONE`, `LEFT_HAND_BONE`, `RIGHT_HAND_BONE`, tested).
  `aetherInGlass` draws glowing vials as a liquid behind glass instead of a white neon tube.
- Close-up detail (LOD0) has no tight triangle budget: the shared kits model it finer than the authored numbers, the farther levels exactly as authored. The numbers in
  the scripts stay the shape. `mm_detail.py` (`Level.near`, set by `new_scene` / `Model(lod)`: rounder turned parts, curves through the key points, small chamfers; under 7 segments counts as a
  meant facet unless `rounded=True`), `mm_blade.py` (flanks of a blade with varying thickness), `mm_curved.py` (garments and enemies: splits only edges whose surface bends more than
  0.3 mm; the exporter does it, the `.blend` keeps the light cage), `city/fine_shapes.py` (`FineBuilder`: city pieces, structures, titans), `mm_landmark.py` (cathedrals, town fronts). A kit that
  builds its levels itself must call `Model(lod)` before the first piece. The bare skin is not thinned at LOD0 but rounded along its normals at load (`roundedAlongNormals`, curved_skin.cpp). Improve a kit rather than raising numbers in single scripts. LOD1, LOD2 and pieces standing about by the dozen stay cheap.
- City landmarks are hand-modelled in `tools/blender/landmarks/<name>.py` with the masonry kit `tools/blender/mm_landmark.py`
  (authored Z-up, front towards -Y) and written as `assets/models/env/kit/any/prop_<name>.glb`. A new one must be listed in
  `BLENDER_HERO_PROTECTED` (`tools/mmworld/scene.py`) and `LANDMARK_PROPS` (`tools/mmworld/export.py`), is placed with
  `d.prop("<name>", ...)` in `tools/districts/<district>.py`, and needs `keep_clear` around its footprint. Rebuild with
  `tools/author_districts.py --no-kit <district>` (about 3 min).
- Skyline landmarks (`twin_minster`, `aether_clock_spire`, `steam_works`) stand on their own `showpiece_square`. The stack mouths of
  `steam_works.py` are mirrored in `STEAM_WORKS_STACKS` (`game/atmosphere.cpp`). The far stand-ins of houses take their cornices, chimneys
  and dormers from the placed roof pieces (`shell_roof_piece`, `tools/mmworld/export.py`): a changed piece needs its `SHELL_*` size adjusted.
- House bases and door steps are built last, on the final terrain (`finish_foundations`, `tools/mmworld/foundations.py`, called by
  `write_district` after `terrain.export`): never measure the ground for them while a district is still being laid out.
  `tools/validate_districts.py` reports `Haus schwebt` and `Haustuer ohne Boden`.
- A new street or square renumbers and moves lots, but `assets/districts/<id>.json` names its destructible houses by building. After such a change run
  `python -I tools/relink_district_houses.py --write`; the validator reports `Zerstoerbares Haus steht woanders`.
- Streets and squares are paved last from cross sections (`tools/mmworld/paving.py`: carriageway, gutter, kerb, pavement, sills on steep lanes; squares with bands and a compass star), dressed by
  `ground_dressing.py` (grates, covers, leaves, weeds). Terraces and street walls come from `retaining.py` (`RetainingWall`: piers, coping, railing), shutters, flower boxes and trade signs from
  `house_dressing.py`. Squares carry `square_candelabra` rows inside and lamp posts along the edge (`furnish_plaza_life`).
- Steep masonry ground inside a town is cut into terraces when the map is written (`tools/mmworld/terraces.py`, `cut_terraces`): 4 m steps along the contour lines with real walls, a paved walk and plants.
  Streets, squares, houses, event spots and `keep_clear` stay as they are, so an embankment needs about 2 m of free ground per step; `grade_polygon(..., narrowed=)` gives it a different width per side.
  The kerb is lowered in front of doors that lie below the street (`_before_sunken_door`, `paving.py`).
- Open ground (grass, field, dirt, ballast, dark rock) is never flat: `roll_open_ground` (`tools/mmworld/rolling.py`, right after the terraces) lays low mounds that fade out before streets, houses, event spots, water,
  props and anything modelled onto the ground. `GroundCover` (`game/content/ground_cover.*`, tested) says what grows where on an authored map (`plantOn`, by ground material and map; paving, floors, props and water stay bare);
  `GrassSystem::setGround` / `followGround` keep a window of it around the camera (SSBO **2** of the grass compute) and `plantLooks()` holds height, density, rows and colours per kind (roots close to the ground colour).
  Farther out `openGround` (shaders_pbr.hpp) tints and bumps the materials marked `PBR_EARTH`. A new ground material needs a row in `plantOn` and `isOpenGround` (pbr_material.cpp).
- Props on slopes: `settle_on_slopes` (`tools/mmworld/leaning.py`, at the end of `write_district`) tilts the `LYING` kinds with the ground and sinks the `UPRIGHT` ones to their downhill edge. The lean travels as two bytes
  of the prop record (`REC` in export.py, `PROP_RECORD` in validate_districts.py, `PROP_LEAN_STEP` in authored_scene.cpp: keep in step). A new prop kind that lies flat needs a row in `LYING`.
- Ashlar and brick are painted in a strict half bond (`bond=True`, `brushwork.Stones`) and every face is fitted to it, so joints meet the edges and stones turn the corners (`tools/mmworld/masonry.py`, `BONDS`
  mirrors rows, columns and tile size of `textures.py`). `Mesh(fits_masonry=True)` does it while building, `fit_masonry.refit(path)` for a finished `.glb`; every exporter calls it, a new exporter must too.
  Glowing materials with `lamp` in their name are lamps (`PBR_LAMP`): the shaders treat every other glowing or glass surface as a house window that may be dark.
  After changing a bonded texture or `BONDS` run `python -I tools/fit_masonry.py` over all pieces.
- Street edge decoration comes from `VIGNETTES` (`tools/districts/common.py`): small hand-arranged groups per theme, `SAME_PIECE_GAP` keeps a striking piece
  rare. `tools/mmworld/stages.py` keeps it off event spots and titan fields: raiders must reach every objective (tests/test_events.cpp).
- Town house fronts (Innenstadt) are hand-modelled in `tools/blender/houses/town_fronts.py [palace|residence|minster]` (`MM_PREVIEW=<dir>` renders)
  as whole-width pieces for 2 to 7 bays of 3 m in `assets/models/env/kit/<family>/`: `front_ground_{40,34}_<bays>` (door in bay `bays // 2`),
  `side_ground_*` (no door), `front_nobile_<bays>` (two storeys), `front_mid`, `front_attic`, `crest`, `parapetrun`, `crown_*`.
  `kit.is_hand_modelled` keeps the kit writer from generating them. `town_storeys` (`tools/mmworld/buildings.py`) stacks them;
  `tools/mmworld/town_walls.py` dresses sides and backs once all houses stand (fire wall towards a neighbour, front pieces where the wall is open).
  After changing pieces rebuild with `tools/author_districts.py innenstadt` (about 2 min). Inside the wall the ground is paved and slopes are
  masonry (`_ground` in `innenstadt.py`); steep terrain faces are textured by height (`wallTexturePoint`, game/world_stream.cpp).
- City pieces (landmark buildings and street furniture that belong to one district) are hand-modelled in
  `tools/blender/city/<name>.py` (`city_kit.py`: `Piece`, Blender Z up, front towards -Y) and written to
  `assets/models/env/kit/any/prop_<name>.glb`. Register the name in `HAND_MODELLED_ARCHITECTURE` / `_DECORATION`
  (`tools/mmworld/landmarks.py`), place it with `monument()` / `arch_over_street()` (`tools/districts/common.py`, after the
  streets), rebuild with `tools/author_districts.py --no-kit <district>` (~4 min and ~4 GB each, at most 3 at once) and
  run `tools/validate_districts.py`: it must not report new findings.
- Shared shapes for city pieces: `city/foliage_kit.py` (`crown`, `cluster`, `blade`: real leaves around a small core), `city/fungus_kit.py` (`mushroom`), `city/figure_kit.py` (`Figure`: cast statues with a face, `draped` cloth, hands),
  `structures/carpentry.py` (`Frame` leans with its wall; `boards`, `corrugated`, `window`, `door`, `thatch`, `plinth`). Furniture that stands by the hundred thousand comes from `city/furn_tables.py` (`Furniture` skips the chamfer on
  small blocks; keep a piece near 3000 triangles). Glass is opaque in the engine: leave panes out where one should look inside. A replaced piece keeps its origin and size, then the maps need no rebuild.
- Armour assets (`assets/models/armour/<name>.mmm`) are authored in the local frame of their bone for the left side
  (+X outward, +Z forward), at nominal size; `emitArmourAsset` (game/content/armour_assets.cpp) mirrors them for the
  right, scales them and binds them to the bone as `Sculptor::Modelled` with authored LODs (not re-simplified). Materials
  may be roles (`PRIMARY`, `ACCENT`, `STRAP`) that the item resolves (iron or leather plate). Model against the real
  body: `mm_charview --archetype N --naked --body-obj <dir>/body.obj` writes it with `.frames` (bone bind matrices),
  and `MM_REFERENCE_BODY=<dir>/body.obj` shows it in the preview renders. First piece: `pauldron_crested`
  (replaces `lightPauldron` for that style). Pieces that wrap a limb (`knee_cop`, `knee_cop_gear`, `bracer_lamed`) are
  authored around a cylinder of radius `NOMINAL_LIMB_RADIUS` (0.05) on the bone's Y axis (`mm_kit.limb_point`);
  `emitWrappedArmourAsset` keeps each vertex's angle and height and moves it onto the real limb (`wrapAroundLimb`).
- Body shapes of all races and both sexes follow `docs/concept/koerper_ruestungsbasis.png`: broad, strong men with thick arms and a narrow waist, athletic women with slim waist and round hips, very broad dwarves, slender elves, ratfolk with large paws. The figures
  keep the game's underwear instead of the clothes in the picture, so armour sits close to the body. Legs are long: `HEAD_SCALE` and `TORSO_LENGTH` per gender in `bodies/human.py` go into `human.mhc` (version 4) and are applied after the
  sculpt (`FigureProportions`, humanbody.cpp; also `LONGER_NECK_*`, and `speciesFigure`: stature, girth, head, torso length, thickness of the limbs, size of the feet); `heightScale()` makes up for the shorter torso.
  `SpeciesFigure` also holds arm length and thickness (`ArmFigure`: arms move rigidly with the shoulder, never widen their joints sideways), hand size, trunk depth,
  waist (men only) and foot length; `footSizeOf(Species)` must be asked by everything that wraps a foot (`emitFootArmourAsset`). Empty hands hang half closed (`RELAXED`, hand_grip.hpp). Judge outlines by measuring:
  the reference and our figure at the same height side by side, front and side view.
  With `MM_HUMAN_BODY_SHAPE` set, bodies are exported neutral (no race shape) for the sculpt.
  After a change refit the grab poses (`MM_TUNE_GRAB=1`, `MM_TUNE_OFFHAND=1` with mm_tests "Werkzeug"). Garments are authored on bodies
  exported with `<dir>/authoring.mhc` (same sculpt, unscaled), so their heights do not move with the proportions. Class faces are the
  slider sets `SCHUETZE_FACE` / `SCHUETZIN_FACE` (characters.cpp) plus per-class `*_TRAITS`, on top of `sculpt_face_*`, whose strokes (`FaceBrush`) are placed in
  millimetres from the nose tip (lips about -31/-34, chin -60, brows +50); judge them with
  `--studio --nackt --turnaround --licht voll --showcase <n> --camera 12,3,0.5`.
- Faces have their own paint layer `assets/human/face_paint.dds` (`tools/paint_face.py`: brow hairs, lid folds, lip creases, flush, pores; texture
  unit **24**, `paintFace` in shaders_mesh.hpp). `FACE_ORIGIN` / `FACE_SPAN` there and `FACE_PAINT_ORIGIN` / `FACE_PAINT_SPAN` in the shader must match.
- Skin: `assets/human/face_relief.dds` (`tools/sculpt_face_relief.py`: pores, lines, lip creases as a height in mm; unit **25**, same canvas as
  face_paint, `faceRelief` in shaders_mesh.hpp) replaces most of the photo relief on the face. `SKIN_SCATTER_FS` (shaders_post.hpp,
  `RenderSettings::skinScatter`, off on potato/low) softens the light on skin; skin marks itself in the alpha of the direct target (`skinMark`,
  glsl.hpp) and puts its gloss into the ambient target so highlights stay sharp.
- Living faces: `game/content/face_rig.*` adds `FACE_BONES` (lids, eyes, jaw, mouth corners, brows) behind the skeleton in every bone palette
  (`appendFaceBones`), measured on the fitted head (`faceRigOf`), weights given in `bindFace` at the end of `buildCharacter` (LOD 0 and 1).
  `livingFace(time, seed, mood, speaking)` is a pure function. Hold a face with `--miene blinzeln|laecheln|zorn|schmerz|reden|blick`.
- Class hair (`tools/blender/hair/hair_{cropped,swept_back,ponytail}.py`) is a dark scalp cap under a few hundred thin open strips combed
  along an authored growth direction (`hair_strips.py`: `Strips.add`, `scalp_strips`, `under_hair`; repeatable, no seeds), at most 14000
  triangles at LOD0. The UV layer `strip` holds strip number + 0..1 across and 0 (root) .. 1 (tip) along; `.mmm` version 2 carries it,
  `characters.cpp` marks strip vertices (`HAIR_STRIP_MARK`) and DYNAMIC_FS (`strandAt`) draws single strands on them and discards the rest.
  Hair is drawn last and two-sided. Placement follows the real scalp: `measure_scalp.py` writes `scalp.json` (offsets from the nominal skull)
  from the reference heads, rerun it after reshaping the head; `HAIRLINE` (`hair_strands.py`) is the edge as key points over the azimuth.
  `combedNormal` (characters.cpp) lights the hairstyle as one volume. `mm_charview` shows strips solid; judge them in the client. Outside the studio
  `skinShoulderScale` (glsl_material.hpp) keeps skin below the bloom threshold: judge faces in the world too, not only with `--licht voll`.
- Human, elf and dwarf heads stand on two CC0 heads (`heads/borrowed_heads.py`, `heads/sources/README.md`): a `Look` per race and sex places the source evenly (its features stay where they are), then `soften_features` gives women an upright brow, slim nose,
  small chin and narrow jaw, `harden_features` gives men a square jaw, broad chin and cheekbones. The painting is looked up through the look (`on_painting`); keep the seam below the jaw (`seam_chin`). After a change rebuild the head, its `_a` to `_c` variants, the beards and `paint`.
  `FrontPaint.enliven` lays lash line, lid shade and blood in the cheeks along the real lids; a woman's larger eyeball needs `WOMAN_IRIS`, or iris and pupil fill the whole eye (the user found that wrong).
  Eyes: pale vivid colours (`ICE_BLUE_EYES` ... `GOLDEN_EYES`, appearance.hpp). Cast shadows on skin stay warm and faint (`LIGHT_THROUGH_SKIN`, glsl.hpp), hard grey patches in a face look like dirt. The elf woman's circlet is part of her hair (`elf_circlet_hair.py`).
- The other heads, hair and beards are carved from scratch after `docs/concept/koepfe_{frauen,maenner}.png` (human, elf, dwarf, ratfolk, automaton, both sexes):
  `tools/blender/heads/` on the digital clay `tools/blender/mm_clay.py`, written as `assets/models/heads/<name>.mmh` plus the painted faces
  `head_paint.dds` (texture unit **26**; `v_uv.x >= 2` marks a carved head and names its layer). `game/content/carved_head.*` puts them on the body
  (`hasCarvedHead`), welds the neck to the skin, cuts hair under hats and binds the living face: eyelids are own shells, the lips are cut open, each vertex
  carries its share of the jaw. The heads are carved after frontal pictures, so `HeadDepth` (carved_head.cpp) moves the face forward and the skull back at load; what sits on the head goes along through `deepenHeadgear`.
  `head_paint.dds` holds one mirrored half per face and must be clamped at its edge (`GpuTexture::clampToEdge`): repeating it draws a dark line down the middle of distant faces.
  `hair_tousled` is a CC0 model by another author (`heads/sources/README.md`, `imported_hair.py`): up close its own surface is drawn, farther levels are cast from clay. Take only files whose own header and source page both say CC0.
  The older MakeHuman/sculpted heads, face sliders, `face_paint.dds` and strip hair below are only the fallback when an `.mmh` is missing.
  Judge faces next to the sheet in frontal view: `--studio --nackt --turnaround --showcase 15 --look elf-w --camera 0,4,0.8` (names `{mensch,elf,zwerg}-{w,m}`,
  `ratte[-w]`, `automat[-w]`, plus `/BOB` for a hairstyle or beard). Elves and dwarves share the human body (`hasHumanBody`, `speciesFigure`).
- All five races stand on the same MakeHuman body (`speciesFigure`), so clothes and class sets fit everyone. Ratfolk are drawn as fur
  (`paintFur`, shaders_mesh.hpp; bare hands and feet in vertex byte r) and get tail and claws, automatons get rigid brass plates over the drawn-in rubber body:
  `assets/models/bodies/{ratfolk,automaton}_{m,f}.mmh` from `tools/blender/bodies/races.py` (panels in `plates.py`), placed by `game/content/carved_body.*`, which
  moves every vertex with the nearest skin of its bone. Rebuild them after every change of `human.mhc` (steps in races.py), or the plates stand off the arms. Any race in any class outfit:
  `--volk ratte|automat-w|zwerg-m|... --showcase <0..9> [--set ...]`. The base underwear is a sports top and shorts for women, plain short trunks for men (`tools/bake_underwear.py`). Automatons have smooth dome heads with narrow glowing eyes.
- Default look is art style H "Handgemalt" (`handPaintedStyle`, art_style.cpp): bodies, armour, clothes, weapons and plants are painted alike: smooth
  rounded forms, soft light steps, painted metal, light edges and dark creases instead of photo detail. `handPainted()`, `shadePainted`, `brushTone`
  and `paintedSky` live in glsl.hpp, `tellMaterialsApart` (shaders_mesh.hpp) gives lacquer a cool band, leather a warm shine and cloth a soft glow of its dye, `readableDark` keeps black gear above pure black, `paintMaterial` (materials 0 to 3) in shaders_mesh.hpp; `shade()` switches on its own, so vegetation
  follows. Buildings and PBR props keep PBR light but wear painted textures (`tools/mmworld/brushwork.py`, recipes in `textures.py`), softened relief, a district wall colour
  (`wallTintOf`, weather.cpp) and light edges (`paintedEdge`, shaders_post.hpp). Heroes and enemies carry `Standing` / `PBR_FOE` for their rim (`figureRim`, `OWN_RIM` / `HERO_RIM` / `FOE_RIM`), townsfolk are `Calm`. Do not lower the triangle budgets of the outfits, automatic reduction tears them. Class hair is `hair_lowpoly.py`
  (`hair_choppy`, `hair_bob`, `hair_tied`: solid faceted locks without strips; `hair_bob` is the layered cut of the body reference
  `docs/concept/koerper_gesicht_referenz.png`, which is the target for the female base body, face and hair; brows are solid shapes, `paintedBrow`); under hats the strip hair stays, drawn as solid locks (`chunkyLock`).
- Close-up life of painted figures is in `engine/render/living_detail.hpp`: hair strands and their sheen, pores, skin gloss, lip creases, brows of single hairs, iris fibres. Everything fades by pixel size (`stillSeen`); the relief of clothes fades from `FINE_PIXEL` to
  `COARSE_PIXEL` (shaders_mesh.hpp), which must lie beyond the usual camera distance (about 3 to 5 mm per pixel) or figures look plain in the game. Carved hair and beards carry their strands in the UVs (metres across and along):
  after carving hair run `python3 -I tools/comb_carved_hair.py` (numpy, scipy, 5 s), or it stays without strands.
- Proportions follow real people, a little heroic (head about 1/8 of the height without hair, arms about 0.33): `HEAD_SCALE`, `ARM_LENGTH` in `bodies/human.py`, hands apart from the arms (`HAND_LENGTH_*`, humanbody.cpp). The user found big heads (bobble heads) and short,
  ballooned arms wrong; hair and hats already widen the head by 12 to 170 %, so judge a head without them. Measure limbs against the height before changing them.
- Heads are carried upright: seen from the side the ear stands above the shoulder joint (the user's wish). `UPRIGHT_NECK_*` (humanbody.cpp) moves neck and head back, the standing clips keep the chest straight (`torso(spine, chest, ...)` in `anims/action/idle_*.py`: lean from the spine,
  chest near 0). Check with `mm_charview --archetype 6 --naked --motion 0,0,90,0,0.5`.
- Whoever stands still stands on nearly straight legs, or it looks like sitting (the user's wish): `STANDING_LEG_REACH`, `STANDING_HIP_EASE` (character.cpp) and `STANDING_KNEE_EASES_FROM` (`solveLeg`) let the knee straighten; moving and flying bodies keep
  the softer limits against snapping knees. In the idle clips the feet stand under the hips and the pelvis is tucked (pitch about -0.05).
- Headgear can be hidden (Escape menu "KOPFBEDECKUNG", look page, saved as `headwearShown`; `--ohne-kopfbedeckung` headless): `Game::heroLook` takes it off the shown look only, equipment and legendary set stay.
- Headgear sits tight (`game/content/headgear_fit.*`, tested): hats, hoods and helmets are pulled in round the carved skull (`tightenedOnto`, never wider than modelled, at most 20 % narrower), hair is pressed under them and not drawn where it would stick out
  (`tuckHairUnder`), elf ears vanish under a hood, the ears of ratfolk stay visible on purpose (the user's wish). The face is pressed flat behind half masks and helmets (`pressFaceBehind`). A closed helmet (`closesTheFace`) takes the place of the head: scaled evenly to about the size of the bare head (`inPlaceOfTheHead`; never per axis, round parts would turn oval), and whatever of face or whiskers would poke through is not drawn (`hideHeadUnder`), a beard not at all.
  Steam parts of closed helms (cog hinges, guarded eye slits, filters, hoses, dials, valves, neck rings) come from `tools/blender/armour/helm_fittings.py` (`Fittings` on any `at(angle, height)`): give every helm its own choice of them.
  Closed helms must not share one face (the user's wish): each has a type of its own from `armour/face_helms.py` (great helm, prow, barred, leaf, welder, bucket, oni) or its own shapes in `relic_heads.py`; the gas mask face below is only one of them.
  Closed helms are meant to look heavy and steampunk (the user's wish): `heavy_helm.py` (`HeavyHelm` = a face beaten out of thick plate, `heavy_face` = what all share, `HeavyParts` = mouth fan, drums with looping hoses, lamp, sight, elbow pipes,
  crown band). Crown band and ear plates are enamelled in the second colour of the set (`ENAMEL`). `height()` turns drawing heights into the real head (slits at the eyes, filter at the mouth); the rim ends a finger's breadth below the chin. A helmet never lies against the neck and no chest piece rises to meet it (the user found the closed collar bowl weird): the Bollwerk's helms carry a `throat_guard`, lames that hang from the rim and flare
  away from the neck, with some skin left below them. Give every helm its own guard (number of lames, drop, `edge`). `hideNapeUnder` drops nape skin that would poke through. Judge the fit from head height and all sides (`--camera 0|50|90|180,22,3.2`), men and women.
  A closed helm keeps its modelled depth (no `deepenHeadgear`, which would pull the mouth into a snout). Stay below 32000 triangles.
  Helmets and plate armour must be neither round domes nor built from basic shapes (the user's wish). A closed helm is folded out of flat faces (`FACES`, `FOLDS` in `heavy_helm.py`) and carries bevelled plates at the sides and back (`forged_plate`, `back_plates`; `PLATED = False` leaves them out).
  Women's heavy helms are open, like the rest of their armour (the user's wish): `armour/open_helms.py` (`Forged` = the folded shape, `OpenParts` = `skull` plates with ribs, a two-layered `brow`, hinged `cheeks`, `nape` lames, crests; one design of its own per helm) writes
  `<collection>_bollwerk_open`, `helm_great_open` and `helm_knight_open`; `wearsOpenHelm` (class_sets.cpp) chooses them and lets `hair_bob` fall out below the rim. Open headgear is deepened with the skull at load, so model it slim.
  Body armour follows the same rule through `outfits/set_kit.py`: `fields` beats raised, chamfered fields out of any plate grid, `chevrons` / `mirrored_cells` lay them out, `lamed_gauntlet` folds the forearm guard, `shoe_shapes(sabaton=True)` lays keeled lames over the foot (whenever `toe_cap` is metal),
  pauldrons fold along `FOLDS`. A new plate gets fields or a drawing on it, never a smooth shell.
  A man's heavy armour is full plate, hardly any shirt (the user's wish): chest and back plate meet at the flanks, `shoulder_yoke` covers the shoulder line up to the base of the neck, `lamed_tube` closes upper arms, thighs and calves all round; leather shows only at the joints and hands. Women keep the open cut.
  All sets show armour rather than the garment below it (the user's wish): men of the lighter classes wear `coat_armour` (breast, back, upper arms) and `thigh_plates` over the coat. Women's armour is ornate and shaped like a corset with as much skin as before: `bodice` with an open neckline
  (its lining ends at `TOP_NECKLINE`), `back_armour`, `waist_armour` (flank plates, filigree over the bare belly), `hip_armour` over the shorts, `thigh_armour` (cuffs and buckled straps), all in `set_heroine.py`.
  Half masks (`face_mask`, relic_heads.py) cross the bridge of the nose with their upper edge and end just below the chin; after moving the face check them from the front (`--yaws 0,-90,0,-90 --zoom 1.38,1.72`).
  Goggles, circlets and respirators keep their size. Townsfolk have a fit of their own (`fitHeadgear`, civil_model.cpp).
- Heroes stand `HERO_GROWTH` taller than townsfolk of the same build (`Appearance::heroicScale`, class figures and the own hero; doors are 2.35 m high); the camera pivot grows along.
- Class sets: the target for races and classes is `docs/concept/rassen_klassen_uebersicht.png`. The eight class figures wear the hand-modelled sets
  `IT_MARKSMAN_*`, `IT_BULWARK_*`, `IT_MEDIC_*`, `IT_SHADE_*` (coat, trousers, boots, pauldrons), exported for both bodies by
  `tools/blender/outfits/set_classes.py` (`MM_PIECES=klinge.coat,...`, about 10 s per piece; patterns in `set_schuetze.py`, parts in `set_kit.py`).
  `isModelledSetItem` makes their garment replace every sculpted part of the slot, shoulders included. LOD 1 and 2 are reduced from LOD 0.
  Every race can wear them.
  Women's class armour of every set has an open cut (`outfits/set_heroine.py`): an armoured top that ends below the bust (`armoured_top`, the `bodice` on it), a belt low on the hips over short trousers, bare midriff, upper arms and thighs,
  long gloves, leggings that end above the knee. Skin shows directly beside the plate (no undershirt, and no thin shoulder straps: the user does not want them, they look like a bra); the `lining` stays hidden behind the plate and closes it. Chest plates lie close to the body (`chest_trunk`: distances x `CLOSE_FIT`), standing off they
  make the bust look huge. Nothing that needs cloth below it may sit on belly, elbow or bare thigh (ask `wears_open_cut`). The painted underwear vanishes half by half under a worn top or trousers (`SlotMaterial::hideTop`, `hideShorts`; `underwearHidden`, shaders_mesh.hpp).
  Townsfolk keep their own patterns (`civil_kit.py`). Pauldrons carry an `inlay` field with a rim.
  Under a hood the flat `hair_combed_back` shows, under a hat `hair_cropped` replaces it and the curls (`hairUnderHeadwear`, carved_head.cpp).
  The underwear is baked on the looks `mensch-w` / `mensch-m` (`bake_underwear.py`); its edge band is only simplified in the farthest LOD, or the edges turn wavy.
  Ratfolk and automatons wear only the shaft of a boot (`leaveFeetBare`, characters.cpp), headgear grows with the ratfolk's head (`RAT_HEADGEAR`). Painted gear gets
  its tooled relief, grime, worn edges and darker legs in `paintMaterial` / `paintTooling` (shaders_mesh.hpp). The relief of the photo-scanned cloth, leather and metal (`assets/textures/manifest.json`, CC0) also bends the light on painted gear (`paintTooling`, fades out with distance). Compare with the sheet from a distance
  (`--camera 8,4,5`, `--gezogen` puts the weapons in the hands); close cameras distort. `messing_cleaver` is the Klinge's curved dagger (weapons keep the `messing_` prefix like the other sets).
- Three more sets per class follow `docs/concept/set_{kupfer,koenigsgold,nachtstahl}.png` (`outfits/set_themes.py`, `MM_PIECES=nacht.klinge.coat,...`; assets
  `{kupfer,koenig,nacht}_<class>_<piece>_{m,f}`, items `IT_{COPPER,ROYAL,NIGHT}_*`). `game/content/class_sets.*` holds their palette, headgear and
  `wearClassSet`; pieces bring their own colours (`classSetColour`) unless the player recolours them.
  Worn with a set top, weapons take the set's shape (`weapons/<prefix>_<name>.mmm`, `tools/blender/weapons/set_weapons.py`). Look at them with `--set kupfer|koenigsgold|nachtstahl|rubinglut`.
  The fourth set Rubinglut (`docs/concept/set_rubinglut.png`, `outfits/set_rubin.py`, `MM_PIECES=klinge.coat,trousers,...`, assets `rubin_*`, items `IT_RUBY_*`) is sleeveless and is the only one with a row of its
  own for the Ronin (`weapons/rubin_katana.py`); trousers and boots are shared by all classes. Item ids of the sets are not contiguous: go through `setPieceOf` / `itemOf` (class_sets.cpp).
  The fifth set Herzbrecher (`outfits/set_herzbrecher.py`, `MM_PIECES=klinge.coat,trousers,...`, `MM_GENDERS=m|f`, assets and weapons `herz_*`, items `IT_HEART_*`, `--set herzbrecher`) wears its armour on bare skin, for the Ronin too: open coats and
  harnesses over a bare chest for men, a shaped `bustier` and short trousers for women, each with a cut of their own. Its tools are in `outfits/skin_wear.py`: `Strap` (a band in any plane round the body), `Opening`, `Edge`, `ink` (tattoos), `fur`.
  A man wearing it shows fully trained muscles whatever his sliders say (`shownMuscle`, appearance.cpp; `PAINTED_TRAINED_MUSCLE`, shaders_mesh.hpp). Straps need about 5 mm of lift or the skin of a moving body swallows them.
  Glow colours darker than 0.65 keep their hue in the core instead of burning out to white (`whiteCore`, shaders_mesh.hpp).
- Lions, bulls, skulls and feathers on armour are cast from CC0 sculptures (`tools/blender/castings/README.md`, cut down by `take_castings.py`): `casting` (`mm_castings.py`) places one, `outfits/cast_badges.py` puts it on shoulder caps, belts and chests (`SHOULDER_BADGES` in
  `set_themes.py` and `relic_sets.py`). One animal per set: bull = Bollwerk's own and Schmiedefuerst, lion = Koenigsgold, Erzbischof, Uhrwerkmonarch, skull = Nachtstahl and Finsternis. A casting has fine detail, so one or two per figure are enough. `mm_charview --set <name>` shows class sets.
- Beards (`tools/blender/hair/beard_styles.py`: short, groomed, full, goatee) are short strips rooted in the real face; export it first with
  `mm_charview --archetype 6 --naked --body-obj build/outfit_reference/face_m.obj` (archetype 4 for `face_f.obj`; the `.head` file holds the
  `headPoint` mapping). The skin's beard shadow fills the gaps (`GROWN_BEARD_COVERAGE`, shaders_mesh.hpp).
- The heavy cuirass is closed by `gorget_yoke` and `gorget_collar` (`armour/gorget_heavy.py`), authored on an unrolled height scale
  that `ontoYoke` (armour_heavy.cpp) domes from the breastplate's upper ring to the neck and keeps clear of the skin. The standing
  spike plates beside the neck (`pauldron_guard`) are bound to the collarbone so a raised arm does not push them into the head.
- Skinned garments (class clothing) are hand-modelled on the bind-pose MakeHuman body in `tools/blender/outfits/<name>.py`
  (`mm_garment.py`) and written as `assets/models/outfits/<name>.mmm` (mesh with LODs, material roles) plus `<name>.mmb`
  (per vertex and LOD: up to 4 body vertices with weights, lift along the body normal, slide, optional anchor bone).
  `garment_asset.cpp` (`GARMENTS`: item, fit, asset) loads them; `garmentFor` refuses an asset whose body vertex count
  differs from the loaded body. On the sculpt path (the default) `dressOutfit` still sculpts the item but marks its cloth
  layers `proxy` (`StandIns`), `buildCharacter` fits the garment to the fitted body per LOD (`fitGarment`), culls the
  skin under it and appends it to the slot meshes, so tests that probe the top must read the fitted mesh when
  `Sculptor::garments[slot]` is set. The `.glb` garments under the same folder (`town_garments.py`, the class scripts' `--glb` mode, `mm_garment_glb.py`)
  are only used by the old figures behind `--glb-figuren` (`resolveGarmentGlb`, `customGarmentGlbPaths`).
- The Klinge's scarf (`outfits/scarf.py`, used by `klinge_leathers.py` and `klinge_bustier.py`) is a cowl that falls down the body from the
  neck plus two rolled turns; its start line climbs over the shoulder muscle. Neck skin under a garment is only culled when it is also hidden
  from above (`OPEN_COLLAR_VIEW_SLOPE`, characters.cpp).
- Townsfolk are modular (docs/ZIVILKLEIDUNG.md): data in `assets/appearance/*.json` (`civil_defs`, `npc_appearance.*`:
  district, role, night and world phase pick preset, colours, hair and head; identity depends only on seed, home district
  and named override). `game/content/civil_model.*` builds body, head, hair, beard and one mesh per garment per species x sex;
  `game/civilian_view.*` uploads them before `MeshPool::upload()` and draws each NPC as separate instances (guards keep
  sculpted armour). There is no disk cache: the kit is rebuilt at every start. `--showcase zivil`, `--zivil`, `--lage` show them.
- Human bodies are sculpted by hand on the MakeHuman mesh (same topology, so UVs, weights, sliders and face stay valid):
  `tools/blender/bodies/human.py` applies brush strokes from `tools/blender/mm_sculpt.py` (inflate, grab, limb/torso
  cross-section scaling, relax; authored for the left side, mirrored) to reference bodies exported with only the
  skeleton proportions (`--proportions`), and writes `assets/models/bodies/human.mhc` (offsets per render vertex plus
  shoulder inset and arm length per gender; preferred over `assets/human/concept_fit.mhc`, `MM_HUMAN_BODY_SHAPE`
  overrides, `humanBodyShapePath`) and `human_{female,male}.blend` (reference and concept shape keys). The anatomy comes from two CC0 bodies
  (`bodies/sources/README.md`): `borrow_form` (`borrowed_form.py`) lays our skin onto their surface, head, hands and feet stay ours; then the strokes in
  `human.py` add muscle and an hourglass. Men get flat chest plates (`flat_chest`, `pectoral_plates`), women one round form that faces forward (`round_bust`). The seat is laid onto a measured side outline (`WOMANS_SEAT`, `MANS_SEAT`: height, depth): one curve out of the
  small of the back, fullest low down, round into the thigh; never just inflate it, that makes a shelf. After any change of the bodies refit every garment
  (`outfits/civil_reference.py <mm_charview>`, then all `outfits/set_*.py`, `relic_sets.py`, `civil_*.py`; about 10 min on 6 cores), or thighs poke through the coats. The trapezius
  and deltoid strokes in `shoulders()` set the shoulder line for both genders. The muscle relief is hand-laid too: `tools/blender/bodies/muscles.py` places strokes on
  the bind skin and writes `assets/models/bodies/human_muscles.json` (`tools/blender/mm_relief.py`). Judge against
  the concept sheet and the masks, then rebake underwear and muscle relief (assets/human/README.md). Body tests only
  guard validity: placeholder plates and modelled pieces may sink a few millimetres into a reshaped body
  (`BODY_SINK_TOLERANCE`, `PLACEHOLDER_PLATE_SINK`, at most 1 % of a piece's vertices); refit the armour, not the body.

## Quality gate

`tools/check.sh` is the single definition of "green": warning-free build with `-Werror`, unit tests,
and a **render smoke test** (5 headless frames on the GPU: every shader is compiled and linked by the
real driver, `[GL FEHLER]` debug output fails the check). Run it before claiming anything works.

**Agents use `tools/check.sh --static`** (no GPU, ~1 min warm, safe in many worktrees at once):
-Werror build, unit tests, then
- **cppcheck** (`warning,performance,portability`, C++20) on engine/game/tools/tests. Only findings
  not in `tools/cppcheck-baseline.txt` fail (keyed file:id:message, no line numbers). Fix new ones, or
  mark an intentional case with `// cppcheck-suppress <id>` on the line above. After fixing baseline
  entries refresh it: `MM_CPPCHECK_BASELINE=1 tools/check.sh --static`.
- **shaders on llvmpipe**: `mmairpg --dump-shaders <dir>` (potato; ultra + `--simulate boss --showcase
  all`) builds every program on Mesa's CPU renderer (refuses anything but llvmpipe) and writes each
  stage as passed to `glShaderSource` (env `MM_DUMP_SHADERS`, engine/gfx/shader.cpp). A Mesa compile/link
  error fails; then glslangValidator re-checks every program as GLSL 4.50 with its stages linked (`-l`:
  vertex/fragment interface mismatches); errors and warnings fail (`MM_GLSL_WARN_IGNORE` = regex to
  tolerate). Coverage: each run must dump >= the `make_unique<Shader>(` + `Shader member;` count in the
  source; a program built only later/conditionally fails it (build it while loading, or add a run).
- Missing cppcheck/glslangValidator (`~/.local/bin`), GLFW or a display print `skip:`; say so.
  It proves GLSL compiles and links, not that frames look right: end reports with a playtest checklist.

- GPU selection: `tools/gpu-env.sh` (sourced by the scripts). On WSL2 it selects Mesa's d3d12 driver
  and the NVIDIA adapter; without it Mesa uses llvmpipe or the integrated GPU. Run the client by hand
  with `. tools/gpu-env.sh && ./build-check/mmairpg ...`. `MM_GPU=software` forces llvmpipe.
- Without GLFW dev files the client can't link; check.sh then compile-checks client sources with
  `-fsyntax-only` against a fetched `glfw3.h` (no link, no render). Without a display the smoke
  test is skipped. Either case means rendering is unverified - say so.
- A Stop hook (`.claude/hooks/check-on-stop.sh`) runs `check.sh --static` automatically when C++/CMake files
  differ from HEAD and makes you continue if it's red. It only blocks again after you change
  something, so if you can't fix it, stop and say so plainly. Never call it "done" while red.
- The smoke test proves shaders compile, not that the image is right. After renderer/shader changes,
  look at frames: `/screenshot` skill or `tools/screenshots.sh <dir>` (5 fixed scenes + GPU pass
  timings), comparing before/after. GPU timings via the D3D12 translation layer are indicative only.
- Performance: `tools/bench.sh` (presets x scenes, GPU ms). Minimum spec is an **RTX 2060** at the
  lowest preset (1080p, 60 fps). Proxy on the dev box: `MM_BENCH_SIZE=1920x1080 tools/bench.sh potato`
  on the RTX 4070 Super <= ~7 ms GPU (the 4070 Super is roughly 2.4x a 2060). Optimize on the GPU
  rather than the CPU: per-frame work belongs in shaders/compute (GPU-driven culling, skinning, MDI);
  the CPU budget (sim, networking) is the scarce one. Check the bench after renderer changes.
- Materials: recipes in game/content/materials.cpp are baked by mm_texbake; inspect them with
  `build-check/mm_texbake --out <dir> --preview` (PNG previews) before judging them in-game.

- Playable folder: `tools/package.ps1` builds `dist/Aetherhaven/Aetherhaven.exe` (`MM_PORTABLE`: static runtime, assets beside the exe, no `.blend`; the 2048 px scans of `build/assets/textures` replace the committed 512 px ones); not committed. A new path define must use `MM_ASSETS` in CMakeLists.txt.

## Layout and boundaries

- `mm_core` (engine/core, terrain/heightfield, render/mesh|texgen, anim, net) and `mm_game_logic`
  (game/content, game/sim) **must not depend on OpenGL/GLFW**: they are shared by tests and the
  future server. Anything simulation-related belongs here so it can be tested.
- `mm_gfx` + `game/game.cpp`, `game/main.cpp` form the client. New .cpp files must be added to the
  matching target in CMakeLists.txt (check.sh's client syntax pass reads the file lists from there).
- Shaders are GLSL strings inside C++ headers (`engine/render/glsl.hpp`, `shaders_*.hpp`,
  `Heightfield::glsl()`). The C++ compiler does not check them; GLSL errors only show at runtime.

## Invariants that tests can't catch (keep them in sync by hand)

1. **Height function:** `Heightfield::height` (C++) and `Heightfield::glsl()` must stay bit-for-bit
   equivalent; physics, placement and foot IK use the CPU version, terrain and grass use the GPU one.
2. **Frame UBO:** `Renderer::FrameUbo` in renderer.hpp mirrors `layout(std140) uniform Frame` in
   glsl.hpp: same order, vec4/mat4 granularity, std140 padding.
3. **Binding points** (UBO/SSBO/texture units) are hard-coded in shaders and C++; grep both sides.
   PBR draws (engine/render/renderer_pbr.cpp, shaders_pbr.hpp, shaders_cull.hpp): SSBO 12 instances (64 bytes,
   `PbrInstanceGpu`), SSBO 11 extras (dyes + last frame's model rows for motion vectors), vertex attribute 8 =
   instance number (divisor 1); occlusion compute scratch SSBO 0-3. LOD dithering: `lod_fade.hpp` mirrors
   `fadedAway` in the shader.
   Bounced light (engine/world/bounce_bake.*, engine/render/bounce_field.*, `glsl::BOUNCE`): texture units 28 ground,
   29 sky, 30 sun slices, 31 lamps; extent, height, layer and slice counts are mirrored in GLSL. Background jobs read
   `authoredMap_.collision`: change it only while `bounceField().release()` returns true (it never waits; ask again next frame), then `forgetAround` the place; `setWorld(nullptr, ...)` before replacing it.
   Static world draws carry their building in `boneBase` as `-2 - building` (house tone in `weatherTown`).
   Lamp shadows (engine/render/lamp_shadow.hpp, `lampShadow` in glsl.hpp): texture unit **32**, the nearest lamps cast (`RenderSettings::lampShadows`), the slot travels in `g_lights[..].w`.
   Swinging hems: `DynamicInstance::flowing` puts one hem matrix in front of the bone palette, `paletteStart` marks it with a quarter; `hangsFree` in shaders_mesh.hpp picks the cloth.
   Gaslight (engine/render/gaslight.*, shaders_gaslight.hpp, `glsl::CLUSTERS`): SSBO 6 static lights,
   7 cluster lists, 8 visible lights, 9 steam particles; compute scratch SSBO 0 (dynamic lights) and
   image unit 0 (haze); texture unit 15 haze volume. `pointLights()` / `applyWetness()` call sites are
   marked `// GASLIGHT` (terrain, grass, vegetation, DYNAMIC_FS, water): a new lit shader needs one too.
4. **Determinism:** world generation, placement and sim are pure functions of the seed (`mm::Rng`,
   `hash2`), never `rand()` or time. Tests rely on this; so will networking.
5. **Depth conventions:** camera passes use reverse-Z with an infinite far plane (1 = near, 0 = far,
   `DepthFunc(GREATER)`, clear to 0); shadow cascades use ordinary depth (`LESS`, clear to 1).

## Code style

- **No comments.** Make the code explain itself: descriptive names, small functions, named constants
  instead of magic numbers, early returns instead of deep nesting. If a block needs a comment, extract it
  into a function whose name says what it does.
- Only exceptions are machine-read markers: `// cppcheck-suppress <id>` and the `// GASLIGHT` call-site
  tags (invariant 3). No banner/section comments, no commented-out code, no TODO notes in code.
- When you touch existing code, remove the comments in the lines you change and let the code carry it.
- Readability over cleverness: plain control flow, one responsibility per function, no abbreviations
  beyond the established ones (`ubo`, `ssbo`, `lod`, `npc`).

## Conventions

- Code and identifiers in English; user-facing strings, CLI help, README and test names
  in German (ASCII transliteration: "ae/oe/ue", as in the existing tests).
- Tests: `tests/test.hpp` mini framework – `TEST("…") { CHECK(…); CHECK_EQ(a,b); CHECK_NEAR(a,b,eps); }`,
  registered automatically; put them in test_core / test_engine / test_game by layer.
- No single frame may stall: long searches run over several ticks (`OpenWaySearch`, `NODES_SEARCHED_PER_TICK` in npc.cpp), long work goes to `JobSystem::runBackground` (half of the workers, low priority) and nobody waits for it.
  `parallelFor` waits behind everything queued with `JobSystem::run`, so file reads and other work without a deadline in the running game belong into `runBackground`. Many models at once go through `PbrAssetBank::preloadGlbs` / `stock` (read in parallel), never one by one.
  Shaders compile in the background: `Shader` reports errors on first use or in `Shader::proveAll()` (end of loading), so create them early and use them late.
  `--bildzeiten <csv>` writes the time of every frame and pass: look for spikes there, not at the average.
  Models a fight may need are loaded with the map (`preloadEventModels`, `openStreetGoods`, `prepareDistrictModels`), never on first sight; `MeshPool` keeps spare room so a late piece does not upload everything again.
- Hot paths: no per-frame heap allocations in the renderer; prefer GPU-driven paths (compute
  culling, MDI) over more CPU draw calls. When changing performance-relevant code, state the expected
  effect, and measure with `--profile` where a GPU is available.
- Commits: English, imperative subject, body explaining why. Work on a feature branch; the default
  branch is `master`. Open PRs, don't merge without the user.

## Gameplay code

- Dungeon runs live in `game/sim/dungeon.*` (layout, `Ground`) and `game/sim/instance.cpp` (WorldSim's
  instance half: party AI, packs, boss, telegraphs, keystone). Anything spawning actors may reallocate
  `actors_`: never hold `Actor&` across a spawn (index loops, re-`find()` by id).
- The Undercity works are **buried** (terrain above every ceiling; only the lift headframe is in the open
  world), so `Ground.dungeon` is set only while a run is active. `game/dungeon_view.cpp` merges the static
  props into one mesh per material batch at load (`buildDungeonView`); only braziers, seal and floor seal
  are per-frame instances. DYNAMIC_FS types 5-8 shade it (negative seed = interior: no sun, emissive only).
  `DungeonLayout::lights` / `vents` list the light-emitting props and steam vents for lights/particles.
  Optional photo scans (`scan_undercity_*`, `game::UndercityLayer`) bind to texture units **21-23** and replace
  the procedural masonry/metal of types 5/6 (`u_uLayers` = 0 without them).
- Weather is a pure function of map and session time (`game/content/weather.*`, `--wetter klar|regen|nebel`): `u_weather.x` = wet ground, `u_wallTint.w` = falling rain. Dust, scorch marks, birds, chimney smoke, window light on the street, spores and thrown bodies are client pictures only (`game/atmosphere.cpp`); the sim never reads them.
- Townsfolk: `game/sim/nav.*` (NavGraph over `CityNav`, A*, funnel, ORCA, SpatialHash; `makeTestTown`
  for tests only), `game/sim/npc.*` (NpcSim: roles, schedule utility AI, perception, barks, `NpcMind`
  hook), `game/sim/npc_anim.*` (pose; `npcStepLength` is shared by sim and animator so feet do not
  slide - change both together), client view `game/crowd.*` + `game/content/model_cache.*`. NpcSim is
  deterministic: no `rand()`, time or unordered iteration; parallel phases (perceive, move) may only
  write their own NPC and read the per-tick snapshot. AI LOD is by distance to the nearest player
  (`nearRadius`/`midRadius`). Guards fight through `WorldSim::addExternal` actors (`Actor::external`).
  Crowd models must be added before `MeshPool::upload()` (the pool is static after that).
- Bodies of townsfolk: `npc_body.*` lays the heroes' keyed idle, walk and run clips (men and women) under the postures of `npc_anim.cpp`, with tempo, swing, lean and mirroring per seed; the feet stay with `npcStepLength`. Who stands about changes between
  `CivilStance`s (hand on hip, arms crossed, hands clasped ...), hands placed by `reachWithArm`. Look at them with `--studio --showcase zivil --zivil <seed>,4 [--zivil-tempo 1.4]`.
- A two-handed sword has a guard of its own (`SwordGuard`, character.cpp: before the body, at the shoulder while running); `keepBothHandsOnHilt` brings the left hand back onto the hilt on the real body.
- Class abilities: definitions in `assets/abilities/*.json` (loaded into `SkillDef`, `MotionDef` curve, `AbilityMarker` timeline, `CancelRules`, `ZoneDef`), run by
  `game/sim/ability_run.cpp` in 1/120 s slices (same way and effect time at every frame rate), poses per `AbilityId` in `skill_anim.cpp` (in place: only the
  sim moves the body). All effects hang on markers (`CombatEvent::AbilityMark`): the picture is a pure function (`game/content/ability_effects.*`) of marker and
  age, drawn as instanced shapes by `EFFECT_VS/FS` (`engine/render/shaders_effects.hpp`; kinds shared with `EffectKind`, effect_shape.hpp). Targets:
  `docs/concept/faehigkeiten_*.png`; compare with `--studio --bildfolge --showcase <n> --camera 0,10,20`, live with `--faehigkeiten-debug`.
  `combat_net.*` = authoritative server, predicting client, simulated link (no sockets). `predictPlayer` must not deal damage or spawn anything.
- Basic attacks: every class has a plain form and one per path (`assets/abilities/attacks.json`; the path with most nodes decides, `attackFormOf`, `CharacterState::attackForm`). Always ask `basicAttack(style, form)`. A step names an `AttackMove`, a full-body figure of
  three keys per joint (wind-up, blow, follow-through) in `game/sim/attack_moves.cpp`; `rightWrist` / `leftWrist` lay the weapon out along the arm at the blow, `swingStretch` draws arm and body long for a few frames (own hero only, `smearHero`), `carryBlowOver` (character.cpp) keeps
  hips and feet smooth when a blow is chained or cut short. Triggers of a step run as a small ability of their own (`AttackStep::carrier`, slot `BASIC_SLOT`): client code must accept that slot (`namesAbility`, game.cpp). Sounds follow the move, not the step (`swingCue`).
  Look with `mm_charview --archetype <0|1|2|3|8> --lod 1 --angriff 35 --out <dir>`; tests `Klassen-Angriffe` (smoothness) and `Grundangriff der Pfade` (effects, damage balance).
- Dodge and flight per path: `assets/abilities/movement.json` -> `MoveForm` (`game/sim/move_forms.*`), chosen by the same `attackForm`. Always ask `WorldSim::movesOf(actor)` and `inDodgeBurst(state)` / `dodgeLength(state)`; `DODGE_*` constants describe the plain dodge only.
  Triggers of a dodge run as a carrier ability on `BASIC_SLOT`: `effect` when it starts, `strike` when the burst ends. Figures and flight postures are in `game/sim/move_poses.*` (`tumble` rolls the whole body, `airtime` drives the spiral), the coloured trail in `game/content/movement_trail.*`.
  Look with `mm_charview --archetype <0|1|2|3|8> --lod 1 --bewegungen 60 --out <dir>` and `--simulate flight --class <c> --entwicklung ...`; tests `Bewegung der Pfade`.
- Weighty blows: a marker's `"weight"` (`finisher`, `ultimate`; default quick) in `assets/abilities/*.json` marks the blow an ability builds up to (so far Finsternistanz and Sichelschlag). `game/sim/impact_show.hpp` is the pure, tested
  course (darkness and quiet before, picture freeze after), `game/impact_view.cpp` carries it out for the own hero, `gatherDarkness` (TONEMAP_FS) draws it, `Mixer::setSilence` hushes the sound.
  Only the picture stands still, the sim never does. The menu entry "KAMPFEFFEKTE" governs it ("aus" switches the darkness, silence and freeze off). A blow that hits nobody shows nothing. Hold the darkness with `--wuchtbild sammeln`.
- Fighting in flight: attacks, abilities and the dodge work in the air (not during an air drop's dive). `AbilityRun::aloft` = begun in flight: the body keeps its height, sinks by
  `AIR_ABILITY_SINK` or climbs with the jet (`burnSteam`, `settleInAir`); cuts reach `AIR_ATTACK_REACH` / `AIR_ABILITY_REACH` up and down, shots aim down (`climbTowards`), zones are
  set on the floor. Look at it with `--luftkampf`.
  Attacks from the air go at enemies below (`game/sim/air_combat.cpp`): `preyBelow` finds them, close fighters dive onto them (`swoop`, the blow waits until they arrive), shots and waves fly down the slope, zones land under the target, `CharacterState::aimDown` bends the body.
- The Ronin (fifth class, `assets/abilities/ronin.json`) fights at range with blade waves: every `strike`, `burst` or `wave` cue of an ability with `waveRange` and every basic step with
  `AttackStep::waveRange` hits up close and then sends piercing `Projectile`s with a `width` (`sendWaves`, `sendBasicWave`; bodies already cut are skipped, `WAVE_SHARE` of the damage),
  drawn by `appendBladeWave`. He collects breath (`Actor::breath`, 0 to `MAX_BREATH`; `BreathRule`: gain on completion, gain on the first parry,
  power per point for the cuts of the Himmelsiegel) and parries one attack in the Eisenruhe (`parries`, `fx.parryTime`; damage over time passes as `seeping` and does not use it up), answered through a base trigger (`warded` -> `strike`); `stanceWalk` lets the player walk during an ability, `charge` makes it wait in the wind-up while `PlayerInput::heldSkill` is down (`chargedSkill` = the ability at that charge), `hang` holds a leap at its top, `armor` (cue `armor`, `raiseArmor`) is the Susanoo: shield, haste and faster Energie for some seconds, drawn as a giant copy of the hero (`Game::addSpirit`, `SPIRIT_MATERIAL`). He wears the Schuetze's legendary armour (`wardrobeOf`, `ownsLooksFor`) with his
  own great katana. Armour is shared by weight: light = Klinge and Feldscher, medium = Schuetze and Ronin, heavy = Bollwerk (masks in `items.cpp`).
  Their own look is the Sichelkessel set (`IT_SICKLE_*`, `outfits/set_ronin.py`, `armour/helm_crescent.py`), which brings its colours along like the themed sets and stands in
  the Schuetze's row there (`classPieceOf`). `weapons/great_katana_scabbard.py` is modelled in the sword's frame; `attachScabbard` keeps it on the back. `--atem 0..3` shows breath.
  His base kit has no knockback (test). The three paths of every web are steam (`flow`: knockback, thrust, direction), heat (`ember`) and cold (`oath`: allies, slows, ice). `burn`/`burnTime` on a zone or trigger
  sets alight (`setAlight`, runs in the bleed fields; `burns` on an ability makes its wound fire in words and pictures). Zones `fire`, `ice` and `wall`: a wall stops hostile shots (`stoppedByWall`) and ordinary
  enemies (`holdBackAtWalls`; bosses, brutes and titans pass), `radius` = half its length. `abilityElement` / `zoneElement` choose fire or frost per path. Look at a path with `--ui entwicklung,<1-5> --entwicklung 0/3/0`.
  Steam mark (Dampfmal): `markTime` on an ability or the trigger effect `mark` marks a body (`fx.markTime`, `layMark`); it goes off (`mark_burst`) when the body dies or a blow in the armour
  detonates it (`markOrDetonate`, after 0.45 s). Bursts wait in `fallenMarks_`. `armor_dodge`, `armor_beat` (`every` seconds) and `armor_hit` fire while the spirit armour stands; the flag `full_circle` turns the flying blade into a ring.
  Further steam pieces: a `parries` ability with `charge` is held as a guard and answers when let go (`letGuardGo`); the zone `steam` stops hostile shots and pushes back who touches it; `charges` stores several uses
  (`skillCharges`, `spendSkill`, `Actor::drained`; never write `Actor::cooldown` for a use yourself); `tempo` runs the whole timeline faster (`hasten`), `travelTime` makes only the way last longer so that it can be steered (`prolongTravel`); `prelude` splits an ability in two presses (`openPrelude`, event `prelude`, the cooldown starts
  with the second press or when the window closes); `surge` adds cuts to a flurry, one per two bodies hit, by running the timeline back (`surgeOn`).
  Heat pieces: `setAlight` stokes a fire that already burns (`stokes`; zones only refresh it); effect `consume` eats the rest at once, doubled; `overheat` reddens a body (`fx.heatTime`, `SkillEffects::glow`, `PBR_HEAT_SHIFT`) and
  blows it up afterwards, dead or alive (`queueBlast`, `updateFallenBlasts`, event `overheated`). Zones grow with `growth` (`ZoneDef::reachAt`, never read `radius` alone); `rift` waits for `fuse` seconds and blasts once, stronger per
  burning body (`fuel`). `flight` fires along the way of a blade wave, `armor_end` when the spirit armour ends. Burning ground is `EffectKind::Magma` (glowing cracks between plates).
  Cold pieces (`game/sim/frost_sim.cpp`): `addFrost` counts points (`FROST_TO_FREEZE`), `freeze` holds the body (`heldInIce`; `steadfast` ones only slow down, a third point of frost bursts on them at once with `STEADFAST_SPLINTER_DAMAGE`), the next blow of an ability breaks the ice (`breaksIce`, `shatter`; an ability never breaks ice it
  made itself), splinters fly a tick later (`updateSplinters`). `stoodBy` = party and district defenders. Effects `frost`, `freeze`, `share_armor` (`fx.armorBy` = whose spirit), `relieve`, `decoy` (`Actor::decoy`, taunts, `decoy_end`; stat `swaps` = second press trades places);
  stat `shelter` lends parries (`fx.parryBy`); zones `stillness` (`holdStill` until `fuse`: enemies and hostile shots stand, `gathersInCracks` keeps every harm per attacker, `breakStillness` lets it out at once; the hero sheathes via `fx.sheatheTime`, picture and hush in `Game::watchStillness`) and `clones` (each clone sends blade waves of its own, drawn by `Game::addAirClones`), zone fields `frost`, `freeze` (at its end), `shatters`; trigger fields `charged` (heal grows with the charge) and `iced`.
  Frozen bodies and clones wear `ICE_MATERIAL` (DYNAMIC_FS) or `PBR_ICE`, frozen ground is `EffectKind::IceSheet`; all take their brightness from `iceLight()` (glsl.hpp, eye exposure on texture unit **27**).
  Look at a path in a real fight with `--simulate arena --selbstkampf --entwicklung 0/0/3`.
  What an evolved effect sounds like follows from what it does, not from its ability: `evolvedSound` / `blastNature` (sound_cues.hpp; steam, fire and frost for the Ronin, blood, light and technology for the Feldscher, lightning, nature and steam for the Klinge, quake, fire and holy for the Bollwerk, else the element of the class). A new effect or zone kind needs its row there.
  Schuetze pieces: motion `grapple` (`castHook` picks enemy, wall, roof or ground into `AbilityRun::hook`, `swingAcross` climbs to another level, `ProjectileModels::appendRope` draws it for everyone); zones `mine` and `airstrike` (`zoneBlast` raises `CombatEvent::Blast` with the radius in `damage` and the slot in `skill`, bombs fall at `bombPlace`); `falloff` thins a cone with distance; a charged shot carries `Projectile::charge/girth/pierces`.
  The 45 ranks of the Schuetze only add, never replace (electricity = the enemy hit, powder = the place, technology = who takes part). Their primitives live in `game/sim/ability_machines.cpp`: live ropes
  (`tether`, events `tether_beat` / `tether_end`), thrown bodies (`crash`, `toss`), bouncing and split shots (`bounces`, `prism`), hooks (`reels`, `skewers`), mines (`domino`, `crawl`, `shots`; `conducts` lets armed mines pass a chain on, `surge*` charges allies near it: `SkillEffects::surgeTime`, preview `--buffs ladung`) and zones
  `hauler`, `cage` (`game/sim/hook_drones.cpp`: a hauler answers each catch with `stage_end` in generation 1, so a trigger needs `depth` 1 to join in; both use `fenceStun`/`fenceDamage`; stat `anchors` with `PlayerInput::aimRise` holds the hook in the air), `wingman`, `lens`, `storm`, `golem`, `screen`, `charged` (`game/sim/thunder_field.cpp`: blows from inside raise `zone_strike`, stats `fenceStun`, `fenceDamage`; `collapses` allows a second press, `collapseField`, event `field_collapsed`; radius always from `chargedReach`), `winch` (`game/sim/rope_ride.cpp`: a taut rope to `AbilityZone::far`; the jump key boards it, `Actor::ride` carries the body, `Actor::ropePause` is each rider's own pause; stats `rideSpeed`, `rideRest`, `surgeHaste`, event `ride_end`; drawn by `ProjectileModels::appendWinch`, model `tools/blender/props/rope_winch.py`); event `passive` (raised every 0.5 s for every hero, `raisePassives`; keeps companion drones alive, a `wingman` with `damage` fires on its own), `layer` (a crawling drone, event `laid`), `spotter` (a drone above the hero, event `spotted`; its small `airstrike` zones are `heir`), stats `seeks` (a shot finds its own way, `Projectile::hunts`) and `beam`/`beamSeconds` (`burnBeam`, `AbilityRun::beaming`, drawn by `appendBeam`), effect `swarm` (pellets hunt on as `Projectile::hunts` drones, `huntOn`), stat `behind` (share of a strike that reaches bodies behind others), `dud` (an unexploded bomb: any shot or blast primes it through `igniteDuds` / `strikesDud`); `zone.solo` drops one great bomb on a full charge (`AbilityZone::solo`, drawn by `appendGreatBlast`); `blastJump` turns a shot aimed steeply down (`PlayerInput::aimsDown`) into a jump, events `riddled`, `blast_jump`, `crashed`; a zone with `heir` (or the golem with stat `legacy`) takes over what the bombs or mines can do. Trigger fields `later`, `full` (full charge only), `others`.
  Lightning between two points is `EffectKind::Bolt` (`appendBolt`, `game/content/current_effects.*`), drawn per frame by `Game::addCurrents`; the golem has its own body (`Companion::StormGolem`, `game/content/companion_bodies.*`, drawn by `Game::addGolem` through `EnemyView`; model `tools/blender/allies/storm_golem.py`, run with `MM_REFERENCE_BODY` like the enemies, own atlas in `assets/models/allies/golem/`; look at it with `--studio --gegner storm_golem`).
- Rifle aim: `SkillPose::scope` and every basic shot bring the scope to the aiming eye by arm IK (`gripBehindScope`, character.cpp; springed in `AnimDynamics::scope`), the left hand cups the fore-end
  (`PALM_UNDER_FORE_END`). `chestYaw` swings the barrel too, so it has to be about 0 at the moment of a shot: wind up before it, follow through after it. A chargeable pose keeps the legs free until `charge.at`.
- Damage paths on purpose (the user's decision): the Feldscher's blood and the Bollwerk's heat keep up with the damage classes; bots use what a rank adds through `evolvedHarmReach`. Compare all paths with `MM_SKILL_PROBE` after changing numbers.
- The Feldscher's paths are blood (0), holy (1) and technology (2), all in `game/sim/remedy_sim.cpp`. Blood: `drain`, `harvest` (`tearWound`: the rest of a bleed, doubled), `pact`, `blood_bond` (`carriedAlone`, never kills), `price` (`payPrice`, never below `LIFE_KEPT`), zone `blood`;
  life runs through `pourLife` to the most wounded (`mostWounded`). Holy: `grace` (`savedByGrace` inside `harm`; the trigger event `saved` answers a tick later, `updateSavedBodies`), `dazzle`, `overflow`, zones `sanctum` and `judgement` (`fuse`, `seeks`). Technology: `nanites`, `overclock`,
  zones `medic` (`flyMedic`, one patient per drone) and `coil` (`tickCoil`), `repels` on a ward. All healing of an ability goes through `mend` or `heal`, never write `hp` for a heal yourself.
  Pictures: `Element::Blood|Radiant|Tech` (`Radiant` is his own light, `Holy` belongs to the Bollwerk) (`ribbonEnergy`, `burstEnergy`), `EffectKind::Stream` (energy between two points; its height is a length, `up` the direction), `BloodPool`, `HolyGround`; flourishes carry their source in `CombatEvent::from`, height included. Shout ids end in `.blood`, `.holy`, `.tech` (`pathLine`).
  Coil and drone are `tools/blender/props/{tesla_coil,medic_drone}.py`. Look at a path with `--studio --bildfolge --showcase 2 --camera 0,10,20 --entwicklung 3/0/0` (or `0/3/0`, `0/0/3`).
- The Bollwerk (`assets/abilities/bollwerk.json`) shares the Ronin's rules: `breath` is his pressure (on screen "Druck", `breathWord`; its `power` also strengthens the Support cue), `charge` holds the
  Eiserne Bastion. His own pieces live in `game/sim/bulwark_sim.cpp`: stat `slam` = a body thrown by the ability (`hurl`, `fx.hurl`) crashes once into a wall or another body (`updateHurled`, event `slammed`,
  `BodyFlourish::Slammed`; pulls never crash); `store.share` / `store.most` = damage blocked while the shield is held (`holdPressure`) comes back in the first blow (`releasedPressure`); effects `melt` (takes more), `weaken` (deals
  less, both halved on `steadfast` ones), `bond` (`shareBurden`: the guardian takes a share behind his own guard, which fills his store) and `undying` (nobody falls below 1 health).
  A `burst` with `amount` gives back that share of what the guard has blocked since its last answer (`fx.blocked`, `withBlocked`; his holy path).
  His paths are seismic (`flow`, `Element::Quake`: dust, cracks that stay on the floor), heat (`ember`) and holy (`oath`, `Element::Holy`: pale gold light). A `wall` of his is `props/brass_wall.mmm`, lit from its seams. Look at a path with `--studio --bildfolge --showcase 1 --camera 0,10,20 --entwicklung 3/0/0`.
- The Klinge (`assets/abilities/klinge.json`, `game/sim/blade_sim.cpp`): notches (`fx.notches`, stat `notches`, `AttackStep::notches`; the 5th ruptures via `bladeMoments_`, event `ruptured`), cue `hunt` hops behind the next
  enemy (`huntNext`, stat `huntRange`), cue `reap` harvests notches. Paths of every web: `storm` (chains, charges, `flash`), `venom` (`fx.venom`: slow from `VENOM_LAMES`, weaker from `VENOM_WEAKENS`, breakdown at `VENOM_COLLAPSE`,
  events `collapsed` and `poison_death`, effects `venom` and `erupt`, zone `miasma`) and `steam` (`fx.pressure`: haste and damage per point, let out by effect `vent`). Never let `ruptured` lay notches, it would feed itself.
  `flash` may not hang on events in the middle of a blow. `abilityElement` and `blastNature` map the paths to lightning, nature and steam. HUD: pips in `action_bar.cpp` and `drawWounds` (`enemy_hud.cpp`).
- Larger-than-life picture of the player's own hero only (never bots, allies or enemies; `Game::dramatic`): `game/content/battle_drama.*` (pure, tested: which blow gets an accent,
  at most one per 0.8 s against flicker, brush strokes, limb smear) and `game/battle_view.cpp` (afterimages = copies of bones and instances with `AFTERIMAGE_MATERIAL`, shared with
  `AFTERIMAGE` in DYNAMIC_FS). Edge blur is drawn in `TONEMAP_FS` (no speed lines) from `Renderer::drama`. The Escape menu entry "KAMPFEFFEKTE" (voll, ruhig = no flashes, aus) is saved.
  `game/battle_motes.cpp` scatters the hero's particles (circles, slashes, blade waves, dashes, wind-ups, hits; capped by `MOST_MOTES`, fewer at "ruhig", none at "aus"); a `Spark` can be a streak (`stretch`) or a `glint`.
  The sim never reads any of it. Look at it with `--wuchtbild tempo`, `--effekte`, or a fight: `--simulate gegner --gegner junk_snatcher --selbstkampf --party-size 1 --sequence 90`.
- Calm fights (the user's decision): no black-and-white impact frames, and only a titan shakes the camera (`Game::tremble`, `shake_`): hits, abilities, explosions and hordes never do.
- Finding the own hero: `Standing::Own` gives only the player's hero a bright rim (`OWN_RIM`), `drawOwnHeroThroughOthers` (`VEILED_FS`) draws their outline over whatever stands more than 0.75 m in front of them, walls included, a thin pale
  ring lies under the feet while foes are near (`appendOwnRing`). In a crowd the camera steps back (`roomForTheCrowd`), effects between camera and hero turn glassy (`effectShareBefore`, clear_view.hpp).
- Building sites: `DistrictWorld::rebuild` lets crews work on at most `SITES_AT_ONCE` fallen houses, nearest to the heart first; damaged houses are patched when the phase begins, and `abandonSites` finishes every open site as soon as another phase than Reconstruction or Restored starts (saves are healed the same way on load). `standingLevel` (sector_collision) is the height of the walls for picture and collision alike, scaffolds have solid poles and a deck.
- Decoration is solid too: maps list lamp posts, trees, planters, crates, balconies and the like as mere decoration, `bodyOfDecoration` (`game/content/prop_body.*`) says which of them stop a hero, as a whole or only by their pole or trunk; pieces in front of a house door stay open (`Doorsteps`, authored_map.cpp), and so do roof pieces that would cut off a roof stair (`RoofStairs`). A new prop kind placed as "deco" needs a row there. Event objectives need about 1 m of room beside such pieces (test 'Angreifer erreichen ihre Ziele').
- In houses the camera keeps its distance: it passes walls (`CameraCollisionConfig::passesWalls`) from entering a house until nothing stands between it and the hero any more, and PBR_FS cuts a round opening around the hero (`cameraCutaway`, `cutAway`: the same size on screen through any number of walls, only what lies at least 0.3 m before the hero and not the floor they stand on). Look at it with `--inside <building>`.
- An ability that blinks from body to body (more than one `hunt` cue) holds the camera where it began, a few metres farther back, until the last blink; then it glides there (`BlinkView`, `game/content/blink_view.hpp`, pure, tested).
- The camera looks over the hero's right shoulder (`game/content/shoulder_view.hpp`): 2.9 m back, farther aside the closer it is; the wheel zooms out, a titan fight pulls it back by itself.
- Clear picture of a fight (`game/content/clear_view.hpp`, `Game::clearView_`; on by default; arena menu "BILD" or `--alle-effekte` switch it off): danger areas as a plain edge with a flat fill (`GroundMarker::Plainly`), fainter the farther they are
  from the hero; no damage or healing numbers; bars over hurt enemies, names only for signature attacks; effects, sparks and smoke turned down; companions in front of the camera are left out. Every
  danger area on the floor goes through `Game::markDanger`.
- Effects are filmed, not formulas: `tools/effects/bake_flipbooks.py <workdir> [takes] --grid N` runs a small gas solver (`gas.py`, `takes.py`: fireball, puff, flame, energy, shock, splash, sparks, bolt, discharge, wisps; 48 pictures each; run it with a Python
  that has torch), `--pack raw.rgba` packs them, `build/mm_texbake --rgba <raw> --dds assets/effects/flipbooks.dds` compresses. The order in `TAKES` is mirrored by `EFFECT_TAKES` (shaders_effects.hpp), texture unit **33**. Read them through `taken` / `looped` / `stroke`, tint with `furnace`, `glowing`,
  `cloudy`, `liquid`. A new effect uses a take; add a take before writing noise. No hexagon domes, no smooth discs: a take must never start as a plain ball. Big pictures fade into the floor over half their size.
- Lens effects (`shaders_lens.hpp`, menu entry "LINSENEFFEKTE", saved as `lensEffects`): streak, ghosts and halo of very bright light (`LENS_FLARE_FS`, a quarter of the size, unit 5 in the tonemap) and a very subtle touch of the hero's element at the edge of the picture
  (`ELEMENTAL_GLASS`: drops that run, singed edge, small arcs, ice flowers from `assets/effects/lens_frost.dds`, unit **34**, an array texture drawn by `tools/effects/frost.py`). Both stay faint and never reach the middle: the user wants it that way. `game/content/elemental_surge.*` (pure, tested)
  tells which element runs through the own hero (`surgeOf`: ability, spirit armour, guard, charge), `ElementalLens` lets it creep in with a new seed each time, `appendElementalAura` puts it on the body below the face. A new lasting buff with an element needs its line in `surgeOf`.
  Hold one with `--linse blitz|feuer|eis|wasser|...`.
- Quality of the effects (`EFFECT_FS`): a hot, thin core over a deep, saturated body, torn by `ridged()` noise, never an even glow or an evenly braided band. On presets with `skinScatter` the air behind hot and heavy effects bends
  (`airShift`: effects add their shift to a second target, `Renderer::gatherAirShift`; the tonemap looks the picture up there, texture unit 6, at most `MOST_AIR_SHIFT`; never paint a copy of the scene over other effects).
  Cracks are thin, jagged and dark with a glow that cools (`plateEdge`), never bright arms. Afterimages are faint outlines (`paintAfterimage`), not solid copies. Ribbons around the body stay thin and low so that face and pose remain visible (`BELOW_THE_FACE`, element_effects.cpp). The hero's outline skips whatever lies within an arm's length of the hero (their own cape and weapon).
- Pictures on the ground: seals, waves, cracks, slashes and flame walls are painted in `EFFECT_FS` (`shaders_effects.hpp`); every class has its own seal figure (`SealMotif`, chosen in
  `sealOfClass`, carried in `span`), but `embodyCircles` (`game/content/element_effects.*`, pure, tested) replaces every flat
  circle of an ability with ribbons of energy streaming around the body (`EffectKind::Orbit`) plus a closed ribbon at the true reach (`CLOSED_RIBBON`), in the class element (`elementOf`: Schuetze lightning,
  Bollwerk fire, Feldscher nature, Klinge shadow flame, Ronin frost; also as aura, and as one burst per hit, `EffectKind::Element`). `heat` colours them from dark over the main colour to white-hot. No floating symbols such as leaves or crystals, the user found them trashy. Call it wherever ability shapes are appended. Warnings, target ring, heal circles, scorch and shade are
  patterns in `MARKER_FS` (`GroundMarker`; `Blessing` = friendly circles). Ability effects belong to the player's own hero only: `Game::showsMagic` hides those of bots and other
  players, who are seen by their body animation, placed models and shots. Warnings of enemies are always drawn. New ability pictures must ask `showsMagic`.
- Elemental paths (every class): paths 4 to 6 of a class are elements, each with a way of playing of its own, not just numbers. `AbilityDefinition::paths` is 3 or 6: loop over `paths` / `nodeCount()`, never over `EVOLUTION_DIRECTIONS`. The element comes from
  `elementalPath(cls, direction)`, colours from the JSON. The Ronin's mechanics live in `game/sim/element_sim.cpp`: wind (`fx.gusts`, stat `gale`), shadow (`fx.cuts`, effect `sever`, opened by a pause: `fx.calm`), nature (`fx.petals`, effects `petal`, `scatter`). Pips in `action_bar.cpp`, pictures in `appendElementalCondition`.
  Look at a path with `--entwicklung 0/0/0/3/0/0`.
- Elemental paths of the Schuetze (`game/sim/marksman_elements.cpp`, tested in `tests/test_marksman_elements.cpp`): wind (`fx.preySteps` / `preyBody` on the hero, stat `prey`, event `prey_full`, effect `prey`, hooked into `damageFrom` as `huntPrey`), poison
  (`fx.toxin*` on the body, effect `toxin`, event `toxin_spent`; never mix it up with the Klinge's `venom`), earth (`fx.quake*`, effect `shake`, event `quaked`). Earth only bursts where a blow knows its ability slot: a new kind of ability hit needs a `setOffShaken` beside it.
- Elemental paths of the Klinge (`game/sim/blade_elements.cpp`, state in `SkillEffects`): shadow (`fx.shadeTime`, effect `shade`; `shadeFollows` / `shadeRemembers` queue echoes, event `shade_struck`, drawn by `Game::addShade`), ice (`fx.threads`, effects `thread`,
  `tighten`, event `thread_cut`, drawn by `Game::addThreads`), fire (`fx.kindle`, `fx.ripe`, effect `kindle`, stoked in the bleed tick by `fireStoked`; a ripe body felled by anything but that tick raises `burnt_out`). `shade_struck` may not call `shade` or `strike`,
  `thread_cut` not `thread` or `tighten`.
- Elemental paths of the Bollwerk (`game/sim/bulwark_elements.cpp`): lightning (effect `polarize`, `fx.polarTime`; two bodies charged by one hero crash once, event `clashed`; a lone `steadfast` one discharges), water (effect `current`, `fx.currentTime`; a share of the hardest
  direct hit of a moment travels to the others, `feedCurrent`; at its end event `undertow`, never a new current there) and thorns (stat `thorn`, effects `thorns` / `bristle`, `fx.thorns`, event `thorn_struck`; a held shield grows them). Damage of a mechanic is passed as `seeping`, so it never feeds itself. Look at a path with `--entwicklung 0/0/0/3/0/0`.
- Feldscher elemental paths (`game/sim/remedy_elements.cpp`, ids `water`, `nature`, `wind`): water (`fx.ebb`, effect `tide`, event `flooded`; ebb is only gathered near a hero whose build has a tide), nature (`fx.spore`, effect `spore` with a `mushroom` zone, events `sprouted`, `mushroom_eaten`; moves go through `looseSpores_`, never jump inside a hit loop), wind (stat `breeze`, `fx.breezeSlot`, event `zephyr` on the third different ability). Look at a path with `--entwicklung 0/0/0/3/0/0`.
- Ability evolution (docs/FAEHIGKEITEN.md): three (with elemental paths six) standalone paths per ability, never linked (no bridges, crown or mixed nodes). A hero walks exactly one path with all five abilities (the user's decision): `EvolutionProgress::path(cls)` (`NO_PATH` until the first node; then everything stored counts, tests and previews rely on it),
  `of()` = what works, `stored(ability, path)` = what is built there. Every path has a budget of its own (`spentOn`), the request `ChoosePath` switches outside combat, saves name it in `paths`, `repair` moves old saves to their fullest path. The menu shows one path at a time (`EvolutionMenu::path`, `showPath`, `offersPath`); each has 27 nodes (3 spokes x 9 rings,
  3 ranks on the middle spoke, small `facets` elsewhere, laid out in `web`: 18 strengthen what the path itself does (operation `tune`), 6 are effect nodes with a trigger or rule of their own, `isEffectNode`, `special: true`) in `assets/abilities/<class>.json`, costs in `balance.json`. A node opens next to any owned
  neighbour of its own path (`AbilityDefinition::opens`; rank III needs rank II, `bound` rank II needs rank I); `AbilityBuild` is a node bitset.
  Paths in tiers (the user's wish for every path; so far the Ronin's wind, all others are still webs): a direction with `core` and `ways` instead of `ranks` is `tiered`. Same node numbers, but ring = tier and spoke = one of three choices; exactly one per tier
  (`choose`, `swaps`, `chosenOnTier`, `merged`), swapped for free outside combat. Tiers 1, 5, 9 are key choices (`isKey`) that must change movement, target, course or shape, never just add numbers; 3 and 7 answer to an event; 2, 4, 6, 8 raise a plain stat, never `tune`.
  Every choice must work with the core alone, and no stat may be `set` or motion reshaped on two different tiers (tests `Ebenen`). Ask `isKey` / `isAnswer` / `mastery` of the definition, never `isRankNode` / `isEffectNode` / `masteryTier`. Short form of a build: `--entwicklung 4:123123123`.
  Compare the three ways with `MM_HORDE_PROBE=<class>,<path>,<way>`. Pieces for the wind: stat `returns` (`turnRound`, `flyHome`, event `caught`), zone `batted` / `crawl` on a vortex (`batWhirls`, `driftWhirl`), stat `gustKeep`; a vortex that `follows` draws only a thin wreath.
  Rules of effect nodes that are no trigger live in `game/sim/path_traits.cpp` (`traitOf` sums a stat over all abilities); effect `spend` uses up everything gathered (`Resource`), so never let it empty what other nodes of the same ability wait for (`petal_lost`).
  Every node also adds to `Actor::boosts` (laid out in `stats`; ranks give a multiple, `rankBoost`; `StatBoost`, stat_boost.hpp; values in `boosts` of `balance.json`, shared by all webs), which counts into
  the base of `heroStats`. Read stats through `armorOf`, `critChanceOf`, `critDamageOf`, `healingPowerOf`, `outgoing`. Every node must still change the ability in the full web. `masteryTier` (node count) scales the show: standing layers and bursts in
  `ability_effects.cpp`, accent and shake in the composer.
  `ability_library` (strict loader) -> `ability_composer` (pure: base + `AbilityBuild` -> `SkillDef`, every rank must leave a trace) -> `ability_run` /
  `ability_triggers`. Always go through `skillOf(actor, slot)` or `abilityDef(id, build)`, never the base definition, wherever a build is known.
  Never branch on a rank or ability in the executor: add an operation, trigger event or effect. `skill_points` is the only judge of requests
  (`WorldSim::requestEvolution`, `CombatClient::request`). `TrainingArena` runs an ability on its own `WorldSim` for tests, `mm_abilities` and the
  evolution window (`ui/evolution_menu.*` state, `evolution_view.cpp`; `drawPointedNode` tells what the node under the pointer does, headless with `--ui entwicklung,<1-5>,0,0,1,<node>`); while it is open the client draws `shownSim()`, not `sim_`.
  Pictures on a body: lasting ones in `bodyCondition` / `appendCondition` (wound motes, frost, daze stars, shell, dodge veil), short ones as `CombatEvent::Flourish`
  (`BodyFlourish`: life steal, knockback dust, finisher, revival). Names, numbers and pictures of the ranks follow the user's animation catalogues.
  After editing a JSON run `mm_abilities --pruefen` and `mm_tests Entwicklung`.
- Legendary looks (docs/LEGENDAERE_AUSRUESTUNG.md): `assets/legendary/<boss>.json` + `balance.json` -> `game/sim/legendary_defs.*` (strict loader) ->
  `equipment.*` (`EquipmentManager` answers every `EquipmentRequest`: show, take off, exchange), `legendary_rewards.*` (loot). They are **skins only**: no stats, bonuses
  or effects on abilities, a test fights with and without every set. Skills belong to the ability web. Set = 5 of the 6 armour slots (head, shoulders, top with gloves, legs, boots),
  all five shown light up `Actor::fullLook`; item index = (collection * 4 + class) * 6 + slot, so only append collections. Window: `ui/legendary_menu.*` (state),
  `legendary_view.cpp`; `--beute <boss>`.
- Relic looks (`game/content/relic_looks.*`) are one byte per slot on top of an ordinary class piece (`Appearance::relics`) and never touch stats. Models come from
  `outfits/relic_sets.py`, `armour/relic_heads.py`, `weapons/relic_weapons.py`, `relics/ornaments.py` (no `.blend` committed, the scripts are the source); parts of hand 3 and 4
  are the moving ornaments. The eighth collection `finsternis` (shared parts in `outfits/eclipse.py`, one design per class and sex in `outfits/eclipse_classes.py`: dark Japanese themes, oni general, tengu hunter, shrine priest, shinobi) belongs to no boss (`BossCollection::everywhere`): every fallen titan
  drops its ash and rarely a piece (`rareFind`). Women show much skin between straps and thigh belts and wear an open crown (`wearsRelicCrown`, `<name>_crown.mmm`), men are closed up except for tattooed arms; every class has its own ornament (`relicOrnamentName`). Its light show
  (`burnLikeAnEclipse`: a black sun on the chest bone, `EffectKind::Eclipse`, ink mist at the feet, few embers; `eclipseSeamLight` lets the seams beat) has no flame sprites on purpose, the user found them cheap. After changing models or `COLOURS` rerun `tools/bake_legendary_icons.py`. Look at them with `--showcase klassen --legendaer <boss>[,0..2]`.
- Enemy factions (docs/GEGNER.md): `assets/enemies/<faction>.json` -> `game/content/enemy_defs.*` (`EnemyCatalog`, strict loader: a
  file with any problem is rejected with its path). Enemies have **no level**: factions are equally strong per rank (test), and health follows
  `heroMight` (level, gear, web stats, evolved ranks; skills.cpp) to the power of `HERO_MIGHT_SHARE`, set in `emerge` and `enemyNotices`; measure with `MM_HORDE_PROBE=<class>`. `WorldSim::setEnemies` switches the roaming enemies on (tests without it
  are unaffected); `Actor::enemy.def >= 0` marks them. Sim: `enemy_groups.cpp` (roaming groups: scouts
  probe clear corridors out from the hero, groups settle out of sight, march in file, dissolve when far; no fixed camps), `enemy_sim.cpp` (AI modes, phases, heat and frontal armour), `enemy_abilities.cpp`
  (kinds, telegraphs, traps, lingering pools, mending, `afflict` for slows and knockback on players), `enemy_wards.cpp` (curse marks on players in `fx.curse`, barriers that
  absorb before health, break into a stagger and recharge), `enemy_flight.cpp` (hover, crash landings, vaults; `EnemyState::lift` is the height above
  `footing`), `enemy_time.cpp` (blink, echoes, rewind through
  `EnemyState::past`, stalled hero cooldowns in `fx.stall`), `enemy_rewards.cpp` (XP, loot, quests). Abilities run as
  `Action::Skill` with a `SkillAnim` (`enemy_anim.*`; class abilities use `AbilityId` instead); `EnemyState::rate` stretches the wind-up so the
  pose's release falls on the end of `windup`. Client: `enemy_view.*` (GLB models with their own joints, `enemy_rig.*` retargets the
  humanoid pose and grounds the feet; `leg_*` joints switch to `poseWalker`, four legs with IK, a `core` joint to `poseFloater`; `orbit_*` joints spin, `float_*` bob), `enemy_hud.cpp`, `enemy_scene.cpp` (preview, effects). One script per enemy in
  `tools/blender/enemies/<faction>/`; one shared atlas per faction, its tiles are baked in place, so bake sequentially.
  `unwrap` (enemy_kit.py) gives visible surfaces the texels: mirrored pieces share a patch, hidden faces get a quarter. No glares, claws or horns on them either, same reason as for the titans.
  Water that groups must avoid is `assets/maps/<map>/water.json` (`tools/extract_map_water.py`; rerun after map changes).
- Every enemy and titan moves in its own way. `assets/anims/enemies/<enemy>.json` -> `game/sim/enemy_motion.*`: one hand-keyed clip per ability plus `ruhe`, `gang`, `treffer`, `alarm` (format in docs/GEGNER.md). The `SkillAnim` still sets the timing,
  the clip only the look; a new enemy or ability needs its clip (tested, as is that no two are alike). Look at all of them with `--gegner <enemy|faction> --gegner-animation streifen`. Spawn and stagger are shared.
  `assets/anims/titans/<titan>.json` -> `game/content/titan_motion.*`: key times in seconds around the blow at 0, later slams `SLAM_GAP` apart (district_defs.hpp). Slow and heavy: long wind-up, hard arrival, long settling. Look with `--titanprobe <degrees>[,<metres>[,<rise 0..1>]]`; `--titanbild` shows the titan alone on a plain background.
  Every titan attack has its own picture: `assets/effects/titans/<titan>.json` -> `game/content/titan_effects.*` (pure, tested): layers that gather at the striking piece (`quelle`, `sammeln`), a carrier (`geschoss`: falls or is thrown,
  lands exactly at the blow), `einschlag`, `dauer` for lasting areas, `funken`. `Telegraph::attack` names the attack, `StrikeWatch` notices the blow when its warning vanishes, `game/titan_strikes.cpp` draws. The orange warnings stay on top as the only
  sign of danger. A new attack needs its entry (tested). Look with `--titanprobe 12,24,0.32 --titanschlag <attack|alle>`.
  Struck ground is painted per titan (`boden` in the same file: arkan, druckwelle, zahnrad, wind, wurzel, uhr, fenster, siegel = `GroundFigure`, `engine/render/ground_lane.hpp`, drawn by `figured` in
  `ground_figures.hpp`) in the titan's own colours; `scheibe` lays the same picture faintly under the whole attack and is harmless. Targets: `docs/concept/titan_angriffe_*.png`. Patterns `lanes` (straight or winding paths, `bend`,
  lasting with `seconds`), `wheel` (cards of a wheel) and `quake` (a blow, then rings outwards) take `rounds` (the next round strikes the gaps of the last); `swing` swings a beam back and forth, `uneven` shortens every second one.
  `laneSway` exists in C++ (who is hit) and GLSL (what is seen) and must stay the same. `wuchs` lets a model grow out of a lane. Carriers may fly past (`ueberflug`) or be copies of the titan (`abbild`).
  Any titan alone on the empty field, light on memory: `--map aussenbezirk --simulate arena-titan --titan <map> --titanprobe 20,70,0.55 --titanschlag <attack> --vorlauf 13 --zeitraffer 12`.
- Everybody dies in their own way. Enemies: clip `tod` in the same file (played once, last pose stays; times 0..1 of `sekunden`, `aufschlag` = hard landings, `umfang` = how bulky the trunk lies; `koerper` turns the whole body, which is always laid onto the floor,
  `knie` bends the legs, `gestalt` widens, flattens, heats (negative = freezes), scatters loose rings and sinks it), posed by `poseEnemy` over a standing body (`bodyBeneath`). Titans: clip `tod` plus `sinkt`, `aufprall` and `schwindet` of its death file, all within
  `COLOSSAL_DEATH_SECONDS`, by then it must be under the ground or faded (tested). Pictures and sounds of both: `assets/effects/deaths/<enemy>.json` and `deaths/titans/<titan>.json` (`game/content/death_show.*`, moments as in the entrances, drawn by `game/death_view.cpp`).
  Look with `--studio --gegner all --gegner-animation todesstreifen` and `--titanprobe 25,230,0.12 --titanbewegung tod`. A new enemy or titan needs all of it (tested).
- Nothing moves as one block. `game/sim/loose_body.*` lies on top of every pose of heroes and enemies: the hips lead the chest, wrists trail and whip through, collarbones go along with the arm (`FollowThrough`, stepped in `stepAnimation`), who stands ready breathes,
  shifts weight and makes small gestures (`readyLife`), and no held pose stands still (`heldPoseLife`). Arms and head of an enemy clip come a little late (`lateBy`), pieces of a titan too, with a shudder after the blow (`looseShiftAt`); at the blow itself all are on time.
  Townsfolk postures bring their own life (`npc_anim.cpp`). An arm raised overhead blends into a clip along the way it is raised (`armWithClip`), never by the shortest turn, which would flip it. Measure with `MM_STEIF=1 mm_tests "der Steifheit"` (share of time frozen, how alike all joints move, joints that never move) before keying more by hand.
- Smoke burns: a `rauch` layer with `hitze` 0..1 is a fireball that cools to smoke (`EffectShape::span` negative, `smokeFire` in EFFECT_FS), `treibt` carries a layer outwards in units (negative = drawn in), `farbe: staub` is street dust. Build blows from
  fire, smoke, dust and cracks; bright bands, stars and gears in the air look cheap (only the clock titan keeps its gears).
- What ordinary enemies strike down has pictures too: `assets/effects/enemies/<faction>.json` (`loadFoeLook`: `kreis`, `ring`, `kegel`, each `sammeln` at the enemy, `einschlag`, `funken`), drawn by `game/foe_strikes.cpp` when a warning runs out. A new faction needs its file (tested).
  Every ability has a look of its own under `angriffe`, named by its id (tested): `sammeln` hangs at the leading hand while it winds up, `einschlag` fills the struck area. Weapon strokes, tails and bursts of missiles, dust of a charge and the surface of pools come from
  `game/content/foe_attacks.*` (pure, tested). A picture must never hide the hero for longer than a moment: dark smoke stays small and thin. Look at all abilities of one enemy with `--simulate arena-angriffe --gegner <id> --party-size 1 --camera 35,12,9 --vorlauf 2.6 --sequence 900,12`.
- What a titan shows between its attacks is chosen by `game/content/titan_acting.*` (pure, tested) from a `TitanScene`: death, entrance, victory, kneeling (`taumeln`), ritual, the wind-up of an attack, then turning points
  (`wut`, `teilverlust`, `aufstehen`, `aufbruch`, `ankunft`), the rest of an attack and finally `gang` or `ruhe`, which loop. `treffer` lies on top of everything (`TitanMotion::jolt`). Every titan needs every clip of `TITAN_BEARING`.
  `gang` follows the steps of two-legged titans (`TitanScene::stride`). Look with `--titanprobe 25,150,0.12 --titanbewegung haltung|<clip>`. The staff of the archbishop and the sphere of the admiral are rigid with the arm: turn those arms little.
- Titan models: `sheet()` in `titan_kit.py` puts bolts and riveted panels on large armour plates and embroidered hems on large cloth by itself. They follow `docs/concept/titan_*.png` closely: no horns, fangs, spikes or glares, the user called that cartoonish.
  Their surfaces are painted by `titan_textures.py` (`titan_<surface>_*`), faces are shaped in `titan_faces.py`, garments hang through `titan_cloth.py` (`_HANG` = how freely a vertex swings, `letCoatsHang` in glb_loader.cpp).
  Bosses borrow real forms: large garments fall in Blender's cloth solver (`hang` / `settle`, `titan_settle.py`; `drape` only cuts folds in and stays for small pieces), bare or gloved hands are the CC0 sculpt posed at its joints
  (`Titan.sculpted_hand`, `gripping` around a shaft, `glove_cuff`), armoured hands are plates on the same finger bones (`iron_hand`, `titan_gauntlet.py`), masks are pressed over the real head (`face_reach`, `sculpted_face.py`), saints in niches come from `sculpted_saint.py`.
  Import these modules after `titan_kit`. The faction bosses use the same tools at human size through `enemies/true_form.py` (`settled=` of gowns, coats and tabards, `fallen`, `iron_gauntlet`, `bare_hand`); check capes from behind for creases that tear. Hands of many small plates cannot be thinned out and starve the far levels: they are
  `max_lod=0` and a plain stand-in takes over (`Figure.add(..., far=True)`). Compare the far levels with `--quality potato --camera 20,4,7`.
  A script that calls `build(..., worn=True)` (so far the warden) also bakes masks into the vertex colour (`titans/worn_masks.py`: edges, hollows, streaks); models with a `COLOR_0` get worn bronze and iron from `wearColossus` (shaders_pbr.hpp, `PBR_WORN`), all others keep `wearFigure`. The byte `wind` holds `_HANG` and `ao` holds `_AO`, so masks travel in `v_masks`.
  What makes them look huge is fine, sensible detail at human size (`ladder`, `railing`, `hatch`, `gauge`, `hose`, `louvres`, `ornament` on a cloth). Metals stay below 0.5 metallic, or they turn black in the game. Remeasure the outlines afterwards.
- A titan's fight (`district_world.*`, `colossal_sim.cpp`, `titan_trial.cpp`): it can lose only `stationShare` of its health at one stop (`EncounterStatus::floor`), then it marches on. Stops alternate between fights and event stops
  (`trialsAt`, `beginTrial`): there nothing hurts it directly, the event at the stop does (`trialShare`), won or not after at most `TRIAL_SECONDS`. The last stop (`LAST_STAND_SHARE`) is always a fight. When its guards are down it kneels in place for `openSeconds`.
- What the titan touches falls: `outline` in `assets/districts/*.json` (`ColossalDef::reachAt(height)`) is measured from its models by `python tools/titan_outline.py --write`, which also appends every house and monument on its way to the END of `structures`
  (`gasse_NNN`, tests rely on the order). Rerun it after changing a titan's models, its route or a map. Only the 160 nearest ruins are cut by the shader, farther ones are not drawn (`nearestRuins`).
- Behind a titan one simply walks: `game/sim/titan_swath.*` fills foundations, pits, ledges and low walls on its way with rubble no steeper than a walkable slope, planned per route edge when `SectorCollision` first sees the map, laid
  piece by piece behind the titan (`laidNow`: only during Encounter and Aftermath, nothing is saved) and drawn from the same mesh (`Game::submitSwath`). `WorldSim::climbOnto` lifts whoever stands where it comes down. The tests 'Schneise: hinter dem Titanen
  laeuft man frei' walk every edge of every map; rerun them after changing a map, a route or a titan's outline.
- Titan attacks are huge (reach 85 to 95 m) and wreck what they cross: `destruction` hits every structure whose footprint the area touches (`sweeps`, `wreck`), `wake` ploughs a trench beyond the hit (`wakeBeyond`, shared by sim and picture; harmless to heroes).
  `titan_outline.py --write` lists every house within the longest `reach` of a stop: rerun it after raising a reach. Heroes run 6.6 m/s, so a warned radius needs its windup.
- A titan's entrance: `assets/entrances/<titan>.json` -> `game/content/titan_entrance.*` (height over time, camera shots, moments with effects and sounds, title) plus the clip `auftritt` in its animation file. It fills the
  `COLOSSAL_RISE_SECONDS` in which the titan neither attacks nor can be hurt, and is seen by everybody; the camera (`game/titan_entrance_view.cpp`) films it only for a living hero near it and lets go with Space, a menu or a hit.
  `clearFraming` turns, lifts or shortens a shot until houses no longer hide the titan. Look with `--bezirksphase encounter` without `--vorlauf`.
- Titan feet take the floor below the body when their own spot has none (`footFloor`): inside houses `floorAt` falls through to the bare heightfield.
  Enemy and titan clips share `motion_curve.hpp` (monotone cubic, no overshoot, hard stop at a blow).
- District defenders (docs/VERBUENDETE.md): `assets/allies/<map>.json` -> `game/content/ally_defs.*` (strict loader) -> `game/sim/ally_sim.cpp` (squads answer events and three
  titan checkpoints). They are actors with `Actor::ally.active()`, on the heroes' side but no players: they never block a hero, never land the last blow on a titan or part, stop when no
  hero stands, and pay for damage out of what heroes dealt (`AllyLedger`). A specialist's `AllyMark` is used up by any hero's ordinary hits. Bodies are townsfolk (`allyLook`), gear is
  modelled on the dressed body (`tools/blender/allies/`, bodies from `mm_charview --verbuendete <dir>`); `held: fitted` pieces take their skinning from the clothes below at load
  (`GearFitting`), so `AllyView::load` runs before `CivilianKit::upload`. Look at them with `--studio --showcase verbuendete --map <map>`, live with `--verbuendete 0..3`.
- A faction boss introduces itself once (`EnemyState::presenting`, `BOSS_INTRO_SECONDS`: it neither acts nor can be hurt; `boss_intro.*` pure and tested, camera and title in `boss_intro_view.cpp`) and shows the edge of its ground
  as a thin ring (`GroundMark::Boundary`) that warns whoever is about to leave.
- Open world events: `assets/events/<map>.json` -> `game/content/event_defs.*` (strict loader, shares `json_reader.hpp` with the
  enemy files) -> `game/sim/event_sim.cpp` (director, stages, waves; raiders walk to their objective via `raidObjective`,
  enemy_sim.cpp). Cities have no calm zones and events have no cap. Sites must be free ground at or below the map's spawn
  height (`findSpawn` / `floorAt` measure from it); tests 'Angreifer erreichen ihre Ziele an jedem Ort' and 'jedes laesst sich gewinnen' check
  every site and play every event. Each map has its own themed set around its home faction, tied to district phases (`phases`, `needs`, `success`/`failure`); the finale is the titan of `assets/districts/<map>.json`. `prop` is a kit prop or, with a
  slash, a path under `assets/models/`; `marker`, `action`, `counter` are the on-screen words of a stage.
- Things of an event: `assets/effects/event_props.json` -> `game/content/event_props.*` (marker word -> model with stages, moving parts, crew), drawn by `game/event_scene.cpp`, models from `tools/blender/city/event_pieces.py`. Every stage must show
  something (tested). Circles are large on purpose (`event_reach.hpp`): heroes fight inside, raiders in it only halve the pace. Whatever can be touched answers to E through `WorldSim::nearbyHandle` / `handleEvent`; bots pick loads up by themselves.
- Events happen at real things of the map: `things` (kinds of kit props) and `towards` (where a haul or trip leads) in `assets/events/<map>.json`, places are found by `mm_eventsites` (`tools/eventsites/`) and written by
  `python -I tools/place_events.py build/mm_eventsites.exe [district]` (about 40 s for all; events with fewer than 2 places keep their authored ones). A place lists its `fixtures`: one real thing per objective, then the goal of a haul; start and end of a trip.
  Where a fixture is what the event would put there (`mapShowsIt`; `statt` in `event_props.json`), no model is drawn, only crew, sparks and dust. After a map rebuild run the tool again; `stages.py` does not clear places with fixtures.
- Every event changes the world, won or lost (the user's wish): `game/content/event_traces.*` (`traceOf`: pure, tested for every event and outcome; a `"trace"` key in a consequence overrides it) and `game/sim/event_aftermath.cpp` (`EventTrace`, minutes long,
  not saved). Won: feast (heals), repaired machine (steam, energy) or guarded place (no enemy groups settle), with banners of the city. Lost: fire, steam, spores, curse, rift, camp or wreck, and if the event had raiders their faction takes the place (`faction`, `held()`).
  Pictures: `game/event_traces_view.cpp` with `assets/effects/event_traces.json`; signs hang on real house walls found by ray (`hangSigns`), models `events/faction_<faction|city>_{banner,fixture,standard}.glb` from `tools/blender/city/faction_signs.py`; house paint
  is `takenOver` (shaders_pbr.hpp, `HeldGround`, motif order = `MOTIFS`). A new faction needs its three signs (tested) and a motif. Near an awake titan traces are pictures only. Look with `--ereignisspur lager|fest|feuer|... --vorlauf 20 --camera 200,16,16`.
- Occupiers (`EnemyState::garrison`) are neutral (`peaceful()`): they attack nobody until one of them is hurt, then all do. They walk between `EventTrace::posts` and threaten the townsfolk who have to work there (`overseeLabour`, enemy_sim.cpp; `NpcActivity::Toil`,
  `game/sim/npc_oppression.cpp`: people hammer, duck before an overseer, cheer once free). Beating them frees the place and pays a reward.
- The titan disturbs only its surroundings: `WorldSim::troubledPlaces` (titan and visited route nodes). Farther than `CITY_LIFE_GOES_ON` ordinary events of the normal phase go on (`ordinaryDayAt`), and `NpcSim::residentsAt` empties the streets only there.
- Event waves are warbands of different enemies, not hordes (`warbandOf`, event_sim.cpp): 8 to 16 lighter bodies (`EnemyState::mass` < 1, `lesser()`), half of them the kinds of the wave,
  half other common and specialist enemies of the factions on that map, an elite from the second wave on. They emerge at the site's `entries`. Thieves and gentle loads keep the authored few.
  Raiders of an event are never removed by distance.
- What to do on screen comes from `game/sim/objective_guide.*` (GPU-free, tested): one instruction and its target. `event_view.cpp` draws the
  instruction and the waypoint, `event_scene.cpp` the circle. Keep markers sparse: the red mark (`Kit::attackMark`) means "can be damaged right now" and sits only on titan parts and the nearest open foot, never on ordinary enemies. A new `EventGoal` or titan state needs its sentence there.
  On the ground (`game/sim/ground_marks.*`, drawn by `Game::addGroundMarks`): the current target, open titan parts and the open foot stand in a thin red ring
  (`GroundMarker::Outline`, like Guild Wars 2; orange filled shapes stay reserved for attacks), everything airborne casts a soft shade (`GroundMarker::Shade`) on the floor below it.
- During `encounter` no district events run (`"events": 0` in `assets/districts/*.json`), running ones fail when it rises (`yieldToColossus`). The zone events stay in the files:
  a number above 0 brings them back, `--ereignis` starts one by hand. Parts of a titan (`partRoots`) never travel: they sink when it sets out and rise again at its next stop.
- Districts and titans (docs/WELTEREIGNISSE.md): `assets/districts/<map>.json` -> `game/content/district_defs.*` (strict loader) -> `game/sim/district_world.*`
  (`DistrictWorld`: phases, structures, flags, contributions, runs for all maps, saved) and `game/sim/colossal_sim.cpp` (the boss: parts, telegraphs, stages, `raze`). A `structures` entry has either `model` (placed set piece with one model per state, `tools/blender/structures/<map>.py`) or
  `building` (a real house by its `scene.json` name, or a landmark prop `prop_<name>`; `buildingIndex`). `SectorCollision` swaps set pieces and razes houses in
  `MeshCollision::setRazed`; `game/district_view.cpp` draws them: houses are cut by `RuinCut` (`RUINS`, shaders_pbr.hpp, at most `MAX_RUINS` at once, instance meta.z
  bits 8 to 15), rubble and scaffolds are pieces from `titan_parts.py`. After a map rebuild check that the building names still exist (test 'Stadthaeuser
  stuerzen wirklich ein'). Look at it with `--bezirksphase <phase> --zerstoerung <0..1> --vorlauf <s> --weltzeit <x> --ui welt`; in the running game Ctrl+B
  wakes the titan, Ctrl+Shift+B skips to the next phase (`steerDistrictByHand`, district_view.cpp).
- Market goods (stalls, carts, flower stands, cafe tables on the Innenstadt market) are `structures` of kind `inventar`: they break and are rebuilt like any set piece but need no `yard` and never become an event place.
  Keep them clear of event spots, titan parts and trails. Solid props on a titan field belong there too, not into the static map.
- Street goods (`game/sim/street_goods.*`, tested): props listed in `KINDS` (toughness, footprint, matter) and the `inventar` structures break under any attack of heroes, bots and enemies. `StreetBlows` turns combat events
  into blows (a new attack kind needs a case there), `StreetGoods` keeps what is broken; nothing of it is saved except market goods. Townsfolk mend it (`game/sim/npc_repair.cpp`: `NpcActivity::Repair`, `NpcPosture::Hammer`; workers, loiterers
  and vendors, never in alarm) and scold (`NpcTrigger::Smashed|Mend|Mended|InTheWay`). `game/street_goods_view.cpp` hides the prop (`WorldStream::setHidden`), takes it out of the collision (`MeshCollisionBvh::setPresent`; leaning
  props are loose triangles there), shows the heap and puts the piece together material by material. Wrecks, shards and hammer: `tools/blender/city/wreckage.py`. Look at it with `--zerschlagen <metres> --sequence 1200,60`.
- A titan travels: `colossus.route` (`game/content/boss_route.*`) is a graph of nodes and one-way edges, `game/sim/boss_navigation.*` weighs and chooses edges from the
  district's flags, `game/sim/colossal_walk.cpp` moves it, sets feet and crushes houses within `girth` of its line. `way` is the titan's line, `trail` the heroes'
  path beside it; both are needed. Test 'jedes Bauteil ist vom Kampfplatz aus zu Fuss erreichbar' guards the arenas (`field`, `parts`), rerun it after map rebuilds.
  Event selection in three zones (`zone`: front, active, rear), chains, scaling and shares live in `event_orchestration.*`, running events are saved by `event_store.cpp`.
- Titan figures: one script per boss in `tools/blender/titans/` (`titan_kit.py`; Z up, front -Y, each rigid piece modelled around its joint) written to `assets/models/titans/`,
  assembled by `figure` and `legs` in the district JSON, posed by `titan_figure.*` / `titan_legs.*`. Targets: `docs/concept/titan_*.png`.
- Bots find their way with `open_way.*` (A* on the collision mesh, only when a hero stalls or its target is on another level) and leap ledges with the steam jump (`leapLedge`, bots.cpp).
  When no walkable way leads out (trenches between houses, roofs), a second search counts leaps too (`OpenWayLimits::highestLeap`, `WayPoint::leap`) and `crossGap` jumps them; a leap must always end (landed, missed or timed out) or the hero hovers in place.
  Floors of razed houses stay walkable (`MeshCollisionBvh::floorLimit`).
- Saved progress: `game/sim/save_game.*` (JSON, ids not indices; ids the game no longer knows are kept). Anything a hero earns
  goes into `SaveGame`, `writeSave`, `readSave` and `WorldSim::saveProgress` / `restoreProgress`. A file that cannot be read is
  never overwritten. Headless, studio and simulation runs do not save unless `--spielstand` is given.
- `mm_tests [filter] --jobs 0` runs the suite on all cores (one queue, slowest tests first, times kept in `mm_tests.zeiten` next to the binary, a crash
  names its test); this is what `tools/check.sh` uses. `--shard i/n` still runs every n-th test. Tests that need a real map take it from
  `tests/shared_map.hpp` (`copyMap`, `loadedMap`: each worker keeps the last map), never from `loadAuthoredMap` directly.
- `--simulate dungeon|boss` starts a run headless; `tools/screenshots.sh` has `dungeon` and `boss` scenes.
- Characters: `game/content/appearance.*` is the compact look record (sliders 0..255, 128 = average;
  style slots; palettes; prosthetics + `augmentStats`). `sculpt_body.cpp` (anatomy per species, heads,
  automaton chassis, prosthetics) and `sculpt_outfit.cpp` (clothes, hair, headwear, weapons) turn it into
  SDF layers (head/bone-local metres, A-pose bind); `characters.cpp` meshes the layers. Shells need
  `shellT` >= the layer cell (Layer::finish enforces it) or surface nets folds them into holes.
  Judge changes with `--showcase all --camera 0,6,4.2` (lineup) and `--showcase <n> --camera 15,-2,0.5` (face); the Potato bench's dungeon/boss scenes show their cost.
- Fighter locomotion and idles are hand-keyed clips (`tools/blender/anims/action/*.py` -> `assets/anims/action_*.mmc`,
  loaded in `clip_anim.cpp`, Quaternius clips as fallback). Women have standing and walking clips of their own (`action_*_w`, `CharacterState::feminine`,
  `humanoidClips(feminine)`; both in the same script): men stand and swing wide, women carry the weight on one hip, sway and set their feet closer to the middle line (`tracked`). Playback follows `walkPhase`; the cadence table in
  `anim_layers.cpp` sets the stride, so keep a gait clip's `Doppelschritt` (test 'Laufzyklen analysiert', `MM_ANIM_PROBE=1`)
  close to speed / cadence. Judge motion without a GPU: `mm_charview --archetype N --motion <m/s>,<drawn>,<yaw>,<from>,<step>[,<speed before>]
  --out x.png` shows four moments with the in-game animator.
- Concept fidelity (docs/concept/PIPELINE.md): `tools/concept_compare.sh` renders the targets of
  `docs/concept/targets.json` in the neutral studio (`--studio`: flat background, camera-relative key light, grey sky
  light, fixed exposure, no terrain/city/water/fog/effects; `RenderSettings::studio`, `u_weather.w`, resolve `u_studio`)
  in the sheet's pose (`--turnaround`: `characterTurnaroundPose`, arms out, weapons hidden), plus one empty frame
  (`--ohne-figur`), and writes a sheet plus metrics (silhouette IoU, width profile, palette, lightness/contrast, detail)
  against the concept masks. Target: `classes_turnaround_all.png`, the 8 class figures from 4 sides each.
  Run it before and after character changes and quote the numbers. AI sheets contradict themselves between views, so
  `tools/consistent_concept_masks.py` derives `*_konsistent.png` masks one body can match (IoU reported as
  "konsistent"); `tools/fit_concept_body.py` fits the human silhouette corrective `assets/human/concept_fit.mhc`
  (shoulder inset and arm length per gender for the skeleton, then smooth cross-section profiles per body segment,
  `tools/body_segments.py`, evaluated on the flat-chest wall so the bust tissue rides on it unsqueezed and is fitted by its own
  size/lift/firmness/inward parameters (`BustRegion`, tighter `PEC_RANGES` for men), stored as bind-space offsets per vertex and gender,
  `applyConceptFit`) to them. Refit after body pipeline changes; judge the shaded body too, not only the IoU.
- Humans use the MakeHuman base mesh (`game/content/humanbody.*`, assets in `assets/human/`, CC0 *assets*
  only: never copy MakeHuman code, it is AGPL). With a MakeHuman body the sculptor's `B` is the per-character
  bind pose (not `characterBindPose()`), skin is a proxy layer (field only), and outfits wrap the body
  with `Shape::Field`. Skin detail texture layers: 0 female, 1 male, last = lashes (a) + lip mask (r);
  binding 5, per-instance data in `DynGpu::skin` (y layer, z brows, w packed brow colour) and attribute 14.
- Character relief: `skin_normal.dds` (binding 11, tangent xy per body layer, `tools/bake_human_skin.py`) and
  the tileable `character_{albedo,normal,aux}.dds` arrays (bindings 12-14, `game::CharacterLayer` recipes in
  materials.cpp, baked by mm_texbake: albedo = multiplier x0.5 + roughness offset, aux = ao, height). Slots pick a
  layer + real tile size in `slotMaterials` (`SlotMaterial::relief*`), passed as `DynGpu::surface` / attribute 15.
  `skin_muscle.dds` (binding 10) stores slopes in the frame of the smooth bind normal, not in UV tangents: `surfaceFrameFromNormal`, its GLSL twin in
  `engine/render/surface_frame.hpp` and `surface_frame` in `tools/bake_muscle_relief.py` must stay identical; a change means a rebake.
  DYNAMIC_FS samples them triplanar in bind space (`v_tri`, metres even for scaled rigid parts); skin with body UVs
  tiles the pores in its UVs on top of the photo relief instead.
  The converters run untrusted downloads: keep MakeHuman data in its own directory, run Python with `-I`.
  Hair and beards are solid sculpted layers (HAIR slot, material type 9): `sculpt_outfit.cpp` builds each style
  from the scalp (MakeHuman: the head skin field inflated) plus tapered locks laid along the strand flow
  (`combedLocks`, `LockPattern`), then cuts the hairline; the head's layout points are mapped onto the MakeHuman
  head (`HumanBody::headPoint`), whose forehead sits further forward (`MAKEHUMAN_HAIRLINE_Z`). `Layer::flow`
  (`HairFlow`) gives the mesher flow UVs (strands radiate from the crown, a parting or under the nose; the seam is
  unwrapped in `unwrapHairSeam`), and DYNAMIC_FS tiles the `CM_HAIR` character layer (strand albedo, normal, ao)
  in them and lights them with `shadeHair` (glsl_material.hpp: shifted strand highlights along the flow tangent).
  Closed helms and hoods hide the hair, the iron helm clips it at its rim (`hairRim`). Brimmed hats clip it with
  their sculpted volume (hair inside another layer is dropped); when `emitHeadwearAsset` places a modelled hat,
  that volume stays as an invisible proxy layer (`clipsHairUnderHat`), so the hair, its shading and the far proxy
  hull keep working, and the face mask is added on top either way. The test 'ein modellierter Hut behaelt sein
  Hutvolumen' checks each `armour/hat_*.mmm` covers the clipped hair. Stubble is the skin's beard
  shadow only (`humanbeard.*`, vertex byte r); `hairShadow` (characters.cpp) adds a soft hairline on the skin near
  every HAIR layer, and shaved areas (undercut, mohawk) are proxy HAIR layers that only darken the skin.
  Hair and facial hair enums are stored in looks: only append.

## Audio

- `Mixer` (mm_core, no device) measures distance from the hero (`setListener(..., focus)`) and panning from the camera, never repeats a take, keeps at most
  6 voices per one-shot and lets `PlayParams::duck` push music and ambience back. The audio thread must not lock or allocate.
- Which sound an event makes is pure and tested in `game/sim/sound_cues.hpp`; voices, titan and music are triggered in `game/audio_view.cpp`, the rest in
  `Game::updateAudio`. `MusicDirector` (`game/sim/music_director.hpp`) picks the mood, `MusicPlayer` (`engine/audio/music.*`) crossfades.
- Every district has a piece for the day and one for the night (`districtMusic`, `bezirk_<map>[_nacht].ogg`, the Undercity `bezirk_unterstadt.ogg`), in the key of its titan's theme: quiet chamber score, tempo and scene per district in `tools/music/district_themes.py`.
  Both scripts share `tools/music/composing.py`; run them with `<drafts>` for the drafts.
- Every titan has its own theme and a fiercer one for the finale (`titanTheme`, by map; `standInFor` = the shared track while a file is missing). They are composed by `tools/music/titan_themes.py <drafts>` (ACE-Step 1.5 XL, MIT, about 9 GB of
  graphics memory; the slow SFT model, the fast one sounds like a synthesizer; `THEMES` holds key and scene per district, written as film score, never as game music). An orchestral piece does not repeat itself, so the script has a bridge from its end back to its
  beginning composed (`bridged`) and keeps the draft and bridge it measures best (`faintness` rejects drafts with passages too quiet to hear); `--piece titan_innenstadt --pick titan_innenstadt=2` takes another draft.
- A new sound: append to `Sfx` before the loops, add its name in `sfxName` and a stand-in in `synthesisOf`, a layered recipe in
  `tools/audio_prep/remaster.py` (at least 3 takes, CC0 only) and the table rows in `assets/audio/LICENSES.md`. Ability sounds are named in `assets/abilities/*.json`
  (`sounds`: cast and impact; every cast is unique, tested). Listen with `mm_audiorender --out <dir>` (`mix_gefecht.wav`: a skirmish with music; `mix_umgebung.wav`: floors, rain, enemy warnings, rewards). `remaster.py <downloads> <out> <rows.json> [names]` renders only the named sounds.
- Footsteps ask `MeshCollisionBvh::floorMaterial` for the drawn floor (`floorKindOf`, `game/content/floor_kind.*`, by material name; `c_*` collision chunks are placeholders and count as unknown).
  A new walkable kit material needs a row there. Enemy wind-ups sound by `EnemyAbilityKind` (`enemyWarning`, `enemyLanding`), rewards by `RewardNotice` kind (`rewardCue`).

- What a blow or shot sounds like depends on what it strikes: `EnemyDef::body` (`BodyMaterial`, JSON `body`) through `materialHit`, walls and floors through `MeshCollisionBvh::raycast(..., outMaterial)` and `wallHit`
  (sound_cues.hpp), set pieces through `material` in `assets/districts/*.json`. A new kit material needs a row in `floor_kind.cpp`, or it answers like stone.
- The living world is a pure table in `game/sim/world_sounds.*` (tested): one-shots per district with pause, distance, hours and place (`Haunt`: sky, street, shore, a real workshop door), levels for
  the steady loops (townsfolk murmur by people nearby, waves by distance to `WaterMap`, birds by day, crickets by night) and the call at 0, 6, 12 and 18 o'clock. `game/world_sounds_view.cpp` plays them.
  Anything `madeByPeople` is silent while a titan is awake. Music follows district and night (`MusicDirector::moodOfDistrict`). Listen with `mix_bezirke.wav` from `mm_audiorender` (24 s per district, accents hurried).
- Spoken lines: `assets/voice/lines.json` (speakers with a voice description, lines with `text` for the screen and `spoken` with umlauts; a hero line's id is the ability key, with `.flow`, `.ember` or `.oath` behind it for a path (`pathLine`), or a moment (`SWAP_LINE` ...), or a battle cry for the last blow of the basic combo (`strikeLine`); a townsfolk
  line's `text` must exist in `LINES` or `INDOOR_LINES` of `npc.cpp` and names its `speakers`: adults, `child` urchins or the `automaton` porter; every text a role can say (`npcBarkTexts(role)`) needs a recording for each of them, tested) -> `tools/voice/generate_lines.py` (Qwen3-TTS, runs on the CPU at about 20 s per line, picks the takes a speech recogniser understands)
  -> `assets/voice/<speaker>/<line>_<take>.ogg` (WAV is read too). `game/content/voice_lines.*` loads them behind the `Sfx` sounds, `game/sim/speech_floor.hpp` decides who may speak, `game/speech_view.cpp` plays them.
  There are no speech bubbles: what people say is only heard, from where they stand, and a missing recording is silent. Changed a line: record it again with `--line <id> --again`. A take only counts when the recogniser understands it (`CLEAR`) and a raised line keeps the force and pitch of the speaker's battle cry (`BattleCry`); the script repeats up to `--rounds` times and names what is still weak. `--improve` checks finished recordings and replaces only the weak ones. An invented voice can come out with a foreign accent that every line inherits: the script
  rates how German a design sounds and keeps the best of `--designs`; replace a voice with `--redesign --again --speaker <id>` (the rating means nothing for single words like "Moin"). A speaker with a `shout` text is a hero: all their lines are cloned from `references/<speaker>_shout.wav`, a shouted design picked for vocal effort and likeness to the calm voice. A townsfolk line with `"angry": true` is cloned from `references/<speaker>_scold.wav` (text `scold`) and may cut into the chatter pause (`Urgency::Scolding`). The voices are AI-made, the only exception to the CC0 rule (`assets/voice/LICENSES.md`).
- One voice per speaker: `tools/voice/same_voice.py` (WavLM speaker verification, about 0.95 = same person, 0.6 = strangers; the speaker embedding of Qwen3-TTS cannot tell people apart) judges every take, `SAME_VOICE` is the bar. Moods and cries are cloned from the speaker's own reference
  or picked for likeness to it, `--same-moods` replaces those that sound like somebody else, and an effect has one strength per speaker (`tools/voice/effect_strengths.json`). `--journal <file>` lets a long run be continued.
- Moods and cries: `SHOUTING` differs by sex (women sultry and commanding, men deep and heroic; `MOST_PITCH` keeps both low), a speaker with a `rage` text (titans) gets `references/<speaker>_rage.wav` for lines with `"raging": true`. A line with
  `"cry": effort|roar|pain|death` has no words and is cloned from the raised voice of the speaker; `text` is only a label. A line may name a `sex` (`<class>_tease_f_1` / `_m_1`, `teaseLine`). Elemental shouts are `<ability>.<element>` (`pathLine` knows the six names of every class).
- Faction bosses speak through `game/sim/boss_speech.*` (pure, tested): `<boss>.intro`, `rage_n`, `triumph_n`, `taunt_n`, `dying`, the cries `effort`, `pain`, `death`, and `<ability>_2` as a second wording. They borrow the voice of the titan of their district.
- Mixing desk (`game/sim/sound_mix.hpp`, menu page "TON UND LAUTSTAERKE", saved as `mix`, look with `--ui ton`): one slider per `MixGroup`, 100 % = as mixed, single groups up to 200 %; `Game::applyMix` is the only place that sets bus volumes. "HELDENSTIMME" (`voice_settings.hpp`) bends only the player's own hero (`Game::heroPitch`). Everything spoken or cried plays on `Bus::Voice`; a new voice must use that bus.
- Who speaks in a fight (`game/battle_speech.cpp`): heroes have three shouts per ability (`<key>`, `<key>_2`, `<key>_3`, `variantLine`), six battle cries and moments (`HeroMoment`: hurt, spree, dodge, fallen comrade, titan, victory).
  Speakers marked `cast` in `lines.json` are enemies, defenders and titans; their line ids carry a dot: `<faction>.engage_1`, `<enemy>.<ability>`, `<unit>.bark_1` (text must equal the bark in `assets/allies/*.json`),
  `<titan>.<moment>` and `<titan>.attack_<attack>`. Ordinary swings and a titan's footsteps and trail stay without words. A new enemy ability, bark, titan or titan attack needs its line; a test names every missing or unused one.
  `effect` of a speaker bends the voice (`tools/voice/voice_effects.py`: brass machine, giant, echo ...) and is weakened until a recogniser still understands it.
- What a titan says and when is pure and tested in `game/sim/titan_speech.*` (omen, waking, stages, ritual, lost part, fallen hero, taunt after 13 s of silence, death, and the events that damage it: `kneeling`, `trial`, `trialResult`, `departing` of `TitanMoment`); its words stand large on screen (`drawTitanSpeech`).
  `SpeechFloor` ranks all speakers (`Urgency`): a titan's decree cuts in on everybody, foes and allies pause between lines.
- German game text: short everyday sentences as people say them. Barks react to the moment and keep contractions ("geht's"); townsfolk address heroes with Ihr/Euch. Ability texts use full
  verbs and "mit je X Schaden", never "zu X". Instructions tell the player with "du" what to do; announcements talk to everyone ("Haltet ...").

## HUD and fonts

- Text: `engine/gfx/font_atlas.*` (mm_core, GPU-free, tested) bakes the three faces (`mm::FontFace` Body / Bold /
  Display) into one R8 signed distance field atlas; a missing font file falls back to the built-in 5x7 pixel glyphs.
  `engine/gfx/font.*` draws it through the SpriteBatch's SDF mode (outline, dilation, soft shadow per TextStyle).
- SpriteBatch instance modes: 0 textured, 1 SDF glyph, 2 procedural rounded box (border, gradient, soft edge for
  glows/shadows, pie sweep for cooldowns). Shapes ride along with whatever texture is bound, so HUD text, panels and
  icons batch into a few draw calls. The instance layout (16 floats) is mirrored in the sprite VS attributes.
- Look and primitives: `game/ui/hud_kit.*` (palette, text roles, panel, bar with damage trail, keycap, ornament);
  sizes are 1080p px times `Kit::u` (`hudScale()/2`, follows the framebuffer height). Screens: `game/hud.cpp`.
  Glyphs (role emblems, attack, dodge, skull): `game/ui/hud_icons.*`; the skills' painted icons are
  one atlas, `assets/abilities/icons.png` (a row per class, a column per slot), scaled by `game/content/skill_icons.*` (`Game::ensureSkillIcons`; without the file it draws the old flat signs).
  Each icon is a hand-arranged scene in `tools/blender/icons/ability_icons.py` with the game's own models (`icon_stage.py` lights and renders, `icon_paint.py` paints glow, slashes and strokes): strong diagonal, one subject,
  dark corners, one colour per class. Repaint with `python -I tools/blender/icons/ability_icons.py --jobs 3` (about a minute; also after remodelling a weapon that is on one). `mm_icons` shows them at HUD size.
- The bar at the bottom (`game/action_bar.cpp`: stats, class emblem with level and XP ring, skills, health and energy below them, purse) reads its stats from
  `game/sim/hero_stats.*`: green = raised by a buff, red = lowered. Buff maths live only in the `SkillEffects::*Factor()` functions, shared by combat and display.
  Armour, crit chance, crit damage and healing power are class values (`setCombatStats`, classes.cpp); equipment adds nothing. Scripted damage ignores armour and
  `TrainingArena` switches crits off (`setCriticalHits`) so ability measurements stay exact. A shield is drawn as the blue end of the health bar (`Kit::bar`).
  Look at it with `--buffs kraft,dampf,tempo,heilung,schild,fluch` or `--buffs alle`.
- Loading picture (`game/ui/loading_screen.*`, art in `assets/ui/`): shown at start and by `Game::switchMap`; every long step of the constructor calls `loading.step(<text>, <bar>)`.
  The log line `Ladezeiten:` gives the real times for the bar positions. Look at it with `--ladebild <png>`, on a journey with `--reise <bezirk>`.
- Developer page of the Escape menu (`game/developer_view.cpp`, `DeveloperEntry` in pause_menu.hpp): look and race, level, all skins, unharmed hero, weather, district, titan phases.
  Open it headless with `--ui entwickler|bezirke|titan|arena`.
  Test arena: `ProvingGround` (`game/sim/proving_ground.*`) is an empty, level field 4 km away from every district with a `WorldSim` and `DistrictWorld` of its own. `Game::enterArena` (`game/proving_view.cpp`) swaps them for the city's,
  which stand still inside `proving_` until `leaveArena`; nothing is saved meanwhile. Client code that asks for the titan's district uses `stageMap()`, not `map_.id`; whatever belongs to the city's picture or people asks `proving_` first.
  Opponents on call: hordes (`horde_trial.cpp`, Ctrl+H, bodies marked `EnemyState::trial`), rival heroes (`WorldSim::callRivals`, `Actor::rival`: hostile, but with the abilities of their class; `heroic` = either side, `duels`, `DUEL_DAMAGE`)
  and every titan (Ctrl+B). `FightRules` limits how many enemies wind up at once (menu "GEGNER GREIFEN AN", `--abwechselnd`), the city runs without. Headless `--simulate arena|arena-held|arena-titan --selbstkampf`.
  `FightMeter` measures how crowded a fight is: `MM_FIGHT_PROBE=horde|titan|duell mm_tests "Messprotokoll der Probe"`.
  `MM_SKILL_PROBE=<class 0..4>,<path -1..2> mm_tests "Messprotokoll was jede"` lets a level 60 bot fight a horde, bosses and a horde in a group, once whole and once without each ability: what an ability is worth, and which the bots never use.
- User-facing HUD strings stay German with ASCII transliteration; `--ui menu|steuerung|klassen|gruppe` opens a
  menu/panel for headless screenshots.

## Steam city

- `game/content/city.*` plans the district (pure function of heightfield + seed; exports `CityLight`,
  `CitySteam`, `cityDungeonSite`, `CityNav`), `buildings.*` is the module kit + `cityInstances()`,
  `materials_city.cpp` the `city` texture set. The district flattens the terrain through
  `Heightfield::plateau` (invariant 1: `plateauMask` exists in C++ and GLSL; UBO binding 5).
- Rendering: `engine/render/static_props.*` + `shaders_city.hpp`. Texture units **16-18** (city albedo,
  normal, aux), SSBO **10** (instances) and **11** (type table) stay bound for the draw shaders;
  compute uses transient SSBO 0-3. Vertex flags `CF_*` (buildings.hpp) are read by `CITY_FS`.
- Instances must stay sorted by piece type (StaticProps sizes each (view, lod, type) range exactly).

## Agentic workflow

- Subagents (`.claude/agents/`): `cpp-reviewer` (diff review against the invariants above),
  `test-writer` (adds tests for sim/engine code), `render-verifier` (screenshots + visual check,
  needs a GPU).
- Skills: `/check`, `/screenshot`, `/feature <task>` (plan → implement → test → review loop).
- Saved workflows (`.claude/workflows/`, multi-agent, opt-in): `feature` and `review`.

### Coordinated builds (multi-stream features)

For work with several independent parts the main session only coordinates; agents build.

Model tiers (the coordinator's usage budget is the scarce one): the coordinator (Opus) plans, writes briefs, reviews
diffs, runs GL checks and integrates. Delegated work runs on cheaper models, set per agent in `.claude/agents/*.md`
(`model:`) or per spawn (`model` on the Agent call when spawning `general-purpose`):
- **sonnet**: implementation streams with a precise brief (C++/GLSL features, tools, bakers), diff reviews.
- **haiku**: mechanical work: run check.sh / bakes / render batches and summarise, measurement scripts, docs, renames.
- **opus** only after the same stream failed twice on sonnet; say why in the brief. "Open-ended design" alone is
  not a reason.
- Spawn streams as `implementer` (C++/GLSL) or `asset-pipeline` (tools, bakes, assets); their frontmatter pins sonnet.
  Do not use `general-purpose` for streams: without an explicit `model` it inherits the session's Opus.
Briefs for cheaper models must be self-contained: exact files, targets with numbers, interfaces, acceptance checks and
what not to touch, so the agent does not have to rediscover context.

1. **Plan** (coordinator): split the goal into streams with disjoint file ownership and explicit
   interfaces (struct fields, binding points, texture layers, shader branches). Shared hot spots
   (`shaders_mesh.hpp` DYNAMIC_FS, `renderer.cpp`, `game.cpp`, `appearance.cpp`) get a named region per
   stream. Prepare inputs (downloads unpacked into the scratch directory) and the bench baseline.
2. **Build** (parallel): one `implementer` / `asset-pipeline` agent per stream, each in its own worktree
   `../MMAIRPG-<stream>` on `feat/<stream>` from the base branch, with a self-contained brief.
3. **Verify** (per stream): `cpp-reviewer` on the branch diff, `render-verifier` for visuals; send
   confirmed findings back to the stream's agent.
4. **Integrate** (coordinator): merge streams into the base branch in dependency order, resolve the
   region conflicts, run `tools/check.sh`, screenshots and `MM_BENCH_SIZE=1920x1080 tools/bench.sh potato`, then
   remove the worktrees and open/update the PR (never merge PRs without the user).
- CI (`.github/workflows/ci.yml`) runs check.sh with the full client build on Ubuntu.
