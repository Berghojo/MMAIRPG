#pragma once
#include <array>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "engine/core/rng.hpp"
#include "engine/render/vegetation.hpp"
#include "game/content/enemy_defs.hpp"
#include "game/sim/character.hpp"
#include "game/sim/classes.hpp"
#include "game/sim/doors.hpp"
#include "game/sim/dungeon.hpp"
#include "game/sim/party.hpp"

namespace game {

/** Hostile = everything the party fights. `Draugr` is the pre-Undercity name, kept as an alias until
 * the parallel streams are merged (then remove it). */
enum class Faction { Player, Hostile, Draugr = Hostile };
struct CityPlan;  // game/content/city.hpp
struct MapPlan;
class StreetWalker;
class SpatialHash;

/** Per-enemy threat: who hurt (or healed against) it how much. Fixed size, no allocation. */
struct ThreatTable {
    static constexpr int N = 12;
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
struct CurseState {
    int marks = 0, by = 0;
    float left = 0, tick = 0;
    float drain = 0, weaken = 0, burst = 0;

    float vulnerability() const { return 1.0f + weaken * float(marks); }
};

struct SkillEffects {
    float guardTime = 0, guard = 0;     // damage reduction 0..1 (Dampfschild)
    float shield = 0, shieldTime = 0;   // absorbs damage before health
    float bleedTime = 0, bleed = 0;     // damage per second, dealt once a second
    float bleedTick = 0;
    int bleedBy = 0;
    float tauntTime = 0;                // forced onto tauntBy
    int tauntBy = 0;
    float stunTime = 0;                 // stands still and does nothing (never on bosses)
    float slowTime = 0, slow = 0;       // movement x(1 - slow)
    float stallTime = 0, stall = 0;
    float regen = 0, regenTick = 0;     // heal per tick, seconds to the next tick (Wundsalbe: one tick a second)
    int regenTicks = 0, regenBy = 0;    // ticks left: a whole number, so the total never depends on frame timing
    CurseState curse;
};

/** Energie: the only resource outside skills, and only a dodge spends it. Attacks, combos, jumps and
 *  sprinting are free, so low Energie never locks you out of fighting, only out of rolling. */
constexpr float MAX_ENERGY = 100;
constexpr float DODGE_ENERGY = 30;
constexpr float ENERGY_REGEN = 20;
constexpr float ENERGY_REGEN_DELAY = 1.0f;
constexpr float STEAM_MAX = 320.0f;
constexpr float STEAM_DRAIN = 32.0f;
constexpr float STEAM_REGEN = 75.0f;
constexpr float STEAM_REGEN_DELAY = 0.30f;
constexpr float STEAM_BOOST_ACCEL = 38.0f;
constexpr float STEAM_BOOST_MAX_VEL = 13.5f;
constexpr float STEAM_BOOST_MIN = 12.0f;

/** The dodge is a quick dash (Action::Dodge) in the move-input direction, or backwards without input. The
 *  facing is kept (strafe and back dashes), except a sprinting forward dash with no target. A fast burst
 *  with ease-out (speed falls linearly from the peak to DODGE_END_SPEED, ~75 % of the burst distance in its
 *  first 60 %) carries the i-frames; in the short recovery after it, movement input blends back in and an
 *  attack can start (one pressed during the burst swings as the dash ends). */
// Fallen enemies lie for CORPSE_TIME seconds and are then removed; the client sinks them into the ground (and lets
// steam off them) over the last CORPSE_SINK seconds, so they never pop out of sight.
constexpr float ACTOR_RADIUS = 0.38f;
constexpr float CORPSE_TIME = 14.0f;
constexpr float CORPSE_SINK = 3.0f;
constexpr float DODGE_TIME = 0.28f;      // whole action; the animation's actionDuration(Action::Dodge) should match
constexpr float DODGE_BURST = 0.2f;      // dash burst = i-frame window
constexpr float DODGE_DIST = 3.6f;       // metres covered by the burst (~4 m in total with the recovery drift)
constexpr float DODGE_END_SPEED = 5.0f;  // m/s at the end of the burst: about a run, so the recovery flows on

/** Party locomotion (players and bots; enemies keep their own slower RUN). Attacks and non-dash skills
 *  never slow these down while moving: only dash skills, rolls, stagger, death and jump arcs take over. */
constexpr float PLAYER_RUN = 6.6f;
constexpr float PLAYER_SPRINT = 10.2f;
constexpr float MELEE_ASSIST_RANGE = 3.5f;  // metres within which a melee swing turns onto the enemy near the crosshair
constexpr float PLAYER_ACCEL = 17.5f;   // 1/s: 95 % of the target speed in ~0.17 s (enemies: 10, ~0.3 s)
constexpr float PLAYER_DECEL = 22.5f;   // 1/s: stop / reverse to 5 % in ~0.13 s, quick but not instant
constexpr float MAX_MOVE_STEP = 0.25f;  // m: faster party moves (dodge, skill dashes) are sub-stepped against colliders

enum class EnemyMode : uint8_t { Hidden, Emerging, Calm, Alert, Fight };

constexpr int REMEMBERED_MOMENTS = 8;

struct EnemyMoment {
    mm::Vec3 pos;
    float hp = 0;
};

struct EnemyPast {
    std::array<EnemyMoment, REMEMBERED_MOMENTS> moments{};
    int count = 0;
    float tick = 0;
};

struct EnemyState {
    int def = -1;
    int group = 0;
    int rank = 0;
    bool ambusher = false;
    EnemyMode mode = EnemyMode::Calm;
    std::array<float, MAX_ENEMY_ABILITIES> cooldown{};
    int ability = -1;
    int forced = -1;
    bool released = false;
    float rate = 1;
    mm::Vec2 aim;
    int phase = 0;
    float speed = 1, haste = 1;
    float poiseDamage = 0, flinchPause = 0;
    int routeStop = 0;
    float sleep = 0;
    float homeYaw = 0, homeFloor = 0;
    float unharmed = 0;
    float mend = 0, mendTime = 0;
    float poolMend = 0, poolHaste = 0;
    float heat = 0, overheated = 0;
    float barrier = 0, barrierFull = 0, wardTime = 0, staggered = 0;
    float aloft = 0, rest = 0, lift = 0, jarred = 0, crashed = 0;
    mm::Vec3 footing;
    EnemyPast past;
    float mendTick = 0;

