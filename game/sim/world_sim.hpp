#pragma once
#include <array>
#include <functional>
#include <string>
#include <vector>

#include "engine/core/rng.hpp"
#include "engine/render/vegetation.hpp"
#include "game/sim/character.hpp"
#include "game/sim/classes.hpp"
#include "game/sim/dungeon.hpp"
#include "game/sim/party.hpp"

namespace game {

/** Hostile = everything the party fights. `Draugr` is the pre-Undercity name, kept as an alias until
 * the parallel streams are merged (then remove it). */
enum class Faction { Player, Hostile, Draugr = Hostile };
struct CityPlan;  // game/content/city.hpp

/** Per-enemy threat: who hurt (or healed against) it how much. Fixed size, no allocation. */
struct ThreatTable {
    static constexpr int N = 12;  // a raid of ten all on one boss
    std::array<int, N> id{};
    std::array<float, N> value{};
    void add(int actor, float amount);
    float of(int actor) const;
    void set(int actor, float amount);
    void remove(int actor);
    void clear() { id.fill(0), value.fill(0); }
    bool empty() const;
    float top() const;
};

/** Timed buffs and debuffs from class skills (fixed fields: an actor carries at most one of each). */
struct SkillEffects {
    float guardTime = 0, guard = 0;     // damage reduction 0..1 (Dampfschild)
    float shield = 0, shieldTime = 0;   // absorbs damage before health
    float powerTime = 0, power = 0;     // outgoing damage +power (Ueberdruck)
    float bleedTime = 0, bleed = 0;     // damage per second, dealt once a second
    float bleedTick = 0;
    int bleedBy = 0;
    float tauntTime = 0;                // forced onto tauntBy
    int tauntBy = 0;
};

/** Energie: the only resource outside skills, and only a dodge spends it. Attacks, combos, jumps and
 *  sprinting are free, so low Energie never locks you out of fighting, only out of rolling. */
constexpr float MAX_ENERGY = 100;
constexpr float DODGE_ENERGY = 30;          // three dashes back to back from full; the fourth is refused
constexpr float ENERGY_REGEN = 20;          // per second: 0 -> full in 5 s, one dash back in 1.5 s
constexpr float ENERGY_REGEN_DELAY = 1.0f;  // seconds after a dash before refilling

/** The dodge is a quick dash (Action::Dodge) in the move-input direction, or backwards without input. The
 *  facing is kept (strafe and back dashes), except a sprinting forward dash with no target. A fast burst
 *  with ease-out (speed falls linearly from the peak to DODGE_END_SPEED, ~75 % of the burst distance in its
 *  first 60 %) carries the i-frames; in the short recovery after it, movement input blends back in and an
 *  attack can start (one pressed during the burst swings as the dash ends). */
constexpr float DODGE_TIME = 0.28f;      // whole action; the animation's actionDuration(Action::Dodge) should match
constexpr float DODGE_BURST = 0.2f;      // dash burst = i-frame window
constexpr float DODGE_DIST = 3.6f;       // metres covered by the burst (~4 m in total with the recovery drift)
constexpr float DODGE_END_SPEED = 5.0f;  // m/s at the end of the burst: about a run, so the recovery flows on

/** Party locomotion (players and bots; enemies keep their own slower RUN). Attacks and non-dash skills
 *  never slow these down while moving: only dash skills, rolls, stagger, death and jump arcs take over. */
constexpr float PLAYER_RUN = 5.3f;      // m/s (was 4.2)
constexpr float PLAYER_SPRINT = 8.2f;   // m/s (was 6.6), free
constexpr float PLAYER_ACCEL = 14.0f;   // 1/s: 95 % of the target speed in ~0.21 s (enemies: 10, ~0.3 s)
constexpr float PLAYER_DECEL = 18.0f;   // 1/s: stop / reverse to 5 % in ~0.17 s, quick but not instant
constexpr float MAX_MOVE_STEP = 0.25f;  // m: faster party moves (dodge, skill dashes) are sub-stepped against colliders

struct Actor {
    int id = 0;
    Faction faction = Faction::Player;
    EnemyKind kind = EnemyKind::None;
    int look = 0;                 // trash look variant (see Game::archetypeOf): 0 automaton, 1 ratfolk, 2 human gang;
                                  // party bots: BotProfile::look
    // ---- classes / party
    ClassId cls = ClassId::Klinge;  // party members only
    int slot = -1;                // party slot (>= 0 = party member)
    bool bot = false;             // the slot is driven by a bot brain (same intent path as a player)
    std::array<float, SKILL_SLOTS> cooldown{};  // skills are gated by their cooldown only
    int castSkill = -1;           // skill being cast (castTime > 0), resolves when castLeft hits 0
    float castLeft = 0;
    int castTarget = 0;
    mm::Vec2 castAt;
    float dashTime = 0, dashSpeed = 0;  // skill movement (charge, leap, back jump) or knock-back
    mm::Vec2 dashDir;
    mm::Vec2 dodgeWorld;          // dodge dash direction (world, unit); anim.dodgeDir is the same in the local frame
    int dashSkill = -1, dashTarget = 0;  // impact when the dash ends
    SkillEffects fx;
    ThreatTable threat;           // hostiles: who they want to hit
    std::string name;
    CharacterState anim;
    float hp = 100, maxHp = 100;
    float energy = MAX_ENERGY, maxEnergy = MAX_ENERGY;  // Energie: spent by dodging only
    float energyDelay = 0;        // seconds after a dodge before Energie refills
    float speed = 0;
    int combo = 0;
    int swingId = 0;              // increases with every swing (one hit per target per swing)
    std::vector<int> hitThisSwing;
    bool queuedAttack = false;
    float deadTime = 0;
    float regenDelay = 0;
    float damageMul = 1;          // gear (hero), key level scaling (enemies)
    bool heavySwing = false;      // the current attack is a telegraph; its swing deals no extra damage
    // AI
    enum class Ai { Idle, Wander, Chase, Strafe } ai = Ai::Idle;
    float aiTimer = 0, attackCooldown = 1.0f;
    mm::Vec2 home, wanderTarget;
    float strafeDir = 1;
    // instance AI
    bool instance = false;        // belongs to the current dungeon run
    int pack = -1;                // enemies of a pack are pulled together
    bool engaged = false;
    int target = 0;               // actor id
    int lastAttacker = 0;
    float abilityTimer = 0;       // boss rotation, mender heal, brute slam
    int abilityStep = 0;
    int phase = 1;
    float casting = 0;            // seconds left of a telegraph wind-up (stands still)
    // hostiles: progress watch (no metre gained for `stuckTime` s while chasing or returning) and evade
    // (walks home ignoring everyone, healed, after a hopeless chase or past the leash)
    mm::Vec2 stuckAt;
    float stuckTime = 0;
    float evadeTime = 0;
    float calm = 0;        // after evading home: no aggro by proximity for this long (being hit still counts)
    float closest = 1e9f;  // open-world chase: nearest it got to its target (gave up after a while without closing in)
    // NPC: moved, posed and drawn by NpcSim/Crowd (city guards, Faction::Player); WorldSim only resolves its
    // combat. Movement, AI, stance/weapon-draw and rendering passes must skip actors with this flag.
    bool external = false;
    // weapon stance
    float combatTime = 99;        // seconds since the last combat activity; the weapon is stowed after 6 s
    bool holstered = false;       // player stowed it by hand (Z): aggro alone does not draw it again
    float hitStop = 0;            // seconds of hit-stop left (action time runs slowly, the blow "connects")
    // class basic attack (party members): rifle heat and aim
    int heat = 0;                 // Rifle: shots since the last vent
    bool shotFired = false;       // Rifle: this step's shot is out
    int aimTarget = 0;            // Rifle: who the current shot aims at (0 = straight ahead)
    // raid
    float rad = 0;                // party members: radiation stacks 0..RAD_MAX (game/sim/radiation.hpp)
    int encounter = -1;           // raid bosses: their DungeonLayout::bossSites index
    float stunned = 0;            // raid bosses: seconds left of a stun (overload interrupted)

