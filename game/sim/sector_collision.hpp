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
    /** Where the last refresh found a building in another state; market goods are too small to count. */
    const std::vector<mm::Vec2>& changed() const { return changed_; }

private:
    void noteChanges(const DistrictDef& def, const DistrictStatus& status);

    std::vector<float> floors_;
    std::vector<mm::Collider> obstacles_;
    std::vector<int> buildings_;
    std::vector<StructureState> states_;
    std::vector<mm::Vec2> changed_;
    MapId map_ = MapId::Count;
    int revision_ = -1;
};

mm::Vec2 structurePoint(const StructureDef& def, mm::Vec2 local);

}
