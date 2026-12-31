#include "game/sim/world_sim.hpp"

#include <algorithm>
#include <cmath>

#include "game/content/city.hpp"
#include "game/content/items.hpp"
#include "game/content/maps.hpp"
#include "game/sim/nav.hpp"
#include "game/sim/walker.hpp"

namespace game {
using namespace mm;

namespace {
constexpr float SOLDIER_SHARE = 0.2f;
constexpr float SUPPORT_POINTS = 0.05f;
constexpr float COLOSSAL_REACH_UP = 7.0f;
constexpr float SHORTEST_LEGS = 0.35f, LONGEST_LEGS = 2.0f;
constexpr float WALK = 1.9f, RUN = 4.2f;  // enemies (the party: PLAYER_RUN / PLAYER_SPRINT)
float angleDiff(float a, float b) { return std::remainder(b - a, 2 * PI); }
const char* STREET_NAMES[] = {"Strassenraeuber", "Rohrbandit", "Schrotthund", "Bandenhauptmann"};
constexpr float JUMP_SPEED = 7.0f;
constexpr float AIR_CONTROL = 0.2f;
constexpr float AIR_BOOST_CONTROL = 0.6f;
constexpr float AIR_TURN_RATE = 5.0f;
constexpr float BOOST_TURN_RATE = 8.0f;
constexpr float DIVE_ENTRY_SPEED = 12.0f, DIVE_TERMINAL_SPEED = 34.0f, DIVE_STEER_SPEED = 17.0f, DIVE_TURN_RATE = 4.0f, DIVE_CONTROL = 3.0f;
constexpr float DIVE_IGNITION_DELAY = 0.8f;
constexpr float FLARE_MARGIN = 8.0f, FLARE_SPEED = 5.0f;
constexpr float LOWEST_AIR_DROP = 25.0f, AIR_DROP_CEILING_GAP = 4.0f;
constexpr float WEAPON_STOW_AFTER = 6.0f;
constexpr float HEAVY_BLOW_SHARE = 0.18f;
constexpr float AGGRO_RANGE = 15.0f;
bool isAttack(Action a) { return a == Action::Attack1 || a == Action::Attack2 || a == Action::Attack3; }
bool inRecovery(const CharacterState& s, const BasicAttack* ba = nullptr) {
    if (ba && isAttack(s.action)) {
        const AttackStep& st = ba->at(s.attackStep);
        return s.actionTime >= st.windup + st.active;
    }
    return isAttack(s.action) && s.actionTime / actionDuration(s.action) >= (s.action == Action::Attack3 ? 0.58f : 0.5f);
}
bool skillRecovery(const Actor& a) {
    const SkillDef* sk = runningAbility(a);
    return sk && a.anim.action == Action::Skill && a.ability.time >= sk->cancel.chainFrom;
}
constexpr float COMBO_CHAIN_RECOVERY_SHARE = 0.5f;
constexpr float SWING_MOVE_SPEED_SHARE = 0.6f;
bool comboChainable(const CharacterState& s, const BasicAttack& ba) {
    if (!isAttack(s.action) || ba.projectile) return false;
    const AttackStep& st = ba.at(s.attackStep);
    return s.actionTime >= st.windup + st.active + COMBO_CHAIN_RECOVERY_SHARE * st.recovery;
}
void fall(CharacterState& s, float fromY, float groundY, float dt, float boostAccel = 0.0f) {
    const float netAccel = boostAccel - GRAVITY;
    const float nextVel = boostAccel > 0.0f ? std::min(STEAM_BOOST_MAX_VEL, s.vertVel + netAccel * dt) : (s.vertVel + netAccel * dt);
    s.pos.y = fromY + 0.5f * (s.vertVel + nextVel) * dt;
    s.vertVel = nextVel;
    if (s.pos.y > groundY) return;
    s.pos.y = groundY;
    if (s.vertVel > 0) return;
    s.airborne = false;
    s.vertVel = 0;
}
constexpr float HEAD_HEIGHT = 1.8f;
constexpr float HEAD_GAP = 0.05f;
constexpr float OVERHEAD_MIN_NORMAL_Y = 0.5f;
void stopAtCeiling(CharacterState& s, float fromY, const MeshCollisionBvh* collision) {
    if (!collision || collision->empty() || s.pos.y <= fromY) return;
    const float headY = fromY + HEAD_HEIGHT * s.scale;
    const float reach = s.pos.y - fromY + HEAD_GAP;
    const float probe = ACTOR_RADIUS * s.scale;
    const Vec3 offsets[] = {{0, 0, 0}, {probe, 0, 0}, {-probe, 0, 0}, {0, 0, probe}, {0, 0, -probe}};
    float lowest = reach;
    for (const Vec3& o : offsets) {
        float t = 0.0f;
        Vec3 n{0, 1, 0};
        if (collision->raycast({s.pos.x + o.x, headY, s.pos.z + o.z}, {0, 1, 0}, reach, t, &n) && std::abs(n.y) > OVERHEAD_MIN_NORMAL_Y) lowest = std::min(lowest, t);
    }
    if (lowest >= reach) return;
    s.pos.y = std::max(fromY, fromY + lowest - HEAD_GAP);
    s.vertVel = std::min(s.vertVel, 0.0f);
}
Vec2 flatPos(Vec3 p) { return {p.x, p.z}; }
Vec2 rotated(Vec2 v, float a) {
    const float c = std::cos(a), s = std::sin(a);
    return {v.x * c - v.y * s, v.x * s + v.y * c};
}
// steering fan: straight on, then ever wider to either side (30 degree steps)
constexpr float STEER_ANGLES[] = {0.0f, 0.5236f, 1.0472f, 1.5708f, 2.0944f};
constexpr float STEER_LOOK = 0.9f;  // m checked ahead per candidate direction
}  // namespace

WorldSim::WorldSim(const Heightfield& hf, uint32_t seed, ColliderQuery colliders)
    : hf_(hf), colliders_(std::move(colliders)), rng_(seed ^ 0xa11ceu), critRng_(seed ^ 0xc417u), seed_(seed) {
    ground_.hf = &hf_;
}

Vec2 WorldSim::findSpawn(float x, float z) const {
    if (authoredCol_ && !authoredCol_->empty()) {
        const bool levelKnown = map_ && map_->spawnY > NO_HEIGHT;
        const float stepUp = levelKnown ? 1.35f : 30.0f;
        for (int r = 0; r < 160; r += 3)
            for (int k = 0; k < 16; ++k) {
                const float a = float(k) / 16.0f * 2 * PI;
                const float px = x + std::cos(a) * float(r), pz = z + std::sin(a) * float(r);
                if (map_ && !map_->inBounds(px, pz, 2.0f)) continue;
                float hy = 0.0f;
                Vec3 n{0, 1, 0};
                if (!authoredCol_->groundHeight(px, pz, levelKnown ? streetLevel({px, pz}) : 25.0f, stepUp, hy, &n) || n.y < 0.72f) continue;
                const Vec3 resolved = authoredCol_->resolveCapsule({px, hy, pz}, ACTOR_RADIUS + 0.25f, 1.8f);
                if (length(Vec2{resolved.x - px, resolved.z - pz}) > 0.1f) continue;
                return {px, pz};
            }
        return {x, z};
    }
    for (int r = 0; r < 400; r += 4)
        for (int k = 0; k < 16; ++k) {
            const float a = float(k) / 16.0f * 2 * PI;
            const float px = x + std::cos(a) * float(r), pz = z + std::sin(a) * float(r);
            const float h = hf_.height(px, pz);
            if (h < 2.8f || h > (city_ ? std::max(70.0f, city_->groundY + 24.0f) : 60.0f)) continue;
            if (hf_.normal(px, pz, 1.0f, 6).y < 0.93f) continue;
            if (hf_.forest(px, pz) > 0.45f) continue;
            if (dungeon_ && length(Vec2{px, pz} - dungeon_->portal) < 8.0f) continue;
            if (city_ && (city_->blocked(px, pz, 1.5f) || !city_->reachable(px, pz))) continue;
            if (city_ && city_->buildingAt(px, pz) >= 0) continue;
            if (map_ && (!map_->inBounds(px, pz, 3.0f) || map_->elevatorAt(px, pz) >= 0)) continue;
            return {px, pz};
        }
    return {x, z};
}

bool WorldSim::walkable(const Actor& a, float x, float z) const {
    if (!canStand(a, x, z)) return false;
    if (dungeon_ && run_.active && a.instance) return true;
    const bool authored = authoredCol_ && !authoredCol_->empty();
    if (map_) {
        if (!map_->inBounds(x, z, ACTOR_RADIUS)) return false;
        if (!authored) {
            for (const ElevatorSite& e : map_->elevators)
                if (e.kind == ElevatorSite::Kind::MapLift &&
                    (e.floorY <= NO_HEIGHT || std::abs(a.anim.pos.y - e.floorY) < 4.0f) &&
                    length(e.vehicleCentre() - Vec2{x, z}) < ELEVATOR_RADIUS + ACTOR_RADIUS)
                    return false;
        }
    }
    if (authored) {
        if (a.anim.airborne) return true;
        float h = 0.0f;
        return authoredCol_->supportHeight(x, z, a.anim.pos.y, Ground::STEP_UP, Ground::FOOT_RADIUS, h);
    }
    return !(city_ && city_->blockedAt(x, z, a.anim.pos.y, ACTOR_RADIUS));
}

void WorldSim::setAuthoredCollision(const mm::MeshCollisionBvh* c) {
    authoredCol_ = c;
    ground_.collision = c;
}

void WorldSim::setMap(const MapPlan* m) {
    map_ = m;
    setCity(m ? &m->city : nullptr);
    if (m) enemyGroupsTarget = m->info().hostileGroups;
    clearEnemyGroups();
    clearEvents();
    colossus_ = {};
    seenPhase_ = DistrictPhase::Count;
}

void WorldSim::changeMap(const MapPlan* m, const DungeonLayout* d, Vec2 arrival, float yaw, float arrivalY) {
    if (m != map_) forfeitBegunEvents();
    if (run_.active) {
        const int key = run_.keyLevel;
        run_ = InstanceRun{};
        run_.keyLevel = key;
    }
    if (actors_.size() > 1)
        actors_.erase(std::remove_if(actors_.begin() + 1, actors_.end(), [](const Actor& a) { return a.external || a.slot < 0 || a.faction != Faction::Player; }),
                      actors_.end());
    telegraphs_.clear();
    projectiles_.clear();
    zones_.clear();
    traps_.clear();
    pools_.clear();
    squads_.clear();
    titanCheckpoint_ = -1;
    setMap(m);
    setDungeon(d);
    ground_.dungeon = nullptr;
    const Vec2 gate{std::sin(yaw), std::cos(yaw)}, side{gate.y, -gate.x};
    int k = 0;
    for (Actor& a : actors_) {
        Vec2 at = arrival + gate * (float(k / 3) * 1.4f) + side * (k % 3 == 0 ? 0.0f : k % 3 == 1 ? -1.4f : 1.4f);
        if (arrivalY > NO_HEIGHT) a.anim.pos.y = arrivalY;
        if (!walkable(a, at.x, at.y)) at = arrival;
        a.instance = false;
        a.anim.pos = {at.x, ground_.height(at.x, at.y, arrivalY), at.y};
        a.anim.yaw = yaw;
        a.anim.velocity = {0, 0};
        a.anim.airborne = false;
        a.anim.vertVel = 0;
        if (a.anim.action != Action::Death || a.alive()) a.anim.action = Action::None;
        abandonSkill(a);
        a.queuedAttack = false;
        a.threat.clear();
        a.target = 0;
        a.home = at;
        ++k;
    }
    spawnTimer_ = 5.0f;
    if (!actors_.empty())
        for (int i = 0; i < enemyGroupsTarget; ++i) spawnGroup();
}

int WorldSim::nearElevator() const {
    if (!map_ || run_.active || actors_.empty() || !actors_[0].alive()) return -1;
    const int i = map_->elevatorAt(actors_[0].anim.pos.x, actors_[0].anim.pos.z);
    return i >= 0 && map_->elevators[size_t(i)].kind == ElevatorSite::Kind::MapLift ? i : -1;
}

void WorldSim::spawnPlayer(const std::string& name, Vec2 at, ClassId cls) { spawnPlayer(name, at, cls, lookSex(classLook(cls))); }

void WorldSim::spawnPlayer(const std::string& name, Vec2 at, ClassId cls, Sex sex) {
    Actor a;
    a.id = nextId_++;
    a.faction = Faction::Player;
    a.name = name;
    a.anim.pos = {at.x, ground_.height(at.x, at.y, map_ ? map_->spawnY : NO_HEIGHT), at.y};
    a.cls = cls;
    a.look = classLook(cls, sex);
    a.hp = a.maxHp = classDef(cls).maxHp;  // class stats; prosthetic/equipment stats stack on top elsewhere
    a.damageMul = gear_;
    party_ = Party{};
    a.slot = addPlayer(party_, 0, cls);
    party_.slots[size_t(a.slot)].actorId = a.id;
    actors_.insert(actors_.begin(), a);
    adoptEvolution(EvolutionProgress(progress_.evolution));
    adoptEquipment();
    for (int i = 0; i < enemyGroupsTarget; ++i) spawnGroup();
}

void WorldSim::spawnGroup() {
    if (enemiesRoamHere()) return;
    const Actor& p = actors_[0];
    for (int tries = 0; tries < 20; ++tries) {
        const float a = float(rng_.range(0, 2 * PI)), d = float(rng_.range(28, 70));
        Vec2 c = findSpawn(p.anim.pos.x + std::cos(a) * d, p.anim.pos.z + std::sin(a) * d);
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
            for (int k = 0; k < 12; ++k) {  // re-roll members that would stand in a building or a sealed yard
                const Vec2 q{c.x + float(rng_.range(-4, 4)), c.y + float(rng_.range(-4, 4))};
                if (city_ && (city_->blocked(q.x, q.y, ACTOR_RADIUS + 0.2f) || !city_->reachable(q.x, q.y))) continue;
                e.home = q;
                break;
            }
            e.anim.pos = {e.home.x, floorAt(e.home), e.home.y};
            e.anim.yaw = float(rng_.range(0, 2 * PI));
            e.anim.scale = 0.97f + 0.08f * float(kind) / 3.0f;
            e.aiTimer = float(rng_.range(0.5, 3));
            actors_.push_back(e);
        }
        return;
    }
}

