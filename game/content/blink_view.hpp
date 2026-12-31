#pragma once
#include <algorithm>
#include <cmath>

#include "engine/core/math.hpp"
#include "game/sim/ability.hpp"

namespace game {

/** From the first to the last blink of an ability that leaps from body to body; empty for a single leap. */
struct BlinkSpan {
    float from = 0, to = 0;
    bool active() const { return to > from; }
    bool holds(float time) const { return active() && time >= from && time < to; }
};

inline BlinkSpan blinkSpan(const SkillDef& def) {
    BlinkSpan span;
    int blinks = 0;
    for (int i = 0; i < def.markerCount; ++i) {
        const AbilityMarker& marker = def.markers[size_t(i)];
        if (marker.cue != AbilityCue::Hunt) continue;
        span.from = blinks == 0 ? marker.time : std::min(span.from, marker.time);
        span.to = std::max(span.to, marker.time);
        ++blinks;
    }
    return blinks > 1 ? span : BlinkSpan{};
}

/** The camera stays where a dance of blinks began and steps back to show it, then glides to where the last blink ended. */
class BlinkView {
public:
    static constexpr float STEPS_BACK = 4.5f, GLIDE_SECONDS = 0.6f, GLIDE_RATE = 6.0f, FARTHEST_STAGE = 40.0f;

    mm::Vec3 focus(const SkillDef* running, float time, mm::Vec3 hero, float dt) {
        const bool dancing = running && blinkSpan(*running).holds(time);
        if (dancing) glide_ = GLIDE_SECONDS;
        else glide_ = std::max(0.0f, glide_ - dt);
        if (!dancing || length(stage_ - hero) > FARTHEST_STAGE) stage_ = hero;
        holding_ = dancing;
        return stage_;
    }
    bool holding() const { return holding_; }
    float further() const { return holding_ ? STEPS_BACK : 0.0f; }
    float rate(float usual) const { return glide_ > 0 ? std::min(usual, GLIDE_RATE + (usual - GLIDE_RATE) * (1.0f - glide_ / GLIDE_SECONDS)) : usual; }

private:
    mm::Vec3 stage_{};
    float glide_ = 0;
    bool holding_ = false;
};

}  // namespace game
