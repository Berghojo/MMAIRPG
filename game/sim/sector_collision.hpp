#pragma once
#include <vector>

#include "engine/render/vegetation.hpp"
#include "engine/world/authored_scene.hpp"
#include "engine/world/mesh_collision.hpp"
#include "game/sim/district_world.hpp"

namespace game {

class SectorCollision {
public:
    bool refresh(mm::MeshCollisionBvh& ground, const mm::AuthoredScene& scene, const DistrictWorld& world, MapId map, float referenceHeight);
    bool outdated(const DistrictWorld& world, MapId map) const;
    const std::vector<float>& floors() const { return floors_; }
    const std::vector<mm::Collider>& obstacles() const { return obstacles_; }

    const std::vector<int>& buildings() const { return buildings_; }

private:
    std::vector<float> floors_;
    std::vector<mm::Collider> obstacles_;
    std::vector<int> buildings_;
    MapId map_ = MapId::Count;
    int revision_ = -1;
};

mm::Vec2 structurePoint(const StructureDef& def, mm::Vec2 local);

}
