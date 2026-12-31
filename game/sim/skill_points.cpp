#include "game/sim/skill_points.hpp"

#include <algorithm>
#include <cmath>
#include <set>

namespace game {

namespace {
using Builds = std::map<std::string, AbilityBuild>;

void takeBack(Builds& builds, const std::string& ability, int path) {
    const auto found = builds.find(ability);
    if (found == builds.end()) return;
    if (path != NO_PATH) found->second = found->second.withoutPath(path);
    if (path == NO_PATH || found->second.invested() == 0) builds.erase(found);
}
}  // namespace

AbilityBuild EvolutionProgress::of(const AbilityDefinition& ability) const {
    const auto found = builds.find(ability.id);
    if (found == builds.end()) return {};
    const int chosen = paths[size_t(ability.classIndex)];
    return chosen == NO_PATH ? found->second : found->second.onPath(chosen);
}

AbilityBuild EvolutionProgress::stored(const AbilityDefinition& ability, int path) const {
    const auto found = builds.find(ability.id);
    return found == builds.end() ? AbilityBuild{} : found->second.onPath(path);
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
        case EvolutionAnswer::InCombat: return "Nicht mitten im Kampf";
        case EvolutionAnswer::OtherPath: return "Dafuer musst du erst diesen Pfad waehlen";
        case EvolutionAnswer::SamePath: return "Diesen Pfad gehst du schon";
    }
    return "";
}

int SkillPointManager::budget(int level) const { return library_.balance.startPoints + int(std::floor(library_.balance.pointsPerLevel * float(std::max(level, 1) - 1) + 1e-4f)); }

int SkillPointManager::nodeCost(int node) const {
    const EvolutionBalance& b = library_.balance;
    if (isRankNode(node)) return b.rankCost[size_t(rankOfNode(node) - 1)];
    if (node < 0 || node >= EVOLUTION_NODES) return 0;
    const bool notable = ringOfNode(node) == EVOLUTION_RINGS - 1;
    return notable ? b.notableCost : b.minorCost;
}

int SkillPointManager::nodeCost(const AbilityDefinition& ability, int node) const {
    if (node < 0 || node >= EVOLUTION_NODES || !ability.tiered(node)) return nodeCost(node);
    return ability.isKey(node) ? library_.balance.tierKeyCost[size_t(ability.keyNumber(node) - 1)] : library_.balance.tierCost;
}

int SkillPointManager::cost(const AbilityDefinition& ability, const AbilityBuild& build) const {
    int points = 0;
    for (int n = 0; n < EVOLUTION_NODES; ++n)
        if (build.has(n)) points += nodeCost(ability, n);
    return points;
}

int SkillPointManager::cost(const AbilityBuild& build) const {
    int points = 0;
    for (int n = 0; n < EVOLUTION_NODES; ++n)
        if (build.has(n)) points += nodeCost(n);
    return points;
}

AbilityBuild SkillPointManager::route(const AbilityDefinition& ability, AbilityBuild owned, int node) const {
    if (owned.has(node)) return owned;
    if (ability.tiered(node)) {
        for (int below = webNode(spokeOfNode(node), 0); below < node; ++below)
            if (ability.chosenOnTier(owned, below) < 0) owned = owned.withNode(below);
        return ability.choose(owned, node);
    }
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
    for (int n = 0; n < EVOLUTION_NODES; ++n)
        if (!owned.has(n) && ability.opens(owned, n)) offer(n, nodeCost(n), -1);
    while (!frontier.empty()) {
        const auto [total, at] = *frontier.begin();
        frontier.erase(frontier.begin());
        if (at == node) break;
        for (int next = 0; next < EVOLUTION_NODES; ++next) {
            const int needed = ability.requiredRank(next);
            if (!AbilityDefinition::adjacent(at, next) || owned.has(next) || (needed >= 0 && !owned.has(needed))) continue;
            offer(next, total + nodeCost(next), at);
        }
    }
    for (int n = price[size_t(node)] < UNREACHED ? node : -1; n >= 0; n = from[size_t(n)]) owned = owned.withNode(n);
    return owned;
}

int pathNamed(ClassId cls, const std::string& id) {
    const AbilityDefinition& any = *abilityLibrary().find(classDef(cls).skills[0].id);
    for (int d = 0; d < any.paths; ++d)
        if (any.directions[size_t(d)].id == id) return d;
    return NO_PATH;
}

std::string nameOfPath(ClassId cls, int path) { return path == NO_PATH ? std::string() : abilityLibrary().find(classDef(cls).skills[0].id)->directions[size_t(path)].id; }

int SkillPointManager::spent(const EvolutionProgress& progress, ClassId cls) const {
    int points = 0;
    for (const auto& a : library_.abilities)
        if (a->classIndex == int(cls)) points += cost(*a, progress.of(*a));
    return points;
}

