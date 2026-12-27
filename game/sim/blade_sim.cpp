#include <algorithm>
#include <cmath>
#include <iterator>
#include <utility>

#include "game/sim/ability_movement.hpp"
#include "game/sim/world_sim.hpp"

namespace game {
using namespace mm;

namespace {
constexpr float NOTCHES_LAST = 8.0f, RUPTURE_FUSE = 0.08f, RUPTURE_DAMAGE = 30.0f, RUPTURE_HEAL = 8.0f, REAP_HEAL_PER_NOTCH = 3.0f;
constexpr float VENOM_LASTS = 6.0f, VENOM_BITE_SECONDS = 1.0f, VENOM_BITE_PER_POINT = 1.2f, VENOM_NUMB_SECONDS = 3.0f;
constexpr float LAMED_SLOW = 0.3f, LAMED_SECONDS = 1.3f;
constexpr float COLLAPSE_FUSE = 0.05f, COLLAPSE_DAMAGE = 35.0f, COLLAPSE_STUN = 1.5f, DEATH_FUSE = 0.14f;
constexpr float PRESSURE_HOLDS = 5.0f, PRESSURE_LEAKS_EVERY = 0.6f;
constexpr float BEHIND_GAP = 0.35f, HUNT_LEASH = 1.6f;

Vec2 flat(Vec3 p) { return {p.x, p.z}; }
Vec2 headingOf(float yaw) { return {std::sin(yaw), std::cos(yaw)}; }
bool hostileTo(const Actor& a, const Actor& o) { return o.faction != a.faction && o.reachable() && o.instance == a.instance; }
float gapBetween(Vec3 at, const Actor& o) { return length(flat(o.anim.pos) - flat(at)) - std::max(ACTOR_RADIUS * o.anim.scale, colossalGirth(o)); }
bool contains(const std::vector<int>& ids, int id) { return std::find(ids.begin(), ids.end(), id) != ids.end(); }

bool answersPoisonDeath(AbilityId id, const AbilityBuild& build) {
    const SkillDef& sk = abilityDef(id, build);
    return std::any_of(sk.triggers.begin(), sk.triggers.begin() + sk.triggerCount, [](const AbilityTrigger& t) { return t.on == TriggerEvent::PoisonDeath; });
}
}  // namespace

void WorldSim::addNotches(const Actor& by, Actor& o, int points, const SkillDef* sk, int slot) {
    if (predicting_ || points <= 0 || !hostileTo(by, o) || !o.alive()) return;
    SkillEffects& fx = o.fx;
    fx.notches += points;
    fx.notchTime = NOTCHES_LAST;
    if (fx.notches < NOTCHES_TO_RUPTURE) return;
    fx.notches -= NOTCHES_TO_RUPTURE;
    bladeMoments_.push_back({TriggerEvent::Ruptured, {o.id, by.id, slot, sk ? sk->id : AbilityId::None, sk ? sk->build : AbilityBuild{}, o.anim.pos, RUPTURE_FUSE}, outgoing(by)});
    flourish(BodyFlourish::Ruptured, by, o);
}

float WorldSim::reapNotches(Actor& a, Actor& o, const SkillDef& sk) {
    const int taken = std::exchange(o.fx.notches, 0);
    if (taken == 0 || sk.reap <= 0) return 0;
    heal(a, a, REAP_HEAL_PER_NOTCH * float(taken));
    flourish(BodyFlourish::Ruptured, a, o);
    return sk.reap * float(taken) * outgoing(a);
}

void WorldSim::addVenom(const Actor& by, Actor& o, int points, const SkillDef& sk, int slot) {
    SkillEffects& fx = o.fx;
    if (predicting_ || points <= 0 || !hostileTo(by, o) || !o.alive() || fx.venomNumb > 0) return;
    const bool fresh = fx.venom == 0;
    if (fresh) fx.venomTick = VENOM_BITE_SECONDS, fx.venomStrength = 0;
    if (fresh || answersPoisonDeath(sk.id, sk.build) || !answersPoisonDeath(fx.venomFrom, fx.venomBuild)) fx.venomFrom = sk.id, fx.venomBuild = sk.build, fx.venomSlot = slot;
    fx.venom += points;
    fx.venomTime = VENOM_LASTS;
    fx.venomBy = by.id;
    fx.venomStrength = std::max(fx.venomStrength, outgoing(by) * (1.0f + sk.toxin));
    if (fx.venom < VENOM_COLLAPSE) return;
    bladeMoments_.push_back({TriggerEvent::Collapsed, {o.id, by.id, slot, sk.id, sk.build, o.anim.pos, COLLAPSE_FUSE}, fx.venomStrength});
    fx.venom = 0, fx.venomTime = 0, fx.venomNumb = VENOM_NUMB_SECONDS;
    flourish(BodyFlourish::Collapsed, by, o);
}

void WorldSim::loseVenom(Actor& o) {
    SkillEffects& fx = o.fx;
    fx.notches = 0, fx.notchTime = 0;
    if (!predicting_ && fx.venom > 0) bladeMoments_.push_back({TriggerEvent::PoisonDeath, {o.id, fx.venomBy, fx.venomSlot, fx.venomFrom, fx.venomBuild, o.anim.pos, DEATH_FUSE}, fx.venomStrength});
    fx.venom = 0, fx.venomTime = 0;
}

void WorldSim::tickBlade(Actor& a, float dt) {
    SkillEffects& fx = a.fx;
    if (fx.notchTime > 0 && (fx.notchTime -= dt) <= 0) fx.notchTime = 0, fx.notches = 0;
    fx.venomPause = std::max(0.0f, fx.venomPause - dt);
    fx.venomNumb = std::max(0.0f, fx.venomNumb - dt);
    if (fx.pressure > 0 && (fx.pressureTime -= dt) <= 0) --fx.pressure, fx.pressureTime += PRESSURE_LEAKS_EVERY;
    if (fx.venom <= 0) return;
    fx.venomTime -= dt;
    if ((fx.venomTick -= dt) <= 0) {
        fx.venomTick += VENOM_BITE_SECONDS;
        if (fx.venom >= VENOM_LAMES) applyControl(fx.venomBy, a, 0, LAMED_SLOW, LAMED_SECONDS, 0, {});
        damageFrom(fx.venomBy, a.anim.pos, a, VENOM_BITE_PER_POINT * float(fx.venom) * fx.venomStrength, 1.0f, false, true);
    }
    if (fx.venomTime <= 0) fx.venom = 0, fx.venomTime = 0;
}

void WorldSim::spreadOver(const Actor& owner, const EvolvedMoment& m, const AbilityTrigger& t) {
    const auto reach = [&](Actor& o) {
        if (t.effect == TriggerEffect::Notch) addNotches(owner, o, t.count, &m.def, m.slot);
        else addVenom(owner, o, t.count, m.def, m.slot);
    };
    if (t.radius <= 0) {
        if (Actor* o = find(m.subject)) reach(*o);
        return;
    }
    for (Actor& o : actors_)
        if (gapBetween(m.where, o) <= t.radius) reach(o);
}

void WorldSim::eruptVenom(Actor& owner, const EvolvedMoment& m, const AbilityTrigger& t) {
    for (Actor& o : actors_) {
        const bool meant = t.radius <= 0 ? o.id == m.subject : gapBetween(m.where, o) <= t.radius;
        if (!meant || !hostileTo(owner, o) || !o.alive() || o.fx.venom <= 0) continue;
        const float points = float(o.fx.venom), strength = o.fx.venomStrength;
        flourish(BodyFlourish::Collapsed, owner, o);
        damageFrom(owner.id, m.where, o, t.damage * points * strength, m.def.threat, false);
        o.fx.venom = 0, o.fx.venomTime = 0;
    }
}

void WorldSim::buildPressure(Actor& a, int points) {
    a.fx.pressure = std::min(MAX_PRESSURE, a.fx.pressure + points);
    a.fx.pressureTime = PRESSURE_HOLDS;
}

void WorldSim::ventPressure(Actor& owner, const EvolvedMoment& m, const AbilityTrigger& t) {
    const float points = float(owner.fx.pressure);
    AbilityTrigger blast = t;
    blast.damage *= points, blast.knockback *= points;
    for (Actor& o : actors_)
        if (hostileTo(owner, o) && o.alive() && gapBetween(m.where, o) <= t.radius) evolvedHit(owner, o, m, blast);
    owner.fx.pressure = 0, owner.fx.pressureTime = 0;
}

bool WorldSim::hopBehind(Actor& a, const Actor& o, Vec3 comingFrom) {
    if (o.colossal != NOT_COLOSSAL) return false;
    const Vec3 from = a.anim.pos;
    const Vec2 velocity = a.anim.velocity, way = flat(o.anim.pos) - flat(from), ahead = unitOr(flat(o.anim.pos) - flat(comingFrom), headingOf(a.anim.yaw));
    const float contact = ACTOR_RADIUS * (a.anim.scale + o.anim.scale) + BEHIND_GAP;
    const float walkPhase = a.anim.walkPhase, speed = a.speed;
    glide(a, way + ahead * contact, 0.01f, true);
    a.anim.velocity = velocity, a.anim.walkPhase = walkPhase, a.speed = speed;
    const Vec2 back = unitOr(flat(o.anim.pos) - flat(a.anim.pos), ahead * -1.0f);
    a.anim.yaw = std::atan2(back.x, back.y);
    if (a.ability.active()) a.ability.aim = back, a.ability.travelled += length(flat(a.anim.pos) - flat(from));
    if (predicting_) return true;
    flourish(BodyFlourish::Flashed, a, a);
    events_.back().from = from;
    return true;
}

void WorldSim::huntNext(Actor& a, const SkillDef& sk) {
    std::vector<int>& hunted = a.ability.hunted;
    const auto nearestPrey = [&]() -> const Actor* {
        const Actor* prey = nullptr;
        float nearest = sk.huntRange;
        for (const Actor& o : actors_) {
            const float distance = gapBetween(a.anim.pos, o);
            if (!hostileTo(a, o) || !o.alive() || contains(hunted, o.id) || distance >= nearest || gapBetween(a.ability.origin, o) > HUNT_LEASH * sk.huntRange) continue;
            prey = &o, nearest = distance;
        }
        return prey;
    };
    const Actor* chosen = hunted.empty() ? find(a.ability.target) : nullptr;
    const Actor* prey = chosen && hostileTo(a, *chosen) && chosen->alive() && gapBetween(a.anim.pos, *chosen) <= sk.huntRange ? chosen : nearestPrey();
    if (!prey && !hunted.empty()) {
        const int last = hunted.back();
        hunted.assign(1, last);
        prey = nearestPrey();
        if (!prey) hunted.clear(), prey = nearestPrey();
    }
    if (!prey) return;
    const Vec3 comingFrom = hunted.empty() ? a.ability.origin : a.anim.pos;
    hunted.push_back(prey->id);
    a.ability.target = prey->id;
    hopBehind(a, *prey, comingFrom);
}

void WorldSim::updateBladeMoments(float dt) {
    for (BladeMoment& moment : bladeMoments_) moment.body.fuse -= dt;
    dueBladeMoments_.clear();
    std::copy_if(bladeMoments_.begin(), bladeMoments_.end(), std::back_inserter(dueBladeMoments_), [](const BladeMoment& moment) { return moment.body.fuse <= 0; });
    std::erase_if(bladeMoments_, [](const BladeMoment& moment) { return moment.body.fuse <= 0; });
    for (const auto& [on, body, strength] : dueBladeMoments_) {
        Actor* by = find(body.by);
        if (!by) continue;
        Actor* victim = find(body.victim);
        const Vec3 at = victim ? victim->anim.pos : body.at;
        const bool harms = victim && victim->alive() && on != TriggerEvent::PoisonDeath;
        if (harms && on == TriggerEvent::Collapsed) applyControl(by->id, *victim, COLLAPSE_STUN, 0, 0, 0, {});
        if (harms) damageFrom(by->id, at, *victim, (on == TriggerEvent::Ruptured ? RUPTURE_DAMAGE : COLLAPSE_DAMAGE) * strength, 1.0f, false);
        if (on == TriggerEvent::Ruptured) heal(*by, *by, RUPTURE_HEAL);
        if (body.slot >= 0) raise(*by, on, {abilityDef(body.ability, body.build), body.slot, at, headingOf(by->anim.yaw), body.victim, 0, 1});
    }
}

}  // namespace game
