// Class skills, threat and the party roster in the world: part of WorldSim (see world_sim.hpp).
// Every skill of every party member - player or bot - starts in useSkill() and lands in resolveSkill().
#include <algorithm>
#include <cmath>

#include "game/content/city.hpp"
#include "game/sim/world_sim.hpp"

namespace game {
using namespace mm;

namespace {
float angleDiff(float a, float b) { return std::remainder(b - a, 2 * PI); }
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
    a.castSkill = -1, a.castLeft = 0, a.castTarget = 0, a.skillFace = 0;
    a.dashTime = 0, a.dashSpeed = 0, a.dashSkill = -1, a.dashTarget = 0;
    a.momentum = 0, a.momentumHold = 0, a.skillMomentum = 0;
    a.combo = 0, a.queuedAttack = false, a.heavySwing = false;
    a.queuedSkill = -1, a.queuedSkillTimer = 0, a.queuedDodgeTimer = 0, a.perfectDodge = false;
    a.hitThisSwing.clear();
    a.heat = 0, a.shotFired = false, a.aimTarget = 0;
    a.fx = {};
    a.energy = a.maxEnergy, a.energyDelay = 0;
    const Action act = a.anim.action;
    if (a.alive() && (act == Action::Attack1 || act == Action::Attack2 || act == Action::Attack3 || act == Action::Cast || act == Action::Skill))
        a.anim.action = Action::None, a.anim.actionTime = 0;
    a.anim.attackStyle = classDef(cls).attackStyle;
    a.anim.attackStep = 0;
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
    if (a.faction != Faction::Player) return a.damageMul;
    return classDef(a.cls).damage * a.damageMul;
}

int skillCharges(const Actor& a, int slot) {
    if (slot < 0 || slot >= SKILL_SLOTS) return 0;
    const SkillDef& sk = classDef(a.cls).skills[size_t(slot)];
    if (sk.charges <= 1) return a.cooldown[size_t(slot)] > 0 ? 0 : 1;
    return std::max(0, sk.charges - int(a.spent[size_t(slot)]));
}

bool skillReady(const Actor& a, int slot) {
    return slot >= 0 && slot < SKILL_SLOTS && a.cooldown[size_t(slot)] <= 0 && skillCharges(a, slot) > 0;
}

void resetSkills(Actor& a) {
    a.cooldown = {};
    a.spent = {};
    a.recharge = {};
}

void refundSkill(Actor& a, int slot) {
    if (slot < 0 || slot >= SKILL_SLOTS) return;
    const size_t k = size_t(slot);
    a.cooldown[k] = 0;
    if (classDef(a.cls).skills[k].charges <= 1 || a.spent[k] == 0) return;
    if (--a.spent[k] == 0) a.recharge[k] = 0;
}

void abandonSkill(Actor& a) {
    a.castSkill = -1;
    a.castLeft = 0;
    a.castTarget = 0;
    a.skillFace = 0;
    a.dashTime = 0;
    a.dashSpeed = 0;
    a.dashSkill = -1;
    a.dashTarget = 0;
    a.queuedSkill = -1;
    a.queuedSkillTimer = 0;
    a.queuedDodgeTimer = 0;
}

namespace {
constexpr float AIM_ASSIST_BASE = 1.0f;          // metres of miss forgiven right in front of the caster
constexpr float AIM_ASSIST_PER_METRE = 0.10f;    // and per metre of distance (a cone that widens with range)
constexpr float AIM_ASSIST_MAX_ANGLE = 0.45f;    // radians: nothing further off the crosshair is ever picked
constexpr float LOB_DEFAULT_DISTANCE = 10.0f;    // a throw without an aim point or target lands this far ahead
constexpr float ALLY_SHIELD_SECONDS = 6.0f;

bool hostileTo(const Actor& a, const Actor& o) { return o.faction != a.faction && o.alive() && o.instance == a.instance; }
bool partyAlly(const Actor& a, const Actor& o) { return o.faction == a.faction && (o.slot >= 0 || o.id == a.id) && o.instance == a.instance; }
bool movable(const Actor& o) { return o.kind != EnemyKind::Boss && o.kind != EnemyKind::Brute && o.casting <= 0; }
bool alreadyHit(const Actor& a, int id) { return std::find(a.hitThisSwing.begin(), a.hitThisSwing.end(), id) != a.hitThisSwing.end(); }
}  // namespace

const Actor* WorldSim::aimAssist(const Actor& p, Vec2 aim, float range, bool allies) const {
    const float l = length(aim);
    if (l < 1e-3f) return nullptr;
    const Vec2 dir = aim * (1.0f / l);
    const Actor* best = nullptr;
    float bestScore = 1e9f;
    for (const Actor& o : actors_) {
        if (o.id == p.id || o.instance != p.instance || !o.alive() || o.enemy.hidden()) continue;
        if (allies ? !partyAlly(p, o) : o.faction == p.faction) continue;
        const Vec2 d = flat(o.anim.pos) - flat(p.anim.pos);
        const float along = dot(d, dir);
        const float dist = length(d);
        if (along <= 0.0f || dist > range + 0.5f * o.anim.scale) continue;
        const float lateral = std::abs(d.x * dir.y - d.y * dir.x);
        const float allowed = AIM_ASSIST_BASE * o.anim.scale + AIM_ASSIST_PER_METRE * dist;
        if (lateral > allowed || std::atan2(lateral, along) > AIM_ASSIST_MAX_ANGLE) continue;
        float score = 2.0f * lateral / allowed + dist / std::max(range, 1.0f);
        if (allies) score -= 1.5f * (1.0f - o.hp / o.maxHp);
        if (score < bestScore) bestScore = score, best = &o;
    }
    return best;
}

void WorldSim::playSkillAnim(Actor& a, const SkillDef& sk) {
    a.anim.action = Action::Skill;
    a.anim.actionTime = 0;
    a.anim.skillAnim = sk.anim;
    a.queuedAttack = false;
    a.combo = 0;
    a.swingId++;
    a.hitThisSwing.clear();
    a.heavySwing = false;
}

void WorldSim::releaseCastSkill(Actor& a, float dt) {
    if (a.castSkill < 0 || (a.castLeft -= dt) > 0) return;
    const int slot = a.castSkill;
    a.castSkill = -1;
    if (!a.alive()) return;
    if (const Actor* t = a.castTarget ? find(a.castTarget) : nullptr; t && t != &a && t->alive()) {
        const Vec2 d = flat(t->anim.pos) - flat(a.anim.pos);
        if (length(d) > 1e-3f) a.anim.yaw = std::atan2(d.x, d.y);
        if (classDef(a.cls).skills[size_t(slot)].effect == SkillEffect::Lob) a.castAt = flat(t->anim.pos);
    }
    resolveSkill(a, slot, a.castTarget, a.castAt);
}

bool WorldSim::faceSkillTarget(Actor& a, float dt) {
    constexpr float FACE_AFTER_RELEASE = 0.15f;
    constexpr float FACE_RATE = 16.0f;
    CharacterState& s = a.anim;
    if (s.action != Action::Skill || a.dashTime > 0 || s.actionTime >= skillAnimTiming(s.skillAnim).impact() + FACE_AFTER_RELEASE) return false;
    const Actor* f = a.skillFace ? find(a.skillFace) : nullptr;
    if (!f || !f->alive()) return false;
    s.yaw += angleDiff(s.yaw, std::atan2(f->anim.pos.x - s.pos.x, f->anim.pos.z - s.pos.z)) * (1.0f - std::exp(-dt * FACE_RATE));
    return true;
}

void WorldSim::startDash(Actor& a, Vec2 dir, float dist, float time, int impactSkill, int target) {
    const float l = length(dir);
    a.dashDir = l > 1e-4f ? dir * (1.0f / l) : facing(a);
    a.dashTime = time;
    a.dashSpeed = std::max(dist, 0.0f) / time;
    a.dashSkill = impactSkill;
    a.dashTarget = target;
}

Vec2 WorldSim::lobPoint(const Actor& a, const SkillDef& sk, const Actor* target, const Vec2* aimPoint) const {
    const Vec2 from = flat(a.anim.pos);
    Vec2 to = target && target != &a ? flat(target->anim.pos) : aimPoint ? *aimPoint : from + facing(a) * std::min(sk.range, LOB_DEFAULT_DISTANCE);
    const Vec2 d = to - from;
    if (length(d) > sk.range) to = from + d * (sk.range / length(d));
    return to;
}

bool WorldSim::useSkill(Actor& a, int slot, int targetId, const Vec2* aimPoint) {
    if (slot < 0 || slot >= SKILL_SLOTS || !a.alive() || a.faction != Faction::Player) return false;
    const SkillDef& sk = classDef(a.cls).skills[size_t(slot)];
    const Action act = a.anim.action;
    if (!skillReady(a, slot) || a.castSkill >= 0 || a.dashTime > 0) return false;
    if ((act == Action::Dodge && a.anim.actionTime < DODGE_BURST) || act == Action::Death) return false;
    Actor* t = targetId ? find(targetId) : nullptr;
    if (t && (t == &a || t->instance != a.instance || (!t->alive() && !(sk.revive > 0 && partyAlly(a, *t))))) t = nullptr;
    a.skillMomentum = a.momentum;
    a.momentumHold = std::max(a.momentumHold, sk.castTime + 1.1f);
    a.cooldown[size_t(slot)] = sk.cooldown;
    if (sk.charges > 1 && a.spent[size_t(slot)]++ == 0) a.recharge[size_t(slot)] = sk.recharge;  // the first spent charge starts the clock
    a.holstered = false;  // a stowed weapon comes out on the way (fast draw while the skill swings)
    if (t && sk.effect != SkillEffect::BackJump) {
        const Vec2 d = flat(t->anim.pos) - flat(a.anim.pos);
        if (length(d) > 1e-3f) a.anim.yaw = std::atan2(d.x, d.y);  // turn into the skill
    }
    playSkillAnim(a, sk);
    a.skillFace = t && t->faction != a.faction ? t->id : 0;
    events_.push_back({CombatEvent::Skill, a.id, t ? t->id : 0, 0, a.anim.pos + Vec3{0, 1.3f, 0}, slot});
    const Vec2 at = lobPoint(a, sk, t, aimPoint);
    if (sk.castTime > 0) {
        a.castSkill = slot;
        a.castLeft = sk.castTime;
        a.castTarget = t ? t->id : 0;
        a.castAt = at;
        return true;
    }
    resolveSkill(a, slot, t ? t->id : 0, at);
    return true;
}

void WorldSim::launchProjectiles(Actor& a, int slot, Vec2 dir, int count, float spread) {
    const SkillDef& sk = classDef(a.cls).skills[size_t(slot)];
    const float m = std::clamp(a.skillMomentum, 0.0f, 1.0f);
    const float base = std::atan2(dir.x, dir.y);
    for (int k = 0; k < count; ++k) {
        const float ang = base + (count > 1 ? spread * (float(k) / float(count - 1) - 0.5f) : 0.0f);
        Projectile pr;
        pr.owner = a.id;
        pr.from = a.faction;
        pr.skill = slot;
        pr.dir = {std::sin(ang), std::cos(ang)};
        pr.pos = a.anim.pos + Vec3{pr.dir.x * 0.5f, 1.35f * a.anim.scale, pr.dir.y * 0.5f};
        pr.climb = climbTowards(find(a.aimTarget ? a.aimTarget : a.target), pr.pos);
        pr.left = sk.range;
        pr.damage = sk.damage * outgoing(a) * (1.0f + 0.25f * m);
        pr.threat = sk.threat;
        pr.speed = sk.speed * (1.0f + 0.15f * m);
        pr.stun = sk.stun, pr.slow = sk.slow, pr.slowTime = sk.slowTime, pr.knockback = sk.knockback;
        pr.hitsAllies = sk.heal > 0;
        projectiles_.push_back(pr);
    }
}

void WorldSim::resolveSkill(Actor& a, int slot, int targetId, Vec2 at) {
    const SkillDef& sk = classDef(a.cls).skills[size_t(slot)];
    const float m = std::clamp(a.skillMomentum, 0.0f, 1.0f);
    Actor* t = targetId ? find(targetId) : nullptr;
    events_.push_back({CombatEvent::SkillRelease, a.id, t ? t->id : 0, 0, a.anim.pos + Vec3{0, 1.3f, 0}, slot});
    switch (sk.effect) {
        case SkillEffect::Shot:
            launchProjectiles(a, slot, facing(a), sk.count, sk.spread);
            break;
        case SkillEffect::Lob: {
            Telegraph g;
            g.shape = Telegraph::Circle;
            g.from = a.faction;
            g.owner = a.id;
            g.skill = slot;
            g.heal = sk.heal > 0;
            g.center = at;
            g.radius = sk.radius * (1.0f + 0.12f * m);
            g.animStarted = true;
            if (sk.duration > 0) {
                g.skill = -1;
                g.windup = sk.duration;
                g.tick = 0.5f;
                g.amount = sk.heal * (1.0f + 0.20f * m);
            } else {
                g.windup = sk.windup;
            }
            telegraphs_.push_back(g);
            break;
        }
        case SkillEffect::Dash: {
            const Vec2 dir = facing(a);
            float dist = sk.dash * (1.0f + 0.20f * m);
            if (sk.stopAtEnemy)
                if (const Actor* first = aimAssist(a, dir, dist, false)) dist = std::clamp(dot(flat(first->anim.pos) - flat(a.anim.pos), dir) - 1.3f * first->anim.scale, 0.0f, dist);
            if (t && sk.aimAtAllies && partyAlly(a, *t)) dist = std::clamp(dist2d(a, *t) - 1.2f, 0.0f, dist);  // runs to the ally, not past
            if (sk.guard > 0) guardActor(a, sk.guard, sk.guardTime);
            a.momentum = 1.0f;
            a.momentumHold = 1.8f;
            a.hitThisSwing.clear();
            startDash(a, dir, dist, sk.dashTime, slot, targetId);
            break;
        }
        case SkillEffect::BackJump: {
            Vec2 dir = facing(a) * -1.0f;
            float best = 8.0f;
            for (const Actor& o : actors_)
                if (hostileTo(a, o) && dist2d(a, o) < best && dist2d(a, o) > 0.05f) best = dist2d(a, o), dir = flat(a.anim.pos) - flat(o.anim.pos);
            if (length(dir) > 1e-4f) a.anim.yaw = std::atan2(-dir.x, -dir.y);
            a.momentum = 1.0f;
            a.momentumHold = 1.8f;
            startDash(a, dir, sk.dash * (1.0f + 0.20f * m), sk.dashTime, slot, 0);
            launchProjectiles(a, slot, length(dir) > 1e-4f ? dir * (-1.0f / length(dir)) : facing(a), sk.count, sk.spread);
            break;
        }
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

void WorldSim::skillHit(Actor& a, Actor& o, const SkillDef& sk, float amount, Vec2 push) {
    float dmg = amount;
    const bool executed = sk.execute > 0 && o.maxHp > 0 && o.hp / o.maxHp < sk.threshold;
    if (executed) dmg *= 1.0f + sk.execute;
    const bool consumed = sk.consume > 0 && o.fx.bleedTime > 0;
    if (consumed) {
        dmg += o.fx.bleed * o.fx.bleedTime * sk.consume;
        o.fx.bleedTime = 0;
    }
    const float hp0 = o.hp;
    damage(a, o, dmg, sk.threat);
    const float hitHold = std::clamp(0.035f + dmg * 0.0007f + (sk.stun > 0 ? 0.025f : 0.0f) + (executed || consumed ? 0.03f : 0.0f), 0.035f, 0.09f);
    o.hitStop = std::max(o.hitStop, hitHold);
    if (sk.effect == SkillEffect::Dash) a.hitStop = std::max(a.hitStop, hitHold * 0.85f);
    if (const float dealt = hp0 - o.hp; dealt > 0 && sk.leech > 0) heal(a, a, dealt * sk.leech);
    if (!o.alive()) return;
    if (sk.dot > 0 && sk.dotTime > 0) {
        o.fx.bleedTime = sk.dotTime;
        o.fx.bleed = sk.dot * outgoing(a);
        o.fx.bleedBy = a.id;
        o.fx.bleedTick = 1.0f;
    }
    tauntOnto(a, o, sk.taunt);
    if (sk.stun > 0 || sk.slow > 0 || sk.knockback > 0) applyControl(a.id, o, sk.stun, sk.slow, sk.slowTime, sk.knockback, push);
    if (sk.pull > 0 && o.alive() && movable(o)) {
        const Vec2 d = flat(a.anim.pos) - flat(o.anim.pos);
        const float dist = std::clamp(length(d) - 1.8f, 0.0f, sk.pull);
        if (dist > 0.1f) startDash(o, d, dist, std::clamp(dist / 28.0f, 0.14f, 0.42f), -1, 0);
    }
}

void WorldSim::skillReachAlly(Actor& a, Actor& o, const SkillDef& sk, float m) {
    if (!o.alive()) {
        if (sk.revive <= 0) return;
        o.hp = std::max(1.0f, o.maxHp * sk.revive);
        o.deadTime = 0;
        o.regenDelay = 6.0f;
        o.fx = {};
        o.anim.action = Action::None;
        o.anim.actionTime = 0;
        o.castSkill = -1, o.dashTime = 0, o.dashSkill = -1;
        events_.push_back({CombatEvent::Heal, a.id, o.id, o.hp, o.anim.pos + Vec3{0, 1.8f, 0}});
        const float th = o.hp * 0.5f * classDef(a.cls).threat;
        for (Actor& e : actors_)
            if (e.faction == Faction::Hostile && e.alive() && !e.threat.empty() && e.instance == a.instance) e.threat.add(a.id, th);
        return;
    }
    const float bonus = 1.0f + 0.25f * m;
    if (sk.heal > 0 || sk.shield > 0) heal(a, o, sk.heal * bonus, sk.shield * bonus, sk.guardTime > 0 ? sk.guardTime : ALLY_SHIELD_SECONDS);
    if (sk.shield > 0) events_.push_back({CombatEvent::Absorb, a.id, o.id, 0, o.anim.pos + Vec3{0, 1.6f, 0}});
    if (sk.guard > 0 && o.id != a.id) guardActor(o, sk.guard, sk.guardTime);
    if (sk.regen > 0 && sk.regenTime > 0) {
        o.fx.regen = sk.regen * bonus;
        o.fx.regenTicks = std::max(1, int(std::lround(sk.regenTime)));
        o.fx.regenTick = 1.0f;
        o.fx.regenBy = a.id;
    }
}

void WorldSim::skillBurst(Actor& a, const SkillDef& sk, Vec2 at, float radius, float amount) {
    const float m = std::clamp(a.skillMomentum, 0.0f, 1.0f);
    for (size_t i = 0; i < actors_.size(); ++i) {
        Actor& o = actors_[i];
        if (o.instance != a.instance || length(flat(o.anim.pos) - at) > radius + 0.3f * o.anim.scale) continue;
        if (partyAlly(a, o)) {
            if (sk.heal > 0 || sk.shield > 0 || sk.revive > 0) skillReachAlly(a, o, sk, m);
        } else if (hostileTo(a, o) && amount > 0) {
            skillHit(a, o, sk, amount, flat(o.anim.pos) - at);
        }
    }
}

void WorldSim::landSkill(Actor& a, int slot, Vec2 at, float radius) {
    const SkillDef& sk = classDef(a.cls).skills[size_t(slot)];
    const float m = std::clamp(a.skillMomentum, 0.0f, 1.0f);
    events_.push_back({CombatEvent::SkillImpact, a.id, 0, 0, {at.x, ground_.height(at.x, at.y), at.y}, slot});
    skillBurst(a, sk, at, radius, sk.damage * outgoing(a) * (1.0f + 0.25f * m));
}

bool WorldSim::applyControl(int byId, Actor& o, float stun, float slow, float slowTime, float knockback, Vec2 push) {
    if (!o.alive() || o.kind == EnemyKind::Boss || o.faction == Faction::Player) return false;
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
    if (knockback > 0 && o.kind != EnemyKind::Brute && o.casting <= 0) startDash(o, push, knockback, 0.2f, -1, 0);
    return interrupted;
}

void WorldSim::sweepDash(Actor& a) {
    const SkillDef& sk = classDef(a.cls).skills[size_t(a.dashSkill)];
    if (sk.effect != SkillEffect::Dash || sk.pathWidth <= 0) return;
    const float m = std::clamp(a.skillMomentum, 0.0f, 1.0f);
    const float amount = sk.damage * outgoing(a) * (1.0f + 0.30f * m);
    for (size_t i = 0; i < actors_.size(); ++i) {
        Actor& o = actors_[i];
        if (o.id == a.id || o.instance != a.instance || alreadyHit(a, o.id)) continue;
        if (dist2d(a, o) > sk.pathWidth + 0.3f * o.anim.scale) continue;
        if (hostileTo(a, o)) {
            a.hitThisSwing.push_back(o.id);
            skillHit(a, o, sk, amount, a.dashDir);
        } else if (partyAlly(a, o) && o.alive() && (sk.heal > 0 || sk.regen > 0)) {
            a.hitThisSwing.push_back(o.id);
            skillReachAlly(a, o, sk, m);
        }
    }
}

void WorldSim::skillImpact(Actor& a, int slot, int targetId) {
    const SkillDef& sk = classDef(a.cls).skills[size_t(slot)];
    const float m = std::clamp(a.skillMomentum, 0.0f, 1.0f);
    events_.push_back({CombatEvent::SkillImpact, a.id, targetId, 0, a.anim.pos, slot});
    if (sk.effect != SkillEffect::Dash) return;
    const float amount = sk.damage * outgoing(a) * (1.0f + 0.35f * m);
    int hits = 0;
    if (sk.radius > 0)
        for (size_t i = 0; i < actors_.size(); ++i) {
            Actor& o = actors_[i];
            if (!hostileTo(a, o) || alreadyHit(a, o.id)) continue;
            const Vec2 d = flat(o.anim.pos) - flat(a.anim.pos);
            if (length(d) > sk.radius + 0.3f * o.anim.scale) continue;
            if (sk.halfAngle < FULL_CIRCLE_CONE && length(d) > 0.5f && std::abs(angleDiff(a.anim.yaw, std::atan2(d.x, d.y))) > sk.halfAngle) continue;
            a.hitThisSwing.push_back(o.id);
            skillHit(a, o, sk, amount, d);
            ++hits;
        }
    if (sk.allyRadius > 0)
        for (size_t i = 0; i < actors_.size(); ++i) {
            Actor& o = actors_[i];
            if (partyAlly(a, o) && o.alive() && !alreadyHit(a, o.id) && dist2d(a, o) <= sk.allyRadius) skillReachAlly(a, o, sk, m);
        }
    if (hits > 0 && sk.refund > 0) a.cooldown[size_t(slot)] = std::max(0.0f, a.cooldown[size_t(slot)] - sk.refund * (0.5f + 0.5f * m));
}

void WorldSim::tickSkills(Actor& a, float dt) {
    const float recovery = a.fx.stallTime > 0 ? dt * (1.0f - a.fx.stall) : dt;
    a.fx.stallTime = std::max(0.0f, a.fx.stallTime - dt);
    for (float& c : a.cooldown) c = std::max(0.0f, c - recovery);
    for (size_t k = 0; k < a.spent.size(); ++k) {
        if (a.spent[k] == 0 || (a.recharge[k] -= recovery) > 0) continue;
        const float per = classDef(a.cls).skills[k].recharge;
        a.recharge[k] = --a.spent[k] > 0 ? a.recharge[k] + per : 0.0f;
    }
    SkillEffects& f = a.fx;
    f.guardTime = std::max(0.0f, f.guardTime - dt);
    f.tauntTime = std::max(0.0f, f.tauntTime - dt);
    f.stunTime = std::max(0.0f, f.stunTime - dt);
    if (f.slowTime > 0 && (f.slowTime -= dt) <= 0) f.slowTime = 0, f.slow = 0;
    if (f.regenTicks > 0 && (f.regenTick -= dt) <= 0) {
        f.regenTick += 1.0f;
        --f.regenTicks;
        if (Actor* by = find(f.regenBy)) heal(*by, a, f.regen);
        else a.hp = std::min(a.maxHp, a.hp + f.regen);
    }
    if (f.shieldTime > 0 && (f.shieldTime -= dt) <= 0) f.shield = 0;
    if (a.dashTime > 0 && a.dashSkill >= 0 && a.faction == Faction::Player) sweepDash(a);
    if (a.dashTime > 0 && (a.dashTime -= dt) <= 0) {
        a.dashTime = 0;
        if (a.dashSkill >= 0) {
            const int s = a.dashSkill;
            a.dashSkill = -1;
            skillImpact(a, s, a.dashTarget);
        }
    }
    tendCurse(a, dt);
    if (f.bleedTime > 0) {
        f.bleedTime -= dt;
        if ((f.bleedTick -= dt) <= 0) {
            f.bleedTick += 1.0f;
            const Vec3 from = a.anim.pos;
            damageFrom(f.bleedBy, from, a, f.bleed, 1.0f, false);
        }
    }
}

void WorldSim::projectileHit(Projectile& pr, Actor& hit) {
    Actor* owner = pr.skill >= 0 ? find(pr.owner) : nullptr;
    if (!owner) {
        damageFrom(pr.owner, pr.pos, hit, pr.damage, pr.threat);
        if (hit.faction == Faction::Player) {
            afflict(hit, pr.slow, pr.slowTime, pr.knockback, flat(pr.pos) - pr.dir);
            layCurse(hit, pr.curse, pr.owner);
        }
        else if (hit.alive() && (pr.stun > 0 || pr.slow > 0 || pr.knockback > 0)) applyControl(pr.owner, hit, pr.stun, pr.slow, pr.slowTime, pr.knockback, pr.dir);
        pr.left = -1;
        return;
    }
    const SkillDef& sk = classDef(owner->cls).skills[size_t(pr.skill)];
    events_.push_back({CombatEvent::SkillImpact, owner->id, hit.id, pr.damage, pr.pos, pr.skill});
    if (sk.radius > 0) {
        skillBurst(*owner, sk, flat(pr.pos), sk.radius, pr.damage);
        pr.left = -1;
        return;
    }
    skillHit(*owner, hit, sk, pr.damage, pr.dir);
    pr.hits.push_back(hit.id);
    if (!sk.pierce) pr.left = -1;
}

void WorldSim::updateProjectiles(float dt) {
    for (Projectile& pr : projectiles_) {
        const float step = pr.speed * dt;
        const Vec2 p0{pr.pos.x, pr.pos.z};
        pr.pos.x += pr.dir.x * step;
        pr.pos.z += pr.dir.y * step;
        const float fromY = pr.pos.y;
        pr.pos.y += pr.climb * step;
        pr.left -= step;
        Actor* hit = nullptr;
        float hitT = 2;
        for (Actor& o : actors_) {
            if (!o.alive() || o.instance != run_.active || o.id == pr.owner) continue;
            const bool enemy = o.faction != pr.from;
            if (!enemy && !(pr.hitsAllies && o.slot >= 0)) continue;
            if (std::find(pr.hits.begin(), pr.hits.end(), o.id) != pr.hits.end()) continue;
            if (std::abs(o.anim.pos.y + 1.0f * o.anim.scale - pr.pos.y) > 1.4f * o.anim.scale) continue;
            const Vec2 c = flat(o.anim.pos) - p0;
            const float along = std::clamp(dot(c, pr.dir), 0.0f, step);
            if (length(c - pr.dir * along) > 0.45f * o.anim.scale + PROJECTILE_HIT_MARGIN) continue;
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
        if (wall) {
            pr.left = -1;
            events_.push_back({CombatEvent::Impact, pr.owner, 0, 0, pr.pos, pr.skill});
        }
        if (pr.left <= 0 && pr.skill >= 0)
            if (Actor* owner = find(pr.owner)) {
                const SkillDef& sk = classDef(owner->cls).skills[size_t(pr.skill)];
                if (sk.radius > 0 && !hit) {
                    events_.push_back({CombatEvent::SkillImpact, owner->id, 0, pr.damage, pr.pos, pr.skill});
                    skillBurst(*owner, sk, flat(pr.pos), sk.radius, pr.damage);
                }
            }
    }
    std::erase_if(projectiles_, [](const Projectile& p) { return p.left <= 0; });
}

}  // namespace game
