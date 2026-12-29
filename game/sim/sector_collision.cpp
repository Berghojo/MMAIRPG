#include "game/sim/sector_collision.hpp"

#include <algorithm>
#include <cmath>
#include <memory>

#include "game/content/authored_map.hpp"

namespace game {
using namespace mm;

namespace {
constexpr float FLOOR_SEARCH = 1.35f;
constexpr float SUNK_INTO_GROUND = 0.6f;
constexpr float PATCH_LENGTH = 1.6f;
constexpr float STUMP_HEIGHT = 0.5f;
static_assert(STUMP_HEIGHT < Ground::STEP_UP);
constexpr float HEAP_HEIGHT = 1.0f, HEAP_FOOT = 1.4f, HEAP_RUN = 1.35f;

MeshData unitBox() {
    MeshData box;
    const int faces[6][4] = {{0, 1, 3, 2}, {4, 6, 7, 5}, {0, 4, 5, 1}, {2, 3, 7, 6}, {0, 2, 6, 4}, {1, 5, 7, 3}};
    for (int k = 0; k < 8; ++k)
        box.vertex({k & 1 ? 1.0f : -1.0f, k & 2 ? 1.0f : 0.0f, k & 4 ? 1.0f : -1.0f}, {0, 1, 0}, 0, 0);
    for (const auto& f : faces)
        for (const int corner : {0, 2, 1, 0, 3, 2}) box.indices.push_back(uint32_t(f[corner]));
    return box;
}

MeshData rubbleSlope(const SolidBox& heap) {
    MeshData slope;
    const float spread = (heap.height + HEAP_FOOT) * HEAP_RUN;
    for (int k = 0; k < 8; ++k) {
        const bool top = (k & 2) != 0;
        const Vec2 half = top ? heap.half : heap.half + Vec2{spread, spread};
        slope.vertex({k & 1 ? half.x : -half.x, top ? heap.height : -HEAP_FOOT, k & 4 ? half.y : -half.y}, {0, 1, 0}, 0, 0);
    }
    slope.indices = unitBox().indices;
    return slope;
}

void addPatches(const StructureDef& def, const SolidBox& box, std::vector<Collider>& out) {
    const bool alongX = box.half.x >= box.half.y;
    const float length = alongX ? box.half.x : box.half.y, radius = alongX ? box.half.y : box.half.x;
    const int patches = std::max(1, int(std::ceil((length - radius) / std::max(radius, PATCH_LENGTH))) + 1);
    for (int i = 0; i < patches; ++i) {
        const float t = patches == 1 ? 0.0f : (float(i) / float(patches - 1) * 2.0f - 1.0f) * std::max(0.0f, length - radius);
        const Vec2 at = structurePoint(def, box.at + (alongX ? Vec2{t, 0} : Vec2{0, t}));
        Collider c{};
        c.x = at.x;
        c.z = at.y;
        c.radius = radius;
        out.push_back(c);
    }
}

std::vector<RazedBuilding> razedBuildings(const DistrictDef& def, const DistrictStatus& status, const std::vector<int>& buildings) {
    std::vector<RazedBuilding> out;
    for (size_t i = 0; i < def.structures.size(); ++i) {
        const float share = status.structures[i].standingShare();
        if (buildings[i] < 0 || share >= 1) continue;
        const StructureDef& s = def.structures[i];
        out.push_back({buildings[i], s.base + std::max(STUMP_HEIGHT, share * (s.roof - s.base))});
    }
    return out;
}
}

Vec2 structurePoint(const StructureDef& def, Vec2 local) {
    const float s = std::sin(def.yaw), c = std::cos(def.yaw);
    return def.at + Vec2{local.x * c + local.y * s, local.y * c - local.x * s};
}

bool SectorCollision::outdated(const DistrictWorld& world, MapId map) const {
    return map != map_ || (world.def(map) && world.status(map).structureRevision != revision_);
}

void SectorCollision::noteChanges(const DistrictDef& def, const DistrictStatus& status) {
    changed_.clear();
    states_.resize(def.structures.size(), StructureState::Intact);
    for (size_t i = 0; i < states_.size(); ++i) {
        const StructureState state = status.structures[i].state();
        if (state != states_[i] && !def.structures[i].furnishing) changed_.push_back(def.structures[i].at);
        states_[i] = state;
    }
}

bool SectorCollision::refresh(MeshCollisionBvh& ground, const AuthoredScene& scene, const DistrictWorld& world, MapId map, float referenceHeight) {
    const DistrictDef* def = world.def(map);
    if (!def) {
        map_ = map;
        floors_.clear();
        obstacles_.clear();
        buildings_.clear();
        ground.setOverlay(nullptr);
        ground.setRazed({});
        return false;
    }
    const DistrictStatus& status = world.status(map);
    if (map == map_ && status.structureRevision == revision_) return false;
    if (map != map_) {
        states_.clear();
        ground.setOverlay(nullptr);
        buildings_.clear();
        for (const StructureDef& s : def->structures) buildings_.push_back(s.house() ? buildingIndex(scene, s.building) : -1);
        floors_.assign(def->structures.size(), referenceHeight);
        for (size_t i = 0; i < floors_.size(); ++i) {
            float y = 0;
            const Vec2 at = def->structures[i].at;
            if (def->structures[i].house()) floors_[i] = def->structures[i].base;
            else if (ground.groundHeight(at.x, at.y, referenceHeight, FLOOR_SEARCH, y)) floors_[i] = y;
        }
    }
    map_ = map;
    revision_ = status.structureRevision;
    noteChanges(*def, status);
    obstacles_.clear();
    static const MeshData BOX = unitBox();
    auto overlay = std::make_shared<MeshCollisionBvh>();
    for (size_t i = 0; i < def->structures.size(); ++i) {
        const StructureDef& s = def->structures[i];
        for (const SolidBox& box : s.solid[size_t(status.structures[i].state())]) {
            const Vec2 at = structurePoint(s, box.at);
            const Mat4 turn = Mat4::rotate(Quat::axisAngle({0, 1, 0}, s.yaw));
            if (s.house() && box.height < HEAP_HEIGHT) {
                overlay->addMesh(rubbleSlope(box), Mat4::translate({at.x, floors_[i], at.y}) * turn, COL_WALKABLE, uint8_t(FloorKind::Stone));
                addPatches(s, box, obstacles_);
                continue;
            }
            const Mat4 place = Mat4::translate({at.x, floors_[i] - SUNK_INTO_GROUND, at.y}) * turn *
                               Mat4::scale({box.half.x, box.height + SUNK_INTO_GROUND, box.half.y});
            overlay->addMesh(BOX, place, COL_WALKABLE | COL_SOLID, uint8_t(s.struck));
            addPatches(s, box, obstacles_);
        }
    }
    overlay->build();
    ground.setOverlay(std::move(overlay));
    ground.setRazed(razedBuildings(*def, status, buildings_));
    return true;
}

}
