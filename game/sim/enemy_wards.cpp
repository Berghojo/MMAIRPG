#include <algorithm>
#include <cmath>

#include "game/sim/world_sim.hpp"

namespace game {
using namespace mm;

namespace {
constexpr float CURSE_TICK = 1.0f;
constexpr float CURSE_BURST_SLOW = 0.5f, CURSE_BURST_SLOW_SECONDS = 1.6f;
constexpr float WARD_AFTER_CAST = 0.5f;

Vec2 flat(Vec3 p) { return {p.x, p.z}; }
bool rolling(const Actor& a) { return a.anim.action == Action::Dodge && a.anim.actionTime < DODGE_BURST; }
}  // namespace

EnemyCurse WorldSim::curseOf(const Actor& caster, const EnemyCurse& spec) const {
    EnemyCurse curse = spec;
    const float strength = enemyDef(caster)->damage * outgoing(caster);
    curse.drain *= strength;
    curse.burst *= strength;
    return curse;
}

void WorldSim::layCurse(Actor& target, const EnemyCurse& curse, int by) {
    if (curse.marks <= 0 || !target.alive() || target.faction != Faction::Player || target.external || target.fx.parried || rolling(target)) return;
    CurseState& c = target.fx.curse;
    if (c.marks == 0) c.tick = CURSE_TICK;
    c.marks += curse.marks;
    c.left = std::max(c.left, curse.seconds);
    c.drain = std::max(c.drain, curse.drain);
    c.weaken = std::max(c.weaken, curse.weaken);
    c.burst = std::max(c.burst, curse.burst);
    c.by = by;
    if (c.marks < MAX_CURSE_MARKS) return;
    const float burst = c.burst;
    c = {};
    events_.push_back({CombatEvent::Impact, by, target.id, burst, target.anim.pos});
    damageFrom(by, target.anim.pos, target, burst * target.fx.exposure(ReliefFrom::Curse), 1.0f, false, true);
    afflict(target, CURSE_BURST_SLOW, CURSE_BURST_SLOW_SECONDS, 0, flat(target.anim.pos));
}

void WorldSim::tendCurse(Actor& a, float dt) {
    CurseState& c = a.fx.curse;
    if (c.marks == 0) return;
    c.left -= dt;
    if (c.left <= 0 || !a.alive()) {
        c = {};
        return;
    }
    if ((c.tick -= dt) > 0 || rolling(a)) return;
    c.tick += CURSE_TICK;
    if (c.drain > 0) damageFrom(c.by, a.anim.pos, a, c.drain * float(c.marks) * CURSE_TICK * a.fx.exposure(ReliefFrom::Curse), 1.0f, false, true);
}

void WorldSim::liftCursesBy(int caster) {
    for (Actor& a : actors_)
        if (a.fx.curse.marks > 0 && a.fx.curse.by == caster) a.fx.curse = {};
}

void WorldSim::raiseBarrier(Actor& a, float amount, float seconds) {
    a.enemy.barrier = std::max(a.enemy.barrier, amount);
    a.enemy.barrierFull = std::max(a.enemy.barrierFull, amount);
    a.enemy.wardTime = std::max(a.enemy.wardTime, seconds);
    a.enemy.staggered = 0;
}

void WorldSim::wardCaster(Actor& a, const EnemyAbility& ability, float windup) {
    if (ability.ward > 0 && ability.kind != EnemyAbilityKind::Rally) raiseBarrier(a, ability.ward * a.maxHp, windup + WARD_AFTER_CAST);
}

float WorldSim::barrierAbsorbs(Actor& target, float amount, int attackerId, Vec3 at) {
    EnemyState& e = target.enemy;
    if (e.barrier <= 0 || amount <= 0) return amount;
    e.unharmed = 0;
    const float absorbed = std::min(e.barrier, amount);
    e.barrier -= absorbed;
    events_.push_back({CombatEvent::Absorb, attackerId, target.id, absorbed, at});
    if (e.barrier <= 0) breakBarrier(target, attackerId);
    return amount - absorbed;
}

void WorldSim::breakBarrier(Actor& target, int attackerId) {
    const EnemyDef& def = *enemyDef(target);
    EnemyState& e = target.enemy;
    e.barrier = e.wardTime = 0;
    e.barrierFull = def.barrier.strength * target.maxHp;
    if (Actor* breaker = find(attackerId)) breaker->fx.curse = {};
    events_.push_back({CombatEvent::Impact, attackerId, target.id, 0, target.anim.pos + Vec3{0, target.anim.scale, 0}});
    if (!def.barrier.active() || e.mode == EnemyMode::Emerging) return;
    cancelEnemyAbility(target);
    e.staggered = def.barrier.stagger;
    target.dashTime = 0;
    target.anim.action = Action::Skill;
    target.anim.actionTime = 0;
    target.anim.skillAnim = SkillAnim::BarrierBreak;
    e.rate = skillAnimTiming(SkillAnim::BarrierBreak).length / def.barrier.stagger;
}

void WorldSim::tendBarrier(Actor& a, const EnemyDef& def, float dt) {
    EnemyState& e = a.enemy;
    const float own = def.barrier.strength * a.maxHp;
    if (e.wardTime > 0 && (e.wardTime -= dt) <= 0) {
        e.barrier = std::min(e.barrier, own);
        e.barrierFull = own;
    }
    if (e.staggered > 0) {
        e.staggered -= dt;
        if (a.anim.action != Action::Skill || a.anim.skillAnim != SkillAnim::BarrierBreak) e.staggered = 0;
        if (e.staggered <= 0) e.staggered = 0, e.rate = 1;
        return;
    }
    if (e.barrier < own && e.unharmed >= def.barrier.delay) e.barrier = std::min(own, e.barrier + own * dt / def.barrier.recharge);
}

}  // namespace game
