#include "game/sim/boss_speech.hpp"

#include <algorithm>
#include <string>

namespace game {

namespace {
std::string numbered(const char* moment, int number) { return std::string(moment) + "_" + std::to_string(number); }
}

std::optional<TitanWords> BossSpeech::wordsFor(const BossMoment& now) {
    if (!greeted_ && (now.presenting || now.fighting)) {
        greeted_ = true;
        return TitanWords{"intro", true};
    }
    if (now.phase > before_.phase) return TitanWords{numbered("rage", std::min(now.phase, RAGES)), true};
    if (now.fallenHeroes > before_.fallenHeroes) return TitanWords{numbered("triumph", triumphs_++ % TRIUMPHS + 1)};
    if (now.fighting && !now.presenting && quiet_ >= TAUNT_AFTER) return TitanWords{numbered("taunt", taunts_++ % TAUNTS + 1)};
    return std::nullopt;
}

std::optional<TitanWords> BossSpeech::hear(const BossMoment& now, float dt) {
    if (now.body != before_.body) {
        *this = {};
        before_ = now;
    }
    if (!now.body) return std::nullopt;
    quiet_ += dt;
    std::optional<TitanWords> words = wordsFor(now);
    if (words) quiet_ = 0;
    before_ = now;
    return words;
}

}
