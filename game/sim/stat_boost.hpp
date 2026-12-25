#pragma once
#include <array>
#include <cstdint>
#include <string>

namespace game {

/** The values beside the skill bar, in reading order. */
enum class HeroStat : uint8_t { Attack, Armor, CritChance, CritDamage, HealingPower, Healing, Speed, Recovery, Count };
constexpr size_t HERO_STATS = size_t(HeroStat::Count);

const char* heroStatName(HeroStat stat);

/** What a small node of an ability web gives the whole hero for good: points of armour, health per second, else percent. */
struct StatBoost {
    HeroStat stat = HeroStat::Count;
    float amount = 0;
    bool active() const { return stat != HeroStat::Count; }
};

struct StatBoosts {
    std::array<float, HERO_STATS> amount{};

    float at(HeroStat stat) const { return amount[size_t(stat)]; }
    float share(HeroStat stat) const { return at(stat) / 100.0f; }
    float factor(HeroStat stat) const { return 1.0f + share(stat); }
    void add(const StatBoost& boost) {
        if (boost.active()) amount[size_t(boost.stat)] += boost.amount;
    }
    bool operator==(const StatBoosts&) const = default;
};

/** "+0,5 % Angriff" */
std::string boostText(const StatBoost& boost);
/** Every raised value in one line, empty when there is none. */
std::string boostSummary(const StatBoosts& boosts);

}  // namespace game
