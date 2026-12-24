#include "game/content/boss_route.hpp"

#include <algorithm>
#include <cmath>

#include "game/content/district_defs.hpp"

namespace game {
using namespace mm;

int BossRouteGraph::node(const std::string& id) const {
    const auto found = std::find_if(nodes.begin(), nodes.end(), [&](const BossRouteNode& n) { return n.id == id; });
    return found == nodes.end() ? -1 : int(found - nodes.begin());
}

std::vector<int> BossRouteGraph::leaving(int node) const {
    std::vector<int> out;
    for (size_t i = 0; i < edges.size(); ++i)
        if (edges[i].from == node) out.push_back(int(i));
    return out;
}

std::vector<Vec2> BossRouteGraph::line(int edge) const {
    const BossRouteEdge& e = edges[size_t(edge)];
    std::vector<Vec2> points{nodes[size_t(e.from)].at};
    points.insert(points.end(), e.way.begin(), e.way.end());
    points.push_back(nodes[size_t(e.to)].at);
    return points;
}

std::vector<Vec2> BossRouteGraph::walk(int edge) const {
    const BossRouteEdge& e = edges[size_t(edge)];
    const std::vector<Vec2>& between = e.trail.empty() ? e.way : e.trail;
    std::vector<Vec2> points{nodes[size_t(e.from)].field};
    points.insert(points.end(), between.begin(), between.end());
    points.push_back(nodes[size_t(e.to)].field);
    return points;
}

float BossRouteGraph::remaining(int from, const std::vector<int>& visited) const {
    std::vector<float> best(nodes.size(), NO_ROUTE);
    std::vector<uint8_t> closed(nodes.size(), 0);
    for (const int v : visited) closed[size_t(v)] = 1;
    closed[size_t(from)] = 0;
    best[size_t(from)] = 0;
    for (size_t round = 0; round < nodes.size(); ++round) {
        int nearest = -1;
        for (size_t i = 0; i < nodes.size(); ++i)
            if (!closed[i] && best[i] < NO_ROUTE && (nearest < 0 || best[i] < best[size_t(nearest)])) nearest = int(i);
        if (nearest < 0) break;
        closed[size_t(nearest)] = 1;
        for (const BossRouteEdge& e : edges)
            if (e.from == nearest && !closed[size_t(e.to)]) best[size_t(e.to)] = std::min(best[size_t(e.to)], best[size_t(nearest)] + e.length);
    }
    return best[size_t(goal)];
}

float polylineLength(const std::vector<Vec2>& points) {
    float total = 0;
    for (size_t i = 1; i < points.size(); ++i) total += length(points[i] - points[i - 1]);
    return total;
}

Vec2 alongPolyline(const std::vector<Vec2>& points, float metres) {
    for (size_t i = 1; i < points.size(); ++i) {
        const float leg = length(points[i] - points[i - 1]);
        if (metres <= leg && leg > 0) return points[i - 1] + (points[i] - points[i - 1]) * (std::max(0.0f, metres) / leg);
        metres -= leg;
    }
    return points.empty() ? Vec2{} : points.back();
}

float nearestAlong(const std::vector<Vec2>& points, Vec2 from) {
    float best = 1e9f, walked = 0, found = 0;
    for (size_t i = 1; i < points.size(); ++i) {
        const Vec2 way = points[i] - points[i - 1];
        const float leg = std::max(1e-3f, length(way));
        const float along = std::clamp(dot(from - points[i - 1], way) / (leg * leg), 0.0f, 1.0f);
        const float off = length(points[i - 1] + way * along - from);
        if (off <= best) best = off, found = walked + along * leg;
        walked += leg;
    }
    return found;
}

}
