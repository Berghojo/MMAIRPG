#pragma once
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

/** Displacement of the body: covers `distance` metres between `start` and `end` seconds on a trapezoid speed curve. */
struct MotionDef {
    MotionMode mode = MotionMode::Lunge;
    float distance = 1;
    float start = 0.1f, end = 0.3f;
    float accelerate = 0.2f, decelerate = 0.4f;  // shares of the travel time spent speeding up and slowing down
    float skew = 0;                              // radians off the aim, to the chosen side (diagonal steps)
    float bend = 0;                              // Curve: radians the path turns over its length
    float height = 0;                            // Leap: metres at the top
    bool throughBodies = false;                  // passes enemies instead of stopping in front of them
};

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
};
constexpr size_t MAX_ABILITY_MARKERS = 12;

struct CancelRules {
    float dodgeFrom = 0;         // seconds from which a dodge may break the ability (before the first effect it is refunded)
    float chainFrom = 0.3f;      // the next ability, attack or jump may start
    float moveFrom = 0.3f;       // locomotion takes the legs back
    bool interruptible = false;  // a heavy blow during the anticipation breaks it
};

enum class ZoneKind : uint8_t { None, Drone, Field, Beacon, Ward, Aura };

struct ZoneDef {
    ZoneKind kind = ZoneKind::None;
    float life = 0, radius = 0, tick = 0.5f;
    float heal = 0, damage = 0;  // per tick
    float slow = 0, guard = 0;
    bool follows = false;        // stays with its caster
    bool atStart = false;        // left behind where the ability began
    float ahead = 0;             // metres in front of the caster
};

struct SkillDef {
    AbilityId id = AbilityId::None;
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
    float cost = 0;  // Aether
    float gain = 0;  // Aether returned by the first enemy or ally each use reaches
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

/** The definition behind an id (a neutral one for None). */
const SkillDef& abilityDef(AbilityId id);

}  // namespace game
