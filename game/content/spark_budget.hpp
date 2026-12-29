#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>

#include "engine/core/vecmath.hpp"

namespace game {

constexpr float COMFORTABLE_SPARKS = 260.0f, FEWEST_SPARK_SHARE = 0.25f;
constexpr float SPARK_FADE_BAND = 0.15f, BOLDEST_SPARK = 1.45f;
constexpr float SMOKE_CORRIDOR = 2.4f, SMOKE_BEFORE_HERO = 0.25f;

/** Share of the living sparks that stay visible, so that a crowded fight remains readable. */
inline float sparkShare(size_t living, float comfortable = COMFORTABLE_SPARKS) {
    return living == 0 ? 1.0f : std::clamp(comfortable / float(living), FEWEST_SPARK_SHARE, 1.0f);
}

/** Visibility of a spark with a fixed `rank` in [0, 1): it fades instead of popping when the share changes. */
inline float sparkVisibility(float rank, float share) {
    return share >= 1.0f ? 1.0f : std::clamp((share - rank) / SPARK_FADE_BAND + 1.0f, 0.0f, 1.0f);
}

/** The remaining sparks grow, so that fewer of them carry the same blow. */
inline float sparkBoldness(float share) { return std::min(1.0f / std::sqrt(std::max(share, 1e-3f)), BOLDEST_SPARK); }

/** Smoke between the camera and the hero thins out. */
inline float smokeVisibility(mm::Vec3 at, mm::Vec3 eye, mm::Vec3 hero) {
    const mm::Vec3 way = hero - eye;
    const float span = mm::length(way);
    if (span < 1e-3f) return 1.0f;
    const mm::Vec3 ahead = way * (1.0f / span);
    const float along = mm::dot(at - eye, ahead);
    if (along <= 0 || along >= span) return 1.0f;
    const float aside = mm::length(at - eye - ahead * along) / SMOKE_CORRIDOR;
    return aside >= 1.0f ? 1.0f : SMOKE_BEFORE_HERO + (1.0f - SMOKE_BEFORE_HERO) * aside * aside;
}

}  // namespace game
