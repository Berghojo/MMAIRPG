#include <algorithm>
#include <cmath>

#include "game/sim/radiation.hpp"
#include "game/sim/raid_escape.hpp"
#include "game/sim/raid_view.hpp"
#include "game/sim/world_sim.hpp"

namespace game {
using namespace mm;

namespace {
constexpr float ENGAGE_MARGIN = 1.5f;
constexpr float INSIDE_MARGIN = 1.0f;
constexpr float STRAGGLER_PULL = 0.15f;
constexpr float STRAGGLER_SPACING = 1.2f;
constexpr float BANNER_SECONDS = RAID_BANNER_SECONDS;
constexpr float RADIATION_TICK = 1.0f;
constexpr float PURGE_REACH = 0.7f;
constexpr float PURGE_RADIUS = 4.0f;
constexpr float CLEANSE_START = 5.0f;
constexpr float CLEANSE_DONE = 0.8f;
constexpr float TANK_CLEANSE_START = 8.0f;
constexpr float CLEANSE_SEARCH = 35.0f;
constexpr float SHIELD_DETOUR = 6.0f;
constexpr float BOSS_REACH = 3.6f;
constexpr float PULL_HEALTH = 0.6f;
constexpr float BOSS_TARGET_RANGE = 80.0f;
constexpr float PHASE_TWO_HEALTH = 0.5f;
constexpr float ROTATION_PHASE_ONE = 6.0f;
constexpr float ROTATION_PHASE_TWO = 4.6f;
constexpr float RAID_BOSS_HEALTH[RAID_BOSSES] = {26000, 20000, 30000};
constexpr float RAID_BOSS_SCALE[RAID_BOSSES] = {1.8f, 1.7f, 1.9f};

constexpr float OVERLOAD_FIRST = 22.0f;
constexpr float OVERLOAD_EVERY = 40.0f;
constexpr float OVERLOAD_EVERY_PHASE_TWO = 30.0f;
constexpr float OVERLOAD_TIME = 14.0f;
constexpr float OVERLOAD_SHELTER_CALL = 5.0f;
constexpr float VALVE_HOLD_NEEDED = RAID_VALVE_HOLD_NEEDED;
constexpr float OVERLOAD_STUN = 8.0f;
constexpr float STUNNED_DAMAGE = 1.5f;
constexpr float DETONATION_HEALTH = 0.45f;
constexpr float DETONATION_RADIATION = 3.0f;

constexpr float ARMOUR_DAMAGE = 0.4f;
constexpr float VENTED_DAMAGE = 1.5f;
constexpr float VENT_TIME = 10.0f;
constexpr float RING_FIRST = 15.0f;
constexpr float RING_EVERY = 32.0f;
constexpr float RING_LIVE = 14.0f;
constexpr float RING_HOLD_NEEDED = RAID_RING_HOLD_NEEDED;
constexpr float RING_CREW_SPREAD = 1.4f;
constexpr float VOLLEY_FIRST = 12.0f;
constexpr float VOLLEY_EVERY = 14.0f;
constexpr float VOLLEY_EVERY_PHASE_TWO = 10.0f;
constexpr float VOLLEY_WINDUP = 3.5f;
constexpr float FALL_DAMAGE = 0.35f;
constexpr float FLOOR_INSET = 0.7f;

constexpr float COLLAPSE_FIRST = 10.0f;
constexpr float COLLAPSE_EVERY = 9.0f;
constexpr float COLLAPSE_EVERY_PHASE_TWO = 6.0f;
constexpr float COLLAPSE_WINDUP = 3.0f;
constexpr float OUTERMOST_SLACK = 1.0f;
constexpr int ECHO_WAVES = 2;
constexpr float ECHO_AT[ECHO_WAVES] = {0.75f, 0.4f};
constexpr int ECHOES_PER_WAVE = 3;
constexpr int ECHO_LOOK = 3;
constexpr float ECHO_TOUGHNESS = 4.0f;

constexpr float CREW_POST_SLACK = 1.5f;

const char* ENGAGE_BANNER[RAID_BOSSES] = {"DER KERNWAECHTER ERWACHT", "DIE DAMPFLADUNG BAUT DRUCK AUF", "DIE GEISTERMASCHINE ERWACHT"};
const char* PHASE_BANNER[RAID_BOSSES] = {"DER KERN GLUEHT AUF", "UEBERDRUCK! DIE SALVEN WERDEN DICHTER", "DER ZUSAMMENBRUCH BEGINNT"};
const char* DOWN_BANNER[RAID_BOSSES] = {"DER KERNWAECHTER IST GEFALLEN", "DIE DAMPFLADUNG IST ENTSCHAERFT", "DIE GEISTERMASCHINE SCHWEIGT"};

float angleDiff(float a, float b) { return std::remainder(b - a, 2 * PI); }
Vec2 flat(Vec3 p) { return {p.x, p.z}; }
uint64_t segmentBit(int segment) { return segment >= 0 && segment < RAID_MAX_SEGMENTS ? uint64_t(1) << segment : 0; }
bool segmentDown(uint64_t down, int segment) { return (down & segmentBit(segment)) != 0; }
Vec2 clampInto(const Rect& r, Vec2 p, float inset) {
    return {std::clamp(p.x, r.x0 + inset, std::max(r.x0 + inset, r.x1 - inset)), std::clamp(p.y, r.z0 + inset, std::max(r.z0 + inset, r.z1 - inset))};
}

void keepCrewAtPost(const Actor& a, Intent& in) {
    if (in.skill < 0 || in.skill >= SKILL_SLOTS) return;
    const SkillDef& sk = classDef(a.cls).skills[size_t(in.skill)];
    if (sk.motion.distance > CREW_POST_SLACK) in.skill = -1;
}
}  // namespace

void WorldSim::spawnRaidBosses() {
    for (size_t k = 0; k < dungeon_->bossSites.size() && k < size_t(RAID_BOSSES); ++k) {
        const BossSite& site = dungeon_->bossSites[k];
        spawnInstanceActor(EnemyKind::Boss, site.pos, -1);
        Actor& boss = actors_.back();
        boss.name = raidBossName(site.boss);
        boss.encounter = int(k);
        boss.maxHp = RAID_BOSS_HEALTH[k] * enemyHealthScale();
        boss.hp = boss.maxHp;
        boss.anim.scale = RAID_BOSS_SCALE[k];
        boss.anim.yaw = site.yaw;
        run_.bossIds[k] = boss.id;
    }
    run_.bossId = run_.bossIds[0];
}

bool WorldSim::sealClosed(int site, bool exit) const {
    if (!dungeon_ || site < 0 || site >= int(dungeon_->bossSites.size())) return false;
    if (exit) return dungeon_->bossSites[size_t(site)].exit.width() > 0 && !run_.downed[size_t(site)];
    if (site == 0 && run_.sealed) return true;
    return run_.bossEngaged && run_.encounter == site;
}

Vec2 WorldSim::respawnPoint() const {
    const auto& sites = dungeon_->bossSites;
    if (sites.empty()) return dungeon_->entrance;
    const size_t current = size_t(std::min(run_.encounter, int(sites.size()) - 1));
    if (run_.bossEngaged) return sites[current].rally;
    if (run_.encounter > 0) return sites[size_t(run_.encounter) - 1].pos;
    return run_.sealed ? dungeon_->entrance : sites[0].rally;
}

bool WorldSim::nextObjectiveIsBoss() const {
    if (!dungeon_ || !run_.active || run_.bossDead || dungeon_->bossSites.empty()) return false;
    const size_t site = size_t(std::min(run_.encounter, int(dungeon_->bossSites.size()) - 1));
    const float gate = dungeon_->bossSites[site].entry.z0;
    for (const Actor& a : actors_)
        if (a.instance && a.faction == Faction::Hostile && a.alive() && a.pack >= 0 && a.pack < int(dungeon_->packs.size()) &&
            dungeon_->packs[size_t(a.pack)].pos.y < gate)
            return false;
    return true;
}

Vec2 WorldSim::nextObjective() const {
    if (!dungeon_) return {0, 0};
    if (!run_.active) return dungeon_->portal;
    if (run_.bossDead || dungeon_->bossSites.empty()) return dungeon_->bossPos;
    const size_t site = size_t(std::min(run_.encounter, int(dungeon_->bossSites.size()) - 1));
    const float gate = dungeon_->bossSites[site].entry.z0;
    for (size_t i = 0; i < dungeon_->packs.size(); ++i) {
        if (dungeon_->packs[i].pos.y >= gate) continue;
        for (const Actor& a : actors_)
            if (a.instance && a.faction == Faction::Hostile && a.pack == int(i) && a.alive()) return flat(a.anim.pos);
    }
    for (const Actor& a : actors_)
        if (a.id == run_.bossIds[site] && a.alive()) return flat(a.anim.pos);
    return dungeon_->bossSites[site].pos;
}

bool WorldSim::shielded(const Actor& a) const {
    if (!dungeon_) return false;
    const Vec2 p = flat(a.anim.pos);
    for (const RaidSite& s : dungeon_->sites)
        if (s.kind == RaidSite::ShieldZone && length(p - s.pos) <= s.radius) return true;
    return false;
}

int WorldSim::purgeVentNear(const Actor& a) const {
    if (!dungeon_) return -1;
    const Vec2 p = flat(a.anim.pos);
    for (size_t i = 0; i < dungeon_->sites.size() && i < size_t(RAID_MAX_SITES); ++i) {
        const RaidSite& s = dungeon_->sites[i];
        if (s.kind == RaidSite::PurgeVent && run_.purgeCooldown[i] <= 0 && length(p - s.pos) <= s.radius + PURGE_REACH) return int(i);
    }
    return -1;
}

bool WorldSim::tryPurge(Actor& a) {
    const int vent = purgeVentNear(a);
    if (vent < 0 || !a.alive()) return false;
    const Vec2 at = dungeon_->sites[size_t(vent)].pos;
    for (Actor& o : actors_)
        if (o.instance && partyMember(o) && o.alive() && length(flat(o.anim.pos) - at) <= PURGE_RADIUS) o.rad = 0, o.cleansing = false;
    a.rad = 0;
    a.cleansing = false;
    run_.purgeCooldown[size_t(vent)] = RAD_PURGE_COOLDOWN;
    ++run_.purges;
    return true;
}

int WorldSim::siteRoom(Vec2 p) const { return dungeon_->roomAt(p.x, p.y, run_.platformsDown); }

bool WorldSim::segmentRemovable(int segment, uint64_t down) {
    if (!dungeon_ || segment < 0 || segment >= RAID_MAX_SEGMENTS || segmentDown(down, segment)) return false;
    const BossSite* site = nullptr;
    for (const BossSite& s : dungeon_->bossSites)
        if (segment >= s.firstSegment && segment < s.firstSegment + s.segments) site = &s;
    if (!site) return false;
    const auto& rooms = dungeon_->rooms;
    int room = -1;
    for (size_t r = 0; r < rooms.size(); ++r)
        if (rooms[r].segment == segment) room = int(r);
    if (room < 0) return false;
    const Rect& piece = rooms[size_t(room)].r;
    if (piece.contains(site->pos.x, site->pos.y, -0.5f)) return false;
    const int siteIndex = int(site - dungeon_->bossSites.data());
    for (const RaidSite& s : dungeon_->sites)
        if ((s.boss == siteIndex || s.boss < 0) && piece.contains(s.pos.x, s.pos.y, -s.radius)) return false;
    const uint64_t after = down | segmentBit(segment);
    auto open = [&](size_t r) {
        return rooms[r].kind != RoomKind::Pool && !segmentDown(after, rooms[r].segment) && rooms[r].r.overlaps(site->arena, -0.1f);
    };
    const int start = dungeon_->roomAt(site->pos.x, site->pos.y, after);
    if (start < 0) return false;
    segmentSeen_.assign(rooms.size(), 0);
    segmentQueue_.clear();
    segmentQueue_.push_back(start);
    segmentSeen_[size_t(start)] = 1;
    for (size_t q = 0; q < segmentQueue_.size(); ++q)
        for (const RoomLink& l : roomLinks_[size_t(segmentQueue_[q])])
            if (!segmentSeen_[size_t(l.room)] && open(size_t(l.room))) segmentSeen_[size_t(l.room)] = 1, segmentQueue_.push_back(l.room);
    for (size_t r = 0; r < rooms.size(); ++r)
        if (open(r) && !segmentSeen_[r]) return false;
    return true;
}

void WorldSim::raiseBanner(const char* text) {
    run_.banner = text;
    run_.bannerTime = BANNER_SECONDS;
}

void WorldSim::updateRaid(float dt) {
    if (!dungeon_ || dungeon_->bossSites.empty()) return;
    run_.bannerTime = std::max(0.0f, run_.bannerTime - dt);
    for (float& c : run_.purgeCooldown) c = std::max(0.0f, c - dt);
    openTrashGate();
    if (!run_.bossEngaged) engageEncounter();
    if (run_.bossEngaged) updateEncounter(dt);
    updateRadiation(dt);
    assignRaidJobs();
}

void WorldSim::openTrashGate() {
    if (!run_.sealed) return;
    if (run_.trash >= run_.trashRequired) {
        run_.sealed = false;
        return;
    }
    const float gate = dungeon_->bossSites[0].entry.z0;
    for (const Actor& a : actors_)
        if (a.instance && a.faction == Faction::Hostile && a.alive() && a.pack >= 0 && a.pack < int(dungeon_->packs.size()) &&
            dungeon_->packs[size_t(a.pack)].pos.y < gate)
            return;
    run_.sealed = false;
}

void WorldSim::engageEncounter() {
    const int site = run_.encounter;
    if (site >= int(dungeon_->bossSites.size()) || run_.downed[size_t(site)] || (site == 0 && run_.sealed)) return;
    const BossSite& bs = dungeon_->bossSites[size_t(site)];
    bool inside = false;
    for (const Actor& a : actors_)
        inside = inside || (a.instance && a.faction == Faction::Player && a.alive() && bs.arena.contains(a.anim.pos.x, a.anim.pos.z, ENGAGE_MARGIN) &&
                            siteRoom(flat(a.anim.pos)) >= 0);
    if (!inside) return;
    run_.bossEngaged = true;
    run_.bossId = run_.bossIds[size_t(site)];
    run_.fightTime = 0;
    run_.overload = -1;
    run_.overloadTimer = OVERLOAD_FIRST;
    run_.valveHold = 0;
    run_.ringTime = -1;
    run_.ringTimer = RING_FIRST;
    run_.vented = 0;
    run_.volleyTimer = VOLLEY_FIRST;
    run_.collapseTimer = COLLAPSE_FIRST;
    run_.collapsing = false;
    run_.echoWaves = 0;
    raiseBanner(ENGAGE_BANNER[site]);
    const Vec2 door = bs.entry.center();
    const Vec2 pulled = door + (bs.pos - door) * STRAGGLER_PULL;
    int k = 0;
    for (Actor& a : actors_) {
        if (!a.instance || a.faction != Faction::Player || !a.alive() || bs.arena.contains(a.anim.pos.x, a.anim.pos.z, INSIDE_MARGIN)) continue;
        const float across = float((k % GROUP_SIZE) - GROUP_SIZE / 2) * STRAGGLER_SPACING;
        const float back = float(k / GROUP_SIZE) * STRAGGLER_SPACING;
        a.anim.pos = {pulled.x + across, dungeon_->floorY, pulled.y + back};
        ++k;
    }
}

void WorldSim::skipToFinalBoss() {
    if (!dungeon_ || dungeon_->bossSites.empty()) return;
    skipToRaidBoss(int(dungeon_->bossSites.size()) - 1);
}

void WorldSim::skipToRaidBoss(int index) {
    if (!dungeon_ || !run_.active || dungeon_->bossSites.empty()) return;
    run_.sealed = false;
    run_.trash = run_.trashRequired;
    const int target = std::clamp(index, 0, int(dungeon_->bossSites.size()) - 1);
    for (int site = run_.encounter; site < target; ++site) {
        if (Actor* boss = find(run_.bossIds[size_t(site)]); boss && boss->alive()) {
            boss->hp = 0;
            startAction(*boss, Action::Death);
        }
        finishEncounter(site);
    }
    run_.banner = nullptr;
    run_.bannerTime = 0;
}

void WorldSim::finishEncounter(int site) {
    run_.downed[size_t(site)] = true;
    run_.bossEngaged = false;
    run_.overload = -1;
    run_.ringTime = -1;
    run_.vented = 0;
    run_.collapsing = false;
    run_.valveJob.fill(0);
    run_.ringJob.fill(0);
    std::erase_if(telegraphs_, [](const Telegraph& t) { return t.from == Faction::Hostile; });
    raiseBanner(DOWN_BANNER[site]);
    const int heroId = actors_[0].id;
    for (Actor& a : actors_)
        if (a.instance && a.faction == Faction::Hostile && a.alive() && a.pack == -2) damageFrom(heroId, a.anim.pos, a, a.hp + 1, 0.0f, false);
    run_.encounter = site + 1;
    if (run_.encounter >= int(dungeon_->bossSites.size())) {
        run_.bossDead = true;
        return;
    }
    run_.bossId = run_.bossIds[size_t(run_.encounter)];
}

void WorldSim::updateEncounter(float dt) {
    const int site = run_.encounter;
    Actor* boss = find(run_.bossIds[size_t(site)]);
    if (!boss) return;
    if (!boss->alive()) {
        finishEncounter(site);
        return;
    }
    run_.fightTime += dt;
    if (boss->phase == 1 && boss->hp < boss->maxHp * PHASE_TWO_HEALTH) {
        boss->phase = 2;
        raiseBanner(PHASE_BANNER[site]);
        run_.collapsing = dungeon_->bossSites[size_t(site)].boss == RaidBoss::Geistermaschine;
    }
    switch (dungeon_->bossSites[size_t(site)].boss) {
        case RaidBoss::Kernwaechter: updateKernwaechter(*boss, dt); break;
        case RaidBoss::Dampfladung: updateDampfladung(*boss, dt); break;
        case RaidBoss::Geistermaschine: updateGeistermaschine(boss->id, dt); break;
    }
}

void WorldSim::castTelegraph(Actor& owner, Telegraph t) {
    t.owner = owner.id;
    telegraphs_.push_back(t);
    if (!t.animStarted && !t.soak) owner.casting = std::max(owner.casting, t.windup);
}

void WorldSim::updateKernwaechter(Actor& boss, float dt) {
    int valve = 0;
    for (const RaidSite& s : dungeon_->sites) {
        if (s.kind != RaidSite::CoolantValve || s.boss != run_.encounter || valve >= RAID_VALVES) continue;
        int holder = 0;
        for (const Actor& a : actors_)
            if (!holder && a.instance && partyMember(a) && a.alive() && length(flat(a.anim.pos) - s.pos) <= s.radius) holder = a.id;
        run_.valveBy[size_t(valve++)] = holder;
    }
    if (run_.overload < 0) {
        run_.overloadTimer -= dt;
        if (run_.overloadTimer <= 0) startOverload(boss);
        return;
    }
    run_.overload -= dt;
    bool allHeld = valve == RAID_VALVES;
    for (int v = 0; v < valve; ++v) allHeld = allHeld && run_.valveBy[size_t(v)] != 0;
    if (allHeld) run_.valveHold += dt;
    if (run_.valveHold >= VALVE_HOLD_NEEDED) {
        endOverload(true);
        boss.stunned = OVERLOAD_STUN;
        boss.casting = 0;
        raiseBanner("KERN GEKUEHLT - DER WAECHTER WANKT");
        return;
    }
    if (run_.overload > 0) return;
    for (Actor& a : actors_) {
        if (!a.instance || !partyMember(a) || !a.alive() || shielded(a)) continue;
        damageFrom(boss.id, boss.anim.pos, a, a.maxHp * DETONATION_HEALTH, 0.0f, false);
        a.rad = std::min(RAD_MAX, a.rad + DETONATION_RADIATION);
    }
    events_.push_back({CombatEvent::Blast, boss.id, 0, 0, boss.anim.pos});
    endOverload(false);
    raiseBanner("KERNENTLADUNG!");
}

void WorldSim::startOverload(Actor& boss) {
    run_.overload = OVERLOAD_TIME;
    run_.valveHold = 0;
    ++run_.overloads;
    boss.casting = 0;
    raiseBanner("KERNUEBERLADUNG! KUEHLVENTILE BESETZEN");
    for (const RaidSite& s : dungeon_->sites) {
        if (s.kind != RaidSite::CoolantValve || s.boss != run_.encounter) continue;
        Telegraph t;
        t.shape = Telegraph::Circle;
        t.center = s.pos;
        t.radius = s.radius;
        t.windup = OVERLOAD_TIME;
        t.soak = true;
        t.animStarted = true;
        t.amount = 0;
        castTelegraph(boss, t);
    }
    events_.push_back({CombatEvent::Telegraph, boss.id, 0, 0, boss.anim.pos});
}

void WorldSim::endOverload(bool interrupted) {
    const Actor* boss = find(run_.bossId);
    const bool phaseTwo = boss && boss->phase >= 2;
    run_.overload = -1;
    run_.valveHold = 0;
    run_.overloadTimer = phaseTwo ? OVERLOAD_EVERY_PHASE_TWO : OVERLOAD_EVERY;
    run_.valveJob.fill(0);
    if (interrupted) ++run_.overloadsInterrupted;
    else ++run_.overloadsDetonated;
    std::erase_if(telegraphs_, [](const Telegraph& t) { return t.soak; });
}

void WorldSim::updateDampfladung(Actor& boss, float dt) {
    run_.vented = std::max(0.0f, run_.vented - dt);
    const RaidSite* ring = nullptr;
    for (const RaidSite& s : dungeon_->sites)
        if (s.kind == RaidSite::ControlRing && s.boss == run_.encounter) ring = &s;
    if (ring && run_.ringTime < 0) {
        run_.ringTimer -= dt;
        if (run_.ringTimer <= 0) {
            run_.ringTime = RING_LIVE;
            run_.ringHold = 0;
            raiseBanner("DER STEUERRING IST AKTIV - DREI IN DEN RING");
            Telegraph t;
            t.center = ring->pos;
            t.radius = ring->radius;
            t.windup = RING_LIVE;
            t.soak = true;
            t.animStarted = true;
            t.amount = 0;
            castTelegraph(boss, t);
        }
    } else if (ring) {
        run_.ringTime -= dt;
        int inside = 0;
        for (const Actor& a : actors_) inside += a.instance && partyMember(a) && a.alive() && length(flat(a.anim.pos) - ring->pos) <= ring->radius ? 1 : 0;
        if (inside >= RAID_RING_CREW) run_.ringHold += dt;
        const bool held = run_.ringHold >= RING_HOLD_NEEDED;
        if (held) {
            run_.vented = VENT_TIME;
            ++run_.ringsHeld;
            raiseBanner("PANZER ENTLUEFTET!");
        }
        if (held || run_.ringTime <= 0) {
            run_.ringTime = -1;
            run_.ringTimer = RING_EVERY;
            run_.ringJob.fill(0);
            std::erase_if(telegraphs_, [](const Telegraph& t) { return t.soak; });
        }
    }
    run_.volleyTimer -= dt;
    if (run_.volleyTimer > 0) return;
    fireVolley(boss);
    run_.volleyTimer = boss.phase >= 2 ? VOLLEY_EVERY_PHASE_TWO : VOLLEY_EVERY;
}

void WorldSim::fireVolley(Actor& boss) {
    const BossSite& site = dungeon_->bossSites[size_t(run_.encounter)];
    if (site.segments <= 0) return;
    uint64_t pending = run_.platformsDown;
    for (const Telegraph& t : telegraphs_) pending |= segmentBit(t.segment);
    const int shots = boss.phase >= 2 ? 2 : 1;
    const int start = rng_.intRange(0, site.segments - 1);
    int fired = 0;
    for (int k = 0; k < site.segments && fired < shots; ++k) {
        const int segment = site.firstSegment + (start + k) % site.segments;
        if (!segmentRemovable(segment, pending)) continue;
        pending |= segmentBit(segment);
        for (const Room& r : dungeon_->rooms) {
            if (r.segment != segment) continue;
            Telegraph t;
            t.center = r.r.center();
            t.radius = std::min(r.r.width(), r.r.depth()) * 0.5f;
            t.windup = VOLLEY_WINDUP;
            t.segment = segment;
            t.animStarted = true;
            t.amount = 0;
            castTelegraph(boss, t);
        }
        ++fired;
    }
    if (!fired) return;
    ++run_.volleys;
    events_.push_back({CombatEvent::Telegraph, boss.id, 0, 0, boss.anim.pos});
}

void WorldSim::updateGeistermaschine(int bossId, float dt) {
    Actor* boss = find(bossId);
    run_.collapseTimer -= dt;
    if (run_.collapseTimer <= 0) {
        crumbleNextPiece(*boss);
        run_.collapseTimer = boss->phase >= 2 ? COLLAPSE_EVERY_PHASE_TWO : COLLAPSE_EVERY;
    }
    if (run_.echoWaves >= ECHO_WAVES || boss->hp >= boss->maxHp * ECHO_AT[run_.echoWaves]) return;
    ++run_.echoWaves;
    raiseBanner("ECHOS DER VERGANGENHEIT!");
    spawnEchoWave(bossId);
}

void WorldSim::crumbleNextPiece(Actor& boss) {
    const BossSite& site = dungeon_->bossSites[size_t(run_.encounter)];
    uint64_t pending = run_.platformsDown;
    for (const Telegraph& t : telegraphs_) pending |= segmentBit(t.segment);
    float farthest = -1;
    for (const Room& r : dungeon_->rooms)
        if (r.segment >= site.firstSegment && r.segment < site.firstSegment + site.segments && segmentRemovable(r.segment, pending))
            farthest = std::max(farthest, length(r.r.center() - site.pos));
    if (farthest < 0) return;
    int candidates = 0;
    for (const Room& r : dungeon_->rooms)
        if (r.segment >= site.firstSegment && r.segment < site.firstSegment + site.segments && !segmentDown(pending, r.segment) &&
            length(r.r.center() - site.pos) >= farthest - OUTERMOST_SLACK && segmentRemovable(r.segment, pending))
            ++candidates;
    int pick = rng_.intRange(0, std::max(0, candidates - 1));
    for (const Room& r : dungeon_->rooms) {
        if (r.segment < site.firstSegment || r.segment >= site.firstSegment + site.segments || segmentDown(pending, r.segment) ||
            length(r.r.center() - site.pos) < farthest - OUTERMOST_SLACK || !segmentRemovable(r.segment, pending) || pick-- > 0)
            continue;
        Telegraph t;
        t.center = r.r.center();
        t.radius = std::min(r.r.width(), r.r.depth()) * 0.5f;
        t.windup = COLLAPSE_WINDUP;
        t.segment = r.segment;
        t.animStarted = true;
        t.amount = 0;
        castTelegraph(boss, t);
        ++run_.collapsed;
        return;
    }
}

void WorldSim::destroySegment(int segment) {
    if (segmentDown(run_.platformsDown, segment)) return;
    run_.platformsDown |= segmentBit(segment);
    dropFrom(segment);
}

void WorldSim::dropFrom(int segment) {
    for (const Room& r : dungeon_->rooms) {
        if (r.segment != segment) continue;
        for (Actor& a : actors_) {
            if (!a.instance || !a.alive() || !r.r.contains(a.anim.pos.x, a.anim.pos.z, -ACTOR_RADIUS)) continue;
            const Vec2 to = nearestFloor(flat(a.anim.pos));
            const bool falls = r.r.contains(a.anim.pos.x, a.anim.pos.z, -0.05f);
            if (falls && (a.faction == Faction::Player || a.kind != EnemyKind::Boss)) damageFrom(0, a.anim.pos, a, a.maxHp * FALL_DAMAGE, 0.0f, false);
            a.anim.pos = {to.x, dungeon_->floorY, to.y};
            a.anim.velocity = {0, 0};
            abandonSkill(a);
            a.anim.airborne = false;
        }
    }
}

Vec2 WorldSim::nearestFloor(Vec2 from) const {
    const size_t site = size_t(std::min(run_.encounter, int(dungeon_->bossSites.size()) - 1));
    const Rect& arena = dungeon_->bossSites[site].arena;
    Vec2 best = dungeon_->bossSites[site].pos;
    float bestDist = 1e9f;
    for (const Room& r : dungeon_->rooms) {
        if (r.kind == RoomKind::Pool || segmentDown(run_.platformsDown, r.segment) || !r.r.overlaps(arena, -0.1f)) continue;
        const Vec2 p = clampInto(r.r, from, FLOOR_INSET);
        const float d = length(p - from);
        if (d < bestDist) bestDist = d, best = p;
    }
    return best;
}

void WorldSim::spawnEchoWave(int bossId) {
    const Actor* boss = find(bossId);
    if (!boss) return;
    const BossSite& site = dungeon_->bossSites[size_t(boss->encounter)];
    int intact = 0;
    for (const Room& r : dungeon_->rooms)
        intact += r.segment >= site.firstSegment && r.segment < site.firstSegment + site.segments && !segmentDown(run_.platformsDown, r.segment) ? 1 : 0;
    if (intact == 0) return;
    for (int e = 0; e < ECHOES_PER_WAVE; ++e) {
        int pick = rng_.intRange(0, intact - 1);
        for (const Room& r : dungeon_->rooms) {
            if (r.segment < site.firstSegment || r.segment >= site.firstSegment + site.segments || segmentDown(run_.platformsDown, r.segment) || pick-- > 0)
                continue;
            spawnInstanceActor(EnemyKind::Warrior, r.r.center(), -2, ECHO_LOOK);
            Actor& echo = actors_.back();
            echo.engaged = true;
            echo.maxHp *= ECHO_TOUGHNESS;
            echo.hp = echo.maxHp;
            break;
        }
    }
}

void WorldSim::resetEncounter(int site) {
    if (site < 0 || site >= int(dungeon_->bossSites.size())) return;
    const BossSite& bs = dungeon_->bossSites[size_t(site)];
    for (int s = bs.firstSegment; s >= 0 && s < bs.firstSegment + bs.segments; ++s) run_.platformsDown &= ~segmentBit(s);
    run_.overload = -1;
    run_.valveHold = 0;
    run_.ringTime = -1;
    run_.ringHold = 0;
    run_.vented = 0;
    run_.collapsing = false;
    run_.echoWaves = 0;
    run_.fightTime = 0;
    run_.valveJob.fill(0);
    run_.ringJob.fill(0);
}

float WorldSim::raidDamageTaken(const Actor& target) const {
    if (target.kind != EnemyKind::Boss || !dungeon_ || target.encounter < 0 || target.encounter >= int(dungeon_->bossSites.size())) return 1.0f;
    if (target.stunned > 0) return STUNNED_DAMAGE;
    if (dungeon_->bossSites[size_t(target.encounter)].boss != RaidBoss::Dampfladung) return 1.0f;
    return run_.vented > 0 ? VENTED_DAMAGE : ARMOUR_DAMAGE;
}

void WorldSim::updateRadiation(float dt) {
    const Actor* boss = run_.bossEngaged ? find(run_.bossId) : nullptr;
    const float fight = boss ? bossRadiation(run_.fightTime, boss->phase, run_.collapsing) : -1.0f;
    const Rect* arena = run_.bossEngaged ? &dungeon_->bossSites[size_t(run_.encounter)].arena : nullptr;
    run_.radiationTick -= dt;
    const bool burn = run_.radiationTick <= 0;
    if (burn) run_.radiationTick += RADIATION_TICK;
    auto ambientAt = [&](Vec3 p) {
        if (arena && arena->contains(p.x, p.z)) return fight;
        const int section = dungeon_->sectionAt(p.x, p.z);
        return section >= 0 && section < int(dungeon_->sections.size()) ? dungeon_->sections[size_t(section)].radiation : 0.0f;
    };
    run_.radiation = ambientAt(actors_[0].anim.pos);
    for (Actor& a : actors_) {
        if (!a.instance || !partyMember(a)) continue;
        if (!a.alive()) {
            a.rad = 0;
            a.cleansing = false;
            continue;
        }
        a.rad = radiationStep(a.rad, ambientAt(a.anim.pos), shielded(a), dt);
        if (burn && a.rad > 0) damageFrom(0, a.anim.pos, a, radiationDamage(a.rad, a.maxHp, RADIATION_TICK), 0.0f, false);
    }
}

void WorldSim::thinkRaidBoss(Actor& a, float dt) {
    CharacterState& s = a.anim;
    Vec2 still{0, 0};
    float speed = 0;
    bool turn = false;
    auto standStill = [&] {
        busyMove(a, still, speed, turn);
        moveActor(a, still, speed, dt, false);
    };
    const bool fighting = run_.bossEngaged && run_.encounter == a.encounter;
    if (!fighting) {
        const float yaw = a.encounter >= 0 && dungeon_ ? dungeon_->bossSites[size_t(a.encounter)].yaw : PI;
        s.yaw += angleDiff(s.yaw, yaw) * (1.0f - std::exp(-dt * 2.0f));
        moveActor(a, {0, 0}, 0, dt, false);
        return;
    }
    a.engaged = true;
    if (a.stunned > 0) {
        a.stunned -= dt;
        standStill();
        return;
    }
    if (run_.overload > 0) {
        standStill();
        return;
    }
    Actor* t = pickEnemyTarget(a, BOSS_TARGET_RANGE);
    if (!t) {
        standStill();
        return;
    }
    if (a.casting > 0) {
        a.casting -= dt;
        standStill();
        return;
    }
    a.abilityTimer -= dt;
    if (a.abilityTimer <= 0 && s.action == Action::None) {
        castBossAbility(a, *t);
        a.abilityTimer = a.phase == 1 ? ROTATION_PHASE_ONE : ROTATION_PHASE_TWO;
        events_.push_back({CombatEvent::Telegraph, a.id, 0, 0, s.pos});
        return;
    }
    fight(a, *t, dt, BOSS_REACH);
}

void WorldSim::castBossAbility(Actor& a, const Actor& target) {
    const RaidBoss kind = dungeon_->bossSites[size_t(a.encounter)].boss;
    const int step = a.abilityStep++ % 3;
    const float dmg = a.damageMul;
    Telegraph tg;
    tg.center = flat(a.anim.pos);
    auto underEveryone = [&](float radius, float windup, float amount, float radiation) {
        for (const Actor& o : actors_) {
            if (o.faction != Faction::Player || !o.alive() || !o.instance) continue;
            Telegraph e;
            e.center = flat(o.anim.pos);
            e.radius = radius;
            e.windup = windup;
            e.amount = amount * dmg;
            e.radiation = radiation;
            e.animStarted = true;
            castTelegraph(a, e);
        }
        a.casting = std::max(a.casting, 1.0f);
    };
    if (step == 0) {
        const Vec2 toT = flat(target.anim.pos) - flat(a.anim.pos);
        a.anim.yaw = std::atan2(toT.x, toT.y);
        tg.shape = Telegraph::Cone;
        tg.yaw = a.anim.yaw;
        tg.radius = 8.5f;
        tg.halfAngle = 0.8f;
        tg.windup = 1.6f;
        tg.amount = 48.0f * dmg;
        castTelegraph(a, tg);
        return;
    }
    switch (kind) {
        case RaidBoss::Kernwaechter:
            if (step == 1) {
                underEveryone(3.0f, 2.0f, 30.0f, 1.5f);
                return;
            }
            tg.radius = 8.5f;
            tg.windup = 2.4f;
            tg.amount = 55.0f * dmg;
            tg.radiation = 1.0f;
            castTelegraph(a, tg);
            return;
        case RaidBoss::Dampfladung:
            if (step == 1) {
                underEveryone(3.2f, 1.9f, 34.0f, 0.0f);
                return;
            }
            tg.radius = 7.5f;
            tg.windup = 2.2f;
            tg.amount = 50.0f * dmg;
            castTelegraph(a, tg);
            return;
        case RaidBoss::Geistermaschine:
            if (step == 1) {
                tg.shape = Telegraph::Ring;
                tg.inner = 4.5f;
                tg.radius = 16.0f;
                tg.windup = 2.8f;
                tg.amount = 50.0f * dmg;
                tg.radiation = 1.0f;
                castTelegraph(a, tg);
                return;
            }
            underEveryone(3.0f, 1.9f, 32.0f, 0.5f);
            return;
    }
}

bool WorldSim::assignedToJob(int id) const {
    for (int j : run_.valveJob)
        if (j == id) return true;
    for (int j : run_.ringJob)
        if (j == id) return true;
    return false;
}

void WorldSim::assignCrew(Vec2 spot, int& job) {
    if (const Actor* current = job ? find(job) : nullptr; current && current->alive()) return;
    job = 0;
    float best = 1e9f;
    for (const Actor& a : actors_) {
        if (!a.instance || !a.bot || !a.alive() || classDef(a.cls).role == PartyRole::Tank || assignedToJob(a.id)) continue;
        const float score = length(flat(a.anim.pos) - spot) + (classDef(a.cls).role == PartyRole::Healer ? SHIELD_DETOUR * 2 : 0.0f);
        if (score < best) best = score, job = a.id;
    }
}

void WorldSim::assignRaidJobs() {
    if (!run_.bossEngaged) {
        run_.valveJob.fill(0);
        run_.ringJob.fill(0);
        return;
    }
    if (run_.overload > 0) {
        int valve = 0;
        for (const RaidSite& s : dungeon_->sites)
            if (s.kind == RaidSite::CoolantValve && s.boss == run_.encounter && valve < RAID_VALVES) assignCrew(s.pos, run_.valveJob[size_t(valve++)]);
    }
    if (run_.ringTime > 0)
        for (const RaidSite& s : dungeon_->sites)
            if (s.kind == RaidSite::ControlRing && s.boss == run_.encounter)
                for (int& job : run_.ringJob) assignCrew(s.pos, job);
}

Vec2 WorldSim::botMove(const Actor& a, Vec2 goal, float slack) {
    const Vec2 d = goal - flat(a.anim.pos);
    const float l = length(d);
    if (l < slack) return {0, 0};
    const float speed = std::min(1.0f, 0.35f + (l - slack) * 0.5f);
    if (!(dungeon_ && run_.active && a.instance)) return d * (speed / l);
    return steer(a, goal) * speed;
}

bool WorldSim::escapeSegment(const Actor& a, Vec2& move) {
    if (!dungeon_ || !run_.active || !a.instance) return false;
    const Vec2 me = flat(a.anim.pos);
    const uint64_t pending = pendingSegments(telegraphs_);
    if (!standsOnSegments(*dungeon_, me, pending)) return false;
    Vec2 goal;
    if (!safeFloorGoal(*dungeon_, run_.encounter, pending | run_.platformsDown, me, goal)) return false;
    move = botMove(a, goal, 0.0f);
    if (length(move) > 0) move = move * (1.0f / length(move));
    return true;
}

bool WorldSim::cleanseGoal(Actor& a, Vec2& goal, float& slack) {
    if (a.rad >= CLEANSE_START) a.cleansing = true;
    if (a.rad < CLEANSE_DONE) a.cleansing = false;
    if (!a.cleansing) return false;
    const Actor* boss = run_.bossEngaged ? find(run_.bossId) : nullptr;
    if (boss && boss->target == a.id && a.rad < TANK_CLEANSE_START) return false;
    if (tryPurge(a)) return false;
    const Vec2 me = flat(a.anim.pos);
    float best = CLEANSE_SEARCH;
    bool found = false;
    for (size_t i = 0; i < dungeon_->sites.size() && i < size_t(RAID_MAX_SITES); ++i) {
        const RaidSite& s = dungeon_->sites[i];
        const bool vent = s.kind == RaidSite::PurgeVent && run_.purgeCooldown[i] <= 0;
        if (!(vent || s.kind == RaidSite::ShieldZone) || siteRoom(s.pos) < 0) continue;
        const float d = length(s.pos - me) + (vent ? 0.0f : SHIELD_DETOUR);
        if (d >= best) continue;
        best = d, found = true;
        goal = s.pos;
        slack = vent ? s.radius * 0.5f : s.radius * 0.6f;
    }
    return found;
}

bool WorldSim::raidPositioning(Actor& a, Intent& in) {
    if (!dungeon_ || !run_.active || !a.instance || dungeon_->bossSites.empty()) return false;
    Vec2 goal;
    float slack = 0.4f;
    bool job = false;
    int valve = 0;
    for (const RaidSite& s : dungeon_->sites) {
        if (s.kind != RaidSite::CoolantValve || s.boss != run_.encounter || valve >= RAID_VALVES) continue;
        if (run_.valveJob[size_t(valve++)] == a.id) goal = s.pos, slack = s.radius * 0.4f, job = true;
    }
    for (size_t k = 0; k < run_.ringJob.size(); ++k) {
        if (run_.ringJob[k] != a.id) continue;
        for (const RaidSite& s : dungeon_->sites)
            if (s.kind == RaidSite::ControlRing && s.boss == run_.encounter) {
                const float ang = float(k) * 2 * PI / float(RAID_RING_CREW);
                goal = s.pos + Vec2{std::sin(ang), std::cos(ang)} * RING_CREW_SPREAD;
                slack = 0.4f;
                job = true;
            }
    }
    if (job) keepCrewAtPost(a, in);
    if (!job) job = cleanseGoal(a, goal, slack);
    if (!job && run_.overload > 0 && run_.overload < OVERLOAD_SHELTER_CALL && run_.valveHold < VALVE_HOLD_NEEDED * 0.5f) {
        float best = 1e9f;
        for (const RaidSite& s : dungeon_->sites)
            if (s.kind == RaidSite::ShieldZone && s.boss == run_.encounter && length(s.pos - flat(a.anim.pos)) < best)
                best = length(s.pos - flat(a.anim.pos)), goal = s.pos, slack = s.radius * 0.6f, job = true;
    }
    if (!job) return false;
    in.move = botMove(a, goal, slack);
    in.sprint = length(goal - flat(a.anim.pos)) > 2.5f;
    in.attack = false;
    return true;
}

bool WorldSim::leaderWaits() const {
    const Actor& leader = actors_[0];
    const bool bossNext = run_.bossEngaged || nextObjectiveIsBoss();
    for (const Actor& a : actors_) {
        if (!a.instance || !partyMember(a) || a.id == leader.id) continue;
        if (!a.alive() || (bossNext && a.hp < a.maxHp * PULL_HEALTH)) return true;
    }
    return false;
}

Vec2 WorldSim::leaderObjectiveMove(Actor& a) {
    if (!dungeon_ || !run_.active || !a.instance) return {0, 0};
    if (leaderWaits()) return {0, 0};
    return botMove(a, nextObjective(), 2.0f);
}

}  // namespace game
