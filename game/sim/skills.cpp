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
/** Puts a party member into another class: pool, look and every class-bound timer; position and facing stay. */
void retrain(Actor& a, ClassId cls) {
    const float frac = a.maxHp > 0 ? std::clamp(a.hp / a.maxHp, 0.0f, 1.0f) : 1.0f;
    a.cls = cls;
    a.look = classLook(cls);
    a.maxHp = classDef(cls).maxHp;
    if (a.alive()) a.hp = std::max(1.0f, a.maxHp * frac);
    a.cooldown.fill(0);
    a.castSkill = -1, a.castLeft = 0, a.castTarget = 0, a.skillFace = 0;
    a.dashTime = 0, a.dashSpeed = 0, a.dashSkill = -1, a.dashTarget = 0;
    a.combo = 0, a.queuedAttack = false, a.heavySwing = false;
    a.hitThisSwing.clear();
    a.heat = 0, a.shotFired = false, a.aimTarget = 0;
    a.fx = {};
    a.energy = a.maxEnergy, a.energyDelay = 0;
    const Action act = a.anim.action;  // a swing or cast of the old class is dropped, not finished with the new weapon
    if (a.alive() && (act == Action::Attack1 || act == Action::Attack2 || act == Action::Attack3 || act == Action::Cast || act == Action::Skill))
        a.anim.action = Action::None, a.anim.actionTime = 0;
    a.anim.attackStyle = classDef(cls).attackStyle;
    a.anim.attackStep = 0;
}
}  // namespace

