#include "game/content/interior.hpp"

#include <algorithm>
#include <cmath>

#include "engine/core/rng.hpp"
#include "game/content/city.hpp"

namespace game {

using mm::Rng;
using mm::Vec2;
using mm::Vec3;

namespace {

constexpr float NOMINAL_BAY = 3.4f;               // the door bay's design width (buildings.cpp doorBay)
constexpr float DOOR_CENTRE = 1.7f, DOOR_W = 1.3f;  // door opening centre / width in a nominal bay
constexpr float KEEP_CLEAR = 1.1f;                // free radius in front of every doorway
constexpr float MIN_ROOM = 3.0f;
constexpr float REACH_CELL = 0.1f, REACH_CLEARANCE = 0.4f;
constexpr float CHAIR_CLEARANCE = -0.02f;
constexpr float DOOR_APPROACH = 1.5f, DOOR_APPROACH_MARGIN = 0.5f;

bool doorFacesFreeGround(const CityPlan& plan, int index, const InteriorDoor& door) {
    const Vec2 across{-door.normal.y, door.normal.x};
    for (float out = 0.3f; out <= DOOR_APPROACH; out += 0.3f)
        for (float side : {-0.5f, 0.0f, 0.5f}) {
            const Vec2 at = door.pos + door.normal * out + across * (side * door.width);
            for (size_t other = 0; other < plan.buildings.size(); ++other)
                if (int(other) != index && plan.buildings[other].r.contains(at.x, at.y, -DOOR_APPROACH_MARGIN)) return false;
        }
    return true;
}

float yawFacing(Vec2 direction) { return std::atan2(direction.x, direction.y); }

bool boxOverlapsCircle(Vec2 c, Vec2 half, Vec2 p, float r) {
    const float dx = std::max(std::abs(p.x - c.x) - half.x, 0.0f), dz = std::max(std::abs(p.y - c.y) - half.y, 0.0f);
    return dx * dx + dz * dz < r * r;
}

struct Builder {
    const CityPlan& plan;
    const CityBuilding& b;
    BuildingInterior& in;
    Rng rng;

    /** Shell wall along side s, with the exterior door openings on that side cut out. */
    void shellSide(int s) {
        const Rect& r = b.r;
        const bool alongX = s == 0 || s == 2;
        const float lo = alongX ? r.x0 : r.z0, hi = alongX ? r.x1 : r.z1;
        std::vector<std::pair<float, float>> gaps;
        for (const InteriorDoor& d : in.doors)
            if (d.exterior && d.side == s) {
                const float c = alongX ? d.pos.x : d.pos.y;
                gaps.push_back({c - d.width / 2, c + d.width / 2});
            }
        std::sort(gaps.begin(), gaps.end());
        auto wall = [&](float a, float e) {
            if (e - a < 0.01f) return;
            Rect w;
            switch (s) {
                case 0: w = {a, r.z0, e, r.z0 + SHELL}; break;
                case 2: w = {a, r.z1 - SHELL, e, r.z1}; break;
                case 1: w = {r.x1 - SHELL, a, r.x1, e}; break;
                default: w = {r.x0, a, r.x0 + SHELL, e}; break;
            }
            in.walls.push_back({w, 0, in.ceilingY, true});
        };
        float at = lo;
        for (const auto& [g0, g1] : gaps) {
            wall(at, g0);
            at = g1;
        }
        wall(at, hi);
    }

    /** True if a partition at `pos` across `axisX` (x = pos when true) keeps clear of the doors on the walls it meets. */
    bool partitionOk(const Rect& reg, bool atX, float pos) {
        for (const InteriorDoor& d : in.doors) {
            const float along = atX ? d.pos.x : d.pos.y;  // the door's coordinate on the split axis
            const float across = atX ? d.pos.y : d.pos.x;
            const float lo = atX ? reg.z0 : reg.x0, hi = atX ? reg.z1 : reg.x1;
            if (across < lo - SHELL - 0.3f || across > hi + SHELL + 0.3f) continue;  // not on this region's boundary
            if (std::abs(along - pos) < d.width / 2 + PARTITION + 0.35f) return false;
        }
        return true;
    }

