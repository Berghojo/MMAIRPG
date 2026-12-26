#include <algorithm>
#include <cmath>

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
constexpr float TURN_RATE = 16.0f;
constexpr float SIDE_INPUT = 0.3f;
constexpr float REACH_OF_BODY = 0.3f;
constexpr float REACH_HEIGHT = 2.0f;
float reachOfBody(const Actor& a) { return std::max(REACH_OF_BODY * a.anim.scale, colossalGirth(a)); }
constexpr float STRIKE_POINT_BLANK = 0.5f;
constexpr float STRIKE_CENTRE = 0.5f;
constexpr float MOMENTUM_POWER = 0.25f;
constexpr float STRIKE_HOLD = 0.045f;
constexpr float BROKEN_COOLDOWN_SHARE = 0.35f;
constexpr float DRONE_MUZZLE_HEIGHT = 1.7f;
constexpr float ZONE_GUARD_OVERLAP = 0.15f;
constexpr float PULL_STOPS_AT = 0.9f;
constexpr float ECHO_SLOW_SECONDS = 2.0f;
constexpr float STANCE_WALK = 0.55f;
constexpr float ANSWER_SPEED = 11.0f;
constexpr float ZONE_SHIELD_SECONDS = 6.0f;

float angleDiff(float a, float b) { return std::remainder(b - a, 2 * PI); }
Vec2 flat(Vec3 p) { return {p.x, p.z}; }
Vec2 headingOf(float yaw) { return {std::sin(yaw), std::cos(yaw)}; }
float yawOf(Vec2 direction) { return std::atan2(direction.x, direction.y); }
bool hostileTo(const Actor& a, const Actor& o) { return o.faction != a.faction && o.reachable() && o.instance == a.instance; }
bool partyAlly(const Actor& a, const Actor& o) { return o.faction == a.faction && (o.slot >= 0 || o.id == a.id) && o.instance == a.instance; }
float distanceToSegment(Vec2 p, Vec2 a, Vec2 b) {
    const Vec2 ab = b - a;
    const float squared = dot(ab, ab);
    const float along = squared > 1e-8f ? std::clamp(dot(p - a, ab) / squared, 0.0f, 1.0f) : 0.0f;
    return length(p - (a + ab * along));
}
/** Charges strike whoever stands in their way instead of striking them at the end; for all others the way is a bonus. */
bool brushIsItsBlow(const SkillDef& sk) { return brushShare(sk) >= 1.0f; }
using Movement = AbilityMovementController;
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
    return run;
}

