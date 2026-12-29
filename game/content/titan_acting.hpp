#pragma once
#include <optional>
#include <string>
#include <vector>

#include "game/content/titan_motion.hpp"

namespace game {

/** What a titan is going through, as far as its bearing shows it. */
struct TitanScene {
    int body = 0;
    bool alive = true, leaving = false, marching = false, staggered = false, ritual = false;
    int stage = 0, brokenParts = 0;
    float health = 1;            // 0..1
    std::string attack;          // the last attack, "" = none yet
    float sinceBlow = 0;         // seconds since its blow, negative while it winds up
    float entrance = -1;         // seconds into its entrance, negative = it has arrived
    std::optional<float> stride; // 0..1 through a pair of steps; none = it glides or has many legs
};

struct TitanAct {
    const TitanClip* clip = nullptr;
    int take = 0;
    float at = 0;
};

/** Decides which movement a titan shows: turning points first, attacks next, otherwise it walks or waits. */
class TitanActing {
public:
    TitanAct choose(const TitanClips& clips, const TitanScene& now, float dt);
    /** Seconds since it last felt a hard hit, for the clip TITAN_HIT laid over everything else. */
    float sinceHit() const { return sinceHit_; }

private:
    void notice(const TitanScene& now, float dt);
    TitanAct held(const TitanClips& clips, const char* name, float dt);
    const TitanClip* currentMoment(const TitanClips& clips, float dt);

    TitanScene before_;
    std::string moment_, held_;
    float momentClock_ = 0, momentWaits_ = 0, heldClock_ = 0, idleClock_ = 0, strideClock_ = 0;
    float felt_ = 0, sinceHit_ = 1e3f;
    int take_ = 0;
};

float lastPoseOf(const TitanClip& clip);

}
