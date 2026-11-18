// Keystone dungeon runs: party of AI companions, trash packs, telegraphs, scripted boss, loot.
// Part of WorldSim (see world_sim.hpp); kept separate from the open-world simulation.
#include <algorithm>
#include <cmath>

#include "game/sim/world_sim.hpp"

namespace game {
using namespace mm;

namespace {
constexpr float WALK = 1.9f, RUN = 4.2f;  // enemies (the party: PLAYER_RUN / PLAYER_SPRINT)
constexpr float ACTOR_RADIUS = 0.38f;
float angleDiff(float a, float b) { return std::remainder(b - a, 2 * PI); }
Vec2 flat(Vec3 p) { return {p.x, p.z}; }
float dist2d(const Actor& a, const Actor& b) { return length(flat(a.anim.pos) - flat(b.anim.pos)); }

/** Seconds from the start of a heavy swing (Attack3) until its blade connects. */
float heavyImpact() {
    static const float t = [] {
        for (int i = 0; i <= 100; ++i)
            if (inHitWindow(Action::Attack3, float(i) / 100.0f)) return float(i) / 100.0f * actionDuration(Action::Attack3);
        return actionDuration(Action::Attack3) * 0.5f;
    }();
    return t;
}

// Undercity trash: rogue steam automatons, scrap constructs, sewer ratfolk gangs, pipe-gang thugs
struct TrashType {
    const char* name;
    int look;  // Actor::look
};
const TrashType TRASH[] = {{"Rostlaeufer", 0}, {"Schrottkonstrukt", 0}, {"Kanalratte", 1}, {"Rohrbanden-Schlaeger", 2}};
const char* LOOT_NAMES[] = {"Druckklinge", "Kolbenbrecher", "Ventilsaebel", "Kesselschneide", "Messingrapier"};
const char* RARITY[] = {"ungewoehnlich", "selten", "episch"};
}  // namespace

bool Telegraph::contains(Vec2 p) const {
    const Vec2 d = p - center;
    const float r = length(d);
    switch (shape) {
        case Circle: return r <= radius;
        case Ring: return r <= radius && r >= inner;
        case Cone: return r <= radius && std::abs(angleDiff(yaw, std::atan2(d.x, d.y))) <= halfAngle;
    }
    return false;
}

void WorldSim::setDungeon(const DungeonLayout* d) {
    dungeon_ = d;
    ground_.dungeon = run_.active ? d : nullptr;  // the works are buried: their floor only counts inside
    // room graph: rooms that overlap or touch along at least a body's width are joined by a doorway
    roomLinks_.assign(d ? d->rooms.size() : 0, {});
    if (!d) return;
    for (size_t i = 0; i < d->rooms.size(); ++i)
        for (size_t j = i + 1; j < d->rooms.size(); ++j) {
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
    auto roomOf = [&](Vec2 p) {
        for (size_t i = 0; i < rooms.size(); ++i)
            if (rooms[i].r.contains(p.x, p.y, -0.01f)) return int(i);
        return -1;
    };
    const int src = roomOf(from), dst = roomOf(to);
    if (src < 0 || dst < 0 || src == dst || rooms[size_t(dst)].r.contains(from.x, from.y, 0.2f)) return to;
    // breadth-first over the rooms (a few dozen; scratch vectors, no allocation once warm)
    roomPrev_.assign(rooms.size(), -2);
    roomQueue_.clear();
    roomQueue_.push_back(src);
    roomPrev_[size_t(src)] = -1;
    for (size_t q = 0; q < roomQueue_.size() && roomPrev_[size_t(dst)] == -2; ++q)
        for (const RoomLink& l : roomLinks_[size_t(roomQueue_[q])])
            if (roomPrev_[size_t(l.room)] == -2) roomPrev_[size_t(l.room)] = roomQueue_[q], roomQueue_.push_back(l.room);
    if (roomPrev_[size_t(dst)] == -2) return to;  // not connected (sealed off): straight on
    // the chain dst <- ... <- src; aim at the doorway out of the last room on it that we already stand well inside
    roomQueue_.clear();
    for (int r = dst; r >= 0; r = roomPrev_[size_t(r)]) roomQueue_.push_back(r);
    std::reverse(roomQueue_.begin(), roomQueue_.end());  // src ... dst
    size_t k = 0;
    while (k + 1 < roomQueue_.size() && rooms[size_t(roomQueue_[k + 1])].r.contains(from.x, from.y, 0.2f)) ++k;
    if (k + 1 >= roomQueue_.size()) return to;
    const int here = roomQueue_[k], next = roomQueue_[k + 1];
    for (const RoomLink& l : roomLinks_[size_t(here)])
        if (l.room == next) {
            // a step through the doorway: its centre lies on the edge, aim a little into the next room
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

bool WorldSim::canStand(const Actor& a, float x, float z) const {
    if (!dungeon_) return true;
    if (run_.active && a.instance) {
        if (!dungeon_->walkable(x, z, ACTOR_RADIUS)) return false;
        const bool sealed = run_.sealed || (run_.bossEngaged && !run_.bossDead);
        return !(sealed && dungeon_->seal.contains(x, z, -ACTOR_RADIUS));
    }
    return length(Vec2{x, z} - dungeon_->portal) > 1.6f + ACTOR_RADIUS;  // the lift headframe; the works are buried below
}

bool WorldSim::nearPortal() const {
    return dungeon_ && !run_.active && length(flat(actors_[0].anim.pos) - dungeon_->portal) < 4.5f;
}

bool WorldSim::nearChest() const {
    return dungeon_ && run_.active && run_.bossDead && length(flat(actors_[0].anim.pos) - dungeon_->bossPos) < 3.5f;
}

void WorldSim::spawnInstanceActor(EnemyKind kind, Vec2 at, int pack) {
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
            e.maxHp = 190;
            e.anim.scale = 1.32f;
            break;
        case EnemyKind::Boss:
            e.name = "Agathe Kesselrauch, die Druckmeisterin";
            e.maxHp = 2600;
            e.anim.scale = 1.75f;
            e.anim.yaw = PI;
            e.abilityTimer = 3.0f;
            break;
        default: {
            const TrashType& t = TRASH[rng_.intRange(0, 3)];
            e.name = t.name;
            e.look = t.look;
            e.maxHp = 75;
            e.anim.scale = 0.98f + 0.06f * float(rng_.next());
            break;
        }
    }
    e.maxHp *= (1.0f + 0.12f * k) * run_.scale;  // key level and party size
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
    // the open world is gone while inside; the party comes along (bots stay in their seats)
    actors_.erase(std::remove_if(actors_.begin() + 1, actors_.end(), [](const Actor& a) { return a.slot < 0 || a.faction != Faction::Player; }),
                  actors_.end());
    projectiles_.clear();
    run_.partySize = party_.members();
    run_.scale = partyScale(run_.partySize);
    int k = 0;
    for (Actor& a : actors_) {
        a.instance = true;
        a.hp = a.maxHp;
        a.energy = a.maxEnergy;
        a.cooldown = {};
        a.fx = {};
        a.castSkill = -1;
        a.dashTime = 0;
        a.anim.action = Action::None;
        a.anim.velocity = {0, 0};
        a.anim.yaw = 0;
        const Vec2 off = k == 0 ? Vec2{0, 0} : Vec2{float(k % 2) * 2.8f - 1.4f, k <= 2 ? 1.2f : -1.0f};
        a.anim.pos = {dungeon_->entrance.x + off.x, dungeon_->floorY, dungeon_->entrance.y + off.y};
        ++k;
    }
    run_.trashTotal = 0;
    for (size_t i = 0; i < dungeon_->packs.size(); ++i) {
        const PackSpawn& pk = dungeon_->packs[i];
        for (size_t m = 0; m < pk.members.size(); ++m) {
            const float a = float(m) / float(pk.members.size()) * 2 * PI;
            spawnInstanceActor(pk.members[m], pk.pos + Vec2{std::cos(a), std::sin(a)} * 1.6f, int(i));
            run_.trashTotal += DungeonLayout::trashValue(pk.members[m]);
        }
    }
    run_.trashRequired = std::max(1, int(std::ceil(float(run_.trashTotal) * 0.85f)));
    spawnInstanceActor(EnemyKind::Boss, dungeon_->bossPos, -1);
    run_.bossId = actors_.back().id;
    run_.timeLimit = 9 * 60.0f + 30.0f * float(dungeon_->packs.size());
}

void WorldSim::leaveInstance() {
    if (!dungeon_) return;
    actors_.erase(std::remove_if(actors_.begin() + 1, actors_.end(), [](const Actor& a) { return a.instance && a.slot < 0; }), actors_.end());
    telegraphs_.clear();
    projectiles_.clear();
    ground_.dungeon = nullptr;
    // the party rides up together and steps out through the headframe's gate (portalYaw), rows of three
    const Vec2 gate{std::sin(dungeon_->portalYaw), std::cos(dungeon_->portalYaw)}, side{gate.y, -gate.x};
    int k = 0;
    for (Actor& a : actors_) {
        if (a.external) continue;  // NPC guards are not part of the run
        a.instance = false;
        const Vec2 out = dungeon_->portal + gate * (4.0f + float(k / 3) * 1.4f) + side * (k % 3 == 0 ? 0.0f : k % 3 == 1 ? -1.4f : 1.4f);  // the player in the middle
        a.anim.pos = {out.x, ground_.height(out.x, out.y), out.y};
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
    if (a.casting > 0 || a.fx.stunTime > 0) {  // brute slam wind-up: plant feet, face the target; stunned: just stand
        if (a.casting > 0) a.casting -= dt;
        Vec2 d{0, 0};
        float sp = 0;
        bool turn = false;
        busyMove(a, d, sp, turn);
        moveActor(a, d, sp, dt, false);
        return;
    }
    if (!a.engaged) {
        // after a leash: run home through the doorways (not straight into the nearest wall), deaf to the party
        // until there; it used to stop dead one step after letting go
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
            if (a.stuckTime > 8.0f) a.home = flat(s.pos), a.stuckTime = 0;  // nowhere to go: this is home now
            return;
        }
    }
    Actor* t = pickEnemyTarget(a, 45.0f);
    // leash: too far from home, nobody to fight, or no way to the target for a while (a wall, a sealed door)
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

void WorldSim::thinkBoss(Actor& a, float dt) {
    CharacterState& s = a.anim;
    if (!run_.bossEngaged) {
        s.yaw += angleDiff(s.yaw, PI) * (1.0f - std::exp(-dt * 2.0f));
        moveActor(a, {0, 0}, 0, dt, false);
        return;
    }
    a.engaged = true;
    Actor* t = pickEnemyTarget(a, 80.0f);
    if (!t) return;
    // phase 2 at half health: adds and the scalding steam ring (safe only close to her)
    if (a.phase == 1 && a.hp < a.maxHp * 0.5f) {
        a.phase = 2;
        const Rect& ar = dungeon_->bossArena;
        for (int k = 0; k < 2; ++k) {
            spawnInstanceActor(EnemyKind::Warrior, {k ? ar.x1 - 3.0f : ar.x0 + 3.0f, ar.center().y}, -2);
            actors_.back().engaged = true;
        }
        Telegraph tg;  // spawnInstanceActor may reallocate actors_: use ids/positions only from here on
        tg.shape = Telegraph::Ring;
        tg.owner = run_.bossId;
        Actor* boss = find(run_.bossId);
        tg.center = flat(boss->anim.pos);
        tg.inner = 4.5f;
        tg.radius = 17.0f;
        tg.windup = 3.0f;
        tg.amount = 55.0f * boss->damageMul;
        telegraphs_.push_back(tg);
        boss->casting = tg.windup;
        boss->abilityTimer = 4.0f;
        events_.push_back({CombatEvent::Telegraph, boss->id, 0, 0, boss->anim.pos});
        return;
    }
    if (a.casting > 0) {
        a.casting -= dt;
        // keep facing the target while channelling a cleave
        const Vec2 toT = flat(t->anim.pos) - flat(s.pos);
        Vec2 d{0, 0};
        float sp = 0;
        bool turn = false;
        busyMove(a, d, sp, turn);
        moveActor(a, d, sp, dt, false);
        (void)toT;
        return;
    }
    a.abilityTimer -= dt;
    if (a.abilityTimer <= 0 && s.action == Action::None) {
        const int step = a.abilityStep++ % (a.phase == 1 ? 3 : 4);
        const float dmg = a.damageMul;
        auto cast = [&](Telegraph tg) {
            tg.owner = a.id;
            telegraphs_.push_back(tg);
            a.casting = std::max(a.casting, tg.windup);
        };
        Telegraph tg;
        tg.center = flat(s.pos);
        switch (step) {
            case 0: {  // cleave at the current target
                const Vec2 toT = flat(t->anim.pos) - flat(s.pos);
                s.yaw = std::atan2(toT.x, toT.y);
                tg.shape = Telegraph::Cone;
                tg.yaw = s.yaw;
                tg.radius = 8.5f;
                tg.halfAngle = 0.8f;
                tg.windup = 1.6f;
                tg.amount = 48.0f * dmg;
                cast(tg);
                break;
            }
            case 1:  // pressure nova: get away from her
                tg.shape = Telegraph::Circle;
                tg.radius = 8.5f;
                tg.windup = 2.4f;
                tg.amount = 60.0f * dmg;
                cast(tg);
                break;
            case 2:  // steam eruptions under every party member: spread out and move
                for (const Actor& o : actors_)
                    if (o.faction == Faction::Player && o.alive() && o.instance) {
                        Telegraph e;
                        e.shape = Telegraph::Circle;
                        e.center = flat(o.anim.pos);
                        e.radius = 3.2f;
                        e.windup = 1.9f;
                        e.amount = 38.0f * dmg;
                        e.animStarted = true;  // no swing for remote eruptions
                        e.owner = a.id;
                        telegraphs_.push_back(e);
                    }
                a.casting = 1.0f;
                break;
            default:  // phase 2: scalding steam ring again
                tg.shape = Telegraph::Ring;
                tg.inner = 4.0f;
                tg.radius = 17.0f;
                tg.windup = 2.8f;
                tg.amount = 50.0f * dmg;
                cast(tg);
                break;
        }
        a.abilityTimer = a.phase == 1 ? 6.0f : 4.6f;
        events_.push_back({CombatEvent::Telegraph, a.id, 0, 0, s.pos});
        return;
    }
    fight(a, *t, dt, 3.6f);
}

void WorldSim::updateTelegraphs(float dt) {
    const float impact = heavyImpact();
    for (Telegraph& t : telegraphs_) {
        t.time += dt;
        if (!t.animStarted && !t.heal && t.windup - t.time <= impact) {
            if (Actor* o = find(t.owner); o && o->alive()) {
                startAction(*o, Action::Attack3);
                o->heavySwing = true;
            }
            t.animStarted = true;
        }
        float amount = t.amount;
        if (t.tick > 0) {  // lasting area (heal mist): applies every tick while it lasts
            if (t.time > t.windup || (t.tickTimer += dt) < t.tick) continue;
            t.tickTimer -= t.tick;
            amount = t.amount * t.tick;
            if (!t.heal) {  // Sperrfeuer: one shell lands somewhere in the circle (a pure function of the zone's clock)
                const float ang = t.time * 7.31f + float(t.owner) * 1.7f, r = t.radius * (0.25f + 0.6f * std::fmod(t.time * 3.17f, 1.0f));
                const Vec2 c = t.center + Vec2{std::sin(ang), std::cos(ang)} * r;
                events_.push_back({CombatEvent::Blast, t.owner, 0, 0, {c.x, ground_.height(c.x, c.y), c.y}});
            }
        } else if (t.time < t.windup) {
            continue;
        }
        const Actor* owner = find(t.owner);
        const Vec3 from = owner ? owner->anim.pos : Vec3{t.center.x, 0, t.center.y};
        for (size_t i = 0; i < actors_.size(); ++i) {
            Actor& o = actors_[i];
            if (!o.alive() || o.instance != run_.active || !t.contains(flat(o.anim.pos))) continue;
            if (t.heal && o.faction == t.from) {
                if (Actor* h = find(t.owner)) heal(*h, o, amount);
                else o.hp = std::min(o.maxHp, o.hp + amount);
            } else if (!t.heal && o.faction != t.from) {
                damageFrom(t.owner, from, o, amount, 1.0f, false);
            }
        }
    }
    std::erase_if(telegraphs_, [](const Telegraph& t) { return t.time >= t.windup; });
}

void WorldSim::openChest() {
    run_.chestOpened = true;
    const int r = rng_.chance(0.08 + 0.04 * run_.keyLevel) ? 2 : rng_.chance(0.5) ? 1 : 0;
    const int ilvl = 100 + 4 * run_.keyLevel + 3 * r + rng_.intRange(0, 4);
    run_.loot = std::string(LOOT_NAMES[rng_.intRange(0, 4)]) + " (" + RARITY[r] + ", Stufe " + std::to_string(ilvl) + ")";
    gear_ = std::max(gear_, 1.0f + float(ilvl - 100) / 60.0f);
    actors_[0].damageMul = gear_;
}

void WorldSim::wipe() {
    run_.wipeTimer = -1;
    run_.bossEngaged = false;
    telegraphs_.clear();
    actors_.erase(std::remove_if(actors_.begin() + 1, actors_.end(), [](const Actor& a) { return a.pack == -2; }), actors_.end());
    int k = 0;
    for (Actor& a : actors_) {
        if (!a.instance) continue;
        if (a.faction == Faction::Player) {  // everyone back to the entrance, alive
            const Vec2 at = dungeon_->entrance + Vec2{float(k % 2) * 1.6f - 0.8f, float(k / 2) * -1.4f};
            ++k;
            a.hp = a.maxHp;
            a.energy = a.maxEnergy;
            a.anim.action = Action::None;
            a.anim.pos = {at.x, dungeon_->floorY, at.y};
        } else if (a.alive()) {  // surviving enemies reset
            a.engaged = false;
            a.threat.clear();
            a.fx = {};
            a.hp = a.maxHp;
            a.casting = 0;
            a.phase = 1;
            a.abilityStep = 0;
            a.evadeTime = a.stuckTime = 0;
            a.anim.action = Action::None;
            a.anim.pos = {a.home.x, dungeon_->floorY, a.home.y};
            if (a.kind == EnemyKind::Boss) a.abilityTimer = 3.0f;
        }
    }
}

void WorldSim::updateInstance(float dt, const PlayerInput& in) {
    if (!run_.completed) run_.elapsed += dt;
    Actor& p = actors_[0];
    updatePlayer(p, in, dt);

    bool partyAlive = false;
    for (const Actor& a : actors_) partyAlive = partyAlive || (a.faction == Faction::Player && a.instance && a.alive());
    if (!partyAlive && run_.wipeTimer < 0) run_.wipeTimer = 4.0f;
    if (run_.wipeTimer >= 0 && (run_.wipeTimer -= dt) < 0) {
        wipe();
        return;
    }
    // the hero gets back up at the entrance; companions are revived once the fight is over
    bool inCombat = false;
    for (const Actor& a : actors_) inCombat = inCombat || (a.instance && a.faction == Faction::Hostile && a.alive() && a.engaged);
    if (!p.alive() && p.deadTime > 6.0f && partyAlive) {
        p.hp = p.maxHp * 0.6f;
        p.anim.action = Action::None;
        p.anim.pos = {dungeon_->entrance.x, dungeon_->floorY, dungeon_->entrance.y};
    }
    for (Actor& a : actors_)
        if (a.instance && a.faction == Faction::Player && a.id != p.id && !a.alive() && a.deadTime > 8.0f && !inCombat && p.alive()) {
            a.hp = a.maxHp * 0.5f;
            a.anim.action = Action::None;
            a.anim.pos = p.anim.pos + Vec3{0.8f, 0, -0.8f};
        }

    const int heroId = p.id;
    // index loop: the boss spawns adds in phase 2, which may reallocate actors_
    for (size_t i = 0; i < actors_.size(); ++i) {
        if (!actors_[i].alive() || !actors_[i].instance || actors_[i].id == heroId) continue;
        if (actors_[i].faction == Faction::Player) {
            if (actors_[i].slot >= 0) {  // bots: brain -> intent -> the same path the player's input takes
                const Intent bi = botIntent(actors_[i], dt);
                applyIntent(actors_[i], bi, dt);
            }
            continue;  // applyIntent ran updateCombat already
        } else if (actors_[i].kind == EnemyKind::Boss) thinkBoss(actors_[i], dt);
        else thinkEnemy(actors_[i], dt);
        updateCombat(actors_[i], dt);
    }
    updateTelegraphs(dt);

    if (run_.sealed && run_.trash >= run_.trashRequired) run_.sealed = false;
    if (!run_.sealed && !run_.bossEngaged && !run_.bossDead) {
        for (const Actor& a : actors_)
            if (a.faction == Faction::Player && a.instance && a.alive() && dungeon_->bossArena.contains(a.anim.pos.x, a.anim.pos.z, 1.5f)) {
                run_.bossEngaged = true;
                break;
            }
        if (run_.bossEngaged)  // the barrier closes: stragglers are pulled in
            for (Actor& a : actors_)
                if (a.faction == Faction::Player && a.instance && a.alive() && !dungeon_->bossArena.contains(a.anim.pos.x, a.anim.pos.z, 1.0f)) {
                    const Vec2 in2 = dungeon_->seal.center() + (dungeon_->bossPos - dungeon_->seal.center()) * 0.15f;
                    a.anim.pos = {in2.x, dungeon_->floorY, in2.y};
                }
    }
    if (run_.bossDead && !run_.completed) {
        run_.completed = true;
        run_.inTime = run_.elapsed <= run_.timeLimit;
        run_.keyChange = run_.inTime ? (run_.elapsed < run_.timeLimit * 0.7f ? 2 : 1) : 0;
        run_.keyLevel += run_.keyChange;
        telegraphs_.clear();
        for (Actor& a : actors_)  // her remaining crew gives up with her
            if (a.instance && a.faction == Faction::Hostile && a.alive()) damageFrom(heroId, a.anim.pos, a, a.hp + 1, 0.0f, false);
    }
}

}  // namespace game