    bool alive() const { return hp > 0; }
};

struct PlayerInput {
    mm::Vec2 move;        // world-space direction (camera relative already applied), length <= 1
    mm::Vec2 aim;         // camera forward on the ground (unit, or zero): soft-target cone when not moving
    bool sprint = false;
    bool attack = false;  // pressed this frame
    bool dodge = false;   // pressed this frame
    bool jump = false;    // pressed this frame
    bool toggleWeapon = false;  // pressed this frame: draw / stow the weapon
    bool interact = false;  // pressed this frame (portal, loot chest)
    int skill = -1;       // class skill slot 0..3 pressed this frame
    int target = 0;       // focus actor id (soft target / bot focus); 0 = pick automatically
};
/** The intent of a party member: produced by a player's input or by a bot brain, executed identically. */
using Intent = PlayerInput;

struct CombatEvent {
    // Impact: a projectile hit a wall; Shot: a basic-attack rifle shot left the muzzle
    enum Type { Hit, Kill, Swing, Heal, Telegraph, Skill, Absorb, Impact, Shot } type;
    int attacker, target;
    float damage;
    mm::Vec3 where;
    int skill = -1;  // Skill: the slot used (with the attacker's class)
    AttackStyle style = AttackStyle::Sword;  // Swing / Shot: the basic attack (weapon sound); Rifle step 1 = vent
    uint8_t step = 0;
};

/** A steam-rifle bullet or thrown vial (class skills). */
struct Projectile {
    int owner = 0;
    Faction from = Faction::Player;
    mm::Vec3 pos;
    mm::Vec2 dir;
    float speed = 34, left = 20, damage = 10, threat = 1;
};

/**
 * A telegraphed area attack (or heal): shown on the ground while it winds up, resolved when it ends.
 * Dodging through it at the right moment avoids it (roll i-frames). Party skills use it too (grenade,
 * heal mist).
 */
struct Telegraph {
    enum Shape { Circle, Ring, Cone } shape = Circle;
    Faction from = Faction::Hostile;
    bool heal = false;
    int owner = 0;
    mm::Vec2 center;
    float yaw = 0;            // cone direction
    float radius = 3, inner = 0, halfAngle = 0.6f;
    float windup = 1.5f, time = 0;
    float amount = 30;        // ticking areas: per second
    float tick = 0;           // > 0: applies every `tick` seconds while it lasts (heal mist) instead of once
    float tickTimer = 0;
    bool animStarted = false;  // owner's heavy swing is timed to land when the telegraph resolves
    int segment = -1;          // raid: the platform piece this volley destroys when it lands (hits whoever stands on it)
    float radiation = 0;       // raid: radiation stacks added to every party member it hits
    bool soak = false;         // raid: a soak circle (shown, never dealt by the telegraph itself, bots don't flee it)

