#include "game/sim/character.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>

#include "game/sim/clip_anim.hpp"
#include "game/sim/enemy_motion.hpp"
#include "game/sim/move_poses.hpp"
#include "game/sim/skill_anim.hpp"
#include "game/content/hand_grip.hpp"

namespace game {
using namespace mm;

namespace {
Quat rx(float a) { return Quat::axisAngle({1, 0, 0}, a); }
Quat ry(float a) { return Quat::axisAngle({0, 1, 0}, a); }
Quat rz(float a) { return Quat::axisAngle({0, 0, 1}, a); }
/** Positive = swing a hanging limb forward (towards +Z). */
Quat fwd(float a) { return rx(-a); }
float smooth(float a, float b, float x) { return smoothRange(a, b, x); }
float lerpf(float a, float b, float t) { return a + (b - a) * t; }
/** Shortest rotation taking unit vector a onto unit vector b. */
Quat fromTo(Vec3 a, Vec3 b) {
    const float d = dot(a, b);
    if (d < -0.9999f) return Quat::axisAngle(std::abs(a.x) < 0.9f ? Vec3{1, 0, 0} : Vec3{0, 0, 1}, PI);
    const Vec3 c = cross(a, b);
    Quat q{c.x, c.y, c.z, 1.0f + d};
    const float l = std::sqrt(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w);
    return {q.x / l, q.y / l, q.z / l, q.w / l};
}
}  // namespace

const HumanoidRig& humanoidRig() {
    static const HumanoidRig rig = [] {
        HumanoidRig r;
        Skeleton& s = r.skel;
        r.pelvis = s.add("pelvis", -1, {0, 1.0f, 0});
        r.spine = s.add("spine", r.pelvis, {0, 0.12f, 0});
        r.chest = s.add("chest", r.spine, {0, 0.2f, 0});
        r.neck = s.add("neck", r.chest, {0, 0.24f, 0});
        r.head = s.add("head", r.neck, {0, 0.08f, 0});
        for (int side = 0; side < 2; ++side) {
            const float sx = side == 0 ? 1.0f : -1.0f;
            r.shoulder[size_t(side)] = s.add(side ? "shoulder_r" : "shoulder_l", r.chest, {0.19f * sx, 0.19f, 0});
            r.upperArm[size_t(side)] = s.add(side ? "upperarm_r" : "upperarm_l", r.shoulder[size_t(side)], {0.03f * sx, 0, 0});
            r.foreArm[size_t(side)] = s.add(side ? "forearm_r" : "forearm_l", r.upperArm[size_t(side)], {0, -0.29f, 0});
            r.hand[size_t(side)] = s.add(side ? "hand_r" : "hand_l", r.foreArm[size_t(side)], {0, -0.26f, 0});
            r.thigh[size_t(side)] = s.add(side ? "thigh_r" : "thigh_l", r.pelvis, {0.1f * sx, -0.05f, 0});
            r.shin[size_t(side)] = s.add(side ? "shin_r" : "shin_l", r.thigh[size_t(side)], {0, -r.thighLen, 0});
            r.foot[size_t(side)] = s.add(side ? "foot_r" : "foot_l", r.shin[size_t(side)], {0, -r.shinLen, 0});
        }
        return r;
    }();
    return rig;
}

const Skeleton& extendedHumanoidSkeleton() {
    static const Skeleton skel = [] {
        const HumanoidRig& r = humanoidRig();
        Skeleton s = r.skel;
        s.add("jaw", r.head, {0.0f, -0.04f, 0.04f});
        s.add("eye_l", r.head, {0.032f, 0.08f, 0.07f});
        s.add("eye_r", r.head, {-0.032f, 0.08f, 0.07f});
        s.add("forearm_twist_l", r.foreArm[0], {0.0f, -0.13f, 0.0f});
        s.add("forearm_twist_r", r.foreArm[1], {0.0f, -0.13f, 0.0f});
        s.add("thumb_l", r.hand[0], {0.025f, -0.03f, 0.02f});
        s.add("index_l", r.hand[0], {0.015f, -0.07f, 0.01f});
        s.add("mid_l", r.hand[0], {0.0f, -0.075f, 0.0f});
        s.add("thumb_r", r.hand[1], {-0.025f, -0.03f, 0.02f});
        s.add("index_r", r.hand[1], {-0.015f, -0.07f, 0.01f});
        s.add("mid_r", r.hand[1], {0.0f, -0.075f, 0.0f});
        s.add("coat_front", r.pelvis, {0.0f, -0.06f, 0.12f});
        s.add("coat_back", r.pelvis, {0.0f, -0.06f, -0.13f});
        s.add("coat_l", r.pelvis, {0.14f, -0.06f, 0.0f});
        s.add("coat_r", r.pelvis, {-0.14f, -0.06f, 0.0f});
        s.add("hair_back", r.head, {0.0f, 0.04f, -0.11f});
        return s;
    }();
    return skel;
}

int humanoidBoneIndexByName(const std::string& rawName) {
    std::string n;
    n.reserve(rawName.size());
    for (char c : rawName) n.push_back(char(std::tolower(static_cast<unsigned char>(c))));
    const size_t colon = n.find_last_of(':');
    if (colon != std::string::npos) n = n.substr(colon + 1);
    const Skeleton& s = extendedHumanoidSkeleton();
    for (size_t i = 0; i < s.size(); ++i)
        if (s.bones()[i].name == n) return int(i);
    auto has = [&](const char* k) { return n.find(k) != std::string::npos; };
    const bool left = has("_l") || has(".l") || has("left");
    const bool right = has("_r") || has(".r") || has("right");
    if (has("pelvis") || has("hips") || n == "root") return 0;
    if (has("spine2") || has("chest") || has("upper_chest") || has("spine_02")) return 2;
    if (has("spine")) return 1;
    if (has("neck")) return 3;
    if (has("jaw")) return s.find("jaw");
    if (has("eye") && left) return s.find("eye_l");
    if (has("eye") && right) return s.find("eye_r");
    if (has("head")) return 4;
    if (has("clavicle") || has("shoulder")) return right ? 12 : 5;
    if (has("upperarm") || has("upper_arm") || (has("arm") && !has("fore"))) return right ? 13 : 6;
    if (has("twist") && has("fore")) return right ? s.find("forearm_twist_r") : s.find("forearm_twist_l");
    if (has("forearm") || has("lower_arm") || has("fore_arm")) return right ? 14 : 7;
    if (has("thumb")) return right ? s.find("thumb_r") : s.find("thumb_l");
    if (has("index")) return right ? s.find("index_r") : s.find("index_l");
    if (has("mid") && (left || right)) return right ? s.find("mid_r") : s.find("mid_l");
    if (has("hand") || has("wrist")) return right ? 15 : 8;
    if (has("thigh") || has("upperleg") || has("upper_leg")) return right ? 16 : 9;
    if (has("shin") || has("calf") || has("lowerleg") || has("lower_leg")) return right ? 17 : 10;
    if (has("foot") || has("ankle") || has("toe")) return right ? 18 : 11;
    if (has("coat") && has("front")) return s.find("coat_front");
    if (has("coat") && has("back")) return s.find("coat_back");
    if (has("coat") && left) return s.find("coat_l");
    if (has("coat") && right) return s.find("coat_r");
    if (has("hair")) return s.find("hair_back");
    return 0;
}

float actionDuration(Action a) {
    switch (a) {
        case Action::Attack1: return 0.62f;
        case Action::Attack2: return 0.62f;
        case Action::Attack3: return 0.9f;
        case Action::Dodge: return 0.28f;  // = DODGE_TIME (world_sim.hpp)
        case Action::Hit: return 0.30f;
        case Action::Death: return 1.5f;
        case Action::Cast: return 0.42f;
        default: return 0;
    }
}

bool inDodgeBurst(const CharacterState& s) { return s.action == Action::Dodge && s.actionTime < s.dodgeBurst; }
float dodgeLength(const CharacterState& s) { return s.dodgeBurst + DODGE_RECOVERY; }

namespace {
bool classSwing(const CharacterState& s) {
    const bool swing = s.action == Action::Attack1 || s.action == Action::Attack2 || s.action == Action::Attack3;
    return swing && s.attackStyle != AttackStyle::Sword;
}
const AttackStep& swingStep(const CharacterState& s) { return basicAttack(s.attackStyle, s.attackForm).at(s.attackStep); }
AttackMove swingMove(const CharacterState& s) { return classSwing(s) ? swingStep(s).move : AttackMove::None; }
bool ventsSteam(const CharacterState& s) { return swingMove(s) == AttackMove::Vent; }
bool dodgesInFigure(const CharacterState& s) { return s.action == Action::Dodge && DodgeMove(s.dodgeMove) != DodgeMove::Dash; }
/** The whole body draws the figure of the blow, instead of a clip or a strike of the arms alone. */
bool drawsFigure(const CharacterState& s) { return dodgesInFigure(s) || (swingMove(s) != AttackMove::None && !ventsSteam(s)); }
}  // namespace

float skillLength(const CharacterState& s) {
    return s.skillAnim == SkillAnim::None ? abilityDef(s.ability, s.build).length : skillAnimTiming(s.skillAnim).length;
}

float animActionLength(const CharacterState& s) {
    if (s.action == Action::Dodge) return dodgeLength(s);
    if (s.action == Action::Skill) return skillLength(s);
    return classSwing(s) ? swingStep(s).duration() : actionDuration(s.action);
}

bool inHitWindow(Action a, float t) {
    if (a == Action::Attack1 || a == Action::Attack2) return t > 0.3f && t < 0.5f;
    if (a == Action::Attack3) return t > 0.42f && t < 0.58f;
    return false;
}

float heavyInHand(const CharacterState& s) {
    return loadoutHeaviness(s.weapon, s.offhand) * smoothRange(0.5f, 1.0f, s.weaponDrawn);
}

LegPose solveLeg(const HumanoidRig& r, int side, const Quat& pelvis, Vec3 pelvisPos, Vec3 ankle, float footPitch, float easesFrom) {
    const size_t si = size_t(side);
    const Vec3 hip = pelvisPos + pelvis.rotate(r.skel.bones()[size_t(r.thigh[si])].offset);
    const Vec3 l = pelvis.conjugate().rotate(ankle - hip);  // pelvis frame: +Z forward, -Y down, +X left
    const float down = std::max(-l.y, 0.05f);
    const float roll = std::atan2(l.x, down);  // sideways: swing the leg out of the sagittal plane
    Vec2 tgt{l.z, std::sqrt(down * down + l.x * l.x)};
    const float full = r.thighLen + r.shinLen, knee0 = easesFrom * full, room = (STRAIGHTEST_LEG - easesFrom) * full, dist = length(tgt);
    if (dist > knee0) tgt = tgt * ((knee0 + room * std::tanh((dist - knee0) / room)) / dist);
    float hipA, knee;
    twoBoneIK(r.thighLen, r.shinLen, tgt, hipA, knee);
    LegPose o;
    o.thigh = rz(roll) * fwd(hipA);
    o.shin = rx(knee);
    o.foot = (pelvis * o.thigh * o.shin).conjugate() * rx(footPitch);  // sole level in root space
    return o;
}

namespace {
// springed upper-body parameters (AnimDynamics::pose)
enum UpperParam { SPINE_PITCH, SPINE_ROLL, CHEST_YAW, R_FWD, R_OUT, R_ELBOW, R_TWIST, L_FWD, L_OUT, L_ELBOW, CROUCH };
static_assert(CROUCH + 1 == AnimDynamics::POSE);
using Upper = std::array<float, AnimDynamics::POSE>;

bool isSwing(Action a) { return a == Action::Attack1 || a == Action::Attack2 || a == Action::Attack3; }

struct Gait {
    float speed, moveK, plantK, runK, sprintK, ph;
    Vec2 dir;   // local movement direction (+Y forward, +X left)
    bool jump;  // airborne pose (a roll or death keeps its own legs)
};
/** Local direction of the velocity (+Y forward, +X left); forward when standing. */
Vec2 localDir(const CharacterState& s) {
    const float v = length(s.velocity), cy = std::cos(s.yaw), sy = std::sin(s.yaw);
    return v > 0.05f ? Vec2{s.velocity.x * cy - s.velocity.y * sy, s.velocity.x * sy + s.velocity.y * cy} * (1.0f / v) : Vec2{0, 1};
}
Gait gaitOf(const CharacterState& s) {
    Gait g;
    // the gait shape follows an eased speed: instant velocity changes (dash bursts, hits) do not snap the legs
    g.speed = s.dyn.init ? s.dyn.gaitSpeed : length(s.velocity);
    g.jump = s.airborne && s.action != Action::Dodge && s.action != Action::Death;
    g.moveK = g.jump ? 0.0f : smooth(0.1f, 1.2f, g.speed);
    g.plantK = g.jump ? 0.0f : smooth(0.05f, 0.5f, g.speed);  // stride fade: exact (no sliding) from 0.5 m/s
    g.runK = smooth(2.4f, 4.4f, g.speed);
    g.sprintK = smooth(4.8f, 6.4f, g.speed);
    g.ph = s.walkPhase * 2 * PI;
    g.dir = s.dyn.init ? s.dyn.gaitDir : localDir(s);
    return g;
}
/** Leg tuck of a jump: extended at take-off, tucked at the apex, reaching for the ground when falling. */
float jumpTuck(float vertVel) {
    const float k = std::clamp(vertVel / 7.0f, -1.0f, 1.0f);
    return k > 0 ? 1.0f - 0.85f * smooth(0.4f, 1.0f, k) : 1.0f - 0.55f * smooth(0.0f, 1.0f, -k);
}
constexpr float LEAN_OMEGA = 13.0f;
constexpr float LEAN_BANK_GAIN = 0.045f;
constexpr float LEAN_BANK_MAX = 0.42f;
constexpr float GAIT_EASE_RATE = 16.0f;
constexpr float SCOPE_OMEGA = 34.0f;
constexpr float STRIDE_OMEGA = 20.0f;
constexpr float CALM_FOLLOW = 0.4f;
constexpr float AIMING_LIFE = 0.5f;
constexpr float BARREL_SWAY = 0.035f;
constexpr float IDLE_FADE_IN_RATE = 6.0f;
constexpr float IDLE_FADE_OUT_RATE = 12.0f;
constexpr float BRAKE_STEP = 0.32f;
constexpr float LEAN_BRAKE_MAX = 0.2f;
constexpr float BRAKE_DIP_SPEED = 1.3f;
constexpr float CARRY_FROM_SPEED = 3.0f;
constexpr float CARRY_FULL_SPEED = 6.0f;
constexpr float CARRY_FWD = -0.02f;
constexpr float CARRY_SPREAD = 0.27f;
constexpr float CARRY_ELBOW = 0.95f;
constexpr float CARRY_PUMP = 0.7f;
constexpr float FLIGHT_BLEND_OMEGA = 12.0f;
constexpr float LOOKS_DOWN_WITH_BODY = 0.4f, LOOKS_DOWN_WITH_CHEST = 0.4f;
constexpr float FLIGHT_PITCH_MAX = 0.55f;
constexpr float FLIGHT_PITCH_SPEED_FROM = 1.0f;
constexpr float FLIGHT_PITCH_SPEED_TO = 9.0f;
constexpr float FLIGHT_BANK_GAIN = 0.03f;
constexpr float FLIGHT_BANK_MAX = 0.5f;
constexpr float FLIGHT_LEAN_OMEGA = 9.0f;
constexpr float FLIGHT_LEAN_ZETA = 0.9f;
constexpr float FLIGHT_PADDLE_RATE = 7.0f;
constexpr float FLIGHT_ARM_BANK = 0.9f;
constexpr float FLIGHT_PADDLE_HIP = 0.28f;
constexpr float FLIGHT_PADDLE_KNEE = 0.22f;
constexpr float FLIGHT_SECOND_LEG_LAG = 0.35f;

bool flightPose(const CharacterState& s) {
    return s.boosting && s.airborne && s.action != Action::Dodge && s.action != Action::Death;
}
bool divePose(const CharacterState& s) { return s.diving && s.airborne && s.action != Action::Death; }
constexpr float DIVE_BLEND_OMEGA = 7.0f;
constexpr float DIVE_PITCH = 1.3f, DIVE_TRACK_PITCH = 0.3f;  // belly to the ground; steering forward tips the head down
constexpr float DIVE_BANK_GAIN = 0.05f, DIVE_BANK_MAX = 0.6f;
constexpr float DIVE_HEAD_UP = 0.8f;
constexpr float DIVE_HIP = -0.3f, DIVE_KNEE = 0.85f, DIVE_FLUTTER = 0.07f, DIVE_FLUTTER_RATE = 3.0f;  // whole number: flightClock wraps at a full turn
constexpr float BRAKE_PITCH = -0.42f, BRAKE_HIP = 0.6f, BRAKE_KNEE = 0.35f;
/** How hard the jet works against the fall: legs swing forward, the chest leans back. */
float brakeK(const CharacterState& s) { return smooth(3.0f, 18.0f, -s.vertVel); }
float flightSpeedK(const CharacterState& s) { return smooth(FLIGHT_PITCH_SPEED_FROM, FLIGHT_PITCH_SPEED_TO, length(s.velocity)); }
FlightPosture postureOf(const CharacterState& s) { return flightPosture(FlightMove(s.flightMove), flightSpeedK(s), s.dyn.airtime); }
/** Directional dash: weights of the four dash animations (diagonals blend two; rig space, +X = left). */
struct Dash {
    float fwd = 0, back = 0, left = 0, right = 0;
    Vec2 dir{0, 1};  // rig space: x left, y forward
};
Dash dashOf(Vec2 dodgeDir) {
    Dash d;
    Vec2 v{-dodgeDir.x, dodgeDir.y};  // the sim's local frame has x to the right
    const float len = length(v);
    v = len > 1e-3f ? v * (1.0f / len) : Vec2{0, 1};
    d.dir = v;
    const float f = std::max(v.y, 0.0f), b = std::max(-v.y, 0.0f), l = std::max(v.x, 0.0f), r = std::max(-v.x, 0.0f);
    const float sum = f + b + l + r;
    d.fwd = f / sum, d.back = b / sum, d.left = l / sum, d.right = r / sum;
    return d;
}
/** Dash envelope over normalised dodge time: quick push-off, low burst, recovery into the stance. */
float dashBurst(float t, Species sp) {
    // automatons: a stiff piston shove (linear, instant); others: an eased explosive start
    const Ease e = sp == Species::Automaton ? Ease::Linear : Ease::Out;
    return track(t, {{0, 0}, {DODGE_PUSH_OFF + 0.03f, 1, e}, {0.6f, 1}, {1, 0}});
}
/** Leg / pelvis weight of the dash over normalised time (DODGE_TIME: burst to ~0.7, then the recovery). */
float dashLegEnvelope(float t) { return track(t, {{0, 0}, {0.18f, 1}, {0.6f, 1}, {1, 0}}); }
/** Dash pose of the feet at normalised dash time t: the lead foot (on the side of the dash; forward: left, back:
 * right, so the legs never cross) steps out, the trailing foot pushes off behind and leaves the ground. */
struct DashFeet {
    Vec4 foot[2];  // x, z (rig space, m), lift (m), sole pitch (rad)
    float support[2];
    Vec2 lean;  // x roll (+ = towards +X), y pitch (+ = forward)
};
DashFeet dashFeet(Vec2 dodgeDir, float t, float H, Species sp) {
    const Dash dash = dashOf(dodgeDir);
    DashFeet o;
    for (int side = 0; side < 2; ++side) {
        const float sideSign = side == 0 ? 1.0f : -1.0f, lat = dash.dir.x;
        const bool lead = std::abs(lat) > 0.3f ? (lat > 0) == (side == 0) : (dash.dir.y >= 0) == (side == 0);
        const float spread = (lead ? 0.3f : -(0.42f - 0.17f * std::abs(lat))) * (1.0f + 0.1f * H);  // sideways: shorter trail
        o.foot[side] = {sideSign * (0.14f + 0.04f * H) + dash.dir.x * spread, dash.dir.y * spread,
                        lead ? 0.0f : 0.12f * bump(0.08f, 0.25f, 0.55f, 0.8f, t), lead ? -0.05f : 0.5f * smooth(0.05f, 0.2f, t)};
        o.support[side] = lead ? 1.0f : 1.0f - smooth(0.12f, 0.25f, t) * (1.0f - smooth(0.55f, 0.8f, t));
    }
    const float lean = (1.0f + 0.4f * H) * (sp == Species::Automaton ? 0.7f : 1.0f);  // heavy: further; automaton: stiff
    o.lean = {0.22f * (dash.left - dash.right) * lean, (0.28f * dash.fwd - 0.18f * dash.back) * lean};
    return o;
}
/** Swing weight: the attack layer blends in and out over 0.08 s (a combo passes the guard between swings). */
float swingWeight(const CharacterState& s) {
    if (!isSwing(s.action)) return 0;
    const float dur = animActionLength(s);
    return smooth(0.0f, 0.08f, s.actionTime) * (1.0f - smooth(dur - 0.08f, dur, s.actionTime));
}

/**
 * Key times of a swing (normalised): wind-up peak, impact, end of the follow-through. Heavy weapons wind up
 * later and drag the follow-through; the impact always stays inside the sim's damage window (inHitWindow).
 */
struct SwingKeys {
    float wind, hit, follow;
};
SwingKeys swingKeys(Action a, float heavy) {
    if (a == Action::Attack3) return {lerpf(0.36f, 0.4f, heavy), lerpf(0.5f, 0.54f, heavy), lerpf(0.68f, 0.84f, heavy)};
    return {lerpf(0.26f, 0.31f, heavy), lerpf(0.4f, 0.45f, heavy), lerpf(0.56f, 0.76f, heavy)};
}
/**
 * Swing keys of a party attack from its step timing (classes.cpp): the wind-up peaks as the active window opens,
 * the strike lands in its middle and the follow-through ends early in the recovery. Sword: the classic keys.
 */
SwingKeys swingKeysOf(const CharacterState& s, float heavy) {
    if (!classSwing(s)) return swingKeys(s.action, heavy);
    const AttackStep& st = swingStep(s);
    const float dur = std::max(st.duration(), 1e-3f);
    // heavy weapons: the follow-through drags on into the recovery (the weight carries the arms on)
    return {st.windup / dur, (st.windup + 0.5f * st.active) / dur,
            (st.windup + st.active + lerpf(0.4f, 0.65f, heavy) * st.recovery) / dur};
}

/** The animated strike of an attack: the action for the Sword combo, style + step for the party classes. */
enum class Strike { Forehand, Backhand, Overhead, ShieldBash, StaffSweep, LanternThrust, CrossSlash, RifleShot, RifleVent };
struct StrikeSel {
    Strike kind = Strike::Forehand;
    bool mirror = false;  // swung by the off hand (dual blades): the right-arm swing, mirrored
};
StrikeSel strikeOf(const CharacterState& s) {
    if (const AttackMove move = swingMove(s); move != AttackMove::None) {
        if (move == AttackMove::Vent) return {Strike::RifleVent, false};
        if (shootsWith(move)) return {Strike::RifleShot, false};
        if (leadsWithShield(move)) return {Strike::ShieldBash, false};
        if (strikesWithBoth(move)) return {Strike::CrossSlash, false};
        return {Strike::Forehand, strikesWithLeft(move)};
    }
    // Sword: dual blades alternate (the second strike is the mirrored forehand of the off hand)
    const bool dual = offhandAnimProfile(s.offhand).dual && s.weaponDrawn > 0.5f;
    if (s.action == Action::Attack2) return {dual ? Strike::Forehand : Strike::Backhand, dual};
    return {s.action == Action::Attack3 ? Strike::Overhead : Strike::Forehand, false};
}
/** How far a strike carries the body: lunge of the pelvis and the step of the lead (left) foot. */
struct StrikeBody {
    float lunge, step;
};
StrikeBody strikeBody(Strike k) {
    switch (k) {
        case Strike::ShieldBash: return {1.0f, 1.6f};     // shoulder into the shield, a real step (own lunge track)
        case Strike::LanternThrust: return {1.4f, 1.3f};  // the thrust reaches
        case Strike::StaffSweep: return {0.6f, 0.6f};     // the sweep turns more than it steps
        case Strike::CrossSlash: return {1.2f, 1.0f};
        case Strike::RifleShot: case Strike::RifleVent: return {0.0f, 0.0f};  // the shooter stands its ground
        default: return {1.0f, 1.0f};
    }
}
/** Vent of the rifle: tilted and lowered over the 0.9 s pause, then shouldered again. */
float ventHold(float t) { return bump(0.0f, 0.2f, 0.78f, 1.0f, t); }

/**
 * Death fall (0 standing .. 1 on the ground): the killing blow jolts the body, the knees give, then it drops ever
 * faster and slams into the ground at DEATH_IMPACT, bounces once and settles.
 */
float deathFall(float t) {
    return track(t, {{0.0f, 0.0f}, {0.1f, 0.07f}, {DEATH_IMPACT, 1.0f, Ease::In}, {0.47f, 0.9f, Ease::Out}, {0.55f, 1.0f, Ease::In}, {0.61f, 0.975f, Ease::Out},
                     {0.67f, 1.0f, Ease::In}, {1.0f, 1.0f}});
}
/** The blow that lands (death jolt), 0..1..0 within the first ~0.4 s. */
float deathJolt(float t) { return bump(0.0f, 0.03f, 0.08f, 0.25f, t); }
/** +1: thrown onto the back (blow from the front or side), -1: pitched onto the face (struck from behind). */
float deathBack(const CharacterState& s) { return std::cos(s.hitDir) >= -0.35f ? 1.0f : -1.0f; }

/** Hit reaction: a sharp recoil that eases back. */
float hitRecoil(float t) { return track(t, {{0.0f, 0.0f}, {0.08f, 1.0f, Ease::Out}, {0.34f, 0.52f}, {1.0f, 0.0f}}); }
/** Cast gesture: wind back, thrust, hold, return. */
float castCurve(float t) { return track(t, {{0.0f, 0.0f}, {0.2f, -0.35f}, {0.36f, 1.0f, Ease::Out}, {0.7f, 1.0f}, {1.0f, 0.0f}}); }

/**
 * Target upper-body pose (before the springs): gait arms (relaxed when the weapon is stowed, the profile's
 * ready grip when drawn), the attack layer over the locomotion, hit reaction, roll, cast and jump arms.
 * The draw / stow reach is not springed: evaluate() lays it on top so the hand meets the holster exactly
 * when the weapon changes socket.
 */
/** Left-right mirror of the upper-body parameters (dual-blade swings with the off hand). */
Upper mirrorUpper(const Upper& a) {
    Upper m = a;
    m[R_FWD] = a[L_FWD], m[L_FWD] = a[R_FWD];
    m[R_ELBOW] = a[L_ELBOW], m[L_ELBOW] = a[R_ELBOW];
    m[R_OUT] = -a[L_OUT], m[L_OUT] = -a[R_OUT];  // out is + for the left arm, - for the right
    m[CHEST_YAW] = -a[CHEST_YAW], m[SPINE_ROLL] = -a[SPINE_ROLL];
    m[R_TWIST] = 0;  // the left arm has no twist parameter
    return m;
}

void addRifleRecoil(Upper& u, float kick) {
    u[R_FWD] += 0.22f * kick, u[R_ELBOW] += 0.28f * kick, u[R_OUT] += 0.04f * kick;
    u[L_FWD] += 0.2f * kick, u[L_ELBOW] += 0.15f * kick;
    u[CHEST_YAW] += 0.06f * kick;
    u[SPINE_PITCH] -= 0.09f * kick;
    u[SPINE_ROLL] += 0.03f * kick;
}

void layerSkillUpper(Upper& u, const SkillPose& sp) {
    const float right = sp.weight * sp.rightWeight, left = sp.weight * sp.leftWeight;
    u[R_FWD] = lerpf(u[R_FWD], sp.rFwd, right);
    u[R_OUT] = lerpf(u[R_OUT], sp.rOut, right);
    u[R_ELBOW] = lerpf(u[R_ELBOW], sp.rElbow, right);
    u[R_TWIST] = lerpf(u[R_TWIST], sp.rTwist, right);
    u[L_FWD] = lerpf(u[L_FWD], sp.lFwd, left);
    u[L_OUT] = lerpf(u[L_OUT], sp.lOut, left);
    u[L_ELBOW] = lerpf(u[L_ELBOW], sp.lElbow, left);
    u[SPINE_PITCH] += sp.weight * sp.spinePitch;
    u[SPINE_ROLL] += sp.weight * sp.spineRoll;
    u[CHEST_YAW] += sp.weight * sp.chestYaw;
    addRifleRecoil(u, sp.weight * sp.recoil);
}

bool travellingInSkill(const CharacterState& s) {
    if (s.action != Action::Skill) return false;
    if (s.skillAnim != SkillAnim::None) {
        const SkillAnimTiming& timing = skillAnimTiming(s.skillAnim);
        return timing.dash > 0 && s.actionTime >= timing.release && s.actionTime <= timing.impact();
    }
    return movingStage(abilityDef(s.ability, s.build), s.actionTime) != nullptr;
}

SkillPose currentSkillPose(const CharacterState& s) {
    if (dodgesInFigure(s)) return dodgePose(DodgeMove(s.dodgeMove), s.dodgeDir, s.actionTime, s.dodgeBurst, dodgeLength(s));
    if (drawsFigure(s)) return attackPose(swingMove(s), s.actionTime, swingBeats(swingStep(s)));
    if (s.action != Action::Skill) return {};
    return s.skillAnim == SkillAnim::None ? skillPose(s.ability, s.actionTime, s.abilitySide, s.build) : enemySkillPose(s);
}

float backOnGuard(const CharacterState& s);

/** Turns the crouching body over its middle, towards where it rolls. */
Mat4 headOverHeels(float angle, Vec2 dodgeDir, float scale) {
    constexpr float MIDDLE_OF_A_BALL = 0.68f;
    if (std::abs(angle) < 1e-4f) return Mat4{};
    const Vec2 way = wayInTheRig(dodgeDir);
    const Vec3 middle{0, MIDDLE_OF_A_BALL * scale, 0};
    return Mat4::translate(middle) * Mat4::rotate(Quat::axisAngle({way.y, 0, -way.x}, angle)) * Mat4::translate(middle * -1.0f);
}

/** 0..1: how far the forearm turns the shield flat against the enemy in a bash. */
float shieldThrust(const CharacterState& s) {
    if (!isSwing(s.action) || strikeOf(s).kind != Strike::ShieldBash) return 0;
    const SwingKeys keys = swingKeysOf(s, loadoutHeaviness(s.weapon, s.offhand));
    return bump(0.0f, keys.hit, keys.follow, 1.0f, std::clamp(s.actionTime / std::max(animActionLength(s), 1e-3f), 0.0f, 1.0f)) * swingWeight(s);
}

LowerBody lowerBodyOf(const CharacterState& s) {
    if (!drawsFigure(s)) return {};
    const SkillPose p = currentSkillPose(s);
    LowerBody low{p.drop, p.lunge, p.side, p.pelvisPitch, p.spin, p.hop, p.headPitch, p.tumble, p.lWrist, p.rWrist};
    for (size_t side = 0; side < 2; ++side)
        low[LOW_FOOT_FWD + side] = p.footFwd[side], low[LOW_FOOT_SIDE + side] = p.footSide[side], low[LOW_FOOT_LIFT + side] = p.footLift[side], low[LOW_FOOT_PITCH + side] = p.footPitch[side];
    return low;
}

constexpr float BLOW_SETTLES = 0.16f;
/** What hips and feet still keep of a blow that was cut short by the next action. */
LowerBody leftOfBlow(const AnimDynamics& d) {
    LowerBody left{};
    if (!d.init || d.blowLeftTime >= BLOW_SETTLES) return left;
    const float u = d.blowLeftTime / BLOW_SETTLES, share = 1 - u * u * (3 - 2 * u);
    for (size_t k = 0; k < left.size(); ++k) left[k] = share * d.blowLeft[k];
    return left;
}

void carryBlowOver(AnimDynamics& d, const CharacterState& s, bool actionChanged, float dt) {
    const LowerBody now = lowerBodyOf(s);
    if (actionChanged) {
        const LowerBody still = leftOfBlow(d);
        for (size_t k = 0; k < now.size(); ++k) d.blowLeft[k] = d.blowShown[k] + still[k] - now[k];
        for (const LowerPart turned : {LOW_SPIN, LOW_TUMBLE}) d.blowLeft[turned] = std::remainder(d.blowLeft[turned], 2 * PI);
        d.blowLeftTime = 0;
    }
    d.blowShown = now;
    constexpr float EASES = 30.0f;
    const float k = 1.0f - std::exp(-dt * EASES);
    d.figureW += ((drawsFigure(s) ? 1.0f : 0.0f) - d.figureW) * k;
    const SkillPose figure = drawsFigure(s) ? currentSkillPose(s) : SkillPose{};
    d.freeW += (figure.offhandFree - d.freeW) * k;
    d.bashW += (shieldThrust(s) - d.bashW) * k;
    d.guardW += (backOnGuard(s) - d.guardW) * k;
    d.blowLeftTime = std::min(d.blowLeftTime + dt, BLOW_SETTLES);
}

/** Schuetze: how far the rifle is shouldered (springed in AnimDynamics; instant without dynamics). */
float rifleAim(const CharacterState& s) {
    if (s.dyn.init) return std::clamp(s.dyn.aim, 0.0f, 1.0f);
    const bool shot = classSwing(s) && s.attackStyle == AttackStyle::Rifle;
    return shot || currentSkillPose(s).rifleAim ? 1.0f : 0.0f;
}

float wantedScope(const CharacterState& s, float aim) {
    if (s.action == Action::Skill) {
        const SkillPose sk = currentSkillPose(s);
        return std::clamp(sk.weight * sk.scope, 0.0f, 1.0f);
    }
    if (ventsSteam(s)) {
        const float dur = animActionLength(s);
        const float t = dur > 0 ? std::clamp(s.actionTime / dur, 0.0f, 1.0f) : 0.0f;
        return aim * (1.0f - ventHold(t));
    }
    return aim;
}

/** How closely the eye is at the scope (springed like the shouldering, so that abilities blend into the aim). */
float rifleScope(const CharacterState& s) { return s.dyn.init ? std::clamp(s.dyn.scope, 0.0f, 1.0f) : wantedScope(s, rifleAim(s)); }

void carryWeaponsInRun(Upper& u, const CharacterState& s, const Gait& g, float drawn, float swing) {
    const WeaponAnimProfile& wp = weaponAnimProfile(s.weapon);
    if (wp.rest == WeaponRest::Shouldered || gripsWithBothHands(wp, s.offhand)) return;
    const float w = drawn * g.moveK * smooth(CARRY_FROM_SPEED, CARRY_FULL_SPEED, g.speed);
    u[R_FWD] = lerpf(u[R_FWD], CARRY_FWD - CARRY_PUMP * swing, w);
    u[R_OUT] = lerpf(u[R_OUT], -CARRY_SPREAD, w);
    u[R_ELBOW] = lerpf(u[R_ELBOW], CARRY_ELBOW, w);
    if (!offhandAnimProfile(s.offhand).dual) return;
    u[L_FWD] = lerpf(u[L_FWD], CARRY_FWD + CARRY_PUMP * swing, w);
    u[L_OUT] = lerpf(u[L_OUT], CARRY_SPREAD, w);
    u[L_ELBOW] = lerpf(u[L_ELBOW], CARRY_ELBOW, w);
}

Upper upperTarget(const CharacterState& s, const Gait& g) {
    const WeaponAnimProfile& wp = weaponAnimProfile(s.weapon);
    const SpeciesStyle& st = speciesStyle(s.species);
    const float H = loadoutHeaviness(s.weapon, s.offhand);
    const float dur = animActionLength(s);
    const float t = dur > 0 ? std::clamp(s.actionTime / dur, 0.0f, 1.0f) : 0;
    const float drawn = std::clamp(s.weaponDrawn, 0.0f, 1.0f);
    const float heavyHeld = H * drawn;
    const float two = gripsWithBothHands(wp, s.offhand) && wp.rest != WeaponRest::Shouldered ? smooth(0.5f, 1.0f, drawn) : 0.0f;
    const float amp = (0.32f + 0.45f * g.runK + 0.25f * g.sprintK) * g.moveK * st.armSwing * (1.0f - 0.65f * heavyHeld);
    const float swingA = -std::cos(g.ph - 0.3f) * amp;
    const float pump = (0.3f + 0.95f * g.runK + 0.3f * g.sprintK) * g.moveK;
    Upper u{};
    u[SPINE_PITCH] = (0.05f * g.moveK + 0.17f * g.runK + 0.18f * g.sprintK) * (0.35f + 0.65f * std::max(g.dir.y, 0.0f)) +
                     0.06f * drawn + 0.06f * heavyHeld * g.moveK;
    u[L_FWD] = 0.06f + swingA;
    u[L_OUT] = 0.12f + 0.05f * g.runK;
    u[L_ELBOW] = 0.18f + pump + 0.25f * std::max(0.0f, swingA) * g.runK;
    const float rFree = 0.06f - swingA, rElbowFree = 0.18f + pump + 0.25f * std::max(0.0f, -swingA) * g.runK;
    u[R_FWD] = lerpf(rFree, wp.guardFwd - swingA * (0.3f - 0.25f * H), drawn);
    u[R_OUT] = lerpf(-0.12f - 0.05f * g.runK, wp.guardOut, drawn);
    u[R_ELBOW] = lerpf(rElbowFree, wp.guardElbow + 0.15f * g.runK * (1 - H), drawn);
    if (wp.rest == WeaponRest::Shouldered) {
        u[R_TWIST] = lerpf(u[R_TWIST], 0.72f, drawn);
        u[L_FWD] = lerpf(u[L_FWD], 0.48f, drawn);
        u[L_OUT] = lerpf(u[L_OUT], -0.25f, drawn);
        u[L_ELBOW] = lerpf(u[L_ELBOW], 1.15f, drawn);
    }
    u[L_FWD] = lerpf(u[L_FWD], wp.guardFwd + 0.15f, two);
    u[L_OUT] = lerpf(u[L_OUT], -0.3f, two);
    u[L_ELBOW] = lerpf(u[L_ELBOW], wp.guardElbow + 0.3f, two);
    const OffhandAnimProfile& op = offhandAnimProfile(s.offhand);
    if (s.offhand != 0) {
        u[L_FWD] = lerpf(u[L_FWD], op.guardFwd - swingA * 0.2f, drawn);
        u[L_OUT] = lerpf(u[L_OUT], op.guardOut, drawn);
        u[L_ELBOW] = lerpf(u[L_ELBOW], op.guardElbow, drawn);
        if (op.mainLow) {
            u[R_FWD] = lerpf(u[R_FWD], 0.28f - swingA * 0.2f, drawn);
            u[R_OUT] = lerpf(u[R_OUT], -0.26f, drawn);
            u[R_ELBOW] = lerpf(u[R_ELBOW], 0.32f, drawn);
            u[R_TWIST] = lerpf(u[R_TWIST], -0.45f, drawn);
        }
    }
    carryWeaponsInRun(u, s, g, drawn, swingA);
    const float aim = rifleAim(s);
    const float scope = rifleScope(s);
    const float bob = 0.03f * std::sin(g.ph * 2.0f) * g.moveK * (1.0f - 0.55f * scope);
    const std::pair<UpperParam, float> aimPose[] = {
        {R_FWD, lerpf(0.28f, 1.18f, scope) + bob},
        {R_OUT, lerpf(-0.34f, -0.52f, scope)},
        {R_ELBOW, lerpf(1.72f, 1.96f, scope)},
        {R_TWIST, lerpf(0.88f, 1.08f, scope)},
        {L_FWD, lerpf(0.58f, 1.24f, scope) + bob},
        {L_OUT, lerpf(-0.32f, -0.28f, scope)},
        {L_ELBOW, lerpf(1.05f, 1.18f, scope)},
    };
    if (aim > 0) {
        for (const auto& [i, v] : aimPose) u[size_t(i)] = lerpf(u[size_t(i)], v, aim);
        u[CHEST_YAW] -= 0.44f * aim + 0.14f * scope;
        u[SPINE_PITCH] += 0.05f * aim + 0.06f * scope - 0.5f * (u[SPINE_PITCH] - 0.06f) * aim * g.runK;
    }
    const Upper base0 = u;
    // the strike of this step (dual blades: the off hand swings the mirrored forehand: left, right, left ...)
    const StrikeSel sel = strikeOf(s);
    const bool mirrored = isSwing(s.action) && !drawsFigure(s) && sel.mirror;
    const Upper base = mirrored ? mirrorUpper(base0) : base0;
    if (mirrored) u = base;
    const Strike strike = sel.kind;
    const SwingKeys k = swingKeysOf(s, H);
    const Ease windE = H > 0.5f ? Ease::In : Ease::Smooth;  // heavy: slow start, then the weight takes over
    const float a = 1.0f + 0.4f * H;                       // bigger arcs for heavy weapons
    // impact shudder of heavy weapons (the blow lands, the arms absorb it)
    const float since = t - k.hit;
    const float shudder = since > 0 ? H * std::exp(-since * 25.0f) * std::sin(since * 70.0f) : 0.0f;
    // swings: anticipation (wind-up) -> fast strike -> follow-through -> recovery; the torso drives them
    // Bollwerk: the sabre has to clear the shield's edge (higher wind-ups, the backhand comes over the top)
    const float edge = s.attackStyle == AttackStyle::SabreShield ? 1.0f : 0.0f;
    if (isSwing(s.action) && (!drawsFigure(s) || strike == Strike::RifleShot)) switch (strike) {
        case Strike::Forehand:  // forehand slash, right -> left
            u[CHEST_YAW] = track(t, {{0, 0}, {k.wind, -0.95f * a, windE}, {k.hit, 0.85f * a, Ease::Out}, {k.follow, (0.95f + 0.3f * H) * a}, {1, 0}});
            u[R_FWD] = track(t, {{0, base[R_FWD]}, {k.wind, 1.25f + 0.4f * H, windE}, {k.hit, 1.5f + 0.1f * edge, Ease::Out}, {k.follow, 1.1f - 0.6f * H + 0.45f * edge}, {1, base[R_FWD]}});
            u[R_OUT] = track(t, {{0, base[R_OUT]}, {k.wind, -1.35f - 0.2f * H, windE}, {k.hit, 0.45f, Ease::Out}, {k.follow, 0.6f + 0.2f * H}, {1, base[R_OUT]}});
            u[R_ELBOW] = track(t, {{0, base[R_ELBOW]}, {k.wind, 1.6f, windE}, {k.hit, 0.15f, Ease::Out}, {k.follow, 0.3f + 0.2f * H}, {1, base[R_ELBOW]}});
            u[SPINE_PITCH] += track(t, {{0, 0}, {k.wind, -0.08f - 0.06f * H}, {k.hit, 0.22f + 0.2f * H, Ease::Out}, {k.follow, 0.12f + 0.25f * H}, {1, 0}}) + 0.06f * shudder;
            u[CROUCH] += track(t, {{0, 0}, {k.wind, -0.02f - 0.05f * H}, {k.hit, -0.07f - 0.1f * H, Ease::Out}, {k.follow, -0.04f - 0.1f * H}, {1, 0}});
            break;
        case Strike::Backhand:  // backhand, left -> right (over the shield's top edge for the Bollwerk)
            u[CHEST_YAW] = track(t, {{0, 0}, {k.wind, 0.95f * a, windE}, {k.hit, -0.8f * a, Ease::Out}, {k.follow, -(0.9f + 0.3f * H) * a}, {1, 0}});
            u[R_FWD] = track(t, {{0, base[R_FWD]}, {k.wind, 1.35f + 0.3f * H + 0.6f * edge, windE}, {k.hit, 1.4f + 0.15f * edge, Ease::Out}, {k.follow, 1.0f - 0.5f * H}, {1, base[R_FWD]}});
            u[R_OUT] = track(t, {{0, base[R_OUT]}, {k.wind, 0.85f + 0.2f * H, windE}, {k.hit, -1.2f, Ease::Out}, {k.follow, -1.0f - 0.2f * H}, {1, base[R_OUT]}});
            u[R_ELBOW] = track(t, {{0, base[R_ELBOW]}, {k.wind, 1.75f, windE}, {k.hit, 0.2f, Ease::Out}, {k.follow, 0.35f}, {1, base[R_ELBOW]}});
            u[R_TWIST] = track(t, {{0, 0}, {k.wind, 1.2f}, {k.follow, 1.2f}, {1, 0}});
            u[SPINE_PITCH] += track(t, {{0, 0}, {k.wind, -0.06f - 0.06f * H}, {k.hit, 0.2f + 0.2f * H, Ease::Out}, {k.follow, 0.1f + 0.25f * H}, {1, 0}}) + 0.06f * shudder;
            u[CROUCH] += track(t, {{0, 0}, {k.wind, -0.02f - 0.05f * H}, {k.hit, -0.07f - 0.1f * H, Ease::Out}, {k.follow, -0.04f - 0.1f * H}, {1, 0}});
            break;
        case Strike::Overhead:  // overhead chop (heavy: a slam into the ground)
            u[R_FWD] = track(t, {{0, base[R_FWD]}, {k.wind, 3.0f, windE}, {k.hit, 0.9f - 0.5f * H, Ease::Out}, {k.follow, 0.7f - 0.5f * H}, {1, base[R_FWD]}});
            u[R_OUT] = track(t, {{0, base[R_OUT]}, {k.wind, -0.3f}, {k.hit, -0.05f}, {1, base[R_OUT]}});
            u[R_ELBOW] = track(t, {{0, base[R_ELBOW]}, {k.wind, 1.6f, windE}, {k.hit, 0.15f, Ease::Out}, {k.follow, 0.3f}, {1, base[R_ELBOW]}});
            u[L_FWD] = track(t, {{0, base[L_FWD]}, {k.wind, 2.6f, windE}, {k.hit, 0.8f - 0.4f * H, Ease::Out}, {1, base[L_FWD]}});
            u[L_ELBOW] = track(t, {{0, base[L_ELBOW]}, {k.wind, 1.4f}, {k.hit, 0.3f, Ease::Out}, {1, base[L_ELBOW]}});
            u[SPINE_PITCH] += track(t, {{0, 0}, {k.wind, -0.32f - 0.1f * H, windE}, {k.hit, 0.55f + 0.3f * H, Ease::Out}, {k.follow, 0.35f + 0.3f * H}, {1, 0}}) + 0.08f * shudder;
            u[CROUCH] += track(t, {{0, 0}, {k.wind, 0.03f}, {k.hit, -0.16f - 0.12f * H, Ease::Out}, {k.follow, -0.1f - 0.1f * H}, {1, 0}});
            break;
        case Strike::ShieldBash: {
            u[CHEST_YAW] = track(t, {{0, 0}, {k.wind, 0.58f, windE}, {k.hit, -0.68f, Ease::Out}, {k.follow, -0.48f}, {1, 0}});
            u[L_FWD] = track(t, {{0, base[L_FWD]}, {k.wind, 0.08f, windE}, {k.hit, 1.52f, Ease::Out}, {k.follow, 1.32f}, {1, base[L_FWD]}});
            u[L_OUT] = track(t, {{0, base[L_OUT]}, {k.wind, 0.28f}, {k.hit, -0.26f, Ease::Out}, {k.follow, -0.2f}, {1, base[L_OUT]}});
            u[L_ELBOW] = track(t, {{0, base[L_ELBOW]}, {k.wind, 1.25f, windE}, {k.hit, 0.55f, Ease::Out}, {k.follow, 0.72f}, {1, base[L_ELBOW]}});
            u[R_FWD] = track(t, {{0, base[R_FWD]}, {k.wind, -0.14f}, {k.follow, -0.04f}, {1, base[R_FWD]}});
            u[R_OUT] = track(t, {{0, base[R_OUT]}, {k.wind, -0.58f}, {k.follow, -0.52f}, {1, base[R_OUT]}});
            u[R_ELBOW] = track(t, {{0, base[R_ELBOW]}, {k.wind, 0.9f}, {k.follow, 0.8f}, {1, base[R_ELBOW]}});
            u[SPINE_PITCH] += track(t, {{0, 0}, {k.wind, 0.16f, windE}, {k.hit, 0.42f, Ease::Out}, {k.follow, 0.26f}, {1, 0}}) + 0.1f * shudder;
            u[SPINE_ROLL] += track(t, {{0, 0}, {k.wind, 0.1f}, {k.hit, -0.14f, Ease::Out}, {1, 0}});
            u[CROUCH] += track(t, {{0, 0}, {k.wind, -0.1f, windE}, {k.hit, -0.16f, Ease::Out}, {k.follow, -0.1f}, {1, 0}});
            break;
        }
        case Strike::StaffSweep:
            u[CHEST_YAW] = track(t, {{0, 0}, {k.wind, -1.25f, windE}, {k.hit, 0.72f, Ease::Out}, {k.follow, 1.25f}, {1, 0}});
            u[R_FWD] = track(t, {{0, base[R_FWD]}, {k.wind, 1.0f, windE}, {k.hit, 1.32f, Ease::Out}, {k.follow, 0.98f}, {1, base[R_FWD]}});
            u[R_OUT] = track(t, {{0, base[R_OUT]}, {k.wind, -1.55f, windE}, {k.hit, 0.18f, Ease::Out}, {k.follow, 0.78f}, {1, base[R_OUT]}});
            u[R_ELBOW] = track(t, {{0, base[R_ELBOW]}, {k.wind, 0.9f, windE}, {k.hit, 0.15f, Ease::Out}, {k.follow, 0.35f}, {1, base[R_ELBOW]}});
            u[R_TWIST] = track(t, {{0, 0}, {k.wind, 0.3f}, {k.hit, 0.55f}, {k.follow, 0.35f}, {1, 0}});
            u[L_FWD] = track(t, {{0, base[L_FWD]}, {k.wind, 0.6f}, {k.hit, 0.32f, Ease::Out}, {1, base[L_FWD]}});
            u[L_OUT] = track(t, {{0, base[L_OUT]}, {k.wind, 0.25f}, {k.hit, 0.68f, Ease::Out}, {k.follow, 0.58f}, {1, base[L_OUT]}});
            u[SPINE_PITCH] += track(t, {{0, 0}, {k.wind, -0.07f}, {k.hit, 0.2f, Ease::Out}, {k.follow, 0.14f}, {1, 0}});
            u[SPINE_ROLL] += track(t, {{0, 0}, {k.wind, 0.1f}, {k.hit, -0.09f, Ease::Out}, {1, 0}});
            u[CROUCH] += track(t, {{0, 0}, {k.wind, -0.05f}, {k.hit, -0.11f, Ease::Out}, {k.follow, -0.07f}, {1, 0}});
            break;
        case Strike::LanternThrust:
            u[CHEST_YAW] = track(t, {{0, 0}, {k.wind, -0.54f, windE}, {k.hit, 0.38f, Ease::Out}, {k.follow, 0.3f}, {1, 0}});
            u[R_FWD] = track(t, {{0, base[R_FWD]}, {k.wind, 0.78f, windE}, {k.hit, 1.66f, Ease::Out}, {k.follow, 1.52f}, {1, base[R_FWD]}});
            u[R_OUT] = track(t, {{0, base[R_OUT]}, {k.wind, -0.44f, windE}, {k.hit, -0.04f, Ease::Out}, {k.follow, -0.1f}, {1, base[R_OUT]}});
            u[R_ELBOW] = track(t, {{0, base[R_ELBOW]}, {k.wind, 2.0f, windE}, {k.hit, 0.06f, Ease::Out}, {k.follow, 0.18f}, {1, base[R_ELBOW]}});
            u[R_TWIST] = track(t, {{0, 0}, {k.wind, 0.6f}, {k.follow, 0.6f}, {1, 0}});
            u[L_FWD] = track(t, {{0, base[L_FWD]}, {k.wind, 0.5f}, {k.hit, -0.55f, Ease::Out}, {k.follow, -0.38f}, {1, base[L_FWD]}});
            u[L_OUT] = track(t, {{0, base[L_OUT]}, {k.hit, 0.4f, Ease::Out}, {1, base[L_OUT]}});
            u[SPINE_PITCH] += track(t, {{0, 0}, {k.wind, -0.1f}, {k.hit, 0.34f, Ease::Out}, {k.follow, 0.24f}, {1, 0}});
            u[CROUCH] += track(t, {{0, 0}, {k.wind, -0.04f}, {k.hit, -0.12f, Ease::Out}, {k.follow, -0.08f}, {1, 0}});
            break;
        case Strike::CrossSlash:
            u[R_FWD] = track(t, {{0, base[R_FWD]}, {k.wind, 2.65f, windE}, {k.hit, 0.72f, Ease::Out}, {k.follow, 0.5f}, {1, base[R_FWD]}});
            u[R_OUT] = track(t, {{0, base[R_OUT]}, {k.wind, -1.0f, windE}, {k.hit, -1.38f, Ease::Out}, {k.follow, -1.48f}, {1, base[R_OUT]}});
            u[R_ELBOW] = track(t, {{0, base[R_ELBOW]}, {k.wind, 1.2f, windE}, {k.hit, 0.1f, Ease::Out}, {k.follow, 0.25f}, {1, base[R_ELBOW]}});
            u[L_FWD] = track(t, {{0, base[L_FWD]}, {k.wind, 2.65f, windE}, {k.hit, 0.72f, Ease::Out}, {k.follow, 0.5f}, {1, base[L_FWD]}});
            u[L_OUT] = track(t, {{0, base[L_OUT]}, {k.wind, 1.0f, windE}, {k.hit, 1.38f, Ease::Out}, {k.follow, 1.48f}, {1, base[L_OUT]}});
            u[L_ELBOW] = track(t, {{0, base[L_ELBOW]}, {k.wind, 1.2f, windE}, {k.hit, 0.1f, Ease::Out}, {k.follow, 0.25f}, {1, base[L_ELBOW]}});
            u[R_TWIST] = 0;
            u[SPINE_PITCH] += track(t, {{0, 0}, {k.wind, -0.2f, windE}, {k.hit, 0.42f, Ease::Out}, {k.follow, 0.28f}, {1, 0}});
            u[CROUCH] += track(t, {{0, 0}, {k.wind, 0.04f}, {k.hit, -0.16f, Ease::Out}, {k.follow, -0.11f}, {1, 0}});
            break;
        case Strike::RifleShot: {
            const float kick = recoilKick((t - k.hit) * dur);
            addRifleRecoil(u, 1.45f * kick);
            u[CHEST_YAW] += 0.1f * kick;
            u[SPINE_PITCH] += track(t, {{0, 0}, {k.hit, 0.1f}, {k.follow, 0.03f}, {1, 0}});
            u[CROUCH] -= track(t, {{0, 0}, {k.hit, 0.035f}, {k.follow, 0.05f}, {1, 0}});
            break;
        }
        case Strike::RifleVent: {
            const float v = ventHold(t);
            const float fan = std::sin(2 * PI * 3.0f * t) * v;
            u[R_FWD] = lerpf(base[R_FWD], 0.14f, v);
            u[R_OUT] = lerpf(base[R_OUT], -0.28f, v);
            u[R_ELBOW] = lerpf(base[R_ELBOW], 1.40f, v);
            u[R_TWIST] = lerpf(base[R_TWIST], 0.45f, v);
            u[L_FWD] = lerpf(base[L_FWD], 0.65f, v) + 0.1f * fan;
            u[L_OUT] = lerpf(base[L_OUT], 0.30f, v) + 0.15f * fan;
            u[L_ELBOW] = lerpf(base[L_ELBOW], 1.30f, v);
            u[CHEST_YAW] += 0.34f * v;
            u[SPINE_PITCH] += 0.12f * v;
            u[SPINE_ROLL] += 0.1f * v;
            u[CROUCH] -= 0.06f * v;
            break;
        }
    }
    else if (!isSwing(s.action)) switch (s.action) {
        case Action::Dodge: {
            if (dodgesInFigure(s)) break;
            const Dash dd = dashOf(s.dodgeDir);
            const float b = dashBurst(t, s.species), lean = 1.0f + 0.4f * H;
            const float side = dd.left - dd.right;
            auto to = [&](UpperParam i, float v) { u[size_t(i)] = lerpf(u[size_t(i)], v, b); };
            to(R_FWD, dd.fwd * -0.85f + dd.back * 1.35f + (dd.left + dd.right) * 0.35f - 0.45f * H * (dd.fwd + dd.left + dd.right));
            to(L_FWD, dd.fwd * -0.8f + dd.back * 0.55f + (dd.left + dd.right) * 0.2f);
            to(R_ELBOW, dd.fwd * 0.35f + dd.back * 1.55f + (dd.left + dd.right) * 0.7f);
            to(L_ELBOW, dd.fwd * 0.3f + dd.back * 1.05f + (dd.left + dd.right) * 0.6f);
            to(R_OUT, dd.fwd * -0.25f + dd.back * -0.15f + dd.left * -0.55f + dd.right * -0.2f);
            to(L_OUT, dd.fwd * 0.25f + dd.back * 0.1f + dd.right * 0.55f + dd.left * 0.2f);
            to(R_TWIST, 0.0f);
            u[SPINE_PITCH] += b * (0.5f * dd.fwd - 0.3f * dd.back + 0.12f * (dd.left + dd.right)) * lean;
            u[SPINE_ROLL] -= b * 0.32f * side * lean;
            u[CHEST_YAW] += b * 0.2f * side;
            break;
        }
        case Action::Hit: {
            const float r = hitRecoil(t);
            u[SPINE_PITCH] -= r * 0.60f * std::max(0.35f, std::cos(s.hitDir));
            u[CHEST_YAW] += r * 0.72f * std::sin(s.hitDir);
            u[SPINE_ROLL] -= r * 0.28f * std::sin(s.hitDir);
            u[R_FWD] -= r * 0.55f;
            u[L_FWD] += r * 0.58f, u[L_ELBOW] += r * 0.85f;
            u[CROUCH] -= r * 0.08f;
            break;
        }
        case Action::Death: {
            // the blow snaps the torso away from it and flings the arms, they flail in the fall and lie splayed
            const float back = deathBack(s), side = std::sin(s.hitDir), jolt = deathJolt(t);
            const float fling = smooth(0.0f, 0.12f, t), limp = smooth(DEATH_IMPACT, DEATH_IMPACT + 0.25f, t);
            const float flail = bump(0.12f, 0.22f, 0.3f, DEATH_IMPACT + 0.05f, t);
            const float rf = back > 0 ? 2.1f : -0.5f, lf = back > 0 ? 1.9f : -0.4f;  // backwards: arms fly up, forwards: trail
            u[R_FWD] = lerpf(lerpf(u[R_FWD], rf, fling), back > 0 ? 1.7f : 0.2f, limp) + 0.4f * flail;
            u[L_FWD] = lerpf(lerpf(u[L_FWD], lf, fling), back > 0 ? 1.2f : 0.5f, limp) - 0.3f * flail;
            u[R_OUT] = lerpf(lerpf(u[R_OUT], -1.2f, fling), -1.05f, limp);
            u[L_OUT] = lerpf(lerpf(u[L_OUT], 1.3f, fling), 0.85f, limp);
            u[R_ELBOW] = lerpf(lerpf(u[R_ELBOW], 0.25f, fling), 0.5f, limp) + 0.9f * flail;
            u[L_ELBOW] = lerpf(lerpf(u[L_ELBOW], 0.4f, fling), 0.3f, limp) + 0.7f * flail;
            u[R_TWIST] = 0;
            u[SPINE_PITCH] = lerpf(u[SPINE_PITCH], 0.0f, limp) - back * (0.55f * jolt) + (back < 0 ? 0.35f * jolt : 0.0f);
            u[CHEST_YAW] = lerpf(u[CHEST_YAW], 0.0f, fling) - side * (0.7f * jolt + 0.35f * limp);
            u[SPINE_ROLL] += side * 0.3f * deathFall(t);
            break;
        }
        case Action::Cast: {  // off hand: wind back, thrust (shot, throw, heal, whistle); legs keep striding
            const float c = castCurve(t);
            const float wind = std::max(0.0f, -c) / 0.35f;
            const float thrust = std::max(c, 0.0f);
            u[L_FWD] = u[L_FWD] + (1.45f - u[L_FWD]) * c;
            u[L_OUT] = lerpf(u[L_OUT], -0.15f, thrust);
            u[L_ELBOW] = lerpf(u[L_ELBOW], 0.15f, thrust) + 0.8f * wind;
            u[CHEST_YAW] += (s.weapon == uint8_t(Weapon::GreatKatana) ? 0.58f : 0.4f) * c;
            u[SPINE_PITCH] += track(t, {{0, 0}, {0.2f, -0.1f}, {0.4f, 0.1f, Ease::Out}, {1, 0}});
            if (s.weapon == uint8_t(Weapon::GreatKatana)) {
                u[R_FWD] = lerpf(u[R_FWD], -0.18f, thrust);
                u[R_OUT] = lerpf(u[R_OUT], -0.78f, thrust);
                u[R_ELBOW] = lerpf(u[R_ELBOW], 0.42f, thrust);
                u[SPINE_ROLL] += 0.12f * thrust;
            }
            break;
        }
        default: break;
    }
    if (mirrored) u = mirrorUpper(u);
    if (isSwing(s.action)) {
        const float w = swingWeight(s);
        for (size_t i = 0; i < u.size(); ++i) u[i] = lerpf(base0[i], u[i], w);
        if (op.holdInSwing > 0 && strike != Strike::ShieldBash) {  // the shield stays up between and during swings
            const float hold = op.holdInSwing * drawn;
            for (const UpperParam i : {L_FWD, L_OUT, L_ELBOW}) u[size_t(i)] = lerpf(u[size_t(i)], base0[size_t(i)], hold);
        }
    }
    if (s.dyn.init && s.dyn.aimClock > 0 && s.dyn.grip > 0 && !(isSwing(s.action) && strike == Strike::RifleShot))
        for (const auto& [i, v] : aimPose) u[size_t(i)] = v;
    if (s.action == Action::Skill || drawsFigure(s)) layerSkillUpper(u, currentSkillPose(s));
    if (s.stunned && s.action == Action::None) {
        const float sway = std::sin(s.time * 4.3f), nod = std::sin(s.time * 3.1f + 1.0f);
        u[SPINE_PITCH] += 0.3f + 0.05f * nod;
        u[SPINE_ROLL] += 0.12f * sway;
        u[CHEST_YAW] += 0.14f * sway;
        u[R_FWD] = lerpf(u[R_FWD], 0.15f + 0.1f * sway, 0.8f);
        u[R_OUT] = lerpf(u[R_OUT], -0.35f, 0.8f);
        u[R_ELBOW] = lerpf(u[R_ELBOW], 0.35f, 0.8f);
        u[L_FWD] = lerpf(u[L_FWD], 0.2f - 0.1f * sway, 0.8f);
        u[L_OUT] = lerpf(u[L_OUT], 0.4f, 0.8f);
        u[L_ELBOW] = lerpf(u[L_ELBOW], 0.4f, 0.8f);
        u[CROUCH] += 0.05f;
    }
    // jump: arms thrown up at take-off, free arm out for balance in the air
    if (g.jump) {
        const float up = smooth(0.3f, 1.0f, s.vertVel / 7.0f);
        if (!gripsWithBothHands(wp, s.offhand) || drawn < 0.5f) {
            u[L_FWD] = lerpf(u[L_FWD], 0.9f + 0.8f * up, 0.85f);
            u[L_OUT] = 0.6f;
            u[L_ELBOW] = 0.9f - 0.5f * up;
        }
        u[SPINE_PITCH] += 0.12f - 0.2f * up;
        if (s.action == Action::None) u[R_OUT] -= 0.3f * (1 - drawn), u[R_FWD] += (0.3f + 0.6f * up) * (1 - drawn);
    }
    const float flightW = s.dyn.init ? s.dyn.flightW : 0.0f;
    if (flightW > 0.001f) {
        const FlightPosture posture = postureOf(s);
        const float bank = s.dyn.init ? s.dyn.lean.x * FLIGHT_ARM_BANK : 0.0f;
        const float armFwd = lerpf(posture.armFwd, 0.55f, brakeK(s));
        if (!gripsWithBothHands(wp, s.offhand) || drawn < 0.5f) {
            u[L_FWD] = lerpf(u[L_FWD], armFwd, flightW);
            u[L_OUT] = lerpf(u[L_OUT], posture.armOut + bank, flightW);
            u[L_ELBOW] = lerpf(u[L_ELBOW], posture.elbow, flightW);
        }
        if (s.action == Action::None) {
            const float free = flightW * (1 - drawn);
            u[R_FWD] = lerpf(u[R_FWD], armFwd, free);
            u[R_OUT] = lerpf(u[R_OUT], -posture.armOut + bank, free);
            u[R_ELBOW] = lerpf(u[R_ELBOW], posture.elbow, free);
        }
        u[SPINE_PITCH] += posture.chestPitch * flightW;
        u[CHEST_YAW] += posture.chestYaw * flightW;
    }
    const float diveW = s.dyn.init ? s.dyn.diveW : 0.0f;
    if (diveW > 0.001f) {  // arms spread against the wind, swept back when tracking forward
        const float track = flightSpeedK(s), flutter = DIVE_FLUTTER * std::sin(s.dyn.flightClock * DIVE_FLUTTER_RATE);
        const float out = lerpf(1.45f, 0.75f, track), back = lerpf(0.1f, -0.45f, track), elbow = lerpf(0.75f, 0.2f, track);
        u[L_FWD] = lerpf(u[L_FWD], back + flutter, diveW);
        u[L_OUT] = lerpf(u[L_OUT], out - flutter, diveW);
        u[L_ELBOW] = lerpf(u[L_ELBOW], elbow, diveW);
        const float free = diveW * (1 - drawn);
        u[R_FWD] = lerpf(u[R_FWD], back - flutter, free);
        u[R_OUT] = lerpf(u[R_OUT], -out - flutter, free);
        u[R_ELBOW] = lerpf(u[R_ELBOW], elbow, free);
        u[SPINE_PITCH] = lerpf(u[SPINE_PITCH], -0.25f, diveW);
    }
    return u;
}

constexpr float SPRING_SUBSTEP = 1.0f / 240.0f;
void spring(float& x, float& v, float target, float omega, float zeta, float dt) {
    const int steps = std::max(1, int(std::ceil(dt / SPRING_SUBSTEP)));
    const float h = dt / float(steps);
    for (int i = 0; i < steps; ++i) {
        v += (omega * omega * (target - x) - 2.0f * zeta * omega * v) * h;
        x += v * h;
    }
}
void criticalSpring(float& x, float& v, float target, float omega, float dt) {
    const float offset = x - target;
    const float slope = v + omega * offset;
    const float decay = std::exp(-omega * dt);
    x = target + (offset + slope * dt) * decay;
    v = (slope - omega * (offset + slope * dt)) * decay;
}
void clampSpring(float& x, float& v, float lim) {
    if (x > lim) x = lim, v = std::min(v, 0.0f);
    else if (x < -lim) x = -lim, v = std::max(v, 0.0f);
}
void evalQuintic(float x0, float v0, float t, float dur, float& outX, float& outV) {
    if (dur <= 1e-4f || t >= dur) {
        outX = 0.0f;
        outV = 0.0f;
        return;
    }
    const float u = std::clamp(t / dur, 0.0f, 1.0f);
    const float invD = 1.0f / dur;
    const float a3 = -(10.0f * x0 + 6.0f * v0 * dur);
    const float a4 = 15.0f * x0 + 8.0f * v0 * dur;
    const float a5 = -(6.0f * x0 + 3.0f * v0 * dur);
    const float u2 = u * u, u3 = u2 * u, u4 = u3 * u, u5 = u4 * u;
    outX = x0 + v0 * dur * u + a3 * u3 + a4 * u4 + a5 * u5;
    outV = (v0 * dur + 3.0f * a3 * u2 + 4.0f * a4 * u3 + 5.0f * a5 * u4) * invD;
}
bool standingStill(const CharacterState& s) { return !s.airborne && s.action == Action::None && length(s.velocity) < 0.3f; }

enum RagdollNode {
    RN_PELVIS, RN_CHEST, RN_HEAD,
    RN_SH_L, RN_ELB_L, RN_HAND_L,
    RN_SH_R, RN_ELB_R, RN_HAND_R,
    RN_HIP_L, RN_KNEE_L, RN_FOOT_L,
    RN_HIP_R, RN_KNEE_R, RN_FOOT_R
};
static_assert(RN_FOOT_R + 1 == AnimDynamics::RAGDOLL_NODES);

struct RagdollLink {
    int a, b;
    float rest;
    bool minOnly;
};

struct RagdollSpec {
    std::array<int, AnimDynamics::RAGDOLL_NODES> bones{};
    std::array<float, AnimDynamics::RAGDOLL_NODES> radius{};
    std::array<float, AnimDynamics::RAGDOLL_NODES> invMass{};
    std::vector<RagdollLink> links;
};

const RagdollSpec& ragdollSpec() {
    static const RagdollSpec spec = [] {
        const HumanoidRig& r = humanoidRig();
        RagdollSpec s;
        s.bones = {r.pelvis, r.chest, r.head,
                   r.upperArm[0], r.foreArm[0], r.hand[0],
                   r.upperArm[1], r.foreArm[1], r.hand[1],
                   r.thigh[0], r.shin[0], r.foot[0],
                   r.thigh[1], r.shin[1], r.foot[1]};
        s.radius = {0.13f, 0.14f, 0.12f,
                    0.09f, 0.07f, 0.06f,
                    0.09f, 0.07f, 0.06f,
                    0.10f, 0.08f, 0.07f,
                    0.10f, 0.08f, 0.07f};
        s.invMass = {0.45f, 0.40f, 0.85f,
                     0.75f, 1.00f, 1.25f,
                     0.75f, 1.00f, 1.25f,
                     0.60f, 0.90f, 1.15f,
                     0.60f, 0.90f, 1.15f};
        Pose bind;
        bind.rotation.assign(r.skel.size(), Quat{});
        std::vector<Mat4> world;
        computeWorld(r.skel, bind, Mat4{}, world);
        auto joint = [&](int node) {
            const Mat4& m = world[size_t(s.bones[size_t(node)])];
            return Vec3{m.m[12], m.m[13], m.m[14]};
        };
        auto addEq = [&](int a, int b) { s.links.push_back({a, b, length(joint(a) - joint(b)), false}); };
        auto addMin = [&](int a, int b, float scale) { s.links.push_back({a, b, length(joint(a) - joint(b)) * scale, true}); };
        addEq(RN_PELVIS, RN_CHEST);
        addEq(RN_CHEST, RN_HEAD);
        addEq(RN_PELVIS, RN_HIP_L);
        addEq(RN_PELVIS, RN_HIP_R);
        addEq(RN_HIP_L, RN_HIP_R);
        addEq(RN_CHEST, RN_SH_L);
        addEq(RN_CHEST, RN_SH_R);
        addEq(RN_SH_L, RN_SH_R);
        addEq(RN_PELVIS, RN_SH_L);
        addEq(RN_PELVIS, RN_SH_R);
        addEq(RN_CHEST, RN_HIP_L);
        addEq(RN_CHEST, RN_HIP_R);
        addEq(RN_SH_L, RN_ELB_L);
        addEq(RN_ELB_L, RN_HAND_L);
        addEq(RN_SH_R, RN_ELB_R);
        addEq(RN_ELB_R, RN_HAND_R);
        addEq(RN_HIP_L, RN_KNEE_L);
        addEq(RN_KNEE_L, RN_FOOT_L);
        addEq(RN_HIP_R, RN_KNEE_R);
        addEq(RN_KNEE_R, RN_FOOT_R);
        addMin(RN_PELVIS, RN_HEAD, 0.84f);
        addMin(RN_HIP_L, RN_SH_R, 0.86f);
        addMin(RN_HIP_R, RN_SH_L, 0.86f);
        addMin(RN_HEAD, RN_SH_L, 0.72f);
        addMin(RN_HEAD, RN_SH_R, 0.72f);
        addMin(RN_HIP_L, RN_FOOT_L, 0.40f);
        addMin(RN_HIP_R, RN_FOOT_R, 0.40f);
        addMin(RN_SH_L, RN_HAND_L, 0.34f);
        addMin(RN_SH_R, RN_HAND_R, 0.34f);
        s.links.push_back({RN_KNEE_L, RN_KNEE_R, 0.14f, true});
        s.links.push_back({RN_FOOT_L, RN_FOOT_R, 0.12f, true});
        return s;
    }();
    return spec;
}

Quat quatFromBasis(Vec3 x, Vec3 y, Vec3 z) {
    const float tr = x.x + y.y + z.z;
    Quat q;
    if (tr > 0.0f) {
        const float s = std::sqrt(tr + 1.0f) * 2.0f;
        q = {(y.z - z.y) / s, (z.x - x.z) / s, (x.y - y.x) / s, 0.25f * s};
    } else if (x.x > y.y && x.x > z.z) {
        const float s = std::sqrt(std::max(1.0f + x.x - y.y - z.z, 1e-6f)) * 2.0f;
        q = {0.25f * s, (y.x + x.y) / s, (z.x + x.z) / s, (y.z - z.y) / s};
    } else if (y.y > z.z) {
        const float s = std::sqrt(std::max(1.0f + y.y - x.x - z.z, 1e-6f)) * 2.0f;
        q = {(y.x + x.y) / s, 0.25f * s, (z.y + y.z) / s, (z.x - x.z) / s};
    } else {
        const float s = std::sqrt(std::max(1.0f + z.z - x.x - y.y, 1e-6f)) * 2.0f;
        q = {(z.x + x.z) / s, (z.y + y.z) / s, 0.25f * s, (x.y - y.x) / s};
    }
    const float len = std::sqrt(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w);
    return len > 1e-6f ? Quat{q.x / len, q.y / len, q.z / len, q.w / len} : Quat{};
}

Quat frameFromUpAndLeft(Vec3 upDir, Vec3 leftDir) {
    Vec3 y = normalize(upDir);
    if (length(y) < 1e-4f) y = {0, 1, 0};
    Vec3 x = leftDir - y * dot(leftDir, y);
    if (length(x) < 1e-4f) x = std::abs(y.x) < 0.9f ? Vec3{1, 0, 0} : Vec3{0, 0, 1};
    x = normalize(x);
    Vec3 z = normalize(cross(x, y));
    x = normalize(cross(y, z));
    return quatFromBasis(x, y, z);
}

float ragdollFloorLocalY(const CharacterState& s, const Ground* ground, Vec3 localPos, float scale, float invScale, float cy, float sy) {
    if (!ground) return 0.0f;
    const float wx = s.pos.x + (localPos.x * cy + localPos.z * sy) * scale;
    const float wz = s.pos.z + (-localPos.x * sy + localPos.z * cy) * scale;
    return (ground->height(wx, wz) - s.pos.y) * invScale;
}

void initRagdoll(CharacterState& s, const Ground* ground) {
    AnimDynamics& d = s.dyn;
    const HumanoidRig& r = humanoidRig();
    const RagdollSpec& spec = ragdollSpec();
    CharacterState snap = s;
    snap.action = Action::None;
    snap.actionTime = 0.0f;
    snap.dyn.ragdollActive = false;
    Ground flatGround;
    const Ground& g = ground ? *ground : flatGround;
    thread_local Pose initPose;
    thread_local std::vector<Mat4> world;
    Mat4 root;
    HumanoidAnimator().evaluate(snap, g, initPose, root);
    computeWorld(r.skel, initPose, Mat4{}, world);
    const float cy = std::cos(s.yaw), sy = std::sin(s.yaw);
    const float scale = std::max(0.3f, s.scale), invScale = 1.0f / scale;
    const Vec3 localVel{(s.velocity.x * cy - s.velocity.y * sy) * invScale, s.vertVel * invScale, (s.velocity.x * sy + s.velocity.y * cy) * invScale};
    const Vec3 blowDir{-std::sin(s.hitDir), 0.0f, -std::cos(s.hitDir)};
    const float hitStrength = std::clamp(1.0f + std::abs(d.hitPitchVel) * 0.08f + std::abs(d.hitYawVel) * 0.06f, 0.85f, 1.8f);
    const float sideTorque = std::sin(s.hitDir) * 1.1f * hitStrength;
    constexpr float REF_DT = 1.0f / 120.0f;
    for (int i = 0; i < AnimDynamics::RAGDOLL_NODES; ++i) {
        const Mat4& m = world[size_t(spec.bones[size_t(i)])];
        Vec3 p{m.m[12], m.m[13], m.m[14]};
        const float floorY = ragdollFloorLocalY(s, ground, p, scale, invScale, cy, sy);
        p.y = std::max(p.y, floorY + spec.radius[size_t(i)]);
        float impulse = 2.0f;
        float upPop = 0.45f;
        if (i == RN_CHEST || i == RN_HEAD || i == RN_SH_L || i == RN_SH_R) impulse = 3.2f, upPop = 0.95f;
        else if (i == RN_ELB_L || i == RN_ELB_R || i == RN_HAND_L || i == RN_HAND_R) impulse = 2.8f, upPop = 1.15f;
        else if (i == RN_KNEE_L || i == RN_KNEE_R) impulse = 1.1f, upPop = 0.2f;
        else if (i == RN_FOOT_L || i == RN_FOOT_R) impulse = 0.35f, upPop = 0.05f;
        Vec3 twist{0, 0, 0};
        if (i == RN_SH_L || i == RN_ELB_L || i == RN_HAND_L) twist.z -= sideTorque;
        else if (i == RN_SH_R || i == RN_ELB_R || i == RN_HAND_R) twist.z += sideTorque;
        const Vec3 vel = localVel + blowDir * (impulse * hitStrength) + Vec3{0, upPop * hitStrength, 0} + twist;
        d.ragdollPos[size_t(i)] = p;
        d.ragdollPrev[size_t(i)] = p - vel * REF_DT;
    }
    d.ragdollActive = true;
    d.ragdollTime = 0.0f;
}

void stepRagdoll(CharacterState& s, float dt, const Ground* ground) {
    AnimDynamics& d = s.dyn;
    if (!d.ragdollActive) initRagdoll(s, ground);
    const RagdollSpec& spec = ragdollSpec();
    const float scale = std::max(0.3f, s.scale), invScale = 1.0f / scale;
    const float cy = std::cos(s.yaw), sy = std::sin(s.yaw);
    constexpr float MAX_SUB_DT = 1.0f / 120.0f;
    const float clampedDt = std::min(dt, 0.05f);
    const int substeps = std::max(1, int(std::ceil(clampedDt / MAX_SUB_DT)));
    const float h = clampedDt / float(substeps);
    const float gravityY = -14.5f * invScale;
    constexpr int SOLVER_ITERS = 6;
    for (int step = 0; step < substeps; ++step) {
        d.ragdollTime += h;
        const float settle = smooth(0.75f, 1.5f, d.ragdollTime);
        const float airDrag = lerpf(0.993f, 0.94f, settle);
        for (int i = 0; i < AnimDynamics::RAGDOLL_NODES; ++i) {
            const Vec3 cur = d.ragdollPos[size_t(i)];
            Vec3 vel = (cur - d.ragdollPrev[size_t(i)]) * airDrag;
            const float floorY = ragdollFloorLocalY(s, ground, cur, scale, invScale, cy, sy) + spec.radius[size_t(i)];
            if (cur.y <= floorY + 0.015f) {
                const float friction = lerpf(0.76f, 0.45f, settle);
                vel.x *= friction;
                vel.z *= friction;
                if (std::abs(vel.y) < 0.008f) vel.y = 0.0f;
            }
            d.ragdollPrev[size_t(i)] = cur;
            d.ragdollPos[size_t(i)] = cur + vel + Vec3{0, gravityY * h * h, 0};
        }
        for (int it = 0; it < SOLVER_ITERS; ++it) {
            for (const RagdollLink& lnk : spec.links) {
                Vec3& pa = d.ragdollPos[size_t(lnk.a)];
                Vec3& pb = d.ragdollPos[size_t(lnk.b)];
                const Vec3 delta = pb - pa;
                const float dist = length(delta);
                if (dist < 1e-5f) continue;
                if (lnk.minOnly && dist >= lnk.rest) continue;
                const float wa = spec.invMass[size_t(lnk.a)], wb = spec.invMass[size_t(lnk.b)];
                const float diff = (dist - lnk.rest) / (dist * (wa + wb));
                pa += delta * (diff * wa);
                pb -= delta * (diff * wb);
            }
            const Vec3 pelvisLeft = normalize(d.ragdollPos[RN_HIP_L] - d.ragdollPos[RN_HIP_R]);
            const Vec3 pelvisUp = normalize(d.ragdollPos[RN_CHEST] - d.ragdollPos[RN_PELVIS]);
            const Vec3 pelvisFwd = normalize(cross(pelvisLeft, pelvisUp));
            if (length(pelvisFwd) > 0.5f) {
                constexpr int HIP[2] = {RN_HIP_L, RN_HIP_R};
                constexpr int KNEE[2] = {RN_KNEE_L, RN_KNEE_R};
                constexpr int FOOT[2] = {RN_FOOT_L, RN_FOOT_R};
                for (int side = 0; side < 2; ++side) {
                    const Vec3 mid = (d.ragdollPos[size_t(HIP[side])] + d.ragdollPos[size_t(FOOT[side])]) * 0.5f;
                    const float bend = dot(d.ragdollPos[size_t(KNEE[side])] - mid, pelvisFwd);
                    if (bend < -0.02f) d.ragdollPos[size_t(KNEE[side])] += pelvisFwd * (-0.02f - bend) * 0.5f;
                }
            }
            for (int i = 0; i < AnimDynamics::RAGDOLL_NODES; ++i) {
                Vec3& p = d.ragdollPos[size_t(i)];
                const float floorY = ragdollFloorLocalY(s, ground, p, scale, invScale, cy, sy) + spec.radius[size_t(i)];
                if (p.y < floorY) {
                    const float vy = p.y - d.ragdollPrev[size_t(i)].y;
                    p.y = floorY;
                    if (vy < -0.015f) d.ragdollPrev[size_t(i)].y = floorY + vy * 0.12f;
                    else d.ragdollPrev[size_t(i)].y = floorY;
                }
                const float horiz = std::sqrt(p.x * p.x + p.z * p.z);
                if (horiz > 6.0f) {
                    const float k = 6.0f / horiz;
                    p.x *= k;
                    p.z *= k;
                }
            }
        }
    }
}

void evaluateRagdoll(const CharacterState& s, const HumanoidRig& r, Pose& p, Mat4& root) {
    const auto& pos = s.dyn.ragdollPos;
    const Vec3 pelvisBase = r.skel.bones()[size_t(r.pelvis)].offset;
    const Vec3 torsoUp = pos[RN_CHEST] - pos[RN_PELVIS];
    const Quat pelvisQ = frameFromUpAndLeft(torsoUp, pos[RN_HIP_L] - pos[RN_HIP_R]);
    const Quat chestWorldQ = frameFromUpAndLeft(torsoUp, pos[RN_SH_L] - pos[RN_SH_R]);
    const Quat torsoRel = pelvisQ.conjugate() * chestWorldQ;
    const Quat spineQ = Quat::slerp(Quat{}, torsoRel, 0.5f);
    const Quat chestQ = spineQ.conjugate() * torsoRel;
    p.rootOffset = pos[RN_PELVIS] - pelvisBase;
    p.rotation[size_t(r.pelvis)] = pelvisQ;
    p.rotation[size_t(r.spine)] = spineQ;
    p.rotation[size_t(r.chest)] = chestQ;
    const Vec3 neckDir = chestWorldQ.conjugate().rotate(normalize(pos[RN_HEAD] - pos[RN_CHEST]));
    const Quat headRel = fromTo({0, 1, 0}, neckDir);
    const Quat neckQ = Quat::slerp(Quat{}, headRel, 0.45f);
    p.rotation[size_t(r.neck)] = neckQ;
    p.rotation[size_t(r.head)] = neckQ.conjugate() * headRel;
    constexpr int SH[2] = {RN_SH_L, RN_SH_R};
    constexpr int ELB[2] = {RN_ELB_L, RN_ELB_R};
    constexpr int HAND[2] = {RN_HAND_L, RN_HAND_R};
    constexpr int HIP[2] = {RN_HIP_L, RN_HIP_R};
    constexpr int KNEE[2] = {RN_KNEE_L, RN_KNEE_R};
    constexpr int FOOT[2] = {RN_FOOT_L, RN_FOOT_R};
    for (int side = 0; side < 2; ++side) {
        p.rotation[size_t(r.shoulder[size_t(side)])] = Quat{};
        const Vec3 uaDir = chestWorldQ.conjugate().rotate(normalize(pos[size_t(ELB[side])] - pos[size_t(SH[side])]));
        const Quat uaQ = fromTo({0, -1, 0}, uaDir);
        const Quat uaWorld = chestWorldQ * uaQ;
        const Vec3 faDir = uaWorld.conjugate().rotate(normalize(pos[size_t(HAND[side])] - pos[size_t(ELB[side])]));
        const Quat faQ = fromTo({0, -1, 0}, faDir);
        p.rotation[size_t(r.upperArm[size_t(side)])] = uaQ;
        p.rotation[size_t(r.foreArm[size_t(side)])] = faQ;
        p.rotation[size_t(r.hand[size_t(side)])] = Quat{};
        const Vec3 thDir = pelvisQ.conjugate().rotate(normalize(pos[size_t(KNEE[side])] - pos[size_t(HIP[side])]));
        const Quat thQ = fromTo({0, -1, 0}, thDir);
        const Quat thWorld = pelvisQ * thQ;
        const Vec3 shDir = thWorld.conjugate().rotate(normalize(pos[size_t(FOOT[side])] - pos[size_t(KNEE[side])]));
        const Quat shQ = fromTo({0, -1, 0}, shDir);
        p.rotation[size_t(r.thigh[size_t(side)])] = thQ;
        p.rotation[size_t(r.shin[size_t(side)])] = shQ;
        p.rotation[size_t(r.foot[size_t(side)])] = rx(0.32f);
    }
    root = Mat4::translate(s.pos) * Mat4::rotate(ry(s.yaw)) * Mat4::scale({s.scale, s.scale, s.scale});
}
}  // namespace

namespace {
constexpr float CLIP_REGION_OMEGA = 9.0f;
constexpr float CLIP_ARM_OMEGA = 5.0f;
constexpr float CLIP_DODGE_OMEGA = 24.0f;
constexpr float CLIP_FADE_INTO_ACTION = 0.2f;
constexpr float CLIP_FADE_CHAIN = 0.3f;
constexpr float CLIP_FADE_OUT_OF_ACTION = 0.3f;
constexpr float CLIP_DRAW_HANDOVER = 0.3f;
constexpr float LAND_CLIP_TOUCHDOWN = 0.1f;
constexpr float LAND_CLIP_HOLD = 0.2f;
constexpr float LAND_CLIP_FADE = 0.35f;
constexpr float LAND_CLIP_MIN_FALL = 2.0f;
constexpr float LAND_CLIP_FULL_FALL = 8.0f;
constexpr float HIT_CLIP_TAIL = 0.75f;
constexpr float ANKLE_HEIGHT = 0.08f;
constexpr float TOE_ROLL_RISE = 0.13f;
constexpr float NO_FADE = 10.0f;
constexpr float DRAW_REACH_RISE = 0.15f;
constexpr float DRAW_REACH_FALL_FROM = 0.85f;
constexpr float HEAVY_SWING_DROP = 0.07f, STANDING_LEG_REACH = 0.993f, STRIDING_LEG_REACH = 0.97f;
constexpr float STANDING_HIP_EASE = 0.010f, STRIDING_HIP_EASE = 0.04f;
/** Blends two leg lengths (shares of the straight leg) so that the knee angle changes evenly: it goes with the root of what is missing to the full length. */
float evenlyBending(float straighter, float softer, float amount) {
    const float missing = lerpf(std::sqrt(1.0f - straighter), std::sqrt(1.0f - softer), amount);
    return 1.0f - missing * missing;
}
constexpr float HEAVY_LUNGE_STEP = 0.2f;
constexpr float TRANSITION_HANDOVER_FROM = 0.5f;
constexpr float START_SPEED = 0.3f;
constexpr float SWING_RAMP_TIME = 0.34f;
constexpr float START_FOOT_FLOOR = 0.55f;
constexpr float FREE_HAND_FOLLOW = 0.45f;
constexpr float RIFLE_SHIFT_RATE = 1.55f, RIFLE_BARREL_LATE = 0.7f;

bool clipsActive() { return clipAnimationEnabled() && humanoidClips().hasLocomotion(); }

bool shieldBashStep(const CharacterState& s) { return s.attackStyle == AttackStyle::SabreShield && s.attackStep == 2; }

bool dualCleaverSwing(const CharacterState& s) { return s.attackStyle == AttackStyle::DualCleaver && isSwing(s.action); }

struct ClipRegions {
    float torso = 0;
    std::array<float, 2> arm{};
};

float leftHandBusy(const CharacterState& s, float drawnK) {
    const WeaponAnimProfile& wp = weaponAnimProfile(s.weapon);
    const bool busy = s.offhand != 0 || gripsWithBothHands(wp, s.offhand) || wp.rest == WeaponRest::Shouldered;
    return busy ? drawnK : 0.0f;
}

float holsterReach(float weaponDrawn) { return smooth(0.0f, DRAW_REACH_RISE, weaponDrawn) * (1.0f - smooth(DRAW_REACH_FALL_FROM, 1.0f, weaponDrawn)); }

ClipRegions clipRegionTargets(const CharacterState& s) {
    ClipRegions r;
    if (!clipsActive()) return r;
    if (s.action == Action::Dodge || s.action == Action::Death || s.action == Action::Skill || s.stunned || flightPose(s) || divePose(s) || dualCleaverSwing(s)) return r;
    r.torso = 1.0f - holsterReach(s.weaponDrawn);
    const ActionClip a = actionClipOf(humanoidClips(s.feminine), s);
    const bool posed = a.valid() && !a.additive;
    const float drawnK = smooth(0.0f, CLIP_DRAW_HANDOVER, s.weaponDrawn);
    if (weaponAnimProfile(s.weapon).rest == WeaponRest::Shouldered) r.torso = std::min(r.torso, 1.0f - drawnK);
    const float shieldHold = offhandAnimProfile(s.offhand).holdInSwing * drawnK;
    if (posed && isSwing(s.action)) {
        r.arm[1] = weaponAnimProfile(s.weapon).rest == WeaponRest::Shouldered ? 0.0f : 1.0f;
        r.arm[0] = shieldBashStep(s) || a.mirror ? 1.0f : 1.0f - std::max(shieldHold, leftHandBusy(s, drawnK));
        return r;
    }
    r.arm[1] = 1.0f - drawnK;
    r.arm[0] = posed && s.action == Action::Cast ? 1.0f : 1.0f - leftHandBusy(s, drawnK);
    return r;
}

struct ClipScratch {
    Pose body, sample, idle, armed, action, prev, air;
    ClipScratch()
        : body(humanoidRig().skel.size()), sample(body.rotation.size()), idle(body.rotation.size()), armed(body.rotation.size()), action(body.rotation.size()),
          prev(body.rotation.size()), air(body.rotation.size()) {}
};
ClipScratch& clipScratch() {
    thread_local ClipScratch scratch;
    return scratch;
}

struct ClipLayer {
    bool active = false;
    float torsoW = 0, airLegW = 0;
    std::array<float, 2> armW{};
    ClipFeet feet{};
    const Pose* body = nullptr;
    const Pose* air = nullptr;
};

ClipFoot mixFoot(const ClipFoot& a, const ClipFoot& b, float w) {
    return {lerpf(a.x, b.x, w), lerpf(a.z, b.z, w), lerpf(a.ankleY, b.ankleY, w), lerpf(a.pitch, b.pitch, w), lerpf(a.support, b.support, w)};
}
void mixFeet(ClipFeet& into, const ClipFeet& other, float w) {
    for (size_t side = 0; side < 2; ++side) into[side] = mixFoot(into[side], other[side], w);
}

void warpStride(ClipFeet& feet, const LocoClip& loco, float scale, Vec2 dir) {
    for (size_t side = 0; side < 2; ++side) {
        ClipFoot& f = feet[side];
        const float centre = loco.strideCentre[side], along = (f.z - centre) * scale;
        f.x += dir.x * along;
        f.z = centre + dir.y * along;
    }
}

const AnimClip* armedIdleOf(const HumanoidClips& c, const CharacterState& s) {
    return offhandAnimProfile(s.offhand).holdInSwing > 0 && c.idleShield ? c.idleShield : c.idleArmed;
}

void sampleIdle(const HumanoidClips& c, const CharacterState& s, float time, ClipScratch& sc) {
    sampleClip(*c.loco[size_t(LocoGait::Idle)].clip, time, sc.sample);
    const AnimClip* armed = armedIdleOf(c, s);
    const float drawnK = smooth(0.5f, 1.0f, s.weaponDrawn);
    if (!armed || drawnK <= 0) return;
    sampleClip(*armed, s.time, sc.armed);
    blendInto(sc.sample, sc.armed, drawnK);
}

void leaveIdle(const Pose& idle, float ramp, Pose& pose) {
    const float amount = smooth(0.0f, 1.0f, ramp);
    const HumanoidRig& r = humanoidRig();
    for (const int bone : {r.spine, r.chest, r.neck, r.head, r.shoulder[0], r.shoulder[1], r.upperArm[0], r.upperArm[1], r.foreArm[0], r.foreArm[1], r.hand[0], r.hand[1]}) {
        const size_t i = size_t(bone);
        pose.rotation[i] = Quat::slerp(idle.rotation[i], pose.rotation[i], amount);
    }
}

float toeRollRise(float pitch) { return TOE_ROLL_RISE * std::sin(std::abs(pitch)); }

void softenFirstStep(ClipFeet& feet, float ramp) {
    const float amount = START_FOOT_FLOOR + (1.0f - START_FOOT_FLOOR) * ramp;
    for (ClipFoot& f : feet) {
        const float lift = f.ankleY - ANKLE_HEIGHT - toeRollRise(f.pitch);
        f.pitch *= amount;
        f.ankleY = ANKLE_HEIGHT + lift * amount + toeRollRise(f.pitch);
    }
}

ClipFeet composeLocomotion(const HumanoidClips& c, const CharacterState& s, const Gait& g, float heavy, ClipScratch& sc) {
    const LocoBlend blend = locoBlend(c, g.speed, g.moveK, s.walkPhase, s.time);
    const float ramp = s.dyn.init ? s.dyn.swingAmp : 1.0f;
    if (ramp < 1.0f) {
        sampleIdle(c, s, blend.time[size_t(LocoGait::Idle)], sc);
        sc.idle.rotation = sc.sample.rotation;
    }
    ClipFeet feet{};
    float total = 0;
    for (size_t gait = 0; gait < LOCO_GAITS; ++gait) {
        const float w = blend.weight[gait];
        if (w <= 0) continue;
        const LocoClip& loco = c.loco[gait];
        if (gait == size_t(LocoGait::Idle)) sampleIdle(c, s, blend.time[gait], sc);
        else sampleClip(*loco.clip, blend.time[gait], sc.sample);
        if (gait != size_t(LocoGait::Idle) && ramp < 1.0f) leaveIdle(sc.idle, ramp, sc.sample);
        ClipFeet f = clipFeetOf(sc.sample);
        if (gait != size_t(LocoGait::Idle)) {
            warpStride(f, loco, clipStrideScale(loco, g.speed, heavy), g.dir);
            if (ramp < 1.0f) softenFirstStep(f, ramp);
        }
        total += w;
        const float share = w / total;
        if (share >= 1.0f) {
            sc.body.rotation = sc.sample.rotation;
            sc.body.rootOffset = sc.sample.rootOffset;
            feet = f;
        } else {
            blendInto(sc.body, sc.sample, share);
            mixFeet(feet, f, share);
        }
    }
    return feet;
}

float landingWeight(const CharacterState& s, const Gait& g) {
    const AnimDynamics& d = s.dyn;
    if (!d.init || d.landClock >= LAND_CLIP_HOLD + LAND_CLIP_FADE) return 0;
    const float fall = smooth(LAND_CLIP_MIN_FALL, LAND_CLIP_FULL_FALL, d.landFall);
    return fall * (1.0f - crossFadeWeight(d.landClock - LAND_CLIP_HOLD, LAND_CLIP_FADE)) * (1.0f - g.moveK);
}

void layerLanding(const HumanoidClips& c, const CharacterState& s, const Gait& g, ClipScratch& sc, ClipFeet& feet) {
    const float w = c.jumpLand ? landingWeight(s, g) : 0.0f;
    if (w <= 0) return;
    sampleClip(*c.jumpLand, LAND_CLIP_TOUCHDOWN + s.dyn.landClock, sc.sample);
    blendInto(sc.body, sc.sample, w);
    mixFeet(feet, clipFeetOf(sc.sample), w);
}

void sampleSlot(const HumanoidClips& c, int clip, float time, bool mirror, Pose& out) {
    sampleClip(*clipAt(c, clip), time, out);
    if (mirror) mirrorPose(out);
}

float actionPoseWeight(const CharacterState& s, ClipScratch& sc) {
    const HumanoidClips& c = humanoidClips(s.feminine);
    const AnimDynamics& d = s.dyn;
    const ActionClip cur = actionClipOf(c, s);
    const bool curPosed = cur.valid() && !cur.additive;
    const float fade = d.init ? crossFadeWeight(d.clipFade, d.clipFadeDur) : 1.0f;
    const bool prevPosed = d.init && fade < 1.0f && clipAt(c, d.clipPrev.clip) && !d.clipPrev.additive;
    if (curPosed) sampleSlot(c, clipIndexOf(c, cur.clip), cur.time, cur.mirror, sc.action);
    if (!prevPosed) return curPosed ? fade : 0.0f;
    sampleSlot(c, d.clipPrev.clip, d.clipPrev.time, d.clipPrev.mirror, sc.prev);
    if (!curPosed) {
        sc.action.rotation = sc.prev.rotation;
        sc.action.rootOffset = sc.prev.rootOffset;
        return 1.0f - fade;
    }
    blendInto(sc.prev, sc.action, fade);
    sc.action.rotation = sc.prev.rotation;
    sc.action.rootOffset = sc.prev.rootOffset;
    return 1.0f;
}

std::array<int, 4> leftArmBones(const HumanoidRig& r) { return {r.shoulder[0], r.upperArm[0], r.foreArm[0], r.hand[0]}; }

bool swingClipPlaying(const CharacterState& s) {
    const AnimDynamics& d = s.dyn;
    const AnimClip* outgoing = d.init ? clipAt(humanoidClips(s.feminine), d.clipPrev.clip) : nullptr;
    return isSwing(s.action) || (outgoing && !outgoing->events.empty());
}

float freeHandFollow(const CharacterState& s) {
    const bool freeHandSwing = swingClipPlaying(s) && s.offhand == 0 && !shieldBashStep(s) && !dualCleaverSwing(s);
    return freeHandSwing ? FREE_HAND_FOLLOW : 1.0f;
}

void layerAction(const CharacterState& s, const Gait& g, ClipScratch& sc, ClipFeet& feet) {
    const float w = actionPoseWeight(s, sc);
    if (w <= 0) return;
    const HumanoidRig& r = humanoidRig();
    const float lowerW = w * (1.0f - g.moveK);
    const Quat actionChest = sc.action.rotation[size_t(r.pelvis)] * sc.action.rotation[size_t(r.spine)];
    const Quat spineBefore = sc.body.rotation[size_t(r.spine)];
    const Quat pelvisBefore = sc.body.rotation[size_t(r.pelvis)];
    const Vec3 rootBefore = sc.body.rootOffset;
    std::array<Quat, 4> leftArmBefore;
    for (size_t i = 0; i < leftArmBones(r).size(); ++i) leftArmBefore[i] = sc.body.rotation[size_t(leftArmBones(r)[i])];
    blendInto(sc.body, sc.action, w);
    const float follow = freeHandFollow(s);
    for (size_t i = 0; i < leftArmBones(r).size(); ++i) {
        Quat& q = sc.body.rotation[size_t(leftArmBones(r)[i])];
        q = Quat::slerp(leftArmBefore[i], q, follow);
    }
    sc.body.rotation[size_t(r.pelvis)] = Quat::slerp(pelvisBefore, sc.action.rotation[size_t(r.pelvis)], lowerW);
    sc.body.rotation[size_t(r.spine)] = Quat::slerp(spineBefore, sc.body.rotation[size_t(r.pelvis)].conjugate() * actionChest, w);
    sc.body.rootOffset = rootBefore + (sc.action.rootOffset - rootBefore) * lowerW;
    mixFeet(feet, clipFeetOf(sc.action), lowerW);
}

float transitionWeight(const AnimClip& clip, float time) {
    return 1.0f - smooth(TRANSITION_HANDOVER_FROM, 1.0f, time / std::max(clip.duration(), 1e-3f));
}

void layerTransition(const HumanoidClips& c, const CharacterState& s, ClipScratch& sc) {
    const AnimClip* clip = s.dyn.init ? clipAt(c, s.dyn.transClip) : nullptr;
    if (!clip) return;
    sampleClip(*clip, s.dyn.transTime, sc.sample);
    sampleClip(*clip, 0.0f, sc.prev);
    addAdditive(sc.body, sc.sample, sc.prev, transitionWeight(*clip, s.dyn.transTime));
}

void layerAir(const HumanoidClips& c, const CharacterState& s, float airW, ClipScratch& sc, ClipLayer& layer) {
    if (!c.jumpAir || airW <= 0) return;
    sampleClip(*c.jumpAir, s.dyn.init ? s.dyn.airClock : 0.0f, sc.air);
    const float flightW = s.dyn.init ? s.dyn.flightW : 0.0f;
    layer.airLegW = (1.0f - flightW) * (1.0f - (s.dyn.init ? s.dyn.diveW : 0.0f));
    layer.air = &sc.air;
    blendInto(sc.body, sc.air, airW);
}

ClipLayer clipLayerOf(const CharacterState& s, const Gait& g, float heavy, float airW) {
    ClipLayer layer;
    if (!clipsActive()) return layer;
    const HumanoidClips& c = humanoidClips(s.feminine);
    ClipScratch& sc = clipScratch();
    layer.active = true;
    layer.feet = composeLocomotion(c, s, g, heavy, sc);
    layerLanding(c, s, g, sc, layer.feet);
    layerTransition(c, s, sc);
    layerAction(s, g, sc, layer.feet);
    layerAir(c, s, airW, sc, layer);
    layer.body = &sc.body;
    const ClipRegions target = clipRegionTargets(s);
    layer.torsoW = s.dyn.init ? s.dyn.clipTorsoW : target.torso;
    layer.armW = s.dyn.init ? s.dyn.clipArmW : target.arm;
    return layer;
}

void applyHitClip(const CharacterState& s, Pose& p) {
    if (!clipsActive()) return;
    const HumanoidClips& c = humanoidClips(s.feminine);
    const ActionClip hit = actionClipOf(c, s);
    if (!hit.valid() || !hit.additive) return;
    ClipScratch& sc = clipScratch();
    sampleClip(*hit.clip, hit.time, sc.sample);
    sampleClip(*hit.clip, 0.0f, sc.prev);
    const float u = hit.time / std::max(hit.clip->duration(), 1e-3f);
    const float w = 1.0f - smooth(HIT_CLIP_TAIL, 1.0f, u);
    const HumanoidRig& r = humanoidRig();
    for (const int bone : {r.spine, r.chest, r.neck, r.head, r.shoulder[0], r.shoulder[1], r.upperArm[0], r.upperArm[1], r.foreArm[0], r.foreArm[1]}) {
        const size_t i = size_t(bone);
        p.rotation[i] = p.rotation[i] * Quat::slerp(Quat{}, sc.prev.rotation[i].conjugate() * sc.sample.rotation[i], w);
    }
}

float regionOmega(const CharacterState& s, float armOmega) { return (s.action == Action::Dodge || flightPose(s) || divePose(s)) ? CLIP_DODGE_OMEGA : armOmega; }

void beginTransition(AnimDynamics& d, const HumanoidClips& c, const AnimClip* clip) {
    if (!clip) return;
    d.transClip = clipIndexOf(c, clip);
    d.transTime = 0.0f;
}

void stepTransition(CharacterState& s, float dt) {
    AnimDynamics& d = s.dyn;
    const HumanoidClips& c = humanoidClips(s.feminine);
    const AnimClip* active = clipAt(c, d.transClip);
    d.transTime += dt;
    if (active && d.transTime >= active->duration()) d.transClip = -1;
    if (s.airborne || s.action != Action::None) {
        d.transClip = -1;
        return;
    }
    d.swingAmp = std::min(d.swingAmp + dt / SWING_RAMP_TIME, 1.0f);
    if (length(d.lastVel) < START_SPEED && length(s.velocity) >= START_SPEED) {
        beginTransition(d, c, c.startRun);
        d.swingAmp = 0.0f;
    }
}

void stepClipState(CharacterState& s, float dt, bool actionChanged) {
    AnimDynamics& d = s.dyn;
    const HumanoidClips& c = humanoidClips(s.feminine);
    const ActionClip cur = actionClipOf(c, s);
    if (actionChanged) {
        d.clipPrev = d.clipCur;
        d.clipPrev.time += dt * d.clipPrev.rate;
        d.clipFade = 0;
        d.clipFadeDur = d.clipPrev.clip < 0 ? CLIP_FADE_INTO_ACTION : cur.valid() ? CLIP_FADE_CHAIN : CLIP_FADE_OUT_OF_ACTION;
    } else {
        d.clipPrev.time += dt * d.clipPrev.rate;
        d.clipFade = std::min(d.clipFade + dt, NO_FADE);
    }
    d.clipCur = {clipIndexOf(c, cur.clip), cur.time, cur.rate, cur.mirror, cur.additive};
    const ClipRegions target = clipRegionTargets(s);
    criticalSpring(d.clipTorsoW, d.clipTorsoWVel, target.torso, regionOmega(s, CLIP_REGION_OMEGA), dt);
    d.clipTorsoW = std::clamp(d.clipTorsoW, 0.0f, 1.0f);
    for (size_t side = 0; side < 2; ++side) {
        criticalSpring(d.clipArmW[side], d.clipArmWVel[side], target.arm[side], regionOmega(s, CLIP_ARM_OMEGA), dt);
        d.clipArmW[side] = std::clamp(d.clipArmW[side], 0.0f, 1.0f);
    }
    stepTransition(s, dt);
    d.airClock = s.airborne && !d.wasAirborne ? 0.0f : std::min(d.airClock + dt, NO_FADE);
    const bool touchDown = d.wasAirborne && !s.airborne;
    if (touchDown) d.landFall = std::max(-d.lastVertVel, 0.0f);
    d.landClock = touchDown ? 0.0f : std::min(d.landClock + dt, NO_FADE);
}

void initClipState(CharacterState& s) {
    AnimDynamics& d = s.dyn;
    const HumanoidClips& c = humanoidClips(s.feminine);
    const ActionClip cur = actionClipOf(c, s);
    d.clipCur = {clipIndexOf(c, cur.clip), cur.time, cur.rate, cur.mirror, cur.additive};
    d.clipPrev = {};
    d.clipFade = NO_FADE;
    const ClipRegions target = clipRegionTargets(s);
    d.clipTorsoW = target.torso;
    d.clipArmW = target.arm;
    d.landClock = NO_FADE;
}

Quat withClip(const Quat& procedural, const Quat& clip, float w) { return w > 0 ? Quat::slerp(procedural, clip, w) : procedural; }

Quat armWithClip(const Quat& procedural, const Quat& clip, float w) {
    if (w <= 0) return procedural;
    const Quat raised = fwd(0.5f * PI);
    const bool otherWayRound = clip.x * raised.x + clip.w * raised.w < 0;
    return Quat::slerpAsGiven(procedural, otherWayRound ? Quat{-clip.x, -clip.y, -clip.z, -clip.w} : clip, w);
}
}  // namespace

void applyHitImpulse(CharacterState& s, float hitDir, float force) {
    AnimDynamics& d = s.dyn;
    const float f = std::clamp(force, 0.15f, 1.5f);
    const float c = std::cos(hitDir), sn = std::sin(hitDir);
    d.hitPitchVel -= c * 6.8f * f;
    d.hitRollVel -= sn * 4.6f * f;
    d.hitYawVel += sn * 7.2f * f;
    d.hitHeadPitchVel -= c * 9.0f * f;
    d.hitHeadYawVel += sn * 9.2f * f;
    constexpr float GRAVITY_REF = 9.81f;
    constexpr float COM_HEIGHT = 0.95f;
    constexpr float STUMBLE_THRESHOLD = 0.30f;
    const float omega = std::sqrt(GRAVITY_REF / COM_HEIGHT);
    const float pushSpeed = f * 1.4f;
    const float captureOffset = pushSpeed / omega;
    if (captureOffset > STUMBLE_THRESHOLD && !s.airborne && s.action != Action::Dodge && s.action != Action::Death) {
        d.stumbleTime = 0.0f;
        d.stumbleSide = sn >= 0.0f ? 1 : 0;
        const float stepLen = std::clamp(captureOffset * 0.65f, 0.18f, 0.32f);
        d.stumbleOffset = {sn * stepLen, -c * stepLen};
    }
}

void stepAnimation(CharacterState& s, float dt, const Ground* ground) {
    AnimDynamics& d = s.dyn;
    const Gait g = gaitOf(s);
    const Upper target = upperTarget(s, g);
    if (!d.init) {
        d = AnimDynamics{};
        d.init = true;
        d.pose = target;
        d.lastVel = s.velocity;
        d.lastYaw = s.yaw;
        d.wasAirborne = s.airborne;
        d.lastVertVel = s.vertVel;
        d.airW = g.jump ? 1.0f : 0.0f;
        d.aim = rifleAim(s);
        d.aimClock = d.aim > 0 ? 0.7f : 0.0f;
        d.scope = wantedScope(s, d.aim);
        d.grip = smooth(0.85f, 1.0f, d.aim);
        d.tuck = g.jump ? jumpTuck(s.vertVel) : 0.0f;
        d.idleW = standingStill(s) ? 1.0f : 0.0f;
        d.stride = actorStanceTravel(g.speed, heavyInHand(s)) * g.plantK;
        d.gaitSpeed = g.speed;
        d.gaitDir = g.dir;
        d.dashDir = s.dodgeDir;
        const DashFeet df = dashFeet(d.dashDir, 0.0f, loadoutHeaviness(s.weapon, s.offhand), s.species);
        d.dashFoot = {df.foot[0], df.foot[1]};
        d.dashSupport = {df.support[0], df.support[1]};
        d.dashLean = df.lean;
        d.lastAction = s.action;
        d.lastAttackStep = s.attackStep;
        d.lastAbility = s.ability;
        d.lastSkillAnim = s.skillAnim;
        initClipState(s);
        if (s.action == Action::Death) initRagdoll(s, ground);
        return;
    }
    if (dt <= 0) return;
    if (s.action == Action::Death) {
        stepRagdoll(s, dt, ground);
        d.lastAction = s.action;
        d.lastVel = s.velocity;
        d.lastYaw = s.yaw;
        return;
    }
    d.ragdollActive = false;
    const bool actionChanged = s.action != d.lastAction || s.attackStep != d.lastAttackStep || s.ability != d.lastAbility || s.skillAnim != d.lastSkillAnim;
    if (actionChanged && s.action != Action::Death) {
        constexpr float LARGEST_CARRY = 3.2f;
        const float dur = isSwing(s.action) ? std::min(0.10f, animActionLength(s) * 0.3f) : 0.18f;
        for (size_t i = 0; i < target.size(); ++i) {
            float qx = 0.0f, qv = 0.0f;
            evalQuintic(d.inertOff[i], d.inertVel[i], d.inertTime, d.inertDur, qx, qv);
            const float prevPos = d.pose[i] + qx;
            const float prevVel = d.poseVel[i] + qv;
            const float nextBase = lerpf(d.pose[i], target[i], 0.5f);
            d.pose[i] = nextBase;
            d.poseVel[i] = 0.0f;
            d.inertOff[i] = std::clamp(prevPos - nextBase, -LARGEST_CARRY, LARGEST_CARRY);
            d.inertVel[i] = std::clamp(prevVel, -18.0f, 18.0f);
        }
        d.inertTime = 0.0f;
        d.inertDur = std::max(dur, 0.04f);
    }
    d.inertTime = std::min(d.inertTime + dt, d.inertDur);
    stepClipState(s, dt, actionChanged);
    carryBlowOver(d, s, actionChanged, dt);
    float omega = 30.0f, zeta = 0.72f;
    if (s.species == Species::Automaton) omega = 34.0f, zeta = 1.0f;
    else if (s.species == Species::Ratfolk) omega = 38.0f, zeta = 0.62f;
    const bool swing = isSwing(s.action) || s.action == Action::Skill;
    const SkillPose skill = currentSkillPose(s);
    const bool skillTravels = travellingInSkill(s);
    for (size_t i = 0; i < target.size(); ++i) {
        const bool arm = i == R_FWD || i == R_OUT || i == R_ELBOW || i == R_TWIST || i == CHEST_YAW;
        spring(d.pose[i], d.poseVel[i], target[i], swing && arm ? omega * 1.45f : omega, zeta, dt);
    }
    const bool striking = swing || s.action == Action::Hit || s.action == Action::Cast;
    const auto& v = d.poseVel;
    stepFollowThrough(d.follow, {v[CHEST_YAW], v[SPINE_PITCH], {v[L_FWD], v[R_FWD]}, {v[L_OUT], v[R_OUT]}, {v[L_ELBOW], v[R_ELBOW]}}, striking ? 1.0f : CALM_FOLLOW, dt);
    const float speedNow = length(s.velocity);
    d.peakSpeed = std::max(speedNow, d.peakSpeed * std::exp(-dt * 2.5f));
    if (!s.airborne && s.action == Action::None && d.peakSpeed > 2.6f && speedNow < 0.9f && d.stopTime >= d.stopDur) {
        d.stopTime = 0.0f;
        d.stopLead = s.walkPhase < 0.5f ? 0 : 1;
        d.stopDir = d.gaitDir;
        beginTransition(d, humanoidClips(s.feminine), humanoidClips(s.feminine).stopRun);
        d.landVel -= BRAKE_DIP_SPEED;
        d.peakSpeed = 0.0f;
    }
    d.stopTime = std::min(d.stopTime + dt, d.stopDur);
    const float lastSpeed = length(d.lastVel);
    if (!s.airborne && s.action == Action::None && speedNow > 1.8f && lastSpeed > 1.8f && d.pivotTime >= d.pivotDur) {
        const float turnCos = dot(s.velocity * (1.0f / speedNow), d.lastVel * (1.0f / lastSpeed));
        if (turnCos < -0.17f) {
            d.pivotTime = 0.0f;
            const float cross2 = d.lastVel.x * s.velocity.y - d.lastVel.y * s.velocity.x;
            d.pivotSign = cross2 >= 0.0f ? 1.0f : -1.0f;
            d.landVel -= 0.7f;
        }
    }
    d.pivotTime = std::min(d.pivotTime + dt, d.pivotDur);
    spring(d.hitPitch, d.hitPitchVel, 0.0f, 18.0f, 0.58f, dt);
    spring(d.hitRoll, d.hitRollVel, 0.0f, 18.0f, 0.58f, dt);
    spring(d.hitYaw, d.hitYawVel, 0.0f, 18.0f, 0.58f, dt);
    spring(d.hitHeadPitch, d.hitHeadPitchVel, 0.0f, 22.0f, 0.55f, dt);
    spring(d.hitHeadYaw, d.hitHeadYawVel, 0.0f, 22.0f, 0.55f, dt);
    clampSpring(d.hitPitch, d.hitPitchVel, 0.45f);
    clampSpring(d.hitRoll, d.hitRollVel, 0.40f);
    clampSpring(d.hitYaw, d.hitYawVel, 0.45f);
    clampSpring(d.hitHeadPitch, d.hitHeadPitchVel, 0.45f);
    clampSpring(d.hitHeadYaw, d.hitHeadYawVel, 0.45f);
    d.stumbleTime = std::min(d.stumbleTime + dt, d.stumbleDur);
    d.lastAction = s.action;
    d.lastAttackStep = s.attackStep;
    d.lastAbility = s.ability;
    d.lastSkillAnim = s.skillAnim;
    const Vec2 acc = (s.velocity - d.lastVel) * (1.0f / dt);
    const float accFwd = acc.x * std::sin(s.yaw) + acc.y * std::cos(s.yaw);
    const float yawRate = std::remainder(s.yaw - d.lastYaw, 2 * PI) / dt;
    Vec2 lean{std::clamp(yawRate * g.speed * LEAN_BANK_GAIN, -LEAN_BANK_MAX, LEAN_BANK_MAX), std::clamp(accFwd * 0.012f, -LEAN_BRAKE_MAX, 0.3f)};
    if (s.airborne || s.action == Action::Dodge || s.action == Action::Death || skillTravels) lean = {0, 0};
    const bool flying = flightPose(s);
    if (flying) {
        lean.x = std::clamp(yawRate * speedNow * FLIGHT_BANK_GAIN, -FLIGHT_BANK_MAX, FLIGHT_BANK_MAX);
        lean.y = lerpf(FLIGHT_PITCH_MAX * flightSpeedK(s), BRAKE_PITCH, brakeK(s));
    }
    const bool diving = divePose(s);
    if (diving) lean.x = std::clamp(yawRate * speedNow * DIVE_BANK_GAIN, -DIVE_BANK_MAX, DIVE_BANK_MAX);
    spring(d.diveW, d.diveWVel, diving ? 1.0f : 0.0f, DIVE_BLEND_OMEGA, 1.0f, dt);
    d.diveW = std::clamp(d.diveW, 0.0f, 1.0f);
    spring(d.lean.x, d.leanVel.x, lean.x, flying ? FLIGHT_LEAN_OMEGA : LEAN_OMEGA, flying ? FLIGHT_LEAN_ZETA : 0.8f, dt);
    spring(d.lean.y, d.leanVel.y, lean.y, flying ? FLIGHT_LEAN_OMEGA : LEAN_OMEGA, flying ? FLIGHT_LEAN_ZETA : 0.5f, dt);
    spring(d.flightW, d.flightWVel, flying ? 1.0f : 0.0f, FLIGHT_BLEND_OMEGA, 1.0f, dt);
    d.flightW = std::clamp(d.flightW, 0.0f, 1.0f);
    if (flying) d.airtime += dt;
    else if (d.flightW < 0.01f) d.airtime = 0;
    d.flightClock = std::fmod(d.flightClock + dt * FLIGHT_PADDLE_RATE, 2.0f * PI);
    d.breathPhase = std::fmod(d.breathPhase + dt * (1.55f + 0.85f * std::clamp(s.momentum, 0.0f, 1.0f)), 2.0f * PI);
    d.momentumSmooth += (std::clamp(s.momentum, 0.0f, 1.0f) - d.momentumSmooth) * (1.0f - std::exp(-dt * 7.5f));
    const float moveTwistW = (s.airborne || s.action == Action::Dodge || s.action == Action::Death || skillTravels)
                                 ? 0.0f
                                 : smoothRange(0.4f, 2.5f, speedNow);
    const float pelvisTwistGoal = std::clamp(0.42f * d.gaitDir.x * (0.4f + 0.6f * d.gaitDir.y) * moveTwistW, -0.36f, 0.36f);
    spring(d.pelvisTwist, d.pelvisTwistVel, pelvisTwistGoal, 12.0f, 1.0f, dt);
    // landing compression scaled by the fall speed, short springy recovery
    if (d.wasAirborne && !s.airborne) d.landVel -= std::min(std::max(-d.lastVertVel, 0.0f), 14.0f) * 0.5f;
    spring(d.land, d.landVel, 0.0f, 15.0f, 0.55f, dt);
    d.land = std::max(d.land, -0.28f);
    // stride: eases in on start-up and out on stops; equals the shared stride relation at a steady speed (no sliding)
    // dash: its leg weight springs (a dash cut by an attack or a new dash blends out instead of popping)
    if (s.action == Action::Dodge) {
        const float dur = animActionLength(s);
        d.dashT = std::clamp(s.actionTime / dur, 0.0f, 1.0f);
        d.dashDir = s.dodgeDir;
    }
    // rifle: shouldered on a shot, held between shots and through the vent, lowered 0.7 s after the last one;
    // a dash, a hit, a cast or death take the rifle down at once
    if ((classSwing(s) && s.attackStyle == AttackStyle::Rifle) || skill.rifleAim) d.aimClock = 0.7f;
    else if (s.action != Action::None) d.aimClock = 0.0f;
    else d.aimClock = std::max(0.0f, d.aimClock - dt);
    spring(d.aim, d.aimVel, d.aimClock > 0 ? 1.0f : 0.0f, 28.0f, 1.0f, dt);  // snapped up in ~0.1 s
    d.aim = std::clamp(d.aim, 0.0f, 1.0f);
    spring(d.scope, d.scopeVel, wantedScope(s, d.aim), SCOPE_OMEGA, 1.0f, dt);
    d.scope = std::clamp(d.scope, 0.0f, 1.0f);
    {
        const bool isRifle = weaponAnimProfile(s.weapon).rest == WeaponRest::Shouldered;
        const bool vent = ventsSteam(s);
        const float tv = vent ? std::clamp(s.actionTime / animActionLength(s), 0.0f, 1.0f) : 0.0f;
        const bool skillLetsGo = s.action == Action::Skill && !skill.rifleGrip;
        const bool busyFree = s.action == Action::Dodge || s.action == Action::Cast || s.action == Action::Death || s.action == Action::Hit || s.stunned;
        const float aimGrip = d.aimClock > 0 && (!vent || tv > 0.97f) && !skillLetsGo ? smooth(0.85f, 1.0f, d.aim) : 0.0f;
        const float readyGrip = isRifle && s.weaponDrawn > 0.65f && (!vent || tv > 0.97f) && !skillLetsGo && !busyFree ? smooth(0.65f, 0.98f, s.weaponDrawn) : 0.0f;
        const float gripT = std::max(aimGrip, readyGrip);
        spring(d.grip, d.gripVel, gripT, gripT < d.grip ? 26.0f : 14.0f, 1.0f, dt);
        d.grip = std::clamp(d.grip, 0.0f, 1.0f);
        if (gripT == 0 && d.grip < 0.002f) d.grip = d.gripVel = 0;
    }
    spring(d.dashW, d.dashWVel, s.action == Action::Dodge && !dodgesInFigure(s) ? dashLegEnvelope(d.dashT) : 0.0f, 45.0f, 1.0f, dt);
    d.dashW = std::clamp(d.dashW, 0.0f, 1.0f);
    {
        const DashFeet df = dashFeet(d.dashDir, d.dashT, loadoutHeaviness(s.weapon, s.offhand), s.species);
        for (size_t i = 0; i < 2; ++i) {
            spring(d.dashFoot[i].x, d.dashFootVel[i].x, df.foot[i].x, 40.0f, 1.0f, dt);
            spring(d.dashFoot[i].y, d.dashFootVel[i].y, df.foot[i].y, 40.0f, 1.0f, dt);
            spring(d.dashFoot[i].z, d.dashFootVel[i].z, df.foot[i].z, 40.0f, 1.0f, dt);
            spring(d.dashFoot[i].w, d.dashFootVel[i].w, df.foot[i].w, 40.0f, 1.0f, dt);
            d.dashSupport[i] += (df.support[i] - d.dashSupport[i]) * (1.0f - std::exp(-dt * 30.0f));
        }
        spring(d.dashLean.x, d.dashLeanVel.x, df.lean.x, 30.0f, 1.0f, dt);
        spring(d.dashLean.y, d.dashLeanVel.y, df.lean.y, 30.0f, 1.0f, dt);
    }
    if (s.action != Action::Dodge && !skillTravels) {
        const float k = 1.0f - std::exp(-dt * GAIT_EASE_RATE);
        d.gaitSpeed += (length(s.velocity) - d.gaitSpeed) * k;
        if (length(s.velocity) > 0.05f) {  // turns ease the stride direction; a reversal passes through a short stride
            const Vec2 gd = d.gaitDir + (localDir(s) - d.gaitDir) * k;
            const float gl = length(gd);
            if (gl > 1e-3f) d.gaitDir = gd * (1.0f / gl);
        }
        spring(d.stride, d.strideVel, actorStanceTravel(g.speed, heavyInHand(s)) * g.plantK, STRIDE_OMEGA, 1.0f, dt);
    }
    d.stride = std::max(d.stride, 0.0f);
    // legs: ground IK <-> airborne pose
    if (g.jump) d.tuck = jumpTuck(s.vertVel);  // held on landing: the air pose fades out instead of popping straight
    spring(d.airW, d.airWVel, g.jump ? 1.0f : 0.0f, 28.0f, 1.0f, dt);
    d.airW = std::clamp(d.airW, 0.0f, 1.0f);
    // idle layer: fades in slowly when standing, out quickly when moving; its clock keeps running while it fades
    // out (so a variant never cuts off) and restarts once the layer is gone
    const bool still = standingStill(s);
    d.idleW += ((still ? 1.0f : 0.0f) - d.idleW) * (1.0f - std::exp(-dt * (still ? IDLE_FADE_IN_RATE : IDLE_FADE_OUT_RATE)));
    if (still || d.idleW > 0.02f) d.stillClock += dt;
    else d.stillClock = 0;
    d.look += (std::clamp(s.lookW, 0.0f, 1.0f) - d.look) * (1.0f - std::exp(-dt * 6.0f));
    d.wasAirborne = s.airborne;
    d.lastVertVel = s.vertVel;
    d.lastVel = s.velocity;
    d.lastYaw = s.yaw;
}

namespace {
/** Right hand position and orientation in chest space (rig offsets). */
void rightHand(const HumanoidRig& r, const std::vector<Bone>& b, const Quat& sh, const Quat& ua, const Quat& fa, const Quat& hd, Vec3& pos, Quat& rot) {
    const Quat q1 = sh * ua, q2 = q1 * fa;
    pos = b[size_t(r.shoulder[1])].offset + sh.rotate(b[size_t(r.upperArm[1])].offset) + q1.rotate(b[size_t(r.foreArm[1])].offset) +
          q2.rotate(b[size_t(r.hand[1])].offset);
    rot = q2 * hd;
}

/** Two-bone IK of an arm (0 left, 1 right) in chest space onto `target`, the hand matching `handRot`; elbow points out and down. */
void armIK(const HumanoidRig& r, const std::vector<Bone>& b, size_t side, const Quat& sh, Vec3 target, const Quat& handRot, Quat& ua, Quat& fa, Quat& hd) {
    const float l1 = -b[size_t(r.foreArm[side])].offset.y, l2 = -b[size_t(r.hand[side])].offset.y;
    const Vec3 a = b[size_t(r.shoulder[side])].offset + sh.rotate(b[size_t(r.upperArm[side])].offset);
    Vec3 to = sh.conjugate().rotate(target - a);  // shoulder frame
    float dist = length(to);
    const Vec3 dir = dist > 1e-4f ? to * (1.0f / dist) : Vec3{0, -1, 0};
    // soft reach limit (as in solveLeg): the elbow eases straight instead of snapping when the grip overreaches
    const float full = l1 + l2, soft0 = 0.9f * full;
    if (dist > soft0) dist = soft0 + 0.09f * full * std::tanh((dist - soft0) / (0.09f * full));
    dist = std::max(dist, std::abs(l1 - l2) + 1e-3f);
    const float cosE = std::clamp((l1 * l1 + l2 * l2 - dist * dist) / (2 * l1 * l2), -1.0f, 1.0f);
    const float bend = PI - std::acos(cosE);
    fa = fwd(bend);
    const Vec3 h0 = Vec3{0, -l1, 0} + fa.rotate({0, -l2, 0});
    Quat q = fromTo(normalize(h0), dir);
    // twist about the shoulder-hand axis so the elbow points out (+X) and down
    const Vec3 e = q.rotate({0, -l1, 0});
    const Vec3 pole = normalize(Vec3{side == 0 ? 1.0f : -1.0f, -0.6f, -0.2f});
    const Vec3 ep = e - dir * dot(e, dir), pp = pole - dir * dot(pole, dir);
    if (length(ep) > 1e-4f && length(pp) > 1e-4f) {
        const Vec3 en = normalize(ep), pn = normalize(pp);
        const float ang = std::atan2(dot(cross(en, pn), dir), dot(en, pn));
        q = Quat::axisAngle(dir, ang) * q;
    }
    ua = q;
    hd = (sh * ua * fa).conjugate() * handRot;
}

/** Way from the wrist of the right hand to that of the left, both closed around the same shaft. */
Vec3 offHandAlongHilt(float offGrip) { return Vec3{0, 0, offGrip} + gripInPalm(1) - gripInPalm(0); }

const Quat PALM_UNDER_FORE_END = ry(0.93f) * rz(-0.5f * PI);
constexpr Vec3 WRIST_UNDER_FORE_END{0.05f, -0.075f, -0.065f};
constexpr Vec3 AIMING_EYE{-0.031f, 0.102f, 0.085f};
constexpr float SCOPE_HEIGHT = 0.074f, EYEPIECE_BEHIND_GRIP = 0.11f, EYE_RELIEF = 0.045f, SCOPE_KICKBACK = 0.035f;

/** Where the grip hand holds the rifle (chest space) so that the aiming eye looks through its scope along `rifle`. */
Vec3 gripBehindScope(const HumanoidRig& r, const Pose& p, const Quat& rifle, float kick) {
    const auto& b = r.skel.bones();
    const Vec3 eye = b[size_t(r.neck)].offset + p.rotation[size_t(r.neck)].rotate(b[size_t(r.head)].offset + p.rotation[size_t(r.head)].rotate(AIMING_EYE));
    return eye - rifle.rotate({0, SCOPE_HEIGHT, -EYEPIECE_BEHIND_GRIP - EYE_RELIEF + SCOPE_KICKBACK * kick});
}

/** How a long sword is held in both hands: the upper hand in chest space, the blade against the heading of the body. */
struct SwordGuard {
    Vec3 hand;
    float pitch, lean;
};
constexpr SwordGuard SWORD_BEFORE_THE_BODY{{-0.03f, 0.03f, 0.37f}, 0.98f, 0.10f};
constexpr SwordGuard SWORD_AT_THE_SHOULDER{{-0.11f, 0.05f, 0.21f}, 1.75f, 0.32f};
constexpr float SWORD_SWAY = 0.02f;
constexpr Quat WRIST_ON_GUARD{0.33f, -0.37f, -0.22f, 0.84f};

/** The same turn written so that a blend towards it always goes round the same way, also when it is nearly half a circle off. */
Quat onTheSideOf(const Quat& usual, const Quat& q) { return q.x * usual.x + q.y * usual.y + q.z * usual.z + q.w * usual.w < 0 ? Quat{-q.x, -q.y, -q.z, -q.w} : q; }
constexpr float HILT_OUT_OF_REACH_FROM = 1.02f, HILT_OUT_OF_REACH = 1.2f;

SwordGuard swordGuardAt(float runK, float sway) {
    const SwordGuard &still = SWORD_BEFORE_THE_BODY, &running = SWORD_AT_THE_SHOULDER;
    return {still.hand + (running.hand - still.hand) * runK, lerpf(still.pitch, running.pitch, runK) + SWORD_SWAY * sway, lerpf(still.lean, running.lean, runK)};
}

Quat bladeOf(const SwordGuard& guard) { return rz(guard.lean) * rx(-guard.pitch); }

float offHandNotCasting(const CharacterState& s) {
    if (s.action != Action::Cast) return 1.0f;
    const float length = animActionLength(s);
    return 1.0f - bump(0.0f, 0.12f, 0.85f, 1.0f, length > 0 ? std::clamp(s.actionTime / length, 0.0f, 1.0f) : 0.0f);
}

/** A long blade leaves its guard at once and swings back into it without haste. */
float backOnGuard(const CharacterState& s) {
    const bool dodges = dodgesInFigure(s);
    if (!isSwing(s.action) && !dodges) return 1.0f;
    const float leaves = dodges ? 0.05f : 0.13f, returns = dodges ? DODGE_RECOVERY : 0.22f;
    const float length = animActionLength(s);
    return 1.0f - smooth(0.0f, leaves, s.actionTime) * (1.0f - smooth(length - returns, length, s.actionTime));
}

/** 0..1: how firmly the off hand holds a two-handed weapon in the current action. */
float holdOfBothHands(const CharacterState& s) {
    const WeaponAnimProfile& wp = weaponAnimProfile(s.weapon);
    if (!gripsWithBothHands(wp, s.offhand) || wp.rest == WeaponRest::Shouldered) return 0.0f;
    const SkillPose skill = currentSkillPose(s);
    const float letsGo = drawsFigure(s) && s.dyn.init ? 0.0f : skill.weight * skill.offhandFree;
    return smooth(0.72f, 0.98f, std::clamp(s.weaponDrawn, 0.0f, 1.0f)) * offHandNotCasting(s) * (1.0f - std::clamp(std::max(letsGo, s.dyn.init ? s.dyn.freeW : 0.0f), 0.0f, 1.0f));
}
}  // namespace

void keepBothHandsOnHilt(const Skeleton& body, const CharacterState& s, Pose& pose) {
    const float hold = s.action == Action::Death ? 0.0f : holdOfBothHands(s);
    if (hold <= 0.001f) return;
    const HumanoidRig& r = humanoidRig();
    const std::vector<Bone>& bones = body.bones();
    const auto turned = [&](int bone) -> Quat& { return pose.rotation[size_t(bone)]; };
    Vec3 hand;
    Quat handRot;
    rightHand(r, bones, turned(r.shoulder[1]), turned(r.upperArm[1]), turned(r.foreArm[1]), turned(r.hand[1]), hand, handRot);
    const Vec3 onHilt = hand + handRot.rotate(offHandAlongHilt(weaponAnimProfile(s.weapon).offGrip));
    const Quat collarbone = turned(r.shoulder[0]);
    const Vec3 joint = bones[size_t(r.shoulder[0])].offset + collarbone.rotate(bones[size_t(r.upperArm[0])].offset);
    const float armLength = length(bones[size_t(r.foreArm[0])].offset) + length(bones[size_t(r.hand[0])].offset);
    const float w = hold * (1.0f - smooth(HILT_OUT_OF_REACH_FROM, HILT_OUT_OF_REACH, length(onHilt - joint) / armLength));
    if (w <= 0.001f) return;
    Quat ua, fa, hd;
    armIK(r, bones, 0, collarbone, onHilt, handRot, ua, fa, hd);
    turned(r.upperArm[0]) = Quat::slerp(turned(r.upperArm[0]), ua, w);
    turned(r.foreArm[0]) = Quat::slerp(turned(r.foreArm[0]), fa, w);
    turned(r.hand[0]) = Quat::slerp(turned(r.hand[0]), hd, w);
}

ArmPose reachWithArm(size_t side, const Quat& collarbone, Vec3 wrist, const Quat& handTurn) {
    const HumanoidRig& r = humanoidRig();
    ArmPose arm;
    armIK(r, r.skel.bones(), side, collarbone, wrist, handTurn, arm.upper, arm.fore, arm.hand);
    return arm;
}

void HumanoidAnimator::evaluate(const CharacterState& s, const Ground& ground, Pose& p, Mat4& root) const {
    const HumanoidRig& r = humanoidRig();
    p.rotation.assign(r.skel.size(), Quat{});
    p.rootOffset = {};
    if (s.action == Action::Death && s.dyn.ragdollActive) {
        evaluateRagdoll(s, r, p, root);
        return;
    }
    const AnimDynamics& d = s.dyn;
    const Gait g = gaitOf(s);
    Upper u = d.init ? d.pose : upperTarget(s, g);
    if (d.init && d.inertTime < d.inertDur) {
        for (size_t i = 0; i < u.size(); ++i) {
            float qx = 0.0f, qv = 0.0f;
            evalQuintic(d.inertOff[i], d.inertVel[i], d.inertTime, d.inertDur, qx, qv);
            u[i] += qx;
        }
    }
    const WeaponAnimProfile& wp = weaponAnimProfile(s.weapon);
    const SpeciesStyle& st = speciesStyle(s.species);
    const float H = loadoutHeaviness(s.weapon, s.offhand);  // a tower shield makes a light sabre heavy
    const float drawn = std::clamp(s.weaponDrawn, 0.0f, 1.0f);
    const float heavyHeld = heavyInHand(s);
    const float scale = std::max(0.3f, s.scale), inv = 1.0f / scale;  // the pose is scaled with the root
    const float dur = animActionLength(s);
    const float t = dur > 0 ? std::clamp(s.actionTime / dur, 0.0f, 1.0f) : 0;
    const float sw = swingWeight(s);
    const SwingKeys keys = swingKeysOf(s, H);
    const Strike strike = strikeOf(s).kind;
    const StrikeBody body = isSwing(s.action) && !drawsFigure(s) ? strikeBody(strike) : StrikeBody{0, 0};
    const float airW = d.init ? d.airW : (g.jump ? 1.0f : 0.0f);
    const bool dodgeNow = s.action == Action::Dodge && !dodgesInFigure(s);
    const float dashLegW = d.init ? d.dashW : (dodgeNow ? dashLegEnvelope(t) : 0.0f);
    const bool dodging = dashLegW > 1e-4f;
    const float dt0 = d.init ? d.dashT : t;  // dash time (held while the dash blends out)
    // the gait (hip swing, bob, stride) fades out under the dash: it has its own legs and torso
    const SkillPose skill = currentSkillPose(s);
    const float skillLegW = skill.weight * skill.legOverride;
    const LowerBody left = leftOfBlow(d);
    const float castW = s.action == Action::Skill ? skill.weight : 0.0f, posedW = std::max(castW, d.init ? d.figureW : drawsFigure(s) ? 1.0f : 0.0f);
    const float speed = g.speed, moveK = g.moveK * (1.0f - dashLegW) * (1.0f - skillLegW), runK = g.runK, ph = g.ph;
    DashFeet dfeet = dashFeet(s.dodgeDir, dt0, H, s.species);
    if (d.init) {
        for (size_t i = 0; i < 2; ++i) dfeet.foot[i] = d.dashFoot[i], dfeet.support[i] = d.dashSupport[i];
        dfeet.lean = d.dashLean;
    }
    const float deathW = s.action == Action::Death ? smooth(0.0f, 0.15f, t) : 0.0f;
    const float lookW = d.init ? d.look : std::clamp(s.lookW, 0.0f, 1.0f);
    const ClipLayer clip = clipLayerOf(s, g, heavyHeld, airW);

    // ---- idle layer: breathing, weight shift, glances, combat stance, variants, species flavour
    IdleInput ii;
    ii.seed = s.seed;
    ii.species = s.species;
    ii.time = s.time;
    ii.stillClock = d.stillClock;
    ii.weight = d.init ? d.idleW : (standingStill(s) ? 1.0f : 0.0f);
    ii.combat = smooth(0.5f, 1.0f, drawn);
    ii.heavy = heavyHeld;
    IdlePose id = idleLayer(ii);
    const float readyIdle = ii.weight * smooth(0.5f, 1.0f, drawn);
    const float phase0 = float(s.seed % 11) * 0.6f;
    if (readyIdle > 0.001f) {
        if (wp.rest == WeaponRest::Upright) {
            id.spineRoll += 0.075f * readyIdle;
            id.hipShift -= 0.028f * readyIdle;
            id.hipRoll += 0.034f * readyIdle;
            id.rFwd += 0.04f * std::sin(s.time * 1.3f + phase0) * readyIdle;
        } else if (wp.rest == WeaponRest::Shouldered) {
            const float breath = std::sin(s.time * 1.9f + phase0);
            id.chestYaw -= 0.14f * readyIdle;
            id.spinePitch += 0.03f * readyIdle;
            const float shift = std::sin(s.time * RIFLE_SHIFT_RATE + phase0), follow = std::sin(s.time * RIFLE_SHIFT_RATE + phase0 - RIFLE_BARREL_LATE);
            const float spring = std::sin(2.0f * (s.time * RIFLE_SHIFT_RATE + phase0));
            const float hips = s.feminine ? 1.4f : 1.0f;
            id.hipShift += 0.030f * hips * shift * readyIdle;
            id.hipRoll += 0.040f * hips * shift * readyIdle;
            id.crouch += (0.022f + 0.014f * spring) * readyIdle;
            id.spinePitch += 0.022f * follow * readyIdle;
            id.chestYaw += 0.060f * follow * readyIdle;
            id.rFwd += (0.025f * breath + 0.045f * follow) * readyIdle;
            id.lFwd += (0.025f * breath + 0.045f * follow) * readyIdle;
            id.footFwd[0] += 0.06f * readyIdle;
            id.footFwd[1] -= 0.05f * readyIdle;
        } else if (offhandAnimProfile(s.offhand).dual) {
            const float pulse = std::sin(s.time * 3.4f + phase0);
            id.crouch += (0.032f + 0.012f * pulse) * readyIdle;
            id.spinePitch += 0.07f * readyIdle;
            id.rFwd += (0.28f + 0.055f * pulse) * readyIdle;
            id.lFwd += (0.12f - 0.055f * pulse) * readyIdle;
            id.rElbow += 0.6f * readyIdle;
            id.lElbow += 0.6f * readyIdle;
            id.rOut -= 0.05f * readyIdle;
            id.lOut += 0.05f * readyIdle;
            id.hipShift += 0.016f * std::sin(s.time * 1.7f + phase0) * readyIdle;
        } else if (s.offhand == uint8_t(Offhand::TowerShield) || s.offhand == uint8_t(Offhand::RiotShield)) {
            const float heave = std::sin(s.time * 1.55f + phase0);
            id.crouch += 0.024f * readyIdle;
            id.chestYaw += 0.12f * readyIdle;
            id.lFwd += 0.04f * heave * readyIdle;
            id.lElbow -= 0.035f * heave * readyIdle;
            id.rFwd -= 0.025f * heave * readyIdle;
            id.footSide[0] += 0.045f * readyIdle;
            id.footSide[1] -= 0.045f * readyIdle;
        }
    }

    const float steadyAim = std::max(rifleScope(s), rifleAim(s)), armsFree = 1.0f - steadyAim;
    const BodyLife life = readyLife(s.seed, s.time, readyIdle * lerpf(1.0f, AIMING_LIFE, steadyAim), armsFree) + heldPoseLife(s.seed, s.time, posedW, armsFree);
    id.lFwd += life.armFwd[0], id.lOut += life.armOut[0], id.lElbow += life.elbow[0];
    id.rFwd += life.armFwd[1], id.rOut += life.armOut[1], id.rElbow += life.elbow[1];
    id.headYaw += life.headYaw, id.headPitch += life.headPitch;
    const FollowThrough trailing = d.init ? d.follow : FollowThrough{};

    // ---- draw / stow: reach to the holster (grip at weaponDrawn 0.5, where the weapon changes socket), pull
    // through an arc and settle into the ready grip; reverse to stow. Upper body only, over any locomotion.
    const int reachKind = s.stowReach > 0 ? s.stowReach : wp.holster;
    float heave = 0;
    const float chestBeforeDraw = u[CHEST_YAW];
    if (reachKind > 0 && drawn > 0.0f && drawn < 1.0f && s.action != Action::Death) {
        // the profile's grab pose; a model whose holster differs from the profile's borrows another weapon's
        const WeaponAnimProfile& gp = reachKind == wp.holster ? wp : holsterProfile(uint8_t(reachKind));
        const ArmReach& h = gp.grab;
        const float hp[5] = {h.rFwd, h.rOut, h.rElbow, h.chestYaw, h.spinePitch};
        const int idx[5] = {R_FWD, R_OUT, R_ELBOW, CHEST_YAW, SPINE_PITCH};
        if (drawn <= 0.5f) {
            const float w = ease(Ease::Smooth, drawn / 0.5f);
            for (int i = 0; i < 5; ++i) u[size_t(idx[i])] = lerpf(u[size_t(idx[i])], idx[i] == SPINE_PITCH ? u[SPINE_PITCH] + hp[i] : hp[i], w);
            u[R_TWIST] = lerpf(u[R_TWIST], 0.0f, w);
        } else {
            const float v = (drawn - 0.5f) / 0.5f, e = ease(Ease::Smooth, v), arc = std::sin(v * PI);
            const ArmReach& a = gp.arc;
            const float ap[5] = {a.rFwd, a.rOut, a.rElbow, a.chestYaw, a.spinePitch};
            for (int i = 0; i < 5; ++i) {
                const float from = idx[i] == SPINE_PITCH ? u[SPINE_PITCH] + hp[i] : hp[i];
                u[size_t(idx[i])] = lerpf(from, u[size_t(idx[i])], e) + ap[i] * arc;
            }
            u[R_TWIST] = lerpf(0.0f, u[R_TWIST], e);
            heave = H * arc;  // heavy weapons: a visible heave of the whole body
        }
    }

    // the off hand draws its item at the same time (second blade, shield from the back): reach, grip, pull
    if (s.offhand != 0 && drawn > 0.0f && drawn < 1.0f && s.action != Action::Death) {
        const ArmReach& h = offhandAnimProfile(s.offhand).grab;
        const float hp[3] = {h.rFwd, h.rOut, h.rElbow};
        const int idx[3] = {L_FWD, L_OUT, L_ELBOW};
        const float w = drawn <= 0.5f ? ease(Ease::Smooth, drawn / 0.5f) : 1.0f - ease(Ease::Smooth, (drawn - 0.5f) / 0.5f);
        for (int i = 0; i < 3; ++i) u[size_t(idx[i])] = lerpf(u[size_t(idx[i])], hp[i], w);
        u[SPINE_PITCH] += h.spinePitch * w;
    }
    const float drawYaw = u[CHEST_YAW] - chestBeforeDraw;  // torso twist of the draw / stow reach

    // ---- legs: foot targets from the stride cycle along the actual movement (strafing / backpedalling while
    // swinging), IK onto the terrain. Stride = stance travel of the shared stride relation: no sliding.
    const float sf = actorStanceFraction(speed, heavyHeld);
    const float strideW = d.init ? d.stride : actorStanceTravel(speed, heavyHeld) * g.plantK;  // world m
    const float stride = strideW * inv;
    const float strideK = smooth(0.0f, 0.3f, strideW);  // foot lift and roll fade with the stride, not the raw speed
    const float lift = (0.08f + 0.2f * runK + 0.08f * g.sprintK) * strideK;
    const float cy = std::cos(s.yaw), sy = std::sin(s.yaw);
    const Vec2 dir = g.dir;
    const float stand = 1.0f - moveK;
    // step into the swing (standing only: running swings keep the legs running)
    // (the strike sets how far: a shield bash steps in hard, the rifle stands its ground)
    const float stepK = body.step > 0 ? track(t, {{0, 0}, {keys.hit, 1}, {0.82f, 1}, {1, 0}}) * sw * stand * body.step : 0.0f;
    const float stepLift = body.step > 0 ? 0.06f * (bump(0.04f, 0.12f, std::max(keys.hit - 0.1f, 0.13f), std::max(keys.hit, 0.14f), t) + bump(0.82f, 0.88f, 0.94f, 1.0f, t)) * sw * stand * std::min(body.step, 1.2f) : 0.0f;
    const float stopW = d.init && d.stopTime < d.stopDur ? bump(0.0f, 0.25f, 0.65f, 1.0f, d.stopTime / d.stopDur) : 0.0f;
    const float pivotW = d.init && d.pivotTime < d.pivotDur ? bump(0.0f, 0.25f, 0.6f, 1.0f, d.pivotTime / d.pivotDur) : 0.0f;
    const float stumbleW = d.init && d.stumbleTime < d.stumbleDur ? bump(0.0f, 0.22f, 0.68f, 1.0f, d.stumbleTime / d.stumbleDur) : 0.0f;
    Vec3 ankle[2];
    float footPitch[2], support[2];
    for (int side = 0; side < 2; ++side) {
        const float phase = std::fmod(s.walkPhase + (side ? 0.5f : 0.0f), 1.0f);
        float f, up = 0, pitch;
        support[side] = 1.0f;
        if (phase < sf) {
            f = lerpf(0.5f, -0.5f, phase / sf) * stride;
            pitch = 0.45f * smooth(0.65f, 1.0f, phase / sf);
            support[side] = 1.0f - 0.6f * smooth(0.75f, 1.0f, phase / sf) * strideK;
        } else {
            const float k = (phase - sf) / (1.0f - sf);
            support[side] = 1.0f - strideK * lerpf(0.6f, 1.0f, smooth(0.0f, 0.3f, k)) * (1.0f - smooth(0.6f, 0.95f, k));
            f = lerpf(-0.5f, 0.5f, ease(Ease::Smooth, k)) * stride;
            const float kk = k + 0.5f * runK * k * (1.0f - k);
            up = std::sin(kk * PI) * lift;
            pitch = 0.45f * (1.0f - smooth(0.0f, 0.35f, k)) - 0.25f * bump(0.5f, 0.85f, 0.95f, 1.0f, k);
        }
        const float sideSign = side == 0 ? 1.0f : -1.0f;
        float lx = sideSign * (0.11f + 0.04f * heavyHeld) + dir.x * f + id.footSide[side];
        float lz = dir.y * f + id.footFwd[side] + (side == 0 ? stepK * (0.2f + 0.12f * H) : -stepK * 0.04f);
        up += id.footLift[side] + (side == 0 ? stepLift : 0.0f);
        float rollPitch = pitch * strideK;
        if (clip.active) {
            const ClipFoot& cf = clip.feet[size_t(side)];
            lx = cf.x, lz = cf.z + (side == 0 ? HEAVY_LUNGE_STEP * heavyHeld * stepK : 0.0f), rollPitch = cf.pitch, support[side] = cf.support;
            up = cf.ankleY - ANKLE_HEIGHT - toeRollRise(cf.pitch);
        }
        if (stopW > 0.0f && side == d.stopLead) {
            lx += d.stopDir.x * BRAKE_STEP * stopW;
            lz += d.stopDir.y * BRAKE_STEP * stopW;
            up += 0.05f * bump(0.0f, 0.35f, 0.55f, 1.0f, d.stopTime / d.stopDur);
        }
        if (stumbleW > 0.0f && side == d.stumbleSide) {
            lx += d.stumbleOffset.x * stumbleW;
            lz += d.stumbleOffset.y * stumbleW;
            up += 0.08f * bump(0.0f, 0.3f, 0.6f, 1.0f, d.stumbleTime / d.stumbleDur);
        }
        if (dashLegW > 0) {  // the dash feet (springed in stepAnimation)
            const Vec4& df = dfeet.foot[size_t(side)];
            lx = lerpf(lx, df.x, dashLegW), lz = lerpf(lz, df.y, dashLegW), up = lerpf(up, df.z, dashLegW);
            pitch = lerpf(pitch, df.w, dashLegW);
            support[side] = lerpf(support[side], dfeet.support[side], dashLegW);
        }
        lx += life.footSide[size_t(side)], up += life.footLift[size_t(side)];
        const float skillAdd = skill.weight * stand;
        lx += skill.footSide[side] * skillAdd, lz += skill.footFwd[side] * skillAdd, up += skill.footLift[side] * skillAdd;
        if (skillLegW > 0) {
            lx = lerpf(lx, sideSign * (0.11f + 0.04f * heavyHeld) + skill.footSide[side], skillLegW);
            lz = lerpf(lz, skill.footFwd[side], skillLegW);
            up = lerpf(up, skill.footLift[side], skillLegW);
            support[side] = lerpf(support[side], 1.0f - smooth(0.02f, 0.08f, skill.footLift[side]), skillLegW);
        }
        up += skill.weight * skill.hop + left[LOW_HOP] + left[LOW_FOOT_LIFT + size_t(side)] * stand;
        lx += left[LOW_FOOT_SIDE + size_t(side)] * stand, lz += left[LOW_FOOT_FWD + size_t(side)] * stand;
        const float wx = s.pos.x + (lx * cy + lz * sy) * scale, wz = s.pos.z + (-lx * sy + lz * cy) * scale;
        // terrain relative to the root, soft-limited: on a cliff edge the foot stays near the body's level instead of
        // dragging the pelvis down to a ledge a metre below (that showed as a pop when the support foot changed)
        const float groundY = 0.3f * std::tanh((ground.height(wx, wz, s.pos.y) - s.pos.y) * inv / 0.3f);
        // the ankle rises as the foot rolls over its toes (heel off at toe-off) or tips onto the heel
        footPitch[side] = lerpf(rollPitch, pitch, dashLegW) + skill.footPitch[side] * skillAdd;
        footPitch[side] = lerpf(footPitch[side], skill.footPitch[side], skillLegW) + left[LOW_FOOT_PITCH + size_t(side)] * stand;
        ankle[side] = {lx, groundY + up + 0.08f + 0.13f * std::sin(std::abs(footPitch[side])), lz};
    }

    const float mid = 4 * PI * (s.walkPhase - sf * 0.5f);
    const float walkBob = (std::cos(mid) - 1.0f) * 0.5f * 0.035f;
    const float runBob = -(1.0f + std::cos(mid)) * 0.5f * (0.06f + 0.02f * g.sprintK);
    const float bob = lerpf(walkBob, runBob, runK) * moveK * st.bounce;
    const float mom = d.init ? d.momentumSmooth : std::clamp(s.momentum, 0.0f, 1.0f);
    const float runDrive = mom * runK * (1.0f - dashLegW) * (1.0f - deathW);
    const float pelvisTwist = d.init ? d.pelvisTwist : 0.0f;
    const float breath = d.init ? std::sin(d.breathPhase) : 0.0f;
    const float breathW = (1.0f - deathW) * (1.0f - 0.5f * runK);
    const float gaitHeight = clip.active ? clip.body->rootOffset.y : bob - 0.02f * moveK - 0.05f * runK - 0.04f * g.sprintK + u[CROUCH] - id.crouch;
    float pelvisDrop = gaitHeight - 0.025f * runDrive - 0.035f * heavyHeld * moveK - 0.07f * heave + (d.init ? d.land : 0.0f) - life.crouch;
    pelvisDrop += skill.weight * (skill.hop - skill.drop * (1.0f - 0.6f * moveK)) + left[LOW_HOP] - left[LOW_DROP] * (1.0f - 0.6f * moveK);
    if (clip.active) pelvisDrop -= HEAVY_SWING_DROP * heavyHeld * stepK;
    const float striding = std::max({1.0f - ii.weight, airW, dashLegW, deathW});
    const float reachR = evenlyBending(STANDING_LEG_REACH, STRIDING_LEG_REACH, striding) * (r.thighLen + r.shinLen);
    Vec3 rootShift{id.hipShift, 0, 0};
    // swing: lunge into the hit (less while running: the legs keep their stride); hit: knocked back
    if (isSwing(s.action) && !drawsFigure(s) && strike == Strike::ShieldBash)  // the charge starts inside the wind-up (shoulder step)
        rootShift.z = track(t, {{0, 0}, {0.6f * keys.wind, -0.05f}, {keys.hit, 0.3f + 0.05f * H}, {keys.follow, 0.24f}, {1, 0}}) * sw * (1.0f - 0.7f * moveK);
    else if (body.lunge > 0) {
        // the drive forward takes at least 0.12 s (the quick class steps start it inside the wind-up)
        const float drive = std::max(0.02f, keys.hit - std::max(keys.hit - keys.wind, 0.12f / std::max(dur, 0.12f)));
        rootShift.z = track(t, {{0, 0}, {drive, -0.04f - 0.04f * H}, {keys.hit, 0.12f + 0.1f * H}, {keys.follow, 0.08f + 0.1f * H}, {1, 0}}) * sw * (1.0f - 0.7f * moveK) * body.lunge;
    }
    if (isSwing(s.action) && strike == Strike::RifleShot) {  // recoil into the shoulder: the body takes it a little softer than the arms
        const float sec = (t - keys.hit) * dur;
        rootShift.z -= sec > 0 ? 0.045f * (1.0f - std::exp(-sec * 60.0f)) * std::exp(-sec * 13.0f) * sw : 0.0f;
    }
    if (s.action == Action::Hit) rootShift.z -= 0.14f * hitRecoil(t) * std::max(0.35f, std::cos(s.hitDir));
    // hips sway over the stance leg (walk; heavy weapons swing the hips wider)
    const float stanceSway = std::cos(2 * PI * (s.walkPhase - sf * 0.5f)) * moveK * st.sway * (1.0f + 0.8f * heavyHeld);
    rootShift.x += 0.025f * (1.0f - 0.6f * runK) * stanceSway;
    rootShift.z += (skill.weight * skill.lunge + left[LOW_LUNGE]) * (1.0f - 0.7f * moveK);
    rootShift.x += skill.weight * skill.side + left[LOW_SIDE];
    if (clip.torsoW > 0) {
        rootShift.x = lerpf(rootShift.x, clip.body->rootOffset.x, clip.torsoW);
        rootShift.z = lerpf(rootShift.z, clip.body->rootOffset.z, clip.torsoW);
    }

    rootShift.x += life.hipShift;

    // ---- torso and pelvis rotation (needed by the reach constraint below)
    const float leanX = d.init ? d.lean.x : 0.0f, leanY = d.init ? d.lean.y : 0.0f;
    const float hitP = d.init ? d.hitPitch : 0.0f, hitR = d.init ? d.hitRoll : 0.0f, hitY = d.init ? d.hitYaw : 0.0f;
    const float hitHP = d.init ? d.hitHeadPitch : 0.0f, hitHY = d.init ? d.hitHeadYaw : 0.0f;
    float spinePitch = u[SPINE_PITCH] + LOOKS_DOWN_WITH_CHEST * s.aimDown + leanY + 0.07f * runDrive - 0.014f * breath * breathW + st.hunch + id.spinePitch -
                       (d.init ? d.land : 0.0f) * 1.6f + 0.18f * heave + hitP;
    const float spineRoll = u[SPINE_ROLL] - leanX * 0.5f + id.spineRoll + hitR + pivotW * d.pivotSign * 0.16f;
    const float chestYaw = u[CHEST_YAW] + id.chestYaw + hitY + pivotW * d.pivotSign * 0.22f;
    const float hipYawA = (0.13f + 0.09f * runK) * moveK * st.sway;
    const float shoulderA = (0.1f + 0.1f * runK) * moveK * st.sway;
    const float follow = lerpf(0.5f + 0.15f * H, 0.2f, moveK);
    float pelvisYaw = -std::cos(ph) * hipYawA + (chestYaw - drawYaw) * follow + pelvisTwist;
    float rootPitch = leanY * 0.25f + skill.weight * skill.pelvisPitch + left[LOW_PITCH] + LOOKS_DOWN_WITH_BODY * s.aimDown;
    float rootRoll = 0.05f * (1.0f - 0.5f * runK) * stanceSway - leanX * 0.5f + id.hipRoll;
    if (dodging) {  // the whole body leans into the dash (heavy weapons: further, the weapon drags)
        rootPitch += dashLegW * dfeet.lean.y;
        rootRoll -= dashLegW * dfeet.lean.x;
    } else if (s.action == Action::Death) {  // thrown away from the killing blow, twisting, onto back or face
        const float f = deathFall(t), back = deathBack(s), side = std::sin(s.hitDir);
        rootPitch = -back * (f * (PI / 2 - 0.06f) + 0.1f * deathJolt(t));
        rootRoll = -side * 0.3f * f;
        pelvisYaw -= side * 0.5f * f;
    }
    const float postureW = d.init && s.action != Action::Death ? d.flightW * (1.0f - brakeK(s)) : 0.0f;
    const FlightPosture posture = postureOf(s);
    rootPitch += postureW * posture.bodyPitch, rootRoll += postureW * posture.bodyRoll;
    const float diveW = d.init && s.action != Action::Death ? d.diveW : 0.0f;
    rootPitch += diveW * (DIVE_PITCH + DIVE_TRACK_PITCH * flightSpeedK(s));
    const Quat leanQ = ry(pelvisTwist) * rx(leanY * 0.25f) * rz(-leanX * 0.5f);
    const Quat drivenQ = withClip(ry(pelvisYaw) * rx(rootPitch) * rz(rootRoll) * ry(postureW * posture.bodyTurn), clip.active ? leanQ * clip.body->rotation[size_t(r.pelvis)] : Quat{}, clip.torsoW);
    const Quat pelvisQ = ry(trailing.hipLead * (1.0f - deathW)) * drivenQ * rz(life.hipRoll);
    const Quat standQ = s.action == Action::Death ? ry(pelvisYaw) : pelvisQ;  // reach test without the fall

    // ---- sink the pelvis until the planted ankles are within reach of the (rotated) hips; soft minimum: no kinks
    float groundDrop = pelvisDrop;
    const Vec3 pelvisBase = r.skel.bones()[size_t(r.pelvis)].offset;
    for (int side = 0; side < 2; ++side) {
        const Vec3 hip = pelvisBase + rootShift + standQ.rotate(r.skel.bones()[size_t(r.thigh[size_t(side)])].offset);
        const float dx = ankle[side].x - hip.x, dz = ankle[side].z - hip.z;
        const float h2 = std::min(dx * dx + dz * dz, reachR * reachR * 0.9f);
        // drop at which the leg is at full reach; a swinging foot barely counts (its knee bends instead)
        const float limit = lerpf(pelvisDrop, ankle[side].y + std::sqrt(reachR * reachR - h2) - hip.y, support[side]);
        const float k = lerpf(STANDING_HIP_EASE, STRIDING_HIP_EASE, striding), hdiff = std::max(k - std::abs(groundDrop - limit), 0.0f) / k;
        groundDrop = std::min(groundDrop, limit) - hdiff * hdiff * k * 0.25f;
    }
    groundDrop = std::max(groundDrop, pelvisDrop - 0.4f);
    // jump legs: extended at take-off, tucked at the apex, reaching for the ground when falling
    const float tuck = d.init ? d.tuck : (g.jump ? jumpTuck(s.vertVel) : 0.0f);
    pelvisDrop = lerpf(groundDrop, -0.05f * tuck, airW);

    if (dodging) {  // push-off dip, low silhouette through the burst (ratfolk scurry lower)
        const float low = 0.1f + 0.04f * H + (s.species == Species::Ratfolk ? 0.06f : 0.0f);
        pelvisDrop -= dashLegW * low + 0.04f * bump(0.0f, 0.08f, 0.12f, 0.28f, dt0) * dashLegW;
    } else if (s.action == Action::Death) {
        pelvisDrop -= deathFall(t) * 0.78f;
        rootShift.z -= deathBack(s) * 0.45f * smooth(0.0f, DEATH_IMPACT + 0.05f, t);  // carried back by the blow
    }

    // head: steady against the torso swing, looks at the nearest foe within limits, otherwise glances around
    const float torsoYaw = chestYaw * 1.15f + std::cos(ph) * shoulderA;
    float lookYaw = 0, lookPitch = 0;
    if (lookW > 0.01f && s.action != Action::Death) {
        const Vec3 eye = s.pos + Vec3{0, 1.6f * s.scale, 0};
        const Vec3 to = s.lookAt - eye;
        const float lx = to.x * cy - to.z * sy, lz = to.x * sy + to.z * cy;
        const float spinning = std::abs(std::sin(0.5f * skill.spin));
        lookYaw = std::clamp(std::atan2(lx, lz), -1.1f, 1.1f) * lookW * (1.0f - spinning);
        lookPitch = -std::clamp(std::atan2(to.y, std::max(1e-3f, std::sqrt(lx * lx + lz * lz))), -0.4f, 0.4f) * lookW;
    }
    const float scopeW = rifleScope(s) * (1.0f - deathW) * (1.0f - dashLegW);
    const float idleHead = (1.0f - 0.8f * lookW) * (1.0f - scopeW);
    const float skillHead = skill.weight * skill.headPitch + left[LOW_HEAD] - DIVE_HEAD_UP * diveW;
    const float scopePitch = 0.15f * scopeW;
    const float scopeRoll = 0.25f * scopeW;
    const float headLookYaw = lookYaw * (1.0f - 0.85f * scopeW);

    p.rootOffset = rootShift + Vec3{0, pelvisDrop, 0};
    p.rotation[size_t(r.pelvis)] = pelvisQ;
    p.rotation[size_t(r.spine)] = rx(spinePitch * 0.5f) * ry(std::cos(ph) * hipYawA * 0.5f + chestYaw * 0.35f - 0.55f * pelvisTwist) * rz(spineRoll * 0.5f);
    p.rotation[size_t(r.chest)] = rx(spinePitch * 0.5f) * ry(chestYaw * 0.35f + std::cos(ph) * (hipYawA * 0.5f + shoulderA) - 0.45f * pelvisTwist) * rz(spineRoll * 0.5f);
    p.rotation[size_t(r.neck)] = rx(-spinePitch * 0.6f + lookPitch * 0.4f + id.headPitch * 0.4f * idleHead + skillHead * 0.4f + scopePitch * 0.4f + hitHP * 0.4f) *
                                 ry((headLookYaw - torsoYaw) * 0.5f + leanX * 0.20f + id.headYaw * 0.4f * idleHead + hitHY * 0.4f) *
                                 rz(leanX * 0.55f + id.headRoll * 0.4f * idleHead + scopeRoll * 0.4f);
    p.rotation[size_t(r.head)] = rx(-spinePitch * 0.3f + lookPitch * 0.6f + id.headPitch * 0.6f * idleHead + skillHead * 0.6f + scopePitch * 0.6f + hitHP * 0.6f) *
                                 ry((headLookYaw - torsoYaw) * 0.5f + leanX * 0.15f + id.headYaw * 0.6f * idleHead + hitHY * 0.6f) *
                                 rz(leanX * 0.45f + id.headRoll * 0.6f * idleHead + scopeRoll * 0.6f);
    if (clip.torsoW > 0) {
        const Quat spineAdd = ry(-0.5f * pelvisTwist) * rx(0.5f * (leanY + hitP)) * ry(0.35f * hitY) * rz(0.5f * (hitR - 0.5f * leanX));
        const Quat headAdd = rx(0.5f * (lookPitch + hitHP + id.headPitch * idleHead)) * ry(0.5f * (lookYaw + hitHY + id.headYaw * idleHead)) *
                             rz(leanX * 0.45f + 0.5f * id.headRoll * idleHead);
        const std::pair<int, Quat> torso[] = {{r.spine, spineAdd}, {r.chest, spineAdd}, {r.neck, headAdd}, {r.head, headAdd}};
        for (const auto& [bone, add] : torso)
            p.rotation[size_t(bone)] = withClip(p.rotation[size_t(bone)], clip.body->rotation[size_t(bone)] * add, clip.torsoW);
    }

    p.rotation[size_t(r.spine)] = pelvisQ.conjugate() * drivenQ * p.rotation[size_t(r.spine)];
    const Quat liveTrunk = ry(0.5f * life.chestYaw) * rx(0.5f * life.spinePitch) * rz(0.5f * life.spineRoll);
    for (const int bone : {r.spine, r.chest}) p.rotation[size_t(bone)] = p.rotation[size_t(bone)] * liveTrunk;
    p.rotation[size_t(r.neck)] = p.rotation[size_t(r.neck)] * rx(0.4f * trailing.nod - 0.6f * life.spinePitch) * ry(-0.5f * life.chestYaw);
    p.rotation[size_t(r.head)] = p.rotation[size_t(r.head)] * rx(0.6f * trailing.nod) * rz(-0.5f * life.spineRoll);

    const float drop = 0.1f * heavyHeld + id.shoulderDrop - (d.init ? d.land : 0.0f) * 0.4f - 0.045f * runDrive - 0.018f * breath * breathW;
    const float reaching = std::max(drawsFigure(s) ? 0.0f : sw, posedW) * (1.0f - rifleScope(s)) * (1.0f - deathW);
    const Quat collarL = collarboneWith(0, u[L_FWD], u[L_OUT], reaching), collarR = collarboneWith(1, u[R_FWD], u[R_OUT], reaching);
    const Quat shL = rz(life.shoulderUp[0] - drop) * collarL, shR = rz(drop - life.shoulderUp[1]) * collarR;
    p.rotation[size_t(r.shoulder[0])] = shL;
    p.rotation[size_t(r.shoulder[1])] = shR;
    Quat uaR = collarR.conjugate() * rz(u[R_OUT] + id.rOut - drop) * fwd(u[R_FWD] + id.rFwd) * ry(u[R_TWIST]);
    Quat faR = fwd(u[R_ELBOW] + id.rElbow);
    const std::array<float, 2> wrist{skill.weight * skill.lWrist + left[LOW_WRIST], skill.weight * skill.rWrist + left[LOW_WRIST + 1]};
    Quat hdR = trailingWrist(trailing, 1) * fwd(-0.35f + life.wrist[1] + wrist[1]) * rz(life.wristSide[1]);
    const float aim = rifleAim(s), vent = isSwing(s.action) && strike == Strike::RifleVent ? ventHold(t) : 0.0f;
    const float rifleOrient = wp.rest == WeaponRest::Shouldered ? smooth(0.55f, 0.95f, drawn) * (1.0f - deathW) * (1.0f - dashLegW) : 0.0f;
    if (rifleOrient > 0.001f) {
        const float shotKick = isSwing(s.action) && strike == Strike::RifleShot ? recoilKick((t - keys.hit) * dur) : 0.0f;
        const float kick = std::min(2.2f, shotKick + skill.weight * skill.recoil);
        const Vec3 lowReady{-0.58f, -0.34f, 0.74f};
        const Vec3 levelAim{0.0f, 0.0f, 1.0f};
        Vec3 aimDir = normalize(lowReady + (levelAim - lowReady) * aim);
        const float sweepYaw = skill.weight * skill.chestYaw + 0.25f * vent;
        const float lowered = BARREL_SWAY * (1.0f - aim) * (1.0f - posedW);
        aimDir = ry(sweepYaw + lowered * std::sin(s.time * 0.9f + phase0)).rotate(rx(lowered * std::sin(s.time * 1.9f + phase0)).rotate(aimDir));
        const float yaw = std::atan2(aimDir.x, aimDir.z);
        const float steadyPitch = std::asin(std::clamp(aimDir.y, -0.95f, 0.95f)) + skill.weight * skill.riflePitch - 0.35f * vent - aim * s.aimDown;
        const float pitch = std::clamp(steadyPitch + 0.22f * kick, -1.3f, 1.2f);
        const float roll = 0.65f * vent - 0.08f * (1.0f - aim);
        const Quat chestQ = p.rotation[size_t(r.pelvis)] * p.rotation[size_t(r.spine)] * p.rotation[size_t(r.chest)];
        const Quat targetWorld = ry(yaw) * rx(-pitch) * rz(roll);
        if (scopeW > 0.001f) {
            const Quat steady = chestQ.conjugate() * ry(yaw) * rx(-steadyPitch) * rz(roll);
            Quat uaS, faS, hdS;
            armIK(r, r.skel.bones(), 1, shR, gripBehindScope(r, p, steady, kick), chestQ.conjugate() * targetWorld, uaS, faS, hdS);
            uaR = Quat::slerp(uaR, uaS, scopeW * rifleOrient);
            faR = Quat::slerp(faR, faS, scopeW * rifleOrient);
        }
        const Quat faWorld = chestQ * shR * uaR * faR;
        hdR = Quat::slerp(hdR, faWorld.conjugate() * targetWorld, rifleOrient);
    }
    const float castFree = offHandNotCasting(s);
    const float guarding = s.weapon == uint8_t(Weapon::GreatKatana) ? smooth(0.55f, 0.95f, drawn) * (d.init ? d.guardW : backOnGuard(s)) * (1.0f - castW) * (1.0f - deathW) * (1.0f - dashLegW) * (1.0f - diveW) * castFree : 0.0f;
    if (guarding > 0.001f) {
        const SwordGuard guard = swordGuardAt(runK, std::sin(s.time * 1.3f + phase0));
        const Quat chestQ = p.rotation[size_t(r.pelvis)] * p.rotation[size_t(r.spine)] * p.rotation[size_t(r.chest)];
        Quat uaS, faS, hdS;
        armIK(r, r.skel.bones(), 1, shR, guard.hand, Quat::slerp(Quat{}, chestQ.conjugate(), guarding * guarding) * bladeOf(guard), uaS, faS, hdS);
        uaR = Quat::slerp(uaR, uaS, guarding);
        faR = Quat::slerp(faR, faS, guarding);
        hdR = Quat::slerpAsGiven(hdR, onTheSideOf(WRIST_ON_GUARD, hdS * trailingWrist(trailing, 1) * fwd(life.wrist[1])), guarding);
    }
    const bool hasShield = s.offhand == uint8_t(Offhand::TowerShield) || s.offhand == uint8_t(Offhand::RiotShield);
    float shieldTwist = 0.0f;
    if (hasShield) {
        const float bashW = d.init ? d.bashW : shieldThrust(s);
        shieldTwist = lerpf(-0.68f, -1.18f, bashW) * smooth(0.55f, 0.95f, drawn) * (1.0f - deathW);
    }
    Quat uaL = collarL.conjugate() * rz(u[L_OUT] + id.lOut + drop) * fwd(u[L_FWD] + id.lFwd) * ry(shieldTwist);
    Quat faL = fwd(u[L_ELBOW] + id.lElbow), hdL = trailingWrist(trailing, 0) * fwd(life.wrist[0] + wrist[0]) * rz(life.wristSide[0]);
    const float skillGrip = s.action == Action::Skill && !skill.rifleGrip ? 0.0f : 1.0f;
    const float readyRifleGrip = wp.rest == WeaponRest::Shouldered ? smooth(0.55f, 0.98f, drawn) * (1.0f - vent) * skillGrip * (1.0f - dashLegW) : 0.0f;
    const float rifleGrip = (d.init ? d.grip : std::max(readyRifleGrip, smooth(0.85f, 1.0f, aim) * (1.0f - vent) * skillGrip)) * castFree * (1.0f - deathW);
    const bool twoGrip = gripsWithBothHands(wp, s.offhand) && wp.rest != WeaponRest::Shouldered;
    const float gripW = std::max(twoGrip ? holdOfBothHands(s) * (1.0f - deathW) : 0.0f, rifleGrip);
    if (gripW > 0.001f) {
        Vec3 hand;
        Quat handRot;
        rightHand(r, r.skel.bones(), shR, uaR, faR, hdR, hand, handRot);
        Quat ua, fa, hd;
        const float offGrip = lerpf(twoGrip ? wp.offGrip : RIFLE_PROFILE.offGrip, RIFLE_PROFILE.offGrip, aim);
        const float rifleHand = twoGrip ? std::min(1.0f, rifleGrip) : (rifleGrip > 0 ? 1.0f : 0.0f);
        if (rifleHand < 1.0f) armIK(r, r.skel.bones(), 0, shL, hand + handRot.rotate(offHandAlongHilt(offGrip)), handRot, ua, fa, hd);
        if (rifleHand > 0.0f) {
            Quat uaR2, faR2, hdR2;
            armIK(r, r.skel.bones(), 0, shL, hand + handRot.rotate(Vec3{0, 0, offGrip} + WRIST_UNDER_FORE_END), handRot * PALM_UNDER_FORE_END, uaR2, faR2, hdR2);
            if (rifleHand >= 1.0f) ua = uaR2, fa = faR2, hd = hdR2;
            else hd = Quat::slerp(hd, hdR2, rifleHand);
        }
        uaL = Quat::slerp(uaL, ua, gripW);
        faL = Quat::slerp(faL, fa, gripW);
        hdL = Quat::slerp(hdL, hd, gripW);
    }
    p.rotation[size_t(r.upperArm[0])] = uaL;
    p.rotation[size_t(r.foreArm[0])] = faL;
    p.rotation[size_t(r.hand[0])] = hdL;
    p.rotation[size_t(r.upperArm[1])] = uaR;
    p.rotation[size_t(r.foreArm[1])] = faR;
    p.rotation[size_t(r.hand[1])] = hdR;
    for (size_t side = 0; side < 2 && clip.active; ++side) {
        const float w = clip.armW[side] * clip.torsoW;
        const Quat gestureSpread = rz(side == 0 ? id.lOut : id.rOut), gestureSwing = fwd(side == 0 ? id.lFwd : id.rFwd);
        const Quat gestureElbow = fwd(side == 0 ? id.lElbow : id.rElbow);
        const std::pair<int, Quat> arm[] = {{r.shoulder[side], clip.body->rotation[size_t(r.shoulder[side])]},
                                            {r.upperArm[side], gestureSpread * clip.body->rotation[size_t(r.upperArm[side])] * gestureSwing},
                                            {r.foreArm[side], clip.body->rotation[size_t(r.foreArm[side])] * gestureElbow},
                                            {r.hand[side], clip.body->rotation[size_t(r.hand[side])] * trailingWrist(trailing, side) * fwd(life.wrist[side])}};
        for (const auto& [bone, target] : arm) {
            const Quat driven = p.rotation[size_t(bone)];
            const float followsClip = bone == r.hand[0] && twoGrip ? w * (1.0f - gripW) : w;
            p.rotation[size_t(bone)] = bone == r.upperArm[side] ? armWithClip(driven, target, w) : withClip(driven, target, followsClip);
        }
    }
    applyHitClip(s, p);

    // ---- legs: ground IK under the rotated pelvis, blended with the airborne / roll / death leg poses
    const Vec3 pelvisPos = r.skel.bones()[size_t(r.pelvis)].offset + p.rootOffset;
    for (int side = 0; side < 2; ++side) {
        LegPose leg = solveLeg(r, side, pelvisQ, pelvisPos, ankle[side], footPitch[side], evenlyBending(STANDING_KNEE_EASES_FROM, STRIDING_KNEE_EASES_FROM, striding));
        auto mix = [&](float hipA, float knee, float w) {
            if (w <= 0) return;
            leg.thigh = Quat::slerp(leg.thigh, fwd(hipA), w);
            leg.shin = Quat::slerp(leg.shin, rx(knee), w);
            leg.foot = Quat::slerp(leg.foot, rx(hipA - knee), w);
        };
        const float hipJump = 0.15f + (side == 0 ? 1.0f : 0.6f) * tuck;
        const float kneeJump = 0.3f + (side == 0 ? 1.6f : 1.15f) * tuck;
        const float flightW = d.init ? d.flightW : 0.0f;
        const float hoverK = 1.0f - flightSpeedK(s);
        const float paddles = FlightMove(s.flightMove) == FlightMove::Jet ? 1.0f : 0.0f;
        const float paddle = paddles * std::sin(d.flightClock + float(side) * PI) * hoverK;
        const float lag = side == 0 ? 0.0f : paddles * FLIGHT_SECOND_LEG_LAG * (1.0f - hoverK);
        const float hipFlight = posture.hip[size_t(side)] + FLIGHT_PADDLE_HIP * paddle;
        const float kneeFlight = posture.knee[size_t(side)] + FLIGHT_PADDLE_KNEE * (paddles + paddle) + lag;
        const float braking = brakeK(s);
        const float flutter = DIVE_FLUTTER * std::sin(d.flightClock * DIVE_FLUTTER_RATE + float(side) * 2.0f);
        const float hipAir = lerpf(lerpf(hipJump, hipFlight + BRAKE_HIP * braking, flightW), DIVE_HIP + flutter, diveW);
        const float kneeAir = lerpf(lerpf(kneeJump, kneeFlight + BRAKE_KNEE * braking, flightW), DIVE_KNEE - (side == 0 ? 0.0f : 0.15f) + flutter, diveW);
        const float footAir = lerpf(lerpf(hipJump - kneeJump, lerpf(0.35f, 0.12f, hoverK), flightW), 0.5f, diveW);
        Quat airThigh = fwd(hipAir);
        Quat airShin = rx(kneeAir);
        Quat airFoot = rx(footAir);
        if (clip.air && clip.airLegW > 0) {
            airThigh = Quat::slerp(airThigh, clip.air->rotation[size_t(r.thigh[size_t(side)])], clip.airLegW);
            airShin = Quat::slerp(airShin, clip.air->rotation[size_t(r.shin[size_t(side)])], clip.airLegW);
            airFoot = Quat::slerp(airFoot, clip.air->rotation[size_t(r.foot[size_t(side)])], clip.airLegW);
        }
        if (airW > 0) {
            leg.thigh = Quat::slerp(leg.thigh, airThigh, airW);
            leg.shin = Quat::slerp(leg.shin, airShin, airW);
            leg.foot = Quat::slerp(leg.foot, airFoot, airW);
        }
        if (deathW > 0) {  // knees buckle under the blow, legs kick up as the body goes over, then lie loose
            const float back = deathBack(s), kick = bump(0.15f, 0.3f, DEATH_IMPACT, 0.6f, t) * (side == 0 ? 1.0f : 0.6f);
            mix(back > 0 ? 0.25f + 0.8f * kick : -0.1f, 0.2f + 1.0f * bump(0.0f, 0.12f, 0.3f, 0.6f, t) + 0.4f * kick, deathW);
        }
        p.rotation[size_t(r.thigh[size_t(side)])] = leg.thigh;
        p.rotation[size_t(r.shin[size_t(side)])] = leg.shin;
        p.rotation[size_t(r.foot[size_t(side)])] = leg.foot;
    }
    root = Mat4::translate(s.pos) * Mat4::rotate(ry(s.yaw + skill.spin + left[LOW_SPIN])) * headOverHeels(skill.tumble + left[LOW_TUMBLE], s.dodgeDir, s.scale) * Mat4::scale({s.scale, s.scale, s.scale});
}

float animStrikeTime(const CharacterState& s) {
    if (!isSwing(s.action)) return -1.0f;
    return swingKeysOf(s, loadoutHeaviness(s.weapon, s.offhand)).hit * animActionLength(s);
}

SteamDrive weaponSteam(const CharacterState& s, bool offhand) {
    SteamDrive d;
    if (!weaponInHand(s)) return d;
    // idle: the boiler ticks over (needle flutter, phase from the actor seed)
    d.pressure = 0.12f + 0.04f * std::sin(s.time * 6.0f + float(s.seed % 97u)) * std::sin(s.time * 2.3f);
    if (!isSwing(s.action)) return d;
    const StrikeSel sel = strikeOf(s);
    const bool both = sel.kind == Strike::CrossSlash;
    if (!both && sel.mirror != offhand) return d;  // the other hand swings
    const float dur = std::max(animActionLength(s), 1e-3f);
    const float u = std::clamp(s.actionTime / dur, 0.0f, 1.0f);
    const SwingKeys k = swingKeysOf(s, loadoutHeaviness(s.weapon, s.offhand));
    d.pressure = std::max(d.pressure, smooth(0.0f, k.wind, u) * (1.0f - smooth(k.hit, k.follow, u)));
    d.spin = smooth(0.0f, k.follow, u);
    if (u >= k.hit) {
        d.sinceHit = (u - k.hit) * dur;
        // the ram fires within ~20 ms, holds through the follow-through and is drawn back during the recovery
        d.piston = (1.0f - std::exp(-d.sinceHit * 140.0f)) * (1.0f - smooth(k.follow, 1.0f, u));
    } else {
        d.piston = 0.12f * smooth(k.wind, k.hit, u);  // pre-load as the strike starts
    }
    return d;
}

}  // namespace game
