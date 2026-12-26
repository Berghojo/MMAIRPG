#pragma once
#include <cmath>
#include <span>

#include "engine/audio/sounds.hpp"
#include "game/content/maps.hpp"
#include "game/content/water_map.hpp"
#include "game/content/world_phase.hpp"

namespace game {

enum class Haunt : uint8_t { Sky, Street, Shore, Workshop };
enum class Hours : uint8_t { Always, Day, Night };

struct WorldAccent {
    mm::Sfx sound;
    float shortestPause, longestPause;
    float nearest, farthest;
    float gain;
    Haunt haunt;
    Hours hours = Hours::Always;
    bool madeByPeople = false;
};

struct Surroundings {
    MapId map = MapId::Innenstadt;
    bool night = false, indoors = false, undercity = false;
    float rain = 0;
    float crowd = 0;
    float shore = 0;
};

struct NatureLevels {
    float murmur = 0, waves = 0, birds = 0, crickets = 0;
};

std::span<const WorldAccent> worldAccents(MapId map);
bool heardNow(const WorldAccent& accent, bool night, WorldPhase phase);
bool streetsLive(WorldPhase phase);
NatureLevels natureLevels(const Surroundings& around);

constexpr float CROWD_METRES = 40.0f, SHORE_METRES = 32.0f;
float crowdShare(float metresToPerson);
float crowdLevel(float summedShares);
float shoreLevel(float metresToWater);

template <class FloorAt>
float metresToWater(const WaterMap& water, mm::Vec2 from, FloorAt&& floorAt) {
    constexpr float RINGS[] = {0, 4, 8, 13, 19, 26};
    constexpr int DIRECTIONS = 10;
    if (water.empty()) return NO_WATER;
    for (const float ring : RINGS)
        for (int k = 0; k < (ring > 0 ? DIRECTIONS : 1); ++k) {
            const float angle = 2 * mm::PI * float(k) / float(DIRECTIONS);
            const mm::Vec2 at{from.x + std::sin(angle) * ring, from.y + std::cos(angle) * ring};
            if (water.covers(at, floorAt(at))) return ring;
        }
    return NO_WATER;
}

struct HourCall {
    mm::Sfx sound = mm::Sfx::TowerBell;
    int strikes = 0;
};
HourCall hourCall(MapId map);
bool quarterOfDayPassed(float hoursBefore, float hoursNow);

}  // namespace game
