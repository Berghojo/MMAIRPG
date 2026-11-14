#pragma once
#include <functional>
#include <string>
#include <vector>

#include "engine/core/rng.hpp"
#include "engine/render/vegetation.hpp"
#include "game/sim/character.hpp"

namespace game {

enum class Faction { Player, Draugr };

struct Actor {
    int id = 0;
    Faction faction = Faction::Player;
    std::string name;
    CharacterState anim;
    float hp = 100, maxHp = 100;
    float stamina = 100, maxStamina = 100;
    float staminaDelay = 0;
    float speed = 0;
    int combo = 0;
    int swingId = 0;              // increases with every swing (one hit per target per swing)
    std::vector<int> hitThisSwing;
    bool queuedAttack = false;
    float deadTime = 0;
    float regenDelay = 0;
    // AI
    enum class Ai { Idle, Wander, Chase, Strafe } ai = Ai::Idle;
    float aiTimer = 0, attackCooldown = 1.0f;
    mm::Vec2 home, wanderTarget;
    float strafeDir = 1;

    bool alive() const { return hp > 0; }
};

struct PlayerInput {
    mm::Vec2 move;        // world-space direction (camera relative already applied), length <= 1
    bool sprint = false;
    bool attack = false;  // pressed this frame
    bool dodge = false;   // pressed this frame
    bool block = false;   // held
};

struct CombatEvent {
    enum Type { Hit, Blocked, Kill, Swing } type;
    int attacker, target;
    float damage;
    mm::Vec3 where;
};

/**
 * Authoritative action-RPG simulation (CPU only): movement on the heightfield with slope limit,
 * water and collisions against vegetation, sword combat with combo windows, stamina, blocking,
 * dodge i-frames, enemy AI with telegraphed attacks, respawning camps.
 */
class WorldSim {
public:
    using ColliderQuery = std::function<void(float x, float z, float r, std::vector<mm::Collider>&)>;

    WorldSim(const mm::Heightfield& hf, uint32_t seed, ColliderQuery colliders);

    void spawnPlayer(const std::string& name, mm::Vec2 at);
    void update(float dt, const PlayerInput& input);
    /** Searches a dry, gentle spot near (x, z). */
    mm::Vec2 findSpawn(float x, float z) const;

    Actor& player() { return actors_[0]; }
    const std::vector<Actor>& actors() const { return actors_; }
    std::vector<CombatEvent>& events() { return events_; }
    int enemyGroupsTarget = 4;

private:
    void moveActor(Actor& a, mm::Vec2 desired, float maxSpeed, float dt, bool turnToMove);
    void startAction(Actor& a, Action act);
    void updateCombat(Actor& a, float dt);
    void think(Actor& a, float dt);
    void spawnGroup();
    void damage(Actor& attacker, Actor& target, float amount);

    const mm::Heightfield& hf_;
    ColliderQuery colliders_;
    mm::Rng rng_;
    std::vector<Actor> actors_;
    std::vector<CombatEvent> events_;
    std::vector<mm::Collider> scratch_;
    int nextId_ = 1;
    float time_ = 0, spawnTimer_ = 0;
};

}  // namespace game