bool WorldSim::tooDeep(const Actor& a, float groundHeight) const {
    const bool inWorks = dungeon_ && run_.active && a.instance;
    if (inWorks) return false;
    if (authoredCol_ && !authoredCol_->empty()) return false;
    return groundHeight < Heightfield::SEA_LEVEL - 0.7f;
}

void WorldSim::moveActor(Actor& a, Vec2 desired, float maxSpeed, float dt, bool turnToMove, float accelRate, float decelRate) {
    constexpr float MAX_STEP_UP = 0.65f;
    constexpr float FREE_CLIMB = 0.28f;
    constexpr float MIN_SLOPE_RUN = 0.45f;
    CharacterState& s = a.anim;
    if (a.dashTime <= 0 && !a.ability.active()) maxSpeed *= a.fx.slowFactor();
    const Vec2 target = desired * maxSpeed;
    const bool slowing = length(target) < length(s.velocity) || dot(target, s.velocity) < 0;
    const float accel = 1.0f - std::exp(-dt * (slowing ? decelRate : accelRate));
    s.velocity = s.velocity + (target - s.velocity) * accel;
    Vec2 step = s.velocity * dt;
    const bool authored = authoredCol_ && !authoredCol_->empty() && !(dungeon_ && run_.active && a.instance);
    const float h0 = s.pos.y;
    auto canMoveTo = [&](float tx, float tz) {
        if (!walkable(a, tx, tz)) return false;
        if (s.airborne || authored) return true;
        const float h1 = ground_.height(tx, tz, h0);
        const float run = length(Vec2{tx - s.pos.x, tz - s.pos.z});
        if (run <= 1e-5f) return true;
        const float maxSlope = (city_ && city_->onStairs(tx, tz)) ? 2.4f : 1.1f;
        const float climb = h1 - h0;
        const bool tooSteep = climb > MAX_STEP_UP || (climb > FREE_CLIMB && climb / std::max(run, MIN_SLOPE_RUN) > maxSlope);
        return !tooSteep && !tooDeep(a, h1);
    };
    if (!canMoveTo(s.pos.x + step.x, s.pos.z + step.y)) {
        if (std::abs(step.x) > 1e-6f && canMoveTo(s.pos.x + step.x, s.pos.z)) {
            step.y = 0.0f;
            s.velocity.y = 0.0f;
        } else if (std::abs(step.y) > 1e-6f && canMoveTo(s.pos.x, s.pos.z + step.y)) {
            step.x = 0.0f;
            s.velocity.x = 0.0f;
        } else if (authored) {
            constexpr float DIAG_COS = 0.70710678f;
            constexpr float DIAG_RAD = 0.78539816f;
            const Vec2 slideA = rotated(step, DIAG_RAD) * DIAG_COS;
            const Vec2 slideB = rotated(step, -DIAG_RAD) * DIAG_COS;
            const float lenA = length(slideA);
            const float lenB = length(slideB);
            if (lenA > 1e-6f && canMoveTo(s.pos.x + slideA.x, s.pos.z + slideA.y)) {
                step = slideA;
                const Vec2 dirA = slideA * (1.0f / lenA);
                s.velocity = dirA * std::max(0.0f, dot(s.velocity, dirA));
            } else if (lenB > 1e-6f && canMoveTo(s.pos.x + slideB.x, s.pos.z + slideB.y)) {
                step = slideB;
                const Vec2 dirB = slideB * (1.0f / lenB);
                s.velocity = dirB * std::max(0.0f, dot(s.velocity, dirB));
            } else {
                step = {0.0f, 0.0f};
                s.velocity = {0.0f, 0.0f};
            }
        } else {
            step = {0.0f, 0.0f};
            s.velocity = {0.0f, 0.0f};
        }
    }
    s.pos.x += step.x;
    s.pos.z += step.y;
    scratch_.clear();
    colliders_(s.pos.x, s.pos.z, ACTOR_RADIUS + 2.0f, scratch_);
    if (authored) {
        const Vec3 beforeResolve = s.pos;
        s.pos = authoredCol_->resolveCapsule(s.pos, ACTOR_RADIUS, 1.8f);
        const Vec2 push{s.pos.x - beforeResolve.x, s.pos.z - beforeResolve.z};
        const float pushLen = length(push);
        if (pushLen > 1e-4f) {
            const Vec2 pushN = push * (1.0f / pushLen);
            const float intoWall = dot(s.velocity, pushN);
            if (intoWall < 0.0f) s.velocity = s.velocity - pushN * intoWall;
        }
        if (doors_) {
            if (actors_.empty() || &a != &actors_.front()) {
                const int near = doors_->nearestDoor(s.pos, 1.9f);
                if (near >= 0) doors_->openTemporarily(near, 2.0f);
            }
            doors_->resolveCollision(s.pos, s.velocity, ACTOR_RADIUS, 1.8f);
        }
        if (map_ && !map_->inBounds(s.pos.x, s.pos.z, ACTOR_RADIUS)) {
            s.pos.x = std::clamp(s.pos.x, map_->bounds.x0 + ACTOR_RADIUS, map_->bounds.x1 - ACTOR_RADIUS);
            s.pos.z = std::clamp(s.pos.z, map_->bounds.z0 + ACTOR_RADIUS, map_->bounds.z1 - ACTOR_RADIUS);
        }
    } else {
        if (dungeon_ && run_.active && a.instance) dungeon_->colliders(s.pos.x, s.pos.z, ACTOR_RADIUS + 2.0f, scratch_);
        else if (city_) city_->colliders(s.pos.x, s.pos.z, ACTOR_RADIUS + 2.0f, scratch_);
        if (walker_ && !run_.active) walker_->footColliders(scratch_);
        const Vec3 beforePush = s.pos;
        for (const Collider& c : scratch_) {
            const Vec2 d{s.pos.x - c.x, s.pos.z - c.z};
            const float dist = length(d), minD = c.radius + ACTOR_RADIUS;
            if (dist < minD && dist > 1e-4f) {
                s.pos.x += d.x / dist * (minD - dist);
                s.pos.z += d.y / dist * (minD - dist);
            }
        }
        if (!walkable(a, s.pos.x, s.pos.z)) s.pos = beforePush;
    }
    if (!s.airborne) s.pos.y = ground_.height(s.pos.x, s.pos.z, s.pos.y);
    a.speed = length(s.velocity);
    const EnemyDef* creature = enemyDef(a);
    const float legs = creature ? std::clamp(creature->scale * creature->stride, SHORTEST_LEGS, LONGEST_LEGS) : 1.0f;
    if (s.action != Action::Dodge) s.walkPhase = std::fmod(s.walkPhase + a.speed * dt / (actorStepLength(a.speed, heavyInHand(s)) * 2.0f * legs), 1.0f);
    if (turnToMove && length(desired) > 0.1f) {
        const float want = std::atan2(desired.x, desired.y);
        s.yaw += angleDiff(s.yaw, want) * (1.0f - std::exp(-dt * 12.0f));
    }
}

Vec2 WorldSim::steer(const Actor& a, Vec2 goal) {
    const Vec2 p = flatPos(a.anim.pos);
    if (dungeon_ && run_.active && a.instance) goal = dungeonWaypoint(p, goal);
    const Vec2 d = goal - p;
    const float len = length(d);
    if (len < 1e-3f) return {0, 0};
    const Vec2 dir = d * (1.0f / len);
    const float look = std::min(STEER_LOOK, len);
    const float h0 = a.anim.pos.y;
    const bool authored = authoredCol_ && !authoredCol_->empty() && !(dungeon_ && run_.active && a.instance);
    auto clear = [&](Vec2 v) {
        for (float f : {0.5f, 1.0f}) {
            const Vec2 q = p + v * (look * f);
            if (!walkable(a, q.x, q.y)) return false;
            if (authored) continue;
            const float h = ground_.height(q.x, q.y, h0);
            if ((h - h0) / (look * f) > 1.1f || tooDeep(a, h)) return false;
        }
        return true;
    };
    const float side = a.strafeDir < 0 ? -1.0f : 1.0f;
    for (float ang : STEER_ANGLES) {
        const Vec2 v1 = rotated(dir, ang * side);
        if (clear(v1)) return v1;
        if (ang == 0.0f) continue;
        const Vec2 v2 = rotated(dir, -ang * side);
        if (clear(v2)) return v2;
    }
    return dir;
}

