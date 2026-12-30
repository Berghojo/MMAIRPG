#pragma once
#include <optional>

#include "game/sim/titan_speech.hpp"

namespace game {

/** What can be seen of the leader of a faction at one moment. */
struct BossMoment {
    int body = 0;  // 0 = none near
    bool presenting = false, fighting = false;
    int phase = 0, fallenHeroes = 0;
};

/** Turns the course of a fight against a faction boss into its words: greeting, rage, triumph and threats. */
class BossSpeech {
public:
    static constexpr float TAUNT_AFTER = 11.0f;
    static constexpr int TAUNTS = 4, TRIUMPHS = 2, RAGES = 2;
    std::optional<TitanWords> hear(const BossMoment& now, float dt);

private:
    std::optional<TitanWords> wordsFor(const BossMoment& now);

    BossMoment before_;
    bool greeted_ = false;
    float quiet_ = 0;
    int taunts_ = 0, triumphs_ = 0;
};

}
