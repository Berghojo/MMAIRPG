#pragma once
#include <array>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "engine/core/rng.hpp"
#include "engine/render/vegetation.hpp"
#include "game/content/enemy_defs.hpp"
#include "game/content/event_defs.hpp"
#include "game/sim/skill_points.hpp"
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
    float regen = 0, regenTick = 0;     // heal per tick, seconds to the next tick (Wundsalbe: one tick a second)
    int regenTicks = 0, regenBy = 0;    // ticks left: a whole number, so the total never depends on frame timing
    float hasteTime = 0, haste = 0;     // party members move x(1 + haste)
    float powerTime = 0, power = 0;     // and deal x(1 + power)
    int wardSlot = -1;                  // the own ability whose guard is up: it answers to blocked attacks
    AbilityBuild wardBuild;
    float wardPause = 0;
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

/** One ability in progress: where it began, where it leads and which of its markers have fired. */
struct AbilityRun {
    int slot = -1;
    AbilityBuild build;        // the ranks it started with: rebuilding the ability does not touch a running one
    float time = 0;
    int stage = -1;            // movement stage under way, -1 = the ability's own
    mm::Vec3 stageOrigin;
    float stageShare = 1;      // of the stage's distance that is wanted (shorter when its goal is near)
    mm::Vec3 origin;
    mm::Vec2 aim{0, 1}, direction{0, 1};
    float side = 1;
    float travelled = 0;
    float momentum = 0;
    int target = 0;
    int nextMarker = 0;
    mm::Vec2 pending;          // displacement not yet carried out (steps too small to resolve)
    float pendingSeconds = 0;
    bool obstructed = false;
    bool evaded = false;
    std::vector<int> brushed;
    bool active() const { return slot >= 0; }
};

enum class EnemyMode : uint8_t { Hidden, Emerging, Calm, Alert, Fight };

struct EnemyState {
    int def = -1;
    int camp = -1, spawn = -1;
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
    float homeYaw = 0;
    int event = 0;
    mm::Vec2 objective;
    bool fleeing = false;
    int waypoint = 0;

    bool active() const { return def >= 0; }
    bool hidden() const { return mode == EnemyMode::Hidden; }
};

struct EnemyTrap {
    int id = 0, owner = 0;
    mm::Vec3 pos;
    float yaw = 0;
    float radius = 1, arming = 0.6f, left = 20;
    float damage = 5, slow = 0, slowTime = 0;
    EnemyMissile look = EnemyMissile::Trap;
};

struct RewardNotice {
    enum Kind { Experience, Coins, Item, LevelUp, QuestStarted, QuestProgress, QuestDone, EventStarted, EventDone, EventFailed } kind = Experience;
    std::string text;
    int amount = 0;
};

/** An event comes alive when a player gets this close (its zone on the district map) and sleeps again beyond the second range. */
inline constexpr float EVENT_ENGAGE_RANGE = 110.0f, EVENT_LEAVE_RANGE = 150.0f;

struct WorldEvent {
    int id = 0;
    int def = -1, site = 0, stage = 0;
    bool engaged = false;
    float patienceLeft = 0, stageTime = 0, presence = 0;
    float integrity = 0, maxIntegrity = 1;
    float travelled = 0;
    float count = 0;
    std::vector<mm::Vec2> items;
    int wavesSpawned = 0, wavesCleared = 0;
    std::vector<uint8_t> turned;
    std::vector<int> actors;
};
/** Only events the hero stands in are tracked on the HUD; the district map shows the others. */
inline bool eventTracked(const WorldEvent& e, float distance) { return distance <= (e.engaged ? EVENT_LEAVE_RANGE : EVENT_ENGAGE_RANGE); }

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
    EvolutionProgress evolution;
};
constexpr int MAX_HERO_LEVEL = 60;
int xpToNextLevel(int level);
float heroLevelPower(int level);

struct SaveGame;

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
    std::array<float, SKILL_SLOTS> cooldown{};
    std::array<AbilityBuild, SKILL_SLOTS> evolution{};
    std::array<std::array<uint8_t, MAX_TRIGGERS>, SKILL_SLOTS> triggered{};  // evolved effects fired since each ability was last used
    AbilityRun ability;
    mm::Vec2 wish;                // movement input of this tick (abilities take their direction from it)
    bool lastSideRight = false;   // side of the last sidestep: without input the next one goes the other way
    float dashTime = 0, dashSpeed = 0;  // shoved by a knock-back
    mm::Vec2 dashDir;
    mm::Vec2 dodgeWorld;          // dodge dash direction (world, unit); anim.dodgeDir is the same in the local frame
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

