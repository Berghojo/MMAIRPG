#include "game/sim/titan_speech.hpp"

namespace game {

namespace {
std::string inTurn(const char* moment, int& used, int ways) { return std::string(moment) + "_" + std::to_string(used++ % ways + 1); }

std::string alternating(const std::string& moment, int& used) { return used++ % 2 ? moment + "_2" : moment; }
}

std::optional<TitanWords> TitanSpeech::trialTurn(const TitanMoment& now) {
    if (now.trialResult != before_.trialResult && now.trialResult == TitanTrial::HeroesPrevailed) return TitanWords{inTurn("trial_lost", trialsLost_, 2), true};
    if (now.trialResult != before_.trialResult && now.trialResult == TitanTrial::HeroesFailed) return TitanWords{inTurn("trial_won", trialsWon_, 2), true};
    if (now.kneeling && !before_.kneeling) return TitanWords{inTurn("kneel", kneels_, 3), true};
    if (before_.kneeling && !now.kneeling) return TitanWords{inTurn("rise", rises_, 2), true};
    if (now.departing && !before_.departing) return TitanWords{inTurn("leave", departures_, 3), true};
    if (now.trial && !before_.trial) return TitanWords{inTurn("trial", trials_, 3), true};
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
    constexpr int THREATS = 8, MOURNINGS = 4, ROAR_EVERY = 3, CRY_EVERY = 3;
    if (now.brokenParts > before_.brokenParts) return TitanWords{wounds_ % CRY_EVERY == CRY_EVERY - 1 ? (++wounds_, std::string("pain")) : alternating("part", wounds_)};
    if (now.fallenHeroes > before_.fallenHeroes) return TitanWords{inTurn("hero_down", mournings_, MOURNINGS)};
    if (now.staggered && !before_.staggered) return TitanWords{alternating("stagger", staggers_)};
    if (!now.attack.empty() && now.attackShown > before_.attackShown) return TitanWords{alternating("attack_" + now.attack, attacks_[now.attack])};
    if (now.marching && !before_.marching) return TitanWords{alternating("march", marches_)};
    if (quiet_ < TAUNT_AFTER) return std::nullopt;
    if (++taunts_ % ROAR_EVERY == 0) return TitanWords{"roar"};
    return TitanWords{inTurn("taunt", threats_, THREATS)};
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
