#pragma once
#include <array>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "engine/core/rng.hpp"
#include "engine/render/effect_shape.hpp"
#include "engine/render/vegetation.hpp"
#include "game/content/enemy_defs.hpp"
#include "game/content/event_defs.hpp"
#include "game/content/event_traces.hpp"
#include "game/sim/open_way.hpp"
#include "game/sim/ally_roster.hpp"
#include "game/sim/outfit_phase.hpp"
#include "game/sim/district_world.hpp"
#include "game/sim/event_orchestration.hpp"
#include "game/sim/equipment.hpp"
#include "game/sim/legendary_rewards.hpp"
#include "game/sim/skill_points.hpp"
#include "game/sim/character.hpp"
#include "game/sim/classes.hpp"
#include "game/sim/doors.hpp"
#include "game/sim/dungeon.hpp"
#include "game/sim/party.hpp"

namespace game {

/** Hostile = everything the party fights. `Draugr` is the pre-Undercity name, kept as an alias until
 * the parallel streams are merged (then remove it). */
enum class Faction { Player, Hostile, Draugr = Hostile };
struct CityPlan;  // game/content/city.hpp
struct MapPlan;
class StreetWalker;
class SpatialHash;

/** Per-enemy threat: who hurt (or healed against) it how much. Fixed size, no allocation. */
struct ThreatTable {
    static constexpr int N = 12;
    std::array<int, N> id{};
    std::array<float, N> value{};
    void add(int actor, float amount);
    float of(int actor) const;
    void set(int actor, float amount);
    void remove(int actor);
    void clear() { id.fill(0), value.fill(0); }
    bool empty() const;
    float top() const;
};

/** Timed buffs and debuffs from class skills (fixed fields: an actor carries at most one of each). */
struct CurseState {
    int marks = 0, by = 0;
    float left = 0, tick = 0;
    float drain = 0, weaken = 0, burst = 0;

    float vulnerability() const { return 1.0f + weaken * float(marks); }
};

/** Share of one kind of harm that a defender keeps off a hero. */
struct AllyRelief {
    float share = 0, left = 0;
};

/** First aid by a defender: whole ticks, one a second. */
struct AllyAid {
    float amount = 0, tick = 0;
    int ticks = 0;
};

/** Marked bodies go off one after the other, not all in one blow. */
constexpr float MARK_FUSE = 0.14f;

constexpr int FROST_TO_FREEZE = 3;
constexpr float GLIDE_HASTE = 0.2f, GLIDE_DODGE = 0.6f;
constexpr int NOTCHES_TO_RUPTURE = 5;
constexpr int VENOM_LAMES = 3, VENOM_WEAKENS = 6, VENOM_COLLAPSE = 10;
constexpr float VENOM_WEAKNESS = 0.25f;
constexpr int MAX_PRESSURE = 5;
constexpr float PRESSURE_HASTE = 0.04f, PRESSURE_POWER = 0.05f;
/** Harm that waits in a body standing still, and who dealt it. */
struct CrackShare {
    int by = 0;
    float amount = 0;
};

/** Tiny menders on a body: one tick a second, and off to somebody else once their host is whole. */
struct NaniteSwarm {
    float heal = 0, tick = 0, reach = 0;
    int ticks = 0, hops = 0, by = 0;
    bool active() const { return ticks > 0; }
};
/** A body thrown by an ability with `slam`: whose blow it was and what the crash into a wall or another body costs. */
struct Hurl {
    int by = 0, slot = 0;
    AbilityId from = AbilityId::None;
    AbilityBuild build;
    float damage = 0;
    mm::Vec2 last;
    bool fresh = false;
    bool active() const { return by != 0; }
};

constexpr int MAX_GUSTS = 5, MAX_CUTS = 12, MAX_PETALS = 8;
constexpr float GUST_HASTE = 0.03f, CALM_OPENS_CUTS = 0.9f, PETAL_SOFTENS = 0.35f;
constexpr int MAX_PREY = 10, MAX_TOXIN_DOSES = 3;
constexpr float TOXIN_SPENT_METRES = 12.0f;

constexpr int MAX_THREAD_ANCHORS = 5, MAX_SHADE_ECHOES = 8, MAX_THREAD_SCARS = 8;

struct ShadeEcho {
    float left = 0, damage = 0;
};

struct ThreadAnchor {
    mm::Vec3 at;
    float left = 0, damage = 0;
    int serial = 0;
    bool tied = false;
    int slot = 0;
    AbilityId from = AbilityId::None;
    AbilityBuild build;
};

struct ThreadScar {
    int by = 0, serial = 0;
    float pause = 0;
};
constexpr int MAX_THORNS = 10;

struct Spore {
    float damage = 0, seconds = 0, left = 0, tick = 0, settle = 0, reach = 0;
    int jumps = 0, by = 0, slot = 0, part = 0;
    AbilityId from = AbilityId::None;
    AbilityBuild build;
    bool active() const { return by != 0; }
};

struct LooseSpore {
    Spore spore;
    mm::Vec3 at;
    int host = 0;
};

struct SkillEffects {
    float guardTime = 0, guard = 0;     // damage reduction 0..1 (Dampfschild)
    float shield = 0, shieldTime = 0;   // absorbs damage before health
    float bleedTime = 0, bleed = 0;     // damage per second, dealt once a second
    float bleedTick = 0;
    int bleedBy = 0;
    AbilityId bleedFrom = AbilityId::None;
    float heatTime = 0, heatSpan = 0;   // glowing red before it blows up
    float blastDamage = 0, blastBase = 0;
    int blastBy = 0, blastSlot = 0;     // 0 = only the picture, the blast itself comes from elsewhere
    AbilityId blastFrom = AbilityId::None;
    AbilityBuild blastBuild;
    float glow() const { return heatTime > 0 ? 1.0f - heatTime / std::max(heatSpan, 0.01f) : 0.0f; }
    float markTime = 0;                 // marked by an ability: its death or a detonating blow sets off TriggerEvent::MarkBurst
    float markFresh = 0;                // seconds until a further blow may detonate it
    int markBy = 0, markSlot = 0;
    AbilityId markFrom = AbilityId::None;
    AbilityBuild markBuild;
    float tauntTime = 0;                // forced onto tauntBy
    int tauntBy = 0;
    float stunTime = 0;                 // stands still and does nothing (never on bosses)
    float slowTime = 0, slow = 0;       // movement x(1 - slow)
    float stallTime = 0, stall = 0;
    float regen = 0, regenTick = 0;     // heal per tick, seconds to the next tick (Wundsalbe: one tick a second)
    int regenTicks = 0, regenBy = 0;    // ticks left: a whole number, so the total never depends on frame timing
    CurseState curse;
    float hasteTime = 0, haste = 0;     // party members move x(1 + haste)
    float powerTime = 0, power = 0;     // and deal x(1 + power)
    float armorTime = 0, armorSpan = 0; // spirit armour: seconds left, seconds it was raised for
    int armorSlot = -1;                 // the ability that raised it answers to what its bearer does
    AbilityId armorFrom = AbilityId::None;
    AbilityBuild armorBuild;
    float armorDodge = 0;               // Energie comes back x(1 + armorDodge) meanwhile
    int wardSlot = -1;                  // the own ability whose guard is up: it answers to blocked attacks
    AbilityBuild wardBuild;
    int wardBreath = 0;
    float wardPause = 0;
    float blocked = 0;                  // damage the own guard has taken since its last answer
    float parryTime = 0;                // the next attack does nothing and is answered
    bool parried = false;               // just now: the attack brings no slow, push or curse either
    std::array<AllyRelief, RELIEFS> relief{};
    AllyAid aid;

    int frost = 0;                      // points; FROST_TO_FREEZE of them freeze the body
    float frostTime = 0, frostPause = 0;
    float frozenTime = 0, iceSettles = 0, thawTime = 0;  // in the ice; too fresh to break; safe from frost afterwards
    int frozenBy = 0;
    AbilityId frozenFrom = AbilityId::None;
    float glideTime = 0;                // on friendly ice: faster, and Energie comes back sooner
    float stillTime = 0;                // the world stands still around the body, harm gathers in its cracks
    std::array<CrackShare, 4> cracks{};
    float sheatheTime = 0;              // puts the weapon away although there is a fight
    int notches = 0;
    float notchTime = 0;
    int venom = 0;
    float venomTime = 0, venomTick = 0, venomPause = 0, venomNumb = 0;
    float venomStrength = 0;
    int venomBy = 0, venomSlot = 0;
    AbilityId venomFrom = AbilityId::None;
    AbilityBuild venomBuild;
    int pressure = 0;
    float pressureTime = 0;
    int parryBy = 0;                    // whose stance lent the parry, 0 = the own one
    int armorBy = 0;                    // whose spirit armour it is

    float chainTime = 0;                // lightning still ties the body to `chainTo` while both rush together
    int chainBy = 0, chainTo = 0;
    float hurlTime = 0, hurlDamage = 0; // thrown by a blow that hurts whoever it runs into
    int hurlBy = 0, hurlGeneration = 0, hurlSlot = -1;
    AbilityId hurlFrom = AbilityId::None;  // whose `Crashed` answers the collision, None = nobody's
    AbilityBuild hurlBuild;
    float tossTime = 0, tossSpan = 0, tossHeight = 0;
    float tetherTime = 0, tetherBeat = 0;  // on a live rope
    int tetherBy = 0, tetherSlot = 0, tetherTrigger = 0;
    AbilityId tetherFrom = AbilityId::None;
    AbilityBuild tetherBuild;
    float ropeTime = 0;                 // a hook of `ropeBy` sits in the body
    int ropeBy = 0;
    int cage = 0;                       // serial of the cage that holds the body
    float exposeTime = 0, expose = 0;
    float surgeTime = 0;                // charged by a comrade's lightning: crits and the pace of its blows
    float surgeCrit = 0, surgeCritDamage = 0, surgeTempo = 0;
    float sparkTime = 0, sparkPause = 0;  // stands in a charged field; until its next blow leaps on
    float fencePause = 0;               // until the fence of such a field shocks the body again
    float dominoTime = 0;               // of the mine layer: the blasts that count up
    int dominoes = 0;
    float pactTime = 0, pact = 0;       // heals by this share of the damage it deals
    int pactBy = 0;
    float graceTime = 0, grace = 0;     // a deadly blow leaves this share of the health instead
    int graceBy = 0, graceSlot = 0;
    AbilityId graceFrom = AbilityId::None;
    AbilityBuild graceBuild;
    float hallowTime = 0;               // just saved: nothing harms it for a moment
    float dazzleTime = 0, dazzle = 0;   // blinded: deals this share less damage
    float clockTime = 0, clock = 0;     // overclocked: cooldowns run x(1 + clock)
    float bloodBondTime = 0, bloodBond = 0;       // this share of its harm is carried by the others of the same bond
    int bloodBondBy = 0;
    NaniteSwarm nanites;
    Hurl hurl;
    float meltTime = 0, melt = 0;
    float weakTime = 0, weak = 0;
    mm::Element meltLook = mm::Element::Fire, weakLook = mm::Element::Holy;
    float bondTime = 0, bond = 0;
    int bondTo = 0;
    float undyingTime = 0;
    int gusts = 0;                      // gathered while running, spent by the next ability with SkillDef::gale
    float gustWay = 0, gustRest = 0;
    mm::Vec2 gustFrom;
    float galeTime = 0, galePower = 0;
    int cuts = 0;                       // hidden cuts on the body and the harm they hold
    float cutHarm = 0, cutTime = 0;
    int cutBy = 0, cutSlot = 0;
    AbilityId cutFrom = AbilityId::None;
    AbilityBuild cutBuild;
    float calm = 0;                     // seconds since the last blow of the hero's own
    int petals = 0;
    float petalTime = 0;
    int petalSlot = 0;
    AbilityId petalFrom = AbilityId::None;
    AbilityBuild petalBuild;
    int preySteps = 0, preyBody = 0;
    float preyGap = 0, preyIdle = 0, preyStray = -1;
    bool preyDue = false;
    int preyDueBody = 0;
    mm::Vec3 preyDueAt;
    float huntedTime = 0;
    int huntedSteps = 0;
    float toxinTime = 0, toxinPerMetre = 0, toxinStanding = 0, toxinDue = 0, toxinSpent = 0, toxinPulse = 0, toxinDosePause = 0;
    mm::Vec2 toxinLast;
    int toxinDoses = 0, toxinBy = 0, toxinSlot = 0;
    AbilityId toxinFrom = AbilityId::None;
    AbilityBuild toxinBuild;
    float quakeTime = 0, quakeDamage = 0, quakeRadius = 0, quakeSpentTime = 0;
    bool quakeDue = false;
    int quakeBy = 0, quakeSlot = 0, quakeSetOffBy = 0, quakeSpentSlot = 0;
    AbilityId quakeFrom = AbilityId::None;
    AbilityBuild quakeBuild;
    std::array<int, SKILL_SLOTS> quakeChain{};
    float shadeTime = 0, shadeShare = 0, shadeReach = 0, shadeYaw = 0;
    mm::Vec3 shadePos;
    int shadeSlot = 0;
    AbilityId shadeFrom = AbilityId::None;
    AbilityBuild shadeBuild;
    std::array<ShadeEcho, MAX_SHADE_ECHOES> echoes{};
    int shadeBlow = 0;
    std::array<ThreadAnchor, MAX_THREAD_ANCHORS> threads{};
    int threadCount = 0, threadSerial = 0;
    std::array<ThreadScar, MAX_THREAD_SCARS> scars{};
    mm::Vec2 threadSeen;
    bool threadSeenValid = false;
    float kindle = 0;
    int kindleBy = 0, kindleSlot = 0;
    AbilityId kindleFrom = AbilityId::None;
    AbilityBuild kindleBuild;
    bool ripe = false, smouldering = false;
    float polarTime = 0, polarDamage = 0, polarRadius = 0;
    int polarBy = 0, polarSlot = 0;
    bool polarRested = false;           // what stayed after a crash leaves nothing behind again
    float currentTime = 0, currentShare = 0, currentSlow = 0;
    int currentBy = 0;
    float undertowTime = 0, undertowCarried = 0, undertowShare = 0;
    uint8_t undertowSlots = 0;
    int thorns = 0, thornSlot = 0;
    float thornTime = 0, thornGrow = 0;
    float ebb = 0, ebbFade = 0;
    float tideWatch = 0;
    Spore spore;
    std::array<int, BREEZE_LINKS> breezeSlot{};
    std::array<float, BREEZE_LINKS> breezePower{};
    int breezeLinks = 0;
    float breezeTime = 0;

