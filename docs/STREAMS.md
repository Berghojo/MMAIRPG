# Running streams: handoff (2026-11-25, updated 19:20 UTC)

Coordinator notes so a fresh session can continue. Base branch `playtest` (push only there). Every stream lives in its
own local worktree `/home/user/MMAIRPG-<stream>` on `feat/<stream>`, branched from playtest. Feature branches are NOT
pushed (only playtest may be pushed without asking), so they exist only in this container: if the container is
replaced they are lost. All streams were stopped at the same moment by the account usage limit; unfinished work was
saved as a `WIP:` commit on each branch (unreviewed, may not build). Continue each stream from its branch tip, then
squash/amend the WIP commit into proper commits.

Common rules for every stream (put them in each brief): read CLAUDE.md; no comments in code (only
`// cppcheck-suppress` and `// GASLIGHT`); German user strings/test names with ae/oe/ue; deterministic GL-free
game/sim + game/content; gate `xvfb-run -a -s "-screen 0 1280x720x24" tools/check.sh --static` green before each
commit; headless renders `MM_GPU=software xvfb-run -a -s "-screen 0 1280x720x24" ./build-check/mmairpg --seed 1337
--size 960x540 --frames 60 --no-audio [--no-hud] --screenshot <png> <args>`; commit trailer lines from the session's
attribution reminder; never touch other worktrees; never push or merge. The machine has 4 cores: run at most ~4
streams at once.

Design docs: `docs/ANIMATION.md` (animation fixes + automatic motion authoring), `docs/KARTEN.md` (maps linked by
lifts, Atoxic, terraced city), `docs/TODO.md` (open work), concept sheets `docs/concept/city_aetherhaven.png`,
`city_atoxic_underground.png`, `raid_atoxic_reaktor.png`.

Merged into playtest (reviewed, gate green): steam-walker, piece-editor, interiors, npc-pieces, raid-hud. Their
worktrees are removed. Raid-Simulation after all merges: 679 s, 1 death, 0 wipes.

## State per stream (rows of merged streams are history)

