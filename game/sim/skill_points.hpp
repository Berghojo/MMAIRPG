#pragma once
#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "game/sim/ability_library.hpp"
#include "game/sim/classes.hpp"

namespace game {

/** Invested ranks of a hero, by ability. Every class has its own budget, so swapping the class costs nothing. */
struct EvolutionProgress {
    std::map<std::string, AbilityBuild> builds;  // by the ability's id; ids the game no longer knows are kept

    AbilityBuild of(const AbilityDefinition& ability) const;
    AbilityBuild of(ClassId cls, int slot) const;
    /** What the small nodes of all five webs give the hero together. */
    StatBoosts boosts(ClassId cls) const;
    bool operator==(const EvolutionProgress&) const = default;
};

/** What a player may ask for. It names a node of the tree and nothing else: costs, prerequisites and effects are the
 *  server's business. */
struct EvolutionRequest {
    enum class Kind : uint8_t { Invest, Reset, ResetClass } kind = Kind::Invest;
    ClassId cls = ClassId::Schuetze;
    uint8_t slot = 0, node = 0;
};

enum class EvolutionAnswer : uint8_t { Granted, UnknownNode, AlreadyOwned, MissingRank, NoPoints, NoMoney, NothingToReset, WrongClass, InCombat };
const char* evolutionAnswerText(EvolutionAnswer answer);

class SkillPointManager {
public:
    explicit SkillPointManager(const AbilityLibrary& library) : library_(library) {}

    int budget(int level) const;
    int spent(const EvolutionProgress& progress, ClassId cls) const;
    int available(const EvolutionProgress& progress, ClassId cls, int level) const { return budget(level) - spent(progress, cls); }
    int nodeCost(int node) const;
    int cost(AbilityBuild build) const;
    AbilityBuild route(const AbilityDefinition& ability, AbilityBuild owned, int node) const;
    int resetCost() const { return library_.balance.resetCost; }

    EvolutionAnswer check(const EvolutionProgress& progress, const EvolutionRequest& request, int level, int coins) const;
    /** Carries the request out when check() grants it; `coins` pays for resets. */
    EvolutionAnswer apply(EvolutionProgress& progress, const EvolutionRequest& request, int level, int& coins) const;
    /** Brings stored ranks in line with the rules of today: what is broken or no longer affordable is given back. */
    int repair(EvolutionProgress& progress, int level) const;

private:
    AbilityBuild routeToCrown(const AbilityDefinition& ability, AbilityBuild owned) const;
    const AbilityDefinition* ability(ClassId cls, int slot) const;
    const AbilityLibrary& library_;
};

const SkillPointManager& skillPoints();

}  // namespace game
