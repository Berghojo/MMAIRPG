#include "game/sim/clip_anim.hpp"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdlib>
#include <string>

#include "game/sim/anim_layers.hpp"
#include "game/sim/world_sim.hpp"

namespace game {
using namespace mm;

namespace {
constexpr const char* CLIP_FILES[] = {"quaternius_ual1.mmc", "quaternius_ual2.mmc", "transition_start_run.mmc", "transition_stop_run.mmc",
                                      "action_walk.mmc", "action_run.mmc", "action_sprint.mmc",
                                      "action_idle.mmc", "action_idle_combat.mmc", "action_idle_guard.mmc",
                                      "action_walk_w.mmc", "action_run_w.mmc", "action_sprint_w.mmc",
                                      "action_idle_w.mmc", "action_idle_combat_w.mmc", "action_idle_guard_w.mmc"};
constexpr const char* WOMANS_CLIP = "_w";
struct ClipChoice {
    const char* action;
    const char* fallback;
};
constexpr ClipChoice LOCO_CLIPS[LOCO_GAITS] = {{"action_idle", "idle"}, {"action_walk", "walk"}, {"action_run", "run"}, {"action_sprint", "sprint"}};
constexpr ClipChoice IDLE_ARMED_CLIP{"action_idle_combat", "idle_sword"};
constexpr ClipChoice IDLE_SHIELD_CLIP{"action_idle_guard", "idle_shield"};
constexpr float WALK_CLIP_SPEED = 1.5f;
constexpr float LOCO_SPEEDS[] = {WALK_CLIP_SPEED, PLAYER_RUN, PLAYER_SPRINT};
constexpr int ANALYSIS_SAMPLES = 96;
constexpr float STANCE_HEIGHT = 0.05f;
constexpr float GROUND_BAND = 0.08f;
constexpr float SUPPORT_LIFT_FROM = 0.1f;
constexpr float SUPPORT_LIFT_TO = 0.15f;
constexpr float MIN_STRIDE_SCALE = 0.25f;
constexpr float MAX_STRIDE_SCALE = 3.0f;
constexpr float MAX_WINDUP_RATE = 1.5f;
constexpr float RECOVERY_RATE = 1.25f;
constexpr float RATE_BLEND = 0.08f;
constexpr float DEFAULT_HIT_SHARE = 0.3f;
constexpr float HIT_FROM_BEHIND_COS = -0.35f;

std::atomic<bool> clipsEnabled{true};

std::string clipDirectory() {
    const char* env = std::getenv("MM_ASSETS");
    return std::string(env && *env ? env : MM_SOURCE_ASSETS) + "/anims";
}

bool envDisablesClips() {
    const char* env = std::getenv("MM_ANIM_CLIPS");
    return env && std::string(env) == "0";
}

ClipSet loadAllClips() {
    ClipSet all;
    for (const char* file : CLIP_FILES)
        if (auto set = loadClipSet(clipDirectory() + "/" + file, humanoidRig().skel)) all.merge(std::move(*set));
    return all;
}

const AnimClip* findClip(const ClipSet& set, const ClipChoice& choice, bool feminine) {
    const AnimClip* own = feminine ? set.find(std::string(choice.action) + WOMANS_CLIP) : nullptr;
    const AnimClip* action = own ? own : set.find(choice.action);
    return action ? action : set.find(choice.fallback);
}

struct FootTrack {
    std::array<float, ANALYSIS_SAMPLES> z{}, y{};
};

FootTrack trackFoot(const AnimClip& clip, int side) {
    FootTrack t;
    Pose pose(humanoidRig().skel.size());
    for (int i = 0; i < ANALYSIS_SAMPLES; ++i) {
        sampleClip(clip, clip.duration() * float(i) / float(ANALYSIS_SAMPLES), pose);
        const ClipFoot f = clipFeetOf(pose)[size_t(side)];
        t.z[size_t(i)] = f.z;
        t.y[size_t(i)] = f.ankleY;
    }
    return t;
}

float floorOf(const FootTrack& t) { return *std::min_element(t.y.begin(), t.y.end()); }

bool plantedAt(const FootTrack& t, float floor, int i) { return t.y[size_t(i)] <= floor + STANCE_HEIGHT; }

float strideOfCycle(const FootTrack& t) {
    const float floor = floorOf(t);
    std::array<float, ANALYSIS_SAMPLES> backward{};
    size_t count = 0;
    for (int i = 0; i < ANALYSIS_SAMPLES; ++i) {
        const int next = (i + 1) % ANALYSIS_SAMPLES;
        const float back = (t.z[size_t(i)] - t.z[size_t(next)]) * float(ANALYSIS_SAMPLES);
        if (t.y[size_t(i)] <= floor + GROUND_BAND && back > 0) backward[count++] = back;
    }
    if (count == 0) return 0.0f;
    std::nth_element(backward.begin(), backward.begin() + std::ptrdiff_t(count / 2), backward.begin() + std::ptrdiff_t(count));
    return backward[count / 2];
}

float plantedCentre(const FootTrack& t) {
    const float floor = floorOf(t);
    float zMin = 1e9f, zMax = -1e9f;
    for (int i = 0; i < ANALYSIS_SAMPLES; ++i) {
        if (!plantedAt(t, floor, i)) continue;
        zMin = std::min(zMin, t.z[size_t(i)]);
        zMax = std::max(zMax, t.z[size_t(i)]);
    }
    return 0.5f * (zMin + zMax);
}

float leftHeelStrike(const FootTrack& t) {
    const float floor = floorOf(t);
    int best = 0;
    for (int i = 0; i < ANALYSIS_SAMPLES; ++i) {
        const int prev = (i + ANALYSIS_SAMPLES - 1) % ANALYSIS_SAMPLES;
        const bool touchDown = plantedAt(t, floor, i) && !plantedAt(t, floor, prev);
        if (touchDown) return float(i) / float(ANALYSIS_SAMPLES);
        if (t.z[size_t(i)] > t.z[size_t(best)]) best = i;
    }
    return float(best) / float(ANALYSIS_SAMPLES);
}

LocoClip analyseLoco(const AnimClip* clip, bool cycle) {
    LocoClip loco;
    loco.clip = clip;
    if (!clip) return loco;
    const FootTrack left = trackFoot(*clip, 0), right = trackFoot(*clip, 1);
    loco.strideCentre = {plantedCentre(left), plantedCentre(right)};
    if (!cycle) return loco;
    loco.plantPhase = leftHeelStrike(left);
    loco.cycleStride = 0.5f * (strideOfCycle(left) + strideOfCycle(right));
    return loco;
}

bool isSwingAction(Action a) { return a == Action::Attack1 || a == Action::Attack2 || a == Action::Attack3; }

struct SwingClip {
    const char* name = nullptr;
    bool mirror = false;
};

SwingClip swordSwing(const CharacterState& s) {
    const bool unarmed = s.weapon == uint8_t(Weapon::None) || s.weaponDrawn < 0.5f;
    const bool dual = offhandAnimProfile(s.offhand).dual && s.weaponDrawn > 0.5f;
    if (s.action == Action::Attack1) return {unarmed ? "punch_jab" : "attack_a", false};
    if (s.action == Action::Attack2) return unarmed ? SwingClip{"punch_cross", false} : dual ? SwingClip{"attack_a", true} : SwingClip{"attack_b", false};
    return {"attack_heavy", false};
}

SwingClip swingClipOf(const CharacterState& s) {
    const int step = s.attackStep;
    switch (s.attackStyle) {
        case AttackStyle::Sword: return swordSwing(s);
        case AttackStyle::SabreShield: return {step == 0 ? "attack_a" : step == 1 ? "attack_b" : "shield_bash", false};
        case AttackStyle::GreatKatana: return {step == 1 ? "attack_b" : "attack_a", false};
        case AttackStyle::DualCleaver: return {step >= 3 ? "attack_heavy" : "attack_a", step == 0 || step == 2};
        case AttackStyle::LanternStaff:
        case AttackStyle::Rifle: return {};
    }
    return {};
}

float integratedSmoothstep(float x) {
    if (x <= 0) return 0;
    if (x >= 1) return x - 0.5f;
    return x * x * x - 0.5f * x * x * x * x;
}

struct SwingWarp {
    float start, windupRate, recoveryRate, strike, blend;
    float clipTimeAt(float t) const {
        const float from = strike - blend;
        return start + windupRate * t + (recoveryRate - windupRate) * 2.0f * blend * integratedSmoothstep((t - from) / (2.0f * blend));
    }
};

SwingWarp swingWarp(float strike, float clipHit) {
    SwingWarp w;
    w.strike = strike;
    w.blend = std::min(RATE_BLEND, 0.5f * strike);
    w.recoveryRate = RECOVERY_RATE;
    w.start = std::max(0.0f, clipHit - strike * MAX_WINDUP_RATE);
    const float halfway = 2.0f * w.blend * integratedSmoothstep(0.5f);
    w.windupRate = (clipHit - w.start - w.recoveryRate * halfway) / std::max(strike - halfway, 1e-3f);
    return w;
}

ActionClip swingAction(const HumanoidClips& clips, const CharacterState& s) {
    const SwingClip pick = swingClipOf(s);
    const AnimClip* clip = pick.name ? clips.set.find(pick.name) : nullptr;
    if (!clip) return {};
    const float strike = std::max(animStrikeTime(s), 1e-3f);
    const SwingWarp warp = swingWarp(strike, clip->event("hit", DEFAULT_HIT_SHARE * clip->duration()));
    ActionClip a;
    a.clip = clip;
    a.time = warp.clipTimeAt(s.actionTime);
    a.rate = warp.recoveryRate;
    a.mirror = pick.mirror;
    return a;
}

ActionClip scaledAction(const AnimClip* clip, const CharacterState& s, bool additive) {
    if (!clip) return {};
    const float length = std::max(animActionLength(s), 1e-3f);
    ActionClip a;
    a.clip = clip;
    a.rate = clip->duration() / length;
    a.time = s.actionTime * a.rate;
    a.additive = additive;
    return a;
}

const AnimClip* hitClipOf(const HumanoidClips& clips, const CharacterState& s) {
    return std::cos(s.hitDir) >= HIT_FROM_BEHIND_COS ? clips.hitFront : clips.hitHead;
}

void swapBones(Pose& p, int a, int b) { std::swap(p.rotation[size_t(a)], p.rotation[size_t(b)]); }
}  // namespace

bool HumanoidClips::hasLocomotion() const {
    return std::all_of(loco.begin(), loco.end(), [](const LocoClip& l) { return l.clip != nullptr; });
}

HumanoidClips analyseHumanoidClips(ClipSet set, bool feminine) {
    HumanoidClips c;
    c.set = std::move(set);
    for (size_t g = 0; g < LOCO_GAITS; ++g) c.loco[g] = analyseLoco(findClip(c.set, LOCO_CLIPS[g], feminine), g != size_t(LocoGait::Idle));
    c.idleArmed = findClip(c.set, IDLE_ARMED_CLIP, feminine);
    c.idleShield = findClip(c.set, IDLE_SHIELD_CLIP, feminine);
    c.jumpAir = c.set.find("jump_air");
    c.jumpLand = c.set.find("jump_land");
    c.hitFront = c.set.find("hit_front");
    c.hitHead = c.set.find("hit_head");
    c.cast = c.set.find("cast");
    c.startRun = c.set.find("start_run");
    c.stopRun = c.set.find("stop_run");
    return c;
}

const HumanoidClips& humanoidClips(bool feminine) {
    static const HumanoidClips mens = analyseHumanoidClips(loadAllClips(), false), womens = analyseHumanoidClips(loadAllClips(), true);
    return feminine ? womens : mens;
}

bool clipAnimationEnabled() {
    static const bool envOff = envDisablesClips();
    return clipsEnabled.load(std::memory_order_relaxed) && !envOff;
}

void setClipAnimationEnabled(bool enabled) { clipsEnabled.store(enabled, std::memory_order_relaxed); }

ClipFeet clipFeetOf(const Pose& pose) {
    const HumanoidRig& r = humanoidRig();
    const auto& b = r.skel.bones();
    const Quat pelvis = pose.rotation[size_t(r.pelvis)];
    const Vec3 pelvisPos = b[size_t(r.pelvis)].offset + pose.rootOffset;
    ClipFeet feet;
    for (size_t side = 0; side < 2; ++side) {
        const Quat thigh = pelvis * pose.rotation[size_t(r.thigh[side])];
        const Quat shin = thigh * pose.rotation[size_t(r.shin[side])];
        const Quat foot = shin * pose.rotation[size_t(r.foot[side])];
        const Vec3 hip = pelvisPos + pelvis.rotate(b[size_t(r.thigh[side])].offset);
        const Vec3 ankle = hip + thigh.rotate(b[size_t(r.shin[side])].offset) + shin.rotate(b[size_t(r.foot[side])].offset);
        const Vec3 toes = foot.rotate({0, 0, 1});
        ClipFoot& f = feet[side];
        f.x = ankle.x;
        f.z = ankle.z;
        f.ankleY = ankle.y;
        f.pitch = std::atan2(-toes.y, std::max(toes.z, 1e-3f));
        f.support = 1.0f - smoothRange(SUPPORT_LIFT_FROM, SUPPORT_LIFT_TO, ankle.y);
    }
    return feet;
}

LocoBlend locoBlend(const HumanoidClips& clips, float speed, float moveK, float walkPhase, float idleClock) {
    LocoBlend b;
    b.weight[size_t(LocoGait::Idle)] = 1.0f - moveK;
    const BlendPair pair = blendSpace1D(LOCO_SPEEDS, speed);
    b.weight[size_t(pair.lower) + 1] += moveK * (1.0f - pair.t);
    b.weight[size_t(pair.upper) + 1] += moveK * pair.t;
    for (size_t g = 0; g < LOCO_GAITS; ++g) {
        const LocoClip& l = clips.loco[g];
        if (!l.clip) continue;
        const float phase = g == size_t(LocoGait::Idle) ? idleClock / std::max(l.clip->duration(), 1e-3f) : walkPhase + l.plantPhase;
        b.time[g] = clipTime(*l.clip, phase * l.clip->duration());
    }
    return b;
}

float clipStrideScale(const LocoClip& loco, float speed, float heavy) {
    if (loco.cycleStride < 1e-3f) return 1.0f;
    return std::clamp(2.0f * actorStepLength(speed, heavy) / loco.cycleStride, MIN_STRIDE_SCALE, MAX_STRIDE_SCALE);
}

ActionClip actionClipOf(const HumanoidClips& clips, const CharacterState& s) {
    if (isSwingAction(s.action)) return swingAction(clips, s);
    if (s.action == Action::Cast) return scaledAction(clips.cast, s, false);
    if (s.action == Action::Hit) return scaledAction(hitClipOf(clips, s), s, true);
    return {};
}

int clipIndexOf(const HumanoidClips& clips, const AnimClip* clip) {
    if (!clip) return -1;
    return int(clip - clips.set.clips.data());
}

const AnimClip* clipAt(const HumanoidClips& clips, int index) {
    return index >= 0 && size_t(index) < clips.set.clips.size() ? &clips.set.clips[size_t(index)] : nullptr;
}

void mirrorPose(Pose& pose) {
    const HumanoidRig& r = humanoidRig();
    for (const auto* chain : {&r.shoulder, &r.upperArm, &r.foreArm, &r.hand, &r.thigh, &r.shin, &r.foot}) swapBones(pose, (*chain)[0], (*chain)[1]);
    const size_t n = std::min(pose.rotation.size(), r.skel.size());
    for (size_t i = 0; i < n; ++i) {
        Quat& q = pose.rotation[i];
        q = {q.x, -q.y, -q.z, q.w};
    }
    pose.rootOffset.x = -pose.rootOffset.x;
}

}  // namespace game