    float ice() const { return frozenTime > 0 || stillTime > 0 ? 1.0f : 0.22f * float(frost); }
    float weakness() const { return venom >= VENOM_WEAKENS ? 1.0f - VENOM_WEAKNESS : 1.0f; }
    float tempoFactor() const { return surgeTime > 0 ? 1.0f + surgeTempo : 1.0f; }
    float damageFactor() const { return (powerTime > 0 ? 1.0f + power : 1.0f) + PRESSURE_POWER * float(pressure) + (galeTime > 0 ? galePower : 0.0f); }
    float dodgeFactor() const { return 1.0f + (armorTime > 0 ? armorDodge : 0.0f) + (glideTime > 0 ? GLIDE_DODGE : 0.0f); }
    float hasteFactor() const { return 1.0f + std::max(hasteTime > 0 ? haste : 0.0f, glideTime > 0 ? GLIDE_HASTE : 0.0f) + PRESSURE_HASTE * float(pressure) + GUST_HASTE * float(gusts); }
    float meltFactor() const { return meltTime > 0 ? 1.0f + melt : 1.0f; }
    float weakFactor() const { return weakTime > 0 ? 1.0f - weak : 1.0f; }
    float slowFactor() const { return slowTime > 0 ? 1.0f - slow : 1.0f; }
    float guardFactor() const { return guardTime > 0 ? 1.0f - guard : 1.0f; }
    float exposure(ReliefFrom from) const { return relief[size_t(from)].left > 0 ? 1.0f - relief[size_t(from)].share : 1.0f; }
    float recoveryFactor() const { return (stallTime > 0 ? 1.0f - stall : 1.0f) * (clockTime > 0 ? 1.0f + clock : 1.0f); }
    float dazzleFactor() const { return dazzleTime > 0 ? 1.0f - dazzle : 1.0f; }
};

/** Energie: the only resource outside skills, and only a dodge spends it. Attacks, combos, jumps and
 *  sprinting are free, so low Energie never locks you out of fighting, only out of rolling. */
constexpr float MAX_ENERGY = 100;
constexpr float DODGE_ENERGY = 30;       // of the plain dodge, like the numbers below (MoveForm holds those of the paths)
constexpr float ENERGY_REGEN = 20;
constexpr float ENERGY_REGEN_DELAY = 1.0f;
constexpr float STEAM_MAX = 320.0f;
constexpr float STEAM_DRAIN = 32.0f;
constexpr float STEAM_REGEN = 75.0f;
constexpr float STEAM_REGEN_DELAY = 0.30f;
constexpr float STEAM_BOOST_ACCEL = 46.0f;
constexpr float STEAM_GENTLE_ACCEL = 38.0f;
/** Fighting in flight: the slow sinking while striking or casting, and how far below or above cuts still reach. */
constexpr float AIR_ATTACK_SINK = 2.5f, AIR_ABILITY_SINK = 1.0f, AIR_ATTACK_REACH = 4.0f, AIR_ABILITY_REACH = 6.0f;
constexpr float STEAM_BRAKE_ACCEL = 85.0f;  // against a fall the jet burns harder: a dive is caught within a second
constexpr float RESPAWN_SECONDS = 4.0f;
constexpr float AIR_DROP_HEIGHT = 150.0f;
constexpr float AIR_DROP_CLEARANCE = 110.0f;  // from the titan
constexpr float STEAM_BOOST_MAX_VEL = 13.5f;
constexpr float STEAM_BOOST_MIN = 12.0f;

/** The dodge is a quick dash (Action::Dodge) in the move-input direction, or backwards without input. The
 *  facing is kept (strafe and back dashes), except a sprinting forward dash with no target. A fast burst
 *  with ease-out (speed falls linearly from the peak to DODGE_END_SPEED, ~75 % of the burst distance in its
 *  first 60 %) carries the i-frames; in the short recovery after it, movement input blends back in and an
 *  attack can start (one pressed during the burst swings as the dash ends). */
// Fallen enemies lie for CORPSE_TIME seconds and are then removed; the client sinks them into the ground (and lets
// steam off them) over the last CORPSE_SINK seconds, so they never pop out of sight.
constexpr float GRAVITY = 22.0f;
constexpr float ACTOR_RADIUS = 0.38f;
constexpr float CORPSE_TIME = 14.0f;
constexpr float CORPSE_SINK = 3.0f;
constexpr float DODGE_TIME = 0.28f;      // whole action; the animation's actionDuration(Action::Dodge) should match
constexpr float DODGE_BURST = 0.2f;      // dash burst = i-frame window
constexpr float DODGE_DIST = 3.6f;       // metres covered by the burst (~4 m in total with the recovery drift)
constexpr float DODGE_END_SPEED = 5.0f;  // m/s at the end of the burst: about a run, so the recovery flows on

/** Party locomotion (players and bots; enemies keep their own slower RUN). Attacks and non-dash skills
 *  never slow these down while moving: only dash skills, rolls, stagger, death and jump arcs take over. */
constexpr float PLAYER_RUN = 6.6f;
constexpr float PLAYER_SPRINT = 10.2f;
constexpr float MELEE_ASSIST_RANGE = 3.5f;  // metres within which a melee swing turns onto the enemy near the crosshair
constexpr float PLAYER_ACCEL = 17.5f;   // 1/s: 95 % of the target speed in ~0.17 s (enemies: 10, ~0.3 s)
constexpr float PLAYER_DECEL = 22.5f;   // 1/s: stop / reverse to 5 % in ~0.13 s, quick but not instant
constexpr float MAX_MOVE_STEP = 0.25f;  // m: faster party moves (dodge, skill dashes) are sub-stepped against colliders

/** One ability in progress: where it began, where it leads and which of its markers have fired. */
struct AbilityRun {
    int slot = -1;
    AbilityBuild build;        // the ranks it started with: rebuilding the ability does not touch a running one
    float time = 0;
    int stage = -1;            // movement stage under way, -1 = the ability's own
    mm::Vec3 stageOrigin;
    float stageShare = 1;      // of the stage's distance that is wanted (shorter when its goal is near)
    mm::Vec3 origin;
    mm::Vec2 aim{0, 1}, direction{0, 1};
    float side = 1;
    float travelled = 0;
    float momentum = 0;
    int target = 0;
    int nextMarker = 0;
    mm::Vec2 pending;          // displacement not yet carried out (steps too small to resolve)
    float pendingSeconds = 0;
    bool obstructed = false;
    bool evaded = false;
    std::vector<int> brushed;
    std::vector<int> hunted;
    bool reaping = false;
    int breath = 0;
    bool breathed = false;
    mm::Vec2 answer{0, 1};
    float answerLeft = 0;
    float charge = 0;          // 0..1, how far the ability was charged before it was let go
    float held = 0;            // seconds waited in the wind-up
    float beaming = 0;         // seconds the held beam has burned, 0 = none
    float beamReach = 0;
    float beamTick = 0;
    float stored = 0;
    bool keyDown = false;
    bool released = false;
    bool skyward = false;      // the blow went into the ground: its owner is about to fly
    std::vector<int> relieved;   // allies the way has already freed
    std::vector<int> cutBodies;  // everyone a surging flurry has reached
    int surged = 0;            // further cuts it has added
    int pressureCuts = -1;     // of these paid with pressure, -1 = not asked yet
    int swings = 0;            // cuts done, so the waves of a flurry lean differently
    mm::Vec3 hook;             // Grapple: what the hook bit into
    mm::Vec3 landing;          // where it carries the body
    bool climbs = false;       // to another level, straight through the air
    bool hangs = false;        // a drone holds the hook: the way ends in the open air
    int hooked = 0;            // the enemy it bit into
    int tip = 0;               // the farthest body on the hook when it ran through several
    bool bitten = false;
    bool reeling = false;      // the enemy comes to the hero instead
    struct Prey {
        int id = 0;
        mm::Vec3 from;
        float turn = 0;
    };
    std::vector<Prey> prey;    // everyone dragged along the rope
    bool aloft = false;        // begun in flight and not landed since: the body keeps its height instead of the floor's
    bool active() const { return slot >= 0; }
};

/** A party member on the rope of a winch. It keeps what it needs, so the ride ends well even if the winch folds meanwhile. */
struct RopeRide {
    int zone = 0;       // serial of the winch, 0 = not riding
    int owner = 0, slot = 0;
    AbilityId ability = AbilityId::None;
    AbilityBuild build;
    mm::Vec3 winch, far, boarded;
    bool back = false;  // from the far end to the winch
    bool hangs = false; // the far end is up in the air
    float hung = 0;     // seconds left hanging there, 0 = still under way
    bool lone = false;  // hangs on the hook of its own drone, without a winch
    float speed = 0, share = 0;
    bool active() const { return zone != 0; }
};
/** The way along a taut rope: steep first when it goes up, so the body passes over an edge instead of through the wall. */
mm::Vec3 alongRope(mm::Vec3 from, mm::Vec3 to, float share);
struct Crash {
    int body = 0, against = 0;
    Hurl hurl;
    mm::Vec3 at;
    mm::Vec2 way;
};

/** A likeness of ice a hero left behind: it draws the enemies and bursts when its time is up. */
struct Decoy {
    int owner = 0, slot = 0;
    AbilityId from = AbilityId::None;
    AbilityBuild build;
    float left = 0, span = 0, lure = 0;
    bool swapped = false;
    bool active() const { return owner != 0; }
};

enum class EnemyMode : uint8_t { Hidden, Emerging, Calm, Alert, Fight };

constexpr int REMEMBERED_MOMENTS = 8;

struct EnemyMoment {
    mm::Vec3 pos;
    float hp = 0;
};

struct EnemyPast {
    std::array<EnemyMoment, REMEMBERED_MOMENTS> moments{};
    int count = 0;
    float tick = 0;
};

constexpr float LESSER_HEALTH = 0.4f, LESSER_DAMAGE = 0.3f;
constexpr int SMALLEST_WARBAND = 8, LARGEST_WARBAND = 16, BODIES_PER_RAIDER = 5;
constexpr int MOST_RAIDERS_AT_ONCE = 24, MOST_RAIDERS_ON_MAP = 48;

struct EnemyState {
    int def = -1;
    int theme = -1;
    float mass = 1;  // how much of a full raider this body counts for
    int group = 0;
    int rank = 0;
    bool ambusher = false;
    EnemyMode mode = EnemyMode::Calm;
    std::array<float, MAX_ENEMY_ABILITIES> cooldown{};
    int ability = -1;
    int forced = -1;
    bool released = false;
    float rate = 1;
    mm::Vec2 aim;
    int phase = 0;
    float speed = 1, haste = 1;
    float poiseDamage = 0, flinchPause = 0;
    int routeStop = 0;
    float sleep = 0;
    float homeYaw = 0, homeFloor = 0;
    float unharmed = 0;
    float mend = 0, mendTime = 0;
    float poolMend = 0, poolHaste = 0;
    float heat = 0, overheated = 0;
    float barrier = 0, barrierFull = 0, wardTime = 0, staggered = 0;
    float aloft = 0, rest = 0, lift = 0, jarred = 0, crashed = 0;
    mm::Vec3 footing;
    EnemyPast past;
    float mendTick = 0;
    int event = 0;
    mm::Vec2 objective;
    bool fleeing = false;
    int waypoint = 0;
    int detours = 0;
    float detour = 0;
    float dry = 0, dryTime = 0;
    float arrived = 0, rewound = 0;
    float joltRest = 0;
    float presenting = 0;
    bool presented = false;
    bool trial = false;  // belongs to the test arena
    int garrison = 0;    // the trace whose ground it occupies: attacks nobody until somebody attacks it

    bool lesser() const { return mass < 1; }
    float health() const { return lesser() ? LESSER_HEALTH : 1.0f; }
    float damage() const { return lesser() ? LESSER_DAMAGE : 1.0f; }
    bool active() const { return def >= 0; }
    bool peaceful() const { return garrison != 0 && mode == EnemyMode::Calm; }
    bool hidden() const { return mode == EnemyMode::Hidden; }
};

constexpr float BOSS_INTRO_SECONDS = 4.2f;
constexpr float NO_LEDGE = -1e8f;


struct BotCourse {
    std::vector<WayPoint> way;
    std::shared_ptr<OpenWaySearch> search;
    size_t next = 0;
    mm::Vec2 goal;
    float nearest = 1e9f, since = 0, replan = 0, ledge = NO_LEDGE;
    mm::Vec2 leap, anchor;
    float anchored = 0;
    mm::Vec3 landing;
    float leapt = 0, strode = 0;
    bool crossing = false;
};

struct EnemyGroup {
    int id = 0, def = 0;
    mm::Vec2 at, heading, goal;
    float floor = 0;
    float speed = 1.4f, width = 0.5f;
    float pause = 0, held = 0;
    float bestScore = 0;
    int probes = 0;
    bool ambush = false, marching = false;
    std::vector<int> members;
    std::vector<mm::Vec3> trail;
};

struct EnemyTrap {
    int id = 0, owner = 0;
    mm::Vec3 pos;
    float yaw = 0;
    float radius = 1, arming = 0.6f, left = 20;
    float damage = 5, slow = 0, slowTime = 0;
    EnemyCurse curse;
    int look = -1;
    float latched = 0;
};

struct EnemyPool {
    int owner = 0;
    int faction = 0;
    mm::Vec3 pos;
    float radius = 3, left = 6, total = 6;
    float damage = 0, slow = 0, mend = 0;
    float stall = 0, haste = 0;
    float tick = 0;
    AllyPoolRelief eased;
    int theme = -1;

    float bite() const { return eased.seconds > 0 ? 1.0f - eased.damage : 1.0f; }
    float grip() const { return eased.seconds > 0 ? 1.0f - eased.slow : 1.0f; }
    float hold() const { return eased.seconds > 0 ? 1.0f - eased.stall : 1.0f; }
    float nourish() const { return eased.seconds > 0 ? 1.0f - eased.mend : 1.0f; }
};

struct RewardNotice {
    enum Kind { Experience, Coins, Item, LevelUp, QuestStarted, QuestProgress, QuestDone, EventStarted, EventDone, EventFailed, DistrictWon, DistrictLost, Legendary, Material } kind = Experience;
    std::string text;
    int amount = 0;
};

/** An event comes alive when a player gets this close (its zone on the district map) and sleeps again beyond the second range. */
inline constexpr float EVENT_ENGAGE_RANGE = 110.0f, EVENT_LEAVE_RANGE = 150.0f;

struct RaidReserve {
    int enemy = 0;
    float mass = 1;
    int theme = -1;
};

constexpr std::array<int, 4> HORDE_SIZES{10, 20, 40, 80};
constexpr int MOST_IN_TRIAL = 48;
constexpr float DUEL_DAMAGE = 0.35f;  // of what a hero does to an enemy; healing shrinks alike
/** How enemies take turns against the heroes. The city runs without limits so far, the test arena can try them. */
struct FightRules {
    int attackers = 0;       // so many wind up at once, the others circle; 0 = everybody whenever ready
    float gap = 0;           // seconds between two wind-ups
    float titanRest = 0;     // further seconds a titan rests after each attack
};
struct TrialRules {
    int faction = -1;    // -1 = all of them mixed
    int size = 1;        // of HORDE_SIZES
    bool waves = false;  // the next, larger horde comes by itself once the last one has fallen
};
/** The developer's test arena: hordes on call at an open place of the district. No events, no loot, no experience. */
struct HordeTrial {
    bool active = false;
    TrialRules rules;
    mm::Vec2 at;
    std::vector<RaidReserve> reserves;
    int wave = 0, alive = 0, slain = 0, falls = 0;
    float rest = 0;
    float time = 0;              // spent fighting
    float damage = 0, rate = 0;  // dealt by the party, and lately per second
    int left() const { return alive + int(reserves.size()); }
};

enum class HandWork : uint8_t { Turn, Help, Lift, Gather, Mend };

/** Something of an event within arm's reach that answers to the interaction key. */
struct EventHandle {
    int event = 0;
    HandWork kind = HandWork::Turn;
    size_t item = 0;
    mm::Vec2 at;
};

/** What an event has left behind: a place that harms, helps or is held by enemies until its time is over. */
struct EventTrace {
    int id = 0, def = -1;
    int faction = -1;  // who has taken the place, -1 = nobody
    TraceKind kind = TraceKind::None;
    mm::Vec2 at;
    float age = 0, life = 0, sinceTick = 0;
    std::vector<mm::Vec2> spots;
    std::vector<mm::Vec2> posts;  // where the occupiers make people work
    std::vector<int> actors;
    bool manned = false, freed = false;
    bool held() const { return faction >= 0 && !freed; }
};

struct WorldEvent {
    int id = 0;
    int def = -1, site = 0, stage = 0, structure = -1;
    EncounterZone zone = EncounterZone::Count;
    bool engaged = false;
    float patienceLeft = 0, stageTime = 0, presence = 0;
    float integrity = 0, maxIntegrity = 1;
    float travelled = 0;
    float count = 0;
    std::vector<mm::Vec2> items;
    int wavesSpawned = 0, wavesCleared = 0;
    std::vector<uint8_t> turned;
    std::vector<float> work;
    std::vector<int> carriers;
    float hazardTimer = 0;
    float handPause = 0;
    int handled = 0;  // how often somebody lent a hand, and where the last time
    mm::Vec2 handledAt;

