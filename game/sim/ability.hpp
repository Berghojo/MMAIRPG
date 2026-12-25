#pragma once
#include <bitset>
#include <array>
#include <cstdint>

#include "engine/audio/sounds.hpp"
#include "engine/core/vecmath.hpp"

namespace game {

constexpr float FULL_CIRCLE_CONE = 3.14159265f;

enum class AbilityId : uint8_t {
    None,
    PistonStrike,
    IronBastion,
    SteamCharge,
    SeismicHammer,
    FortressProtocol,
    LanternPulse,
    AetherInfusion,
    RestorationBeacon,
    EmergencyWard,
    LifelineProtocol,
    TwinArc,
    Shadowstep,
    Whirlwind,
    PhantomGuard,
    EclipseDance,
    AetherPulse,
    ClockworkDrone,
    SlipstreamStep,
    ConcussiveField,
    OverclockBarrage,
    Count
};

enum class MotionMode : uint8_t { Lunge, Strafe, Backstep, Dash, Leap, Teleport, Channel, Curve, ShieldedAdvance };

constexpr int EVOLUTION_DIRECTIONS = 3;
constexpr int EVOLUTION_RANKS = 3;
constexpr int EVOLUTION_BRIDGES = EVOLUTION_DIRECTIONS;
constexpr int BRIDGES_FOR_CROWN = 2;

constexpr int SPOKES_PER_DIRECTION = 4;
constexpr int EVOLUTION_SPOKES = EVOLUTION_DIRECTIONS * SPOKES_PER_DIRECTION;
constexpr int EVOLUTION_RINGS = 9;
constexpr int CROWN_NODE = EVOLUTION_SPOKES * EVOLUTION_RINGS;
constexpr int EVOLUTION_NODES = CROWN_NODE + 1;
constexpr int BRIDGE_SPOKE = 2;
constexpr int BRIDGE_RING = 4;

constexpr int webNode(int spoke, int ring) { return spoke * EVOLUTION_RINGS + ring; }
constexpr int spokeOfNode(int node) { return node / EVOLUTION_RINGS; }
constexpr int ringOfNode(int node) { return node % EVOLUTION_RINGS; }
constexpr int ringOfRank(int rank) { return rank * EVOLUTION_RANKS - 2; }
constexpr int rankNode(int direction, int rank) { return webNode(direction * SPOKES_PER_DIRECTION, ringOfRank(rank)); }
constexpr int bridgeNode(int bridge) { return webNode(bridge * SPOKES_PER_DIRECTION + BRIDGE_SPOKE, BRIDGE_RING); }
constexpr bool isRankNode(int node) {
    return node >= 0 && node < CROWN_NODE && spokeOfNode(node) % SPOKES_PER_DIRECTION == 0 && ringOfNode(node) % EVOLUTION_RANKS == 1;
}
constexpr bool isBridgeNode(int node) {
    return node >= 0 && node < CROWN_NODE && spokeOfNode(node) % SPOKES_PER_DIRECTION == BRIDGE_SPOKE && ringOfNode(node) == BRIDGE_RING;
}
constexpr bool isMajorNode(int node) { return node == CROWN_NODE || isRankNode(node) || isBridgeNode(node); }
constexpr int directionOfNode(int node) { return spokeOfNode(node) / SPOKES_PER_DIRECTION; }
constexpr int rankOfNode(int node) { return ringOfNode(node) / EVOLUTION_RANKS + 1; }
constexpr int bridgeOfNode(int node) { return spokeOfNode(node) / SPOKES_PER_DIRECTION; }
constexpr int secondDirectionOfBridge(int bridge) { return (bridge + 1) % EVOLUTION_DIRECTIONS; }

constexpr int BOSS_COLLECTIONS = 7;
constexpr int LEGENDARY_LEVELS = 6;

/** A piece of legendary gear as an ability sees it: which boss collection it belongs to and how far it is upgraded. */
struct GearMark {
    uint8_t code = 0;

    static constexpr GearMark of(int collection, int level) { return {uint8_t(1 + collection + BOSS_COLLECTIONS * level)}; }
    explicit constexpr operator bool() const { return code != 0; }
    constexpr int collection() const { return (code - 1) % BOSS_COLLECTIONS; }
    constexpr int level() const { return (code - 1) / BOSS_COLLECTIONS; }
    constexpr bool valid() const { return code <= BOSS_COLLECTIONS * LEGENDARY_LEVELS; }
    bool operator==(const GearMark&) const = default;
};

/** The nodes a hero owns of one ability, and the legendary gear that changes it. The only thing that is stored
 *  and sent: what the nodes and the gear do is looked up in the libraries on each side. */
struct AbilityBuild {
    std::bitset<EVOLUTION_NODES> nodes{};
    GearMark weapon{}, set{};

