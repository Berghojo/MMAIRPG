// The charged field of the air strike: every blow of the party inside leaps on as lightning, its fence stuns whoever
// crosses it, and a second press draws it together with everybody inside before the thunder falls.
#include <algorithm>
#include <cmath>

#include "game/sim/world_sim.hpp"

namespace game {
using namespace mm;

namespace {
constexpr float COLLAPSE_SECONDS = 0.85f, COLLAPSED_TO = 1.3f, SETTLES = 1.5f;
constexpr float FENCE_HALF = 0.45f, SPARK_PAUSE = 0.12f, LINGERS = 0.25f;
constexpr float WEAKEST_THUNDER = 0.5f, STRONGEST_THUNDER = 1.5f;

Vec2 flat(Vec3 p) { return {p.x, p.z}; }
float girthOf(const Actor& o) { return std::max(ACTOR_RADIUS * o.anim.scale, colossalGirth(o)); }
bool light(const Actor& o) { return o.kind != EnemyKind::Boss && o.kind != EnemyKind::Brute && colossalGirth(o) <= 0; }
bool hostileTo(const Actor& a, const Actor& o) { return o.faction != a.faction && o.reachable() && o.instance == a.instance; }
}  // namespace

float chargedReach(const AbilityZone& zone) {
    const float full = zoneDef(abilityDef(zone.ability, zone.build), zone.part).radius;
    if (zone.collapse < 0) return full;
    const float t = std::clamp(zone.collapse / COLLAPSE_SECONDS, 0.0f, 1.0f);
    return full + (COLLAPSED_TO - full) * t * t;
}

/** Any blow by a party member that stands in a charged field, struck at `at`; a flurry leaps on a few times a second, not with every cut. */
void WorldSim::chargedStrike(Actor& attacker, Vec3 stands, const Actor& struck) {
    if (predicting_ || attacker.faction != Faction::Player || attacker.slot < 0 || attacker.fx.sparkPause > 0) return;
    for (const AbilityZone& z : zones_) {
        if (z.kind != ZoneKind::Charged || z.collapse >= 0 || z.instance != attacker.instance || length(flat(stands) - flat(z.pos)) > chargedReach(z)) continue;
        Actor* owner = find(z.owner);
        if (!owner || !owner->alive()) continue;
        attacker.fx.sparkPause = SPARK_PAUSE;
        const Vec2 way = flat(struck.anim.pos) - flat(stands);
        const EvolvedMoment moment{abilityDef(z.ability, z.build), z.slot, struck.anim.pos, way * (1.0f / std::max(length(way), 0.01f)), struck.id, 0, 1};
        return raise(*owner, TriggerEvent::ZoneStrike, moment);
    }
}

/** The small bombs a drone calls in carry the current of the charged field with them, wherever they fall. */
void WorldSim::sparkFromBomb(Actor& owner, const SkillDef& sk, int slot, Vec3 at, const Actor& struck) {
    if (predicting_ || owner.fx.sparkPause > 0) return;
    const Vec2 way = flat(struck.anim.pos) - flat(at);
    owner.fx.sparkPause = SPARK_PAUSE;
    raise(owner, TriggerEvent::ZoneStrike, {sk, slot, struck.anim.pos, way * (1.0f / std::max(length(way), 0.01f)), struck.id, 0, 1});
}

void WorldSim::shockAtFence(const AbilityZone& z, const Actor& owner, const SkillDef& sk) {
    if (sk.fenceStun <= 0) return;
    const float reach = chargedReach(z);
    for (Actor& o : actors_) {
        if (!hostileTo(owner, o) || o.fx.fencePause > 0 || std::abs(length(flat(o.anim.pos) - flat(z.pos)) - reach) > FENCE_HALF + girthOf(o)) continue;
        o.fx.fencePause = 2.0f * sk.fenceStun;
        applyControl(owner.id, o, sk.fenceStun, 0, 0, 0, {});
        CombatEvent e{CombatEvent::FenceShock, owner.id, o.id, sk.fenceStun, o.anim.pos, z.slot};
        e.ability = z.ability, e.build = z.build;
        events_.push_back(e);
        damageFrom(owner.id, z.pos, o, sk.fenceDamage * outgoing(owner), 1.0f, false);
    }
}

void WorldSim::tendChargedField(AbilityZone& z, Actor& owner, const SkillDef& sk, const ZoneDef& def, float dt) {
    if (z.collapse < 0) {
        const float reach = chargedReach(z);
        for (Actor& a : actors_)
            if (a.alive() && a.faction == owner.faction && a.slot >= 0 && a.instance == z.instance && length(flat(a.anim.pos) - flat(z.pos)) <= reach) a.fx.sparkTime = LINGERS;
        return shockAtFence(z, owner, sk);
    }
    const float before = chargedReach(z);
    z.collapse += dt;
    const float now = chargedReach(z);
    for (Actor& o : actors_) {
        if (!hostileTo(owner, o) || !light(o)) continue;
        const Vec2 out = flat(o.anim.pos) - flat(z.pos);
        const float way = length(out);
        if (way > before + FENCE_HALF + girthOf(o)) continue;
        o.fx.stunTime = std::max(o.fx.stunTime, LINGERS);
        o.fx.fencePause = LINGERS;
        if (way <= now) continue;
        const Vec2 to = flat(z.pos) + out * (now / way);
        if (walkable(o, to.x, to.y)) o.anim.pos = {to.x, ground_.height(to.x, to.y, o.anim.pos.y), to.y};
    }
    if (z.collapse < COLLAPSE_SECONDS) return;
    z.time = def.life;
    raise(owner, TriggerEvent::FieldCollapsed, {sk, z.slot, z.pos, {std::sin(z.yaw), std::cos(z.yaw)}, 0, 0, z.power});
}

const AbilityZone* WorldSim::fieldToCollapse(const Actor& a, int slot) const {
    if (slot < 0 || slot >= SKILL_SLOTS || !a.alive()) return nullptr;
    const auto found = std::find_if(zones_.begin(), zones_.end(), [&](const AbilityZone& z) {
        return z.kind == ZoneKind::Charged && z.owner == a.id && z.slot == slot && z.collapse < 0 && z.time > SETTLES && abilityDef(z.ability, z.build).collapses > 0;
    });
    return found == zones_.end() ? nullptr : &*found;
}

/** The thunder is the mightier the more of the field's time it takes. */
bool WorldSim::collapseField(const Actor& a, int slot) {
    const AbilityZone* field = fieldToCollapse(a, slot);
    if (!field) return false;
    AbilityZone& z = *std::find_if(zones_.begin(), zones_.end(), [&](const AbilityZone& o) { return &o == field; });
    const float life = zoneDef(abilityDef(z.ability, z.build), z.part).life, left = std::clamp(1.0f - z.time / life, 0.0f, 1.0f);
    z.power = WEAKEST_THUNDER + (STRONGEST_THUNDER - WEAKEST_THUNDER) * left;
    z.time = std::min(z.time, life - COLLAPSE_SECONDS - LINGERS);
    z.collapse = 0;
    CombatEvent e{CombatEvent::FieldCollapse, a.id, 0, z.power, z.pos, slot};
    e.ability = z.ability, e.build = z.build;
    events_.push_back(e);
    return true;
}

}  // namespace game
