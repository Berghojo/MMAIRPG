#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <string>
#include <vector>

#include "engine/anim/skeleton.hpp"
#include "game/sim/anim_layers.hpp"
#include "game/sim/character.hpp"
#include "game/sim/clip_anim.hpp"
#include "game/sim/world_sim.hpp"
#include "tests/test.hpp"

using namespace mm;

namespace {
constexpr float PROBE_HZ = 60.0f;
constexpr float SLOW_DT = 1.0f / 30.0f;
constexpr float FAST_DT = 1.0f / 144.0f;
constexpr float CHECKPOINT = 0.05f;
constexpr float ACCELERATION = 9.0f;
constexpr float TURN_RATE = 12.0f;
constexpr float GRAVITY = 22.0f;
constexpr float CONTACT_HEIGHT = 0.11f;
constexpr float CONTACT_SPEED = 0.6f;
constexpr float EVENT_SLACK = 1e-4f;
constexpr float TRANSITION_WINDOW = 0.15f;

Vec3 translationOf(const Mat4& m) { return {m.m[12], m.m[13], m.m[14]}; }
float angleBetween(const Mat4& a, const Mat4& b) {
    Vec3 ax[3], bx[3];
    for (int c = 0; c < 3; ++c) ax[c] = {a.m[size_t(c * 4)], a.m[size_t(c * 4 + 1)], a.m[size_t(c * 4 + 2)]}, bx[c] = {b.m[size_t(c * 4)], b.m[size_t(c * 4 + 1)], b.m[size_t(c * 4 + 2)]};
    const float tr = dot(ax[0], bx[0]) + dot(ax[1], bx[1]) + dot(ax[2], bx[2]);
    return std::acos(std::clamp((tr - 1.0f) * 0.5f, -1.0f, 1.0f));
}
float entry(const Mat4& m, int row, int col) { return m.m[size_t(col * 4 + row)]; }
Vec3 turnBetween(const Mat4& a, const Mat4& b) {
    float r[3][3];
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j) {
            r[i][j] = 0;
            for (int k = 0; k < 3; ++k) r[i][j] += entry(b, i, k) * entry(a, j, k);
        }
    const Vec3 skew{0.5f * (r[2][1] - r[1][2]), 0.5f * (r[0][2] - r[2][0]), 0.5f * (r[1][0] - r[0][1])};
    const float angle = angleBetween(a, b), sine = length(skew);
    return sine > 1e-6f ? skew * (angle / sine) : Vec3{};
}

struct Driver {
    game::CharacterState s;
    float time = 0;
    float prevTime = -1;
    float targetSpeed = 0;
    float moveYaw = 0;
    bool faceMovement = true;
    float actionLength = 0;
    std::vector<game::Action> queue;
};

using Script = std::function<void(Driver&, float)>;

void startAction(Driver& d, game::Action a, float length) {
    d.s.action = a;
    d.s.actionTime = 0;
    d.actionLength = length;
}

void stepAction(Driver& d, float dt) {
    if (d.s.action == game::Action::None) return;
    d.s.actionTime += dt;
    if (d.s.actionTime < d.actionLength) return;
    d.s.action = game::Action::None;
    d.s.actionTime = 0;
    if (d.queue.empty()) return;
    const game::Action next = d.queue.front();
    d.queue.erase(d.queue.begin());
    startAction(d, next, game::actionDuration(next));
}

