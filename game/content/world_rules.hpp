#pragma once
#include <vector>

#include "engine/render/mesh.hpp"
#include "engine/render/vegetation.hpp"
#include "engine/terrain/heightfield.hpp"
#include "game/sim/dungeon.hpp"

namespace game {

enum VegType { VT_SPRUCE = 0, VT_BIRCH, VT_ROCK_BIG, VT_ROCK_SMALL, VEG_TYPES };

struct VegetationMeshes {
    mm::MeshData lod0, lod1;
    float lodDistance, maxDistance, collisionRadius;
};

std::vector<VegetationMeshes> buildVegetationMeshes(uint32_t seed);
/** Where trees and rocks grow (pure functions of the heightfield -> deterministic everywhere). */
std::vector<mm::PlacementRule> placementRules(const mm::Heightfield& hf);
/** Same, with nothing growing inside the `keepClear` rectangles (city district, dungeon headframe). */
std::vector<mm::PlacementRule> placementRules(const mm::Heightfield& hf, const std::vector<Rect>& keepClear);

}  // namespace game