void WorldSim::watchProgress(Actor& a, bool wants, float dt) {
    const Vec2 p = flatPos(a.anim.pos);
    if (!wants || length(p - a.stuckAt) > 1.0f) {
        a.stuckAt = p;
        a.stuckTime = 0;
        return;
    }
    a.stuckTime += dt;
}

void WorldSim::evade(Actor& a) {
    a.threat.clear();
    a.target = 0;
    a.hp = a.maxHp;
    a.evadeTime = 20.0f;  // at most this long deaf on the way home
    a.closest = 1e9f;
    a.stuckTime = 0;
    a.stuckAt = flatPos(a.anim.pos);
    if (!a.instance) a.ai = Actor::Ai::Idle;
}

void WorldSim::startAction(Actor& a, Action act) {
    a.anim.action = act;
    a.anim.actionTime = 0;
    if (act == Action::Attack1 || act == Action::Attack2 || act == Action::Attack3) {  // the classic sword combo
        a.swingId++;
        a.hitThisSwing.clear();
        a.anim.attackStyle = AttackStyle::Sword;
        a.anim.attackStep = uint8_t(act == Action::Attack1 ? 0 : act == Action::Attack2 ? 1 : 2);
        events_.push_back({CombatEvent::Swing, a.id, 0, 0, a.anim.pos, -1, AttackStyle::Sword, a.anim.attackStep});
    } else if (act == Action::Dodge) {
        const DodgeForm& form = movesOf(a).dodge;
        a.anim.dodgeMove = uint8_t(form.move), a.anim.dodgeBurst = form.burst;
        a.dodgeLanded = false, a.triggered[BASIC_SLOT] = {};
        a.energy = std::max(0.0f, a.energy - form.energy);
        a.energyDelay = ENERGY_REGEN_DELAY;
        a.perfectDodge = false;
        raiseArmored(a, TriggerEvent::ArmorDodge, a);
        windOfDodge(a);
        raiseDodge(a, TriggerEvent::Effect);
    }
}

bool WorldSim::rollsCritical(const Actor* attacker, const Actor& target) {
    if (!criticalHits_ || !attacker) return false;
    if (!duels(*attacker, target) && (!partyMember(*attacker) || target.faction != Faction::Hostile)) return false;
    return critRng_.chance(critChanceOf(*attacker));
}

bool WorldSim::parry(Actor& target, int attackerId, Vec3 from, float amount) {
    if (target.fx.parryTime <= 0 || amount <= 0) return false;
    target.fx.parryTime = 0;
    target.fx.parried = true;
    events_.push_back({CombatEvent::Absorb, attackerId, target.id, amount, (from + target.anim.pos) * 0.5f + Vec3{0, 1.2f, 0}});
    Actor* guardian = target.fx.parryBy ? find(std::exchange(target.fx.parryBy, 0)) : &target;
    if (!guardian || (guardian != &target && guardian->fx.parryTime <= 0)) return true;
    guardian->fx.parryTime = 0;
    answerGuard(*guardian, attackerId);
    return true;
}

void WorldSim::letGuardGo(Actor& a) {
    a.fx.parryTime = 0;
    a.fx.wardBreath = 0;
    answerGuard(a, 0);
}

void WorldSim::answerGuard(Actor& target, int attackerId) {
    target.fx.wardPause = 0;
    if (const SkillDef* sk = runningAbility(target); sk && sk->charge.active() && !target.ability.released)
        target.ability.released = true, target.ability.charge = std::min(target.ability.held / sk->charge.seconds, 1.0f);
    raiseWarded(target, attackerId);
    if (const SkillDef* sk = runningAbility(target); sk && sk->parries) target.ability.time = std::max(target.ability.time, sk->recovery - PARRY_RELEASE);
    target.fx.wardSlot = -1;
    if (target.fx.guard <= 0) target.fx.guardTime = 0;
}

void WorldSim::damage(Actor& attacker, Actor& target, float amount, float threatMul) {
    damageFrom(attacker.id, attacker.anim.pos, target, amount, threatMul);
}

void WorldSim::damageFrom(int attackerId, Vec3 from, Actor& target, float amount, float threatMul, bool stagger, bool seeping) {
    if (!target.alive() || predicting_) return;
    if (!seeping && threatMul > 0 && !evading(target) && parry(target, attackerId, from, amount)) return;
    if (heroUnharmed_ && &target == &actors_.front()) return;
    if (target.ability.active() && evading(target)) {
        if (!target.ability.evaded) events_.push_back({CombatEvent::PerfectDodge, attackerId, target.id, amount, target.anim.pos + Vec3{0, 1.1f, 0}});
        target.ability.evaded = true;
        raiseWarded(target, attackerId);
        return;
    }
    if (evading(target)) {
        if (!target.perfectDodge && target.faction == Faction::Player && amount > 0) {
            target.perfectDodge = true;
            target.energy = std::min(target.maxEnergy, target.energy + DODGE_ENERGY * 0.5f);
            target.momentum = 1.0f;
            target.momentumHold = std::max(target.momentumHold, 2.5f);
            events_.push_back({CombatEvent::PerfectDodge, attackerId, target.id, amount, target.anim.pos + Vec3{0, 1.1f, 0}});
        }
        return;
    }
    const bool scripted = threatMul <= 0;
    if (!scripted && !seeping && blownAside(target, attackerId, amount)) return;
    const Actor* attacker = find(attackerId);
    if (!scripted && attacker) amount *= attacker->fx.dazzleFactor();
    if (!scripted && !seeping) answerFromArmor(target, attackerId);
    const bool critical = !scripted && rollsCritical(attacker, target);
    if (critical) amount *= critDamageOf(*attacker);
    if (attacker && duels(*attacker, target)) amount *= DUEL_DAMAGE;
    if (!scripted && (target.rival || partyMember(target))) amount *= armorFactor(armorOf(target));
    if (target.kind == EnemyKind::Boss) amount *= raidDamageTaken(target);
    if (target.enemy.active()) amount *= enemyDamageTaken(target, {from.x, from.z});
    if (!scripted && stagger && attacker && target.mark.active()) amount *= useMark(*attacker, target, {from.x, from.z});
    if (target.ally.active()) amount *= allyDamageTaken(attacker);
    if (target.colossal != NOT_COLOSSAL) {
        amount *= colossalDamageTaken(target) * (fromSoldier(attackerId) ? SOLDIER_SHARE : 1.0f);
        if (amount <= 0) return;
        creditColossalDamage(attackerId, target, amount);
    }
    amount *= target.fx.curse.vulnerability() * target.fx.meltFactor();
    if (target.fx.exposeTime > 0) amount *= 1.0f + target.fx.expose;
    if (!scripted && attacker) amount *= attacker->fx.weakFactor();
    if (!scripted && !seeping) amount = shareBurden(attackerId, from, target, amount);
    const Vec3 mid = (from + target.anim.pos) * 0.5f + Vec3{0, 1.2f, 0};
    target.lastAttacker = attackerId;
    if (target.instance && target.faction == Faction::Hostile && !target.engaged) engagePack(target);
    // ---- classes: threat on hostiles, then the steam shield's reduction and absorb on the target
    if (target.faction == Faction::Hostile)
        if (const Actor* by = find(attackerId); by && by->faction == Faction::Player)
            target.threat.add(attackerId, amount * classDef(by->cls).threat * threatMul);
    if (target.fx.guardTime > 0) {
        const float blocked = amount * (1.0f - target.fx.guardFactor());
        holdPressure(target, blocked);
        target.fx.blocked += blocked;
        amount *= target.fx.guardFactor();
        if (target.fx.parryTime <= 0) raiseWarded(target, attackerId);
    }
    if (!scripted) amount = flankedHarm(attacker, target, amount);
    if (!scripted && !seeping) amount = thornsSoften(target, amount);
    if (!scripted && !seeping) prickBack(target, attackerId);
    if (!scripted && !seeping) amount = softenedByPetal(target, attackerId, amount);
    if (!scripted && !seeping) amount = huntPrey(attackerId, target, amount);
    if (target.enemy.barrier > 0 && (amount = barrierAbsorbs(target, amount, attackerId, mid)) <= 0) return;
    if (target.fx.shield > 0) {
        const float absorbed = std::min(target.fx.shield, amount);
        target.fx.shield -= absorbed;
        amount -= absorbed;
        events_.push_back({CombatEvent::Absorb, attackerId, target.id, absorbed, mid});
        if (amount <= 0) return;
    }
    // ---- /classes
    const float booked = allyBooked(find(attackerId), target, amount);
    if (booked < amount && booked <= 0) return;
    amount = booked;
    if (!scripted && gathersInCracks(target, attackerId, amount, mid)) return;
    amount = carriedAlone(target, amount);
    if (!scripted && !seeping) feedCurrent(attackerId, target, amount);
    harm(attackerId, from, target, amount, stagger, critical);
}

void WorldSim::harm(int attackerId, Vec3 from, Actor& target, float amount, bool stagger, bool critical) {
    if (target.enemy.presenting > 0) return;
    const Vec3 mid = (from + target.anim.pos) * 0.5f + Vec3{0, 1.2f, 0};
    const bool cannotFall = target.decoy.active() || target.fx.undyingTime > 0;
    const bool mayNeedGrace = !cannotFall || target.fx.hallowTime > 0;
    if (mayNeedGrace && savedByGrace(target, amount)) return;
    const float before = target.hp;
    target.hp = cannotFall ? std::max(1.0f, target.hp - amount) : target.hp - amount;
    target.regenDelay = 6.0f;
    target.enemy.unharmed = 0;
    stealLife(attackerId, target, before - std::max(target.hp, 0.0f));
    noteLoss(target, before - std::max(target.hp, 0.0f));
    if (target.hp <= 0) {
        target.hp = 0;
        target.fx.curse = {};
        target.fx.stillTime = 0, target.fx.cracks = {};
        burstMark(target, MARK_FUSE);
        queueBlast(target, MARK_FUSE);
        shatter(attackerId, target);
        loseVenom(target);
        loseMarksmanStates(target);
        loseBladeElements(target);
        endRemedyElements(target);
        startAction(target, Action::Death);
        target.deadTime = 0;
        abandonSkill(target);
        {
            const Vec2 toA{from.x - target.anim.pos.x, from.z - target.anim.pos.z};
            target.anim.hitDir = dot(toA, toA) > 1e-6f ? angleDiff(target.anim.yaw, std::atan2(toA.x, toA.y)) : 0.0f;
            applyHitImpulse(target.anim, target.anim.hitDir, 1.1f);
        }
        events_.push_back({CombatEvent::Kill, attackerId, target.id, amount, mid});
        events_.back().critical = critical;
        if (target.enemy.active()) enemyDefeated(target);
        if (target.ally.active()) allyFell(target);
        if (run_.active && target.instance) {
            if (target.faction == Faction::Hostile) {
                if (target.pack >= 0) run_.trash += DungeonLayout::trashValue(target.kind);
            } else if (!run_.completed) {
                run_.deaths++;
                run_.elapsed += 5.0f;
            }
        }
    } else {
        const Vec2 toA{from.x - target.anim.pos.x, from.z - target.anim.pos.z};
        const float hitDir = dot(toA, toA) > 1e-6f ? angleDiff(target.anim.yaw, std::atan2(toA.x, toA.y)) : 0.0f;
        const float bossScale = target.kind == EnemyKind::Boss ? 0.35f : 1.0f;
        jarFlight(target, amount, attackerId);
        const float force = std::clamp(amount / std::max(target.maxHp, 1.0f) * 3.5f + (stagger ? 0.35f : 0.15f), 0.2f, 1.4f) * bossScale;
        applyHitImpulse(target.anim, hitDir, force);
        const bool braced = target.ally.active() && (target.fx.guardTime > 0 || amount < HEAVY_BLOW_SHARE * target.maxHp);
        const bool flinch = stagger && !braced && (!target.enemy.active() || enemyFlinches(target, amount)) && target.kind != EnemyKind::Boss && !target.ability.active() &&
                            !(target.slot >= 0 && target.anim.action != Action::None && target.anim.action != Action::Hit);
        if (flinch) {
            startAction(target, Action::Hit);
            target.anim.hitDir = hitDir;
        }
        const SkillDef* running = runningAbility(target);
        if (running && running->cancel.interruptible && target.ability.time < running->firstEffect() && amount >= HEAVY_BLOW_SHARE * target.maxHp)
            breakAbility(target, attackerId);
        events_.push_back({CombatEvent::Hit, attackerId, target.id, amount, mid});
        events_.back().critical = critical;
        if (!target.enemy.active() || flinch) target.attackCooldown = std::max(target.attackCooldown, 0.6f);
    }
}

