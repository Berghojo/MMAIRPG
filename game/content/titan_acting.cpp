#include "game/content/titan_acting.hpp"

#include <algorithm>
#include <cmath>

namespace game {

namespace {
constexpr float HARD_HIT = 0.006f, HIT_FORGOTTEN_PER_SECOND = 0.004f, HIT_PAUSE = 2.6f;
constexpr float MOMENT_WAITS = 6.0f;
}

float lastPoseOf(const TitanClip& clip) {
    float last = 0;
    for (const MotionTrack& track : clip.tracks) last = std::max(last, track.keys[track.keys.size() - 2].at);
    return last;
}

void TitanActing::notice(const TitanScene& now, float dt) {
    if (now.body != before_.body) {
        *this = {};
        before_ = now;
    }
    const auto show = [&](const char* name) { moment_ = name, momentClock_ = momentWaits_ = 0, ++take_; };
    if (now.marching && !before_.marching) show(TITAN_SETS_OUT);
    if (!now.marching && before_.marching) show(TITAN_ARRIVES);
    if (!now.staggered && before_.staggered) show(TITAN_RISES);
    if (now.brokenParts > before_.brokenParts) show(TITAN_LOSES_PART);
    if (now.stage > before_.stage) show(TITAN_RAGE);
    if (now.sinceBlow < before_.sinceBlow) ++take_;
    sinceHit_ += dt;
    felt_ = std::max(0.0f, felt_ - HIT_FORGOTTEN_PER_SECOND * dt) + std::max(0.0f, before_.health - now.health);
    if (felt_ > HARD_HIT && sinceHit_ > HIT_PAUSE) felt_ = sinceHit_ = 0;
    before_ = now;
}

TitanAct TitanActing::held(const TitanClips& clips, const char* name, float dt) {
    heldClock_ = held_ == name ? heldClock_ + dt : 0.0f;
    held_ = name;
    const TitanClip* clip = clips.find(name);
    return {clip, 0, clip ? std::min(heldClock_, lastPoseOf(*clip)) : 0.0f};
}

const TitanClip* TitanActing::currentMoment(const TitanClips& clips, float dt) {
    const TitanClip* clip = moment_.empty() ? nullptr : clips.find(moment_);
    if (clip) momentClock_ += dt;
    if (!clip || momentClock_ >= clip->ends) moment_.clear();
    return moment_.empty() ? nullptr : clip;
}

TitanAct TitanActing::choose(const TitanClips& clips, const TitanScene& now, float dt) {
    notice(now, dt);
    if (!now.alive) return held(clips, TITAN_DEATH, dt);
    if (now.entrance >= 0) return {clips.find(TITAN_ENTRANCE), 0, now.entrance};
    if (now.leaving) return held(clips, TITAN_VICTORY, dt);
    if (now.staggered) return held(clips, TITAN_STAGGER, dt);
    if (now.ritual) return held(clips, TITAN_RITUAL, dt);
    held_.clear();
    const TitanClip* attack = now.attack.empty() ? nullptr : clips.find(now.attack);
    if (attack && now.sinceBlow < 0) {
        momentWaits_ += dt;
        if (momentWaits_ > MOMENT_WAITS) moment_.clear();
        return {attack, take_, now.sinceBlow};
    }
    if (const TitanClip* moment = currentMoment(clips, dt)) return {moment, take_, momentClock_};
    if (attack && now.sinceBlow < attack->ends) return {attack, take_, now.sinceBlow};
    const TitanClip* base = clips.find(now.marching ? TITAN_WALK : TITAN_IDLE);
    if (!base) return {};
    float& clock = now.marching ? strideClock_ : idleClock_;
    clock = std::fmod(clock + dt, base->ends);
    return {base, 0, now.marching && now.stride ? *now.stride * base->ends : clock};
}

}
