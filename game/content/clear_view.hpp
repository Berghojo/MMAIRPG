#pragma once
#include <algorithm>

#include "engine/core/vecmath.hpp"

namespace game {

/** The clear picture of a fight: what threatens the hero comes first, then the hero, then everything else. */
constexpr float FOE_EFFECT_SHARE = 0.85f, FOE_SMOKE_SHARE = 0.55f, HERO_EFFECT_SHARE = 0.8f, CLEAR_SMOKE_SHARE = 0.4f, DEATH_EFFECT_SHARE = 0.6f;
constexpr float CLEAR_COMFORTABLE_SPARKS = 110.0f;
constexpr float FAINTEST_WARNING = 0.3f, WARNING_FADES_OVER = 7.0f;
constexpr float CLOSE_TO_CAMERA = 3.4f, NEARER_THAN_HERO = 0.85f, VIEW_CORRIDOR = 0.8f, BESIDE_HERO = 1.0f, CLEAR_PLATE_METRES = 12.0f;

/** How strongly a warned area is drawn, by the metres between the hero and its edge (negative = the hero stands in it). */
inline float warningShare(float metresOutside) { return std::clamp(1.0f - metresOutside / WARNING_FADES_OVER, FAINTEST_WARNING, 1.0f); }

/** Whether a companion stands between the camera and the hero, or right in front of the lens. */
inline bool blocksView(mm::Vec3 body, mm::Vec3 eye, mm::Vec3 hero) {
    const mm::Vec2 toBody{body.x - eye.x, body.z - eye.z}, toHero{hero.x - eye.x, hero.z - eye.z};
    const float span = mm::length(toHero);
    if (mm::length(toBody) < std::min(CLOSE_TO_CAMERA, NEARER_THAN_HERO * span)) return true;
    if (span < 1e-3f) return false;
    const mm::Vec2 ahead = toHero * (1.0f / span);
    const float along = mm::dot(toBody, ahead);
    return along > 0 && along < span - BESIDE_HERO && mm::length(toBody - ahead * along) < VIEW_CORRIDOR;
}

/** Bars only over enemies that matter right now. */
inline bool showsPlate(bool focused, bool towering, bool hurt, float metres) { return focused || towering || (hurt && metres < CLEAR_PLATE_METRES); }

constexpr float PRESSING_METRES = 9.0f, CROWD_VIEW_RATE = 1.2f;

/** Metres the camera steps back while many foes press around the hero. */
inline float roomForTheCrowd(float foes) {
    constexpr float A_FEW = 3.0f, A_CROWD = 9.0f, FARTHER = 1.8f;
    return FARTHER * std::clamp((foes - A_FEW) / (A_CROWD - A_FEW), 0.0f, 1.0f);
}

/** Effects that hang between the camera and the hero turn glassy, so that the hero stays in sight. */
inline float effectShareBefore(mm::Vec3 effect, mm::Vec3 eye, mm::Vec3 heroFeet) {
    constexpr float CHEST = 1.1f, BODY_REACH = 0.8f, IN_THE_WAY = 1.2f, GLASSY = 0.3f;
    const mm::Vec3 toHero = heroFeet + mm::Vec3{0, CHEST, 0} - eye, toEffect = effect - eye;
    const float span = mm::length(toHero);
    if (span < 1e-3f) return 1;
    const mm::Vec3 ahead = toHero * (1.0f / span);
    const float along = mm::dot(toEffect, ahead);
    if (along <= 0 || along > span - BODY_REACH) return 1;
    const float aside = mm::length(toEffect - ahead * along);
    return aside >= IN_THE_WAY ? 1.0f : GLASSY + (1.0f - GLASSY) * aside / IN_THE_WAY;
}

}  // namespace game