    bool contains(mm::Vec2 p) const;
    float progress() const { return time / windup; }
};

/** State of the current keystone run (timer, trash, boss, loot). */
struct InstanceRun {
    bool active = false;
    int keyLevel = 1;
    float elapsed = 0, timeLimit = 15 * 60;
    int deaths = 0;
    int trash = 0, trashRequired = 1, trashTotal = 1;
    bool sealed = true, bossEngaged = false, bossDead = false;
    bool chestOpened = false, completed = false, inTime = false;
    int bossId = 0;
    float wipeTimer = -1;
    std::string loot;   // last loot drop, for the HUD
    int keyChange = 0;  // keystone upgrade after completion
    int partySize = 5;  // members when the run started
    float scale = 1;    // enemy health and damage factor from the party size
    // ---- raid (game/sim/raid.cpp). `sealed` = trash gate in front of the first boss; `bossEngaged`/`bossId` = the
    // current encounter; `bossDead` = the last boss is down (chest, completion)
    int encounter = 0;                  // boss site being fought or next
    std::array<int, 3> bossIds{};       // actor of each boss site
    std::array<bool, 3> downed{};       // boss site cleared
    uint64_t platformsDown = 0;         // destroyed platform pieces (DungeonLayout Room::segment bits)
    float radiation = 0;                // raid-wide ambient radiation 0..1 (HUD)
    float fightTime = 0;                // seconds into the current boss fight
    float overload = -1;                // Kernwaechter: seconds left of the core overload (< 0: none)
    float valveHold = 0;                // seconds all four coolant valves have been held at once
    int overloads = 0, overloadsInterrupted = 0, overloadsSoaked = 0;
    std::array<int, 4> valveBy{};       // party member on each valve (0: free)
    std::array<int, 4> valveJob{};      // bot sent to each valve during an overload
    float ringTime = -1;                // Dampfladung: seconds the control ring stays live (< 0: off)
    float ringHold = 0;                 // seconds >= 3 members have stood in the ring
    std::array<int, 3> ringJob{};       // bots sent to the ring
    float vented = 0;                   // Dampfladung: armour vented (double damage) for this long
    int volleys = 0;
    float collapseTimer = 0;            // Geistermaschine: next floor piece to crumble
    bool collapsing = false;
    int echoWaves = 0;
    std::array<float, 16> purgeCooldown{};  // per DungeonLayout::sites index (purge vents)
    std::string banner;                 // raid warning for the HUD ("KERNUEBERLADUNG!")
    float bannerTime = 0;
};

/**
 * Authoritative action-RPG simulation (CPU only): movement on the ground (terrain or dungeon floor)
 * with slope limit, water and collisions, sword combat with combo windows, Energie-gated dodge i-frames,
 * class skills, threat, enemy AI with telegraphed attacks, respawning camps in the open world, and
 * keystone dungeon runs with a party of five (players and bots), trash packs and a scripted boss.
 */
class WorldSim {
public:
    using ColliderQuery = std::function<void(float x, float z, float r, std::vector<mm::Collider>&)>;

