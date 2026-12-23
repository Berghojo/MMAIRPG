#include <algorithm>
#include <cmath>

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
constexpr float CHANNEL_TURN_RATE = 8.0f;
constexpr float TURN_RATE = 16.0f;
constexpr float BACKSTEP_STEER = 0.6f;
constexpr float MIN_INPUT = 0.1f;
constexpr float SIDE_INPUT = 0.3f;
constexpr float REACH_OF_BODY = 0.3f;
constexpr float REACH_HEIGHT = 2.0f;
constexpr float STRIKE_POINT_BLANK = 0.5f;
constexpr float MOMENTUM_POWER = 0.25f;
constexpr float STRIKE_HOLD = 0.045f;
constexpr float BROKEN_COOLDOWN_SHARE = 0.35f;
constexpr float DRONE_MUZZLE_HEIGHT = 1.7f;
constexpr float ZONE_GUARD_OVERLAP = 0.15f;

float angleDiff(float a, float b) { return std::remainder(b - a, 2 * PI); }
Vec2 flat(Vec3 p) { return {p.x, p.z}; }
Vec2 headingOf(float yaw) { return {std::sin(yaw), std::cos(yaw)}; }
float yawOf(Vec2 direction) { return std::atan2(direction.x, direction.y); }
Vec2 rightOf(Vec2 forward) { return {-forward.y, forward.x}; }
Vec2 unit(Vec2 v, Vec2 fallback) {
    const float l = length(v);
    return l > 1e-4f ? v * (1.0f / l) : fallback;
}
bool hostileTo(const Actor& a, const Actor& o) { return o.faction != a.faction && o.alive() && o.instance == a.instance; }
bool partyAlly(const Actor& a, const Actor& o) { return o.faction == a.faction && (o.slot >= 0 || o.id == a.id) && o.instance == a.instance; }
float distanceToSegment(Vec2 p, Vec2 a, Vec2 b) {
    const Vec2 ab = b - a;
    const float squared = dot(ab, ab);
    const float along = squared > 1e-8f ? std::clamp(dot(p - a, ab) / squared, 0.0f, 1.0f) : 0.0f;
    return length(p - (a + ab * along));
}
bool sidesteps(MotionMode mode) { return mode == MotionMode::Strafe || mode == MotionMode::Curve; }
bool facesTravel(const SkillDef& sk) { return sk.motion.mode == MotionMode::Dash || sk.motion.mode == MotionMode::Teleport; }

Vec2 travelDirection(const SkillDef& sk, Vec2 aim, Vec2 wish, float side, bool hasTarget) {
    const bool steered = length(wish) > MIN_INPUT;
    const Vec2 wanted = unit(wish, aim);
    switch (sk.motion.mode) {
        case MotionMode::Strafe: return rightOf(aim) * side;
        case MotionMode::Backstep: return unit(aim * -1.0f + rightOf(aim) * (BACKSTEP_STEER * dot(wanted, rightOf(aim)) * (steered ? 1.0f : 0.0f)), aim * -1.0f);
        case MotionMode::Teleport:
        case MotionMode::Channel: return steered ? wanted : aim;
        case MotionMode::Dash: return steered && (!hasTarget || sk.targeting == Targeting::FreeAim) ? wanted : aim;
        default: return rotateOnGround(aim, -sk.motion.skew * side);
    }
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
        if (ground_.height(next.x, next.y, a.anim.pos.y) < a.anim.pos.y - LEDGE_DROP) return false;
        a.anim.velocity = direction * (open / partSeconds);
        moveActor(a, direction, open / partSeconds, partSeconds, false);
        if (dot(flat(a.anim.pos) - before, direction) < BLOCKED_PROGRESS * open) return false;
        if (open < part) return false;
    }
    return true;
}

