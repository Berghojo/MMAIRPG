#include <algorithm>
#include <cmath>

#include "game/content/maps.hpp"
#include "game/sim/world_sim.hpp"

namespace game {
using namespace mm;

namespace {
constexpr float PROBE_STEP = 1.0f;
constexpr float PROBE_RISE = 0.55f;
constexpr float PROBE_BODY = 0.65f;
constexpr float PROBE_HEIGHT = 1.8f;
constexpr float DRY_MARGIN = 0.25f;
constexpr float PROBE_SHOVE = 0.12f;
constexpr float BOUNDS_MARGIN = 12.0f;
constexpr float LIFT_CALM = 40.0f;
constexpr float LEG_REACH = 42.0f;
constexpr float SHORTEST_LEG = 7.0f;
constexpr int LEG_CANDIDATES = 9;
constexpr float PAUSE_CHANCE = 0.35f;
constexpr float BRIEF_PAUSE = 0.7f;
constexpr float TRAIL_STEP = 0.5f;
constexpr size_t TRAIL_LENGTH = 40;
constexpr float RANK_SPACING = 1.9f;
constexpr float FILE_OFFSET = 0.75f;
constexpr float STRAGGLE_LIMIT = 5.0f;
constexpr float PATIENCE = 8.0f;
constexpr float MARCH_PACE = 0.95f;
constexpr float CATCH_UP_GAIN = 0.8f;
constexpr float SLOT_SLACK = 0.3f;
constexpr float LOST_MEMBER = 14.0f;
constexpr float UNSEEN_DISTANCE = 40.0f;
constexpr float SCOUT_INTERVAL = 0.1f;
constexpr int SCOUT_CANDIDATES = 3;
constexpr int SCOUT_LEGS = 24;
constexpr float SCOUT_RANGE = 150.0f;
constexpr int LEDGE_LEGS = 4;
constexpr float LEDGE_RADIUS = 42.0f;
constexpr float LEDGE_REACH = 24.0f;
constexpr float LEDGE_DROP = 2.0f;
constexpr float SETTLE_COVERED = 55.0f;
constexpr float SETTLE_OPEN = 95.0f;
constexpr float GROUP_SPACING = 40.0f;
constexpr float DISSOLVE_DISTANCE = 168.0f;
constexpr float REFILL_SECONDS = 12.0f;
constexpr float QUEST_FAVOUR = 6.0f;
constexpr float AMBUSH_SPREAD = 4.5f;
constexpr float EYE_HEIGHT = 1.6f;

Vec2 flat(Vec3 p) { return {p.x, p.z}; }
Vec2 heading(float angle) { return {std::sin(angle), std::cos(angle)}; }

const Vec3& trailPoint(const std::vector<Vec3>& trail, float behind) {
    const size_t back = size_t(behind / TRAIL_STEP);
    return trail[trail.size() - 1 - std::min(back, trail.size() - 1)];
}
}  // namespace

void WorldSim::clearEnemyGroups() {
    enemyGroups_.clear();
    pendingSpawns_.clear();
    scout_ = GroupScout{};
    if (!enemies_) return;
    groupReadyAt_.assign(enemies_->groups.size(), 0.0f);
    factionReadyAt_.assign(enemies_->factions.size(), 0.0f);
    groupWeights_.assign(enemies_->groups.size(), 0.0);
}

bool WorldSim::enemiesRoamHere() const {
    if (!enemies_ || !map_) return false;
    const std::string here = map_->info().key;
    return std::any_of(enemies_->factions.begin(), enemies_->factions.end(), [&](const EnemyFaction& f) { return f.groupsOn(here) > 0; });
}

float WorldSim::liftDistance(Vec2 at) const {
    float nearest = length(at - map_->spawn);
    for (const ElevatorSite& lift : map_->elevators) nearest = std::min(nearest, length(at - lift.pos));
    return nearest;
}

bool WorldSim::groundStep(Vec2 to, float& floor, float radius) const {
    if (!map_->inBounds(to.x, to.y, BOUNDS_MARGIN) || map_->city.buildingAt(to.x, to.y) >= 0) return false;
    float next = floor;
    if (authoredCol_ && !authoredCol_->empty()) {
        if (!authoredCol_->groundHeight(to.x, to.y, floor, PROBE_RISE, next)) return false;
        const Vec3 free = authoredCol_->resolveCapsule({to.x, next, to.y}, radius, PROBE_HEIGHT);
        if (length(flat(free) - to) > PROBE_SHOVE) return false;
    } else {
        next = ground_.height(to.x, to.y, floor);
        if (city_ && city_->blocked(to.x, to.y, radius)) return false;
    }
    if (std::abs(next - floor) > PROBE_RISE || map_->water.covers(to, next - DRY_MARGIN)) return false;
    floor = next;
    return true;
}

float WorldSim::clearStretch(Vec2 from, float& floor, Vec2 direction, float reach, bool avoidLifts) const {
    float clear = 0;
    while (clear + PROBE_STEP <= reach) {
        const Vec2 next = from + direction * (clear + PROBE_STEP);
        if (avoidLifts && liftDistance(next) < std::min(LIFT_CALM, liftDistance(from))) break;
        if (!groundStep(next, floor, PROBE_BODY)) break;
        clear += PROBE_STEP;
    }
    return clear;
}

const EnemyGroup* WorldSim::groupOf(const Actor& a) const {
    if (a.enemy.group == 0) return nullptr;
    for (const EnemyGroup& g : enemyGroups_)
        if (g.id == a.enemy.group) return &g;
    return nullptr;
}

void WorldSim::gatherGroupStrength(EnemyGroup& g) {
    std::erase_if(g.members, [&](int id) {
        const Actor* a = find(id);
        return !a || !a->alive();
    });
    for (size_t k = 0; k < g.members.size(); ++k) find(g.members[k])->enemy.rank = int(k);
}

void WorldSim::placeMembers(EnemyGroup& g) {
    const bool files = g.members.size() > 2;
    for (int id : g.members) {
        Actor& a = *find(id);
        const int row = files ? (a.enemy.rank + 1) / 2 : a.enemy.rank;
        const float side = !files || a.enemy.rank == 0 ? 0.0f : a.enemy.rank % 2 ? -FILE_OFFSET : FILE_OFFSET;
        const Vec3& spot = trailPoint(g.trail, float(row) * RANK_SPACING * g.width);
        const Vec2 beside = flat(spot) + Vec2{g.heading.y, -g.heading.x} * (side * g.width);
        float floor = spot.y;
        a.home = groundStep(beside, floor, PROBE_BODY) ? beside : flat(spot);
        a.enemy.homeFloor = spot.y;
        a.enemy.homeYaw = std::atan2(g.heading.x, g.heading.y);
    }
}

void WorldSim::planLeg(EnemyGroup& g) {
    if (g.probes >= LEG_CANDIDATES) {
        g.probes = 0;
        g.marching = g.bestScore > 0;
        if (g.marching) g.heading = normalize(g.goal - g.at);
        g.bestScore = 0;
        return;
    }
    ++g.probes;
    const Vec2 direction = heading(float(rng_.range(0, 2 * PI)));
    float floor = g.floor;
    const float stretch = clearStretch(g.at, floor, direction, float(rng_.range(0.5, 1.0)) * LEG_REACH, true);
    if (stretch < SHORTEST_LEG) return;
    const Vec2 end = g.at + direction * stretch;
    const RoamingGroup& def = enemies_->groups[size_t(g.def)];
    float score = stretch * (0.55f + 0.45f * dot(direction, g.heading)) * float(rng_.range(0.7, 1.3));
    if (liftDistance(end) < def.distance.min || liftDistance(end) > def.distance.max) score *= 0.1f;
    if (length(end - flat(actors_[0].anim.pos)) > SCOUT_RANGE) score *= 0.3f;
    if (score > g.bestScore) g.bestScore = score, g.goal = end;
}

void WorldSim::marchGroup(EnemyGroup& g, float dt) {
    bool busy = false;
    float straggle = 0;
    for (int id : g.members) {
        const Actor& a = *find(id);
        busy |= a.enemy.mode != EnemyMode::Calm || !a.threat.empty() || a.evadeTime > 0;
        straggle = std::max(straggle, length(a.home - flat(a.anim.pos)));
    }
    if (busy) return;
    if (!g.marching) {
        g.pause -= dt;
        if (g.pause <= 0 || g.probes > 0) planLeg(g);
        return;
    }
    g.held = straggle > STRAGGLE_LIMIT ? g.held + dt : 0.0f;
    if (g.held > 0 && g.held < PATIENCE) return;
    const float left = length(g.goal - g.at), stride = std::min(left, g.speed * dt);
    const Vec2 next = g.at + g.heading * stride;
    if (left < 0.1f || !groundStep(next, g.floor, 0.1f)) {
        g.marching = false;
        g.pause = rng_.chance(double(PAUSE_CHANCE)) ? float(rng_.range(3.0, 8.0)) : BRIEF_PAUSE;
        return;
    }
    g.at = next;
    if (length(g.at - flat(g.trail.back())) >= TRAIL_STEP) g.trail.push_back({g.at.x, g.floor, g.at.y});
    if (g.trail.size() > TRAIL_LENGTH) g.trail.erase(g.trail.begin());
    placeMembers(g);
}

void WorldSim::enemyFollowGroup(Actor& a, const EnemyDef& def, const EnemyGroup& g, float dt) {
    const Vec2 toSlot = a.home - flat(a.anim.pos);
    const float distance = length(toSlot);
    a.ai = Actor::Ai::Idle;
    if (distance > LOST_MEMBER && length(flat(a.anim.pos) - flat(actors_[0].anim.pos)) > UNSEEN_DISTANCE) {
        a.anim.pos = {a.home.x, a.enemy.homeFloor, a.home.y};
        return;
    }
    if (distance < SLOT_SLACK) {
        moveActor(a, g.marching ? g.heading : Vec2{0, 0}, g.speed * distance / SLOT_SLACK, dt, g.marching);
        return;
    }
    moveActor(a, steer(a, a.home), std::min(def.run, g.speed + (distance - SLOT_SLACK) * CATCH_UP_GAIN), dt, true);
}

void WorldSim::retireGroups() {
    const Vec2 hero = flat(actors_[0].anim.pos);
    for (EnemyGroup& g : enemyGroups_) {
        gatherGroupStrength(g);
        const RoamingGroup& def = enemies_->groups[size_t(g.def)];
        if (g.members.empty()) {
            groupReadyAt_[size_t(g.def)] = time_ + def.respawn;
            factionReadyAt_[size_t(def.faction)] = time_ + REFILL_SECONDS;
            continue;
        }
        if (length(g.at - hero) < DISSOLVE_DISTANCE) continue;
        for (int id : g.members) removeActor(id);
        g.members.clear();
    }
    std::erase_if(enemyGroups_, [](const EnemyGroup& g) { return g.members.empty(); });
}

bool WorldSim::wantedByQuest(int enemy) const {
    for (size_t q = 0; q < enemies_->quests.size(); ++q) {
        const QuestDef& quest = enemies_->quests[q];
        if (progress_.quests[q].state != QuestProgress::Active || (!quest.map.empty() && quest.map != map_->info().key)) continue;
        if (quest.killEnemy == enemy) return true;
        const int table = quest.collectItem >= 0 ? enemies_->enemy(enemy)->loot : -1;
        if (table < 0) continue;
        for (const LootDrop& drop : enemies_->loot[size_t(table)].drops)
            if (drop.item == quest.collectItem) return true;
    }
    return false;
}

const Actor* WorldSim::questQuarry(int quest) const {
    const QuestDef& def = enemies_->quests[size_t(quest)];
    const Actor* nearest = nullptr;
    float reach = 1e9f;
    for (const Actor& a : actors_) {
        if (!a.enemy.active() || !a.alive()) continue;
        const int table = enemyDef(a)->loot;
        bool wanted = a.enemy.def == def.killEnemy;
        if (def.collectItem >= 0 && table >= 0)
            for (const LootDrop& drop : enemies_->loot[size_t(table)].drops) wanted |= drop.item == def.collectItem;
        const float distance = length(a.anim.pos - actors_[0].anim.pos);
        if (wanted && distance < reach) nearest = &a, reach = distance;
    }
    return nearest;
}

int WorldSim::chooseGroup(Vec2 at) {
    const std::string here = map_->info().key;
    const float fromLift = liftDistance(at);
    double total = 0;
    for (size_t i = 0; i < enemies_->groups.size(); ++i) {
        const RoamingGroup& def = enemies_->groups[i];
        const EnemyFaction& faction = enemies_->factions[size_t(def.faction)];
        const auto ofFaction = std::count_if(enemyGroups_.begin(), enemyGroups_.end(), [&](const EnemyGroup& g) { return enemies_->groups[size_t(g.def)].faction == def.faction; });
        const auto alike = std::count_if(enemyGroups_.begin(), enemyGroups_.end(), [&](const EnemyGroup& g) { return g.def == int(i); });
        const bool open = ofFaction < faction.groupsOn(here) && alike < def.limit && time_ >= groupReadyAt_[i] && time_ >= factionReadyAt_[size_t(def.faction)] &&
                          fromLift >= def.distance.min && fromLift <= def.distance.max;
        const bool wanted = std::any_of(def.members.begin(), def.members.end(), [&](const GroupMember& m) { return wantedByQuest(m.enemy); });
        groupWeights_[i] = open ? double(def.weightOn(here) * (wanted ? QUEST_FAVOUR : 1.0f)) : 0.0;
        total += groupWeights_[i];
    }
    double pick = rng_.next() * total;
    for (size_t i = 0; i < groupWeights_.size(); ++i) {
        if (groupWeights_[i] > 0 && pick < groupWeights_[i]) return int(i);
        pick -= groupWeights_[i];
    }
    return -1;
}

void WorldSim::spawnRoamingGroup(int index, Vec2 at, float floor) {
    const RoamingGroup& def = enemies_->groups[size_t(index)];
    EnemyGroup g;
    g.id = nextGroup_++;
    g.def = index;
    g.at = g.goal = at;
    g.floor = floor;
    g.heading = scout_.heading;
    g.ambush = rng_.chance(double(def.ambush));
    g.trail = {{at.x, floor, at.y}};
    g.pause = BRIEF_PAUSE;
    g.speed = 1e9f;
    for (const GroupMember& m : def.members) {
        const EnemyDef& enemy = *enemies_->enemy(m.enemy);
        const int count = rng_.intRange(m.min, m.max);
        for (int k = 0; k < count; ++k) {
            Vec2 spot = at;
            float spotFloor = floor;
            const Vec2 aside = heading(float(rng_.range(0, 2 * PI)));
            const float room = clearStretch(at, spotFloor, aside, float(rng_.range(0.35, 1.0)) * AMBUSH_SPREAD + PROBE_STEP, false);
            spot = at + aside * room;
            const int id = spawnEnemy(m.enemy, spot, g.ambush && !enemy.towering(), spotFloor);
            Actor& a = *find(id);
            a.enemy.group = g.id;
            a.enemy.rank = int(g.members.size());
            g.members.push_back(id);
            g.speed = std::min(g.speed, enemy.walk * MARCH_PACE);
            g.width = std::max(g.width, enemy.scale);
        }
    }
    enemyGroups_.push_back(std::move(g));
}

bool WorldSim::settleGroup(Vec2 at, float floor) {
    const Vec3 hero = actors_[0].anim.pos;
    const float away = length(at - flat(hero));
    if (away < SETTLE_COVERED || liftDistance(at) < LIFT_CALM || keptClear(at)) return false;
    for (const EnemyGroup& g : enemyGroups_)
        if (length(g.at - at) < GROUP_SPACING) return false;
    if (away < SETTLE_OPEN) {
        const Vec3 eye = hero + Vec3{0, EYE_HEIGHT, 0}, seen = Vec3{at.x, floor + EYE_HEIGHT, at.y} - eye;
        float hit = 0;
        if (!authoredCol_ || !authoredCol_->raycast(eye, normalize(seen), length(seen) - 1.0f, hit)) return false;
    }
    const int chosen = chooseGroup(at);
    if (chosen < 0) return false;
    spawnRoamingGroup(chosen, at, floor);
    return true;
}

bool WorldSim::jumpOffLedge(Vec2& at, float& floor, Vec2 direction) const {
    if (!authoredCol_ || authoredCol_->empty()) return false;
    for (float reach = PROBE_STEP; reach <= LEDGE_REACH; reach += PROBE_STEP) {
        const Vec2 below = at + direction * reach;
        float landing = floor;
        if (!authoredCol_->groundHeight(below.x, below.y, floor, PROBE_RISE, landing) || landing > floor - LEDGE_DROP) continue;
        if (!groundStep(below, landing, PROBE_BODY)) continue;
        at = below;
        floor = landing;
        return true;
    }
    return false;
}

void WorldSim::scoutForGroup() {
    const Vec3 hero = actors_[0].anim.pos;
    if (!scout_.walking) scout_ = {flat(hero), heading(float(rng_.range(0, 2 * PI))), hero.y, 0, true};
    Vec2 best = scout_.at, course = scout_.heading;
    float bestFloor = scout_.floor, bestScore = 0;
    for (int k = 0; k < SCOUT_CANDIDATES; ++k) {
        const Vec2 direction = heading(float(rng_.range(0, 2 * PI)));
        float floor = scout_.floor;
        const float stretch = clearStretch(scout_.at, floor, direction, LEG_REACH, false);
        const Vec2 end = scout_.at + direction * stretch;
        const float score = stretch + length(end - flat(hero)) - length(scout_.at - flat(hero));
        if (stretch > PROBE_STEP && score > bestScore) best = end, bestFloor = floor, bestScore = score, course = direction;
    }
    scout_.at = best;
    scout_.floor = bestFloor;
    scout_.heading = course;
    if (scout_.legs >= LEDGE_LEGS && length(best - flat(hero)) < LEDGE_RADIUS) jumpOffLedge(scout_.at, scout_.floor, heading(float(rng_.range(0, 2 * PI))));
    const bool lost = ++scout_.legs > SCOUT_LEGS || length(scout_.at - flat(hero)) > SCOUT_RANGE;
    if (lost || settleGroup(scout_.at, scout_.floor)) scout_.walking = false;
}

void WorldSim::updateEnemyGroups(float dt) {
    if (!map_ || actors_.empty()) return;
    retireGroups();
    for (EnemyGroup& g : enemyGroups_) marchGroup(g, dt);
    scoutTimer_ -= dt;
    if (scoutTimer_ > 0) return;
    scoutTimer_ = SCOUT_INTERVAL;
    int wanted = 0;
    for (const EnemyFaction& f : enemies_->factions) wanted += f.groupsOn(map_->info().key);
    if (int(enemyGroups_.size()) < wanted) scoutForGroup();
}

}  // namespace game