/** The ability in `slot` with the ranks this actor has invested. */
const SkillDef& skillOf(const Actor& a, int slot);
/** The ability this actor is performing, nullptr when none. */
const SkillDef* runningAbility(const Actor& a);
/** The body is untouchable: the burst of a dodge or the evasive window of an ability. */
bool evading(const Actor& a);
/** Travelling with an ability that slips through bodies instead of being pushed aside by them. */
bool passingThrough(const Actor& a);

bool skillReady(const Actor& a, int slot);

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
    enum Type { Hit, Kill, Swing, Heal, Telegraph, Skill, Absorb, Impact, Shot, Interrupt, Blast, SkillRelease, SkillImpact, PerfectDodge, AbilityMark, AbilityBroken, ZoneTick, Evolved, EchoBlast } type;
    int attacker, target;
    float damage;
    mm::Vec3 where;
    int skill = -1;  // Skill: the slot used (with the attacker's class)
    AttackStyle style = AttackStyle::Sword;  // Swing / Shot: the basic attack (weapon sound); Rifle step 1 = vent
    uint8_t step = 0;  // AbilityMark: index of the marker; Evolved: index of the trigger
    AbilityBuild build;  // AbilityMark, Evolved: the ranks behind it
    mm::Vec3 from{};     // Evolved: where a leaping effect comes from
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
    EnemyMissile missile = EnemyMissile::None;
    bool hitsAllies = false;  // healing throws burst on party members too
    std::vector<int> hits;    // piercing shots: bodies already passed
    AbilityId ability = AbilityId::None;
    AbilityBuild build;
    int generation = 0;       // 0 = shot by the ability itself, higher = born from another evolved effect
    float share = 1;          // of the ability's strength: evolved effects of a weaker shot are weaker too
    int pierces = 0, rebounds = 0;
    float homing = 0;
    float climb = 0;  // metres up per metre of flight
};
/** Something an ability left in the world: drone, pressure field, healing beacon, barrier or aura. */
struct AbilityZone {
    int serial = 0;
    ZoneKind kind = ZoneKind::None;
    AbilityId ability = AbilityId::None;
    AbilityBuild build;
    int part = 0;  // 0 the ability's own zone, 1.. SkillDef::zones
    int owner = 0;
    int slot = 0;
    bool instance = false;
    mm::Vec3 pos;
    float yaw = 0;
    float time = 0;
    float sinceTick = 0;
    int mark = 0;  // drone: the enemy it fires at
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
    float slow = 0, slowTime = 0, knockback = 0;
    EnemyMissile missile = EnemyMissile::None;
    float flight = 0;
    mm::Vec3 launch;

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
    /** Starts class skill `slot` (cooldown, smart target). The only way any skill is used. */
    bool useSkill(Actor& a, int slot, int targetId);
    const std::vector<AbilityZone>& zones() const { return zones_; }
    /** Where the ability would end if it started now: the full path, shortened at walls, closed doors, steps and bodies. */
    mm::Vec3 abilityDestination(Actor& a, const AbilityRun& run, const MotionDef& motion);
    AbilityRun planAbility(Actor& a, int slot, int targetId);
    /** Client prediction: advances only the local player, movement and timers, without damage, healing or zones. */
    void predictPlayer(float dt, const PlayerInput& input);
    const std::vector<Projectile>& projectiles() const { return projectiles_; }
    /** Hostile `e`'s current pick among the party (taunt, then threat). */
    Actor* pickEnemyTarget(const Actor& e, float range);
    /** Soft target: the nearest hostile within `range` and +-60 degrees of `ref` (move or camera direction). */
    /** The body the aim assist settles on along `aim` within `range`: enemies (or hurt party members) close to the
     * crosshair line, a cone that widens with distance and never exceeds AIM_ASSIST_MAX_ANGLE; nullptr when none. */
    const Actor* aimAssist(const Actor& p, mm::Vec2 aim, float range, bool allies) const;
    /** Who a skill turns to: the intent's target when it fits the skill (lock-on, a bot's pick), else the aim assist. */
    int skillAimTarget(const Actor& p, const PlayerInput& in, const SkillDef& sk) const;

