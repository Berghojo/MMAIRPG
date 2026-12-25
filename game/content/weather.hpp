#pragma once

#include <optional>
#include <string>

#include "engine/core/math.hpp"
#include "game/content/maps.hpp"

namespace game {

enum class WeatherKind { Clear, Rain, Fog };

struct Climate {
    float rainShare = 0, fogShare = 0;
    float spores = 0;
};

struct Weather {
    float rain = 0;
    float wet = 0;
    float fog = 0;
    float spores = 0;
};

inline constexpr double WEATHER_SPELL_SECONDS = 240.0;
inline constexpr double WEATHER_TURN_SECONDS = 25.0;
inline constexpr double DRYING_SECONDS = 100.0;

const Climate& climateOf(MapId map);
WeatherKind weatherSpell(MapId map, long long spell);
/** Pure function of the map and the seconds since the session began; the first spell is always clear. */
Weather weatherAt(MapId map, double seconds);
Weather steadyWeather(MapId map, WeatherKind kind);
std::optional<WeatherKind> weatherByName(const std::string& name);

/** The colour the district's walls are painted in. */
mm::Vec3 wallTintOf(MapId map);
/** Colour of the light over the district, warmer towards sunrise and sunset. */
mm::Vec3 districtLight(MapId map, float sunHeight);

}  // namespace game
