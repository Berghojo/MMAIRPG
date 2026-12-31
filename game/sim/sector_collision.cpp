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
constexpr float WALLS_BEHIND_SCAFFOLD = 4.0f;
constexpr float SCAFFOLD_POLE_X = 2.0f, SCAFFOLD_POLE_Z = 0.7f, SCAFFOLD_POLE = 0.09f, SCAFFOLD_DECK = 3.38f, SCAFFOLD_PLANKS = 0.08f;
constexpr float SCAFFOLD_DECK_X = 2.1f, SCAFFOLD_DECK_Z = 0.65f;
constexpr float TRAMPLING_STEP = 3.0f, SWATH_SHARE = 0.75f;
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
        if (buildings[i] < 0 || status.structures[i].standingShare() >= 1) continue;
        out.push_back({buildings[i], standingLevel(def.structures[i], status.structures[i])});
    }
    return out;
}

bool hasScaffold(const StructureStatus& status) { return status.rebuilding && status.buildStage() > 0; }

const std::vector<SolidBox>& solidBoxes(const StructureDef& def, const StructureStatus& status) {
    const bool stillRubble = status.rebuilding && !hasScaffold(status);
    return def.solid[size_t(stillRubble ? StructureState::Destroyed : status.state())];
}

void addScaffold(const StructureDef& house, const StructurePiece& piece, const MeshData& box, MeshCollisionBvh& overlay, std::vector<Collider>& obstacles) {
    const Vec2 at = structurePoint(house, piece.at);
    const Mat4 bay = Mat4::translate({at.x, house.base, at.y}) * Mat4::rotate(Quat::axisAngle({0, 1, 0}, house.yaw + piece.yaw)) * Mat4::scale({piece.scale, piece.scale, piece.scale});
    for (const float x : {-SCAFFOLD_POLE_X, SCAFFOLD_POLE_X})
        for (const float z : {-SCAFFOLD_POLE_Z, SCAFFOLD_POLE_Z}) {
            overlay.addMesh(box, bay * Mat4::translate({x, -SUNK_INTO_GROUND, z}) * Mat4::scale({SCAFFOLD_POLE, SCAFFOLD_DECK + SUNK_INTO_GROUND, SCAFFOLD_POLE}), COL_SOLID, uint8_t(FloorKind::Wood));
            const Vec3 foot = bay.transformPoint({x, 0, z});
            Collider pole{};
            pole.x = foot.x, pole.z = foot.z, pole.radius = SCAFFOLD_POLE * piece.scale;
            obstacles.push_back(pole);
        }
    overlay.addMesh(box, bay * Mat4::translate({0, SCAFFOLD_DECK, 0}) * Mat4::scale({SCAFFOLD_DECK_X, SCAFFOLD_PLANKS, SCAFFOLD_DECK_Z}), COL_WALKABLE | COL_SOLID, uint8_t(FloorKind::Wood));
}
}

float standingLevel(const StructureDef& house, const StructureStatus& status) {
    const float whole = house.roof - house.base, share = status.standingShare();
    if (share >= 1) return house.roof;
    const float least = hasScaffold(status) ? std::min(WALLS_BEHIND_SCAFFOLD, whole) : STUMP_HEIGHT;
    return house.base + std::max(least, share * whole);
}

Vec2 structurePoint(const StructureDef& def, Vec2 local) {
    const float s = std::sin(def.yaw), c = std::cos(def.yaw);
    return def.at + Vec2{local.x * c + local.y * s, local.y * c - local.x * s};
}

bool SectorCollision::outdated(const DistrictWorld& world, MapId map) const {
    const DistrictDef* def = world.def(map);
    return map != map_ || (def && (world.status(map).structureRevision != revision_ || laidNow(*def, world.status(map)) != laid_));
}

void SectorCollision::planSwath(MeshCollisionBvh& ground, const DistrictDef& def, float referenceHeight) {
    swath_.clear(), laid_.clear();
    const BossRouteGraph& graph = def.colossus.route;
    for (size_t edge = 0; edge < graph.edges.size(); ++edge) {
        const std::vector<Vec2> line = graph.line(int(edge));
        const float whole = polylineLength(line);
        std::vector<RazedBuilding> fallen;
        for (size_t i = 0; i < def.structures.size(); ++i) {
            const StructureDef& s = def.structures[i];
            bool hit = false;
            for (float along = 0; buildings_[i] >= 0 && !hit && along <= whole; along += TRAMPLING_STEP) hit = touches(def.colossus, s, alongPolyline(line, along), std::nullopt);
            if (hit) fallen.push_back({buildings_[i], s.base + STUMP_HEIGHT});
        }
        ground.setRazed(std::move(fallen));
        for (SwathPiece& piece : swathAlong({ground, referenceHeight, SWATH_SHARE * def.colossus.girth}, graph, int(edge))) swath_.push_back(std::move(piece));
    }
    ground.setRazed({});
}

std::vector<uint8_t> SectorCollision::laidNow(const DistrictDef& def, const DistrictStatus& status) const {
    std::vector<uint8_t> laid(swath_.size(), 0);
    if (status.phase != DistrictPhase::Encounter && status.phase != DistrictPhase::Aftermath) return laid;
    const RouteProgress& route = status.encounter.route;
    const std::vector<int> taken = legsTaken(def.colossus.route, route);
    for (size_t i = 0; i < swath_.size(); ++i) {
        const bool passed = swath_[i].edge != route.edge || swath_[i].until < route.along - def.colossus.girth;
        laid[i] = passed && std::find(taken.begin(), taken.end(), swath_[i].edge) != taken.end() ? 1 : 0;
    }
    return laid;
}

void SectorCollision::laySwath(const DistrictDef& def, const DistrictStatus& status, MeshCollisionBvh& overlay) {
    const std::vector<uint8_t> now = laidNow(def, status);
    auto fresh = std::make_shared<MeshCollisionBvh>();
    bool any = false;
    for (size_t i = 0; i < now.size(); ++i) {
        if (!now[i]) continue;
        const Mat4 place = Mat4::translate(swath_[i].middle);
        overlay.addMesh(swath_[i].mesh, place, COL_WALKABLE, uint8_t(FloorKind::Stone));
        if (lies(i)) continue;
        fresh->addMesh(swath_[i].mesh, place, COL_WALKABLE | COL_SOLID);
        any = true;
    }
    if (any) fresh->build();
    freshRubble_ = any ? std::move(fresh) : nullptr;
    laid_ = now;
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
        swath_.clear(), laid_.clear(), freshRubble_ = nullptr;
        ground.setOverlay(nullptr);
        ground.setRazed({});
        return false;
    }
    const DistrictStatus& status = world.status(map);
    if (!outdated(world, map)) return false;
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
        planSwath(ground, *def, referenceHeight);
    }
    map_ = map;
    revision_ = status.structureRevision;
    noteChanges(*def, status);
    obstacles_.clear();
    static const MeshData BOX = unitBox();
    auto overlay = std::make_shared<MeshCollisionBvh>();
    for (size_t i = 0; i < def->structures.size(); ++i) {
        const StructureDef& s = def->structures[i];
        if (s.house() && hasScaffold(status.structures[i]))
            for (const StructurePiece& piece : s.scaffold) addScaffold(s, piece, BOX, *overlay, obstacles_);
        for (const SolidBox& box : solidBoxes(s, status.structures[i])) {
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
    laySwath(*def, status, *overlay);
    overlay->build();
    ground.setOverlay(std::move(overlay));
    ground.setRazed(razedBuildings(*def, status, buildings_));
    return true;
}

}