    void split(const Rect& reg, int depth, std::vector<Rect>& leaves) {
        const bool atX = reg.width() >= reg.depth();  // split the longer side
        const float len = atX ? reg.width() : reg.depth();
        if (len < 2 * MIN_ROOM + PARTITION || depth >= 3 || (len < 7.5f && rng.chance(0.5))) {
            leaves.push_back(reg);
            return;
        }
        const float lo = atX ? reg.x0 : reg.z0;
        float pos = -1;
        for (int k = 0; k < 8 && pos < 0; ++k) {
            const float p = lo + len * float(rng.range(0.36, 0.64));
            if (p - lo >= MIN_ROOM && lo + len - p >= MIN_ROOM && partitionOk(reg, atX, p)) pos = p;
        }
        if (pos < 0) {
            leaves.push_back(reg);
            return;
        }
        // partition with one doorway
        const float c0 = atX ? reg.z0 : reg.x0, c1 = atX ? reg.z1 : reg.x1;
        const float dc = c0 + 0.6f + DOORWAY / 2 + float(rng.next()) * std::max(0.0f, (c1 - c0) - 1.2f - DOORWAY);
        auto part = [&](float a, float e) {
            if (e - a < 0.01f) return;
            const Rect w = atX ? Rect{pos - PARTITION / 2, a, pos + PARTITION / 2, e} : Rect{a, pos - PARTITION / 2, e, pos + PARTITION / 2};
            in.walls.push_back({w, 0, in.ceilingY, false});
        };
        part(c0, dc - DOORWAY / 2);
        part(dc + DOORWAY / 2, c1);
        InteriorDoor d;
        d.pos = atX ? Vec2{pos, dc} : Vec2{dc, pos};
        d.normal = atX ? Vec2{1, 0} : Vec2{0, 1};
        d.width = DOORWAY;
        in.doors.push_back(d);
        const Rect a = atX ? Rect{reg.x0, reg.z0, pos - PARTITION / 2, reg.z1} : Rect{reg.x0, reg.z0, reg.x1, pos - PARTITION / 2};
        const Rect e = atX ? Rect{pos + PARTITION / 2, reg.z0, reg.x1, reg.z1} : Rect{reg.x0, pos + PARTITION / 2, reg.x1, reg.z1};
        split(a, depth + 1, leaves);
        split(e, depth + 1, leaves);
    }

    bool fits(const Rect& room, Vec2 c, Vec2 half, float clearance = 0.3f) const {
        if (c.x - half.x < room.x0 + 0.02f || c.x + half.x > room.x1 - 0.02f || c.y - half.y < room.z0 + 0.02f || c.y + half.y > room.z1 - 0.02f) return false;
        for (const InteriorDoor& d : in.doors)
            if (boxOverlapsCircle(c, half, d.pos, KEEP_CLEAR + (d.exterior ? 0.5f : 0.0f))) return false;
        for (const Furniture& f : in.furniture)
            if (f.half.x > 0 && std::abs(c.x - f.pos.x) < half.x + f.half.x + clearance && std::abs(c.y - f.pos.z) < half.y + f.half.y + clearance) return false;
        return true;
    }
    void put(FurnitureKind k, Vec2 c, float yaw, Vec2 half) { in.furniture.push_back({k, {c.x, in.floorY, c.y}, yaw, half}); }
    /** Against a wall of the room (the item's back to the wall, depth `d`, width `w`), first free spot. */
    bool againstWall(const Rect& room, FurnitureKind k, float w, float d) {
        const int start = int(rng.nextU32() % 4u);
        for (int t = 0; t < 4; ++t) {
            const int s = (start + t) % 4;  // wall: 0 -z, 1 +x, 2 +z, 3 -x
            const bool alongX = s == 0 || s == 2;
            const Vec2 half = alongX ? Vec2{w / 2, d / 2} : Vec2{d / 2, w / 2};
            const Vec2 inward = s == 0 ? Vec2{0, 1} : s == 1 ? Vec2{-1, 0} : s == 2 ? Vec2{0, -1} : Vec2{1, 0};
            const float yaw = yawFacing(inward);
            const float len = alongX ? room.width() : room.depth();
            for (int k2 = 0; k2 < 5; ++k2) {
                const float a = (alongX ? room.x0 : room.z0) + w / 2 + 0.05f + float(rng.next()) * std::max(0.0f, len - w - 0.1f);
                Vec2 c;
                switch (s) {
                    case 0: c = {a, room.z0 + d / 2 + 0.02f}; break;
                    case 2: c = {a, room.z1 - d / 2 - 0.02f}; break;
                    case 1: c = {room.x1 - d / 2 - 0.02f, a}; break;
                    default: c = {room.x0 + d / 2 + 0.02f, a}; break;
                }
                if (fits(room, c, half)) {
                    put(k, c, yaw, half);
                    return true;
                }
            }
        }
        return false;
    }
    /** Table with chairs in the middle of the room. */
    void tableSet(const Rect& room, bool chairs) {
        const Vec2 c = room.center();
        const bool alongX = room.width() >= room.depth();
        const Vec2 half = alongX ? Vec2{0.7f, 0.42f} : Vec2{0.42f, 0.7f};
        if (!fits(room, c, half)) return;
        put(FurnitureKind::Table, c, alongX ? 0.0f : mm::PI / 2, half);
        if (!chairs) return;
        for (int s = 0; s < 4; ++s) {
            const Vec2 dir = s == 0 ? Vec2{0, -1} : s == 1 ? Vec2{1, 0} : s == 2 ? Vec2{0, 1} : Vec2{-1, 0};
            const Vec2 at = c + Vec2{dir.x * (half.x + 0.32f), dir.y * (half.y + 0.32f)};
            if (fits(room, at, {0.2f, 0.2f}, CHAIR_CLEARANCE)) put(FurnitureKind::Chair, at, yawFacing({-dir.x, -dir.y}), {0.2f, 0.2f});
        }
    }