    WorldSim(const mm::Heightfield& hf, uint32_t seed, ColliderQuery colliders);

    void spawnPlayer(const std::string& name, mm::Vec2 at, ClassId cls = ClassId::Klinge);
    void update(float dt, const PlayerInput& input);
    /** Searches a dry, gentle spot near (x, z) outside the dungeon. */
    mm::Vec2 findSpawn(float x, float z) const;

    /** The dungeon of this world (owned by the caller, must outlive the sim). */
    void setDungeon(const DungeonLayout* d);
    /** CITY: the steam city district (buildings and the wall block movement, props collide); may be null. */
    void setCity(const CityPlan* c) { city_ = c; }
    const DungeonLayout* dungeon() const { return dungeon_; }
    const Ground& ground() const { return ground_; }
    /** Starts a keystone run: party of companions, packs, boss. */
    void enterInstance();
    void leaveInstance();
    bool nearPortal() const;
    bool nearChest() const;
    const InstanceRun& run() const { return run_; }
    InstanceRun& run() { return run_; }
    const std::vector<Telegraph>& telegraphs() const { return telegraphs_; }
    // ---- raid (game/sim/raid.cpp)
    /** Where the raid should head next: the next pack alive in raid order, else the current boss (or the chest). */
    mm::Vec2 nextObjective() const;
    /** A doorway seal of boss site `site` blocks movement right now (exit = the far doorway). */
    bool sealClosed(int site, bool exit) const;
    /** Party member standing inside a radiation shield. */
    bool shielded(const Actor& a) const;
    /** Purge vent (DungeonLayout::sites index) within reach of `a` and ready, or -1. */
    int purgeVentNear(const Actor& a) const;
    /** Interact at a purge vent: clears the actor's radiation; false if none is in reach and ready. */
    bool tryPurge(Actor& a);
    /** Whether destroying `segment` (with `down` already gone) keeps every protected piece reachable. */
    bool segmentRemovable(int segment, uint64_t down) const;
    /** Hero damage multiplier from loot (persists across runs). */
    float gearScore() const { return gear_; }