    bool active() const { return def >= 0; }
    bool hidden() const { return mode == EnemyMode::Hidden; }
};

struct EnemyGroup {
    int id = 0, def = 0;
    mm::Vec2 at, heading, goal;
    float floor = 0;
    float speed = 1.4f, width = 0.5f;
    float pause = 0, held = 0;
    float bestScore = 0;
    int probes = 0;
    bool ambush = false, marching = false;
    std::vector<int> members;
    std::vector<mm::Vec3> trail;
};

struct EnemyTrap {
    int id = 0, owner = 0;
    mm::Vec3 pos;
    float yaw = 0;
    float radius = 1, arming = 0.6f, left = 20;
    float damage = 5, slow = 0, slowTime = 0;
    EnemyCurse curse;
    int look = -1;
};

struct EnemyPool {
    int owner = 0;
    int faction = 0;
    mm::Vec3 pos;
    float radius = 3, left = 6, total = 6;
    float damage = 0, slow = 0, mend = 0;
    float stall = 0, haste = 0;
    float tick = 0;
};

struct RewardNotice {
    enum Kind { Experience, Coins, Item, LevelUp, QuestStarted, QuestProgress, QuestDone } kind = Experience;
    std::string text;
    int amount = 0;
};

struct QuestProgress {
    enum State : uint8_t { Locked, Active, Done } state = Locked;
    int count = 0;
};

struct HeroProgress {
    int level = 1;
    int xp = 0;
    int coins = 0;
    std::vector<int> items;
    std::vector<QuestProgress> quests;
};
constexpr int MAX_HERO_LEVEL = 60;
int xpToNextLevel(int level);
float heroLevelPower(int level);

struct Actor {
    int id = 0;
    Faction faction = Faction::Player;
    EnemyKind kind = EnemyKind::None;
    int look = 0;                 // trash look variant (see Game::archetypeOf): 0 automaton, 1 ratfolk, 2 human gang;
                                  // party members: classLook(cls, sex) (bots: BotProfile::look)
    // ---- classes / party
    ClassId cls = ClassId::Klinge;  // party members only
    int slot = -1;                // party slot (>= 0 = party member)
    bool bot = false;             // the slot is driven by a bot brain (same intent path as a player)
    std::array<float, SKILL_SLOTS> cooldown{};  // skills are gated by their cooldown (charge skills: the lockout) only
    std::array<uint8_t, SKILL_SLOTS> spent{};   // charge skills: charges used (0 = full)
    std::array<float, SKILL_SLOTS> recharge{};  // charge skills: seconds until the next spent charge returns
    int castSkill = -1;           // skill being cast (castTime > 0), resolves when castLeft hits 0
    float castLeft = 0;
    int castTarget = 0;
    mm::Vec2 castAt;
    int skillFace = 0;
    float dashTime = 0, dashSpeed = 0;  // skill movement (charge, leap, back jump) or knock-back
    mm::Vec2 dashDir;
    mm::Vec2 dodgeWorld;          // dodge dash direction (world, unit); anim.dodgeDir is the same in the local frame
    int dashSkill = -1, dashTarget = 0;  // impact when the dash ends
    SkillEffects fx;
    ThreatTable threat;           // hostiles: who they want to hit
    std::string name;
    CharacterState anim;
    float hp = 100, maxHp = 100;
    float energy = MAX_ENERGY, maxEnergy = MAX_ENERGY;
    float energyDelay = 0;
    float steam = STEAM_MAX, maxSteam = STEAM_MAX;
    float steamDelay = 0;
    bool steamBoosting = false;
    float speed = 0;
    float momentum = 0;
    float momentumHold = 0;
    float skillMomentum = 0;
    int combo = 0;
    int swingId = 0;              // increases with every swing (one hit per target per swing)
    std::vector<int> hitThisSwing;
    bool queuedAttack = false;
    int queuedSkill = -1;
    float queuedSkillTimer = 0;
    float queuedDodgeTimer = 0;
    bool perfectDodge = false;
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
    float rad = 0;
    int encounter = -1;
    float stunned = 0;
    bool cleansing = false;
    EnemyState enemy;

