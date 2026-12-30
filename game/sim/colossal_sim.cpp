#include <algorithm>
#include <cmath>

#include "engine/render/ground_lane.hpp"
#include "game/content/maps.hpp"
#include "game/sim/world_sim.hpp"

namespace game {
using namespace mm;

namespace {
constexpr float PART_IN_REACH = 40.0f;
constexpr float RECOVERY_SECONDS = 3.0f, SHIELDS_BACK = 2.4f;
constexpr float WATCH_RANGE = 26.0f, SCALING_MARGIN = 20.0f, CLOSER_BY = 5.0f;
constexpr float FAREWELL_SECONDS = 7.0f;
constexpr float REHEARSAL_PAUSE = 600.0f;
constexpr float REFORM_PAUSE = 3.0f, FIRST_PAUSE = 2.0f, PAUSE_AFTER_MOVE = 2.4f, HINDERED_PACE = 0.45f, TRIAL_PACE = 0.6f, HINDERED_SECONDS = 9.0f;
constexpr float DEVICE_REACH = 3.2f, SHARD_REACH = 1.9f, SHARD_SCATTER = 3.2f;
constexpr float SHARD_BITE = 0.004f;
constexpr float COLOSSAL_TICK = 0.5f, ZONE_ARMING = 1.6f, RING_GAP = 0.75f, RAIN_GAP = 0.3f, ECHO_GAP = 1.4f, BESIDE_BODY = 0.55f;
constexpr float PART_SCALE = 1.35f;
constexpr float MOVE_NAME_SECONDS = 2.6f;
constexpr float STRUCTURE_AIM_CHANCE = 0.45f, FOOTPRINT_STEP = 4.0f, SHOCK_REACH = 1.6f;
constexpr float BODY_POINTS = 220.0f, PART_POINTS = 14.0f, DEVICE_POINTS = 12.0f, SHARD_POINTS = 3.0f, PRESENCE_POINTS = 1.0f, PRESENCE_GAP = 10.0f;
constexpr float CREDIT_RANGE = 90.0f;
constexpr float MIGHT_SHARE = 0.5f;
constexpr float SUMMON_RING = 8.0f, SUMMON_FAN = 2.6f, FIRST_RING = 1.6f;
constexpr float SHARD_ERRAND = 14.0f, FLOOR_REACHED = 1e-3f;
constexpr float ROUTE_PRESSURE = 0.6f;
constexpr float HOUSE_GRAZE = 2.5f, RAZE_DEBRIS_DELAY = 0.45f, WIDEST_RAZE = 10.0f;

Vec2 flat(Vec3 p) { return {p.x, p.z}; }
Vec2 heading(float yaw) { return {std::sin(yaw), std::cos(yaw)}; }
float yawTo(Vec2 from, Vec2 to) { return std::atan2(to.x - from.x, to.y - from.y); }

bool holdsShield(const ColossalPartDef& p) { return p.role == PartRole::Shield; }

bool onTheMove(ColossalPattern p) { return p != ColossalPattern::Rings && p != ColossalPattern::Beams && p != ColossalPattern::Stomp && p != ColossalPattern::Lanes && p != ColossalPattern::Wheel; }

bool sweeps(const Telegraph& t, const StructureDef& s) {
    const Vec2 half = s.house() ? s.half : Vec2{s.reach, s.reach}, along{std::sin(s.yaw), std::cos(s.yaw)}, across{along.y, -along.x};
    const int wide = 1 + int(std::ceil(2 * half.x / FOOTPRINT_STEP)), deep = 1 + int(std::ceil(2 * half.y / FOOTPRINT_STEP));
    for (int i = 0; i <= wide; ++i)
        for (int k = 0; k <= deep; ++k)
            if (t.contains(s.at + across * (half.x * (2 * float(i) / float(wide) - 1)) + along * (half.y * (2 * float(k) / float(deep) - 1)))) return true;
    return false;
}

bool struck(const StructureDef& s, const Telegraph& t) {
    if (t.shape == Telegraph::Cone || t.shape == Telegraph::Lane) return sweeps(t, s);
    if (s.house()) return s.distanceToHouse(t.center) < std::max(0.5f, t.radius - HOUSE_GRAZE) && (t.shape != Telegraph::Ring || length(s.at - t.center) > t.inner);
    const float distance = length(s.at - t.center);
    return distance < t.radius + s.reach && (t.shape != Telegraph::Ring || distance > t.inner - s.reach);
}
}

Telegraph wakeBeyond(const ColossalAttackDef& attack, Vec2 titan, Vec2 hit, float hitRadius) {
    Telegraph wake;
    wake.radius = 0;
    const float away = length(hit - titan);
    if (attack.wake <= 0 || away < 1.0f || away + hitRadius >= attack.reach) return wake;
    wake.shape = Telegraph::Lane;
    wake.center = titan, wake.yaw = yawTo(titan, hit);
    wake.inner = away, wake.radius = attack.reach, wake.width = attack.wake;
    wake.destruction = attack.destruction;
    return wake;
}

void WorldSim::setDistricts(DistrictWorld* world) {
    districts_ = world;
    colossus_ = {};
    seenPhase_ = DistrictPhase::Count;
}

std::vector<Vec2> WorldSim::heroesNear(Vec2 at, float range) const {
    std::vector<Vec2> out;
    for (const Actor& a : actors_)
        if (partyMember(a) && a.alive() && length(flat(a.anim.pos) - at) < range) out.push_back(flat(a.anim.pos));
    return out;
}

void WorldSim::creditHeroes(ContributionKind kind, float points, float range) {
    const Vec2 centre = colossusFights() ? colossus_.at : district() ? district()->heart : Vec2{};
    for (const Actor& a : actors_)
        if (partyMember(a) && !a.bot && length(flat(a.anim.pos) - centre) < range) districts_->credit(map_->id, a.name, kind, points);
}

void WorldSim::nameMove(const std::string& name) {
    colossus_.moveName = name;
    colossus_.moveTime = MOVE_NAME_SECONDS;
}

int WorldSim::errandRunner(Vec2 at) const {
    int runner = 0;
    float best = 1e9f;
    for (const Actor& a : actors_) {
        if (!partyMember(a) || !a.alive() || classDef(a.cls).role == PartyRole::Tank) continue;
        const float d = length(flat(a.anim.pos) - at);
        if (d < best) best = d, runner = a.id;
    }
    return runner;
}

Actor* WorldSim::colossalPrey(const Actor& a) {
    const DistrictDef* def = district();
    if (!def || !colossusFights() || colossus_.rising > 0) return nullptr;
    if (length(colossus_.at - flat(actors_[0].anim.pos)) > def->colossus.arena + WATCH_RANGE) return nullptr;
    if (colossusOnTrial()) return nullptr;
    const bool open = colossusOpen();
    Actor* prey = nullptr;
    float best = 1e9f;
    for (const ColossalFoot& foot : colossus_.feet) {
        Actor* leg = !open || !foot.planted() ? nullptr : find(foot.actor);
        const float d = length(foot.at - flat(a.anim.pos));
        if (leg && d < best) best = d, prey = leg;
    }
    if (prey) return prey;
    if (colossusMarches()) best = PART_IN_REACH;
    for (size_t i = 0; i < colossus_.parts.size(); ++i) {
        const PartRole role = def->colossus.parts[i].role;
        Actor* part = colossus_.parts[i] ? find(colossus_.parts[i]) : nullptr;
        if (!part || !part->alive() || role != (colossusGuarded() ? PartRole::Shield : PartRole::Mender)) continue;
        const float d = length(flat(part->anim.pos) - flat(a.anim.pos));
        if (d < best) best = d, prey = part;
    }
    return prey;
}

bool WorldSim::colossalErrand(Actor& a, Intent& in) {
    const DistrictDef* def = district();
    if (!def || !colossusFights() || colossusMarches() || colossusOnTrial()) return false;
    auto walkTo = [&](Vec2 goal) {
        in.move = botMove(a, goal, 0.8f);
        in.sprint = true;
        return true;
    };
    const EncounterStatus& e = districts_->status(def->map).encounter;
    if (colossus_.channel > 0) {
        int device = -1;
        float best = 1e9f;
        for (size_t i = 0; i < def->colossus.parts.size(); ++i) {
            const ColossalPartDef& p = def->colossus.parts[i];
            const float d = length(colossalPartAt(i) - flat(actors_[0].anim.pos));
            if (p.role == PartRole::Device && e.parts[i].health > 0 && d < best) best = d, device = int(i);
        }
        if (device >= 0 && errandRunner(colossalPartAt(size_t(device))) == a.id) {
            in.interact = nearbyDevice(a.anim.pos) >= 0;
            return walkTo(colossalPartAt(size_t(device)));
        }
    }
    for (const Vec2 shard : colossus_.shards)
        if (length(shard - flat(a.anim.pos)) < SHARD_ERRAND && errandRunner(shard) == a.id) return walkTo(shard);
    return false;
}

void WorldSim::noticePhase() {
    const DistrictStatus& s = districts_->status(map_->id);
    if (s.phase == seenPhase_) return;
    const bool firstLook = seenPhase_ == DistrictPhase::Count;
    seenPhase_ = s.phase;
    if (s.phase == DistrictPhase::Encounter && !firstLook) yieldToColossus();
    const DistrictPhaseDef& phase = district()->phase(s.phase);
    enemyGroupsTarget = int(std::lround(float(map_->info().hostileGroups) * phase.hostility));
    if (firstLook && s.phase == DistrictPhase::Normal) return;
    if (s.phase == DistrictPhase::Aftermath && !firstLook) {
        const bool won = titanFell(s.outcome);
        announce(won ? district()->colossus.victory : district()->colossus.defeat);
        notices_.push_back({won ? RewardNotice::DistrictWon : RewardNotice::DistrictLost, district()->colossus.name, 0});
        aftermathText_ = phase.announce;
        aftermathDelay_ = FAREWELL_SECONDS;
        return;
    }
    announce(phase.announce);
}

void WorldSim::claimDistrictRewards() {
    for (const DistrictDef& d : districts_->catalog().districts) {
        const std::optional<RewardSummary> reward = districts_->claim(d.map, actors_[0].name);
        if (!reward) continue;
        districtReward_ = reward;
        if (reward->coins > 0) {
            progress_.coins += reward->coins;
            notices_.push_back({RewardNotice::Coins, d.colossus.name, reward->coins});
        }
        grantExperience(reward->xp);
        gainLegendary(ContributionRewardManager::rareFind(*reward, equipment_.state(), actors_[0].cls, rng_));
        gainLegendary(ContributionRewardManager::forEncounter(d.map, *reward, equipment_.state(), actors_[0].cls, rng_));
    }
}

void WorldSim::updateDistrict(float dt) {
    if (!district() || actors_.empty()) return;
    noticePhase();
    if (aftermathDelay_ > 0 && (aftermathDelay_ -= dt) <= 0) announce(aftermathText_);
    updateColossus(*district(), dt);
    claimDistrictRewards();
}

bool WorldSim::colossusGuarded() const {
    const DistrictDef* def = district();
    if (!def || !colossusFights()) return false;
    const EncounterStatus& e = districts_->status(map_->id).encounter;
    for (size_t i = 0; i < def->colossus.parts.size() && i < e.parts.size(); ++i)
        if (holdsShield(def->colossus.parts[i]) && e.parts[i].health > 0) return true;
    return false;
}

float WorldSim::colossalDamageTaken(const Actor& target) const {
    const DistrictDef* def = district();
    if (!def || !colossusFights() || colossus_.rising > 0 || colossusOnTrial()) return 0;
    if (target.colossal >= 0) return 1;
    if (colossusMarches()) return 0;
    return colossusOpen() ? def->colossus.exposed : def->colossus.guarded;
}

void WorldSim::creditColossalDamage(int attacker, const Actor& target, float amount) {
    const Actor* by = find(attacker);
    if (by && by->ally.active()) return;
    const float share = std::min(amount, target.hp) / std::max(1.0f, target.maxHp);
    const bool body = target.colossal < 0;
    if (body && colossus_.channel > 0) colossus_.channelDamage += share;
    if (!by || !partyMember(*by)) return;
    districts_->encounter(map_->id).joined = true;
    if (by->bot) return;
    districts_->credit(map_->id, by->name, ContributionKind::Damage, share * (body ? BODY_POINTS : PART_POINTS));
}

int WorldSim::spawnPart(const DistrictDef& def, int part) {
    const ColossalPartDef& p = def.colossus.parts[size_t(part)];
    if (p.role == PartRole::Device) return 0;
    Actor a;
    a.id = nextId_++;
    a.faction = Faction::Hostile;
    a.kind = EnemyKind::Brute;
    a.external = true;
    a.engaged = true;
    a.colossal = part;
    a.name = p.name;
    const Vec2 at = colossalPartAt(size_t(part));
    a.home = at;
    a.anim.pos = {at.x, floorAt(at), at.y};
    a.anim.scale = PART_SCALE;
    a.maxHp = p.health * districts_->influence(def.map, InfluenceOn::Parts) * std::pow(colossus_.might, MIGHT_SHARE);
    a.hp = a.maxHp * districts_->encounter(def.map).parts[size_t(part)].health;
    actors_.push_back(a);
    return a.id;
}

void WorldSim::summonColossus(const DistrictDef& def) {
    const ColossalDef& c = def.colossus;
    const EncounterStatus& e = districts_->status(def.map).encounter;
    colossus_ = {};
    RouteProgress route = e.route;
    const BossNavigationController controller(c.route, route);
    const bool awakens = route.visited.size() < 2 && !route.travelling();
    colossus_.at = controller.position();
    colossus_.yaw = controller.yaw();
    for (size_t i = 0; i < c.parts.size(); ++i) colossus_.partRoots.push_back({partGround(i)});
    colossus_.footing = floorAt(colossus_.at);
    colossus_.cooldown.assign(c.attacks.size(), 0.0f);
    colossus_.rising = awakens ? COLOSSAL_RISE_SECONDS : 0.0f;
    colossus_.bombardIn = colossus_.rising + c.bombardGap;
    colossus_.wakeIn = colossus_.rising + c.wakeGap;
    colossus_.pause = colossus_.rising + FIRST_PAUSE;
    colossus_.ritualIn = colossus_.rising + c.ritual.gap;
    Actor a;
    a.id = nextId_++;
    a.faction = Faction::Hostile;
    a.kind = EnemyKind::Boss;
    a.external = true;
    a.engaged = true;
    a.colossal = COLOSSAL_BODY;
    a.name = c.name;
    a.anim.scale = c.scale;
    a.anim.yaw = colossus_.yaw;
    if (const EnemyDef* look = enemies_ ? enemies_->enemy(c.enemy) : nullptr) a.anim.species = look->species;
    a.maxHp = a.hp = 1;
    actors_.push_back(a);
    colossus_.body = a.id;
    colossus_.heroes = -1;
    plantFeet(def);
    scaleColossus(def);
    for (size_t i = 0; i < c.parts.size(); ++i) colossus_.parts.push_back(e.parts[i].health > 0 ? spawnPart(def, int(i)) : 0);
}

void WorldSim::dismissColossus(bool defeated) {
    removeParts();
    for (const ColossalFoot& foot : colossus_.feet) removeActor(foot.actor);
    for (const int id : colossus_.summons) removeActor(id);
    colossus_.parts.clear();
    colossus_.summons.clear();
    colossus_.shards.clear();
    colossus_.channel = 0;
    const int body = colossus_.body;
    std::erase_if(telegraphs_, [body](const Telegraph& t) { return t.owner == body; });
    colossus_.farewell = defeated ? COLOSSAL_DEATH_SECONDS : FAREWELL_SECONDS;
    if (Actor* boss = find(body); boss && !defeated) boss->hp = std::max(boss->hp, 1.0f);
}

void WorldSim::scaleColossus(const DistrictDef& def) {
    const ColossalDef& c = def.colossus;
    const int heroes = std::max(1, int(heroesNear(colossus_.at, c.arena + SCALING_MARGIN).size()));
    Actor* boss = find(colossus_.body);
    if (!boss || heroes == colossus_.heroes) return;
    colossus_.heroes = heroes;
    colossus_.might = std::max(1.0f, heroMight(actors_[0]));
    const float share = districts_->status(def.map).encounter.health;
    boss->maxHp = c.health * districts_->influence(def.map, InfluenceOn::Health) * std::pow(colossus_.might, MIGHT_SHARE) * (1.0f + c.partyHealth * float(heroes - 1));
    boss->hp = boss->maxHp * share;
}

void WorldSim::partFell(const DistrictDef& def, int part) {
    const ColossalPartDef& p = def.colossus.parts[size_t(part)];
    EncounterStatus& e = districts_->encounter(def.map);
    e.parts[size_t(part)] = {0, p.reform};
    for (int k = 0; k < p.shards; ++k) {
        const Vec2 want = colossalPartAt(size_t(part)) + heading(2 * PI * float(k) / float(p.shards) + float(part)) * SHARD_SCATTER;
        colossus_.shards.push_back(findSpawn(want.x, want.y));
    }
    if (p.role == PartRole::Weapon) colossus_.hindered = HINDERED_SECONDS;
    if (colossus_.channel > 0) breakRitual(def);
    if (holdsShield(p) && !colossusGuarded())
        for (size_t i = 0; i < e.parts.size(); ++i)
            if (holdsShield(def.colossus.parts[i])) e.parts[i].reform = std::max(e.parts[i].reform, def.colossus.parts[i].reform);
}

void WorldSim::tendParts(const DistrictDef& def, float dt) {
    EncounterStatus& e = districts_->encounter(def.map);
    for (size_t i = 0; i < colossus_.parts.size(); ++i) {
        rootPart(i, dt);
        PartStatus& status = e.parts[i];
        if (Actor* a = colossus_.parts[i] ? find(colossus_.parts[i]) : nullptr) {
            const Vec2 at = colossalPartAt(i);
            a->anim.pos = {at.x, floorAt(at), at.y};
            a->regenDelay = 1;
            status.health = std::clamp(a->hp / a->maxHp, 0.0f, 1.0f);
            if (a->alive()) continue;
            removeActor(colossus_.parts[i]);
            colossus_.parts[i] = 0;
            partFell(def, int(i));
            continue;
        }
        if (status.reform <= 0) continue;
        status.reform = std::max(0.0f, status.reform - dt);
        if (status.reform > 0) continue;
        status.health = 1;
        colossus_.parts[i] = spawnPart(def, int(i));
    }
    float mending = 0;
    for (size_t i = 0; i < e.parts.size(); ++i)
        if (def.colossus.parts[i].role == PartRole::Mender && e.parts[i].health > 0) {
            const Actor* part = i < colossus_.parts.size() ? find(colossus_.parts[i]) : nullptr;
            mending += def.colossus.parts[i].mend * (part && part->enemy.dryTime > 0 ? 1.0f - part->enemy.dry : 1.0f);
        }
    Actor* boss = find(colossus_.body);
    if (boss && boss->alive() && mending > 0 && colossus_.stagger <= 0 && !colossusMarches() && !colossusOnTrial()) boss->hp = std::min(boss->maxHp, boss->hp + boss->maxHp * mending * dt);
}

void WorldSim::tendStage(const DistrictDef& def) {
    const ColossalDef& c = def.colossus;
    EncounterStatus& e = districts_->encounter(def.map);
    if (e.stage + 1 >= int(c.stages.size()) || e.health > c.stages[size_t(e.stage) + 1].below) return;
    ++e.stage;
    const ColossalStageDef& stage = c.stages[size_t(e.stage)];
    if (!stage.announce.empty()) announce(stage.announce);
    colossus_.pause = std::max(colossus_.pause, REFORM_PAUSE);
    if (!stage.reform) return;
    for (PartStatus& p : e.parts)
        if (p.health <= 0) p.reform = std::min(p.reform, REFORM_PAUSE);
}

void WorldSim::breakRitual(const DistrictDef& def) {
    if (colossus_.channel <= 0) return;
    colossus_.channel = 0;
    colossus_.stagger = def.colossus.ritual.stagger;
    colossus_.pause = std::max(colossus_.pause, def.colossus.ritual.stagger);
    announce(def.colossus.ritual.name + " unterbrochen!");
    if (const Actor* boss = find(colossus_.body)) events_.push_back({CombatEvent::Interrupt, actors_[0].id, boss->id, 0, boss->anim.pos + Vec3{0, 1.4f * boss->anim.scale, 0}});
}

void WorldSim::tendRitual(const DistrictDef& def, float dt) {
    const ColossalRitualDef& r = def.colossus.ritual;
    EncounterStatus& e = districts_->encounter(def.map);
    if (colossus_.channel > 0) {
        if (colossus_.channelDamage >= r.breakShare) {
            breakRitual(def);
            return;
        }
        colossus_.channel -= dt;
        if (colossus_.channel > 0) return;
        colossus_.channel = 0;
        const float most = districts_->atDestination(def.map) ? 1.0f : std::max(e.pressure, ROUTE_PRESSURE);
        e.pressure = std::min(most, e.pressure + r.pressure * districts_->influence(def.map, InfluenceOn::Pressure));
        if (Actor* boss = find(colossus_.body)) boss->hp = std::min(boss->maxHp, boss->hp + boss->maxHp * r.mend);
        if (r.destruction > 0) {
            Telegraph blast;
            blast.center = colossus_.at;
            blast.radius = def.colossus.arena;
            blast.destruction = r.destruction;
            strikeStructures(blast);
        }
        nameMove(r.name + " vollendet");
        return;
    }
    if (colossusMarches() || colossusOnTrial() || colossus_.stagger > 0 || (colossus_.ritualIn -= dt) > 0 || colossus_.pause > 0) return;
    colossus_.ritualIn = r.gap;
    colossus_.channel = r.seconds;
    colossus_.channelDamage = 0;
    colossus_.pause = r.seconds;
    playColossal(SkillAnim::WardRaise, r.seconds);
    announce(r.name + "! Unterbrecht das Ritual!");
}

void WorldSim::tendShards(const DistrictDef& def) {
    EncounterStatus& e = districts_->encounter(def.map);
    std::erase_if(colossus_.shards, [&](Vec2 shard) {
        const Actor* finder = nearestPartyMember(shard);
        if (!finder || length(flat(finder->anim.pos) - shard) > SHARD_REACH) return false;
        e.pressure = std::max(0.0f, e.pressure - def.colossus.shardRelief);
        if (Actor* boss = find(colossus_.body)) boss->hp = std::max({1.0f, stationFloor(*boss), boss->hp - boss->maxHp * SHARD_BITE});
        if (!finder->bot) districts_->credit(def.map, finder->name, ContributionKind::Objective, SHARD_POINTS);
        return true;
    });
}

void WorldSim::playColossal(SkillAnim anim, float windup) {
    Actor* boss = find(colossus_.body);
    if (!boss) return;
    boss->anim.action = Action::Skill;
    boss->anim.actionTime = 0;
    boss->anim.skillAnim = anim;
    boss->enemy.rate = skillAnimTiming(anim).release / std::max(0.1f, windup);
}

Telegraph WorldSim::colossalTelegraph(const DistrictDef& def, const ColossalAttackDef& attack) const {
    Telegraph t;
    t.owner = colossus_.body;
    t.center = colossus_.at;
    t.radius = attack.radius;
    t.windup = attack.windup;
    t.amount = attack.damage * districts_->influence(def.map, InfluenceOn::Damage);
    t.slow = attack.slow;
    t.slowTime = attack.slowTime;
    t.knockback = attack.knockback;
    t.destruction = attack.destruction;
    t.animStarted = true;
    t.attack = int(&attack - def.colossus.attacks.data());
    return t;
}

Vec2 WorldSim::colossalAim(const DistrictDef& def, const ColossalAttackDef& attack, int index) {
    const Vec2 home = colossus_.at;
    const std::vector<Vec2> heroes = heroesNear(home, def.colossus.arena + SCALING_MARGIN);
    if (attack.destruction > 0 && rng_.chance(double(STRUCTURE_AIM_CHANCE))) {
        std::vector<Vec2> standing;
        const DistrictStatus& s = districts_->status(def.map);
        for (size_t i = 0; i < def.structures.size(); ++i)
            if (s.structures[i].integrity > 0 && length(def.structures[i].at - home) < attack.reach) standing.push_back(def.structures[i].at);
        if (!standing.empty()) return standing[size_t(rng_.intRange(0, int(standing.size()) - 1))];
    }
    const Vec2 base = heroes.empty() ? colossalField() : heroes[size_t(index + colossus_.lastAttack + 1) % heroes.size()];
    const float spread = index == 0 ? 0.6f : attack.spacing * float(1 + index / int(std::max<size_t>(1, heroes.size())));
    return base + heading(float(rng_.range(0, 2 * PI))) * float(rng_.range(0, double(spread)));
}

int WorldSim::houseToRaze(const DistrictDef& def, float reach) {
    std::vector<int> standing;
    const DistrictStatus& s = districts_->status(def.map);
    for (size_t i = 0; i < def.structures.size(); ++i)
        if (def.structures[i].house() && s.structures[i].integrity > 0 && def.structures[i].distanceToHouse(colossus_.at) < reach) standing.push_back(int(i));
    return standing.empty() ? -1 : standing[size_t(rng_.intRange(0, int(standing.size()) - 1))];
}

void WorldSim::raze(const DistrictDef& def, const ColossalAttackDef& a) {
    const int target = houseToRaze(def, a.reach);
    for (int k = 0; k < a.count; ++k) {
        Telegraph t = colossalTelegraph(def, a);
        t.windup += RAZE_DEBRIS_DELAY * float(k);
        if (target < 0) {
            t.center = colossalAim(def, a, k);
        } else {
            const StructureDef& house = def.structures[size_t(target)];
            const float around = k == 0 ? 0.0f : length(house.half) + float(rng_.range(0.2, 1.0)) * a.radius;
            t.center = house.at + heading(yawTo(house.at, colossalField()) + float(rng_.range(-1.1, 1.1))) * around;
            if (k == 0) t.radius = std::min(length(house.half), WIDEST_RAZE) + a.spacing;
        }
        if (k > 0) t.destruction = 0;
        telegraphs_.push_back(t);
    }
}

void WorldSim::colossalSummons(const DistrictDef& def, const ColossalAttackDef& attack) {
    const ColossalDef& c = def.colossus;
    std::erase_if(colossus_.summons, [&](int id) {
        const Actor* a = find(id);
        return !a || !a->alive();
    });
    const int most = int(std::lround(float(c.maxSummons) * districts_->influence(def.map, InfluenceOn::Summons)));
    for (const ColossalSummon& s : attack.summons)
        for (int k = 0; k < s.count && int(colossus_.summons.size()) < most; ++k) {
            const float fan = (float(colossus_.summons.size()) + 0.5f) / float(std::max(1, most)) - 0.5f;
            const Vec2 way = heading(yawTo(colossus_.at, colossalField()) + fan * SUMMON_FAN);
            const Vec2 want = colossus_.at + way * (SUMMON_RING + c.girth);
            const int id = spawnEnemy(s.enemy, findSpawn(want.x, want.y));
            Actor* fresh = find(id);
            if (!fresh) continue;
            emerge(*fresh);
            if (const Actor* hero = nearestPartyMember(want)) fresh->threat.add(hero->id, 1.0f);
            colossus_.summons.push_back(id);
        }
}

float WorldSim::towardsHeroes(const DistrictDef& def) const {
    const std::vector<Vec2> heroes = heroesNear(colossus_.at, def.colossus.arena + SCALING_MARGIN);
    return yawTo(colossus_.at, heroes.empty() ? colossalField() : heroes.front());
}

void WorldSim::spokes(const DistrictDef& def, const ColossalAttackDef& a) {
    const float first = towardsHeroes(def), step = 2 * PI / float(a.count);
    const bool wheel = a.pattern == ColossalPattern::Wheel;
    for (int round = 0; round < a.rounds; ++round)
        for (int k = 0; k < a.count; ++k) {
            Telegraph t = colossalTelegraph(def, a);
            t.shape = wheel ? Telegraph::Cone : Telegraph::Lane;
            t.radius = a.reach;
            t.inner = def.colossus.girth * BESIDE_BODY;
            t.halfAngle = 0.25f * step;
            t.width = a.radius;
            t.bend = k % 2 ? -a.bend : a.bend;
            t.yaw = first + step * (float(k) + 0.5f * float(round % 2));
            t.windup += ROUND_GAP * float(round);
            if (a.seconds > 0) {
                t.arming = t.windup;
                t.windup += a.seconds;
                t.tick = COLOSSAL_TICK;
                t.spin = a.speed;
            }
            telegraphs_.push_back(t);
        }
}

void WorldSim::beginColossalAttack(const DistrictDef& def, int attack) {
    const ColossalAttackDef& a = def.colossus.attacks[size_t(attack)];
    const Vec2 home = colossus_.at;
    colossus_.cooldown[size_t(attack)] = a.cooldown;
    colossus_.lastAttack = attack;
    playColossal(a.anim, a.windup);
    colossus_.strikeIn = colossus_.strikeOf = a.windup;
    nameMove(a.name);
    const size_t first = telegraphs_.size();
    const bool own = a.pattern == ColossalPattern::Summon || a.pattern == ColossalPattern::Raze || a.pattern == ColossalPattern::Stomp ||
                     a.pattern == ColossalPattern::Lanes || a.pattern == ColossalPattern::Wheel;
    for (int k = 0; k < a.count && !own; ++k) {
        Telegraph t = colossalTelegraph(def, a);
        switch (a.pattern) {
            case ColossalPattern::Slam:
                t.center = colossalAim(def, a, k);
                t.windup += SLAM_GAP * float(k);
                break;
            case ColossalPattern::Rings:
                t.shape = Telegraph::Ring;
                t.inner = FIRST_RING + def.colossus.girth + float(k) * (a.radius + a.spacing);
                t.radius = t.inner + a.radius;
                t.windup += RING_GAP * float(k);
                break;
            case ColossalPattern::Zones:
                t.center = colossalAim(def, a, k);
                t.arming = ZONE_ARMING;
                t.windup = ZONE_ARMING + a.seconds;
                t.tick = COLOSSAL_TICK;
                t.drift = heading(float(rng_.range(0, 2 * PI))) * a.speed;
                break;
            case ColossalPattern::Beams:
                t.shape = Telegraph::Cone;
                t.radius = a.reach;
                t.halfAngle = std::atan2(a.radius, a.reach);
                t.radius = a.reach * (k % 2 ? 1.0f - a.uneven : 1.0f);
                t.yaw = a.swing > 0 ? towardsHeroes(def) - 0.5f * a.swing : colossus_.yaw + 2 * PI * float(k) / float(a.count) + time_;
                t.swing = a.swing;
                t.spin = a.speed;
                t.arming = a.windup;
                t.windup = a.windup + a.seconds;
                t.tick = COLOSSAL_TICK;
                break;
            case ColossalPattern::Rain:
                t.center = k % 2 == 0 ? colossalAim(def, a, k / 2) : home + heading(float(rng_.range(0, 2 * PI))) * (float(rng_.range(0.35, 1.0)) * a.reach);
                t.windup += RAIN_GAP * float(k);
                if (!a.summons.empty() && int(colossus_.summons.size()) < def.colossus.maxSummons) t.summon = a.summons[size_t(k) % a.summons.size()].enemy;
                break;
            case ColossalPattern::Quake:
                t.center = k == 0 ? colossalAim(def, a, 0) : telegraphs_.back().center;
                if (k == 0) break;
                t.shape = Telegraph::Ring;
                t.inner = telegraphs_.back().radius;
                t.radius = t.inner + a.spacing;
                t.windup += RING_GAP * float(k);
                break;
            case ColossalPattern::Lanes:
            case ColossalPattern::Wheel:
            case ColossalPattern::Raze:
            case ColossalPattern::Stomp:
            case ColossalPattern::Summon: break;
        }
        telegraphs_.push_back(t);
    }
    if (a.pattern == ColossalPattern::Summon) colossalSummons(def, a);
    if (a.pattern == ColossalPattern::Raze) raze(def, a);
    if (a.pattern == ColossalPattern::Stomp) stomp(def, a);
    if (a.pattern == ColossalPattern::Lanes || a.pattern == ColossalPattern::Wheel) spokes(def, a);
    const size_t fresh = telegraphs_.size();
    for (int echo = 1; echo <= a.echoes; ++echo)
        for (size_t i = first; i < fresh; ++i) {
            Telegraph again = telegraphs_[i];
            again.windup += ECHO_GAP * float(echo);
            again.echo = echo;
            again.destruction = 0;
            telegraphs_.push_back(again);
        }
    if (const Actor* boss = find(colossus_.body)) events_.push_back({CombatEvent::Telegraph, boss->id, 0, 0, boss->anim.pos});
}

void WorldSim::rehearseColossalAttack(int attack) {
    const DistrictDef* def = district();
    if (!def || !colossusFights() || colossus_.rising > 0) return;
    beginColossalAttack(*def, attack);
    colossus_.pause = REHEARSAL_PAUSE;
}

void WorldSim::chooseColossalAttack(const DistrictDef& def, float dt) {
    const ColossalDef& c = def.colossus;
    const EncounterStatus& e = districts_->status(def.map).encounter;
    const ColossalStageDef& stage = c.stages[size_t(e.stage)];
    const float pace = dt * stage.tempo * (colossus_.hindered > 0 ? HINDERED_PACE : 1.0f) * (colossusOnTrial() ? TRIAL_PACE : 1.0f);
    for (float& left : colossus_.cooldown) left = std::max(0.0f, left - pace);
    colossus_.pause = std::max(0.0f, colossus_.pause - pace);
    if (colossus_.pause > 0 || colossus_.stagger > 0 || colossus_.channel > 0) return;
    const bool ritualDue = colossus_.ritualIn <= 0 && !colossusMarches() && !colossusOnTrial();
    if (ritualDue) return;
    std::vector<int> ready;
    std::vector<int> known = stage.attacks;
    const bool marches = colossusMarches();
    if (const BossRouteNode& node = c.route.nodes[size_t(std::max(0, e.route.node()))]; !marches) known.insert(known.end(), node.attacks.begin(), node.attacks.end());
    for (const int k : known) {
        const int part = c.attacks[size_t(k)].part;
        if (marches && !onTheMove(c.attacks[size_t(k)].pattern)) continue;
        const bool armed = part < 0 || e.parts[size_t(part)].health > 0;
        if (armed && colossus_.cooldown[size_t(k)] <= 0) ready.push_back(k);
    }
    if (ready.size() > 1) std::erase(ready, colossus_.lastAttack);
    if (ready.empty()) return;
    const int attack = ready[size_t(rng_.intRange(0, int(ready.size()) - 1))];
    beginColossalAttack(def, attack);
    colossus_.pause = c.attacks[size_t(attack)].windup + PAUSE_AFTER_MOVE + fightRules_.titanRest;
}

bool WorldSim::heroesAtColossus(const DistrictDef& def) const {
    const float range = def.colossus.arena + WATCH_RANGE;
    return !heroesNear(colossus_.at, range).empty() || (colossusMarches() && !heroesNear(colossalStop().field, range).empty());
}

void WorldSim::watchForDesertion(const DistrictDef& def, bool heroesHere) {
    EncounterStatus& e = districts_->encounter(def.map);
    const bool returning = std::any_of(actors_.begin(), actors_.end(), [&](const Actor& a) { return partyMember(a) && a.alive() && a.anim.diving; });
    float distance = 1e9f, carriedByColossus = 0;
    for (const Actor& a : actors_) {
        if (!partyMember(a) || !a.alive()) continue;
        const float away = length(flat(a.anim.pos) - colossus_.at);
        if (away >= distance) continue;
        distance = away;
        carriedByColossus = away - length(flat(a.anim.pos) - colossus_.watchedAt);
    }
    colossus_.nearest += carriedByColossus;
    colossus_.watchedAt = colossus_.at;
    const bool closingIn = distance < colossus_.nearest - CLOSER_BY;
    if (heroesHere || returning) colossus_.nearest = 1e9f;
    else if (closingIn) colossus_.nearest = distance;
    if (heroesHere || returning || closingIn) e.deserted = 0;
    if (e.forsaken() && !colossus_.forsaken) announce("Kehrt zu " + def.colossus.name + " zurueck, sonst ist der Kampf verloren!");
    colossus_.forsaken = e.forsaken();
}

void WorldSim::updateColossus(const DistrictDef& def, float dt) {
    const MapId map = def.map;
    districts_->attend(map);
    const bool wanted = districts_->status(map).encounter.active;
    if (wanted && (!colossus_.body || colossus_.farewell > 0)) {
        removeColossus();
        summonColossus(def);
    }
    if (!colossus_.body) return;
    if (!wanted && colossus_.farewell <= 0) dismissColossus(titanFell(districts_->status(map).outcome));
    standColossus(def, dt);
    keepOutsideColossus();
    colossus_.moveTime = std::max(0.0f, colossus_.moveTime - dt);
    if (colossus_.farewell > 0) {
        colossus_.farewell -= dt;
        if (colossus_.farewell > 0) return;
        removeColossus();
        return;
    }
    EncounterStatus& e = districts_->encounter(map);
    const bool goal = districts_->atDestination(map);
    if (goal) e.pressure = std::min(1.0f, e.pressure + def.colossus.pressurePerMinute * districts_->influence(map, InfluenceOn::Pressure) * dt / 60.0f);
    if (e.pressure >= 1 && goal) {
        districts_->concludeEncounter(map, EncounterOutcome::Lost);
        return;
    }
    bombard(def, dt);
    const bool heroesHere = heroesAtColossus(def);
    watchForDesertion(def, heroesHere);
    if (!heroesHere && !e.joined) {
        for (size_t i = 0; i < colossus_.partRoots.size(); ++i) rootPart(i, dt);
        return;
    }
    scaleColossus(def);
    colossus_.stagger = std::max(0.0f, colossus_.stagger - dt);
    colossus_.hindered = std::max(0.0f, colossus_.hindered - dt);
    colossus_.strikeIn = std::max(-10.0f, colossus_.strikeIn - dt);
    tendParts(def, dt);
    tendShards(def);
    tendRitual(def, dt);
    const Actor* boss = find(colossus_.body);
    e.health = boss ? std::clamp(boss->hp / boss->maxHp, 0.0f, 1.0f) : 0.0f;
    if ((colossus_.presence += dt) >= PRESENCE_GAP) {
        colossus_.presence = 0;
        creditHeroes(ContributionKind::Presence, PRESENCE_POINTS, CREDIT_RANGE);
    }
    if (e.health <= 0) {
        districts_->concludeEncounter(map, districts_->victoryHere(map));
        creditDefeat(def.colossus.enemy);
        return;
    }
    tendStage(def);
    tendTrial(def);
    tendOpening(def, dt);
    chooseColossalAttack(def, dt);
}

bool WorldSim::colossusOpen() const {
    if (!colossusFights() || colossus_.stagger <= 0 || colossusMarches() || colossusOnTrial()) return false;
    const EncounterStatus& e = districts_->status(map_->id).encounter;
    return e.floor <= 0 || e.health > e.floor + FLOOR_REACHED;
}

float WorldSim::stationFloor(const Actor& boss) const { return boss.maxHp * districts_->status(map_->id).encounter.floor; }

void WorldSim::openColossus(const DistrictDef& def) {
    colossus_.open = true;
    colossus_.stagger = def.colossus.openSeconds;
    colossus_.pause = std::max(colossus_.pause, def.colossus.openSeconds);
    const int body = colossus_.body;
    std::erase_if(telegraphs_, [body](const Telegraph& t) { return t.owner == body; });
    announce(def.colossus.name + " geht in die Knie: jetzt zuschlagen!");
}

void WorldSim::closeColossus(const DistrictDef& def) {
    colossus_.open = false;
    colossus_.stagger = 0;
    colossus_.recovering = RECOVERY_SECONDS;
    colossus_.pause = std::max(colossus_.pause, RECOVERY_SECONDS);
    EncounterStatus& e = districts_->encounter(def.map);
    for (size_t i = 0; i < e.parts.size(); ++i)
        if (holdsShield(def.colossus.parts[i]) && e.parts[i].health <= 0) e.parts[i].reform = SHIELDS_BACK;
}

void WorldSim::tendOpening(const DistrictDef& def, float dt) {
    if (colossusMarches() || colossus_.rising > 0 || colossusOnTrial()) return;
    const EncounterStatus& e = districts_->status(def.map).encounter;
    if (e.floor > 0 && e.health <= e.floor + FLOOR_REACHED) return breakAway(def);
    if (colossus_.open && colossus_.stagger <= 0) return closeColossus(def);
    colossus_.recovering = std::max(0.0f, colossus_.recovering - dt);
    if (colossus_.stagger <= 0 && colossus_.recovering <= 0 && !colossusGuarded()) openColossus(def);
}

void WorldSim::breakAway(const DistrictDef& def) {
    if (districts_->encounter(def.map).route.halt <= 0) return;
    colossus_.open = false;
    colossus_.stagger = 0;
    colossus_.channel = 0;
    colossus_.recovering = 0;
    districts_->encounter(def.map).route.halt = 0;
    if (const Actor* boss = find(colossus_.body)) events_.push_back({CombatEvent::Interrupt, actors_[0].id, boss->id, 0, boss->anim.pos + Vec3{0, 1.4f * boss->anim.scale, 0}});
}

void WorldSim::strikeGroundUnder(const Telegraph& t) {
    if (t.shape == Telegraph::Circle) return strikeGround(t.center, t.radius);
    if (t.shape == Telegraph::Ring) {
        const float middle = 0.5f * (t.radius + t.inner), half = std::max(1.0f, 0.5f * (t.radius - t.inner));
        const int spots = std::max(6, int(2 * PI * middle / (1.4f * half)));
        for (int k = 0; k < spots; ++k) strikeGround(t.center + heading(2 * PI * float(k) / float(spots)) * middle, half);
        return;
    }
    const Vec2 way = heading(t.yaw), aside{way.y, -way.x};
    for (float along = std::max(t.inner, 2.0f); along < t.radius;) {
        const float half = t.shape == Telegraph::Lane ? t.width : std::max(1.5f, std::sin(std::min(t.halfAngle, 0.5f * PI)) * along);
        const float sway = t.shape == Telegraph::Lane ? laneSway(along, t.inner, t.bend) : 0.0f;
        strikeGround(t.center + way * along + aside * sway, half);
        along += half;
    }
}

void WorldSim::wreck(const DistrictDef& def, const Telegraph& t) {
    strikeGroundUnder(t);
    const float force = t.destruction * districts_->influence(def.map, InfluenceOn::Destruction);
    for (size_t i = 0; i < def.structures.size(); ++i)
        if (struck(def.structures[i], t)) districts_->strike(def.map, int(i), force);
}

void WorldSim::strikeStructures(const Telegraph& t) {
    const DistrictDef* def = district();
    if (!def) return;
    const ColossalAttackDef* attack = t.attack >= 0 && t.shape == Telegraph::Circle && t.tick <= 0 ? &def->colossus.attacks[size_t(t.attack)] : nullptr;
    if (!attack || attack->wake <= 0) return wreck(*def, t);
    Telegraph shock = t;
    shock.radius *= SHOCK_REACH;
    wreck(*def, shock);
    const Telegraph wake = wakeBeyond(*attack, colossus_.at, t.center, t.radius);
    if (wake.radius > 0) wreck(*def, wake);
}

int WorldSim::nearbyDevice(Vec3 at) const {
    const DistrictDef* def = district();
    if (!def || !colossusFights() || colossusMarches() || colossusOnTrial()) return -1;
    const EncounterStatus& e = districts_->status(def->map).encounter;
    for (size_t i = 0; i < def->colossus.parts.size() && i < e.parts.size(); ++i) {
        const ColossalPartDef& p = def->colossus.parts[i];
        if (p.role == PartRole::Device && e.parts[i].health > 0 && length(flat(at) - colossalPartAt(i)) < DEVICE_REACH) return int(i);
    }
    return -1;
}

bool WorldSim::useDevice(const Actor& a) {
    const int part = a.alive() ? nearbyDevice(a.anim.pos) : -1;
    if (part < 0) return false;
    const DistrictDef& def = *district();
    EncounterStatus& e = districts_->encounter(def.map);
    e.parts[size_t(part)] = {0, def.colossus.parts[size_t(part)].reform};
    e.pressure = std::max(0.0f, e.pressure - def.colossus.deviceRelief);
    if (colossus_.channel > 0) breakRitual(def);
    else colossus_.hindered = HINDERED_SECONDS;
    if (!a.bot) districts_->credit(def.map, a.name, ContributionKind::Objective, DEVICE_POINTS);
    return true;
}

}