bool WorldSim::useSkill(Actor& a, int slot, int targetId) {
    if (slot < 0 || slot >= SKILL_SLOTS || !a.alive() || a.faction != Faction::Player) return false;
    if (!skillReady(a, slot) || a.dashTime > 0 || a.anim.diving) return false;
    if (const SkillDef* current = runningAbility(a); current && a.ability.time < current->cancel.chainFrom) return false;
    if (a.anim.action == Action::Dodge && a.anim.actionTime < DODGE_BURST) return false;
    const SkillDef& sk = skillOf(a, slot);
    const Actor* t = targetId ? find(targetId) : nullptr;
    if (t && (t == &a || t->instance != a.instance || !t->alive())) t = nullptr;
    a.ability = planAbility(a, slot, t ? t->id : 0);
    a.breath -= a.ability.breath;
    a.lastSideRight = a.ability.side > 0;
    a.anim.yaw = yawOf(a.ability.aim);
    a.cooldown[size_t(slot)] = sk.cooldown;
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
    if (Movement::steerable(motion)) {
        run.direction = Movement::steered(motion, run.direction, a.wish, to - from);
        if (motion.mode == MotionMode::Dash && Movement::facesTravel(motion)) a.anim.yaw = yawOf(run.direction);
    }
    run.pending = run.pending + Movement::step(motion, f0, f1, run.direction, run.side) * run.stageShare;
    run.pendingSeconds += to - from;
    const bool leaps = motion.mode == MotionMode::Leap && !run.aloft;
    if (leaps) a.anim.airborne = f1 < 1.0f;
    if (length(run.pending) < SMALLEST_GLIDE && f1 < 1.0f) return;
    if (!run.obstructed) {
        const Vec3 start = a.anim.pos;
        const Vec2 before = flat(start);
        const float travelled = run.travelled;
        const bool leaping = a.anim.airborne;
        if (!run.aloft) {
            a.anim.airborne = false;
            a.anim.pos.y = ground_.height(before.x, before.y, a.anim.pos.y);
        }
        run.obstructed = !glide(a, run.pending, run.pendingSeconds, motion.throughBodies);
        a.anim.airborne = leaping;
        run.travelled += length(flat(a.anim.pos) - before);
        brushPast(a, sk, before);
        raiseTravel(a, sk, start, travelled, run.travelled);
    }
    if (leaps) a.anim.pos.y = ground_.height(a.anim.pos.x, a.anim.pos.z, run.stageOrigin.y) + leapHeight(motion, f1);
    run.pending = {};
    run.pendingSeconds = 0;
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
    const float share = std::min(scale, 1.0f);
    bool inReach = false, landed = false;
    std::vector<int> struck;
    for (Actor& o : actors_) {
        if (!hostileTo(a, o)) continue;
        const Vec2 d = flat(o.anim.pos) - flat(a.anim.pos);
        const float distance = length(d);
        if (distance > reach + reachOfBody(o) || std::abs(o.anim.pos.y - a.anim.pos.y) > (a.anim.airborne ? AIR_ABILITY_REACH : REACH_HEIGHT * o.anim.scale)) continue;
        if (halfAngle < FULL_CIRCLE_CONE && distance > STRIKE_POINT_BLANK && std::abs(angleDiff(a.anim.yaw, yawOf(d))) > halfAngle) continue;
        inReach = true;
        if (brushIsItsBlow(sk) && std::find(a.ability.brushed.begin(), a.ability.brushed.end(), o.id) != a.ability.brushed.end()) continue;
        struck.push_back(o.id);
        skillHit(a, o, sk, amount, d, {sk, slot, o.anim.pos, unitOr(d, headingOf(a.anim.yaw)), o.id, 0, share});
        landed = true;
    }
    if (sk.waveRange > 0) sendWaves(a, sk, slot, reach, halfAngle, scale, struck);
    if (!inReach && sk.waveRange <= 0) return;
    const Vec2 heading = headingOf(a.anim.yaw);
    const float ahead = halfAngle < FULL_CIRCLE_CONE ? STRIKE_CENTRE * reach : 0;
    raise(a, TriggerEvent::Strike, {sk, slot, a.anim.pos + Vec3{heading.x * ahead, 0, heading.y * ahead}, heading, 0, 0, share});
    if (!landed) return;
    a.hitStop = std::max(a.hitStop, STRIKE_HOLD);
}

