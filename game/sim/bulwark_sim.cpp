#include <algorithm>
#include <cmath>
#include <utility>

#include "game/content/ability_effects.hpp"
#include "game/sim/ability_movement.hpp"
#include "game/sim/world_sim.hpp"

namespace game {
using namespace mm;

namespace {
constexpr float STOPPED_SHARE = 0.35f, CRASH_GAP = 0.25f, CRASH_STUN = 0.7f, STEADFAST_SHARE = 0.5f;

Vec2 flat(Vec3 p) { return {p.x, p.z}; }
bool hostileTo(const Actor& a, const Actor& o) { return o.faction != a.faction && o.reachable() && o.instance == a.instance; }
float bodyRadius(const Actor& a) { return std::max(ACTOR_RADIUS * a.anim.scale, colossalGirth(a)); }

void strengthen(float& value, float& left, float amount, float seconds) {
    value = left > 0 ? std::max(value, amount) : amount;
    left = std::max(left, seconds);
}
}  // namespace

void WorldSim::hurl(const Actor& by, Actor& o, const SkillDef& sk, int slot) {
    if (predicting_ || sk.slam <= 0 || o.dashTime <= 0 || !o.alive()) return;
    o.fx.hurl = {by.id, slot, sk.id, sk.build, sk.slam * outgoing(by), flat(o.anim.pos), true};
}

/** A thrown body crashes once: into whoever stands in its way, or into whatever stops it before its flight is over. */
void WorldSim::updateHurled(float dt) {
    crashes_.clear();
    for (Actor& a : actors_) {
        Hurl& h = a.fx.hurl;
        if (!h.active()) continue;
        if (a.dashTime <= 0 || !a.alive() || heldInIce(a)) {
            h = {};
            continue;
        }
        const Vec2 at = flat(a.anim.pos);
        const float expected = h.fresh ? 0.0f : a.dashSpeed * dt;
        const auto standsInTheWay = [&](const Actor& o) {
            const Vec2 way = flat(o.anim.pos) - at;
            return o.id != a.id && o.faction == a.faction && o.reachable() && o.instance == a.instance && dot(way, a.dashDir) > 0 && length(way) < bodyRadius(a) + bodyRadius(o) + CRASH_GAP;
        };
        const auto other = std::find_if(actors_.begin(), actors_.end(), standsInTheWay);
        const bool struck = other != actors_.end(), stopped = expected > 0 && length(at - h.last) < STOPPED_SHARE * expected;
        h.last = at;
        h.fresh = false;
        if (!struck && !stopped) continue;
        crashes_.push_back({a.id, struck ? other->id : 0, h, a.anim.pos, a.dashDir});
        h = {};
    }
    for (const Crash& c : crashes_) crash(c);
}

void WorldSim::crash(const Crash& c) {
    if (!find(c.hurl.by)) return;
    const SkillDef& sk = abilityDef(c.hurl.from, c.hurl.build);
    for (const int id : {c.body, c.against}) {
        Actor* o = id ? find(id) : nullptr;
        Actor* by = find(c.hurl.by);
        if (!o || !o->alive() || !by) continue;
        if (id == c.body) o->dashTime = 0;
        flourish(BodyFlourish::Slammed, *by, *o);
        damageFrom(c.hurl.by, c.at, *o, c.hurl.damage, sk.threat, false);
        applyControl(c.hurl.by, *o, CRASH_STUN, 0, 0, 0, {});
    }
    if (Actor* by = find(c.hurl.by)) raise(*by, TriggerEvent::Slammed, {sk, c.hurl.slot, c.at, c.way, c.body, 0, 1});
}

void WorldSim::holdPressure(Actor& a, float blocked) const {
    const SkillDef* sk = runningAbility(a);
    if (!sk || !sk->store.active() || a.ability.released) return;
    a.ability.stored = std::min(a.ability.stored + blocked * sk->store.share, sk->store.most);
}

/** What the raised shield has swallowed, as a further share of the ability's own blow; it is spent afterwards. */
float WorldSim::releasedPressure(Actor& a, const SkillDef& sk) {
    const float stored = std::exchange(a.ability.stored, 0.0f), blow = sk.damage * outgoing(a);
    return blow > 0 ? stored / blow : 0.0f;
}

void WorldSim::lessen(const Actor& owner, const EvolvedMoment& m, const AbilityTrigger& t) {
    const mm::Element look = abilityElement(m.def, t.source);
    for (Actor& o : actors_) {
        const bool reached = t.radius > 0 ? length(flat(o.anim.pos) - flat(m.where)) <= t.radius + bodyRadius(o) : o.id == m.subject;
        if (!reached || !hostileTo(owner, o)) continue;
        const float amount = t.amount * (steadfast(o) ? STEADFAST_SHARE : 1.0f);
        if (t.effect == TriggerEffect::Melt) strengthen(o.fx.melt, o.fx.meltTime, amount, t.seconds), o.fx.meltLook = look;
        else strengthen(o.fx.weak, o.fx.weakTime, amount, t.seconds), o.fx.weakLook = look;
    }
}

void WorldSim::standTogether(const Actor& owner, const EvolvedMoment& m, const AbilityTrigger& t) {
    for (Actor& o : actors_) {
        if (!stoodBy(owner, o) || length(flat(o.anim.pos) - flat(m.where)) > t.radius) continue;
        if (t.effect == TriggerEffect::Undying) o.fx.undyingTime = std::max(o.fx.undyingTime, t.seconds);
        else if (o.id != owner.id) o.fx.bondTo = owner.id, strengthen(o.fx.bond, o.fx.bondTime, t.amount, t.seconds);
    }
}

/** The guardian takes a share of every blow behind his own guard; blows he shares never travel on. */
float WorldSim::shareBurden(int attackerId, Vec3 from, const Actor& ward, float amount) {
    if (ward.fx.bondTime <= 0 || amount <= 0) return amount;
    Actor* guardian = find(ward.fx.bondTo);
    if (!guardian || !guardian->alive() || guardian->instance != ward.instance) return amount;
    const float carried = amount * ward.fx.bond;
    damageFrom(attackerId, from, *guardian, carried, 1.0f, false, true);
    return amount - carried;
}

void WorldSim::tickBulwark(Actor& a, float dt) {
    for (float* left : {&a.fx.meltTime, &a.fx.weakTime, &a.fx.bondTime, &a.fx.undyingTime}) *left = std::max(0.0f, *left - dt);
}

}  // namespace game