    void setEvents(const EventCatalog* catalog, uint32_t directorSeed = 0);
    const EventCatalog* eventDefs() const { return eventDefs_; }
    const std::vector<WorldEvent>& worldEvents() const { return worldEvents_; }
    int startEvent(int def, int site);
    int nearestEventSite(int def, mm::Vec2 from) const;
    mm::Vec2 eventFocus(const WorldEvent& e) const;
    int nearbyValve(mm::Vec3 at) const;

    void setEnemies(const EnemyCatalog* catalog);
    const EnemyCatalog* enemies() const { return enemies_; }
    const EnemyDef* enemyDef(const Actor& a) const { return enemies_ ? enemies_->enemy(a.enemy.def) : nullptr; }
    const EnemyAbility* enemyAbility(const Actor& a) const;
    int spawnEnemy(int def, mm::Vec2 at, bool hidden = false, int camp = -1, int spawn = -1);
    bool commandEnemy(int actorId, int ability);
    const std::vector<EnemyTrap>& traps() const { return traps_; }
    const HeroProgress& progress() const { return progress_; }
    /** Asks for a rank or a reset for the local player. Points, prerequisites and class are checked here, never by the caller. */
    EvolutionAnswer requestEvolution(const EvolutionRequest& request);
    /** Takes over invested ranks as they are: the client from the server's snapshot, tools and tests. */
    void followServer(const EvolutionProgress& evolution, int level, int coins);
    void adoptEvolution(const EvolutionProgress& evolution);
    void saveProgress(SaveGame& save) const;
    void restoreProgress(const SaveGame& save);
    /** Lifts the hero to `level`; never lowers a higher one. */
    void raiseLevel(int level);
    const std::vector<RewardNotice>& notices() const { return notices_; }
    const std::string& announcement() const { return announcement_; }
    float announcementTime() const { return announcementTime_; }
    void grantExperience(int amount);
    float floorAt(mm::Vec2 at) const;

    Actor& player() { return actors_[0]; }
    const Actor& player() const { return actors_[0]; }
    Actor* find(int id);
    const Actor* find(int id) const;
    const std::vector<Actor>& actors() const { return actors_; }
    std::vector<Actor>& actors() { return actors_; }
    std::vector<CombatEvent>& events() { return events_; }
    const std::vector<CombatEvent>& events() const { return events_; }
    int enemyGroupsTarget = 4;

