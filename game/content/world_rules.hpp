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
/** Same, with nothing growing inside `keepClear` (e.g. the dungeon footprint plus a margin). */
std::vector<mm::PlacementRule> placementRules(const mm::Heightfield& hf, Rect keepClear);
/** CITY: same with several clear rectangles. */
std::vector<mm::PlacementRule> placementRules(const mm::Heightfield& hf, std::vector<Rect> keepClear);

}  // namespace game