    bool has(int node) const { return nodes.test(size_t(node)); }
    AbilityBuild withNode(int node) const {
        AbilityBuild out = *this;
        out.nodes.set(size_t(node));
        return out;
    }
    AbilityBuild withoutNode(int node) const {
        AbilityBuild out = *this;
        out.nodes.reset(size_t(node));
        return out;
    }
    int rank(int direction) const {
        int owned = 0;
        for (int r = 1; r <= EVOLUTION_RANKS; ++r) owned += has(rankNode(direction, r));
        return owned;
    }
    AbilityBuild with(int direction, int rank) const {
        AbilityBuild out = *this;
        for (int ring = 0; rank > 0 && ring <= ringOfRank(rank); ++ring) out.nodes.set(size_t(webNode(direction * SPOKES_PER_DIRECTION, ring)));
        return out;
    }
    int bridges() const {
        int owned = 0;
        for (int k = 0; k < EVOLUTION_BRIDGES; ++k) owned += has(bridgeNode(k));
        return owned;
    }
    bool crowned() const { return has(CROWN_NODE); }
    int invested() const { return int(nodes.count()); }
    AbilityBuild ranksOnly() const { return {nodes}; }
    bool geared() const { return weapon || set; }
    bool valid() const { return weapon.valid() && set.valid(); }
    bool operator==(const AbilityBuild&) const = default;
};
constexpr int MASTERY_TIERS = 4;
constexpr std::array<int, MASTERY_TIERS> NODES_FOR_TIER{6, 18, 35, 60};

inline int masteryTier(AbilityBuild build) {
    int tier = 0;
    while (tier < MASTERY_TIERS && build.invested() >= NODES_FOR_TIER[size_t(tier)]) ++tier;
    return tier;
}

inline AbilityBuild buildOf(int first, int second, int third) { return AbilityBuild{}.with(0, first).with(1, second).with(2, third); }

enum class StageAim : uint8_t { Natural, Forward, Back, Side, OtherSide, Wish, Target, Origin };

/** Displacement of the body: covers `distance` metres between `start` and `end` seconds on a trapezoid speed curve. */
struct MotionDef {
    MotionMode mode = MotionMode::Lunge;
    StageAim aim = StageAim::Natural;
    float distance = 1;
    float start = 0.1f, end = 0.3f;
    float accelerate = 0.2f, decelerate = 0.4f;  // shares of the travel time spent speeding up and slowing down
    float skew = 0;                              // radians off the aim, to the chosen side (diagonal steps)
    float bend = 0;                              // Curve: radians the path turns over its length
    float height = 0;                            // Leap: metres at the top
    bool throughBodies = false;                  // passes enemies instead of stopping in front of them
    bool anyDirection = false;                   // follows the movement input in every direction
    bool evasive = false;                        // untouchable while it lasts
    float turnRate = 0;                          // the player steers it: how fast the path follows the input
};
constexpr int MAX_EXTRA_STAGES = 3;

enum class Targeting : uint8_t { FreeAim, SoftEnemy, SoftAlly, Self };

enum class AbilityCue : uint8_t {
    Step,     // a foot lands: sound and dust only
    Shot,     // one projectile leaves the muzzle
    Strike,   // melee cone in front of the caster
    Burst,    // everything around the caster
    Support,  // allies around the caster
    Infuse,   // the targeted ally, else the caster
    Guard,    // the caster's own damage reduction starts
    Deploy,   // the ability's zone appears
    Blink,    // collision-safe teleport along the whole path
    Evolve,   // an evolved trigger with a fixed moment (AbilityMarker::trigger)
};

enum class AbilityVfx : uint8_t {
    None,
    Dust,
    MuzzleGear,
    SlashUp,
    SlashLeft,
    SlashRight,
    SpinRing,
    Shockwave,
    GroundCrack,
    DomeBurst,
    GroundRune,
    LightPillars,
    HealRing,
    InfuseSpiral,
    Smoke,
    Sparks,
    SteamBlast,
    CounterArc,
};

struct AbilityMarker {
    float time = 0;
    AbilityCue cue = AbilityCue::Step;
    AbilityVfx vfx = AbilityVfx::None;
    float scale = 1;  // multiplies the ability's damage or healing at this marker
    float shake = 0;  // camera trauma for the caster's own player
    int8_t stage = -1;    // Blink: the evolved stage it carries out, -1 = the base motion
    int8_t trigger = -1;  // Evolve: index into SkillDef::triggers
};
constexpr size_t MAX_ABILITY_MARKERS = 40;

struct CancelRules {
    float chainFrom = 0.3f;      // the next ability, attack or jump may start
    float moveFrom = 0.3f;       // locomotion takes the legs back
    bool interruptible = false;  // a heavy blow during the anticipation breaks it
};

enum class ZoneKind : uint8_t {
    None, Drone, Field, Beacon, Ward, Aura,
    Scout,   // small drone: a node that relays projectiles
    Relay,   // energy relay: a node that also strikes the nearest enemy
    Trail,   // burning or charged ground
    Echo,    // one delayed blast or healing wave
    Vortex,  // draws enemies in
    Lane,      // allies on it run faster
    Decoy,     // a mechanical double that enemies turn on
    Illusion,  // repeats the owner's next basic attack once
};

struct ZoneDef {
    ZoneKind kind = ZoneKind::None;
    float life = 0, radius = 0, tick = 0.5f;
    float heal = 0, damage = 0;  // per tick
    float slow = 0, guard = 0;
    float haste = 0;             // allies in it run this much faster
    float health = 0;            // Decoy: what it can take
    bool follows = false;        // stays with its caster
    bool atStart = false;        // left behind where the ability began
    float ahead = 0;             // metres in front of the caster
    float pull = 0, stun = 0, knockback = 0;
    int maxAlive = 1;            // of one owner; the oldest gives way
};
constexpr int MAX_EXTRA_ZONES = 10;

/** Moments of an ability that evolved behaviour listens to. */
enum class TriggerEvent : uint8_t {
    Start,     // the ability begins
    Effect,    // its first effect
    StageEnd,  // the body arrives, once per movement stage
    Finale,    // after the last effect and movement
    Travel,    // every `every` metres of the way
    Release,   // a projectile leaves the muzzle
    Impact,    // a projectile lands on an enemy or a wall
    Strike,    // a melee strike or burst connects
    Hit,       // an enemy is reached by a strike or a projectile
    Kill,
    Heal,      // an ally is reached
    ZoneTick,
    ZoneEnd,
    Warded,    // an attack is evaded or met by the ability's guard
};

enum class TriggerEffect : uint8_t { Burst, Volley, Chain, Mend, Shield, Guard, Pull, Zone, Echo, Refund, Haste, Empower, Cleanse };

/** One evolved behaviour: what happens (`effect`) when (`on`). `depth` is how many generations of evolved effects it still
 *  answers to: 0 = only the ability itself, so nothing can feed itself for ever. */
struct AbilityTrigger {
    TriggerEvent on = TriggerEvent::Effect;
    TriggerEffect effect = TriggerEffect::Burst;
    AbilityVfx vfx = AbilityVfx::None;
    int depth = 0;
    int limit = 0;       // times per use, 0 = no limit
    int gather = 1;      // moments saved up before it happens; they are kept between two uses of the ability
    int offset = 0;      // of the first gathering
    int count = 1;       // projectiles, jumps, healed bodies, nodes
    float every = 1;     // Travel: metres
    float delay = 0;     // Start, Effect, StageEnd, Finale: seconds later
    float damage = 0, heal = 0, amount = 0;  // amount: shield points, guard share, metres pulled, speed or power share
    float radius = 0, angle = 0, seconds = 0;
    float stun = 0, slow = 0, slowTime = 0, knockback = 0;
    int zone = -1;       // index into SkillDef::zones
    int source = -1;     // evolution direction that brought it, WEAPON_SOURCE or SET_SOURCE
};
constexpr int WEAPON_SOURCE = EVOLUTION_DIRECTIONS, SET_SOURCE = EVOLUTION_DIRECTIONS + 1;
constexpr int EFFECT_SOURCES = EVOLUTION_DIRECTIONS + 2;
inline bool bornOfGear(const AbilityTrigger& t) { return t.source >= WEAPON_SOURCE; }
constexpr int MAX_TRIGGERS = 14;
constexpr int DEEPEST_GENERATION = 2;

/** Body language the evolution adds on top of the ability's own clip. */
struct AnimationAccent {
    float spins = 0;   // full turns while travelling
    float lean = 0;    // radians into the movement
    float crouch = 0;  // metres
    float twist = 0;   // radians of the chest
    float reach = 0;   // arms thrown out at the effect
};

struct EvolutionLook {
    std::array<mm::Vec3, EFFECT_SOURCES> colour{};
    std::array<uint8_t, EVOLUTION_DIRECTIONS> rank{};
    mm::Vec3 blend{1, 1, 1};
    float strength = 0;  // 0 = the plain ability .. 1 = everything invested
    float size = 1;
    int gears = 0, arcs = 0, embers = 0, ghosts = 0;
};

struct SkillDef {
    AbilityId id = AbilityId::None;
    AbilityId look = AbilityId::None;  // whose poses, palette and icon it wears
    AbilityBuild build;
    const char* key = "";   // stable identifier, e.g. "piston_strike"
    const char* name = "";  // German UI name
    const char* hint = "";  // one-line German description
    MotionDef motion;
    float impact = 0.3f;    // seconds: the effect phase begins
    float recovery = 0.4f;  // seconds: the recovery phase begins
    float length = 0.6f;
    CancelRules cancel;
    Targeting targeting = Targeting::SoftEnemy;
    float cooldown = 1;
    std::array<AbilityMarker, MAX_ABILITY_MARKERS> markers{};
    int markerCount = 0;

