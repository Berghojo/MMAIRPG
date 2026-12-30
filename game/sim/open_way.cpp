#include "game/sim/open_way.hpp"

#include <algorithm>
#include <array>
#include <cmath>

#include "game/sim/dungeon.hpp"

namespace game {
using namespace mm;

namespace {
constexpr float SQUEEZE = 0.12f, SQUEEZE_AT_START = 0.45f;
constexpr int STRIDES = 2;
constexpr int LONGEST_LEAP = 4;
constexpr float LEAP_EFFORT = 6.0f, LEAP_CLEARANCE = 0.8f, LEAP_MIDWAY = 0.5f;
constexpr int CELL_OFFSET = 1 << 15;
constexpr std::array<std::array<int, 2>, 8> NEIGHBOURS{{{1, 0}, {-1, 0}, {0, 1}, {0, -1}, {1, 1}, {1, -1}, {-1, 1}, {-1, -1}}};

uint32_t cellKey(int x, int z) { return uint32_t(x + CELL_OFFSET) << 16 | uint32_t(z + CELL_OFFSET); }

bool footing(const MeshCollisionBvh& world, Vec2 at, float from, const OpenWayLimits& limits, float& height) {
    float found = 0;
    if (!world.supportHeight(at.x, at.y, from, Ground::STEP_UP, Ground::FOOT_RADIUS, found) || found < from - limits.deepestDrop) return false;
    height = found;
    return true;
}

bool passable(const MeshCollisionBvh& world, Vec2 a, Vec2 b, float height, float squeeze, const OpenWayLimits& limits, float& arrived) {
    arrived = height;
    for (int k = 1; k <= STRIDES; ++k) {
        const Vec2 at = a + (b - a) * (float(k) / float(STRIDES));
        if (!footing(world, at, arrived, limits, arrived)) return false;
        const Vec3 pushed = world.resolveCapsule({at.x, arrived, at.y}, limits.bodyRadius, limits.bodyHeight);
        if (length(Vec2{pushed.x - at.x, pushed.z - at.y}) > squeeze) return false;
    }
    return true;
}

bool fits(const MeshCollisionBvh& world, Vec3 feet, float squeeze, const OpenWayLimits& limits) {
    const Vec3 pushed = world.resolveCapsule(feet, limits.bodyRadius, limits.bodyHeight);
    return length(Vec2{pushed.x - feet.x, pushed.z - feet.z}) <= squeeze;
}

bool leapable(const MeshCollisionBvh& world, Vec2 a, Vec2 b, float height, const OpenWayLimits& limits, float& arrived) {
    if (!world.supportHeight(b.x, b.y, height, limits.highestLeap, Ground::FOOT_RADIUS, arrived) || arrived < height - limits.deepestDrop) return false;
    if (!fits(world, {b.x, arrived, b.y}, SQUEEZE, limits)) return false;
    const float top = std::max(height, arrived) + LEAP_CLEARANCE;
    const Vec2 middle = (a + b) * 0.5f;
    return fits(world, {a.x, height + (top - height) * LEAP_MIDWAY, a.y}, SQUEEZE_AT_START, limits) && fits(world, {a.x, top, a.y}, SQUEEZE_AT_START, limits) &&
           fits(world, {middle.x, top, middle.y}, SQUEEZE, limits) && fits(world, {b.x, top, b.y}, SQUEEZE, limits);
}
}

OpenWaySearch::OpenWaySearch(Vec3 from, Vec2 to, const OpenWayLimits& limits)
    : limits_(limits), start_{from.x, from.z}, to_(to), low_{std::min(from.x, to.x) - limits.margin, std::min(from.z, to.y) - limits.margin},
      high_{std::max(from.x, to.x) + limits.margin, std::max(from.z, to.y) + limits.margin}, visited_{{0, 0, -1, from.y, 0, false, false}}, known_{{cellKey(0, 0), 0}},
      shortfall_(length(to - start_)) {
    open_.push({shortfall_, 0});
}

Vec2 OpenWaySearch::place(const Visited& v) const { return start_ + Vec2{float(v.x), float(v.z)} * limits_.cell; }

void OpenWaySearch::visit(const Visited& next) {
    const uint32_t key = cellKey(next.x, next.z);
    const auto [found, fresh] = known_.try_emplace(key, int(visited_.size()));
    const int index = found->second;
    if (fresh) visited_.push_back(next);
    else if (visited_[size_t(index)].closed || visited_[size_t(index)].cost <= next.cost) return;
    else visited_[size_t(index)] = next;
    open_.push({next.cost + length(to_ - place(next)), index});
}

void OpenWaySearch::leapFrom(const MeshCollisionBvh& world, int current, const std::array<int, 2>& step) {
    const Visited here = visited_[size_t(current)];
    for (int span = 1; span <= LONGEST_LEAP; ++span) {
        Visited next{here.x + span * step[0], here.z + span * step[1], current, 0, 0, false, true};
        next.cost = here.cost + length(place(next) - place(here)) + LEAP_EFFORT;
        const auto found = known_.find(cellKey(next.x, next.z));
        if (found != known_.end() && (visited_[size_t(found->second)].closed || visited_[size_t(found->second)].cost <= next.cost)) continue;
        if (!leapable(world, place(here), place(next), here.height, limits_, next.height)) continue;
        visit(next);
        return;
    }
}

bool OpenWaySearch::advance(const MeshCollisionBvh& world, int cells) {
    const int pause = std::min(limits_.mostCells, expanded_ + cells);
    while (!open_.empty() && expanded_ < pause) {
        const int current = open_.top().node;
        open_.pop();
        if (visited_[size_t(current)].closed) continue;
        visited_[size_t(current)].closed = true;
        ++expanded_;
        const Visited here = visited_[size_t(current)];
        const Vec2 at = place(here);
        const float squeeze = here.parent < 0 ? SQUEEZE_AT_START : SQUEEZE;
        if (const float left = length(to_ - at); left < shortfall_) shortfall_ = left, nearest_ = current;
        if (shortfall_ < limits_.reached) return true;
        for (const auto& step : NEIGHBOURS) {
            Visited next{here.x + step[0], here.z + step[1], current, 0, 0, false, false};
            const Vec2 spot = place(next);
            if (spot.x < low_.x || spot.y < low_.y || spot.x > high_.x || spot.y > high_.y) continue;
            const float cost = here.cost + length(spot - at);
            const auto found = known_.find(cellKey(next.x, next.z));
            if (found != known_.end() && (visited_[size_t(found->second)].closed || visited_[size_t(found->second)].cost <= cost)) continue;
            next.cost = cost;
            if (passable(world, at, spot, here.height, squeeze, limits_, next.height)) visit(next);
            else if (leaps()) leapFrom(world, current, step);
        }
    }
    return open_.empty() || expanded_ >= limits_.mostCells;
}

std::vector<WayPoint> OpenWaySearch::way() const {
    std::vector<WayPoint> way;
    for (int node = nearest_; node > 0; node = visited_[size_t(node)].parent) {
        const Visited& v = visited_[size_t(node)];
        way.push_back({place(v), v.height, v.leapt});
    }
    std::reverse(way.begin(), way.end());
    return way;
}

std::vector<Vec2> findOpenWay(const MeshCollisionBvh& world, Vec3 from, Vec2 to, const OpenWayLimits& limits) {
    OpenWaySearch search(from, to, limits);
    search.advance(world, limits.mostCells);
    std::vector<Vec2> way;
    for (const WayPoint& p : search.way()) way.push_back(p.at);
    return way;
}

}