void stepMotion(Driver& d, float dt) {
    game::CharacterState& s = d.s;
    const Vec2 want{std::sin(d.moveYaw) * d.targetSpeed, std::cos(d.moveYaw) * d.targetSpeed};
    const Vec2 diff = want - s.velocity;
    const float step = ACCELERATION * dt * (s.action == game::Action::Dodge ? 3.0f : 1.0f);
    s.velocity = length(diff) <= step ? want : s.velocity + diff * (step / length(diff));
    const float speed = length(s.velocity);
    if (d.faceMovement && speed > 0.5f) {
        const float goal = std::atan2(s.velocity.x, s.velocity.y);
        const float delta = std::remainder(goal - s.yaw, 2.0f * PI);
        s.yaw += std::clamp(delta, -TURN_RATE * dt, TURN_RATE * dt);
    }
    s.pos.x += s.velocity.x * dt, s.pos.z += s.velocity.y * dt;
    if (s.action != game::Action::Dodge) s.walkPhase = std::fmod(s.walkPhase + speed * dt / (2.0f * game::actorStepLength(speed, game::heavyInHand(s))), 1.0f);
    if (!s.airborne) return;
    s.pos.y += s.vertVel * dt;
    if (!s.boosting) s.vertVel -= GRAVITY * dt;
    if (s.pos.y <= 0 && s.vertVel < 0) s.pos.y = 0, s.airborne = false, s.vertVel = 0;
}

struct Frame {
    float time = 0;
    std::vector<Mat4> local, world;
};

struct Metrics {
    float kink = 0;
    float pop = 0;
    float jerk = 0;
    float slide = 0;
    float rateGap = 0;
};

struct Recorder {
    std::vector<float> transitions;
    bool nearTransition(float t) const {
        for (const float at : transitions)
            if (t >= at - 1e-4f && t <= at + TRANSITION_WINDOW) return true;
        return false;
    }
    std::vector<Frame> frames;
    std::vector<Frame> checkpoints;
};

int stateSignature(const Driver& d) {
    return int(d.s.action) * 1000 + int(d.s.airborne) * 100 + int(d.s.boosting) * 10 + int(std::lround(d.targetSpeed)) % 10;
}

void capture(const Driver& d, const game::Ground& ground, Frame& f) {
    const game::HumanoidAnimator anim;
    thread_local mm::Pose pose;
    Mat4 root;
    anim.evaluate(d.s, ground, pose, root);
    const mm::Skeleton& skel = game::humanoidRig().skel;
    computeWorld(skel, pose, Mat4::translate({0, 0, 0}), f.local);
    computeWorld(skel, pose, root, f.world);
    f.time = d.time;
}

Recorder run(const Script& script, uint8_t weapon, const std::function<float(int)>& dtOf, float duration) {
    Driver d;
    d.s.weapon = weapon;
    d.s.weaponDrawn = weapon ? 1.0f : 0.0f;
    d.s.seed = 11;
    const game::Ground ground;
    Recorder rec;
    float nextCheckpoint = CHECKPOINT;
    game::stepAnimation(d.s, 0.0f, &ground);
    for (int i = 0; d.time < duration - 1e-5f; ++i) {
        float dt = dtOf(i);
        if (d.s.action != game::Action::None) dt = std::min(dt, std::max(d.actionLength - d.s.actionTime, 1e-4f));
        const bool checkpoint = d.time + dt >= nextCheckpoint - 1e-5f;
        if (checkpoint) dt = nextCheckpoint - d.time;
        const int before = stateSignature(d);
        script(d, d.time);
        d.prevTime = d.time;
        stepAction(d, dt);
        stepMotion(d, dt);
        d.time += dt;
        d.s.time = d.time;
        game::stepAnimation(d.s, dt, &ground);
        if (stateSignature(d) != before) rec.transitions.push_back(d.time);
        Frame f;
        capture(d, ground, f);
        if (checkpoint) rec.checkpoints.push_back(f), nextCheckpoint += CHECKPOINT;
        rec.frames.push_back(std::move(f));
    }
    return rec;
}

float maxPop(const Recorder& r) {
    float worst = 0, when = 0;
    size_t bone = 0;
    for (size_t i = 1; i < r.frames.size(); ++i)
        for (size_t b = 0; b < r.frames[i].local.size() && r.nearTransition(r.frames[i].time); ++b) {
            const float a = angleBetween(r.frames[i - 1].local[b], r.frames[i].local[b]);
            if (a > worst) worst = a, when = r.frames[i].time, bone = b;
        }
    if (std::getenv("MM_ANIM_DIAG")) std::printf("      groesster Sprung %.3f rad bei %.3f s, %s\n", double(worst), double(when), game::humanoidRig().skel.bones()[bone].name.c_str());
    return worst;
}

