#pragma once
#include <array>
#include <map>
#include <string>
#include <vector>

#include "game/content/event_defs.hpp"
#include "game/sim/district_world.hpp"

namespace game {

struct EventScene {
    bool encounter = false, destination = false, marching = false;
    float health = 1;
    int destroyed = 0;
};

struct EventScale {
    int players = 1;

    float gap(const ValueRange& range, float ticket) const;
    int most(int usual) const;
    float amount(const EventDef& event, float base) const;
    float time(const EventDef& event, float base) const;
};

class EventTriggerEvaluator {
public:
    static EventScene observe(const DistrictStatus& status, bool destination);
    static bool ready(const EventDef& event, const EventScene& scene);
    static float freshness(const DistrictStatus& status, const EventDef& event);
};

class EventChainManager {
public:
    void conclude(const EventCatalog& catalog, const EventDef& event, EventOutcome outcome, const std::string& place, float now);
    float urge(int event, const std::string& place, float now) const;
    void clear() { wishes_.clear(); }

private:
    struct Wish {
        int event = -1;
        std::string place;
        float until = 0, weight = 1;
    };
    std::vector<Wish> wishes_;
};

struct EffortShare {
    float own = 0, earned = 0;
    bool rewarded() const;
    float share() const;
};

class SharedObjectiveTracker {
public:
    void add(int actor, float points) { points_[actor] += points; }
    float of(int actor) const;
    float total() const;
    EffortShare judge(int actor, bool active) const;

private:
    std::map<int, float> points_;
};

constexpr int FEWEST_DISTRICT_EVENTS = 4, MOST_DISTRICT_EVENTS = 8;

}
