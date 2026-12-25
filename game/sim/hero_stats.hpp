#pragma once
#include <array>
#include <string>

#include "game/sim/world_sim.hpp"

namespace game {

/** The values beside the skill bar, in reading order. */
enum class HeroStat { Attack, Armor, CritChance, CritDamage, HealingPower, Healing, Speed, Recovery, Count };
constexpr size_t HERO_STATS = size_t(HeroStat::Count);

struct StatValue {
    float base = 0, now = 0;
    bool raised() const { return now > base + TOLERANCE; }
    bool lowered() const { return now < base - TOLERANCE; }
    static constexpr float TOLERANCE = 1e-3f;
};

/** What the hero has without any effect, and what the running buffs and weaknesses make of it. */
std::array<StatValue, HERO_STATS> heroStats(const Actor& hero);
const char* heroStatName(HeroStat stat);
std::string heroStatText(HeroStat stat, float value);

/** `--buffs kraft,dampf,tempo,heilung,schild,fluch` or `alle` (every good one): long lasting effects to look at. */
bool parseEffects(const std::string& names, float maxHp, SkillEffects& fx);

}  // namespace game