void WorldSim::heal(Actor& healer, Actor& target, float amount, float shield, float shieldTime) {
    if (!target.alive() || predicting_) return;
    const float before = target.hp;
    if (rivalsStanding() > 0) amount *= DUEL_DAMAGE, shield *= DUEL_DAMAGE;
    target.hp = std::min(target.maxHp, target.hp + amount);
    if (shield > 0) {
        target.fx.shield = std::max(target.fx.shield, shield);
        target.fx.shieldTime = std::max(target.fx.shieldTime, shieldTime);
    }
    const float done = target.hp - before;
    if (partyMember(healer) && !healer.bot && district() && done > 0) districts_->credit(map_->id, healer.name, ContributionKind::Support, done * SUPPORT_POINTS);
    if (done > 0) events_.push_back({CombatEvent::Heal, healer.id, target.id, done, target.anim.pos + Vec3{0, 1.8f, 0}});
    // healing draws the attention of every enemy already fighting the party (half the healed amount, spread)
    const float t = done * 0.5f * classDef(healer.cls).threat;
    if (t <= 0) return;
    for (Actor& e : actors_)
        if (e.faction == Faction::Hostile && e.alive() && !e.threat.empty() && e.instance == healer.instance) e.threat.add(healer.id, t);
}

// ---- class basic attacks (party members); enemies and guards keep the sword combo below

const MoveForm& WorldSim::movesOf(const Actor& a) {
    static const MoveForm PLAIN;
    if (!heroic(a) || a.slot < 0 || a.external) return PLAIN;
    return abilityLibrary().moves[size_t(a.cls)][size_t(a.anim.attackForm)];
}

void WorldSim::raiseDodge(Actor& a, TriggerEvent on) {
    const AbilityId carrier = movesOf(a).dodge.carrier;
    if (predicting_ || carrier == AbilityId::None) return;
    raise(a, on, {abilityDef(carrier), BASIC_SLOT, a.anim.pos, a.dodgeWorld, 0, 0, 1.0f});
}

void WorldSim::landDodge(Actor& a) {
    if (a.anim.action != Action::Dodge || inDodgeBurst(a.anim)) return;
    if (!std::exchange(a.dodgeLanded, true)) raiseDodge(a, TriggerEvent::Strike);
}

const BasicAttack* WorldSim::classAttack(const Actor& a) const {
    if (!heroic(a) || a.slot < 0 || a.external) return nullptr;
    const AttackStyle st = classDef(a.cls).attackStyle;
    return st == AttackStyle::Sword ? nullptr : &basicAttack(st, a.anim.attackForm);
}

float WorldSim::actionLength(const Actor& a) const {
    const CharacterState& s = a.anim;
    if (s.action == Action::Dodge) return dodgeLength(s);
    if (s.action == Action::Skill) return std::max(skillLength(s), 1e-3f);
    if (isAttack(s.action))
        if (const BasicAttack* ba = classAttack(a)) return ba->at(s.attackStep).duration();
    return actionDuration(s.action);
}

void WorldSim::startClassStep(Actor& a, int step) {
    const BasicAttack* ba = classAttack(a);
    if (!ba) return;
    CharacterState& s = a.anim;
    s.action = step == 0 ? Action::Attack1 : step == 1 ? Action::Attack2 : Action::Attack3;  // step 3 is Attack3 too
    s.actionTime = 0;
    s.attackStyle = ba->style;
    s.attackStep = uint8_t(step);
    a.combo = step + 1;
    a.swingId++;
    a.hitThisSwing.clear();
    a.shotFired = a.blowRaised = false;
    a.triggered[BASIC_SLOT] = {};
    if (!ba->projectile || step == RIFLE_VENT)  // a shot announces itself with CombatEvent::Shot when it leaves the muzzle
        events_.push_back({CombatEvent::Swing, a.id, 0, 0, s.pos, -1, ba->style, uint8_t(step)}), events_.back().form = s.attackForm;
}

int WorldSim::openingStep(const Actor& a, const BasicAttack& attack) const {
    return attack.lastBeforeCooling() && a.heat + 1 >= attack.heatShots ? RIFLE_LAST_SHOT : 0;
}

/** Metres per second a blow carries its fighter: less right before an enemy, and a fighter at range only steps up to somebody close. */
float WorldSim::strideOfBlow(const Actor& a, const AttackStep& step) const {
    constexpr float SETS_OFF = 0.35f, ARMS_LENGTH = 1.25f, AHEAD = 0.9f, SETTLES_IN = 0.06f;
    const CharacterState& s = a.anim;
    if (step.advance <= 0 || s.airborne || s.actionTime < SETS_OFF * step.windup || s.actionTime > step.windup + step.active) return 0;
    float room = step.waveRange > 0 ? 0.0f : step.advance, nearest = std::numeric_limits<float>::max();
    const float notices = step.range + step.advance;
    for (const Actor& o : actors_) {
        const Vec2 way = flatPos(o.anim.pos) - flatPos(s.pos);
        if (o.faction == a.faction || !o.reachable() || length(way) > notices + colossalGirth(o) || std::abs(angleDiff(s.yaw, std::atan2(way.x, way.y))) > AHEAD) continue;
        nearest = std::min(nearest, std::max(0.0f, length(way) - colossalGirth(o) - ARMS_LENGTH * std::max(1.0f, o.anim.scale)));
    }
    if (nearest < std::numeric_limits<float>::max()) room = nearest;
    const float seconds = (1 - SETS_OFF) * step.windup + step.active - SETTLES_IN;
    return std::min(room / SETTLES_IN, step.advance / std::max(seconds, SETTLES_IN));
}

void WorldSim::raiseBlow(Actor& a, const AttackStep& step, TriggerEvent on, const Actor* struck, float share) {
    if (predicting_ || step.carrier == AbilityId::None) return;
    constexpr float ALL_AROUND = 2.5f, MIDDLE_OF_THE_CUT = 0.5f;
    const Vec2 facing{std::sin(a.anim.yaw), std::cos(a.anim.yaw)};
    const float ahead = step.arc > ALL_AROUND ? 0.0f : MIDDLE_OF_THE_CUT * step.range;
    const Vec3 where = struck && on == TriggerEvent::Hit ? struck->anim.pos : a.anim.pos + Vec3{facing.x * ahead, 0, facing.y * ahead};
    raise(a, on, {abilityDef(step.carrier), BASIC_SLOT, where, facing, struck ? struck->id : 0, 0, share});
}

/** The shot leaves the muzzle when the wind-up ends, at the aimed target, else straight ahead. */
void WorldSim::fireBasicShot(Actor& a, const BasicAttack& attack, const AttackStep& step) {
    CharacterState& s = a.anim;
    a.shotFired = true;
    ++a.heat;
    if (predicting_) return;
    Vec2 dir{std::sin(s.yaw), std::cos(s.yaw)};
    const Actor* mark = find(a.aimTarget);
    if (mark && mark->alive() && mark->faction != a.faction) {
        const Vec2 d = flatPos(mark->anim.pos) - flatPos(s.pos);
        if (length(d) > 1e-3f && length(d) < step.range + 4.0f) dir = d * (1.0f / length(d));
    }
    Projectile shot;
    shot.owner = a.id;
    shot.from = a.faction;
    shot.pos = s.pos + Vec3{dir.x * 0.5f, 1.35f * s.scale, dir.y * 0.5f};
    shot.climb = mark ? climbTowards(mark, shot.pos, s.airborne) : climbOfView(a);
    shot.speed = attack.projectileSpeed;
    shot.left = step.range;
    shot.damage = step.damage * outgoing(a);
    shot.threat = step.threat;
    shot.knockback = step.knockback;
    shot.homing = step.homing;
    shot.pierces = step.pierces;
    shot.ability = step.carrier;
    for (int k = 0; k < step.pellets; ++k) {
        shot.dir = rotateOnGround(dir, step.spread * (float(k) - 0.5f * float(step.pellets - 1)));
        projectiles_.push_back(shot);
    }
    a.momentum = std::min(1.0f, a.momentum + 0.25f);
    a.momentumHold = std::max(a.momentumHold, 1.35f);
    raiseBlow(a, step, TriggerEvent::Effect, nullptr);
    events_.push_back({CombatEvent::Shot, a.id, a.aimTarget, shot.damage, shot.pos, -1, attack.style, s.attackStep}), events_.back().form = s.attackForm;
}

