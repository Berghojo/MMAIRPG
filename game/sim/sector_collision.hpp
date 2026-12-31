#pragma once
#include <memory>
#include <vector>

#include "engine/render/vegetation.hpp"
#include "engine/world/authored_scene.hpp"
#include "engine/world/mesh_collision.hpp"
#include "game/sim/district_world.hpp"
#include "game/sim/titan_swath.hpp"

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

    /** All rubble a titan could leave on this map, and whether it lies there now. */
    const std::vector<SwathPiece>& swath() const { return swath_; }
    bool lies(size_t piece) const { return piece < laid_.size() && laid_[piece] != 0; }
    /** What came down with the last refresh, or nothing. */
    const mm::MeshCollisionBvh* freshRubble() const { return freshRubble_.get(); }

private:
    void planSwath(mm::MeshCollisionBvh& ground, const DistrictDef& def, float referenceHeight);
    std::vector<uint8_t> laidNow(const DistrictDef& def, const DistrictStatus& status) const;
    void laySwath(const DistrictDef& def, const DistrictStatus& status, mm::MeshCollisionBvh& overlay);
    void noteChanges(const DistrictDef& def, const DistrictStatus& status);

    std::vector<float> floors_;
    std::vector<mm::Collider> obstacles_;
    std::vector<int> buildings_;
    std::vector<StructureState> states_;
    std::vector<mm::Vec2> changed_;
    std::vector<SwathPiece> swath_;
    std::vector<uint8_t> laid_;
    std::shared_ptr<const mm::MeshCollisionBvh> freshRubble_;
    MapId map_ = MapId::Count;
    int revision_ = -1;
};

mm::Vec2 structurePoint(const StructureDef& def, mm::Vec2 local);
/** Height up to which the walls of a house stand, for the picture and for whoever runs into them. */
float standingLevel(const StructureDef& house, const StructureStatus& status);

}
