#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <utility>

#include "game/sim/ability_movement.hpp"
#include "game/sim/world_sim.hpp"

namespace game {
using namespace mm;

namespace {
constexpr float TIME_SLICE = 1.0f / 120.0f;
constexpr float TIME_EPSILON = 1e-5f;
constexpr float GLIDE_STEP = 0.1f;
constexpr float SMALLEST_GLIDE = 0.02f;
constexpr float BLOCKED_PROGRESS = 0.35f;
constexpr float LEDGE_DROP = 0.6f;
constexpr float BODY_GAP = 0.25f;
constexpr float ANTICIPATION_WALK = 0.45f;
constexpr float FULL_CHARGE_PATIENCE = 2.5f;
constexpr float SHORTEST_GUARD_CHARGE = 0.25f;
constexpr float TURN_RATE = 16.0f;
constexpr float SIDE_INPUT = 0.3f;
constexpr float REACH_OF_BODY = 0.3f;
constexpr float REACH_HEIGHT = 2.0f;
float reachOfBody(const Actor& a) { return std::max(REACH_OF_BODY * a.anim.scale, colossalGirth(a)); }
constexpr float STRIKE_POINT_BLANK = 0.5f;
constexpr float STRIKE_CENTRE = 0.5f;
constexpr float FULL_FORCE_METRES = 2.5f;
constexpr float MOMENTUM_POWER = 0.25f;
constexpr float STRIKE_HOLD = 0.045f;
constexpr float BROKEN_COOLDOWN_SHARE = 0.35f;
constexpr float DRONE_MUZZLE_HEIGHT = 1.7f;
constexpr float ZONE_GUARD_OVERLAP = 0.15f;
constexpr float PULL_STOPS_AT = 0.9f;
constexpr float ECHO_SLOW_SECONDS = 2.0f;
constexpr float FLURRY_HOLD_SHARE = 0.2f;
constexpr std::array<float, 6> FLURRY_TILTS{0.3f, -0.75f, 1.05f, -0.25f, 0.7f, -1.1f};
bool isFlurry(const SkillDef& sk) { return sk.motion.hang > 0; }
bool travels(const SkillDef& sk, float time) {
    const MotionDef* stage = movingStage(sk, time);
    return stage && stage->distance > 0;
}
constexpr float ANSWER_SPEED = 11.0f;
constexpr float DOMINO_SECONDS = 4.0f, DOMINO_REACH = 1.6f, DOMINO_FUSE = 0.22f;
constexpr int MOST_DOMINOES = 6;
constexpr float ZONE_SHIELD_SECONDS = 6.0f;

float angleDiff(float a, float b) { return std::remainder(b - a, 2 * PI); }
Vec2 flat(Vec3 p) { return {p.x, p.z}; }
Vec2 headingOf(float yaw) { return {std::sin(yaw), std::cos(yaw)}; }
float yawOf(Vec2 direction) { return std::atan2(direction.x, direction.y); }
bool hostileTo(const Actor& a, const Actor& o) { return o.faction != a.faction && o.reachable() && o.instance == a.instance; }
/** Bosses, brutes and titans hold their ground. */
bool light(const Actor& o) { return o.kind != EnemyKind::Boss && o.kind != EnemyKind::Brute && colossalGirth(o) <= 0; }
bool partyAlly(const Actor& a, const Actor& o) { return o.faction == a.faction && (o.slot >= 0 || o.id == a.id) && o.instance == a.instance; }
float distanceToSegment(Vec2 p, Vec2 a, Vec2 b) {
    const Vec2 ab = b - a;
    const float squared = dot(ab, ab);
    const float along = squared > 1e-8f ? std::clamp(dot(p - a, ab) / squared, 0.0f, 1.0f) : 0.0f;
    return length(p - (a + ab * along));
}
bool delivers(AbilityCue cue) { return cue == AbilityCue::Strike || cue == AbilityCue::Burst || cue == AbilityCue::Hunt; }
/** Charges strike whoever stands in their way instead of striking them at the end; for all others the way is a bonus. */
bool brushIsItsBlow(const SkillDef& sk) { return brushShare(sk) >= 1.0f; }
using Movement = AbilityMovementController;

float shareAt(const SkillDef& sk, float distance, float reach) {
    if (sk.falloff >= 1 || reach <= FULL_FORCE_METRES) return 1;
    return 1.0f + (sk.falloff - 1.0f) * std::clamp((distance - FULL_FORCE_METRES) / (reach - FULL_FORCE_METRES), 0.0f, 1.0f);
}
}  // namespace

float WorldSim::freeAhead(const Actor& a, Vec2 direction, float reach) const {
    for (const Actor& o : actors_) {
        if (!hostileTo(a, o)) continue;
        const Vec2 d = flat(o.anim.pos) - flat(a.anim.pos);
        const float along = dot(d, direction);
        const float contact = ACTOR_RADIUS * (a.anim.scale + o.anim.scale) + BODY_GAP;
        const float lateralSquared = dot(d, d) - along * along;
        if (along <= 0 || lateralSquared >= contact * contact) continue;
        reach = std::min(reach, std::max(0.0f, along - std::sqrt(contact * contact - lateralSquared)));
    }
    return reach;
}

bool WorldSim::glide(Actor& a, Vec2 step, float seconds, bool throughBodies) {
    const float distance = length(step);
    if (distance < 1e-6f) return true;
    const Vec2 direction = step * (1.0f / distance);
    const int parts = std::max(1, int(std::ceil(distance / GLIDE_STEP)));
    const float part = distance / float(parts), partSeconds = std::max(seconds, 1e-4f) / float(parts);
    for (int k = 0; k < parts; ++k) {
        const float open = throughBodies ? part : freeAhead(a, direction, part);
        if (open < BLOCKED_PROGRESS * part) return false;
        const Vec2 before = flat(a.anim.pos);
        const Vec2 next = before + direction * open;
        if (!a.anim.airborne && ground_.height(next.x, next.y, a.anim.pos.y) < a.anim.pos.y - LEDGE_DROP) return false;
        a.anim.velocity = direction * (open / partSeconds);
        moveActor(a, direction, open / partSeconds, partSeconds, false);
        if (dot(flat(a.anim.pos) - before, direction) < BLOCKED_PROGRESS * open) return false;
        if (open < part) return false;
    }
    return true;
}

Vec3 WorldSim::abilityDestination(Actor& a, const AbilityRun& run, const MotionDef& motion) {
    const Vec3 pos = a.anim.pos;
    const Vec2 velocity = a.anim.velocity;
    const float walkPhase = a.anim.walkPhase, speed = a.speed;
    const float metres = motion.distance * run.stageShare;
    const int parts = std::max(1, int(std::ceil(metres / GLIDE_STEP)));
    for (int k = 0; k < parts; ++k) {
        const Vec2 from = pathOffset(motion, float(k) / float(parts), run.direction, run.side);
        const Vec2 to = pathOffset(motion, float(k + 1) / float(parts), run.direction, run.side);
        if (!glide(a, (to - from) * run.stageShare, TIME_SLICE, motion.throughBodies)) break;
    }
    const Vec3 destination = a.anim.pos;
    a.anim.pos = pos;
    a.anim.velocity = velocity;
    a.anim.walkPhase = walkPhase;
    a.speed = speed;
    return destination;
}

float WorldSim::roomToSide(Actor& a, const SkillDef& sk, AbilityRun run, float side) {
    run.side = side;
    run.direction = Movement::baseDirection(sk, {run.aim, {}, side, false, {}, {}});
    return length(flat(abilityDestination(a, run, sk.motion)) - flat(a.anim.pos));
}

AbilityRun WorldSim::planAbility(Actor& a, int slot, int targetId) {
    constexpr float ROOM_MATTERS = 0.3f;
    const SkillDef& sk = skillOf(a, slot);
    AbilityRun run;
    run.slot = slot;
    run.build = sk.build;
    run.target = targetId;
    run.origin = run.stageOrigin = a.anim.pos;
    run.momentum = std::clamp(a.momentum, 0.0f, 1.0f);
    run.aloft = a.anim.airborne;
    run.breath = sk.breath.power > 0 ? a.breath : 0;
    const Actor* t = targetId ? find(targetId) : nullptr;
    const Vec2 facing = headingOf(a.anim.yaw);
    run.aim = t && t != &a ? unitOr(flat(t->anim.pos) - flat(a.anim.pos), facing) : facing;
    const float sideInput = dot(a.wish, rightOf(run.aim));
    run.side = a.lastSideRight ? -1.0f : 1.0f;
    if (std::abs(sideInput) > SIDE_INPUT) {
        run.side = sideInput > 0 ? 1.0f : -1.0f;
    } else if (Movement::sidesteps(sk.motion.mode)) {
        const float same = roomToSide(a, sk, run, run.side), other = roomToSide(a, sk, run, -run.side);
        if (other > same + ROOM_MATTERS) run.side = -run.side;
    }
    run.direction = Movement::baseDirection(sk, {run.aim, a.wish, run.side, t && t->faction != a.faction, {}, {}});
    if (Movement::facesTravel(sk.motion)) run.aim = run.direction;
    if (sk.motion.mode == MotionMode::Grapple) castHook(a, sk, run);
    return run;
}

bool WorldSim::standsAt(Actor& a, Vec3 at) const {
    const float level = std::exchange(a.anim.pos.y, at.y);
    const bool free = walkable(a, at.x, at.z);
    a.anim.pos.y = level;
    return free;
}

float WorldSim::freeWay(const Actor& a, Vec2 direction, float reach, bool& walled) const {
    constexpr float HAND = 1.4f, PROBE = 0.25f;
    float wall = reach;
    walled = false;
    if (authoredCol_ && !authoredCol_->empty() && !(run_.active && a.instance)) {
        walled = authoredCol_->raycast(a.anim.pos + Vec3{0, HAND, 0}, {direction.x, 0, direction.y}, reach, wall);
        return walled ? wall : reach;
    }
    for (float way = PROBE; way < reach; way += PROBE)
        if (const Vec2 at = flat(a.anim.pos) + direction * way; !walkable(a, at.x, at.y)) return walled = true, way;
    return reach;
}

/** Aimed upwards, a drone carries the hook off and holds it where the view points, short of whatever stands in the way. */
bool WorldSim::anchorAloft(const Actor& a, const SkillDef& sk, AbilityRun& run) const {
    constexpr float LOOKS_UP = 0.18f, HAND = 1.4f, GAP = 1.0f, LEAST_RISE = 2.5f, HANGS_BELOW = 2.3f;
    if (sk.anchors <= 0 || a.aimRise < LOOKS_UP) return false;
    const float flatShare = 1.0f / std::sqrt(1.0f + a.aimRise * a.aimRise);
    const float up = std::min({sk.motion.distance * a.aimRise * flatShare, sk.anchors, roomAbove(a, a.anim.pos.y) - HANGS_BELOW});
    const Vec3 way{run.direction.x * sk.motion.distance * flatShare, up, run.direction.y * sk.motion.distance * flatShare};
    const float metres = length(way);
    float free = metres;
    if (authoredCol_ && !authoredCol_->empty() && !(run_.active && a.instance)) {
        if (float hit = metres; authoredCol_->raycast(a.anim.pos + Vec3{0, HAND, 0}, way * (1.0f / metres), metres, hit)) free = std::max(0.0f, hit - GAP);
    } else {
        bool walled = false;
        const float ahead = sk.motion.distance * flatShare, wall = freeWay(a, run.direction, ahead, walled);
        if (walled) free = metres * std::max(0.0f, wall - GAP) / ahead;
    }
    const Vec3 landing = a.anim.pos + way * (free / metres);
    if (landing.y - a.anim.pos.y < LEAST_RISE) return false;
    run.landing = landing;
    run.hook = landing + Vec3{0, HANGS_BELOW, 0};
    run.climbs = run.hangs = true;
    run.target = 0;
    run.stageShare = std::clamp(length(flat(landing) - flat(a.anim.pos)) / std::max(sk.motion.distance, 0.01f), 0.02f, 1.0f);
    return true;
}

/** The hook flies to the target, else straight ahead into the first wall (and over its edge if a roof is in reach), else to the ground. */
void WorldSim::castHook(Actor& a, const SkillDef& sk, AbilityRun& run) {
    constexpr float HAND = 1.4f, GAP = 0.9f, WALL_GAP = 0.8f, OVER_THE_EDGE = 1.0f, HIGHEST_ROOF = 11.0f, OTHER_LEVEL = 1.2f, SHORTEST = 0.02f;
    const Vec3 from = a.anim.pos;
    const float reach = sk.motion.distance;
    a.anim.abilitySide = run.side = 1;
    const auto carry = [&](float way) { run.stageShare = std::clamp(way / std::max(reach, 0.01f), SHORTEST, 1.0f); };
    const auto along = [&](float way) { return Vec3{from.x + run.direction.x * way, from.y, from.z + run.direction.y * way}; };
    const auto climbTo = [&](Vec3 at) {
        run.landing = at;
        run.climbs = std::abs(at.y - from.y) > OTHER_LEVEL && standsAt(a, at);
        return run.climbs;
    };
    if (anchorAloft(a, sk, run)) return;
    if (const Actor* t = run.target ? find(run.target) : nullptr; t && hostileTo(a, *t) && length(flat(t->anim.pos) - flat(from)) <= reach) {
        const float way = length(flat(t->anim.pos) - flat(from)) - GAP - ACTOR_RADIUS * a.anim.scale - reachOfBody(*t);
        run.hook = t->anim.pos + Vec3{0, 1.1f * t->anim.scale, 0};
        run.hooked = t->id;
        run.reeling = sk.reels > 0 && light(*t);
        if (run.reeling && sk.skewers > 0) {
            run.direction = flat(t->anim.pos) - flat(from);
            run.direction = run.direction * (1.0f / std::max(length(run.direction), 0.01f));
            if (const std::vector<int> line = skewered(a, sk); !line.empty()) run.tip = line.back();
            if (const Actor* tip = find(run.tip); tip && length(flat(tip->anim.pos) - flat(from)) > length(flat(t->anim.pos) - flat(from))) run.hook = tip->anim.pos + Vec3{0, 1.1f * tip->anim.scale, 0};
            else run.tip = 0;
        }
        if (run.reeling) {
            run.stageShare = 0;
            a.anim.abilitySide = run.side = -1;
            return;
        }
        carry(way);
        const Vec3 beside = along(std::max(way, 0.0f));
        climbTo({beside.x, ground_.height(beside.x, beside.z, t->anim.pos.y), beside.z});
        return;
    }
    bool bites = false;
    const float wall = freeWay(a, run.direction, reach, bites);
    run.hook = along(wall) + Vec3{0, HAND, 0};
    carry(bites ? wall - WALL_GAP : reach);
    if (!bites) {
        run.hook.y = ground_.height(run.hook.x, run.hook.z, from.y);
        return;
    }
    const Vec3 edge = along(wall + OVER_THE_EDGE);
    const float roof = ground_.height(edge.x, edge.z, from.y + HIGHEST_ROOF);
    if (roof > from.y && climbTo({edge.x, roof, edge.z})) run.hook = {edge.x, roof + 0.3f, edge.z};
}

void WorldSim::swingAcross(Actor& a, const SkillDef& sk, float from, float to) {
    AbilityRun& run = a.ability;
    const auto at = [&](float share) { return alongRope(run.stageOrigin, run.landing, share); };
    const Vec3 start = a.anim.pos;
    const float before = run.travelled;
    a.anim.pos = at(to);
    a.anim.airborne = to < 1.0f || run.hangs;
    if (to >= 1.0f) run.aloft = run.hangs;
    if (to >= 1.0f && run.hangs && sk.dangles > 0 && !a.ride.active()) hangOn(a, sk);
    run.travelled += length(flat(at(to)) - flat(at(from)));
    raiseTravel(a, sk, start, before, run.travelled);
}

/** After the last ordinary cut a surging flurry runs its timeline back by one or two cuts as long as it still owes some.
 *  Two at a time keep the blade on the side where it is; returns the seconds gone back. */
float WorldSim::surgeOn(Actor& a, const SkillDef& sk, int marker) {
    constexpr int BODIES_PER_CUT = 2, CUTS_AT_ONCE = 2;
    AbilityRun& run = a.ability;
    const auto ordinary = [&](int i) { return delivers(sk.markers[size_t(i)].cue) && !sk.markers[size_t(i)].recast && sk.markers[size_t(i)].scale <= 1; };
    if ((sk.surge <= 0 && sk.pressureCuts <= 0) || !ordinary(marker)) return 0;
    for (int i = marker + 1; i < sk.markerCount; ++i)
        if (ordinary(i)) return 0;
    if (run.pressureCuts < 0) {
        run.pressureCuts = std::min(int(sk.pressureCuts), a.fx.pressure);
        a.fx.pressure -= run.pressureCuts;
    }
    const int owed = std::min(int(run.cutBodies.size()) / BODIES_PER_CUT, int(sk.surge)) + run.pressureCuts - run.surged;
    if (owed <= 0) return 0;
    int back = marker, cuts = 0;
    for (int i = marker - 1; i >= 0 && cuts < std::min(owed, CUTS_AT_ONCE); --i)
        if (ordinary(i)) back = i, ++cuts;
    const float gone = run.time - sk.markers[size_t(back)].time;
    run.surged += cuts;
    run.time -= gone;
    run.nextMarker = back + 1;
    return gone;
}

/** The first press of an ability in two parts: its prelude happens at the target while the hero stays free to move. */
bool WorldSim::openPrelude(Actor& a, int slot, int targetId) {
    constexpr float AHEAD = 6.0f;
    const SkillDef& sk = skillOf(a, slot);
    const AbilityRun plan = planAbility(a, slot, targetId);
    const Actor* t = targetId ? find(targetId) : nullptr;
    Vec3 at = a.anim.pos;
    if (t && length(flat(t->anim.pos) - flat(at)) <= sk.range) at = t->anim.pos;
    else if (const Vec2 ahead = flat(at) + plan.aim * AHEAD; walkable(a, ahead.x, ahead.y)) at = {ahead.x, at.y, ahead.y};
    a.anim.yaw = yawOf(plan.aim);
    a.prelude[size_t(slot)] = sk.prelude;
    a.ability = {};
    a.queuedAttack = false;
    a.anim.action = Action::Cast;
    a.anim.actionTime = 0;
    a.triggered[size_t(slot)] = {};
    a.holstered = false;
    raise(a, TriggerEvent::Prelude, {sk, slot, at, plan.aim, targetId, 0, 1});
    return true;
}

bool WorldSim::useSkill(Actor& a, int slot, int targetId) {
    constexpr float PRELUDE_SETTLES = 0.3f;
    if (slot < 0 || slot >= SKILL_SLOTS || !a.alive() || !heroic(a)) return false;
    if (a.dashTime <= 0 && !a.anim.diving && canSwap(a, slot)) return swapWithDecoy(a, slot), true;
    if (!a.anim.diving && collapseField(a, slot)) return true;
    if ((a.ride.active() && !castsOnRope(a)) || !skillReady(a, slot) || a.dashTime > 0 || a.anim.diving) return false;
    if (const SkillDef* current = runningAbility(a); current && a.ability.time < current->cancel.chainFrom) return false;
    if (inDodgeBurst(a.anim)) return false;
    const SkillDef& sk = skillOf(a, slot);
    const Actor* t = targetId ? find(targetId) : nullptr;
    if (t && (t == &a || t->instance != a.instance || !t->alive())) t = nullptr;
    if (sk.prelude > 0 && a.prelude[size_t(slot)] <= 0) return openPrelude(a, slot, t ? t->id : 0);
    if (sk.prelude > 0 && a.prelude[size_t(slot)] > sk.prelude - PRELUDE_SETTLES) return false;
    a.prelude[size_t(slot)] = 0;
    if (const MotionMode way = sk.motion.mode; a.ride.active() && (way == MotionMode::Grapple || way == MotionMode::Dash || way == MotionMode::Leap || way == MotionMode::Teleport)) leaveRope(a);
    a.ability = planAbility(a, slot, t ? t->id : 0);
    a.breath -= a.ability.breath;
    a.lastSideRight = a.ability.side > 0;
    a.anim.yaw = yawOf(a.ability.aim);
    spendSkill(a, slot, sk.cooldown);
    payPrice(a, sk);
    a.triggered[size_t(slot)] = {};
    a.momentumHold = std::max(a.momentumHold, sk.length + 0.9f);
    a.holstered = false;
    a.queuedAttack = false;
    a.combo = 0;
    a.swingId++;
    a.hitThisSwing.clear();
    a.heavySwing = false;
    a.anim.action = Action::Skill;
    a.anim.actionTime = 0;
    a.anim.ability = sk.id;
    a.anim.build = sk.build;
    a.anim.abilitySide = a.ability.side;
    events_.push_back({CombatEvent::Skill, a.id, a.ability.target, 0, a.anim.pos + Vec3{0, 1.3f, 0}, slot});
    spendWind(a, sk, slot);
    a.fx.quakeChain[size_t(slot)] = 0;
    catchBreeze(a, sk, slot);
    return true;
}

void WorldSim::beginStage(Actor& a, const SkillDef& sk, int stage) {
    AbilityRun& run = a.ability;
    const MotionDef& motion = motionStage(sk, stage);
    const Actor* t = run.target ? find(run.target) : nullptr;
    const bool hasEnemy = t && t->alive() && t->faction != a.faction;
    const Vec2 toTarget = t && t->alive() ? flat(t->anim.pos) - flat(a.anim.pos) : Vec2{};
    const Movement::Leg leg = Movement::stageLeg(motion, {run.aim, a.wish, run.side, hasEnemy, toTarget, flat(run.origin) - flat(a.anim.pos)});
    run.stage = stage;
    run.stageOrigin = a.anim.pos;
    run.direction = leg.direction;
    run.stageShare = leg.share;
    run.pending = {};
    run.pendingSeconds = 0;
    run.obstructed = false;
    run.brushed.clear();
    if (!Movement::facesTravel(motion) || hasEnemy) return;
    run.aim = run.direction;
    a.anim.yaw = yawOf(run.direction);
}

void WorldSim::travelAbility(Actor& a, const SkillDef& sk, float from, float to) {
    AbilityRun& run = a.ability;
    const MotionDef& motion = motionStage(sk, run.stage);
    if (motion.mode == MotionMode::Teleport || to <= motion.start || from >= motion.end) return;
    const float f0 = travelFraction(motion, from), f1 = travelFraction(motion, to);
    const bool hooked = motion.mode == MotionMode::Grapple;
    if (hooked && run.hooked) {
        if (!std::exchange(run.bitten, true)) biteHook(a, sk);
        dragPrey(a, sk, f1);
        if (run.reeling) return;
    }
    if (hooked && run.climbs) return swingAcross(a, sk, f0, f1);
    if (Movement::steerable(motion)) {
        run.direction = Movement::steered(motion, run.direction, a.wish, to - from);
        if (motion.mode == MotionMode::Dash && Movement::facesTravel(motion)) a.anim.yaw = yawOf(run.direction);
    }
    run.pending = run.pending + Movement::step(motion, f0, f1, run.direction, run.side) * run.stageShare;
    run.pendingSeconds += to - from;
    const bool leaps = (motion.mode == MotionMode::Leap || hooked) && !run.aloft;
    if (leaps) a.anim.airborne = f1 < 1.0f;
    if (length(run.pending) < SMALLEST_GLIDE && f1 < 1.0f) return;
    if (!run.obstructed) {
        const Vec3 start = a.anim.pos;
        const Vec2 before = flat(start);
        const float travelled = run.travelled;
        const bool leaping = a.anim.airborne;
        if (!run.aloft) {
            a.anim.airborne = hooked;
            a.anim.pos.y = ground_.height(before.x, before.y, a.anim.pos.y);
        }
        run.obstructed = !glide(a, run.pending, run.pendingSeconds, motion.throughBodies);
        a.anim.airborne = leaping;
        run.travelled += length(flat(a.anim.pos) - before);
        brushPast(a, sk, before);
        raiseTravel(a, sk, start, travelled, run.travelled);
    }
    if (leaps) {
        const float floor = ground_.height(a.anim.pos.x, a.anim.pos.z, run.stageOrigin.y);
        a.anim.pos.y = floor + std::min(leapHeight(motion, f1), roomAbove(a, floor));
    }
    run.pending = {};
    run.pendingSeconds = 0;
}

float WorldSim::roomAbove(const Actor& a, float floor) const {
    constexpr float BODY = 1.9f, OPEN_SKY = 100.0f;
    if (!run_.active || !dungeon_) return OPEN_SKY;
    return std::max(0.0f, dungeon_->ceilingAt(a.anim.pos.x, a.anim.pos.z) - BODY * a.anim.scale - floor);
}

void WorldSim::brushPast(Actor& a, const SkillDef& sk, Vec2 from) {
    if (sk.pathWidth <= 0 || predicting_) return;
    const float share = brushShare(sk) * motionStage(sk, a.ability.stage).brush;
    const float amount = sk.damage * share * outgoing(a) * (1.0f + MOMENTUM_POWER * a.ability.momentum);
    for (Actor& o : actors_) {
        if (!hostileTo(a, o) || std::find(a.ability.brushed.begin(), a.ability.brushed.end(), o.id) != a.ability.brushed.end()) continue;
        if (distanceToSegment(flat(o.anim.pos), from, flat(a.anim.pos)) > sk.pathWidth + reachOfBody(o)) continue;
        a.ability.brushed.push_back(o.id);
        skillHit(a, o, sk, amount, a.ability.direction, {sk, a.ability.slot, o.anim.pos, a.ability.direction, o.id, 0, share});
    }
}

void WorldSim::blink(Actor& a, const SkillDef& sk, const MotionDef& motion) {
    AbilityRun& run = a.ability;
    const Vec3 start = a.anim.pos, destination = abilityDestination(a, run, motion);
    const float leap = length(flat(destination) - flat(start)), before = run.travelled;
    run.travelled += leap;
    run.obstructed = leap < motion.distance * run.stageShare - GLIDE_STEP;
    a.anim.pos = destination;
    brushPast(a, sk, flat(start));
    raiseTravel(a, sk, start, before, run.travelled);
}

void WorldSim::strike(Actor& a, const SkillDef& sk, int slot, float reach, float halfAngle, float scale) {
    if (predicting_) return;
    const float amount = sk.damage * scale * outgoing(a) * (1.0f + MOMENTUM_POWER * a.ability.momentum);
    constexpr float COVERS = 0.45f;
    const float share = std::min(scale, 1.0f), reachDown = classDef(a.cls).attackStyle == AttackStyle::Rifle ? AIR_ABILITY_REACH + reach : AIR_ABILITY_REACH;
    bool inReach = false, landed = false;
    std::vector<int> struck;
    igniteDuds(a.instance, a.anim.pos, reach, a.anim.yaw, halfAngle);
    batWhirls(a, reach);
    struct Body { Vec2 at; float away, wide; };
    std::vector<Body> bodies;
    if (sk.behind < 1)
        for (const Actor& o : actors_)
            if (const float away = length(flat(o.anim.pos) - flat(a.anim.pos)); hostileTo(a, o) && away <= reach) bodies.push_back({flat(o.anim.pos), away, COVERS * o.anim.scale});
    const auto reaches = [&](Vec2 at, float away) {
        const bool covered = std::any_of(bodies.begin(), bodies.end(), [&](const Body& b) { return b.away < away - b.wide && distanceToSegment(b.at, flat(a.anim.pos), at) <= b.wide; });
        return covered ? sk.behind : 1.0f;
    };
    for (Actor& o : actors_) {
        if (!hostileTo(a, o)) continue;
        const Vec2 d = flat(o.anim.pos) - flat(a.anim.pos);
        const float distance = length(d);
        if (distance > reach + reachOfBody(o) || std::abs(o.anim.pos.y - a.anim.pos.y) > (a.anim.airborne ? reachDown : REACH_HEIGHT * o.anim.scale)) continue;
        if (halfAngle < FULL_CIRCLE_CONE && distance > std::max(STRIKE_POINT_BLANK, a.anim.airborne ? 0.5f * (a.anim.pos.y - o.anim.pos.y) : 0.0f) && std::abs(angleDiff(a.anim.yaw, yawOf(d))) > halfAngle) continue;
        inReach = true;
        if (brushIsItsBlow(sk) && std::find(a.ability.brushed.begin(), a.ability.brushed.end(), o.id) != a.ability.brushed.end()) continue;
        struck.push_back(o.id);
        skillHit(a, o, sk, amount * shareAt(sk, distance - reachOfBody(o), reach) * reaches(flat(o.anim.pos), distance), d, {sk, slot, o.anim.pos, unitOr(d, headingOf(a.anim.yaw)), o.id, 0, share});
        landed = true;
    }
    if (sk.waveRange > 0) sendWaves(a, sk, slot, reach, halfAngle, scale, struck);
    else if (halfAngle >= FULL_CIRCLE_CONE) raiseRing(a, sk, slot, reach);
    if (!inReach && sk.waveRange <= 0) return;
    const Vec2 heading = headingOf(a.anim.yaw);
    const float ahead = halfAngle < FULL_CIRCLE_CONE ? STRIKE_CENTRE * reach : 0;
    raise(a, TriggerEvent::Strike, {sk, slot, a.anim.pos + Vec3{heading.x * ahead, 0, heading.y * ahead}, heading, 0, 0, share});
    if (!landed) return;
    a.hitStop = std::max(a.hitStop, STRIKE_HOLD * (isFlurry(sk) ? FLURRY_HOLD_SHARE : 1.0f));
}

void WorldSim::sendWaves(Actor& a, const SkillDef& sk, int slot, float reach, float halfAngle, float scale, const std::vector<int>& struck) {
    constexpr int RING_BLADES = 8;
    constexpr float STEEPEST = 2.0f, LANDS_AT = 0.7f, OTHER_LEVEL = 0.8f;
    constexpr float RING_WIDTH_SHARE = 0.25f, CONE_WIDTH_SHARE = 0.4f;
    if (predicting_) return;
    const bool ring = halfAngle >= FULL_CIRCLE_CONE;
    const Actor* mark = ring ? nearestEnemy(a, a.anim.pos, sk.waveRange, 0) : a.ability.target ? find(a.ability.target) : nullptr;
    if (mark && !hostileTo(a, *mark)) mark = nullptr;
    const Vec2 ahead = mark ? unitOr(flat(mark->anim.pos) - flat(a.anim.pos), headingOf(a.anim.yaw)) : headingOf(a.anim.yaw);
    const float amount = sk.damage * WAVE_SHARE * scale * outgoing(a) * (1.0f + MOMENTUM_POWER * a.ability.momentum);
    const int siblings = int(std::lround(sk.volley)), blades = (ring ? RING_BLADES : 1) + siblings;
    for (int k = 0; k < blades; ++k) {
        const bool beside = !ring && k > 0;
        const float side = float((k + 1) / 2) * (k % 2 ? 1.0f : -1.0f), turn = ring ? 2 * PI * float(k) / float(blades) : beside ? side * sk.volleyAngle : 0.0f;
        Projectile wave = abilityShot(a, sk, slot, rotateOnGround(ahead, turn), amount * (beside ? sk.volleyShare : 1.0f));
        wave.left = sk.waveRange;
        wave.share = std::min(scale, 1.0f) * WAVE_SHARE * (beside ? sk.volleyShare : 1.0f);
        wave.width = ring ? RING_WIDTH_SHARE * reach : CONE_WIDTH_SHARE * reach * std::sin(std::min(halfAngle, 0.5f * PI));
        wave.tilt = ring ? 0.0f : FLURRY_TILTS[size_t(std::max(a.ability.swings - 1, 0)) % FLURRY_TILTS.size()];
        wave.charge = a.ability.charge;
        wave.pierces = MAX_WAVE_BODIES;
        wave.returns = sk.returns;
        wave.hits = struck;
        if ((ring || !mark) && a.anim.airborne) wave.climb = std::max(-STEEPEST, (ground_.height(wave.pos.x, wave.pos.z, wave.pos.y) - a.anim.pos.y) / (LANDS_AT * sk.waveRange));
        if (k == 0 && mark) wave.climb = climbTowards(mark, wave.pos, a.anim.airborne || std::abs(mark->anim.pos.y - a.anim.pos.y) > OTHER_LEVEL);
        bornProjectiles_.push_back(std::move(wave));
    }
}

void WorldSim::supportAllies(Actor& a, const SkillDef& sk, float scale) {
    if (predicting_) return;
    const float strength = scale * (1.0f + MOMENTUM_POWER * a.ability.momentum);
    for (Actor& o : actors_) {
        if (!partyAlly(a, o) || length(flat(o.anim.pos) - flat(a.anim.pos)) > sk.allyRadius) continue;
        skillReachAlly(a, o, sk, strength);
        raise(a, TriggerEvent::Heal, {sk, a.ability.slot, o.anim.pos, headingOf(a.anim.yaw), o.id, 0, std::min(scale, 1.0f)});
    }
}

namespace {
constexpr float WAVE_REACH = 3.0f, WAVE_ANGLE = 1.2f;
}

void WorldSim::fireMarker(Actor& a, const SkillDef& sk, int index) {
    const AbilityMarker& m = sk.markers[size_t(index)];
    const Vec3 before = a.anim.pos;
    constexpr float GROUND_WITHIN = 4.5f;
    if (m.cue == AbilityCue::Strike && sk.blastJump > 0 && a.aimsDown && before.y - ground_.height(before.x, before.z, before.y) < GROUND_WITHIN) {
        a.ability.skyward = true;
        return;
    }
    if (m.cue == AbilityCue::Blink) blink(a, sk, motionStage(sk, m.stage));
    if (m.cue == AbilityCue::Hunt) huntNext(a, sk);
    events_.push_back({CombatEvent::AbilityMark, a.id, a.ability.target, m.shake, m.cue == AbilityCue::Hunt ? a.anim.pos : before, a.ability.slot, AttackStyle::Sword, uint8_t(index), sk.build});
    events_.back().charge = a.ability.charge;
    switch (m.cue) {
        case AbilityCue::Step:
        case AbilityCue::Blink: break;
        case AbilityCue::Shot: launchProjectile(a, sk, m.scale); break;
        case AbilityCue::Strike:
        case AbilityCue::Burst:
        case AbilityCue::Hunt:
        case AbilityCue::Reap: {
            const float breath = m.recast ? 1.0f : 1.0f + sk.breath.power * float(a.ability.breath);
            const float share = std::min(m.scale, 1.0f), pressure = m.recast ? 0.0f : releasedPressure(a, sk);
            ++a.ability.swings;
            a.ability.reaping = m.cue == AbilityCue::Reap;
            strike(a, sk, a.ability.slot, a.ability.reaping ? sk.reapReach() : sk.radius, m.cue == AbilityCue::Strike ? sk.halfAngle : FULL_CIRCLE_CONE, m.scale * breath + pressure);
            a.ability.reaping = false;
            if (!m.recast) raise(a, TriggerEvent::Pulse, {sk, a.ability.slot, a.anim.pos, headingOf(a.anim.yaw), 0, 0, share});
            break;
        }
        case AbilityCue::Wave: sendWaves(a, sk, a.ability.slot, WAVE_REACH, WAVE_ANGLE, m.scale, a.ability.brushed); break;
        case AbilityCue::Support: supportAllies(a, sk, m.scale * (1.0f + sk.breath.power * float(a.ability.breath))); break;
        case AbilityCue::Infuse: {
            Actor* patient = a.ability.target ? find(a.ability.target) : nullptr;
            if (!patient || !partyAlly(a, *patient)) patient = &a;
            if (predicting_) break;
            skillReachAlly(a, *patient, sk, m.scale * (1.0f + MOMENTUM_POWER * a.ability.momentum));
            raise(a, TriggerEvent::Heal, {sk, a.ability.slot, patient->anim.pos, headingOf(a.anim.yaw), patient->id, 0, std::min(m.scale, 1.0f)});
            break;
        }
        case AbilityCue::Guard:
            guardActor(a, sk.guard, sk.guardTime);
            a.fx.parryTime = sk.parries ? sk.guardTime : 0.0f;
            a.fx.wardSlot = a.ability.slot;
            a.fx.wardBuild = sk.build;
            a.fx.wardBreath = sk.breath.parry;
            shelterAllies(a, sk);
            break;
        case AbilityCue::Armor: raiseArmor(a, sk, a.ability.slot); break;
        case AbilityCue::Deploy: deployZone(a, sk); break;
        case AbilityCue::Evolve: runTrigger(a, {sk, a.ability.slot, a.anim.pos, headingOf(a.anim.yaw), 0, 0, 1}, m.trigger, false); break;
    }
}

/** While the key is down the ability follows the crosshair, so the blade leaves where the player looks now and not where the charge began. */
void WorldSim::steerCharge(Actor& a, const PlayerInput& in, float dt) {
    AbilityRun& run = a.ability;
    const SkillDef* sk = runningAbility(a);
    if (!sk || !sk->charge.active() || run.released) return;
    run.keyDown = in.heldSkill == run.slot;
    if (!run.keyDown) return;
    run.target = skillAimTarget(a, in, *sk);
    const Actor* t = run.target ? find(run.target) : nullptr;
    const Vec2 wanted = t ? unitOr(flat(t->anim.pos) - flat(a.anim.pos), run.aim) : length(in.aim) > 0.1f ? unitOr(in.aim, run.aim) : run.aim;
    run.aim = wanted;
    a.anim.yaw += angleDiff(a.anim.yaw, yawOf(wanted)) * (1.0f - std::exp(-dt * TURN_RATE));
    run.direction = Movement::baseDirection(*sk, {run.aim, a.wish, run.side, t != nullptr, {}, {}});
    run.origin = run.stageOrigin = a.anim.pos;
}

void WorldSim::turnToTarget(Actor& a, const SkillDef& sk, float dt) {
    const bool aiming = a.ability.time <= sk.impact || sk.stanceWalk > 0 || isFlurry(sk) || (sk.stageCount > 0 && a.ability.nextMarker < sk.markerCount);
    if (Movement::facesTravel(sk.motion) || !aiming) return;
    const Actor* t = a.ability.target ? find(a.ability.target) : nullptr;
    if (!t || !t->alive()) return;
    const Vec2 d = flat(t->anim.pos) - flat(a.anim.pos);
    if (length(d) < 1e-3f) return;
    a.ability.aim = unitOr(d, a.ability.aim);
    a.anim.yaw += angleDiff(a.anim.yaw, yawOf(d)) * (1.0f - std::exp(-dt * TURN_RATE));
}

void WorldSim::drawBreath(Actor& a, const SkillDef& sk) {
    if (a.ability.breathed || a.ability.time < sk.cancel.chainFrom) return;
    a.ability.breathed = true;
    a.breath = std::min(MAX_BREATH, a.breath + sk.breath.gain);
}

void WorldSim::answerStep(Actor& a, float seconds) {
    AbilityRun& run = a.ability;
    if (run.answerLeft <= 0) return;
    const float metres = std::min(run.answerLeft, ANSWER_SPEED * seconds);
    run.answerLeft = glide(a, run.answer * metres, seconds, false) ? run.answerLeft - metres : 0.0f;
}

bool WorldSim::advanceAbility(Actor& a, float dt) {
    constexpr float HIT_STOP_RATE = 0.1f;
    const SkillDef* def = runningAbility(a);
    if (!def || a.anim.action != Action::Skill) {
        a.ability = {};
        return false;
    }
    if (a.fx.stunTime > 0 || a.stunned > 0) {
        breakAbility(a, a.lastAttacker);
        return false;
    }
    AbilityRun& run = a.ability;
    const float pace = dt * (a.hitStop > 0 ? HIT_STOP_RATE : 1.0f) * a.fx.tempoFactor();
    std::optional<SkillDef> charged;
    if (run.charge > 0) charged = chargedSkill(*def, run.charge);
    const SkillDef& sk = charged ? *charged : *def;
    if (run.time >= sk.cancel.moveFrom) {
        run.time += pace;
        drawBreath(a, sk);
        return false;
    }
    turnToTarget(a, sk, dt);
    if (run.time < sk.motion.start && length(a.wish) > MIN_MOVE_INPUT) moveActor(a, a.wish, PLAYER_RUN * (sk.charge.active() ? sk.charge.walk : ANTICIPATION_WALK), dt, false, PLAYER_ACCEL, PLAYER_DECEL);
    const Vec2 before = flat(a.anim.pos);
    const bool strolls = sk.stanceWalk > 0 && !travels(sk, run.time) && run.time >= sk.motion.start && length(a.wish) > MIN_MOVE_INPUT;
    if (strolls) moveActor(a, a.wish, PLAYER_RUN * sk.stanceWalk, dt, false, PLAYER_ACCEL, PLAYER_DECEL);
    float end = run.time + pace;
    if (sk.charge.active() && !run.released && end >= sk.charge.at) {
        constexpr float GATHERS = 0.3f;
        const float full = sk.charge.seconds + GATHERS;
        const bool waits = run.keyDown && run.held < (sk.beam > 0 ? full + sk.beamSeconds : sk.charge.seconds + FULL_CHARGE_PATIENCE);
        if (!waits) run.beaming = 0;
        else if (sk.beam > 0 && run.held >= full) burnBeam(a, sk, pace);
        if (waits) run.held += end - std::max(run.time, sk.charge.at), end = std::max(run.time, sk.charge.at);
        else if (sk.parries && a.fx.parryTime > 0 && run.held >= SHORTEST_GUARD_CHARGE) {
            letGuardGo(a);
            return true;
        } else run.released = true, run.charge = std::min(run.held / sk.charge.seconds, 1.0f), run.origin = run.stageOrigin = a.anim.pos;
        if (waits && sk.store.active()) a.fx.guardTime = std::max(a.fx.guardTime, sk.guardTime);
        if (waits && sk.parries && a.fx.parryTime > 0) a.fx.parryTime = a.fx.guardTime = sk.guardTime;
    }
    while (run.time < end - TIME_EPSILON) {
        float next = std::min(end, run.time + TIME_SLICE);
        if (run.nextMarker < sk.markerCount) next = std::min(next, std::max(run.time, sk.markers[size_t(run.nextMarker)].time));
        const int following = run.stage + 1;
        const bool stageAhead = following < sk.stageCount;
        if (stageAhead) next = std::min(next, std::max(run.time, sk.stages[size_t(following)].start));
        travelAbility(a, sk, run.time, next);
        answerStep(a, next - run.time);
        run.time = next;
        if (stageAhead && run.time >= sk.stages[size_t(following)].start - TIME_EPSILON) beginStage(a, sk, following);
        while (run.nextMarker < sk.markerCount && sk.markers[size_t(run.nextMarker)].time <= run.time + TIME_EPSILON) {
            const int marker = run.nextMarker++;
            fireMarker(a, sk, marker);
            if (run.skyward) {
                launchOffBlast(a, sk);
                return false;
            }
            end -= surgeOn(a, sk, marker);
        }
    }
    drawBreath(a, sk);
    const MotionDef* stage = movingStage(sk, run.time);
    const bool travelling = stage && stage->mode != MotionMode::Teleport;
    if (!strolls && run.time >= sk.motion.start) {
        const Vec2 moved = flat(a.anim.pos) - before;
        a.anim.velocity = travelling ? moved * (1.0f / std::max(dt, 1e-4f)) : length(a.wish) > MIN_MOVE_INPUT ? unitOr(a.wish, {}) * PLAYER_RUN * 0.5f : Vec2{0, 0};
    }
    a.speed = length(a.anim.velocity);
    if (!a.anim.airborne) a.anim.pos.y = ground_.height(a.anim.pos.x, a.anim.pos.z, a.anim.pos.y);
    if (!run.aloft) a.anim.vertVel = 0;
    return true;
}

/** The shot goes into the ground: the ability ends here, and its owner leaves the blast upwards, along the way the movement keys point. */
void WorldSim::launchOffBlast(Actor& a, const SkillDef& sk) {
    const int slot = a.ability.slot;
    const Vec3 at{a.anim.pos.x, ground_.height(a.anim.pos.x, a.anim.pos.z, a.anim.pos.y), a.anim.pos.z};
    const Vec2 heading = headingOf(a.anim.yaw);
    finishAbility(a);
    a.anim.action = Action::None, a.anim.actionTime = 0;
    a.anim.airborne = true, a.anim.vertVel = sk.blastJump;
    a.anim.velocity = length(a.wish) > MIN_MOVE_INPUT ? unitOr(a.wish, heading) * PLAYER_RUN : Vec2{0, 0};
    if (!predicting_) igniteDuds(a.instance, at, sk.radius * 0.5f);
    raise(a, TriggerEvent::BlastJump, {sk, slot, at, heading, 0, 0, 1});
}

void WorldSim::finishAbility(Actor& a) { a.ability = {}; }

void WorldSim::breakAbility(Actor& a, int by) {
    const int slot = a.ability.slot;
    const bool aloft = a.ability.aloft && a.anim.airborne;
    const SkillDef& sk = *runningAbility(a);
    abandonSkill(a);
    if (a.drained[size_t(slot)] == 0) a.cooldown[size_t(slot)] = std::min(a.cooldown[size_t(slot)], sk.cooldown * BROKEN_COOLDOWN_SHARE);
    a.anim.airborne = aloft;
    startAction(a, Action::Hit);
    events_.push_back({CombatEvent::AbilityBroken, by, a.id, 0, a.anim.pos + Vec3{0, 1.9f, 0}, slot});
}

void WorldSim::placeZone(const Actor& owner, const SkillDef& sk, int slot, int part, Vec3 pos, float yaw, std::vector<AbilityZone>& into) {
    AbilityZone z;
    z.serial = nextZone_++;
    z.kind = zoneDef(sk, part).kind;
    z.ability = sk.id;
    z.build = sk.build;
    z.part = part;
    z.owner = owner.id;
    z.slot = slot;
    z.instance = owner.instance;
    z.yaw = yaw;
    z.pos = z.far = pos;
    z.cloneYaw.fill(yaw);
    into.push_back(z);
}

void WorldSim::deployZone(Actor& a, const SkillDef& sk) {
    constexpr float FULLY_CHARGED = 0.95f;
    if (predicting_ || sk.zone.kind == ZoneKind::None) return;
    const auto older = [&](const AbilityZone& z) { return z.owner == a.id && z.ability == sk.id && z.part == 0; };
    while (std::count_if(zones_.begin(), zones_.end(), older) >= std::lround(sk.zone.maxAlive)) zones_.erase(std::find_if(zones_.begin(), zones_.end(), older));
    Vec3 pos = sk.zone.atStart ? a.ability.origin : a.anim.pos;
    if (sk.zone.atTarget) {
        const Actor* t = a.ability.target ? find(a.ability.target) : nullptr;
        const bool inReach = t && hostileTo(a, *t) && length(flat(t->anim.pos) - flat(a.anim.pos)) <= sk.range;
        const Vec2 at = inReach ? flat(t->anim.pos) : flat(a.anim.pos) + a.ability.aim * sk.zone.ahead;
        const float level = inReach ? t->anim.pos.y : a.anim.pos.y;
        const Vec3 place{at.x, ground_.height(at.x, at.y, level), at.y};
        placeZone(a, sk, a.ability.slot, 0, place, yawOf(a.ability.aim), zones_);
        zones_.back().solo = sk.zone.solo > 0 && a.ability.charge >= FULLY_CHARGED;
        return raise(a, TriggerEvent::Deployed, {sk, a.ability.slot, place, a.ability.aim, a.ability.target, 0, 1});
    }
    if (sk.zone.ahead > 0) {
        const Vec2 ahead = flat(a.anim.pos) + headingOf(a.anim.yaw) * sk.zone.ahead;
        if (walkable(a, ahead.x, ahead.y)) pos = {ahead.x, ground_.height(ahead.x, ahead.y, a.anim.pos.y), ahead.y};
    }
    const bool harms = sk.targeting != Targeting::Self && sk.targeting != Targeting::SoftAlly && (sk.damage > 0 || sk.zone.damage > 0) && !sk.zone.follows && !sk.zone.atStart;
    if (const Actor* prey = harms ? preyBelow(a, a.ability.aim, std::max(sk.range, sk.zone.radius)) : nullptr) pos = prey->anim.pos;
    if (a.anim.airborne) pos.y = ground_.height(pos.x, pos.z, pos.y);
    placeZone(a, sk, a.ability.slot, 0, pos, a.anim.yaw, zones_);
    raise(a, TriggerEvent::Deployed, {sk, a.ability.slot, pos, headingOf(a.anim.yaw), 0, 0, 1});
}

void WorldSim::updateZones(float dt) {
    raisePassives(dt);
    for (AbilityZone& z : zones_) {
        Actor* owner = find(z.owner);
        const SkillDef& sk = abilityDef(z.ability, z.build);
        const ZoneDef& def = zoneDef(sk, z.part);
        if (!owner || !owner->alive() || owner->instance != z.instance) {
            z.time = def.life;
            continue;
        }
        z.time += dt;
        z.sinceTick += dt;
        if (def.follows) z.pos = owner->anim.pos;
        if (z.kind == ZoneKind::Rift && !z.blasted) {
            heatAboveRift(z, *owner, def);
            if (z.time >= def.fuse) riftBlast(z, *owner, sk);
            z.sinceTick = 0;
            continue;
        }
        if (z.kind == ZoneKind::Mine) {
            if (!tendMine(z, *owner, sk, def, dt)) continue;
            z.time = def.life;
            SkillEffects& fx = owner->fx;
            zoneBlast(*owner, sk, z, z.pos, 1.0f + (fx.dominoTime > 0 ? def.domino * float(std::min(fx.dominoes, MOST_DOMINOES)) : 0.0f));
            if (def.domino > 0) {
                fx.dominoes = fx.dominoTime > 0 ? fx.dominoes + 1 : 1, fx.dominoTime = DOMINO_SECONDS;
                for (AbilityZone& next : zones_)
                    if (next.kind == ZoneKind::Mine && next.owner == z.owner && next.time < zoneDef(abilityDef(next.ability, next.build), next.part).life && next.primed <= 0 &&
                        length(flat(next.pos) - flat(z.pos)) <= DOMINO_REACH * def.radius)
                        next.primed = DOMINO_FUSE;
            }
            if (z.part == 0 || def.heir) raise(*owner, TriggerEvent::ZoneEnd, {sk, z.slot, z.pos, headingOf(z.yaw), 0, z.part == 0 ? 0 : 1, 1});
            continue;
        }
        if (z.kind == ZoneKind::Wingman) {
            flyBeside(z, *owner, def, dt);
            if (def.damage <= 0) z.sinceTick = 0;
            else if (z.sinceTick >= def.tick) fireAlongside(z, *owner, sk, def);
            continue;
        }
        if (z.kind == ZoneKind::Lens) {
            z.sinceTick = 0;
            continue;
        }
        if (z.kind == ZoneKind::Layer) {
            tendLayer(z, *owner, sk, def, dt);
            continue;
        }
        if (z.kind == ZoneKind::Spotter) {
            tendSpotter(z, *owner, sk, def, dt);
            continue;
        }
        if (z.kind == ZoneKind::Hauler) {
            tendHauler(z, *owner, sk, def);
            continue;
        }
        if (z.kind == ZoneKind::Cage) {
            tendCage(z, *owner, sk, def);
            continue;
        }
        if (z.kind == ZoneKind::Dud) {
            tendDud(z, *owner, sk, def, dt);
            continue;
        }
        if (z.kind == ZoneKind::Charged) {
            tendChargedField(z, *owner, sk, def, dt);
            continue;
        }
        if (z.kind == ZoneKind::Winch) {
            z.sinceTick = 0;
            stretchRope(z, *owner);
            continue;
        }
        if (z.kind == ZoneKind::Golem) {
            tendGolem(z, *owner, sk, def, dt);
            continue;
        }
        if (z.kind == ZoneKind::Airstrike) {
            z.sinceTick = 0;
            dropBombs(z, *owner, sk);
            continue;
        }
        if (z.kind == ZoneKind::Judgement) {
            z.sinceTick = 0;
            if (!z.blasted && z.time >= def.fuse) judge(z, *owner, sk);
            continue;
        }
        if (z.kind == ZoneKind::Mushroom) {
            z.sinceTick = 0;
            tendMushroom(z, *owner, sk, def);
            continue;
        }
        if (z.kind == ZoneKind::Vortex) driftWhirl(z, *owner, def, dt);
        if (z.kind == ZoneKind::Medic) flyMedic(z, *owner, def, dt);
        if (z.kind == ZoneKind::Stillness) {
            z.sinceTick = 0;
            if (z.time < def.fuse) holdStill(z, *owner, def);
            else if (!z.blasted) breakStillness(z, *owner, sk);
            continue;
        }
        while (z.sinceTick >= def.tick) {
            z.sinceTick -= def.tick;
            const bool shoots = z.kind == ZoneKind::Drone || z.kind == ZoneKind::Relay;
            const Actor* mark = shoots ? nearestEnemy(*owner, z.pos, def.radius, 0) : nullptr;
            z.mark = mark ? mark->id : 0;
            tickZone(z, *owner, sk);
            if (z.part == 0) raise(*owner, TriggerEvent::ZoneTick, {sk, z.slot, z.pos, headingOf(z.yaw), z.mark, 0, 1});
        }
        if (def.freeze > 0 && z.time >= def.life) freezeAtEnd(z, *owner, sk);
        if ((z.part == 0 || (z.kind == ZoneKind::Vortex && def.heir)) && z.time >= def.life) raise(*owner, TriggerEvent::ZoneEnd, {sk, z.slot, z.pos, headingOf(z.yaw), 0, z.part == 0 ? 0 : 1, 1});
    }
    std::erase_if(zones_, [](const AbilityZone& z) { return z.time >= zoneDef(abilityDef(z.ability, z.build), z.part).life; });
    for (AbilityZone& z : bornZones_) {
        const int most = int(std::lround(zoneDef(abilityDef(z.ability, z.build), z.part).maxAlive));
        const auto same = [&](const AbilityZone& o) { return o.owner == z.owner && o.ability == z.ability && o.part == z.part; };
        while (std::count_if(zones_.begin(), zones_.end(), same) >= most) zones_.erase(std::find_if(zones_.begin(), zones_.end(), same));
        zones_.push_back(z);
    }
    bornZones_.clear();
    holdBackAtWalls();
}

namespace {
constexpr float WALL_THICKNESS = 0.45f, WALL_HEIGHT = 2.6f, WALL_FOOT = 1.0f;

struct WallSide {
    float across, along;
};

WallSide besideWall(const AbilityZone& wall, Vec2 at) {
    const Vec2 through = headingOf(wall.yaw), way = at - Vec2{wall.pos.x, wall.pos.z};
    return {dot(way, through), dot(way, Vec2{through.y, -through.x})};
}

bool reachesWall(const AbilityZone& wall, float y) { return y > wall.pos.y - WALL_FOOT && y < wall.pos.y + WALL_HEIGHT; }
}  // namespace

/** Ordinary enemies have to walk around the ice; bosses, brutes and titans step through it. */
void WorldSim::holdBackAtWalls() {
    for (const AbilityZone& z : zones_) {
        if (z.kind != ZoneKind::Wall) continue;
        const Actor* owner = find(z.owner);
        const float half = zoneDef(abilityDef(z.ability, z.build), z.part).radius;
        for (Actor& o : actors_) {
            if (!owner || !hostileTo(*owner, o) || !o.alive() || o.kind == EnemyKind::Boss || o.kind == EnemyKind::Brute || colossalGirth(o) > 0) continue;
            const float body = ACTOR_RADIUS * o.anim.scale, reach = WALL_THICKNESS + body;
            const WallSide at = besideWall(z, flat(o.anim.pos));
            if (std::abs(at.across) >= reach || std::abs(at.along) > half + body || !reachesWall(z, o.anim.pos.y)) continue;
            const Vec2 out = flat(o.anim.pos) + headingOf(z.yaw) * ((at.across < 0 ? -reach : reach) - at.across);
            if (walkable(o, out.x, out.y)) o.anim.pos.x = out.x, o.anim.pos.z = out.y;
        }
    }
}

/** The ice takes along who is still close to it when it breaks. */
void WorldSim::freezeAtEnd(const AbilityZone& z, const Actor& owner, const SkillDef& sk) {
    constexpr float BESIDE_A_WALL = 2.5f;
    const ZoneDef& def = zoneDef(sk, z.part);
    announceEcho(z, owner, sk);
    for (Actor& o : actors_) {
        const WallSide at = besideWall(z, flat(o.anim.pos));
        const bool close = z.kind == ZoneKind::Wall ? std::abs(at.across) <= BESIDE_A_WALL + reachOfBody(o) && std::abs(at.along) <= def.radius + BESIDE_A_WALL
                                                    : length(flat(o.anim.pos) - flat(z.pos)) <= def.radius + reachOfBody(o);
        if (close) freeze(owner, o, def.freeze, sk.id);
    }
}

bool WorldSim::stoppedByZone(const Projectile& pr, Vec2 before) const {
    return std::any_of(zones_.begin(), zones_.end(), [&](const AbilityZone& z) {
        const bool round = z.kind == ZoneKind::Steam || z.kind == ZoneKind::Screen || zoneDef(abilityDef(z.ability, z.build), z.part).repels > 0;
        if ((z.kind != ZoneKind::Wall && !round) || !reachesWall(z, pr.pos.y)) return false;
        const Actor* owner = find(z.owner);
        if (!owner || owner->faction == pr.from) return false;
        if (round) {
            const Vec2 centre{z.pos.x, z.pos.z}, way = Vec2{pr.pos.x, pr.pos.z} - before;
            const float along = std::clamp(dot(centre - before, way) / std::max(dot(way, way), 1e-6f), 0.0f, 1.0f);
            return length(before + way * along - centre) <= zoneDef(abilityDef(z.ability, z.build), z.part).radius;
        }
        const WallSide from = besideWall(z, before), to = besideWall(z, {pr.pos.x, pr.pos.z});
        const bool crossed = from.across * to.across <= 0 || std::abs(to.across) < 0.5f * WALL_THICKNESS;
        return crossed && std::abs(to.along) <= zoneDef(abilityDef(z.ability, z.build), z.part).radius;
    });
}

void WorldSim::announceEcho(const AbilityZone& z, const Actor& owner, const SkillDef& sk) {
    for (int k = 0; k < sk.triggerCount; ++k) {
        if (sk.triggers[size_t(k)].zone != z.part - 1) continue;
        CombatEvent e{CombatEvent::EchoBlast, owner.id, 0, zoneDef(sk, z.part).damage, z.pos, z.slot, AttackStyle::Sword, uint8_t(k), z.build};
        e.from = z.pos;
        e.ability = sk.id;
        events_.push_back(e);
    }
}

void WorldSim::shieldOnce(AbilityZone& zone, Actor& ally, float amount) {
    const bool served = std::any_of(zones_.begin(), zones_.end(), [&](const AbilityZone& z) {
        return z.owner == zone.owner && z.ability == zone.ability && z.part == zone.part && std::find(z.shielded.begin(), z.shielded.end(), ally.id) != z.shielded.end();
    });
    if (served) return;
    zone.shielded.push_back(ally.id);
    grantShield(ally, amount, ZONE_SHIELD_SECONDS);
}

/** Everyone above the torn ground reddens until it blows up. */
void WorldSim::heatAboveRift(const AbilityZone& z, const Actor& owner, const ZoneDef& def) {
    const float left = def.fuse - z.time;
    for (Actor& o : actors_) {
        if (left <= 0 || o.fx.blastBy != 0 || !hostileTo(owner, o) || length(flat(o.anim.pos) - flat(z.pos)) > def.radius + reachOfBody(o)) continue;
        o.fx.heatTime = left, o.fx.heatSpan = def.fuse;
    }
}

void WorldSim::riftBlast(AbilityZone& z, Actor& owner, const SkillDef& sk) {
    const ZoneDef& def = zoneDef(sk, z.part);
    z.blasted = true;
    const auto caught = [&](const Actor& o) { return hostileTo(owner, o) && length(flat(o.anim.pos) - flat(z.pos)) <= def.radius + reachOfBody(o); };
    int burning = 0;
    for (Actor& o : actors_)
        if (caught(o) && eatFire(o) > 0) ++burning;
    const float amount = (def.damage + def.fuel * float(std::min(burning, MOST_RIFT_FUEL))) * outgoing(owner);
    announceEcho(z, owner, sk);
    for (Actor& o : actors_) {
        if (!caught(o)) continue;
        damageFrom(owner.id, z.pos, o, amount, 1.0f, false);
        setAlight(owner, o, sk, def.burn, def.burnTime);
    }
}

int bombsOf(const AbilityZone& zone) { return zone.solo ? 1 : zoneDef(abilityDef(zone.ability, zone.build), zone.part).bombs(); }

Vec3 bombPlace(const AbilityZone& zone, int index) {
    constexpr float BESIDE = 0.9f;
    const ZoneDef& def = zoneDef(abilityDef(zone.ability, zone.build), zone.part);
    const Vec2 ahead = headingOf(zone.yaw), side = rightOf(ahead);
    if (zone.solo) return zone.pos;
    const float along = def.spacing * (float(index) - 0.5f * float(def.bombs() - 1)), across = index % 2 == 0 ? BESIDE : -BESIDE;
    return {zone.pos.x + ahead.x * along + side.x * across, zone.pos.y, zone.pos.z + ahead.y * along + side.y * across};
}

bool WorldSim::mineTriggered(const AbilityZone& zone, const Actor& owner, const ZoneDef& def) const {
    constexpr float NOTICES_UP_TO = 2.5f;
    return std::any_of(actors_.begin(), actors_.end(), [&](const Actor& o) {
        return hostileTo(owner, o) && std::abs(o.anim.pos.y - zone.pos.y) < NOTICES_UP_TO && length(flat(o.anim.pos) - flat(zone.pos)) <= MINE_NOTICES * def.radius + reachOfBody(o);
    });
}

void WorldSim::zoneBlast(Actor& owner, const SkillDef& sk, const AbilityZone& zone, Vec3 at, float strength, float width) {
    constexpr float HIGHEST_TOSS_SECONDS = 1.1f, TOSS_SECONDS_PER_METRE = 0.34f;
    const ZoneDef& def = zoneDef(sk, zone.part);
    const float reach = def.radius * width;
    igniteDuds(zone.instance, at, reach);
    CombatEvent e{CombatEvent::Blast, owner.id, 0, reach, at, zone.slot, AttackStyle::Sword, uint8_t(zone.kind), zone.build};
    e.ability = sk.id;
    events_.push_back(e);
    for (Actor& o : actors_) {
        const Vec2 out = flat(o.anim.pos) - flat(at);
        if (!hostileTo(owner, o) || length(out) > reach + reachOfBody(o)) continue;
        chargedStrike(owner, at, o);
        if (zone.kind == ZoneKind::Airstrike && zone.part > 0) sparkFromBomb(owner, sk, zone.slot, at, o);
        setOffShaken(owner.id, o, zone.slot);
        damageFrom(owner.id, at, o, def.damage * strength * outgoing(owner), sk.threat, false);
        setAlight(owner, o, sk, def.burn, def.burnTime);
        if (def.stun > 0 || def.slow > 0 || def.knockback > 0) applyControl(owner.id, o, def.stun, def.slow, ECHO_SLOW_SECONDS, def.knockback, out);
        if (def.toss > 0 && o.alive() && light(o)) {
            o.fx.tossTime = o.fx.tossSpan = std::min(HIGHEST_TOSS_SECONDS, TOSS_SECONDS_PER_METRE * def.toss + 0.2f), o.fx.tossHeight = def.toss;
            applyControl(owner.id, o, o.fx.tossSpan, 0, 0, 0, out);
        }
        if (def.knockback > 0) hurl(owner, o, def.crash * outgoing(owner), zone.part == 0 ? 0 : 1);
    }
}

float bombWidth(const AbilityZone& zone, int index) {
    const ZoneDef& def = zoneDef(abilityDef(zone.ability, zone.build), zone.part);
    constexpr float SOLO_WIDTH = 2.2f, SOLO_GROWS = 0.35f;
    if (zone.solo) return SOLO_WIDTH * (1.0f + SOLO_GROWS * def.last);
    return index == def.bombs() - 1 ? 1.0f + 1.2f * def.last : 1.0f;
}

void WorldSim::dropBombs(AbilityZone& z, Actor& owner, const SkillDef& sk) {
    constexpr float LAST_BOMB_POWER = 3.0f, SOLO_LAST_POWER = 0.5f;
    const ZoneDef& def = zoneDef(sk, z.part);
    while (z.bombsFallen < bombsOf(z) && z.time >= def.fuse + def.tick * float(z.bombsFallen)) {
        const float width = bombWidth(z, z.bombsFallen), strength = z.solo ? def.solo * (1.0f + SOLO_LAST_POWER * def.last) : 1.0f + (width > 1.0f ? LAST_BOMB_POWER * def.last : 0.0f);
        Vec3 at = bombPlace(z, z.bombsFallen++);
        at.y = ground_.height(at.x, at.z, at.y);
        zoneBlast(owner, sk, z, at, strength, width);
        if (z.part == 0 || def.heir) raise(owner, TriggerEvent::ZoneTick, {sk, z.slot, at, headingOf(z.yaw), 0, z.part == 0 ? 0 : 1, 1});
    }
    if (z.solo && z.bombsFallen > 0) z.time = std::max(z.time, def.life);
    if ((z.part == 0 || def.heir) && z.time >= def.life) raise(owner, TriggerEvent::ZoneEnd, {sk, z.slot, z.pos, headingOf(z.yaw), 0, z.part == 0 ? 0 : 1, 1});
}

void WorldSim::tickZone(AbilityZone& z, Actor& owner, const SkillDef& sk) {
    const ZoneDef& def = zoneDef(sk, z.part);
    if (z.kind == ZoneKind::Drone) {
        const Actor* target = z.mark ? find(z.mark) : nullptr;
        if (!target) return;
        const Vec2 aim = unitOr(flat(target->anim.pos) - flat(z.pos), headingOf(z.yaw));
        Projectile pr = abilityShot(owner, sk, z.slot, aim, def.damage * outgoing(owner));
        pr.pos = z.pos + Vec3{aim.x * 0.4f, DRONE_MUZZLE_HEIGHT, aim.y * 0.4f};
        pr.left = def.radius;
        aimFromAbove(pr, *target);
        releaseFan(pr, sk);
        events_.push_back({CombatEvent::ZoneTick, owner.id, target->id, def.damage, pr.pos, z.slot});
        return;
    }
    if (z.kind == ZoneKind::Medic) return tickMedic(z, owner, sk);
    if (z.kind == ZoneKind::Coil) return tickCoil(z, owner, sk);
    if (z.kind == ZoneKind::Clones) return strikeWithClones(z, owner, sk);
    if (z.kind == ZoneKind::Storm) return stormStrike(z, owner, sk);
    if (z.kind == ZoneKind::Relay) {
        Actor* target = z.mark ? find(z.mark) : nullptr;
        if (!target) return;
        damageFrom(owner.id, z.pos, *target, def.damage * outgoing(owner), 1.0f, false);
        events_.push_back({CombatEvent::ZoneTick, owner.id, target->id, def.damage, target->anim.pos + Vec3{0, 1.1f, 0}, z.slot});
        return;
    }
    if (z.kind == ZoneKind::Echo) announceEcho(z, owner, sk);
    constexpr float EMBERS_SHARE = 0.5f, FROST_HELPING_SECONDS = 0.9f, VENOM_HELPING_SECONDS = 0.6f;
    const float reach = z.kind == ZoneKind::Rift ? EMBERS_SHARE * def.radius : def.reachAt(z.time), harm = z.kind == ZoneKind::Rift ? 0.0f : def.damage;
    float taken = 0;
    for (Actor& o : actors_) {
        const Vec2 inward = flat(z.pos) - flat(o.anim.pos);
        if (length(inward) > reach + reachOfBody(o)) continue;
        if (z.kind == ZoneKind::Ice && stoodBy(owner, o)) o.fx.glideTime = std::max(o.fx.glideTime, def.tick + ZONE_GUARD_OVERLAP);
        if (o.ally.active() && def.shield > 0 && stoodBy(owner, o)) shieldOnce(z, o, def.shield);
        if (partyAlly(owner, o) && o.alive()) {
            if (def.heal > 0 && (o.hp < o.maxHp || sk.overflow > 0)) mend(owner, o, def.heal * healingOf(owner), sk);
            if (z.kind == ZoneKind::Sanctum) o.fx.slow = o.fx.slowTime = o.fx.stallTime = 0, o.fx.curse = {};
            if (def.shield > 0) shieldOnce(z, o, def.shield);
            if (def.guard > 0) guardActor(o, def.guard, def.tick + ZONE_GUARD_OVERLAP);
        } else if (hostileTo(owner, o)) {
            if (def.shatters) shatter(owner.id, o);
            if (def.venom > 0 && o.fx.venomPause <= 0) o.fx.venomPause = VENOM_HELPING_SECONDS, addVenom(owner, o, def.venom, sk, z.slot);
            if (def.frost > 0 && o.fx.frostPause <= 0) o.fx.frostPause = FROST_HELPING_SECONDS, addFrost(owner, o, def.frost);
            const float before = o.hp;
            if (harm > 0) setOffShaken(owner.id, o, z.slot);
            if (harm > 0) damageFrom(owner.id, z.pos, o, harm * outgoing(owner), 1.0f, false);
            taken += before - o.hp;
            if (z.kind == ZoneKind::Vortex && before > 0 && !o.alive()) raise(owner, TriggerEvent::Kill, {sk, z.slot, o.anim.pos, headingOf(z.yaw), o.id, 1, 1});
            dazzle(owner, o, def.dazzle, def.tick + ZONE_GUARD_OVERLAP);
            setAlight(owner, o, sk, def.burn, def.burnTime, false);
            const float dragged = def.pull > 0 ? std::min(def.pull, std::max(0.0f, length(inward) - PULL_STOPS_AT)) : 0;
            const Vec2 push = def.pull > 0 ? inward : inward * -1.0f;
            const float lasting = z.kind == ZoneKind::Echo ? ECHO_SLOW_SECONDS : def.tick + ZONE_GUARD_OVERLAP;
            if (def.stun > 0 || def.slow > 0 || def.knockback > 0 || dragged > 0) applyControl(owner.id, o, def.stun, def.slow, lasting, std::max(dragged, def.knockback), push);
            if (def.knockback > 0) hurl(owner, o, def.crash * outgoing(owner), 0);
        }
    }
    if (def.drain > 0) pourLife(owner, z.pos, taken * def.drain);
}

}  // namespace game