void WorldSim::classAttackHits(Actor& a, const BasicAttack& ba) {
    CharacterState& s = a.anim;
    const AttackStep& st = ba.at(s.attackStep);
    if (s.actionTime < st.windup) return;
    if (ba.projectile) {
        if (st.move != AttackMove::Vent && !a.shotFired) fireBasicShot(a, ba, st);
        return;
    }
    if (!std::exchange(a.blowRaised, true)) raiseBlow(a, st, TriggerEvent::Effect, nullptr);
    if (s.actionTime >= st.windup + st.active || a.shotFired) return;
    const float kineticMul = 1.0f + 0.15f * a.momentum;
    const float reach = st.range * s.scale, dmg = st.damage * outgoing(a) * kineticMul;
    if (a.faction == Faction::Player && !predicting_) igniteDuds(a.instance, s.pos, reach, s.yaw, st.arc), batWhirls(a, reach);
    for (size_t i = 0; i < actors_.size(); ++i) {
        Actor& o = actors_[i];
        if (o.id == a.id || o.faction == a.faction || !o.reachable()) continue;
        if (std::find(a.hitThisSwing.begin(), a.hitThisSwing.end(), o.id) != a.hitThisSwing.end()) continue;
        const Vec2 d{o.anim.pos.x - s.pos.x, o.anim.pos.z - s.pos.z};
        const float dist = length(d);
        const bool level = std::abs(o.anim.pos.y - s.pos.y) <= (o.colossal != NOT_COLOSSAL ? COLOSSAL_REACH_UP : s.airborne ? AIR_ATTACK_REACH : 1.5f * s.scale);
        if (dist > reach + colossalGirth(o) || !level) continue;
        const bool beneath = s.airborne && dist < 0.5f * (s.pos.y - o.anim.pos.y);
        if (!beneath && std::abs(angleDiff(s.yaw, std::atan2(d.x, d.y))) > st.arc) continue;
        a.hitThisSwing.push_back(o.id);
        a.hitStop = o.hitStop = 0.045f + 0.02f * a.momentum;
        a.momentum = std::min(1.0f, a.momentum + 0.25f);
        a.momentumHold = std::max(a.momentumHold, 1.35f);
        raiseArmored(a, TriggerEvent::ArmorHit, o);
        chargedStrike(a, a.anim.pos, o);
        damageFrom(a.id, s.pos, o, dmg, st.threat, st.stagger);
        if (a.hitThisSwing.size() == 1) shadeRemembers(a, dmg);
        addNotches(a, o, st.notches, nullptr, -1);
        raiseBlow(a, st, TriggerEvent::Hit, &o);
        if (a.hitThisSwing.size() == 1) raiseBlow(a, st, TriggerEvent::Strike, &o);
        if (st.knockback > 0 && o.alive() && o.kind != EnemyKind::Boss && o.kind != EnemyKind::Brute && o.casting <= 0)
            shove(o, d, st.knockback, 0.2f);  // shield bash: shoved back
        if (st.heal > 0 && a.hitThisSwing.size() == 1) {  // Funkenglut: the first hit of the step heals the lowest ally
            Actor* low = nullptr;
            float k = 1.0f;
            for (Actor& m : actors_)
                if (m.faction == a.faction && m.slot >= 0 && m.alive() && m.instance == a.instance && m.hp < m.maxHp &&
                    length(flatPos(m.anim.pos) - flatPos(s.pos)) <= ba.sparkRange && m.hp / m.maxHp < k)
                    k = m.hp / m.maxHp, low = &m;
            if (low) heal(a, *low, st.heal * healingOf(a), 0, 0);
        }
    }
    if (st.waveRange > 0) sendBasicWave(a, st, ba.projectileSpeed);
}

void WorldSim::sendBasicWave(Actor& a, const AttackStep& step, float speed) {
    constexpr float WAVE_TILT = 0.35f;
    a.shotFired = true;
    if (predicting_) return;
    const CharacterState& s = a.anim;
    Vec2 dir{std::sin(s.yaw), std::cos(s.yaw)};
    const Actor* mark = a.aimTarget ? find(a.aimTarget) : nullptr;
    if (mark && (!mark->reachable() || mark->faction == a.faction)) mark = nullptr;
    if (mark) {
        const Vec2 d = flatPos(mark->anim.pos) - flatPos(s.pos);
        if (length(d) > 1e-3f) dir = d * (1.0f / length(d));
    }
    Projectile wave;
    wave.owner = a.id;
    wave.from = a.faction;
    wave.dir = dir;
    wave.pos = s.pos + Vec3{dir.x * 0.5f, 1.35f * s.scale, dir.y * 0.5f};
    wave.climb = mark ? climbTowards(mark, wave.pos, s.airborne) : 0.0f;
    wave.speed = speed;
    wave.left = step.waveRange;
    wave.damage = step.damage * WAVE_SHARE * outgoing(a);
    wave.threat = step.threat;
    wave.width = step.waveWidth;
    wave.tilt = s.attackStep % 2 == 1 ? -WAVE_TILT : WAVE_TILT;
    wave.ability = step.carrier, wave.share = WAVE_SHARE;
    wave.pierces = MAX_WAVE_BODIES;
    wave.hits = a.hitThisSwing;
    projectiles_.push_back(std::move(wave));
}

void WorldSim::updateCombat(Actor& a, float dt) {
    constexpr float STARTLED_IN_ICE = 0.12f;
    CharacterState& s = a.anim;
    if (s.action == Action::None) return;
    if (a.ability.active()) s.actionTime = a.ability.time;
    else if (heldInIce(a)) s.actionTime = std::min(s.actionTime, STARTLED_IN_ICE);
    else s.actionTime += (a.hitStop > 0 ? dt * 0.1f : dt) * a.enemy.rate * (s.action == Action::Attack1 || s.action == Action::Attack2 || s.action == Action::Attack3 ? a.fx.tempoFactor() : 1.0f);
    const BasicAttack* ba = classAttack(a);
    if (a.swoopTime > 0 && ba && isAttack(s.action)) s.actionTime = std::min(s.actionTime, 0.95f * ba->at(s.attackStep).windup);
    const float dur = actionLength(a);
    const float t = s.actionTime / dur;
    const bool attacking = s.action == Action::Attack1 || s.action == Action::Attack2 || s.action == Action::Attack3;
    if (attacking && ba) {
        classAttackHits(a, *ba);
    } else if (attacking && inHitWindow(s.action, t)) {
        const float kineticMul = 1.0f + 0.15f * a.momentum;
        const float dmg = (s.action == Action::Attack3 ? 26.0f : 14.0f) * (a.faction == Faction::Player ? 1.0f : 0.8f) * outgoing(a) * kineticMul;
        const float reach = 2.3f * s.scale;
        for (Actor& o : actors_) {
            if (a.heavySwing) break;
            if (o.id == a.id || o.faction == a.faction || !o.reachable()) continue;
            if (std::find(a.hitThisSwing.begin(), a.hitThisSwing.end(), o.id) != a.hitThisSwing.end()) continue;
            const Vec2 d{o.anim.pos.x - s.pos.x, o.anim.pos.z - s.pos.z};
            const float dist = length(d);
            if (dist > reach || std::abs(o.anim.pos.y - s.pos.y) > 1.5f * s.scale) continue;
            if (std::abs(angleDiff(s.yaw, std::atan2(d.x, d.y))) > 1.25f) continue;
            a.hitThisSwing.push_back(o.id);
            a.hitStop = o.hitStop = 0.045f + 0.02f * a.momentum;
            a.momentum = std::min(1.0f, a.momentum + 0.25f);
            a.momentumHold = std::max(a.momentumHold, 1.35f);
            damage(a, o, dmg);
        }
    }
    if (t >= 1.0f && s.action != Action::Death) {
        const bool chain = a.queuedAttack && attacking;
        a.queuedAttack = false;
        finishAbility(a);
        if (attacking && ba && ba->projectile && s.attackStep != RIFLE_VENT && a.heat >= ba->heatShots) {
            a.heat = 0;  // the rifle is hot: vent instead of the next shot
            startClassStep(a, RIFLE_VENT);
        } else if (chain) {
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
    CharacterState& s = a.anim;
    if (a.fx.stunTime > 0) {  // class skill stun: stands (a knock-back still carries it)
        Vec2 d{0, 0};
        float sp = 0;
        bool turn = false;
        busyMove(a, d, sp, turn);
        moveActor(a, d, sp, dt, false);
        return;
    }
    a.aiTimer -= dt;
    a.attackCooldown -= dt;
    // evading (gave up a chase): run home, deaf to everyone, until there or the time is up
    if (a.evadeTime > 0) {
        a.evadeTime -= dt;
        a.threat.clear();
        a.target = 0;
        const float home = length(a.home - flatPos(s.pos));
        if (home < 1.0f) a.evadeTime = 0;
        if (a.evadeTime <= 0) a.calm = 12.0f;  // home (or gave up): don't run straight back at the same wall
        const bool go = home >= 1.0f && s.action == Action::None;
        const Vec2 desired = go ? steer(a, a.home) : Vec2{0, 0};
        moveActor(a, desired, go ? RUN : 0.0f, dt, go);
        watchProgress(a, go, dt);
        if (a.stuckTime > 8.0f) a.home = flatPos(s.pos), a.evadeTime = 0, a.calm = 12.0f, a.stuckTime = 0;  // no way back: settle here
        return;
    }
    if (a.calm > 0) a.calm -= dt;
    // the party member it hates most (taunt, threat), else whoever comes within aggro range
    const Actor* t = pickEnemyTarget(a, a.threat.empty() ? (a.calm > 0 ? 0.0f : 22.0f) : 40.0f);
    if (!t) a.threat.clear();
    a.target = t ? t->id : 0;
    const Vec2 toP = t ? Vec2{t->anim.pos.x - s.pos.x, t->anim.pos.z - s.pos.z} : Vec2{0, 0};
    const float dist = t ? length(toP) : 1e9f;
    const bool busy = s.action != Action::None;
    Vec2 desired{0, 0};
    float maxSpeed = WALK;
    bool turn = true;
    if (!t || a.ai != Actor::Ai::Chase) a.closest = 1e9f, a.stuckTime = 0;  // a fresh chase
    if (t) a.ai = dist < 3.2f ? Actor::Ai::Strafe : Actor::Ai::Chase;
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
                desired = steer(a, a.wanderTarget) * 0.6f;
            }
            break;
        }
        case Actor::Ai::Chase:
            // around walls and steep ground; gives up (evades home) when it can't close in for a while -
            // the target stands behind the city wall or on a cliff - or when dragged too far from home
            // (a target running away at full tilt is a kite, not a wall: only count while it holds still or we're pinned)
            if (dist < a.closest - 1.0f) a.closest = dist, a.stuckTime = 0;
            else if (!busy && (t->speed < 2.5f || a.speed < 1.0f)) a.stuckTime += a.speed < 1.0f ? 2.0f * dt : dt;  // pinned: sooner
            if (a.stuckTime > 5.0f || length(a.home - flatPos(s.pos)) > 60.0f) {
                evade(a);
                return;
            }
            desired = steer(a, flatPos(t->anim.pos));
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
            if (!busy && a.attackCooldown <= 0 && dist < 2.2f) {
                a.combo = rng_.chance(0.3) ? 2 : 0;
                a.combo = a.combo % 3 + 1;
                startAction(a, a.combo == 3 ? Action::Attack3 : Action::Attack1);
                a.attackCooldown = float(rng_.range(0.95, 1.85));
            }
            break;
        }
    }
    if (busy) {
        desired = s.action == Action::Hit ? Vec2{-std::sin(s.yaw), -std::cos(s.yaw)} * 0.4f : Vec2{0, 0};
        maxSpeed = 1.0f;
        turn = false;
    }
    busyMove(a, desired, maxSpeed, turn);  // knock-back
    moveActor(a, desired, maxSpeed, dt, turn);
}

const AirDrop* WorldSim::airDropFor(Vec2 fallen) const {
    const DistrictDef* def = district();
    if (!def || def->airDrops.empty()) return nullptr;
    const bool titan = colossusFights();
    const RouteProgress* route = titan ? &colossalRoute() : nullptr;
    const std::string next = route && route->travelling() ? def->colossus.route.nodes[size_t(def->colossus.route.edges[size_t(route->edge)].to)].id : "";
    const AirDrop *best = nullptr, *farthest = nullptr;
    float bestDistance = 1e9f, farthestDistance = -1;
    for (const AirDrop& drop : def->airDrops) {
        const float fromTitan = titan ? length(drop.at - colossus_.at) : 1e9f, distance = length(drop.at - fallen);
        if (fromTitan > farthestDistance) farthest = &drop, farthestDistance = fromTitan;
        if (fromTitan < AIR_DROP_CLEARANCE || drop.id == next || distance >= bestDistance) continue;
        best = &drop, bestDistance = distance;
    }
    return best ? best : farthest;
}

