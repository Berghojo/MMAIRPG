#include <algorithm>
#include <cmath>

#include "game/sim/radiation.hpp"
#include "engine/render/ground_lane.hpp"
#include "game/sim/world_sim.hpp"

namespace game {
using namespace mm;

namespace {
constexpr float WALK = 1.9f, RUN = 4.2f;
float angleDiff(float a, float b) { return std::remainder(b - a, 2 * PI); }
Vec2 flat(Vec3 p) { return {p.x, p.z}; }
float dist2d(const Actor& a, const Actor& b) { return length(flat(a.anim.pos) - flat(b.anim.pos)); }

float heavyImpact() {
    static const float t = [] {
        for (int i = 0; i <= 100; ++i)
            if (inHitWindow(Action::Attack3, float(i) / 100.0f)) return float(i) / 100.0f * actionDuration(Action::Attack3);
        return actionDuration(Action::Attack3) * 0.5f;
    }();
    return t;
}

struct TrashType {
    const char* name;
    int look;
};
const TrashType TRASH[] = {{"Rostlaeufer", 0}, {"Schrottkonstrukt", 0}, {"Kanalratte", 1}, {"Rohrbanden-Schlaeger", 2}};
const char* TRASH_BY_LOOK[] = {"Wartungsautomat", "Giftmutant", "Rohrbanden-Schlaeger", "Echo der Vergangenheit"};
constexpr int TRASH_LOOKS = 4;
constexpr float RAID_TIME_LIMIT = 25 * 60.0f;
constexpr float TIME_PER_PACK = 30.0f;
constexpr float TRASH_HEALTH = 900.0f;
constexpr float BRUTE_HEALTH = 2300.0f;
constexpr float PARTY_ROW_SPACING = 1.4f;
constexpr int PARTY_ROW = GROUP_SIZE;
const char* LOOT_NAMES[] = {"Druckklinge", "Kolbenbrecher", "Ventilsaebel", "Kesselschneide", "Messingrapier"};
const char* RARITY[] = {"ungewoehnlich", "selten", "episch"};
}

bool Telegraph::contains(Vec2 p) const {
    const Vec2 d = p - center;
    const float r = length(d);
    switch (shape) {
        case Circle: return r <= radius;
        case Ring: return r <= radius && r >= inner;
        case Cone: return r <= radius && std::abs(angleDiff(yaw, std::atan2(d.x, d.y))) <= halfAngle && r >= inner;
        case Lane: {
            const Vec2 axis{std::sin(yaw), std::cos(yaw)};
            const float along = dot(d, axis);
            return along >= inner && along <= radius && std::abs(dot(d, Vec2{axis.y, -axis.x}) - laneSway(along, inner, bend)) <= width;
        }
    }
    return false;
}

void WorldSim::setDungeon(const DungeonLayout* d) {
    dungeon_ = d;
    ground_.dungeon = run_.active ? d : nullptr;
    roomLinks_.assign(d ? d->rooms.size() : 0, {});
    if (!d) return;
    for (size_t i = 0; i < d->rooms.size(); ++i)
        for (size_t j = i + 1; j < d->rooms.size(); ++j) {
            if (d->rooms[i].kind == RoomKind::Pool || d->rooms[j].kind == RoomKind::Pool) continue;
            const Rect& a = d->rooms[i].r;
            const Rect& b = d->rooms[j].r;
            const float x0 = std::max(a.x0, b.x0) - 0.05f, x1 = std::min(a.x1, b.x1) + 0.05f;
            const float z0 = std::max(a.z0, b.z0) - 0.05f, z1 = std::min(a.z1, b.z1) + 0.05f;
            if (x1 < x0 || z1 < z0 || std::max(x1 - x0, z1 - z0) < 2.0f * ACTOR_RADIUS + 0.4f) continue;
            const Vec2 door{(x0 + x1) * 0.5f, (z0 + z1) * 0.5f};
            roomLinks_[i].push_back({int(j), door});
            roomLinks_[j].push_back({int(i), door});
        }
}

Vec2 WorldSim::dungeonWaypoint(Vec2 from, Vec2 to) {
    if (!dungeon_ || roomLinks_.empty()) return to;
    const auto& rooms = dungeon_->rooms;
    const uint64_t down = run_.platformsDown;
    const int src = dungeon_->roomAt(from.x, from.y, down), dst = dungeon_->roomAt(to.x, to.y, down);
    if (src < 0 || dst < 0 || src == dst || rooms[size_t(dst)].r.contains(from.x, from.y, 0.2f)) return to;
    roomPrev_.assign(rooms.size(), -2);
    roomQueue_.clear();
    roomQueue_.push_back(src);
    roomPrev_[size_t(src)] = -1;
    auto open = [&](int r) {
        const int seg = rooms[size_t(r)].segment;
        return seg < 0 || seg >= RAID_MAX_SEGMENTS || !((down >> seg) & 1u);
    };
    for (size_t q = 0; q < roomQueue_.size() && roomPrev_[size_t(dst)] == -2; ++q)
        for (const RoomLink& l : roomLinks_[size_t(roomQueue_[q])])
            if (roomPrev_[size_t(l.room)] == -2 && open(l.room)) roomPrev_[size_t(l.room)] = roomQueue_[q], roomQueue_.push_back(l.room);
    if (roomPrev_[size_t(dst)] == -2) return to;
    roomQueue_.clear();
    for (int r = dst; r >= 0; r = roomPrev_[size_t(r)]) roomQueue_.push_back(r);
    std::reverse(roomQueue_.begin(), roomQueue_.end());
    size_t k = 0;
    while (k + 1 < roomQueue_.size() && rooms[size_t(roomQueue_[k + 1])].r.contains(from.x, from.y, 0.2f)) ++k;
    if (k + 1 >= roomQueue_.size()) return to;
    const int here = roomQueue_[k], next = roomQueue_[k + 1];
    for (const RoomLink& l : roomLinks_[size_t(here)])
        if (l.room == next) {
            const Vec2 c = rooms[size_t(next)].r.center() - l.door;
            return l.door + (length(c) > 1e-3f ? normalize(c) : Vec2{0, 0}) * 1.0f;
        }
    return to;
}

Actor* WorldSim::find(int id) {
    for (Actor& a : actors_)
        if (a.id == id) return &a;
    return nullptr;
}

const Actor* WorldSim::find(int id) const {
    for (const Actor& a : actors_)
        if (a.id == id) return &a;
    return nullptr;
}

bool WorldSim::canStand(const Actor& a, float x, float z) const {
    if (!dungeon_) return true;
    if (run_.active && a.instance) {
        if (!dungeon_->walkable(x, z, ACTOR_RADIUS, run_.platformsDown)) return false;
        for (size_t k = 0; k < dungeon_->bossSites.size(); ++k) {
            const BossSite& site = dungeon_->bossSites[k];
            if (sealClosed(int(k), false) && site.entry.contains(x, z, -ACTOR_RADIUS)) return false;
            if (sealClosed(int(k), true) && site.exit.contains(x, z, -ACTOR_RADIUS)) return false;
        }
        return true;
    }
    if (authoredCol_ && !authoredCol_->empty()) return true;
    return length(Vec2{x, z} - dungeon_->portal) > 1.6f + ACTOR_RADIUS;
}

bool WorldSim::nearPortal() const {
    return dungeon_ && !run_.active && length(flat(actors_[0].anim.pos) - dungeon_->portal) < 4.5f;
}

bool WorldSim::nearChest() const {
    return dungeon_ && run_.active && run_.bossDead && length(flat(actors_[0].anim.pos) - dungeon_->bossPos) < 3.5f;
}

float WorldSim::enemyHealthScale() const { return (1.0f + 0.12f * float(run_.keyLevel - 1)) * run_.scale; }

void WorldSim::spawnInstanceActor(EnemyKind kind, Vec2 at, int pack, int look) {
    const float k = float(run_.keyLevel - 1);
    Actor e;
    e.id = nextId_++;
    e.faction = Faction::Hostile;
    e.kind = kind;
    e.instance = true;
    e.pack = pack;
    e.home = at;
    e.anim.pos = {at.x, ground_.height(at.x, at.y), at.y};
    e.anim.yaw = float(rng_.range(0, 2 * PI));
    e.aiTimer = float(rng_.range(0.5, 2));
    e.abilityTimer = float(rng_.range(2, 4));
    switch (kind) {
        case EnemyKind::Brute:
            e.name = "Kesselkoloss";
            e.maxHp = BRUTE_HEALTH;
            e.anim.scale = 1.32f;
            break;
        case EnemyKind::Boss:
            e.maxHp = 2600;
            e.anim.scale = 1.75f;
            e.anim.yaw = PI;
            e.abilityTimer = 3.0f;
            break;
        default: {
            if (look >= 0 && look < TRASH_LOOKS) {
                e.name = TRASH_BY_LOOK[look];
                e.look = look;
            } else {
                const TrashType& t = TRASH[rng_.intRange(0, 3)];
                e.name = t.name;
                e.look = t.look;
            }
            e.maxHp = TRASH_HEALTH;
            e.anim.scale = 0.98f + 0.06f * float(rng_.next());
            break;
        }
    }
    e.maxHp *= enemyHealthScale();
    e.hp = e.maxHp;
    e.damageMul = (1.0f + 0.08f * k) * run_.scale;
    actors_.push_back(e);
}

void WorldSim::enterInstance() {
    if (!dungeon_) return;
    const int key = run_.keyLevel;
    run_ = InstanceRun{};
    run_.active = true;
    run_.keyLevel = key;
    ground_.dungeon = dungeon_;
    telegraphs_.clear();
    actors_.erase(std::remove_if(actors_.begin() + 1, actors_.end(), [](const Actor& a) { return a.slot < 0 || a.faction != Faction::Player; }),
                  actors_.end());
    projectiles_.clear();
    zones_.clear();
    run_.partySize = party_.members();
    run_.scale = partyScale(run_.partySize);
    for (Actor& a : actors_) {
        a.instance = true;
        a.hp = a.maxHp;
        a.energy = a.maxEnergy;
        a.rad = 0;
        resetSkills(a);
        a.fx = {};
        abandonSkill(a);
        a.anim.action = Action::None;
        a.anim.velocity = {0, 0};
        a.anim.yaw = 0;
    }
    placePartyAtEntrance();
    run_.trashTotal = 0;
    for (size_t i = 0; i < dungeon_->packs.size(); ++i) {
        const PackSpawn& pk = dungeon_->packs[i];
        for (size_t m = 0; m < pk.members.size(); ++m) {
            const float a = float(m) / float(pk.members.size()) * 2 * PI;
            spawnInstanceActor(pk.members[m], pk.pos + Vec2{std::cos(a), std::sin(a)} * 1.6f, int(i), pk.look);
            run_.trashTotal += DungeonLayout::trashValue(pk.members[m]);
        }
    }
    run_.trashRequired = std::max(1, int(std::ceil(float(run_.trashTotal) * 0.85f)));
    spawnRaidBosses();
    run_.timeLimit = RAID_TIME_LIMIT + TIME_PER_PACK * float(dungeon_->packs.size());
}

void WorldSim::placePartyAtEntrance() {
    int k = 0;
    for (Actor& a : actors_) {
        if (!a.instance || a.faction != Faction::Player || a.external) continue;
        const int seat = k % PARTY_ROW;
        const float across = float((seat + 1) / 2) * (seat % 2 ? -1.0f : 1.0f) * PARTY_ROW_SPACING;
        const Vec2 at = dungeon_->entrance + Vec2{across, -float(k / PARTY_ROW) * PARTY_ROW_SPACING};
        a.anim.pos = {at.x, dungeon_->floorY, at.y};
        ++k;
    }
}

void WorldSim::leaveInstance() {
    if (!dungeon_) return;
    actors_.erase(std::remove_if(actors_.begin() + 1, actors_.end(), [](const Actor& a) { return a.instance && a.slot < 0; }), actors_.end());
    telegraphs_.clear();
    projectiles_.clear();
    zones_.clear();
    ground_.dungeon = nullptr;
    const Vec2 gate{std::sin(dungeon_->portalYaw), std::cos(dungeon_->portalYaw)}, side{gate.y, -gate.x};
    int k = 0;
    for (Actor& a : actors_) {
        if (a.external) continue;
        a.instance = false;
        const Vec2 out = dungeon_->portal + gate * (4.0f + float(k / 3) * 1.4f) + side * (k % 3 == 0 ? 0.0f : k % 3 == 1 ? -1.4f : 1.4f);
        a.anim.pos = {out.x, ground_.height(out.x, out.y, dungeon_->portalY), out.y};
        a.anim.yaw = dungeon_->portalYaw;
        a.hp = std::max(a.hp, 1.0f);
        if (a.anim.action == Action::Death) a.anim.action = Action::None;
        ++k;
    }
    run_.active = false;
    spawnTimer_ = 5.0f;
}

void WorldSim::engagePack(Actor& a) {
    a.engaged = true;
    if (a.pack < 0) return;
    for (Actor& o : actors_)
        if (o.instance && o.faction == Faction::Hostile && o.pack == a.pack && o.alive()) o.engaged = true;
}

void WorldSim::fight(Actor& a, Actor& t, float dt, float reach) {
    CharacterState& s = a.anim;
    a.target = t.id;
    a.attackCooldown -= dt;
    a.aiTimer -= dt;
    const Vec2 toT = flat(t.anim.pos) - flat(s.pos);
    const float dist = length(toT);
    const Vec2 dir = toT * (1.0f / std::max(dist, 1e-3f));
    Vec2 desired{0, 0};
    float maxSpeed = RUN;
    bool turn = true;
    const bool chase = dist > reach + 0.8f;
    if (chase) {
        desired = steer(a, flat(t.anim.pos));
    } else {
        const Vec2 side{-dir.y * a.strafeDir, dir.x * a.strafeDir};
        desired = side * 0.35f + dir * (dist > reach * 0.8f ? 0.5f : -0.25f);
        maxSpeed = WALK;
        turn = false;
        s.yaw += angleDiff(s.yaw, std::atan2(dir.x, dir.y)) * (1.0f - std::exp(-dt * 8.0f));
        if (a.aiTimer <= 0) {
            a.strafeDir = rng_.chance(0.5) ? 1.0f : -1.0f;
            a.aiTimer = float(rng_.range(1, 2.5));
        }
        if (s.action == Action::None && a.attackCooldown <= 0 && dist < reach) {
            a.combo = rng_.chance(0.3) ? 3 : 1;
            startAction(a, a.combo == 3 ? Action::Attack3 : Action::Attack1);
            a.attackCooldown = a.faction == Faction::Player ? float(rng_.range(0.7, 1.3)) : float(rng_.range(1.3, 2.4));
        }
    }
    busyMove(a, desired, maxSpeed, turn);
    moveActor(a, desired, maxSpeed, dt, turn);
    watchProgress(a, chase && s.action == Action::None && a.casting <= 0, dt);
}

void WorldSim::thinkEnemy(Actor& a, float dt) {
    CharacterState& s = a.anim;
    if (a.casting > 0 || a.fx.stunTime > 0) {
        if (a.casting > 0) a.casting -= dt;
        Vec2 d{0, 0};
        float sp = 0;
        bool turn = false;
        busyMove(a, d, sp, turn);
        moveActor(a, d, sp, dt, false);
        return;
    }
    if (!a.engaged) {
        const float home = length(a.home - flat(s.pos));
        if (a.evadeTime > 0) a.evadeTime -= dt;
        if (home < 1.0f) a.evadeTime = 0;
        if (a.evadeTime <= 0)
            for (const Actor& o : actors_)
                if (o.faction == Faction::Player && o.alive() && o.instance && dist2d(a, o) < 11.0f) {
                    engagePack(a);
                    break;
                }
        if (!a.engaged) {
            moveActor(a, home > 0.6f ? steer(a, a.home) : Vec2{0, 0}, home > 0.6f ? RUN : 0.0f, dt, home > 0.6f);
            watchProgress(a, home > 0.6f, dt);
            if (a.stuckTime > 8.0f) a.home = flat(s.pos), a.stuckTime = 0;
            return;
        }
    }
    Actor* t = pickEnemyTarget(a, 45.0f);
    if (!t || length(flat(s.pos) - a.home) > 42.0f || a.stuckTime > 5.0f) {
        a.engaged = false;
        evade(a);
        return;
    }
    if (a.kind == EnemyKind::Brute) {
        a.abilityTimer -= dt;
        if (a.abilityTimer <= 0 && s.action == Action::None && dist2d(a, *t) < 4.5f) {
            const Vec2 toT = flat(t->anim.pos) - flat(s.pos);
            s.yaw = std::atan2(toT.x, toT.y);
            Telegraph tg;
            tg.shape = Telegraph::Cone;
            tg.owner = a.id;
            tg.center = flat(s.pos);
            tg.yaw = s.yaw;
            tg.radius = 5.2f;
            tg.halfAngle = 0.62f;
            tg.windup = 1.3f;
            tg.amount = 34.0f * a.damageMul;
            telegraphs_.push_back(tg);
            a.casting = tg.windup;
            a.abilityTimer = float(rng_.range(5, 7.5));
            events_.push_back({CombatEvent::Telegraph, a.id, 0, 0, s.pos});
            return;
        }
    }
    fight(a, *t, dt, 2.1f * s.scale);
}

void WorldSim::updateTelegraphs(float dt) {
    const float impact = heavyImpact();
    for (Telegraph& t : telegraphs_) {
        if (const Actor* maker = find(t.owner); maker && maker->fx.stillTime > 0 && !steadfast(*maker)) continue;
        t.time += dt;
        t.center = t.center + t.drift * dt;
        t.yaw += t.spin * dt;
        t.swung += t.spin * dt;
        if (t.swing > 0 && t.swung * t.spin > 0 && std::abs(t.swung) >= t.swing) t.spin = -t.spin;
        if (t.soak) continue;
        if (!t.animStarted && !t.heal && t.windup - t.time <= impact) {
            if (Actor* o = find(t.owner); o && o->alive()) {
                startAction(*o, Action::Attack3);
                o->heavySwing = true;
            }
            t.animStarted = true;
        }
        float amount = t.amount;
        if (t.tick > 0) {
            if (t.time < t.arming || t.time > t.windup || (t.tickTimer += dt) < t.tick) continue;
            t.tickTimer -= t.tick;
            amount = t.amount * t.tick;
            if (!t.heal && t.arming <= 0) {
                const float ang = t.time * 7.31f + float(t.owner) * 1.7f, r = t.radius * (0.25f + 0.6f * std::fmod(t.time * 3.17f, 1.0f));
                const Vec2 c = t.center + Vec2{std::sin(ang), std::cos(ang)} * r;
                events_.push_back({CombatEvent::Blast, t.owner, 0, 0, {c.x, ground_.height(c.x, c.y), c.y}});
            }
        } else if (t.time < t.windup) {
            continue;
        }
        if (t.segment >= 0) {
            destroySegment(t.segment);
            continue;
        }
        if (t.destruction > 0) strikeStructures(t);
        if (t.pool.seconds > 0) spillPool(t);
        if (t.summon >= 0) pendingSpawns_.push_back({t.summon, t.center, summonTarget(t), true, themeOf(t.owner)});
        const Actor* owner = find(t.owner);
        const Vec3 from = owner ? owner->anim.pos : Vec3{t.center.x, 0, t.center.y};
        for (size_t i = 0; i < actors_.size(); ++i) {
            Actor& o = actors_[i];
            if (!o.alive() || o.instance != run_.active || !t.contains(flat(o.anim.pos))) continue;
            if (t.heal && o.faction == t.from) {
                if (Actor* h = find(t.owner)) heal(*h, o, amount);
                else o.hp = std::min(o.maxHp, o.hp + amount);
            } else if (!t.heal && o.faction != t.from) {
                const bool dodged = evading(o);
                damageFrom(t.owner, from, o, amount * (t.echo > 0 ? o.fx.exposure(ReliefFrom::Hazard) : 1.0f), 1.0f, false);
                if (!dodged) {
                    afflict(o, t.slow, t.slowTime, t.knockback, flat(from));
                    layCurse(o, t.curse, t.owner);
                }
                if (t.radiation > 0 && !dodged && partyMember(o)) o.rad = std::min(RAD_MAX, o.rad + t.radiation);
            }
        }
    }
    std::erase_if(telegraphs_, [](const Telegraph& t) { return !t.soak && t.time >= t.windup; });
}

void WorldSim::openChest() {
    run_.chestOpened = true;
    const int r = rng_.chance(0.08 + 0.04 * run_.keyLevel) ? 2 : rng_.chance(0.5) ? 1 : 0;
    const int ilvl = 100 + 4 * run_.keyLevel + 3 * r + rng_.intRange(0, 4);
    run_.loot = std::string(LOOT_NAMES[rng_.intRange(0, 4)]) + " (" + RARITY[r] + ", Stufe " + std::to_string(ilvl) + ")";
    gear_ = std::max(gear_, 1.0f + float(ilvl - 100) / 60.0f);
    actors_[0].damageMul = gear_;
}

void WorldSim::resetEnemy(Actor& a) {
    a.engaged = false;
    a.threat.clear();
    a.fx = {};
    a.hp = a.maxHp;
    a.casting = 0;
    a.stunned = 0;
    a.phase = 1;
    a.abilityStep = 0;
    a.evadeTime = a.stuckTime = 0;
    a.target = 0;
    a.anim.action = Action::None;
    a.anim.velocity = {0, 0};
    a.anim.pos = {a.home.x, dungeon_->floorY, a.home.y};
    if (a.kind == EnemyKind::Boss) a.abilityTimer = 3.0f, a.anim.yaw = PI;
}

Vec2 WorldSim::standableNear(const Actor& a, Vec2 want, Vec2 anchor) const {
    constexpr int RINGS = 8, SPOKES = 8;
    constexpr float RING_STEP = 0.8f;
    if (canStand(a, want.x, want.y)) return want;
    for (int ring = 1; ring <= RINGS; ++ring)
        for (int spoke = 0; spoke < SPOKES; ++spoke) {
            const float angle = float(spoke) * 2 * PI / float(SPOKES);
            const Vec2 p = want + Vec2{std::sin(angle), std::cos(angle)} * (float(ring) * RING_STEP);
            if (canStand(a, p.x, p.y)) return p;
        }
    return anchor;
}

void WorldSim::wipe() {
    run_.wipeTimer = -1;
    const Vec2 rally = respawnPoint();
    if (run_.bossEngaged) resetEncounter(run_.encounter);
    run_.bossEngaged = false;
    telegraphs_.clear();
    actors_.erase(std::remove_if(actors_.begin() + 1, actors_.end(), [](const Actor& a) { return a.pack == -2; }), actors_.end());
    int k = 0;
    for (Actor& a : actors_) {
        if (!a.instance) continue;
        if (a.faction == Faction::Player) {
            const Vec2 at = standableNear(a, rally + Vec2{float(k % 2) * 1.6f - 0.8f, float(k / 2) * -1.4f}, rally);
            ++k;
            a.hp = a.maxHp;
            a.energy = a.maxEnergy;
            a.rad = 0;
            a.anim.action = Action::None;
            a.anim.pos = {at.x, dungeon_->floorY, at.y};
        } else if (a.alive()) {
            resetEnemy(a);
        }
    }
}

bool WorldSim::updateWipe(float dt) {
    bool partyAlive = false;
    for (const Actor& a : actors_) partyAlive = partyAlive || (a.faction == Faction::Player && a.instance && a.alive());
    if (!partyAlive && run_.wipeTimer < 0) run_.wipeTimer = 4.0f;
    if (run_.wipeTimer < 0 || (run_.wipeTimer -= dt) >= 0) return false;
    wipe();
    return true;
}

void WorldSim::reviveFallen() {
    bool inCombat = run_.bossEngaged;
    for (const Actor& a : actors_) inCombat = inCombat || (a.instance && a.faction == Faction::Hostile && a.alive() && a.engaged);
    if (inCombat) return;
    const Actor& p = actors_[0];
    const Actor* anchor = p.alive() ? &p : nullptr;
    for (const Actor& a : actors_)
        if (!anchor && a.instance && partyMember(a) && a.alive()) anchor = &a;
    if (!anchor) return;
    const Vec3 at = anchor->anim.pos;
    for (Actor& a : actors_)
        if (a.instance && a.faction == Faction::Player && !a.alive() && a.deadTime > 6.0f) {
            a.hp = a.maxHp * 0.5f;
            a.anim.action = Action::None;
            const Vec2 spot = standableNear(a, Vec2{at.x + 0.8f, at.z - 0.8f}, Vec2{at.x, at.z});
            a.anim.pos = {spot.x, at.y, spot.y};
        }
}

void WorldSim::thinkInstanceActors(float dt) {
    const int heroId = actors_[0].id;
    for (size_t i = 0; i < actors_.size(); ++i) {
        if (!actors_[i].alive() || !actors_[i].instance || actors_[i].id == heroId) continue;
        if (actors_[i].faction == Faction::Player) {
            if (actors_[i].slot >= 0) {
                const Intent bi = botIntent(actors_[i], dt);
                applyIntent(actors_[i], bi, dt);
            }
            continue;
        }
        if (actors_[i].kind == EnemyKind::Boss) thinkRaidBoss(actors_[i], dt);
        else thinkEnemy(actors_[i], dt);
        updateCombat(actors_[i], dt);
    }
}

void WorldSim::completeRun() {
    if (!run_.bossDead || run_.completed) return;
    run_.completed = true;
    run_.inTime = run_.elapsed <= run_.timeLimit;
    run_.keyChange = run_.inTime ? (run_.elapsed < run_.timeLimit * 0.7f ? 2 : 1) : 0;
    run_.keyLevel += run_.keyChange;
    telegraphs_.clear();
    const int heroId = actors_[0].id;
    for (Actor& a : actors_)
        if (a.instance && a.faction == Faction::Hostile && a.alive()) damageFrom(heroId, a.anim.pos, a, a.hp + 1, 0.0f, false);
}

void WorldSim::updateInstance(float dt, const PlayerInput& in) {
    if (!run_.completed) run_.elapsed += dt;
    updatePlayer(actors_[0], in, dt);
    if (updateWipe(dt)) return;
    reviveFallen();
    thinkInstanceActors(dt);
    updateTelegraphs(dt);
    updateRaid(dt);
    completeRun();
}

}
