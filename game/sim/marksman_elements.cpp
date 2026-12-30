#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

#include "game/sim/ability_library.hpp"
#include "game/sim/ability_movement.hpp"
#include "game/sim/world_sim.hpp"

namespace game {
using namespace mm;

namespace {
constexpr float PREY_STEP_EVERY = 0.15f, PREY_AFTER_FULL = 2.5f, PREY_STRAY_LOSES = 3.0f, PREY_UNTOUCHED_LOSES = 6.0f, PREY_SIGN_LASTS = 0.25f;
constexpr float TOXIN_DOSE_EVERY = 0.5f, TOXIN_PULSE = 0.5f, TOXIN_MOST_METRES_PER_SECOND = 8.0f, TOXIN_BLINK_SEEN = 1.5f, TOXIN_BLINK_METRES = 3.0f;
constexpr float QUAKE_SPENT = 1.5f, QUAKE_PER_FURTHER_BURST = 0.15f;
constexpr int QUAKE_MOST_FURTHER = 5;

Vec2 flat(Vec3 p) { return {p.x, p.z}; }
bool hostileTo(const Actor& a, const Actor& o) { return o.faction != a.faction && o.reachable() && o.instance == a.instance; }
float girthOf(const Actor& o) { return std::max(ACTOR_RADIUS * o.anim.scale, colossalGirth(o)); }

bool meantBy(const Actor& owner, const Actor& o, int subject, Vec3 where, float reach) {
    if (!o.alive() || !hostileTo(owner, o)) return false;
    return reach <= 0 ? o.id == subject : length(flat(o.anim.pos) - flat(where)) <= reach + girthOf(o);
}

float preyShare(const Actor& hero) {
    float share = 0;
    for (int slot = 0; slot < SKILL_SLOTS; ++slot) share = std::max(share, skillOf(hero, slot).prey);
    return share;
}

void forgetPrey(SkillEffects& fx) {
    fx.preySteps = 0, fx.preyBody = 0;
    fx.preyIdle = 0, fx.preyStray = -1;
}
}  // namespace

void WorldSim::gatherPrey(Actor& a, int count) {
    SkillEffects& fx = a.fx;
    fx.preySteps = std::min(MAX_PREY, fx.preySteps + count);
    fx.preyIdle = 0;
    if (fx.preySteps < MAX_PREY) return;
    fx.preySteps = MAX_PREY / 2;
    fx.preyGap = PREY_AFTER_FULL;
    fx.preyDue = true;
    fx.preyDueBody = fx.preyBody;
    const Actor* prey = find(fx.preyBody);
    fx.preyDueAt = prey ? prey->anim.pos : a.anim.pos;
}

float WorldSim::huntPrey(int attackerId, const Actor& target, float amount) {
    Actor* by = find(attackerId);
    if (!by || amount <= 0 || !heroic(*by) || !hostileTo(*by, target)) return amount;
    const float share = preyShare(*by);
    if (share <= 0) return amount;
    SkillEffects& fx = by->fx;
    if (fx.preyBody != 0 && fx.preyBody != target.id) {
        if (fx.preyStray < 0) fx.preyStray = 0;
        if (fx.preyStray < PREY_STRAY_LOSES) return amount;
        forgetPrey(fx);
    }
    const bool further = fx.preyBody == target.id;
    fx.preyBody = target.id;
    fx.preyIdle = 0, fx.preyStray = -1;
    const float hunted = amount * (1.0f + share * float(fx.preySteps));
    if (further && fx.preyGap <= 0) {
        fx.preyGap = PREY_STEP_EVERY;
        gatherPrey(*by, 1);
    }
    if (!further) fx.preyGap = std::max(fx.preyGap, PREY_STEP_EVERY);
    return hunted;
}

void WorldSim::tickPrey(Actor& a, float dt) {
    SkillEffects& fx = a.fx;
    fx.preyGap = std::max(0.0f, fx.preyGap - dt);
    if (fx.preyBody != 0 || fx.preySteps > 0) {
        fx.preyIdle += dt;
        if (fx.preyStray >= 0) fx.preyStray += dt;
        Actor* prey = fx.preyBody ? find(fx.preyBody) : nullptr;
        if (fx.preyBody != 0 && (!prey || !prey->alive())) {
            fx.preySteps /= 2, fx.preyBody = 0;
            fx.preyIdle = 0, fx.preyStray = -1;
        } else if (fx.preyIdle >= PREY_UNTOUCHED_LOSES) {
            forgetPrey(fx);
        } else if (prey) {
            prey->fx.huntedTime = PREY_SIGN_LASTS;
            prey->fx.huntedSteps = fx.preySteps;
            if (const float haste = fx.preySteps >= MAX_PREY / 2 ? traitOf(a, &SkillDef::preyHaste) : 0.0f; haste > 0) {
                fx.haste = fx.hasteTime > 0 ? std::max(fx.haste, haste) : haste;
                fx.hasteTime = std::max(fx.hasteTime, PREY_SIGN_LASTS);
            }
        }
    }
    if (!fx.preyDue || predicting_) return;
    fx.preyDue = false;
    const int body = fx.preyDueBody;
    const Vec3 at = fx.preyDueAt;
    if (const Actor* prey = find(body)) flourish(BodyFlourish::PreyFull, a, *prey);
    const Vec2 towards = unitOr(flat(at) - flat(a.anim.pos), {std::sin(a.anim.yaw), std::cos(a.anim.yaw)});
    for (int slot = 0; slot < SKILL_SLOTS; ++slot) raise(a, TriggerEvent::PreyFull, {skillOf(a, slot), slot, at, towards, body, 0, 1});
}

void WorldSim::poison(const Actor& owner, const EvolvedMoment& m, const AbilityTrigger& t) {
    const float strength = outgoing(owner) * m.share;
    for (Actor& o : actors_) {
        if (!meantBy(owner, o, m.subject, m.where, t.radius)) continue;
        SkillEffects& fx = o.fx;
        if (fx.toxinTime <= 0 || fx.toxinBy != owner.id) {
            fx.toxinDoses = 0, fx.toxinSpent = 0, fx.toxinDue = 0;
            fx.toxinDosePause = 0, fx.toxinPulse = TOXIN_PULSE;
            fx.toxinLast = flat(o.anim.pos);
            scareOff(owner, o, m.def);
        }
        if (fx.toxinDosePause <= 0) {
            fx.toxinDoses = std::min(MAX_TOXIN_DOSES, fx.toxinDoses + 1);
            fx.toxinDosePause = TOXIN_DOSE_EVERY;
        }
        fx.toxinTime = t.seconds;
        fx.toxinPerMetre = t.damage * strength, fx.toxinStanding = t.amount * strength;
        fx.toxinBy = owner.id, fx.toxinSlot = m.slot, fx.toxinFrom = m.def.id, fx.toxinBuild = m.def.build;
    }
}

void WorldSim::tickToxin(Actor& a, float dt) {
    SkillEffects& fx = a.fx;
    fx.toxinDosePause = std::max(0.0f, fx.toxinDosePause - dt);
    if (fx.toxinTime <= 0 || predicting_) return;
    const float step = std::min(dt, fx.toxinTime);
    fx.toxinTime -= step;
    const float moved = length(flat(a.anim.pos) - std::exchange(fx.toxinLast, flat(a.anim.pos)));
    const bool pushed = a.dashTime > 0 && moved <= TOXIN_BLINK_SEEN;
    const float counted = pushed ? moved * (1.0f + abilityDef(fx.toxinFrom, fx.toxinBuild).toxinPush) : moved > TOXIN_BLINK_SEEN ? TOXIN_BLINK_METRES : std::min(moved, TOXIN_MOST_METRES_PER_SECOND * dt);
    fx.toxinDue += float(fx.toxinDoses) * (fx.toxinStanding * step + fx.toxinPerMetre * counted);
    fx.toxinSpent += counted;
    const bool spent = fx.toxinSpent >= TOXIN_SPENT_METRES;
    if (spent) fx.toxinSpent -= TOXIN_SPENT_METRES;
    fx.toxinPulse -= dt;
    const bool pulses = fx.toxinPulse <= 0 || fx.toxinTime <= 0;
    if (!pulses && !spent) return;
    const int victim = a.id, by = fx.toxinBy, slot = fx.toxinSlot;
    const AbilityId from = fx.toxinFrom;
    const AbilityBuild build = fx.toxinBuild;
    const Vec3 at = a.anim.pos;
    if (pulses && fx.toxinDue > 0) {
        fx.toxinPulse = TOXIN_PULSE;
        damageFrom(by, at, a, std::exchange(fx.toxinDue, 0.0f), abilityDef(from, build).threat, false, true);
    }
    if (!spent) return;
    Actor* owner = find(by);
    const Actor* body = find(victim);
    if (!owner || !body) return;
    flourish(BodyFlourish::ToxinSpent, *owner, *body);
    const Vec2 towards = unitOr(flat(at) - flat(owner->anim.pos), {0, 1});
    raise(*owner, TriggerEvent::ToxinSpent, {abilityDef(from, build), slot, at, towards, victim, 0, 1});
}

void WorldSim::shake(const Actor& owner, const EvolvedMoment& m, const AbilityTrigger& t) {
    const float damage = t.damage * outgoing(owner) * m.share;
    for (Actor& o : actors_) {
        if (!meantBy(owner, o, m.subject, m.where, t.amount)) continue;
        SkillEffects& fx = o.fx;
        const bool heldByAnother = fx.quakeTime > 0 && fx.quakeBy == owner.id && fx.quakeSlot != m.slot;
        if (fx.quakeDue || heldByAnother || (fx.quakeSpentTime > 0 && fx.quakeSpentSlot == m.slot)) continue;
        fx.quakeTime = t.seconds, fx.quakeDamage = damage, fx.quakeRadius = t.radius;
        fx.quakeBy = owner.id, fx.quakeSlot = m.slot, fx.quakeFrom = m.def.id, fx.quakeBuild = m.def.build;
    }
}

void WorldSim::setOffShaken(int attackerId, Actor& victim, int slot) {
    SkillEffects& fx = victim.fx;
    if (predicting_ || fx.quakeTime <= 0 || fx.quakeDue || fx.quakeBy != attackerId || fx.quakeSlot == slot || slot < 0 || slot >= SKILL_SLOTS) return;
    fx.quakeDue = true;
    fx.quakeSetOffBy = slot;
    fx.quakeSpentSlot = slot, fx.quakeSpentTime = QUAKE_SPENT;
}

void WorldSim::burstShaken(Actor& owner, int victim) {
    Actor* body = find(victim);
    if (!body) return;
    SkillEffects& fx = body->fx;
    fx.quakeDue = false;
    fx.quakeTime = 0;
    const int further = std::min(QUAKE_MOST_FURTHER, owner.fx.quakeChain[size_t(fx.quakeSetOffBy)]++);
    const float harm = fx.quakeDamage * (1.0f + QUAKE_PER_FURTHER_BURST * float(further)), radius = fx.quakeRadius;
    const AbilityId from = fx.quakeFrom;
    const AbilityBuild build = fx.quakeBuild;
    const Vec3 at = body->anim.pos;
    const SkillDef& sk = abilityDef(from, build);
    flourish(BodyFlourish::Quaked, owner, *body);
    for (Actor& o : actors_)
        if (o.alive() && hostileTo(owner, o) && length(flat(o.anim.pos) - flat(at)) <= radius + girthOf(o)) damageFrom(owner.id, at, o, harm, sk.threat, false);
    const Vec2 towards = unitOr(flat(at) - flat(owner.anim.pos), {0, 1});
    raise(owner, TriggerEvent::Quaked, {sk, abilityLibrary().find(from)->slot, at, towards, victim, 0, 1});
}

void WorldSim::tickQuakes(Actor& a) {
    if (predicting_) return;
    std::vector<int> due;
    for (const Actor& o : actors_)
        if (o.fx.quakeDue && o.fx.quakeBy == a.id) due.push_back(o.id);
    for (const int id : due) burstShaken(a, id);
}

void WorldSim::loseMarksmanStates(Actor& a) {
    SkillEffects& fx = a.fx;
    forgetPrey(fx);
    fx.preyDue = false;
    fx.huntedTime = 0;
    fx.toxinTime = 0, fx.toxinDoses = 0;
    if (!fx.quakeDue) fx.quakeTime = 0;
}

void WorldSim::tickMarksman(Actor& a, float dt) {
    SkillEffects& fx = a.fx;
    fx.huntedTime = std::max(0.0f, fx.huntedTime - dt);
    fx.quakeSpentTime = std::max(0.0f, fx.quakeSpentTime - dt);
    if (!fx.quakeDue) fx.quakeTime = std::max(0.0f, fx.quakeTime - dt);
    if (fx.quakeTime > 0) slowDown(a, abilityDef(fx.quakeFrom, fx.quakeBuild).quakeSlow);
    if (heroic(a) && a.alive()) {
        tickPrey(a, dt);
        tickQuakes(a);
    }
    tickToxin(a, dt);
}

}  // namespace game