void WorldSim::airDrop(Actor& hero, const AirDrop& drop) {
    CharacterState& s = hero.anim;
    const Vec2 at = findSpawn(drop.at.x, drop.at.y);
    const float floor = floorAt(at);
    float height = AIR_DROP_HEIGHT, roof = 0;
    if (authoredCol_ && !authoredCol_->empty() && authoredCol_->raycast({at.x, floor + HEAD_HEIGHT, at.y}, {0, 1, 0}, height, roof)) height = roof - AIR_DROP_CEILING_GAP;
    const Vec2 ahead = (colossusFights() ? colossus_.at : district()->heart) - at;
    s.yaw = std::atan2(ahead.x, ahead.y);
    s.velocity = {0, 0};
    s.diving = s.airborne = height > LOWEST_AIR_DROP;
    s.vertVel = s.diving ? -DIVE_ENTRY_SPEED : 0.0f;
    s.pos = {at.x, s.diving ? floor + height : floor, at.y};
    hero.diveTime = 0;
    hero.flare = false;
}

void WorldSim::rise(Actor& p) {
    p.hp = p.maxHp;
    p.energy = p.maxEnergy;
    p.steam = p.maxSteam;
    p.steamDelay = 0;
    p.deadTime = 0;
    p.steamBoosting = p.anim.boosting = false;
    p.anim.action = Action::None;
    p.anim.airborne = false;
    if (trial_.active) {
        ++trial_.falls;
        return returnToTrial(p);
    }
    if (const AirDrop* drop = airDropFor(flatPos(p.anim.pos))) {
        airDrop(p, *drop);
        return;
    }
    const Vec2 at = findSpawn(p.anim.pos.x + 30, p.anim.pos.z + 30);
    p.anim.pos = {at.x, ground_.height(at.x, at.y), at.y};
}

/** Free fall after an air drop: steered by the movement keys until the jet ignites, by hand or just in time. */
void WorldSim::skydive(Actor& p, const PlayerInput& in, float dt) {
    CharacterState& s = p.anim;
    const float y0 = s.pos.y;
    p.diveTime += dt;
    const float wanted = std::min(1.0f, length(in.move));
    if (wanted > 0.1f) s.yaw += angleDiff(s.yaw, std::atan2(in.move.x, in.move.y)) * (1.0f - std::exp(-dt * DIVE_TURN_RATE));
    const Vec2 target = s.velocity + (in.move * DIVE_STEER_SPEED - s.velocity) * (1.0f - std::exp(-dt * DIVE_CONTROL));
    const float speed = length(target);
    const Vec2 course = speed > 1e-4f ? target * (1.0f / speed) : Vec2{0, 0};
    const int sub = std::clamp(int(std::ceil(speed * dt / MAX_MOVE_STEP)), 1, 8);
    for (int k = 0; k < sub; ++k) moveActor(p, course, speed, dt / float(sub), false, 1e3f, 1e3f);
    const float drag = s.vertVel * s.vertVel / (DIVE_TERMINAL_SPEED * DIVE_TERMINAL_SPEED);
    const float floor = ground_.height(s.pos.x, s.pos.z, y0);
    s.airborne = true;
    fall(s, y0, floor, dt, GRAVITY * drag);
    const float stopping = s.vertVel * s.vertVel / (2.0f * (STEAM_BRAKE_ACCEL - GRAVITY)) + FLARE_MARGIN;
    const bool byHand = in.jumpHeld && p.diveTime > DIVE_IGNITION_DELAY;
    if (!s.airborne) s.diving = false;
    if (!byHand && s.pos.y - floor > stopping) return;
    s.diving = false;
    p.flare = !byHand;
}

/** A pressed ability waits a moment for the running one to let it through. */
void WorldSim::castQueued(Actor& p, const PlayerInput& in, float dt) {
    CharacterState& s = p.anim;
    constexpr float SKILL_BUFFER_SECONDS = 0.25f;
    if (p.queuedSkillTimer > 0) {
        p.queuedSkillTimer = std::max(0.0f, p.queuedSkillTimer - dt);
        if (p.queuedSkillTimer <= 0) p.queuedSkill = -1;
    }
    if (in.target) p.target = in.target;
    if (in.skill >= 0 && in.skill < SKILL_SLOTS) {
        p.queuedSkill = in.skill;
        p.queuedSkillTimer = SKILL_BUFFER_SECONDS;
    }
    if (p.queuedSkill >= 0) {
        const int slot = p.queuedSkill;
        const SkillDef& sk = skillOf(p, slot);
        const int target = skillAimTarget(p, in, sk);
        const SkillDef* running = runningAbility(p);
        const bool free = !running || p.ability.time >= running->cancel.chainFrom;
        if (free && length(in.aim) > 0.1f && skillReady(p, slot)) s.yaw = std::atan2(in.aim.x, in.aim.y);
        if (useSkill(p, slot, target)) {
            p.queuedSkill = -1;
            p.queuedSkillTimer = 0;
        }
    }
}

void WorldSim::updatePlayer(Actor& p, const PlayerInput& in, float dt) {
    if (!p.alive()) return;
    CharacterState& s = p.anim;
    landDodge(p);
    s.flightMove = uint8_t(movesOf(p).flight.move);
    if (s.diving) return skydive(p, in, dt);
    if (rideRope(p, in, dt)) return;
    const bool moving = length(in.move) > 0.1f;
    const float speedGoal = std::clamp(p.speed / PLAYER_SPRINT, 0.0f, 1.0f);
    p.wish = in.move;
    p.aimsDown = in.aimsDown;
    p.aimRise = in.aimRise;
    if (s.action == Action::Dodge || p.dashTime > 0 || (p.ability.active() && p.anim.actionTime > 0)) {
        p.momentum = 1.0f;
        p.momentumHold = std::max(p.momentumHold, 1.6f);
    } else if (moving && !isAttack(s.action)) {
        p.momentum = std::min(1.0f, p.momentum + (speedGoal - p.momentum) * (1.0f - std::exp(-dt * 4.5f)));
        p.momentumHold = std::max(0.0f, p.momentumHold - dt);
    } else if (p.momentumHold > 0) {
        p.momentumHold = std::max(0.0f, p.momentumHold - dt);
    } else if (!isAttack(s.action) && s.action != Action::Skill) {
        p.momentum = std::max(0.0f, p.momentum - 1.25f * dt);
    }
    castQueued(p, in, dt);
    const BasicAttack* ba = classAttack(p);
    if (in.attack && p.dashTime <= 0) {
        const bool chaining = ba && comboChainable(s, *ba);
        const bool free = s.action == Action::None || s.action == Action::Cast || (s.action == Action::Dodge && !inDodgeBurst(s)) || skillRecovery(p);
        if (chaining) {
            if (ba->sendsWaves() || s.airborne) aimShot(p, in, *ba);
            startClassStep(p, (s.attackStep + 1) % ba->steps);
        } else if (free) {
            p.holstered = false;
            finishAbility(p);
            if (ba && (ba->projectile || ba->sendsWaves() || s.airborne)) aimShot(p, in, *ba);
            if (ba) startClassStep(p, openingStep(p, *ba));
            else p.combo = 1, startAction(p, Action::Attack1);
        }
    }
    if (in.dodge && !inDodgeBurst(s) && p.energy >= movesOf(p).dodge.energy) {
        Vec2 dir = moving ? in.move * (1.0f / length(in.move)) : Vec2{-std::sin(s.yaw), -std::cos(s.yaw)};
        if (moving && in.sprint && in.target == 0 && !aimAssist(p, dir, 8.0f, false)) s.yaw = std::atan2(dir.x, dir.y);
        const Vec2 fwd{std::sin(s.yaw), std::cos(s.yaw)}, right{-fwd.y, fwd.x};
        p.dodgeWorld = dir;
        s.dodgeDir = {dot(dir, right), dot(dir, fwd)};
        p.queuedSkill = -1;
        p.queuedSkillTimer = 0;
        p.dashTime = 0;
        p.dashSpeed = 0;
        p.combo = 0;
        if (s.airborne) s.vertVel = 0;
        if (const SkillDef* running = runningAbility(p); running && p.ability.time < running->firstEffect()) refundSkill(p, p.ability.slot);
        finishAbility(p);
        startAction(p, Action::Dodge);
    }
    if (in.jump && !s.airborne && (s.action == Action::None || inRecovery(s, ba) || skillRecovery(p))) {
        if (const AbilityZone* rope = ropeInReach(p)) return boardRope(p, *rope);
        s.action = Action::None;
        finishAbility(p);
        p.combo = 0;
        s.airborne = true;
        s.vertVel = JUMP_SPEED;
    }
    if (in.toggleWeapon) {
        const bool drawn = !p.holstered && p.combatTime < WEAPON_STOW_AFTER;
        p.holstered = drawn;
        if (!drawn) p.combatTime = 0;
    }
    const float beforeAbility = s.pos.y;
    steerCharge(p, in, dt);
    lookDown(p, dt);
    if (advanceAbility(p, dt)) {
        const bool aloft = p.ability.aloft && s.airborne;
        p.steamBoosting = aloft && in.jumpHeld && p.steam > 0;
        p.flare = false;
        if (aloft && swoopWithAbility(p, dt)) {
            p.ability.aloft = s.airborne;
        } else if (aloft) {
            const float thrust = burnSteam(p, in, dt);
            if (thrust <= 0) s.vertVel = -AIR_ABILITY_SINK;
            settleInAir(p, beforeAbility, thrust > 0 ? thrust : GRAVITY, dt);
            p.ability.aloft = s.airborne;
        }
        s.boosting = p.steamBoosting;
        updateCombat(p, dt);
        s.momentum = p.momentum;
        return;
    }
    const bool inTheHand = ba && !ba->projectile && !ba->sendsWaves();
    if (inTheHand && isAttack(s.action) && s.actionTime < ba->at(s.attackStep).windup && swoop(p, AIR_ATTACK_REACH, dt)) {
        s.boosting = false;
        updateCombat(p, dt);
        s.momentum = p.momentum;
        return;
    }
    p.swoopTime = 0;
    Vec2 desired = in.move;
    float maxSpeed = (in.sprint ? PLAYER_SPRINT : PLAYER_RUN) * p.boosts.factor(HeroStat::Speed) * p.fx.hasteFactor();
    bool turn = true;
    if (isAttack(s.action) && p.dashTime <= 0) {
        const float t = s.actionTime / actionLength(p);
        const Vec2 facing{std::sin(s.yaw), std::cos(s.yaw)};
        const bool rifle = ba && ba->projectile, ranged = rifle || (ba && ba->sendsWaves());
        const bool finisher = ba ? s.attackStep + 1 >= ba->steps : s.action == Action::Attack3;
        if (!moving) {
            const float lunge = finisher ? 0.95f : 0.65f;
            desired = facing * (!ranged && !s.airborne && t > 0.15f && t < 0.52f ? lunge : 0.0f);
            maxSpeed = (finisher ? 2.8f : 2.1f) + 1.6f * p.momentum;
            if (ba) maxSpeed = strideOfBlow(p, ba->at(s.attackStep)), desired = facing * (maxSpeed > 0 ? 1.0f : 0.0f);
        } else if (!rifle && !s.airborne && !inRecovery(s, ba)) {
            maxSpeed *= SWING_MOVE_SPEED_SHARE;
        }
        // aim: attacks face the crosshair (strafing allowed), turning onto an enemy the aim assist finds within reach
        const Vec2 ref = length(in.aim) > 0.1f ? in.aim : moving ? in.move : facing;
        float want = std::atan2(ref.x, ref.y);
        if (const Actor* r = ranged && p.aimTarget ? find(p.aimTarget) : nullptr; r && r->alive())
            want = std::atan2(r->anim.pos.x - s.pos.x, r->anim.pos.z - s.pos.z);  // the rifle turns to its mark
        else if (const Actor* below = airborneMark(p); below && below->anim.pos.y < s.pos.y - 1.0f)
            want = std::atan2(below->anim.pos.x - s.pos.x, below->anim.pos.z - s.pos.z);
        else if (const Actor* f = in.target ? find(in.target) : nullptr; f && f->reachable() && f->faction != p.faction &&
                                                                         length(Vec2{f->anim.pos.x - s.pos.x, f->anim.pos.z - s.pos.z}) < 3.5f)
            want = std::atan2(f->anim.pos.x - s.pos.x, f->anim.pos.z - s.pos.z);  // the bot's / focus target
        else if (const Actor* soft = aimAssist(p, ref, MELEE_ASSIST_RANGE, false))
            want = std::atan2(soft->anim.pos.x - s.pos.x, soft->anim.pos.z - s.pos.z);
        s.yaw += angleDiff(s.yaw, want) * (1.0f - std::exp(-dt * 16.0f));
        turn = false;
    } else {
        busyMove(p, desired, maxSpeed, turn);
    }
    const bool canBoost = s.airborne && in.jumpHeld && p.dashTime <= 0 &&
                          (p.steamBoosting ? p.steam > 0.0f : (p.steam >= STEAM_BOOST_MIN && (!in.jump || s.vertVel < JUMP_SPEED * 0.65f)));
    p.flare = p.flare && s.airborne && !in.jumpHeld;
    p.steamBoosting = canBoost || p.flare;
    const float boostAccel = burnSteam(p, in, dt);
    if (s.airborne && isAttack(s.action)) s.vertVel = std::max(s.vertVel, -AIR_ATTACK_SINK);
    if (s.airborne) {
        const float airControl = p.steamBoosting ? AIR_BOOST_CONTROL : AIR_CONTROL;
        if (turn && length(desired) > 0.1f) {
            const float want = std::atan2(desired.x, desired.y);
            s.yaw += angleDiff(s.yaw, want) * (1.0f - std::exp(-dt * (p.steamBoosting ? BOOST_TURN_RATE * movesOf(p).flight.turn : AIR_TURN_RATE)));
        }
        if (p.steamBoosting) maxSpeed = std::max(maxSpeed, movesOf(p).flight.speed);
        const Vec2 target = s.velocity + (desired * maxSpeed - s.velocity) * airControl;
        maxSpeed = length(target);
        desired = maxSpeed > 1e-4f ? target * (1.0f / maxSpeed) : Vec2{0, 0};
        turn = false;
    }
    const float y0 = s.pos.y;
    const bool snappy = !s.airborne;
    const int sub = std::clamp(int(std::ceil(std::max(length(s.velocity), maxSpeed) * dt / MAX_MOVE_STEP)), 1, 8);
    for (int k = 0; k < sub; ++k)
        moveActor(p, desired, maxSpeed, dt / float(sub), turn, snappy ? PLAYER_ACCEL : 10.0f, snappy ? PLAYER_DECEL : 10.0f);
    if (!s.airborne && y0 - s.pos.y > 0.3f + 1.5f * length(s.velocity) * dt) s.airborne = true, s.vertVel = 0;
    if (s.airborne) settleInAir(p, y0, boostAccel, dt);
    if (!s.airborne) p.steamBoosting = false;
    s.boosting = p.steamBoosting;
    updateCombat(p, dt);
    s.momentum = p.momentum;
}