    bool alive() const { return hp > 0; }
};

/** Uses of skill `slot` the party member has stored right now (single-charge skills: 1 off cooldown, else 0). */
int skillCharges(const Actor& a, int slot);
/** True when skill `slot` can be used now: no lockout and at least one charge. */
bool skillReady(const Actor& a, int slot);
/** Clears every skill timer and refills all charges (instance start, class swap). */
void resetSkills(Actor& a);
void refundSkill(Actor& a, int slot);
void abandonSkill(Actor& a);

struct PlayerInput {
    mm::Vec2 move;        // world-space direction (camera relative already applied), length <= 1
    mm::Vec2 aim;         // camera forward on the ground (unit, or zero): skills and attacks go this way
    mm::Vec2 aimPoint;    // where the crosshair meets the ground (throws land there), valid when hasAimPoint
    bool hasAimPoint = false;
    bool sprint = false;
    bool attack = false;  // pressed this frame
    bool dodge = false;   // pressed this frame
    bool jump = false;
    bool jumpHeld = false;
    bool toggleWeapon = false;
    bool interact = false;  // pressed this frame (portal, loot chest)
    int skill = -1;       // class skill slot 0..SKILL_SLOTS-1 pressed this frame
    int target = 0;       // focus actor id (camera lock-on / bot focus); 0 = aim assist along `aim`
};
/** The intent of a party member: produced by a player's input or by a bot brain, executed identically. */
using Intent = PlayerInput;

struct CombatEvent {
    // Impact: a projectile hit a wall; Shot: a basic-attack rifle shot left the muzzle; Interrupt: a skill broke an
    // enemy's wind-up (target); Blast: a tick of a party damage zone (Sperrfeuer) went off at `where`
    enum Type { Hit, Kill, Swing, Heal, Telegraph, Skill, Absorb, Impact, Shot, Interrupt, Blast, SkillRelease, SkillImpact, PerfectDodge } type;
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
    float stun = 0, slow = 0, slowTime = 0, knockback = 0;  // control on the enemy it hits (SkillDef fields)
    int skill = -1;           // class skill slot of the owner that threw it (-1: a basic-attack shot)
    int missile = -1;
    float climb = 0;
    EnemyCurse curse;
    bool hitsAllies = false;  // healing throws burst on party members too
    std::vector<int> hits;    // piercing shots: bodies already passed
};
/** Metres added to a body's radius when a party member's projectile tests for a hit (generous aim). */
constexpr float PROJECTILE_HIT_MARGIN = 0.3f;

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
    float tick = 0;           // > 0: applies every `tick` seconds while it lasts (heal mist, barrage) instead of once
    float tickTimer = 0;
    bool animStarted = false;  // owner's heavy swing is timed to land when the telegraph resolves
    int segment = -1;
    float radiation = 0;
    bool soak = false;
    int skill = -1;           // a thrown class skill of the owner: lands (WorldSim::landSkill) when the wind-up ends
    float slow = 0, slowTime = 0, knockback = 0;
    int missile = -1;
    EnemyPoolSpec pool;
    EnemyCurse curse;
    float flight = 0;
    mm::Vec3 launch;
    float drop = 0;
    int summon = -1;
    bool arrival = false;
    int echo = 0;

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
    int encounter = 0;
    std::array<int, RAID_BOSSES> bossIds{};
    std::array<bool, RAID_BOSSES> downed{};
    uint64_t platformsDown = 0;
    float radiation = 0;
    float radiationTick = 0;
    float fightTime = 0;
    float overload = -1;
    float overloadTimer = 0;
    float valveHold = 0;
    int overloads = 0, overloadsInterrupted = 0, overloadsDetonated = 0;
    std::array<int, RAID_VALVES> valveBy{};
    std::array<int, RAID_VALVES> valveJob{};
    float ringTime = -1;
    float ringTimer = 0;
    float ringHold = 0;
    int ringsHeld = 0;
    std::array<int, RAID_RING_CREW> ringJob{};
    float vented = 0;
    int volleys = 0;
    float volleyTimer = 0;
    float collapseTimer = 0;
    int collapsed = 0;
    bool collapsing = false;
    int echoWaves = 0;
    std::array<float, RAID_MAX_SITES> purgeCooldown{};
    int purges = 0;
    const char* banner = nullptr;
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
    ~WorldSim();

