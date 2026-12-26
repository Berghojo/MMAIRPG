#pragma once
#include <algorithm>
#include <cmath>

#include "game/sim/ability.hpp"

namespace game {

struct BlowStyle {
    float freeze = 0;
    float frame = 0;
    bool turnsOver = false;
    float quiet = 0;
    float darkness = 0;
};

constexpr BlowStyle blowStyle(ImpactWeight weight) {
    switch (weight) {
        case ImpactWeight::Finisher: return {0.15f, 0.05f, false, 0.07f, 0.4f};
        case ImpactWeight::Ultimate: return {0.3f, 0.1f, true, 0.12f, 0.7f};
        case ImpactWeight::Quick: break;
    }
    return {};
}

inline const AbilityMarker* weightiestBlow(const SkillDef& def) {
    const AbilityMarker* found = nullptr;
    for (int k = 0; k < def.markerCount; ++k) {
        const AbilityMarker& m = def.markers[size_t(k)];
        if (m.recast || m.weight == ImpactWeight::Quick) continue;
        if (!found || m.weight > found->weight) found = &m;
    }
    return found;
}

struct Anticipation {
    float darkness = 0;
    float gathered = 0;
    float secondsLeft = 0;
    bool quiet = false;
    bool active() const { return gathered > 0; }
};

inline Anticipation anticipationOf(const SkillDef& def, float time) {
    const AbilityMarker* blow = weightiestBlow(def);
    if (!blow || time <= 0 || time >= blow->time) return {};
    const BlowStyle style = blowStyle(blow->weight);
    const float share = time / blow->time;
    return {style.darkness * share * share * (3.0f - 2.0f * share), share, blow->time - time, blow->time - time <= style.quiet};
}

enum class BlowFrame : uint8_t { None, InkOnPaper, PaperOnInk };

class ImpactShow {
public:
    static constexpr float FROZEN_PACE = 0.06f;

    void anticipate(const Anticipation& coming) {
        darkness_ = std::max(darkness_, coming.darkness);
        quiet_ = coming.quiet;
    }

    void land(ImpactWeight weight) {
        if (weight == ImpactWeight::Quick) return;
        const BlowStyle style = blowStyle(weight);
        freeze_ = std::max(freeze_, style.freeze);
        quiet_ = false;
        if (sinceFrame_ < PAUSE_BETWEEN_FRAMES) return;
        shown_ = style;
        sinceFrame_ = 0;
    }

    void update(float dt) {
        freeze_ = std::max(0.0f, freeze_ - dt);
        sinceFrame_ += dt;
        darkness_ *= std::exp(-dt / LIFTING_SECONDS);
        if (darkness_ < UNSEEN) darkness_ = 0;
        quiet_ = false;
    }

    bool frozen() const { return freeze_ > 0; }
    float pictureTime(float dt) const { return frozen() ? dt * FROZEN_PACE : dt; }
    float darkness() const { return darkness_; }
    bool quiet() const { return quiet_; }

    BlowFrame frame() const {
        if (sinceFrame_ >= shown_.frame) return BlowFrame::None;
        return shown_.turnsOver && sinceFrame_ >= 0.5f * shown_.frame ? BlowFrame::PaperOnInk : BlowFrame::InkOnPaper;
    }

private:
    static constexpr float PAUSE_BETWEEN_FRAMES = 1.0f, LIFTING_SECONDS = 0.12f, UNSEEN = 0.005f;
    BlowStyle shown_;
    float freeze_ = 0, darkness_ = 0, sinceFrame_ = PAUSE_BETWEEN_FRAMES;
    bool quiet_ = false;
};

}  // namespace game
