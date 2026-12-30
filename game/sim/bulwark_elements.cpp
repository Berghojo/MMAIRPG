#include <algorithm>
#include <cmath>
#include <iterator>
#include <utility>
#include <vector>

#include "game/sim/ability_movement.hpp"
#include "game/sim/world_sim.hpp"

namespace game {
using namespace mm;

namespace {
constexpr float CLASH_SECONDS = 0.22f, CLASH_STUN = 0.8f, CLASH_APART = 0.15f;
constexpr float REST_CHARGE_SECONDS = 4.0f;
constexpr float UNDERTOW_WEAKEST = 0.4f, FULL_UNDERTOW = 150.0f;
constexpr float THORNS_LAST = 20.0f, SECONDS_PER_HELD_THORN = 0.4f;
constexpr int MOST_IN_CURRENT = 6;

Vec2 flat(Vec3 p) { return {p.x, p.z}; }
bool hostileTo(const Actor& a, const Actor& o) { return o.faction != a.faction && o.reachable() && o.instance == a.instance; }
float bodyRadius(const Actor& a) { return std::max(ACTOR_RADIUS * a.anim.scale, colossalGirth(a)); }
float gapBetween(const Actor& a, const Actor& b) { return std::max(0.0f, length(flat(b.anim.pos) - flat(a.anim.pos)) - bodyRadius(a) - bodyRadius(b)); }
bool rooted(const Actor& a) { return steadfast(a) || heldInIce(a); }
bool chargedBy(const Actor& o, int by) { return o.fx.polarTime > 0 && o.fx.polarBy == by; }

float thornDamageOf(const Actor& a) {
    float most = 0;
    for (int slot = 0; slot < SKILL_SLOTS; ++slot) most = std::max(most, skillOf(a, slot).thorn);
    return most;
}

bool holdsShield(const Actor& a) {
    const SkillDef* sk = runningAbility(a);
    return sk && sk->store.active() && !a.ability.released;
}

void growThorns(Actor& a, int count, int slot) {
    a.fx.thorns = std::min(MAX_THORNS, a.fx.thorns + count);
    a.fx.thornTime = THORNS_LAST;
    a.fx.thornSlot = slot;
}
}  // namespace

bool WorldSim::wouldCharge(const Actor& owner, const EvolvedMoment& m) const {
    const auto subject = std::find_if(actors_.begin(), actors_.end(), [&](const Actor& o) { return o.id == m.subject; });
    return subject == actors_.end() || !hostileTo(owner, *subject) || !chargedBy(*subject, owner.id);
}

void WorldSim::polarize(const Actor& owner, const EvolvedMoment& m, const AbilityTrigger& t) {
    const float damage = t.damage * outgoing(owner) * m.share;
    const auto charge = [&](Actor& o) {
        SkillEffects& fx = o.fx;
        fx.polarDamage = chargedBy(o, owner.id) ? std::max(fx.polarDamage, damage) : damage;
        fx.polarTime = t.seconds, fx.polarRadius = t.radius, fx.polarBy = owner.id, fx.polarSlot = m.slot;
        fx.polarRested = false;
    };
    if (Actor* subject = find(m.subject); subject && hostileTo(owner, *subject)) return charge(*subject);
    std::vector<std::pair<float, int>> near;
    for (const Actor& o : actors_) {
        const float distance = length(flat(o.anim.pos) - flat(m.where));
        if (hostileTo(owner, o) && !chargedBy(o, owner.id) && distance <= t.radius + bodyRadius(o)) near.push_back({distance, o.id});
    }
    std::sort(near.begin(), near.end());
    for (int k = 0; k < std::min(t.count, int(near.size())); ++k) charge(*find(near[size_t(k)].second));
}

void WorldSim::drawTogether(Actor& a, Actor& b) {
    const Vec2 towards = unitOr(flat(b.anim.pos) - flat(a.anim.pos), {0, 1});
    const bool keepsA = rooted(a), keepsB = rooted(b);
    const float gap = std::max(0.0f, gapBetween(a, b) - CLASH_APART);
    const float wayOfA = keepsA ? 0.0f : keepsB ? gap : 0.5f * gap, wayOfB = keepsB ? 0.0f : keepsA ? gap : 0.5f * gap;
    if (wayOfA > 0) shove(a, towards, wayOfA, CLASH_SECONDS);
    if (wayOfB > 0) shove(b, towards * -1.0f, wayOfB, CLASH_SECONDS);
    const Vec3 meet = keepsA ? a.anim.pos : keepsB ? b.anim.pos : (a.anim.pos + b.anim.pos) * 0.5f;
    clashes_.push_back({a.id, b.id, a.fx.polarBy, std::max(a.fx.polarDamage, b.fx.polarDamage), a.fx.polarSlot, b.fx.polarSlot, meet, CLASH_SECONDS, a.fx.polarRested || b.fx.polarRested});
    a.fx.polarTime = 0, b.fx.polarTime = 0;
}

void WorldSim::pairCharged() {
    for (Actor& a : actors_) {
        if (a.fx.polarTime <= 0 || !a.alive() || !a.reachable()) continue;
        Actor* partner = nullptr;
        float nearest = 0;
        for (Actor& b : actors_) {
            if (b.id == a.id || !b.reachable() || b.instance != a.instance || !chargedBy(b, a.fx.polarBy)) continue;
            const float gap = gapBetween(a, b);
            if (gap <= std::max(a.fx.polarRadius, b.fx.polarRadius) && (!partner || gap < nearest)) partner = &b, nearest = gap;
        }
        if (partner) drawTogether(a, *partner);
    }
}

void WorldSim::resolveClash(const Clash& c) {
    for (const int id : {c.first, c.second}) {
        Actor *by = find(c.by), *o = id ? find(id) : nullptr;
        if (!by || !o || !o->alive()) continue;
        const float threat = skillOf(*by, c.slot).threat;
        const float harm = c.damage * (o->fx.stunTime > 0 ? 1.0f + skillOf(*by, c.slot).polarStunned : 1.0f);
        flow(BodyFlourish::Clash, *by, c.at, o->anim.pos, id);
        damageFrom(c.by, c.at, *o, harm, threat, false);
        if (Actor* struck = find(id); struck && struck->alive()) applyControl(c.by, *struck, CLASH_STUN, 0, 0, 0, {});
    }
    keepRestCharge(c);
    answerClash(c, c.slot);
    if (c.otherSlot != c.slot) answerClash(c, c.otherSlot);
}

void WorldSim::keepRestCharge(const Clash& c) {
    const Actor* by = find(c.by);
    Actor* o = find(c.first);
    const float share = by && !c.rested ? skillOf(*by, c.slot).polarRest : 0.0f;
    if (share <= 0 || !o || !o->alive()) return;
    SkillEffects& fx = o->fx;
    fx.polarDamage = c.damage * share, fx.polarTime = REST_CHARGE_SECONDS;
    fx.polarBy = c.by, fx.polarSlot = c.slot, fx.polarRested = true;
}

void WorldSim::answerClash(const Clash& c, int slot) {
    Actor* by = find(c.by);
    if (!by) return;
    const Vec2 way = unitOr(flat(c.at) - flat(by->anim.pos), {std::sin(by->anim.yaw), std::cos(by->anim.yaw)});
    raise(*by, TriggerEvent::Clashed, {skillOf(*by, slot), slot, c.at, way, c.first, 0, 1});
}

void WorldSim::layCurrent(Actor& owner, const EvolvedMoment& m, const AbilityTrigger& t) {
    std::vector<std::pair<float, int>> near;
    int members = 0;
    for (const Actor& o : actors_) {
        const bool mine = o.fx.currentBy == owner.id && o.fx.currentTime > 0;
        if (mine && o.alive()) ++members;
        if (mine || !hostileTo(owner, o)) continue;
        const float distance = o.id == m.subject ? 0.0f : length(flat(o.anim.pos) - flat(m.where));
        if (distance <= t.radius + bodyRadius(o)) near.push_back({distance, o.id});
    }
    std::sort(near.begin(), near.end());
    near.resize(std::min(near.size(), size_t(std::max(0, MOST_IN_CURRENT - members))));
    SkillEffects& own = owner.fx;
    if (near.empty() && own.undertowTime <= 0) return;
    if (own.undertowTime <= 0) own.undertowTime = t.seconds, own.undertowCarried = 0, own.undertowSlots = 0, own.undertowShare = 0;
    own.undertowSlots |= uint8_t(1u << m.slot);
    own.undertowShare = std::max(own.undertowShare, t.amount);
    for (const auto& [distance, id] : near) find(id)->fx.currentBy = owner.id;
    for (Actor& o : actors_)
        if (o.fx.currentBy == owner.id) o.fx.currentTime = own.undertowTime, o.fx.currentShare = own.undertowShare, o.fx.currentSlow = std::max(o.fx.currentSlow, m.def.currentSlow);
}

void WorldSim::feedCurrent(int attackerId, const Actor& target, float amount) {
    if (target.fx.currentTime <= 0 || amount <= 0) return;
    ripples_.push_back({target.fx.currentBy, attackerId, target.id, amount, target.anim.pos});
}

void WorldSim::updateRipples() {
    flowingRipples_.clear();
    for (const Ripple& r : ripples_) {
        const auto same = std::find_if(flowingRipples_.begin(), flowingRipples_.end(), [&](const Ripple& o) { return o.owner == r.owner && o.attacker == r.attacker; });
        if (same == flowingRipples_.end()) flowingRipples_.push_back(r);
        else if (r.amount > same->amount) *same = r;
    }
    ripples_.clear();
    std::vector<int> reached;
    for (const Ripple& r : flowingRipples_) {
        reached.clear();
        for (const Actor& o : actors_)
            if (o.fx.currentBy == r.owner && o.id != r.victim && o.alive() && o.reachable()) reached.push_back(o.id);
        for (const int id : reached) {
            Actor *owner = find(r.owner), *o = find(id);
            if (!owner || !o || !o->alive()) continue;
            const float passed = r.amount * o->fx.currentShare;
            owner->fx.undertowCarried += passed;
            flow(BodyFlourish::Ripple, *owner, r.from, o->anim.pos, id);
            damageFrom(r.attacker, r.from, *o, passed, 0.0f, false, true);
        }
    }
}

void WorldSim::endCurrent(int ownerId) {
    Actor* owner = find(ownerId);
    if (!owner || !owner->alive()) return;
    const Actor* closest = nullptr;
    for (const Actor& o : actors_)
        if (o.fx.currentBy == ownerId && o.alive() && o.reachable() && (!closest || length(flat(o.anim.pos) - flat(owner->anim.pos)) < length(flat(closest->anim.pos) - flat(owner->anim.pos)))) closest = &o;
    const Vec3 where = closest ? closest->anim.pos : owner->anim.pos;
    const int subject = closest ? closest->id : 0;
    for (Actor& o : actors_)
        if (o.fx.currentBy == ownerId) o.fx.currentBy = 0, o.fx.currentTime = 0, o.fx.currentShare = 0;
    const float strength = UNDERTOW_WEAKEST + (1.0f - UNDERTOW_WEAKEST) * std::min(1.0f, owner->fx.undertowCarried / FULL_UNDERTOW);
    const unsigned slots = owner->fx.undertowSlots;
    owner->fx.undertowCarried = 0, owner->fx.undertowSlots = 0;
    flow(BodyFlourish::Undertow, *owner, owner->anim.pos, where, subject);
    for (int slot = 0; slot < SKILL_SLOTS; ++slot) {
        Actor* by = find(ownerId);
        if (!by || (slots & (1u << slot)) == 0) continue;
        const Vec2 way = unitOr(flat(where) - flat(by->anim.pos), {std::sin(by->anim.yaw), std::cos(by->anim.yaw)});
        raise(*by, TriggerEvent::Undertow, {skillOf(*by, slot), slot, where, way, subject, 0, strength});
    }
}

void WorldSim::thornsGrow(Actor& a, const EvolvedMoment& m, int count) { growThorns(a, count, m.slot); }

void WorldSim::bristle(Actor& owner, const EvolvedMoment& m, const AbilityTrigger& t) {
    AbilityTrigger volley = t;
    volley.damage = t.damage * float(std::exchange(owner.fx.thorns, 0));
    if (volley.damage <= 0) return;
    for (Actor& o : actors_)
        if (hostileTo(owner, o) && length(flat(o.anim.pos) - flat(m.where)) <= t.radius + bodyRadius(o)) evolvedHit(owner, o, m, volley);
}

void WorldSim::prickBack(Actor& target, int attackerId) {
    if (target.fx.thorns <= 0 || !heroic(target) || attackerId == target.id) return;
    const Actor* attacker = find(attackerId);
    if (!attacker || !hostileTo(target, *attacker)) return;
    --target.fx.thorns;
    pricks_.push_back({target.id, attackerId});
}

void WorldSim::updatePricks() {
    stinging_.clear();
    stinging_.swap(pricks_);
    for (const Prick& p : stinging_) {
        Actor *hero = find(p.hero), *attacker = find(p.attacker);
        if (!hero || !attacker || !attacker->alive()) continue;
        const float harmed = thornDamageOf(*hero) * outgoing(*hero);
        const int slot = hero->fx.thornSlot;
        flow(BodyFlourish::ThornStrike, *hero, hero->anim.pos, attacker->anim.pos, p.attacker);
        const Vec3 at = attacker->anim.pos;
        const Vec2 way = unitOr(flat(at) - flat(hero->anim.pos), {std::sin(hero->anim.yaw), std::cos(hero->anim.yaw)});
        damageFrom(p.hero, hero->anim.pos, *attacker, harmed, 1.0f, false, true);
        if (Actor* by = find(p.hero)) raise(*by, TriggerEvent::ThornStruck, {skillOf(*by, slot), slot, at, way, p.attacker, 0, 1});
    }
}

void WorldSim::tickBulwarkElements(Actor& a, float dt) {
    SkillEffects& fx = a.fx;
    if (!a.alive()) {
        fx.thorns = 0, fx.thornGrow = 0, fx.undertowTime = 0, fx.undertowSlots = 0, fx.polarTime = 0, fx.currentTime = 0;
        return;
    }
    if (fx.polarTime > 0 && (fx.polarTime -= dt) <= 0) {
        fx.polarTime = 0;
        if (steadfast(a) && !predicting_) clashes_.push_back({a.id, 0, fx.polarBy, fx.polarDamage, fx.polarSlot, fx.polarSlot, a.anim.pos, 0, true});
    }
    fx.currentTime = std::max(0.0f, fx.currentTime - dt);
    if (fx.currentTime > 0) slowDown(a, fx.currentSlow);
    else fx.currentSlow = 0;
    if (fx.undertowTime > 0 && (fx.undertowTime -= dt) <= 0) {
        fx.undertowTime = 0;
        if (!predicting_) undertows_.push_back(a.id);
    }
    if (fx.thornTime > 0 && (fx.thornTime -= dt) <= 0) fx.thornTime = 0, fx.thorns = 0;
    if (!heroic(a) || !holdsShield(a) || thornDamageOf(a) <= 0) {
        fx.thornGrow = 0;
        return;
    }
    if ((fx.thornGrow += dt) < SECONDS_PER_HELD_THORN) return;
    fx.thornGrow -= SECONDS_PER_HELD_THORN;
    growThorns(a, 1, a.ability.slot);
}

void WorldSim::updateBulwarkElements(float dt) {
    if (predicting_) return;
    pairCharged();
    for (Clash& c : clashes_) c.fuse -= dt;
    ringingClashes_.clear();
    std::copy_if(clashes_.begin(), clashes_.end(), std::back_inserter(ringingClashes_), [](const Clash& c) { return c.fuse <= 0; });
    std::erase_if(clashes_, [](const Clash& c) { return c.fuse <= 0; });
    for (const Clash& c : ringingClashes_) resolveClash(c);
    updateRipples();
    updatePricks();
    std::vector<int> ending;
    ending.swap(undertows_);
    for (const int id : ending) endCurrent(id);
}

}  // namespace game
