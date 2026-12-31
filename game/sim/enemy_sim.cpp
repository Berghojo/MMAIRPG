#include <algorithm>
#include <cmath>

#include "game/content/maps.hpp"
#include "game/sim/nav.hpp"
#include "game/sim/world_sim.hpp"

namespace game {
using namespace mm;

namespace {
constexpr float DISTANT_CALM = 60.0f;
constexpr float DISTANT_TICK = 0.1f;
constexpr float REJOIN_DISTANCE = 4.0f;
constexpr float HASH_CELL = 12.0f;
constexpr float EVADE_ARRIVAL = 1.2f;
constexpr float CALM_AFTER_EVADE = 5.0f;
constexpr float STUCK_LIMIT = 6.0f;
constexpr float FIRST_COOLDOWN_SHARE = 0.4f;
constexpr float BACK_OFF_PACE = 0.62f;
constexpr float CIRCLE_PACE = 0.55f;
constexpr float EVADE_PACE = 1.3f;
constexpr float ANNOUNCEMENT_SECONDS = 4.5f;
constexpr float SPAWN_STEP_UP = 1.35f;
constexpr float HERO_MIGHT_SHARE = 0.65f;
constexpr float PARTY_RADIUS = 60.0f;
constexpr float FLINCH_PAUSE = 1.6f;
constexpr float MEND_INTERVAL = 1.0f;
constexpr float OBJECTIVE_REACH = 3.5f;
constexpr float DETOUR_AFTER = 0.8f, DETOUR_SECONDS = 0.7f, DETOUR_STRIDE = 4.0f, DETOUR_RETREAT = 0.35f;
constexpr float OBJECTIVE_SWING_SECONDS = 1.6f;
constexpr float OBJECTIVE_DAMAGE_SHARE = 0.25f;
constexpr float RAID_PACE = 0.6f;
constexpr float CORNER_PATIENCE = 2.0f;

float angleDiff(float a, float b) { return std::remainder(b - a, 2 * PI); }
Vec2 flat(Vec3 p) { return {p.x, p.z}; }
void face(CharacterState& s, Vec2 direction, float dt, float rate) {
    if (length(direction) < 1e-3f) return;
    s.yaw += angleDiff(s.yaw, std::atan2(direction.x, direction.y)) * (1.0f - std::exp(-dt * rate));
}
EnemyKind kindOf(EnemyRank rank) {
    if (rank == EnemyRank::Boss) return EnemyKind::Boss;
    return rank == EnemyRank::Elite ? EnemyKind::Brute : EnemyKind::Warrior;
}
void play(Actor& a, SkillAnim anim) {
    a.anim.action = Action::Skill;
    a.anim.actionTime = 0;
    a.anim.skillAnim = anim;
    a.enemy.rate = 1;
}
constexpr float OVERSEER_STANDS = 2.7f, STRUTS = 11.0f;
constexpr double WATCHES_LEAST = 3.5, WATCHES_MOST = 7.0, MENACES = 0.6;
constexpr float SHORE_PROBE = 0.8f, SHORE_DROP = 0.5f;

}  // namespace

void WorldSim::setEnemies(const EnemyCatalog* catalog) {
    enemies_ = catalog;
    EvolutionProgress evolution = std::move(progress_.evolution);
    progress_ = HeroProgress{};
    progress_.evolution = std::move(evolution);
    if (catalog) {
        progress_.items.assign(catalog->items.size(), 0);
        progress_.quests.assign(catalog->quests.size(), QuestProgress{});
    }
    clearEnemyGroups();
}

float WorldSim::streetLevel(Vec2 at) const {
    const float arrival = map_ ? map_->spawnY : NO_HEIGHT;
    if (arrival <= NO_HEIGHT || !authoredCol_ || authoredCol_->empty()) return arrival;
    return std::max(arrival, authoredCol_->terrainHeight(at.x, at.y, arrival));
}

float WorldSim::floorAt(Vec2 at) const {
    float floor = 0;
    const bool authored = authoredCol_ && !authoredCol_->empty() && map_;
    if (authored && authoredCol_->groundHeight(at.x, at.y, streetLevel(at), SPAWN_STEP_UP, floor)) return floor;
    return ground_.height(at.x, at.y, map_ ? map_->spawnY : NO_HEIGHT);
}

int WorldSim::spawnEnemy(int def, Vec2 at, bool hidden, float floor) {
    const EnemyDef* d = enemies_ ? enemies_->enemy(def) : nullptr;
    if (!d) return 0;
    Actor a;
    a.id = nextId_++;
    a.faction = Faction::Hostile;
    a.kind = kindOf(d->rank);
    a.name = d->name;
    a.hp = a.maxHp = d->health;
    a.home = at;
    a.anim.pos = {at.x, floor == NO_HEIGHT ? floorAt(at) : floor, at.y};
    a.enemy.homeFloor = a.anim.pos.y;
    a.enemy.footing = a.anim.pos;
    a.anim.yaw = float(rng_.range(0, 2 * PI));
    a.anim.scale = d->scale;
    a.anim.species = d->species;
    a.strafeDir = rng_.chance(0.5) ? 1.0f : -1.0f;
    a.enemy.def = def;
    a.enemy.ambusher = hidden;
    a.enemy.homeYaw = a.anim.yaw;
    a.enemy.mode = hidden ? EnemyMode::Hidden : EnemyMode::Calm;
    a.aiTimer = float(rng_.range(double(d->patrol.pause.min), double(d->patrol.pause.max) + 0.01));
    actors_.push_back(a);
    restoreEnemy(actors_.back());
    return a.id;
}

void WorldSim::restoreEnemy(Actor& a) {
    const EnemyDef& def = *enemyDef(a);
    EnemyState& e = a.enemy;
    e.phase = 0;
    e.speed = e.haste = 1;
    e.forced = -1;
    e.poiseDamage = 0;
    e.mend = e.mendTime = 0;
    e.heat = e.overheated = 0;
    e.barrier = e.barrierFull = def.barrier.strength * a.maxHp;
    e.wardTime = e.staggered = 0;
    e.aloft = e.jarred = e.crashed = 0;
    e.rest = 0;
    e.past = {};
    e.presenting = 0;
    e.presented = false;
    a.damageMul = e.damage();
    for (size_t i = 0; i < def.abilities.size(); ++i) e.cooldown[i] = i == 0 || def.abilities[i].opener ? 0.0f : def.abilities[i].cooldown * FIRST_COOLDOWN_SHARE;
}

void WorldSim::updateEnemyWorld(float dt) {
    if (!enemies_) return;
    announcementTime_ = std::max(0.0f, announcementTime_ - dt);
    std::erase_if(telegraphs_, [&](const Telegraph& t) {
        const Actor* owner = find(t.owner);
        return owner && owner->enemy.active() && !owner->alive() && t.time < t.windup - t.flight;
    });
    spawnPending();
    updateTraps(dt);
    updatePools(dt);
    if (trial_.active) return;
    updateEnemyGroups(dt);
    updateEvents(dt);
    updateAllies(dt);
    updateQuests();
}

void WorldSim::spawnPending() {
    for (const PendingSpawn& p : pendingSpawns_) {
        const int id = spawnEnemy(p.def, p.at);
        Actor* fresh = find(id);
        if (!fresh) continue;
        fresh->enemy.ambusher = p.fromPod;
        fresh->enemy.theme = enemies_->overlaid(p.def, p.theme) ? p.theme : -1;
        restoreEnemy(*fresh);
        fresh->enemy.trial = trial_.active;
        emerge(*fresh);
        fresh->threat.add(p.target, 1.0f);
    }
    pendingSpawns_.clear();
}

void WorldSim::emerge(Actor& a) {
    a.enemy.mode = EnemyMode::Emerging;
    if (const EnemyDef* def = enemyDef(a)) braceForParty(a, *def);
    play(a, SkillAnim::EnemySpawn);
    events_.push_back({CombatEvent::Telegraph, a.id, 0, 0, a.anim.pos});
}

bool WorldSim::ambushSprung(const Actor& a, const EnemyDef& def) {
    return !a.threat.empty() || pickEnemyTarget(a, def.ambush) != nullptr;
}

void WorldSim::holdStill(Actor& a, float dt) {
    Vec2 desired{0, 0};
    float speed = 0;
    bool turn = false;
    busyMove(a, desired, speed, turn);
    moveActor(a, desired, speed, dt, false);
}

void WorldSim::callAllies(const Actor& a, float radius, const Actor& target) {
    if (!enemyHash_) enemyHash_ = std::make_unique<SpatialHash>();
    enemyPoints_.clear();
    enemyIds_.clear();
    for (size_t i = 0; i < actors_.size(); ++i) {
        const Actor& o = actors_[i];
        if (!o.enemy.active() || !o.alive() || o.enemy.hidden() || o.id == a.id || o.evadeTime > 0) continue;
        enemyPoints_.push_back(flat(o.anim.pos));
        enemyIds_.push_back(int(i));
    }
    if (enemyPoints_.empty()) return;
    enemyHash_->build(enemyPoints_, HASH_CELL);
    const int faction = enemyDef(a)->faction;
    enemyHash_->query(flat(a.anim.pos), radius, [&](int k) {
        Actor& ally = actors_[size_t(enemyIds_[size_t(k)])];
        if (enemyDef(ally)->faction == faction && ally.threat.empty()) ally.threat.add(target.id, 1.0f);
    });
}

void WorldSim::braceForParty(Actor& a, const EnemyDef& def) {
    int nearby = 0;
    float might = 1.0f;
    for (const Actor& o : actors_) {
        if (o.faction != Faction::Player || o.slot < 0 || !o.alive() || length(flat(o.anim.pos) - flat(a.anim.pos)) >= PARTY_RADIUS) continue;
        ++nearby;
        might = std::max(might, heroMight(o));
    }
    const float full = def.health * a.enemy.health() * std::pow(might, HERO_MIGHT_SHARE) * (1.0f + def.partyHealth * float(std::max(0, nearby - 1)));
    a.hp *= full / a.maxHp;
    a.enemy.barrier *= full / a.maxHp;
    a.enemy.barrierFull *= full / a.maxHp;
    a.maxHp = full;
}

void WorldSim::enemyNotices(Actor& a, const EnemyDef& def, const Actor& target) {
    a.enemy.mode = EnemyMode::Alert;
    braceForParty(a, def);
    a.target = target.id;
    if (a.threat.empty()) a.threat.add(target.id, 1.0f);
    face(a.anim, flat(target.anim.pos) - flat(a.anim.pos), 1.0f, 12.0f);
    play(a, SkillAnim::EnemyAlert);
    if (def.motions) a.anim.clip = &def.motions->alarm;
    if (def.rank == EnemyRank::Boss && !a.enemy.presented && !a.enemy.event && !a.enemy.trial) a.enemy.presenting = BOSS_INTRO_SECONDS, a.enemy.presented = true;
    events_.push_back({CombatEvent::Telegraph, a.id, target.id, 0, a.anim.pos});
    if (def.assist > 0) callAllies(a, def.assist, target);
    if (a.enemy.garrison)
        for (Actor& o : actors_)
            if (o.enemy.garrison == a.enemy.garrison && o.alive() && o.threat.empty()) o.threat.add(target.id, 1.0f);
}

void WorldSim::enemyGoHome(Actor& a, const EnemyDef& def, float dt) {
    a.evadeTime -= dt;
    a.threat.clear();
    a.target = 0;
    const float distance = length(a.home - flat(a.anim.pos));
    if (distance < EVADE_ARRIVAL) a.evadeTime = 0;
    if (a.evadeTime <= 0) {
        a.calm = CALM_AFTER_EVADE;
        a.hp = a.maxHp;
        return;
    }
    moveActor(a, steer(a, a.home), def.run * EVADE_PACE, dt, true);
    watchProgress(a, true, dt);
    if (a.stuckTime <= STUCK_LIMIT) return;
    a.anim.pos = {a.home.x, a.enemy.homeFloor, a.home.y};
    a.stuckTime = 0;
}

void WorldSim::enemyPatrol(Actor& a, const EnemyDef& def, float dt) {
    const EnemyPatrol& patrol = def.patrol;
    CharacterState& s = a.anim;
    const Vec2 here = flat(s.pos);
    a.aiTimer -= dt;
    if (patrol.kind == PatrolKind::Guard) {
        const bool away = length(a.home - here) > EVADE_ARRIVAL;
        if (!away) face(s, {std::sin(a.enemy.homeYaw), std::cos(a.enemy.homeYaw)}, dt, 4.0f);
        moveActor(a, away ? steer(a, a.home) : Vec2{0, 0}, def.walk, dt, away);
        return;
    }
    if (a.ai != Actor::Ai::Wander) {
        a.ai = Actor::Ai::Idle;
        if (a.aiTimer <= 0) {
            a.ai = Actor::Ai::Wander;
            if (patrol.kind == PatrolKind::Route) {
                a.wanderTarget = a.home + patrol.route[size_t(a.enemy.routeStop)];
                a.enemy.routeStop = (a.enemy.routeStop + 1) % int(patrol.route.size());
            } else {
                const float angle = float(rng_.range(0, 2 * PI)), reach = patrol.radius * std::sqrt(float(rng_.range(0.05, 1.0)));
                a.wanderTarget = a.home + Vec2{std::sin(angle), std::cos(angle)} * reach;
            }
            a.aiTimer = length(a.wanderTarget - here) / std::max(def.walk, 0.1f) * 1.5f + 1.0f;
        }
        moveActor(a, {0, 0}, def.walk, dt, false);
        return;
    }
    if (length(a.wanderTarget - here) < 0.7f || a.aiTimer <= 0) {
        a.ai = Actor::Ai::Idle;
        a.aiTimer = float(rng_.range(double(patrol.pause.min), double(patrol.pause.max) + 0.01));
    }
    const Vec2 way = steer(a, a.wanderTarget);
    if (map_ && map_->water.covers(here + way * SHORE_PROBE, s.pos.y - SHORE_DROP)) {
        a.ai = Actor::Ai::Idle;
        moveActor(a, {0, 0}, def.walk, dt, false);
        return;
    }
    moveActor(a, way, def.walk, dt, true);
}

/** Occupiers leave heroes alone. They stroll from one group of workers to the next, plant themselves before them and threaten them. */
void WorldSim::overseeLabour(Actor& a, const EnemyDef& def, float dt) {
    const auto ground = std::find_if(traces_.begin(), traces_.end(), [&](const EventTrace& t) { return t.id == a.enemy.garrison; });
    if (ground == traces_.end() || ground->posts.empty()) return enemyPatrol(a, def, dt);
    const Vec2 here = flat(a.anim.pos);
    a.aiTimer -= dt;
    if (a.ai != Actor::Ai::Wander) {
        a.ai = Actor::Ai::Idle;
        const Vec2 watched = ground->posts[size_t(a.enemy.routeStop) % ground->posts.size()];
        if (length(watched - here) < 2 * OVERSEER_STANDS) face(a.anim, watched - here, dt, 6.0f);
        if (a.aiTimer <= 0) {
            a.enemy.routeStop = int(rng_.range(0, 1000)) % int(ground->posts.size());
            const float around = float(rng_.range(0, 2 * PI));
            const bool struts = rng_.range(0, 1) < 0.25;
            const Vec2 want = (struts ? ground->at : ground->posts[size_t(a.enemy.routeStop)]) + Vec2{std::sin(around), std::cos(around)} * (struts ? STRUTS : OVERSEER_STANDS);
            a.ai = Actor::Ai::Wander;
            a.wanderTarget = findSpawn(want.x, want.y);
            a.aiTimer = length(a.wanderTarget - here) / std::max(def.walk, 0.1f) * 1.5f + 2.0f;
        }
        moveActor(a, {0, 0}, def.walk, dt, false);
        return;
    }
    if (length(a.wanderTarget - here) < 0.7f || a.aiTimer <= 0) {
        a.ai = Actor::Ai::Idle;
        a.aiTimer = float(rng_.range(WATCHES_LEAST, WATCHES_MOST));
        const Vec2 watched = ground->posts[size_t(a.enemy.routeStop) % ground->posts.size()];
        if (length(watched - here) < 2 * OVERSEER_STANDS && rng_.range(0, 1) < MENACES) {
            face(a.anim, watched - here, 1.0f, 12.0f);
            play(a, SkillAnim::EnemyAlert);
            if (def.motions) a.anim.clip = &def.motions->alarm;
        }
        return;
    }
    moveActor(a, steer(a, a.wanderTarget), def.walk, dt, true);
}

void WorldSim::regenerateEnemy(Actor& a, const EnemyDef& def, float dt) {
    EnemyState& e = a.enemy;
    e.unharmed += dt;
    e.mendTime = std::max(0.0f, e.mendTime - dt);
    float share = e.poolMend;
    if (e.mendTime > 0) share += e.mend;
    if (e.unharmed >= def.regeneration.delay) share += def.regeneration.rate;
    if (e.dryTime > 0) share *= 1.0f - e.dry;
    if (share <= 0 || a.hp >= a.maxHp) {
        e.mendTick = 0;
        return;
    }
    e.mendTick += dt;
    if (e.mendTick < MEND_INTERVAL) return;
    const float before = a.hp;
    a.hp = std::min(a.maxHp, a.hp + share * a.maxHp * e.mendTick);
    events_.push_back({CombatEvent::Heal, a.id, a.id, a.hp - before, a.anim.pos + Vec3{0, 1.8f * a.anim.scale, 0}});
    e.mendTick = 0;
}

void WorldSim::advancePhase(Actor& a, const EnemyDef& def) {
    EnemyState& e = a.enemy;
    if (e.phase >= int(def.phases.size()) || a.hp / a.maxHp >= def.phases[size_t(e.phase)].below) return;
    const EnemyPhase& phase = def.phases[size_t(e.phase++)];
    e.speed = phase.speed;
    e.haste = phase.haste;
    a.damageMul = phase.damage * e.damage();
    if (phase.cast >= 0) e.forced = phase.cast;
    if (!phase.banner.empty()) announce(phase.banner);
}

void WorldSim::announce(const std::string& text) {
    announcement_ = text;
    announcementTime_ = ANNOUNCEMENT_SECONDS;
}

bool WorldSim::mayWindUp() const {
    if (sinceWindup_ < fightRules_.gap) return false;
    return fightRules_.attackers <= 0 || std::count_if(actors_.begin(), actors_.end(), [](const Actor& a) { return a.alive() && a.enemy.ability >= 0; }) < fightRules_.attackers;
}

void WorldSim::enemyFight(Actor& a, const EnemyDef& def, Actor& target, float dt) {
    CharacterState& s = a.anim;
    const Vec2 toTarget = flat(target.anim.pos) - flat(s.pos);
    const float distance = length(toTarget);
    a.ai = distance > def.preferred.max ? Actor::Ai::Chase : Actor::Ai::Strafe;
    const int next = chooseEnemyAbility(a, def, distance);
    if (next >= 0 && mayWindUp()) {
        sinceWindup_ = 0;
        beginEnemyAbility(a, def, next, flat(target.anim.pos));
        holdStill(a, dt);
        return;
    }
    if (distance < a.closest - 1.0f) a.closest = distance, a.stuckTime = 0;
    else if (distance > def.preferred.max && a.speed < 0.6f) a.stuckTime += dt;
    if (a.stuckTime > STUCK_LIMIT || length(a.home - flat(s.pos)) > def.leash) {
        evade(a);
        return;
    }
    if (distance > def.preferred.max) {
        moveActor(a, steer(a, flat(target.anim.pos)), def.run * a.enemy.speed * (1.0f + a.enemy.poolHaste), dt, true);
        return;
    }
    if (a.aiTimer <= 0) {
        a.strafeDir = rng_.chance(0.5) ? 1.0f : -1.0f;
        a.aiTimer = float(rng_.range(1.0, 2.5));
    }
    a.aiTimer -= dt;
    const Vec2 direction = distance > 1e-3f ? toTarget * (1.0f / distance) : Vec2{0, 1};
    const Vec2 side{-direction.y * a.strafeDir, direction.x * a.strafeDir};
    const bool tooClose = distance < def.preferred.min;
    const Vec2 goal = flat(s.pos) + (tooClose ? direction * -3.0f + side : side * 3.0f);
    face(s, direction, dt, 9.0f);
    moveActor(a, steer(a, goal), def.run * a.enemy.speed * (tooClose ? BACK_OFF_PACE : CIRCLE_PACE * def.walk / def.run), dt, false);
}

void WorldSim::thinkRoamingEnemy(Actor& a, float dt) {
    const EnemyDef* found = enemyDef(a);
    if (!found) return;
    const EnemyDef& def = *found;
    EnemyState& e = a.enemy;
    CharacterState& s = a.anim;
    if (e.hidden()) {
        if (ambushSprung(a, def)) emerge(a);
        return;
    }
    if (e.mode == EnemyMode::Calm && a.threat.empty() && length(flat(s.pos) - flat(actors_[0].anim.pos)) > DISTANT_CALM) {
        e.sleep += dt;
        if (e.sleep < DISTANT_TICK) return;
        dt = e.sleep;
    }
    e.sleep = 0;
    const float tempo = e.haste * (1.0f + e.poolHaste);
    for (float& c : e.cooldown) c = std::max(0.0f, c - dt * tempo);
    a.attackCooldown -= dt * tempo;
    e.flinchPause = std::max(0.0f, e.flinchPause - dt);
    if (a.calm > 0) a.calm -= dt;
    regenerateEnemy(a, def, dt);
    tendHeat(a, def, dt);
    tendBarrier(a, def, dt);
    rememberMoment(a, def, dt);
    if (a.fx.stunTime > 0) {
        cancelEnemyAbility(a);
        holdStill(a, dt);
        return;
    }
    if (e.presenting > 0) {
        e.presenting = std::max(0.0f, e.presenting - dt);
        holdStill(a, dt);
        return;
    }
    if (e.ability >= 0) {
        driveEnemyAbility(a, def, dt);
        return;
    }
    if (s.action != Action::None) {
        holdStill(a, dt);
        return;
    }
    if (a.evadeTime > 0) {
        enemyGoHome(a, def, dt);
        return;
    }
    if (e.fleeing) {
        runAway(a, def, dt);
        return;
    }
    Actor* target = pickEnemyTarget(a, !a.threat.empty() ? def.leash : a.calm > 0 || e.garrison ? 0.0f : def.aggro);
    if (!target) {
        const bool wasFighting = e.mode == EnemyMode::Fight || e.mode == EnemyMode::Alert;
        e.mode = EnemyMode::Calm;
        a.target = 0;
        a.closest = 1e9f;
        if (e.event) {
            raidObjective(a, def, dt);
            return;
        }
        if (wasFighting) {
            evade(a);
            restoreEnemy(a);
            return;
        }
        if (e.garrison) {
            overseeLabour(a, def, dt);
            return;
        }
        const EnemyGroup* group = groupOf(a);
        if (group && (group->marching || length(a.home - flat(s.pos)) > REJOIN_DISTANCE)) enemyFollowGroup(a, def, *group, dt);
        else enemyPatrol(a, def, dt);
        return;
    }
    if (e.mode == EnemyMode::Calm) {
        a.closest = 1e9f;
        a.stuckTime = 0;
        enemyNotices(a, def, *target);
        return;
    }
    e.mode = EnemyMode::Fight;
    a.target = target->id;
    advancePhase(a, def);
    enemyFight(a, def, *target, dt);
    if (a.evadeTime > 0) {
        e.mode = EnemyMode::Calm;
        restoreEnemy(a);
    }
}

Vec2 WorldSim::raidCourse(Actor& a, float dt) {
    EnemyState& e = a.enemy;
    if (e.detour > 0) {
        e.detour -= dt;
        const Vec2 ahead = e.objective - flat(a.anim.pos);
        const Vec2 aside = Vec2{-ahead.y, ahead.x} * (e.detours % 2 ? 1.0f : -1.0f) - ahead * DETOUR_RETREAT;
        return steer(a, flat(a.anim.pos) + aside * (DETOUR_STRIDE / std::max(0.1f, length(aside))));
    }
    watchProgress(a, true, dt);
    if (a.stuckTime > DETOUR_AFTER) {
        ++e.detours;
        e.detour = DETOUR_SECONDS * float(1 + e.detours);
        a.stuckTime = 0;
    }
    return steer(a, e.objective);
}

void WorldSim::raidObjective(Actor& a, const EnemyDef& def, float dt) {
    const auto event = std::find_if(worldEvents_.begin(), worldEvents_.end(), [&](const WorldEvent& e) { return e.id == a.enemy.event; });
    if (event == worldEvents_.end() || event->def < 0) {
        a.enemy.event = 0;
        holdStill(a, dt);
        return;
    }
    a.enemy.objective = raidGoal(*event, a.id);
    a.home = a.enemy.objective;
    const Vec2 toGoal = a.enemy.objective - flat(a.anim.pos);
    if (length(toGoal) > OBJECTIVE_REACH) {
        moveActor(a, raidCourse(a, dt), def.run * RAID_PACE, dt, true);
        return;
    }
    face(a.anim, toGoal, dt, 9.0f);
    holdStill(a, dt);
    const EventGoal goal = eventDefs_->events[size_t(event->def)].stages[size_t(event->stage)].goal;
    if (a.attackCooldown > 0 || (goal != EventGoal::Defend && goal != EventGoal::Escort)) return;
    a.attackCooldown = OBJECTIVE_SWING_SECONDS;
    play(a, SkillAnim::ClawSwipe);
    event->integrity -= def.damage * OBJECTIVE_DAMAGE_SHARE * a.enemy.mass;
}

void WorldSim::runAway(Actor& a, const EnemyDef& def, float dt) {
    const auto event = std::find_if(worldEvents_.begin(), worldEvents_.end(), [&](const WorldEvent& e) { return e.id == a.enemy.event; });
    if (event == worldEvents_.end() || event->def < 0) {
        a.enemy.event = 0;
        a.enemy.fleeing = false;
        return;
    }
    if (strikeWhileFleeing(a, def)) return;
    const EventSite& site = eventSite(*event);
    const auto corner = [&] { return site.at + site.objectives[size_t(a.enemy.waypoint) % site.objectives.size()]; };
    if (length(corner() - flat(a.anim.pos)) < OBJECTIVE_REACH || a.stuckTime > CORNER_PATIENCE) {
        ++a.enemy.waypoint;
        a.stuckTime = 0;
    }
    a.enemy.objective = corner();
    a.home = a.enemy.objective;
    moveActor(a, steer(a, a.enemy.objective), def.run, dt, true);
    watchProgress(a, true, dt);
}

bool WorldSim::strikeWhileFleeing(Actor& a, const EnemyDef& def) {
    const Actor* chaser = nearestPartyMember(flat(a.anim.pos));
    if (!chaser || a.attackCooldown > 0) return false;
    const float distance = length(flat(chaser->anim.pos) - flat(a.anim.pos));
    for (size_t i = 0; i < def.abilities.size(); ++i) {
        const EnemyAbility& ability = def.abilities[i];
        if (!ability.whileFleeing || a.enemy.cooldown[i] > 0 || distance < ability.range.min || distance > ability.range.max) continue;
        a.target = chaser->id;
        beginEnemyAbility(a, def, int(i), flat(chaser->anim.pos));
        return true;
    }
    return false;
}

bool WorldSim::enemyFlinches(Actor& target, float amount) {
    const EnemyDef& def = *enemyDef(target);
    EnemyState& e = target.enemy;
    if (e.mode == EnemyMode::Emerging || e.flinchPause > 0 || e.overheated > 0 || e.staggered > 0 || e.crashed > 0) return false;
    if (def.towering() && e.ability >= 0) return false;
    e.poiseDamage += amount;
    if (e.poiseDamage < def.poise * target.maxHp) return false;
    e.poiseDamage = 0;
    e.flinchPause = FLINCH_PAUSE;
    return true;
}

bool WorldSim::armourTurns(const Actor& target, Vec2 from) const {
    const Vec2 toward = from - flat(target.anim.pos);
    if (length(toward) < 1e-3f) return true;
    return std::abs(angleDiff(target.anim.yaw, std::atan2(toward.x, toward.y))) <= enemyDef(target)->armour.halfAngle;
}

float WorldSim::enemyDamageTaken(Actor& target, Vec2 from) {
    if (target.enemy.hidden()) emerge(target);
    return enemyDamageShare(target, from);
}

float WorldSim::enemyDamageShare(const Actor& target, Vec2 from) const {
    const EnemyDef& def = *enemyDef(target);
    const float taken = 1.0f - defenseReduction(def.defense);
    if (target.enemy.overheated > 0) return taken * def.heat.exposed;
    if (target.enemy.staggered > 0) return taken * def.barrier.exposed;
    if (target.enemy.crashed > 0) return taken * def.flight.exposed;
    return taken * (1.0f - (armourTurns(target, from) ? def.armour.front : def.armour.back));
}

void WorldSim::tendHeat(Actor& a, const EnemyDef& def, float dt) {
    if (!def.heat.active()) return;
    EnemyState& e = a.enemy;
    if (e.overheated > 0) {
        e.overheated -= dt;
        if (e.overheated <= 0 || a.anim.action != Action::Skill || a.anim.skillAnim != SkillAnim::Overheat) coolDown(a, def);
        return;
    }
    if (e.mode != EnemyMode::Fight) {
        e.heat = std::max(0.0f, e.heat - def.heat.cool * dt);
        return;
    }
    e.heat += def.heat.gain * dt;
    if (e.heat >= 1.0f && e.ability < 0 && a.anim.action == Action::None) overheat(a, def);
}

void WorldSim::overheat(Actor& a, const EnemyDef& def) {
    EnemyState& e = a.enemy;
    e.heat = 1;
    e.overheated = def.heat.seconds;
    play(a, SkillAnim::Overheat);
    e.rate = skillAnimTiming(SkillAnim::Overheat).length / def.heat.seconds;
    if (def.heat.pool.seconds > 0) addPool(a, def.heat.pool, flat(a.anim.pos));
    events_.push_back({CombatEvent::Telegraph, a.id, a.target, 0, a.anim.pos});
}

void WorldSim::coolDown(Actor& a, const EnemyDef& def) {
    EnemyState& e = a.enemy;
    e.heat = e.overheated = 0;
    e.rate = 1;
    if (def.heat.cast >= 0 && a.enemy.mode == EnemyMode::Fight) e.forced = def.heat.cast;
}

}  // namespace game
