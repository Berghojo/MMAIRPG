#include <algorithm>
#include <cmath>

#include "game/content/event_defs.hpp"
#include "game/sim/world_sim.hpp"

namespace game {
using namespace mm;

namespace {
constexpr float NEAREST_ARRIVAL = 13.0f, FARTHEST_ARRIVAL = 24.0f, STEEPEST_ARRIVAL = 2.5f;
constexpr int ARRIVAL_TRIES = 12, ARRIVALS_PER_STEP = 3, BODIES_PER_ELITE = 12, WAVES_PER_BOSS = 5;
constexpr float LOST_DISTANCE = 45.0f, STUCK_SECONDS = 4.0f, REST_BETWEEN_WAVES = 3.0f, RATE_SECONDS = 4.0f;
constexpr float GROWTH_PER_WAVE = 0.15f, LARGEST_GROWTH = 2.0f, LESSER_MASS = 0.5f;

Vec2 flat(Vec3 p) { return {p.x, p.z}; }
}  // namespace

bool WorldSim::enterTrial() {
    if (!enemies_ || actors_.empty() || run_.active || colossus_.body != 0 || trial_.active) return false;
    trial_ = {.active = true, .rules = trial_.rules, .at = flat(actors_[0].anim.pos)};
    clearRoamers();
    if (const std::optional<Vec2> ground = nearestEventGround(trial_.at)) trial_.at = *ground;
    for (Actor& a : actors_)
        if (a.slot >= 0 && a.faction == Faction::Player) returnToTrial(a);
    return true;
}

void WorldSim::leaveTrial() {
    if (!trial_.active) return;
    clearRoamers();
    trial_ = {.rules = trial_.rules};
}

void WorldSim::clearRoamers() {
    for (const Actor& a : std::vector<Actor>(actors_))
        if (a.enemy.active()) removeActor(a.id);
    enemyGroups_.clear();
    worldEvents_.clear();
    pendingSpawns_.clear();
    std::erase_if(telegraphs_, [](const Telegraph& t) { return t.from != Faction::Player; });
}

std::optional<Vec2> WorldSim::nearestEventGround(Vec2 from) const {
    std::optional<Vec2> best;
    if (!eventDefs_ || !map_) return best;
    for (const EventDef& event : eventDefs_->events)
        for (const EventSite& site : event.sites)
            if (site.path.empty() && !site.entries.empty() && (!best || length(site.at - from) < length(*best - from))) best = site.at;
    return best;
}

void WorldSim::returnToTrial(Actor& a) {
    const Vec2 at = findSpawn(trial_.at.x + 1.5f * float(a.slot % 3), trial_.at.y + 1.5f * float(a.slot / 3));
    a.anim.pos = {at.x, floorAt(at), at.y};
    a.anim.airborne = a.anim.diving = a.anim.boosting = false;
    a.anim.vertVel = 0;
    a.steamBoosting = false;
}

std::vector<int> WorldSim::hordeKinds(bool elite) const {
    std::vector<int> kinds;
    for (int i = 0; i < int(enemies_->enemies.size()); ++i) {
        const EnemyDef& def = enemies_->enemies[size_t(i)];
        const bool wanted = trial_.rules.faction < 0 || def.faction == trial_.rules.faction;
        if (wanted && (elite ? def.rank == EnemyRank::Elite : !def.towering())) kinds.push_back(i);
    }
    return kinds;
}

int WorldSim::callHorde() {
    if (!trial_.active) return 0;
    ++trial_.wave;
    const float growth = trial_.rules.waves ? std::min(1.0f + GROWTH_PER_WAVE * float(trial_.wave - 1), LARGEST_GROWTH) : 1.0f;
    const int bodies = int(std::lround(float(HORDE_SIZES[size_t(trial_.rules.size)]) * growth));
    const std::vector<int> many = hordeKinds(false), elites = hordeKinds(true);
    if (many.empty()) return 0;
    for (int i = 0; i < bodies; ++i) {
        const bool elite = i % BODIES_PER_ELITE == BODIES_PER_ELITE - 1 && !elites.empty();
        const std::vector<int>& kinds = elite ? elites : many;
        trial_.reserves.push_back({kinds[size_t(rng_.range(0.0, double(kinds.size()) - 0.001))], elite ? 1.0f : LESSER_MASS});
    }
    if (trial_.rules.waves && trial_.wave % WAVES_PER_BOSS == 0)
        for (int i = 0; i < int(enemies_->enemies.size()); ++i)
            if (const EnemyDef& def = enemies_->enemies[size_t(i)]; def.rank == EnemyRank::Boss && (trial_.rules.faction < 0 ? def.faction == trial_.wave / WAVES_PER_BOSS % int(enemies_->factions.size()) : def.faction == trial_.rules.faction)) {
                trial_.reserves.push_back({i, 1.0f});
                break;
            }
    return bodies;
}

std::optional<Vec2> WorldSim::arrivalNear(Vec2 hero) {
    const float floor = actors_[0].anim.pos.y;
    for (int tries = 0; tries < ARRIVAL_TRIES; ++tries) {
        const float angle = float(rng_.range(0, 2 * PI)), distance = float(rng_.range(double(NEAREST_ARRIVAL), double(FARTHEST_ARRIVAL)));
        const Vec2 at = findSpawn(hero.x + std::sin(angle) * distance, hero.y + std::cos(angle) * distance);
        if (actors_[0].anim.airborne || std::abs(floorAt(at) - floor) < STEEPEST_ARRIVAL) return at;
    }
    return std::nullopt;
}

void WorldSim::sendHorde(Vec2 hero) {
    const int room = std::min({MOST_IN_TRIAL - trial_.alive, ARRIVALS_PER_STEP, int(trial_.reserves.size())});
    for (int i = 0; i < room; ++i) {
        const std::optional<Vec2> at = arrivalNear(hero);
        if (!at) return;
        const RaidReserve next = trial_.reserves.back();
        Actor* fresh = find(spawnEnemy(next.enemy, *at));
        trial_.reserves.pop_back();
        if (!fresh) continue;
        fresh->enemy.mass = next.mass;
        fresh->hp = fresh->maxHp *= fresh->enemy.health();
        restoreEnemy(*fresh);
        fresh->enemy.trial = true;
        emerge(*fresh);
        fresh->threat.add(actors_[0].id, 1.0f);
        ++trial_.alive;
    }
}

/** Keeps a body of the horde in the fight: it never goes home, and one that got lost comes back out of the ground nearby. */
void WorldSim::driveOn(Actor& foe, Vec2 hero) {
    foe.home = flat(foe.anim.pos);
    foe.evadeTime = 0;
    if (foe.threat.empty()) foe.threat.add(actors_[0].id, 1.0f);
    if (length(flat(foe.anim.pos) - hero) < LOST_DISTANCE && foe.stuckTime < STUCK_SECONDS) return;
    foe.stuckTime = 0;
    foe.closest = LOST_DISTANCE;
    if (const std::optional<Vec2> at = arrivalNear(hero)) {
        foe.anim.pos = {at->x, floorAt(*at), at->y};
        foe.enemy.footing = foe.anim.pos;
        cancelEnemyAbility(foe);
        emerge(foe);
    }
}

void WorldSim::updateTrial(float dt) {
    if (!trial_.active) return;
    Actor& hero = actors_[0];
    float dealt = 0;
    for (const CombatEvent& e : events_) {
        const Actor* by = e.type == CombatEvent::Hit || e.type == CombatEvent::Kill || e.type == CombatEvent::ZoneTick ? find(e.attacker) : nullptr;
        const Actor* struck = by && partyMember(*by) ? find(e.target) : nullptr;
        if (struck && struck->enemy.trial && e.type != CombatEvent::ZoneTick) dealt += e.damage;
    }
    trial_.damage += dealt;
    trial_.rate += (dealt - trial_.rate * dt) / RATE_SECONDS;
    if (!hero.alive()) return;
    const Vec2 at = flat(hero.anim.pos);
    trial_.alive = 0;
    for (Actor& a : actors_) {
        if (!a.enemy.trial || !a.alive()) continue;
        ++trial_.alive;
        if (a.enemy.mode != EnemyMode::Emerging) driveOn(a, at);
    }
    sendHorde(at);
    if (trial_.left() > 0) trial_.time += dt, trial_.rest = REST_BETWEEN_WAVES;
    else if (trial_.rules.waves && (trial_.rest -= dt) <= 0) callHorde();
}

}  // namespace game
