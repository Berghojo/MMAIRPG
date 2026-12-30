#include <algorithm>
#include <cmath>
#include <utility>

#include "game/sim/ability_movement.hpp"
#include "game/sim/world_sim.hpp"

namespace game {
using namespace mm;

namespace {
constexpr float SLOWED_FOR = 0.3f, NEAR_A_THREAD = 2.2f, BESIDE_A_THREAD = 1.4f, SPRINTS_ON = 0.5f;
constexpr float FLANKED_COSINE = 0.6f, MOST_THORN_GUARD = 0.4f, SCARED_SECONDS = 0.8f, SPEND_SHIELD_SECONDS = 6.0f;

Vec2 flat(Vec3 p) { return {p.x, p.z}; }
bool hostileTo(const Actor& a, const Actor& o) { return o.faction != a.faction && o.reachable() && o.instance == a.instance; }
float gapBetween(Vec3 at, const Actor& o) { return length(flat(o.anim.pos) - flat(at)) - std::max(ACTOR_RADIUS * o.anim.scale, colossalGirth(o)); }

template <typename Effects>
auto& countOf(Effects& fx, Resource resource) {
    switch (resource) {
        case Resource::Petals: return fx.petals;
        case Resource::Gusts: return fx.gusts;
        case Resource::Thorns: return fx.thorns;
        case Resource::Pressure: break;
    }
    return fx.pressure;
}

float distanceToSegment(Vec2 point, Vec2 from, Vec2 to) {
    const Vec2 way = to - from;
    const float along = std::clamp(dot(point - from, way) / std::max(dot(way, way), 1e-6f), 0.0f, 1.0f);
    return length(point - from - way * along);
}
}  // namespace

float traitOf(const Actor& a, float SkillDef::*trait) {
    float sum = 0;
    for (int slot = 0; slot < SKILL_SLOTS; ++slot) sum += skillOf(a, slot).*trait;
    return sum;
}

int gathered(const SkillEffects& fx, Resource resource) { return countOf(fx, resource); }

/** Everything a hero has gathered goes at once; each point counts, and friends within the radius share healing and shield. */
void WorldSim::spendGathered(Actor& owner, const EvolvedMoment& m, const AbilityTrigger& t) {
    const float points = float(std::exchange(countOf(owner.fx, t.resource), 0));
    if (points <= 0) return;
    AbilityTrigger blast = t;
    blast.damage *= points;
    if (blast.damage > 0)
        for (Actor& o : actors_)
            if (hostileTo(owner, o) && o.alive() && gapBetween(m.where, o) <= t.radius) evolvedHit(owner, o, m, blast);
    for (Actor& o : actors_) {
        if (o.id != owner.id && (t.radius <= 0 || !stoodBy(owner, o) || gapBetween(m.where, o) > t.radius)) continue;
        if (t.heal > 0) mend(owner, o, t.heal * points * m.share * healingOf(owner), m.def);
        if (t.amount > 0) grantShield(o, t.amount * points, SPEND_SHIELD_SECONDS);
    }
    float& cooldown = owner.cooldown[size_t(m.slot)];
    cooldown = std::max(0.0f, cooldown - t.seconds * points);
}

void WorldSim::slowDown(Actor& o, float share) {
    if (share <= 0 || predicting_ || !o.alive() || steadfast(o) || heroic(o)) return;
    o.fx.slow = std::max(o.fx.slowTime > 0 ? o.fx.slow : 0.0f, share);
    o.fx.slowTime = std::max(o.fx.slowTime, SLOWED_FOR);
}

void WorldSim::guardThreads(Actor& owner) {
    SkillEffects& fx = owner.fx;
    for (int k = 1; k < fx.threadCount; ++k) {
        const ThreadAnchor& thread = fx.threads[size_t(k)];
        if (!thread.tied) continue;
        const SkillDef& sk = abilityDef(thread.from, thread.build);
        const Vec2 from = flat(fx.threads[size_t(k) - 1].at), to = flat(thread.at);
        if (sk.threadHaste > 0 && distanceToSegment(flat(owner.anim.pos), from, to) <= BESIDE_A_THREAD) {
            fx.haste = fx.hasteTime > 0 ? std::max(fx.haste, sk.threadHaste) : sk.threadHaste;
            fx.hasteTime = std::max(fx.hasteTime, SPRINTS_ON);
        }
        if (sk.threadSlow <= 0) continue;
        for (Actor& o : actors_)
            if (hostileTo(owner, o) && distanceToSegment(flat(o.anim.pos), from, to) <= NEAR_A_THREAD) slowDown(o, sk.threadSlow);
    }
}

float WorldSim::flankedHarm(const Actor* attacker, const Actor& target, float amount) const {
    if (!attacker || attacker->fx.shadeTime <= 0 || !hostileTo(*attacker, target)) return amount;
    const float gain = abilityDef(attacker->fx.shadeFrom, attacker->fx.shadeBuild).flanking;
    if (gain <= 0) return amount;
    const Vec2 fromHero = unitOr(flat(target.anim.pos) - flat(attacker->anim.pos), {0, 1}), toShade = unitOr(flat(attacker->fx.shadePos) - flat(target.anim.pos), {0, 1});
    return dot(fromHero, toShade) >= FLANKED_COSINE ? amount * (1.0f + gain) : amount;
}

float WorldSim::thornsSoften(const Actor& target, float amount) const {
    if (target.fx.thorns <= 0 || !heroic(target)) return amount;
    return amount * (1.0f - std::min(MOST_THORN_GUARD, traitOf(target, &SkillDef::thornGuard) * float(target.fx.thorns)));
}

bool WorldSim::blownAside(Actor& target, int attackerId, float amount) {
    if (target.fx.gusts < MAX_GUSTS || !heroic(target) || amount <= 0 || traitOf(target, &SkillDef::gustDodge) <= 0) return false;
    target.fx.gusts = 0;
    events_.push_back({CombatEvent::PerfectDodge, attackerId, target.id, amount, target.anim.pos + Vec3{0, 1.1f, 0}});
    return true;
}

void WorldSim::windOfDodge(Actor& a) {
    if (!heroic(a)) return;
    a.fx.gusts = std::min(MAX_GUSTS, a.fx.gusts + int(traitOf(a, &SkillDef::gustOnDodge)));
}

void WorldSim::scareOff(const Actor& owner, Actor& o, const SkillDef& sk) {
    if (sk.toxinScare <= 0 || steadfast(o) || heroic(o) || o.kind == EnemyKind::Brute || o.dashTime > 0) return;
    shove(o, flat(o.anim.pos) - flat(owner.anim.pos), sk.toxinScare, SCARED_SECONDS);
}

}  // namespace game
