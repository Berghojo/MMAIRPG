#pragma once
#include <array>
#include <vector>

#include "engine/anim/skeleton.hpp"
#include "engine/terrain/heightfield.hpp"
#include "game/sim/anim_layers.hpp"
#include "game/sim/enemy_anim.hpp"
#include "game/sim/classes.hpp"  // AttackStyle (SIM -> ANIM)
#include "game/sim/dungeon.hpp"
#include "game/sim/loose_body.hpp"

namespace game {

struct HumanoidRig {
    mm::Skeleton skel;
    int pelvis, spine, chest, neck, head;
    std::array<int, 2> shoulder, upperArm, foreArm, hand, thigh, shin, foot;
    float thighLen = 0.44f, shinLen = 0.43f, hipHeight = 0.95f;
};
const HumanoidRig& humanoidRig();
const mm::Skeleton& extendedHumanoidSkeleton();
int humanoidBoneIndexByName(const std::string& name);

enum class Action { None, Attack1, Attack2, Attack3, Dodge, Hit, Death, Cast, Skill };

/**
 * Secondary-motion state of the procedural animation (springs), advanced by stepAnimation() once per
 * sim step: deterministic from the sim state, cheap (a few dozen floats per actor).
 */
/** Hips, feet and turn of a blow that draws a figure with the whole body. */
enum LowerPart { LOW_DROP, LOW_LUNGE, LOW_SIDE, LOW_PITCH, LOW_SPIN, LOW_HOP, LOW_HEAD, LOW_TUMBLE, LOW_WRIST, LOW_FOOT_FWD = LOW_WRIST + 2, LOW_FOOT_SIDE = LOW_FOOT_FWD + 2, LOW_FOOT_LIFT = LOW_FOOT_SIDE + 2, LOW_FOOT_PITCH = LOW_FOOT_LIFT + 2, LOWER_PARTS = LOW_FOOT_PITCH + 2 };
using LowerBody = std::array<float, LOWER_PARTS>;

struct AnimDynamics {
    static constexpr int POSE = 11;   // springed upper-body parameters (see character.cpp)
    bool init = false;
    std::array<float, POSE> pose{}, poseVel{};
    mm::Vec2 lean, leanVel;           // x: roll into turns, y: pitch into acceleration (+ = forward)
    mm::Vec2 lastVel;
    float lastYaw = 0;
    float land = 0, landVel = 0;      // landing compression (pelvis drop, m)
    bool wasAirborne = false;
    float lastVertVel = 0;
    float look = 0;                   // head look-at weight
    float tuck = 0;                   // airborne leg tuck, held after landing while the air pose fades out
    float airW = 0, airWVel = 0;      // 0 feet on the ground (IK) .. 1 airborne leg pose: no pop at take-off / landing
    float flightW = 0, flightWVel = 0;  // 0 jump / fall pose .. 1 steam boost flight pose (springs: no pop at ignition / cut-out)
    float airtime = 0;                // seconds of the running flight
    float flightClock = 0;            // leg paddling phase of the hover
    float diveW = 0, diveWVel = 0;    // 0 .. 1 skydive pose; fades slower than flightW rises: the body swings upright under the jet
    float idleW = 0;                 // 0 moving / acting .. 1 standing still (fades the idle layer in and out)
    float stillClock = 0;             // seconds standing still: idle variant schedule (keeps running while fading out)
    mm::Vec2 gaitDir{0, 1};          // local movement direction of the stride (+Y forward), eased the same way
    float dashW = 0, dashWVel = 0;    // dash legs / lean / sink weight: springs out when a dash is cut (attack, new dash)
    float dashT = 0;                  // normalised time of the last dash (held after it ends)
    mm::Vec2 dashDir{0, 1};           // its local direction (x right, y forward)
    std::array<mm::Vec4, 2> dashFoot{}, dashFootVel{};  // dash foot targets (x, z, lift, pitch; rig space), springed:
                                                       // a chained dash in another direction re-plants the feet smoothly
    std::array<float, 2> dashSupport{1, 1};             // planted weight of each foot in the dash
    mm::Vec2 dashLean, dashLeanVel;                     // x: roll (+ = towards +X), y: pitch (+ = forward)
    float gaitSpeed = 0;              // ground speed driving the gait shape: eased, held through a dash burst
    float stride = 0, strideVel = 0;  // stance travel (m) eased in on start-up: feet never pop to full stride
    float aim = 0, aimVel = 0;
    float scope = 0, scopeVel = 0;
    float aimClock = 0;
    float grip = 0, gripVel = 0;
    Action lastAction = Action::None;
    uint8_t lastAttackStep = 0;
    AbilityId lastAbility = AbilityId::None;
    SkillAnim lastSkillAnim = SkillAnim::None;
    std::array<float, POSE> inertOff{}, inertVel{};
    float inertTime = 1.0f, inertDur = 0.18f;
    float peakSpeed = 0.0f;
    float stopTime = 1.0f, stopDur = 0.28f;
    int stopLead = 0;
    mm::Vec2 stopDir{0, 1};
    float pivotTime = 1.0f, pivotDur = 0.26f;
    float pivotSign = 0.0f;
    float hitPitch = 0, hitPitchVel = 0;
    float hitRoll = 0, hitRollVel = 0;
    float hitYaw = 0, hitYawVel = 0;
    float hitHeadPitch = 0, hitHeadPitchVel = 0;
    float hitHeadYaw = 0, hitHeadYawVel = 0;
    float stumbleTime = 1.0f, stumbleDur = 0.34f;
    int stumbleSide = 0;
    mm::Vec2 stumbleOffset{0, 0};
    float pelvisTwist = 0.0f, pelvisTwistVel = 0.0f;
    float breathPhase = 0.0f;
    float momentumSmooth = 0.0f;
    static constexpr int RAGDOLL_NODES = 15;
    bool ragdollActive = false;
    float ragdollTime = 0.0f;
    std::array<mm::Vec3, RAGDOLL_NODES> ragdollPos{};
    std::array<mm::Vec3, RAGDOLL_NODES> ragdollPrev{};
    struct ClipSlot {
        int clip = -1;
        float time = 0, rate = 1;
        bool mirror = false, additive = false;
    };
    ClipSlot clipCur, clipPrev;
    int transClip = -1;
    float transTime = 0.0f;
    float swingAmp = 1.0f;
    float clipFade = 1.0f, clipFadeDur = 0.1f;
    float clipTorsoW = 0.0f, clipTorsoWVel = 0.0f;
    std::array<float, 2> clipArmW{}, clipArmWVel{};
    float airClock = 0.0f, landClock = 10.0f, landFall = 0.0f;
    FollowThrough follow;
    LowerBody blowShown, blowLeft;   // hips and feet of the last blow, and what is left of them after it was cut short
    float blowLeftTime = 1.0f;
    float figureW = 0, bashW = 0, guardW = 1, freeW = 0;   // eased, so that a chained blow or a dash never cuts hard
};

struct EnemyClip;

/** Everything the animator needs to know about a character this frame. */
struct CharacterState {
    mm::Vec3 pos;
    float yaw = 0;          // facing (0 = +Z)
    mm::Vec2 velocity;      // horizontal m/s
    float walkPhase = 0;    // stride cycle [0,1)
    Action action = Action::None;
    float actionTime = 0;   // seconds since the action started
    bool airborne = false;  // jumping or falling (feet off the ground, no foot IK)
    float vertVel = 0;      // vertical m/s while airborne (+ = up)
    float aimDown = 0;      // SIM -> ANIM: radians weapon and gaze point down at an enemy below the flying hero
    bool boosting = false;  // SIM -> ANIM: steam boost flight (airborne with the jet burning)
    bool diving = false;    // SIM -> ANIM: skydive after an air drop, belly to the ground until the jet ignites
    float wings = 0;
    float weaponDrawn = 0;  // 0 stowed .. 1 in hand; the weapon switches socket at 0.5 (hand at the holster)
    int stowReach = 0;      // holster of the weapon (StowReach: 0 none, 1 hip, 2 back, 3 lower back), set by the renderer
    uint8_t weapon = 0;     // game::Weapon of the main hand (WeaponAnimProfile); visual only, set by the client
    uint8_t offhand = 0;    // game::Offhand (OffhandAnimProfile: shield, second blade); visual only, set by the client
    Species species = Species::Human;  // movement style; visual only, set by the client
    bool feminine = false;
    uint32_t seed = 0;      // per-actor variation (idle schedule, breathing phase); WorldSim sets it from the id
    bool stunned = false;   // SIM -> ANIM: stunned (dazed stagger pose while no action runs)
    float hitDir = 0;       // direction of the last blow relative to the facing (+ = from the left)
    mm::Vec2 dodgeDir;      // SIM -> ANIM: dodge dash direction in the local frame (x = right, y = forward, unit), set at its start
    AttackStyle attackStyle = AttackStyle::Sword;  // SIM -> ANIM: basic attack style of Attack1..3 (classes.hpp)
    AbilityId ability = AbilityId::None;
    AbilityBuild build;      // SIM -> ANIM and other clients: the invested ranks shape pose and picture
    SkillAnim skillAnim = SkillAnim::None;
    const EnemyClip* clip = nullptr;
    float abilitySide = 1;  // SIM -> ANIM: +1 the ability moves to the right, -1 to the left
    uint8_t attackStep = 0;  // SIM -> ANIM: step of that attack (0-based; Klinge 3 = finisher, Rifle 1 = vent), timing attackStepDuration
    uint8_t attackForm = 0;  // SIM -> ANIM: form of that attack (basicAttack), 0 = the plain one of the class
    uint8_t dodgeMove = 0;   // SIM -> ANIM: DodgeMove of the running dodge
    float dodgeBurst = 0.2f;
    uint8_t flightMove = 0;  // SIM -> ANIM: FlightMove
    mm::Vec3 lookAt;        // head look-at target (world), valid while lookW > 0
    float lookW = 0;
    AnimDynamics dyn;
    float momentum = 0;
    float time = 0;
    float scale = 1;
};

float actionDuration(Action a);
/** Seconds of the current action as the animation times it: party attacks use their class step
 *  (attackStepDuration), everything else (Sword combo, dodge, hit, ...) actionDuration. */
float skillLength(const CharacterState& s);
float animActionLength(const CharacterState& s);
constexpr float DODGE_RECOVERY = 0.08f;
/** The fast, untouchable part of a dodge. */
bool inDodgeBurst(const CharacterState& s);
float dodgeLength(const CharacterState& s);
/** Seconds into the current attack step at which the animated strike lands (blade impact, shield contact,
 *  muzzle flash): always inside the step's active window. Negative when no attack is running. */
float animStrikeTime(const CharacterState& s);
/**
 * Steam drive of the weapon in one hand (pure function of the state, like the pose): the client turns it into
 * moving pistons, spinning gears, gauge needles and vented steam (game/content/weapons.hpp SteamMotion).
 */
struct SteamDrive {
    float pressure = 0;   // 0..1: idles low, builds through the wind-up, released at the impact
    float piston = 0;     // 0..1: slams out at the impact, drawn back in by the end of the action
    float spin = 0;       // 0..1: fraction of the gears' turns per swing (0 and 1 are the same angle)
    float sinceHit = -1;  // seconds since the impact of this swing (-1 before it / no swing)
};
SteamDrive weaponSteam(const CharacterState& s, bool offhand);
/** Normalised death time at which the falling body slams into the ground: cue for dust, a thud and a shake. */
constexpr float DEATH_IMPACT = 0.4f;
/** Normalised dodge time of the push-off frame (the feet leave the ground): cue for a steam puff / dust VFX. */
constexpr float DODGE_PUSH_OFF = 0.12f;
/** Normalised [0,1] window in which an attack deals damage. */
bool inHitWindow(Action a, float t);
/** The weapon is in the hand (else in its holster): the hand reaches the holster at weaponDrawn 0.5. */
inline bool weaponInHand(const CharacterState& s) { return s.weaponDrawn >= 0.5f; }
/** Heaviness of the loadout in the hands (weapon + off hand, 0 when stowed): drives cadence (actorStepLength) in sim and animator alike. */
float heavyInHand(const CharacterState& s);
void applyHitImpulse(CharacterState& s, float hitDir, float force);
void stepAnimation(CharacterState& s, float dt, const Ground* ground = nullptr);

/** Local rotations of one leg. */
struct LegPose {
    mm::Quat thigh, shin, foot;
};
/**
 * Exact leg IK under a rotated pelvis: `ankle` is the ankle target in root space (rig units), `pelvisPos` the pelvis
 * joint (bone offset + Pose::rootOffset). The sole stays level in root space, then pitched by `footPitch`
 * (+ = toes down / heel up).
 */
constexpr float STRIDING_KNEE_EASES_FROM = 0.92f, STANDING_KNEE_EASES_FROM = 0.955f, STRAIGHTEST_LEG = 0.995f;
/** `easesFrom`: share of the leg length from which the knee is kept from snapping straight. */
LegPose solveLeg(const HumanoidRig& r, int side, const mm::Quat& pelvis, mm::Vec3 pelvisPos, mm::Vec3 ankle, float footPitch, float easesFrom = STRIDING_KNEE_EASES_FROM);

/**
 * Procedural humanoid animation: locomotion from foot targets (two-bone IK onto the real terrain,
 * pelvis drops for the lower foot), sword guard, three-hit combo, skill cast, dodge roll, hit reaction, death.
 */
struct ArmPose {
    mm::Quat upper, fore, hand;
};
/** Two-bone reach of an arm (0 left, 1 right) for a wrist and a turn of the hand given in the frame of the chest. */
ArmPose reachWithArm(size_t side, const mm::Quat& collarbone, mm::Vec3 wrist, const mm::Quat& handTurn);

class HumanoidAnimator {
public:
    void evaluate(const CharacterState& s, const Ground& ground, mm::Pose& out, mm::Mat4& root) const;
};
/** Bodies differ from the rig in the length of their arms and the width of their shoulders: brings the off hand of a
 * two-handed weapon back onto the hilt of this body. */
void keepBothHandsOnHilt(const mm::Skeleton& body, const CharacterState& s, mm::Pose& pose);

}  // namespace game
