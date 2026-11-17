#include "game/sim/world_sim.hpp"

#include <algorithm>
#include <cmath>

#include "game/content/city.hpp"

namespace game {
using namespace mm;

namespace {
constexpr float WALK = 1.9f, RUN = 4.2f, SPRINT = 6.6f;
constexpr float ACTOR_RADIUS = 0.38f;
float angleDiff(float a, float b) { return std::remainder(b - a, 2 * PI); }
const char* STREET_NAMES[] = {"Strassenraeuber", "Rohrbandit", "Schrotthund", "Bandenhauptmann"};
}  // namespace

WorldSim::WorldSim(const Heightfield& hf, uint32_t seed, ColliderQuery colliders)
    : hf_(hf), colliders_(std::move(colliders)), rng_(seed ^ 0xa11ceu) {
    ground_.hf = &hf_;
}

Vec2 WorldSim::findSpawn(float x, float z) const {
    for (int r = 0; r < 400; r += 4)
        for (int k = 0; k < 16; ++k) {
            const float a = float(k) / 16.0f * 2 * PI;
            const float px = x + std::cos(a) * float(r), pz = z + std::sin(a) * float(r);
            const float h = hf_.height(px, pz);
            if (h < 4 || h > (city_ ? std::max(60.0f, city_->groundY + 4.0f) : 60.0f)) continue;  // CITY: plateau may lie higher
            if (hf_.normal(px, pz, 1.0f, 6).y < 0.93f) continue;
            if (hf_.forest(px, pz) > 0.45f) continue;
            if (dungeon_ && length(Vec2{px, pz} - dungeon_->portal) < 8.0f) continue;  // the lift headframe (the works are buried)
            if (city_ && (city_->blocked(px, pz, 1.5f) || !city_->reachable(px, pz))) continue;  // CITY: no sealed courtyards
            return {px, pz};
        }
    return {x, z};
}

bool WorldSim::walkable(const Actor& a, float x, float z) const {
    if (!canStand(a, x, z)) return false;
    if (dungeon_ && run_.active && a.instance) return true;  // in the works, below the district
    return !(city_ && city_->blocked(x, z, ACTOR_RADIUS));
}

void WorldSim::spawnPlayer(const std::string& name, Vec2 at) {
    Actor a;
    a.id = nextId_++;
    a.faction = Faction::Player;
    a.name = name;
    a.anim.pos = {at.x, ground_.height(at.x, at.y), at.y};
    a.hp = a.maxHp = 120;
    a.role = Role::Hero;
    a.damageMul = gear_;
    actors_.insert(actors_.begin(), a);
    for (int i = 0; i < enemyGroupsTarget; ++i) spawnGroup();
}

void WorldSim::spawnGroup() {
    const Actor& p = actors_[0];
    for (int tries = 0; tries < 20; ++tries) {
        const float a = float(rng_.range(0, 2 * PI)), d = float(rng_.range(28, 70));
        Vec2 c = findSpawn(p.anim.pos.x + std::cos(a) * d, p.anim.pos.z + std::sin(a) * d);
        // ---- NPC: calm city - no groups in the district or within CITY_CALM_MARGIN of its wall; a site
        // inside is pushed out along the ray from the city centre (hostiles still roam the wilderness)
        if (city_) {
            const float m = CITY_CALM_MARGIN + 6.0f;  // + the members' scatter
            if (city_->bounds.contains(c.x, c.y, -m)) {
                const Vec2 ctr = city_->bounds.center();
                Vec2 dir = c - ctr;
                dir = length(dir) > 1.0f ? normalize(dir) : Vec2{std::cos(a), std::sin(a)};
                const float hx = city_->bounds.width() * 0.5f + m, hz = city_->bounds.depth() * 0.5f + m;
                const float t = std::min(std::abs(dir.x) > 1e-4f ? hx / std::abs(dir.x) : 1e9f, std::abs(dir.y) > 1e-4f ? hz / std::abs(dir.y) : 1e9f);
                const float out = t + 4.0f + float(rng_.range(0, 50));
                c = findSpawn(ctr.x + dir.x * out, ctr.y + dir.y * out);
            }
            if (city_->bounds.contains(c.x, c.y, -m)) continue;
        }
        // ---- /NPC
        if (length(Vec2{c.x - p.anim.pos.x, c.y - p.anim.pos.z}) < 20) continue;
        const int n = rng_.intRange(2, 3);
        for (int i = 0; i < n; ++i) {
            Actor e;
            e.id = nextId_++;
            e.faction = Faction::Hostile;
            const int kind = rng_.intRange(0, 3);
            e.name = STREET_NAMES[kind];
            e.maxHp = e.hp = 50.0f + 18.0f * float(kind);
            e.home = c;
            for (int k = 0; k < 12; ++k) {  // CITY: re-roll members that would stand in a building or a sealed yard
                const Vec2 q{c.x + float(rng_.range(-4, 4)), c.y + float(rng_.range(-4, 4))};
                if (city_ && (city_->blocked(q.x, q.y, ACTOR_RADIUS + 0.2f) || !city_->reachable(q.x, q.y))) continue;
                e.home = q;
                break;
            }
            e.anim.pos = {e.home.x, ground_.height(e.home.x, e.home.y), e.home.y};
            e.anim.yaw = float(rng_.range(0, 2 * PI));
            e.anim.scale = 0.97f + 0.08f * float(kind) / 3.0f;
            e.aiTimer = float(rng_.range(0.5, 3));
            actors_.push_back(e);
        }
        return;
    }
}

void WorldSim::moveActor(Actor& a, Vec2 desired, float maxSpeed, float dt, bool turnToMove) {
    CharacterState& s = a.anim;
    const Vec2 target = desired * maxSpeed;
    const float accel = 1.0f - std::exp(-dt * 10.0f);
    s.velocity = s.velocity + (target - s.velocity) * accel;
    Vec2 step = s.velocity * dt;
    // slope limit: refuse to walk up steep terrain, water deeper than knee height
    const float nx = s.pos.x + step.x, nz = s.pos.z + step.y;
    const float h0 = s.pos.y, h1 = ground_.height(nx, nz);
    const float run = length(step);
    if (run > 1e-5f && ((h1 - h0) / run > 1.1f || h1 < Heightfield::SEA_LEVEL - 0.7f)) {
        step = {0, 0};
        s.velocity = {0, 0};
    }
    // walls: slide along them (try each axis on its own)
    if (!walkable(a, s.pos.x + step.x, s.pos.z + step.y)) {
        if (walkable(a, s.pos.x + step.x, s.pos.z)) step.y = 0, s.velocity.y = 0;
        else if (walkable(a, s.pos.x, s.pos.z + step.y)) step.x = 0, s.velocity.x = 0;
        else step = {0, 0}, s.velocity = {0, 0};
    }
    s.pos.x += step.x;
    s.pos.z += step.y;
    // collisions with trees, rocks and (inside a run) the pump works' columns and boilers
    scratch_.clear();
    colliders_(s.pos.x, s.pos.z, ACTOR_RADIUS + 2.0f, scratch_);
    if (dungeon_ && run_.active && a.instance) dungeon_->colliders(s.pos.x, s.pos.z, ACTOR_RADIUS + 2.0f, scratch_);  // buried props
    else if (city_) city_->colliders(s.pos.x, s.pos.z, ACTOR_RADIUS + 2.0f, scratch_);  // CITY: surface only, the works run beneath it
    const Vec3 beforePush = s.pos;
    for (const Collider& c : scratch_) {
        const Vec2 d{s.pos.x - c.x, s.pos.z - c.z};
        const float dist = length(d), minD = c.radius + ACTOR_RADIUS;
        if (dist < minD && dist > 1e-4f) {
            s.pos.x += d.x / dist * (minD - dist);
            s.pos.z += d.y / dist * (minD - dist);
        }
    }
    if (!walkable(a, s.pos.x, s.pos.z)) s.pos = beforePush;  // never get pushed through a wall
    s.pos.y = ground_.height(s.pos.x, s.pos.z);
    a.speed = length(s.velocity);
    // stride cycle advances with distance travelled
    const float strideLen = 0.75f + 0.55f * std::clamp((a.speed - WALK) / (SPRINT - WALK), 0.0f, 1.0f);
    s.walkPhase = std::fmod(s.walkPhase + a.speed * dt / (strideLen * 2.0f), 1.0f);
    if (turnToMove && length(desired) > 0.1f) {
        const float want = std::atan2(desired.x, desired.y);
        s.yaw += angleDiff(s.yaw, want) * (1.0f - std::exp(-dt * 12.0f));
    }
}

void WorldSim::startAction(Actor& a, Action act) {
    a.anim.action = act;
    a.anim.actionTime = 0;
    if (act == Action::Attack1 || act == Action::Attack2 || act == Action::Attack3) {
        a.swingId++;
        a.hitThisSwing.clear();
        a.stamina -= act == Action::Attack3 ? 18.0f : 11.0f;
        a.staminaDelay = 0.7f;
        events_.push_back({CombatEvent::Swing, a.id, 0, 0, a.anim.pos});
    } else if (act == Action::Dodge) {
        a.stamina -= 22.0f;
        a.staminaDelay = 0.8f;
    }
}

void WorldSim::damage(Actor& attacker, Actor& target, float amount, bool blockable) {
    damageFrom(attacker.id, attacker.anim.pos, target, amount, blockable);
}

void WorldSim::damageFrom(int attackerId, Vec3 from, Actor& target, float amount, bool blockable) {
    if (!target.alive()) return;
    // dodge i-frames
    if (target.anim.action == Action::Dodge && target.anim.actionTime > 0.05f && target.anim.actionTime < 0.42f) return;
    const Vec3 mid = (from + target.anim.pos) * 0.5f + Vec3{0, 1.2f, 0};
    target.lastAttacker = attackerId;
    if (target.instance && target.faction == Faction::Hostile && !target.engaged) engagePack(target);
    // blocking towards the attacker absorbs most of the hit
    const Vec2 toA{from.x - target.anim.pos.x, from.z - target.anim.pos.z};
    const bool facing = std::abs(angleDiff(target.anim.yaw, std::atan2(toA.x, toA.y))) < 1.2f;
    if (blockable && target.anim.blocking > 0.6f && facing && target.stamina > 0) {
        target.stamina -= amount * 1.4f;
        target.staminaDelay = 0.8f;
        events_.push_back({CombatEvent::Blocked, attackerId, target.id, amount * 0.15f, mid});
        target.hp -= amount * 0.15f;
        return;
    }
    target.hp -= amount;
    target.regenDelay = 6.0f;
    if (target.hp <= 0) {
        target.hp = 0;
        startAction(target, Action::Death);
        target.deadTime = 0;
        events_.push_back({CombatEvent::Kill, attackerId, target.id, amount, mid});
        if (run_.active && target.instance) {
            if (target.faction == Faction::Hostile) {
                run_.trash += DungeonLayout::trashValue(target.kind);
                if (target.kind == EnemyKind::Boss) run_.bossDead = true;
            } else if (!run_.completed) {
                run_.deaths++;
                run_.elapsed += 5.0f;  // keystone death penalty
            }
        }
    } else {
        startAction(target, Action::Hit);
        events_.push_back({CombatEvent::Hit, attackerId, target.id, amount, mid});
        target.attackCooldown = std::max(target.attackCooldown, 0.6f);
    }
}

void WorldSim::updateCombat(Actor& a, float dt) {
    CharacterState& s = a.anim;
    if (s.action == Action::None) return;
    s.actionTime += dt;
    const float dur = actionDuration(s.action);
    const float t = s.actionTime / dur;
    const bool attacking = s.action == Action::Attack1 || s.action == Action::Attack2 || s.action == Action::Attack3;
    if (attacking && inHitWindow(s.action, t)) {
        const float dmg = (s.action == Action::Attack3 ? 26.0f : 14.0f) * (a.faction == Faction::Player ? 1.0f : 0.8f) * a.damageMul;
        const float reach = 2.3f * s.scale;
        for (Actor& o : actors_) {
            if (a.heavySwing) break;  // telegraphed attack: the telegraph deals the damage
            if (o.id == a.id || o.faction == a.faction || !o.alive()) continue;
            if (std::find(a.hitThisSwing.begin(), a.hitThisSwing.end(), o.id) != a.hitThisSwing.end()) continue;
            const Vec2 d{o.anim.pos.x - s.pos.x, o.anim.pos.z - s.pos.z};
            const float dist = length(d);
            if (dist > reach || std::abs(o.anim.pos.y - s.pos.y) > 1.5f * s.scale) continue;
            if (std::abs(angleDiff(s.yaw, std::atan2(d.x, d.y))) > 1.25f) continue;
            a.hitThisSwing.push_back(o.id);
            damage(a, o, dmg);
        }
    }
    if (t >= 1.0f && s.action != Action::Death) {
        const bool chain = a.queuedAttack && attacking && a.stamina > 4;
        a.queuedAttack = false;
        if (chain) {
            a.combo = a.combo % 3 + 1;
            startAction(a, a.combo == 1 ? Action::Attack1 : a.combo == 2 ? Action::Attack2 : Action::Attack3);
        } else {
            s.action = Action::None;
            a.combo = 0;
            a.heavySwing = false;
        }
    }
}

void WorldSim::think(Actor& a, float dt) {
    Actor& p = actors_[0];
    CharacterState& s = a.anim;
    a.aiTimer -= dt;
    a.attackCooldown -= dt;
    const Vec2 toP{p.anim.pos.x - s.pos.x, p.anim.pos.z - s.pos.z};
    const float dist = length(toP);
    const bool busy = s.action != Action::None;
    Vec2 desired{0, 0};
    float maxSpeed = WALK;
    bool turn = true;
    if (p.alive() && dist < 22.0f) a.ai = dist < 3.2f ? Actor::Ai::Strafe : Actor::Ai::Chase;
    else if (a.ai == Actor::Ai::Chase || a.ai == Actor::Ai::Strafe) a.ai = Actor::Ai::Idle;

    switch (a.ai) {
        case Actor::Ai::Idle:
            if (a.aiTimer <= 0) {
                a.ai = Actor::Ai::Wander;
                a.wanderTarget = {a.home.x + float(rng_.range(-8, 8)), a.home.y + float(rng_.range(-8, 8))};
                a.aiTimer = float(rng_.range(4, 8));
            }
            break;
        case Actor::Ai::Wander: {
            const Vec2 d{a.wanderTarget.x - s.pos.x, a.wanderTarget.y - s.pos.z};
            if (length(d) < 0.8f || a.aiTimer <= 0) {
                a.ai = Actor::Ai::Idle;
                a.aiTimer = float(rng_.range(2, 5));
            } else {
                desired = d * (1.0f / length(d)) * 0.6f;
            }
            break;
        }
        case Actor::Ai::Chase:
            desired = toP * (1.0f / std::max(dist, 1e-3f));
            maxSpeed = RUN;
            break;
        case Actor::Ai::Strafe: {
            const Vec2 dir = toP * (1.0f / std::max(dist, 1e-3f));
            const Vec2 side{-dir.y * a.strafeDir, dir.x * a.strafeDir};
            desired = side * 0.45f + dir * (dist > 1.8f ? 0.5f : -0.3f);
            maxSpeed = WALK;
            turn = false;
            s.yaw += angleDiff(s.yaw, std::atan2(dir.x, dir.y)) * (1.0f - std::exp(-dt * 8.0f));
            if (a.aiTimer <= 0) {
                a.strafeDir = rng_.chance(0.5) ? 1.0f : -1.0f;
                a.aiTimer = float(rng_.range(1, 2.5));
            }
            if (!busy && a.attackCooldown <= 0 && dist < 2.1f) {
                a.combo = rng_.chance(0.25) ? 2 : 0;
                a.combo = a.combo % 3 + 1;
                startAction(a, a.combo == 3 ? Action::Attack3 : Action::Attack1);
                a.attackCooldown = float(rng_.range(1.3, 2.6));
            }
            break;
        }
    }
    if (busy) {
        desired = s.action == Action::Hit ? Vec2{-std::sin(s.yaw), -std::cos(s.yaw)} * 0.4f : Vec2{0, 0};
        maxSpeed = 1.0f;
        turn = false;
    }
    moveActor(a, desired, maxSpeed, dt, turn);
}

void WorldSim::updatePlayer(Actor& p, const PlayerInput& in, float dt) {
    if (!p.alive()) return;
    CharacterState& s = p.anim;
    const bool busy = s.action != Action::None;
    const bool attacking = s.action == Action::Attack1 || s.action == Action::Attack2 || s.action == Action::Attack3;
    if (in.attack) {
        if (!busy && p.stamina > 4) {
            p.combo = 1;
            startAction(p, Action::Attack1);
        } else if (attacking && s.actionTime / actionDuration(s.action) > 0.35f) {
            p.queuedAttack = true;  // combo window
        }
    }
    if (in.dodge && p.stamina > 10 && (s.action == Action::None || (attacking && s.actionTime / actionDuration(s.action) > 0.55f))) {
        if (length(in.move) > 0.1f) s.yaw = std::atan2(in.move.x, in.move.y);
        p.queuedAttack = false;
        startAction(p, Action::Dodge);
    }
    s.blocking += ((in.block && s.action == Action::None ? 1.0f : 0.0f) - s.blocking) * (1.0f - std::exp(-dt * 14.0f));
    Vec2 desired = in.move;
    float maxSpeed = in.sprint && p.stamina > 1 ? SPRINT : RUN;
    if (in.sprint && length(in.move) > 0.1f && s.action == Action::None) {
        p.stamina -= 9.0f * dt;
        p.staminaDelay = 0.4f;
    }
    bool turn = true;
    if (s.blocking > 0.3f) maxSpeed = WALK * 0.7f;
    if (attacking) {
        const float t = s.actionTime / actionDuration(s.action);
        // small lunge into the swing; allow re-aiming early in the wind-up
        desired = Vec2{std::sin(s.yaw), std::cos(s.yaw)} * (t > 0.2f && t < 0.5f ? 0.6f : 0.0f);
        maxSpeed = 2.0f;
        if (t < 0.25f && length(in.move) > 0.1f) s.yaw += angleDiff(s.yaw, std::atan2(in.move.x, in.move.y)) * (1 - std::exp(-dt * 10));
        turn = false;
    } else {
        busyMove(p, desired, maxSpeed, turn);
    }
    moveActor(p, desired, maxSpeed, dt, turn);
    updateCombat(p, dt);
}

bool WorldSim::busyMove(Actor& a, Vec2& desired, float& maxSpeed, bool& turn) const {
    const CharacterState& s = a.anim;
    if (s.action == Action::Dodge) {
        desired = Vec2{std::sin(s.yaw), std::cos(s.yaw)};
        maxSpeed = 6.0f * std::sin(std::min(s.actionTime / actionDuration(Action::Dodge), 1.0f) * PI) + 1.0f;
        turn = false;
        return true;
    }
    if (s.action == Action::Hit) {
        desired = Vec2{-std::sin(s.yaw), -std::cos(s.yaw)} * 0.4f;
        maxSpeed = 1.0f;
        turn = false;
        return true;
    }
    if (s.action != Action::None) {
        desired = {0, 0};
        maxSpeed = 1.0f;
        turn = false;
        return true;
    }
    return false;
}

void WorldSim::update(float dt, const PlayerInput& in) {
    time_ += dt;
    events_.clear();
    Actor& p = actors_[0];
    p.damageMul = gear_;
    for (Actor& a : actors_) {
        a.anim.time = time_;
        if (!a.alive()) {
            a.deadTime += dt;
            if (a.anim.action == Action::Death) a.anim.actionTime = std::min(a.anim.actionTime + dt, actionDuration(Action::Death));
            continue;
        }
        if (a.staminaDelay > 0) a.staminaDelay -= dt;
        else a.stamina = std::min(a.maxStamina, a.stamina + 24.0f * dt);
        a.regenDelay -= dt;
        // out of combat regeneration (bosses and dungeon enemies don't regenerate while engaged)
        if (a.regenDelay <= 0 && !(a.instance && a.faction == Faction::Hostile && a.engaged)) a.hp = std::min(a.maxHp, a.hp + 2.0f * dt);
    }

    if (in.interact) {
        if (!run_.active && nearPortal()) enterInstance();
        else if (run_.active && nearChest()) {
            if (!run_.chestOpened) openChest();
            else leaveInstance();
        }
    }
    if (run_.active) {
        updateInstance(dt, in);
    } else {
        // ---- player
        if (p.alive()) {
            updatePlayer(p, in, dt);
        } else if (p.deadTime > 4.0f) {  // respawn
            const Vec2 at = findSpawn(p.anim.pos.x + 30, p.anim.pos.z + 30);
            p.hp = p.maxHp;
            p.stamina = p.maxStamina;
            p.anim.action = Action::None;
            p.anim.pos = {at.x, ground_.height(at.x, at.y), at.y};
        }
        // ---- enemies
        for (size_t i = 1; i < actors_.size(); ++i) {
            Actor& e = actors_[i];
            if (!e.alive()) continue;
            if (e.external) {  // NPC: NpcSim moves it, we only resolve its swings
                updateCombat(e, dt);
                continue;
            }
            think(e, dt);
            updateCombat(e, dt);
        }
    }
    // separation between actors
    for (size_t i = 0; i < actors_.size(); ++i)
        for (size_t j = i + 1; j < actors_.size(); ++j) {
            Actor &a = actors_[i], &b = actors_[j];
            if (!a.alive() || !b.alive()) continue;
            const Vec2 d{b.anim.pos.x - a.anim.pos.x, b.anim.pos.z - a.anim.pos.z};
            const float dist = length(d), minD = ACTOR_RADIUS * (a.anim.scale + b.anim.scale);
            if (dist < minD && dist > 1e-4f) {
                const Vec2 push = d * ((minD - dist) * 0.5f / dist);
                if (walkable(a, a.anim.pos.x - push.x, a.anim.pos.z - push.y)) a.anim.pos.x -= push.x, a.anim.pos.z -= push.y;
                if (walkable(b, b.anim.pos.x + push.x, b.anim.pos.z + push.y)) b.anim.pos.x += push.x, b.anim.pos.z += push.y;
            }
        }
    // remove long-dead or far-away enemies, keep the open-world population up
    const Vec3 pp = p.anim.pos;
    actors_.erase(std::remove_if(actors_.begin() + 1, actors_.end(),
                                 [&](const Actor& a) {
                                     if (a.external) return false;  // NPC: NpcSim removes it
                                     if (a.instance) return a.faction == Faction::Hostile && !a.alive() && a.deadTime > 25.0f && a.kind != EnemyKind::Boss;
                                     const float d = length(Vec2{a.anim.pos.x - pp.x, a.anim.pos.z - pp.z});
                                     return (!a.alive() && a.deadTime > 25.0f) || d > 180.0f;
                                 }),
                  actors_.end());
    if (run_.active) return;
    int groups = 0;
    for (size_t i = 1; i < actors_.size(); ++i) groups += actors_[i].alive() && !actors_[i].external ? 1 : 0;
    spawnTimer_ -= dt;
    if (groups < enemyGroupsTarget * 2 && spawnTimer_ <= 0) {
        spawnGroup();
        spawnTimer_ = 20.0f;
    }
}

// ---- NPC hook (npc stream)
int WorldSim::addExternal(const std::string& name, Vec2 at, float hp, float damageMul) {
    Actor a;
    a.id = nextId_++;
    a.faction = Faction::Player;
    a.external = true;
    a.name = name;
    a.anim.pos = {at.x, ground_.height(at.x, at.y), at.y};
    a.hp = a.maxHp = hp;
    a.damageMul = damageMul;
    actors_.push_back(a);
    return a.id;
}

void WorldSim::removeActor(int id) {
    if (!actors_.empty() && actors_[0].id == id) return;  // never the player
    std::erase_if(actors_, [id](const Actor& a) { return a.id == id; });
}

bool WorldSim::externalAttack(int id) {
    Actor* a = find(id);
    if (!a || !a->alive() || a->stamina <= 4) return false;
    const CharacterState& s = a->anim;
    const bool attacking = s.action == Action::Attack1 || s.action == Action::Attack2 || s.action == Action::Attack3;
    if (s.action == Action::None) {
        a->combo = 1;
        startAction(*a, Action::Attack1);
        return true;
    }
    if (attacking && s.actionTime / actionDuration(s.action) > 0.35f) a->queuedAttack = true;
    return false;
}
// ---- /NPC

}  // namespace game