    // ---- NPC hook (npc stream): city guards join the combat sim while they fight
    /** Adds an externally driven fighter on the player side; returns its actor id. */
    int addExternal(const std::string& name, mm::Vec2 at, float hp, float damageMul);
    void removeActor(int id);
    /** Removes every projectile, zone and telegraph. */
    void clearField();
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
    // ability_run.cpp
    bool advanceAbility(Actor& a, float dt);
    void travelAbility(Actor& a, const SkillDef& sk, float from, float to);
    void beginStage(Actor& a, const SkillDef& sk, int stage);
    bool glide(Actor& a, mm::Vec2 step, float seconds, bool throughBodies);
    float freeAhead(const Actor& a, mm::Vec2 direction, float reach) const;
    void brushPast(Actor& a, const SkillDef& sk, mm::Vec2 from);
    void fireMarker(Actor& a, const SkillDef& sk, int index);
    void blink(Actor& a, const SkillDef& sk, const MotionDef& motion);
    void turnToTarget(Actor& a, const SkillDef& sk, float dt);
    void finishAbility(Actor& a);
    void breakAbility(Actor& a, int by);
    void strike(Actor& a, const SkillDef& sk, float reach, float halfAngle, float scale);
    void supportAllies(Actor& a, const SkillDef& sk, float scale);
    void deployZone(Actor& a, const SkillDef& sk);
    void placeZone(const Actor& owner, const SkillDef& sk, int slot, int part, mm::Vec3 pos, float yaw, std::vector<AbilityZone>& into);
    // ability_triggers.cpp
    struct EvolvedMoment {
        const SkillDef& def;
        int slot = 0;
        mm::Vec3 where;
        mm::Vec2 direction{0, 1};
        int subject = 0;
        int generation = 0;
        float share = 1;
    };
    void raise(Actor& owner, TriggerEvent on, const EvolvedMoment& moment);
    void raiseTravel(Actor& owner, const SkillDef& sk, mm::Vec3 from, float before, float after);
    void raiseWarded(Actor& target, int attacker);
    void runTrigger(Actor& owner, const EvolvedMoment& moment, int trigger, bool announce);
    void evolvedVolley(Actor& owner, const EvolvedMoment& moment, const AbilityTrigger& t);
    void evolvedChain(Actor& owner, const EvolvedMoment& moment, const AbilityTrigger& t, int trigger);
    void evolvedSupport(Actor& owner, const EvolvedMoment& moment, const AbilityTrigger& t);
    void evolvedHit(Actor& owner, Actor& victim, const EvolvedMoment& moment, const AbilityTrigger& t);
    void repeatThroughNodes(Actor& owner, const EvolvedMoment& moment, const AbilityTrigger& t);
    void rebound(Actor& owner, const Projectile& shot, const SkillDef& sk, int hit);
    const AbilityZone* nodeNear(const Actor& owner, mm::Vec3 pos, float reach) const;
    Actor* nearestEnemy(const Actor& owner, mm::Vec3 pos, float reach, int except);
    void steerHoming(Projectile& shot, float dt);
    void updateZones(float dt);
    void announceEcho(const AbilityZone& zone, const Actor& owner, const SkillDef& sk);
    void tickZone(const AbilityZone& zone, Actor& owner, const SkillDef& sk);
    float roomToSide(Actor& a, const SkillDef& sk, AbilityRun run, float side);
    void tickSkills(Actor& a, float dt);
    void updateProjectiles(float dt);
    float outgoing(const Actor& a) const;
    void launchProjectile(Actor& a, const SkillDef& sk, float scale);
    Projectile abilityShot(const Actor& owner, const SkillDef& sk, int slot, mm::Vec2 direction, float amount) const;
    /** Releases a shot with the further projectiles the ability fans out beside it. */
    static void aimFromAbove(Projectile& shot, const Actor& target);
    void releaseFan(const Projectile& shot, const SkillDef& sk);
    void guardActor(Actor& o, float guard, float seconds);
    void tauntOnto(Actor& a, Actor& o, float seconds);
    void skillHit(Actor& a, Actor& o, const SkillDef& sk, float amount, mm::Vec2 push, const EvolvedMoment& moment);
    void skillReachAlly(Actor& a, Actor& o, const SkillDef& sk, float scale);
    void projectileHit(Projectile& pr, Actor& hit);
    void shove(Actor& a, mm::Vec2 dir, float dist, float time);
    /** Skill control on an enemy: interrupt + stun, slow, knock-back along `push` (unit). Bosses are immune;
     *  brutes are not moved. Returns true if a wind-up was broken. */
    bool applyControl(int byId, Actor& o, float stun, float slow, float slowTime, float knockback, mm::Vec2 push);
    void spawnBot(int slot);
    bool partyMember(const Actor& a) const { return a.faction == Faction::Player && a.slot >= 0; }
    void engagePack(Actor& a);
    bool busyMove(Actor& a, mm::Vec2& desired, float& maxSpeed, bool& turn) const;
    static void recoverPools(Actor& a, float dt);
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