    float range = 3;                     // aim assist reach, projectile flight
    float radius = 0;                    // Strike and Burst reach
    float halfAngle = FULL_CIRCLE_CONE;  // Strike cone
    float pathWidth = 0;                 // enemies this close to the travelling caster are hit once
    float allyRadius = 0;
    float projectileSpeed = 44;
    bool pierce = false;
    float evadeFrom = 0, evadeTo = 0;    // untouchable in this window

    float damage = 0, heal = 0, shield = 0;
    float dot = 0, dotTime = 0;
    float regen = 0, regenTime = 0;
    float guard = 0, guardTime = 0;
    float allyGuard = 0;
    float threat = 1;
    float stun = 0, slow = 0, slowTime = 0, knockback = 0, taunt = 0;
    float leech = 0, execute = 0, threshold = 0;
    float revive = 0;
    ZoneDef zone;

    std::array<MotionDef, MAX_EXTRA_STAGES> stages{};
    int stageCount = 0;
    std::array<AbilityTrigger, MAX_TRIGGERS> triggers{};
    int triggerCount = 0;
    std::array<ZoneDef, MAX_EXTRA_ZONES> zones{};
    int zoneCount = 0;
    float volley = 0, volleyAngle = 0;   // further projectiles beside each shot, radians between them
    float volleyShare = 0.5f;            // of the shot's strength
    float pierceBodies = 0;
    float homing = 0;                    // radians per second towards the nearest enemy ahead
    float ricochet = 0;                  // rebounds through the owner's drones and relays
    float echoShare = 0.5f;              // strength of a projectile repeated or rebounded by a node
    AnimationAccent accent;
    EvolutionLook evolution;

