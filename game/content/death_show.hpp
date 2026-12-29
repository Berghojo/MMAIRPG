#pragma once
#include <string>
#include <vector>

#include "game/content/titan_entrance.hpp"

namespace game {

/** What surrounds a body while it dies: moments in seconds after the death. */
struct DeathShow {
    std::vector<EntranceMoment> moments;

    bool loaded() const { return !moments.empty(); }
};

/** The end of a titan: how its hips sink, when it hits the ground and when it fades away. */
struct TitanDeath : DeathShow {
    std::vector<CurvePoint> sinks;
    float crash = 0;
    Span fades{COLOSSAL_DEATH_SECONDS, COLOSSAL_DEATH_SECONDS + 1};

    float heightAt(float seconds) const;
    float fadedAt(float seconds) const;
};

DeathShow loadFoeDeath(const std::string& directory, const std::string& enemy, mm::Element element, std::vector<std::string>& problems);
TitanDeath readTitanDeath(const mm::JsonVal& root, const std::string& where, const ColossalDef& titan, mm::Element element, std::vector<std::string>& problems);
TitanDeath loadTitanDeath(const std::string& directory, const ColossalDef& titan, mm::Element element, std::vector<std::string>& problems);

}
