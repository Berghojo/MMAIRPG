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
    int theme = -1;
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

enum class EncounterZone : uint8_t { Front, Active, Rear, Count };

enum class EventOutcome : uint8_t { Success, Partial, Failure, Timeout, Count };
constexpr uint8_t outcomeBit(EventOutcome o) { return uint8_t(1u << unsigned(o)); }

enum class Tristate : uint8_t { Any, Yes, No };

struct EventTrigger {
    ValueRange health{0, 1};
    Tristate destination = Tristate::Any;
    int destroyed = 0;
};

struct EventScaling {
    float amount = 0, time = 0;
};

struct EventFollowUp {
    std::string event;
    uint8_t after = 0;
    float weight = 5;
};

struct EventDef {
    std::string id, name, map, announce, prop;
    int theme = -1;
    float patience = 240;
    float integrity = 100;
    float weight = 1;
    int xp = 0, coins = 0;
    uint8_t phases = 0;
    std::vector<DistrictNeed> needs;
    float chance = 1, cooldown = 0;
    std::string easedBy;
    Consequence success, partial, failure, timeout;
    float partialFrom = 0.5f;
    EventTrigger when;
    EventScaling scaling;
    std::vector<EventFollowUp> followUps;
    EncounterZone zone = EncounterZone::Count;
    std::vector<std::string> ruins;
    std::vector<std::string> things, towards;  // kinds of map props the event happens at, and where a haul or trip leads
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