Vec3 WorldSim::abilityDestination(Actor& a, const AbilityRun& run, const SkillDef& sk) {
    const Vec3 pos = a.anim.pos;
    const Vec2 velocity = a.anim.velocity;
    const float walkPhase = a.anim.walkPhase, speed = a.speed;
    const int parts = std::max(1, int(std::ceil(sk.motion.distance / GLIDE_STEP)));
    for (int k = 0; k < parts; ++k) {
        const Vec2 from = pathOffset(sk.motion, float(k) / float(parts), run.direction, run.side);
        const Vec2 to = pathOffset(sk.motion, float(k + 1) / float(parts), run.direction, run.side);
        if (!glide(a, to - from, TIME_SLICE, sk.motion.throughBodies)) break;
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
    run.direction = travelDirection(sk, run.aim, {}, side, false);
    return length(flat(abilityDestination(a, run, sk)) - flat(a.anim.pos));
}

AbilityRun WorldSim::planAbility(Actor& a, int slot, int targetId) {
    constexpr float ROOM_MATTERS = 0.3f;
    const SkillDef& sk = classDef(a.cls).skills[size_t(slot)];
    AbilityRun run;
    run.slot = slot;
    run.target = targetId;
    run.origin = a.anim.pos;
    run.momentum = std::clamp(a.momentum, 0.0f, 1.0f);
    const Actor* t = targetId ? find(targetId) : nullptr;
    const Vec2 facing = headingOf(a.anim.yaw);
    run.aim = t && t != &a ? unit(flat(t->anim.pos) - flat(a.anim.pos), facing) : facing;
    const float sideInput = dot(a.wish, rightOf(run.aim));
    run.side = a.lastSideRight ? -1.0f : 1.0f;
    if (std::abs(sideInput) > SIDE_INPUT) {
        run.side = sideInput > 0 ? 1.0f : -1.0f;
    } else if (sidesteps(sk.motion.mode)) {
        const float same = roomToSide(a, sk, run, run.side), other = roomToSide(a, sk, run, -run.side);
        if (other > same + ROOM_MATTERS) run.side = -run.side;
    }
    run.direction = travelDirection(sk, run.aim, a.wish, run.side, t && t->faction != a.faction);
    if (facesTravel(sk)) run.aim = run.direction;
    return run;
}

bool WorldSim::useSkill(Actor& a, int slot, int targetId) {
    if (slot < 0 || slot >= SKILL_SLOTS || !a.alive() || a.faction != Faction::Player) return false;
    if (!skillReady(a, slot) || a.dashTime > 0 || a.anim.airborne) return false;
    if (const SkillDef* current = runningAbility(a); current && a.ability.time < current->cancel.chainFrom) return false;
    if (a.anim.action == Action::Dodge && a.anim.actionTime < DODGE_BURST) return false;
    const SkillDef& sk = classDef(a.cls).skills[size_t(slot)];
    const Actor* t = targetId ? find(targetId) : nullptr;
    if (t && (t == &a || t->instance != a.instance || !t->alive())) t = nullptr;
    a.ability = planAbility(a, slot, t ? t->id : 0);
    a.lastSideRight = a.ability.side > 0;
    a.anim.yaw = yawOf(a.ability.aim);
    a.cooldown[size_t(slot)] = sk.cooldown;
    a.aether -= sk.cost;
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
    a.anim.abilitySide = a.ability.side;
    events_.push_back({CombatEvent::Skill, a.id, a.ability.target, 0, a.anim.pos + Vec3{0, 1.3f, 0}, slot});
    return true;
}

void WorldSim::travelAbility(Actor& a, const SkillDef& sk, float from, float to) {
    AbilityRun& run = a.ability;
    const MotionDef& motion = sk.motion;
    if (motion.mode == MotionMode::Teleport || to <= motion.start || from >= motion.end) return;
    const float f0 = travelFraction(motion, from), f1 = travelFraction(motion, to);
    if (motion.mode == MotionMode::Channel && length(a.wish) > MIN_INPUT) {
        const float turn = angleDiff(yawOf(run.direction), yawOf(a.wish)) * (1.0f - std::exp(-(to - from) * CHANNEL_TURN_RATE));
        run.direction = rotateOnGround(run.direction, turn);
    }
    const Vec2 step = motion.mode == MotionMode::Channel ? run.direction * (motion.distance * (f1 - f0))
                                                         : pathOffset(motion, f1, run.direction, run.side) - pathOffset(motion, f0, run.direction, run.side);
    run.pending = run.pending + step;
    run.pendingSeconds += to - from;
    if (motion.mode == MotionMode::Leap) a.anim.airborne = f1 < 1.0f;
    if (length(run.pending) < SMALLEST_GLIDE && f1 < 1.0f) return;
    if (!run.obstructed) {
        const Vec2 before = flat(a.anim.pos);
        const bool leaping = a.anim.airborne;
        a.anim.airborne = false;
        a.anim.pos.y = ground_.height(before.x, before.y, a.anim.pos.y);
        run.obstructed = !glide(a, run.pending, run.pendingSeconds, motion.throughBodies);
        a.anim.airborne = leaping;
        run.travelled += length(flat(a.anim.pos) - before);
        brushPast(a, sk, before);
    }
    if (motion.mode == MotionMode::Leap) a.anim.pos.y = ground_.height(a.anim.pos.x, a.anim.pos.z, run.origin.y) + leapHeight(motion, f1);
    run.pending = {};
    run.pendingSeconds = 0;
}

void WorldSim::brushPast(Actor& a, const SkillDef& sk, Vec2 from) {
    if (sk.pathWidth <= 0 || predicting_) return;
    const float amount = sk.damage * outgoing(a) * (1.0f + MOMENTUM_POWER * a.ability.momentum);
    for (Actor& o : actors_) {
        if (!hostileTo(a, o) || std::find(a.ability.brushed.begin(), a.ability.brushed.end(), o.id) != a.ability.brushed.end()) continue;
        if (distanceToSegment(flat(o.anim.pos), from, flat(a.anim.pos)) > sk.pathWidth + REACH_OF_BODY * o.anim.scale) continue;
        a.ability.brushed.push_back(o.id);
        skillHit(a, o, sk, amount, a.ability.direction);
        reward(a, sk);
    }
}

void WorldSim::blink(Actor& a, const SkillDef& sk) {
    const Vec3 destination = abilityDestination(a, a.ability, sk);
    a.ability.travelled = length(flat(destination) - flat(a.anim.pos));
    a.ability.obstructed = a.ability.travelled < sk.motion.distance - GLIDE_STEP;
    const Vec2 from = flat(a.anim.pos);
    a.anim.pos = destination;
    brushPast(a, sk, from);
}

void WorldSim::strike(Actor& a, const SkillDef& sk, float reach, float halfAngle, float scale) {
    if (predicting_) return;
    const float amount = sk.damage * scale * outgoing(a) * (1.0f + MOMENTUM_POWER * a.ability.momentum);
    bool landed = false;
    for (Actor& o : actors_) {
        if (!hostileTo(a, o)) continue;
        if (std::find(a.ability.brushed.begin(), a.ability.brushed.end(), o.id) != a.ability.brushed.end()) continue;
        const Vec2 d = flat(o.anim.pos) - flat(a.anim.pos);
        const float distance = length(d);
        if (distance > reach + REACH_OF_BODY * o.anim.scale || std::abs(o.anim.pos.y - a.anim.pos.y) > REACH_HEIGHT * o.anim.scale) continue;
        if (halfAngle < FULL_CIRCLE_CONE && distance > STRIKE_POINT_BLANK && std::abs(angleDiff(a.anim.yaw, yawOf(d))) > halfAngle) continue;
        skillHit(a, o, sk, amount, d);
        landed = true;
    }
    if (!landed) return;
    a.hitStop = std::max(a.hitStop, STRIKE_HOLD);
    reward(a, sk);
}

void WorldSim::supportAllies(Actor& a, const SkillDef& sk, float scale) {
    if (predicting_) return;
    const float strength = scale * (1.0f + MOMENTUM_POWER * a.ability.momentum);
    bool healed = false;
    for (Actor& o : actors_) {
        if (!partyAlly(a, o) || length(flat(o.anim.pos) - flat(a.anim.pos)) > sk.allyRadius) continue;
        healed |= o.hp < o.maxHp;
        skillReachAlly(a, o, sk, strength);
    }
    if (healed) reward(a, sk);
}

void WorldSim::reward(Actor& a, const SkillDef& sk) {
    if (a.ability.rewarded || sk.gain <= 0) return;
    a.ability.rewarded = true;
    a.aether = std::min(a.maxAether, a.aether + sk.gain);
}

void WorldSim::fireMarker(Actor& a, const SkillDef& sk, int index) {
    const AbilityMarker& m = sk.markers[size_t(index)];
    const Vec3 before = a.anim.pos;
    if (m.cue == AbilityCue::Blink) blink(a, sk);
    events_.push_back({CombatEvent::AbilityMark, a.id, a.ability.target, m.shake, before, a.ability.slot, AttackStyle::Sword, uint8_t(index)});
    switch (m.cue) {
        case AbilityCue::Step:
        case AbilityCue::Blink: break;
        case AbilityCue::Shot: launchProjectile(a, sk, m.scale); break;
        case AbilityCue::Strike: strike(a, sk, sk.radius, sk.halfAngle, m.scale); break;
        case AbilityCue::Burst: strike(a, sk, sk.radius, FULL_CIRCLE_CONE, m.scale); break;
        case AbilityCue::Support: supportAllies(a, sk, m.scale); break;
        case AbilityCue::Infuse: {
            Actor* patient = a.ability.target ? find(a.ability.target) : nullptr;
            if (!patient || !partyAlly(a, *patient)) patient = &a;
            if (!predicting_) skillReachAlly(a, *patient, sk, m.scale * (1.0f + MOMENTUM_POWER * a.ability.momentum));
            break;
        }
        case AbilityCue::Guard: guardActor(a, sk.guard, sk.guardTime); break;
        case AbilityCue::Deploy: deployZone(a, sk); break;
    }
}

void WorldSim::turnToTarget(Actor& a, const SkillDef& sk, float dt) {
    if (facesTravel(sk) || a.ability.time > sk.impact) return;
    const Actor* t = a.ability.target ? find(a.ability.target) : nullptr;
    if (!t || !t->alive()) return;
    const Vec2 d = flat(t->anim.pos) - flat(a.anim.pos);
    if (length(d) < 1e-3f) return;
    a.ability.aim = unit(d, a.ability.aim);
    a.anim.yaw += angleDiff(a.anim.yaw, yawOf(d)) * (1.0f - std::exp(-dt * TURN_RATE));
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
        return false;
    }
    turnToTarget(a, sk, dt);
    if (run.time < sk.motion.start && length(a.wish) > MIN_INPUT) moveActor(a, a.wish, PLAYER_RUN * ANTICIPATION_WALK, dt, false, PLAYER_ACCEL, PLAYER_DECEL);
    const Vec2 before = flat(a.anim.pos);
    const float end = run.time + (a.hitStop > 0 ? dt * HIT_STOP_RATE : dt);
    while (run.time < end - TIME_EPSILON) {
        float next = std::min(end, run.time + TIME_SLICE);
        if (run.nextMarker < sk.markerCount) next = std::min(next, std::max(run.time, sk.markers[size_t(run.nextMarker)].time));
        travelAbility(a, sk, run.time, next);
        run.time = next;
        while (run.nextMarker < sk.markerCount && sk.markers[size_t(run.nextMarker)].time <= run.time + TIME_EPSILON) fireMarker(a, sk, run.nextMarker++);
    }
    const bool travelling = run.time > sk.motion.start && run.time < sk.motion.end && sk.motion.mode != MotionMode::Teleport;
    if (run.time >= sk.motion.start) {
        const Vec2 moved = flat(a.anim.pos) - before;
        a.anim.velocity = travelling ? moved * (1.0f / std::max(dt, 1e-4f)) : length(a.wish) > MIN_INPUT ? unit(a.wish, {}) * PLAYER_RUN * 0.5f : Vec2{0, 0};
    }
    a.speed = length(a.anim.velocity);
    if (!a.anim.airborne) a.anim.pos.y = ground_.height(a.anim.pos.x, a.anim.pos.z, a.anim.pos.y);
    a.anim.vertVel = 0;
    return true;
}