float WorldSim::burnSteam(Actor& p, const PlayerInput& in, float dt) {
    if (!p.steamBoosting) return 0;
    const float rising = p.anim.vertVel;
    p.steam = std::max(0.0f, p.steam - STEAM_DRAIN * movesOf(p).flight.drain * dt);
    p.steamDelay = STEAM_REGEN_DELAY;
    if (p.steam <= 0.0f) p.steamBoosting = false;
    if (p.flare && rising >= -FLARE_SPEED) return GRAVITY;
    return in.gentleThrust ? STEAM_GENTLE_ACCEL : rising < 0 ? STEAM_BRAKE_ACCEL : STEAM_BOOST_ACCEL * movesOf(p).flight.climb;
}

void WorldSim::settleInAir(Actor& p, float fromY, float boostAccel, float dt) {
    CharacterState& s = p.anim;
    const float floor = ground_.height(s.pos.x, s.pos.z, fromY);
    fall(s, fromY, floor, dt, boostAccel);
    stopAtCeiling(s, fromY, run_.active ? nullptr : authoredCol_);
    if (!s.airborne || !run_.active || !dungeon_) return;
    const float top = dungeon_->ceilingAt(s.pos.x, s.pos.z) - 1.9f * s.scale;
    if (s.pos.y <= top || top <= floor) return;
    s.pos.y = top;
    s.vertVel = std::min(s.vertVel, 0.0f);
}

void WorldSim::aimShot(Actor& p, const PlayerInput& in, const BasicAttack& ba) {
    CharacterState& s = p.anim;
    const Vec2 facing{std::sin(s.yaw), std::cos(s.yaw)};
    const Vec2 ref = length(in.aim) > 0.1f ? in.aim : facing;
    constexpr float SWOOPS_ASIDE = 9.0f;
    const float range = s.airborne ? std::max(ba.reach(), SWOOPS_ASIDE) : ba.reach();
    const Actor* f = in.target ? find(in.target) : nullptr;
    if (!(f && f->reachable() && f->faction != p.faction && length(flatPos(f->anim.pos) - flatPos(s.pos)) <= range)) f = aimAssist(p, ref, range, false);
    p.aimTarget = f ? f->id : 0;
    if (!f) s.yaw = std::atan2(ref.x, ref.y);
}

int WorldSim::skillAimTarget(const Actor& p, const PlayerInput& in, const SkillDef& sk) const {
    if (sk.targeting == Targeting::FreeAim || sk.targeting == Targeting::Self) return 0;
    const bool allies = sk.targeting == Targeting::SoftAlly;
    if (const Actor* chosen = in.target ? find(in.target) : nullptr; chosen && chosen->instance == p.instance &&
                                                                       (allies ? chosen->faction == p.faction : chosen->faction != p.faction && chosen->alive()) &&
                                                                       length(flatPos(chosen->anim.pos) - flatPos(p.anim.pos)) <= sk.range + 0.5f)
        return chosen->id;
    const Vec2 facing{std::sin(p.anim.yaw), std::cos(p.anim.yaw)};
    const Vec2 ref = length(in.aim) > 0.1f ? in.aim : facing;
    const Actor* assisted = aimAssist(p, ref, sk.range, allies);
    return assisted ? assisted->id : 0;
}

