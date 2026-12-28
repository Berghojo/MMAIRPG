#pragma once
#include <algorithm>
#include <cstdint>

namespace game {

enum class Urgency : uint8_t { Chatter, Scolding, Strike, Shout, Ultimate };

class SpeechFloor {
public:
    static constexpr float SHOUT_PAUSE = 3.0f, STRIKE_PAUSE = 7.0f, CHATTER_PAUSE = 2.5f;

    void update(float dt) {
        for (float* left : {&heroSpeaks_, &nextShout_, &nextStrike_, &nextChatter_}) *left = std::max(0.0f, *left - dt);
    }
    bool claim(Urgency urgency, float seconds) {
        if (urgency == Urgency::Chatter) {
            if (heroSpeaks_ > 0 || nextChatter_ > 0) return false;
            nextChatter_ = seconds + CHATTER_PAUSE;
            return true;
        }
        if (urgency == Urgency::Scolding) {
            if (heroSpeaks_ > 0 || nextChatter_ > CHATTER_PAUSE) return false;
            nextChatter_ = seconds + CHATTER_PAUSE;
            return true;
        }
        if (heroSpeaks_ > 0 || (urgency == Urgency::Shout && nextShout_ > 0)) return false;
        if (urgency == Urgency::Strike && (nextShout_ > 0 || nextStrike_ > 0)) return false;
        heroSpeaks_ = seconds;
        nextStrike_ = seconds + STRIKE_PAUSE;
        if (urgency != Urgency::Strike) nextShout_ = seconds + SHOUT_PAUSE;
        return true;
    }
    void heroFallsSilent() { heroSpeaks_ = 0; }

private:
    float heroSpeaks_ = 0, nextShout_ = 0, nextStrike_ = 0, nextChatter_ = 0;
};

}