void WorldSim::finishAbility(Actor& a) { a.ability = {}; }

void WorldSim::breakAbility(Actor& a, int by) {
    const int slot = a.ability.slot;
    const SkillDef& sk = classDef(a.cls).skills[size_t(slot)];
    abandonSkill(a);
    a.cooldown[size_t(slot)] = sk.cooldown * BROKEN_COOLDOWN_SHARE;
    a.anim.airborne = false;
    startAction(a, Action::Hit);
    events_.push_back({CombatEvent::AbilityBroken, by, a.id, 0, a.anim.pos + Vec3{0, 1.9f, 0}, slot});
}

void WorldSim::deployZone(Actor& a, const SkillDef& sk) {
    if (predicting_ || sk.zone.kind == ZoneKind::None) return;
    std::erase_if(zones_, [&](const AbilityZone& z) { return z.owner == a.id && z.ability == sk.id; });
    AbilityZone z;
    z.serial = nextZone_++;
    z.kind = sk.zone.kind;
    z.ability = sk.id;
    z.owner = a.id;
    z.slot = a.ability.slot;
    z.instance = a.instance;
    z.yaw = a.anim.yaw;
    z.pos = sk.zone.atStart ? a.ability.origin : a.anim.pos;
    if (sk.zone.ahead > 0) {
        const Vec2 ahead = flat(a.anim.pos) + headingOf(a.anim.yaw) * sk.zone.ahead;
        if (walkable(a, ahead.x, ahead.y)) z.pos = {ahead.x, ground_.height(ahead.x, ahead.y, a.anim.pos.y), ahead.y};
    }
    zones_.push_back(z);
}

