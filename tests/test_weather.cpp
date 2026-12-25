#include <cmath>

#include "game/content/weather.hpp"
#include "tests/test.hpp"

using namespace game;

namespace {
constexpr int SPELLS = 400;
constexpr MapId EVERY_MAP[] = {MapId::Innenstadt, MapId::Industriebezirk, MapId::Hafenviertel, MapId::DieTiefe, MapId::Wissenschaftsbezirk, MapId::Aussenbezirk, MapId::Atoxic};

int spellsOf(MapId map, WeatherKind kind) {
    int count = 0;
    for (int i = 1; i <= SPELLS; ++i) count += weatherSpell(map, i) == kind;
    return count;
}
}  // namespace

TEST("Wetter: beginnt klar und trocken, wechselt ohne Spruenge") {
    constexpr double STEP = 0.5;
    constexpr float LARGEST_STEP = 0.03f;
    for (const MapId map : EVERY_MAP) {
        Weather last = weatherAt(map, 0);
        CHECK_EQ(last.rain + last.wet + last.fog, 0.0f);
        for (double t = STEP; t < 60 * WEATHER_SPELL_SECONDS; t += STEP) {
            const Weather now = weatherAt(map, t);
            CHECK(std::abs(now.rain - last.rain) < LARGEST_STEP && std::abs(now.wet - last.wet) < LARGEST_STEP && std::abs(now.fog - last.fog) < LARGEST_STEP);
            CHECK(now.rain >= 0 && now.rain <= 1 && now.wet >= now.rain && now.wet <= 1 && now.fog >= 0 && now.fog <= 1);
            last = now;
        }
    }
}

TEST("Wetter: Regen und Nebel kommen so oft wie im Klima des Bezirks, Sporen nur in Atoxic") {
    for (const MapId map : EVERY_MAP) {
        const Climate& climate = climateOf(map);
        CHECK_NEAR(float(spellsOf(map, WeatherKind::Rain)) / SPELLS, climate.rainShare, 0.08f);
        CHECK_NEAR(float(spellsOf(map, WeatherKind::Fog)) / SPELLS, climate.fogShare, 0.08f);
        CHECK_EQ(weatherAt(map, 0).spores > 0, map == MapId::Atoxic);
    }
    CHECK(climateOf(MapId::Hafenviertel).fogShare > climateOf(MapId::Innenstadt).fogShare);
}

TEST("Wetter: jeder Bezirk hat seine eigene Wandfarbe") {
    for (const MapId a : EVERY_MAP)
        for (const MapId b : EVERY_MAP)
            if (a != b) CHECK(mm::length(wallTintOf(a) - wallTintOf(b)) > 0.04f);
}
