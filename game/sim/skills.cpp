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
bool withinSkillReach(const Actor& a, const Actor& t, const SkillDef& sk) { return dist2d(a, t) <= sk.range + 0.5f + 0.3f * t.anim.scale; }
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
    return classDef(a.cls).damage * a.damageMul * (a.fx.powerTime > 0 ? 1.0f + a.fx.power : 1.0f);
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
}

Actor* WorldSim::skillTarget(Actor& a, const SkillDef& sk, int targetId) {
    switch (sk.target) {
        case SkillTarget::Self: return &a;
        case SkillTarget::LowestAlly: {
            if (Actor* t = targetId ? find(targetId) : nullptr;
                t && t->faction == a.faction && t->alive() && t->instance == a.instance && dist2d(a, *t) <= sk.range)
                return t;  // an explicit pick (bot brain, later a clicked frame)
            // Eiserner Beistand runs to someone else first (the caster only when alone)
            const bool others = sk.effect == SkillEffect::Intercept;
            Actor* best = others ? nullptr : &a;
            float k = others ? 2.0f : a.hp / a.maxHp;
            for (Actor& o : actors_)
                if (o.faction == a.faction && o.slot >= 0 && o.alive() && o.instance == a.instance && dist2d(a, o) <= sk.range &&
                    o.hp / o.maxHp < k && !(others && o.id == a.id))
                    k = o.hp / o.maxHp, best = &o;
            return best ? best : &a;
        }
        case SkillTarget::DeadAlly: {
            if (Actor* t = targetId ? find(targetId) : nullptr;
                t && t->faction == a.faction && t->slot >= 0 && !t->alive() && t->instance == a.instance && dist2d(a, *t) <= sk.range)
                return t;
            Actor* best = nullptr;
            float bd = sk.range;
            for (Actor& o : actors_)
                if (o.faction == a.faction && o.slot >= 0 && !o.alive() && o.instance == a.instance && dist2d(a, o) <= bd)
                    bd = dist2d(a, o), best = &o;
            return best;
        }
        case SkillTarget::Enemy:
        case SkillTarget::GroundEnemy: {
            if (Actor* t = targetId ? find(targetId) : nullptr;
                t && t->faction != a.faction && t->alive() && t->instance == a.instance && dist2d(a, *t) <= sk.range + 0.5f)
                return t;
            // nearest enemy, strongly preferring what the caster faces
            Actor* best = nullptr;
            float bestScore = 1e9f;
            for (Actor& o : actors_) {
                if (o.faction == a.faction || !o.alive() || o.instance != a.instance) continue;
                const Vec2 d = flat(o.anim.pos) - flat(a.anim.pos);
                const float dist = length(d);
                if (dist > sk.range + 0.5f) continue;
                const float score = dist + 4.0f * std::abs(angleDiff(a.anim.yaw, std::atan2(d.x, d.y)));
                if (score < bestScore) bestScore = score, best = &o;
            }
            return best;
        }
    }
    return nullptr;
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
    Vec2 at = a.castAt;
    const Actor* t = a.castTarget ? find(a.castTarget) : nullptr;
    const bool groundTarget = classDef(a.cls).skills[size_t(slot)].target == SkillTarget::GroundEnemy;
    if (groundTarget && t && t != &a && t->alive()) at = flat(t->anim.pos);
    resolveSkill(a, slot, a.castTarget, at);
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

bool WorldSim::useSkill(Actor& a, int slot, int targetId) {
    if (slot < 0 || slot >= SKILL_SLOTS || !a.alive() || a.faction != Faction::Player) return false;
    const SkillDef& sk = classDef(a.cls).skills[size_t(slot)];
    const Action act = a.anim.action;
    if (!skillReady(a, slot) || a.castSkill >= 0 || a.dashTime > 0) return false;
    if ((act == Action::Dodge && a.anim.actionTime < DODGE_BURST) || act == Action::Death) return false;
    Actor* t = skillTarget(a, sk, targetId);
    if (!t && (sk.target == SkillTarget::Enemy || sk.target == SkillTarget::DeadAlly)) return false;
    a.skillMomentum = a.momentum;
    a.momentumHold = std::max(a.momentumHold, sk.castTime + 1.1f);
    a.cooldown[size_t(slot)] = sk.cooldown;
    if (sk.charges > 1 && a.spent[size_t(slot)]++ == 0) a.recharge[size_t(slot)] = sk.recharge;  // the first spent charge starts the clock
    a.holstered = false;  // a stowed weapon comes out on the way (fast draw while the skill swings)
    Vec2 at = flat(a.anim.pos) + facing(a) * std::min(sk.range, 8.0f);
    if (t && t != &a && (sk.target == SkillTarget::Enemy || sk.target == SkillTarget::GroundEnemy)) {
        const Vec2 d = flat(t->anim.pos) - flat(a.anim.pos);
        if (length(d) > 1e-3f) a.anim.yaw = std::atan2(d.x, d.y);  // turn into the skill
        at = flat(t->anim.pos);
    } else if (t && (sk.target == SkillTarget::LowestAlly || sk.target == SkillTarget::DeadAlly)) {
        at = flat(t->anim.pos);
        if (sk.target == SkillTarget::DeadAlly && t != &a) {
            const Vec2 d = at - flat(a.anim.pos);
            if (length(d) > 1e-3f) a.anim.yaw = std::atan2(d.x, d.y);  // kneel towards the fallen
        }
    }
    playSkillAnim(a, sk);
    const bool facesEnemy = sk.target == SkillTarget::Enemy || sk.target == SkillTarget::GroundEnemy;
    a.skillFace = t && t != &a && facesEnemy ? t->id : 0;
    events_.push_back({CombatEvent::Skill, a.id, t ? t->id : 0, 0, a.anim.pos + Vec3{0, 1.3f, 0}, slot});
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

void WorldSim::resolveSkill(Actor& a, int slot, int targetId, Vec2 at) {
    const SkillDef& sk = classDef(a.cls).skills[size_t(slot)];
    const float mul = outgoing(a);
    const float m = std::clamp(a.skillMomentum, 0.0f, 1.0f);
    Actor* t = targetId ? find(targetId) : nullptr;
    if (t && !t->alive() && sk.effect != SkillEffect::Revive) t = nullptr;
    events_.push_back({CombatEvent::SkillRelease, a.id, t ? t->id : 0, 0, a.anim.pos + Vec3{0, 1.3f, 0}, slot});
    auto allies = [&](float radius, auto&& fn) {
        for (size_t i = 0; i < actors_.size(); ++i) {
            Actor& o = actors_[i];
            if (o.faction == a.faction && (o.slot >= 0 || o.id == a.id) && o.alive() && o.instance == a.instance && dist2d(a, o) <= radius) fn(o);
        }
    };
    auto hitAround = [&](float radius, float halfAngle, float dmg, float threatMul) {
        int n = 0;
        for (size_t i = 0; i < actors_.size(); ++i) {
            Actor& o = actors_[i];
            if (o.faction == a.faction || !o.alive() || o.instance != a.instance) continue;
            const Vec2 d = flat(o.anim.pos) - flat(a.anim.pos);
            if (length(d) > radius + 0.3f * o.anim.scale) continue;
            if (halfAngle < PI && length(d) > 0.5f && std::abs(angleDiff(a.anim.yaw, std::atan2(d.x, d.y))) > halfAngle) continue;
            damage(a, o, dmg, threatMul);
            ++n;
        }
        return n;
    };
    switch (sk.effect) {
        case SkillEffect::Taunt:
            if (t && t->faction != a.faction) {
                t->fx.tauntTime = sk.duration;
                t->fx.tauntBy = a.id;
                t->threat.set(a.id, std::max(t->threat.top() * 1.1f, t->threat.of(a.id)) + 20.0f);
                t->target = a.id;
                if (t->instance && !t->engaged) engagePack(*t);
            }
            break;
        case SkillEffect::Guard: {
            const float shieldVal = sk.shield * (1.0f + 0.30f * m);
            auto guard = [&](Actor& o) {
                if (o.fx.guardTime <= 0 || sk.power >= o.fx.guard) o.fx.guard = sk.power;
                o.fx.guardTime = std::max(o.fx.guardTime, sk.duration);
                if (shieldVal > 0) {
                    o.fx.shield = std::max(o.fx.shield, shieldVal);
                    o.fx.shieldTime = std::max(o.fx.shieldTime, sk.duration);
                }
            };
            if (sk.radius > 0) allies(sk.radius, guard);
            else guard(a);
            break;
        }
        case SkillEffect::Charge: {
            const Vec2 d = t ? flat(t->anim.pos) - flat(a.anim.pos) : facing(a);
            const float maxDash = sk.dash * (1.0f + 0.25f * m);
            const float dist = t ? std::clamp(length(d) - 1.4f, 0.0f, maxDash) : maxDash;
            a.momentum = 1.0f;
            a.momentumHold = 1.8f;
            startDash(a, d, dist, sk.dashTime, slot, targetId);
            break;
        }
        case SkillEffect::Vent:
            hitAround(sk.radius * (1.0f + 0.15f * m), PI, sk.damage * mul * (1.0f + 0.30f * m), sk.threat);
            break;
        case SkillEffect::Heal: {
            const float healAmt = sk.heal * (1.0f + 0.25f * m);
            const float shieldAmt = sk.shield * (1.0f + 0.25f * m);
            if (sk.radius > 0) allies(sk.radius, [&](Actor& o) { heal(a, o, healAmt, shieldAmt, sk.duration); });
            else if (t && t->faction == a.faction) heal(a, *t, healAmt, shieldAmt, sk.duration);
            break;
        }
        case SkillEffect::HealArea: {
            Telegraph h;
            h.shape = Telegraph::Circle;
            h.from = a.faction;
            h.heal = true;
            h.owner = a.id;
            h.center = t ? flat(t->anim.pos) : at;
            h.radius = sk.radius;
            h.windup = sk.duration;
            h.tick = 0.5f;
            h.amount = sk.heal * (1.0f + 0.20f * m);
            h.animStarted = true;
            telegraphs_.push_back(h);
            break;
        }
        case SkillEffect::Shot: {
            Vec2 dir = facing(a);
            if (t) {
                const Vec2 d = flat(t->anim.pos) - flat(a.anim.pos);
                if (length(d) > 1e-3f) dir = d * (1.0f / length(d));
            }
            const float base = std::atan2(dir.x, dir.y);
            for (int k = 0; k < sk.count; ++k) {
                const float ang = base + (sk.count > 1 ? sk.spread * (float(k) / float(sk.count - 1) - 0.5f) : 0.0f);
                Projectile pr;
                pr.owner = a.id;
                pr.from = a.faction;
                pr.dir = {std::sin(ang), std::cos(ang)};
                pr.pos = a.anim.pos + Vec3{pr.dir.x * 0.5f, 1.35f * a.anim.scale, pr.dir.y * 0.5f};
                pr.left = sk.range;
                pr.damage = sk.damage * mul * (1.0f + 0.25f * m);
                pr.threat = sk.threat;
                pr.speed = sk.speed * (1.0f + 0.15f * m);
                pr.stun = sk.stun, pr.slow = sk.slow, pr.slowTime = sk.slowTime, pr.knockback = sk.knockback;
                projectiles_.push_back(pr);
            }
            break;
        }
        case SkillEffect::Leap: {
            const Vec2 d = t ? flat(t->anim.pos) - flat(a.anim.pos) : facing(a);
            const float maxDash = sk.dash * (1.0f + 0.20f * m);
            const float dist = t ? std::clamp(length(d) - 1.3f, 0.0f, maxDash) : std::min(sk.dash, 4.0f) * (1.0f + 0.20f * m);
            a.momentum = 1.0f;
            a.momentumHold = 1.8f;
            startDash(a, d, dist, sk.dashTime, slot, targetId);
            break;
        }
        case SkillEffect::Spin:
            hitAround(sk.radius, PI, sk.damage * mul * (1.0f + 0.35f * m), sk.threat);
            if (m > 0.05f) startDash(a, facing(a), 1.8f + 2.2f * m, 0.22f, -1, 0);
            a.momentum = 1.0f;
            a.momentumHold = 1.8f;
            break;
        case SkillEffect::Bleed:
            for (size_t i = 0; i < actors_.size(); ++i) {
                Actor& o = actors_[i];
                if (o.faction == a.faction || !o.alive() || o.instance != a.instance) continue;
                const Vec2 d = flat(o.anim.pos) - flat(a.anim.pos);
                if (length(d) > sk.radius + 0.3f * o.anim.scale || std::abs(angleDiff(a.anim.yaw, std::atan2(d.x, d.y))) > sk.halfAngle) continue;
                damage(a, o, sk.damage * mul * (1.0f + 0.25f * m), sk.threat);
                o.fx.bleedTime = sk.duration;
                o.fx.bleed = sk.dot * mul * (1.0f + 0.25f * m);
                o.fx.bleedBy = a.id;
                o.fx.bleedTick = 1.0f;
            }
            break;
        case SkillEffect::Empower:
            a.fx.powerTime = sk.duration;
            a.fx.power = sk.power + 0.12f * m;
            a.momentum = 1.0f;
            a.momentumHold = std::max(a.momentumHold, sk.duration * 0.5f);
            break;
        case SkillEffect::Grenade: {
            Telegraph g;
            g.shape = Telegraph::Circle;
            g.from = a.faction;
            g.owner = a.id;
            g.center = at;
            g.radius = sk.radius * (1.0f + 0.12f * m);
            g.windup = sk.windup;
            g.amount = sk.damage * mul * (1.0f + 0.25f * m);
            g.animStarted = true;
            telegraphs_.push_back(g);
            break;
        }
        case SkillEffect::BackJump: {
            Vec2 dir = facing(a) * -1.0f;
            float best = 8.0f;
            for (const Actor& o : actors_)
                if (o.faction != a.faction && o.alive() && o.instance == a.instance && dist2d(a, o) < best && dist2d(a, o) > 0.05f)
                    best = dist2d(a, o), dir = flat(a.anim.pos) - flat(o.anim.pos);
            if (length(dir) > 1e-4f) a.anim.yaw = std::atan2(-dir.x, -dir.y);
            a.momentum = 1.0f;
            a.momentumHold = 1.8f;
            startDash(a, dir, sk.dash * (1.0f + 0.20f * m), sk.dashTime, slot, 0);
            const Vec2 shotDir = length(dir) > 1e-4f ? dir * (-1.0f / length(dir)) : facing(a);
            const float base = std::atan2(shotDir.x, shotDir.y);
            for (int k = 0; k < 3; ++k) {
                const float ang = base + 0.28f * (float(k) / 2.0f - 0.5f);
                Projectile pr;
                pr.owner = a.id;
                pr.from = a.faction;
                pr.dir = {std::sin(ang), std::cos(ang)};
                pr.pos = a.anim.pos + Vec3{pr.dir.x * 0.5f, 1.35f * a.anim.scale, pr.dir.y * 0.5f};
                pr.left = 12.0f;
                pr.damage = (9.0f + 5.0f * m) * mul;
                pr.threat = 0.6f;
                pr.speed = 30.0f;
                pr.slow = 0.35f;
                pr.slowTime = 2.0f;
                projectiles_.push_back(pr);
            }
            break;
        }
        // ---- slots 5-8
        case SkillEffect::Pull:  // the drag anchor: the hook bites (damage, threat), then the chain hauls it in
            if (t && t->faction != a.faction) {
                const Vec2 d = flat(a.anim.pos) - flat(t->anim.pos);
                damage(a, *t, sk.damage * mul, sk.threat);
                if (t->alive() && t->kind != EnemyKind::Boss && t->kind != EnemyKind::Brute && t->casting <= 0) {
                    const float dist = std::clamp(length(d) - 1.8f, 0.0f, sk.dash);
                    if (dist > 0.1f) startDash(*t, d, dist, std::clamp(dist / 24.0f, 0.15f, 0.5f), -1, 0);
                }
            }
            break;
        case SkillEffect::Stun:
            if (sk.radius > 0) {
                for (size_t i = 0; i < actors_.size(); ++i) {
                    Actor& o = actors_[i];
                    if (o.faction == a.faction || !o.alive() || o.instance != a.instance || dist2d(a, o) > sk.radius + 0.3f * o.anim.scale) continue;
                    if (sk.damage > 0) damage(a, o, sk.damage * mul * (1.0f + 0.25f * m), sk.threat);
                    if (o.alive()) applyControl(a.id, o, sk.stun, sk.slow, sk.slowTime, sk.knockback * (1.0f + 0.35f * m), flat(o.anim.pos) - flat(a.anim.pos));
                }
            } else if (t && t->faction != a.faction && withinSkillReach(a, *t, sk)) {
                damage(a, *t, sk.damage * mul * (1.0f + 0.25f * m), sk.threat);
                if (t->alive()) applyControl(a.id, *t, sk.stun, sk.slow, sk.slowTime, sk.knockback * (1.0f + 0.35f * m), flat(t->anim.pos) - flat(a.anim.pos));
            }
            break;
        case SkillEffect::Intercept: {
            if (!t || t->faction != a.faction) break;
            a.momentum = 1.0f;
            a.momentumHold = 1.8f;
            if (t == &a) {
                skillImpact(a, slot, a.id);
                break;
            }
            const Vec2 d = flat(t->anim.pos) - flat(a.anim.pos);
            startDash(a, d, std::clamp(length(d) - 1.2f, 0.0f, sk.dash), sk.dashTime, slot, t->id);
            break;
        }
        case SkillEffect::Regen:
            if (t && t->faction == a.faction) {
                t->fx.regen = sk.heal * (1.0f + 0.25f * m);
                t->fx.regenTicks = std::max(1, int(std::lround(sk.duration)));
                t->fx.regenTick = 1.0f;
                t->fx.regenBy = a.id;
            }
            break;
        case SkillEffect::Revive:
            if (t && t->faction == a.faction && !t->alive() && dist2d(a, *t) <= sk.range + 1.0f) {
                t->hp = std::max(1.0f, t->maxHp * sk.power);
                t->deadTime = 0;
                t->regenDelay = 6.0f;
                t->fx = {};
                t->anim.action = Action::None;
                t->anim.actionTime = 0;
                t->castSkill = -1, t->dashTime = 0, t->dashSkill = -1;
                events_.push_back({CombatEvent::Heal, a.id, t->id, t->hp, t->anim.pos + Vec3{0, 1.8f, 0}});
                const float th = t->hp * 0.5f * classDef(a.cls).threat;
                for (Actor& e : actors_)
                    if (e.faction == Faction::Hostile && e.alive() && !e.threat.empty() && e.instance == a.instance) e.threat.add(a.id, th);
            }
            break;
        case SkillEffect::Consume:
            if (t && t->faction != a.faction && withinSkillReach(a, *t, sk)) {
                float dmg = sk.damage * mul * (1.0f + 0.30f * m);
                if (t->fx.bleedTime > 0) dmg += t->fx.bleed * t->fx.bleedTime * sk.power * (1.0f + 0.20f * m);
                t->fx.bleedTime = 0;
                const float hp0 = t->hp;
                damage(a, *t, dmg, sk.threat);
                if (const float dealt = hp0 - t->hp; dealt > 0 && sk.leech > 0) heal(a, a, dealt * sk.leech);
            }
            break;
        case SkillEffect::Execute:
            if (t && t->faction != a.faction && withinSkillReach(a, *t, sk)) {
                const bool low = t->maxHp > 0 && t->hp / t->maxHp < sk.threshold;
                damage(a, *t, sk.damage * mul * (1.0f + 0.30f * m) * (low ? 1.0f + sk.power : 1.0f), sk.threat);
            }
            break;
        case SkillEffect::Barrage: {
            Telegraph b;
            b.shape = Telegraph::Circle;
            b.from = a.faction;
            b.owner = a.id;
            b.center = at;
            b.radius = sk.radius;
            b.windup = sk.duration;
            b.tick = 0.5f;
            b.amount = sk.dot * mul * (1.0f + 0.25f * m);
            b.animStarted = true;
            telegraphs_.push_back(b);
            break;
        }
        case SkillEffect::ThreatDrop:
            for (Actor& e : actors_) {
                if (e.faction == a.faction || !e.alive() || e.instance != a.instance) continue;
                if (const float th = e.threat.of(a.id); th > 0) e.threat.set(a.id, th * (1.0f - sk.power));
                if (e.target == a.id) e.target = 0;  // lose sight of the shooter: the next pick goes by threat again
            }
            break;
    }
}

bool WorldSim::applyControl(int byId, Actor& o, float stun, float slow, float slowTime, float knockback, Vec2 push) {
    if (!o.alive() || o.kind == EnemyKind::Boss || o.faction == Faction::Player) return false;  // the boss's telegraphs stay a dodge
    bool interrupted = false;
    o.lastAttacker = byId;
    if (o.instance && !o.engaged) engagePack(o);  // a flash or a slug in the face wakes the pack
    if (stun > 0) {
        if (o.casting > 0) {  // the wind-up is broken: its telegraph vanishes before it lands
            o.casting = 0;
            std::erase_if(telegraphs_, [&](const Telegraph& tg) { return tg.owner == o.id && !tg.heal; });
            interrupted = true;
            events_.push_back({CombatEvent::Interrupt, byId, o.id, 0, o.anim.pos + Vec3{0, 2.0f * o.anim.scale, 0}});
        }
        o.fx.stunTime = std::max(o.fx.stunTime, stun);
        o.heavySwing = false;
        o.queuedAttack = false;
        startAction(o, Action::Hit);  // reels (the stun keeps it from acting once the flinch is over)
    }
    if (slow > 0 && slowTime > 0) {
        o.fx.slow = std::max(o.fx.slowTime > 0 ? o.fx.slow : 0.0f, std::clamp(slow, 0.0f, 0.9f));
        o.fx.slowTime = std::max(o.fx.slowTime, slowTime);
    }
    if (knockback > 0 && o.kind != EnemyKind::Brute && o.casting <= 0) startDash(o, push, knockback, 0.3f, -1, 0);
    return interrupted;
}

void WorldSim::skillImpact(Actor& a, int slot, int targetId) {
    const SkillDef& sk = classDef(a.cls).skills[size_t(slot)];
    const float mul = outgoing(a);
    const float m = std::clamp(a.skillMomentum, 0.0f, 1.0f);
    events_.push_back({CombatEvent::SkillImpact, a.id, targetId, 0, a.anim.pos, slot});
    if (sk.effect == SkillEffect::Leap) {
        Actor* t = targetId ? find(targetId) : nullptr;
        if (t && t->alive() && dist2d(a, *t) < 2.8f * t->anim.scale) {
            damage(a, *t, sk.damage * mul * (1.0f + 0.35f * m), sk.threat);
            a.cooldown[size_t(slot)] = std::max(0.0f, a.cooldown[size_t(slot)] - 3.0f * m);
        }
        return;
    }
    if (sk.effect == SkillEffect::Intercept) {
        if (Actor* ally = targetId ? find(targetId) : nullptr; ally && ally->alive()) {
            ally->fx.shield = std::max(ally->fx.shield, sk.shield * (1.0f + 0.30f * m));
            ally->fx.shieldTime = std::max(ally->fx.shieldTime, sk.duration);
            events_.push_back({CombatEvent::Absorb, a.id, ally->id, 0, ally->anim.pos + Vec3{0, 1.6f, 0}});
        }
        for (Actor& o : actors_) {
            if (o.faction == a.faction || !o.alive() || o.instance != a.instance || dist2d(a, o) > sk.radius) continue;
            o.fx.tauntTime = std::max(o.fx.tauntTime, sk.taunt);
            o.fx.tauntBy = a.id;
            o.threat.set(a.id, std::max(o.threat.top() * 1.1f, o.threat.of(a.id)) + 10.0f);
            o.target = a.id;
            if (o.instance && !o.engaged) engagePack(o);
        }
        return;
    }
    if (sk.effect != SkillEffect::Charge) return;
    for (size_t i = 0; i < actors_.size(); ++i) {
        Actor& o = actors_[i];
        if (o.faction == a.faction || !o.alive() || o.instance != a.instance) continue;
        const Vec2 d = flat(o.anim.pos) - flat(a.anim.pos);
        if (length(d) > sk.radius + 0.3f * o.anim.scale || std::abs(angleDiff(a.anim.yaw, std::atan2(d.x, d.y))) > sk.halfAngle) continue;
        damage(a, o, sk.damage * mul * (1.0f + 0.35f * m), sk.threat);
        if (o.alive() && o.kind != EnemyKind::Boss && o.kind != EnemyKind::Brute && o.casting <= 0)
            startDash(o, d, 2.5f + 1.5f * m, 0.25f, -1, 0);
    }
}

void WorldSim::tickSkills(Actor& a, float dt) {
    for (float& c : a.cooldown) c = std::max(0.0f, c - dt);
    for (size_t k = 0; k < a.spent.size(); ++k) {  // charges come back one at a time, each after the skill's recharge
        if (a.spent[k] == 0 || (a.recharge[k] -= dt) > 0) continue;
        const float per = classDef(a.cls).skills[k].recharge;
        a.recharge[k] = --a.spent[k] > 0 ? a.recharge[k] + per : 0.0f;
    }
    SkillEffects& f = a.fx;
    f.guardTime = std::max(0.0f, f.guardTime - dt);
    f.powerTime = std::max(0.0f, f.powerTime - dt);
    f.tauntTime = std::max(0.0f, f.tauntTime - dt);
    f.stunTime = std::max(0.0f, f.stunTime - dt);
    if (f.slowTime > 0 && (f.slowTime -= dt) <= 0) f.slowTime = 0, f.slow = 0;
    if (f.regenTicks > 0 && (f.regenTick -= dt) <= 0) {  // Wundsalbe: once a second while it lasts
        f.regenTick += 1.0f;
        --f.regenTicks;
        if (Actor* by = find(f.regenBy)) heal(*by, a, f.regen);
        else a.hp = std::min(a.maxHp, a.hp + f.regen);
    }
    if (f.shieldTime > 0 && (f.shieldTime -= dt) <= 0) f.shield = 0;
    if (a.dashTime > 0 && (a.dashTime -= dt) <= 0) {
        a.dashTime = 0;
        if (a.dashSkill >= 0) {
            const int s = a.dashSkill;
            a.dashSkill = -1;
            skillImpact(a, s, a.dashTarget);
        }
    }
    if (f.bleedTime > 0) {
        f.bleedTime -= dt;
        if ((f.bleedTick -= dt) <= 0) {
            f.bleedTick += 1.0f;
            const Vec3 from = a.anim.pos;
            damageFrom(f.bleedBy, from, a, f.bleed, 1.0f, false);
        }
    }
}

void WorldSim::updateProjectiles(float dt) {
    for (Projectile& pr : projectiles_) {
        const float step = pr.speed * dt;
        const Vec2 p0{pr.pos.x, pr.pos.z};
        pr.pos.x += pr.dir.x * step;
        pr.pos.z += pr.dir.y * step;
        pr.left -= step;
        // hits the first enemy along this step (segment vs. a body cylinder)
        Actor* hit = nullptr;
        float hitT = 2;
        for (Actor& o : actors_) {
            if (o.faction == pr.from || !o.alive() || o.instance != run_.active) continue;
            if (std::abs(o.anim.pos.y + 1.0f * o.anim.scale - pr.pos.y) > 1.4f * o.anim.scale) continue;
            const Vec2 c = flat(o.anim.pos) - p0;
            const float along = std::clamp(dot(c, pr.dir), 0.0f, step);
            if (length(c - pr.dir * along) > 0.45f * o.anim.scale + 0.1f) continue;
            if (along / std::max(step, 1e-4f) < hitT) hitT = along / std::max(step, 1e-4f), hit = &o;
        }
        if (hit) {
            damageFrom(pr.owner, pr.pos, *hit, pr.damage, pr.threat);
            if (hit->alive() && (pr.stun > 0 || pr.slow > 0 || pr.knockback > 0)) applyControl(pr.owner, *hit, pr.stun, pr.slow, pr.slowTime, pr.knockback, pr.dir);
            pr.left = -1;
            continue;
        }
        const bool wall = run_.active && dungeon_ ? !dungeon_->walkable(pr.pos.x, pr.pos.z, 0.0f)
                                                  : (city_ && city_->blocked(pr.pos.x, pr.pos.z, 0.0f)) ||
                                                        pr.pos.y < ground_.height(pr.pos.x, pr.pos.z);
        if (wall) {
            pr.left = -1;
            events_.push_back({CombatEvent::Impact, pr.owner, 0, 0, pr.pos});  // audio: ricochet
        }
    }
    std::erase_if(projectiles_, [](const Projectile& p) { return p.left <= 0; });
}

}  // namespace game