    /** Heroes have been at it: leaving no longer stops its clock. */
    bool begun() const { return presence > 0; }
    std::vector<int> actors;
    std::vector<RaidReserve> reserves;  // still pouring in
    int players = 1;
    SharedObjectiveTracker efforts;
};
/** Only events the hero stands in are tracked on the HUD; the district map shows the others. */
inline bool eventTracked(const WorldEvent& e, float distance) { return distance <= (e.engaged ? EVENT_LEAVE_RANGE : EVENT_ENGAGE_RANGE); }

struct QuestProgress {
    enum State : uint8_t { Locked, Active, Done } state = Locked;
    int count = 0;
};

struct ColossalFoot {
    int actor = 0;
    mm::Vec2 at, from, to;
    float progress = 1, seconds = 1;
    float floor = 0, floorFrom = 0, floorTo = 0, lift = 0;
    float health = 0;

    bool planted() const { return progress >= 1; }
};

struct RootedPart {
    mm::Vec2 at;
    float grown = 1;
};

struct ColossalFight {
    int body = 0;
    std::vector<ColossalFoot> feet;
    std::vector<int> parts;
    std::vector<RootedPart> partRoots;
    std::vector<float> cooldown;
    std::vector<mm::Vec2> shards;
    std::vector<int> summons;
    float pause = 0, ritualIn = 0, channel = 0, channelDamage = 0;
    float stagger = 0, rising = 0, hindered = 0, farewell = 0;
    bool open = false;      // its shields are down and it kneels: `stagger` counts the seconds left
    float recovering = 0;   // it stands up again, no new opening until then
    int trialEvent = 0;     // the event that wounds it at this station
    std::optional<bool> trialWon;  // how the last such event ended, until the next one begins
    int lastAttack = -1, heroes = 0;
    float wakeIn = 0, faded = 0;
    float strikeIn = 0, strikeOf = 1;
    bool finale = false, forsaken = false;
    float nearest = 1e9f;   // how close a hero has come since the last one left, the titan's own steps allowed for
    mm::Vec2 watchedAt;
    mm::Vec2 at, pace;
    float yaw = 0;
    float footing = 0, wadeIn = 0, sunk = 0;
    float bombardIn = 0, sweepIn = 0;
    int bombarded = -1;
    float might = 1, presence = 0;
    std::string moveName;
    float moveTime = 0;
};

struct HeroProgress {
    int level = 1;
    int xp = 0;
    int coins = 0;
    std::vector<int> items;
    std::vector<QuestProgress> quests;
    EvolutionProgress evolution;
};
constexpr int MAX_HERO_LEVEL = 60;
int xpToNextLevel(int level);
float heroLevelPower(int level);

struct SaveGame;
struct SiteChoice;

constexpr float COLOSSAL_SHELL_SECONDS = 3.6f, COLOSSAL_RISE_SECONDS = 12.0f;
constexpr int COLOSSAL_FOOT = -3, NOT_COLOSSAL = -2, COLOSSAL_BODY = -1;

struct Actor {
    int id = 0;
    Faction faction = Faction::Player;
    EnemyKind kind = EnemyKind::None;
    int look = 0;                 // trash look variant (see Game::archetypeOf): 0 automaton, 1 ratfolk, 2 human gang;
                                  // party members: classLook(cls, sex) (bots: BotProfile::look)
    // ---- classes / party
    ClassId cls = ClassId::Klinge;  // party members only
    int slot = -1;                // party slot (>= 0 = party member)
    bool bot = false;             // the slot is driven by a bot brain (same intent path as a player)
    bool rival = false;           // a hero on the other side, in the test arena
    std::array<float, SKILL_SLOTS> cooldown{};    // to the next use that comes back, 0 = all in store
    std::array<float, SKILL_SLOTS> prelude{};     // seconds left for the second press of an ability in two parts
    std::array<float, SKILL_SLOTS> pause{};      // until the next use in store may follow
    std::array<uint8_t, SKILL_SLOTS> drained{};   // further uses missing behind that one
    std::array<AbilityBuild, SKILL_SLOTS> evolution{};
    StatBoosts boosts;
    std::array<std::array<uint8_t, MAX_TRIGGERS>, BASIC_SLOT + 1> triggered{};  // evolved effects fired since each ability was last used
    AbilityRun ability;
    RopeRide ride;
    float ropePause = 0;          // until this body may ride a rope again, whoever it belongs to
    bool aimsDown = false;        // PlayerInput::aimsDown of this tick
    float aimRise = 0;            // PlayerInput::aimRise of this tick
    mm::Vec2 wish;                // movement input of this tick (abilities take their direction from it)
    bool lastSideRight = false;   // side of the last sidestep: without input the next one goes the other way
    float dashTime = 0, dashSpeed = 0;  // shoved by a knock-back
    mm::Vec2 dashDir;
    mm::Vec2 dodgeWorld;          // dodge dash direction (world, unit); anim.dodgeDir is the same in the local frame
    SkillEffects fx;
    int fullLook = -1;            // legendary collection whose whole set this figure shows
    ThreatTable threat;           // hostiles: who they want to hit
    std::string name;
    CharacterState anim;
    float hp = 100, maxHp = 100;
    float energy = MAX_ENERGY, maxEnergy = MAX_ENERGY;
    float energyDelay = 0;
    float steam = STEAM_MAX, maxSteam = STEAM_MAX;
    float steamDelay = 0;
    bool steamBoosting = false;
    float diveTime = 0;
    bool flare = false;           // the jet ignites by itself in time before the ground
    float speed = 0;
    float momentum = 0;
    float momentumHold = 0;
    int breath = 0;
    int combo = 0;
    int swingId = 0;              // increases with every swing (one hit per target per swing)
    std::vector<int> hitThisSwing;
    bool queuedAttack = false;
    int queuedSkill = -1;
    float queuedSkillTimer = 0;
    bool perfectDodge = false;
    float deadTime = 0;
    float regenDelay = 0;
    float damageMul = 1;          // gear (hero), key level scaling (enemies)
    bool heavySwing = false;      // the current attack is a telegraph; its swing deals no extra damage
    // AI
    enum class Ai { Idle, Wander, Chase, Strafe } ai = Ai::Idle;
    float aiTimer = 0, attackCooldown = 1.0f;
    mm::Vec2 home, wanderTarget;
    float strafeDir = 1;
    BotCourse course;
    mm::Vec3 shore, stood;
    float submerged = 0;
    // instance AI
    bool instance = false;        // belongs to the current dungeon run
    int pack = -1;                // enemies of a pack are pulled together
    bool engaged = false;
    int target = 0;               // actor id
    int lastAttacker = 0;
    float abilityTimer = 0;       // boss rotation, mender heal, brute slam
    int abilityStep = 0;
    int phase = 1;
    float casting = 0;            // seconds left of a telegraph wind-up (stands still)
    // hostiles: progress watch (no metre gained for `stuckTime` s while chasing or returning) and evade
    // (walks home ignoring everyone, healed, after a hopeless chase or past the leash)
    mm::Vec2 stuckAt;
    float stuckTime = 0;
    float evadeTime = 0;
    float calm = 0;        // after evading home: no aggro by proximity for this long (being hit still counts)
    float closest = 1e9f;  // open-world chase: nearest it got to its target (gave up after a while without closing in)
    // NPC: moved, posed and drawn by NpcSim/Crowd (city guards, Faction::Player); WorldSim only resolves its
    // combat. Movement, AI, stance/weapon-draw and rendering passes must skip actors with this flag.
    bool external = false;
    // weapon stance
    float combatTime = 99;        // seconds since the last combat activity; the weapon is stowed after 6 s
    bool holstered = false;       // player stowed it by hand (Z): aggro alone does not draw it again
    float hitStop = 0;            // seconds of hit-stop left (action time runs slowly, the blow "connects")
    // class basic attack (party members): rifle heat and aim
    int heat = 0;                 // Rifle: shots since the last vent
    bool shotFired = false;       // Rifle: this step's shot is out
    bool blowRaised = false;      // this step has set off what it does whether it hits or not
    bool dodgeLanded = false;     // the running dodge has set off what it does at its end
    int aimTarget = 0;            // who the current shot or blow aims at (0 = straight ahead)
    float swoopTime = 0;          // seconds the hero has been diving onto an enemy with a blow in the hand, 0 = not
    float rad = 0;
    int encounter = -1;
    int colossal = NOT_COLOSSAL;
    Decoy decoy;
    float girth = 0;
    float stunned = 0;
    bool cleansing = false;
    EnemyState enemy;
    AllyState ally;
    AllyMark mark;

    bool alive() const { return hp > 0; }
    bool reachable() const { return alive() && !anim.diving && !enemy.hidden() && colossal != COLOSSAL_BODY; }
};
/** Class value plus what the ability webs add for good. */
/** Too mighty to stand still under the ice. */
bool steadfast(const Actor& a);
/** Motionless: frozen solid, or a likeness of ice. */
bool heldInIce(const Actor& a);
/** Party members and the defenders of the district. */
bool stoodBy(const Actor& a, const Actor& o);
float armorOf(const Actor& a);
float critChanceOf(const Actor& a);
float critDamageOf(const Actor& a);
constexpr float EVOLVED_RANK_POWER = 0.03f;
/** How much harder a hero hits than a fresh one of the class: level and equipment, the ability web's attack and crits, and its evolved
 *  abilities (`EVOLVED_RANK_POWER` per rank). 1 = a fresh hero. Enemies, titans and defenders size themselves by it. */
float heroMight(const Actor& a);
float healingPowerOf(const Actor& a);

inline float colossalGirth(const Actor& a) { return a.colossal == COLOSSAL_FOOT ? a.girth : 0.0f; }

/** The ability in `slot` with the ranks this actor has invested. */
const SkillDef& skillOf(const Actor& a, int slot);
/** The sum of one trait over all abilities of a hero. */
float traitOf(const Actor& a, float SkillDef::*trait);
int gathered(const SkillEffects& fx, Resource resource);
/** The ability this actor is performing, nullptr when none. */
const SkillDef* runningAbility(const Actor& a);
/** The body is untouchable: the burst of a dodge or the evasive window of an ability. */
bool evading(const Actor& a);
/** Travelling with an ability that slips through bodies instead of being pushed aside by them. */
bool passingThrough(const Actor& a);

bool skillReady(const Actor& a, int slot);

void resetSkills(Actor& a);
void refundSkill(Actor& a, int slot);
void abandonSkill(Actor& a);
/** Waits in the wind-up of a chargeable ability while the key is down. */
bool charging(const Actor& a);
/** Uses of an ability in store right now, and starting the way back of one that was spent. */
int skillCharges(const Actor& a, int slot);
void spendSkill(Actor& a, int slot, float cooldown);

struct PlayerInput {
    mm::Vec2 move;        // world-space direction (camera relative already applied), length <= 1
    mm::Vec2 aim;         // camera forward on the ground (unit, or zero): skills and attacks go this way
    mm::Vec2 aimPoint;    // where the crosshair meets the ground (throws land there), valid when hasAimPoint
    bool hasAimPoint = false;
    bool sprint = false;
    bool attack = false;
    bool dodge = false;   // pressed this frame
    bool jump = false;
    bool jumpHeld = false;
    bool gentleThrust = false;    // bots: a measured burst that sets them down on a ledge instead of the roof behind it
    bool toggleWeapon = false;
    bool interact = false;  // pressed this frame (portal, loot chest)
    bool aimsDown = false;  // the view points steeply at the ground
    float aimRise = 0;      // metres the view climbs per metre ahead, negative = down
    int skill = -1;       // class skill slot 0..SKILL_SLOTS-1 pressed this frame
    int heldSkill = -1;   // slot whose key is down: keeps a chargeable ability waiting
    int target = 0;       // focus actor id (camera lock-on / bot focus); 0 = aim assist along `aim`
};
/** The intent of a party member: produced by a player's input or by a bot brain, executed identically. */
using Intent = PlayerInput;

/** Small pictures on a body that belong to a hit, not to a marker of the ability. */
enum class BodyFlourish : uint8_t { LifeSteal, Knocked, Finisher, Revival, Frozen, Shattered, Swapped, Ruptured, Collapsed, Flashed, Slammed,
    LifeFlow,   // life leaves `from` and reaches the body
    WoundTorn,  // a wound was torn open
    BloodPaid,  // the caster gave life for the ability
    Saved,      // the grace kept the body alive
    MendBeam,   // a medic drone at `from` mends the body
    CoilArc,    // lightning from `from`
    NaniteHop,  // the menders fly on from `from`
    CutsOpen,
    PetalGone,
    PreyFull,
    ToxinSpent,
    Quaked,
    ShadeStrikes,
    ThreadSnaps,
    BurntOut,
    Clash,
    Ripple,
    Undertow,
    ThornStrike,
    TideReturned,
    SporeJump,
    MushroomEaten,
    Zephyr,
};

struct CombatEvent {
    // Impact: a projectile hit a wall; Shot: a basic-attack rifle shot left the muzzle; Interrupt: a skill broke an
    // enemy's wind-up (target); Blast: a tick of a party damage zone (Sperrfeuer) went off at `where`
    enum Type { Hit, Kill, Swing, Heal, Telegraph, Skill, Absorb, Impact, Shot, Interrupt, Blast, SkillRelease, SkillImpact, PerfectDodge, AbilityMark, AbilityBroken, ZoneTick, Evolved, EchoBlast, Flourish, CloneStrike, Cracked, Crash, SkyBolt, RopeRide, FenceShock, FieldCollapse, Beam, DroneHook } type;
    int attacker, target;
    float damage;
    mm::Vec3 where;
    int skill = -1;  // Skill: the slot used (with the attacker's class)
    AttackStyle style = AttackStyle::Sword;  // Swing / Shot: the basic attack (weapon sound); Rifle step 1 = vent
    uint8_t step = 0;
    AbilityBuild build;  // AbilityMark, Evolved: the ranks behind it
    mm::Vec3 from{};     // Evolved: where a leaping effect comes from
    bool critical = false;  // Hit, Kill
    float charge = 0;       // AbilityMark: of the ability behind it
    AbilityId ability = AbilityId::None;  // Evolved, EchoBlast: whose trigger it was, for armour lent to another class
    uint8_t form = 0;       // Swing, Shot: of the basic attack
};

/** A steam-rifle bullet or thrown vial (class skills). */
constexpr int MAX_WAVE_BODIES = 1000;
struct Projectile {
    int owner = 0;
    Faction from = Faction::Player;
    mm::Vec3 pos;
    mm::Vec2 dir;
    float speed = 34, left = 20, damage = 10, threat = 1;
    float stun = 0, slow = 0, slowTime = 0, knockback = 0;  // control on the enemy it hits (SkillDef fields)
    int skill = -1;           // class skill slot of the owner that threw it (-1: a basic-attack shot)
    int missile = -1;
    float climb = 0;
    EnemyCurse curse;
    bool hitsAllies = false;  // healing throws burst on party members too
    std::vector<int> hits;    // piercing shots: bodies already passed
    AbilityId ability = AbilityId::None;
    AbilityBuild build;
    int generation = 0;       // 0 = shot by the ability itself, higher = born from another evolved effect
    float share = 1;          // of the ability's strength: evolved effects of a weaker shot are weaker too
    int pierces = 0, rebounds = 0;
    float homing = 0;
    float girth = 0;          // metres a charged shot is thicker than an ordinary one
    float width = 0;          // half the width of a blade wave, 0 = an ordinary shot
    float tilt = 0;
    float flown = 0;
    float charge = 0;         // of the ability that sent it
    bool petal = false;
    float hunts = 0;          // seconds it still looks for its own way from enemy to enemy, 0 = an ordinary shot
    bool drone = false;       // a pellet that has unfolded into a small drone
    int bounces = 0;          // enemies it still flies on to
    bool split = false;       // has passed a lens
    float returns = 0;        // share of its strength it keeps when it turns round at the end of its way
    bool homeward = false;    // on its way back to its owner
    bool blade() const { return width > 0; }
};
/** Something an ability left in the world: drone, pressure field, healing beacon, barrier or aura. */
constexpr int AIR_CLONES = 3;
struct AbilityZone {
    int serial = 0;
    ZoneKind kind = ZoneKind::None;
    AbilityId ability = AbilityId::None;
    AbilityBuild build;
    int part = 0;  // 0 the ability's own zone, 1.. SkillDef::zones
    int owner = 0;
    int slot = 0;
    bool instance = false;
    mm::Vec3 pos;
    float yaw = 0;
    float time = 0;
    float sinceTick = 0;
    int mark = 0;  // drone: the enemy it fires at
    mm::Vec3 far;          // Winch: the other end of the rope
    float collapse = -1;   // Charged: seconds since its owner drew it together
    float power = 1;       // Charged: of the thunder it ends in
    bool settled = false;  // Winch: the rope is taut and can be ridden
    bool hangs = false;    // Winch: a drone holds the far end in the air
    bool blasted = false;  // Rift: its blast is over
    mm::Vec2 drift;        // Vortex: metres per second it still flies after a blow
    int battedBy = 0;      // Vortex: the swing that struck it last
    std::vector<int> shielded;
    std::array<float, AIR_CLONES> cloneYaw{};
    int cloneSwings = 0;
    int bombsFallen = 0;
    bool solo = false;     // Airstrike: the one big bomb
    float primed = 0;         // Mine: seconds until it goes off; Hauler: until its catch arrives
    float swing = -1;         // Golem: seconds into its slam
    int strikes = 0;
    float walked = 0;
    mm::Vec2 pace;            // Golem, Mine: metres per second under way
};
/** Radius of a charged field right now: it shrinks once its owner draws it together. */
float chargedReach(const AbilityZone& zone);
int bombsOf(const AbilityZone& zone);
/** Where bomb `index` of an air strike comes down, at the height of the middle. */
mm::Vec3 bombPlace(const AbilityZone& zone, int index);
/** Which bomb comes down last and how much wider its blast is. */
float bombWidth(const AbilityZone& zone, int index);
constexpr float GOLEM_BLOW = 0.5f, GOLEM_SWING = 1.15f;  // seconds into its slam: the fists land, it stands again
/** Pairs of mines of one owner with a current between them: each to the next one laid, the last to the first when there are three. */
/** Where the clone `index` of a zone of clones stands. */
mm::Vec3 clonePlace(const AbilityZone& zone, int index);
/** Metres added to a body's radius when a party member's projectile tests for a hit (generous aim). */
constexpr float PROJECTILE_HIT_MARGIN = 0.3f;

/**
 * A telegraphed area attack (or heal): shown on the ground while it winds up, resolved when it ends.
 * Dodging through it at the right moment avoids it (roll i-frames). Party skills use it too (grenade,
 * heal mist).
 */
struct Telegraph {
    enum Shape { Circle, Ring, Cone, Lane } shape = Circle;
    Faction from = Faction::Hostile;
    bool heal = false;
    int owner = 0;
    mm::Vec2 center;
    float yaw = 0;            // cone direction
    float radius = 3, inner = 0, halfAngle = 0.6f;
    float windup = 1.5f, time = 0;
    float amount = 30;        // ticking areas: per second
    float tick = 0;           // > 0: applies every `tick` seconds while it lasts (heal mist, barrage) instead of once
    float tickTimer = 0;
    bool animStarted = false;  // owner's heavy swing is timed to land when the telegraph resolves
    int segment = -1;
    float radiation = 0;
    bool soak = false;
    float slow = 0, slowTime = 0, knockback = 0;
    int missile = -1;
    EnemyPoolSpec pool;
    EnemyCurse curse;
    float flight = 0;
    mm::Vec3 launch;
    float drop = 0;
    int summon = -1;
    bool arrival = false;
    int echo = 0;
    float arming = 0;
    mm::Vec2 drift;
    float spin = 0;
    float swing = 0, swung = 0;  // a swinging cone turns back once it is `swing` away from its first direction
    float width = 2, bend = 0;   // lanes: half width, how far they wind
    float destruction = 0;
    int attack = -1;
    int ability = -1;  // of the enemy that announced it, for the picture only