void WorldSim::sendWaves(Actor& a, const SkillDef& sk, int slot, float reach, float halfAngle, float scale, const std::vector<int>& struck) {
    constexpr int RING_BLADES = 8;
    constexpr float STEEPEST_RING = 2.0f, RING_LANDS_AT = 0.7f;
    constexpr float RING_WIDTH_SHARE = 0.25f, CONE_WIDTH_SHARE = 0.4f, WAVE_TILT = 0.3f;
    if (predicting_) return;
    const bool ring = halfAngle >= FULL_CIRCLE_CONE;
    const Actor* mark = ring ? nearestEnemy(a, a.anim.pos, sk.waveRange, 0) : a.ability.target ? find(a.ability.target) : nullptr;
    if (mark && !hostileTo(a, *mark)) mark = nullptr;
    const Vec2 ahead = mark ? unitOr(flat(mark->anim.pos) - flat(a.anim.pos), headingOf(a.anim.yaw)) : headingOf(a.anim.yaw);
    const float amount = sk.damage * WAVE_SHARE * scale * outgoing(a) * (1.0f + MOMENTUM_POWER * a.ability.momentum);
    const int blades = ring ? RING_BLADES : 1;
    for (int k = 0; k < blades; ++k) {
        Projectile wave = abilityShot(a, sk, slot, rotateOnGround(ahead, 2 * PI * float(k) / float(blades)), amount);
        wave.left = sk.waveRange;
        wave.share = std::min(scale, 1.0f) * WAVE_SHARE;
        wave.width = ring ? RING_WIDTH_SHARE * reach : CONE_WIDTH_SHARE * reach * std::sin(std::min(halfAngle, 0.5f * PI));
        wave.tilt = ring ? 0.0f : WAVE_TILT;
        wave.pierces = MAX_WAVE_BODIES;
        wave.hits = struck;
        if (ring && a.anim.airborne) wave.climb = std::max(-STEEPEST_RING, (ground_.height(wave.pos.x, wave.pos.z, wave.pos.y) - a.anim.pos.y) / (RING_LANDS_AT * sk.waveRange));
        if (k == 0 && mark) wave.climb = climbTowards(mark, wave.pos, a.anim.airborne);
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
    if (m.cue == AbilityCue::Blink) blink(a, sk, motionStage(sk, m.stage));
    events_.push_back({CombatEvent::AbilityMark, a.id, a.ability.target, m.shake, before, a.ability.slot, AttackStyle::Sword, uint8_t(index), sk.build});
    switch (m.cue) {
        case AbilityCue::Step:
        case AbilityCue::Blink: break;
        case AbilityCue::Shot: launchProjectile(a, sk, m.scale); break;
        case AbilityCue::Strike:
        case AbilityCue::Burst: {
            const float breath = m.recast ? 1.0f : 1.0f + sk.breath.power * float(a.ability.breath);
            const float share = std::min(m.scale, 1.0f);
            strike(a, sk, a.ability.slot, sk.radius, m.cue == AbilityCue::Strike ? sk.halfAngle : FULL_CIRCLE_CONE, m.scale * breath);
            if (!m.recast) raise(a, TriggerEvent::Pulse, {sk, a.ability.slot, a.anim.pos, headingOf(a.anim.yaw), 0, 0, share});
            break;
        }
        case AbilityCue::Wave: sendWaves(a, sk, a.ability.slot, WAVE_REACH, WAVE_ANGLE, m.scale, a.ability.brushed); break;
        case AbilityCue::Support: supportAllies(a, sk, m.scale); break;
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
            a.fx.wardSlot = a.ability.slot;
            a.fx.wardBuild = sk.build;
            a.fx.wardBreath = sk.breath.parry;
            break;
        case AbilityCue::Deploy: deployZone(a, sk); break;
        case AbilityCue::Evolve: runTrigger(a, {sk, a.ability.slot, a.anim.pos, headingOf(a.anim.yaw), 0, 0, 1}, m.trigger, false); break;
    }
}

void WorldSim::turnToTarget(Actor& a, const SkillDef& sk, float dt) {
    const bool aiming = a.ability.time <= sk.impact || (sk.stageCount > 0 && a.ability.nextMarker < sk.markerCount);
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
    const SkillDef& sk = *def;
    AbilityRun& run = a.ability;
    if (run.time >= sk.cancel.moveFrom) {
        run.time += a.hitStop > 0 ? dt * HIT_STOP_RATE : dt;
        drawBreath(a, sk);
        return false;
    }
    turnToTarget(a, sk, dt);
    if (run.time < sk.motion.start && length(a.wish) > MIN_MOVE_INPUT) moveActor(a, a.wish, PLAYER_RUN * ANTICIPATION_WALK, dt, false, PLAYER_ACCEL, PLAYER_DECEL);
    const Vec2 before = flat(a.anim.pos);
    if (sk.mobile && !movingStage(sk, run.time) && run.time >= sk.motion.start && length(a.wish) > MIN_MOVE_INPUT) moveActor(a, a.wish, PLAYER_RUN * STANCE_WALK, dt, false, PLAYER_ACCEL, PLAYER_DECEL);
    const float end = run.time + (a.hitStop > 0 ? dt * HIT_STOP_RATE : dt);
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
        while (run.nextMarker < sk.markerCount && sk.markers[size_t(run.nextMarker)].time <= run.time + TIME_EPSILON) fireMarker(a, sk, run.nextMarker++);
    }
    drawBreath(a, sk);
    const MotionDef* stage = movingStage(sk, run.time);
    const bool travelling = stage && stage->mode != MotionMode::Teleport;
    if (run.time >= sk.motion.start) {
        const Vec2 moved = flat(a.anim.pos) - before;
        a.anim.velocity = travelling ? moved * (1.0f / std::max(dt, 1e-4f)) : length(a.wish) > MIN_MOVE_INPUT ? unitOr(a.wish, {}) * PLAYER_RUN * 0.5f : Vec2{0, 0};
    }
    a.speed = length(a.anim.velocity);
    if (!a.anim.airborne) a.anim.pos.y = ground_.height(a.anim.pos.x, a.anim.pos.z, a.anim.pos.y);
    if (!run.aloft) a.anim.vertVel = 0;
    return true;
}

void WorldSim::finishAbility(Actor& a) { a.ability = {}; }

void WorldSim::breakAbility(Actor& a, int by) {
    const int slot = a.ability.slot;
    const bool aloft = a.ability.aloft && a.anim.airborne;
    const SkillDef& sk = *runningAbility(a);
    abandonSkill(a);
    a.cooldown[size_t(slot)] = sk.cooldown * BROKEN_COOLDOWN_SHARE;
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
    z.pos = pos;
    into.push_back(z);
}

