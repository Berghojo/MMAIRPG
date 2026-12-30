#pragma once
#include <functional>
#include <string>
#include <vector>

#include "game/content/boss_route.hpp"
#include "game/content/district_defs.hpp"
#include "game/content/event_defs.hpp"

namespace game {

struct RouteProgress {
    std::vector<int> visited;
    int edge = -1;
    float along = 0, halt = 0, travelled = 0;
    bool forced = false;

    int node() const { return visited.empty() ? -1 : visited.back(); }
    bool travelling() const { return edge >= 0; }
    bool passed(int node) const;
};

/** The edges a titan has already travelled, the one it is on included. */
std::vector<int> legsTaken(const BossRouteGraph& graph, const RouteProgress& route);

struct RouteConditions {
    std::function<bool(const std::vector<DistrictNeed>&)> allows;
    std::function<int(const std::string&)> flag;
};

struct RouteOption {
    int edge = -1;
    float weight = 0;
    bool open = false;
    float remaining = NO_ROUTE;
};

struct RouteChoice {
    int edge = -1;
    bool forced = false;
};

class DynamicRouteEvaluator {
public:
    DynamicRouteEvaluator(const BossRouteGraph& graph, RouteConditions conditions) : graph_(graph), conditions_(std::move(conditions)) {}

    std::vector<RouteOption> weigh(const RouteProgress& progress) const;
    RouteChoice choose(const RouteProgress& progress, float ticket) const;

private:
    float weightOf(const BossRouteEdge& edge) const;

    const BossRouteGraph& graph_;
    RouteConditions conditions_;
};

class BossNavigationController {
public:
    BossNavigationController(const BossRouteGraph& graph, RouteProgress& progress) : graph_(graph), progress_(progress) {}

    void begin();
    void depart(RouteChoice choice);
    void arrive(float extraHalt);
    bool atGoal() const { return !progress_.travelling() && progress_.node() == graph_.goal; }
    int heading() const;
    mm::Vec2 position() const;
    float yaw() const;
    std::vector<int> ahead() const;

private:
    const BossRouteGraph& graph_;
    RouteProgress& progress_;
};

class MovingEncounterZoneManager {
public:
    MovingEncounterZoneManager(const BossRouteGraph& graph, const RouteProgress& progress, mm::Vec2 boss);

    std::vector<EncounterZone> zonesOf(mm::Vec2 at, int node) const;
    bool holds(EncounterZone zone, mm::Vec2 at, int node) const;
    const std::vector<int>& ahead() const { return ahead_; }
    mm::Vec2 boss() const { return boss_; }

private:
    std::vector<int> ahead_, behind_;
    mm::Vec2 boss_;
};

constexpr float ACTIVE_ZONE_RADIUS = 105.0f, REAR_ZONE_CLEARANCE = 85.0f, FRONT_ZONE_CLEARANCE = 75.0f;

}