    mm::Sfx castSound = mm::Sfx::SkSpin;
    mm::Sfx impactSound = mm::Sfx::Land;

    float firstEffect() const;
};

enum class AbilityPhase : uint8_t { Anticipation, Travel, Impact, Recovery };
AbilityPhase abilityPhase(const SkillDef& def, float time);
const char* abilityPhaseName(AbilityPhase phase);

/** Share of the travel distance covered `time` seconds after the start: 0 before `motion.start`, 1 after `motion.end`. */
float travelFraction(const MotionDef& motion, float time);
/** Offset from the start at `fraction` of the path; `side` is +1 (right) or -1. */
mm::Vec2 pathOffset(const MotionDef& motion, float fraction, mm::Vec2 direction, float side);
float leapHeight(const MotionDef& motion, float fraction);
mm::Vec2 rotateOnGround(mm::Vec2 v, float radians);

/** The movement stage under way at `time`, nullptr between and after them. */
const MotionDef* movingStage(const SkillDef& def, float time);
/** Stage `index`: -1 is the ability's own motion, 0.. the evolved ones. */
const MotionDef& motionStage(const SkillDef& def, int index);
float lastMovement(const SkillDef& def);
float totalDistance(const SkillDef& def);
/** Share of the damage that bodies in the way take: all of it when the way is the blow, half when ranks added it to a strike. */
float brushShare(const SkillDef& def);

/** The definition behind an id (a neutral one for None). */
const SkillDef& abilityDef(AbilityId id);
/** The same ability with the ranks of `build` composed into it (one shared, immutable instance per build). */
const SkillDef& abilityDef(AbilityId id, AbilityBuild build);
/** What legendary gear does on its own, dressed up as an ability: only its triggers and zones matter. */
bool isGearAbility(AbilityId id);
/** Zone `part` of an ability: 0 its own, 1.. the evolved ones. */
const ZoneDef& zoneDef(const SkillDef& def, int part);

}  // namespace game
