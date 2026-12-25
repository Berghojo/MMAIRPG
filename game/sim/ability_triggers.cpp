#include <algorithm>
#include <cmath>
#include <utility>

#include "game/sim/ability_movement.hpp"
#include "game/sim/world_sim.hpp"

namespace game {
using namespace mm;

namespace {
constexpr float WARD_PAUSE = 0.5f;
constexpr float POINT_BLANK = 0.5f;
constexpr float SHIELD_SECONDS = 6.0f;
constexpr float VOLLEY_RANGE = 12.0f;
constexpr float SHOT_HEIGHT = 1.2f;
constexpr float NODE_HEIGHT = 1.5f;
constexpr float INSIDE_A_BODY = 1.0f;
constexpr float LARGEST_SHIELD_SHARE = 0.5f;
constexpr float NODE_REACH = 18.0f;
constexpr float PULL_STOPS_AT = 0.9f;
constexpr float CHAIN_LOSS = 0.85f;
constexpr float HOMING_REACH = 14.0f;
constexpr float HOMING_CONE = 1.1f;
constexpr size_t MOST_PROJECTILES_PER_OWNER = 96;

Vec2 flat(Vec3 p) { return {p.x, p.z}; }
bool hostileTo(const Actor& a, const Actor& o) { return o.faction != a.faction && o.reachable() && o.instance == a.instance; }
bool partyAlly(const Actor& a, const Actor& o) { return o.faction == a.faction && (o.slot >= 0 || o.id == a.id) && o.instance == a.instance; }
bool isNode(ZoneKind kind) { return kind == ZoneKind::Drone || kind == ZoneKind::Scout || kind == ZoneKind::Relay; }
}  // namespace

Actor* WorldSim::nearestEnemy(const Actor& owner, Vec3 pos, float reach, int except) {
    Actor* nearest = nullptr;
    for (Actor& o : actors_) {
        const float distance = length(flat(o.anim.pos) - flat(pos));
        if (o.id != except && hostileTo(owner, o) && distance < reach) nearest = &o, reach = distance;
    }
    return nearest;
}

const AbilityZone* WorldSim::nodeNear(const Actor& owner, Vec3 pos, float reach) const {
    const AbilityZone* nearest = nullptr;
    for (const AbilityZone& z : zones_) {
        const float distance = length(flat(z.pos) - flat(pos));
        if (z.owner == owner.id && isNode(z.kind) && z.instance == owner.instance && distance < reach) nearest = &z, reach = distance;
    }
    return nearest;
}

void WorldSim::raise(Actor& owner, TriggerEvent on, const EvolvedMoment& moment) {
    if (predicting_) return;
    for (int k = 0; k < moment.def.triggerCount; ++k)
        if (moment.def.triggers[size_t(k)].on == on) runTrigger(owner, moment, k, true);
}

void WorldSim::raiseTravel(Actor& owner, const SkillDef& sk, Vec3 from, float before, float after) {
    if (predicting_ || after <= before) return;
    for (int k = 0; k < sk.triggerCount; ++k) {
        const AbilityTrigger& t = sk.triggers[size_t(k)];
        if (t.on != TriggerEvent::Travel) continue;
        for (float mark = (std::floor(before / t.every) + 1) * t.every; mark <= after; mark += t.every) {
            const Vec3 at = from + (owner.anim.pos - from) * ((mark - before) / (after - before));
            runTrigger(owner, {sk, owner.ability.slot, at, owner.ability.direction, 0, 0, 1}, k, true);
        }
    }
}

void WorldSim::raiseWarded(Actor& target, int attacker) {
    if (target.faction != Faction::Player || target.slot < 0 || target.fx.wardPause > 0) return;
    const bool evaded = target.ability.active() && evading(target);
    const int slot = evaded ? target.ability.slot : target.fx.wardSlot;
    if (slot < 0) return;
    const SkillDef& sk = abilityDef(classDef(target.cls).skills[size_t(slot)].id, evaded ? target.ability.build : target.fx.wardBuild);
    const Actor* from = find(attacker);
    const Vec2 facing{std::sin(target.anim.yaw), std::cos(target.anim.yaw)};
    target.fx.wardPause = WARD_PAUSE;
    if (!evaded) target.breath = std::min(MAX_BREATH, target.breath + std::exchange(target.fx.wardBreath, 0));
    raise(target, TriggerEvent::Warded, {sk, slot, target.anim.pos, from ? unitOr(flat(from->anim.pos) - flat(target.anim.pos), facing) : facing, attacker, 0, 1});
}

void WorldSim::runTrigger(Actor& owner, const EvolvedMoment& m, int index, bool announce) {
    if (predicting_ || index < 0) return;
    const AbilityTrigger& t = m.def.triggers[size_t(index)];
    if (m.generation > t.depth) return;
    uint8_t& fired = owner.triggered[size_t(m.slot)][size_t(index)];
    if (t.limit > 0 && fired >= t.limit) return;
    if (fired < UINT8_MAX) ++fired;
    if (announce) {
        CombatEvent e{CombatEvent::Evolved, owner.id, m.subject, t.damage, m.where, m.slot, AttackStyle::Sword, uint8_t(index), m.def.build};
        e.from = owner.anim.pos;
        events_.push_back(e);
    }
    switch (t.effect) {
        case TriggerEffect::Burst:
            for (Actor& o : actors_) {
                const Vec2 way = flat(o.anim.pos) - flat(m.where);
                if (!hostileTo(owner, o) || length(way) > t.radius + std::max(ACTOR_RADIUS * o.anim.scale, colossalGirth(o))) continue;
                if (t.angle > 0 && length(way) > POINT_BLANK && std::acos(std::clamp(dot(way, m.direction) / length(way), -1.0f, 1.0f)) > t.angle) continue;
                evolvedHit(owner, o, m, t);
            }
            break;
        case TriggerEffect::Volley: evolvedVolley(owner, m, t); break;
        case TriggerEffect::Chain: evolvedChain(owner, m, t, index); break;
        case TriggerEffect::Mend:
        case TriggerEffect::Shield:
        case TriggerEffect::Guard:
        case TriggerEffect::Haste:
        case TriggerEffect::Empower: evolvedSupport(owner, m, t); break;
        case TriggerEffect::Pull:
            for (Actor& o : actors_) {
                const Vec2 inward = flat(m.where) - flat(o.anim.pos);
                const float distance = length(inward);
                if (!hostileTo(owner, o) || distance > t.radius + std::max(ACTOR_RADIUS * o.anim.scale, colossalGirth(o))) continue;
                applyControl(owner.id, o, t.stun, t.slow, t.slowTime, std::min(t.amount, std::max(0.0f, distance - PULL_STOPS_AT)), inward);
            }
            break;
        case TriggerEffect::Zone: {
            const ZoneDef& zone = m.def.zones[size_t(t.zone)];
            const Vec3 at = zone.atStart && owner.ability.active() ? owner.ability.origin : m.where;
            placeZone(owner, m.def, m.slot, t.zone + 1, {at.x, ground_.height(at.x, at.z, at.y), at.z}, std::atan2(m.direction.x, m.direction.y), bornZones_);
            break;
        }
        case TriggerEffect::Echo: repeatThroughNodes(owner, m, t); break;
        case TriggerEffect::Refund:
            owner.cooldown[size_t(m.slot)] = std::max(0.0f, owner.cooldown[size_t(m.slot)] - t.seconds);
            break;
        case TriggerEffect::Quicken:
            for (int slot = 0; slot < SKILL_SLOTS; ++slot)
                if (slot != m.slot) owner.cooldown[size_t(slot)] = std::max(0.0f, owner.cooldown[size_t(slot)] - t.seconds);
            break;
        case TriggerEffect::Strike: answeringStrike(owner, m); break;
        case TriggerEffect::Advance:
            if (owner.ability.slot == m.slot) owner.ability.answer = m.direction, owner.ability.answerLeft = t.amount;
            break;
    }
}

void WorldSim::answeringStrike(Actor& owner, const EvolvedMoment& m) {
    owner.anim.yaw = std::atan2(m.direction.x, m.direction.y);
    strike(owner, m.def, m.slot, m.def.radius, m.def.halfAngle, m.share);
}

void WorldSim::grantShield(Actor& o, float amount, float seconds) {
    o.fx.shield = std::max(o.fx.shield, std::min(o.fx.shield + amount, o.maxHp * LARGEST_SHIELD_SHARE));
    o.fx.shieldTime = std::max(o.fx.shieldTime, seconds);
}

void WorldSim::evolvedHit(Actor& owner, Actor& victim, const EvolvedMoment& m, const AbilityTrigger& t) {
    const float amount = t.damage * outgoing(owner) * m.share;
    damageFrom(owner.id, m.where, victim, amount, m.def.threat, false);
    if (!victim.alive()) {
        raise(owner, TriggerEvent::Kill, {m.def, m.slot, victim.anim.pos, m.direction, victim.id, m.generation + 1, m.share});
        return;
    }
    if (t.stun <= 0 && t.slow <= 0 && t.knockback <= 0) return;
    applyControl(owner.id, victim, t.stun, t.slow, t.slowTime, t.knockback, unitOr(flat(victim.anim.pos) - flat(m.where), m.direction));
}

void WorldSim::evolvedVolley(Actor& owner, const EvolvedMoment& m, const AbilityTrigger& t) {
    const auto mine = [&](const Projectile& p) { return p.owner == owner.id; };
    const size_t flying = size_t(std::count_if(projectiles_.begin(), projectiles_.end(), mine) + std::count_if(bornProjectiles_.begin(), bornProjectiles_.end(), mine));
    const bool ring = t.angle <= 0;
    const Actor* subject = m.subject ? find(m.subject) : nullptr;
    const bool startsInside = subject && length(flat(subject->anim.pos) - flat(m.where)) < INSIDE_A_BODY * subject->anim.scale;
    for (int k = 0; k < t.count && flying + size_t(k) < MOST_PROJECTILES_PER_OWNER; ++k) {
        const float turn = ring ? 2 * PI * float(k) / float(t.count) : t.angle * (float(k) - 0.5f * float(t.count - 1));
        Projectile pr = abilityShot(owner, m.def, m.slot, rotateOnGround(m.direction, turn), t.damage * outgoing(owner) * m.share);
        pr.pos = {m.where.x, std::max(m.where.y, ground_.height(m.where.x, m.where.z, m.where.y) + SHOT_HEIGHT), m.where.z};
        pr.left = t.radius > 0 ? t.radius : VOLLEY_RANGE;
        pr.generation = m.generation + 1;
        pr.rebounds = 0;
        if (startsInside) pr.hits.push_back(m.subject);
        bornProjectiles_.push_back(pr);
    }
}

void WorldSim::evolvedChain(Actor& owner, const EvolvedMoment& m, const AbilityTrigger& t, int trigger) {
    std::vector<int> struck;
    if (m.subject) struck.push_back(m.subject);
    Vec3 from = m.where;
    float share = m.share;
    for (int jump = 0; jump < t.count; ++jump) {
        Actor* next = nullptr;
        float nearest = t.radius;
        for (Actor& o : actors_) {
            const float distance = length(flat(o.anim.pos) - flat(from));
            if (!hostileTo(owner, o) || distance >= nearest || std::find(struck.begin(), struck.end(), o.id) != struck.end()) continue;
            next = &o, nearest = distance;
        }
        if (!next && jump == 0 && m.subject)
            if (Actor* alone = find(m.subject); alone && hostileTo(owner, *alone)) next = alone;
        if (!next) return;
        const Vec3 at = next->anim.pos + Vec3{0, SHOT_HEIGHT * next->anim.scale, 0};
        CombatEvent e{CombatEvent::Evolved, owner.id, next->id, t.damage, at, m.slot, AttackStyle::Sword, uint8_t(trigger), m.def.build};
        e.from = {from.x, std::max(from.y, at.y), from.z};
        events_.push_back(e);
        struck.push_back(next->id);
        from = next->anim.pos;
        evolvedHit(owner, *next, {m.def, m.slot, e.from, m.direction, next->id, m.generation, share}, t);
        share *= CHAIN_LOSS;
    }
}

void WorldSim::evolvedSupport(Actor& owner, const EvolvedMoment& m, const AbilityTrigger& t) {
    std::vector<Actor*> reached;
    const Actor* subject = m.subject ? find(m.subject) : nullptr;
    const bool single = t.radius <= 0;
    const int only = subject && partyAlly(owner, *subject) ? subject->id : owner.id;
    for (Actor& o : actors_) {
        if (!partyAlly(owner, o) || !o.alive()) continue;
        if (single ? o.id == only : length(flat(o.anim.pos) - flat(m.where)) <= t.radius) reached.push_back(&o);
    }
    const bool mostWounded = t.effect == TriggerEffect::Mend && t.count > 1;
    if (mostWounded) {
        std::stable_sort(reached.begin(), reached.end(), [](const Actor* a, const Actor* b) { return a->hp / a->maxHp < b->hp / b->maxHp; });
        if (reached.size() > size_t(t.count)) reached.resize(size_t(t.count));
    }
    for (Actor* o : reached) {
        SkillEffects& fx = o->fx;
        switch (t.effect) {
            case TriggerEffect::Mend: heal(owner, *o, t.heal * m.share * healingOf(owner)); break;
            case TriggerEffect::Shield: grantShield(*o, t.amount, t.seconds > 0 ? t.seconds : SHIELD_SECONDS); break;
            case TriggerEffect::Guard: guardActor(*o, t.amount, t.seconds); break;
            case TriggerEffect::Haste: fx.haste = fx.hasteTime > 0 ? std::max(fx.haste, t.amount) : t.amount, fx.hasteTime = std::max(fx.hasteTime, t.seconds); break;
            case TriggerEffect::Empower: fx.power = fx.powerTime > 0 ? std::max(fx.power, t.amount) : t.amount, fx.powerTime = std::max(fx.powerTime, t.seconds); break;
            default: break;
        }
    }
}

void WorldSim::repeatThroughNodes(Actor& owner, const EvolvedMoment& m, const AbilityTrigger& t) {
    int repeated = 0;
    for (const AbilityZone& z : zones_) {
        if (z.owner != owner.id || !isNode(z.kind) || z.instance != owner.instance || repeated >= t.count) continue;
        const Actor* aimed = m.subject ? find(m.subject) : nullptr;
        if (!aimed || !hostileTo(owner, *aimed)) aimed = nearestEnemy(owner, z.pos, NODE_REACH, 0);
        const Vec2 direction = aimed ? unitOr(flat(aimed->anim.pos) - flat(z.pos), m.direction) : m.direction;
        Projectile pr = abilityShot(owner, m.def, m.slot, direction, m.def.damage * outgoing(owner) * m.def.echoShare * m.share);
        pr.pos = {z.pos.x + direction.x * 0.4f, z.pos.y + NODE_HEIGHT, z.pos.z + direction.y * 0.4f};
        pr.share = m.def.echoShare * m.share;
        pr.generation = m.generation + 1;
        pr.rebounds = 0;
        pr.climb = 0;
        if (aimed) aimFromAbove(pr, *aimed);
        bornProjectiles_.push_back(pr);
        events_.push_back({CombatEvent::ZoneTick, owner.id, 0, 0, pr.pos, m.slot});
        ++repeated;
    }
}

void WorldSim::rebound(Actor& owner, const Projectile& shot, const SkillDef& sk, int hit) {
    const AbilityZone* node = nodeNear(owner, shot.pos, NODE_REACH);
    if (!node || shot.generation >= DEEPEST_GENERATION) return;
    const Actor* next = nearestEnemy(owner, node->pos, NODE_REACH, hit);
    if (!next) next = nearestEnemy(owner, node->pos, NODE_REACH, 0);
    if (!next) return;
    Projectile pr = shot;
    pr.dir = unitOr(flat(next->anim.pos) - flat(node->pos), shot.dir);
    pr.pos = {node->pos.x + pr.dir.x * 0.4f, node->pos.y + NODE_HEIGHT, node->pos.z + pr.dir.y * 0.4f};
    pr.left = NODE_REACH;
    pr.damage *= sk.echoShare;
    pr.share *= sk.echoShare;
    pr.generation = shot.generation + 1;
    pr.rebounds = shot.rebounds - 1;
    pr.hits.clear();
    aimFromAbove(pr, *next);
    bornProjectiles_.push_back(pr);
    CombatEvent e{CombatEvent::ZoneTick, owner.id, next->id, pr.damage, pr.pos, shot.skill};
    e.from = shot.pos;
    events_.push_back(e);
}

void WorldSim::steerHoming(Projectile& shot, float dt) {
    const Actor* owner = find(shot.owner);
    if (!owner) return;
    const Actor* mark = nullptr;
    float nearest = HOMING_REACH;
    for (const Actor& o : actors_) {
        const Vec2 way = flat(o.anim.pos) - flat(shot.pos);
        const float distance = length(way);
        if (!hostileTo(*owner, o) || distance >= nearest || distance < 1e-3f || std::find(shot.hits.begin(), shot.hits.end(), o.id) != shot.hits.end()) continue;
        if (std::acos(std::clamp(dot(way, shot.dir) / distance, -1.0f, 1.0f)) > HOMING_CONE) continue;
        mark = &o, nearest = distance;
    }
    if (!mark) return;
    const Vec2 way = flat(mark->anim.pos) - flat(shot.pos);
    const float turn = std::remainder(std::atan2(way.x, way.y) - std::atan2(shot.dir.x, shot.dir.y), 2 * PI);
    shot.dir = rotateOnGround(shot.dir, std::clamp(turn, -shot.homing * dt, shot.homing * dt));
}

EvolutionAnswer WorldSim::requestEvolution(const EvolutionRequest& request) {
    if (actors_.empty() || request.cls != actors_[0].cls) return EvolutionAnswer::WrongClass;
    if (actors_[0].ability.active()) return EvolutionAnswer::InCombat;
    const EvolutionAnswer answer = skillPoints().apply(progress_.evolution, request, progress_.level, progress_.coins);
    if (answer == EvolutionAnswer::Granted) adoptEvolution(EvolutionProgress(progress_.evolution));
    return answer;
}

void WorldSim::followServer(const EvolutionProgress& evolution, int level, int coins) {
    progress_.level = level;
    progress_.coins = coins;
    adoptEvolution(evolution);
}

void WorldSim::adoptEvolution(const EvolutionProgress& evolution) {
    progress_.evolution = evolution;
    if (actors_.empty()) return;
    Actor& p = actors_[0];
    for (int slot = 0; slot < SKILL_SLOTS; ++slot) p.evolution[size_t(slot)] = progress_.evolution.of(p.cls, slot);
    p.boosts = progress_.evolution.boosts(p.cls);
}

}  // namespace game
