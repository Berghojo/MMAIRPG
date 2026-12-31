#include <algorithm>
#include <cmath>

#include "game/content/maps.hpp"
#include "game/sim/world_sim.hpp"

namespace game {
using namespace mm;

namespace {
constexpr float CLIMB_SPEED = 3.4f;
constexpr float LANDING_SPEED = 3.0f;
constexpr float CRASH_SPEED = 9.0f;
constexpr float WING_SPEED = 3.5f;
constexpr float ALOFT_SHARE = 0.8f;
constexpr float DEEPEST_DROP = 2.5f;
constexpr float SHORTEST_VAULT = 1.5f;
constexpr float VAULT_STEP = 0.75f;
constexpr float CLIMB_AIM_METRES = 60.0f;
constexpr float STEEPEST_CLIMB = 1.5f, STEEPEST_AIR_SHOT = 40.0f;

Vec2 flat(Vec3 p) { return {p.x, p.z}; }
float approach(float from, float to, float step) { return from < to ? std::min(to, from + step) : std::max(to, from - step); }
}  // namespace

bool WorldSim::stanceAllows(const Actor& a, const EnemyDef& def, const EnemyAbility& ability) const {
    if (ability.stance == EnemyStance::Any || !def.flight.active()) return true;
    if (ability.stance == EnemyStance::Ground) return a.enemy.lift <= 0;
    return a.enemy.aloft > 0 && a.enemy.lift >= ALOFT_SHARE * def.flight.height;
}

void WorldSim::tendFlight(Actor& a, float dt) {
    const EnemyDef* def = enemyDef(a);
    if (!def || !def->flight.active() || a.enemy.hidden()) return;
    planFlight(a, *def, dt);
    moveFlight(a, *def, dt);
}

void WorldSim::planFlight(Actor& a, const EnemyDef& def, float dt) {
    EnemyState& e = a.enemy;
    if (e.crashed > 0) {
        e.crashed -= dt;
        if (a.anim.action != Action::Skill || a.anim.skillAnim != SkillAnim::GliderCrash) e.crashed = 0;
        if (e.crashed <= 0) e.crashed = 0, e.rate = 1;
        return;
    }
    if (e.aloft > 0 && a.fx.stunTime > 0) {
        crash(a, def, a.lastAttacker);
        return;
    }
    const EnemyAbility* wanted = e.forced >= 0 ? &def.abilities[size_t(e.forced)] : nullptr;
    const bool free = e.mode == EnemyMode::Fight && e.ability < 0 && a.anim.action == Action::None && a.evadeTime <= 0;
    if (e.aloft > 0) {
        const bool called = wanted && wanted->stance == EnemyStance::Ground;
        e.aloft -= dt;
        if (e.ability >= 0) e.aloft = std::max(e.aloft, dt);
        if (e.mode != EnemyMode::Fight || called) e.aloft = 0;
        if (e.aloft <= 0) e.aloft = 0, e.rest = def.flight.rest;
        return;
    }
    e.rest = std::max(0.0f, e.rest - dt);
    const bool called = wanted && wanted->stance == EnemyStance::Air;
    if (!free || e.lift > 0 || (e.rest > 0 && !called)) return;
    e.aloft = def.flight.seconds;
    e.jarred = 0;
    events_.push_back({CombatEvent::Telegraph, a.id, a.target, 0, a.anim.pos});
}

void WorldSim::moveFlight(Actor& a, const EnemyDef& def, float dt) {
    EnemyState& e = a.enemy;
    CharacterState& s = a.anim;
    const bool diving = e.ability >= 0 && e.released && def.abilities[size_t(e.ability)].kind == EnemyAbilityKind::Leap;
    const bool leaping = s.action == Action::Skill && s.skillAnim == SkillAnim::Vault;
    s.wings = approach(s.wings, e.aloft > 0 || leaping ? 1.0f : 0.0f, WING_SPEED * dt);
    if (diving) e.aloft = std::min(e.aloft, dt);
    const float goal = e.aloft > 0 && !diving ? def.flight.height : 0.0f;
    if (e.lift <= 0 && goal <= 0) {
        e.footing = s.pos;
        return;
    }
    const float dive = diving ? def.flight.height / std::max(def.abilities[size_t(e.ability)].travel, 0.1f) : 0.0f;
    const float speed = e.crashed > 0 ? CRASH_SPEED : goal > e.lift ? CLIMB_SPEED : std::max(LANDING_SPEED, dive);
    float floor = ground_.height(s.pos.x, s.pos.z, e.footing.y);
    if (std::abs(floor - e.footing.y) > DEEPEST_DROP) {
        s.pos.x = e.footing.x, s.pos.z = e.footing.z;
        s.velocity = {0, 0};
        floor = e.footing.y;
    }
    e.footing = {s.pos.x, floor, s.pos.z};
    const float before = e.lift;
    e.lift = approach(e.lift, goal, speed * dt);
    s.vertVel = (e.lift - before) / std::max(dt, 1e-4f);
    s.pos.y = floor + e.lift;
    s.airborne = s.boosting = e.lift > 0;
    if (!s.airborne) s.vertVel = 0;
}

void WorldSim::jarFlight(Actor& target, float amount, int attackerId) {
    const EnemyDef* def = enemyDef(target);
    if (!def || target.enemy.aloft <= 0) return;
    target.enemy.jarred += amount;
    if (target.enemy.jarred >= def->flight.breakAt * target.maxHp) crash(target, *def, attackerId);
}

void WorldSim::crash(Actor& a, const EnemyDef& def, int attackerId) {
    EnemyState& e = a.enemy;
    cancelEnemyAbility(a);
    e.aloft = 0;
    e.jarred = 0;
    e.rest = def.flight.rest;
    e.crashed = def.flight.stagger;
    a.dashTime = 0;
    a.fx.stunTime = 0;
    a.anim.action = Action::Skill;
    a.anim.actionTime = 0;
    a.anim.skillAnim = SkillAnim::GliderCrash;
    e.rate = skillAnimTiming(SkillAnim::GliderCrash).length / def.flight.stagger;
    events_.push_back({CombatEvent::Impact, attackerId, a.id, 0, a.anim.pos + Vec3{0, a.anim.scale, 0}});
}

void WorldSim::vault(Actor& a, const EnemyAbility& ability) {
    const Vec2 here = flat(a.anim.pos), toward = a.enemy.aim - here;
    const float distance = length(toward);
    const Vec2 direction = distance > 1e-3f ? toward * (1.0f / distance) : Vec2{std::sin(a.anim.yaw), std::cos(a.anim.yaw)};
    const bool flanking = ability.distance > 0;
    const Vec2 course = flanking ? direction : direction * -1.0f;
    float metres = flanking ? distance + ability.distance : -ability.distance;
    auto lands = [&](float reach) {
        const Vec2 at = here + course * reach;
        return walkable(a, at.x, at.y) && std::abs(ground_.height(at.x, at.y, a.anim.pos.y) - a.anim.pos.y) < DEEPEST_DROP;
    };
    while (metres > SHORTEST_VAULT && !lands(metres)) metres -= VAULT_STEP;
    shove(a, course, metres, std::max(ability.travel, 0.05f));
}

float WorldSim::climbTowards(const Actor* target, Vec3 from, bool shooterAloft) const {
    if (!target || !target->alive() || (target->enemy.lift <= 0 && !shooterAloft)) return 0;
    float distance = length(flat(target->anim.pos) - flat(from));
    if ((distance < ACTOR_RADIUS && !shooterAloft) || distance > CLIMB_AIM_METRES) return 0;
    distance = std::max(distance, ACTOR_RADIUS);
    const float steepest = shooterAloft ? STEEPEST_AIR_SHOT : STEEPEST_CLIMB;
    return std::clamp((target->anim.pos.y + target->anim.scale - from.y) / distance, -steepest, steepest);
}

/** Without a target a flying hero shoots where the player looks. */
float WorldSim::climbOfView(const Actor& a) const {
    constexpr float STEEPEST_VIEW = 4.0f;
    return a.anim.airborne ? std::clamp(a.aimRise, -STEEPEST_VIEW, 0.0f) : 0.0f;
}

int WorldSim::helpersNear(const Actor& a, int def, float radius) const {
    return int(std::count_if(actors_.begin(), actors_.end(), [&](const Actor& o) { return o.alive() && o.enemy.def == def && o.id != a.id && length(flat(o.anim.pos) - flat(a.anim.pos)) <= radius; }));
}

}  // namespace game