    void rebuildCamps();
    void clearEvents();
    void updateEvents(float dt);
    void updateDirector(float dt);
    void updateEvent(WorldEvent& e, float dt);
    void updateEscort(WorldEvent& e, float dt);
    void updateCollect(WorldEvent& e, float dt);
    void updateHold(WorldEvent& e, float dt);
    void cheerJump(const Actor& a);
    void runAway(Actor& a, const EnemyDef& def, float dt);
    const Actor* nearestPartyMember(mm::Vec2 at) const;
    void spawnWaves(WorldEvent& e);
    void spawnWave(WorldEvent& e, const EventWave& wave);
    void trackWaves(WorldEvent& e);
    void disengage(WorldEvent& e);
    void enterStage(WorldEvent& e, int stage);
    void advanceEvent(WorldEvent& e, bool success);
    bool stageWon(const WorldEvent& e) const;
    bool stageLost(const WorldEvent& e) const;
    bool turnValve(const Actor& a);
    void creditRaider(const Actor& raider);
    bool siteBusy(int def, int site) const;
    float nearestPlayerDistance(mm::Vec2 at) const;
    int partyMembersNear(mm::Vec2 at, float radius) const;
    mm::Vec2 raidGoal(const WorldEvent& e, int member) const;
    void raidObjective(Actor& a, const EnemyDef& def, float dt);
    void updateCamps(float dt);
    void updateEnemyWorld(float dt);
    void spawnPending();
    void thinkCampEnemy(Actor& a, float dt);
    void holdStill(Actor& a, float dt);
    void enemyGoHome(Actor& a, const EnemyDef& def, float dt);
    void enemyPatrol(Actor& a, const EnemyDef& def, float dt);
    void enemyFight(Actor& a, const EnemyDef& def, Actor& target, float dt);
    void enemyNotices(Actor& a, const EnemyDef& def, const Actor& target);
    void callAllies(const Actor& a, float radius, const Actor& target);
    bool ambushSprung(const Actor& a, const EnemyDef& def);
    void emerge(Actor& a);
    void braceForParty(Actor& a, const EnemyDef& def);
    void resetCampEnemy(Actor& a);
    void advancePhase(Actor& a, const EnemyDef& def);
    int chooseEnemyAbility(const Actor& a, const EnemyDef& def, float distance) const;
    void beginEnemyAbility(Actor& a, const EnemyDef& def, int index, mm::Vec2 at);
    void driveEnemyAbility(Actor& a, const EnemyDef& def, float dt);
    void releaseEnemyAbility(Actor& a, const EnemyDef& def, const EnemyAbility& ability);
    void cancelEnemyAbility(Actor& a);
    void telegraphAbility(Actor& a, const EnemyDef& def, const EnemyAbility& ability, float windup);
    Telegraph enemyTelegraph(const Actor& a, const EnemyDef& def, const EnemyAbility& ability, mm::Vec2 centre, float windup) const;
    void enemyStrike(Actor& a, const EnemyDef& def, const EnemyAbility& ability);
    void enemyThrow(Actor& a, const EnemyDef& def, const EnemyAbility& ability);
    void plantTraps(Actor& a, const EnemyDef& def, const EnemyAbility& ability);
    void rallyAllies(Actor& a, const EnemyAbility& ability);
    void updateTraps(float dt);
    void afflict(Actor& target, float slow, float slowTime, float knockback, mm::Vec2 from);
    bool enemyFlinches(Actor& target, float amount);
    float enemyDamageTaken(Actor& target);
    void enemyDefeated(Actor& target);
    void rollLoot(const LootTable& table);
    void gainItem(int item, int count);
    void updateQuests();
    void advanceQuest(int quest, int amount);
    void announce(const std::string& text);
    struct CampSlot {
        int camp = 0, spawn = 0;
        int actor = 0;
        float respawnAt = 0;
        mm::Vec2 at;
        bool placed = false, defeated = false;
    };
    struct PendingSpawn {
        int def = 0;
        mm::Vec2 at;
        int target = 0;
    };
    const EnemyCatalog* enemies_ = nullptr;
    std::vector<CampSlot> campSlots_;
    const EventCatalog* eventDefs_ = nullptr;
    std::vector<WorldEvent> worldEvents_;
    std::vector<float> siteRestUntil_;
    int lastEventDef_ = -1, earlierEventDef_ = -1;
    mm::Rng eventRng_{0};
    int nextEvent_ = 1;
    float directorTimer_ = 0;
    std::vector<PendingSpawn> pendingSpawns_;
    std::vector<EnemyTrap> traps_;
    std::vector<RewardNotice> notices_;
    std::vector<mm::Vec2> enemyPoints_;
    std::vector<int> enemyIds_;
    std::unique_ptr<SpatialHash> enemyHash_;
    HeroProgress progress_;
    std::vector<Projectile> bornProjectiles_;  // released by evolved effects while the projectiles are being moved
    std::vector<AbilityZone> bornZones_;
    std::string announcement_;
    float announcementTime_ = 0;
    float campTimer_ = 0;
    int nextTrap_ = 1;

    const mm::Heightfield& hf_;
    Ground ground_;
    const DungeonLayout* dungeon_ = nullptr;
    const CityPlan* city_ = nullptr;
    const mm::MeshCollisionBvh* authoredCol_ = nullptr;
    DoorSystem* doors_ = nullptr;
    const MapPlan* map_ = nullptr;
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
    std::vector<AbilityZone> zones_;
    int nextZone_ = 1;
    bool predicting_ = false;
    Party party_;
    InstanceRun run_;
    float gear_ = 1.0f;
    int nextId_ = 1;
    uint32_t seed_ = 0;
    float time_ = 0, spawnTimer_ = 0;
};

}  // namespace game
