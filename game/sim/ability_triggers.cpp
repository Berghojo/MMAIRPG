#include <algorithm>
#include <cmath>
#include <iterator>
#include <optional>
#include <utility>

#include "game/sim/ability_movement.hpp"
#include "game/sim/world_sim.hpp"

namespace game {
using namespace mm;

namespace {
Vec2 headingOf(float yaw) { return {std::sin(yaw), std::cos(yaw)}; }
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
constexpr float FULL_CHARGE = 0.99f;
constexpr float HOMING_REACH = 14.0f;
constexpr float HOMING_CONE = 1.1f;
constexpr size_t MOST_PROJECTILES_PER_OWNER = 96;

Vec2 flat(Vec3 p) { return {p.x, p.z}; }
bool hostileTo(const Actor& a, const Actor& o) { return o.faction != a.faction && o.reachable() && o.instance == a.instance; }
bool partyAlly(const Actor& a, const Actor& o) { return o.faction == a.faction && (o.slot >= 0 || o.id == a.id) && o.instance == a.instance; }
bool isNode(ZoneKind kind) { return kind == ZoneKind::Drone || kind == ZoneKind::Scout || kind == ZoneKind::Relay || kind == ZoneKind::Wingman || kind == ZoneKind::Lens; }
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
    if (!heroic(target) || target.slot < 0 || target.fx.wardPause > 0) return;
    const bool evaded = target.ability.active() && evading(target);
    const int slot = evaded ? target.ability.slot : target.fx.wardSlot;
    if (slot < 0) return;
    const SkillDef& plain = abilityDef(classDef(target.cls).skills[size_t(slot)].id, evaded ? target.ability.build : target.fx.wardBuild);
    std::optional<SkillDef> charged;
    if (target.ability.slot == slot && target.ability.charge > 0) charged = chargedSkill(plain, target.ability.charge);
    const SkillDef& sk = charged ? *charged : plain;
    const Actor* from = find(attacker);
    const Vec2 facing{std::sin(target.anim.yaw), std::cos(target.anim.yaw)};
    target.fx.wardPause = WARD_PAUSE;
    if (!evaded) target.breath = std::min(MAX_BREATH, target.breath + std::exchange(target.fx.wardBreath, 0));
    raise(target, TriggerEvent::Warded, {sk, slot, target.anim.pos, from ? unitOr(flat(from->anim.pos) - flat(target.anim.pos), facing) : facing, attacker, 0, 1});
}

/** A blast with an `amount` throws that share of what the guard has taken back on top of its own damage. */
AbilityTrigger WorldSim::withBlocked(Actor& owner, const EvolvedMoment& m, const AbilityTrigger& t) const {
    AbilityTrigger blast = t;
    if (t.amount <= 0) return blast;
    const float returned = t.amount * std::exchange(owner.fx.blocked, 0.0f), strength = outgoing(owner) * m.share;
    if (strength > 0) blast.damage += returned / strength;
    return blast;
}

void WorldSim::runTrigger(Actor& owner, const EvolvedMoment& m, int index, bool announce, bool due) {
    if (predicting_ || index < 0) return;
    const AbilityTrigger& t = m.def.triggers[size_t(index)];
    if (m.generation > t.depth || (t.full && m.charge < FULL_CHARGE)) return;
    uint8_t& fired = owner.triggered[size_t(m.slot)][size_t(index)];
    if (t.limit > 0 && fired >= t.limit && !due) return;
    const bool lent = owner.fx.armorBy != 0 && owner.fx.armorBy != owner.id && m.def.id == owner.fx.armorFrom;
    if (t.effect == TriggerEffect::Scatter && owner.fx.petals == 0) return;
    if (t.effect == TriggerEffect::Vent && owner.fx.pressure < std::max(1, int(t.amount))) return;
    if (t.effect == TriggerEffect::Spend && gathered(owner.fx, t.resource) == 0) return;
    if (t.effect == TriggerEffect::Tighten && owner.fx.threadCount < 2) return;
    if (t.effect == TriggerEffect::Bristle && owner.fx.thorns == 0) return;
    if (t.effect == TriggerEffect::Polarize && !wouldCharge(owner, m)) return;
    if (fired < UINT8_MAX && !lent && !due) ++fired;
    if (t.later > 0 && !due) return postpone(owner, m, index, t.later);
    const Actor* burning = t.effect == TriggerEffect::Consume ? find(m.subject) : nullptr;
    if (announce && t.on != TriggerEvent::Passive && (t.effect != TriggerEffect::Consume || (burning && burning->fx.bleedTime > 0))) {
        CombatEvent e{CombatEvent::Evolved, owner.id, m.subject, t.damage, m.where, m.slot, AttackStyle::Sword, uint8_t(index), m.def.build};
        e.from = owner.anim.pos;
        e.ability = m.def.id;
        if (owner.ability.active() && owner.ability.slot == m.slot) e.charge = owner.ability.charge;
        events_.push_back(e);
    }
    switch (t.effect) {
        case TriggerEffect::Burst: {
            const AbilityTrigger blast = withBlocked(owner, m, t);
            igniteDuds(owner.instance, m.where, t.radius);
            for (Actor& o : actors_) {
                const Vec2 way = flat(o.anim.pos) - flat(m.where);
                if (!hostileTo(owner, o) || length(way) > t.radius + std::max(ACTOR_RADIUS * o.anim.scale, colossalGirth(o))) continue;
                if (t.angle > 0 && length(way) > POINT_BLANK && std::acos(std::clamp(dot(way, m.direction) / length(way), -1.0f, 1.0f)) > t.angle) continue;
                evolvedHit(owner, o, m, blast);
            }
            break;
        }
        case TriggerEffect::Volley: evolvedVolley(owner, m, t); break;
        case TriggerEffect::Chain: evolvedChain(owner, m, t, index); break;
        case TriggerEffect::Mend:
        case TriggerEffect::Shield:
        case TriggerEffect::Guard:
        case TriggerEffect::Haste:
        case TriggerEffect::Empower:
        case TriggerEffect::Pact:
        case TriggerEffect::Grace:
        case TriggerEffect::Overclock:
        case TriggerEffect::Nanites:
        case TriggerEffect::BloodBond: evolvedSupport(owner, m, t); break;
        case TriggerEffect::Drain: drain(owner, m, t); break;
        case TriggerEffect::Harvest: harvest(owner, m, t); break;
        case TriggerEffect::Dazzle: dazzleAround(owner, m, t); break;
        case TriggerEffect::Pull:
            for (Actor& o : actors_) {
                const Vec2 inward = flat(m.where) - flat(o.anim.pos);
                const float distance = length(inward);
                if (!hostileTo(owner, o) || distance > t.radius + std::max(ACTOR_RADIUS * o.anim.scale, colossalGirth(o))) continue;
                applyControl(owner.id, o, t.stun, t.slow, t.slowTime, std::min(t.amount, std::max(0.0f, distance - PULL_STOPS_AT)), inward);
            }
            break;
        case TriggerEffect::Zone: openZones(owner, m, t); break;
        case TriggerEffect::Swarm: releaseSwarm(owner, m, t); break;
        case TriggerEffect::Deploy: {
            const Vec2 aside = rightOf(m.direction) * t.amount, at = flat(m.where) + aside, opposite = flat(m.where) - aside;
            const Vec2 free = walkable(owner, at.x, at.y) ? at : walkable(owner, opposite.x, opposite.y) ? opposite : flat(m.where);
            placeZone(owner, m.def, m.slot, 0, {free.x, ground_.height(free.x, free.y, m.where.y), free.y}, std::atan2(m.direction.x, m.direction.y), bornZones_);
            break;
        }
        case TriggerEffect::Tether:
            if (Actor* victim = find(m.subject); victim && hostileTo(owner, *victim)) {
                SkillEffects& fx = victim->fx;
                if (fx.tetherTime > 0 && fx.tetherBy == owner.id) {
                    fx.tetherTime = 0;
                    raise(owner, TriggerEvent::TetherEnd, {m.def, m.slot, victim->anim.pos, m.direction, victim->id, 1, m.share});
                    if (!victim->alive()) break;
                }
                fx.tetherTime = t.seconds, fx.tetherBeat = 0, fx.tetherBy = owner.id, fx.tetherSlot = m.slot, fx.tetherTrigger = index, fx.tetherFrom = m.def.id, fx.tetherBuild = m.def.build;
            }
            break;
        case TriggerEffect::Echo: repeatThroughNodes(owner, m, t); break;
        case TriggerEffect::Refund:
            if (m.slot < SKILL_SLOTS) owner.cooldown[size_t(m.slot)] = std::max(0.0f, owner.cooldown[size_t(m.slot)] - t.seconds);
            break;
        case TriggerEffect::Quicken:
            for (int slot = 0; slot < SKILL_SLOTS; ++slot)
                if (slot != m.slot) owner.cooldown[size_t(slot)] = std::max(0.0f, owner.cooldown[size_t(slot)] - t.seconds);
            break;
        case TriggerEffect::Strike: answeringStrike(owner, m); break;
        case TriggerEffect::Mark: markOrDetonate(owner, m, t.seconds); break;
        case TriggerEffect::Ignite:
            if (Actor* victim = find(m.subject); victim && hostileTo(owner, *victim)) setAlight(owner, *victim, m.def, t.burn, t.burnTime);
            break;
        case TriggerEffect::Consume:
            if (Actor* victim = find(m.subject); victim && hostileTo(owner, *victim))
                if (const float rest = eatFire(*victim); rest > 0) {
                    damageFrom(owner.id, m.where, *victim, rest, m.def.threat, false);
                    if (m.slot < SKILL_SLOTS) owner.cooldown[size_t(m.slot)] = std::max(0.0f, owner.cooldown[size_t(m.slot)] - t.seconds);
                }
            break;
        case TriggerEffect::Frost:
        case TriggerEffect::Freeze: chill(owner, m, t); break;
        case TriggerEffect::Notch:
        case TriggerEffect::Venom: spreadOver(owner, m, t); break;
        case TriggerEffect::Erupt: eruptVenom(owner, m, t); break;
        case TriggerEffect::Pressure: buildPressure(owner, t.count); break;
        case TriggerEffect::Vent: ventPressure(owner, m, t); break;
        case TriggerEffect::Spend: spendGathered(owner, m, t); break;
        case TriggerEffect::Gust: owner.fx.gusts = std::min(MAX_GUSTS, owner.fx.gusts + t.count); break;
        case TriggerEffect::Sever: sever(owner, m, t); break;
        case TriggerEffect::Petal: growPetals(owner, m, t.count); break;
        case TriggerEffect::Scatter: scatterPetals(owner, m, t); break;
        case TriggerEffect::Prey: gatherPrey(owner, t.count); break;
        case TriggerEffect::Toxin: poison(owner, m, t); break;
        case TriggerEffect::Shake: shake(owner, m, t); break;
        case TriggerEffect::Shade: castShade(owner, m, t); break;
        case TriggerEffect::Thread: layThread(owner, m, t); break;
        case TriggerEffect::Tighten: tightenThreads(owner, m, t); break;
        case TriggerEffect::Kindle: kindle(owner, m, t); break;
        case TriggerEffect::Polarize: polarize(owner, m, t); break;
        case TriggerEffect::Current: layCurrent(owner, m, t); break;
        case TriggerEffect::Thorns: thornsGrow(owner, m, t.count); break;
        case TriggerEffect::Bristle: bristle(owner, m, t); break;
        case TriggerEffect::Tide: returnTide(owner, m, t); break;
        case TriggerEffect::Spore: sowSpore(owner, m, t); break;
        case TriggerEffect::Flash:
            if (const Actor* o = find(m.subject); o && hostileTo(owner, *o) && length(flat(o->anim.pos) - flat(owner.anim.pos)) <= t.radius) hopBehind(owner, *o, owner.anim.pos);
            break;
        case TriggerEffect::ShareArmor: shareArmor(owner, m, t.radius); break;
        case TriggerEffect::Relieve: relieve(owner, m, t); break;
        case TriggerEffect::Decoy:
            pendingDecoys_.push_back({{owner.id, m.slot, m.def.id, m.def.build, t.seconds, t.seconds, t.radius}, {m.where.x, ground_.height(m.where.x, m.where.z, m.where.y), m.where.z}, std::atan2(m.direction.x, m.direction.y)});
            break;
        case TriggerEffect::Melt:
        case TriggerEffect::Weaken: lessen(owner, m, t); break;
        case TriggerEffect::Bond:
        case TriggerEffect::Undying: standTogether(owner, m, t); break;
        case TriggerEffect::Overheat:
            if (t.radius <= 0) {
                if (Actor* victim = find(m.subject); victim && hostileTo(owner, *victim)) overheat(owner, *victim, m, t);
                break;
            }
            for (Actor& o : actors_)
                if (hostileTo(owner, o) && o.fx.bleedTime > 0 && length(flat(o.anim.pos) - flat(m.where)) <= t.radius + std::max(ACTOR_RADIUS * o.anim.scale, colossalGirth(o))) overheat(owner, o, m, t);
            break;
        case TriggerEffect::Advance:
            if (owner.ability.slot == m.slot) owner.ability.answer = m.direction, owner.ability.answerLeft = t.amount;
            break;
    }
}

void WorldSim::postpone(const Actor& owner, const EvolvedMoment& m, int trigger, float seconds, bool meeting) {
    const float charge = m.charge <= 0 && owner.ability.active() && owner.ability.slot == m.slot ? owner.ability.charge : m.charge;
    pendingEffects_.push_back({owner.id, m.slot, m.def.id, m.def.build, m.where, m.direction, m.subject, m.generation, m.share, charge, seconds, trigger, meeting});
}

void WorldSim::updatePendingEffects(float dt) {
    for (PendingEffect& p : pendingEffects_) p.fuse -= dt;
    dueEffects_.clear();
    std::copy_if(pendingEffects_.begin(), pendingEffects_.end(), std::back_inserter(dueEffects_), [](const PendingEffect& p) { return p.fuse <= 0; });
    std::erase_if(pendingEffects_, [](const PendingEffect& p) { return p.fuse <= 0; });
    for (const PendingEffect& p : dueEffects_) {
        Actor* owner = find(p.owner);
        if (!owner || !owner->alive()) continue;
        const EvolvedMoment moment{abilityDef(p.ability, p.build), p.slot, p.where, p.direction, p.subject, p.generation, p.share, p.charge};
        if (p.meeting) announceMeeting(*owner, moment, p.trigger);
        else runTrigger(*owner, moment, p.trigger, true, true);
    }
}

void WorldSim::openZones(Actor& owner, const EvolvedMoment& m, const AbilityTrigger& t) {
    constexpr float UNFOLDED = 0.3f, STAYS_UNFOLDED = 1.0f, BELOW_HANGING = 3.6f;
    const ZoneDef& zone = m.def.zones[size_t(t.zone)];
    const float yaw = std::atan2(m.direction.x, m.direction.y) + zone.turn;
    const auto open = [&](Vec3 at) {
        placeZone(owner, m.def, m.slot, t.zone + 1, {at.x, zone.kind == ZoneKind::Clones || (zone.kind == ZoneKind::Hauler && owner.ability.hangs) ? owner.anim.pos.y - (zone.kind == ZoneKind::Hauler ? BELOW_HANGING : 0.0f) : ground_.height(at.x, at.z, at.y), at.z}, yaw, bornZones_);
        if (zone.solo > 0 || zone.kind == ZoneKind::Spotter)
            bornZones_.back().solo = std::any_of(zones_.begin(), zones_.end(), [&](const AbilityZone& z) { return z.owner == owner.id && z.ability == m.def.id && z.solo && (z.part == 0 || z.kind == ZoneKind::Spotter); });
    };
    if (zone.kind == ZoneKind::Wingman || zone.kind == ZoneKind::Screen || zone.kind == ZoneKind::Layer) {
        int flying = 0;
        for (AbilityZone& z : zones_)
            if (z.owner == owner.id && z.ability == m.def.id && z.part == t.zone + 1) z.time = std::min(z.time, t.on == TriggerEvent::Passive ? STAYS_UNFOLDED : UNFOLDED), ++flying;
        for (int k = flying; k < t.count; ++k) open(owner.anim.pos);
        return;
    }
    for (int k = 0; t.count > 1 && k < t.count; ++k) {
        const Vec2 out = headingOf(yaw + 2 * PI * float(k) / float(t.count)) * t.radius, at = flat(m.where) + out;
        open(walkable(owner, at.x, at.y) ? Vec3{at.x, m.where.y, at.y} : m.where);
    }
    if (t.count > 1) return;
    Vec3 at = zone.atStart && owner.ability.active() ? owner.ability.origin : m.where;
    if (const Actor* below = zone.seeks > 0 ? nearestEnemy(owner, at, zone.seeks, 0) : nullptr) at = below->anim.pos;
    if (const Vec2 ahead = flat(at) + m.direction * zone.ahead; zone.ahead > 0 && walkable(owner, ahead.x, ahead.y)) at = {ahead.x, at.y, ahead.y};
    open(at);
}

/** The bodies one chain of lightning has struck rush at each other; a moment later they meet. */
void WorldSim::drawTogether(Actor& owner, const EvolvedMoment& m, int trigger, const std::vector<int>& struck) {
    constexpr float MEETS = 0.24f, SHOWN = 0.45f;
    Vec3 middle{};
    int bodies = 0;
    for (const int id : struck)
        if (const Actor* o = find(id); o && hostileTo(owner, *o)) middle = middle + o->anim.pos, ++bodies;
    if (bodies < 2) return;
    middle = middle * (1.0f / float(bodies));
    for (size_t k = 0; k < struck.size(); ++k) {
        Actor* o = find(struck[k]);
        if (!o || !hostileTo(owner, *o)) continue;
        const Vec2 inward = flat(middle) - flat(o->anim.pos);
        const float way = std::min(m.def.chainPull, std::max(0.0f, length(inward) - 0.5f * PULL_STOPS_AT));
        if (k > 0) o->fx.chainTime = SHOWN, o->fx.chainBy = owner.id, o->fx.chainTo = struck[k - 1];
        if (way <= 0) continue;
        applyControl(owner.id, *o, 0, 0, 0, way, inward);
        hurl(owner, *o, m.def.crash * outgoing(owner) * m.share, m.generation);
    }
    postpone(owner, {m.def, m.slot, middle, m.direction, 0, m.generation, m.share, m.charge}, trigger, MEETS, true);
}

void WorldSim::announceMeeting(const Actor& owner, const EvolvedMoment& m, int trigger) {
    CombatEvent e{CombatEvent::EchoBlast, owner.id, 0, 0, m.where, m.slot, AttackStyle::Sword, uint8_t(trigger), m.def.build};
    e.from = m.where;
    e.ability = m.def.id;
    events_.push_back(e);
}

/** A mark goes off once: when its bearer dies or a further blow of the armour's bearer detonates it. */
void WorldSim::burstMark(const Actor& victim, float fuse) {
    const SkillEffects& fx = victim.fx;
    if (predicting_ || fx.markTime <= 0) return;
    fallenMarks_.push_back({victim.id, fx.markBy, fx.markSlot, fx.markFrom, fx.markBuild, victim.anim.pos, fuse});
}

void WorldSim::layMark(const Actor& by, Actor& victim, const SkillDef& sk, int slot, float seconds) {
    constexpr float SETTLES = 0.45f;
    SkillEffects& fx = victim.fx;
    if (fx.markTime <= 0) fx.markFresh = SETTLES;
    fx.markTime = seconds, fx.markBy = by.id, fx.markSlot = slot, fx.markFrom = sk.id, fx.markBuild = sk.build;
}

void WorldSim::markOrDetonate(const Actor& by, const EvolvedMoment& m, float seconds) {
    Actor* victim = find(m.subject);
    if (!victim || !victim->alive()) return;
    if (victim->fx.markTime <= 0) return layMark(by, *victim, m.def, m.slot, seconds);
    if (victim->fx.markFresh > 0) return;
    burstMark(*victim, 0);
    victim->fx.markTime = 0;
}

void WorldSim::raiseArmored(Actor& bearer, TriggerEvent on, const Actor& subject) {
    const SkillEffects& fx = bearer.fx;
    if (predicting_ || fx.armorTime <= 0 || fx.armorSlot < 0) return;
    const Vec2 facing = headingOf(bearer.anim.yaw);
    raise(bearer, on, {abilityDef(fx.armorFrom, fx.armorBuild), fx.armorSlot, subject.anim.pos, unitOr(flat(subject.anim.pos) - flat(bearer.anim.pos), facing), subject.id, 0, 1});
}

void WorldSim::beatArmor(Actor& bearer, float dt) {
    const SkillEffects& fx = bearer.fx;
    if (predicting_ || fx.armorTime <= 0 || fx.armorSlot < 0) return;
    const SkillDef& sk = abilityDef(fx.armorFrom, fx.armorBuild);
    const float before = fx.armorSpan - fx.armorTime, after = before + std::min(dt, fx.armorTime);
    for (int k = 0; k < sk.triggerCount; ++k) {
        const AbilityTrigger& t = sk.triggers[size_t(k)];
        if (t.on == TriggerEvent::ArmorBeat && int(after / t.every) > int(before / t.every))
            runTrigger(bearer, {sk, fx.armorSlot, bearer.anim.pos, headingOf(bearer.anim.yaw), 0, 0, 1}, k, true);
    }
}

/** The short fuse lets marked bodies go off one after the other, and keeps a blast out of the loop that dealt the last blow. */
void WorldSim::updateFallenMarks(float dt) {
    for (FallenMark& f : fallenMarks_) f.fuse -= dt;
    burstingMarks_.clear();
    std::copy_if(fallenMarks_.begin(), fallenMarks_.end(), std::back_inserter(burstingMarks_), [](const FallenMark& f) { return f.fuse <= 0; });
    std::erase_if(fallenMarks_, [](const FallenMark& f) { return f.fuse <= 0; });
    for (const FallenMark& f : burstingMarks_) {
        Actor* by = find(f.by);
        if (by) raise(*by, TriggerEvent::MarkBurst, {abilityDef(f.ability, f.build), f.slot, f.at, headingOf(by->anim.yaw), f.victim, 0, 1});
    }
}

/** What the fire on a body would still have done, doubled; the fire is out afterwards. Wounds of other kinds stay. */
float WorldSim::eatFire(Actor& o) {
    constexpr float AT_ONCE = 2.0f;
    SkillEffects& fx = o.fx;
    if (fx.bleedTime <= 0 || !abilityDef(fx.bleedFrom).burns) return 0;
    const float rest = fx.bleed * fx.bleedTime * AT_ONCE;
    fx.bleedTime = fx.bleed = 0;
    return rest;
}

/** The body glows red until its time is up or it dies; heating it again only adds its new fire. */
void WorldSim::overheat(const Actor& by, Actor& o, const EvolvedMoment& m, const AbilityTrigger& t) {
    if (!o.alive()) return;
    SkillEffects& fx = o.fx;
    const float base = t.damage * outgoing(by), fire = eatFire(o);
    if (fx.blastBy != 0) {
        fx.blastDamage += fire;
        return;
    }
    fx.heatTime = fx.heatSpan = t.seconds;
    fx.blastDamage = base + fire, fx.blastBase = base;
    fx.blastBy = by.id, fx.blastSlot = m.slot, fx.blastFrom = m.def.id, fx.blastBuild = m.def.build;
}

void WorldSim::queueBlast(Actor& o, float fuse) {
    SkillEffects& fx = o.fx;
    fx.heatTime = 0;
    if (predicting_ || fx.blastBy == 0) return;
    fallenBlasts_.push_back({{o.id, std::exchange(fx.blastBy, 0), fx.blastSlot, fx.blastFrom, fx.blastBuild, o.anim.pos, fuse}, fx.blastDamage, fx.blastDamage / std::max(fx.blastBase, 0.01f)});
}

/** The body takes half of the blast directly, the other half goes through everyone around it as the ability's answer to `Overheated`. */
void WorldSim::updateFallenBlasts(float dt) {
    constexpr float DIRECT = 0.5f;
    for (FallenBlast& f : fallenBlasts_) f.body.fuse -= dt;
    burstingBlasts_.clear();
    std::copy_if(fallenBlasts_.begin(), fallenBlasts_.end(), std::back_inserter(burstingBlasts_), [](const FallenBlast& f) { return f.body.fuse <= 0; });
    std::erase_if(fallenBlasts_, [](const FallenBlast& f) { return f.body.fuse <= 0; });
    for (const FallenBlast& f : burstingBlasts_) {
        Actor* by = find(f.body.by);
        if (!by) continue;
        const SkillDef& sk = abilityDef(f.body.ability, f.body.build);
        raise(*by, TriggerEvent::Overheated, {sk, f.body.slot, f.body.at, headingOf(by->anim.yaw), f.body.victim, 0, f.share});
        if (Actor* victim = find(f.body.victim); victim && victim->alive()) damageFrom(by->id, f.body.at, *victim, f.damage * DIRECT, sk.threat, false);
    }
}

void WorldSim::raiseFlight(const Projectile& pr, float before) {
    if (predicting_ || pr.skill < 0) return;
    const SkillDef& sk = abilityDef(pr.ability, pr.build);
    for (int k = 0; k < sk.triggerCount; ++k) {
        const AbilityTrigger& t = sk.triggers[size_t(k)];
        if (t.on != TriggerEvent::Flight || int(pr.flown / t.every) <= int(before / t.every)) continue;
        if (Actor* owner = find(pr.owner)) runTrigger(*owner, {sk, pr.skill, pr.pos, pr.dir, 0, pr.generation, pr.share, pr.charge}, k, true);
    }
}

/** A blade that swings all around instead of flying leaves its traces on the ring it cut. */
void WorldSim::raiseRing(Actor& owner, const SkillDef& sk, int slot, float reach) {
    constexpr int PLACES = 8;
    constexpr float RING_SHARE = 0.65f;
    for (int n = 0; n < PLACES; ++n) {
        const Vec2 out = headingOf(2 * PI * float(n) / float(PLACES));
        raise(owner, TriggerEvent::Flight, {sk, slot, owner.anim.pos + Vec3{out.x, 0, out.y} * (reach * RING_SHARE), out, 0, 0, 1});
    }
}

void WorldSim::answeringStrike(Actor& owner, const EvolvedMoment& m) {
    const Actor* o = m.subject ? find(m.subject) : nullptr;
    const Vec2 towards = o && hostileTo(owner, *o) ? unitOr(flat(o->anim.pos) - flat(owner.anim.pos), m.direction) : m.direction;
    owner.anim.yaw = std::atan2(towards.x, towards.y);
    strike(owner, m.def, m.slot, m.def.radius, m.def.halfAngle, m.share);
}

void WorldSim::grantShield(Actor& o, float amount, float seconds) {
    o.fx.shield = std::max(o.fx.shield, std::min(o.fx.shield + amount, o.maxHp * LARGEST_SHIELD_SHARE));
    o.fx.shieldTime = std::max(o.fx.shieldTime, seconds);
}

void WorldSim::raiseArmor(Actor& a, const SkillDef& sk, int slot) {
    const ArmorRule& armor = sk.armor;
    SkillEffects& fx = a.fx;
    fx.armorBy = a.id;
    fx.armorSlot = slot, fx.armorFrom = sk.id, fx.armorBuild = sk.build;
    grantShield(a, armor.shield, armor.seconds);
    fx.haste = fx.hasteTime > 0 ? std::max(fx.haste, armor.haste) : armor.haste;
    fx.hasteTime = std::max(fx.hasteTime, armor.seconds);
    fx.armorTime = fx.armorSpan = armor.seconds;
    fx.armorDodge = armor.dodge;
    a.energyDelay = 0;
}

void WorldSim::evolvedHit(Actor& owner, Actor& victim, const EvolvedMoment& m, const AbilityTrigger& t) {
    const float amount = t.damage * outgoing(owner) * m.share;
    setOffShaken(owner.id, victim, m.slot);
    damageFrom(owner.id, m.where, victim, amount, m.def.threat, false);
    shakeSpore(owner, victim);
    if (!victim.alive()) {
        raise(owner, TriggerEvent::Kill, {m.def, m.slot, victim.anim.pos, m.direction, victim.id, m.generation + 1, m.share});
        return;
    }
    setAlight(owner, victim, m.def, t.burn, t.burnTime);
    addVenom(owner, victim, t.venom, m.def, m.slot);
    if (t.stun <= 0 && t.slow <= 0 && t.knockback <= 0) return;
    applyControl(owner.id, victim, t.stun, t.slow, t.slowTime, t.knockback, unitOr(flat(victim.anim.pos) - flat(m.where), m.direction));
    if (t.knockback > 0) hurl(owner, victim, m.def.crash * outgoing(owner) * m.share, m.generation, &m.def, m.slot);
    if (t.knockback > 0 && t.on != TriggerEvent::Slammed) hurl(owner, victim, m.def, m.slot);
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
        pr.pierces = 0;
        pr.generation = m.generation + 1;
        pr.rebounds = 0;
        if (startsInside) pr.hits.push_back(m.subject);
        bornProjectiles_.push_back(pr);
    }
}