    bool contains(mm::Vec2 p) const;
    float progress() const { return time / windup; }
};

/** The trench a blow tears through the town beyond the spot it hits, away from the titan; it only wrecks buildings and street, `radius` 0 = none. */
Telegraph wakeBeyond(const ColossalAttackDef& attack, mm::Vec2 titan, mm::Vec2 hit, float hitRadius);

/** State of the current keystone run (timer, trash, boss, loot). */
struct InstanceRun {
    bool active = false;
    int keyLevel = 1;
    float elapsed = 0, timeLimit = 15 * 60;
    int deaths = 0;
    int trash = 0, trashRequired = 1, trashTotal = 1;
    bool sealed = true, bossEngaged = false, bossDead = false;
    bool chestOpened = false, completed = false, inTime = false;
    int bossId = 0;
    float wipeTimer = -1;
    std::string loot;   // last loot drop, for the HUD
    int keyChange = 0;  // keystone upgrade after completion
    int partySize = 5;  // members when the run started
    float scale = 1;    // enemy health and damage factor from the party size
    int encounter = 0;
    std::array<int, RAID_BOSSES> bossIds{};
    std::array<bool, RAID_BOSSES> downed{};
    uint64_t platformsDown = 0;
    float radiation = 0;
    float radiationTick = 0;
    float fightTime = 0;
    float overload = -1;
    float overloadTimer = 0;
    float valveHold = 0;
    int overloads = 0, overloadsInterrupted = 0, overloadsDetonated = 0;
    std::array<int, RAID_VALVES> valveBy{};
    std::array<int, RAID_VALVES> valveJob{};
    float ringTime = -1;
    float ringTimer = 0;
    float ringHold = 0;
    int ringsHeld = 0;
    std::array<int, RAID_RING_CREW> ringJob{};
    float vented = 0;
    int volleys = 0;
    float volleyTimer = 0;
    float collapseTimer = 0;
    int collapsed = 0;
    bool collapsing = false;
    int echoWaves = 0;
    std::array<float, RAID_MAX_SITES> purgeCooldown{};
    int purges = 0;
    const char* banner = nullptr;
    float bannerTime = 0;
};

/**
 * Authoritative action-RPG simulation (CPU only): movement on the ground (terrain or dungeon floor)
 * with slope limit, water and collisions, sword combat with combo windows, Energie-gated dodge i-frames,
 * class skills, threat, enemy AI with telegraphed attacks, respawning camps in the open world, and
 * keystone dungeon runs with a party of five (players and bots), trash packs and a scripted boss.
 */
class WorldSim {
public:
    /** How a hero dodges and flies: the form of their path. */
    static const MoveForm& movesOf(const Actor& a);
    using ColliderQuery = std::function<void(float x, float z, float r, std::vector<mm::Collider>&)>;

    WorldSim(const mm::Heightfield& hf, uint32_t seed, ColliderQuery colliders);
    ~WorldSim();

    /** Measurements switch the luck off: every hit then deals its plain damage. */
    void setCriticalHits(bool on) { criticalHits_ = on; }

    void spawnPlayer(const std::string& name, mm::Vec2 at, ClassId cls = ClassId::Klinge);
    void spawnPlayer(const std::string& name, mm::Vec2 at, ClassId cls, Sex sex);
    void update(float dt, const PlayerInput& input);
    /** Searches a dry, gentle spot near (x, z) outside the dungeon. */
    mm::Vec2 findSpawn(float x, float z) const;

    /** The dungeon of this world (owned by the caller, must outlive the sim). */
    void setDungeon(const DungeonLayout* d);
    void setCity(const CityPlan* c);
    void setAuthoredCollision(const mm::MeshCollisionBvh* c);
    void setDoors(DoorSystem* d) { doors_ = d; }
    void setMap(const MapPlan* m);
    const MapPlan* map() const { return map_; }
    void changeMap(const MapPlan* m, const DungeonLayout* d, mm::Vec2 arrival, float yaw, float arrivalY = NO_HEIGHT);
    int nearElevator() const;
    /** The rope whose end this party member can grab right now, nullptr when none or while it still has to wait. */
    const AbilityZone* ropeInReach(const Actor& a) const;
    const DungeonLayout* dungeon() const { return dungeon_; }
    const StreetWalker* walker() const { return walker_.get(); }
    void setWalkerTime(double seconds);
    const Ground& ground() const { return ground_; }
    /** Starts a keystone run: party of companions, packs, boss. */
    void enterInstance();
    void skipToFinalBoss();
    void skipToRaidBoss(int index);
    void leaveInstance();
    bool nearPortal() const;
    bool nearChest() const;
    const InstanceRun& run() const { return run_; }
    InstanceRun& run() { return run_; }
    const std::vector<Telegraph>& telegraphs() const { return telegraphs_; }
    mm::Vec2 nextObjective() const;
    bool sealClosed(int site, bool exit) const;
    bool shielded(const Actor& a) const;
    int purgeVentNear(const Actor& a) const;
    bool tryPurge(Actor& a);
    bool segmentRemovable(int segment, uint64_t down);
    mm::Vec2 respawnPoint() const;
    /** The fixed place where a hero fallen here comes back: the nearest one clear of the titan. */
    const AirDrop* airDropFor(mm::Vec2 fallen) const;
    void airDrop(Actor& hero, const AirDrop& drop);
    /** Hero damage multiplier from loot (persists across runs). */
    float gearScore() const { return gear_; }

    // ---- party (game/sim/party.*, bots.cpp)
    const Party& party() const { return party_; }
    /** Fills the group with bots up to `targetSize` members (role need first) and spawns them. */
    int fillParty(int targetSize = PARTY_SIZE);
    /** Removes the last bot from the group and the world. */
    bool removeBot();
    /**
     * Test/menu class swap of the local player, on the spot: class, look, skills, attack style and health pool
     * (the health fraction is kept), cooldowns, casts, combo, rifle heat and buffs reset, Energie full. A bot of
     * the new class takes the player's old class (and a matching companion name/look), so roles stay covered.
     * Returns false when the class is already the player's.
     */
    bool swapPlayerClass(ClassId cls);
    /** Class and sex of the player's look; the same class in the other sex only changes the look. */
    bool swapPlayerClass(ClassId cls, Sex sex);
    /** Executes an intent for a party member: movement, attacks, dodge, skills. Players and bots both go through here. */
    void applyIntent(Actor& a, const Intent& in, float dt) { updatePlayer(a, in, dt); }
    /** What a bot in that seat wants to do this frame. */
    Intent botIntent(Actor& a, float dt);
    Intent decide(Actor& a, float dt);
    /** Starts class skill `slot` (cooldown, smart target). The only way any skill is used. */
    bool useSkill(Actor& a, int slot, int targetId);
    const std::vector<AbilityZone>& zones() const { return zones_; }
    /** Where the ability would end if it started now: the full path, shortened at walls, closed doors, steps and bodies. */
    mm::Vec3 abilityDestination(Actor& a, const AbilityRun& run, const MotionDef& motion);
    AbilityRun planAbility(Actor& a, int slot, int targetId);
    /** Client prediction: advances only the local player, movement and timers, without damage, healing or zones. */
    void predictPlayer(float dt, const PlayerInput& input);
    const std::vector<Projectile>& projectiles() const { return projectiles_; }
    void launch(const Projectile& shot) { projectiles_.push_back(shot); }
    /** Hostile `e`'s current pick among the party (taunt, then threat). */
    Actor* pickEnemyTarget(const Actor& e, float range);
    /** Soft target: the nearest hostile within `range` and +-60 degrees of `ref` (move or camera direction). */
    /** The body the aim assist settles on along `aim` within `range`: enemies (or hurt party members) close to the
     * crosshair line, a cone that widens with distance and never exceeds AIM_ASSIST_MAX_ANGLE; nullptr when none. */
    const Actor* aimAssist(const Actor& p, mm::Vec2 aim, float range, bool allies) const;
    const Actor* preyBelow(const Actor& p, mm::Vec2 aim, float range) const;
    void aimShot(Actor& p, const PlayerInput& in, const BasicAttack& ba);
    /** Who a skill turns to: the intent's target when it fits the skill (lock-on, a bot's pick), else the aim assist. */
    int skillAimTarget(const Actor& p, const PlayerInput& in, const SkillDef& sk) const;

    void setEvents(const EventCatalog* catalog, uint32_t directorSeed = 0);
    const EventCatalog* eventDefs() const { return eventDefs_; }
    const std::vector<WorldEvent>& worldEvents() const { return worldEvents_; }
    int startEvent(int def, int site);
    const std::vector<EventTrace>& eventTraces() const { return traces_; }
    void layTrace(int def, TraceKind kind, mm::Vec2 at);
    float eventProgress(const WorldEvent& e) const { return stageShare(e); }
    float eventAmount(const WorldEvent& e) const { return stageAmount(e); }
    float eventTimeLimit(const WorldEvent& e) const { return stageTimeLimit(e); }
    float eventSecondsLeft(const WorldEvent& e) const { return e.engaged ? stageTimeLimit(e) - e.stageTime : e.patienceLeft; }
    std::string writeEvents() const;
    bool readEvents(const mm::JsonVal& stored);
    int nearestEventSite(int def, mm::Vec2 from) const;
    mm::Vec2 eventFocus(const WorldEvent& e) const;
    mm::Vec2 eventObjective(const WorldEvent& e, size_t index) const;
    mm::Vec2 clearOfFeet(mm::Vec2 at) const;
    float stageShare(const WorldEvent& e) const;
    std::optional<EventHandle> nearbyHandle(mm::Vec3 at) const;
    bool raidersWithin(const WorldEvent& e, mm::Vec2 at, float range) const;
    WorldPhase worldPhase() const;
    void forceWorldPhase(std::optional<WorldPhase> phase) { outfitState_.force(phase); }