float maxKink(const Recorder& r) {
    float worst = 0, when = 0;
    size_t bone = 0;
    for (size_t i = 2; i < r.frames.size(); ++i)
        for (size_t b = 0; b < r.frames[i].local.size() && r.nearTransition(r.frames[i].time); ++b) {
            const Vec3 before = turnBetween(r.frames[i - 2].local[b], r.frames[i - 1].local[b]);
            const Vec3 now = turnBetween(r.frames[i - 1].local[b], r.frames[i].local[b]);
            const float k = length(now - before);
            if (k > worst) worst = k, when = r.frames[i].time, bone = b;
        }
    if (std::getenv("MM_ANIM_DIAG")) std::printf("      groesster Knick %.3f rad bei %.3f s, %s\n", double(worst), double(when), game::humanoidRig().skel.bones()[bone].name.c_str());
    return worst;
}

float maxJerk(const Recorder& r) {
    float worst = 0;
    const float dt = 1.0f / PROBE_HZ;
    for (size_t i = 3; i < r.frames.size(); ++i)
        for (size_t b = 0; b < r.frames[i].local.size(); ++b) {
            Vec3 p[4];
            for (size_t k = 0; k < 4; ++k) p[k] = translationOf(r.frames[i - 3 + k].local[b]);
            const Vec3 third = p[3] - p[2] * 3.0f + p[1] * 3.0f - p[0];
            worst = std::max(worst, length(third) / (dt * dt * dt));
        }
    return worst;
}

float maxSlide(const Recorder& r) {
    const auto& rig = game::humanoidRig();
    float worst = 0;
    for (int side = 0; side < 2; ++side) {
        const size_t bone = size_t(rig.foot[size_t(side)]);
        bool planted = false;
        Vec3 anchor{};
        for (size_t i = 1; i < r.frames.size(); ++i) {
            const Vec3 a = translationOf(r.frames[i - 1].world[bone]), b = translationOf(r.frames[i].world[bone]);
            const float speed = length(Vec2{b.x - a.x, b.z - a.z}) * PROBE_HZ;
            const bool contact = b.y < CONTACT_HEIGHT && speed < CONTACT_SPEED;
            if (contact && !planted) anchor = b;
            if (contact) worst = std::max(worst, length(Vec2{b.x - anchor.x, b.z - anchor.z}));
            planted = contact;
        }
    }
    return worst;
}

float maxRateGap(const Recorder& a, const Recorder& b) {
    float worst = 0, when = 0;
    size_t worstBone = 0;
    const size_t n = std::min(a.checkpoints.size(), b.checkpoints.size());
    for (size_t i = 0; i < n; ++i)
        for (size_t bone = 0; bone < a.checkpoints[i].local.size(); ++bone) {
            const float gap = angleBetween(a.checkpoints[i].local[bone], b.checkpoints[i].local[bone]);
            if (gap > worst) worst = gap, when = a.checkpoints[i].time, worstBone = bone;
        }
    if (std::getenv("MM_ANIM_DIAG")) std::printf("      groesste Abweichung 30/144 Hz %.3f rad bei %.3f s, %s\n", double(worst), double(when), game::humanoidRig().skel.bones()[worstBone].name.c_str());
    return worst;
}

float fixedDt(int) { return 1.0f / PROBE_HZ; }
float unevenDt(int i) { return i % 2 ? FAST_DT : SLOW_DT; }

struct Sequence {
    const char* name;
    float duration;
    uint8_t weapon;
    Script script;
};

void at(const Driver& d, float from, const std::function<void()>& fn) {
    if (d.time >= from - EVENT_SLACK && d.prevTime < from - EVENT_SLACK) fn();
}

