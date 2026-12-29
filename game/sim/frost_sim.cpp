#include <algorithm>
#include <cmath>
#include <iterator>
#include <utility>

#include "game/sim/ability_movement.hpp"
#include "game/sim/world_sim.hpp"

namespace game {
using namespace mm;

namespace {
constexpr float FROST_LASTS = 6.0f, SLOW_PER_FROST = 0.15f, FROST_SLOW_SECONDS = 3.0f, FROZEN_SECONDS = 2.5f, THAWED_SECONDS = 4.0f, ICE_SETTLES = 0.35f;
constexpr float RIMED_SLOW = 0.3f, SPLINTER_FUSE = 0.05f, SPLINTER_DAMAGE = 30.0f, STEADFAST_SPLINTER_DAMAGE = 110.0f, SPLINTER_AROUND = 10.0f, SPLINTER_RADIUS = 3.5f, SPLINTER_SHIELD = 6.0f, SPLINTER_SHIELD_RADIUS = 8.0f;
constexpr float SHIELD_LASTS = 5.0f, TAUNT_BEAT = 0.5f, DECOY_TOUGHNESS = 2.0f, STRUCK_UP_CLOSE = 4.5f, SWAP_SETTLES = 0.3f;
constexpr float STILL_GRIP = 0.12f, STILL_BOSS_SLOW = 0.7f, SHEATHE_SECONDS = 0.45f;

Vec2 flat(Vec3 p) { return {p.x, p.z}; }
Vec2 headingOf(float yaw) { return {std::sin(yaw), std::cos(yaw)}; }
bool hostileTo(const Actor& a, const Actor& o) { return o.faction != a.faction && o.reachable() && o.instance == a.instance; }
float gapBetween(Vec3 at, const Actor& o) { return length(flat(o.anim.pos) - flat(at)) - std::max(ACTOR_RADIUS * o.anim.scale, colossalGirth(o)); }
}  // namespace

bool steadfast(const Actor& a) { return a.kind == EnemyKind::Boss || a.colossal != NOT_COLOSSAL; }
bool heldInIce(const Actor& a) { return a.decoy.active() || ((a.fx.frozenTime > 0 || a.fx.stillTime > 0) && !steadfast(a)); }
bool stoodBy(const Actor& a, const Actor& o) {
    return o.faction == a.faction && o.instance == a.instance && o.alive() && (o.slot >= 0 || o.id == a.id || o.ally.active());
}

void WorldSim::addFrost(const Actor& by, Actor& o, int points) {
    SkillEffects& fx = o.fx;
    if (predicting_ || points <= 0 || !hostileTo(by, o) || fx.frozenTime > 0 || fx.thawTime > 0) return;
    fx.frost += points;
    fx.frostTime = FROST_LASTS;
    if (fx.frost >= FROST_TO_FREEZE) {
        freeze(by, o, FROZEN_SECONDS, AbilityId::None);
        if (steadfast(o)) shatter(by.id, o);
        return;
    }
    if (!steadfast(o)) applyControl(by.id, o, 0, SLOW_PER_FROST * float(fx.frost), FROST_SLOW_SECONDS, 0, {});
}

/** Bosses and titans keep moving under the ice. Three points of frost burst on them at once and far harder, since they cannot be held. */
void WorldSim::freeze(const Actor& by, Actor& o, float seconds, AbilityId from) {
    SkillEffects& fx = o.fx;
    if (predicting_ || !hostileTo(by, o) || fx.thawTime > 0) return;
    fx.frost = 0, fx.frostTime = 0;
    if (fx.frozenTime <= 0) {
        fx.iceSettles = ICE_SETTLES;
        flourish(BodyFlourish::Frozen, by, o);
    }
    fx.frozenTime = std::max(fx.frozenTime, seconds);
    fx.frozenBy = by.id, fx.frozenFrom = from;
    if (steadfast(o)) fx.slow = std::max(fx.slowTime > 0 ? fx.slow : 0.0f, RIMED_SLOW), fx.slowTime = std::max(fx.slowTime, seconds);
    else applyControl(by.id, o, fx.frozenTime, 0, 0, 0, {});
}

/** The blow of an ability breaks the ice, but no ability breaks what it has just frozen itself. */
bool WorldSim::breaksIce(const Actor& by, const Actor& o, const SkillDef& sk) const {
    return !predicting_ && o.fx.frozenTime > 0 && o.fx.stillTime <= 0 && o.fx.iceSettles <= 0 && !(o.fx.frozenBy == by.id && o.fx.frozenFrom == sk.id);
}

/** The splinters fly a moment later, outside of the loop that dealt the blow. */
void WorldSim::shatter(int by, Actor& o) {
    SkillEffects& fx = o.fx;
    if (predicting_ || fx.frozenTime <= 0 || fx.stillTime > 0) return;
    fx.frozenTime = 0, fx.frost = 0;
    fx.thawTime = THAWED_SECONDS;
    if (!steadfast(o)) fx.stunTime = 0;
    splinters_.push_back({o.id, by, o.anim.pos, SPLINTER_FUSE});
    if (const Actor* cause = find(by)) flourish(BodyFlourish::Shattered, *cause, o);
}

void WorldSim::updateSplinters(float dt) {
    for (Splinter& s : splinters_) s.fuse -= dt;
    flyingSplinters_.clear();
    std::copy_if(splinters_.begin(), splinters_.end(), std::back_inserter(flyingSplinters_), [](const Splinter& s) { return s.fuse <= 0; });
    std::erase_if(splinters_, [](const Splinter& s) { return s.fuse <= 0; });
    for (const Splinter& s : flyingSplinters_) {
        const Actor* by = find(s.by);
        if (!by) continue;
        const float power = outgoing(*by);
        if (Actor* victim = find(s.victim); victim && victim->alive()) damageFrom(s.by, s.at, *victim, (steadfast(*victim) ? STEADFAST_SPLINTER_DAMAGE : SPLINTER_DAMAGE) * power, 1.0f, false);
        for (Actor& o : actors_) {
            if (stoodBy(*by, o) && length(flat(o.anim.pos) - flat(s.at)) <= SPLINTER_SHIELD_RADIUS) grantShield(o, SPLINTER_SHIELD, SHIELD_LASTS);
            if (o.id == s.victim || !hostileTo(*by, o) || gapBetween(s.at, o) > SPLINTER_RADIUS) continue;
            damageFrom(s.by, s.at, o, SPLINTER_AROUND * power, 1.0f, false);
            addFrost(*by, o, 1);
        }
    }
}

void WorldSim::tickFrost(Actor& a, float dt) {
    SkillEffects& f = a.fx;
    f.sheatheTime = std::max(0.0f, f.sheatheTime - dt);
    if (f.stillTime > 0) {
        if ((f.stillTime -= dt) <= 0) releaseCracks(a, a.anim.pos);
        return;
    }
    if (f.frostTime > 0 && (f.frostTime -= dt) <= 0) f.frost = 0;
    f.frostPause = std::max(0.0f, f.frostPause - dt);
    f.iceSettles = std::max(0.0f, f.iceSettles - dt);
    f.thawTime = std::max(0.0f, f.thawTime - dt);
    f.glideTime = std::max(0.0f, f.glideTime - dt);
    if (f.frozenTime > 0 && (f.frozenTime -= dt) <= 0) f.frozenTime = 0, f.thawTime = THAWED_SECONDS;
}

void WorldSim::chill(const Actor& owner, const EvolvedMoment& m, const AbilityTrigger& t) {
    const auto reach = [&](Actor& o) {
        if (t.effect == TriggerEffect::Freeze) freeze(owner, o, t.seconds, m.def.id);
        else addFrost(owner, o, t.count);
    };
    if (t.radius <= 0) {
        if (Actor* o = find(m.subject); o && hostileTo(owner, *o)) reach(*o);
        return;
    }
    for (Actor& o : actors_)
        if (hostileTo(owner, o) && gapBetween(m.where, o) <= t.radius) reach(o);
}

/** The spirit steps onto everyone who stands with the hero, defenders of the district included. */
void WorldSim::shareArmor(const Actor& owner, const EvolvedMoment& m, float radius) {
    for (Actor& o : actors_) {
        if (o.id == owner.id || !stoodBy(owner, o) || length(flat(o.anim.pos) - flat(m.where)) > radius) continue;
        raiseArmor(o, m.def, m.slot);
        o.fx.armorBy = owner.id;
    }
}

/** Once per use: a shield, and whatever slowed them falls off. */
void WorldSim::relieve(Actor& owner, const EvolvedMoment& m, const AbilityTrigger& t) {
    std::vector<int>& served = owner.ability.relieved;
    for (Actor& o : actors_) {
        if (!stoodBy(owner, o) || length(flat(o.anim.pos) - flat(m.where)) > t.radius || std::find(served.begin(), served.end(), o.id) != served.end()) continue;
        served.push_back(o.id);
        grantShield(o, t.amount, t.seconds > 0 ? t.seconds : SHIELD_LASTS);
        o.fx.slowTime = o.fx.slow = o.fx.stallTime = 0;
    }
}

/** Everyone near the stance has a parry of their own; each attack it undoes also lets the stance answer. */
void WorldSim::shelterAllies(const Actor& guardian, const SkillDef& sk) {
    if (predicting_ || sk.shelter <= 0) return;
    for (Actor& o : actors_) {
        if (o.id == guardian.id || !stoodBy(guardian, o) || length(flat(o.anim.pos) - flat(guardian.anim.pos)) > sk.shelter) continue;
        o.fx.parryTime = std::max(o.fx.parryTime, sk.guardTime + sk.charge.seconds);
        o.fx.parryBy = guardian.id;
    }
}

/** A blow against a body in the spirit armour comes back to whoever stands close enough to have struck it. */
void WorldSim::answerFromArmor(Actor& struck, int attacker) {
    if (struck.fx.armorTime <= 0) return;
    const Actor* by = find(attacker);
    if (by && hostileTo(struck, *by) && gapBetween(struck.anim.pos, *by) <= STRUCK_UP_CLOSE) raiseArmored(struck, TriggerEvent::ArmorStruck, *by);
}

/** Whoever comes too close joins the standstill; bosses and titans only wade through it. */
void WorldSim::holdStill(const AbilityZone& z, Actor& owner, const ZoneDef& def) {
    const float left = def.fuse - z.time;
    if (left <= SHEATHE_SECONDS) owner.fx.sheatheTime = STILL_GRIP;
    if (predicting_) return;
    for (Actor& o : actors_) {
        if (!hostileTo(owner, o) || !o.alive() || gapBetween(z.pos, o) > def.radius) continue;
        if (steadfast(o)) o.fx.slow = std::max(o.fx.slowTime > 0 ? o.fx.slow : 0.0f, STILL_BOSS_SLOW), o.fx.slowTime = std::max(o.fx.slowTime, STILL_GRIP);
        else if (o.fx.stillTime <= 0) applyControl(owner.id, o, left, 0, 0, 0, {});
        else o.fx.stunTime = std::max(o.fx.stunTime, STILL_GRIP);
        o.fx.stillTime = STILL_GRIP;
    }
}

/** Everything the bodies held back breaks out at the same moment, each share in the name of who dealt it. */
void WorldSim::breakStillness(AbilityZone& z, Actor& owner, const SkillDef& sk) {
    z.blasted = true;
    if (predicting_) return;
    const ZoneDef& def = zoneDef(sk, z.part);
    announceEcho(z, owner, sk);
    for (Actor& o : actors_) {
        if (!hostileTo(owner, o) || !o.alive() || o.fx.stillTime <= 0 || gapBetween(z.pos, o) > def.radius) continue;
        flourish(BodyFlourish::Shattered, owner, o);
        damageFrom(owner.id, z.pos, o, def.damage * outgoing(owner), 1.0f, false);
        releaseCracks(o, z.pos);
    }
    for (Projectile& pr : projectiles_) {
        if (pr.from == owner.faction || length(flat(pr.pos) - flat(z.pos)) > def.radius) continue;
        pr.left = 0;
        events_.push_back({CombatEvent::Impact, pr.owner, 0, 0, pr.pos, pr.skill});
    }
}

bool WorldSim::gathersInCracks(Actor& target, int attacker, float amount, Vec3 at) {
    if (target.fx.stillTime <= 0) return false;
    auto& cracks = target.fx.cracks;
    auto share = std::find_if(cracks.begin(), cracks.end(), [&](const CrackShare& c) { return c.amount <= 0 || c.by == attacker; });
    if (share == cracks.end()) share = std::prev(cracks.end());
    else share->by = attacker;
    share->amount += amount;
    events_.push_back({CombatEvent::Cracked, attacker, target.id, amount, at});
    return true;
}

void WorldSim::releaseCracks(Actor& o, Vec3 from) {
    o.fx.stillTime = 0;
    for (const CrackShare& c : std::exchange(o.fx.cracks, {}))
        if (c.amount > 0 && o.alive()) harm(c.by, from, o, c.amount, true, false);
}

bool WorldSim::heldInStillness(const Projectile& pr) const {
    return std::any_of(zones_.begin(), zones_.end(), [&](const AbilityZone& z) {
        if (z.kind != ZoneKind::Stillness || z.blasted) return false;
        const Actor* owner = find(z.owner);
        return owner && owner->faction != pr.from && length(flat(pr.pos) - flat(z.pos)) <= zoneDef(abilityDef(z.ability, z.build), z.part).radius;
    });
}

Vec3 clonePlace(const AbilityZone& zone, int index) {
    constexpr float HIGHER_EACH = 0.35f;
    const float radius = zoneDef(abilityDef(zone.ability, zone.build), zone.part).radius;
    const Vec2 out = headingOf(zone.yaw + 2 * PI * (float(index) + 0.5f) / float(AIR_CLONES)) * radius;
    return zone.pos + Vec3{out.x, HIGHER_EACH * float(index), out.y};
}

/** Each clone cuts at the nearest enemy that no other clone has chosen, or at the nearest of all. */
void WorldSim::strikeWithClones(AbilityZone& z, const Actor& owner, const SkillDef& sk) {
    constexpr float CLONE_BLADE_WIDTH = 1.1f, TILT = 0.7f;
    const ZoneDef& def = zoneDef(sk, z.part);
    std::array<int, AIR_CLONES> chosen{};
    for (int k = 0; k < AIR_CLONES; ++k) {
        const Vec3 at = clonePlace(z, k);
        const Actor *mark = nullptr, *any = nearestEnemy(owner, at, sk.waveRange, 0);
        float nearest = sk.waveRange;
        for (const Actor& o : actors_) {
            const float distance = length(flat(o.anim.pos) - flat(at));
            if (hostileTo(owner, o) && distance < nearest && std::find(chosen.begin(), chosen.end(), o.id) == chosen.end()) mark = &o, nearest = distance;
        }
        if (!mark) mark = any;
        if (!mark) continue;
        chosen[size_t(k)] = mark->id;
        const Vec2 aim = unitOr(flat(mark->anim.pos) - flat(at), headingOf(z.cloneYaw[size_t(k)]));
        z.cloneYaw[size_t(k)] = std::atan2(aim.x, aim.y);
        Projectile wave = abilityShot(owner, sk, z.slot, aim, def.damage * outgoing(owner));
        wave.pos = at + Vec3{aim.x * 0.5f, 1.35f, aim.y * 0.5f};
        wave.left = sk.waveRange;
        wave.width = CLONE_BLADE_WIDTH;
        wave.tilt = (z.cloneSwings + k) % 2 ? TILT : -TILT;
        wave.pierces = MAX_WAVE_BODIES;
        wave.generation = DEEPEST_GENERATION;
        wave.share = def.damage / std::max(sk.damage, 0.01f);
        aimFromAbove(wave, *mark);
        events_.push_back({CombatEvent::CloneStrike, owner.id, mark->id, 0, at, z.slot});
        bornProjectiles_.push_back(std::move(wave));
    }
    ++z.cloneSwings;
}

const Actor* WorldSim::decoyOf(const Actor& owner, int slot) const {
    const auto found = std::find_if(actors_.begin(), actors_.end(), [&](const Actor& a) { return a.decoy.owner == owner.id && a.decoy.slot == slot && a.decoy.left > 0; });
    return found == actors_.end() ? nullptr : &*found;
}

bool WorldSim::canSwap(const Actor& a, int slot) const {
    const Actor* clone = skillOf(a, slot).swaps > 0 && !a.ability.active() ? decoyOf(a, slot) : nullptr;
    return clone && !clone->decoy.swapped && clone->decoy.span - clone->decoy.left > SWAP_SETTLES;
}

void WorldSim::swapWithDecoy(Actor& a, int slot) {
    const int clone = decoyOf(a, slot)->id;
    Actor& ice = *find(clone);
    const Vec3 from = a.anim.pos, to = ice.anim.pos;
    a.anim.pos = to, a.anim.airborne = false, a.anim.vertVel = 0, a.steamBoosting = false;
    ice.anim.pos = {from.x, ground_.height(from.x, from.z, from.y), from.z};
    ice.decoy.swapped = true;
    if (predicting_) return;
    flourish(BodyFlourish::Swapped, a, a);
    flourish(BodyFlourish::Swapped, a, ice);
}

void WorldSim::updateDecoys(float dt) {
    for (Actor& a : actors_) {
        Decoy& d = a.decoy;
        if (!d.active()) continue;
        const float before = d.left;
        d.left = a.hp <= 1.0f ? 0.0f : std::max(0.0f, d.left - dt);
        const Actor* owner = find(d.owner);
        if (!owner || !owner->alive()) d.left = 0;
        if (d.left <= 0 || int(before / TAUNT_BEAT) == int(d.left / TAUNT_BEAT)) continue;
        for (Actor& o : actors_)
            if (hostileTo(a, o) && gapBetween(a.anim.pos, o) <= d.lure) tauntOnto(a, o, 2 * TAUNT_BEAT);
    }
    for (size_t i = 0; i < actors_.size(); ++i) {
        if (!actors_[i].decoy.active() || actors_[i].decoy.left > 0) continue;
        const Decoy gone = actors_[i].decoy;
        const Vec3 at = actors_[i].anim.pos;
        const float yaw = actors_[i].anim.yaw;
        if (Actor* owner = find(gone.owner)) {
            flourish(BodyFlourish::Shattered, *owner, actors_[i]);
            raise(*owner, TriggerEvent::DecoyEnd, {abilityDef(gone.from, gone.build), gone.slot, at, headingOf(yaw), 0, 0, 1});
        }
    }
    std::erase_if(actors_, [](const Actor& a) { return a.decoy.active() && a.decoy.left <= 0; });
    for (const PendingDecoy& p : pendingDecoys_) standDecoy(p);
    pendingDecoys_.clear();
}

void WorldSim::standDecoy(const PendingDecoy& p) {
    const Actor* owner = find(p.decoy.owner);
    if (!owner) return;
    std::erase_if(actors_, [&](const Actor& a) { return a.decoy.owner == p.decoy.owner && a.decoy.slot == p.decoy.slot; });
    owner = find(p.decoy.owner);
    Actor ice;
    ice.id = nextId_++;
    ice.faction = owner->faction;
    ice.external = true;
    ice.instance = owner->instance;
    ice.name = "Eisklon";
    ice.cls = owner->cls, ice.look = owner->look;
    ice.anim = owner->anim;
    ice.anim.pos = p.at, ice.anim.yaw = p.yaw;
    ice.anim.action = Action::None, ice.anim.actionTime = 0, ice.anim.velocity = {}, ice.anim.airborne = false, ice.anim.weaponDrawn = 1;
    ice.hp = ice.maxHp = owner->maxHp * DECOY_TOUGHNESS;
    ice.decoy = p.decoy;
    actors_.push_back(std::move(ice));
}

}  // namespace game
