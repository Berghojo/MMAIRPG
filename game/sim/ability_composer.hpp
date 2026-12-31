#pragma once
#include <string>
#include <vector>

#include "game/sim/ability_library.hpp"

namespace game {

/** What one rank did to the composed ability, in the order it was applied. */
struct ModifierTrace {
    const AbilityModifier* modifier = nullptr;
    const EvolutionRank* rank = nullptr;
    int firstTrigger = -1, firstStage = -1;
    std::vector<std::string> steps;
};

/** What a trigger looks like when its file does not say. */
AbilityVfx pictureOf(const AbilityTrigger& trigger);

struct ComposedAbility {
    const AbilityDefinition* source = nullptr;
    SkillDef def;
    std::vector<ModifierTrace> trace;
};

/** Turns a base definition and invested ranks into one executable definition. A pure function of its input: the same ranks
 *  always give the same ability, on every machine.
 *
 *  Order: modifiers by priority, then execution phase, then id. First what changes the structure (replaced motions, flags,
 *  further stages, triggers), then the numbers (set, add, multiply), then the timeline is laid out behind each other. */
class AbilityComposer {
public:
    AbilityComposer(const AbilityDefinition& definition, const EvolutionBalance& balance) : definition_(definition), balance_(balance) {}

    static std::vector<const EvolutionRank*> activeRanks(const AbilityDefinition& definition, const AbilityBuild& build);
    static void sortByPriority(std::vector<const EvolutionRank*>& ranks);

    ComposedAbility compose(const AbilityBuild& build) const;
    ComposedAbility compose(const AbilityBuild& build, std::vector<const EvolutionRank*> ranks) const;

private:
    void applyStructure(ComposedAbility& out, ModifierTrace& trace, const ModifierOperation& o) const;
    void applyNumbers(ComposedAbility& out, ModifierTrace& trace, const ModifierOperation& o) const;
    void tuneTriggers(ComposedAbility& out) const;
    static bool tunes(const ModifierOperation& o, int direction, const AbilityTrigger& t);
    void layOutStages(SkillDef& def, const std::vector<ModifierOperation>& stages) const;
    void hasten(SkillDef& def) const;
    float prolongTravel(SkillDef& def, float baseEffect) const;
    void placeTriggers(SkillDef& def, float baseEffect) const;
    void settleTimeline(SkillDef& def) const;
    void present(ComposedAbility& out) const;
    void growWithMastery(SkillDef& def) const;

    const AbilityDefinition& definition_;
    const EvolutionBalance& balance_;
};

const ComposedAbility& composedAbility(AbilityId id, AbilityBuild build);

bool offersFeature(const SkillDef& def, AbilityFeature feature);
/** Ranks whose needs the ability does not meet, builds that do not fit: empty when the library is sound. */
std::vector<std::string> compositionProblems(const AbilityLibrary& library);

/** Every field of the executable definition as text: for comparison, for the inspector and for the digest. */
std::vector<std::string> describeAbility(const SkillDef& def);
uint64_t abilityDigest(const SkillDef& def);

/** A rank's tooltip with its {placeholders} filled from the composed ability. */
std::string rankTooltip(const ComposedAbility& ability, const EvolutionRank& rank);
/** The way of the body in words: "Seitschritt 1,9 m in jede Richtung, dann Sprint 1,6 m". */
std::string movementSummary(const SkillDef& def);
/** What the ability does, one line per effect. */
std::vector<std::string> effectSummary(const SkillDef& def);
const char* classIdentityName(int classIndex);
const char* classThemeName(int classIndex, int direction);
std::string themeSummary(const SkillDef& def);

}  // namespace game