const AbilityZone* WorldSim::conductor(const Actor& owner, Vec3 from, float reach, const std::vector<int>& passed) const {
    const AbilityZone* nearest = nullptr;
    for (const AbilityZone& z : zones_) {
        const ZoneDef& def = zoneDef(abilityDef(z.ability, z.build), z.part);
        const float way = length(flat(z.pos) - flat(from));
        if (z.kind != ZoneKind::Mine || z.owner != owner.id || z.instance != owner.instance || z.time < def.fuse || z.time >= def.life || way >= reach) continue;
        if (std::find(passed.begin(), passed.end(), z.serial) == passed.end()) nearest = &z, reach = way;
    }
    return nearest;
}

/** The current of a chain also runs into comrades near any of its nodes: they crit more, crit harder and strike faster. */
void WorldSim::chargeAllies(const Actor& owner, const EvolvedMoment& m, int trigger, const std::vector<Vec3>& nodes) {
    for (Actor& o : actors_) {
        if (!o.alive() || !partyAlly(owner, o)) continue;
        const Vec3* source = nullptr;
        float nearest = m.def.surgeReach;
        for (const Vec3& node : nodes)
            if (const float way = length(flat(o.anim.pos) - flat(node)); way < nearest) source = &node, nearest = way;
        if (!source) continue;
        SkillEffects& fx = o.fx;
        fx.surgeTime = m.def.surgeTime, fx.surgeCrit = m.def.surgeCrit, fx.surgeCritDamage = m.def.surgeCritDamage, fx.surgeTempo = m.def.surgeTempo;
        const Vec3 at = o.anim.pos + Vec3{0, SHOT_HEIGHT * o.anim.scale, 0};
        CombatEvent e{CombatEvent::Evolved, owner.id, o.id, 0, at, m.slot, AttackStyle::Sword, uint8_t(trigger), m.def.build};
        e.from = {source->x, std::max(source->y, at.y), source->z};
        e.ability = m.def.id;
        events_.push_back(e);
    }
}