    void setDistricts(DistrictWorld* world);
    const DistrictWorld* districts() const { return districts_; }
    const DistrictDef* district() const { return districts_ && map_ ? districts_->def(map_->id) : nullptr; }
    const ColossalFight& colossus() const { return colossus_; }
    const RouteProgress& colossalRoute() const { return districts_->status(map_->id).encounter.route; }
    bool colossusMarches() const { return district() && colossalRoute().travelling(); }
    bool colossusAtGoal() const { return district() && districts_->atDestination(map_->id); }
    mm::Vec2 colossalField() const;
    std::vector<std::pair<mm::Vec2, mm::Vec2>> colossalRifts() const;
    std::vector<int> colossalLegsTaken() const;
    /** Whoever stands where rubble has just come down is lifted on top of it. */
    void climbOnto(const mm::MeshCollisionBvh& rubble);
    const EventSite& eventSite(const WorldEvent& e) const;
    /** Where the titan stands and has been, while the district suffers from it; empty in quiet times. */
    std::vector<mm::Vec2> troubledPlaces() const;
    struct Impact {
        mm::Vec2 at;
        float radius = 0;
    };
    const std::vector<Impact>& impacts() const { return impacts_; }
    void strikeGround(mm::Vec2 at, float radius) { impacts_.push_back({at, radius}); }
    mm::Vec2 colossalPartAt(size_t part) const;
    float colossalPartGrown(size_t part) const;
    const BossRouteNode& colossalStop() const;
    bool colossusGuarded() const;
    /** Only a titan that kneels can be hurt in earnest. */
    bool colossusOpen() const;
    /** At a station of trial only the event there harms the titan. */
    bool colossusOnTrial() const;
    const WorldEvent* titanTrial() const;
    void concludeTrial(bool won);
    int nearbyDevice(mm::Vec3 at) const;
    bool colossusFights() const { return colossus_.body != 0 && colossus_.farewell <= 0; }
    void rehearseColossalAttack(int attack);
    const std::optional<RewardSummary>& districtReward() const { return districtReward_; }

    void setAllies(const AllyCatalog* catalog);
    const AllyCatalog* allies() const { return allies_; }
    const AllyUnit* allyUnit(const Actor& a) const { return allies_ ? allies_->unit(a.ally.unit) : nullptr; }
    const AllyAbility* allyMarkOf(const Actor& a) const;
    const std::vector<AllySquad>& allySquads() const { return squads_; }
    const std::vector<AllyCue>& allyCues() const { return allyCues_; }
    int allyReadiness() const;
    int alliesOnMap() const;
    /** Calls the defenders of this map to `at` by hand (developer page, pictures, tests). */
    int callAlliesTo(mm::Vec2 at, const AllyRoster& roster);
    void setEnemies(const EnemyCatalog* catalog);
    const EnemyCatalog* enemies() const { return enemies_; }
    const EnemyDef* enemyDef(const Actor& a) const { return enemies_ ? enemies_->enemy(a.enemy.def, a.enemy.theme) : nullptr; }
    int themeOf(int actorId) const;
    const EnemyAbility* enemyAbility(const Actor& a) const;
    int spawnEnemy(int def, mm::Vec2 at, bool hidden = false, float floor = NO_HEIGHT);
    const std::vector<EnemyGroup>& enemyGroups() const { return enemyGroups_; }
    const Actor* questQuarry(int quest) const;
    float enemyDamageShare(const Actor& target, mm::Vec2 from) const;
    bool commandEnemy(int actorId, int ability);
    const std::vector<EnemyTrap>& traps() const { return traps_; }
    const std::vector<EnemyPool>& pools() const { return pools_; }
    const HeroProgress& progress() const { return progress_; }
    /** Asks for a rank or a reset for the local player. Points, prerequisites and class are checked here, never by the caller. */
    EvolutionAnswer requestEvolution(const EvolutionRequest& request);
    /** Takes over invested ranks as they are: the client from the server's snapshot, tools and tests. */
    void followServer(const EvolutionProgress& evolution, int level, int coins);
    void followWorld(std::vector<WorldEvent> events, std::vector<Telegraph> telegraphs) { worldEvents_ = std::move(events), telegraphs_ = std::move(telegraphs); }
    void replicateColossus(const ColossalFight& fight) { colossus_ = fight; }
    void adoptEvolution(const EvolutionProgress& evolution);
    /** The likeness this ability left behind, null when there is none. */
    const Actor* decoyOf(const Actor& owner, int slot) const;
    /** The next press trades places with it instead of using the ability. */
    bool canSwap(const Actor& a, int slot) const;
    /** The charged field a second press of `slot` would draw together, nullptr when there is none. */
    const AbilityZone* fieldToCollapse(const Actor& a, int slot) const;
    const EquipmentManager& equipment() const { return equipment_; }
    /** Asks to show, take off or exchange a legendary look. Everything is checked here, never by the caller. */
    EquipmentAnswer requestEquipment(const EquipmentRequest& request);
    /** Takes over owned and shown looks as they are: from a save, tools and tests. */
    void restoreEquipment(const EquipmentState& state);
    /** The client's copy of what the server says it owns. */
    void followEquipment(const EquipmentState& state) { equipment_.adopt(state); }
    /** Personal loot of a world boss or of one of its events. */
    void gainLegendary(const LegendaryLoot& loot);
    const LegendaryLoot& lastLegendaryLoot() const { return districtLoot_; }
    void saveProgress(SaveGame& save) const;
    void restoreProgress(const SaveGame& save);
    /** Lifts the hero to `level`; never lowers a higher one. */
    void raiseLevel(int level);
    /** Clears the streets and sets the party on the nearest open place; false during a dungeon run or a titan. */
    bool enterTrial();
    void leaveTrial();
    /** Sends for a horde by the trial's rules; returns how many bodies come. */
    int callHorde();
    void setTrialRules(const TrialRules& rules) { trial_.rules = rules; }
    const HordeTrial& trial() const { return trial_; }
    void setFightRules(const FightRules& rules) { fightRules_ = rules; }
    const FightRules& fightRules() const { return fightRules_; }
    /** Puts `count` heroes of the other side in front of the player: the first one of class `cls`, then the next classes. */
    int callRivals(ClassId cls, int count);
    int rivalsStanding() const;
    void dismissRivals();
    void keepHeroUnharmed(bool unharmed) { heroUnharmed_ = unharmed; }
    bool heroUnharmed() const { return heroUnharmed_; }
    const std::vector<RewardNotice>& notices() const { return notices_; }
    const std::string& announcement() const { return announcement_; }
    float announcementTime() const { return announcementTime_; }
    void grantExperience(int amount);
    float floorAt(mm::Vec2 at) const;
    float streetLevel(mm::Vec2 at) const;

    Actor& player() { return actors_[0]; }
    const Actor& player() const { return actors_[0]; }
    Actor* find(int id);
    const Actor* find(int id) const;
    const std::vector<Actor>& actors() const { return actors_; }
    std::vector<Actor>& actors() { return actors_; }
    std::vector<CombatEvent>& events() { return events_; }
    const std::vector<CombatEvent>& events() const { return events_; }
    int enemyGroupsTarget = 4;

