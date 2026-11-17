// Keystone dungeon runs: party of AI companions, trash packs, telegraphs, scripted boss, loot.
// Part of WorldSim (see world_sim.hpp); kept separate from the open-world simulation.
#include <algorithm>
#include <cmath>

#include "game/sim/world_sim.hpp"

#include "game/content/characters.hpp"
#include "game/content/items.hpp"

namespace game {
using namespace mm;

namespace {
constexpr float WALK = 1.9f, RUN = 4.2f, SPRINT = 6.6f;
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

float threat(const Actor& a) {
    switch (a.role) {
        case Role::Vanguard: return 3.5f;
        case Role::Hero: return 1.6f;
        case Role::Striker: return 1.2f;
        default: return 1.0f;
    }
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
    e.maxHp *= 1.0f + 0.12f * k;
    e.hp = e.maxHp;
    e.damageMul = 1.0f + 0.08f * k;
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
    actors_.erase(actors_.begin() + 1, actors_.end());  // the open world is gone while inside
    Actor& p = actors_[0];
    p.instance = true;
    p.hp = p.maxHp;
    p.stamina = p.maxStamina;
    p.anim.action = Action::None;
    p.anim.pos = {dungeon_->entrance.x, dungeon_->floorY, dungeon_->entrance.y};
    p.anim.yaw = 0;
    p.anim.velocity = {0, 0};

    // party: three companions whose role comes from their kit
    struct Comp {
        const char* name;
        Role role;
        float hp, dmg;
        Vec2 offset;
    };
    const Comp comps[3] = {{"Konstanze", Role::Vanguard, 240, 0.75f, {1.4f, 1.2f}},   // city-watch enforcer, riot shield
                           {"Salbei", Role::Mender, 140, 0.6f, {-1.4f, -1.0f}},      // ratfolk apothecary
                           {"Ventil", Role::Striker, 150, 1.1f, {1.4f, -1.0f}}};    // brass errand automaton
    for (const Comp& c : comps) {
        Actor a;
        a.id = nextId_++;
        a.faction = Faction::Player;
        a.role = c.role;
        a.name = c.name;
        a.instance = true;
        a.maxHp = a.hp = c.hp;
        a.damageMul = c.dmg;
        a.armor = float(equipmentStats(archetypeAppearance(c.role == Role::Vanguard ? Archetype::Vanguard
                                                           : c.role == Role::Mender ? Archetype::Mender
                                                                                    : Archetype::Striker)).armor);
        a.abilityTimer = 2.0f;
        a.anim.pos = {p.anim.pos.x + c.offset.x, dungeon_->floorY, p.anim.pos.z + c.offset.y};
        actors_.push_back(a);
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
    actors_.erase(std::remove_if(actors_.begin() + 1, actors_.end(), [](const Actor& a) { return a.instance; }), actors_.end());
    telegraphs_.clear();
    Actor& p = actors_[0];
    p.instance = false;
    ground_.dungeon = nullptr;
    const Vec2 out = dungeon_->portal + Vec2{0, -4.0f};
    p.anim.pos = {out.x, ground_.height(out.x, out.y), out.y};
    p.anim.yaw = PI;
    p.hp = std::max(p.hp, 1.0f);
    run_.active = false;
    spawnTimer_ = 5.0f;
}

void WorldSim::engagePack(Actor& a) {
    a.engaged = true;
    if (a.pack < 0) return;
    for (Actor& o : actors_)
        if (o.instance && o.faction == Faction::Hostile && o.pack == a.pack && o.alive()) o.engaged = true;
}

Actor* WorldSim::pickEnemyTarget(const Actor& a, float range) {
    Actor* best = nullptr;
    float bestScore = 0;
    for (Actor& o : actors_) {
        if (o.faction == a.faction || !o.alive() || !o.instance) continue;
        const float d = dist2d(a, o);
        if (d > range) continue;
        float s = threat(o) / (1.0f + d * 0.12f);
        if (o.id == a.lastAttacker) s += 0.8f;
        if (o.id == a.target) s += 0.5f;  // stickiness
        if (s > bestScore) bestScore = s, best = &o;
    }
    return best;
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
    if (dist > reach + 0.8f) {
        desired = dir;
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
}

bool WorldSim::escapeTelegraphs(Actor& a, float dt) {
    const Vec2 p = flat(a.anim.pos);
    for (const Telegraph& t : telegraphs_) {
        if (t.heal || t.from == a.faction || !t.contains(p)) continue;
        const float left = t.windup - t.time;
        Vec2 dir;
        if (t.shape == Telegraph::Ring) {
            dir = t.center - p;  // the safe spot is inside the ring
        } else if (t.shape == Telegraph::Cone) {
            const Vec2 axis{std::sin(t.yaw), std::cos(t.yaw)};
            const Vec2 side{-axis.y, axis.x};
            dir = dot(p - t.center, side) >= 0 ? side : side * -1.0f;
        } else {
            dir = p - t.center;
            if (length(dir) < 0.2f) dir = {std::sin(a.anim.yaw + 1.5f), std::cos(a.anim.yaw + 1.5f)};
        }
        dir = dir * (1.0f / std::max(length(dir), 1e-3f));
        CharacterState& s = a.anim;
        if (left < 0.5f && s.action == Action::None && a.stamina > 22) {  // too late to walk: roll through
            s.yaw = std::atan2(dir.x, dir.y);
            startAction(a, Action::Dodge);
        }
        Vec2 desired = dir;
        float maxSpeed = RUN;
        bool turn = true;
        busyMove(a, desired, maxSpeed, turn);
        moveActor(a, desired, maxSpeed, dt, turn);
        return true;
    }
    return false;
}

void WorldSim::thinkEnemy(Actor& a, float dt) {
    CharacterState& s = a.anim;
    if (a.casting > 0) {  // brute slam wind-up: plant feet, face the target
        a.casting -= dt;
        Vec2 d{0, 0};
        float sp = 0;
        bool turn = false;
        busyMove(a, d, sp, turn);
        moveActor(a, d, sp, dt, false);
        return;
    }
    if (!a.engaged) {
        for (const Actor& o : actors_)
            if (o.faction == Faction::Player && o.alive() && o.instance && dist2d(a, o) < 11.0f) {
                engagePack(a);
                break;
            }
        moveActor(a, {0, 0}, 0, dt, false);
        return;
    }
    Actor* t = pickEnemyTarget(a, 45.0f);
    if (!t || length(flat(s.pos) - a.home) > 42.0f) {  // leash: walk home, full health
        a.engaged = false;
        a.hp = a.maxHp;
        a.target = 0;
        const Vec2 d = a.home - flat(s.pos);
        if (length(d) > 0.5f) moveActor(a, d * (1.0f / length(d)), RUN, dt, true);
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

void WorldSim::thinkCompanion(Actor& a, float dt) {
    CharacterState& s = a.anim;
    Actor& p = actors_[0];
    if (escapeTelegraphs(a, dt)) return;

    // enemies fighting near the hero
    Actor* nearest = nullptr;
    Actor* weakest = nullptr;
    Actor* peel = nullptr;
    float dn = 1e9f, wk = 2, pd = 1e9f;
    bool combat = false;
    for (Actor& o : actors_) {
        if (o.faction != Faction::Hostile || !o.alive() || !o.engaged || !o.instance) continue;
        if (dist2d(o, p) > 24.0f) continue;
        combat = true;
        const float d = dist2d(a, o);
        if (d < dn) dn = d, nearest = &o;
        const float k = o.hp / o.maxHp;
        if (k < wk && d < 16) wk = k, weakest = &o;
        // vanguard: take enemies off the squishies, bosses and brutes first
        const float prio = d - (o.kind != EnemyKind::Warrior ? 8.0f : 0.0f) - (o.target != a.id ? 4.0f : 0.0f);
        if (prio < pd) pd = prio, peel = &o;
    }

    if (a.role == Role::Mender) {
        a.abilityTimer -= dt;
        bool hurt = false;
        for (const Actor& o : actors_)
            if (o.faction == Faction::Player && o.alive() && o.instance && o.hp < o.maxHp * 0.8f && dist2d(a, o) < 12.0f) hurt = true;
        if (a.abilityTimer <= 0 && hurt && s.action == Action::None) {
            Telegraph h;
            h.shape = Telegraph::Circle;
            h.from = Faction::Player;
            h.heal = true;
            h.owner = a.id;
            h.center = flat(s.pos);
            h.radius = 9.0f;
            h.windup = 0.9f;
            h.amount = 42.0f;
            h.animStarted = true;
            telegraphs_.push_back(h);
            a.abilityTimer = 7.0f;
            events_.push_back({CombatEvent::Telegraph, a.id, 0, 0, s.pos});
        }
    }

    s.blocking += ((a.role == Role::Vanguard && combat && s.action == Action::None && peel && peel->anim.action != Action::None &&
                            dist2d(a, *peel) < 3.5f
                        ? 1.0f
                        : 0.0f) -
                   s.blocking) *
                  (1.0f - std::exp(-dt * 10.0f));

    Actor* t = nullptr;
    if (combat) {
        switch (a.role) {
            case Role::Vanguard: t = peel; break;
            case Role::Striker: t = weakest ? weakest : nearest; break;
            default: t = dn < 7.0f ? nearest : nullptr; break;  // mender only swings at what reaches her
        }
    }
    if (t) {
        fight(a, *t, dt, 2.0f);
        return;
    }
    // follow the hero in formation (mender keeps her distance in combat)
    const float side = a.role == Role::Vanguard ? 1.0f : a.role == Role::Striker ? -1.0f : 0.0f;
    const float back = a.role == Role::Mender ? (combat ? 6.0f : 2.4f) : 1.6f;
    const Vec2 fwd{std::sin(p.anim.yaw), std::cos(p.anim.yaw)}, right{fwd.y, -fwd.x};
    Vec2 goal = flat(p.anim.pos) - fwd * back + right * (side * 1.6f);
    if (!dungeon_->walkable(goal.x, goal.y, ACTOR_RADIUS)) goal = flat(p.anim.pos) - fwd * 1.0f;
    const Vec2 d = goal - flat(s.pos);
    const float dist = length(d);
    if (dist > 45.0f) {  // hopelessly stuck behind geometry: catch up
        s.pos = {goal.x, ground_.height(goal.x, goal.y), goal.y};
        return;
    }
    Vec2 desired = dist > 0.6f ? d * (1.0f / dist) : Vec2{0, 0};
    float maxSpeed = dist > 9.0f ? SPRINT : dist > 2.5f ? RUN : WALK;
    bool turn = true;
    busyMove(a, desired, maxSpeed, turn);
    moveActor(a, desired, maxSpeed, dt, turn);
    if (dist < 0.6f && s.action == Action::None) s.yaw += angleDiff(s.yaw, p.anim.yaw) * (1.0f - std::exp(-dt * 4.0f));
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
        if (t.time < t.windup) continue;
        const Actor* owner = find(t.owner);
        const Vec3 from = owner ? owner->anim.pos : Vec3{t.center.x, 0, t.center.y};
        for (size_t i = 0; i < actors_.size(); ++i) {
            Actor& o = actors_[i];
            if (!o.alive() || !o.instance || !t.contains(flat(o.anim.pos))) continue;
            if (t.heal && o.faction == t.from) {
                const float before = o.hp;
                o.hp = std::min(o.maxHp, o.hp + t.amount);
                if (o.hp > before) events_.push_back({CombatEvent::Heal, t.owner, o.id, o.hp - before, o.anim.pos + Vec3{0, 1.8f, 0}});
            } else if (!t.heal && o.faction != t.from) {
                damageFrom(t.owner, from, o, t.amount, false);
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
            a.stamina = a.maxStamina;
            a.anim.action = Action::None;
            a.anim.pos = {at.x, dungeon_->floorY, at.y};
        } else if (a.alive()) {  // surviving enemies reset
            a.engaged = false;
            a.hp = a.maxHp;
            a.casting = 0;
            a.phase = 1;
            a.abilityStep = 0;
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
        if (actors_[i].faction == Faction::Player) thinkCompanion(actors_[i], dt);
        else if (actors_[i].kind == EnemyKind::Boss) thinkBoss(actors_[i], dt);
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
            if (a.instance && a.faction == Faction::Hostile && a.alive()) damageFrom(heroId, a.anim.pos, a, a.hp + 1, false);
    }
}

}  // namespace game
