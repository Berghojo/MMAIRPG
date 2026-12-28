#include "game/sim/titan_speech.hpp"

namespace game {

namespace {
std::string inTurn(const char* moment, int& used) {
    constexpr int WAYS = 2;
    return std::string(moment) + "_" + std::to_string(used++ % WAYS + 1);
}
}

std::optional<TitanWords> TitanSpeech::trialTurn(const TitanMoment& now) {
    if (now.trialResult != before_.trialResult && now.trialResult == TitanTrial::HeroesPrevailed) return TitanWords{"trial_lost_1", true};
    if (now.trialResult != before_.trialResult && now.trialResult == TitanTrial::HeroesFailed) return TitanWords{"trial_won_1", true};
    if (now.kneeling && !before_.kneeling) return TitanWords{inTurn("kneel", kneels_), true};
    if (before_.kneeling && !now.kneeling) return TitanWords{"rise_1", true};
    if (now.departing && !before_.departing) return TitanWords{inTurn("leave", departures_), true};
    if (now.trial && !before_.trial) return TitanWords{inTurn("trial", trials_), true};
    return std::nullopt;
}

std::optional<TitanWords> TitanSpeech::turningPoint(const TitanMoment& now) {
    if (!now.body) {
        if (now.gathering && !before_.gathering && !before_.body) return TitanWords{"omen", true};
        return std::nullopt;
    }
    if (now.dying && !before_.dying) return TitanWords{"dying", true};
    if (now.victorious && !before_.victorious) return TitanWords{"triumph", true};
    if (now.dying || now.victorious) return std::nullopt;
    if (now.body != before_.body) return TitanWords{"wake", true};
    if (now.finale && !before_.finale) return TitanWords{"finale", true};
    if (std::optional<TitanWords> words = trialTurn(now)) return words;
    if (now.stage > before_.stage && now.stage <= 2) return TitanWords{"stage_" + std::to_string(now.stage + 1), true};
    if (now.ritual && !before_.ritual) return TitanWords{"ritual", true};
    if (before_.ritual && !now.ritual && now.staggered) return TitanWords{"ritual_broken", true};
    return std::nullopt;
}

std::optional<TitanWords> TitanSpeech::reaction(const TitanMoment& now) {
    constexpr int TAUNTS = 3, MOURNINGS = 2;
    if (now.brokenParts > before_.brokenParts) return TitanWords{"part"};
    if (now.fallenHeroes > before_.fallenHeroes) return TitanWords{"hero_down_" + std::to_string(mournings_++ % MOURNINGS + 1)};
    if (now.staggered && !before_.staggered) return TitanWords{"stagger"};
    if (!now.attack.empty() && now.attackShown > before_.attackShown) return TitanWords{"attack_" + now.attack};
    if (now.marching && !before_.marching) return TitanWords{"march"};
    if (quiet_ < TAUNT_AFTER) return std::nullopt;
    return TitanWords{"taunt_" + std::to_string(taunts_++ % TAUNTS + 1)};
}

std::optional<TitanWords> TitanSpeech::hear(const TitanMoment& now, float dt) {
    if (!heard_) {
        heard_ = true;
        before_ = now;
        return std::nullopt;
    }
    quiet_ += dt;
    std::optional<TitanWords> words = turningPoint(now);
    if (!words && now.body && now.body == before_.body && !now.dying && !now.victorious) words = reaction(now);
    if (words) quiet_ = 0;
    before_ = now;
    return words;
}

}  // namespace game