    // ---- NPC hook (npc stream): city guards join the combat sim while they fight
    /** Adds an externally driven fighter on the player side; returns its actor id. */
    int addExternal(const std::string& name, mm::Vec2 at, float hp, float damageMul);
    void removeActor(int id);
    /** Removes every projectile, zone and telegraph. */
    void clearField();
    /** Starts (or chains) a sword swing of an external actor; false while it can't attack. */
    bool externalAttack(int id);
    /** A blow that would kill the body, for the training arena and tests. */
    void strikeDown(int id);
    // ---- /NPC

private:
    /** Ground movement. Velocity blends towards desired * maxSpeed at `accelRate` (1/s, exponential), or at
     *  `decelRate` when slowing down or reversing; enemies keep the default soft 10/10. */
    void moveActor(Actor& a, mm::Vec2 desired, float maxSpeed, float dt, bool turnToMove, float accelRate = 10.0f, float decelRate = 10.0f);
    /** Unit direction towards `goal` that walks around obstacles: inside a run via the room graph (doorways),
     *  then a look-ahead that turns away from walls, buildings and steep ground (prefers `a.strafeDir`'s side). */
    mm::Vec2 steer(const Actor& a, mm::Vec2 goal);
    /** Next point on the way from `from` to `to` through the works' rooms (`to` itself within one room). */
    mm::Vec2 dungeonWaypoint(mm::Vec2 from, mm::Vec2 to);
    /** Advances `a.stuckTime` while it wants to move but stays within a metre. */
    static void watchProgress(Actor& a, bool wants, float dt);
    /** Hostile gives up: threat cleared, healed, walks home for a while without aggro. */
    void evade(Actor& a);
    bool canStand(const Actor& a, float x, float z) const;
    mm::Vec2 standableNear(const Actor& a, mm::Vec2 want, mm::Vec2 anchor) const;
    bool tooDeep(const Actor& a, float groundHeight) const;
    /** canStand() and not inside a city building or wall. */
    bool walkable(const Actor& a, float x, float z) const;
    void startAction(Actor& a, Action act);
    void updateCombat(Actor& a, float dt);
    /** The class basic attack of a party member, nullptr for the classic sword combo (enemies, guards). */
    const BasicAttack* classAttack(const Actor& a) const;
    int openingStep(const Actor& a, const BasicAttack& attack) const;
    float strideOfBlow(const Actor& a, const AttackStep& step) const;
    void raiseDodge(Actor& a, TriggerEvent on);
    void landDodge(Actor& a);
    void raiseBlow(Actor& a, const AttackStep& step, TriggerEvent on, const Actor* struck, float share = 1);
    void fireBasicShot(Actor& a, const BasicAttack& attack, const AttackStep& step);
    /** Starts step `step` of the actor's class basic attack (Attack1..3 by step, style/step on the pose). */
    void startClassStep(Actor& a, int step);
    /** Seconds of the actor's current action (class attack steps from their def). */
    float actionLength(const Actor& a) const;
    /** Melee hits of a class attack step, or the rifle shot, while the step is active. */
    void classAttackHits(Actor& a, const BasicAttack& ba);
    void think(Actor& a, float dt);
    void spawnGroup();
    void damage(Actor& attacker, Actor& target, float amount, float threatMul = 1.0f);
    void damageFrom(int attackerId, mm::Vec3 from, Actor& target, float amount, float threatMul = 1.0f, bool stagger = true, bool seeping = false);
    /** A charged guard that is let go answers on its own, without having met an attack. */
    void letGuardGo(Actor& a);
    void answerGuard(Actor& target, int attackerId);
    bool parry(Actor& target, int attackerId, mm::Vec3 from, float amount);
    void heal(Actor& healer, Actor& target, float amount, float shield = 0, float shieldTime = 0);
    // ability_run.cpp
    bool advanceAbility(Actor& a, float dt);
    void travelAbility(Actor& a, const SkillDef& sk, float from, float to);
    void beginStage(Actor& a, const SkillDef& sk, int stage);
    bool glide(Actor& a, mm::Vec2 step, float seconds, bool throughBodies);
    float freeAhead(const Actor& a, mm::Vec2 direction, float reach) const;
    void brushPast(Actor& a, const SkillDef& sk, mm::Vec2 from);
    void fireMarker(Actor& a, const SkillDef& sk, int index);
    void blink(Actor& a, const SkillDef& sk, const MotionDef& motion);
    void steerCharge(Actor& a, const PlayerInput& in, float dt);
    void turnToTarget(Actor& a, const SkillDef& sk, float dt);
    void finishAbility(Actor& a);
    void breakAbility(Actor& a, int by);
    void strike(Actor& a, const SkillDef& sk, int slot, float reach, float halfAngle, float scale);
    void sendWaves(Actor& a, const SkillDef& sk, int slot, float reach, float halfAngle, float scale, const std::vector<int>& struck);
    void sendBasicWave(Actor& a, const AttackStep& step, float speed);
    void turnRound(Projectile& blade) const;
    bool flyHome(Projectile& blade);
    void batWhirls(const Actor& a, float reach);
    void driftWhirl(AbilityZone& z, const Actor& owner, const ZoneDef& def, float dt);
    void supportAllies(Actor& a, const SkillDef& sk, float scale);
    void castHook(Actor& a, const SkillDef& sk, AbilityRun& run);
    bool standsAt(Actor& a, mm::Vec3 at) const;
    void swingAcross(Actor& a, const SkillDef& sk, float from, float to);
    void zoneBlast(Actor& owner, const SkillDef& sk, const AbilityZone& zone, mm::Vec3 at, float strength = 1, float width = 1);
    // ability_machines.cpp
    void biteHook(Actor& a, const SkillDef& sk);
    void dragPrey(Actor& a, const SkillDef& sk, float to);
    /** Everyone the hook runs through on its way, nearest first. */
    std::vector<int> skewered(const Actor& a, const SkillDef& sk) const;
    void skewerLine(Actor& a, const SkillDef& sk, int bitten);
    /** Metres until a wall stops the hook, at most `reach`. */
    float freeWay(const Actor& a, mm::Vec2 direction, float reach, bool& walled) const;
    void huntOn(Projectile& drone, float dt) const;
    void flyBeside(AbilityZone& zone, const Actor& owner, const ZoneDef& def, float dt) const;
    bool tendMine(AbilityZone& zone, Actor& owner, const SkillDef& sk, const ZoneDef& def, float dt);
    void tendGolem(AbilityZone& zone, Actor& owner, const SkillDef& sk, const ZoneDef& def, float dt);
    void crawlTowards(AbilityZone& zone, const Actor& owner, mm::Vec2 goal, float speed, float dt) const;
    void stormStrike(AbilityZone& zone, Actor& owner, const SkillDef& sk);
    void hurl(const Actor& by, Actor& o, float damage, int generation, const SkillDef* from = nullptr, int slot = -1);
    void launchOffBlast(Actor& a, const SkillDef& sk);
    /** Unexploded bombs in reach go off a moment later. A cone when `halfAngle` is given. */
    void igniteDuds(int instance, mm::Vec3 at, float reach, float yaw = 0, float halfAngle = 7);
    bool strikesDud(const Projectile& pr, mm::Vec2 before);
    void tendDud(AbilityZone& zone, Actor& owner, const SkillDef& sk, const ZoneDef& def, float dt);
    void settleHurled(Actor& a, float dt);
    void updateEntanglements(float dt);
    void tickTether(Actor& victim, float dt);
    // hook_drones.cpp
    bool castsOnRope(const Actor& a) const;
    void hangOn(Actor& a, const SkillDef& sk);
    bool castOnRope(Actor& a, const PlayerInput& in, float dt);
    void castQueued(Actor& p, const PlayerInput& in, float dt);
    bool caged(const Actor& a) const;
    void tendHauler(AbilityZone& zone, Actor& owner, const SkillDef& sk, const ZoneDef& def);
    void tendCage(AbilityZone& zone, Actor& owner, const SkillDef& sk, const ZoneDef& def);
    bool anchorAloft(const Actor& a, const SkillDef& sk, AbilityRun& run) const;
    bool flyOn(Projectile& pr, const Actor& owner, int hit);
    void passLens(Projectile& pr, mm::Vec2 before);
    bool mineTriggered(const AbilityZone& zone, const Actor& owner, const ZoneDef& def) const;
    void dropBombs(AbilityZone& zone, Actor& owner, const SkillDef& sk);
    void deployZone(Actor& a, const SkillDef& sk);
    void placeZone(const Actor& owner, const SkillDef& sk, int slot, int part, mm::Vec3 pos, float yaw, std::vector<AbilityZone>& into);
    // ability_triggers.cpp
    struct EvolvedMoment {
        const SkillDef& def;
        int slot = 0;
        mm::Vec3 where;
        mm::Vec2 direction{0, 1};
        int subject = 0;
        int generation = 0;
        float share = 1;
        float charge = 0;
    };
    struct PendingEffect {
        int owner, slot;
        AbilityId ability;
        AbilityBuild build;
        mm::Vec3 where;
        mm::Vec2 direction;
        int subject, generation;
        float share, charge, fuse;
        int trigger;
        bool meeting;  // only shows that the bodies of a chain have met
    };
    std::vector<PendingEffect> pendingEffects_, dueEffects_;
    void postpone(const Actor& owner, const EvolvedMoment& m, int trigger, float seconds, bool meeting = false);
    void updatePendingEffects(float dt);
    void drawTogether(Actor& owner, const EvolvedMoment& m, int trigger, const std::vector<int>& struck);
    const AbilityZone* conductor(const Actor& owner, mm::Vec3 from, float reach, const std::vector<int>& passed) const;
    void chargeAllies(const Actor& owner, const EvolvedMoment& m, int trigger, const std::vector<mm::Vec3>& nodes);
    void announceMeeting(const Actor& owner, const EvolvedMoment& m, int trigger);
    void openZones(Actor& owner, const EvolvedMoment& m, const AbilityTrigger& t);
    float surgeOn(Actor& a, const SkillDef& sk, int marker);
    bool openPrelude(Actor& a, int slot, int targetId);
    void raise(Actor& owner, TriggerEvent on, const EvolvedMoment& moment);
    void raiseTravel(Actor& owner, const SkillDef& sk, mm::Vec3 from, float before, float after);
    void raiseWarded(Actor& target, int attacker);
    AbilityTrigger withBlocked(Actor& owner, const EvolvedMoment& moment, const AbilityTrigger& t) const;
    void runTrigger(Actor& owner, const EvolvedMoment& moment, int trigger, bool announce, bool due = false);
    void evolvedVolley(Actor& owner, const EvolvedMoment& moment, const AbilityTrigger& t);
    void evolvedChain(Actor& owner, const EvolvedMoment& moment, const AbilityTrigger& t, int trigger);
    void evolvedSupport(Actor& owner, const EvolvedMoment& moment, const AbilityTrigger& t);
    void evolvedHit(Actor& owner, Actor& victim, const EvolvedMoment& moment, const AbilityTrigger& t);
    void repeatThroughNodes(Actor& owner, const EvolvedMoment& moment, const AbilityTrigger& t);
    void rebound(Actor& owner, const Projectile& shot, const SkillDef& sk, int hit);
    const AbilityZone* nodeNear(const Actor& owner, mm::Vec3 pos, float reach) const;
    Actor* nearestEnemy(const Actor& owner, mm::Vec3 pos, float reach, int except);
    void releaseSwarm(Actor& owner, const EvolvedMoment& m, const AbilityTrigger& t);
    void steerHoming(Projectile& shot, float dt);
    void updateZones(float dt);
    void tendChargedField(AbilityZone& zone, Actor& owner, const SkillDef& sk, const ZoneDef& def, float dt);
    void shockAtFence(const AbilityZone& zone, const Actor& owner, const SkillDef& sk);
    void sparkFromBomb(Actor& owner, const SkillDef& sk, int slot, mm::Vec3 at, const Actor& struck);
    void burnBeam(Actor& a, const SkillDef& sk, float dt);
    float openAhead(mm::Vec3 from, mm::Vec2 direction, float reach) const;
    void raisePassives(float dt);
    void fireAlongside(AbilityZone& z, Actor& owner, const SkillDef& sk, const ZoneDef& def);
    void tendLayer(AbilityZone& z, Actor& owner, const SkillDef& sk, const ZoneDef& def, float dt);
    void tendSpotter(AbilityZone& z, Actor& owner, const SkillDef& sk, const ZoneDef& def, float dt);
    void chargedStrike(Actor& attacker, mm::Vec3 stands, const Actor& struck);
    bool collapseField(const Actor& a, int slot);
    void stretchRope(AbilityZone& zone, const Actor& owner);
    void boardRope(Actor& a, const AbilityZone& rope);
    void leaveRope(Actor& a);
    bool rideRope(Actor& a, const PlayerInput& in, float dt);
    void considerRope(const Actor& a, PlayerInput& in) const;
    void announceEcho(const AbilityZone& zone, const Actor& owner, const SkillDef& sk);
    void tickZone(AbilityZone& zone, Actor& owner, const SkillDef& sk);
    void shieldOnce(AbilityZone& zone, Actor& ally, float amount);
    static void drawBreath(Actor& a, const SkillDef& sk);
    void answerStep(Actor& a, float seconds);
    void grantShield(Actor& o, float amount, float seconds);
    void raiseArmor(Actor& a, const SkillDef& sk, int slot);
    void raiseArmored(Actor& bearer, TriggerEvent on, const Actor& subject);
    void beatArmor(Actor& bearer, float dt);
    void layMark(const Actor& by, Actor& victim, const SkillDef& sk, int slot, float seconds);
    void markOrDetonate(const Actor& by, const EvolvedMoment& m, float seconds);
    void setAlight(const Actor& by, Actor& o, const SkillDef& sk, float perSecond, float seconds, bool stokes = true);
    float eatFire(Actor& o);
    void overheat(const Actor& by, Actor& o, const EvolvedMoment& m, const AbilityTrigger& t);
    void addFrost(const Actor& by, Actor& o, int points);
    void freeze(const Actor& by, Actor& o, float seconds, AbilityId from);
    bool breaksIce(const Actor& by, const Actor& o, const SkillDef& sk) const;
    void shatter(int by, Actor& o);
    void updateSplinters(float dt);
    void hurl(const Actor& by, Actor& o, const SkillDef& sk, int slot);
    void updateHurled(float dt);
    void crash(const Crash& c);
    void holdPressure(Actor& a, float blocked) const;
    float releasedPressure(Actor& a, const SkillDef& sk);
    void lessen(const Actor& owner, const EvolvedMoment& m, const AbilityTrigger& t);
    void standTogether(const Actor& owner, const EvolvedMoment& m, const AbilityTrigger& t);
    float shareBurden(int attackerId, mm::Vec3 from, const Actor& ward, float amount);
    static void tickBulwark(Actor& a, float dt);
    void tickFrost(Actor& a, float dt);
    void chill(const Actor& owner, const EvolvedMoment& m, const AbilityTrigger& t);
    void shareArmor(const Actor& owner, const EvolvedMoment& m, float radius);
    void relieve(Actor& owner, const EvolvedMoment& m, const AbilityTrigger& t);
    void shelterAllies(const Actor& guardian, const SkillDef& sk);
    void answerFromArmor(Actor& struck, int attacker);
    void holdStill(const AbilityZone& z, Actor& owner, const ZoneDef& def);
    void breakStillness(AbilityZone& z, Actor& owner, const SkillDef& sk);
    bool gathersInCracks(Actor& target, int attacker, float amount, mm::Vec3 at);
    void releaseCracks(Actor& o, mm::Vec3 from);
    bool heldInStillness(const Projectile& pr) const;
    void harm(int attackerId, mm::Vec3 from, Actor& target, float amount, bool stagger, bool critical);
    void freezeAtEnd(const AbilityZone& z, const Actor& owner, const SkillDef& sk);
    void strikeWithClones(AbilityZone& z, const Actor& owner, const SkillDef& sk);
    void swapWithDecoy(Actor& a, int slot);
    void updateDecoys(float dt);
    void addNotches(const Actor& by, Actor& o, int points, const SkillDef* sk, int slot);
    void addVenom(const Actor& by, Actor& o, int points, const SkillDef& sk, int slot);
    void loseVenom(Actor& o);
    void tickBlade(Actor& a, float dt);
    void spreadOver(const Actor& owner, const EvolvedMoment& m, const AbilityTrigger& t);
    void eruptVenom(Actor& owner, const EvolvedMoment& m, const AbilityTrigger& t);
    static void buildPressure(Actor& a, int points);
    void tickElements(Actor& a, float dt);
    static void gatherWind(Actor& a, float dt);
    void spendWind(Actor& a, const SkillDef& sk, int slot);
    void sever(const Actor& owner, const EvolvedMoment& m, const AbilityTrigger& t);
    void openCuts(Actor& owner, Actor& victim);
    static void growPetals(Actor& a, const EvolvedMoment& m, int count);
    void scatterPetals(Actor& owner, const EvolvedMoment& m, const AbilityTrigger& t);
    float softenedByPetal(Actor& target, int attacker, float amount);
    void tickMarksman(Actor& a, float dt);
    void tickPrey(Actor& a, float dt);
    void gatherPrey(Actor& a, int count);
    float huntPrey(int attackerId, const Actor& target, float amount);
    void tickToxin(Actor& a, float dt);
    void poison(const Actor& owner, const EvolvedMoment& m, const AbilityTrigger& t);
    void tickQuakes(Actor& a);
    void shake(const Actor& owner, const EvolvedMoment& m, const AbilityTrigger& t);
    void setOffShaken(int attackerId, Actor& victim, int slot);
    void burstShaken(Actor& owner, int victim);
    static void loseMarksmanStates(Actor& a);
    void tickBladeElements(Actor& a, float dt);
    void castShade(Actor& owner, const EvolvedMoment& m, const AbilityTrigger& t);
    void shadeFollows(Actor& a, const SkillDef& sk, const EvolvedMoment& m, float amount);
    static void shadeRemembers(Actor& a, float amount);
    void strikeFromShade(Actor& owner, float amount);
    void layThread(Actor& owner, const EvolvedMoment& m, const AbilityTrigger& t);
    void driveAnchor(SkillEffects& fx, ThreadAnchor anchor);
    void walkIntoThreads(Actor& o, float dt);
    void cutByThread(Actor& owner, Actor& victim, const ThreadAnchor& thread, float damage);
    void tightenThreads(Actor& owner, const EvolvedMoment& m, const AbilityTrigger& t);
    void kindle(const Actor& owner, const EvolvedMoment& m, const AbilityTrigger& t);
    static float fireStoked(const Actor& a);
    void loseBladeElements(Actor& o);
    void updateBurntOut(float dt);
    struct Clash {
        int first, second, by;
        float damage;
        int slot, otherSlot;
        mm::Vec3 at;
        float fuse;
        bool rested = false;
    };
    struct Ripple {
        int owner, attacker, victim;
        float amount;
        mm::Vec3 from;
    };
    struct Prick {
        int hero, attacker;
    };
    bool wouldCharge(const Actor& owner, const EvolvedMoment& m) const;
    void polarize(const Actor& owner, const EvolvedMoment& m, const AbilityTrigger& t);
    void drawTogether(Actor& a, Actor& b);
    void pairCharged();
    void resolveClash(const Clash& c);
    void keepRestCharge(const Clash& c);
    void answerClash(const Clash& c, int slot);
    void layCurrent(Actor& owner, const EvolvedMoment& m, const AbilityTrigger& t);
    void feedCurrent(int attackerId, const Actor& target, float amount);
    void updateRipples();
    void endCurrent(int ownerId);
    static void thornsGrow(Actor& a, const EvolvedMoment& m, int count);
    void bristle(Actor& owner, const EvolvedMoment& m, const AbilityTrigger& t);
    void prickBack(Actor& target, int attackerId);
    void updatePricks();
    void tickBulwarkElements(Actor& a, float dt);
    void updateBulwarkElements(float dt);
    void tickRemedyElements(Actor& a, float dt);
    void noteLoss(Actor& target, float lost);
    void endRemedyElements(Actor& target);
    void returnTide(Actor& owner, const EvolvedMoment& m, const AbilityTrigger& t);
    void sowSpore(Actor& owner, const EvolvedMoment& m, const AbilityTrigger& t);
    Actor* freeHost(const Actor& owner, mm::Vec3 at, float reach, int except);
    void tickSpore(Actor& a, float dt);
    void shakeSpore(const Actor& by, Actor& host);
    void loosenSpore(Actor& host, bool mayJump);
    void updateSpores();
    void sproutMushroom(Actor& owner, const Spore& spore, mm::Vec3 at);
    void tendMushroom(AbilityZone& z, Actor& owner, const SkillDef& sk, const ZoneDef& def);
    void catchBreeze(Actor& a, const SkillDef& sk, int slot);
    void ventPressure(Actor& owner, const EvolvedMoment& m, const AbilityTrigger& t);
    void spendGathered(Actor& owner, const EvolvedMoment& m, const AbilityTrigger& t);
    void slowDown(Actor& o, float share);
    void guardThreads(Actor& owner);
    float flankedHarm(const Actor* attacker, const Actor& target, float amount) const;
    float thornsSoften(const Actor& target, float amount) const;
    bool blownAside(Actor& target, int attackerId, float amount);
    void windOfDodge(Actor& a);
    void scareOff(const Actor& owner, Actor& o, const SkillDef& sk);
    bool hopBehind(Actor& a, const Actor& o, mm::Vec3 comingFrom);
    void huntNext(Actor& a, const SkillDef& sk);
    float reapNotches(Actor& a, Actor& o, const SkillDef& sk);
    void updateBladeMoments(float dt);
    struct PendingDecoy {
        Decoy decoy;
        mm::Vec3 at;
        float yaw;
    };
    void standDecoy(const PendingDecoy& p);
    // remedy_sim.cpp
    void flow(BodyFlourish kind, const Actor& by, mm::Vec3 from, mm::Vec3 at, int body);
    void payPrice(Actor& a, const SkillDef& sk);
    void mend(Actor& healer, Actor& target, float amount, const SkillDef& sk);
    void pourLife(Actor& healer, mm::Vec3 from, float life);
    float tearWound(Actor& o);
    void drain(Actor& owner, const EvolvedMoment& m, const AbilityTrigger& t);
    void harvest(Actor& owner, const EvolvedMoment& m, const AbilityTrigger& t);
    void bless(Actor& owner, Actor& o, const EvolvedMoment& m, const AbilityTrigger& t);
    void dazzle(const Actor& owner, Actor& o, float share, float seconds);
    void dazzleAround(const Actor& owner, const EvolvedMoment& m, const AbilityTrigger& t);
    void stealLife(int attacker, const Actor& victim, float lost);
    bool savedByGrace(Actor& target, float amount);
    void updateSavedBodies();
    float carriedAlone(Actor& target, float amount);
    void tickRemedies(Actor& a, float dt);
    void tickNanites(Actor& a, float dt);
    void judge(AbilityZone& z, Actor& owner, const SkillDef& sk);
    Actor* mostWounded(const Actor& owner, mm::Vec3 at, float reach, const std::vector<int>& except);
    void flyMedic(AbilityZone& z, const Actor& owner, const ZoneDef& def, float dt);
    void tickMedic(AbilityZone& z, Actor& owner, const SkillDef& sk);
    void tickCoil(AbilityZone& z, Actor& owner, const SkillDef& sk);
    void queueBlast(Actor& o, float fuse);
    void updateFallenBlasts(float dt);
    void raiseFlight(const Projectile& pr, float before);
    void raiseRing(Actor& owner, const SkillDef& sk, int slot, float reach);
    void riftBlast(AbilityZone& z, Actor& owner, const SkillDef& sk);
    void heatAboveRift(const AbilityZone& z, const Actor& owner, const ZoneDef& def);
    void holdBackAtWalls();
    bool stoppedByZone(const Projectile& pr, mm::Vec2 before) const;
    void answeringStrike(Actor& owner, const EvolvedMoment& moment);
    float roomToSide(Actor& a, const SkillDef& sk, AbilityRun run, float side);
    void tickSkills(Actor& a, float dt);
    void updateProjectiles(float dt);
    float outgoing(const Actor& a) const;
    bool rollsCritical(const Actor* attacker, const Actor& target);
    float healingOf(const Actor& a) const { return partyMember(a) ? healingPowerOf(a) : 1.0f; }
    void launchProjectile(Actor& a, const SkillDef& sk, float scale);
    Projectile abilityShot(const Actor& owner, const SkillDef& sk, int slot, mm::Vec2 direction, float amount) const;
    /** Releases a shot with the further projectiles the ability fans out beside it. */
    static void aimFromAbove(Projectile& shot, const Actor& target);
    void aimOnward(Projectile& shot, const Actor& owner);
    void releaseFan(const Projectile& shot, const SkillDef& sk);
    void guardActor(Actor& o, float guard, float seconds);
    void tauntOnto(Actor& a, Actor& o, float seconds);
    void skillHit(Actor& a, Actor& o, const SkillDef& sk, float amount, mm::Vec2 push, const EvolvedMoment& moment);
    void skillReachAlly(Actor& a, Actor& o, const SkillDef& sk, float scale);
    void projectileHit(Projectile& pr, Actor& hit);
    void shove(Actor& a, mm::Vec2 dir, float dist, float time);
    /** Skill control on an enemy: interrupt + stun, slow, knock-back along `push` (unit). Bosses are immune;
     *  brutes are not moved. Returns true if a wind-up was broken. */
    void flourish(BodyFlourish kind, const Actor& by, const Actor& at);
    bool applyControl(int byId, Actor& o, float stun, float slow, float slowTime, float knockback, mm::Vec2 push);
    void spawnBot(int slot);
    bool partyMember(const Actor& a) const { return a.faction == Faction::Player && a.slot >= 0; }
    static bool heroic(const Actor& a) { return a.rival || a.faction == Faction::Player; }
    /** Hero against hero: equal rights on both sides, no stuns or pushes, and less damage, or it is over in two blows. */
    static bool duels(const Actor& a, const Actor& b) { return a.rival != b.rival && heroic(a) && heroic(b); }
    void engagePack(Actor& a);
    bool busyMove(Actor& a, mm::Vec2& desired, float& maxSpeed, bool& turn) const;
    static void recoverPools(Actor& a, float dt);
    void rise(Actor& p);
    void skydive(Actor& p, const PlayerInput& in, float dt);
    void adoptEquipment();
    void updatePlayer(Actor& p, const PlayerInput& in, float dt);
    /** Combat state, weapon draw/stow, head look-at and animation springs of every actor. */
    void updateStances(float dt);
    // instance
    void updateInstance(float dt, const PlayerInput& in);
    void thinkEnemy(Actor& a, float dt);
    void fight(Actor& a, Actor& target, float dt, float reach);
    void updateTelegraphs(float dt);
    void spawnInstanceActor(EnemyKind kind, mm::Vec2 at, int pack, int look = -1);
    void placePartyAtEntrance();
    float enemyHealthScale() const;
    bool updateWipe(float dt);
    void reviveFallen();
    void thinkInstanceActors(float dt);
    void completeRun();
    void resetEnemy(Actor& a);
    void openChest();
    void wipe();
    void spawnRaidBosses();
    void updateRaid(float dt);
    void openTrashGate();
    void engageEncounter();
    void finishEncounter(int site);
    void updateEncounter(float dt);
    void updateKernwaechter(Actor& boss, float dt);
    void updateDampfladung(Actor& boss, float dt);
    void updateGeistermaschine(int bossId, float dt);
    void updateRadiation(float dt);
    void thinkRaidBoss(Actor& a, float dt);
    void castBossAbility(Actor& a, const Actor& target);
    float raidDamageTaken(const Actor& target) const;
    void castTelegraph(Actor& owner, Telegraph t);
    void startOverload(Actor& boss);
    void endOverload(bool interrupted);
    void fireVolley(Actor& boss);
    void crumbleNextPiece(Actor& boss);
    void destroySegment(int segment);
    void dropFrom(int segment);
    mm::Vec2 nearestFloor(mm::Vec2 from) const;
    void spawnEchoWave(int bossId);
    void resetEncounter(int site);
    void raiseBanner(const char* text);
    void assignRaidJobs();
    void assignCrew(mm::Vec2 spot, int& job);
    bool assignedToJob(int id) const;
    bool raidPositioning(Actor& a, Intent& in);
    bool cleanseGoal(Actor& a, mm::Vec2& goal, float& slack);
    bool escapeSegment(Actor& a, mm::Vec2& move);
    bool leaderWaits() const;
    bool nextObjectiveIsBoss() const;
    mm::Vec2 leaderObjectiveMove(Actor& a);
    mm::Vec2 botMove(Actor& a, mm::Vec2 goal, float slack);
    mm::Vec2 botCourse(Actor& a, mm::Vec2 goal);
    bool stalled(Actor& a, mm::Vec2 goal) const;
    bool ledgeTowards(const Actor& a, mm::Vec2 course, float& top) const;
    bool trapped(Actor& a, const Intent& in) const;
    mm::Vec2 escapeCourse(const Actor& a, mm::Vec2 course) const;
    void leapLedge(Actor& a, Intent& in) const;
    bool targetOnOtherLevel(const Actor& a) const;
    bool edgeAhead(const Actor& a, mm::Vec2 course) const;
    void planWay(Actor& a, mm::Vec2 goal) const;
    void lookForWay(Actor& a) const;
    bool crossGap(Actor& a, Intent& in) const;
    bool catchUp(Actor& a);
    int siteRoom(mm::Vec2 p) const;