std::vector<Sequence> sequences() {
    const uint8_t sabre = uint8_t(game::Weapon::Sabre);
    std::vector<Sequence> out;
    out.push_back({"gehen-laufen-sprinten-stopp", 7.0f, 0, [=](Driver& d, float t) {
                       d.targetSpeed = t < 0.5f ? 0.0f : t < 2.0f ? 1.5f : t < 3.5f ? game::PLAYER_RUN : t < 5.0f ? game::PLAYER_SPRINT : 0.0f;
                   }});
    out.push_back({"wende-180-im-lauf", 3.5f, 0, [=](Driver& d, float t) {
                       d.targetSpeed = game::PLAYER_RUN;
                       d.moveYaw = t < 1.5f ? 0.0f : PI;
                   }});
    out.push_back({"seitwaerts-start-stopp", 4.0f, 0, [=](Driver& d, float t) {
                       d.faceMovement = false;
                       d.targetSpeed = (t > 0.3f && t < 1.5f) || (t > 2.2f && t < 3.2f) ? 4.0f : 0.0f;
                       d.moveYaw = t < 2.0f ? PI / 2 : PI;
                   }});
    out.push_back({"leichte-combo-x3", 3.0f, sabre, [=](Driver& d, float) {
                       at(d, 0.3f, [&] {
                           startAction(d, game::Action::Attack1, game::actionDuration(game::Action::Attack1));
                           d.queue = {game::Action::Attack2, game::Action::Attack3};
                       });
                   }});
    out.push_back({"laufen-angriff-laufen", 3.0f, sabre, [=](Driver& d, float t) {
                       d.targetSpeed = t > 1.0f && t < 1.7f ? 2.5f : game::PLAYER_RUN;
                       at(d, 1.0f, [&] { startAction(d, game::Action::Attack1, game::actionDuration(game::Action::Attack1)); });
                   }});
    out.push_back({"schwerer-angriff", 2.0f, sabre, [=](Driver& d, float) {
                       at(d, 0.3f, [&] { startAction(d, game::Action::Attack3, game::actionDuration(game::Action::Attack3)); });
                   }});
    out.push_back({"ausweichen-4-richtungen", 3.2f, 0, [=](Driver& d, float) {
                       const Vec2 dirs[] = {{0, 1}, {0, -1}, {-1, 0}, {1, 0}};
                       for (int k = 0; k < 4; ++k)
                           at(d, 0.3f + 0.7f * float(k), [&] {
                               d.s.dodgeDir = dirs[k];
                               startAction(d, game::Action::Dodge, game::DODGE_TIME);
                               d.s.velocity = Vec2{std::cos(d.s.yaw) * dirs[k].x + std::sin(d.s.yaw) * dirs[k].y,
                                                   -std::sin(d.s.yaw) * dirs[k].x + std::cos(d.s.yaw) * dirs[k].y} * 9.0f;
                           });
                       d.targetSpeed = 0;
                   }});
    out.push_back({"sprung-landung", 2.5f, 0, [=](Driver& d, float) {
                       at(d, 0.4f, [&] { d.s.airborne = true, d.s.vertVel = 7.0f; });
                   }});
    out.push_back({"boost-fall-landung", 4.0f, 0, [=](Driver& d, float t) {
                       at(d, 0.3f, [&] { d.s.airborne = true, d.s.vertVel = 3.0f, d.s.pos.y = 0.01f; });
                       d.s.boosting = d.s.airborne && t < 2.0f;
                       if (d.s.boosting) d.s.vertVel = 0.5f;
                       d.targetSpeed = t < 2.0f && t > 0.3f ? 8.0f : 0.0f;
                   }});
    out.push_back({"treffer-reaktion", 1.8f, 0, [=](Driver& d, float) {
                       at(d, 0.4f, [&] {
                           d.s.hitDir = 0.4f;
                           game::applyHitImpulse(d.s, 0.4f, 1.0f);
                           startAction(d, game::Action::Hit, game::actionDuration(game::Action::Hit));
                       });
                   }});
    return out;
}

