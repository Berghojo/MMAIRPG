#pragma once
#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "game/sim/ability_library.hpp"
#include "game/sim/classes.hpp"

namespace game {

constexpr int NO_PATH = -1;

/** Invested ranks of a hero, by ability. Every class has its own budget, so swapping the class costs nothing.
 *  A hero walks one path at a time; what was built on the others stays stored and has a budget of its own. */
struct EvolutionProgress {
    std::map<std::string, AbilityBuild> builds;  // by the ability's id; ids the game no longer knows are kept
    std::array<int, size_t(ClassId::Count)> paths = noPaths();

    int path(ClassId cls) const { return paths[size_t(cls)]; }
    /** What is built on a path, walked or not. */
    AbilityBuild stored(const AbilityDefinition& ability, int path) const;
    /** What works: the nodes of the chosen path; everything while none is chosen. */
    AbilityBuild of(const AbilityDefinition& ability) const;
    AbilityBuild of(ClassId cls, int slot) const;
    /** What the small nodes of all five webs give the hero together. */
    StatBoosts boosts(ClassId cls) const;
    bool operator==(const EvolutionProgress&) const = default;

private:
    static constexpr std::array<int, size_t(ClassId::Count)> noPaths() {
        std::array<int, size_t(ClassId::Count)> none{};
        none.fill(NO_PATH);
        return none;
    }
};

/** What a player may ask for. It names a node of the tree (ChoosePath: a path) and nothing else: costs, prerequisites and effects are the
 *  server's business. */
struct EvolutionRequest {
    enum class Kind : uint8_t { Invest, Reset, ResetClass, ChoosePath } kind = Kind::Invest;
    ClassId cls = ClassId::Schuetze;
    uint8_t slot = 0, node = 0;
};

enum class EvolutionAnswer : uint8_t { Granted, UnknownNode, AlreadyOwned, MissingRank, NoPoints, NoMoney, NothingToReset, WrongClass, InCombat, OtherPath, SamePath };
const char* evolutionAnswerText(EvolutionAnswer answer);

/** Paths by their id in the files, as saves name them; NO_PATH for one that no longer exists. */
int pathNamed(ClassId cls, const std::string& id);
std::string nameOfPath(ClassId cls, int path);

class SkillPointManager {
public:
    explicit SkillPointManager(const AbilityLibrary& library) : library_(library) {}

    int budget(int level) const;
    int spent(const EvolutionProgress& progress, ClassId cls) const;
    int spentOn(const EvolutionProgress& progress, ClassId cls, int path) const;
    int available(const EvolutionProgress& progress, ClassId cls, int level) const { return budget(level) - spent(progress, cls); }
    /** In a web, and in the ability itself, whose paths may be built in tiers. */
    int nodeCost(int node) const;
    int nodeCost(const AbilityDefinition& ability, int node) const;
    int cost(const AbilityDefinition& ability, const AbilityBuild& build) const;
    int cost(const AbilityBuild& build) const;
    AbilityBuild route(const AbilityDefinition& ability, AbilityBuild owned, int node) const;
    int resetCost() const { return library_.balance.resetCost; }

    EvolutionAnswer check(const EvolutionProgress& progress, const EvolutionRequest& request, int level, int coins) const;
    /** Carries the request out when check() grants it; `coins` pays for resets. */
    EvolutionAnswer apply(EvolutionProgress& progress, const EvolutionRequest& request, int level, int& coins) const;
    /** Brings stored ranks in line with the rules of today: what is broken or no longer affordable is given back. */
    int repair(EvolutionProgress& progress, int level) const;

private:
    AbilityBuild affordable(const AbilityDefinition& ability, const AbilityBuild& wanted, int points) const;
    const AbilityDefinition* ability(ClassId cls, int slot) const;
    const AbilityLibrary& library_;
};

const SkillPointManager& skillPoints();

}  // namespace game
