#include "game/sim/skill_points.hpp"

#include <algorithm>
#include <cmath>
#include <set>

namespace game {

AbilityBuild EvolutionProgress::of(const AbilityDefinition& ability) const {
    const auto found = builds.find(ability.id);
    return found == builds.end() ? AbilityBuild{} : found->second;
}

AbilityBuild EvolutionProgress::of(ClassId cls, int slot) const {
    const AbilityDefinition* a = abilityLibrary().find(classDef(cls).skills[size_t(slot)].id);
    return a ? of(*a) : AbilityBuild{};
}

StatBoosts EvolutionProgress::boosts(ClassId cls) const {
    StatBoosts sum;
    for (const auto& a : abilityLibrary().abilities) {
        if (a->classIndex != int(cls)) continue;
        const StatBoosts own = a->boosts(of(*a));
        for (size_t i = 0; i < HERO_STATS; ++i) sum.amount[i] += own.amount[i];
    }
    return sum;
}

const char* evolutionAnswerText(EvolutionAnswer answer) {
    switch (answer) {
        case EvolutionAnswer::Granted: return "Eingebaut";
        case EvolutionAnswer::UnknownNode: return "Diesen Knoten gibt es nicht";
        case EvolutionAnswer::AlreadyOwned: return "Schon eingebaut";
        case EvolutionAnswer::MissingRank: return "Dorthin fuehrt noch kein Weg";
        case EvolutionAnswer::NoPoints: return "Nicht genug Punkte";
        case EvolutionAnswer::NoMoney: return "Nicht genug Kronen";
        case EvolutionAnswer::NothingToReset: return "Hier ist nichts eingebaut";
        case EvolutionAnswer::WrongClass: return "Nur fuer die eigene Klasse";
        case EvolutionAnswer::InCombat: return "Nicht mitten in einer Faehigkeit";
    }
    return "";
}

int SkillPointManager::budget(int level) const { return library_.balance.startPoints + int(std::floor(library_.balance.pointsPerLevel * float(std::max(level, 1) - 1) + 1e-4f)); }

int SkillPointManager::nodeCost(int node) const {
    const EvolutionBalance& b = library_.balance;
    if (isRankNode(node)) return b.rankCost[size_t(rankOfNode(node) - 1)];
    if (isBridgeNode(node)) return b.bridgeCost;
    if (node == CROWN_NODE) return b.crownCost;
    if (node < 0 || node >= EVOLUTION_NODES) return 0;
    const bool notable = ringOfNode(node) == EVOLUTION_RINGS - 1;
    return notable ? b.notableCost : b.minorCost;
}

int SkillPointManager::cost(AbilityBuild build) const {
    int points = 0;
    for (int n = 0; n < EVOLUTION_NODES; ++n)
        if (build.has(n)) points += nodeCost(n);
    return points;
}

AbilityBuild SkillPointManager::route(const AbilityDefinition& ability, AbilityBuild owned, int node) const {
    if (owned.has(node)) return owned;
    if (node == CROWN_NODE) return routeToCrown(ability, owned);
    if (const int needed = ability.requiredRank(node); needed >= 0) owned = route(ability, owned, needed);
    constexpr int UNREACHED = 1 << 20;
    std::array<int, EVOLUTION_NODES> price{}, from{};
    price.fill(UNREACHED);
    from.fill(-1);
    std::set<std::pair<int, int>> frontier;
    const auto offer = [&](int next, int total, int via) {
        if (total >= price[size_t(next)]) return;
        frontier.erase({price[size_t(next)], next});
        price[size_t(next)] = total, from[size_t(next)] = via;
        frontier.insert({total, next});
    };
    for (int n = 0; n < CROWN_NODE; ++n)
        if (!owned.has(n) && ability.opens(owned, n)) offer(n, nodeCost(n), -1);
    while (!frontier.empty()) {
        const auto [total, at] = *frontier.begin();
        frontier.erase(frontier.begin());
        if (at == node) break;
        for (int next = 0; next < CROWN_NODE; ++next) {
            const int needed = ability.requiredRank(next);
            if (!AbilityDefinition::adjacent(at, next) || owned.has(next) || (needed >= 0 && !owned.has(needed))) continue;
            offer(next, total + nodeCost(next), at);
        }
    }
    for (int n = price[size_t(node)] < UNREACHED ? node : -1; n >= 0; n = from[size_t(n)]) owned = owned.withNode(n);
    return owned;
}

AbilityBuild SkillPointManager::routeToCrown(const AbilityDefinition& ability, AbilityBuild owned) const {
    while (owned.bridges() < BRIDGES_FOR_CROWN) {
        AbilityBuild cheapest = owned;
        int price = 0;
        for (int k = 0; k < EVOLUTION_BRIDGES; ++k) {
            if (owned.has(bridgeNode(k))) continue;
            const AbilityBuild way = route(ability, owned, bridgeNode(k));
            if (price == 0 || cost(way) < price) cheapest = way, price = cost(way);
        }
        owned = cheapest;
    }
    return owned.withNode(CROWN_NODE);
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
    if (q.kind != EvolutionRequest::Kind::Invest || q.node >= EVOLUTION_NODES) return EvolutionAnswer::UnknownNode;
    if (build.has(q.node)) return EvolutionAnswer::AlreadyOwned;
    if (!a->opens(build, q.node)) return EvolutionAnswer::MissingRank;
    return available(progress, q.cls, level) >= nodeCost(q.node) ? EvolutionAnswer::Granted : EvolutionAnswer::NoPoints;
}

EvolutionAnswer SkillPointManager::apply(EvolutionProgress& progress, const EvolutionRequest& q, int level, int& coins) const {
    const EvolutionAnswer answer = check(progress, q, level, coins);
    if (answer != EvolutionAnswer::Granted) return answer;
    if (q.kind == EvolutionRequest::Kind::Invest) {
        AbilityBuild& build = progress.builds[ability(q.cls, q.slot)->id];
        build = build.withNode(q.node);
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
        if (a->reachable(stored->second) && price <= points) {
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
