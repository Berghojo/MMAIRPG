#include "game/sim/boss_navigation.hpp"

#include <algorithm>
#include <cmath>

namespace game {
using namespace mm;

namespace {
constexpr float LIGHTEST = 0.08f, HEAVIEST = 5.0f;
constexpr float LOOK_AHEAD = 6.0f;
}

bool RouteProgress::passed(int node) const { return std::find(visited.begin(), visited.end(), node) != visited.end(); }

std::vector<int> legsTaken(const BossRouteGraph& graph, const RouteProgress& route) {
    std::vector<int> taken;
    for (size_t i = 1; i < route.visited.size(); ++i)
        for (const int k : graph.leaving(route.visited[i - 1]))
            if (graph.edges[size_t(k)].to == route.visited[i]) taken.push_back(k);
    if (route.travelling()) taken.push_back(route.edge);
    return taken;
}

float DynamicRouteEvaluator::weightOf(const BossRouteEdge& edge) const {
    float factor = 1;
    for (const FlagWeight& i : edge.influences) factor += i.per * float(conditions_.flag(i.flag));
    return edge.weight * std::clamp(factor, LIGHTEST, HEAVIEST) / std::max(0.1f, edge.resistance);
}

std::vector<RouteOption> DynamicRouteEvaluator::weigh(const RouteProgress& progress) const {
    std::vector<RouteOption> out;
    const int here = progress.node();
    if (here < 0) return out;
    const int sectors = int(progress.visited.size()) - 1;
    for (const int k : graph_.leaving(here)) {
        const BossRouteEdge& edge = graph_.edges[size_t(k)];
        if (progress.passed(edge.to)) continue;
        RouteOption option;
        option.edge = k;
        option.remaining = edge.to == graph_.goal ? 0.0f : graph_.remaining(edge.to, progress.visited);
        if (option.remaining >= NO_ROUTE) continue;
        const bool tooEarly = edge.to == graph_.goal && sectors < graph_.leastSectors;
        const bool tooFar = progress.travelled + edge.length + option.remaining > graph_.longest;
        option.open = !tooEarly && !tooFar && conditions_.allows(edge.needs);
        option.weight = option.open ? weightOf(edge) : 0.0f;
        out.push_back(option);
    }
    return out;
}

RouteChoice DynamicRouteEvaluator::choose(const RouteProgress& progress, float ticket) const {
    const std::vector<RouteOption> options = weigh(progress);
    float total = 0;
    for (const RouteOption& o : options) total += o.weight;
    if (total > 0) {
        float left = std::clamp(ticket, 0.0f, 0.9999f) * total;
        for (const RouteOption& o : options)
            if (o.open && (left -= o.weight) < 0) return {o.edge, false};
    }
    RouteChoice emergency{-1, true};
    float shortest = NO_ROUTE;
    for (const RouteOption& o : options) {
        const float whole = graph_.edges[size_t(o.edge)].length + o.remaining;
        if (whole < shortest) shortest = whole, emergency.edge = o.edge;
    }
    return emergency;
}

void BossNavigationController::begin() {
    progress_ = {};
    progress_.visited = {graph_.start};
    progress_.halt = graph_.nodes[size_t(graph_.start)].halt;
}

void BossNavigationController::depart(RouteChoice choice) {
    progress_.edge = choice.edge;
    progress_.forced = choice.forced;
    progress_.along = 0;
    progress_.halt = 0;
}

void BossNavigationController::arrive(float extraHalt) {
    if (!progress_.travelling()) return;
    const BossRouteEdge& edge = graph_.edges[size_t(progress_.edge)];
    progress_.visited.push_back(edge.to);
    progress_.travelled += edge.length;
    progress_.edge = -1;
    progress_.along = 0;
    progress_.halt = graph_.nodes[size_t(edge.to)].halt + extraHalt;
}

int BossNavigationController::heading() const { return progress_.travelling() ? graph_.edges[size_t(progress_.edge)].to : progress_.node(); }

Vec2 BossNavigationController::position() const {
    if (progress_.travelling()) {
        const BossRouteEdge& edge = graph_.edges[size_t(progress_.edge)];
        if (edge.via == Locomotion::Portal) return graph_.nodes[size_t(progress_.along * 2 < edge.length ? edge.from : edge.to)].at;
        return alongPolyline(graph_.line(progress_.edge), progress_.along);
    }
    return graph_.nodes[size_t(std::max(0, progress_.node()))].at;
}

float BossNavigationController::yaw() const {
    const Vec2 here = position();
    const bool strides = progress_.travelling() && graph_.edges[size_t(progress_.edge)].via != Locomotion::Portal;
    const Vec2 there = strides ? alongPolyline(graph_.line(progress_.edge), progress_.along + LOOK_AHEAD) : graph_.nodes[size_t(std::max(0, heading()))].field;
    const Vec2 way = there - here;
    return std::atan2(way.x, way.y);
}

std::vector<int> BossNavigationController::ahead() const {
    std::vector<int> out;
    const int from = heading();
    if (from < 0) return out;
    if (progress_.travelling()) out.push_back(from);
    for (const int k : graph_.leaving(from))
        if (const int to = graph_.edges[size_t(k)].to; !progress_.passed(to) && std::find(out.begin(), out.end(), to) == out.end()) out.push_back(to);
    return out;
}

MovingEncounterZoneManager::MovingEncounterZoneManager(const BossRouteGraph& graph, const RouteProgress& progress, Vec2 boss) : boss_(boss) {
    RouteProgress copy = progress;
    ahead_ = BossNavigationController(graph, copy).ahead();
    behind_ = progress.visited;
    if (!progress.travelling() && !behind_.empty()) behind_.pop_back();
}

bool MovingEncounterZoneManager::holds(EncounterZone zone, Vec2 at, int node) const {
    const float distance = length(at - boss_);
    auto within = [&](const std::vector<int>& list) { return node >= 0 && std::find(list.begin(), list.end(), node) != list.end(); };
    switch (zone) {
        case EncounterZone::Front: return within(ahead_) && distance > FRONT_ZONE_CLEARANCE;
        case EncounterZone::Active: return distance < ACTIVE_ZONE_RADIUS;
        case EncounterZone::Rear: return (node < 0 || within(behind_)) && distance > REAR_ZONE_CLEARANCE;
        case EncounterZone::Count: break;
    }
    return false;
}

std::vector<EncounterZone> MovingEncounterZoneManager::zonesOf(Vec2 at, int node) const {
    std::vector<EncounterZone> out;
    for (const EncounterZone zone : {EncounterZone::Front, EncounterZone::Active, EncounterZone::Rear})
        if (holds(zone, at, node)) out.push_back(zone);
    return out;
}

}