Metrics measure(const Sequence& q) {
    const Recorder fixed = run(q.script, q.weapon, fixedDt, q.duration);
    const Recorder uneven = run(q.script, q.weapon, unevenDt, q.duration);
    return {maxKink(fixed), maxPop(fixed), maxJerk(fixed), maxSlide(fixed), maxRateGap(fixed, uneven)};
}

}  // namespace

TEST("Animation: Messprotokoll Clips gegen prozedural (nur mit MM_ANIM_PROBE)") {
    if (!std::getenv("MM_ANIM_PROBE")) return;
    std::printf("    %-28s | %-34s | %-34s\n", "Sequenz", "prozedural: knick pop jerk rutsch fps", "Clips: knick pop jerk rutsch fps");
    for (const Sequence& q : sequences()) {
        game::setClipAnimationEnabled(false);
        const Metrics before = measure(q);
        game::setClipAnimationEnabled(true);
        const Metrics after = measure(q);
        std::printf("    %-28s | %6.3f %6.3f %7.0f %6.3f %6.3f | %6.3f %6.3f %7.0f %6.3f %6.3f\n", q.name, double(before.kink), double(before.pop), double(before.jerk),
                    double(before.slide), double(before.rateGap), double(after.kink), double(after.pop), double(after.jerk), double(after.slide), double(after.rateGap));
    }
}

TEST("Clips: Laufzyklen analysiert (nur mit MM_ANIM_PROBE)") {
    if (!std::getenv("MM_ANIM_PROBE")) return;
    const game::HumanoidClips& c = game::humanoidClips();
    for (const game::LocoClip& l : c.loco)
        if (l.clip)
            std::printf("    %-8s %.2f s  Aufsetzen %.2f  Doppelschritt %.3f m (%.2f m/s)  Mitte %.3f/%.3f\n", l.clip->name.c_str(),
                        double(l.clip->duration()), double(l.plantPhase), double(l.cycleStride), double(l.cycleStride / l.clip->duration()),
                        double(l.strideCentre[0]), double(l.strideCentre[1]));
}

TEST("Animation: Spur eines Knochens (nur mit MM_ANIM_TRACE)") {
    const char* trace = std::getenv("MM_ANIM_TRACE");
    if (!trace) return;
    const float from = float(std::atof(std::getenv("MM_TRACE_FROM"))), to = float(std::atof(std::getenv("MM_TRACE_TO")));
    const int bone = game::humanoidRig().skel.find(std::getenv("MM_TRACE_BONE"));
    for (const Sequence& q : sequences()) {
        if (std::string(q.name) != trace) continue;
        const Recorder r = run(q.script, q.weapon, fixedDt, q.duration);
        for (size_t i = 1; i < r.frames.size(); ++i) {
            if (r.frames[i].time < from || r.frames[i].time > to) continue;
            const Vec3 p = translationOf(r.frames[i].local[size_t(bone)]);
            std::printf("    %.3f  dreh %.3f  pos %.3f %.3f %.3f\n", double(r.frames[i].time), double(angleBetween(r.frames[i - 1].local[size_t(bone)], r.frames[i].local[size_t(bone)])),
                        double(p.x), double(p.y), double(p.z));
        }
    }
}

namespace {
constexpr float MAX_POP_RADIANS = 0.58f;
constexpr float MAX_ATTACK_ENTRY_POP_RADIANS = 0.31f;
constexpr float MAX_COMBO_POP_RADIANS = 0.37f;
constexpr float MAX_START_POP_RADIANS = 0.18f;
constexpr float MAX_PLANTED_DRIFT = 0.08f;
constexpr float MAX_RATE_GAP_RADIANS = 0.3f;

Metrics clipMetrics(const char* name) {
    game::setClipAnimationEnabled(true);
    for (const Sequence& q : sequences())
        if (std::string(q.name) == name) return measure(q);
    return {};
}
}  // namespace

