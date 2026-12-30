#include <algorithm>
#include <cmath>

#include "game/content/maps.hpp"
#include "game/sim/world_sim.hpp"

namespace game {
using namespace mm;

namespace {
constexpr float RECOVERY_AFTER_ABILITY = 0.45f;
constexpr float AIM_LOCK_SHARE = 0.7f;
constexpr float BARRAGE_GAP = 0.22f;
constexpr float SKY_DRIFT = 3.5f;
constexpr float LANDING_BELOW_HAND = 1.2f;
constexpr float HELPER_REACH = 40.0f;
constexpr int MOST_HELPERS = 4;
constexpr float THROW_HEIGHT = 1.35f;
constexpr float MUZZLE_AHEAD = 0.6f;
constexpr float HIT_BODY_RADIUS = 0.3f;
constexpr float PULL_STOP = 1.8f;
constexpr float KNOCK_SECONDS = 0.24f;
constexpr float TRAP_REACH = 0.35f;
constexpr float RALLY_AMOUNT_OF_THREAT = 1.0f;
constexpr float WORTH_MENDING = 0.8f;
constexpr float POOL_TICK = 0.5f;
constexpr float POOL_SLOW_SECONDS = 0.9f;
constexpr float POOL_REACH_UP = 1.8f;
constexpr size_t MAX_POOLS = 24;

float angleDiff(float a, float b) { return std::remainder(b - a, 2 * PI); }
Vec2 flat(Vec3 p) { return {p.x, p.z}; }
Vec2 heading(float yaw) { return {std::sin(yaw), std::cos(yaw)}; }

bool aimsUntilLocked(const EnemyAbility& ability) {
    return ability.kind == EnemyAbilityKind::Strike || ability.kind == EnemyAbilityKind::Throw || ability.kind == EnemyAbilityKind::Trap;
}
}  // namespace

const EnemyAbility* WorldSim::enemyAbility(const Actor& a) const {
    const EnemyDef* def = enemyDef(a);
    return def && a.enemy.ability >= 0 ? &def->abilities[size_t(a.enemy.ability)] : nullptr;
}

int WorldSim::chooseEnemyAbility(const Actor& a, const EnemyDef& def, float distance) const {
    const EnemyState& e = a.enemy;
    if (e.forced >= 0) return stanceAllows(a, def, def.abilities[size_t(e.forced)]) ? e.forced : -1;
    if (a.attackCooldown > 0) return -1;
    int best = -1;
    for (int i = int(def.abilities.size()) - 1; i >= 0; --i) {
        const EnemyAbility& ability = def.abilities[size_t(i)];
        if (e.cooldown[size_t(i)] > 0 || e.phase < ability.minPhase) continue;
        if (distance < ability.range.min || distance > ability.range.max) continue;
        if (!stanceAllows(a, def, ability)) continue;
        if (ability.kind == EnemyAbilityKind::Airdrop && helpersNear(a, ability.summon, HELPER_REACH) >= MOST_HELPERS) continue;
        if (ability.kind == EnemyAbilityKind::Mend && !allyNeedsMending(a, ability)) continue;
        if (ability.kind == EnemyAbilityKind::Rewind && !worthRewinding(a)) continue;
        const bool preferred = best < 0 || best == 0 || (i > 0 && ability.cooldown > def.abilities[size_t(best)].cooldown);
        if (i == 0 ? best < 0 : preferred) best = i;
    }
    return best;
}

bool WorldSim::commandEnemy(int actorId, int ability) {
    Actor* a = find(actorId);
    const EnemyDef* def = a ? enemyDef(*a) : nullptr;
    if (!def || !a->alive() || ability < 0 || ability >= int(def->abilities.size())) return false;
    a->enemy.forced = ability;
    return true;
}

Telegraph WorldSim::enemyTelegraph(const Actor& a, const EnemyDef& def, const EnemyAbility& ability, Vec2 centre, float windup) const {
    Telegraph t;
    t.owner = a.id;
    t.center = centre;
    t.yaw = a.anim.yaw;
    t.radius = ability.radius;
    t.windup = windup;
    t.amount = def.damage * ability.damage * outgoing(a);
    t.slow = ability.slow;
    t.slowTime = ability.slowTime;
    t.knockback = ability.knockback;
    t.pool = ability.pool;
    t.curse = curseOf(a, ability.curse);
    t.animStarted = true;
    t.ability = int(&ability - def.abilities.data());
    return t;
}

void WorldSim::telegraphAbility(Actor& a, const EnemyDef& def, const EnemyAbility& ability, float windup) {
    const Vec2 here = flat(a.anim.pos), ahead = heading(a.anim.yaw);
    const float height = THROW_HEIGHT * a.anim.scale;
    const Vec3 muzzle = a.anim.pos + Vec3{ahead.x * MUZZLE_AHEAD, height, ahead.y * MUZZLE_AHEAD};
    const size_t first = telegraphs_.size();
    switch (ability.kind) {
        case EnemyAbilityKind::Area: {
            Telegraph t = enemyTelegraph(a, def, ability, here, windup);
            t.shape = ability.shape == EnemyAreaShape::Ring ? Telegraph::Ring : ability.shape == EnemyAreaShape::Cone ? Telegraph::Cone : Telegraph::Circle;
            t.inner = ability.inner;
            t.halfAngle = ability.halfAngle;
            telegraphs_.push_back(t);
            break;
        }
        case EnemyAbilityKind::Charge: {
            Telegraph t = enemyTelegraph(a, def, ability, here, windup + ability.travel * 0.5f);
            t.shape = Telegraph::Cone;
            t.radius = ability.distance;
            t.halfAngle = std::atan2(ability.radius, ability.distance);
            telegraphs_.push_back(t);
            break;
        }
        case EnemyAbilityKind::Leap: telegraphs_.push_back(enemyTelegraph(a, def, ability, a.enemy.aim, windup + ability.travel)); break;
        case EnemyAbilityKind::Blink:
        case EnemyAbilityKind::Rewind:
            telegraphs_.push_back(enemyTelegraph(a, def, ability, a.enemy.aim, windup));
            telegraphs_.back().arrival = true;
            break;
        case EnemyAbilityKind::Lob: {
            Telegraph t = enemyTelegraph(a, def, ability, a.enemy.aim, windup + ability.travel);
            throwDown(a, ability, muzzle, t);
            telegraphs_.push_back(t);
            break;
        }
        case EnemyAbilityKind::Airdrop:
        case EnemyAbilityKind::Barrage:
            for (int k = 0; k < ability.count; ++k) {
                const float angle = float(rng_.range(0, 2 * PI)), reach = k == 0 ? 0.0f : ability.spread * std::sqrt(float(rng_.range(0.2, 1.0)));
                Telegraph t = enemyTelegraph(a, def, ability, a.enemy.aim + heading(angle) * reach, windup + ability.travel + BARRAGE_GAP * float(k));
                throwDown(a, ability, muzzle, t);
                t.summon = ability.kind == EnemyAbilityKind::Airdrop ? ability.summon : -1;
                telegraphs_.push_back(t);
            }
            break;
        default: return;
    }
    echoTelegraphs(ability, first);
    events_.push_back({CombatEvent::Telegraph, a.id, a.target, 0, a.anim.pos});
}

void WorldSim::throwDown(const Actor& a, const EnemyAbility& ability, Vec3 muzzle, Telegraph& t) const {
    t.missile = ability.missile;
    t.flight = ability.travel;
    t.launch = muzzle;
    t.drop = LANDING_BELOW_HAND + a.enemy.lift;
    if (ability.sky <= 0) return;
    const float floor = ground_.height(t.center.x, t.center.y, a.anim.pos.y);
    t.launch = {t.center.x + SKY_DRIFT, floor + ability.sky, t.center.y + SKY_DRIFT};
    t.drop = ability.sky;
}

int WorldSim::summonTarget(const Telegraph& t) const {
    const auto owner = std::find_if(actors_.begin(), actors_.end(), [&](const Actor& o) { return o.id == t.owner; });
    return owner != actors_.end() ? owner->target : 0;
}

int WorldSim::themeOf(int actorId) const {
    const auto found = std::find_if(actors_.begin(), actors_.end(), [&](const Actor& o) { return o.id == actorId; });
    return found != actors_.end() ? found->enemy.theme : -1;
}

void WorldSim::beginEnemyAbility(Actor& a, const EnemyDef& def, int index, Vec2 at) {
    const EnemyAbility& ability = def.abilities[size_t(index)];
    EnemyState& e = a.enemy;
    const Vec2 here = flat(a.anim.pos), toward = at - here;
    const float windup = ability.windup / e.haste;
    e.ability = index;
    e.forced = -1;
    e.released = false;
    e.cooldown[size_t(index)] = ability.cooldown;
    e.aim = length(toward) > ability.range.max ? here + toward * (ability.range.max / length(toward)) : at;
    if (ability.kind == EnemyAbilityKind::Blink || ability.kind == EnemyAbilityKind::Rewind) e.aim = arrivalOf(a, ability, at);
    if (length(toward) > 1e-3f) a.anim.yaw = std::atan2(toward.x, toward.y);
    a.casting = windup;
    a.combo = 0;
    a.swingId++;
    a.hitThisSwing.clear();
    a.anim.action = Action::Skill;
    a.anim.actionTime = 0;
    a.anim.skillAnim = ability.anim;
    a.anim.clip = ability.clip;
    e.rate = skillAnimTiming(ability.anim).release / windup;
    wardCaster(a, ability, windup);
    telegraphAbility(a, def, ability, windup);
}

void WorldSim::driveEnemyAbility(Actor& a, const EnemyDef& def, float dt) {
    EnemyState& e = a.enemy;
    CharacterState& s = a.anim;
    const EnemyAbility& ability = def.abilities[size_t(e.ability)];
    const SkillAnimTiming& timing = skillAnimTiming(ability.anim);
    a.casting = std::max(0.0f, a.casting - dt);
    if (s.action != Action::Skill || s.skillAnim != ability.anim) {
        if (!e.released) cancelEnemyAbility(a);
        else if (ability.then >= 0) e.forced = ability.then;
        e.ability = -1;
        e.rate = 1;
        a.casting = 0;
        a.attackCooldown = RECOVERY_AFTER_ABILITY;
        holdStill(a, dt);
        return;
    }
    if (!e.released && aimsUntilLocked(ability) && s.actionTime < timing.release * AIM_LOCK_SHARE)
        if (const Actor* target = find(a.target); target && target->alive()) {
            e.aim = flat(target->anim.pos);
            const Vec2 toward = e.aim - flat(s.pos);
            if (length(toward) > 1e-3f) s.yaw += angleDiff(s.yaw, std::atan2(toward.x, toward.y)) * (1.0f - std::exp(-dt * 10.0f));
        }
    if (!e.released && s.actionTime >= timing.release) {
        e.released = true;
        a.casting = 0;
        if (def.heat.active()) e.heat += ability.heat;
        e.rate = timing.dash > 0 && ability.travel > 0 ? timing.dash / ability.travel : 1.0f;
        releaseEnemyAbility(a, def, ability);
    }
    if (e.released && s.actionTime >= timing.impact()) e.rate = 1;
    holdStill(a, dt);
}

void WorldSim::cancelEnemyAbility(Actor& a) {
    EnemyState& e = a.enemy;
    if (e.ability < 0) return;
    if (!e.released) std::erase_if(telegraphs_, [&](const Telegraph& t) { return t.owner == a.id; });
    e.ability = -1;
    e.rate = 1;
    a.casting = 0;
}

void WorldSim::releaseEnemyAbility(Actor& a, const EnemyDef& def, const EnemyAbility& ability) {
    const Vec2 here = flat(a.anim.pos);
    switch (ability.kind) {
        case EnemyAbilityKind::Strike: enemyStrike(a, def, ability); break;
        case EnemyAbilityKind::Throw: enemyThrow(a, def, ability); break;
        case EnemyAbilityKind::Trap: plantTraps(a, def, ability); break;
        case EnemyAbilityKind::Rally: rallyAllies(a, ability); break;
        case EnemyAbilityKind::Mend: mendAllies(a, ability); break;
        case EnemyAbilityKind::Vault: vault(a, ability); break;
        case EnemyAbilityKind::Blink: blink(a); break;
        case EnemyAbilityKind::Rewind: rewind(a, ability); break;
        case EnemyAbilityKind::Leap: shove(a, a.enemy.aim - here, length(a.enemy.aim - here), std::max(ability.travel, 0.05f)); break;
        case EnemyAbilityKind::Charge: shove(a, heading(a.anim.yaw), ability.distance, std::max(ability.travel, 0.05f)); break;
        case EnemyAbilityKind::Summon:
            for (int k = 0; k < ability.count; ++k) {
                const float angle = a.anim.yaw + (float(k) - 0.5f * float(ability.count - 1)) * 1.5f + 0.4f;
                const Vec2 at = here + heading(angle) * ability.distance;
                pendingSpawns_.push_back({ability.summon, findSpawn(at.x, at.y), a.target, false, a.enemy.theme});
            }
            break;
        default: break;
    }
}

void WorldSim::enemyStrike(Actor& a, const EnemyDef& def, const EnemyAbility& ability) {
    events_.push_back({CombatEvent::Swing, a.id, 0, 0, a.anim.pos, -1, AttackStyle::Sword, 0});
    const float amount = def.damage * ability.damage * outgoing(a);
    for (size_t i = 0; i < actors_.size(); ++i) {
        Actor& o = actors_[i];
        if (o.faction == a.faction || !o.alive() || o.instance != a.instance) continue;
        const Vec2 d = flat(o.anim.pos) - flat(a.anim.pos);
        const float distance = length(d);
        if (distance > ability.radius + HIT_BODY_RADIUS || std::abs(o.anim.pos.y - a.anim.pos.y) > 1.6f * a.anim.scale) continue;
        if (distance > 0.4f && std::abs(angleDiff(a.anim.yaw, std::atan2(d.x, d.y))) > ability.halfAngle) continue;
        const bool dodged = o.anim.action == Action::Dodge && o.anim.actionTime < DODGE_BURST;
        damageFrom(a.id, a.anim.pos, o, amount);
        if (dodged) continue;
        afflict(o, ability.slow, ability.slowTime, ability.knockback, flat(a.anim.pos));
        layCurse(o, curseOf(a, ability.curse), a.id);
    }
}

void WorldSim::enemyThrow(Actor& a, const EnemyDef& def, const EnemyAbility& ability) {
    const Vec2 toward = a.enemy.aim - flat(a.anim.pos);
    const float base = length(toward) > 1e-3f ? std::atan2(toward.x, toward.y) : a.anim.yaw;
    for (int k = 0; k < ability.count; ++k) {
        const Vec2 direction = heading(base + (float(k) - 0.5f * float(ability.count - 1)) * ability.spread);
        Projectile p;
        p.owner = a.id;
        p.from = a.faction;
        p.dir = direction;
        p.pos = a.anim.pos + Vec3{direction.x * MUZZLE_AHEAD, std::min(THROW_HEIGHT * a.anim.scale, THROW_HEIGHT), direction.y * MUZZLE_AHEAD};
        if (a.enemy.lift > 0 && length(toward) > 1e-3f) p.climb = -a.enemy.lift / length(toward);
        p.speed = ability.speed;
        p.left = ability.range.max * 1.3f;
        p.damage = def.damage * ability.damage * outgoing(a);
        p.slow = ability.slow, p.slowTime = ability.slowTime, p.knockback = ability.knockback;
        p.missile = ability.missile;
        p.curse = curseOf(a, ability.curse);
        projectiles_.push_back(p);
    }
}

void WorldSim::plantTraps(Actor& a, const EnemyDef& def, const EnemyAbility& ability) {
    const Vec2 here = flat(a.anim.pos), toward = a.enemy.aim - here;
    const float distance = length(toward);
    const Vec2 ahead = distance > 1e-3f ? toward * (1.0f / distance) : heading(a.anim.yaw);
    const Vec2 side{ahead.y, -ahead.x};
    const float depth = std::clamp(distance * 0.55f, 1.6f, 6.0f);
    for (int k = 0; k < ability.count; ++k) {
        const float offset = (float(k) - 0.5f * float(ability.count - 1)) * ability.radius * 2.6f;
        const Vec2 at = here + ahead * depth + side * offset;
        if (!walkable(a, at.x, at.y)) continue;
        EnemyTrap trap;
        trap.id = nextTrap_++;
        trap.owner = a.id;
        trap.pos = {at.x, ground_.height(at.x, at.y, a.anim.pos.y), at.y};
        trap.yaw = float(rng_.range(0, 2 * PI));
        trap.radius = ability.radius;
        trap.left = ability.duration;
        trap.damage = def.damage * ability.damage * outgoing(a);
        trap.slow = ability.slow, trap.slowTime = ability.slowTime;
        trap.look = ability.missile;
        trap.curse = curseOf(a, ability.curse);
        traps_.push_back(trap);
    }
}

void WorldSim::rallyAllies(Actor& a, const EnemyAbility& ability) {
    const Actor* target = find(a.target);
    for (Actor& o : actors_) {
        if (!o.enemy.active() || !o.alive() || o.enemy.hidden() || length(flat(o.anim.pos) - flat(a.anim.pos)) > ability.radius) continue;
        o.fx.guard = ability.guard;
        o.fx.guardTime = ability.duration;
        if (ability.ward > 0) raiseBarrier(o, ability.ward * o.maxHp, ability.duration);
        if (ability.shield > 0) o.fx.shield = std::max(o.fx.shield, ability.shield), o.fx.shieldTime = ability.duration;
        if (target && o.threat.empty()) o.threat.add(target->id, RALLY_AMOUNT_OF_THREAT);
    }
}

bool WorldSim::allyNeedsMending(const Actor& a, const EnemyAbility& ability) const {
    const int faction = enemyDef(a)->faction;
    return std::any_of(actors_.begin(), actors_.end(), [&](const Actor& o) {
        return o.enemy.active() && o.alive() && !o.enemy.hidden() && enemyDef(o)->faction == faction && o.hp < WORTH_MENDING * o.maxHp &&
               length(flat(o.anim.pos) - flat(a.anim.pos)) <= ability.radius;
    });
}

void WorldSim::mendAllies(Actor& a, const EnemyAbility& ability) {
    const int faction = enemyDef(a)->faction;
    const float seconds = std::max(ability.duration, 1.0f);
    for (Actor& o : actors_) {
        if (!o.enemy.active() || !o.alive() || o.enemy.hidden() || enemyDef(o)->faction != faction) continue;
        if (length(flat(o.anim.pos) - flat(a.anim.pos)) > ability.radius) continue;
        o.enemy.mend = ability.mend / seconds;
        o.enemy.mendTime = seconds;
        if (ability.guard > 0) o.fx.guard = ability.guard, o.fx.guardTime = seconds;
    }
}

void WorldSim::spillPool(const Telegraph& t) {
    const Actor* owner = find(t.owner);
    if (!owner || !enemyDef(*owner)) return;
    const Vec2 at = t.shape == Telegraph::Cone ? t.center + heading(t.yaw) * (t.radius * 0.5f) : t.center;
    addPool(*owner, t.pool, at);
}

void WorldSim::addPool(const Actor& owner, const EnemyPoolSpec& spec, Vec2 at) {
    const EnemyDef& def = *enemyDef(owner);
    EnemyPool pool;
    pool.owner = owner.id;
    pool.faction = def.faction;
    pool.theme = owner.enemy.theme;
    pool.pos = {at.x, ground_.height(at.x, at.y, owner.anim.pos.y), at.y};
    pool.radius = spec.radius;
    pool.left = pool.total = spec.seconds;
    pool.damage = def.damage * spec.damage;
    pool.slow = spec.slow;
    pool.mend = spec.mend;
    pool.stall = spec.stall;
    pool.haste = spec.haste;
    if (pools_.size() >= MAX_POOLS) pools_.erase(pools_.begin());
    pools_.push_back(pool);
}

void WorldSim::updatePools(float dt) {
    for (Actor& a : actors_) a.enemy.poolMend = a.enemy.poolHaste = 0;
    for (EnemyPool& pool : pools_) {
        pool.left -= dt;
        pool.eased.seconds = std::max(0.0f, pool.eased.seconds - dt);
        pool.tick += dt;
        const bool bites = pool.tick >= POOL_TICK;
        if (bites) pool.tick -= POOL_TICK;
        for (size_t i = 0; i < actors_.size(); ++i) {
            Actor& o = actors_[i];
            if (!o.alive() || o.instance || length(flat(o.anim.pos) - flat(pool.pos)) > pool.radius || std::abs(o.anim.pos.y - pool.pos.y) > POOL_REACH_UP) continue;
            if (const EnemyDef* def = enemyDef(o); def && def->faction == pool.faction) {
                o.enemy.poolMend = std::max(o.enemy.poolMend, pool.mend * pool.nourish());
                o.enemy.poolHaste = std::max(o.enemy.poolHaste, pool.haste);
            }
            if (o.faction != Faction::Player || o.anim.airborne) continue;
            stallHero(o, pool.stall * pool.hold());
            if (!bites) continue;
            if (pool.damage > 0) damageFrom(pool.owner, pool.pos, o, pool.damage * POOL_TICK * pool.bite() * o.fx.exposure(ReliefFrom::Hazard), 1.0f, false, true);
            afflict(o, pool.slow * pool.grip(), POOL_SLOW_SECONDS, 0, flat(pool.pos));
        }
    }
    std::erase_if(pools_, [](const EnemyPool& p) { return p.left <= 0; });
}

void WorldSim::updateTraps(float dt) {
    for (EnemyTrap& trap : traps_) {
        trap.left -= dt;
        trap.latched = std::max(0.0f, trap.latched - dt);
        if (trap.latched > 0) continue;
        if (trap.arming > 0) {
            trap.arming -= dt;
            continue;
        }
        for (size_t i = 0; i < actors_.size() && trap.left > 0; ++i) {
            Actor& o = actors_[i];
            if (o.faction != Faction::Player || !o.alive() || o.anim.airborne) continue;
            if (length(flat(o.anim.pos) - flat(trap.pos)) > trap.radius + TRAP_REACH || std::abs(o.anim.pos.y - trap.pos.y) > 1.5f) continue;
            if (o.anim.action == Action::Dodge && o.anim.actionTime < DODGE_BURST) continue;
            damageFrom(trap.owner, trap.pos, o, trap.damage * o.fx.exposure(ReliefFrom::Hazard));
            afflict(o, trap.slow, trap.slowTime, 0, flat(trap.pos));
            layCurse(o, trap.curse, trap.owner);
            events_.push_back({CombatEvent::Impact, trap.owner, o.id, trap.damage, trap.pos});
            trap.left = 0;
        }
    }
    std::erase_if(traps_, [](const EnemyTrap& t) { return t.left <= 0; });
}

void WorldSim::afflict(Actor& target, float slow, float slowTime, float knockback, Vec2 from) {
    if (!target.alive() || target.faction != Faction::Player || target.external || target.fx.parried) return;
    slow *= target.fx.exposure(ReliefFrom::Slow);
    if (slow > 0 && slowTime > 0) {
        target.fx.slow = std::max(target.fx.slowTime > 0 ? target.fx.slow : 0.0f, slow);
        target.fx.slowTime = std::max(target.fx.slowTime, slowTime);
    }
    if (std::abs(knockback) < 0.05f || target.ability.active()) return;
    const Vec2 away = flat(target.anim.pos) - from;
    const float distance = length(away);
    const float metres = knockback > 0 ? knockback : std::min(-knockback, std::max(0.0f, distance - PULL_STOP));
    if (metres > 0.05f) shove(target, knockback > 0 ? away : away * -1.0f, metres, KNOCK_SECONDS);
}

}  // namespace game
