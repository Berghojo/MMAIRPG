#include "game/content/buildings_interior.hpp"

#include <algorithm>
#include <cmath>

#include "engine/core/rng.hpp"
#include "game/content/kit_mesh.hpp"
#include "game/content/materials.hpp"

namespace game {

using namespace mm;
using detail::M;

namespace {

constexpr float BODY_INSET = 0.3f;
constexpr float FLOOR_THICKNESS = 0.012f;
constexpr float CEILING_THICKNESS = 0.1f;
constexpr float HOUSE_DOOR_TOP = 2.7f;
constexpr float FACTORY_GATE_TOP = 5.4f, FACTORY_NOMINAL_HEIGHT = 11.0f;
constexpr float ROOM_AMBIENT = 0.5f;
constexpr float FURNITURE_AMBIENT = 0.6f;
constexpr float FURNITURE_LOD_DISTANCE = 18.0f;
constexpr float INTERIOR_MAX_DISTANCE = 70.0f;
constexpr float STAIR_RISE = 0.195f, STAIR_STEPS = 22.0f;
constexpr float STAIR_RAIL_HEIGHT = 0.95f, STAIR_RAIL_TOP = 4.3f;

const Vec3 DARK_WOOD{0.8f, 0.55f, 0.35f};
const Vec3 LIGHT_WOOD{1.0f, 0.78f, 0.55f};
const Vec3 ROOM_TINT{1.0f, 0.86f, 0.68f};
const Vec3 CLOTH{0.9f, 0.9f, 0.9f};

float seedOf(const CityBuilding& b, int salt) { return float((salt == 0 ? b.seed : hash2(b.seed, salt, 91)) >> 8) * (1.0f / 16777216.0f); }

Rect clipped(const Rect& a, const Rect& b) { return {std::max(a.x0, b.x0), std::max(a.z0, b.z0), std::min(a.x1, b.x1), std::min(a.z1, b.z1)}; }

bool validRect(const Rect& r) { return r.width() > 0.01f && r.depth() > 0.01f; }

InteriorPlacement boxPlacement(Piece piece, const Rect& r, float y0, float height, int layer, float seed) {
    const Vec2 c = r.center();
    InteriorPlacement p;
    p.piece = piece;
    p.pos = {c.x, y0, c.y};
    p.scale = {r.width(), height, r.depth()};
    p.layer = layer;
    p.seed = seed;
    return p;
}

Rect doorLintelRect(const InteriorDoor& d) {
    const float half = d.width / 2, depth = SHELL / 2;
    const bool facingX = std::abs(d.normal.x) > 0.5f;
    return facingX ? Rect{d.pos.x - depth, d.pos.y - half, d.pos.x + depth, d.pos.y + half}
                   : Rect{d.pos.x - half, d.pos.y - depth, d.pos.x + half, d.pos.y + depth};
}

float doorTop(const CityBuilding& b) {
    return b.kind == BuildingKind::Factory ? FACTORY_GATE_TOP * b.height / FACTORY_NOMINAL_HEIGHT : HOUSE_DOOR_TOP;
}

int floorLayer(HouseRoom kind, int theme) {
    if (theme == 0 || theme == 4) {
        if (kind == HouseRoom::Hall || kind == HouseRoom::Parlour || kind == HouseRoom::Shop) return C_STONE;
    }
    if (theme == 1 && kind == HouseRoom::Workshop) return C_IRON;
    switch (kind) {
        case HouseRoom::Kitchen:
        case HouseRoom::Store:
        case HouseRoom::Workshop: return C_BRICK;
        default: return C_PLANKS;
    }
}

Piece furniturePiece(FurnitureKind kind) {
    switch (kind) {
        case FurnitureKind::Table: return Piece::FurTable;
        case FurnitureKind::Chair: return Piece::FurChair;
        case FurnitureKind::Bed: return Piece::FurBed;
        case FurnitureKind::Shelf: return Piece::FurShelf;
        case FurnitureKind::Stove: return Piece::FurStove;
        case FurnitureKind::Counter: return Piece::FurCounter;
        case FurnitureKind::Crates: return Piece::FurCrates;
        case FurnitureKind::Barrel: return Piece::FurBarrel;
        case FurnitureKind::Workbench: return Piece::FurWorkbench;
        case FurnitureKind::Stairs: return Piece::FurStairs;
        default: return Piece::FurLamp;
    }
}

void addShell(std::vector<InteriorPlacement>& out, const CityPlan& plan, const CityBuilding& b, const BuildingInterior& in, float groundY, const Rect& body) {
    const float seed = seedOf(b, 0);
    auto emitWalls = [&](const std::vector<InteriorWall>& ws) {
        for (const InteriorWall& w : ws) {
            const Rect r = w.exterior ? clipped(w.r, body) : w.r;
            if (!validRect(r)) continue;
            const bool partition = !w.exterior;
            const Piece piece = partition ? Piece::InteriorBox : Piece::Box;
            int layer = -1;
            if (partition) {
                if (plan.theme == 0 || plan.theme == 4) layer = C_STONE;
                else layer = (hash2(b.seed, int(w.r.x0 * 4), int(w.r.z0 * 4)) & 1u) ? C_PLANKS : C_STONE;
            }
            out.push_back(boxPlacement(piece, r, groundY + w.y0, w.y1 - w.y0, layer, seed));
        }
    };
    emitWalls(in.walls);
    emitWalls(in.upperWalls);
    for (const InteriorDoor& d : in.doors) {
        if (!d.exterior) continue;
        const Rect r = clipped(doorLintelRect(d), body);
        if (!validRect(r)) continue;
        const float top = doorTop(b);
        const float wallTop = in.hasUpperFloor ? CityPlan::GROUND_STOREY : in.ceilingY;
        if (wallTop > top + 0.01f) out.push_back(boxPlacement(Piece::Box, r, groundY + top, wallTop - top, -1, seed));
    }
}

void addFloorsAndCeiling(std::vector<InteriorPlacement>& out, const CityPlan& plan, const CityBuilding& b, const BuildingInterior& in, float groundY) {
    for (const InteriorRoom& room : in.rooms) {
        out.push_back(boxPlacement(Piece::InteriorBox, room.r, groundY + in.floorY, FLOOR_THICKNESS, floorLayer(room.kind, plan.theme), seedOf(b, 1)));
        if (plan.theme == 0 && (room.kind == HouseRoom::Parlour || room.kind == HouseRoom::Hall) && room.r.width() > 3.2f && room.r.depth() > 3.2f) {
            const Rect rug{room.r.x0 + 0.8f, room.r.z0 + 0.8f, room.r.x1 - 0.8f, room.r.z1 - 0.8f};
            out.push_back(boxPlacement(Piece::InteriorBox, rug, groundY + in.floorY + FLOOR_THICKNESS, 0.008f, C_BRICK, seedOf(b, 3)));
        }
    }
    if (in.hasUpperFloor) {
        const Rect& fl = in.inner;
        const Rect& hole = in.stairwell;
        const Rect strips[4] = {
            {fl.x0, fl.z0, hole.x0, fl.z1},
            {hole.x1, fl.z0, fl.x1, fl.z1},
            {std::max(fl.x0, hole.x0), fl.z0, std::min(fl.x1, hole.x1), hole.z0},
            {std::max(fl.x0, hole.x0), hole.z1, std::min(fl.x1, hole.x1), fl.z1},
        };
        const int upperMat = (plan.theme == 0 || plan.theme == 4) ? C_STONE : C_PLANKS;
        for (const Rect& s : strips)
            if (validRect(s)) out.push_back(boxPlacement(Piece::InteriorBox, s, groundY + in.upperFloorY - CEILING_THICKNESS, CEILING_THICKNESS, upperMat, seedOf(b, 4)));
    }
    out.push_back(boxPlacement(Piece::InteriorBox, in.inner, groundY + in.ceilingY - CEILING_THICKNESS, CEILING_THICKNESS, C_PLANKS, seedOf(b, 2)));
}

void addFurniture(std::vector<InteriorPlacement>& out, const CityBuilding& b, const BuildingInterior& in, float groundY) {
    int index = 0;
    for (const Furniture& f : in.furniture) {
        InteriorPlacement p;
        p.piece = furniturePiece(f.kind);
        p.pos = {f.pos.x, groundY + f.pos.y, f.pos.z};
        p.yaw = f.yaw;
        p.seed = seedOf(b, 10 + index++);
        out.push_back(p);
    }
    for (const Furniture& f : in.upperFurniture) {
        InteriorPlacement p;
        p.piece = furniturePiece(f.kind);
        p.pos = {f.pos.x, groundY + f.pos.y, f.pos.z};
        p.yaw = f.yaw;
        p.seed = seedOf(b, 10 + index++);
        out.push_back(p);
    }
}


KitPiece furnitureKit(MeshData near, MeshData far) {
    KitPiece k;
    k.lod[0] = std::move(near);
    k.lod[1] = std::move(far);
    k.lodDistance[0] = FURNITURE_LOD_DISTANCE, k.lodDistance[1] = 1e9f;
    k.maxDistance = INTERIOR_MAX_DISTANCE;
    k.castsShadow = false;
    return k;
}

void legs(M& m, float x0, float z0, float x1, float z1, float height, float thickness) {
    for (float x : {x0, x1 - thickness})
        for (float z : {z0, z1 - thickness}) m.box({x, 0, z}, {x + thickness, height, z + thickness}, 4);
}

MeshData table(bool detailed) {
    M m;
    m.mat(C_PLANKS, 0, LIGHT_WOOD, FURNITURE_AMBIENT);
    m.box({-0.7f, 0.72f, -0.42f}, {0.7f, 0.77f, 0.42f});
    legs(m, -0.66f, -0.38f, 0.66f, 0.38f, 0.72f, 0.07f);
    if (detailed) {
        m.mat(C_PLANKS, 0, DARK_WOOD, FURNITURE_AMBIENT);
        m.box({-0.6f, 0.6f, -0.03f}, {0.6f, 0.66f, 0.03f}, 4);
        m.mat(C_BRASS, CF_MESHUV, {1, 1, 1}, FURNITURE_AMBIENT);
        m.tube({0.1f, 0.77f, 0.05f}, {0.1f, 0.9f, 0.05f}, 0.05f, 0.04f, 8, true);
        m.tube({0.1f, 0.9f, 0.05f}, {0.1f, 0.93f, 0.05f}, 0.07f, 0.03f, 8, true);
    }
    return std::move(m.d);
}

MeshData chair(bool detailed) {
    M m;
    m.mat(C_PLANKS, 0, DARK_WOOD, FURNITURE_AMBIENT);
    m.box({-0.2f, 0.43f, -0.2f}, {0.2f, 0.48f, 0.2f});
    legs(m, -0.19f, -0.19f, 0.19f, 0.19f, 0.43f, 0.04f);
    m.box({-0.2f, 0.48f, -0.2f}, {0.2f, 0.95f, -0.16f});
    if (detailed)
        for (float x : {-0.12f, 0.0f, 0.12f}) m.box({x - 0.015f, 0.55f, -0.16f}, {x + 0.015f, 0.9f, -0.14f});
    return std::move(m.d);
}

MeshData bed(bool detailed) {
    M m;
    m.mat(C_PLANKS, 0, DARK_WOOD, FURNITURE_AMBIENT);
    m.box({-0.5f, 0.15f, -1.0f}, {0.5f, 0.4f, 1.0f}, 4);
    m.box({-0.5f, 0.0f, -1.0f}, {-0.44f, 0.4f, -0.94f}, 4);
    legs(m, -0.5f, -1.0f, 0.5f, 1.0f, 0.15f, 0.08f);
    m.box({-0.5f, 0.4f, -1.0f}, {0.5f, 1.1f, -0.94f});
    m.box({-0.5f, 0.4f, 0.94f}, {0.5f, 0.6f, 1.0f});
    m.mat(C_PLANKS, CF_TINT, CLOTH, FURNITURE_AMBIENT);
    m.box({-0.46f, 0.4f, -0.94f}, {0.46f, 0.55f, 0.94f}, 4);
    if (detailed) {
        m.mat(C_PLANKS, 0, {1.1f, 1.05f, 0.95f}, FURNITURE_AMBIENT);
        m.box({-0.38f, 0.55f, -0.9f}, {0.38f, 0.64f, -0.4f}, 4);
        m.mat(C_PLANKS, CF_TINT, {0.8f, 0.8f, 0.8f}, FURNITURE_AMBIENT);
        m.box({-0.47f, 0.55f, -0.3f}, {0.47f, 0.59f, 0.94f}, 4);
    }
    return std::move(m.d);
}

MeshData shelf(bool detailed) {
    M m;
    m.mat(C_PLANKS, 0, DARK_WOOD, FURNITURE_AMBIENT);
    m.box({-0.5f, 0.0f, -0.18f}, {-0.46f, 1.9f, 0.18f});
    m.box({0.46f, 0.0f, -0.18f}, {0.5f, 1.9f, 0.18f});
    m.box({-0.5f, 0.0f, -0.18f}, {0.5f, 1.9f, -0.16f});
    for (float y : {0.05f, 0.5f, 0.95f, 1.4f, 1.88f}) m.box({-0.5f, y, -0.18f}, {0.5f, y + 0.03f, 0.18f});
    if (detailed) {
        const Vec3 spines[] = {{0.5f, 0.2f, 0.15f}, {0.15f, 0.3f, 0.35f}, {0.4f, 0.4f, 0.2f}, {0.6f, 0.5f, 0.3f}};
        int i = 0;
        for (float y : {0.53f, 0.98f, 1.43f}) {
            float x = -0.44f;
            for (int k = 0; k < 7; ++k, ++i) {
                const float w = 0.05f + 0.02f * float((i * 5) % 3), h = 0.2f + 0.04f * float((i * 7) % 4);
                m.mat(C_PLANKS, 0, spines[size_t(i) % 4] * 0.8f, FURNITURE_AMBIENT);
                m.box({x, y, -0.14f}, {x + w, y + h, 0.12f}, 4);
                x += w + 0.01f;
            }
        }
    }
    return std::move(m.d);
}

MeshData stove(bool detailed) {
    M m;
    m.mat(C_IRON, 0, {0.7f, 0.7f, 0.7f}, FURNITURE_AMBIENT);
    m.box({-0.4f, 0.0f, -0.35f}, {0.4f, 0.9f, 0.35f}, 4);
    m.box({-0.43f, 0.9f, -0.38f}, {0.43f, 0.95f, 0.38f}, 4);
    m.tube({0.0f, 0.95f, -0.22f}, {0.0f, 4.3f, -0.22f}, 0.09f, 0.09f, detailed ? 10 : 6, false);
    if (detailed) {
        m.mat(C_BRASS, CF_MESHUV, {1, 1, 1}, FURNITURE_AMBIENT);
        for (float x : {-0.18f, 0.18f}) m.tube({x, 0.95f, 0.1f}, {x, 0.97f, 0.1f}, 0.1f, 0.1f, 10, true);
        m.box({-0.3f, 0.45f, 0.35f}, {0.3f, 0.5f, 0.38f}, 4);
    }
    m.mat(C_IRON, CF_LAMP, {1, 1, 1}, 1.0f);
    m.box({-0.2f, 0.5f, 0.35f}, {0.2f, 0.75f, 0.36f}, 4 | 8 | 16);
    return std::move(m.d);
}

MeshData counter(bool detailed) {
    M m;
    m.mat(C_PLANKS, 0, DARK_WOOD, FURNITURE_AMBIENT);
    m.box({-1.2f, 0.0f, -0.3f}, {1.2f, 1.0f, 0.3f}, 4);
    m.mat(C_STONE, 0, {0.8f, 0.78f, 0.74f}, FURNITURE_AMBIENT);
    m.box({-1.25f, 1.0f, -0.33f}, {1.25f, 1.05f, 0.33f});
    if (detailed) {
        m.mat(C_PLANKS, 0, LIGHT_WOOD, FURNITURE_AMBIENT);
        for (int i = 0; i < 4; ++i) {
            const float x = -0.9f + float(i) * 0.6f;
            m.box({x, 0.15f, 0.3f}, {x + 0.5f, 0.85f, 0.33f}, 16);
        }
        m.mat(C_BRASS, CF_MESHUV, {1, 1, 1}, FURNITURE_AMBIENT);
        m.tube({0.6f, 1.05f, 0.0f}, {0.6f, 1.2f, 0.0f}, 0.1f, 0.06f, 10, true);
        m.box({-0.9f, 1.05f, -0.1f}, {-0.5f, 1.2f, 0.1f}, 0);
    }
    return std::move(m.d);
}

MeshData crateStack(bool detailed) {
    M m;
    m.mat(C_PLANKS, 0, {0.95f, 0.85f, 0.7f}, FURNITURE_AMBIENT);
    m.box({-0.45f, 0.0f, -0.45f}, {0.45f, 0.7f, 0.45f}, 4);
    m.box({-0.3f, 0.7f, -0.3f}, {0.3f, 1.2f, 0.3f}, 4);
    if (detailed) {
        m.mat(C_PLANKS, 0, {0.6f, 0.5f, 0.4f}, FURNITURE_AMBIENT);
        for (float y : {0.12f, 0.58f}) m.box({-0.46f, y, -0.46f}, {0.46f, y + 0.04f, 0.46f}, 4 | 8);
        m.box({-0.31f, 0.9f, -0.31f}, {0.31f, 0.94f, 0.31f}, 4 | 8);
    }
    return std::move(m.d);
}

MeshData barrel(bool detailed) {
    M m;
    const int segs = detailed ? 14 : 8;
    m.mat(C_PLANKS, CF_MESHUV, {0.85f, 0.75f, 0.6f}, FURNITURE_AMBIENT);
    m.tube({0, 0, 0}, {0, 0.45f, 0}, 0.27f, 0.3f, segs, false);
    m.tube({0, 0.45f, 0}, {0, 0.9f, 0}, 0.3f, 0.27f, segs, true);
    if (detailed) {
        m.mat(C_IRON, CF_MESHUV, {1, 1, 1}, FURNITURE_AMBIENT);
        for (float y : {0.12f, 0.75f}) m.tube({0, y, 0}, {0, y + 0.04f, 0}, 0.285f, 0.285f, segs, false);
        m.tube({0, 0.43f, 0}, {0, 0.47f, 0}, 0.31f, 0.31f, segs, false);
    }
    return std::move(m.d);
}

MeshData workbench(bool detailed) {
    M m;
    m.mat(C_PLANKS, 0, DARK_WOOD, FURNITURE_AMBIENT);
    m.box({-0.9f, 0.85f, -0.4f}, {0.9f, 0.92f, 0.4f});
    legs(m, -0.86f, -0.36f, 0.86f, 0.36f, 0.85f, 0.09f);
    m.box({-0.86f, 0.25f, -0.36f}, {0.86f, 0.3f, 0.36f}, 4);
    m.box({-0.9f, 0.92f, -0.4f}, {0.9f, 1.25f, -0.37f});
    if (detailed) {
        m.mat(C_IRON, 0, {0.8f, 0.8f, 0.8f}, FURNITURE_AMBIENT);
        m.box({0.55f, 0.92f, 0.0f}, {0.8f, 1.02f, 0.2f});
        m.box({0.6f, 0.92f, 0.18f}, {0.75f, 1.0f, 0.3f});
        for (float x : {-0.6f, -0.35f, -0.1f}) m.box({x, 1.05f, -0.37f}, {x + 0.04f, 1.2f, -0.33f});
        m.mat(C_BRASS, CF_MESHUV, {1, 1, 1}, FURNITURE_AMBIENT);
        m.tube({-0.5f, 0.92f, 0.1f}, {-0.2f, 0.92f, 0.1f}, 0.025f, 0.025f, 6, true);
        m.mat(C_IRON, 0, {0.6f, 0.6f, 0.6f}, FURNITURE_AMBIENT);
        m.box({-0.2f, 0.3f, -0.2f}, {0.3f, 0.5f, 0.2f}, 4);
    }
    return std::move(m.d);
}

MeshData stairs(bool detailed) {
    M m;
    const int steps = int(STAIR_STEPS);
    const float run = 2.6f / float(steps), topY = float(steps) * STAIR_RISE;
    m.mat(C_PLANKS, 0, LIGHT_WOOD, FURNITURE_AMBIENT);
    if (!detailed) {
        m.quad({-0.5f, 0.0f, 1.3f}, {0.5f, 0.0f, 1.3f}, {0.5f, topY, -1.3f}, {-0.5f, topY, -1.3f}, normalize(Vec3{0, 2.6f, topY}));
        m.mat(C_PLANKS, 0, DARK_WOOD, FURNITURE_AMBIENT);
        for (float x : {-0.5f, 0.5f}) m.tri({x, 0, 1.3f}, {x, 0, -1.3f}, {x, topY, -1.3f}, {x * 2, 0, 0});
        return std::move(m.d);
    }
    for (int i = 0; i < steps; ++i) {
        const float z1 = 1.3f - float(i) * run, top = float(i + 1) * STAIR_RISE;
        m.box({-0.5f, top - 0.05f, z1 - run}, {0.5f, top, z1}, 4);
        m.box({-0.5f, top - STAIR_RISE, z1 - run}, {0.5f, top - 0.05f, z1 - run + 0.02f}, 1 | 2 | 4 | 8 | 16);
    }
    m.mat(C_PLANKS, 0, DARK_WOOD, FURNITURE_AMBIENT);
    for (float x : {-0.55f, 0.5f})
        for (int i = 0; i < steps; ++i) {
            const float z1 = 1.3f - float(i) * run;
            m.box({x, 0.0f, z1 - run}, {x + 0.05f, float(i + 1) * STAIR_RISE, z1}, 1 | 2 | 4);
        }
    m.mat(C_IRON, CF_MESHUV, {0.7f, 0.7f, 0.7f}, FURNITURE_AMBIENT);
    const float railEnd = (STAIR_RAIL_TOP - STAIR_RAIL_HEIGHT) / topY;
    m.tube({-0.45f, STAIR_RAIL_HEIGHT, 1.3f}, {-0.45f, STAIR_RAIL_TOP, 1.3f - 2.6f * railEnd}, 0.03f, 0.03f, 6, true);
    return std::move(m.d);
}

MeshData hangingLamp(bool detailed) {
    M m;
    const int segs = detailed ? 12 : 6;
    m.mat(C_IRON, CF_MESHUV, {0.6f, 0.6f, 0.6f}, 1.0f);
    m.tube({0, 0, 0}, {0, -0.5f, 0}, 0.012f, 0.012f, 4, false);
    m.mat(C_BRASS, CF_MESHUV, {1, 1, 1}, 1.0f);
    m.tube({0, -0.5f, 0}, {0, -0.58f, 0}, 0.04f, 0.09f, segs, true);
    m.mat(C_BRASS, CF_LAMP, {1, 1, 1}, 1.0f);
    m.tube({0, -0.58f, 0}, {0, -0.85f, 0}, 0.1f, 0.1f, segs, false);
    m.mat(C_BRASS, CF_MESHUV, {1, 1, 1}, 1.0f);
    m.tube({0, -0.85f, 0}, {0, -0.9f, 0}, 0.1f, 0.03f, segs, true);
    return std::move(m.d);
}

MeshData interiorBoxMesh() {
    M m;
    m.mat(C_STONE, 0, ROOM_TINT, ROOM_AMBIENT);
    m.box({-0.5f, 0, -0.5f}, {0.5f, 1, 0.5f});
    return std::move(m.d);
}

}

bool buildingIsHollow(const CityPlan& plan, int index) {
    if (!HOUSES_WALKABLE || index < 0 || size_t(index) >= plan.interiors.size()) return false;
    return plan.interiors[size_t(index)].walkable();
}

std::vector<InteriorPlacement> interiorPlacements(const CityPlan& plan, int index) {
    std::vector<InteriorPlacement> out;
    if (!buildingIsHollow(plan, index)) return out;
    const CityBuilding& b = plan.buildings[size_t(index)];
    const BuildingInterior& in = plan.interiors[size_t(index)];
    const Rect body{b.r.x0 + BODY_INSET, b.r.z0 + BODY_INSET, b.r.x1 - BODY_INSET, b.r.z1 - BODY_INSET};
    if (in.ceilingY < b.height)
        out.push_back(boxPlacement(Piece::Box, body, plan.groundY + in.ceilingY, b.height - in.ceilingY, C_BRICK, seedOf(b, 0)));
    addShell(out, plan, b, in, plan.groundY, body);
    addFloorsAndCeiling(out, plan, b, in, plan.groundY);
    addFurniture(out, b, in, plan.groundY);
    return out;
}

void addInteriorPieces(std::vector<KitPiece>& kit) {
    auto set = [&](Piece p, KitPiece v) { kit[size_t(int(p))] = std::move(v); };
    KitPiece box;
    box.lod[0] = interiorBoxMesh();
    box.lodDistance[0] = 1e9f, box.lodDistance[1] = 1e9f;
    box.maxDistance = INTERIOR_MAX_DISTANCE;
    box.castsShadow = false;
    set(Piece::InteriorBox, std::move(box));
    set(Piece::FurTable, furnitureKit(table(true), table(false)));
    set(Piece::FurChair, furnitureKit(chair(true), chair(false)));
    set(Piece::FurBed, furnitureKit(bed(true), bed(false)));
    set(Piece::FurShelf, furnitureKit(shelf(true), shelf(false)));
    set(Piece::FurStove, furnitureKit(stove(true), stove(false)));
    set(Piece::FurCounter, furnitureKit(counter(true), counter(false)));
    set(Piece::FurCrates, furnitureKit(crateStack(true), crateStack(false)));
    set(Piece::FurBarrel, furnitureKit(barrel(true), barrel(false)));
    set(Piece::FurWorkbench, furnitureKit(workbench(true), workbench(false)));
    set(Piece::FurStairs, furnitureKit(stairs(true), stairs(false)));
    set(Piece::FurLamp, furnitureKit(hangingLamp(true), hangingLamp(false)));
}

}