    void spawnPlayer(const std::string& name, mm::Vec2 at, ClassId cls = ClassId::Klinge);
    void spawnPlayer(const std::string& name, mm::Vec2 at, ClassId cls, Sex sex);
    void update(float dt, const PlayerInput& input);
    /** Searches a dry, gentle spot near (x, z) outside the dungeon. */
    mm::Vec2 findSpawn(float x, float z) const;

    /** The dungeon of this world (owned by the caller, must outlive the sim). */
    void setDungeon(const DungeonLayout* d);
    void setCity(const CityPlan* c);
    void setAuthoredCollision(const mm::MeshCollisionBvh* c);
    void setDoors(DoorSystem* d) { doors_ = d; }
    void setMap(const MapPlan* m);
    const MapPlan* map() const { return map_; }
    void changeMap(const MapPlan* m, const DungeonLayout* d, mm::Vec2 arrival, float yaw, float arrivalY = NO_HEIGHT);
    int nearElevator() const;
    const DungeonLayout* dungeon() const { return dungeon_; }
    const StreetWalker* walker() const { return walker_.get(); }
    void setWalkerTime(double seconds);
    const Ground& ground() const { return ground_; }
    /** Starts a keystone run: party of companions, packs, boss. */
    void enterInstance();
    void skipToFinalBoss();
    void skipToRaidBoss(int index);
    void leaveInstance();
    bool nearPortal() const;
    bool nearChest() const;
    const InstanceRun& run() const { return run_; }
    InstanceRun& run() { return run_; }
    const std::vector<Telegraph>& telegraphs() const { return telegraphs_; }
    mm::Vec2 nextObjective() const;
    bool sealClosed(int site, bool exit) const;
    bool shielded(const Actor& a) const;
    int purgeVentNear(const Actor& a) const;
    bool tryPurge(Actor& a);
    bool segmentRemovable(int segment, uint64_t down);
    mm::Vec2 respawnPoint() const;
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
    /** Class and sex of the player's look; the same class in the other sex only changes the look. */
    bool swapPlayerClass(ClassId cls, Sex sex);
    /** Executes an intent for a party member: movement, attacks, dodge, skills. Players and bots both go through here. */
    void applyIntent(Actor& a, const Intent& in, float dt) { updatePlayer(a, in, dt); }
    /** What a bot in that seat wants to do this frame. */
    Intent botIntent(Actor& a, float dt);
    /** Starts class skill `slot` (cooldown only, smart target). The only way any skill is used. */
    bool useSkill(Actor& a, int slot, int targetId, const mm::Vec2* aimPoint = nullptr);
    void releaseCastSkill(Actor& a, float dt);
    const std::vector<Projectile>& projectiles() const { return projectiles_; }
    /** Hostile `e`'s current pick among the party (taunt, then threat). */
    Actor* pickEnemyTarget(const Actor& e, float range);
    /** Soft target: the nearest hostile within `range` and +-60 degrees of `ref` (move or camera direction). */
    /** The body the aim assist settles on along `aim` within `range`: enemies (or hurt party members) close to the
     * crosshair line, a cone that widens with distance and never exceeds AIM_ASSIST_MAX_ANGLE; nullptr when none. */
    const Actor* aimAssist(const Actor& p, mm::Vec2 aim, float range, bool allies) const;
    /** Who a skill turns to: the intent's target when it fits the skill (lock-on, a bot's pick), else the aim assist. */
    int skillAimTarget(const Actor& p, const PlayerInput& in, const SkillDef& sk);

