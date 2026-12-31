#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

#include "game/sim/ability_movement.hpp"
#include "game/sim/world_sim.hpp"

namespace game {
using namespace mm;

namespace {
constexpr float WAY_PER_GUST = 5.0f, LEAP_OF_A_BLINK = 3.0f, STANDS_BELOW = 1.0f, WIND_DROPS_AFTER = 1.5f, WIND_DROPS_EVERY = 0.5f, GALE_LINGERS = 0.6f;
constexpr float CUTS_LAST = 8.0f, HARM_PER_FURTHER_CUT = 0.08f, SHEATHES = 0.45f, PETALS_LAST = 14.0f;

Vec2 flat(Vec3 p) { return {p.x, p.z}; }
bool hostileTo(const Actor& a, const Actor& o) { return o.faction != a.faction && o.reachable() && o.instance == a.instance; }
bool striking(const Actor& a) { return a.ability.active() || a.anim.action == Action::Attack1 || a.anim.action == Action::Attack2 || a.anim.action == Action::Attack3; }

bool ridesTheWind(const Actor& a) {
    for (int slot = 0; slot < SKILL_SLOTS; ++slot)
        if (skillOf(a, slot).gale > 0) return true;
    return false;
}
}  // namespace

void WorldSim::gatherWind(Actor& a, float dt) {
    SkillEffects& fx = a.fx;
    const Vec2 here = flat(a.anim.pos);
    const float way = length(here - std::exchange(fx.gustFrom, here));
    if (!ridesTheWind(a)) return;
    if (way < LEAP_OF_A_BLINK) fx.gustWay += way;
    if (fx.gustWay >= WAY_PER_GUST) fx.gustWay -= WAY_PER_GUST, fx.gusts = std::min(MAX_GUSTS, fx.gusts + 1);
    if (way >= STANDS_BELOW * dt || a.ability.active()) {
        fx.gustRest = 0;
        return;
    }
    fx.gustRest += dt;
    if (fx.gustRest < WIND_DROPS_AFTER || fx.gusts == 0) return;
    fx.gustRest -= WIND_DROPS_EVERY;
    --fx.gusts;
}

void WorldSim::spendWind(Actor& a, const SkillDef& sk, int slot) {
    if (sk.gale <= 0 || a.fx.gusts == 0) return;
    const float share = float(a.fx.gusts) / float(MAX_GUSTS);
    a.fx.gusts = int(float(a.fx.gusts) * std::clamp(sk.gustKeep, 0.0f, 1.0f));
    a.fx.galePower = sk.gale * share * float(MAX_GUSTS);
    a.fx.galeTime = sk.length + GALE_LINGERS;
    raise(a, TriggerEvent::Gale, {sk, slot, a.anim.pos, a.ability.aim, a.ability.target, 0, share, share});
}

/** At the end of its way the blade turns round and may cut everybody once more. */
void WorldSim::turnRound(Projectile& blade) const {
    constexpr float LONGEST_WAY_BACK = 40.0f;
    blade.damage *= blade.returns, blade.share *= blade.returns;
    blade.returns = 0;
    blade.homeward = true;
    blade.hits.clear();
    blade.homing = 0, blade.hunts = 0, blade.bounces = 0;
    blade.pierces = MAX_WAVE_BODIES;
    blade.left = LONGEST_WAY_BACK;
}

/** Follows its hero wherever they have gone meanwhile; true once it is caught or has lost them. */
bool WorldSim::flyHome(Projectile& blade) {
    constexpr float CAUGHT_WITHIN = 1.0f, HAND = 1.35f;
    Actor* owner = find(blade.owner);
    if (!owner || !owner->alive()) return blade.left = 0, true;
    const Vec2 way = flat(owner->anim.pos) - flat(blade.pos);
    const float far = length(way);
    if (far <= CAUGHT_WITHIN) {
        blade.left = 0;
        raise(*owner, TriggerEvent::Caught, {abilityDef(blade.ability, blade.build), blade.skill, owner->anim.pos, blade.dir, 0, blade.generation, 1});
        return true;
    }
    blade.dir = way * (1.0f / far);
    blade.climb = (owner->anim.pos.y + HAND * owner->anim.scale - blade.pos.y) / far;
    return false;
}

/** A blow of the hero sends their whirlwinds on the way they are facing. */
void WorldSim::batWhirls(const Actor& a, float reach) {
    if (predicting_ || !heroic(a)) return;
    for (AbilityZone& z : zones_) {
        if (z.kind != ZoneKind::Vortex || z.owner != a.id || z.battedBy == a.swingId) continue;
        const ZoneDef& def = zoneDef(abilityDef(z.ability, z.build), z.part);
        if (def.batted <= 0 || def.follows || length(flat(z.pos) - flat(a.anim.pos)) > reach + def.radius) continue;
        z.battedBy = a.swingId;
        z.drift = Vec2{std::sin(a.anim.yaw), std::cos(a.anim.yaw)} * def.batted;
    }
}

void WorldSim::driftWhirl(AbilityZone& z, const Actor& owner, const ZoneDef& def, float dt) {
    constexpr float CALMS_DOWN = 1.6f, SEES = 14.0f, STILL = 0.5f;
    Vec2 speed = z.drift;
    z.drift = z.drift * std::exp(-CALMS_DOWN * dt);
    if (length(speed) < STILL && def.crawl > 0)
        if (const Actor* prey = nearestEnemy(owner, z.pos, SEES, 0)) {
            const Vec2 way = flat(prey->anim.pos) - flat(z.pos);
            speed = length(way) > STILL ? unitOr(way, {0, 1}) * def.crawl : Vec2{};
        }
    const Vec2 next = flat(z.pos) + speed * dt;
    if (length(speed) <= 0) return;
    if (!walkable(owner, next.x, next.y)) return void(z.drift = {});
    z.pos = {next.x, ground_.height(next.x, next.y, z.pos.y), next.y};
}

void WorldSim::sever(const Actor& owner, const EvolvedMoment& m, const AbilityTrigger& t) {
    for (Actor& o : actors_) {
        const float gap = length(flat(o.anim.pos) - flat(m.where)) - std::max(ACTOR_RADIUS * o.anim.scale, colossalGirth(o));
        const bool meant = t.radius <= 0 ? o.id == m.subject : gap <= t.radius;
        if (!meant || !hostileTo(owner, o) || !o.alive()) continue;
        SkillEffects& fx = o.fx;
        if (fx.cutBy != owner.id) fx.cuts = 0, fx.cutHarm = 0;
        fx.cuts = std::min(MAX_CUTS, fx.cuts + 1);
        fx.cutHarm += t.damage * outgoing(owner) * m.share;
        fx.cutTime = CUTS_LAST;
        fx.cutBy = owner.id, fx.cutSlot = m.slot, fx.cutFrom = m.def.id, fx.cutBuild = m.def.build;
    }
}

void WorldSim::openCuts(Actor& owner, Actor& victim) {
    SkillEffects& fx = victim.fx;
    const int cuts = std::exchange(fx.cuts, 0);
    const float harm = std::exchange(fx.cutHarm, 0.0f) * (1.0f + HARM_PER_FURTHER_CUT * float(cuts - 1));
    fx.cutTime = 0;
    const SkillDef& sk = abilityDef(fx.cutFrom, fx.cutBuild);
    const EvolvedMoment moment{sk, fx.cutSlot, victim.anim.pos, unitOr(flat(victim.anim.pos) - flat(owner.anim.pos), {0, 1}), victim.id, 0, 1};
    flourish(BodyFlourish::CutsOpen, owner, victim);
    damageFrom(owner.id, owner.anim.pos, victim, harm, sk.threat, false);
    raise(owner, TriggerEvent::Severed, moment);
}

void WorldSim::growPetals(Actor& a, const EvolvedMoment& m, int count) {
    SkillEffects& fx = a.fx;
    fx.petals = std::min(MAX_PETALS, fx.petals + count);
    fx.petalTime = PETALS_LAST;
    fx.petalSlot = m.slot, fx.petalFrom = m.def.id, fx.petalBuild = m.def.build;
}

void WorldSim::scatterPetals(Actor& owner, const EvolvedMoment& m, const AbilityTrigger& t) {
    if (owner.fx.petals == 0) return;
    AbilityTrigger flight = t;
    flight.count = std::exchange(owner.fx.petals, 0);
    const size_t before = bornProjectiles_.size();
    releaseSwarm(owner, m, flight);
    for (size_t k = before; k < bornProjectiles_.size(); ++k) bornProjectiles_[k].petal = true;
}

float WorldSim::softenedByPetal(Actor& target, int attacker, float amount) {
    SkillEffects& fx = target.fx;
    if (fx.petals == 0) return amount;
    --fx.petals;
    flourish(BodyFlourish::PetalGone, target, target);
    raise(target, TriggerEvent::PetalLost, {abilityDef(fx.petalFrom, fx.petalBuild), fx.petalSlot, target.anim.pos, {std::sin(target.anim.yaw), std::cos(target.anim.yaw)}, attacker, 0, 1});
    return amount * (1.0f - PETAL_SOFTENS);
}

void WorldSim::tickElements(Actor& a, float dt) {
    SkillEffects& fx = a.fx;
    fx.galeTime = std::max(0.0f, fx.galeTime - dt);
    if (fx.petalTime > 0 && (fx.petalTime -= dt) <= 0) fx.petalTime = 0, fx.petals = 0;
    if (!heroic(a) || !a.alive()) return;
    gatherWind(a, dt);
    const float before = fx.calm;
    fx.calm = striking(a) ? 0.0f : fx.calm + dt;
    if (predicting_) return;
    const bool pauses = before < CALM_OPENS_CUTS && fx.calm >= CALM_OPENS_CUTS;
    std::vector<int> opening;
    for (Actor& o : actors_) {
        if (o.fx.cuts == 0 || o.fx.cutBy != a.id || !o.alive()) continue;
        o.fx.cutTime -= dt;
        if (pauses || o.fx.cutTime <= 0) opening.push_back(o.id);
    }
    if (opening.empty()) return;
    if (pauses) fx.sheatheTime = SHEATHES;
    const int owner = a.id;
    for (const int id : opening) {
        Actor *by = find(owner), *victim = find(id);
        if (by && victim && victim->alive()) openCuts(*by, *victim);
    }
}

}  // namespace game