bool WorldSim::busyMove(Actor& a, Vec2& desired, float& maxSpeed, bool& turn) const {
    if (heldInIce(a)) return true;
    const CharacterState& s = a.anim;
    if (a.dashTime > 0) {  // skill dash or knock-back
        desired = a.dashDir;
        maxSpeed = a.dashSpeed;
        turn = false;
        a.anim.velocity = a.dashDir * a.dashSpeed;  // no acceleration ramp: the dash covers its distance
        return true;
    }
    if (s.action == Action::Cast) return false;  // casting on the move
    if (s.action == Action::Skill) return false;
    if (s.action == Action::Dodge) {
        turn = false;  // the facing is kept for the whole dash
        const float burst = s.dodgeBurst, distance = movesOf(a).dodge.distance;
        if (!inDodgeBurst(s)) return false;  // recovery: movement input blends back in
        // burst with ease-out: linear fall from the peak to DODGE_END_SPEED covers the distance in the burst
        const float peak = 2.0f * (distance / burst - DODGE_END_SPEED) + DODGE_END_SPEED;
        desired = a.dodgeWorld;
        maxSpeed = DODGE_END_SPEED + (peak - DODGE_END_SPEED) * (1.0f - s.actionTime / burst);
        a.anim.velocity = desired * maxSpeed;  // no acceleration ramp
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

void WorldSim::updateStances(float dt) {
    const Ground g = ground();
    auto aggro = [](const Actor& e) {
        return e.faction == Faction::Draugr && e.alive() && (e.ai == Actor::Ai::Chase || e.ai == Actor::Ai::Strafe || e.engaged || e.casting > 0);
    };
    for (Actor& a : actors_) {
        CharacterState& s = a.anim;
        // INTEGRATION: NPC guards (external) are posed by NpcSim: no look-at and no 15 m draw rule, but their
        // hit-stop and animation clock still run here
        if (!a.external) s.lookW = 0;
        if (a.alive() && !a.external) {
            bool combat = isAttack(s.action) || s.action == Action::Hit || s.action == Action::Cast || s.action == Action::Skill || aggro(a);
            if (s.action == Action::Hit) a.holstered = false;
            // nearest foe: head look-at; for the player's side an aggroed foe nearby means combat
            float best = 12.0f;
            for (const Actor& o : actors_) {
                if (o.faction == a.faction || !o.alive()) continue;
                const float dist = length(Vec2{o.anim.pos.x - s.pos.x, o.anim.pos.z - s.pos.z});
                if (a.faction == Faction::Player && dist < AGGRO_RANGE && aggro(o)) combat = true;
                if (dist < best) {
                    best = dist;
                    s.lookAt = o.anim.pos + Vec3{0, 1.5f * o.anim.scale, 0};
                    s.lookW = 1;
                }
            }
            a.combatTime = combat ? 0.0f : a.combatTime + dt;
            // draw when in combat (fast when a swing is already under way: one flow into the attack), stow
            // after WEAPON_STOW_AFTER s of peace or by hand
            const bool armed = !a.enemy.active() && !a.holstered && a.combatTime < WEAPON_STOW_AFTER && (a.fx.sheatheTime <= 0 || s.action != Action::None);
            // calm draws take the weapon's time (a hammer is heaved); an attack always draws in 0.2 s
            const float rate = isAttack(s.action) || s.action == Action::Skill || a.fx.sheatheTime > 0 ? 1.0f / 0.2f : 1.0f / std::max(0.2f, weaponAnimProfile(s.weapon).drawTime);
            s.weaponDrawn = std::clamp(s.weaponDrawn + (armed ? rate : -rate) * dt, 0.0f, 1.0f);
        }
        a.hitStop = std::max(0.0f, a.hitStop - dt);
        s.seed = hashU32(uint32_t(a.id) * 0x9e3779b9u + 17u);
        if (!heldInIce(a)) stepAnimation(s, dt, &g);
    }
}

void WorldSim::predictPlayer(float dt, const PlayerInput& in) {
    if (actors_.empty()) return;
    predicting_ = true;
    time_ += dt;
    events_.clear();
    Actor& p = actors_[0];
    p.anim.time = time_;
    if (p.alive()) {
        recoverPools(p, dt);
        tickSkills(p, dt);
        updatePlayer(p, in, dt);
    }
    predicting_ = false;
}

void WorldSim::recoverPools(Actor& a, float dt) {
    const float rest = dt * a.fx.dodgeFactor();
    if (a.energyDelay > 0) a.energyDelay -= rest;
    else a.energy = std::min(a.maxEnergy, a.energy + ENERGY_REGEN * rest);
    if (a.steamBoosting || a.anim.airborne) return;
    if (a.steamDelay > 0) a.steamDelay -= dt;
    else a.steam = std::min(a.maxSteam, a.steam + STEAM_REGEN * dt);
}

void WorldSim::update(float dt, const PlayerInput& in) {
    time_ += dt;
    events_.clear();
    allyCues_.clear();
    notices_.clear();
    impacts_.clear();
    const bool acts = length(in.move) > 0.1f || in.attack || in.interact || in.skill >= 0;
    heroIdle_ = acts ? 0.0f : heroIdle_ + dt;
    updateWalker(dt);
    Actor& p = actors_[0];
    p.damageMul = gear_ * heroLevelPower(progress_.level);
    for (Actor& a : actors_) {
        if (!heldInIce(a)) a.anim.time = time_;
        if (!a.alive()) {
            a.ride = {};
            a.steamBoosting = false;
            a.deadTime += dt;
            if (a.anim.action == Action::Death) a.anim.actionTime = std::min(a.anim.actionTime + dt, actionDuration(Action::Death));
            if (a.anim.airborne) {
                const float fromY = a.anim.pos.y;
                fall(a.anim, fromY, ground_.height(a.anim.pos.x, a.anim.pos.z, fromY), dt);
                stopAtCeiling(a.anim, fromY, run_.active ? nullptr : authoredCol_);
            }
            continue;
        }
        recoverPools(a, dt);
        a.hp = std::min(a.maxHp, a.hp + a.boosts.at(HeroStat::Healing) * dt);
        a.regenDelay -= dt;
        if (a.regenDelay <= 0 && !(a.instance && a.faction == Faction::Hostile && a.engaged)) a.hp = std::min(a.maxHp, a.hp + 2.0f * dt);
    }
    for (size_t i = 0; i < actors_.size(); ++i) {
        if (actors_[i].alive()) tickSkills(actors_[i], dt);
        else abandonSkill(actors_[i]);
    }

    if (in.interact) {
        if (!run_.active && nearPortal()) enterInstance();
        else if (run_.active && nearChest()) {
            if (!run_.chestOpened) openChest();
            else leaveInstance();
        } else if (run_.active) {
            tryPurge(p);
        } else {
            if (!handleEvent(p)) useDevice(p);
        }
    }
    if (in.jump && !run_.active && p.alive() && !p.anim.airborne && !ropeInReach(p)) cheerJump(p);
    if (run_.active) {
        updateInstance(dt, in);
    } else {
        if (p.alive()) {
            updatePlayer(p, in, dt);
        } else if (p.deadTime > RESPAWN_SECONDS) {
            rise(p);
        }
        // ---- bots follow the player and fight with the same intents a player would send; enemies
        for (size_t i = 1; i < actors_.size(); ++i) {
            Actor& e = actors_[i];
            if (e.rival) {
                if (e.alive()) applyIntent(e, botIntent(e, dt), dt);
                continue;
            }
            if (e.slot >= 0 && e.faction == Faction::Player && !e.external) {
                if (e.alive()) {
                    const Intent bi = botIntent(e, dt);
                    applyIntent(e, bi, dt);
                    if (bi.interact) useDevice(e);
                } else if (e.deadTime > 8.0f && p.alive() && !p.anim.diving) {
                    e.hp = e.maxHp * 0.5f;
                    e.anim.action = Action::None;
                    e.anim.pos = p.anim.pos + Vec3{0.8f, 0, -0.8f};
                    e.anim.pos.y = ground_.height(e.anim.pos.x, e.anim.pos.z, p.anim.pos.y);
                }
                continue;
            }
            if (!e.alive()) continue;
            if (e.external) {  // NPC: NpcSim moves it, we only resolve its swings
                updateCombat(e, dt);
                continue;
            }
            if (e.enemy.active()) {
                thinkRoamingEnemy(e, dt);
                tendFlight(e, dt);
            } else {
                think(e, dt);
            }
            updateCombat(e, dt);
        }
        washAshore(dt);
        updateEnemyWorld(dt);
        if (!trial_.active) updateDistrict(dt);
        updateTelegraphs(dt);
    }
    updateZones(dt);
    updatePendingEffects(dt);
    updateEntanglements(dt);
    updateFallenMarks(dt);
    updateFallenBlasts(dt);
    updateSplinters(dt);
    updateHurled(dt);
    updateBulwarkElements(dt);
    updateBladeMoments(dt);
    updateBurntOut(dt);
    updateDecoys(dt);
    updateSavedBodies();
    updateSpores();
    updateProjectiles(dt);
    updateStances(dt);
    updateTrial(dt);
    sinceWindup_ += dt;
    separateActors();
    keepOutOfWalls();
    // remove long-dead or far-away enemies, keep the open-world population up
    const Vec3 pp = actors_[0].anim.pos;
    actors_.erase(std::remove_if(actors_.begin() + 1, actors_.end(),
                                 [&](const Actor& a) {
                                     if (a.external) return false;  // NPC: NpcSim removes it
                                     if (a.enemy.event != 0 && a.alive()) return false;
                                     if (a.slot >= 0 && a.faction == Faction::Player) return false;  // party members stay
                                     if (a.instance) return a.faction == Faction::Hostile && !a.alive() && a.deadTime > CORPSE_TIME && a.kind != EnemyKind::Boss;
                                     const float d = length(Vec2{a.anim.pos.x - pp.x, a.anim.pos.z - pp.z});
                                     return (!a.alive() && a.deadTime > CORPSE_TIME) || d > 180.0f;
                                 }),
                  actors_.end());
    if (run_.active) return;
    int groups = 0;
    for (size_t i = 1; i < actors_.size(); ++i) groups += actors_[i].alive() && actors_[i].faction == Faction::Hostile ? 1 : 0;
    spawnTimer_ -= dt;
    if (groups < enemyGroupsTarget * 2 && spawnTimer_ <= 0) {
        spawnGroup();
        spawnTimer_ = 20.0f;
    }
}

void WorldSim::separateActors() {
    crowding_.clear();
    for (const Actor& a : actors_)
        crowding_.push_back({flatPos(a.anim.pos), a.anim.scale, a.alive() && !passingThrough(a) && a.colossal != COLOSSAL_BODY, a.ally.active(), a.slot >= 0});
    const auto shift = [this](size_t index, Vec2 by) {
        Actor& a = actors_[index];
        if (!walkable(a, a.anim.pos.x + by.x, a.anim.pos.z + by.y)) return;
        a.anim.pos.x += by.x, a.anim.pos.z += by.y;
        crowding_[index].at = flatPos(a.anim.pos);
    };
    for (size_t i = 0; i < crowding_.size(); ++i) {
        if (!crowding_[i].solid) continue;
        for (size_t j = i + 1; j < crowding_.size(); ++j) {
            const Vec2 d = crowding_[j].at - crowding_[i].at;
            const float apart = ACTOR_RADIUS * (crowding_[i].scale + crowding_[j].scale);
            if (std::abs(d.x) >= apart || std::abs(d.y) >= apart || !crowding_[j].solid) continue;
            if ((crowding_[i].ally && crowding_[j].hero) || (crowding_[i].hero && crowding_[j].ally)) continue;
            const float distance = length(d);
            if (distance >= apart || distance <= 1e-4f) continue;
            const Vec2 push = d * ((apart - distance) * 0.5f / distance);
            shift(i, push * -1.0f);
            shift(j, push);
        }
    }
}

// ---- NPC hook (npc stream)
bool WorldSim::fromSoldier(int attacker) const {
    const Actor* a = find(attacker);
    return a && a->external && !a->ally.active() && a->faction == Faction::Player;
}

int WorldSim::addExternal(const std::string& name, Vec2 at, float hp, float damageMul) {
    Actor a;
    a.id = nextId_++;
    a.faction = Faction::Player;
    a.external = true;
    a.name = name;
    a.anim.pos = {at.x, ground_.height(at.x, at.y, map_ ? map_->spawnY : NO_HEIGHT), at.y};
    a.hp = a.maxHp = hp;
    a.damageMul = damageMul;
    actors_.push_back(a);
    return a.id;
}

void WorldSim::clearField() {
    telegraphs_.clear();
    projectiles_.clear();
    zones_.clear();
    bornProjectiles_.clear();
    bornZones_.clear();
    pendingEffects_.clear();
    pendingDecoys_.clear();
    splinters_.clear();
    bladeMoments_.clear();
    burntBodies_.clear();
    std::erase_if(actors_, [](const Actor& a) { return a.decoy.active(); });
}

void WorldSim::removeActor(int id) {
    if (!actors_.empty() && actors_[0].id == id) return;  // never the player
    std::erase_if(actors_, [id](const Actor& a) { return a.id == id; });
}

bool WorldSim::externalAttack(int id) {
    Actor* a = find(id);
    if (!a || !a->alive()) return false;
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

WorldSim::~WorldSim() = default;

void WorldSim::setCity(const CityPlan* c) {
    city_ = c;
    ground_.cityCtx = c;
    ground_.cityFloor = [](const void* ctx, float x, float z, float refY, float& outY) -> bool {
        const auto* plan = static_cast<const CityPlan*>(ctx);
        if (const BuildingInterior* in = plan->interiorAt(x, z); in && in->walkable()) {
            outY = plan->floorHeight(x, z, refY);
            return true;
        }
        return plan->stoopHeight(x, z, outY);
    };
    walker_.reset();
    if (!c) {
        ground_.cityCtx = nullptr;
        ground_.cityFloor = nullptr;
        return;
    }
    auto candidate = std::make_unique<StreetWalker>(*c, hf_);
    if (candidate->valid()) walker_ = std::move(candidate);
}

void WorldSim::setWalkerTime(double seconds) {
    if (walker_) walker_->setTime(seconds);
    pushActorsOutOfWalker();
}

void WorldSim::updateWalker(float dt) {
    if (!walker_) return;
    walker_->update(dt);
    pushActorsOutOfWalker();
}

void WorldSim::pushActorsOutOfWalker() {
    constexpr int PASSES = 2;
    constexpr float FOOT_CLEARANCE_ABOVE_GROUND = 1.8f;
    if (!walker_ || run_.active) return;
    scratch_.clear();
    walker_->footColliders(scratch_);
    for (Actor& a : actors_) {
        if (!a.alive()) continue;
        CharacterState& s = a.anim;
        const float ground = ground_.height(s.pos.x, s.pos.z, s.pos.y);
        if (s.airborne && s.pos.y > ground + FOOT_CLEARANCE_ABOVE_GROUND) continue;
        const Vec3 before = s.pos;
        for (int pass = 0; pass < PASSES; ++pass)
            for (const Collider& c : scratch_) {
                const Vec2 d{s.pos.x - c.x, s.pos.z - c.z};
                const float dist = length(d), minDist = c.radius + ACTOR_RADIUS;
                if (dist >= minDist) continue;
                const Vec2 away = dist > 1e-4f ? d * (1.0f / dist) : Vec2{1, 0};
                s.pos.x = c.x + away.x * minDist;
                s.pos.z = c.z + away.y * minDist;
            }
        if (!walkable(a, s.pos.x, s.pos.z)) s.pos = before;
        if (!s.airborne) s.pos.y = ground_.height(s.pos.x, s.pos.z, s.pos.y);
    }
}

}  // namespace game
