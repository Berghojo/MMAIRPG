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
}

OpenWaySearch::OpenWaySearch(Vec3 from, Vec2 to, const OpenWayLimits& limits)
    : limits_(limits), start_{from.x, from.z}, to_(to), low_{std::min(from.x, to.x) - limits.margin, std::min(from.z, to.y) - limits.margin},
      high_{std::max(from.x, to.x) + limits.margin, std::max(from.z, to.y) + limits.margin}, visited_{{0, 0, -1, from.y, 0, false}}, known_{{cellKey(0, 0), 0}},
      shortfall_(length(to - start_)) {
    open_.push({shortfall_, 0});
}

Vec2 OpenWaySearch::place(const Visited& v) const { return start_ + Vec2{float(v.x), float(v.z)} * limits_.cell; }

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
            Visited next{here.x + step[0], here.z + step[1], current, 0, 0, false};
            const Vec2 spot = place(next);
            if (spot.x < low_.x || spot.y < low_.y || spot.x > high_.x || spot.y > high_.y) continue;
            const float cost = here.cost + length(spot - at);
            const auto found = known_.find(cellKey(next.x, next.z));
            if (found != known_.end() && (visited_[size_t(found->second)].closed || visited_[size_t(found->second)].cost <= cost)) continue;
            if (!passable(world, at, spot, here.height, squeeze, limits_, next.height)) continue;
            next.cost = cost;
            const int index = found != known_.end() ? found->second : int(visited_.size());
            if (found != known_.end()) visited_[size_t(index)] = next;
            else {
                visited_.push_back(next);
                known_.emplace(cellKey(next.x, next.z), index);
            }
            open_.push({cost + length(to_ - spot), index});
        }
    }
    return open_.empty() || expanded_ >= limits_.mostCells;
}

std::vector<Vec2> OpenWaySearch::way() const {
    std::vector<Vec2> way;
    for (int node = nearest_; node > 0; node = visited_[size_t(node)].parent) way.push_back(place(visited_[size_t(node)]));
    std::reverse(way.begin(), way.end());
    return way;
}

std::vector<Vec2> findOpenWay(const MeshCollisionBvh& world, Vec3 from, Vec2 to, const OpenWayLimits& limits) {
    OpenWaySearch search(from, to, limits);
    search.advance(world, limits.mostCells);
    return search.way();
}

}
