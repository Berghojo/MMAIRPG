#pragma once
#include <optional>

#include "game/content/world_phase.hpp"

namespace game {

struct CivilCatalog;

struct PhaseTimings {
    float awakening = 45, aftermath = 90, reconstruction = 120, restored = 60;
};
PhaseTimings phaseTimings(const CivilCatalog& catalog);

class WorldStateOutfitController {
public:
    void update(float dt, bool eventsRunning, const PhaseTimings& timings);
    WorldPhase phase() const { return forced_.value_or(phase_); }
    void force(std::optional<WorldPhase> phase) { forced_ = phase; }
    bool forced() const { return forced_.has_value(); }
    void reset();

private:
    void enter(WorldPhase phase);

    WorldPhase phase_ = WorldPhase::Normal;
    float elapsed_ = 0;
    std::optional<WorldPhase> forced_;
};

}
