// The winch of the grappling hook: a taut rope between two places that party members ride along in both directions.
#include <algorithm>
#include <cmath>

#include "game/sim/world_sim.hpp"

namespace game {
using namespace mm;

namespace {
constexpr float GRAB_REACH = 2.4f, GRAB_HEIGHT = 1.6f, SHORTEST_ROPE = 3.0f;
constexpr float BESIDE_WINCH = 0.9f, STEPS_ONTO_ROPE = 0.2f, POSE_AT = 0.47f, FASTEST_GAIT = 11.0f;

Vec2 flat(Vec3 p) { return {p.x, p.z}; }
float span(const AbilityZone& rope) { return length(rope.far - rope.pos); }
bool within(const Actor& a, Vec3 end) { return length(flat(a.anim.pos) - flat(end)) <= GRAB_REACH && std::abs(a.anim.pos.y - end.y) <= GRAB_HEIGHT; }
bool nearerToFar(const Actor& a, const AbilityZone& rope) { return length(a.anim.pos - rope.far) < length(a.anim.pos - rope.pos); }

void charge(Actor& a, const SkillDef& sk) {
    if (sk.surgeTime <= 0) return;
    SkillEffects& fx = a.fx;
    fx.surgeTime = sk.surgeTime, fx.surgeCrit = sk.surgeCrit, fx.surgeCritDamage = sk.surgeCritDamage, fx.surgeTempo = sk.surgeTempo;
    if (sk.surgeHaste <= 0) return;
    fx.haste = fx.hasteTime > 0 ? std::max(fx.haste, sk.surgeHaste) : sk.surgeHaste;
    fx.hasteTime = std::max(fx.hasteTime, sk.surgeTime);
}
}  // namespace

Vec3 alongRope(Vec3 from, Vec3 to, float share) {
    constexpr float SWING = 0.6f;
    const float rise = to.y >= from.y ? std::sin(0.5f * PI * std::min(1.0f, share * 1.5f)) : share * share;
    return {from.x + (to.x - from.x) * share, from.y + (to.y - from.y) * rise + std::sin(PI * share) * SWING, from.z + (to.z - from.z) * share};
}

/** The far end hangs on the hero until the hook has done its work; from then on the rope holds by itself. */
void WorldSim::stretchRope(AbilityZone& z, const Actor& owner) {
    if (z.settled) return;
    const SkillDef* running = owner.ability.slot == z.slot ? runningAbility(owner) : nullptr;
    if (running) z.far = owner.ability.reeling ? owner.ability.hook : owner.anim.pos, z.hangs = owner.ability.hangs;
    if (const Vec2 way = flat(z.far) - flat(z.pos); length(way) > 0.5f) z.yaw = std::atan2(way.x, way.y);
    if (running && owner.ability.time <= running->motion.end) return;
    z.settled = true;
    if (!z.hangs) z.far.y = ground_.height(z.far.x, z.far.z, z.far.y);
    if (span(z) < SHORTEST_ROPE) z.time = zoneDef(abilityDef(z.ability, z.build), z.part).life;
}

const AbilityZone* WorldSim::ropeInReach(const Actor& a) const {
    if (!a.alive() || a.slot < 0 || a.faction != Faction::Player || a.anim.airborne || a.anim.diving || a.ride.active() || a.ropePause > 0) return nullptr;
    const AbilityZone* nearest = nullptr;
    float closest = 0;
    for (const AbilityZone& z : zones_) {
        if (z.kind != ZoneKind::Winch || !z.settled || z.instance != a.instance || span(z) < SHORTEST_ROPE || (!within(a, z.pos) && !within(a, z.far))) continue;
        const float way = std::min(length(a.anim.pos - z.pos), length(a.anim.pos - z.far));
        if (!nearest || way < closest) nearest = &z, closest = way;
    }
    return nearest;
}

void WorldSim::boardRope(Actor& a, const AbilityZone& rope) {
    const SkillDef& sk = abilityDef(rope.ability, rope.build);
    const Vec2 way = flat(rope.far) - flat(rope.pos);
    const Vec2 beside = flat(rope.pos) + way * (BESIDE_WINCH / std::max(length(way), BESIDE_WINCH));
    RopeRide ride;
    ride.zone = rope.serial, ride.owner = rope.owner, ride.slot = rope.slot, ride.ability = rope.ability, ride.build = rope.build;
    ride.winch = walkable(a, beside.x, beside.y) ? Vec3{beside.x, ground_.height(beside.x, beside.y, rope.pos.y), beside.y} : rope.pos;
    ride.far = rope.far, ride.hangs = rope.hangs;
    ride.back = nearerToFar(a, rope);
    ride.boarded = a.anim.pos;
    ride.speed = sk.rideSpeed;
    finishAbility(a);
    a.ride = ride;
    a.combo = 0;
    a.queuedAttack = false;
    a.queuedSkill = -1, a.queuedSkillTimer = 0;
    charge(a, sk);
    CombatEvent e{CombatEvent::RopeRide, a.id, 0, sk.rideSpeed, a.anim.pos, rope.slot};
    e.ability = rope.ability, e.build = rope.build;
    events_.push_back(e);
}

void WorldSim::leaveRope(Actor& a) {
    if (a.ride.speed > 0) a.ropePause = abilityDef(a.ride.ability, a.ride.build).rideRest;
    a.ride = {};
    if (a.anim.action == Action::Skill && !a.ability.active()) a.anim.action = Action::None, a.anim.actionTime = 0;
}

/** Carries a rider on; false once nobody hangs on the rope any more. A dodge, a stun or a shove lets go early. */
bool WorldSim::rideRope(Actor& a, const PlayerInput& in, float dt) {
    if (!a.ride.active()) return false;
    CharacterState& s = a.anim;
    if (in.dodge || a.fx.stunTime > 0 || a.stunned > 0 || heldInIce(a) || a.dashTime > 0) {
        leaveRope(a);
        s.airborne = true, s.vertVel = 0;
        return false;
    }
    if (castsOnRope(a) && !castOnRope(a, in, dt)) return true;
    RopeRide& r = a.ride;
    const bool casting = a.ability.active();
    if (r.hung > 0) {
        constexpr float SWAY = 0.16f;
        r.hung -= dt;
        s.velocity = {}, s.airborne = true, s.vertVel = 0;
        a.speed = 0;
        a.steamBoosting = a.flare = s.boosting = false;
        s.pos = r.far + Vec3{SWAY * std::sin(2.1f * r.hung), 0.6f * SWAY * std::sin(3.3f * r.hung), SWAY * std::cos(1.7f * r.hung)};
        if (!casting) {
            if (length(in.aim) > 0.1f) s.yaw += std::remainder(std::atan2(in.aim.x, in.aim.y) - s.yaw, 2 * PI) * (1.0f - std::exp(-dt * 10.0f));
            s.action = Action::Skill, s.actionTime = POSE_AT, s.ability = r.ability, s.build = r.build, s.abilitySide = 1;
        }
        if (in.jump || (r.hung <= 0 && !casting)) {
            leaveRope(a);
            return false;
        }
        r.hung = std::max(r.hung, 0.001f);
        return true;
    }
    const Vec3 from = r.back ? r.far : r.winch, to = r.back ? r.winch : r.far;
    r.share = std::min(1.0f, r.share + r.speed * dt / std::max(length(to - from), 0.1f));
    const auto place = [&](float share) { return alongRope(r.winch, r.far, r.back ? 1.0f - share : share); };
    const Vec2 way = flat(to) - flat(from), ahead = way * (1.0f / std::max(length(way), 0.01f));
    s.pos = place(r.share) + (r.boarded - from) * std::max(0.0f, 1.0f - r.share / STEPS_ONTO_ROPE);
    s.pos.y = std::max(s.pos.y, ground_.height(s.pos.x, s.pos.z, s.pos.y));
    s.velocity = ahead * std::min(r.speed, FASTEST_GAIT);
    s.airborne = true, s.vertVel = 0;
    if (!casting) {
        s.yaw = std::atan2(ahead.x, ahead.y);
        s.action = Action::Skill, s.actionTime = POSE_AT;
        s.ability = r.ability, s.build = r.build, s.abilitySide = 1;
    }
    a.steamBoosting = a.flare = s.boosting = false;
    a.speed = length(s.velocity);
    a.momentum = s.momentum = 1.0f;
    if (r.share < 1.0f) return true;
    const RopeRide done = r;
    const SkillDef& sk = abilityDef(done.ability, done.build);
    s.airborne = done.hangs && !done.back;
    s.pos = to;
    s.velocity = {};
    a.speed = 0;
    charge(a, sk);
    if (s.airborne && sk.dangles > 0) a.ride.hung = sk.dangles, a.ride.share = 1;
    else leaveRope(a), a.ability.aloft = a.ability.aloft && s.airborne;
    const Vec3 arrived = s.pos;
    const int rider = a.id;
    if (Actor* owner = find(done.owner)) raise(*owner, TriggerEvent::RideEnd, {sk, done.slot, arrived, ahead, rider, 0, 1});
    return true;
}

/** Bots take the rope when it brings them much closer to where they want to be, and never by accident. */
void WorldSim::considerRope(const Actor& a, PlayerInput& in) const {
    constexpr float WORTH_IT = 5.0f;
    const AbilityZone* rope = ropeInReach(a);
    if (!rope || rope->hangs) return;
    const bool closeUp = a.cls == ClassId::Bollwerk || a.cls == ClassId::Klinge;
    const Actor* goal = closeUp && a.target ? find(a.target) : nullptr;
    if (!goal || !goal->alive()) goal = &actors_[0];
    const Vec3 other = nearerToFar(a, *rope) ? rope->pos : rope->far;
    in.jump = goal->id != a.id && length(goal->anim.pos - other) + WORTH_IT < length(goal->anim.pos - a.anim.pos);
}

}  // namespace game