    void setEnemies(const EnemyCatalog* catalog);
    const EnemyCatalog* enemies() const { return enemies_; }
    const EnemyDef* enemyDef(const Actor& a) const { return enemies_ ? enemies_->enemy(a.enemy.def) : nullptr; }
    const EnemyAbility* enemyAbility(const Actor& a) const;
    int spawnEnemy(int def, mm::Vec2 at, bool hidden = false, float floor = NO_HEIGHT);
    const std::vector<EnemyGroup>& enemyGroups() const { return enemyGroups_; }
    const Actor* questQuarry(int quest) const;
    float enemyDamageShare(const Actor& target, mm::Vec2 from) const;
    bool commandEnemy(int actorId, int ability);
    const std::vector<EnemyTrap>& traps() const { return traps_; }
    const std::vector<EnemyPool>& pools() const { return pools_; }
    const HeroProgress& progress() const { return progress_; }
    const std::vector<RewardNotice>& notices() const { return notices_; }
    const std::string& announcement() const { return announcement_; }
    float announcementTime() const { return announcementTime_; }
    void grantExperience(int amount);
    float floorAt(mm::Vec2 at) const;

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
    mm::Vec2 standableNear(const Actor& a, mm::Vec2 want, mm::Vec2 anchor) const;
    bool tooDeep(const Actor& a, float groundHeight) const;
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
    void landSkill(Actor& a, int slot, mm::Vec2 at, float radius);
    void tickSkills(Actor& a, float dt);
    void updateProjectiles(float dt);
    float outgoing(const Actor& a) const;
    mm::Vec2 lobPoint(const Actor& a, const SkillDef& sk, const Actor* target, const mm::Vec2* aimPoint) const;
    void launchProjectiles(Actor& a, int slot, mm::Vec2 dir, int count, float spread);
    void guardActor(Actor& o, float guard, float seconds);
    void tauntOnto(Actor& a, Actor& o, float seconds);
    void skillHit(Actor& a, Actor& o, const SkillDef& sk, float amount, mm::Vec2 push);
    void skillReachAlly(Actor& a, Actor& o, const SkillDef& sk, float momentum);
    void skillBurst(Actor& a, const SkillDef& sk, mm::Vec2 at, float radius, float amount);
    void sweepDash(Actor& a);
    void projectileHit(Projectile& pr, Actor& hit);
    void playSkillAnim(Actor& a, const SkillDef& sk);
    bool faceSkillTarget(Actor& a, float dt);
    void startDash(Actor& a, mm::Vec2 dir, float dist, float time, int impactSkill, int target);
    /** Skill control on an enemy: interrupt + stun, slow, knock-back along `push` (unit). Bosses are immune;
     *  brutes are not moved. Returns true if a wind-up was broken. */
    bool applyControl(int byId, Actor& o, float stun, float slow, float slowTime, float knockback, mm::Vec2 push);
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
    void fight(Actor& a, Actor& target, float dt, float reach);
    void updateTelegraphs(float dt);
    void spawnInstanceActor(EnemyKind kind, mm::Vec2 at, int pack, int look = -1);
    void placePartyAtEntrance();
    float enemyHealthScale() const;
    bool updateWipe(float dt);
    void reviveFallen();
    void thinkInstanceActors(float dt);
    void completeRun();
    void resetEnemy(Actor& a);
    void openChest();
    void wipe();
    void spawnRaidBosses();
    void updateRaid(float dt);
    void openTrashGate();
    void engageEncounter();
    void finishEncounter(int site);
    void updateEncounter(float dt);
    void updateKernwaechter(Actor& boss, float dt);
    void updateDampfladung(Actor& boss, float dt);
    void updateGeistermaschine(int bossId, float dt);
    void updateRadiation(float dt);
    void thinkRaidBoss(Actor& a, float dt);
    void castBossAbility(Actor& a, const Actor& target);
    float raidDamageTaken(const Actor& target) const;
    void castTelegraph(Actor& owner, Telegraph t);
    void startOverload(Actor& boss);
    void endOverload(bool interrupted);
    void fireVolley(Actor& boss);
    void crumbleNextPiece(Actor& boss);
    void destroySegment(int segment);
    void dropFrom(int segment);
    mm::Vec2 nearestFloor(mm::Vec2 from) const;
    void spawnEchoWave(int bossId);
    void resetEncounter(int site);
    void raiseBanner(const char* text);
    void assignRaidJobs();
    void assignCrew(mm::Vec2 spot, int& job);
    bool assignedToJob(int id) const;
    bool raidPositioning(Actor& a, Intent& in);
    bool cleanseGoal(Actor& a, mm::Vec2& goal, float& slack);
    bool escapeSegment(const Actor& a, mm::Vec2& move);
    bool leaderWaits() const;
    bool nextObjectiveIsBoss() const;
    mm::Vec2 leaderObjectiveMove(Actor& a);
    mm::Vec2 botMove(const Actor& a, mm::Vec2 goal, float slack);
    int siteRoom(mm::Vec2 p) const;