int SkillPointManager::spentOn(const EvolutionProgress& progress, ClassId cls, int path) const {
    int points = 0;
    for (const auto& a : library_.abilities)
        if (a->classIndex == int(cls)) points += cost(*a, progress.stored(*a, path));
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
    const int chosen = progress.path(q.cls);
    if (q.kind == EvolutionRequest::Kind::ChoosePath) {
        if (q.node >= a->paths) return EvolutionAnswer::UnknownNode;
        return q.node == chosen ? EvolutionAnswer::SamePath : EvolutionAnswer::Granted;
    }
    const AbilityBuild build = progress.of(*a);
    if (q.kind == EvolutionRequest::Kind::Reset) {
        if (build.invested() == 0) return EvolutionAnswer::NothingToReset;
        return coins >= resetCost() ? EvolutionAnswer::Granted : EvolutionAnswer::NoMoney;
    }
    if (q.kind != EvolutionRequest::Kind::Invest || q.node >= a->nodeCount()) return EvolutionAnswer::UnknownNode;
    if (build.has(q.node)) return EvolutionAnswer::AlreadyOwned;
    if (chosen != NO_PATH && directionOfNode(q.node) != chosen) return EvolutionAnswer::OtherPath;
    if (a->swaps(build, q.node)) return EvolutionAnswer::Granted;
    if (!a->opens(build, q.node)) return EvolutionAnswer::MissingRank;
    return available(progress, q.cls, level) >= nodeCost(*a, q.node) ? EvolutionAnswer::Granted : EvolutionAnswer::NoPoints;
}

EvolutionAnswer SkillPointManager::apply(EvolutionProgress& progress, const EvolutionRequest& q, int level, int& coins) const {
    const EvolutionAnswer answer = check(progress, q, level, coins);
    if (answer != EvolutionAnswer::Granted) return answer;
    int& chosen = progress.paths[size_t(q.cls)];
    if (q.kind == EvolutionRequest::Kind::ChoosePath) return chosen = q.node, answer;
    if (q.kind == EvolutionRequest::Kind::Invest) {
        if (chosen == NO_PATH) chosen = directionOfNode(q.node);
        const AbilityDefinition& a = *ability(q.cls, q.slot);
        AbilityBuild& build = progress.builds[a.id];
        build = a.choose(build, q.node);
        return answer;
    }
    coins -= resetCost();
    for (const auto& a : library_.abilities)
        if (a->classIndex == int(q.cls) && (q.kind == EvolutionRequest::Kind::ResetClass || a->slot == q.slot)) takeBack(progress.builds, a->id, chosen);
    return answer;
}

int SkillPointManager::repair(EvolutionProgress& progress, int level) const {
    int returned = 0;
    std::array<std::array<int, EVOLUTION_DIRECTIONS>, size_t(ClassId::Count)> left;
    for (auto& budgets : left) budgets.fill(budget(level));
    std::array<std::array<int, EVOLUTION_DIRECTIONS>, size_t(ClassId::Count)> built{};
    for (const auto& a : library_.abilities) {
        const auto stored = progress.builds.find(a->id);
        if (stored == progress.builds.end()) continue;
        AbilityBuild kept;
        for (int d = 0; d < a->paths; ++d) {
            int& points = left[size_t(a->classIndex)][size_t(d)];
            const AbilityBuild part = affordable(*a, a->reachablePart(stored->second.onPath(d)), points);
            points -= cost(*a, part);
            built[size_t(a->classIndex)][size_t(d)] += part.invested();
            kept.nodes |= part.nodes;
        }
        if (kept == stored->second) continue;
        ++returned;
        if (kept.invested() > 0) stored->second = kept;
        else progress.builds.erase(stored);
    }
    for (size_t c = 0; c < progress.paths.size(); ++c) {
        const auto most = std::max_element(built[c].begin(), built[c].end());
        if (progress.paths[c] == NO_PATH && *most > 0) progress.paths[c] = int(most - built[c].begin());
    }
    return returned;
}

AbilityBuild SkillPointManager::affordable(const AbilityDefinition& ability, const AbilityBuild& wanted, int points) const {
    if (cost(ability, wanted) <= points) return wanted;
    AbilityBuild kept;
    for (bool grew = true; grew;) {
        grew = false;
        for (int n = 0; n < EVOLUTION_NODES; ++n) {
            if (!wanted.has(n) || kept.has(n) || !ability.opens(kept, n) || nodeCost(ability, n) > points) continue;
            kept = kept.withNode(n), points -= nodeCost(ability, n), grew = true;
        }
    }
    return kept;
}

const SkillPointManager& skillPoints() {
    static const SkillPointManager manager(abilityLibrary());
    return manager;
}

}  // namespace game
