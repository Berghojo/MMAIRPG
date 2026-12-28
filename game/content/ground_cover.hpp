#pragma once
#include <string>
#include <vector>

#include "engine/render/ground_plants.hpp"
#include "engine/world/mesh_collision.hpp"
#include "engine/world/terrain_grid.hpp"
#include "game/content/maps.hpp"

namespace game {

enum class GroundPlant : uint8_t { None, Lawn, Field, Scrub, Gravel, Glow, Count };

GroundPlant plantOn(const std::string& groundMaterial, MapId map);
std::vector<mm::PlantLook> plantLooks();

/** What grows where on an authored map: the drawn ground, unless paving, a floor, a prop or water lies on it. */
class GroundCover {
public:
    GroundCover(std::shared_ptr<const mm::TerrainGrid> terrain, const std::vector<std::string>& materials, const mm::MeshCollisionBvh& collision,
                const WaterMap& water, MapId map);
    mm::PlantSpot at(float x, float z) const;

private:
    std::shared_ptr<const mm::TerrainGrid> terrain_;
    std::vector<GroundPlant> plants_;
    const mm::MeshCollisionBvh& collision_;
    const WaterMap& water_;
};

}  // namespace game
