set(FILES
  game/content/appearance.hpp
  game/content/appearance.cpp
  game/content/items.hpp
  game/content/items.cpp
  game/content/characters.hpp
  game/content/characters.cpp
  game/content/humanbody.hpp
  game/content/humanbody.cpp
  game/content/humanbeard.hpp
  game/content/humanbeard.cpp
  game/content/humanface.hpp
  game/content/humanface.cpp
  game/content/sculpt.hpp
  game/content/sculpt_body.cpp
  game/content/sculpt_outfit.cpp
  game/content/model_asset.hpp
  game/content/model_asset.cpp
  game/content/garment_asset.hpp
  game/content/garment_asset.cpp
  game/content/weapons.cpp
  game/content/armour_kit.hpp
  game/content/armour_assets.cpp
  game/content/carved_head.hpp
  game/content/carved_head.cpp
  game/content/carved_body.hpp
  game/content/carved_body.cpp
  game/content/headgear_fit.hpp
  game/content/headgear_fit.cpp
  game/content/class_sets.hpp
  game/content/class_sets.cpp
  game/content/relic_looks.hpp
  game/content/relic_looks.cpp
  game/content/armour_heavy.cpp
  game/content/armour_light.cpp
  game/content/armour_gear.cpp
  game/content/armour_hips.cpp
  game/content/npc_wardrobe.hpp
  game/content/npc_wardrobe.cpp
  engine/render/hardsurface.hpp
  engine/render/hardsurface.cpp
  engine/render/isosurface.hpp
  engine/render/isosurface.cpp
  engine/render/simplify.hpp
  engine/render/simplify.cpp
  engine/anim/skeleton.hpp
  engine/anim/skeleton.cpp
)
set(MANIFEST "")
foreach(REL ${FILES})
  set(FULL "${SRC_DIR}/${REL}")
  if(EXISTS "${FULL}")
    file(SHA256 "${FULL}" H)
    string(APPEND MANIFEST "${REL}:${H}\n")
  endif()
endforeach()
string(SHA256 DIGEST "${MANIFEST}")
string(SUBSTRING "${DIGEST}" 0 16 STAMP_HEX)
set(CONTENT "#pragma once\n#include <cstdint>\ninline constexpr uint64_t MM_CHARACTER_CODE_STAMP = 0x${STAMP_HEX}ull;\n")
set(OLD "")
if(EXISTS "${OUT_FILE}")
  file(READ "${OUT_FILE}" OLD)
endif()
if(NOT OLD STREQUAL CONTENT)
  get_filename_component(OUT_DIR "${OUT_FILE}" DIRECTORY)
  file(MAKE_DIRECTORY "${OUT_DIR}")
  file(WRITE "${OUT_FILE}" "${CONTENT}")
endif()
