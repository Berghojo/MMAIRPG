#include "game/sim/hero_stats.hpp"

#include <algorithm>
#include <cstdio>
#include <sstream>

#include "game/content/items.hpp"

namespace game {
namespace {
constexpr float PREVIEW_SECONDS = 3600.0f;
constexpr float SMALLEST_HIT_SHARE = 0.05f;

float percent(float share) { return share * 100.0f; }

/** The armour that would weaken a hit as much as the worn one, the guard and the curse do together. */
float effectiveArmor(float worn, const SkillEffects& fx) {
    const float hitShare = armorFactor(worn) * std::max(fx.guardFactor(), SMALLEST_HIT_SHARE) * fx.curse.vulnerability();
    return 100.0f / hitShare - 100.0f;
}
}  // namespace

std::array<StatValue, HERO_STATS> heroStats(const Actor& hero) {
    const SkillEffects& fx = hero.fx;
    const ClassDef& cls = classDef(hero.cls);
    const float attack = basicAttack(cls.attackStyle).step[0].damage * cls.damage * hero.damageMul * hero.boosts.factor(HeroStat::Attack);
    const float run = PLAYER_RUN * hero.boosts.factor(HeroStat::Speed), healing = hero.boosts.at(HeroStat::Healing), recovery = percent(hero.boosts.factor(HeroStat::Recovery));
    const bool charged = fx.surgeTime > 0;
    std::array<StatValue, HERO_STATS> stats;
    stats[size_t(HeroStat::Attack)] = {attack, attack * fx.damageFactor()};
    stats[size_t(HeroStat::Armor)] = {armorOf(hero), effectiveArmor(armorOf(hero), fx)};
    stats[size_t(HeroStat::CritChance)] = {percent(critChanceOf(hero) - (charged ? fx.surgeCrit : 0.0f)), percent(critChanceOf(hero))};
    stats[size_t(HeroStat::CritDamage)] = {percent(critDamageOf(hero) - (charged ? fx.surgeCritDamage : 0.0f)), percent(critDamageOf(hero))};
    stats[size_t(HeroStat::HealingPower)] = {percent(healingPowerOf(hero)), percent(healingPowerOf(hero))};
    stats[size_t(HeroStat::Speed)] = {run, run * fx.hasteFactor() * fx.slowFactor()};
    stats[size_t(HeroStat::Healing)] = {healing, healing + (fx.regenTicks > 0 ? fx.regen : 0.0f)};
    stats[size_t(HeroStat::Recovery)] = {recovery, recovery * fx.recoveryFactor()};
    return stats;
}

std::string heroStatText(HeroStat stat, float value) {
    const bool share = stat == HeroStat::CritChance || stat == HeroStat::CritDamage || stat == HeroStat::HealingPower || stat == HeroStat::Recovery;
    const bool fine = stat == HeroStat::Speed || (stat == HeroStat::Healing && value > 0 && value < 10);
    char text[32];
    std::snprintf(text, sizeof text, share ? "%.0f %%" : fine ? "%.1f" : "%.0f", double(value));
    return text;
}

bool parseEffects(const std::string& names, float maxHp, SkillEffects& fx) {
    std::stringstream list(names);
    for (std::string name; std::getline(list, name, ',');) {
        const bool all = name == "alle";
        bool known = all;
        const auto wants = [&](const char* effect, bool good = true) {
            const bool hit = name == effect || (all && good);
            known = known || hit;
            return hit;
        };
        if (wants("kraft")) fx.power = 0.3f, fx.powerTime = PREVIEW_SECONDS;
        if (wants("dampf")) fx.guard = 0.4f, fx.guardTime = PREVIEW_SECONDS;
        if (wants("tempo")) fx.haste = 0.25f, fx.hasteTime = PREVIEW_SECONDS;
        if (wants("ladung")) fx.surgeCrit = 0.2f, fx.surgeCritDamage = 0.4f, fx.surgeTempo = 0.25f, fx.surgeTime = PREVIEW_SECONDS;
        if (wants("heilung")) fx.regen = maxHp * 0.03f, fx.regenTicks = int(PREVIEW_SECONDS), fx.regenTick = 1;
        if (wants("schild")) fx.shield = maxHp * 0.3f, fx.shieldTime = PREVIEW_SECONDS;
        if (wants("fluch", false)) {
            fx.slow = 0.3f, fx.slowTime = PREVIEW_SECONDS;
            fx.stall = 0.5f, fx.stallTime = PREVIEW_SECONDS;
            fx.curse.marks = 2, fx.curse.weaken = 0.1f, fx.curse.left = 9;
        }
        if (!known) return false;
    }
    return true;
}

}  // namespace game