void WorldSim::evolvedChain(Actor& owner, const EvolvedMoment& m, const AbilityTrigger& t, int trigger) {
    constexpr float CONDUCTS_WITHIN = 11.0f, MOST_CURRENT = 2.5f, MINE_HEIGHT = 0.4f;
    constexpr int LONGER_BY = 2;
    std::vector<int> struck, passed;
    std::vector<Vec3> nodes{m.where};
    if (m.subject) struck.push_back(m.subject);
    Vec3 from = m.where;
    float share = m.share;
    const auto flash = [&](int target, float amount, Vec3 at) {
        CombatEvent e{CombatEvent::Evolved, owner.id, target, amount, at, m.slot, AttackStyle::Sword, uint8_t(trigger), m.def.build};
        e.from = {from.x, std::max(from.y, at.y), from.z};
        e.ability = m.def.id;
        events_.push_back(e);
        return e.from;
    };
    for (int jump = 0, jumps = t.count; jump < jumps; ++jump) {
        Actor* next = nullptr;
        float nearest = t.radius;
        for (Actor& o : actors_) {
            const float distance = length(flat(o.anim.pos) - flat(from));
            if (!hostileTo(owner, o) || distance >= nearest || std::find(struck.begin(), struck.end(), o.id) != struck.end()) continue;
            next = &o, nearest = distance;
        }
        if (const AbilityZone* mine = m.def.conducts > 0 ? conductor(owner, from, next ? nearest : CONDUCTS_WITHIN, passed) : nullptr) {
            flash(0, 0, mine->pos + Vec3{0, MINE_HEIGHT, 0});
            passed.push_back(mine->serial);
            nodes.push_back(mine->pos);
            from = mine->pos;
            share = std::min(share * (1.0f + m.def.conducts), MOST_CURRENT * m.share);
            jumps += LONGER_BY;
            continue;
        }
        if (!next && jump == 0 && m.subject)
            if (Actor* alone = find(m.subject); alone && hostileTo(owner, *alone)) next = alone;
        if (!next) break;
        const Vec3 origin = flash(next->id, t.damage, next->anim.pos + Vec3{0, SHOT_HEIGHT * next->anim.scale, 0});
        struck.push_back(next->id);
        nodes.push_back(next->anim.pos);
        from = next->anim.pos;
        evolvedHit(owner, *next, {m.def, m.slot, origin, m.direction, next->id, m.generation, share}, t);
        share *= CHAIN_LOSS;
    }
    if (m.def.chainPull > 0) drawTogether(owner, m, trigger, struck);
    if (m.def.surgeTime > 0) chargeAllies(owner, m, trigger, nodes);
}