TEST("Animation: keine Posenspruenge beim Wechsel Laufen-Angriff") {
    if (!game::humanoidClips().hasLocomotion()) return;
    CHECK(clipMetrics("laufen-angriff-laufen").pop < MAX_POP_RADIANS);
    CHECK(clipMetrics("leichte-combo-x3").pop < MAX_POP_RADIANS);
    CHECK(clipMetrics("ausweichen-4-richtungen").pop < MAX_POP_RADIANS);
    CHECK(clipMetrics("treffer-reaktion").pop < MAX_POP_RADIANS);
}

TEST("Animation: Uebergang Laufen-Angriff ohne Posensprung") {
    if (!game::humanoidClips().hasLocomotion()) return;
    CHECK(clipMetrics("laufen-angriff-laufen").pop <= MAX_ATTACK_ENTRY_POP_RADIANS);
    CHECK(clipMetrics("leichte-combo-x3").pop <= MAX_COMBO_POP_RADIANS);
    CHECK(clipMetrics("schwerer-angriff").pop <= MAX_ATTACK_ENTRY_POP_RADIANS);
}

TEST("Animation: Anlauf und Abstoppen mit Uebergangsclip") {
    const game::HumanoidClips& c = game::humanoidClips();
    if (!c.hasLocomotion()) return;
    CHECK(c.startRun != nullptr);
    CHECK(c.stopRun != nullptr);
    for (const AnimClip* clip : {c.startRun, c.stopRun}) {
        if (!clip) continue;
        CHECK(clip->duration() > 0.3f && clip->duration() < 0.8f);
        for (int bone = 0; bone < clip->bones; ++bone) {
            const Quat first = clip->rotation[size_t(bone)];
            const Quat last = clip->rotation[size_t((clip->frames - 1) * clip->bones + bone)];
            CHECK_NEAR(std::abs(first.x * last.x + first.y * last.y + first.z * last.z + first.w * last.w), 1.0f, 1e-3f);
        }
    }
    CHECK(clipMetrics("wende-180-im-lauf").pop <= MAX_START_POP_RADIANS);
    CHECK(clipMetrics("seitwaerts-start-stopp").pop <= MAX_START_POP_RADIANS);
}

TEST("Animation: Fuesse rutschen beim Laufen nicht") {
    if (!game::humanoidClips().hasLocomotion()) return;
    CHECK(clipMetrics("gehen-laufen-sprinten-stopp").slide < MAX_PLANTED_DRIFT);
    CHECK(clipMetrics("wende-180-im-lauf").slide < MAX_PLANTED_DRIFT);
}

TEST("Animation: gleiche Pose bei 30 und 144 Hz") {
    if (!game::humanoidClips().hasLocomotion()) return;
    CHECK(clipMetrics("gehen-laufen-sprinten-stopp").rateGap < MAX_RATE_GAP_RADIANS);
    CHECK(clipMetrics("laufen-angriff-laufen").rateGap < MAX_RATE_GAP_RADIANS);
    CHECK(clipMetrics("sprung-landung").rateGap < MAX_RATE_GAP_RADIANS);
}

