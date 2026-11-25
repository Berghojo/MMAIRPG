#include "game/sim/raid_escape.hpp"

#include <algorithm>

#include "game/sim/world_sim.hpp"

namespace game {
using namespace mm;

namespace {
constexpr float STANDING_MARGIN = -0.4f;
constexpr float GOAL_INSET = 1.2f;
constexpr float OVERLAP_MARGIN = -0.1f;

bool unsafeRoom(const Room& r, uint64_t unsafe) { return (unsafe & segmentMask(r.segment)) != 0; }

Vec2 insetPoint(const Rect& r, Vec2 p) {
    return {std::clamp(p.x, r.x0 + GOAL_INSET, std::max(r.x0 + GOAL_INSET, r.x1 - GOAL_INSET)),
            std::clamp(p.y, r.z0 + GOAL_INSET, std::max(r.z0 + GOAL_INSET, r.z1 - GOAL_INSET))};
}

bool onUnsafeFloor(const DungeonLayout& d, Vec2 p, uint64_t unsafe, float margin) {
    for (const Room& r : d.rooms)
        if (unsafeRoom(r, unsafe) && r.r.contains(p.x, p.y, margin)) return true;
    return false;
}
}  // namespace

uint64_t segmentMask(int segment) { return segment >= 0 && segment < RAID_MAX_SEGMENTS ? uint64_t(1) << segment : 0; }

uint64_t pendingSegments(const std::vector<Telegraph>& telegraphs) {
    uint64_t pending = 0;
    for (const Telegraph& t : telegraphs) pending |= segmentMask(t.segment);
    return pending;
}

bool standsOnSegments(const DungeonLayout& d, Vec2 p, uint64_t segments) { return onUnsafeFloor(d, p, segments, STANDING_MARGIN); }

bool safeFloorGoal(const DungeonLayout& d, int site, uint64_t unsafe, Vec2 from, Vec2& goal) {
    if (site < 0 || site >= int(d.bossSites.size())) return false;
    const Rect& arena = d.bossSites[size_t(site)].arena;
    float best = 1e9f;
    for (const Room& r : d.rooms) {
        if (r.kind == RoomKind::Pool || unsafeRoom(r, unsafe) || !r.r.overlaps(arena, OVERLAP_MARGIN)) continue;
        const Vec2 candidate = insetPoint(r.r, from);
        if (onUnsafeFloor(d, candidate, unsafe, 0.0f)) continue;
        const float distance = length(candidate - from);
        if (distance >= best) continue;
        best = distance;
        goal = candidate;
    }
    return best < 1e9f;
}

}  // namespace game