bool WorldSim::swapPlayerClass(ClassId cls) {
    if (actors_.empty() || cls == ClassId::Count) return false;
    Actor& p = actors_[0];
    if (p.cls == cls) return false;
    const int botSlot = p.slot >= 0 ? swapClass(party_, p.slot, cls) : -1;
    retrain(p, cls);
    if (botSlot >= 0) {
        const PartySlot& ps = party_.slots[size_t(botSlot)];
        if (Actor* b = find(ps.actorId)) {
            retrain(*b, ps.cls);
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

Actor* WorldSim::skillTarget(Actor& a, const SkillDef& sk, int targetId) {
    switch (sk.target) {
        case SkillTarget::Self: return &a;
        case SkillTarget::LowestAlly: {
            if (Actor* t = targetId ? find(targetId) : nullptr;
                t && t->faction == a.faction && t->alive() && t->instance == a.instance && dist2d(a, *t) <= sk.range)
                return t;  // an explicit pick (bot brain, later a clicked frame)
            Actor* best = &a;
            float k = a.hp / a.maxHp;
            for (Actor& o : actors_)
                if (o.faction == a.faction && o.slot >= 0 && o.alive() && o.instance == a.instance && dist2d(a, o) <= sk.range &&
                    o.hp / o.maxHp < k)
                    k = o.hp / o.maxHp, best = &o;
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
    a.heavySwing = false;  // the skill deals its own damage at its release frame; no basic-attack hits run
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
    if (a.cooldown[size_t(slot)] > 0 || a.castSkill >= 0 || a.dashTime > 0) return false;
    if (act == Action::Dodge || act == Action::Death) return false;
    Actor* t = skillTarget(a, sk, targetId);
    if (!t && sk.target == SkillTarget::Enemy) return false;  // nothing to hit: keep the cooldown
    a.cooldown[size_t(slot)] = sk.cooldown;
    a.holstered = false;  // a stowed weapon comes out on the way (fast draw while the skill swings)
    Vec2 at = flat(a.anim.pos) + facing(a) * std::min(sk.range, 8.0f);
    if (t && t != &a && (sk.target == SkillTarget::Enemy || sk.target == SkillTarget::GroundEnemy)) {
        const Vec2 d = flat(t->anim.pos) - flat(a.anim.pos);
        if (length(d) > 1e-3f) a.anim.yaw = std::atan2(d.x, d.y);  // turn into the skill
        at = flat(t->anim.pos);
    } else if (t && sk.target == SkillTarget::LowestAlly) {
        at = flat(t->anim.pos);
    }
    // the skill's own animation; the effect lands on its release frame (castTime), which the animation is keyed to
    playSkillAnim(a, sk);
    a.skillFace = t && t != &a && (sk.target == SkillTarget::Enemy || sk.target == SkillTarget::GroundEnemy) ? t->id : 0;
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
    Actor* t = targetId ? find(targetId) : nullptr;
    if (t && !t->alive()) t = nullptr;
    // the release frame: the skill's sound and effect (CombatEvent::Skill was the key press)
    events_.push_back({CombatEvent::SkillRelease, a.id, t ? t->id : 0, 0, a.anim.pos + Vec3{0, 1.3f, 0}, slot});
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
                t->threat.set(a.id, std::max(t->threat.top() * 1.1f, t->threat.of(a.id)) + 20.0f);  // and keeps it afterwards
                t->target = a.id;
                if (t->instance && !t->engaged) engagePack(*t);
            }
            break;
        case SkillEffect::Guard:
            a.fx.guardTime = sk.duration;
            a.fx.guard = sk.power;
            a.fx.shield = std::max(a.fx.shield, sk.shield);
            a.fx.shieldTime = std::max(a.fx.shieldTime, sk.duration);
            break;
        case SkillEffect::Charge: {
            const Vec2 d = t ? flat(t->anim.pos) - flat(a.anim.pos) : facing(a);
            const float dist = t ? std::clamp(length(d) - 1.4f, 0.0f, sk.dash) : sk.dash;
            startDash(a, d, dist, sk.dashTime, slot, targetId);
            break;
        }
        case SkillEffect::Vent: hitAround(sk.radius, PI, sk.damage * mul, sk.threat); break;
        case SkillEffect::Heal:
            if (t && t->faction == a.faction) heal(a, *t, sk.heal, sk.shield, sk.duration);
            break;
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
            h.amount = sk.heal;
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
                pr.damage = sk.damage * mul;
                pr.threat = sk.threat;
                projectiles_.push_back(pr);
            }
            break;
        }
        case SkillEffect::Leap: {
            const Vec2 d = t ? flat(t->anim.pos) - flat(a.anim.pos) : facing(a);
            const float dist = t ? std::clamp(length(d) - 1.3f, 0.0f, sk.dash) : std::min(sk.dash, 4.0f);
            startDash(a, d, dist, sk.dashTime, slot, targetId);
            break;
        }
        case SkillEffect::Spin: hitAround(sk.radius, PI, sk.damage * mul, sk.threat); break;
        case SkillEffect::Bleed:
            for (size_t i = 0; i < actors_.size(); ++i) {
                Actor& o = actors_[i];
                if (o.faction == a.faction || !o.alive() || o.instance != a.instance) continue;
                const Vec2 d = flat(o.anim.pos) - flat(a.anim.pos);
                if (length(d) > sk.radius + 0.3f * o.anim.scale || std::abs(angleDiff(a.anim.yaw, std::atan2(d.x, d.y))) > sk.halfAngle) continue;
                damage(a, o, sk.damage * mul, sk.threat);
                o.fx.bleedTime = sk.duration;
                o.fx.bleed = sk.dot * mul;
                o.fx.bleedBy = a.id;
                o.fx.bleedTick = 1.0f;
            }
            break;
        case SkillEffect::Empower:
            a.fx.powerTime = sk.duration;
            a.fx.power = sk.power;
            break;
        case SkillEffect::Grenade: {
            Telegraph g;
            g.shape = Telegraph::Circle;
            g.from = a.faction;
            g.owner = a.id;
            g.center = at;
            g.radius = sk.radius;
            g.windup = sk.windup;
            g.amount = sk.damage * mul;
            g.animStarted = true;  // nobody swings: it is thrown
            telegraphs_.push_back(g);
            break;
        }
        case SkillEffect::BackJump: {  // away from the nearest enemy within 8 m, else backwards
            Vec2 dir = facing(a) * -1.0f;
            float best = 8.0f;
            for (const Actor& o : actors_)
                if (o.faction != a.faction && o.alive() && o.instance == a.instance && dist2d(a, o) < best && dist2d(a, o) > 0.05f)
                    best = dist2d(a, o), dir = flat(a.anim.pos) - flat(o.anim.pos);
            if (length(dir) > 1e-4f) a.anim.yaw = std::atan2(-dir.x, -dir.y);  // faces what it jumps away from (the shot's recoil)
            startDash(a, dir, sk.dash, sk.dashTime, slot, 0);
            break;
        }
    }
}

void WorldSim::skillImpact(Actor& a, int slot, int targetId) {
    const SkillDef& sk = classDef(a.cls).skills[size_t(slot)];
    const float mul = outgoing(a);
    // the landing / ram contact of a movement skill (audio: thud, shield bash)
    events_.push_back({CombatEvent::SkillImpact, a.id, targetId, 0, a.anim.pos, slot});
    if (sk.effect == SkillEffect::Leap) {
        Actor* t = targetId ? find(targetId) : nullptr;
        if (t && t->alive() && dist2d(a, *t) < 2.8f * t->anim.scale) damage(a, *t, sk.damage * mul, sk.threat);
        return;
    }
    if (sk.effect != SkillEffect::Charge) return;
    // the ram: frontal cone, small enemies are thrown back (brutes and the boss stand)
    for (size_t i = 0; i < actors_.size(); ++i) {
        Actor& o = actors_[i];
        if (o.faction == a.faction || !o.alive() || o.instance != a.instance) continue;
        const Vec2 d = flat(o.anim.pos) - flat(a.anim.pos);
        if (length(d) > sk.radius + 0.3f * o.anim.scale || std::abs(angleDiff(a.anim.yaw, std::atan2(d.x, d.y))) > sk.halfAngle) continue;
        damage(a, o, sk.damage * mul, sk.threat);
        if (o.alive() && o.kind != EnemyKind::Boss && o.kind != EnemyKind::Brute && o.casting <= 0) startDash(o, d, 2.5f, 0.25f, -1, 0);
    }
}

void WorldSim::tickSkills(Actor& a, float dt) {
    for (float& c : a.cooldown) c = std::max(0.0f, c - dt);
    SkillEffects& f = a.fx;
    f.guardTime = std::max(0.0f, f.guardTime - dt);
    f.powerTime = std::max(0.0f, f.powerTime - dt);
    f.tauntTime = std::max(0.0f, f.tauntTime - dt);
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
