#pragma once
#include <array>
#include <memory>
#include <string>
#include <vector>

#include "game/sim/ability.hpp"
#include "game/sim/classes.hpp"
#include "game/sim/move_forms.hpp"
#include "game/sim/stat_boost.hpp"

namespace game {

enum class ModifierCategory : uint8_t { Movement, Targeting, Projectile, Geometry, Damage, Status, Deployable, Secondary, Animation, Visual, Resource };
/** When during an ability a modifier speaks up. Among modifiers of equal priority the earlier phase is composed first. */
enum class ExecutionPhase : uint8_t { Cast, Travel, Effect, Aftermath };
/** How a modifier meets others that touch the same thing: numbers add up, stages and triggers queue up one behind the
 *  other, a replacement takes the place of the ability's own behaviour (the loader allows one per property). */
enum class OverlapRule : uint8_t { Stack, Sequence, Replace };
/** What the composed ability must offer for a modifier to mean anything. */
enum class AbilityFeature : uint8_t { Projectile, Zone, Ally, Strike, Guard, Node };

enum class ModifierOp : uint8_t { Set, Add, Multiply, Enable, Stage, Reshape, Trigger, Tune };

struct AbilityStat {
    const char* name;
    float& (*of)(SkillDef&);
};
const std::vector<AbilityStat>& abilityStats();
int abilityStatIndex(const std::string& name);

enum class AbilityFlag : uint8_t { AnyDirection, ThroughBodies, Evasive, Pierce, ZoneFollows, FullCircle };

struct ModifierOperation {
    ModifierOp op = ModifierOp::Add;
    int stat = -1;       // Set, Add, Multiply
    float value = 0;
    AbilityFlag flag = AbilityFlag::AnyDirection;  // Enable
    MotionDef stage;     // Stage: distance, mode, aim (start = pause before it, end = duration); Reshape: mode, height, bend
    float recast = 0;    // Stage: strength at which the ability's main effect is repeated on the way
    int recasts = 1;
    AbilityTrigger trigger;
    ZoneDef zone;        // Trigger with TriggerEffect::Zone
    int field = -1;      // Tune: index into triggerFields(); `trigger.effect` (and `trigger.on` unless `anyMoment`) name what is tuned by the share `value`
    bool anyMoment = true;
};

/** A number of a trigger, or of the zone it opens, that a node may tune. */
struct TriggerField {
    const char* name;
    float& (*of)(AbilityTrigger&, ZoneDef&);
    bool ofZone;
};
const std::vector<TriggerField>& triggerFields();
int triggerFieldIndex(const std::string& name);

struct AbilityModifier {
    std::string id;       // unique across all abilities
    int direction = 0, rank = 1;
    ModifierCategory category = ModifierCategory::Movement;
    ExecutionPhase phase = ExecutionPhase::Effect;
    OverlapRule overlap = OverlapRule::Stack;
    std::vector<AbilityFeature> needs;
    int priority = 0;
    std::vector<ModifierOperation> operations;
    AnimationAccent accent;
    int gears = 0, arcs = 0, embers = 0, ghosts = 0;
    float size = 0;
};

struct EvolutionRank {
    std::string name;
    std::string text;      // tooltip with {placeholders} filled from the composed ability
    std::string previous; // id of the rank before it, empty for the first
    AbilityModifier modifier;
    std::vector<StatBoost> boosts;
    bool bound = false;
    bool special = false;  // a small node with an effect of its own
};

struct EvolutionWay {
    std::string name, text;
};

struct EvolutionDefinition {
    std::string id;
    std::string name;
    std::string text;
    mm::Vec3 colour{1, 1, 1};
    std::array<EvolutionRank, EVOLUTION_RANKS> ranks;
    bool tiered = false;  // built tier by tier; ranks[0] is its core and works as soon as anything on it is chosen
    std::array<EvolutionWay, SPOKES_PER_DIRECTION> ways;
};

struct AbilityDefinition {
    std::string id, name, hint;
    int classIndex = 0, slot = 0;
    SkillDef base;
    std::array<EvolutionDefinition, EVOLUTION_DIRECTIONS> directions;
    std::vector<EvolutionRank> web;
    int paths = FIRST_DIRECTIONS;

