#include "game/sim/outfit_phase.hpp"

#include "game/content/civil_defs.hpp"

namespace game {
namespace {

float secondsOf(const CivilCatalog& catalog, WorldPhase phase, float fallback) {
    const float seconds = catalog.phases[size_t(phase)].seconds;
    return seconds > 0 ? seconds : fallback;
}

}

PhaseTimings phaseTimings(const CivilCatalog& catalog) {
    const PhaseTimings fallback;
    return {secondsOf(catalog, WorldPhase::Awakening, fallback.awakening), secondsOf(catalog, WorldPhase::Aftermath, fallback.aftermath),
            secondsOf(catalog, WorldPhase::Reconstruction, fallback.reconstruction),
            secondsOf(catalog, WorldPhase::Restored, fallback.restored)};
}

void WorldStateOutfitController::enter(WorldPhase phase) {
    phase_ = phase;
    elapsed_ = 0;
}

void WorldStateOutfitController::reset() { enter(WorldPhase::Normal); }

void WorldStateOutfitController::update(float dt, bool eventsRunning, const PhaseTimings& timings) {
    const bool alarmed = phase_ == WorldPhase::Awakening || phase_ == WorldPhase::Encounter;
    if (eventsRunning && !alarmed) return enter(WorldPhase::Awakening);
    if (!eventsRunning && alarmed) return enter(WorldPhase::Aftermath);
    elapsed_ += dt;
    if (phase_ == WorldPhase::Awakening && elapsed_ >= timings.awakening) enter(WorldPhase::Encounter);
    else if (phase_ == WorldPhase::Aftermath && elapsed_ >= timings.aftermath) enter(WorldPhase::Reconstruction);
    else if (phase_ == WorldPhase::Reconstruction && elapsed_ >= timings.reconstruction) enter(WorldPhase::Restored);
    else if (phase_ == WorldPhase::Restored && elapsed_ >= timings.restored) enter(WorldPhase::Normal);
}

}
