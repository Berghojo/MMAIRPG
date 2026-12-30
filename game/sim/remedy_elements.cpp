#include <algorithm>
#include <cmath>

#include "game/sim/ability_movement.hpp"
#include "game/sim/world_sim.hpp"

namespace game {
using namespace mm;

namespace {
constexpr float EBB_SECONDS = 4.0f, TIDE_WATCH = 0.5f, SMALLEST_TIDE = 1.0f, FLOOD = 45.0f;
constexpr float SURF_SHARE = 0.5f, MOST_SURF = 80.0f, SURF_REACH = 5.0f;
constexpr float SPORE_BEAT = 0.5f, SPORE_SETTLES = 0.8f;
constexpr float MUSHROOM_RIPENS = 0.6f, MUSHROOM_NEED = 0.1f, MUSHROOM_REACHES_UP = 2.5f;
constexpr float MUSHROOM_FADE_SHARE = 0.3f, MUSHROOM_FADE_REACH = 5.0f, MUSHROOM_SPACING = 1.2f, GOLDEN_ANGLE = 2.39996f;
constexpr float BREEZE_WINDOW = 8.0f, BREEZE_OF_A_FULL_GALE = float(BREEZE_LINKS);
constexpr float MUSHROOM_FULL_GROWN = 8.0f;
constexpr float CHEST_HIGH = 1.1f;

Vec2 flat(Vec3 p) { return {p.x, p.z}; }
Vec2 headingOf(float yaw) { return {std::sin(yaw), std::cos(yaw)}; }
Vec3 chestOf(const Actor& a) { return a.anim.pos + Vec3{0, CHEST_HIGH * a.anim.scale, 0}; }
bool hostileTo(const Actor& a, const Actor& o) { return o.faction != a.faction && o.reachable() && o.instance == a.instance; }
float gapBetween(Vec3 at, const Actor& o) { return length(flat(o.anim.pos) - flat(at)) - std::max(ACTOR_RADIUS * o.anim.scale, colossalGirth(o)); }

bool bringsTides(const Actor& a) {
    for (int slot = 0; slot < SKILL_SLOTS; ++slot) {
        const SkillDef& sk = skillOf(a, slot);
        for (int k = 0; k < sk.triggerCount; ++k)
            if (sk.triggers[size_t(k)].effect == TriggerEffect::Tide) return true;
    }
    return false;
}
}  // namespace

void WorldSim::noteLoss(Actor& target, float lost) {
    SkillEffects& fx = target.fx;
    if (fx.tideWatch <= 0 || lost <= 0) return;
    fx.ebb = std::min(fx.ebb + lost, target.maxHp);
    fx.ebbFade = fx.ebb / EBB_SECONDS;
}

void WorldSim::endRemedyElements(Actor& target) {
    SkillEffects& fx = target.fx;
    fx.ebb = fx.ebbFade = 0;
    fx.breezeLinks = 0, fx.breezeTime = 0;
    loosenSpore(target, true);
}

void WorldSim::returnTide(Actor& owner, const EvolvedMoment& m, const AbilityTrigger& t) {
    const Actor* subject = m.subject ? find(m.subject) : nullptr;
    const int only = subject && stoodBy(owner, *subject) ? subject->id : owner.id;
    float back = 0;
    for (Actor& o : actors_) {
        if (!stoodBy(owner, o) || (t.radius <= 0 ? o.id != only : gapBetween(m.where, o) > t.radius)) continue;
        const float water = o.fx.ebb * t.amount * m.share;
        if (water < SMALLEST_TIDE) continue;
        o.fx.ebb = o.fx.ebbFade = 0;
        back += water;
        flow(BodyFlourish::TideReturned, owner, m.where, chestOf(o), o.id);
        mend(owner, o, water, m.def);
    }
    if (t.damage > 0) {
        const float surf = t.damage * outgoing(owner) * m.share + std::min(back * SURF_SHARE, MOST_SURF);
        const float reach = t.radius > 0 ? t.radius : SURF_REACH;
        for (Actor& o : actors_)
            if (hostileTo(owner, o) && gapBetween(m.where, o) <= reach) damageFrom(owner.id, m.where, o, surf, m.def.threat, false);
    }
    if (back >= FLOOD) raise(owner, TriggerEvent::Flooded, m);
}

Actor* WorldSim::freeHost(const Actor& owner, Vec3 at, float reach, int except) {
    Actor* found = nullptr;
    for (Actor& o : actors_) {
        const float distance = length(flat(o.anim.pos) - flat(at));
        if (o.id != except && o.alive() && !o.fx.spore.active() && hostileTo(owner, o) && distance < reach) found = &o, reach = distance;
    }
    return found;
}

void WorldSim::sowSpore(Actor& owner, const EvolvedMoment& m, const AbilityTrigger& t) {
    Spore spore;
    spore.damage = t.damage * outgoing(owner) * m.share;
    spore.seconds = spore.left = t.seconds;
    spore.tick = SPORE_BEAT;
    spore.settle = SPORE_SETTLES;
    spore.reach = t.radius;
    spore.jumps = t.count;
    spore.by = owner.id, spore.slot = m.slot, spore.part = t.zone + 1;
    spore.from = m.def.id, spore.build = m.def.build;
    Actor* subject = m.subject ? find(m.subject) : nullptr;
    if (subject && (!subject->alive() || !hostileTo(owner, *subject))) subject = nullptr;
    Actor* host = subject && !subject->fx.spore.active() ? subject : freeHost(owner, m.where, t.radius, 0);
    if (!host) {
        const auto carries = [&](const Actor& o) { return o.alive() && o.fx.spore.by == owner.id && hostileTo(owner, o) && length(flat(o.anim.pos) - flat(m.where)) < t.radius; };
        if (subject && carries(*subject)) host = subject;
        else if (const auto carrier = std::find_if(actors_.begin(), actors_.end(), carries); carrier != actors_.end()) host = &*carrier;
        if (!host) return sproutMushroom(owner, spore, m.where);
        spore.jumps = std::max(spore.jumps, host->fx.spore.jumps);
        spore.settle = host->fx.spore.settle;
    }
    host->fx.spore = spore;
    flow(BodyFlourish::SporeJump, owner, m.where, chestOf(*host), host->id);
}

void WorldSim::shakeSpore(const Actor& by, Actor& host) {
    if (host.fx.spore.by == by.id && host.fx.spore.settle <= 0) loosenSpore(host, true);
}

void WorldSim::loosenSpore(Actor& host, bool mayJump) {
    if (!host.fx.spore.active() || predicting_) return;
    LooseSpore loose{host.fx.spore, host.anim.pos, host.id};
    if (!mayJump) loose.spore.jumps = 0;
    looseSpores_.push_back(loose);
    host.fx.spore = {};
}

void WorldSim::updateSpores() {
    if (predicting_) return;
    settlingSpores_.clear();
    std::swap(settlingSpores_, looseSpores_);
    for (const LooseSpore& loose : settlingSpores_) {
        Actor* owner = find(loose.spore.by);
        if (!owner || !owner->alive()) continue;
        Actor* next = loose.spore.jumps > 0 ? freeHost(*owner, loose.at, loose.spore.reach, loose.host) : nullptr;
        if (!next) {
            sproutMushroom(*owner, loose.spore, loose.at);
            continue;
        }
        next->fx.spore = loose.spore;
        --next->fx.spore.jumps;
        next->fx.spore.left = loose.spore.seconds;
        next->fx.spore.settle = SPORE_SETTLES;
        flow(BodyFlourish::SporeJump, *owner, loose.at + Vec3{0, CHEST_HIGH, 0}, chestOf(*next), next->id);
    }
}

void WorldSim::tickSpore(Actor& a, float dt) {
    Spore& spore = a.fx.spore;
    if (!spore.active() || predicting_) return;
    const Actor* owner = find(spore.by);
    if (!owner || !owner->alive()) {
        spore = {};
        return;
    }
    slowDown(a, abilityDef(spore.from, spore.build).sporeSlow);
    spore.settle = std::max(0.0f, spore.settle - dt);
    spore.left -= dt;
    if ((spore.tick -= dt) <= 0) {
        spore.tick += SPORE_BEAT;
        damageFrom(spore.by, a.anim.pos, a, spore.damage * SPORE_BEAT, abilityDef(spore.from, spore.build).threat, false, true);
    }
    if (a.fx.spore.active() && a.fx.spore.left <= 0) loosenSpore(a, false);
}

void WorldSim::sproutMushroom(Actor& owner, const Spore& spore, Vec3 at) {
    const SkillDef& sk = abilityDef(spore.from, spore.build);
    if (spore.part <= 0 || spore.part > sk.zoneCount) return;
    const auto standing = [&](const AbilityZone& z) { return z.kind == ZoneKind::Mushroom && z.owner == owner.id && z.time < zoneDef(abilityDef(z.ability, z.build), z.part).life; };
    AbilityZone* oldest = nullptr;
    int count = 0;
    bool crowded = false;
    for (std::vector<AbilityZone>* zones : {&zones_, &bornZones_})
        for (AbilityZone& z : *zones) {
            if (!standing(z)) continue;
            ++count;
            crowded |= length(flat(z.pos) - flat(at)) < MUSHROOM_SPACING;
            if (!oldest || z.serial < oldest->serial) oldest = &z;
        }
    if (count >= MOST_MUSHROOMS) oldest->time = zoneDef(abilityDef(oldest->ability, oldest->build), oldest->part).life;
    if (crowded) {
        const Vec2 aside = flat(at) + headingOf(GOLDEN_ANGLE * float(nextZone_)) * MUSHROOM_SPACING;
        if (walkable(owner, aside.x, aside.y)) at.x = aside.x, at.z = aside.y;
    }
    at.y = ground_.height(at.x, at.z, at.y);
    placeZone(owner, sk, spore.slot, spore.part, at, 0, bornZones_);
    raise(owner, TriggerEvent::Sprouted, {sk, spore.slot, at, headingOf(owner.anim.yaw), 0, 0, 1});
}

void WorldSim::tendMushroom(AbilityZone& z, Actor& owner, const SkillDef& sk, const ZoneDef& def) {
    if (predicting_) return;
    if (z.time >= def.life) {
        for (Actor& o : actors_)
            if (stoodBy(owner, o) && gapBetween(z.pos, o) <= MUSHROOM_FADE_REACH) mend(owner, o, def.heal * MUSHROOM_FADE_SHARE * healingOf(owner), sk);
        return;
    }
    if (z.time < MUSHROOM_RIPENS) return;
    const float grown = 1.0f + sk.mushroomGrowth * std::min(1.0f, z.time / MUSHROOM_FULL_GROWN);
    for (Actor& o : actors_) {
        const bool needs = o.maxHp - o.hp >= MUSHROOM_NEED * o.maxHp;
        if (!needs || !stoodBy(owner, o) || gapBetween(z.pos, o) > def.radius || std::abs(o.anim.pos.y - z.pos.y) > MUSHROOM_REACHES_UP) continue;
        flow(BodyFlourish::MushroomEaten, owner, z.pos, o.anim.pos, o.id);
        mend(owner, o, def.heal * grown * healingOf(owner), sk);
        z.time = def.life;
        raise(owner, TriggerEvent::MushroomEaten, {sk, z.slot, o.anim.pos, headingOf(o.anim.yaw), o.id, 0, 1});
        return;
    }
}

void WorldSim::catchBreeze(Actor& a, const SkillDef& sk, int slot) {
    if (sk.breeze <= 0) return;
    SkillEffects& fx = a.fx;
    const auto links = fx.breezeSlot.begin() + fx.breezeLinks;
    if (std::find(fx.breezeSlot.begin(), links, slot) != links) fx.breezeLinks = 0;
    fx.breezeSlot[size_t(fx.breezeLinks)] = slot;
    fx.breezePower[size_t(fx.breezeLinks)] = sk.breeze;
    fx.breezeTime = BREEZE_WINDOW;
    if (++fx.breezeLinks < BREEZE_LINKS) return;
    float strength = 0;
    for (const float power : fx.breezePower) strength += power;
    fx.breezeLinks = 0, fx.breezeTime = 0;
    if (predicting_) return;
    flourish(BodyFlourish::Zephyr, a, a);
    const float share = strength / BREEZE_OF_A_FULL_GALE;
    raise(a, TriggerEvent::Zephyr, {sk, slot, a.anim.pos, a.ability.aim, a.ability.target, 0, share, share});
}

void WorldSim::tickRemedyElements(Actor& a, float dt) {
    SkillEffects& fx = a.fx;
    fx.tideWatch = std::max(0.0f, fx.tideWatch - dt);
    fx.ebb = std::max(0.0f, fx.ebb - fx.ebbFade * dt);
    if (fx.breezeTime > 0 && (fx.breezeTime -= dt) <= 0) fx.breezeTime = 0, fx.breezeLinks = 0;
    if (heroic(a) && bringsTides(a))
        for (Actor& o : actors_)
            if (stoodBy(a, o)) o.fx.tideWatch = TIDE_WATCH;
    tickSpore(a, dt);
}

}  // namespace game
