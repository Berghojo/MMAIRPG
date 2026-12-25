#include "game/sim/stat_boost.hpp"

#include <algorithm>
#include <cstdio>

namespace game {

const char* heroStatName(HeroStat stat) {
    switch (stat) {
        case HeroStat::Attack: return "Angriff";
        case HeroStat::Armor: return "Ruestung";
        case HeroStat::CritChance: return "Krit-Chance";
        case HeroStat::CritDamage: return "Krit-Schaden";
        case HeroStat::HealingPower: return "Heilkraft";
        case HeroStat::Speed: return "Tempo";
        case HeroStat::Healing: return "Heilung/s";
        case HeroStat::Recovery: return "Abklingen";
        case HeroStat::Count: break;
    }
    return "";
}

std::string boostText(const StatBoost& boost) {
    char number[32];
    std::snprintf(number, sizeof number, "%+.2f", double(boost.amount));
    std::string text = number;
    while (text.back() == '0') text.pop_back();
    if (text.back() == '.') text.pop_back();
    std::replace(text.begin(), text.end(), '.', ',');
    const bool absolute = boost.stat == HeroStat::Armor || boost.stat == HeroStat::Healing;
    return text + (absolute ? " " : " % ") + heroStatName(boost.stat);
}

std::string boostSummary(const StatBoosts& boosts) {
    std::string line;
    for (size_t i = 0; i < HERO_STATS; ++i)
        if (boosts.amount[i] != 0) line += (line.empty() ? "" : ", ") + boostText({HeroStat(i), boosts.amount[i]});
    return line;
}

}  // namespace game
