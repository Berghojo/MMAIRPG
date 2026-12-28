#pragma once
#include <algorithm>
#include <cstdint>

namespace game {

enum class Urgency : uint8_t { Chatter, Scolding, Foe, Ally, Strike, Shout, Ultimate, Titan, TitanDecree };

/** Decides who may speak: titans before heroes, heroes before defenders and foes, all of them before townsfolk. */
class SpeechFloor {
public:
    static constexpr float SHOUT_PAUSE = 3.0f, STRIKE_PAUSE = 7.0f, CHATTER_PAUSE = 2.5f, FOE_PAUSE = 4.5f, ALLY_PAUSE = 4.0f, TITAN_PAUSE = 9.0f;

    void update(float dt) {
        for (float* left : {&heroSpeaks_, &titanSpeaks_, &nextShout_, &nextStrike_, &nextChatter_, &nextFoe_, &nextAlly_, &nextTitan_}) *left = std::max(0.0f, *left - dt);
    }
    bool claim(Urgency urgency, float seconds) {
        switch (urgency) {
            case Urgency::Titan:
            case Urgency::TitanDecree: return claimForTitan(urgency == Urgency::TitanDecree, seconds);
            case Urgency::Chatter:
            case Urgency::Scolding: return claimForTown(urgency == Urgency::Scolding, seconds);
            case Urgency::Foe: return claimAside(nextFoe_, FOE_PAUSE, seconds);
            case Urgency::Ally: return claimAside(nextAlly_, ALLY_PAUSE, seconds);
            default: return claimForHero(urgency, seconds);
        }
    }
    void heroFallsSilent() { heroSpeaks_ = 0; }

private:
    bool taken() const { return heroSpeaks_ > 0 || titanSpeaks_ > 0; }
    bool claimForTitan(bool decree, float seconds) {
        if (!decree && (taken() || nextTitan_ > 0)) return false;
        titanSpeaks_ = seconds;
        nextTitan_ = seconds + TITAN_PAUSE;
        return true;
    }
    bool claimForTown(bool scolding, float seconds) {
        if (taken() || nextChatter_ > (scolding ? CHATTER_PAUSE : 0.0f)) return false;
        nextChatter_ = seconds + CHATTER_PAUSE;
        return true;
    }
    bool claimAside(float& next, float pause, float seconds) {
        if (taken() || next > 0) return false;
        next = seconds + pause;
        nextChatter_ = std::max(nextChatter_, seconds);
        return true;
    }
    bool claimForHero(Urgency urgency, float seconds) {
        if (heroSpeaks_ > 0 || (titanSpeaks_ > 0 && urgency != Urgency::Ultimate)) return false;
        if (urgency == Urgency::Shout && nextShout_ > 0) return false;
        if (urgency == Urgency::Strike && (nextShout_ > 0 || nextStrike_ > 0)) return false;
        heroSpeaks_ = seconds;
        nextStrike_ = seconds + STRIKE_PAUSE;
        if (urgency != Urgency::Strike) nextShout_ = seconds + SHOUT_PAUSE;
        return true;
    }
    float heroSpeaks_ = 0, titanSpeaks_ = 0, nextShout_ = 0, nextStrike_ = 0, nextChatter_ = 0, nextFoe_ = 0, nextAlly_ = 0, nextTitan_ = 0;
};

}
