#include "game/sim/skill_points.hpp"

#include <algorithm>
#include <cmath>

namespace game {

AbilityBuild EvolutionProgress::of(const AbilityDefinition& ability) const {
    const auto found = builds.find(ability.id);
    return found == builds.end() ? AbilityBuild{} : found->second;
}

AbilityBuild EvolutionProgress::of(ClassId cls, int slot) const {
    const AbilityDefinition* a = abilityLibrary().find(classDef(cls).skills[size_t(slot)].id);
    return a ? of(*a) : AbilityBuild{};
}

const char* evolutionAnswerText(EvolutionAnswer answer) {
    switch (answer) {
        case EvolutionAnswer::Granted: return "Eingebaut";
        case EvolutionAnswer::UnknownNode: return "Diesen Rang gibt es nicht";
        case EvolutionAnswer::AlreadyOwned: return "Schon eingebaut";
        case EvolutionAnswer::MissingRank: return "Erst den Rang davor einbauen";
        case EvolutionAnswer::NoPoints: return "Nicht genug Punkte";
        case EvolutionAnswer::NoMoney: return "Nicht genug Kronen";
        case EvolutionAnswer::NothingToReset: return "Hier ist nichts eingebaut";
        case EvolutionAnswer::WrongClass: return "Nur fuer die eigene Klasse";
        case EvolutionAnswer::InCombat: return "Nicht mitten in einer Faehigkeit";
    }
    return "";
}

int SkillPointManager::budget(int level) const { return library_.balance.startPoints + int(std::floor(library_.balance.pointsPerLevel * float(std::max(level, 1) - 1) + 1e-4f)); }

int SkillPointManager::rankCost(int rank) const { return rank >= 1 && rank <= EVOLUTION_RANKS ? library_.balance.rankCost[size_t(rank - 1)] : 0; }

int SkillPointManager::cost(AbilityBuild build) const {
    int points = 0;
    for (int d = 0; d < EVOLUTION_DIRECTIONS; ++d)
        for (int r = 1; r <= build.rank(d); ++r) points += rankCost(r);
    return points;
}

int SkillPointManager::spent(const EvolutionProgress& progress, ClassId cls) const {
    int points = 0;
    for (const auto& a : library_.abilities)
        if (a->classIndex == int(cls)) points += cost(progress.of(*a));
    return points;
}

const AbilityDefinition* SkillPointManager::ability(ClassId cls, int slot) const {
    for (const auto& a : library_.abilities)
        if (a->classIndex == int(cls) && a->slot == slot) return a.get();
    return nullptr;
}

EvolutionAnswer SkillPointManager::check(const EvolutionProgress& progress, const EvolutionRequest& q, int level, int coins) const {
    if (q.kind == EvolutionRequest::Kind::ResetClass) {
        if (q.cls >= ClassId::Count) return EvolutionAnswer::UnknownNode;
        if (spent(progress, q.cls) == 0) return EvolutionAnswer::NothingToReset;
        return coins >= resetCost() ? EvolutionAnswer::Granted : EvolutionAnswer::NoMoney;
    }
    const AbilityDefinition* a = ability(q.cls, q.slot);
    if (!a) return EvolutionAnswer::UnknownNode;
    const AbilityBuild build = progress.of(*a);
    if (q.kind == EvolutionRequest::Kind::Reset) {
        if (build.invested() == 0) return EvolutionAnswer::NothingToReset;
        return coins >= resetCost() ? EvolutionAnswer::Granted : EvolutionAnswer::NoMoney;
    }
    if (q.kind != EvolutionRequest::Kind::Invest || q.direction >= EVOLUTION_DIRECTIONS || q.rank < 1 || q.rank > EVOLUTION_RANKS) return EvolutionAnswer::UnknownNode;
    const int owned = build.rank(q.direction);
    if (q.rank <= owned) return EvolutionAnswer::AlreadyOwned;
    if (q.rank > owned + 1) return EvolutionAnswer::MissingRank;
    return available(progress, q.cls, level) >= rankCost(q.rank) ? EvolutionAnswer::Granted : EvolutionAnswer::NoPoints;
}

EvolutionAnswer SkillPointManager::apply(EvolutionProgress& progress, const EvolutionRequest& q, int level, int& coins) const {
    const EvolutionAnswer answer = check(progress, q, level, coins);
    if (answer != EvolutionAnswer::Granted) return answer;
    if (q.kind == EvolutionRequest::Kind::Invest) {
        AbilityBuild& build = progress.builds[ability(q.cls, q.slot)->id];
        build = build.with(q.direction, q.rank);
        return answer;
    }
    coins -= resetCost();
    for (const auto& a : library_.abilities)
        if (a->classIndex == int(q.cls) && (q.kind == EvolutionRequest::Kind::ResetClass || a->slot == q.slot)) progress.builds.erase(a->id);
    return answer;
}

int SkillPointManager::repair(EvolutionProgress& progress, int level) const {
    int returned = 0;
    std::array<int, size_t(ClassId::Count)> left;
    left.fill(budget(level));
    for (const auto& a : library_.abilities) {
        const auto stored = progress.builds.find(a->id);
        if (stored == progress.builds.end()) continue;
        int& points = left[size_t(a->classIndex)];
        const int price = cost(stored->second);
        if (stored->second.valid() && price <= points) {
            points -= price;
            continue;
        }
        progress.builds.erase(stored);
        ++returned;
    }
    return returned;
}

const SkillPointManager& skillPoints() {
    static const SkillPointManager manager(abilityLibrary());
    return manager;
}

}  // namespace game
