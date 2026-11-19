#pragma once
// Shared building blocks of the procedural animation (no GPU, no allocation, deterministic): eased
// keyframe tracks, species movement styles, the per-weapon animation profile table, the stride
// relation shared by sim and animator, and the idle layer (breathing, weight shift, look-around,
// combat stance, occasional idle variants) used by combatants (character.cpp) and townsfolk (npc_anim.cpp).
#include <cstdint>
#include <initializer_list>

#include "game/content/appearance.hpp"  // Species, Weapon

namespace game {

// ---------------------------------------------------------------------------- curves

/** Easing of one keyframe segment. Out = fast start (strikes), In = slow start (heavy wind-ups). */
enum class Ease : uint8_t { Smooth, Out, In, Linear };
float ease(Ease e, float t);
/** Smoothstep from a to b. */
float smoothRange(float a, float b, float x);
/** 0 -> 1 -> 0 bump: rises over [a, b], falls over [c, d]. */
float bump(float a, float b, float c, float d, float x);

struct Key {
    float t, v;
    Ease ease = Ease::Smooth;  // easing of the segment that ends at this key
};
/** Piecewise eased keyframe track over normalised time (held before the first / after the last key). */
float track(float t, std::initializer_list<Key> keys);

// ---------------------------------------------------------------------------- species

/** How a species moves: multipliers and flavour amplitudes (Human = 1 / 0). */
struct SpeciesStyle {
    float hunch;       // extra forward spine pitch (rad); the neck lifts the head back up
    float sway;        // organic secondary motion (hip sway, counter-rotation, breathing)
    float armSwing;    // arm swing amplitude
    float bounce;      // vertical bob of the gait
    float lookPeriod;  // s between idle glances
    float lookSnap;    // share of a glance spent turning the head (small = snappy, servo-like)
    float jitter;      // servo jitter (rad, automatons)
    float twitch;      // steam twitches (automaton) / sniffs and ear flicks (ratfolk)
};
const SpeciesStyle& speciesStyle(Species s);

// ---------------------------------------------------------------------------- weapons

/** Where the weapon rests in the hand when drawn and not swinging. */
enum class WeaponRest : uint8_t {
    Guard,       // blade up in front (sabre)
    LowHang,     // held low and outward (cleavers)
    TwoHandLow,  // both hands on a haft, head low (hammer)
    Upright,     // staff held upright in one hand, the owner leans on it at rest (lantern staff)
    Shouldered,  // long gun: both hands, stock at the shoulder (rifle)
};

/** Right arm + torso pose (rad) of a draw / stow: reach to the holster, or the arc swept while pulling. */
struct ArmReach {
    float rFwd = 0, rOut = 0, rElbow = 0, chestYaw = 0, spinePitch = 0;
};

/**
 * Animation profile of a weapon type: one row per game::Weapon (data table in anim_layers.cpp; a new
 * weapon type = one row). Only visuals: attack windows and damage frames stay in world_sim.
 */
struct WeaponAnimProfile {
    const char* name;
    float heaviness;   // 0 light and snappy (sabre) .. 1 very heavy (two-handed hammer)
    bool twoHanded;    // the off hand grips the haft when drawn
    uint8_t holster;   // StowReach (1 hip, 2 back, 3 lower back) if the model does not say
    float reach;       // m, visual length (arm extension in swings)
    float drawTime;    // s for a calm draw / stow (attacks draw faster, see world_sim)
    WeaponRest rest;
    float guardFwd, guardOut, guardElbow;  // right arm in the ready stance
    ArmReach grab;  // the hand on the holster grip at weaponDrawn 0.5 (the weapon changes socket there)
    ArmReach arc;   // swept through while pulling out / pushing back
    float offGrip = -0.16f;  // two-handed: off-hand grip along the weapon from the main hand (m, - = below it)
};
/** Profile of a Weapon id (unknown ids fall back to the unarmed row). */
const WeaponAnimProfile& weaponAnimProfile(uint8_t weapon);
/** The off hand closes on the haft of a two-handed weapon only when it carries nothing itself: a shield arm keeps its
 * guard and the weapon is swung one-handed (the Bollwerk's steam hammer behind the tower shield). */
inline bool gripsWithBothHands(const WeaponAnimProfile& wp, uint8_t offhand) { return wp.twoHanded && offhand == 0; }
int weaponAnimProfileCount();
/** Development aid for the grab-pose fitting tool (test "Werkzeug: Griffposen ..."): replaces a row's grab pose in
 * place. Not for game code (the table is otherwise constant). */
void overrideGrabPose(uint8_t weapon, const ArmReach& grab);
/** First profile stowed at `holster` (StowReach); the unarmed row if none is. */
const WeaponAnimProfile& holsterProfile(uint8_t holster);
/** The steam rifle's row (= weaponAnimProfile(Weapon::Rifle)); the Schuetze's aim pose reads it by attack style. */
extern const WeaponAnimProfile& RIFLE_PROFILE;

/** Animation profile of the off-hand item (one row per game::Offhand): shield, second blade, ... */
struct OffhandAnimProfile {
    const char* name;
    float bulk;                            // adds to the weapon's heaviness (a tower shield makes a light sabre heavy)
    float guardFwd, guardOut, guardElbow;  // left arm in the ready stance (rig convention as the right arm, out = +)
    float holdInSwing;                     // 0..1: the left arm keeps its guard during swings (a shield stays up)
    bool dual;                             // a second blade: swings alternate hands (Attack2 is the mirrored strike)
    bool mainLow;                          // the main weapon is held low to the side (behind a shield)
    ArmReach grab;                         // left arm on the holster grip at weaponDrawn 0.5 (rFwd/rOut/rElbow = left arm)
};
const OffhandAnimProfile& offhandAnimProfile(uint8_t offhand);
int offhandAnimProfileCount();
/** Development aid for the grab-pose fitting tool, as overrideGrabPose. */
void overrideOffhandGrab(uint8_t offhand, const ArmReach& grab);
/** Heaviness of the whole loadout (weapon + off hand), 0..1. */
float loadoutHeaviness(uint8_t weapon, uint8_t offhand);

// ---------------------------------------------------------------------------- gait

/** Distance per step (half a stride cycle) of a combatant at `speed` m/s; `heavy` (0..1: heavy weapon in hand)
 * makes the steps longer and the cadence slower. WorldSim advances walkPhase with it and the animator plants the
 * feet with the same value, so the feet do not slide: change both together. */
float actorStepLength(float speed, float heavy = 0);
/** Share of the stride cycle a foot is on the ground: 0.6 walking, ~0.35 running (flight phase). */
float actorStanceFraction(float speed, float heavy = 0);
/** How far a planted foot travels backwards relative to the body during its stance (m). */
inline float actorStanceTravel(float speed, float heavy = 0) {
    return 2.0f * actorStepLength(speed, heavy) * actorStanceFraction(speed, heavy);
}

// ---------------------------------------------------------------------------- idle

enum class IdleVariant : uint8_t { None, Stretch, CheckWeapon, CrackNeck, AdjustGear, ShiftFeet, Count };
const char* idleVariantName(IdleVariant v);
float idleVariantDuration(IdleVariant v);

struct IdleSlot {
    IdleVariant variant = IdleVariant::None;
    float u = 0;    // normalised time inside the variant [0, 1]
    int index = 0;  // schedule slot (stable while the variant plays)
};
/** First variant after this many seconds of standing still (3..6 s, per seed). */
float idleFirstDelay(uint32_t seed);
/**
 * The idle variant playing after `stillClock` seconds of standing still: a pure O(1) function of the seed
 * (actors desync), never the same variant twice in a row, one variant per slot of 7..12 s (per seed).
 */
IdleSlot idleVariantAt(uint32_t seed, float stillClock);

/** Additive pose offsets of the idle layer (rig space: radians, metres; arms as in character.cpp). */
struct IdlePose {
    float spinePitch = 0, spineRoll = 0, chestYaw = 0;
    float headYaw = 0, headPitch = 0, headRoll = 0;
    float lFwd = 0, lOut = 0, lElbow = 0, rFwd = 0, rOut = 0, rElbow = 0;
    float shoulderDrop = 0;           // + = both shoulders sag, - = shrug
    float crouch = 0;                 // pelvis drop (m, + = lower)
    float hipShift = 0, hipRoll = 0;  // weight shift sideways (m, + = left) and pelvis roll
    float footFwd[2] = {0, 0}, footSide[2] = {0, 0}, footLift[2] = {0, 0};  // [0] left, [1] right (m)
};

struct IdleInput {
    uint32_t seed = 0;
    Species species = Species::Human;
    float time = 0;        // continuous clock (breathing, glances, twitches)
    float stillClock = 0;  // seconds of standing still (variant schedule)
    float weight = 1;      // 0 moving .. 1 standing (fades the whole layer)
    float combat = 0;      // 0 relaxed .. 1 combat-ready stance (no variants, no wandering gaze)
    float heavy = 0;       // heaviness of the weapon in hand (wider, lower stance)
    bool variants = true;  // occasional idle variants allowed
    bool look = true;      // idle glances allowed (off while something else steers the head)
};
/** Evaluates the idle layer (cheap: a few dozen sin/cos and hashes, no allocation). */
IdlePose idleLayer(const IdleInput& in);

}  // namespace game