void WorldSim::evolvedSupport(Actor& owner, const EvolvedMoment& m, const AbilityTrigger& t) {
    std::vector<Actor*> reached;
    const Actor* subject = m.subject ? find(m.subject) : nullptr;
    const bool single = t.radius <= 0 || t.effect == TriggerEffect::Nanites;
    const int only = subject && partyAlly(owner, *subject) ? subject->id : owner.id;
    for (Actor& o : actors_) {
        if (!o.alive() || !(single ? partyAlly(owner, o) : stoodBy(owner, o))) continue;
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
            case TriggerEffect::Mend: mend(owner, *o, t.heal * m.share * healingOf(owner), m.def); break;
            case TriggerEffect::Shield: grantShield(*o, t.amount * (fx.glideTime > 0 ? t.iced : 1.0f), t.seconds > 0 ? t.seconds : SHIELD_SECONDS); break;
            case TriggerEffect::Guard: guardActor(*o, t.amount, t.seconds); break;
            case TriggerEffect::Haste: fx.haste = fx.hasteTime > 0 ? std::max(fx.haste, t.amount) : t.amount, fx.hasteTime = std::max(fx.hasteTime, t.seconds); break;
            case TriggerEffect::Empower: fx.power = fx.powerTime > 0 ? std::max(fx.power, t.amount) : t.amount, fx.powerTime = std::max(fx.powerTime, t.seconds); break;
            default: bless(owner, *o, m, t); break;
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
    constexpr float CALM_BEFORE_A_NEW_PATH = 4.0f;
    const AbilityDefinition* ability = request.slot < SKILL_SLOTS ? abilityLibrary().find(classDef(request.cls).skills[request.slot].id) : nullptr;
    const bool swaps = request.kind == EvolutionRequest::Kind::Invest && ability && ability->swaps(progress_.evolution.of(*ability), request.node);
    const bool turns = (swaps || request.kind == EvolutionRequest::Kind::ChoosePath) && actors_[0].combatTime < CALM_BEFORE_A_NEW_PATH;
    if (actors_[0].ability.active() || turns) return EvolutionAnswer::InCombat;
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
    const int path = progress_.evolution.path(p.cls);
    p.anim.attackForm = uint8_t(path == NO_PATH ? attackFormOf(p.evolution) : path + 1);
}

}  // namespace game