    // ---- party (game/sim/party.*, bots.cpp)
    const Party& party() const { return party_; }
    /** Fills the group with bots up to `targetSize` members (role need first) and spawns them. */
    int fillParty(int targetSize = PARTY_SIZE);
    /** Removes the last bot from the group and the world. */
    bool removeBot();
    /**
     * Test/menu class swap of the local player, on the spot: class, look, skills, attack style and health pool
     * (the health fraction is kept), cooldowns, casts, combo, rifle heat and buffs reset, Energie full. A bot of
     * the new class takes the player's old class (and a matching companion name/look), so roles stay covered.
     * Returns false when the class is already the player's.
     */
    bool swapPlayerClass(ClassId cls);
    /** Executes an intent for a party member: movement, attacks, dodge, skills. Players and bots both go through here. */
    void applyIntent(Actor& a, const Intent& in, float dt) { updatePlayer(a, in, dt); }
    /** What a bot in that seat wants to do this frame. */
    Intent botIntent(Actor& a, float dt);
    /** Starts class skill `slot` (cooldown only, smart target). The only way any skill is used. */
    bool useSkill(Actor& a, int slot, int targetId);
    const std::vector<Projectile>& projectiles() const { return projectiles_; }
    /** Hostile `e`'s current pick among the party (taunt, then threat). */
    Actor* pickEnemyTarget(const Actor& e, float range);
    /** Soft target: the nearest hostile within `range` and +-60 degrees of `ref` (move or camera direction). */
    const Actor* softTarget(const Actor& p, mm::Vec2 ref, float range) const;

    Actor& player() { return actors_[0]; }
    Actor* find(int id);
    const std::vector<Actor>& actors() const { return actors_; }
    std::vector<Actor>& actors() { return actors_; }
    std::vector<CombatEvent>& events() { return events_; }
    int enemyGroupsTarget = 4;

