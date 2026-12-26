#include <algorithm>
#include <cmath>

#include "game/content/maps.hpp"
#include "game/sim/world_sim.hpp"

namespace game {
using namespace mm;

namespace {
constexpr float MOMENT_SECONDS = 0.5f;
constexpr float WORTH_REWINDING = 0.06f;
constexpr float BLINK_STEP = 0.5f;
constexpr float STEEPEST_BLINK_STEP = 1.0f;
constexpr float STALL_SECONDS = 0.15f;
constexpr float ARRIVAL_SECONDS = 4.0f, REWOUND_SECONDS = 3.0f;

Vec2 flat(Vec3 p) { return {p.x, p.z}; }
}  // namespace

void WorldSim::rememberMoment(Actor& a, const EnemyDef& def, float dt) {
    if (!def.rewinds()) return;
    EnemyPast& past = a.enemy.past;
    if (a.enemy.mode != EnemyMode::Fight) {
        past = {};
        return;
    }
    past.tick -= dt;
    if (past.tick > 0) return;
    past.tick += MOMENT_SECONDS;
    if (past.count == REMEMBERED_MOMENTS) std::rotate(past.moments.begin(), past.moments.begin() + 1, past.moments.end());
    else ++past.count;
    past.moments[size_t(past.count - 1)] = {a.anim.pos, a.hp};
}

bool WorldSim::worthRewinding(const Actor& a) const {
    const EnemyPast& past = a.enemy.past;
    return past.count == REMEMBERED_MOMENTS && past.moments.front().hp - a.hp >= WORTH_REWINDING * a.maxHp;
}

Vec2 WorldSim::blinkGoal(const Actor& a, const EnemyAbility& ability, Vec2 aim) const {
    const Vec2 here = flat(a.anim.pos), toward = aim - here;
    const float distance = length(toward);
    const Vec2 ahead = distance > 1e-3f ? toward * (1.0f / distance) : Vec2{std::sin(a.anim.yaw), std::cos(a.anim.yaw)};
    const bool flanking = ability.distance > 0;
    const Vec2 course = flanking ? ahead : ahead * -1.0f;
    const float metres = flanking ? distance + ability.distance : -ability.distance;
    Vec2 goal = here;
    float floor = a.anim.pos.y;
    for (float reach = BLINK_STEP; reach <= metres + 1e-3f; reach += BLINK_STEP) {
        const Vec2 next = here + course * reach;
        const float height = ground_.height(next.x, next.y, floor);
        if (!walkable(a, next.x, next.y) || std::abs(height - floor) > STEEPEST_BLINK_STEP) break;
        goal = next;
        floor = height;
    }
    return goal;
}

Vec2 WorldSim::arrivalOf(const Actor& a, const EnemyAbility& ability, Vec2 aim) const {
    if (ability.kind == EnemyAbilityKind::Blink) return blinkGoal(a, ability, aim);
    return a.enemy.past.count > 0 ? flat(a.enemy.past.moments.front().pos) : flat(a.anim.pos);
}

void WorldSim::appearAt(Actor& a, Vec3 at) {
    events_.push_back({CombatEvent::Telegraph, a.id, a.target, 0, a.anim.pos});
    a.anim.pos = a.enemy.footing = at;
    a.anim.velocity = {0, 0};
    a.dashTime = 0;
    a.enemy.arrived = ARRIVAL_SECONDS;
    a.stuckTime = 0;
    a.closest = 1e9f;
    const Actor* target = find(a.target);
    if (!target) return;
    const Vec2 toward = flat(target->anim.pos) - flat(at);
    if (length(toward) > 1e-3f) a.anim.yaw = std::atan2(toward.x, toward.y);
}

void WorldSim::blink(Actor& a) {
    const Vec2 goal = a.enemy.aim;
    appearAt(a, {goal.x, ground_.height(goal.x, goal.y, a.anim.pos.y), goal.y});
}

void WorldSim::rewind(Actor& a, const EnemyAbility& ability) {
    EnemyPast& past = a.enemy.past;
    if (past.count == 0) return;
    const EnemyMoment then = past.moments.front();
    past = {};
    const float before = a.hp;
    a.hp = std::max(a.hp, std::min(then.hp, a.hp + ability.mend * a.maxHp));
    appearAt(a, then.pos);
    if (a.hp > before) a.enemy.rewound = REWOUND_SECONDS;
    if (a.hp > before) events_.push_back({CombatEvent::Heal, a.id, a.id, a.hp - before, a.anim.pos + Vec3{0, 1.8f * a.anim.scale, 0}});
}

void WorldSim::echoTelegraphs(const EnemyAbility& ability, size_t first) {
    const size_t last = telegraphs_.size();
    for (int k = 1; k <= ability.echoes; ++k)
        for (size_t i = first; i < last; ++i) {
            Telegraph echo = telegraphs_[i];
            echo.windup += ability.echoGap * float(k);
            echo.echo = k;
            echo.missile = echo.summon = -1;
            echo.flight = 0;
            echo.pool = {};
            telegraphs_.push_back(echo);
        }
}

void WorldSim::stallHero(Actor& hero, float share) {
    share *= hero.fx.exposure(ReliefFrom::Stall);
    if (share <= 0) return;
    hero.fx.stall = std::max(hero.fx.stallTime > 0 ? hero.fx.stall : 0.0f, share);
    hero.fx.stallTime = STALL_SECONDS;
}

}  // namespace game
