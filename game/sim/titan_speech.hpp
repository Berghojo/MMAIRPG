#pragma once
#include <map>
#include <optional>
#include <string>

namespace game {

enum class TitanTrial { Undecided, HeroesPrevailed, HeroesFailed };

/** What can be seen of a titan at one moment, as far as it has something to say about it. */
struct TitanMoment {
    int body = 0;               // 0 = no titan stands
    bool gathering = false;     // the district is in the phase before it wakes
    bool dying = false, victorious = false;
    bool staggered = false, ritual = false, finale = false, marching = false;
    bool kneeling = false, trial = false, departing = false;
    TitanTrial trialResult = TitanTrial::Undecided;
    int stage = 0, brokenParts = 0, fallenHeroes = 0;
    std::string attack;         // the attack it is carrying out
    float attackShown = 0;      // seconds its name is still shown; rises when an attack begins
};

struct TitanWords {
    std::string moment;     // behind the titan's id: "wake", "attack_entladung" ...
    bool decree = false;    // cuts in on anybody
};

/** Turns the course of a titan fight into the lines the titan speaks, the weightiest first. */
class TitanSpeech {
public:
    static constexpr float TAUNT_AFTER = 13.0f;
    std::optional<TitanWords> hear(const TitanMoment& now, float dt);

private:
    std::optional<TitanWords> turningPoint(const TitanMoment& now);
    std::optional<TitanWords> trialTurn(const TitanMoment& now);
    std::optional<TitanWords> reaction(const TitanMoment& now);

    TitanMoment before_;
    bool heard_ = false;
    float quiet_ = 0;
    int taunts_ = 0, threats_ = 0, mournings_ = 0, kneels_ = 0, rises_ = 0, trials_ = 0, trialsLost_ = 0, trialsWon_ = 0, departures_ = 0;
    int staggers_ = 0, wounds_ = 0, marches_ = 0;
    std::map<std::string, int> attacks_;
};

}  // namespace game
