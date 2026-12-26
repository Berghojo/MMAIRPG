#include "game/sim/world_sounds.hpp"

#include <algorithm>
#include <cmath>

namespace game {
using mm::Sfx;

namespace {
constexpr bool PEOPLE = true;

constexpr WorldAccent INNER_CITY[] = {
    {Sfx::ForgeHammer, 14, 34, 14, 45, 0.45f, Haunt::Workshop, Hours::Day, PEOPLE},
    {Sfx::TownCough, 16, 45, 6, 18, 0.5f, Haunt::Street, Hours::Always, PEOPLE},
    {Sfx::Clockwork, 14, 30, 6, 20, 0.6f, Haunt::Workshop, Hours::Always, PEOPLE},
    {Sfx::CrowCall, 25, 60, 20, 50, 0.4f, Haunt::Sky, Hours::Day},
    {Sfx::CatMeow, 40, 100, 10, 30, 0.45f, Haunt::Street, Hours::Night},
    {Sfx::DogBark, 40, 95, 30, 70, 0.4f, Haunt::Street, Hours::Night},
};
constexpr WorldAccent INDUSTRY[] = {
    {Sfx::SteamHammer, 7, 18, 20, 70, 0.6f, Haunt::Workshop, Hours::Always, PEOPLE},
    {Sfx::ForgeHammer, 8, 20, 12, 45, 0.55f, Haunt::Workshop, Hours::Always, PEOPLE},
    {Sfx::SkVent, 12, 30, 15, 40, 0.35f, Haunt::Workshop},
    {Sfx::TownCough, 18, 50, 6, 18, 0.5f, Haunt::Street, Hours::Always, PEOPLE},
    {Sfx::DogBark, 45, 110, 30, 70, 0.4f, Haunt::Street, Hours::Night},
};
constexpr WorldAccent HARBOUR[] = {
    {Sfx::GullCall, 6, 18, 12, 45, 0.5f, Haunt::Sky, Hours::Day},
    {Sfx::ShipCreak, 7, 20, 6, 28, 0.6f, Haunt::Shore},
    {Sfx::ShipHorn, 70, 160, 60, 140, 0.55f, Haunt::Shore},
    {Sfx::ForgeHammer, 18, 45, 15, 50, 0.4f, Haunt::Workshop, Hours::Day, PEOPLE},
    {Sfx::CatMeow, 40, 100, 10, 30, 0.45f, Haunt::Street, Hours::Night},
};
constexpr WorldAccent DEPTHS[] = {
    {Sfx::RatSqueak, 9, 26, 3, 14, 0.6f, Haunt::Street},
    {Sfx::AmbDrip, 2, 7, 3, 16, 0.4f, Haunt::Street},
    {Sfx::AmbGroan, 18, 42, 15, 40, 0.45f, Haunt::Street},
    {Sfx::TownCough, 12, 32, 6, 20, 0.55f, Haunt::Street, Hours::Always, PEOPLE},
    {Sfx::DogBark, 40, 90, 25, 70, 0.4f, Haunt::Street},
};
constexpr WorldAccent SCIENCE[] = {
    {Sfx::ElectricArc, 9, 24, 12, 45, 0.5f, Haunt::Workshop},
    {Sfx::Clockwork, 7, 18, 5, 20, 0.7f, Haunt::Workshop},
    {Sfx::CrowCall, 40, 90, 20, 50, 0.35f, Haunt::Sky, Hours::Day},
    {Sfx::OwlCall, 25, 60, 20, 50, 0.5f, Haunt::Sky, Hours::Night},
};
constexpr WorldAccent COUNTRY[] = {
    {Sfx::CattleLow, 25, 65, 30, 80, 0.5f, Haunt::Street, Hours::Day},
    {Sfx::SheepBleat, 20, 55, 25, 70, 0.45f, Haunt::Street, Hours::Day},
    {Sfx::CrowCall, 16, 45, 20, 60, 0.45f, Haunt::Sky, Hours::Day},
    {Sfx::DogBark, 45, 110, 40, 90, 0.4f, Haunt::Street},
    {Sfx::OwlCall, 14, 36, 15, 45, 0.55f, Haunt::Sky, Hours::Night},
    {Sfx::FrogCroak, 3, 9, 4, 28, 0.5f, Haunt::Shore, Hours::Night},
};
constexpr WorldAccent TOXIC[] = {
    {Sfx::ToxicBubbles, 4, 12, 4, 20, 0.6f, Haunt::Street},
    {Sfx::AmbGroan, 12, 30, 15, 45, 0.6f, Haunt::Street},
    {Sfx::ElectricArc, 18, 45, 15, 45, 0.45f, Haunt::Workshop},
    {Sfx::RatSqueak, 20, 50, 4, 15, 0.5f, Haunt::Street},
};

float singingShare(MapId map) {
    switch (map) {
        case MapId::Aussenbezirk: return 1.0f;
        case MapId::Wissenschaftsbezirk: return 0.6f;
        case MapId::Innenstadt: return 0.3f;
        default: return 0.0f;
    }
}
}  // namespace

std::span<const WorldAccent> worldAccents(MapId map) {
    switch (map) {
        case MapId::Innenstadt: return INNER_CITY;
        case MapId::Industriebezirk: return INDUSTRY;
        case MapId::Hafenviertel: return HARBOUR;
        case MapId::DieTiefe: return DEPTHS;
        case MapId::Wissenschaftsbezirk: return SCIENCE;
        case MapId::Aussenbezirk: return COUNTRY;
        case MapId::Atoxic: return TOXIC;
        case MapId::Count: break;
    }
    return {};
}

bool streetsLive(WorldPhase phase) { return phase == WorldPhase::Normal || phase == WorldPhase::Reconstruction || phase == WorldPhase::Restored; }

bool heardNow(const WorldAccent& accent, bool night, WorldPhase phase) {
    if (accent.madeByPeople && !streetsLive(phase)) return false;
    return accent.hours == Hours::Always || (accent.hours == Hours::Night) == night;
}

NatureLevels natureLevels(const Surroundings& around) {
    constexpr float MURMUR = 0.24f, WAVES = 0.24f, BIRDS = 0.14f, CRICKETS = 0.1f, THROUGH_WALLS = 0.3f;
    if (around.undercity) return {};
    const float walls = around.indoors ? THROUGH_WALLS : 1.0f;
    const float openWater = around.map == MapId::DieTiefe ? 0.0f : around.shore;
    const float singing = singingShare(around.map) * walls * (1.0f - std::clamp(around.rain, 0.0f, 1.0f));
    return {MURMUR * around.crowd, WAVES * openWater * walls, around.night ? 0.0f : BIRDS * singing, around.night ? CRICKETS * singing : 0.0f};
}

float crowdShare(float metresToPerson) { return std::max(0.0f, 1.0f - metresToPerson / CROWD_METRES); }

float crowdLevel(float summedShares) {
    constexpr float LONELY = 1.0f, FULL = 12.0f;
    return std::sqrt(std::clamp((summedShares - LONELY) / (FULL - LONELY), 0.0f, 1.0f));
}

float shoreLevel(float metresToWater) { return std::clamp(1.0f - metresToWater / SHORE_METRES, 0.0f, 1.0f); }

HourCall hourCall(MapId map) {
    switch (map) {
        case MapId::Innenstadt: return {Sfx::TowerBell, 3};
        case MapId::Wissenschaftsbezirk: return {Sfx::TowerBell, 2};
        case MapId::Industriebezirk: return {Sfx::ShiftWhistle, 1};
        case MapId::Hafenviertel: return {Sfx::ShipHorn, 1};
        default: return {};
    }
}

bool quarterOfDayPassed(float hoursBefore, float hoursNow) {
    constexpr float QUARTER = 6.0f;
    return hoursBefore >= 0 && int(hoursBefore / QUARTER) != int(hoursNow / QUARTER);
}

}  // namespace game