    void clearEnemyGroups();
    void updateEnemyGroups(float dt);
    bool enemiesRoamHere() const;
    bool groundStep(mm::Vec2 to, float& floor, float radius) const;
    bool jumpOffLedge(mm::Vec2& at, float& floor, mm::Vec2 direction) const;
    float clearStretch(mm::Vec2 from, float& floor, mm::Vec2 direction, float reach, bool avoidLifts) const;
    float liftDistance(mm::Vec2 at) const;
    void gatherGroupStrength(EnemyGroup& g);
    void marchGroup(EnemyGroup& g, float dt);
    void planLeg(EnemyGroup& g);
    void placeMembers(EnemyGroup& g);
    void retireGroups();
    void scoutForGroup();
    bool settleGroup(mm::Vec2 at, float floor);
    int chooseGroup(mm::Vec2 at);
    void spawnRoamingGroup(int def, mm::Vec2 at, float floor);
    bool wantedByQuest(int enemy) const;
    void enemyFollowGroup(Actor& a, const EnemyDef& def, const EnemyGroup& g, float dt);
    const EnemyGroup* groupOf(const Actor& a) const;
    void clearEvents();
    void updateEvents(float dt);
    void updateDirector(float dt);
    void updateEvent(WorldEvent& e, float dt);
    void updateEscort(WorldEvent& e, float dt);
    void updateCollect(WorldEvent& e, float dt);
    void updateHold(WorldEvent& e, float dt);
    float paceWithin(const WorldEvent& e, mm::Vec2 at, float radius) const;
    std::optional<size_t> workPlaceOf(const WorldEvent& e, const Actor& a) const;
    void advanceWork(WorldEvent& e, size_t item, float seconds);
    void updateWork(WorldEvent& e, float dt);
    void updateDeliver(WorldEvent& e);
    void updateHazard(WorldEvent& e, float dt);
    int easedObjectives(const EventDef& def) const;
    bool eventFits(const EventDef& def, const std::string& place) const;
    bool farFromTrouble(mm::Vec2 at) const;
    bool ordinaryDayAt(const EventDef& def, mm::Vec2 at) const;
    std::vector<SiteChoice> openSites(mm::Vec2 hero) const;
    void restSite(const WorldEvent& e);
    void restoreParts();
    bool outOfZone(const WorldEvent& e) const;
    void overrun(WorldEvent& e);
    int beginEvent(int def, int site, int structure, EncounterZone zone);
    std::optional<MovingEncounterZoneManager> encounterZones() const;
    const DistrictPhaseDef* districtPhase() const;
    void settleEvent(const WorldEvent& e, EventOutcome outcome);
    void contribute(WorldEvent& e, int actor, ContributionKind kind, float points);
    void creditHelpers(const WorldEvent& e, float quality);
    bool helpsAt(const WorldEvent& e, const Actor& a) const;
    void rewardEvent(const WorldEvent& e, EventOutcome outcome);
    void openZone(EncounterZone zone, const DistrictPhaseDef& phase);
    bool startOne(std::vector<SiteChoice> open, bool quiet);
    float secondsUntilBoss(int node) const;
    int activeHeroes() const;
    float stageAmount(const WorldEvent& e) const;
    float stageTimeLimit(const WorldEvent& e) const;
    std::string eventPlace(const WorldEvent& e) const;
    void yieldToColossus();
    void leavePastPhase();
    void updateDistrict(float dt);
    void noticePhase();
    void claimDistrictRewards();
    void updateColossus(const DistrictDef& def, float dt);
    void summonColossus(const DistrictDef& def);
    void dismissColossus(bool defeated);
    void standColossus(const DistrictDef& def, float dt);
    void setOut(const DistrictDef& def);
    void arrive(const DistrictDef& def);
    void march(const DistrictDef& def, float dt);
    void rest(const DistrictDef& def, float dt);
    void leaveWake(const DistrictDef& def, float dt);
    void hoverFeet(const DistrictDef& def, float dt);
    void useRifts();
    mm::Vec2 partGround(size_t part) const;
    void rootPart(size_t part, float dt);
    bool heroesAtColossus(const DistrictDef& def) const;
    mm::Vec2 steady(mm::Vec2 at) const;
    void faceHeroes(const DistrictDef& def, float dt);
    void trample(const DistrictDef& def, float dt);
    float footFloor(mm::Vec2 at) const;
    void plantFeet(const DistrictDef& def);
    void tendFeet(const DistrictDef& def, float dt);
    void swingFoot(const DistrictDef& def, ColossalFoot& foot, float dt);
    void stepWith(const DistrictDef& def, ColossalFoot& foot, mm::Vec2 to, float seconds);
    void stepAsNeeded(const DistrictDef& def);
    void openColossus(const DistrictDef& def);
    void closeColossus(const DistrictDef& def);
    void tendOpening(const DistrictDef& def, float dt);
    void breakAway(const DistrictDef& def);
    std::vector<std::pair<int, int>> trialsAt(const std::string& station) const;
    void beginTrial(const DistrictDef& def);
    void tendTrial(const DistrictDef& def);
    bool trialErrand(Actor& a, Intent& in);
    float stationFloor(const Actor& boss) const;
    void woundThroughFeet();
    void stomp(const DistrictDef& def, const ColossalAttackDef& attack);
    void bombard(const DistrictDef& def, float dt);
    bool followColossus(Actor& a, Intent& in);
    mm::Vec2 pursuitGoal(mm::Vec2 from, mm::Vec2 field) const;
    mm::Vec2 footRest(const ColossalLegsDef& legs, size_t foot) const;
    void removeColossus();
    void removeParts();
    int houseToRaze(const DistrictDef& def, float reach);
    void strikeGroundUnder(const Telegraph& t);
    void wreck(const DistrictDef& def, const Telegraph& t);
    void raze(const DistrictDef& def, const ColossalAttackDef& attack);
    void spokes(const DistrictDef& def, const ColossalAttackDef& attack);
    float towardsHeroes(const DistrictDef& def) const;
    int spawnPart(const DistrictDef& def, int part);
    void tendParts(const DistrictDef& def, float dt);
    void partFell(const DistrictDef& def, int part);
    void tendStage(const DistrictDef& def);
    void tendRitual(const DistrictDef& def, float dt);
    void breakRitual(const DistrictDef& def);
    void tendShards(const DistrictDef& def);
    void scaleColossus(const DistrictDef& def);
    void chooseColossalAttack(const DistrictDef& def, float dt);
    void beginColossalAttack(const DistrictDef& def, int attack);
    void colossalSummons(const DistrictDef& def, const ColossalAttackDef& attack);
    Telegraph colossalTelegraph(const DistrictDef& def, const ColossalAttackDef& attack) const;
    mm::Vec2 colossalAim(const DistrictDef& def, const ColossalAttackDef& attack, int index);
    std::vector<mm::Vec2> heroesNear(mm::Vec2 at, float range) const;
    float colossalDamageTaken(const Actor& target) const;
    bool fromSoldier(int attacker) const;
    void keepOutsideColossus();
    Actor* colossalPrey(const Actor& a);
    bool colossalErrand(Actor& a, Intent& in);
    int errandRunner(mm::Vec2 at) const;
    void watchForDesertion(const DistrictDef& def, bool heroesHere);
    void creditColossalDamage(int attacker, const Actor& target, float amount);
    void playColossal(SkillAnim anim, float windup);
    void nameMove(const std::string& name);
    void strikeStructures(const Telegraph& t);
    bool useDevice(const Actor& a);
    void creditHeroes(ContributionKind kind, float points, float range);
    void cheerJump(const Actor& a);
    void runAway(Actor& a, const EnemyDef& def, float dt);
    bool strikeWhileFleeing(Actor& a, const EnemyDef& def);
    const Actor* nearestPartyMember(mm::Vec2 at) const;
    void spawnWaves(WorldEvent& e);
    void sendRaider(WorldEvent& e, const RaidReserve& raider);
    void pourIn(WorldEvent& e);
    void collapse(Actor& a);
    void spawnWave(WorldEvent& e, const EventWave& wave);
    void trackWaves(WorldEvent& e);
    void disengage(WorldEvent& e);
    void forfeit(WorldEvent& e, bool pays);
    void forfeitBegunEvents();
    void enterStage(WorldEvent& e, int stage);
    void advanceEvent(WorldEvent& e, EventOutcome outcome);
    bool stageWon(const WorldEvent& e) const;
    bool stageLost(const WorldEvent& e) const;
    std::optional<EventHandle> handleOf(const WorldEvent& e, mm::Vec2 at) const;
    bool carriesFor(const WorldEvent& e, int actor) const;
    bool handleEvent(Actor& a);
    void razeAround(mm::Vec2 at, float radius);
    void creditRaider(const Actor& raider);
    bool siteBusy(mm::Vec2 at) const;
    float nearestPlayerDistance(mm::Vec2 at) const;
    int partyMembersNear(mm::Vec2 at, float radius) const;
    mm::Vec2 raidGoal(const WorldEvent& e, int member) const;
    mm::Vec2 raidCourse(Actor& a, float dt);
    void raidObjective(Actor& a, const EnemyDef& def, float dt);
    void leaveTrace(const WorldEvent& e, EventOutcome outcome);
    std::vector<mm::Vec2> traceSpots(mm::Vec2 at) const;
    std::vector<int> occupantsOf(int def) const;
    std::vector<mm::Vec2> labourPosts(mm::Vec2 at) const;
    void occupy(EventTrace& trace);
    void overseeLabour(Actor& a, const EnemyDef& def, float dt);
    int occupierOf(int def) const;
    void freePlace(EventTrace& trace);
    std::string newsOf(const EventTrace& trace) const;
    bool keptClear(mm::Vec2 at) const;
    void blessHeroes(const EventTrace& trace, float dt);
    void plagueWalkers(const EventTrace& trace);
    void manCamp(EventTrace& trace);
    void dismissCamp(EventTrace& trace);
    bool holdsCamp(EventTrace& trace);
    void updateTraces(float dt);
    std::vector<int> warbandOf(const EventWave& wave, int raiders, int waveNumber) const;
    void updateEnemyWorld(float dt);
    // ally_sim.cpp
    void updateAllies(float dt);
    void musterForEvents();
    void musterForTitan();
    int musterSquad(AllySquad squad, const AllyRoster& roster);
    int spawnAlly(int unit, const AllySquad& squad, int anchor, float strength);
    const EnemyDef* localCommon() const;
    float partyMight(mm::Vec2 at) const;
    bool allyApproach(AllySquad& squad) const;
    mm::Vec2 allyFocus(const AllySquad& squad) const;
    int allyCheckpoint() const;
    AllySquad* squadOf(int id);
    void tendSquad(AllySquad& squad, float dt);
    void settleSquad(int event, bool won);
    void tendAlly(Actor& a, float dt);
    void tendAllyMode(Actor& a, const AllySquad& squad, float dt);
    void enterAllyMode(Actor& a, AllyMode mode);
    void takePost(Actor& a);
    void walkAlly(Actor& a, mm::Vec2 goal, float speed, float dt);
    mm::Vec2 allyPost(const Actor& a, const AllySquad& squad) const;
    bool allyMayStand(mm::Vec2 at, float floor) const;
    bool openBetween(mm::Vec2 from, mm::Vec2 to, float floor) const;
    bool chooseAllyCast(Actor& a, const AllySquad& squad);
    int allyTarget(const Actor& a, const AllySquad& squad, const AllyAbility& ability, float reach) const;
    int allyFoe(const Actor& a, const AllySquad& squad, const AllyAbility& ability, float reach) const;
    int allyFriend(const Actor& a, const AllyAbility& ability) const;
    int relievedHero(const Actor& a, const AllyAbility& ability) const;
    int easedPool(const Actor& a, const AllyAbility& ability) const;
    int latchedTrap(const Actor& a, const AllyAbility& ability) const;
    bool offersOpening(const Actor& foe, const AllySquad& squad, const AllyMarkDef& mark) const;
    bool openingRipe(const Actor& foe, const AllyMarkDef& mark, mm::Vec2 from) const;
    bool claimedByAlly(const Actor& by, int target) const;
    bool foePresses(const Actor& a, float range) const;
    void beginAllyCast(Actor& a, int ability, int target);
    void driveAllyCast(Actor& a, float dt);
    void releaseAllyCast(Actor& a, const AllyAbility& ability);
    void allyHits(Actor& a, const AllyAbility& ability, Actor& foe);
    void layMark(Actor& foe, const Actor& by, int ability);
    void layMarks(Actor& a, const AllyAbility& ability);
    void aidFriend(const Actor& a, const AllyAbility& ability, Actor& target);
    void relieveHeroes(const Actor& a, const AllyAbility& ability);
    float useMark(const Actor& attacker, Actor& target, mm::Vec2 from);
    float allyBooked(const Actor* attacker, const Actor& target, float amount);
    float allyDamageTaken(const Actor* attacker) const;
    void allyFell(const Actor& a);
    void tendMarks(float dt);
    void barkAlly(Actor& a, AllySquad& squad, int line, bool urgent);
    static void soothe(Actor& target, ReliefFrom from, float share, float seconds);
    bool underWater(const Actor& a) const;
    bool onDryLand(const Actor& a) const;
    void washAshore(float dt);
    bool wallBetween(mm::Vec3 from, mm::Vec3 to) const;
    void separateActors();
    void keepOutOfWalls();
    void spawnPending();
    void thinkRoamingEnemy(Actor& a, float dt);
    void holdStill(Actor& a, float dt);
    void enemyGoHome(Actor& a, const EnemyDef& def, float dt);
    void enemyPatrol(Actor& a, const EnemyDef& def, float dt);
    void enemyFight(Actor& a, const EnemyDef& def, Actor& target, float dt);
    void enemyNotices(Actor& a, const EnemyDef& def, const Actor& target);
    void callAllies(const Actor& a, float radius, const Actor& target);
    bool ambushSprung(const Actor& a, const EnemyDef& def);
    void emerge(Actor& a);
    void clearRoamers();
    std::optional<mm::Vec2> arrivalNear(mm::Vec2 hero);
    void returnToTrial(Actor& a);
    std::vector<int> hordeKinds(bool elite) const;
    void sendHorde(mm::Vec2 hero);
    void driveOn(Actor& foe, mm::Vec2 hero);
    void updateTrial(float dt);
    void braceForParty(Actor& a, const EnemyDef& def);
    void restoreEnemy(Actor& a);
    void advancePhase(Actor& a, const EnemyDef& def);
    int chooseEnemyAbility(const Actor& a, const EnemyDef& def, float distance) const;
    void beginEnemyAbility(Actor& a, const EnemyDef& def, int index, mm::Vec2 at);
    void driveEnemyAbility(Actor& a, const EnemyDef& def, float dt);
    void releaseEnemyAbility(Actor& a, const EnemyDef& def, const EnemyAbility& ability);
    void cancelEnemyAbility(Actor& a);
    void telegraphAbility(Actor& a, const EnemyDef& def, const EnemyAbility& ability, float windup);
    Telegraph enemyTelegraph(const Actor& a, const EnemyDef& def, const EnemyAbility& ability, mm::Vec2 centre, float windup) const;
    void throwDown(const Actor& a, const EnemyAbility& ability, mm::Vec3 muzzle, Telegraph& t) const;
    int summonTarget(const Telegraph& t) const;
    void enemyStrike(Actor& a, const EnemyDef& def, const EnemyAbility& ability);
    void enemyThrow(Actor& a, const EnemyDef& def, const EnemyAbility& ability);
    void plantTraps(Actor& a, const EnemyDef& def, const EnemyAbility& ability);
    void rallyAllies(Actor& a, const EnemyAbility& ability);
    void updateTraps(float dt);
    void spillPool(const Telegraph& t);
    void addPool(const Actor& owner, const EnemyPoolSpec& spec, mm::Vec2 at);
    void updatePools(float dt);
    void mendAllies(Actor& a, const EnemyAbility& ability);
    bool allyNeedsMending(const Actor& a, const EnemyAbility& ability) const;
    void regenerateEnemy(Actor& a, const EnemyDef& def, float dt);
    void afflict(Actor& target, float slow, float slowTime, float knockback, mm::Vec2 from);
    bool enemyFlinches(Actor& target, float amount);
    EnemyCurse curseOf(const Actor& caster, const EnemyCurse& spec) const;
    void layCurse(Actor& target, const EnemyCurse& curse, int by);
    void tendCurse(Actor& a, float dt);
    void liftCursesBy(int caster);
    void raiseBarrier(Actor& a, float amount, float seconds);
    void wardCaster(Actor& a, const EnemyAbility& ability, float windup);
    float barrierAbsorbs(Actor& target, float amount, int attackerId, mm::Vec3 at);
    void breakBarrier(Actor& target, int attackerId);
    bool stanceAllows(const Actor& a, const EnemyDef& def, const EnemyAbility& ability) const;
    void tendFlight(Actor& a, float dt);
    void planFlight(Actor& a, const EnemyDef& def, float dt);
    void moveFlight(Actor& a, const EnemyDef& def, float dt);
    void jarFlight(Actor& target, float amount, int attackerId);
    void crash(Actor& a, const EnemyDef& def, int attackerId);
    void vault(Actor& a, const EnemyAbility& ability);
    void rememberMoment(Actor& a, const EnemyDef& def, float dt);
    bool worthRewinding(const Actor& a) const;
    mm::Vec2 blinkGoal(const Actor& a, const EnemyAbility& ability, mm::Vec2 aim) const;
    mm::Vec2 arrivalOf(const Actor& a, const EnemyAbility& ability, mm::Vec2 aim) const;
    void appearAt(Actor& a, mm::Vec3 at);
    void blink(Actor& a);
    void rewind(Actor& a, const EnemyAbility& ability);
    void echoTelegraphs(const EnemyAbility& ability, size_t first);
    void stallHero(Actor& hero, float share);
    float climbTowards(const Actor* target, mm::Vec3 from, bool shooterAloft = false) const;
    float burnSteam(Actor& p, const PlayerInput& in, float dt);
    float roomAbove(const Actor& a, float floor) const;
    void settleInAir(Actor& p, float fromY, float boostAccel, float dt);
    bool canSee(const Actor& from, const Actor& to) const;
    const Actor* airborneMark(const Actor& a) const;
    void lookDown(Actor& a, float dt);
    bool swoop(Actor& a, float reachDown, float dt);
    bool swoopWithAbility(Actor& a, float dt);
    float climbOfView(const Actor& a) const;
    int helpersNear(const Actor& a, int def, float radius) const;
    void tendBarrier(Actor& a, const EnemyDef& def, float dt);
    float enemyDamageTaken(Actor& target, mm::Vec2 from);
    bool armourTurns(const Actor& target, mm::Vec2 from) const;
    void tendHeat(Actor& a, const EnemyDef& def, float dt);
    void overheat(Actor& a, const EnemyDef& def);
    void coolDown(Actor& a, const EnemyDef& def);
    void enemyDefeated(Actor& target);
    void creditDefeat(int enemy, bool pays = true);
    void rollLoot(const LootTable& table);
    void gainItem(int item, int count);
    void updateQuests();
    void advanceQuest(int quest, int amount);
    void announce(const std::string& text);
    struct GroupScout {
        mm::Vec2 at, heading;
        float floor = 0;
        int legs = 0;
        bool walking = false;
    };
    struct PendingSpawn {
        int def = 0;
        mm::Vec2 at;
        int target = 0;
        bool fromPod = false;
        int theme = -1;
    };
    const AllyCatalog* allies_ = nullptr;
    std::vector<AllySquad> squads_;
    std::vector<AllyCue> allyCues_;
    int nextSquad_ = 1;
    int titanCheckpoint_ = -1;
    const EnemyCatalog* enemies_ = nullptr;
    std::vector<EnemyGroup> enemyGroups_;
    std::vector<float> groupReadyAt_, factionReadyAt_;
    std::vector<double> groupWeights_;
    GroupScout scout_;
    int nextGroup_ = 1;
    const EventCatalog* eventDefs_ = nullptr;
    std::vector<WorldEvent> worldEvents_;
    std::vector<EventTrace> traces_;
    int nextTrace_ = 1;
    HordeTrial trial_;
    FightRules fightRules_;
    float sinceWindup_ = 1e3f;
    bool mayWindUp() const;
    WorldStateOutfitController outfitState_;
    std::map<std::pair<int, int>, float> siteRestUntil_;
    std::vector<float> eventRestUntil_;
    std::vector<Impact> impacts_;
    DistrictWorld* districts_ = nullptr;
    ColossalFight colossus_;
    DistrictPhase seenPhase_ = DistrictPhase::Count;
    std::optional<RewardSummary> districtReward_;
    std::string aftermathText_;
    float aftermathDelay_ = 0;
    int lastEventDef_ = -1, earlierEventDef_ = -1;
    mm::Rng eventRng_{0};
    int nextEvent_ = 1;
    float directorTimer_ = 0;
    std::array<float, size_t(EncounterZone::Count)> zoneTimer_{};
    EventChainManager eventChain_;
    float heroIdle_ = 0;
    std::vector<PendingSpawn> pendingSpawns_;
    std::vector<EnemyTrap> traps_;
    std::vector<EnemyPool> pools_;
    std::vector<RewardNotice> notices_;
    std::vector<mm::Vec2> enemyPoints_;
    std::vector<int> enemyIds_;
    std::unique_ptr<SpatialHash> enemyHash_;
    HeroProgress progress_;
    bool heroUnharmed_ = false;
    EquipmentManager equipment_;
    LegendaryLoot districtLoot_;
    std::vector<Projectile> bornProjectiles_;  // released by evolved effects while the projectiles are being moved
    std::vector<AbilityZone> bornZones_;
    struct FallenMark {
        int victim, by, slot;
        AbilityId ability;
        AbilityBuild build;
        mm::Vec3 at;
        float fuse;
    };
    std::vector<FallenMark> fallenMarks_, burstingMarks_;
    std::vector<LooseSpore> looseSpores_, settlingSpores_;
    struct Splinter {
        int victim, by;
        mm::Vec3 at;
        float fuse;
    };
    std::vector<Splinter> splinters_, flyingSplinters_;
    std::vector<Crash> crashes_;
    std::vector<Clash> clashes_, ringingClashes_;
    std::vector<Ripple> ripples_, flowingRipples_;
    std::vector<Prick> pricks_, stinging_;
    std::vector<int> undertows_;
    std::vector<PendingDecoy> pendingDecoys_;
    struct SavedBody {
        int body, by, slot;
        AbilityId ability;
        AbilityBuild build;
    };
    std::vector<SavedBody> savedBodies_, answeredSaves_;
    struct BladeMoment {
        TriggerEvent on;
        FallenMark body;
        float strength;
    };
    std::vector<BladeMoment> bladeMoments_, dueBladeMoments_;
    struct BurntBody {
        int victim = 0, by = 0, slot = 0;
        AbilityId from = AbilityId::None;
        AbilityBuild build;
        mm::Vec3 at;
        float fuse = 0;
    };
    std::vector<BurntBody> burntBodies_, dueBurntBodies_;
    struct FallenBlast {
        FallenMark body;
        float damage, share;
    };
    std::vector<FallenBlast> fallenBlasts_, burstingBlasts_;
    void burstMark(const Actor& victim, float fuse);
    void updateFallenMarks(float dt);
    std::string announcement_;
    float announcementTime_ = 0;
    float scoutTimer_ = 0;
    int nextTrap_ = 1;

