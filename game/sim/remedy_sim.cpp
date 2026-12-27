#include <algorithm>
#include <cmath>
#include <iterator>
#include <utility>

#include "game/sim/ability_movement.hpp"
#include "game/sim/world_sim.hpp"

namespace game {
using namespace mm;

namespace {
constexpr float LIFE_FLOWS_WITHIN = 16.0f, SMALLEST_DROP = 0.5f;
constexpr int MOST_FED_AT_ONCE = 3;
constexpr float LIFE_KEPT = 0.15f;
constexpr float WOUND_TORN_FACTOR = 2.0f;
constexpr float OVERFLOW_SHIELD_SECONDS = 6.0f;
constexpr float HALLOWED_SECONDS = 0.8f;
constexpr float STEADFAST_SHARE = 0.5f;
constexpr float BOND_REACH = 30.0f;
constexpr float ZONE_OVERLAP = 0.15f;
constexpr float NANITE_BEAT = 1.0f;
constexpr float MEDIC_SPEED = 8.0f, MEDIC_BESIDE = 1.2f, MEDIC_ZAP_RANGE = 10.0f, MEDIC_HEIGHT = 1.9f;
constexpr float COIL_HEIGHT = 1.5f, COIL_SPAN = 14.0f, COIL_ARC_WIDTH = 0.8f;
constexpr float CHEST = 1.1f;

Vec2 flat(Vec3 p) { return {p.x, p.z}; }
Vec2 headingOf(float yaw) { return {std::sin(yaw), std::cos(yaw)}; }
Vec3 chestOf(const Actor& a) { return a.anim.pos + Vec3{0, CHEST * a.anim.scale, 0}; }
bool hostileTo(const Actor& a, const Actor& o) { return o.faction != a.faction && o.reachable() && o.instance == a.instance; }
float girthOf(const Actor& o) { return std::max(ACTOR_RADIUS * o.anim.scale, colossalGirth(o)); }
float gapBetween(Vec3 at, const Actor& o) { return length(flat(o.anim.pos) - flat(at)) - girthOf(o); }
float missingShare(const Actor& a) { return 1.0f - a.hp / std::max(a.maxHp, 1.0f); }

float distanceToSegment(Vec2 p, Vec2 a, Vec2 b) {
    const Vec2 ab = b - a;
    const float along = std::clamp(dot(p - a, ab) / std::max(dot(ab, ab), 1e-6f), 0.0f, 1.0f);
    return length(p - (a + ab * along));
}

void strengthen(float& share, float& left, float newShare, float seconds) {
    share = left > 0 ? std::max(share, newShare) : newShare;
    left = std::max(left, seconds);
}
}  // namespace

void WorldSim::flow(BodyFlourish kind, const Actor& by, Vec3 from, Vec3 at, int body) {
    CombatEvent e{CombatEvent::Flourish, by.id, body, 0, at, -1, AttackStyle::Sword, uint8_t(kind)};
    e.from = from;
    events_.push_back(e);
}

void WorldSim::payPrice(Actor& a, const SkillDef& sk) {
    if (predicting_ || sk.price <= 0) return;
    const float paid = std::clamp(a.hp - LIFE_KEPT * a.maxHp, 0.0f, sk.price * a.maxHp);
    if (paid <= 0) return;
    a.hp -= paid;
    flourish(BodyFlourish::BloodPaid, a, a);
}

void WorldSim::mend(Actor& healer, Actor& target, float amount, const SkillDef& sk) {
    if (predicting_ || !target.alive()) return;
    const float beyond = target.hp + amount - target.maxHp;
    heal(healer, target, amount);
    if (sk.overflow > 0 && beyond > 0) grantShield(target, beyond * sk.overflow, OVERFLOW_SHIELD_SECONDS);
}

Actor* WorldSim::mostWounded(const Actor& owner, Vec3 at, float reach, const std::vector<int>& except) {
    Actor* found = nullptr;
    float worst = 1e-3f;
    for (Actor& o : actors_) {
        if (!stoodBy(owner, o) || missingShare(o) <= worst || length(flat(o.anim.pos) - flat(at)) > reach) continue;
        if (std::find(except.begin(), except.end(), o.id) != except.end()) continue;
        found = &o, worst = missingShare(o);
    }
    return found;
}

void WorldSim::pourLife(Actor& healer, Vec3 from, float life) {
    std::vector<int> fed;
    while (life >= SMALLEST_DROP && int(fed.size()) < MOST_FED_AT_ONCE) {
        Actor* thirsty = mostWounded(healer, from, LIFE_FLOWS_WITHIN, fed);
        if (!thirsty) return;
        const float given = std::min(life, thirsty->maxHp - thirsty->hp);
        flow(BodyFlourish::LifeFlow, healer, from, chestOf(*thirsty), thirsty->id);
        heal(healer, *thirsty, given);
        fed.push_back(thirsty->id);
        life -= given;
    }
}

float WorldSim::tearWound(Actor& o) {
    SkillEffects& fx = o.fx;
    if (fx.bleedTime <= 0 || abilityDef(fx.bleedFrom).burns) return 0;
    const float rest = fx.bleed * fx.bleedTime * WOUND_TORN_FACTOR;
    fx.bleedTime = fx.bleed = 0;
    return rest;
}

void WorldSim::drain(Actor& owner, const EvolvedMoment& m, const AbilityTrigger& t) {
    float taken = 0;
    const auto drink = [&](Actor& o) {
        const float before = o.hp;
        evolvedHit(owner, o, m, t);
        taken += before - o.hp;
    };
    if (t.radius <= 0) {
        if (Actor* o = find(m.subject); o && hostileTo(owner, *o)) drink(*o);
    } else {
        for (Actor& o : actors_)
            if (hostileTo(owner, o) && gapBetween(m.where, o) <= t.radius) drink(o);
    }
    pourLife(owner, m.where, taken * t.amount);
}

void WorldSim::harvest(Actor& owner, const EvolvedMoment& m, const AbilityTrigger& t) {
    float taken = 0;
    for (Actor& o : actors_) {
        if (!hostileTo(owner, o) || gapBetween(m.where, o) > t.radius) continue;
        const float before = o.hp, wound = tearWound(o);
        if (wound > 0) {
            flow(BodyFlourish::WoundTorn, owner, m.where, chestOf(o), o.id);
            damageFrom(owner.id, m.where, o, wound, m.def.threat, false);
        }
        if (o.alive()) evolvedHit(owner, o, m, t);
        taken += before - o.hp;
    }
    pourLife(owner, m.where, taken * t.amount);
}

void WorldSim::bless(Actor& owner, Actor& o, const EvolvedMoment& m, const AbilityTrigger& t) {
    SkillEffects& fx = o.fx;
    switch (t.effect) {
        case TriggerEffect::Pact: strengthen(fx.pact, fx.pactTime, t.amount, t.seconds), fx.pactBy = owner.id; break;
        case TriggerEffect::Overclock: strengthen(fx.clock, fx.clockTime, t.amount, t.seconds); break;
        case TriggerEffect::BloodBond: strengthen(fx.bloodBond, fx.bloodBondTime, t.amount, t.seconds), fx.bloodBondBy = owner.id; break;
        case TriggerEffect::Grace:
            strengthen(fx.grace, fx.graceTime, t.amount, t.seconds);
            fx.graceBy = owner.id, fx.graceSlot = m.slot, fx.graceFrom = m.def.id, fx.graceBuild = m.def.build;
            break;
        case TriggerEffect::Nanites: fx.nanites = {t.heal * m.share * healingOf(owner), NANITE_BEAT, t.radius, std::max(1, int(std::lround(t.seconds))), t.count, owner.id}; break;
        default: break;
    }
}

void WorldSim::dazzle(const Actor& owner, Actor& o, float share, float seconds) {
    if (predicting_ || share <= 0 || !o.alive() || !hostileTo(owner, o)) return;
    strengthen(o.fx.dazzle, o.fx.dazzleTime, steadfast(o) ? share * STEADFAST_SHARE : share, seconds);
}

void WorldSim::dazzleAround(const Actor& owner, const EvolvedMoment& m, const AbilityTrigger& t) {
    if (t.radius <= 0) {
        if (Actor* o = find(m.subject)) dazzle(owner, *o, t.amount, t.seconds);
        return;
    }
    for (Actor& o : actors_)
        if (gapBetween(m.where, o) <= t.radius) dazzle(owner, o, t.amount, t.seconds);
}

void WorldSim::stealLife(int attacker, const Actor& victim, float lost) {
    Actor* by = lost > 0 ? find(attacker) : nullptr;
    if (!by || by->fx.pactTime <= 0 || by->id == victim.id || by->hp >= by->maxHp) return;
    Actor* healer = find(by->fx.pactBy);
    heal(healer ? *healer : *by, *by, lost * by->fx.pact);
}

bool WorldSim::savedByGrace(Actor& target, float amount) {
    SkillEffects& fx = target.fx;
    if (fx.hallowTime > 0) return true;
    if (fx.graceTime <= 0 || target.hp > amount) return false;
    target.hp = std::max(target.hp, fx.grace * target.maxHp);
    fx.graceTime = 0;
    fx.hallowTime = HALLOWED_SECONDS;
    savedBodies_.push_back({target.id, fx.graceBy, fx.graceSlot, fx.graceFrom, fx.graceBuild});
    const Actor* by = find(fx.graceBy);
    flourish(BodyFlourish::Saved, by ? *by : target, target);
    return true;
}

void WorldSim::updateSavedBodies() {
    answeredSaves_.clear();
    std::swap(answeredSaves_, savedBodies_);
    for (const SavedBody& s : answeredSaves_) {
        Actor* by = find(s.by);
        const Actor* body = find(s.body);
        if (by && body) raise(*by, TriggerEvent::Saved, {abilityDef(s.ability, s.build), s.slot, body->anim.pos, headingOf(body->anim.yaw), body->id, 0, 1});
    }
}

float WorldSim::carriedAlone(Actor& target, float amount) {
    if (target.fx.bloodBondTime <= 0) return amount;
    std::vector<Actor*> companions;
    for (Actor& o : actors_)
        if (o.id != target.id && o.alive() && o.fx.bloodBondTime > 0 && o.fx.bloodBondBy == target.fx.bloodBondBy && o.instance == target.instance && length(flat(o.anim.pos) - flat(target.anim.pos)) <= BOND_REACH) companions.push_back(&o);
    if (companions.empty()) return amount;
    const float shared = amount * target.fx.bloodBond, each = shared / float(companions.size());
    for (Actor* o : companions) {
        o->hp = std::max(std::min(o->hp, 1.0f), o->hp - each);
        flow(BodyFlourish::LifeFlow, *o, chestOf(*o), chestOf(target), target.id);
    }
    return amount - shared;
}

void WorldSim::tickRemedies(Actor& a, float dt) {
    SkillEffects& f = a.fx;
    for (float* left : {&f.pactTime, &f.graceTime, &f.hallowTime, &f.dazzleTime, &f.clockTime, &f.bloodBondTime}) *left = std::max(0.0f, *left - dt);
    tickNanites(a, dt);
}

void WorldSim::tickNanites(Actor& a, float dt) {
    NaniteSwarm& swarm = a.fx.nanites;
    if (!swarm.active() || (swarm.tick -= dt) > 0) return;
    swarm.tick += NANITE_BEAT;
    Actor* by = find(swarm.by);
    if (!by) {
        swarm = {};
        return;
    }
    --swarm.ticks;
    heal(*by, a, swarm.heal);
    if (a.hp < a.maxHp || swarm.hops <= 0 || swarm.ticks <= 0) return;
    std::vector<int> carriers{a.id};
    for (const Actor& o : actors_)
        if (o.fx.nanites.active()) carriers.push_back(o.id);
    Actor* next = mostWounded(*by, a.anim.pos, swarm.reach, carriers);
    if (!next) return;
    flow(BodyFlourish::NaniteHop, *by, chestOf(a), chestOf(*next), next->id);
    next->fx.nanites = std::exchange(swarm, {});
    --next->fx.nanites.hops;
}

void WorldSim::judge(AbilityZone& z, Actor& owner, const SkillDef& sk) {
    z.blasted = true;
    if (predicting_) return;
    const ZoneDef& def = zoneDef(sk, z.part);
    announceEcho(z, owner, sk);
    for (Actor& o : actors_) {
        if (gapBetween(z.pos, o) > def.radius) continue;
        if (stoodBy(owner, o) && def.heal > 0) mend(owner, o, def.heal * healingOf(owner), sk);
        if (!hostileTo(owner, o)) continue;
        damageFrom(owner.id, z.pos, o, def.damage * outgoing(owner), 1.0f, false);
        dazzle(owner, o, def.dazzle, def.life);
    }
}

void WorldSim::flyMedic(AbilityZone& z, const Actor& owner, const ZoneDef& def, float dt) {
    std::vector<int> tended;
    for (const AbilityZone& other : zones_)
        if (other.kind == ZoneKind::Medic && other.owner == z.owner && other.serial < z.serial) tended.push_back(other.mark);
    const Actor* patient = mostWounded(owner, owner.anim.pos, def.radius, tended);
    if (!patient) patient = mostWounded(owner, owner.anim.pos, def.radius, {});
    z.mark = patient ? patient->id : 0;
    const Actor& goal = patient ? *patient : owner;
    const float side = z.serial % 2 ? MEDIC_BESIDE : -MEDIC_BESIDE;
    const Vec2 forward = headingOf(goal.anim.yaw), wanted = flat(goal.anim.pos) + Vec2{-forward.y, forward.x} * side;
    const Vec2 way = wanted - flat(z.pos);
    const float step = std::min(length(way), MEDIC_SPEED * dt);
    const Vec2 at = flat(z.pos) + unitOr(way, forward) * step;
    if (step > MEDIC_BESIDE * dt) z.yaw = std::atan2(way.x, way.y);
    z.pos = {at.x, ground_.height(at.x, at.y, goal.anim.pos.y), at.y};
}

void WorldSim::tickMedic(AbilityZone& z, Actor& owner, const SkillDef& sk) {
    const ZoneDef& def = zoneDef(sk, z.part);
    const Vec3 lamp = z.pos + Vec3{0, MEDIC_HEIGHT, 0};
    if (Actor* patient = z.mark ? find(z.mark) : nullptr; patient && patient->alive() && patient->hp < patient->maxHp) {
        flow(BodyFlourish::MendBeam, owner, lamp, chestOf(*patient), patient->id);
        return mend(owner, *patient, def.heal * healingOf(owner), sk);
    }
    Actor* foe = def.damage > 0 ? nearestEnemy(owner, z.pos, MEDIC_ZAP_RANGE, 0) : nullptr;
    if (!foe) return;
    flow(BodyFlourish::CoilArc, owner, lamp, chestOf(*foe), foe->id);
    damageFrom(owner.id, z.pos, *foe, def.damage * outgoing(owner), 1.0f, false);
}

void WorldSim::tickCoil(AbilityZone& z, Actor& owner, const SkillDef& sk) {
    const ZoneDef& def = zoneDef(sk, z.part);
    const Vec3 tip = z.pos + Vec3{0, COIL_HEIGHT, 0};
    const auto shock = [&](Actor& o) {
        damageFrom(owner.id, z.pos, o, def.damage * outgoing(owner), 1.0f, false);
        if (def.stun > 0 || def.slow > 0) applyControl(owner.id, o, def.stun, def.slow, def.tick + ZONE_OVERLAP, 0, {});
    };
    const Actor* struck = nullptr;
    if (Actor* nearest = nearestEnemy(owner, z.pos, def.radius, 0)) {
        flow(BodyFlourish::CoilArc, owner, tip, chestOf(*nearest), nearest->id);
        shock(*nearest);
        struck = nearest;
    }
    for (const AbilityZone& other : zones_) {
        if (other.kind != ZoneKind::Coil || other.owner != z.owner || other.serial <= z.serial || length(flat(other.pos) - flat(z.pos)) > COIL_SPAN) continue;
        flow(BodyFlourish::CoilArc, owner, tip, other.pos + Vec3{0, COIL_HEIGHT, 0}, 0);
        for (Actor& o : actors_)
            if (&o != struck && hostileTo(owner, o) && distanceToSegment(flat(o.anim.pos), flat(z.pos), flat(other.pos)) <= COIL_ARC_WIDTH + girthOf(o)) shock(o);
    }
}

void WorldSim::strikeDown(int id) {
    if (Actor* a = find(id); a && a->alive()) harm(0, a->anim.pos, *a, a->maxHp, false, false);
}

}  // namespace game
