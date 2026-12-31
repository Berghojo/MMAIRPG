cmake_minimum_required(VERSION 3.20)
project(MMAIRPG VERSION 0.4.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

option(MM_BUILD_CLIENT "Build the graphical client (needs GLFW + OpenGL 4.5)" ON)
option(MM_BUILD_TESTS "Build unit tests" ON)
option(MM_NATIVE "Optimise for the build machine's CPU (-march=native)" OFF)
option(MM_PORTABLE "Client that finds its assets beside itself and needs no installed runtime (tools/package.ps1)" OFF)

set(MM_ASSETS ${CMAKE_CURRENT_SOURCE_DIR}/assets)
if(MM_PORTABLE)
  set(MM_ASSETS assets)
  set(CMAKE_MSVC_RUNTIME_LIBRARY MultiThreaded)
endif()

if(MSVC)
  set(MM_WARNINGS /W4 /permissive- /utf-8)
  add_compile_definitions(NOMINMAX _CRT_SECURE_NO_WARNINGS WIN32_LEAN_AND_MEAN)
else()
  set(MM_WARNINGS -Wall -Wextra -Wpedantic -Wshadow -Wno-missing-field-initializers)
  if(MM_NATIVE)
    add_compile_options(-march=native)
  endif()
endif()
find_package(Threads REQUIRED)

# stb_truetype (third party, font files -> glyph outlines): implementation in one file, warnings off for it only
add_library(mm_stb STATIC third_party/stb/stb_truetype_impl.cpp third_party/stb/stb_vorbis_impl.cpp)
target_include_directories(mm_stb PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_options(mm_stb PRIVATE $<IF:$<CXX_COMPILER_ID:MSVC>,/w,-w>)

# ---------------------------------------------------------------------------
# Engine core: no GPU (servers, tools, tests)
add_library(mm_core STATIC
  engine/core/noise.cpp
  engine/core/jobs.cpp
  engine/gfx/image.cpp
  engine/gfx/font_atlas.cpp
  engine/terrain/heightfield.cpp
  engine/world/mesh_collision.cpp
  engine/world/bounce_bake.cpp
  engine/world/terrain_grid.cpp
  engine/world/navmesh.cpp
  engine/world/authored_scene.cpp
  engine/render/texgen.cpp
  engine/render/texcodec.cpp
  engine/render/texture_budget.cpp
  engine/render/scan_material.cpp
  engine/render/mesh.cpp
  engine/render/glb_loader.cpp
  engine/render/hardsurface.cpp
  engine/render/isosurface.cpp
  engine/render/simplify.cpp
  engine/render/gaslight_math.cpp
  engine/render/art_style.cpp
  engine/anim/skeleton.cpp
  engine/anim/clip.cpp
  engine/net/interpolation.cpp
  engine/audio/mixer.cpp
  engine/audio/music.cpp
  engine/audio/ogg.cpp
  engine/audio/sounds.cpp
  engine/audio/reverb.cpp
  engine/audio/wav.cpp
)
target_include_directories(mm_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(mm_core PUBLIC Threads::Threads PRIVATE mm_stb)
target_compile_options(mm_core PRIVATE ${MM_WARNINGS})

# Material recipes (no GPU). Separate so that only material changes re-run the texture bake.
add_library(mm_materials STATIC game/content/materials.cpp game/content/materials_city.cpp)
target_link_libraries(mm_materials PUBLIC mm_core)
target_compile_options(mm_materials PRIVATE ${MM_WARNINGS})

# Offline texture baker: recipes -> mip chains -> BC7/BC5 DDS arrays
add_executable(mm_texbake tools/texbake/main.cpp)
target_link_libraries(mm_texbake PRIVATE mm_materials)
target_compile_options(mm_texbake PRIVATE ${MM_WARNINGS})

# Offline audio check: renders every procedural sound to WAV files (no device)
add_executable(mm_audiorender tools/audiorender/main.cpp)
target_link_libraries(mm_audiorender PRIVATE mm_game_logic mm_core)
target_compile_definitions(mm_audiorender PRIVATE MM_AUDIO_DIR="${CMAKE_CURRENT_SOURCE_DIR}/assets/audio" MM_MUSIC_DIR="${CMAKE_CURRENT_SOURCE_DIR}/assets/music")
target_compile_options(mm_audiorender PRIVATE ${MM_WARNINGS})

# Game content + simulation (no GPU)
add_library(mm_game_logic STATIC
  game/content/meshes.cpp
  game/content/appearance.cpp
  game/content/items.cpp
  game/content/class_sets.cpp
  game/content/relic_looks.cpp
  game/content/custom_character.cpp
  game/content/npc_wardrobe.cpp
  game/content/civil_defs.cpp
  game/content/civil_clothing.cpp
  game/content/npc_appearance.cpp
  game/sim/titan_speech.cpp
  game/sim/boss_speech.cpp
  game/sim/appearance_persistence.cpp
  game/sim/outfit_phase.cpp
  game/content/characters.cpp
  game/content/curved_skin.cpp
  game/content/model_cache.cpp
  game/content/hero_model.cpp
  game/content/humanbody.cpp
  game/content/humanbeard.cpp
  game/content/face_rig.cpp
  game/content/humanface.cpp
  game/content/sculpt_body.cpp
  game/content/sculpt_outfit.cpp
  game/content/model_asset.cpp
  game/content/carved_head.cpp
  game/content/headgear_fit.cpp
  game/content/civil_model.cpp
  game/content/carved_body.cpp
  game/content/garment_asset.cpp
  game/content/weapons.cpp
  game/content/projectile_props.cpp game/content/ability_effects.cpp game/content/current_effects.cpp game/content/battle_drama.cpp game/content/element_effects.cpp game/content/movement_trail.cpp game/content/elemental_surge.cpp game/content/foe_attacks.cpp
  game/content/armour_heavy.cpp
  game/content/armour_light.cpp
  game/content/armour_assets.cpp
  game/content/armour_gear.cpp
  game/content/armour_hips.cpp
  game/content/world_rules.cpp
  game/content/city.cpp
  game/content/city_layouts.cpp
  game/content/maps.cpp game/content/weather.cpp
  game/content/water_map.cpp
  game/content/authored_map.cpp game/content/prop_body.cpp
  game/content/floor_kind.cpp
  game/content/ground_cover.cpp
  game/sim/world_sounds.cpp
  game/content/voice_lines.cpp
  game/content/buildings.cpp
  game/content/buildings_modelled.cpp
  game/content/buildings_interior.cpp
  game/content/interior.cpp
  game/sim/anim_layers.cpp game/sim/loose_body.cpp
  game/content/minimap_map.cpp
  game/content/skill_icons.cpp
  game/sim/character.cpp
  game/sim/travel.cpp
  game/sim/doors.cpp
  game/sim/world_sim.cpp game/sim/hero_stats.cpp game/sim/stat_boost.cpp
  game/sim/dungeon.cpp
  game/sim/instance.cpp
  game/sim/raid.cpp
  game/sim/raid_escape.cpp
  game/sim/raid_view.cpp
  game/sim/nav.cpp
  game/sim/walker.cpp
  game/content/walker_model.cpp
  game/content/raid_boss_models.cpp
  game/sim/npc.cpp game/sim/npc_battle.cpp game/sim/npc_repair.cpp game/sim/npc_oppression.cpp game/sim/street_goods.cpp
  game/sim/stuck_probe.cpp
  game/sim/npc_anim.cpp
  game/sim/npc_body.cpp
  game/sim/clip_anim.cpp
  game/sim/ability.cpp game/sim/classes.cpp game/sim/attack_moves.cpp game/sim/move_forms.cpp game/sim/move_poses.cpp
  game/sim/ability_run.cpp game/sim/ability_movement.cpp game/sim/ability_triggers.cpp game/sim/ability_machines.cpp game/sim/rope_ride.cpp
  game/sim/hook_drones.cpp game/sim/thunder_field.cpp game/sim/legendary_defs.cpp game/sim/equipment.cpp game/sim/legendary_rewards.cpp game/sim/ability_library.cpp game/sim/ability_composer.cpp game/sim/skill_points.cpp game/sim/training_arena.cpp game/sim/combat_net.cpp game/sim/skill_anim.cpp
  game/sim/party.cpp
  game/sim/skills.cpp
  game/sim/enemy_anim.cpp
  game/sim/enemy_motion.cpp
  game/sim/enemy_sim.cpp
  game/sim/enemy_groups.cpp
  game/sim/enemy_abilities.cpp
  game/sim/enemy_rewards.cpp
  game/sim/enemy_wards.cpp
  game/sim/air_combat.cpp
  game/sim/enemy_flight.cpp
  game/sim/enemy_time.cpp
  game/sim/horde_trial.cpp
  game/sim/proving_ground.cpp
  game/sim/frost_sim.cpp
  game/sim/remedy_sim.cpp
  game/sim/bulwark_sim.cpp
  game/sim/blade_sim.cpp
  game/sim/element_sim.cpp
  game/sim/marksman_elements.cpp
  game/sim/path_traits.cpp game/sim/blade_elements.cpp
  game/sim/bulwark_elements.cpp
  game/sim/remedy_elements.cpp
  game/sim/event_sim.cpp game/sim/event_aftermath.cpp game/sim/ally_sim.cpp game/sim/objective_guide.cpp game/sim/ground_marks.cpp
  game/sim/save_game.cpp
  game/content/enemy_defs.cpp
  game/content/event_defs.cpp game/content/ally_defs.cpp game/content/ally_looks.cpp game/content/ally_gear.cpp
  game/content/district_defs.cpp
  game/sim/district_world.cpp
  game/sim/colossal_sim.cpp game/sim/colossal_walk.cpp game/sim/titan_trial.cpp game/sim/boss_navigation.cpp game/sim/open_way.cpp game/sim/reconstruction.cpp game/sim/event_store.cpp game/sim/event_orchestration.cpp game/content/boss_route.cpp
  game/sim/sector_collision.cpp
  game/sim/titan_swath.cpp
  game/content/companion_bodies.cpp
  game/content/enemy_rig.cpp
  game/content/titan_legs.cpp game/content/titan_figure.cpp
  game/content/titan_motion.cpp
  game/content/titan_acting.cpp
  game/content/titan_effects.cpp
  game/content/event_props.cpp game/content/event_traces.cpp
  game/content/titan_entrance.cpp game/content/boss_intro.cpp
  game/content/death_show.cpp
  game/sim/bots.cpp game/sim/footing.cpp
  game/ui/controls.cpp
  game/ui/pause_menu.cpp
  game/ui/hero_menu.cpp
  game/ui/appearance_menu.cpp
  game/ui/evolution_menu.cpp
  game/ui/legendary_menu.cpp
  game/ui/hud_icons.cpp
)
set(MM_CHARACTER_STAMP_HEADER "${CMAKE_BINARY_DIR}/generated/character_code_stamp.hpp")
execute_process(COMMAND ${CMAKE_COMMAND} -DSRC_DIR=${CMAKE_CURRENT_SOURCE_DIR} -DOUT_FILE=${MM_CHARACTER_STAMP_HEADER}
                        -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/character_stamp.cmake)
add_custom_target(mm_character_stamp
  COMMAND ${CMAKE_COMMAND} -DSRC_DIR=${CMAKE_CURRENT_SOURCE_DIR} -DOUT_FILE=${MM_CHARACTER_STAMP_HEADER}
          -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/character_stamp.cmake
  BYPRODUCTS ${MM_CHARACTER_STAMP_HEADER})
add_dependencies(mm_game_logic mm_character_stamp)
target_include_directories(mm_game_logic PRIVATE "${CMAKE_BINARY_DIR}/generated")
target_link_libraries(mm_game_logic PUBLIC mm_core mm_materials)
target_compile_definitions(mm_game_logic PUBLIC MM_SOURCE_ASSETS="${MM_ASSETS}"
                                             MM_SOURCE_ASSET_DIR="${MM_ASSETS}")
target_compile_options(mm_game_logic PRIVATE ${MM_WARNINGS})

# GPU-free character inspection: build costs and CPU-rasterised orthographic views (PNG)
add_executable(mm_charview tools/charview/main.cpp tools/charview/ally_bodies.cpp)
target_link_libraries(mm_charview PRIVATE mm_game_logic)
target_compile_options(mm_charview PRIVATE ${MM_WARNINGS})
add_executable(mm_icons tools/iconview/main.cpp)
target_link_libraries(mm_icons PRIVATE mm_game_logic)
target_compile_options(mm_icons PRIVATE ${MM_WARNINGS})
add_executable(mm_eventsites tools/eventsites/main.cpp)
target_link_libraries(mm_eventsites PRIVATE mm_game_logic)
target_compile_options(mm_eventsites PRIVATE ${MM_WARNINGS})
add_executable(mm_abilities tools/abilityview/main.cpp)
target_link_libraries(mm_abilities PRIVATE mm_game_logic)
target_compile_options(mm_abilities PRIVATE ${MM_WARNINGS})

# Headless stuck diagnostic: townsfolk and hostiles for a few simulated minutes (no GPU)
add_executable(mm_stuckprobe tools/stuckprobe/main.cpp)
target_link_libraries(mm_stuckprobe PRIVATE mm_game_logic)
target_compile_options(mm_stuckprobe PRIVATE ${MM_WARNINGS})

# ---------------------------------------------------------------------------
if(MM_BUILD_CLIENT)
  find_package(OpenGL QUIET)
  find_package(glfw3 3.3 QUIET)
  if(NOT glfw3_FOUND)
    message(STATUS "GLFW nicht gefunden - wird via FetchContent geladen")
    include(FetchContent)
    set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
    set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
    set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
    set(GLFW_INSTALL OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(glfw GIT_REPOSITORY https://github.com/glfw/glfw.git GIT_TAG 3.4 GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(glfw)
  endif()

  add_library(mm_gfx STATIC
    engine/gfx/gl.cpp
    engine/gfx/gpu.cpp
    engine/gfx/shader.cpp
    engine/gfx/texture.cpp
    engine/gfx/camera.cpp
    engine/gfx/sprite_batch.cpp
    engine/gfx/font.cpp
    engine/render/mesh_pool.cpp
    engine/render/material_arrays.cpp
    engine/render/ibl.cpp
    engine/render/pbr_material.cpp
    engine/render/texture_stream.cpp
    engine/render/atmosphere.cpp
    engine/render/gaslight.cpp
    engine/render/bounce_field.cpp
    engine/render/vegetation.cpp
    engine/render/static_props.cpp
    engine/render/grass.cpp
    engine/render/renderer.cpp
    engine/render/renderer_pbr.cpp
    engine/terrain/terrain_renderer.cpp
    engine/platform/window.cpp
    engine/platform/failure_report.cpp
  )
  target_link_libraries(mm_gfx PUBLIC mm_core glfw)
  if(TARGET OpenGL::GL)
    target_link_libraries(mm_gfx PUBLIC OpenGL::GL)
  endif()
  target_compile_options(mm_gfx PRIVATE ${MM_WARNINGS})

  # miniaudio (third party): its implementation in one file with warnings off for that file only
  add_library(mm_miniaudio STATIC third_party/miniaudio/miniaudio_impl.cpp)
  target_include_directories(mm_miniaudio PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
  target_compile_options(mm_miniaudio PRIVATE $<IF:$<CXX_COMPILER_ID:MSVC>,/w,-w>)
  if(UNIX)
    target_link_libraries(mm_miniaudio PUBLIC Threads::Threads ${CMAKE_DL_LIBS} m)
  else()
    target_link_libraries(mm_miniaudio PUBLIC Threads::Threads)
  endif()

  add_executable(mmairpg game/main.cpp game/game.cpp game/audio_view.cpp game/world_sounds_view.cpp game/impact_view.cpp game/speech_view.cpp game/battle_speech.cpp game/atmosphere.cpp game/projectile_models.cpp game/pbr_assets.cpp game/world_stream.cpp game/hud.cpp game/action_bar.cpp game/raid_hud.cpp game/ui/hud_kit.cpp game/ui/loading_screen.cpp game/developer_view.cpp game/proving_view.cpp game/dungeon_view.cpp game/walker_view.cpp game/enemy_view.cpp game/enemy_hud.cpp game/enemy_scene.cpp game/event_view.cpp game/event_scene.cpp game/event_traces_view.cpp game/raid_boss_view.cpp game/hero_view.cpp game/appearance_view.cpp game/evolution_view.cpp game/crowd.cpp game/civilian_view.cpp game/ally_view.cpp game/battle_view.cpp game/battle_motes.cpp game/civilian_showcase.cpp game/minimap.cpp game/ui/brass_kit.cpp game/district_view.cpp game/titan_view.cpp game/titan_strikes.cpp game/foe_strikes.cpp game/titan_entrance_view.cpp game/boss_intro_view.cpp game/death_view.cpp game/street_goods_view.cpp game/district_hud.cpp game/legendary_view.cpp
               engine/audio/device.cpp)
  target_link_libraries(mmairpg PRIVATE mm_gfx mm_game_logic mm_miniaudio)
  target_compile_definitions(mmairpg PRIVATE MM_AUDIO_DIR="${MM_ASSETS}/audio" MM_MUSIC_DIR="${MM_ASSETS}/music"
                                            MM_FONT_DIR="${MM_ASSETS}/fonts")
  target_compile_options(mmairpg PRIVATE ${MM_WARNINGS})

  set(MM_TEX_DIR ${MM_ASSETS}/textures/scans)
  target_compile_definitions(mmairpg PRIVATE MM_ASSET_DIR="${MM_TEX_DIR}")

  option(MM_FETCH_TEXTURES "Add the fetch_textures target (downloads ~400 MB of CC0 scans, needs uv or Python with Pillow + NumPy)" OFF)
  if(MM_FETCH_TEXTURES)
    set(MM_TEX_DL_DIR "" CACHE PATH "Download directory for the scans (outside the source tree; untrusted data)")
    set(MM_TEX_SCAN_RES "2k" CACHE STRING "Scan resolution: 2k or 4k")
    if(NOT MM_TEX_DL_DIR)
      message(FATAL_ERROR "MM_FETCH_TEXTURES braucht -DMM_TEX_DL_DIR=<Verzeichnis ausserhalb des Repos>")
    endif()
    find_program(MM_UV uv)
    if(MM_UV)
      set(MM_TEX_PY ${MM_UV} run -q --with pillow --with numpy python -I)
    else()
      find_package(Python3 REQUIRED COMPONENTS Interpreter)
      set(MM_TEX_PY ${Python3_EXECUTABLE} -I)
    endif()
    add_custom_target(fetch_textures
      COMMAND ${MM_TEX_PY} ${CMAKE_CURRENT_SOURCE_DIR}/tools/fetch_textures.py all --dl ${MM_TEX_DL_DIR}
              --texbake $<TARGET_FILE:mm_texbake> --out ${MM_TEX_DIR} --res ${MM_TEX_SCAN_RES}
      USES_TERMINAL VERBATIM)
    add_dependencies(fetch_textures mm_texbake)
  endif()
endif()

if(MM_BUILD_TESTS)
  enable_testing()
  add_executable(mm_tests tests/test_main.cpp tests/test_core.cpp tests/test_engine.cpp tests/test_game.cpp tests/test_abilities.cpp tests/test_hero_stats.cpp tests/test_evolution.cpp tests/test_bulwark_elements.cpp tests/test_blade_elements.cpp tests/test_path_nodes.cpp tests/test_path_tiers.cpp tests/test_attack_forms.cpp tests/test_move_forms.cpp tests/test_enemies.cpp tests/test_motion.cpp tests/test_titan_shows.cpp tests/test_foe_attacks.cpp tests/test_horde.cpp tests/test_proving_ground.cpp tests/test_events.cpp tests/test_allies.cpp tests/test_drama.cpp tests/test_street_goods.cpp tests/test_save.cpp tests/test_npc.cpp tests/test_audio.cpp tests/test_anim.cpp tests/test_anim_probe.cpp tests/test_stiffness.cpp tests/test_menu.cpp tests/test_hero_menu.cpp tests/test_hardsurface.cpp tests/test_maps.cpp tests/test_appearance.cpp tests/test_civil.cpp tests/test_districts.cpp tests/test_legendary.cpp tests/test_relics.cpp tests/test_legendary_menu.cpp tests/test_weather.cpp tests/test_remedy_elements.cpp tests/test_marksman_elements.cpp)
  target_link_libraries(mm_tests PRIVATE mm_game_logic)
  target_compile_definitions(mm_tests PRIVATE MM_FONT_DIR="${CMAKE_CURRENT_SOURCE_DIR}/assets/fonts"
                                              MM_AUDIO_DIR="${CMAKE_CURRENT_SOURCE_DIR}/assets/audio" MM_MUSIC_DIR="${CMAKE_CURRENT_SOURCE_DIR}/assets/music"
                                              MM_SCAN_DIR="${CMAKE_CURRENT_SOURCE_DIR}/assets/textures/scans")
  target_compile_options(mm_tests PRIVATE ${MM_WARNINGS})
  add_test(NAME mm_tests COMMAND mm_tests)
endif()