    void clearEnemyGroups();
    void updateEnemyGroups(float dt);
    bool enemiesRoamHere() const;
    bool groundStep(mm::Vec2 to, float& floor, float radius) const;
    bool jumpOffLedge(mm::Vec2& at, float& floor, mm::Vec2 direction) const;
    float clearStretch(mm::Vec2 from, float& floor, mm::Vec2 direction, float reach, bool avoidLifts) const;
    float liftDistance(mm::Vec2 at) const;
    void gatherGroupStrength(EnemyGroup& g);
    void marchGroup(EnemyGroup& g, float dt);
    void planLeg(EnemyGroup& g);
    void placeMembers(EnemyGroup& g);
    void retireGroups();
    void scoutForGroup();
    bool settleGroup(mm::Vec2 at, float floor);
    int chooseGroup(mm::Vec2 at);
    void spawnRoamingGroup(int def, mm::Vec2 at, float floor);
    bool wantedByQuest(int enemy) const;
    void enemyFollowGroup(Actor& a, const EnemyDef& def, const EnemyGroup& g, float dt);
    const EnemyGroup* groupOf(const Actor& a) const;
    void updateEnemyWorld(float dt);
    void spawnPending();
    void thinkRoamingEnemy(Actor& a, float dt);
    void holdStill(Actor& a, float dt);
    void enemyGoHome(Actor& a, const EnemyDef& def, float dt);
    void enemyPatrol(Actor& a, const EnemyDef& def, float dt);
    void enemyFight(Actor& a, const EnemyDef& def, Actor& target, float dt);
    void enemyNotices(Actor& a, const EnemyDef& def, const Actor& target);
    void callAllies(const Actor& a, float radius, const Actor& target);
    bool ambushSprung(const Actor& a, const EnemyDef& def);
    void emerge(Actor& a);
    void braceForParty(Actor& a, const EnemyDef& def);
    void restoreEnemy(Actor& a);
    void advancePhase(Actor& a, const EnemyDef& def);
    int chooseEnemyAbility(const Actor& a, const EnemyDef& def, float distance) const;
    void beginEnemyAbility(Actor& a, const EnemyDef& def, int index, mm::Vec2 at);
    void driveEnemyAbility(Actor& a, const EnemyDef& def, float dt);
    void releaseEnemyAbility(Actor& a, const EnemyDef& def, const EnemyAbility& ability);
    void cancelEnemyAbility(Actor& a);
    void telegraphAbility(Actor& a, const EnemyDef& def, const EnemyAbility& ability, float windup);
    Telegraph enemyTelegraph(const Actor& a, const EnemyDef& def, const EnemyAbility& ability, mm::Vec2 centre, float windup) const;
    void throwDown(const Actor& a, const EnemyAbility& ability, mm::Vec3 muzzle, Telegraph& t) const;
    int summonTarget(const Telegraph& t) const;
    void enemyStrike(Actor& a, const EnemyDef& def, const EnemyAbility& ability);
    void enemyThrow(Actor& a, const EnemyDef& def, const EnemyAbility& ability);
    void plantTraps(Actor& a, const EnemyDef& def, const EnemyAbility& ability);
    void rallyAllies(Actor& a, const EnemyAbility& ability);
    void updateTraps(float dt);
    void spillPool(const Telegraph& t);
    void addPool(const Actor& owner, const EnemyPoolSpec& spec, mm::Vec2 at);
    void updatePools(float dt);
    void mendAllies(Actor& a, const EnemyAbility& ability);
    bool allyNeedsMending(const Actor& a, const EnemyAbility& ability) const;
    void regenerateEnemy(Actor& a, const EnemyDef& def, float dt);
    void afflict(Actor& target, float slow, float slowTime, float knockback, mm::Vec2 from);
    bool enemyFlinches(Actor& target, float amount);
    EnemyCurse curseOf(const Actor& caster, const EnemyCurse& spec) const;
    void layCurse(Actor& target, const EnemyCurse& curse, int by);
    void tendCurse(Actor& a, float dt);
    void liftCursesBy(int caster);
    void raiseBarrier(Actor& a, float amount, float seconds);
    void wardCaster(Actor& a, const EnemyAbility& ability, float windup);
    float barrierAbsorbs(Actor& target, float amount, int attackerId, mm::Vec3 at);
    void breakBarrier(Actor& target, int attackerId);
    bool stanceAllows(const Actor& a, const EnemyDef& def, const EnemyAbility& ability) const;
    void tendFlight(Actor& a, float dt);
    void planFlight(Actor& a, const EnemyDef& def, float dt);
    void moveFlight(Actor& a, const EnemyDef& def, float dt);
    void jarFlight(Actor& target, float amount, int attackerId);
    void crash(Actor& a, const EnemyDef& def, int attackerId);
    void vault(Actor& a, const EnemyAbility& ability);
    void rememberMoment(Actor& a, const EnemyDef& def, float dt);
    bool worthRewinding(const Actor& a) const;
    mm::Vec2 blinkGoal(const Actor& a, const EnemyAbility& ability, mm::Vec2 aim) const;
    mm::Vec2 arrivalOf(const Actor& a, const EnemyAbility& ability, mm::Vec2 aim) const;
    void appearAt(Actor& a, mm::Vec3 at);
    void blink(Actor& a);
    void rewind(Actor& a, const EnemyAbility& ability);
    void echoTelegraphs(const EnemyAbility& ability, size_t first);
    void stallHero(Actor& hero, float share);
    float climbTowards(const Actor* target, mm::Vec3 from) const;
    int helpersNear(const Actor& a, int def, float radius) const;
    void tendBarrier(Actor& a, const EnemyDef& def, float dt);
    float enemyDamageTaken(Actor& target, mm::Vec2 from);
    bool armourTurns(const Actor& target, mm::Vec2 from) const;
    void tendHeat(Actor& a, const EnemyDef& def, float dt);
    void overheat(Actor& a, const EnemyDef& def);
    void coolDown(Actor& a, const EnemyDef& def);
    void enemyDefeated(Actor& target);
    void rollLoot(const LootTable& table);
    void gainItem(int item, int count);
    void updateQuests();
    void advanceQuest(int quest, int amount);
    void announce(const std::string& text);
    struct GroupScout {
        mm::Vec2 at, heading;
        float floor = 0;
        int legs = 0;
        bool walking = false;
    };
    struct PendingSpawn {
        int def = 0;
        mm::Vec2 at;
        int target = 0;
        bool fromPod = false;
    };
    const EnemyCatalog* enemies_ = nullptr;
    std::vector<EnemyGroup> enemyGroups_;
    std::vector<float> groupReadyAt_, factionReadyAt_;
    std::vector<double> groupWeights_;
    GroupScout scout_;
    int nextGroup_ = 1;
    std::vector<PendingSpawn> pendingSpawns_;
    std::vector<EnemyTrap> traps_;
    std::vector<EnemyPool> pools_;
    std::vector<RewardNotice> notices_;
    std::vector<mm::Vec2> enemyPoints_;
    std::vector<int> enemyIds_;
    std::unique_ptr<SpatialHash> enemyHash_;
    HeroProgress progress_;
    std::string announcement_;
    float announcementTime_ = 0;
    float scoutTimer_ = 0;
    int nextTrap_ = 1;

    const mm::Heightfield& hf_;
    Ground ground_;
    const DungeonLayout* dungeon_ = nullptr;
    const CityPlan* city_ = nullptr;
    const mm::MeshCollisionBvh* authoredCol_ = nullptr;
    DoorSystem* doors_ = nullptr;
    const MapPlan* map_ = nullptr;
    float calmMargin_ = CITY_CALM_MARGIN;
    std::unique_ptr<StreetWalker> walker_;
    void updateWalker(float dt);
    void pushActorsOutOfWalker();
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
    std::vector<int> segmentSeen_, segmentQueue_;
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
