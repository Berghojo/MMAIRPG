#include "game/content/weather.hpp"

#include <algorithm>
#include <array>
#include <cmath>

#include "engine/core/rng.hpp"

namespace game {
using namespace mm;

namespace {

struct DistrictAir {
    MapId map;
    Climate climate;
    Vec3 walls;
    Vec3 light;
};

const std::array<DistrictAir, MAP_COUNT> AIR{{
    {MapId::Innenstadt, {0.24f, 0.06f, 0.0f}, {1.08f, 1.00f, 0.87f}, {1.03f, 1.00f, 0.95f}},
    {MapId::Industriebezirk, {0.28f, 0.14f, 0.0f}, {1.14f, 0.90f, 0.74f}, {1.05f, 0.98f, 0.90f}},
    {MapId::Hafenviertel, {0.28f, 0.44f, 0.0f}, {0.84f, 0.99f, 1.09f}, {0.96f, 1.00f, 1.05f}},
    {MapId::DieTiefe, {0.0f, 0.34f, 0.0f}, {0.94f, 0.86f, 1.06f}, {0.98f, 0.96f, 1.04f}},
    {MapId::Wissenschaftsbezirk, {0.20f, 0.06f, 0.0f}, {0.95f, 1.02f, 1.10f}, {0.98f, 1.01f, 1.04f}},
    {MapId::Aussenbezirk, {0.26f, 0.18f, 0.0f}, {1.05f, 1.02f, 0.90f}, {1.02f, 1.01f, 0.96f}},
    {MapId::Atoxic, {0.0f, 0.20f, 1.0f}, {0.76f, 1.02f, 0.97f}, {0.94f, 1.03f, 1.02f}},
}};

constexpr Vec3 LOW_SUN_LIGHT{1.10f, 0.98f, 0.86f};
constexpr float LOW_SUN = 0.34f;

const DistrictAir& airOf(MapId map) {
    const auto found = std::find_if(AIR.begin(), AIR.end(), [&](const DistrictAir& a) { return a.map == map; });
    return found == AIR.end() ? AIR.front() : *found;
}

float rampUp(double seconds) { return float(std::clamp(seconds / WEATHER_TURN_SECONDS, 0.0, 1.0)); }

}  // namespace

const Climate& climateOf(MapId map) { return airOf(map).climate; }

Vec3 wallTintOf(MapId map) { return airOf(map).walls; }

Vec3 districtLight(MapId map, float sunHeight) {
    const float low = sunHeight > 0.0f ? std::clamp(1.0f - sunHeight / LOW_SUN, 0.0f, 1.0f) : 0.0f;
    return airOf(map).light * (Vec3{1, 1, 1} + (LOW_SUN_LIGHT - Vec3{1, 1, 1}) * low);
}

WeatherKind weatherSpell(MapId map, long long spell) {
    if (spell <= 0) return WeatherKind::Clear;
    const Climate& climate = climateOf(map);
    const float roll = float(hashToFloat(hash2(mapInfo(map).salt ^ 0x3ea7u, int(spell), int(map))));
    if (roll < climate.rainShare) return WeatherKind::Rain;
    return roll < climate.rainShare + climate.fogShare ? WeatherKind::Fog : WeatherKind::Clear;
}

Weather steadyWeather(MapId map, WeatherKind kind) {
    Weather w;
    w.spores = climateOf(map).spores;
    if (kind == WeatherKind::Rain) w.rain = w.wet = 1.0f;
    if (kind == WeatherKind::Fog) w.fog = 1.0f;
    return w;
}

Weather weatherAt(MapId map, double seconds) {
    const long long spell = (long long)(std::floor(std::max(seconds, 0.0) / WEATHER_SPELL_SECONDS));
    const double since = std::max(seconds, 0.0) - double(spell) * WEATHER_SPELL_SECONDS;
    const WeatherKind before = weatherSpell(map, spell - 1), now = weatherSpell(map, spell), after = weatherSpell(map, spell + 1);
    const float opening = before == now ? 1.0f : rampUp(since);
    const float closing = after == now ? 1.0f : rampUp(WEATHER_SPELL_SECONDS - since);
    const float strength = std::min(opening, closing);
    Weather w = steadyWeather(map, WeatherKind::Clear);
    if (now == WeatherKind::Rain) {
        w.rain = strength;
        w.wet = opening;
    } else {
        if (now == WeatherKind::Fog) w.fog = strength;
        if (before == WeatherKind::Rain) w.wet = float(std::clamp(1.0 - since / DRYING_SECONDS, 0.0, 1.0));
    }
    return w;
}

std::optional<WeatherKind> weatherByName(const std::string& name) {
    if (name == "klar") return WeatherKind::Clear;
    if (name == "regen") return WeatherKind::Rain;
    if (name == "nebel") return WeatherKind::Fog;
    return std::nullopt;
}

}  // namespace game