    int nodeCount() const { return paths * NODES_PER_DIRECTION; }
    AbilityBuild everyNode() const;

    const EvolutionRank& node(int index) const;
    mm::Vec3 nodeColour(int index) const;
    bool tiered(int node) const { return directions[size_t(directionOfNode(node))].tiered; }
    /** The nodes that change how the ability works: the ranks of a web, the key tiers of a path in tiers. */
    bool isKey(int node) const { return tiered(node) ? isKeyTier(ringOfNode(node)) : isRankNode(node); }
    int keyNumber(int node) const { return tiered(node) ? keyOfTier(ringOfNode(node)) : rankOfNode(node); }
    bool isAnswer(int node) const { return tiered(node) ? isAnswerTier(ringOfNode(node)) : isEffectNode(node); }
    /** What is taken on the tier of this node, -1 for nothing. */
    int chosenOnTier(const AbilityBuild& build, int node) const;
    /** Takes a node; on a path in tiers it replaces the other choice of its tier. */
    AbilityBuild choose(const AbilityBuild& build, int node) const;
    bool swaps(const AbilityBuild& owned, int node) const;
    /** `owned` with everything reachable of `wanted`, whose choices win on every tier. */
    AbilityBuild merged(const AbilityBuild& owned, const AbilityBuild& wanted) const;
    int mastery(const AbilityBuild& build) const;
    bool opens(const AbilityBuild& owned, int index) const;
    bool reachable(const AbilityBuild& build) const;
    AbilityBuild reachablePart(const AbilityBuild& build) const;
    int requiredRank(int index) const;
    StatBoosts boosts(const AbilityBuild& build) const;
    static bool adjacent(int node, int other);
    static bool isEntry(int node);
};

struct EvolutionBalance {
    int startPoints = 2;
    float pointsPerLevel = 1;
    std::array<int, EVOLUTION_RANKS> rankCost{1, 2, 3};
    int resetCost = 0;       // Kronen per ability
    int minorCost = 1, notableCost = 2;
    std::array<int, EVOLUTION_RANKS> tierKeyCost{1, 1, 1};
    int tierCost = 1;
    std::array<float, EVOLUTION_RANKS> rankBoost{1, 1, 1};
    float evolvedDamage = 1; // applied to everything triggers deal and heal
    float evolvedHealing = 1;
};

struct AbilityLibrary {
    std::vector<std::unique_ptr<AbilityDefinition>> abilities;  // by class, then slot
    std::vector<std::unique_ptr<AbilityDefinition>> carriers;   // of the triggers of basic attacks
    std::array<std::array<BasicAttack, ATTACK_FORMS>, size_t(ClassId::Count)> attacks{};
    std::array<std::array<MoveForm, ATTACK_FORMS>, size_t(ClassId::Count)> moves{};
    EvolutionBalance balance;
    uint64_t fingerprint = 0;  // of the files: server and client compare it before they play together

    const AbilityDefinition* find(AbilityId id) const;
    const AbilityDefinition* find(const std::string& id) const;
};

/** Reads `<directory>/<class>.json` and `balance.json`. Everything wrong with them ends up in `problems`. */
AbilityLibrary loadAbilityLibrary(const std::string& directory, std::vector<std::string>& problems);
/** The library of the game (assets/abilities); throws when it is missing or broken. */
const AbilityLibrary& abilityLibrary();

bool parseBuild(const std::string& text, AbilityBuild& out);
std::string buildName(const AbilityBuild& build);
/** Ranks per path; the elemental paths are only named once one of them is begun. */
std::string ranksText(const AbilityBuild& build, const char* between);

const char* categoryName(ModifierCategory category);
const char* phaseName(ExecutionPhase phase);
const char* overlapName(OverlapRule rule);
const char* triggerEventName(TriggerEvent event);
const char* triggerEffectName(TriggerEffect effect);
const char* resourceName(Resource resource);
const char* cueName(AbilityCue cue);
const char* motionModeName(MotionMode mode);
const char* zoneKindName(ZoneKind kind);

}  // namespace game