    /** NPC: open-world hostile groups never spawn within this distance (m) of the city wall. */
    static constexpr float CITY_CALM_MARGIN = 120.0f;
    // ---- NPC hook (npc stream): city guards join the combat sim while they fight
    /** Adds an externally driven fighter on the player side; returns its actor id. */
    int addExternal(const std::string& name, mm::Vec2 at, float hp, float damageMul);
    void removeActor(int id);
    /** Starts (or chains) a sword swing of an external actor; false while it can't attack. */
    bool externalAttack(int id);
    // ---- /NPC

private:
    /** Ground movement. Velocity blends towards desired * maxSpeed at `accelRate` (1/s, exponential), or at
     *  `decelRate` when slowing down or reversing; enemies keep the default soft 10/10. */
    void moveActor(Actor& a, mm::Vec2 desired, float maxSpeed, float dt, bool turnToMove, float accelRate = 10.0f, float decelRate = 10.0f);
    /** Unit direction towards `goal` that walks around obstacles: inside a run via the room graph (doorways),
     *  then a look-ahead that turns away from walls, buildings and steep ground (prefers `a.strafeDir`'s side). */
    mm::Vec2 steer(const Actor& a, mm::Vec2 goal);
    /** Next point on the way from `from` to `to` through the works' rooms (`to` itself within one room). */
    mm::Vec2 dungeonWaypoint(mm::Vec2 from, mm::Vec2 to);
    /** Advances `a.stuckTime` while it wants to move but stays within a metre. */
    static void watchProgress(Actor& a, bool wants, float dt);
    /** Hostile gives up: threat cleared, healed, walks home for a while without aggro. */
    void evade(Actor& a);
    bool canStand(const Actor& a, float x, float z) const;
    /** canStand() and not inside a city building or wall. */
    bool walkable(const Actor& a, float x, float z) const;
    void startAction(Actor& a, Action act);
    void updateCombat(Actor& a, float dt);
    /** The class basic attack of a party member, nullptr for the classic sword combo (enemies, guards). */
    const BasicAttack* classAttack(const Actor& a) const;
    /** Starts step `step` of the actor's class basic attack (Attack1..3 by step, style/step on the pose). */
    void startClassStep(Actor& a, int step);
    /** Seconds of the actor's current action (class attack steps from their def). */
    float actionLength(const Actor& a) const;
    /** Melee hits of a class attack step, or the rifle shot, while the step is active. */
    void classAttackHits(Actor& a, const BasicAttack& ba);
    void think(Actor& a, float dt);
    void spawnGroup();
    void damage(Actor& attacker, Actor& target, float amount, float threatMul = 1.0f);
    void damageFrom(int attackerId, mm::Vec3 from, Actor& target, float amount, float threatMul = 1.0f, bool stagger = true);
    void heal(Actor& healer, Actor& target, float amount, float shield = 0, float shieldTime = 0);
    // skills.cpp
    void resolveSkill(Actor& a, int slot, int targetId, mm::Vec2 at);
    void skillImpact(Actor& a, int slot, int targetId);
    void tickSkills(Actor& a, float dt);
    void updateProjectiles(float dt);
    float outgoing(const Actor& a) const;
    Actor* skillTarget(Actor& a, const SkillDef& sk, int targetId);
    void playSkillAnim(Actor& a, Action act);
    void startDash(Actor& a, mm::Vec2 dir, float dist, float time, int impactSkill, int target);
    void spawnBot(int slot);
    bool partyMember(const Actor& a) const { return a.faction == Faction::Player && a.slot >= 0; }
    void engagePack(Actor& a);
    bool busyMove(Actor& a, mm::Vec2& desired, float& maxSpeed, bool& turn) const;
    void updatePlayer(Actor& p, const PlayerInput& in, float dt);
    /** Combat state, weapon draw/stow, head look-at and animation springs of every actor. */
    void updateStances(float dt);
    // instance
    void updateInstance(float dt, const PlayerInput& in);
    void thinkEnemy(Actor& a, float dt);
    void thinkBoss(Actor& a, float dt);
    void fight(Actor& a, Actor& target, float dt, float reach);
    void updateTelegraphs(float dt);
    void spawnInstanceActor(EnemyKind kind, mm::Vec2 at, int pack);
    void openChest();
    void wipe();
    // raid.cpp
    void spawnRaidBosses();
    void updateRaid(float dt);
    void thinkRaidBoss(Actor& a, float dt);
    void thinkKernwaechter(Actor& a, Actor& t, float dt);
    void thinkDampfladung(Actor& a, Actor& t, float dt);
    void thinkGeistermaschine(Actor& a, Actor& t, float dt);
    void onBossKilled(const Actor& boss);
    float raidDamageTaken(const Actor& target) const;
    void destroySegment(int segment);
    void resetEncounter(int site);
    void assignRaidJobs();
    /** Bot side: a raid job (valve, ring, purge vent, shield, soak) for `a`; false if none. */
    bool raidJob(const Actor& a, mm::Vec2& goal, bool& interact) const;
    /** Nearest walkable spot outside every hostile telegraph (bots fleeing); false if there is none near. */
    bool safeSpot(const Actor& a, mm::Vec2& out) const;
    void castTelegraph(Actor& owner, Telegraph t);
    std::vector<int> partyIds() const;

    const mm::Heightfield& hf_;
    Ground ground_;
    const DungeonLayout* dungeon_ = nullptr;
    const CityPlan* city_ = nullptr;
    ColliderQuery colliders_;
    mm::Rng rng_;
    std::vector<Actor> actors_;
    std::vector<CombatEvent> events_;
    std::vector<mm::Collider> scratch_;
    // dungeon room graph (setDungeon): per room its neighbours and the doorway point into them
    struct RoomLink {
        int room;
        mm::Vec2 door;
    };
    std::vector<std::vector<RoomLink>> roomLinks_;
    std::vector<int> roomPrev_, roomQueue_;
    std::vector<Telegraph> telegraphs_;
    std::vector<Projectile> projectiles_;
    Party party_;
    InstanceRun run_;
    float gear_ = 1.0f;
    int nextId_ = 1;
    uint32_t seed_ = 0;
    float time_ = 0, spawnTimer_ = 0;
};

}  // namespace game
