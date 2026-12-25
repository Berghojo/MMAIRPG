#pragma once
#include <string>
#include <vector>

#include "game/sim/ability_library.hpp"

namespace game {

/** A legendary modifier on top of the ranks; `strength` scales what its triggers deal, heal and shield. */
struct GearModifier {
    const AbilityModifier* modifier = nullptr;
    mm::Vec3 colour{1, 1, 1};
    float strength = 1;
};

/** What one rank did to the composed ability, in the order it was applied. */
struct ModifierTrace {
    const AbilityModifier* modifier = nullptr;
    const EvolutionRank* rank = nullptr;  // nullptr: legendary gear
    float strength = 1;
    int firstTrigger = -1, firstStage = -1;
    std::vector<std::string> steps;
};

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

    static std::vector<const EvolutionRank*> activeRanks(const AbilityDefinition& definition, AbilityBuild build);
    static void sortByPriority(std::vector<const EvolutionRank*>& ranks);

    ComposedAbility compose(AbilityBuild build) const;
    ComposedAbility compose(AbilityBuild build, std::vector<const EvolutionRank*> ranks, const std::vector<GearModifier>& gear = {}) const;

private:
    void applyStructure(ComposedAbility& out, ModifierTrace& trace, const ModifierOperation& o) const;
    void applyNumbers(ComposedAbility& out, ModifierTrace& trace, const ModifierOperation& o) const;
    void layOutStages(SkillDef& def, const std::vector<ModifierOperation>& stages) const;
    void placeTriggers(SkillDef& def, float baseEffect) const;
    void settleTimeline(SkillDef& def) const;
    void present(ComposedAbility& out) const;
    void crownWithMastery(SkillDef& def) const;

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
/** The same for any modifier that is part of the ability. */
std::string modifierTooltip(const ComposedAbility& ability, const AbilityModifier& modifier, const std::string& text);
/** The way of the body in words: "Seitschritt 1,9 m in jede Richtung, dann Sprint 1,6 m". */
std::string movementSummary(const SkillDef& def);
/** What the ability does, one line per effect. */
std::vector<std::string> effectSummary(const SkillDef& def);

}  // namespace game
