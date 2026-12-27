// The drones of the grappling hook: one stays at the end of the rope and throws hooks of its own, others close a cage around the place.
#include <algorithm>
#include <cmath>

#include "game/sim/world_sim.hpp"

namespace game {
using namespace mm;

namespace {
Vec2 flat(Vec3 p) { return {p.x, p.z}; }
float girthOf(const Actor& o) { return std::max(ACTOR_RADIUS * o.anim.scale, colossalGirth(o)); }
bool light(const Actor& o) { return o.kind != EnemyKind::Boss && o.kind != EnemyKind::Brute && colossalGirth(o) <= 0; }
bool hostileTo(const Actor& a, const Actor& o) { return o.faction != a.faction && o.reachable() && o.instance == a.instance; }
}  // namespace

bool WorldSim::caged(const Actor& a) const {
    return a.fx.cage != 0 && std::any_of(zones_.begin(), zones_.end(), [&](const AbilityZone& z) { return z.kind == ZoneKind::Cage && z.serial == a.fx.cage; });
}

/** The rope of a drone leaves the hands free, whoever hangs on it. */
bool WorldSim::castsOnRope(const Actor& a) const { return a.ride.active() && abilityDef(a.ride.ability, a.ride.build).dangles > 0; }

/** The hook of the caster's own drone holds without a winch: the body stays below it. */
void WorldSim::hangOn(Actor& a, const SkillDef& sk) {
    RopeRide ride;
    ride.zone = -1, ride.owner = a.id, ride.slot = a.ability.slot, ride.ability = sk.id, ride.build = sk.build;
    ride.winch = a.ability.stageOrigin, ride.far = ride.boarded = a.anim.pos;
    ride.hangs = ride.lone = true;
    for (const AbilityZone& z : zones_)
        if (z.kind == ZoneKind::Winch && z.owner == a.id && z.ability == sk.id && !z.settled) ride.zone = z.serial, ride.lone = false;
    ride.share = 1, ride.hung = sk.dangles;
    a.ride = ride;
}

/** Runs the abilities of a body on the rope; false once one of them has thrown it off. */
bool WorldSim::castOnRope(Actor& a, const PlayerInput& in, float dt) {
    a.wish = {};
    a.aimsDown = in.aimsDown, a.aimRise = in.aimRise;
    a.anim.airborne = true, a.anim.vertVel = 0;
    castQueued(a, in, dt);
    if (!a.ride.active()) return false;
    if (!a.ability.active()) return true;
    a.ability.aloft = true;
    steerCharge(a, in, dt);
    advanceAbility(a, dt);
    if (a.anim.vertVel > 0) leaveRope(a);
    updateCombat(a, dt);
    return a.ride.active();
}

/** Throws a hook every `tick` seconds; a moment later, when the catch has arrived, the ability answers as if its owner had. */
void WorldSim::tendHauler(AbilityZone& z, Actor& owner, const SkillDef& sk, const ZoneDef& def) {
    constexpr float HOME = 2.4f, LANDS_AT = 1.3f, ARRIVES = 0.4f, LOOKS_AGAIN = 0.25f, HELD = 0.5f, SHARE = 0.5f, OTHER_LEVEL = 14.0f;
    const float dt = z.time - z.walked;
    z.walked = z.time;
    const Vec2 home = flat(z.pos);
    if (z.primed > 0 && (z.primed -= dt) <= 0) raise(owner, TriggerEvent::StageEnd, {sk, z.slot, {z.pos.x, ground_.height(z.pos.x, z.pos.z, z.pos.y), z.pos.z}, {std::sin(z.yaw), std::cos(z.yaw)}, 0, 1, SHARE});
    if (z.time < def.fuse) z.sinceTick = def.tick;
    if (z.time < def.fuse || z.sinceTick < def.tick || z.time + ARRIVES >= def.life) return;
    const auto reachable = [&](const Actor& o) { return hostileTo(owner, o) && std::abs(o.anim.pos.y - z.pos.y) <= OTHER_LEVEL && !caged(o); };
    const Actor* mark = nullptr;
    float nearest = def.radius;
    bool pulls = false;
    for (const Actor& o : actors_) {
        const float way = length(flat(o.anim.pos) - home);
        if (!reachable(o) || way <= HOME || way > def.radius || (pulls && !light(o))) continue;
        if (way < nearest || (light(o) && !pulls)) mark = &o, nearest = way, pulls = light(o);
    }
    if (!mark) {
        z.sinceTick = def.tick - LOOKS_AGAIN;
        return;
    }
    z.sinceTick = 0;
    z.primed = ARRIVES;
    const Vec2 out = (flat(mark->anim.pos) - home) * (1.0f / nearest);
    z.yaw = std::atan2(out.x, out.y);
    CombatEvent thrown{CombatEvent::DroneHook, owner.id, mark->id, def.damage, z.pos, z.slot};
    thrown.ability = z.ability, thrown.build = z.build;
    events_.push_back(thrown);
    const int first = mark->id;
    std::vector<int> caught;
    for (const Actor& o : actors_) {
        const Vec2 way = flat(o.anim.pos) - home;
        const float along = dot(way, out);
        const bool inLine = sk.skewers > 0 && along > HOME && along <= def.radius && length(way - out * along) <= sk.skewers + girthOf(o);
        if (o.id == first || (inLine && reachable(o))) caught.push_back(o.id);
    }
    for (const int id : caught) {
        Actor* o = find(id);
        if (!o || !o->alive()) continue;
        const Vec2 inward = home - flat(o->anim.pos);
        const float way = length(inward);
        const Vec2 toDrone = inward * (1.0f / std::max(way, 0.01f));
        o->fx.ropeBy = owner.id, o->fx.ropeTime = ARRIVES;
        applyControl(owner.id, *o, std::max(sk.fenceStun, light(*o) ? HELD : 0.0f), 0, 0, light(*o) ? std::max(0.0f, way - LANDS_AT) : 0.0f, toDrone);
        if (sk.fenceStun > 0) {
            o->fx.fencePause = 2.0f * sk.fenceStun;
            CombatEvent shock{CombatEvent::FenceShock, owner.id, id, sk.fenceStun, o->anim.pos, z.slot};
            shock.ability = z.ability, shock.build = z.build;
            events_.push_back(shock);
        }
        damageFrom(owner.id, z.pos, *o, (def.damage + (sk.fenceStun > 0 ? sk.fenceDamage : 0.0f)) * outgoing(owner), sk.threat, false);
    }
}

/** Light bodies that are inside stay inside and bounce off the bars; those too heavy to hold take more damage in there. */
void WorldSim::tendCage(AbilityZone& z, Actor& owner, const SkillDef& sk, const ZoneDef& def) {
    constexpr float LINGERS = 0.2f, ESCAPED = 2.5f, BOUNCE = 0.7f, DAZED = 0.5f, HIGH = 6.0f;
    z.sinceTick = 0;
    for (Actor& o : actors_) {
        if (!hostileTo(owner, o) || std::abs(o.anim.pos.y - z.pos.y) > HIGH) continue;
        const Vec2 out = flat(o.anim.pos) - flat(z.pos);
        const float way = length(out), room = std::max(0.5f, def.radius - girthOf(o));
        if (!light(o)) {
            if (way <= def.radius + girthOf(o) && def.expose > 0) o.fx.expose = def.expose, o.fx.exposeTime = LINGERS;
            continue;
        }
        if (o.fx.cage != z.serial) {
            if (way <= room) o.fx.cage = z.serial;
            continue;
        }
        if (way > def.radius + ESCAPED) o.fx.cage = 0;
        if (way <= room || o.fx.cage == 0) continue;
        const Vec2 normal = out * (1.0f / way), back = flat(z.pos) + normal * room;
        if (walkable(o, back.x, back.y)) o.anim.pos = {back.x, ground_.height(back.x, back.y, o.anim.pos.y), back.y};
        const float outward = dot(o.dashDir, normal);
        if (o.dashTime <= 0 || outward <= 0) continue;
        o.dashDir = o.dashDir - normal * (2.0f * outward);
        o.dashSpeed *= BOUNCE;
        if (o.fx.hurlTime <= 0) continue;
        const float damage = o.fx.hurlDamage;
        o.fx.hurlTime = 0;
        const Vec3 at = o.anim.pos + Vec3{0, 1.0f, 0};
        events_.push_back({CombatEvent::Crash, owner.id, o.id, damage, at});
        o.fx.stunTime = std::max(o.fx.stunTime, DAZED);
        damageFrom(owner.id, at, o, damage, 1.0f, false);
    }
    shockAtFence(z, owner, sk);
}

}  // namespace game
