#pragma once
#include <map>
#include <string>
#include <vector>

#include "engine/core/vecmath.hpp"
#include "game/content/event_defs.hpp"
#include "game/sim/npc.hpp"

namespace game {

/** A piece that moves on its own: a hand wheel, a lever, the axle of a wagon. Angles in degrees. */
struct EventPropPart {
    std::string model;
    mm::Vec3 at, axis{0, 1, 0};
    float across = 0;
    float from = 0, swing = 0;             // follows how far the work has come
    float runsWhenDone = 0, runs = 0;      // per second
    float rollRadius = 0;                  // turns with the way of a wagon
    float angle(float progress, bool done, float seconds, float way) const;
};

struct EventPropCrew {
    int count = 0;
    NpcPosture posture = NpcPosture::Stand;
    float distance = 1.7f;
    bool walks = false, onlyAfterwards = false, guards = false;
};

enum class WorkTrace : uint8_t { Sparks, Steam, Dust, Wood, Stone, Earth };

struct EventPropLook {
    std::string id, model;
    int stages = 1;
    float across = 0;
    bool leaves = false;  // is gone once it is done
    bool lit = false;     // sheds light once it is done
    std::vector<std::string> standsFor;  // kinds of map props that take the place of this model
    WorkTrace trace = WorkTrace::Dust;
    std::vector<EventPropPart> parts;
    EventPropCrew crew;
    int stageAt(float progress, bool done) const;
    std::string modelAt(float progress, bool done) const;
    std::vector<std::string> models() const;
};

struct EventPropBook {
    std::vector<EventPropLook> looks;
    std::map<std::string, int> words, goals;
    std::string destination;

    const EventPropLook* named(const std::string& id) const;
    /** What stands where heroes have something to do; nullptr = the event's own `prop` without states. */
    const EventPropLook* lookOf(const EventDef& def, const EventStage& stage) const;
};

/** True when the real things of the map this event happens at already are what its model would show. */
bool mapShowsIt(const EventDef& def, const EventStage& stage, const EventPropLook* look);

const char* eventGoalName(EventGoal goal);
EventPropBook readEventProps(const std::string& path, std::vector<std::string>& problems);

}
