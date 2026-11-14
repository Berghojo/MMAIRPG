#pragma once
#include <cstdint>

#include "engine/gfx/atlas.hpp"

namespace game {

constexpr int ADVENTURER_VARIANTS = 8;

enum class Weapon { None, Sword, Staff, Axe };

/** Colours of a humanoid; shared by the 2D sprites and the 3D voxel characters. */
struct Palette {
    uint32_t skin, hair, tunic, tunicDark, belt, pants, boots;
    Weapon weapon = Weapon::None;
    uint32_t eyes = 0x1c1a24;
};

Palette heroPalette();
Palette skeletonPalette();
Palette adventurerPalette(uint32_t seed, int variant);

/** Paints every sprite of the game procedurally (no image files). */
mm::SpriteAtlas buildAtlas(uint32_t seed);

}  // namespace game
