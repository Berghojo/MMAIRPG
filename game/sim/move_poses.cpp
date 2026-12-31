#include "game/sim/move_poses.hpp"

#include <algorithm>
#include <array>
#include <cmath>

using namespace mm;

namespace game {

namespace {
struct DodgeFigure {
    float drop = 0, reach = 0, leadFoot = 0, trailFoot = 0, lean = 0;
    float turns = 0, rolls = 0, hop = 0, tuck = 0;
    float armFwd = 0, armOut = 0, elbow = 0, chestPitch = 0;
    float wrist = 0;
    bool oneHanded = false;
};

constexpr std::array<DodgeFigure, size_t(DodgeMove::Count)> FIGURES{{
    {},
    {.drop = 0.42f, .reach = -0.10f, .leadFoot = 0.55f, .trailFoot = -0.12f, .lean = -0.42f, .armFwd = 0.30f, .armOut = 0.95f, .elbow = 0.40f, .chestPitch = 0.18f, .wrist = -0.4f, .oneHanded = true},
    {.drop = 0.14f, .reach = 0.10f, .leadFoot = 0.24f, .trailFoot = -0.24f, .lean = 0.22f, .turns = 1, .hop = 0.05f, .armFwd = 0.55f, .armOut = 0.60f, .elbow = 1.10f, .chestPitch = 0.10f},
    {.drop = 0.44f, .leadFoot = 0.12f, .trailFoot = -0.02f, .rolls = 1, .hop = 0.08f, .tuck = 0.12f, .armFwd = 0.95f, .armOut = 0.15f, .elbow = 1.90f, .chestPitch = 0.80f, .wrist = -0.3f},
    {.drop = 0.02f, .reach = 0.12f, .leadFoot = 0.26f, .trailFoot = -0.22f, .lean = 0.34f, .hop = 0.55f, .tuck = 0.34f, .armFwd = 0.35f, .armOut = 1.10f, .elbow = 0.50f, .chestPitch = 0.20f},
    {.drop = 0.24f, .reach = 0.26f, .leadFoot = 0.34f, .trailFoot = -0.40f, .lean = 0.62f, .armFwd = -0.75f, .armOut = 0.35f, .elbow = 0.30f, .chestPitch = 0.10f, .wrist = -0.9f, .oneHanded = true},
    {.drop = 0.24f, .reach = 0.24f, .leadFoot = 0.42f, .trailFoot = -0.36f, .lean = 0.40f, .armFwd = 1.05f, .armOut = 0.10f, .elbow = 1.70f, .chestPitch = 0.30f},
}};

float eased(float from, float to, float x) {
    const float u = std::clamp((x - from) / (to - from), 0.0f, 1.0f);
    return u * u * (3 - 2 * u);
}

size_t leadingFoot(Vec2 way) {
    constexpr float SIDEWAYS = 0.3f;
    if (way.x > SIDEWAYS) return 0;
    if (way.x < -SIDEWAYS) return 1;
    return way.y >= 0 ? 0 : 1;
}

void setFeet(SkillPose& pose, const DodgeFigure& f, Vec2 way, float held, float flight) {
    constexpr float APART = 0.05f, PUSH_OFF_LIFT = 0.10f, ON_THE_TOES = 0.45f;
    const size_t lead = leadingFoot(way);
    for (size_t foot = 0; foot < 2; ++foot) {
        const bool leads = foot == lead;
        const float along = leads ? f.leadFoot : f.trailFoot;
        pose.footFwd[foot] = held * along * way.y;
        pose.footSide[foot] = held * (along * way.x + (foot == 0 ? APART : -APART));
        pose.footLift[foot] = held * f.tuck + (leads || f.hop > 0 ? 0.0f : PUSH_OFF_LIFT * flight);
        pose.footPitch[foot] = leads ? 0.0f : held * ON_THE_TOES;
    }
    pose.legOverride = held;
}

float lerp(float a, float b, float k) { return a + (b - a) * k; }

void bothLegs(FlightPosture& p, float hip, float knee) { p.hip = {hip, hip}, p.knee = {knee, knee}; }

FlightPosture jet(float k) {
    FlightPosture p;
    p.armFwd = lerp(0.35f, -0.25f, k);
    bothLegs(p, lerp(0.12f, -0.30f, k), lerp(0.45f, 0.75f, k));
    return p;
}

FlightPosture glide(float k) {
    FlightPosture p;
    p.armFwd = lerp(0.25f, 0.05f, k), p.armOut = 1.45f, p.elbow = 0.08f;
    p.chestPitch = 0.05f, p.bodyPitch = lerp(0.12f, 0.60f, k);
    bothLegs(p, lerp(0.05f, -0.12f, k), lerp(0.35f, 0.12f, k));
    return p;
}

FlightPosture hover(float k) {
    FlightPosture p;
    p.armFwd = 0.15f, p.armOut = 0.70f, p.elbow = 0.55f;
    p.chestPitch = -0.05f, p.bodyPitch = lerp(0, -0.35f, k);
    p.hip = {0.55f, -0.05f}, p.knee = {1.05f, 0.20f};
    return p;
}

FlightPosture spiral(float k, float airtime) {
    constexpr float EVERY = 2.6f, TURN_SECONDS = 0.8f, FAST = 0.5f;
    FlightPosture p;
    p.armFwd = lerp(0.30f, -0.50f, k), p.armOut = lerp(1.10f, 0.30f, k), p.elbow = 0.15f;
    p.chestPitch = 0, p.bodyPitch = lerp(0.05f, 0.40f, k);
    p.bodyTurn = 2 * PI * eased(0, TURN_SECONDS, std::fmod(airtime, EVERY)) * eased(FAST - 0.2f, FAST, k);
    bothLegs(p, lerp(0.10f, -0.15f, k), lerp(0.40f, 0.10f, k));
    return p;
}

FlightPosture surf(float k, float airtime) {
    constexpr float SWAY = 0.10f, SWAY_RATE = 2.3f;
    FlightPosture p;
    p.armFwd = 0.10f, p.armOut = 1.20f, p.elbow = 0.30f;
    p.chestPitch = 0.15f, p.chestYaw = -0.45f;
    p.bodyPitch = lerp(0, -0.45f, k), p.bodyRoll = SWAY * std::sin(airtime * SWAY_RATE), p.bodyTurn = 0.9f;
    p.hip = {0.35f, 0.30f}, p.knee = {0.75f, 0.85f};
    return p;
}

FlightPosture rush(float k) {
    FlightPosture p;
    p.armFwd = lerp(0.60f, 2.60f, k), p.armOut = 0.12f, p.elbow = 0.10f;
    p.chestPitch = 0.05f, p.bodyPitch = lerp(0.10f, 0.65f, k);
    bothLegs(p, lerp(0.10f, -0.10f, k), lerp(0.45f, 0.15f, k));
    return p;
}
}  // namespace

Vec2 wayInTheRig(Vec2 dodgeDir) {
    const Vec2 way{-dodgeDir.x, dodgeDir.y};
    const float len = length(way);
    return len > 1e-3f ? way * (1.0f / len) : Vec2{0, 1};
}

SkillPose dodgePose(DodgeMove move, Vec2 dodgeDir, float sec, float burst, float length) {
    SkillPose p;
    if (move == DodgeMove::Dash || sec < 0 || sec > length) return p;
    constexpr float GATHERS = 0.35f;
    const DodgeFigure& f = FIGURES[size_t(move)];
    const Vec2 way = wayInTheRig(dodgeDir);
    const float held = eased(0, GATHERS * burst, sec) * (1 - eased(burst * 0.9f, length, sec));
    const float flight = std::sin(PI * std::clamp(sec / length, 0.0f, 1.0f));
    p.weight = 1, p.rightWeight = p.leftWeight = held;
    p.rFwd = p.lFwd = f.armFwd, p.lOut = f.armOut, p.rOut = -f.armOut, p.rElbow = p.lElbow = f.elbow;
    p.rWrist = held * f.wrist, p.offhandFree = f.oneHanded ? held : 0.0f;
    p.drop = held * f.drop, p.lunge = held * f.reach * way.y, p.side = held * f.reach * way.x;
    p.spinePitch = held * (f.chestPitch + 0.5f * f.lean * way.y), p.spineRoll = -held * 0.5f * f.lean * way.x;
    p.pelvisPitch = held * 0.4f * f.lean * way.y, p.headPitch = -held * 0.6f * f.chestPitch * (f.rolls > 0 ? -1.0f : 1.0f);
    const float turned = 2 * PI * eased(0, length, sec);
    p.spin = f.turns * turned * (way.x < 0 ? -1.0f : 1.0f);
    p.tumble = f.rolls * turned;
    p.hop = f.hop * flight * flight;
    setFeet(p, f, way, held, flight);
    return p;
}

FlightPosture flightPosture(FlightMove move, float speedK, float airtime) {
    switch (move) {
        case FlightMove::Glide: return glide(speedK);
        case FlightMove::Hover: return hover(speedK);
        case FlightMove::Spiral: return spiral(speedK, airtime);
        case FlightMove::Surf: return surf(speedK, airtime);
        case FlightMove::Rush: return rush(speedK);
        default: return jet(speedK);
    }
}

}  // namespace game
