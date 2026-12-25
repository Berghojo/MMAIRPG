#include "game/sim/event_orchestration.hpp"

#include <algorithm>
#include <cmath>

namespace game {

namespace {
constexpr float LONE_GAP = 1.2f, CROWDED_GAP = 0.75f;
constexpr int CROWD = 5;
constexpr float MEMORY_FADE = 0.55f, FAINTEST_MEMORY = 0.12f;
constexpr float WISH_SECONDS = 240.0f, ELSEWHERE_SHARE = 0.4f;
constexpr float EFFORT_FOR_REWARD = 4.0f, EFFORT_FOR_ALL = 20.0f, LEAST_REWARD = 0.5f;
constexpr float COMPANY_SHARE = 0.4f, MOST_COMPANY = 20.0f;

float crowding(int players) { return std::clamp(float(players - 1) / float(CROWD - 1), 0.0f, 1.0f); }
}

float EventScale::gap(const ValueRange& range, float ticket) const {
    return (range.min + (range.max - range.min) * ticket) * (LONE_GAP + (CROWDED_GAP - LONE_GAP) * crowding(players));
}

int EventScale::most(int usual) const { return std::clamp(usual + (players - 1) / 2, std::min(usual, FEWEST_DISTRICT_EVENTS), MOST_DISTRICT_EVENTS); }

float EventScale::amount(const EventDef& event, float base) const { return base * (1.0f + event.scaling.amount * float(std::max(0, players - 1))); }

float EventScale::time(const EventDef& event, float base) const { return base * std::max(0.5f, 1.0f + event.scaling.time * float(std::max(0, players - 1))); }

EventScene EventTriggerEvaluator::observe(const DistrictStatus& status, bool destination) {
    EventScene scene;
    scene.encounter = status.phase == DistrictPhase::Encounter && status.encounter.active;
    scene.destination = destination;
    scene.marching = status.encounter.route.travelling();
    scene.health = status.encounter.health;
    for (const StructureStatus& s : status.structures) scene.destroyed += s.integrity <= 0 ? 1 : 0;
    return scene;
}

bool EventTriggerEvaluator::ready(const EventDef& event, const EventScene& scene) {
    const EventTrigger& when = event.when;
    if (scene.destroyed < when.destroyed) return false;
    if (!scene.encounter) return true;
    if (scene.health < when.health.min || scene.health > when.health.max) return false;
    return when.destination == Tristate::Any || (when.destination == Tristate::Yes) == scene.destination;
}

float EventTriggerEvaluator::freshness(const DistrictStatus& status, const EventDef& event) {
    const auto told = status.tally.find(event.id);
    return told == status.tally.end() ? 1.0f : std::max(FAINTEST_MEMORY, std::pow(MEMORY_FADE, float(told->second.total())));
}

void EventChainManager::conclude(const EventCatalog& catalog, const EventDef& event, EventOutcome outcome, const std::string& place, float now) {
    std::erase_if(wishes_, [now](const Wish& w) { return w.until < now; });
    for (const EventFollowUp& next : event.followUps)
        if (next.after & outcomeBit(outcome)) wishes_.push_back({catalog.index(next.event), place, now + WISH_SECONDS, next.weight});
}

float EventChainManager::urge(int event, const std::string& place, float now) const {
    float urge = 1;
    for (const Wish& w : wishes_)
        if (w.event == event && w.until >= now) urge = std::max(urge, w.place == place ? w.weight : 1.0f + (w.weight - 1.0f) * ELSEWHERE_SHARE);
    return urge;
}

bool EffortShare::rewarded() const { return earned >= EFFORT_FOR_REWARD; }

float EffortShare::share() const { return rewarded() ? LEAST_REWARD + (1.0f - LEAST_REWARD) * std::min(1.0f, earned / EFFORT_FOR_ALL) : 0.0f; }

float SharedObjectiveTracker::of(int actor) const {
    const auto found = points_.find(actor);
    return found == points_.end() ? 0.0f : found->second;
}

float SharedObjectiveTracker::total() const {
    float sum = 0;
    for (const auto& entry : points_) sum += entry.second;
    return sum;
}

EffortShare SharedObjectiveTracker::judge(int actor, bool active) const {
    EffortShare s;
    s.own = of(actor);
    s.earned = s.own + (active ? COMPANY_SHARE * std::min(MOST_COMPANY, total() - s.own) : 0.0f);
    return s;
}

}