void WorldSim::updateZones(float dt) {
    for (AbilityZone& z : zones_) {
        Actor* owner = find(z.owner);
        const ZoneDef& def = abilityDef(z.ability).zone;
        if (!owner || !owner->alive() || owner->instance != z.instance) {
            z.time = def.life;
            continue;
        }
        z.time += dt;
        z.sinceTick += dt;
        if (def.follows) z.pos = owner->anim.pos;
        while (z.sinceTick >= def.tick) {
            z.sinceTick -= def.tick;
            z.mark = 0;
            if (z.kind == ZoneKind::Drone) {
                float nearest = def.radius;
                for (const Actor& o : actors_) {
                    const float distance = length(flat(o.anim.pos) - flat(z.pos));
                    if (hostileTo(*owner, o) && distance < nearest) nearest = distance, z.mark = o.id;
                }
            }
            tickZone(z, *owner, abilityDef(z.ability));
        }
    }
    std::erase_if(zones_, [](const AbilityZone& z) { return z.time >= abilityDef(z.ability).zone.life; });
}

void WorldSim::tickZone(const AbilityZone& z, Actor& owner, const SkillDef& sk) {
    const ZoneDef& def = sk.zone;
    if (z.kind == ZoneKind::Drone) {
        const Actor* target = z.mark ? find(z.mark) : nullptr;
        if (!target) return;
        Projectile pr;
        pr.owner = owner.id;
        pr.from = owner.faction;
        pr.skill = z.slot;
        pr.dir = unit(flat(target->anim.pos) - flat(z.pos), headingOf(z.yaw));
        pr.pos = z.pos + Vec3{pr.dir.x * 0.4f, DRONE_MUZZLE_HEIGHT, pr.dir.y * 0.4f};
        pr.left = def.radius;
        pr.speed = sk.projectileSpeed;
        pr.damage = def.damage * outgoing(owner);
        projectiles_.push_back(pr);
        events_.push_back({CombatEvent::ZoneTick, owner.id, target->id, def.damage, pr.pos, z.slot});
        return;
    }
    for (Actor& o : actors_) {
        if (length(flat(o.anim.pos) - flat(z.pos)) > def.radius + REACH_OF_BODY * o.anim.scale) continue;
        if (partyAlly(owner, o) && o.alive()) {
            if (def.heal > 0 && o.hp < o.maxHp) heal(owner, o, def.heal);
            if (def.guard > 0) guardActor(o, def.guard, def.tick + ZONE_GUARD_OVERLAP);
        } else if (hostileTo(owner, o) && def.damage > 0) {
            damageFrom(owner.id, z.pos, o, def.damage * outgoing(owner), 1.0f, false);
            applyControl(owner.id, o, 0, def.slow, def.tick + ZONE_GUARD_OVERLAP, 0, {});
        }
    }
}

}  // namespace game
