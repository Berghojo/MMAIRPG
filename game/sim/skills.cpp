// Class skills, threat and the party roster in the world: part of WorldSim (see world_sim.hpp).
// What abilities do to bodies; how they move and when they act is ability_run.cpp.
#include <algorithm>
#include <cmath>
#include <utility>
#include <optional>

#include "game/content/city.hpp"
#include "game/sim/world_sim.hpp"

namespace game {
using namespace mm;

namespace {
Vec2 flat(Vec3 p) { return {p.x, p.z}; }
float dist2d(const Actor& a, const Actor& b) { return length(flat(a.anim.pos) - flat(b.anim.pos)); }
Vec2 facing(const Actor& a) { return {std::sin(a.anim.yaw), std::cos(a.anim.yaw)}; }
}  // namespace

// ---------------------------------------------------------------------------------------------- threat

void ThreatTable::add(int actor, float amount) {
    if (actor == 0 || amount <= 0) return;
    int weakest = 0;
    for (int i = 0; i < N; ++i) {
        if (id[size_t(i)] == actor) {
            value[size_t(i)] += amount;
            return;
        }
        if (value[size_t(i)] < value[size_t(weakest)] || id[size_t(i)] == 0) weakest = id[size_t(weakest)] == 0 ? weakest : i;
    }
    for (int i = 0; i < N; ++i)
        if (id[size_t(i)] == 0) {
            id[size_t(i)] = actor;
            value[size_t(i)] = amount;
            return;
        }
    if (value[size_t(weakest)] < amount) id[size_t(weakest)] = actor, value[size_t(weakest)] = amount;  // full: replace the weakest
}

float ThreatTable::of(int actor) const {
    for (int i = 0; i < N; ++i)
        if (id[size_t(i)] == actor) return value[size_t(i)];
    return 0;
}

void ThreatTable::set(int actor, float amount) {
    remove(actor);
    add(actor, amount);
}

void ThreatTable::remove(int actor) {
    for (int i = 0; i < N; ++i)
        if (id[size_t(i)] == actor) id[size_t(i)] = 0, value[size_t(i)] = 0;
}

bool ThreatTable::empty() const {
    for (int i = 0; i < N; ++i)
        if (id[size_t(i)] != 0) return false;
    return true;
}

float ThreatTable::top() const {
    float t = 0;
    for (int i = 0; i < N; ++i) t = std::max(t, value[size_t(i)]);
    return t;
}

Actor* WorldSim::pickEnemyTarget(const Actor& e, float range) {
    auto ok = [&](const Actor& o) { return o.faction != e.faction && o.alive() && o.instance == e.instance && dist2d(e, o) <= range; };
    // taunt overrides everything while it lasts
    if (e.fx.tauntTime > 0)
        if (Actor* t = find(e.fx.tauntBy); t && ok(*t)) return t;
    // highest threat; the current target keeps aggro until someone exceeds it by 10 %
    Actor* best = nullptr;
    float bestThreat = 0;
    Actor* current = nullptr;
    for (int i = 0; i < ThreatTable::N; ++i) {
        const int id = e.threat.id[size_t(i)];
        if (!id) continue;
        Actor* o = find(id);
        if (!o || !ok(*o)) continue;
        if (o->id == e.target) current = o;
        if (e.threat.value[size_t(i)] > bestThreat) bestThreat = e.threat.value[size_t(i)], best = o;
    }
    if (best) return current && e.threat.of(current->id) * 1.1f >= bestThreat ? current : best;
    // nobody has hurt it yet: proximity aggro, tanks draw the eye
    float bestScore = 0;
    for (Actor& o : actors_) {
        if (!ok(o)) continue;
        float s = (o.slot >= 0 && classDef(o.cls).role == PartyRole::Tank ? 3.0f : 1.0f) / (1.0f + dist2d(e, o) * 0.12f);
        if (o.id == e.lastAttacker) s += 0.8f;
        if (o.id == e.target) s += 0.5f;  // stickiness
        if (s > bestScore) bestScore = s, best = &o;
    }
    return best;
}

// ---------------------------------------------------------------------------------------------- party

void WorldSim::spawnBot(int slot) {
    PartySlot& ps = party_.slots[size_t(slot)];
    const BotProfile& prof = botProfile(ps.roster);
    const Actor& p = actors_[0];
    Actor b;
    b.id = nextId_++;
    b.faction = Faction::Player;
    b.slot = slot;
    b.bot = true;
    b.cls = ps.cls;
    b.name = prof.name;
    b.look = prof.look;
    b.instance = p.instance;
    b.maxHp = b.hp = classDef(ps.cls).maxHp;
    const float a = float(slot) * 1.3f;
    Vec2 at = flat(p.anim.pos) + Vec2{std::cos(a), std::sin(a)} * 1.6f;
    if (!walkable(b, at.x, at.y)) at = flat(p.anim.pos);
    b.anim.pos = {at.x, ground_.height(at.x, at.y), at.y};
    b.anim.yaw = p.anim.yaw;
    ps.actorId = b.id;
    actors_.push_back(b);  // may reallocate: callers hold no references
}

int WorldSim::fillParty(int targetSize) {
    if (actors_.empty()) return 0;
    const int added = fillWithBots(party_, seed_ ^ 0xb075u, targetSize);
    for (int i = 0; i < PARTY_SIZE; ++i)
        if (party_.slots[size_t(i)].kind == PartySlot::Kind::Bot && party_.slots[size_t(i)].actorId == 0) spawnBot(i);
    return added;
}

bool WorldSim::removeBot() {
    const int id = game::removeBot(party_);
    if (id == 0) return false;
    std::erase_if(actors_, [&](const Actor& a) { return a.id == id && a.id != actors_[0].id; });
    return true;
}

namespace {
/** Puts a party member into another class: pool, look (`look`) and every class-bound timer; position and facing stay. */
void retrain(Actor& a, ClassId cls, int look) {
    const float frac = a.maxHp > 0 ? std::clamp(a.hp / a.maxHp, 0.0f, 1.0f) : 1.0f;
    a.cls = cls;
    a.look = look;
    a.maxHp = classDef(cls).maxHp;
    if (a.alive()) a.hp = std::max(1.0f, a.maxHp * frac);
    resetSkills(a);
    abandonSkill(a);
    a.momentum = 0, a.momentumHold = 0;
    a.combo = 0, a.queuedAttack = false, a.heavySwing = false;
    a.perfectDodge = false;
    a.hitThisSwing.clear();
    a.heat = 0, a.shotFired = false, a.aimTarget = 0;
    a.evolution = {};
    a.boosts = {};
    a.triggered = {};
    a.fx = {};
    a.breath = 0;
    a.energy = a.maxEnergy, a.energyDelay = 0;
    const Action act = a.anim.action;
    if (a.alive() && (act == Action::Attack1 || act == Action::Attack2 || act == Action::Attack3 || act == Action::Cast || act == Action::Skill))
        a.anim.action = Action::None, a.anim.actionTime = 0;
    a.anim.attackStyle = classDef(cls).attackStyle;
    a.anim.attackStep = 0;
    a.anim.attackForm = PLAIN_FORM;
}
}  // namespace

bool WorldSim::swapPlayerClass(ClassId cls) { return !actors_.empty() && swapPlayerClass(cls, lookSex(actors_[0].look)); }

bool WorldSim::swapPlayerClass(ClassId cls, Sex sex) {
    if (actors_.empty() || cls == ClassId::Count) return false;
    Actor& p = actors_[0];
    if (p.cls == cls) {
        const int look = classLook(cls, sex);
        if (p.look == look) return false;
        p.look = look;
        return true;
    }
    const int botSlot = p.slot >= 0 ? swapClass(party_, p.slot, cls) : -1;
    retrain(p, cls, classLook(cls, sex));
    adoptEvolution(EvolutionProgress(progress_.evolution));
    adoptEquipment();
    if (botSlot >= 0) {
        const PartySlot& ps = party_.slots[size_t(botSlot)];
        if (Actor* b = find(ps.actorId)) {
            retrain(*b, ps.cls, botProfile(ps.roster).look);
            b->name = botProfile(ps.roster).name;
        }
    }
    return true;
}

// ---------------------------------------------------------------------------------------------- skills

float WorldSim::outgoing(const Actor& a) const {
    if (!heroic(a)) return a.damageMul * a.fx.weakness();
    return classDef(a.cls).damage * a.damageMul * a.boosts.factor(HeroStat::Attack) * a.fx.damageFactor();
}

float armorOf(const Actor& a) { return classDef(a.cls).armor + a.boosts.at(HeroStat::Armor); }
float critChanceOf(const Actor& a) { return classDef(a.cls).critChance + a.boosts.share(HeroStat::CritChance) + (a.fx.surgeTime > 0 ? a.fx.surgeCrit : 0.0f); }
float critDamageOf(const Actor& a) { return classDef(a.cls).critDamage + a.boosts.share(HeroStat::CritDamage) + (a.fx.surgeTime > 0 ? a.fx.surgeCritDamage : 0.0f); }
float heroMight(const Actor& a) {
    const ClassDef& cls = classDef(a.cls);
    const float critical = (1.0f + critChanceOf(a) * (critDamageOf(a) - 1.0f)) / (1.0f + cls.critChance * (cls.critDamage - 1.0f));
    int majors = 0;
    for (size_t slot = 0; slot < a.evolution.size(); ++slot) {
        const AbilityDefinition* ability = abilityLibrary().find(cls.skills[slot].id);
        for (int node = 0; ability && node < ability->nodeCount(); ++node) majors += a.evolution[slot].has(node) && ability->isKey(node) ? 1 : 0;
    }
    return a.damageMul * a.boosts.factor(HeroStat::Attack) * critical * (1.0f + EVOLVED_RANK_POWER * float(majors));
}
float healingPowerOf(const Actor& a) { return classDef(a.cls).healingPower + a.boosts.share(HeroStat::HealingPower); }

const SkillDef& skillOf(const Actor& a, int slot) {
    if (slot != BASIC_SLOT) return abilityDef(classDef(a.cls).skills[size_t(slot)].id, a.evolution[size_t(slot)]);
    const BasicAttack& attack = basicAttack(classDef(a.cls).attackStyle, a.anim.attackForm);
    AbilityId last = AbilityId::None;
    for (const AttackStep& step : attack.step)
        if (step.carrier != AbilityId::None) last = step.carrier;
    return abilityDef(last);
}

const SkillDef* runningAbility(const Actor& a) {
    return a.ability.active() ? &abilityDef(classDef(a.cls).skills[size_t(a.ability.slot)].id, a.ability.build) : nullptr;
}

bool evading(const Actor& a) {
    if (inDodgeBurst(a.anim)) return true;
    const SkillDef* sk = runningAbility(a);
    if (!sk) return false;
    if (a.ability.time >= sk->evadeFrom && a.ability.time < sk->evadeTo) return true;
    const MotionDef* stage = a.ability.stage >= 0 ? movingStage(*sk, a.ability.time) : nullptr;
    return stage && stage->evasive;
}

int skillCharges(const Actor& a, int slot) {
    const int most = std::max(1, int(std::lround(skillOf(a, slot).charges)));
    return a.cooldown[size_t(slot)] <= 0 ? most : std::max(0, most - 1 - int(a.drained[size_t(slot)]));
}

void spendSkill(Actor& a, int slot, float cooldown) {
    if (a.cooldown[size_t(slot)] > 0) ++a.drained[size_t(slot)];
    else a.cooldown[size_t(slot)] = cooldown;
    a.pause[size_t(slot)] = skillOf(a, slot).between;
}

bool skillReady(const Actor& a, int slot) { return slot >= 0 && slot < SKILL_SLOTS && a.pause[size_t(slot)] <= 0 && skillCharges(a, slot) > 0; }

void resetSkills(Actor& a) {
    a.cooldown = {};
    a.drained = {};
    a.pause = {};
    a.ropePause = 0;
    a.prelude = {};
}

void refundSkill(Actor& a, int slot) {
    if (slot < 0 || slot >= SKILL_SLOTS) return;
    if (a.drained[size_t(slot)] > 0) --a.drained[size_t(slot)];
    else a.cooldown[size_t(slot)] = 0;
}

bool passingThrough(const Actor& a) {
    if (a.ride.active()) return true;
    const SkillDef* sk = runningAbility(a);
    if (!sk) return false;
    const MotionDef& motion = motionStage(*sk, a.ability.stage);
    return motion.throughBodies && a.ability.time <= motion.end;
}

bool charging(const Actor& a) {
    const SkillDef* sk = runningAbility(a);
    return sk && sk->charge.active() && !a.ability.released && a.ability.held > 0;
}

void abandonSkill(Actor& a) {
    a.ability = {};
    a.fx.parryTime = 0;
    a.dashTime = 0;
    a.dashSpeed = 0;
    a.queuedSkill = -1;
    a.queuedSkillTimer = 0;
}

namespace {
constexpr float DUSTY_KNOCKBACK = 0.5f;
constexpr float AIM_ASSIST_BASE = 1.0f;          // metres of miss forgiven right in front of the caster
constexpr float AIM_ASSIST_PER_METRE = 0.10f;    // and per metre of distance (a cone that widens with range)
constexpr float AIM_ASSIST_MAX_ANGLE = 0.45f;    // radians: nothing further off the crosshair is ever picked
constexpr float ALLY_SHIELD_SECONDS = 6.0f;

bool partyAlly(const Actor& a, const Actor& o) { return o.faction == a.faction && (o.slot >= 0 || o.id == a.id) && o.instance == a.instance; }
}  // namespace

const Actor* WorldSim::aimAssist(const Actor& p, Vec2 aim, float range, bool allies) const {
    const float l = length(aim);
    if (l < 1e-3f) return nullptr;
    const Vec2 dir = aim * (1.0f / l);
    const Actor* best = nullptr;
    float bestScore = 1e9f;
    for (const Actor& o : actors_) {
        if (o.id == p.id || o.instance != p.instance || !o.reachable()) continue;
        if (allies ? !partyAlly(p, o) : o.faction == p.faction) continue;
        const Vec2 d = flat(o.anim.pos) - flat(p.anim.pos);
        const float along = dot(d, dir);
        const float dist = length(d);
        if (along <= 0.0f || dist > range + std::max(0.5f * o.anim.scale, colossalGirth(o))) continue;
        const float lateral = std::abs(d.x * dir.y - d.y * dir.x);
        const float allowed = AIM_ASSIST_BASE * o.anim.scale + AIM_ASSIST_PER_METRE * dist;
        if (lateral > allowed || std::atan2(lateral, along) > AIM_ASSIST_MAX_ANGLE) continue;
        float score = 2.0f * lateral / allowed + dist / std::max(range, 1.0f);
        if (allies) score -= 1.5f * (1.0f - o.hp / o.maxHp);
        if (score < bestScore) bestScore = score, best = &o;
    }
    if (const Actor* below = allies ? nullptr : preyBelow(p, aim, range); below && (!best || length(below->anim.pos - p.anim.pos) < length(best->anim.pos - p.anim.pos))) return below;
    return best;
}

void WorldSim::shove(Actor& a, Vec2 dir, float dist, float time) {
    const float l = length(dir);
    a.dashDir = l > 1e-4f ? dir * (1.0f / l) : facing(a);
    a.dashTime = time;
    a.dashSpeed = std::max(dist, 0.0f) / time;
}

void WorldSim::launchProjectile(Actor& a, const SkillDef& sk, float scale) {
    if (predicting_) return;
    const AbilityRun& run = a.ability;
    Vec2 dir = run.aim;
    if (const Actor* t = run.target ? find(run.target) : nullptr; t && t->alive() && t->faction != a.faction) {
        const Vec2 d = flat(t->anim.pos) - flat(a.anim.pos);
        if (length(d) > 1e-3f) dir = d * (1.0f / length(d));
    }
    Projectile pr = abilityShot(a, sk, run.slot, dir, sk.damage * scale * outgoing(a) * (1.0f + 0.25f * run.momentum));
    pr.share = std::min(scale, 1.0f);
    constexpr float UPHILL = 0.6f;
    const Actor* mark = find(run.target);
    pr.climb = mark ? climbTowards(mark, pr.pos, a.anim.airborne || std::abs(mark->anim.pos.y - a.anim.pos.y) > UPHILL) : climbOfView(a);
    if (sk.charge.active()) {
        constexpr float GIRTH = 0.3f;
        pr.charge = run.charge;
        pr.girth = GIRTH * (sk.charge.size - 1) * run.charge;
        pr.pierces += int(sk.charge.pierce * run.charge + 1e-3f);
        pr.bounces = run.charge >= 0.99f ? int(std::lround(sk.bounces)) : 0;
    }
    releaseFan(pr, sk);
    raise(a, TriggerEvent::Release, {sk, run.slot, pr.pos, dir, run.target, 0, pr.share, run.charge});
}

Projectile WorldSim::abilityShot(const Actor& owner, const SkillDef& sk, int slot, Vec2 direction, float amount) const {
    Projectile pr;
    pr.owner = owner.id;
    pr.from = owner.faction;
    pr.skill = slot;
    pr.ability = sk.id;
    pr.build = sk.build;
    pr.dir = direction;
    pr.pos = owner.anim.pos + Vec3{direction.x * 0.5f, 1.35f * owner.anim.scale, direction.y * 0.5f};
    pr.left = sk.range;
    pr.damage = amount;
    pr.threat = sk.threat;
    pr.speed = sk.projectileSpeed;
    pr.pierces = int(std::lround(sk.pierceBodies));
    pr.rebounds = int(std::lround(sk.ricochet));
    pr.homing = sk.homing;
    pr.hunts = sk.seeks;
    pr.left = std::max(pr.left, sk.seeks * sk.projectileSpeed);
    return pr;
}

void WorldSim::aimFromAbove(Projectile& shot, const Actor& target) {
    constexpr float CHEST_HEIGHT = 1.1f, SHORTEST_WAY = 0.5f;
    const float way = std::max(length(flat(target.anim.pos) - flat(shot.pos)), SHORTEST_WAY);
    shot.climb = (target.anim.pos.y + CHEST_HEIGHT * target.anim.scale - shot.pos.y) / way;
}

void WorldSim::releaseFan(const Projectile& shot, const SkillDef& sk) {
    projectiles_.push_back(shot);
    const int siblings = int(std::lround(sk.volley));
    for (int k = 0; k < siblings; ++k) {
        Projectile sibling = shot;
        const float side = k % 2 == 0 ? 1.0f : -1.0f;
        sibling.dir = rotateOnGround(shot.dir, side * sk.volleyAngle * float(k / 2 + 1));
        sibling.damage *= sk.volleyShare;
        sibling.share *= sk.volleyShare;
        projectiles_.push_back(sibling);
    }
}

void WorldSim::guardActor(Actor& o, float guard, float seconds) {
    if (o.fx.guardTime <= 0 || guard >= o.fx.guard) o.fx.guard = guard;
    o.fx.guardTime = std::max(o.fx.guardTime, seconds);
}

void WorldSim::tauntOnto(Actor& a, Actor& o, float seconds) {
    if (seconds <= 0 || !o.alive()) return;
    o.fx.tauntTime = std::max(o.fx.tauntTime, seconds);
    o.fx.tauntBy = a.id;
    o.threat.set(a.id, std::max(o.threat.top() * 1.1f, o.threat.of(a.id)) + 10.0f);
    o.target = a.id;
    if (o.instance && !o.engaged) engagePack(o);
}

/** The stronger damage over time wins; a body that is already burning keeps its beat, so quick auras do not put off the next tick for ever. */
/** Fire is stoked: every further blow of heat burns hotter and starts the time anew. Burning ground only keeps it going. */
void WorldSim::setAlight(const Actor& by, Actor& o, const SkillDef& sk, float perSecond, float seconds, bool stokes) {
    constexpr float HOTTER = 2.0f, HOTTEST = 12.0f;
    if (perSecond <= 0 || seconds <= 0 || !o.alive()) return;
    float strength = perSecond * outgoing(by);
    SkillEffects& fx = o.fx;
    const bool already = fx.bleedTime > 0;
    if (already && sk.burns && abilityDef(fx.bleedFrom).burns) strength = std::max({strength, fx.bleed, stokes ? std::min(fx.bleed + HOTTER * outgoing(by), HOTTEST * outgoing(by)) : 0.0f});
    if (already && fx.bleed > strength) return;
    if (!already) fx.bleedTick = 1.0f;
    fx.bleedTime = std::max(already ? fx.bleedTime : 0.0f, seconds);
    fx.bleed = strength, fx.bleedBy = by.id, fx.bleedFrom = sk.look;
}

void WorldSim::skillHit(Actor& a, Actor& o, const SkillDef& sk, float amount, Vec2 push, const EvolvedMoment& moment) {
    float dmg = amount + (a.ability.reaping ? reapNotches(a, o, sk) : 0.0f);
    const bool executed = sk.execute > 0 && o.maxHp > 0 && o.hp / o.maxHp < sk.threshold;
    if (executed) dmg *= 1.0f + sk.execute;
    if (executed) flourish(BodyFlourish::Finisher, a, o);
    const float hp0 = o.hp;
    raiseArmored(a, TriggerEvent::ArmorHit, o);
    chargedStrike(a, a.anim.pos, o);
    if (std::vector<int>& bodies = a.ability.cutBodies; sk.surge > 0 && a.ability.slot == moment.slot && std::find(bodies.begin(), bodies.end(), o.id) == bodies.end()) bodies.push_back(o.id);
    if (sk.markTime > 0) layMark(a, o, sk, moment.slot, sk.markTime);
    const bool splinters = breaksIce(a, o, sk);
    if (splinters) shatter(a.id, o);
    setOffShaken(a.id, o, moment.slot);
    damage(a, o, dmg, sk.threat);
    shakeSpore(a, o);
    const float hitHold = std::clamp(0.035f + dmg * 0.0007f + (sk.stun > 0 ? 0.025f : 0.0f) + (executed ? 0.03f : 0.0f), 0.035f, 0.09f);
    o.hitStop = std::max(o.hitStop, hitHold);
    if (const float dealt = hp0 - o.hp; dealt > 0 && sk.leech > 0) {
        heal(a, a, dealt * sk.leech);
        flourish(BodyFlourish::LifeSteal, a, o);
    }
    shadeFollows(a, sk, moment, amount);
    raise(a, TriggerEvent::Hit, moment);
    if (constexpr float MOST_OF_IT = 0.6f; sk.falloff < 1 && amount >= MOST_OF_IT * sk.damage * outgoing(a)) raise(a, TriggerEvent::Riddled, moment);
    if (splinters) raise(a, TriggerEvent::Shattered, moment);
    if (!o.alive()) return raise(a, TriggerEvent::Kill, moment);
    setAlight(a, o, sk, sk.dot, sk.dotTime);
    if (moment.generation == 0 && !a.ability.reaping) addNotches(a, o, int(std::lround(sk.notches)), &sk, moment.slot);
    tauntOnto(a, o, sk.taunt);
    const float nearness = sk.falloff < 1 ? std::clamp(amount / std::max(sk.damage * outgoing(a), 0.01f), 0.0f, 1.0f) : 1.0f, force = nearness * nearness;
    if (sk.stun > 0 || sk.slow > 0 || sk.knockback > 0) applyControl(a.id, o, sk.stun, sk.slow, sk.slowTime, sk.knockback * force, push);
    if (sk.knockback > 0) hurl(a, o, sk.crash * outgoing(a), moment.generation, &sk, moment.slot);
    if (sk.knockback > 0) hurl(a, o, sk, moment.slot);
}

void WorldSim::skillReachAlly(Actor& a, Actor& o, const SkillDef& sk, float scale) {
    if (!o.alive()) {
        if (sk.revive <= 0) return;
        o.hp = std::max(1.0f, o.maxHp * sk.revive);
        o.deadTime = 0;
        o.regenDelay = 6.0f;
        o.fx = {};
        o.anim.action = Action::None;
        o.anim.actionTime = 0;
        abandonSkill(o);
        events_.push_back({CombatEvent::Heal, a.id, o.id, o.hp, o.anim.pos + Vec3{0, 1.8f, 0}});
        flourish(BodyFlourish::Revival, a, o);
        const float th = o.hp * 0.5f * classDef(a.cls).threat;
        for (Actor& e : actors_)
            if (e.faction == Faction::Hostile && e.alive() && !e.threat.empty() && e.instance == a.instance) e.threat.add(a.id, th);
        return;
    }
    if (sk.heal > 0) mend(a, o, sk.heal * scale * healingOf(a), sk);
    if (sk.shield > 0) heal(a, o, 0, sk.shield * scale * healingOf(a), sk.guardTime > 0 ? sk.guardTime : ALLY_SHIELD_SECONDS);
    if (sk.shield > 0) events_.push_back({CombatEvent::Absorb, a.id, o.id, 0, o.anim.pos + Vec3{0, 1.6f, 0}});
    if (sk.allyGuard > 0 && o.id != a.id) guardActor(o, sk.allyGuard, sk.guardTime);
    if (sk.regen > 0 && sk.regenTime > 0) {
        o.fx.regen = sk.regen * scale * healingOf(a);
        o.fx.regenTicks = std::max(1, int(std::lround(sk.regenTime)));
        o.fx.regenTick = 1.0f;
        o.fx.regenBy = a.id;
    }
}

void WorldSim::flourish(BodyFlourish kind, const Actor& by, const Actor& at) {
    CombatEvent e{CombatEvent::Flourish, by.id, at.id, 0, at.anim.pos, -1, AttackStyle::Sword, uint8_t(kind)};
    e.from = by.anim.pos;
    events_.push_back(e);
}

bool WorldSim::applyControl(int byId, Actor& o, float stun, float slow, float slowTime, float knockback, Vec2 push) {
    if (predicting_) return false;
    if (!o.alive() || o.kind == EnemyKind::Boss || heroic(o)) return false;
    bool interrupted = false;
    o.lastAttacker = byId;
    if (o.instance && !o.engaged) engagePack(o);
    if (stun > 0) {
        if (o.casting > 0) {
            o.casting = 0;
            std::erase_if(telegraphs_, [&](const Telegraph& tg) { return tg.owner == o.id && !tg.heal; });
            interrupted = true;
            events_.push_back({CombatEvent::Interrupt, byId, o.id, 0, o.anim.pos + Vec3{0, 2.0f * o.anim.scale, 0}});
        }
        o.fx.stunTime = std::max(o.fx.stunTime, stun);
        o.heavySwing = false;
        o.queuedAttack = false;
        startAction(o, Action::Hit);
    }
    if (slow > 0 && slowTime > 0) {
        o.fx.slow = std::max(o.fx.slowTime > 0 ? o.fx.slow : 0.0f, std::clamp(slow, 0.0f, 0.9f));
        o.fx.slowTime = std::max(o.fx.slowTime, slowTime);
    }
    constexpr float SHOVE_SECONDS = 0.2f;
    const bool fliesFaster = o.fx.hurlTime > 0 && o.dashTime > 0 && o.dashSpeed > knockback / SHOVE_SECONDS;
    if (knockback > 0 && o.kind != EnemyKind::Brute && o.casting <= 0 && !fliesFaster) {
        shove(o, push, knockback, SHOVE_SECONDS);
        if (const Actor* by = find(byId); by && knockback >= DUSTY_KNOCKBACK) flourish(BodyFlourish::Knocked, *by, o);
    }
    return interrupted;
}

void WorldSim::tickSkills(Actor& a, float dt) {
    const float recovery = dt * a.boosts.factor(HeroStat::Recovery) * a.fx.recoveryFactor();
    a.fx.stallTime = std::max(0.0f, a.fx.stallTime - dt);
    a.ropePause = std::max(0.0f, a.ropePause - dt);
    for (int slot = 0; slot < SKILL_SLOTS; ++slot) {
        float &left = a.cooldown[size_t(slot)], &waiting = a.prelude[size_t(slot)];
        if (waiting > 0 && (waiting -= dt) <= 0) waiting = 0, spendSkill(a, slot, skillOf(a, slot).cooldown);
        left = std::max(0.0f, left - recovery);
        if (!a.ability.active() || a.ability.slot != slot) a.pause[size_t(slot)] = std::max(0.0f, a.pause[size_t(slot)] - dt);
        if (left <= 0 && a.drained[size_t(slot)] > 0) --a.drained[size_t(slot)], left = skillOf(a, slot).cooldown;
    }
    SkillEffects& f = a.fx;
    if (f.guardTime > 0 && (f.guardTime -= dt) <= 0) f.guardTime = 0, f.wardSlot = -1, f.wardBreath = 0, f.blocked = 0;
    f.tauntTime = std::max(0.0f, f.tauntTime - dt);
    f.stunTime = std::max(0.0f, f.stunTime - dt);
    f.hasteTime = std::max(0.0f, f.hasteTime - dt);
    f.powerTime = std::max(0.0f, f.powerTime - dt);
    f.surgeTime = std::max(0.0f, f.surgeTime - dt);
    beatArmor(a, dt);
    if (f.armorTime > 0 && f.armorTime <= dt) raiseArmored(a, TriggerEvent::ArmorEnd, a);
    f.armorTime = std::max(0.0f, f.armorTime - dt);
    f.wardPause = std::max(0.0f, f.wardPause - dt);
    f.parryTime = std::max(0.0f, f.parryTime - dt);
    if (f.parryTime <= 0) f.parryBy = 0;
    tickFrost(a, dt);
    tickRemedies(a, dt);
    tickBulwark(a, dt);
    tickBlade(a, dt);
    tickElements(a, dt);
    tickMarksman(a, dt);
    tickBladeElements(a, dt);
    tickBulwarkElements(a, dt);
    tickRemedyElements(a, dt);
    f.parried = false;
    if (f.heatTime > 0 && (f.heatTime -= dt) <= 0) f.heatTime = 0, queueBlast(a, 0);
    f.markTime = std::max(0.0f, f.markTime - dt);
    f.markFresh = std::max(0.0f, f.markFresh - dt);
    if (f.slowTime > 0 && (f.slowTime -= dt) <= 0) f.slowTime = 0, f.slow = 0;
    if (f.regenTicks > 0 && (f.regenTick -= dt) <= 0) {
        f.regenTick += 1.0f;
        --f.regenTicks;
        if (Actor* by = find(f.regenBy)) heal(*by, a, f.regen);
        else a.hp = std::min(a.maxHp, a.hp + f.regen);
    }
    for (AllyRelief& r : f.relief) r.left = std::max(0.0f, r.left - dt);
    if (f.aid.ticks > 0 && (f.aid.tick -= dt) <= 0) {
        f.aid.tick += 1.0f;
        --f.aid.ticks;
        const float before = a.hp;
        a.hp = std::min(a.maxHp, a.hp + f.aid.amount);
        if (a.hp > before) events_.push_back({CombatEvent::Heal, a.id, a.id, a.hp - before, a.anim.pos + Vec3{0, 1.8f, 0}});
    }
    if (f.shieldTime > 0 && (f.shieldTime -= dt) <= 0) f.shield = 0;
    a.dashTime = std::max(0.0f, a.dashTime - dt);
    tendCurse(a, dt);
    if (f.bleedTime > 0) {
        f.bleedTime -= dt;
        if ((f.bleedTick -= dt) <= 0) {
            f.bleedTick += 1.0f;
            const Vec3 from = a.anim.pos;
            f.smouldering = true;
            damageFrom(f.bleedBy, from, a, f.bleed * fireStoked(a), 1.0f, false, true);
            f.smouldering = false;
        }
    }
}

void WorldSim::projectileHit(Projectile& pr, Actor& hit) {
    Actor* owner = pr.skill >= 0 ? find(pr.owner) : nullptr;
    if (!owner) {
        if (Actor* by = find(pr.owner)) {
            raiseArmored(*by, TriggerEvent::ArmorHit, hit);
            chargedStrike(*by, by->anim.pos, hit);
        }
        damageFrom(pr.owner, pr.pos, hit, pr.damage * (hit.faction == Faction::Player ? hit.fx.exposure(ReliefFrom::Ranged) : 1.0f), pr.threat);
        if (hit.faction == Faction::Player) {
            afflict(hit, pr.slow, pr.slowTime, pr.knockback, flat(pr.pos) - pr.dir);
            layCurse(hit, pr.curse, pr.owner);
        }
        else if (hit.alive() && (pr.stun > 0 || pr.slow > 0 || pr.knockback > 0)) applyControl(pr.owner, hit, pr.stun, pr.slow, pr.slowTime, pr.knockback, pr.dir);
        if (Actor* by = pr.ability != AbilityId::None ? find(pr.owner) : nullptr) raise(*by, TriggerEvent::Hit, {abilityDef(pr.ability), BASIC_SLOT, hit.anim.pos, pr.dir, hit.id, 0, pr.share});
        pr.hits.push_back(hit.id);
        if (pr.pierces-- <= 0) pr.left = -1;
        return;
    }
    std::optional<SkillDef> charged;
    if (pr.charge > 0) charged = chargedSkill(abilityDef(pr.ability, pr.build), pr.charge);
    if (pr.drone) {
        constexpr float PRICK = 0.25f;
        charged = abilityDef(pr.ability, pr.build);
        charged->knockback = charged->crash = 0, charged->stun = std::min(charged->stun, PRICK);
    }
    const SkillDef& sk = charged ? *charged : abilityDef(pr.ability, pr.build);
    const EvolvedMoment moment{sk, pr.skill, pr.pos, pr.dir, hit.id, pr.generation, pr.share, pr.charge};
    events_.push_back({CombatEvent::SkillImpact, owner->id, hit.id, pr.damage, pr.pos, pr.skill});
    skillHit(*owner, hit, sk, pr.damage, pr.dir, moment);
    raise(*owner, TriggerEvent::Impact, moment);
    if (pr.rebounds > 0) rebound(*owner, pr, sk, hit.id);
    pr.rebounds = 0;
    pr.hits.push_back(hit.id);
    if (pr.bounces > 0 && flyOn(pr, *owner, hit.id)) return;
    if (!sk.pierce && pr.pierces-- <= 0) pr.left = -1;
    if (pr.left > 0) aimOnward(pr, *owner);
}

/** A shot that has passed through a body heads for the height of the next one in its way, or flies level. */
void WorldSim::aimOnward(Projectile& shot, const Actor& owner) {
    constexpr float LANE = 1.5f;
    const Actor* next = nullptr;
    float nearest = shot.left;
    for (const Actor& o : actors_) {
        const Vec2 way = flat(o.anim.pos) - flat(shot.pos);
        const float ahead = dot(way, shot.dir);
        if (o.faction == owner.faction || !o.reachable() || o.instance != owner.instance || ahead <= 0 || ahead >= nearest || length(way - shot.dir * ahead) > LANE * o.anim.scale) continue;
        if (std::find(shot.hits.begin(), shot.hits.end(), o.id) != shot.hits.end()) continue;
        next = &o, nearest = ahead;
    }
    if (next) aimFromAbove(shot, *next);
    else shot.climb = 0;
}

void WorldSim::updateProjectiles(float dt) {
    projectiles_.insert(projectiles_.end(), bornProjectiles_.begin(), bornProjectiles_.end());
    bornProjectiles_.clear();
    for (Projectile& pr : projectiles_) {
        if (pr.left <= 0 || heldInStillness(pr)) continue;
        if (pr.hunts > 0) {
            pr.hunts -= dt;
            if (pr.hunts <= 0) {
                pr.left = 0;
                continue;
            }
            huntOn(pr, dt);
        }
        else if (pr.homing > 0) steerHoming(pr, dt);
        const float step = pr.speed * dt / std::sqrt(1.0f + pr.climb * pr.climb);
        const Vec2 p0{pr.pos.x, pr.pos.z};
        pr.pos.x += pr.dir.x * step;
        pr.pos.z += pr.dir.y * step;
        const float fromY = pr.pos.y;
        pr.pos.y += pr.climb * step;
        pr.left -= step;
        raiseFlight(pr, std::exchange(pr.flown, pr.flown + step));
        if (pr.left <= 0 && pr.returns > 0) turnRound(pr);
        if (pr.homeward && flyHome(pr)) continue;
        if (pr.skill >= 0 && !pr.split) passLens(pr, p0);
        Actor* hit = nullptr;
        float hitT = 2;
        for (Actor& o : actors_) {
            if (!o.reachable() || o.instance != run_.active || o.id == pr.owner) continue;
            const bool enemy = o.faction != pr.from;
            if (!enemy && !(pr.hitsAllies && o.slot >= 0)) continue;
            if (std::find(pr.hits.begin(), pr.hits.end(), o.id) != pr.hits.end()) continue;
            const Vec2 c = flat(o.anim.pos) - p0;
            const float along = std::clamp(dot(c, pr.dir), 0.0f, step);
            if (std::abs(o.anim.pos.y + 1.0f * o.anim.scale - (fromY + pr.climb * along)) > 1.4f * o.anim.scale) continue;
            if (length(c - pr.dir * along) > std::max(0.45f * o.anim.scale, colossalGirth(o)) + PROJECTILE_HIT_MARGIN + pr.width + pr.girth) continue;
            if (along / std::max(step, 1e-4f) < hitT) hitT = along / std::max(step, 1e-4f), hit = &o;
        }
        if (hit) {
            projectileHit(pr, *hit);
            if (pr.left <= 0) continue;
        }
        bool wall = false;
        if (run_.active && dungeon_) {
            wall = !dungeon_->walkable(pr.pos.x, pr.pos.z, 0.0f);
        } else {
            wall = (city_ && city_->blocked(pr.pos.x, pr.pos.z, 0.0f)) || pr.pos.y < ground_.height(pr.pos.x, pr.pos.z, pr.pos.y);
            if (!wall && authoredCol_ && !authoredCol_->empty() && step > 1e-4f) {
                float hitDist = 0.0f;
                const Vec3 start{p0.x, fromY, p0.y};
                const float steepness = std::sqrt(1.0f + pr.climb * pr.climb);
                const Vec3 rayDir = Vec3{pr.dir.x, pr.climb, pr.dir.y} * (1.0f / steepness);
                if (authoredCol_->raycast(start, rayDir, step * steepness, hitDist)) {
                    pr.pos = start + rayDir * hitDist;
                    wall = true;
                }
            }
        }
        if (wall && pr.drone) {
            constexpr float TURNS_BACK = 2.4f, OFF_THE_GROUND = 0.6f;
            pr.pos = {p0.x, std::max(fromY, ground_.height(p0.x, p0.y, fromY) + OFF_THE_GROUND), p0.y};
            pr.dir = rotateOnGround(pr.dir, TURNS_BACK), pr.climb = 0;
            wall = false;
        }
        wall = wall || stoppedByZone(pr, p0) || strikesDud(pr, p0);
        if (wall && (pr.returns > 0 || pr.homeward)) {
            pr.pos = {p0.x, fromY, p0.y};
            if (pr.returns > 0) turnRound(pr);
            wall = false;
        }
        if (wall) {
            pr.left = -1;
            events_.push_back({CombatEvent::Impact, pr.owner, 0, 0, pr.pos, pr.skill});
            if (Actor* owner = pr.skill >= 0 ? find(pr.owner) : nullptr) raise(*owner, TriggerEvent::Impact, {abilityDef(pr.ability, pr.build), pr.skill, pr.pos, pr.dir * -1.0f, 0, pr.generation, pr.share, pr.charge});
            if (pr.bounces > 0) {
                pr.pos.x = p0.x, pr.pos.y = std::max(pr.pos.y, fromY), pr.pos.z = p0.y;
                if (const Actor* owner = find(pr.owner)) flyOn(pr, *owner, 0);
            }
        }
    }
    std::erase_if(projectiles_, [](const Projectile& p) { return p.left <= 0; });
}

}  // namespace game