    void placeRug(const Rect& room) {
        if (room.width() < 2.8f || room.depth() < 2.1f) return;
        const bool alongX = room.width() >= room.depth();
        const Vec2 c = room.center();
        const Vec2 h = alongX ? Vec2{1.2f, 0.8f} : Vec2{0.8f, 1.2f};
        if (in.stairwell.overlaps({c.x - h.x, c.y - h.y, c.x + h.x, c.y + h.y}, 0.1f)) return;
        in.furniture.push_back({FurnitureKind::Rug, {c.x, in.floorY + 0.008f, c.y}, alongX ? 0.0f : mm::PI * 0.5f, {0, 0}});
    }
    void placeCornerPlant(const Rect& room) {
        const Vec2 corners[4] = {
            {room.x0 + 0.36f, room.z0 + 0.36f},
            {room.x1 - 0.36f, room.z0 + 0.36f},
            {room.x1 - 0.36f, room.z1 - 0.36f},
            {room.x0 + 0.36f, room.z1 - 0.36f},
        };
        const int start = int(rng.nextU32() % 4u);
        for (int t = 0; t < 4; ++t) {
            const Vec2 c = corners[(start + t) % 4];
            if (fits(room, c, {0.26f, 0.26f}, 0.22f)) {
                put(FurnitureKind::Plant, c, float(t) * 1.1f, {0.26f, 0.26f});
                return;
            }
        }
    }
    void placeWallArt(const Rect& room, int count) {
        int placed = 0;
        const int start = int(rng.nextU32() % 4u);
        for (int t = 0; t < 4 && placed < count; ++t) {
            const int s = (start + t) % 4;
            const bool alongX = s == 0 || s == 2;
            const float len = alongX ? room.width() : room.depth();
            if (len < 2.0f) continue;
            const Vec2 inward = s == 0 ? Vec2{0, 1} : s == 1 ? Vec2{-1, 0} : s == 2 ? Vec2{0, -1} : Vec2{1, 0};
            const float a = alongX ? room.center().x : room.center().y;
            const Vec2 c = s == 0 ? Vec2{a, room.z0 + 0.02f} : s == 2 ? Vec2{a, room.z1 - 0.02f} : s == 1 ? Vec2{room.x1 - 0.02f, a} : Vec2{room.x0 + 0.02f, a};
            bool blocked = false;
            for (const InteriorDoor& d : in.doors)
                if (length(d.pos - c) < 1.25f) blocked = true;
            for (const Furniture& f : in.furniture)
                if ((f.kind == FurnitureKind::Stairs || f.kind == FurnitureKind::WallArt || f.kind == FurnitureKind::Hearth ||
                     f.kind == FurnitureKind::Shelf) &&
                    length(Vec2{f.pos.x, f.pos.z} - c) < 1.35f)
                    blocked = true;
            if (!blocked) {
                put(FurnitureKind::WallArt, c, yawFacing(inward), {0, 0});
                ++placed;
            }
        }
    }