| Stream | Request | Commits on branch | State / what is left |
|--------|---------|-------------------|----------------------|
| `steam-walker` | #8 steam robot walker | 47d6edd walker, d405e95 model tests, f01a4dd townsfolk avoid feet, WIP cda4340 | Feature done and reviewed. WIP = review fixes in progress: (1) `NpcSim::pushOutOfMovingObstacles` (npc.cpp) must not push NPCs into `world_.blocked` (slide along the circle, else keep the pre-push position; test with a foot ~1 m from a wall); (2) `pushActorsOutOfWalker` (world_sim.cpp) skip airborne actors well above the foot, re-snap grounded y; (3) optional two-pass resolution against all feet; (4) remove the comments/region tags it added (`// ---- WALKER ...`, `// WALKER`, the walkerTime field comment -> rename field). Then merge first. |
| `piece-editor` | #13 piece colour editor | 134ca14 colour column, de0fc04 `--anlegen` sets a channel, a231c05 empty slots | Was finishing screenshots (1080p with a worn head item) and the report. Check tests in tests/test_hero_menu.cpp, `--ui farben`, render, review, merge. |
| `npc-pieces` | #11 NPC piece library | c1a8783 seeded per-role piece library (game/content/npc_wardrobe.*), 253227d trim mesh budget to 34 models, WIP 929ed5f (npc_wardrobe.cpp tweak) | Was running the full check, market-square after-shot and a startup-time note. Note: steam-walker also edits game/sim/npc.cpp (moving obstacles), different region. |
| `interiors` | #5 walkable house interiors | WIP 3a8a22c only (new buildings_interior.*, kit_mesh.hpp, edits in buildings/city/interior/game.cpp/tests) | Mid-implementation. Brief: hollow ground storeys, open exterior door bays, floor/ceiling/partitions, furniture kit pieces per FurnitureKind (2 LODs, ~60-80 m max distance), lamp per room exported as city lights (watch the static light SSBO capacity), `HOUSES_WALKABLE = true`, camera kept inside rooms (CityPlan::interiorAt), instances sorted by piece, tests (door-to-room line not blocked, sorted, deterministic), screenshots street + inside. Owns game/content/interior.*, buildings*.*, city.* (lights/collision), one camera function in game.cpp. |
| `anim-runtime` | docs/ANIMATION.md Teil 1 (R0-R5) | WIP ff28027 (motion_metrics.*, motion_script.*, contact_sheet.*, filmstrip wiring) | Was at R0: `--filmstreifen <folge>` (lauf, wende, ausweichen, angriff, treffer, tod) + contact sheet + GPU-free metrics (foot slide, penetration, CoM outside support, jerk). Then R1 inertialised transitions, R2 stop/pivot/start steps, R3 hit reaction springs, R4 capture-point stumble steps, R5 verlet ragdoll death. One commit per item with before/after metrics and filmstrips. Owns character.*, anim_layers.*, motion_metrics.*, anim physics, filmstrip regions in game.cpp/main.cpp. Must not touch skill_anim.* internals. |
| `motion-bake` | docs/ANIMATION.md Teil 2 stages 2-3 | WIP 3ff1bdc (engine/anim/bvh.*, motion_retarget.*, motion_fit.*, motion_clip.*, tools/motionbake/, skill_anim data path) | Was writing tests. Brief: BVH reader (robust), retarget to HumanoidRig (joint map, bind normalisation, hip-height scale, root motion, foot contacts), fitter through the real animator into SkillPose params (Gauss-Newton/L-BFGS, warm start, residual metric), key reduction to Key{t,v,ease}, time warp to the release frame, .mmo data + runtime path in skill_anim (code fallback), mm_motionbake CLI, tools/fetch_motions.py + manifest (CMU only; never AMASS/HumanML3D/Mixamo), pilot skill bake vs hand version. Must not edit character.* (only a minimal public hook) nor create motion_metrics.*. |
| `raid-bosses` | step 1 of the map/raid plan | WIP 9605454 (raid_boss_models.hpp, raid_boss_parts.hpp, raid_boss_kernwaechter.cpp) | Just started. Brief: three hard-surface machine bosses instead of scaled humanoids (Kernwaechter ~7 m mech with green chest core, piston arms, back cable tentacles; Dampfladung steam artillery with tracking/recoiling barrel, opens while vented; Geistermaschine floating blue-violet spectral machine with wisps), procedural poses from actor state (idle, face target, telegraph-timed wind-up, flinch, break-down death), drawn in new game/raid_boss_view.cpp as DynamicInstances (full Mat4, like the walker's walker_view.cpp), lights/steam, `--raid-boss 0|1|2` skip helper next to skipToFinalBoss, tests, triangle budget < 30k per boss. Do not touch hud.cpp, minimap, bots, dungeon_view.cpp. |
| `raid-hud` | step 2a | none yet | Not started (no changes). Brief: raid frames for 10 in two groups with radiation, player radiation meter, `run.banner` display, "E - Entlueften" at `purgeVentNear`, valve/ring hints with hold progress, boss bar + objective per encounter ("Begegnung n/3"), minimap per encounter (current arena, live sites, fallen tiles); bots: `escapeSegment` must avoid pending/fallen segments, follow formation for 10 from groupOf(slot); tests. Owns hud.cpp, minimap.*, minimap_map.*, hud_kit/icons, bots.cpp, raid.cpp escape helpers only. |

## Merge order and integration
1. steam-walker (after the review fixes), 2. piece-editor, 3. npc-pieces (conflict area: game/sim/npc.cpp - walker's
moving obstacles vs look section), 4. interiors, 5. raid-hud, 6. raid-bosses, 7. anim-runtime, 8. motion-bake
(skill_anim data path on top of the runtime changes). For each: `cpp-reviewer` on `git diff playtest...feat/<s>`, send
confirmed findings back, then merge into playtest with `--no-ff`, run the full gate with xvfb, look at screenshots,
push playtest, remove the worktree. Earlier lesson: combined streams can break each other semantically (skill wind-ups
broke raid ring crews), so run the bot raid test (`Raid-Simulation`) and look at its numbers after each merge.

## Queued after these
- Characters to concept quality (user request, architecture may change): streams `char-geometry` (triangle
  budgets, sculpt resolution, crisp creases), `char-materials` (hard-surface plates with UVs, ornament trim sheet,
  metal/edge-wear shading), `char-outfits` (class outfits against classes_turnaround_all.png), later `char-faces`.
- Raid step 2b (after raid-bosses merges, both touch the dungeon view): reactor shaft verticality (stacked circular
  galleries, glowing green tubes, pipe bundles), wet reflective iron floors, abyss under the control platforms, debris
  and lightning in the collapse, denser machinery dressing.
- City step 3 (after interiors merges): raised centre with a cathedral/palace landmark, a river with stone arch
  bridges, a gothic/baroque stone facade set beside the brick set (Innenstadt), towards #7 terraces.
- docs/KARTEN.md stage 1 (after all streams merge, it moves most of Game::Game): extract `World` per map, `MapId`/`MapDef`.
- docs/TODO.md items not in any stream: art-style decision on a real GPU, scan bakes, lip colour/contrast of bodies,
  Feldscherin look, Aetheria figure, body sheets for the other classes.
