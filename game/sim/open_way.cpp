#include "game/sim/open_way.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <queue>
#include <unordered_map>

#include "game/sim/dungeon.hpp"

namespace game {
using namespace mm;

namespace {
constexpr float SQUEEZE = 0.12f, SQUEEZE_AT_START = 0.45f;
constexpr int STRIDES = 2;
constexpr int CELL_OFFSET = 1 << 15;
constexpr std::array<std::array<int, 2>, 8> NEIGHBOURS{{{1, 0}, {-1, 0}, {0, 1}, {0, -1}, {1, 1}, {1, -1}, {-1, 1}, {-1, -1}}};

struct Visited {
    int x = 0, z = 0, parent = -1;
    float height = 0, cost = 0;
    bool closed = false;
};

struct Open {
    float estimate = 0;
    int node = 0;
    bool operator<(const Open& o) const { return estimate != o.estimate ? estimate > o.estimate : node > o.node; }
};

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

std::vector<Vec2> findOpenWay(const MeshCollisionBvh& world, Vec3 from, Vec2 to, const OpenWayLimits& limits) {
    const Vec2 start{from.x, from.z};
    const Vec2 low{std::min(start.x, to.x) - limits.margin, std::min(start.y, to.y) - limits.margin}, high{std::max(start.x, to.x) + limits.margin, std::max(start.y, to.y) + limits.margin};
    auto place = [&](const Visited& v) { return start + Vec2{float(v.x), float(v.z)} * limits.cell; };
    std::vector<Visited> visited{{0, 0, -1, from.y, 0, false}};
    std::unordered_map<uint32_t, int> known{{cellKey(0, 0), 0}};
    std::priority_queue<Open> open;
    open.push({length(to - start), 0});
    int nearest = 0;
    float shortfall = length(to - start);
    for (int expanded = 0; !open.empty() && expanded < limits.mostCells;) {
        const int current = open.top().node;
        open.pop();
        if (visited[size_t(current)].closed) continue;
        visited[size_t(current)].closed = true;
        ++expanded;
        const Visited here = visited[size_t(current)];
        const Vec2 at = place(here);
        const float squeeze = here.parent < 0 ? SQUEEZE_AT_START : SQUEEZE;
        if (const float left = length(to - at); left < shortfall) shortfall = left, nearest = current;
        if (shortfall < limits.reached) break;
        for (const auto& step : NEIGHBOURS) {
            Visited next{here.x + step[0], here.z + step[1], current, 0, 0, false};
            const Vec2 spot = place(next);
            if (spot.x < low.x || spot.y < low.y || spot.x > high.x || spot.y > high.y) continue;
            const float cost = here.cost + length(spot - at);
            const auto found = known.find(cellKey(next.x, next.z));
            if (found != known.end() && (visited[size_t(found->second)].closed || visited[size_t(found->second)].cost <= cost)) continue;
            if (!passable(world, at, spot, here.height, squeeze, limits, next.height)) continue;
            next.cost = cost;
            const int index = found != known.end() ? found->second : int(visited.size());
            if (found != known.end()) visited[size_t(index)] = next;
            else {
                visited.push_back(next);
                known.emplace(cellKey(next.x, next.z), index);
            }
            open.push({cost + length(to - spot), index});
        }
    }
    std::vector<Vec2> way;
    for (int node = nearest; node > 0; node = visited[size_t(node)].parent) way.push_back(place(visited[size_t(node)]));
    std::reverse(way.begin(), way.end());
    return way;
}

}
