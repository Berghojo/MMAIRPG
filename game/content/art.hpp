#pragma once
#include <cstdint>

#include "engine/gfx/atlas.hpp"

namespace game {

constexpr int ADVENTURER_VARIANTS = 8;

/** Paints every sprite of the game procedurally (no image files). */
mm::SpriteAtlas buildAtlas(uint32_t seed);

}  // namespace game