namespace {
constexpr float DEGREES = 180.0f / PI;
constexpr int CYCLE_SAMPLES = 48;

struct PoseSample {
    std::vector<Mat4> bones;
    Vec3 at(int bone) const { return translationOf(bones[size_t(bone)]); }
    Vec3 axis(int bone, Vec3 local) const { return bones[size_t(bone)].transformDir(local); }
};

std::vector<PoseSample> steadyCycle(float speed, uint8_t weapon, float seconds) {
    const Script steady = [speed](Driver& d, float) { d.targetSpeed = speed; };
    constexpr float WARM_UP = 3.0f;
    const Recorder r = run(steady, weapon, [seconds](int) { return seconds / float(CYCLE_SAMPLES); }, WARM_UP + seconds);
    std::vector<PoseSample> out;
    for (const Frame& f : r.frames)
        if (f.time >= WARM_UP) out.push_back({f.local});
    return out;
}

float runCycleSeconds(float speed) { return 2.0f * game::actorStepLength(speed) / speed; }

struct Range {
    float low = 1e9f, high = -1e9f;
    void add(float v) { low = std::min(low, v), high = std::max(high, v); }
    float span() const { return high - low; }
};

Range torsoLeanDegrees(const std::vector<PoseSample>& cycle) {
    Range lean;
    for (const PoseSample& p : cycle) {
        const Vec3 up = p.axis(game::humanoidRig().chest, {0, 1, 0});
        lean.add(std::atan2(up.z, up.y) * DEGREES);
    }
    return lean;
}

Range heightOf(const std::vector<PoseSample>& cycle, int bone) {
    Range height;
    for (const PoseSample& p : cycle) height.add(p.at(bone).y);
    return height;
}

Range forwardOf(const std::vector<PoseSample>& cycle, int bone) {
    Range forward;
    for (const PoseSample& p : cycle) forward.add(p.at(bone).z);
    return forward;
}
}  // namespace

TEST("Bewegung: Lauf und Sprint mit Vorlage statt Buckel, Blick nach vorn, hohe Schrittfrequenz") {
    if (!game::humanoidClips().hasLocomotion()) return;
    const auto& rig = game::humanoidRig();
    const auto runCycle = steadyCycle(game::PLAYER_RUN, 0, runCycleSeconds(game::PLAYER_RUN));
    const auto sprintCycle = steadyCycle(game::PLAYER_SPRINT, 0, runCycleSeconds(game::PLAYER_SPRINT));
    const Range runLean = torsoLeanDegrees(runCycle), sprintLean = torsoLeanDegrees(sprintCycle);
    CHECK(runLean.low > 10.0f && runLean.high < 32.0f);
    CHECK(sprintLean.low > runLean.low + 4.0f && sprintLean.high < 45.0f);
    for (const auto* cycle : {&runCycle, &sprintCycle})
        for (const PoseSample& p : *cycle) CHECK(std::abs(p.axis(rig.head, {0, 0, 1}).y) < 0.25f);
    CHECK(1.0f / runCycleSeconds(game::PLAYER_RUN) > 1.7f);
    CHECK(1.0f / runCycleSeconds(game::PLAYER_SPRINT) > 2.1f);
}

TEST("Bewegung: Waffenarm pumpt im Lauf mit statt starr zu stehen") {
    if (!game::humanoidClips().hasLocomotion()) return;
    const auto cycle = steadyCycle(game::PLAYER_RUN, uint8_t(game::Weapon::Sabre), runCycleSeconds(game::PLAYER_RUN));
    CHECK(forwardOf(cycle, game::humanoidRig().hand[1]).span() > 0.25f);
}

TEST("Idle: wippt auf stehenden Fuessen, mit Waffe tiefer als ohne") {
    if (!game::humanoidClips().hasLocomotion()) return;
    const auto& rig = game::humanoidRig();
    constexpr float LOOP_SECONDS = 2.4f, STANDING_TALL_STILL_BREATHES = 0.010f, READY_FOR_A_FIGHT = 0.018f;
    const auto ready = steadyCycle(0.0f, 0, LOOP_SECONDS), combat = steadyCycle(0.0f, uint8_t(game::Weapon::Sabre), LOOP_SECONDS);
    const Range readyHips = heightOf(ready, rig.pelvis), combatHips = heightOf(combat, rig.pelvis);
    CHECK(readyHips.span() > STANDING_TALL_STILL_BREATHES);
    CHECK(combatHips.span() > READY_FOR_A_FIGHT);
    CHECK(combatHips.high < readyHips.low - 0.03f);
    for (const auto* loop : {&ready, &combat})
        for (const int foot : rig.foot) CHECK(forwardOf(*loop, foot).span() < 0.01f);
}