    void furnish(const InteriorRoom& room) {
        const Rect& r = room.r;
        switch (room.kind) {
            case HouseRoom::Hall:
                placeRug(r);
                againstWall(r, FurnitureKind::Hearth, 1.24f, 0.58f);
                againstWall(r, FurnitureKind::Shelf, 1.0f, 0.36f);
                againstWall(r, FurnitureKind::Shelf, 1.0f, 0.36f);
                if (r.width() >= 4.2f && r.depth() >= 4.2f) tableSet(r, true);
                else againstWall(r, FurnitureKind::Counter, 2.4f, 0.6f);
                placeCornerPlant(r);
                placeWallArt(r, 2);
                break;
            case HouseRoom::Parlour:
                placeRug(r);
                tableSet(r, true);
                againstWall(r, FurnitureKind::Hearth, 1.24f, 0.58f);
                againstWall(r, FurnitureKind::Shelf, 1.0f, 0.36f);
                againstWall(r, FurnitureKind::Shelf, 1.0f, 0.36f);
                againstWall(r, FurnitureKind::Barrel, 0.6f, 0.6f);
                placeCornerPlant(r);
                placeWallArt(r, 2);
                break;
            case HouseRoom::Kitchen:
                againstWall(r, FurnitureKind::Stove, 0.8f, 0.7f);
                tableSet(r, true);
                againstWall(r, FurnitureKind::Counter, 2.4f, 0.6f);
                againstWall(r, FurnitureKind::Barrel, 0.6f, 0.6f);
                againstWall(r, FurnitureKind::Barrel, 0.6f, 0.6f);
                againstWall(r, FurnitureKind::Shelf, 1.0f, 0.36f);
                againstWall(r, FurnitureKind::Crates, 0.9f, 0.9f);
                placeWallArt(r, 1);
                break;
            case HouseRoom::Bedroom:
                placeRug(r);
                againstWall(r, FurnitureKind::Bed, 1.0f, 2.0f);
                againstWall(r, FurnitureKind::Shelf, 1.0f, 0.36f);
                againstWall(r, FurnitureKind::Shelf, 1.0f, 0.36f);
                tableSet(r, true);
                placeCornerPlant(r);
                placeWallArt(r, 2);
                break;
            case HouseRoom::Store:
                for (int k = 0; k < 2; ++k) againstWall(r, FurnitureKind::Crates, 0.9f, 0.9f);
                for (int k = 0; k < 2; ++k) againstWall(r, FurnitureKind::Barrel, 0.6f, 0.6f);
                againstWall(r, FurnitureKind::Shelf, 1.0f, 0.36f);
                tableSet(r, false);
                break;
            case HouseRoom::Shop:
                placeRug(r);
                againstWall(r, FurnitureKind::Counter, 2.4f, 0.6f);
                againstWall(r, FurnitureKind::Shelf, 1.0f, 0.36f);
                againstWall(r, FurnitureKind::Shelf, 1.0f, 0.36f);
                againstWall(r, FurnitureKind::Crates, 0.9f, 0.9f);
                againstWall(r, FurnitureKind::Barrel, 0.6f, 0.6f);
                placeCornerPlant(r);
                placeWallArt(r, 2);
                break;
            case HouseRoom::Workshop:
                for (int k = 0; k < 4; ++k) againstWall(r, FurnitureKind::Workbench, 1.8f, 0.8f);
                againstWall(r, FurnitureKind::Stove, 0.8f, 0.7f);
                for (int k = 0; k < 3; ++k) againstWall(r, FurnitureKind::Crates, 0.9f, 0.9f);
                againstWall(r, FurnitureKind::Barrel, 0.6f, 0.6f);
                againstWall(r, FurnitureKind::Shelf, 1.0f, 0.36f);
                placeWallArt(r, 1);
                break;
        }
        put(FurnitureKind::Lamp, r.center(), 0, {0, 0});
        in.furniture.back().pos.y = in.hasUpperFloor ? (in.upperFloorY - 0.10f) : in.ceilingY;
    }
};

bool reachesEveryRoom(const BuildingInterior& in, const InteriorDoor& entrance) {
    const float cell = REACH_CELL;
    const Rect& r = in.inner;
    const int W = int(r.width() / cell) + 1, H = int(r.depth() / cell) + 1;
    std::vector<uint8_t> seen(size_t(W * H), 0);
    auto pos = [&](int x, int z) { return Vec2{r.x0 + (float(x) + 0.5f) * cell, r.z0 + (float(z) + 0.5f) * cell}; };
    const Vec2 start = entrance.pos - entrance.normal * 0.9f;
    std::vector<std::pair<int, int>> stack{{int((start.x - r.x0) / cell), int((start.y - r.z0) / cell)}};
    while (!stack.empty()) {
        const auto [x, z] = stack.back();
        stack.pop_back();
        if (x < 0 || z < 0 || x >= W || z >= H || seen[size_t(z * W + x)]) continue;
        const Vec2 q = pos(x, z);
        if (in.blocked(q.x, q.y, REACH_CLEARANCE)) continue;
        seen[size_t(z * W + x)] = 1;
        stack.insert(stack.end(), {{x + 1, z}, {x - 1, z}, {x, z + 1}, {x, z - 1}});
    }
    for (const InteriorRoom& rm : in.rooms) {
        bool reached = false;
        for (int z = 0; z < H && !reached; ++z)
            for (int x = 0; x < W && !reached; ++x)
                reached = seen[size_t(z * W + x)] && rm.r.contains(pos(x, z).x, pos(x, z).y);
        if (!reached) return false;
    }
    return true;
}

bool allRoomsReachable(const BuildingInterior& in) {
    for (const InteriorDoor& d : in.doors)
        if (d.exterior && !reachesEveryRoom(in, d)) return false;
    return true;
}

}  // namespace

bool BuildingInterior::wallBlocked(float x, float z, float margin) const {
    for (const InteriorWall& w : walls)
        if (w.r.contains(x, z, -margin)) return true;
    return false;
}

bool BuildingInterior::blocked(float x, float z, float margin) const {
    if (wallBlocked(x, z, margin)) return true;
    for (const Furniture& f : furniture) {
        if (f.kind == FurnitureKind::Stairs || f.half.x <= 0) continue;
        if (std::abs(x - f.pos.x) < f.half.x + margin && std::abs(z - f.pos.z) < f.half.y + margin) return true;
    }
    return false;
}

bool BuildingInterior::onStairs(float x, float z) const {
    for (const StairFlight& s : stairs) {
        const Vec2 span = s.top - s.bottom;
        const float len = mm::length(span);
        if (len < 1e-3f) continue;
        const Vec2 dir = span * (1.0f / len);
        const Vec2 side{-dir.y, dir.x};
        const Vec2 d = Vec2{x, z} - s.bottom;
        const float along = d.x * dir.x + d.y * dir.y;
        const float across = std::abs(d.x * side.x + d.y * side.y);
        if (along >= -0.45f && along <= len + 0.45f && across <= s.width * 0.58f) return true;
    }
    return false;
}

float BuildingInterior::floorHeight(float x, float z, float currentLocalY) const {
    for (const StairFlight& s : stairs) {
        const Vec2 span = s.top - s.bottom;
        const float len = mm::length(span);
        if (len < 1e-3f) continue;
        const Vec2 dir = span * (1.0f / len);
        const Vec2 side{-dir.y, dir.x};
        const Vec2 d = Vec2{x, z} - s.bottom;
        const float along = d.x * dir.x + d.y * dir.y;
        const float across = std::abs(d.x * side.x + d.y * side.y);
        if (along >= -0.45f && along <= len + 0.45f && across <= s.width * 0.58f) {
            const float t = std::clamp(along / len, 0.0f, 1.0f);
            return s.y0 + t * (s.y1 - s.y0);
        }
    }
    if (hasUpperFloor && currentLocalY >= floorY + 2.0f && !stairwell.contains(x, z)) return upperFloorY;
    return floorY;
}

bool BuildingInterior::blockedAt(float x, float z, float localY, float margin) const {
    if (hasUpperFloor && localY >= floorY + 2.2f) {
        if (!inner.contains(x, z, -margin)) return true;
        for (const InteriorWall& w : upperWalls)
            if (w.r.contains(x, z, -margin)) return true;
        for (const Furniture& f : upperFurniture) {
            if (f.kind == FurnitureKind::Stairs || f.half.x <= 0) continue;
            if (std::abs(x - f.pos.x) < f.half.x + margin && std::abs(z - f.pos.z) < f.half.y + margin) return true;
        }
        if (stairwell.contains(x, z, -margin * 0.5f) && !onStairs(x, z)) return true;
        return false;
    }
    return blocked(x, z, margin);
}

bool BuildingInterior::walkable() const { return !rooms.empty(); }

Vec2 BuildingInterior::clampInside(Vec2 p, float gap) const {
    return {std::clamp(p.x, inner.x0 + gap, inner.x1 - gap), std::clamp(p.y, inner.z0 + gap, inner.z1 - gap)};
}

int BuildingInterior::roomAt(float x, float z) const {
    for (size_t i = 0; i < rooms.size(); ++i)
        if (rooms[i].r.contains(x, z, -PARTITION)) return int(i);
    return -1;
}

BuildingInterior planInterior(const CityPlan& plan, int index) {
    const CityBuilding& b = plan.buildings[size_t(index)];
    BuildingInterior in;
    in.building = index;
    in.inner = {b.r.x0 + SHELL, b.r.z0 + SHELL, b.r.x1 - SHELL, b.r.z1 - SHELL};
    in.floorY = CityPlan::SIDEWALK_Y;
    const bool factory = b.kind == BuildingKind::Factory;
    in.ceilingY = factory ? b.height : CityPlan::GROUND_STOREY;
    Builder B{plan, b, in, Rng(b.seed ^ 0x1a7e0u)};
    if (in.inner.width() < 1.5f || in.inner.depth() < 1.5f) return in;

    auto makeDoor = [&](const FacadeSide& f, int j) {
        const float scale = f.bayWidth / (factory ? 6.0f : NOMINAL_BAY);
        const float centre = factory ? f.bayWidth / 2 : DOOR_CENTRE * scale;
        InteriorDoor d;
        d.pos = f.origin + f.along * (float(j) * f.bayWidth + centre) - f.normal * (SHELL / 2);
        d.normal = f.normal;
        d.width = factory ? 3.4f * scale : DOOR_W * scale;
        d.exterior = true;
        d.side = f.side;
        d.bay = j;
        return d;
    };
    const std::vector<FacadeSide> sides = facadeSides(plan, index);
    for (const FacadeSide& f : sides)
        for (int j = 0; j < f.bays; ++j) {
            const Bay bay = bayKind(b, f, 0, j);
            if (bay != Bay::Door && bay != Bay::FactoryGate) continue;
            const InteriorDoor d = makeDoor(f, j);
            if (doorFacesFreeGround(plan, index, d)) in.doors.push_back(d);
        }
    if (in.doors.empty()) {
        for (bool wantStreet : {true, false}) {
            for (const FacadeSide& f : sides) {
                if (f.street != wantStreet || !in.doors.empty()) continue;
                const int mid = f.bays / 2;
                for (int off = 0; off < f.bays && in.doors.empty(); ++off) {
                    const int j = (off % 2 == 0) ? (mid + (off + 1) / 2) : (mid - (off + 1) / 2);
                    if (j < 0 || j >= f.bays) continue;
                    const InteriorDoor d = makeDoor(f, j);
                    if (doorFacesFreeGround(plan, index, d)) in.doors.push_back(d);
                }
            }
        }
    }
    if (in.doors.empty()) {
        float bestClear = -1e9f;
        InteriorDoor fallback;
        bool hasFallback = false;
        for (const FacadeSide& f : sides) {
            for (int j = 0; j < f.bays; ++j) {
                const InteriorDoor d = makeDoor(f, j);
                const Vec2 probe = d.pos + d.normal * 0.8f;
                float minD = 1e9f;
                for (size_t other = 0; other < plan.buildings.size(); ++other) {
                    if (int(other) == index) continue;
                    const Rect& r = plan.buildings[other].r;
                    const float dx = std::max({r.x0 - probe.x, 0.0f, probe.x - r.x1});
                    const float dz = std::max({r.z0 - probe.y, 0.0f, probe.y - r.z1});
                    const float dist = (dx == 0.0f && dz == 0.0f) ? -std::min({probe.x - r.x0, r.x1 - probe.x, probe.y - r.z0, r.z1 - probe.y}) : std::hypot(dx, dz);
                    minD = std::min(minD, dist);
                }
                if (!hasFallback || minD > bestClear) {
                    bestClear = minD;
                    fallback = d;
                    hasFallback = true;
                }
            }
        }
        if (!hasFallback) {
            fallback.pos = {(b.r.x0 + b.r.x1) * 0.5f, b.r.z0 + SHELL * 0.5f};
            fallback.normal = {0.0f, -1.0f};
            fallback.width = std::min(DOOR_W, std::max(0.9f, b.r.width() - 2.0f * SHELL));
            fallback.exterior = true;
            fallback.side = 0;
            fallback.bay = 0;
        }
        in.doors.push_back(fallback);
    }
    for (int s = 0; s < 4; ++s) B.shellSide(s);

    // rooms (factories: one hall)
    std::vector<Rect> leaves;
    if (factory) leaves.push_back(in.inner);
    else B.split(in.inner, 0, leaves);
    const Vec2 mainDoor = in.doors.empty() ? in.inner.center() : in.doors.front().pos;
    size_t hall = 0;
    float best = 1e9f;
    for (size_t i = 0; i < leaves.size(); ++i) {
        const Vec2 c = leaves[i].center();
        const float dd = length(c - mainDoor);
        if (dd < best) best = dd, hall = i;
    }
    static constexpr HouseRoom CYCLE[] = {HouseRoom::Parlour, HouseRoom::Kitchen, HouseRoom::Bedroom, HouseRoom::Store, HouseRoom::Parlour};
    int next = int(b.seed % 5u);
    for (size_t i = 0; i < leaves.size(); ++i) {
        InteriorRoom room{leaves[i], HouseRoom::Parlour};
        if (factory) room.kind = HouseRoom::Workshop;
        else if (i == hall) room.kind = (b.seed >> 9) % 3u == 0 ? HouseRoom::Shop : HouseRoom::Hall;
        else room.kind = CYCLE[size_t(next++ % 5)];
        in.rooms.push_back(room);
    }
    if (!factory && !in.rooms.empty()) {
        auto tryStairRoom = [&](const Rect& room) {
            for (int t = 0; t < 4; ++t) {
                const int s = (t + int(b.seed % 4u)) % 4;
                const bool alongX = s == 0 || s == 2;
                const float wallLen = alongX ? room.width() : room.depth();
                if (wallLen < 4.2f) continue;
                const float halfW = 0.55f, halfL = 1.3f;
                const Vec2 half = alongX ? Vec2{halfL, halfW} : Vec2{halfW, halfL};
                const Vec2 dir = alongX ? Vec2{1, 0} : Vec2{0, 1};
                const Vec2 cWall = room.center();
                const float cCoord = alongX ? cWall.x : cWall.y;
                Vec2 center;
                switch (s) {
                    case 0: center = {cCoord, room.z0 + halfW + 0.04f}; break;
                    case 2: center = {cCoord, room.z1 - halfW - 0.04f}; break;
                    case 1: center = {room.x1 - halfW - 0.04f, cCoord}; break;
                    default: center = {room.x0 + halfW + 0.04f, cCoord}; break;
                }
                const Vec2 bot = center + dir * halfL;
                const Vec2 top = center - dir * halfL;
                const Vec2 topLand = top - dir * 0.6f;
                const Vec2 botEntry = bot + dir * 0.6f;
                if (!in.inner.contains(topLand.x, topLand.y, -0.45f) || !in.inner.contains(botEntry.x, botEntry.y, -0.45f)) continue;
                if (!B.fits(room, center, half) || !B.fits(room, topLand, {0.42f, 0.42f}) || !B.fits(room, botEntry, {0.42f, 0.42f}))
                    continue;
                const float yaw = yawFacing(dir);
                B.put(FurnitureKind::Stairs, center, yaw, half);
                in.stairs.push_back({bot, top, 1.1f, in.floorY, CityPlan::GROUND_STOREY});
                in.stairwell = {center.x - half.x - 0.08f, center.y - half.y - 0.08f, center.x + half.x + 0.08f, center.y + half.y + 0.08f};
                return true;
            }
            return false;
        };
        if (!tryStairRoom(in.rooms[hall].r)) {
            for (const InteriorRoom& rm : in.rooms)
                if (tryStairRoom(rm.r)) break;
        }
        if (!in.stairs.empty() && b.storeys >= 2) {
            in.hasUpperFloor = true;
            in.upperFloorY = CityPlan::GROUND_STOREY;
            in.ceilingY = CityPlan::GROUND_STOREY + CityPlan::STOREY;
            const Rect& br = b.r;
            in.upperWalls.push_back({{br.x0, br.z0, br.x1, br.z0 + SHELL}, in.upperFloorY, in.ceilingY, true});
            in.upperWalls.push_back({{br.x0, br.z1 - SHELL, br.x1, br.z1}, in.upperFloorY, in.ceilingY, true});
            in.upperWalls.push_back({{br.x0, br.z0 + SHELL, br.x0 + SHELL, br.z1 - SHELL}, in.upperFloorY, in.ceilingY, true});
            in.upperWalls.push_back({{br.x1 - SHELL, br.z0 + SHELL, br.x1, br.z1 - SHELL}, in.upperFloorY, in.ceilingY, true});
            in.upperRooms.push_back({in.inner, (b.seed >> 5) % 2u == 0 ? HouseRoom::Bedroom : HouseRoom::Parlour});
            const StairFlight& sf = in.stairs.front();
            const Vec2 dir = normalize(sf.top - sf.bottom);
            const Vec2 landing = sf.top - dir * 0.7f;
            auto upperOk = [&](Vec2 uc, Vec2 uhalf) {
                if (uc.x - uhalf.x < in.inner.x0 + 0.1f || uc.x + uhalf.x > in.inner.x1 - 0.1f ||
                    uc.y - uhalf.y < in.inner.z0 + 0.1f || uc.y + uhalf.y > in.inner.z1 - 0.1f)
                    return false;
                if (in.stairwell.overlaps({uc.x - uhalf.x, uc.y - uhalf.y, uc.x + uhalf.x, uc.y + uhalf.y}, 0.25f)) return false;
                if (boxOverlapsCircle(uc, uhalf, landing, 0.9f)) return false;
                for (const Furniture& uf : in.upperFurniture)
                    if (uf.half.x > 0 && std::abs(uc.x - uf.pos.x) < uhalf.x + uf.half.x + 0.35f &&
                        std::abs(uc.y - uf.pos.z) < uhalf.y + uf.half.y + 0.35f)
                        return false;
                return true;
            };
            const Vec2 uc = in.inner.center();
            const bool upperBed = in.upperRooms[0].kind == HouseRoom::Bedroom;
            if (in.inner.width() >= 3.0f && in.inner.depth() >= 2.2f && !in.stairwell.overlaps({uc.x - 1.25f, uc.y - 0.85f, uc.x + 1.25f, uc.y + 0.85f}, 0.1f))
                in.upperFurniture.push_back({FurnitureKind::Rug, {uc.x, in.upperFloorY + 0.008f, uc.y}, in.inner.width() >= in.inner.depth() ? 0.0f : mm::PI * 0.5f, {0, 0}});
            const Vec2 uhalf = upperBed ? Vec2{0.52f, 0.95f} : Vec2{0.68f, 0.42f};
            Vec2 tableAt{};
            bool hasUpperTable = false;
            for (const Vec2& cand : {uc, Vec2{in.inner.x0 + 1.2f, in.inner.z0 + 1.2f}, Vec2{in.inner.x1 - 1.2f, in.inner.z1 - 1.2f},
                                     Vec2{in.inner.x0 + 1.2f, in.inner.z1 - 1.2f}, Vec2{in.inner.x1 - 1.2f, in.inner.z0 + 1.2f}}) {
                if (upperOk(cand, uhalf)) {
                    in.upperFurniture.push_back({upperBed ? FurnitureKind::Bed : FurnitureKind::Table, {cand.x, in.upperFloorY, cand.y}, 0.0f, uhalf});
                    if (!upperBed) {
                        tableAt = cand;
                        hasUpperTable = true;
                    }
                    break;
                }
            }
            if (upperBed) {
                const Vec2 th{0.68f, 0.42f};
                for (const Vec2& cand : {Vec2{in.inner.x1 - 1.3f, in.inner.z1 - 1.3f}, Vec2{in.inner.x0 + 1.3f, in.inner.z1 - 1.3f},
                                         Vec2{in.inner.x1 - 1.3f, in.inner.z0 + 1.3f}}) {
                    if (upperOk(cand, th)) {
                        in.upperFurniture.push_back({FurnitureKind::Table, {cand.x, in.upperFloorY, cand.y}, 0.0f, th});
                        tableAt = cand;
                        hasUpperTable = true;
                        break;
                    }
                }
            }
            if (hasUpperTable) {
                for (int s = 0; s < 4; ++s) {
                    const Vec2 cdir = s == 0 ? Vec2{0, -1} : s == 1 ? Vec2{1, 0} : s == 2 ? Vec2{0, 1} : Vec2{-1, 0};
                    const Vec2 at = tableAt + Vec2{cdir.x * 0.96f, cdir.y * 0.74f};
                    if (upperOk(at, {0.2f, 0.2f}))
                        in.upperFurniture.push_back({FurnitureKind::Chair, {at.x, in.upperFloorY, at.y}, yawFacing({-cdir.x, -cdir.y}), {0.2f, 0.2f}});
                }
            }
            int shelvesPlaced = 0;
            for (const Vec2& cand : {Vec2{in.inner.x0 + 0.35f, uc.y}, Vec2{in.inner.x1 - 0.35f, uc.y}, Vec2{uc.x, in.inner.z0 + 0.35f},
                                     Vec2{uc.x, in.inner.z1 - 0.35f}}) {
                const bool sx = std::abs(cand.x - uc.x) > 0.1f;
                const Vec2 sh = sx ? Vec2{0.2f, 0.5f} : Vec2{0.5f, 0.2f};
                if (upperOk(cand, sh)) {
                    const float yaw = sx ? (cand.x < uc.x ? mm::PI / 2 : -mm::PI / 2) : (cand.y < uc.y ? 0.0f : mm::PI);
                    in.upperFurniture.push_back({FurnitureKind::Shelf, {cand.x, in.upperFloorY, cand.y}, yaw, sh});
                    if (++shelvesPlaced >= 2) break;
                }
            }
            for (const Vec2& cand : {Vec2{uc.x, in.inner.z0 + 0.32f}, Vec2{uc.x, in.inner.z1 - 0.32f},
                                     Vec2{in.inner.x0 + 0.32f, uc.y}, Vec2{in.inner.x1 - 0.32f, uc.y}}) {
                const bool sx = std::abs(cand.x - uc.x) > 0.1f;
                const Vec2 hh = sx ? Vec2{0.3f, 0.64f} : Vec2{0.64f, 0.3f};
                if (upperOk(cand, hh)) {
                    const float yaw = sx ? (cand.x < uc.x ? mm::PI / 2 : -mm::PI / 2) : (cand.y < uc.y ? 0.0f : mm::PI);
                    in.upperFurniture.push_back({FurnitureKind::Hearth, {cand.x, in.upperFloorY, cand.y}, yaw, hh});
                    break;
                }
            }
            for (const Vec2& cand : {Vec2{in.inner.x0 + 0.36f, in.inner.z0 + 0.36f}, Vec2{in.inner.x1 - 0.36f, in.inner.z0 + 0.36f},
                                     Vec2{in.inner.x1 - 0.36f, in.inner.z1 - 0.36f}, Vec2{in.inner.x0 + 0.36f, in.inner.z1 - 0.36f}}) {
                if (upperOk(cand, {0.26f, 0.26f})) {
                    in.upperFurniture.push_back({FurnitureKind::Plant, {cand.x, in.upperFloorY, cand.y}, 0.5f, {0.26f, 0.26f}});
                    break;
                }
            }
            in.upperFurniture.push_back({FurnitureKind::WallArt, {uc.x, in.upperFloorY, in.inner.z0 + 0.02f}, 0.0f, {0, 0}});
            in.upperFurniture.push_back({FurnitureKind::WallArt, {uc.x, in.upperFloorY, in.inner.z1 - 0.02f}, mm::PI, {0, 0}});
            in.upperFurniture.push_back({FurnitureKind::Lamp, {uc.x, in.ceilingY, uc.y}, 0.0f, {0, 0}});
        }
    }
    for (const InteriorRoom& rm : in.rooms) B.furnish(rm);
    while (!allRoomsReachable(in)) {
        size_t last = in.furniture.size();
        while (last > 0 && (in.furniture[last - 1].half.x <= 0 || in.furniture[last - 1].kind == FurnitureKind::Stairs)) --last;
        if (last == 0) break;
        in.furniture.erase(in.furniture.begin() + std::ptrdiff_t(last - 1));
    }
    auto addSpotsForFloor = [&](const std::vector<Furniture>& items, float fy, uint8_t fl, const std::vector<InteriorRoom>& rms) {
        auto standClear = [&](Vec2 p) {
            return in.inner.contains(p.x, p.y, -0.25f) && !in.blockedAt(p.x, p.y, fy + 0.1f, 0.25f) &&
                   (!fl || !in.stairwell.contains(p.x, p.y, 0.15f));
        };
        for (const Furniture& f : items) {
            const Vec2 xz{f.pos.x, f.pos.z};
            const Vec2 fwd = f.facing();
            switch (f.kind) {
                case FurnitureKind::Chair:
                    in.spots.push_back({{xz.x, fy, xz.y}, f.yaw, fl, SpotKind::Seat});
                    break;
                case FurnitureKind::Counter: {
                    const Vec2 a = xz + fwd * 0.72f, c2 = xz - fwd * 0.72f;
                    if (standClear(a)) in.spots.push_back({{a.x, fy, a.y}, f.yaw, fl, SpotKind::Counter});
                    else if (standClear(c2)) in.spots.push_back({{c2.x, fy, c2.y}, f.yaw + mm::PI, fl, SpotKind::Counter});
                    break;
                }
                case FurnitureKind::Workbench:
                case FurnitureKind::Stove:
                case FurnitureKind::Hearth: {
                    const Vec2 a = xz + fwd * 0.82f;
                    if (standClear(a)) in.spots.push_back({{a.x, fy, a.y}, yawFacing({-fwd.x, -fwd.y}), fl, SpotKind::Craft});
                    break;
                }
                case FurnitureKind::Shelf: {
                    const Vec2 a = xz + fwd * 0.62f;
                    if (standClear(a)) in.spots.push_back({{a.x, fy, a.y}, yawFacing({-fwd.x, -fwd.y}), fl, SpotKind::Browse});
                    break;
                }
                default: break;
            }
        }
        for (const InteriorRoom& rm : rms) {
            const Vec2 c = rm.r.center();
            const Vec2 deltas[2] = {{0.62f, 0.0f}, {0.0f, 0.62f}};
            for (const Vec2& d : deltas) {
                const Vec2 p0 = c - d, p1 = c + d;
                if (rm.r.contains(p0.x, p0.y, -0.35f) && rm.r.contains(p1.x, p1.y, -0.35f) && standClear(p0) && standClear(p1)) {
                    in.spots.push_back({{p0.x, fy, p0.y}, yawFacing(d), fl, SpotKind::Chat});
                    in.spots.push_back({{p1.x, fy, p1.y}, yawFacing({-d.x, -d.y}), fl, SpotKind::Chat});
                    break;
                }
            }
        }
    };
    addSpotsForFloor(in.furniture, in.floorY, 0, in.rooms);
    if (in.hasUpperFloor) addSpotsForFloor(in.upperFurniture, in.upperFloorY, 1, in.upperRooms);
    return in;
}

}  // namespace game
