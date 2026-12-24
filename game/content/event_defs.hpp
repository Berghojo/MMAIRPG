#pragma once
#include <string>
#include <vector>

#include "engine/core/vecmath.hpp"
#include "game/content/district_defs.hpp"
#include "game/content/enemy_defs.hpp"

namespace game {

enum class EventGoal : uint8_t { Defend, Valves, Escort, Hunt, Collect, Hold, Chase, Jump, Work, Deliver };

struct WaveMember {
    int enemy = -1;
    int count = 1;
    float perExtraMember = 0;
};

struct EventWave {
    float delay = 0;
    float progress = 0;
    std::vector<WaveMember> members;
};

struct EventHazard {
    float gap = 0, radius = 3, windup = 1.8f, damage = 20;
    int count = 1;
};

struct EventStage {
    std::string id, text, alias, marker, action, counter;
    EventGoal goal = EventGoal::Defend;
    float time = 240;
    float amount = 0;
    float flee = 0;
    float reach = 0;
    bool gentle = false;
    EventHazard hazard;
    std::vector<EventWave> waves;
    int next = -1, fallback = -1;
};

struct EventSite {
    mm::Vec2 at;
    std::vector<mm::Vec2> entries, objectives, path;
};

struct EventDef {
    std::string id, name, map, announce, prop;
    float patience = 240;
    float integrity = 100;
    float weight = 1;
    int xp = 0, coins = 0;
    uint8_t phases = 0;
    std::vector<DistrictNeed> needs;
    float chance = 1, cooldown = 0;
    std::string easedBy;
    Consequence success, failure;
    std::vector<EventSite> sites;
    std::vector<EventStage> stages;
};

struct EventCatalog {
    std::vector<EventDef> events;

    int index(const std::string& id) const;
    const EventDef* event(int i) const { return i >= 0 && i < int(events.size()) ? &events[size_t(i)] : nullptr; }
};

bool addEventDefinitions(const std::string& json, const EnemyCatalog& enemies, EventCatalog& catalog, std::vector<std::string>& problems);
EventCatalog loadEventCatalog(const std::string& directory, const EnemyCatalog& enemies, std::vector<std::string>& problems);
const EventCatalog& eventCatalog();

}