void WorldSim::deployZone(Actor& a, const SkillDef& sk) {
    if (predicting_ || sk.zone.kind == ZoneKind::None) return;
    std::erase_if(zones_, [&](const AbilityZone& z) { return z.owner == a.id && z.ability == sk.id && z.part == 0; });
    Vec3 pos = sk.zone.atStart ? a.ability.origin : a.anim.pos;
    if (sk.zone.ahead > 0) {
        const Vec2 ahead = flat(a.anim.pos) + headingOf(a.anim.yaw) * sk.zone.ahead;
        if (walkable(a, ahead.x, ahead.y)) pos = {ahead.x, ground_.height(ahead.x, ahead.y, a.anim.pos.y), ahead.y};
    }
    if (a.anim.airborne) pos.y = ground_.height(pos.x, pos.z, pos.y);
    placeZone(a, sk, a.ability.slot, 0, pos, a.anim.yaw, zones_);
}

void WorldSim::updateZones(float dt) {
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
        while (z.sinceTick >= def.tick) {
            z.sinceTick -= def.tick;
            const bool shoots = z.kind == ZoneKind::Drone || z.kind == ZoneKind::Relay;
            const Actor* mark = shoots ? nearestEnemy(*owner, z.pos, def.radius, 0) : nullptr;
            z.mark = mark ? mark->id : 0;
            tickZone(z, *owner, sk);
            if (z.part == 0) raise(*owner, TriggerEvent::ZoneTick, {sk, z.slot, z.pos, headingOf(z.yaw), z.mark, 0, 1});
        }
        if (z.part == 0 && z.time >= def.life) raise(*owner, TriggerEvent::ZoneEnd, {sk, z.slot, z.pos, headingOf(z.yaw), 0, 0, 1});
    }
    std::erase_if(zones_, [](const AbilityZone& z) { return z.time >= zoneDef(abilityDef(z.ability, z.build), z.part).life; });
    for (AbilityZone& z : bornZones_) {
        const int most = zoneDef(abilityDef(z.ability, z.build), z.part).maxAlive;
        const auto same = [&](const AbilityZone& o) { return o.owner == z.owner && o.ability == z.ability && o.part == z.part; };
        while (std::count_if(zones_.begin(), zones_.end(), same) >= most) zones_.erase(std::find_if(zones_.begin(), zones_.end(), same));
        zones_.push_back(z);
    }
    bornZones_.clear();
}

void WorldSim::announceEcho(const AbilityZone& z, const Actor& owner, const SkillDef& sk) {
    for (int k = 0; k < sk.triggerCount; ++k) {
        if (sk.triggers[size_t(k)].zone != z.part - 1) continue;
        CombatEvent e{CombatEvent::EchoBlast, owner.id, 0, zoneDef(sk, z.part).damage, z.pos, z.slot, AttackStyle::Sword, uint8_t(k), z.build};
        e.from = z.pos;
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
    if (z.kind == ZoneKind::Relay) {
        Actor* target = z.mark ? find(z.mark) : nullptr;
        if (!target) return;
        damageFrom(owner.id, z.pos, *target, def.damage * outgoing(owner), 1.0f, false);
        events_.push_back({CombatEvent::ZoneTick, owner.id, target->id, def.damage, target->anim.pos + Vec3{0, 1.1f, 0}, z.slot});
        return;
    }
    if (z.kind == ZoneKind::Echo) announceEcho(z, owner, sk);
    for (Actor& o : actors_) {
        const Vec2 inward = flat(z.pos) - flat(o.anim.pos);
        if (length(inward) > def.radius + reachOfBody(o)) continue;
        if (partyAlly(owner, o) && o.alive()) {
            if (def.heal > 0 && o.hp < o.maxHp) heal(owner, o, def.heal * healingOf(owner));
            if (def.shield > 0) shieldOnce(z, o, def.shield);
            if (def.guard > 0) guardActor(o, def.guard, def.tick + ZONE_GUARD_OVERLAP);
        } else if (hostileTo(owner, o)) {
            if (def.damage > 0) damageFrom(owner.id, z.pos, o, def.damage * outgoing(owner), 1.0f, false);
            const float dragged = def.pull > 0 ? std::min(def.pull, std::max(0.0f, length(inward) - PULL_STOPS_AT)) : 0;
            const Vec2 push = def.pull > 0 ? inward : inward * -1.0f;
            const float lasting = z.kind == ZoneKind::Echo ? ECHO_SLOW_SECONDS : def.tick + ZONE_GUARD_OVERLAP;
            if (def.stun > 0 || def.slow > 0 || def.knockback > 0 || dragged > 0) applyControl(owner.id, o, def.stun, def.slow, lasting, std::max(dragged, def.knockback), push);
        }
    }
}

}  // namespace game