    const mm::Heightfield& hf_;
    Ground ground_;
    const DungeonLayout* dungeon_ = nullptr;
    const CityPlan* city_ = nullptr;
    const mm::MeshCollisionBvh* authoredCol_ = nullptr;
    DoorSystem* doors_ = nullptr;
    const MapPlan* map_ = nullptr;
    std::unique_ptr<StreetWalker> walker_;
    void updateWalker(float dt);
    void pushActorsOutOfWalker();
    ColliderQuery colliders_;
    mm::Rng rng_;
    mm::Rng critRng_;
    bool criticalHits_ = true;
    std::vector<Actor> actors_;
    std::vector<CombatEvent> events_;
    std::vector<mm::Collider> scratch_;
    // dungeon room graph (setDungeon): per room its neighbours and the doorway point into them
    struct RoomLink {
        int room;
        mm::Vec2 door;
    };
    std::vector<std::vector<RoomLink>> roomLinks_;
    std::vector<int> roomPrev_, roomQueue_;
    std::vector<int> segmentSeen_, segmentQueue_;
    std::vector<Telegraph> telegraphs_;
    std::vector<Projectile> projectiles_;
    std::vector<AbilityZone> zones_;
    float passivesIn_ = 0;
    int nextZone_ = 1;
    bool predicting_ = false;
    Party party_;
    InstanceRun run_;
    float gear_ = 1.0f;
    struct CrowdedBody {
        mm::Vec2 at;
        float scale = 1;
        bool solid = false;
        bool ally = false, hero = false;
    };
    std::vector<CrowdedBody> crowding_;
    int nextId_ = 1;
    uint32_t seed_ = 0;
    float time_ = 0, spawnTimer_ = 0;
};

}  // namespace game
