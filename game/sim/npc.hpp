#pragma once
// Townsfolk of the open world (no GPU, deterministic, server-ready): roles with a daily schedule,
// utility AI over needs and the game clock, perception (sight cone, hearing combat), reactions
// (flee, investigate, guards fight through WorldSim's combat), greetings and German barks, a
// pluggable dialogue hook (NpcMind) and AI LOD so that a few hundred NPCs cost well under 1 ms per tick.
#include <array>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "engine/core/vecmath.hpp"
#include "engine/render/vegetation.hpp"  // mm::Collider
#include "game/content/appearance.hpp"
#include "game/content/city.hpp"
#include "game/content/npc_wardrobe.hpp"
#include "game/sim/nav.hpp"

namespace mm {
class JobSystem;
}

namespace game {

class WorldSim;

constexpr int NPC_DEFAULT_COUNT = 500;
constexpr int NPC_BUBBLE_TARGET = 104;
constexpr float NPC_BUBBLE_RADIUS = 80.0f;
constexpr float NPC_BUBBLE_SPAWN_MIN = 42.0f;
constexpr float NPC_BUBBLE_SPAWN_MIN_HIDDEN = 22.0f;
constexpr float NPC_BUBBLE_VIEW_COS = 0.64f;
constexpr float NPC_BUBBLE_NEAR_RING = 30.0f;
constexpr int NPC_BUBBLE_NEAR_TARGET = 32;
constexpr float NPC_BUBBLE_DESPAWN = 150.0f;
constexpr float NPC_BUBBLE_INTERVAL = 0.5f;
constexpr int NPC_BUBBLE_PER_PASS = 16;
constexpr int NPC_BUBBLE_SPOT_TRIES = 12;          // nav nodes tried per relocation
constexpr int NPC_BUBBLE_BEHIND_TRIES = 6;         // the first tries only take spots outside the player's view cone
constexpr float NPC_BUBBLE_SPOT_CLEARANCE = 1.5f;  // free radius around a spawn spot

enum class NpcRole : uint8_t { Worker, Vendor, Lamplighter, Guard, Beggar, Loiterer, Urchin, Porter, Count };
const char* npcRoleName(NpcRole r);  // German, upper case

enum class NpcActivity : uint8_t {
    Home, Work, Eat, Stroll, Sit, Vend, LightLamps, Patrol, Post, Beg, Play, Carry,  // scheduled
    Investigate, Engage, Flee, Down,                                                 // reactions
    Repair,
    Toil,  // forced labour under an occupying faction
    Count
};
const char* npcActivityName(NpcActivity a);

/** Body language the client animates (see npc_anim.hpp). */
enum class NpcPosture : uint8_t { Stand, Sit, Vend, Carry, Cower, Wave, LampPole, Fight, Down, Look, Hammer };

enum class NpcTrigger : uint8_t { Greet, Talk, Vend, Flee, Engage, Investigate, Lamp, Beg, Play, Carry, Work, StepAside, Smashed, Mend, Mended, InTheWay, Count };

struct NpcNeeds {
    float hunger = 0.3f;  // 0 fed .. 1 starving
    float energy = 0.8f;  // 0 exhausted .. 1 rested
    float social = 0.4f;  // 0 content .. 1 lonely
};

struct Npc {
    float cowed = 0;  // seconds it still ducks before an occupier
    int id = 0;
    NpcRole role = NpcRole::Worker;
    uint32_t seed = 0;
    std::string name;
    // body
    mm::Vec2 pos, vel;
    float y = 0, yaw = 0, speed = 0, walkPhase = 0;
    float headYaw = 0;  // relative to the body, for the animator
    NpcPosture posture = NpcPosture::Stand;
    float postureTime = 0;
    bool hidden = false;
    bool anchored = false;
    bool indoors = false;
    int building = -1;
    int indoorSpot = -1;
    uint8_t indoorFloor = 0;
    // behaviour
    NpcActivity activity = NpcActivity::Stroll;
    float activityTime = 0, commit = 0;
    int poi = -1;           // CityNav::pois index of the current destination, -1: free point
    mm::Vec2 goal;          // where to stand when the destination is reached
    float goalYaw = 0;
    bool arrived = false;
    bool reached = false;   // set by the movement step, handled by the serial arrive()
    int seat = -1;          // claimed seat of `poi` (benches, stalls)
    float idle = 0;         // seconds to linger at the destination before picking the next one
    int home = -1, work = -1, drop = -1;  // POIs (home door, workplace, porter drop-off)
    float shift = 7;        // start of the work shift (hours)
    int step = 0;           // lamplighter / patrol progress
    bool loaded = false;    // porter carries a crate
    NpcNeeds needs;
    // path
    std::vector<mm::Vec2> path;
    int pathIndex = 0;
    bool wantPath = false;
    float side = 1;         // handedness for detours
    // unstick escalation (see NpcSim::move): `stuck` counts seconds without progress towards the current
    // waypoint; stages: 1 sidestep, 2 other side, 3 repath, 4 new destination, 5 nudge without avoidance
    float stuck = 0;
    float stuckDist = 0;    // distance to the waypoint when the current no-progress spell began
    int stuckIndex = -1;    // waypoint index of that spell (-1: not moving)
    uint8_t unstick = 0;    // escalation stage reached in this spell
    bool trapped = false;
    bool giveUp = false;    // move() asks the serial phase for a new destination
    float ghost = 0;        // seconds left of walking without local avoidance (last-resort nudge)
    // perception
    mm::Vec2 threat;
    float threatAge = 1e9f; // seconds since the last threat was perceived
    int threatActor = 0;
    float greetCooldown = 0, barkCooldown = 0, stepAsideCooldown = 0;
    int lookActor = 0;      // player we turn our head to
    NpcTrigger pending = NpcTrigger::Count;  // bark requested by think(), emitted serially
    int pendingOther = 0;
    // guards in combat: actor in WorldSim (0 = none)
    int actorId = 0;
    float attackCooldown = 0, downTime = 0;
    bool fallen = false, drafted = false;
    // AI LOD (0 near: full rate + avoidance, 1 mid, 2 far)
    uint8_t lod = 0;
    float thinkTimer = 0;
    float sinceMove = 0;    // seconds since the last movement step (render extrapolation)
    uint32_t decisions = 0;
};

/** What a townsfolk NPC has just said. Emitted once; only heard, never written on screen. */
struct NpcBark {
    int npc = 0;
    mm::Vec3 pos;  // head height when spoken
    std::string text;
    float duration = 3;
    NpcTrigger trigger = NpcTrigger::Greet;
};

// ------------------------------------------------------------------ looks

std::vector<std::string> npcBarkTexts();
std::vector<std::string> npcBarkTexts(NpcRole role);

/** Number of mesh variants per role (game/content/npc_wardrobe.hpp: NPC_MESH_BUDGET models in all). */
int npcLookVariants(NpcRole r);
/** Mesh-defining appearance of variant `v` of a role: sliders, species, outfit; colours zero. */
Appearance npcVariantLook(NpcRole r, int v);
/** The variant an NPC wears (stable in its seed). */
inline int npcVariantOf(NpcRole r, uint32_t seed) { return int((seed >> 8) % uint32_t(npcLookVariants(r))); }
/** Full look of one NPC: its variant recoloured from the seed (colours never change the mesh), about half of its
 * pieces in colours of their own (Appearance::pieceColours). Guards and lamplighters keep their uniform colours. */
Appearance npcLook(NpcRole r, uint32_t seed);
/** Extra render scale on top of Appearance::heightScale() (urchins are children). */
inline float npcBodyScale(NpcRole r) { return r == NpcRole::Urchin ? 0.8f : 1.0f; }

// ------------------------------------------------------------------ dialogue hook

/** Compact state summary handed to a mind (rule-based now; an LLM on the server later). */
struct NpcSituation {
    int npc = 0;
    NpcRole role = NpcRole::Worker;
    std::string_view name;
    NpcActivity activity = NpcActivity::Stroll;
    NpcTrigger trigger = NpcTrigger::Greet;
    float hour = 12;
    NpcNeeds needs;
    float fear = 0;          // 1 = threat right now, fades over ~20 s
    bool lampsLit = false;
    bool indoors = false;
    int other = 0;
    float otherDistance = 0;
    uint32_t seed = 0;       // stable per NPC and occasion (vary lines deterministically)
};
/** What a mind answers: a line to say and optionally a new intent (activity + destination POI). */
struct NpcReply {
    std::string text;
    float duration = 3;
    NpcActivity intent = NpcActivity::Count;  // Count = keep the current activity
    int poi = -1;
};
/**
 * Dialogue/intent interface. respond() may return false when it has nothing to say (yet): an
 * asynchronous implementation (network LLM) would queue the situation and answer on a later call.
 */
class NpcMind {
public:
    virtual ~NpcMind() = default;
    virtual bool respond(const NpcSituation& s, NpcReply& out) = 0;
};
/** Default: short German lines per trigger and role, picked deterministically from `seed`. */
class RuleMind : public NpcMind {
public:
    bool respond(const NpcSituation& s, NpcReply& out) override;
};

// ------------------------------------------------------------------ simulation

/** World queries the NPCs use (all may be empty in tests). Called from worker threads: must be const/thread-safe. */
struct NpcWorld {
    std::function<void(float x, float z, float r, std::vector<mm::Collider>& out)> colliders;  // round obstacles
    std::function<bool(float x, float z)> blocked;  // buildings and walls
    std::function<float(float x, float z)> height;  // ground
    std::function<bool(float x, float z)> reachable;
    const CityPlan* city = nullptr;
};

/** Something broken on the street; `obstructed` while somebody stands where it has to go. */
struct RepairSite {
    int id = 0;
    mm::Vec2 at;
    float radius = 0.7f;
    bool obstructed = false;
};

/** Where occupiers make townsfolk work. Once `freed` they cheer. */
struct LabourPost {
    int id = 0;
    mm::Vec2 at;
    float radius = 1.6f;
    bool freed = false;
};

struct NpcProfile {
    double totalMs = 0, thinkMs = 0, pathMs = 0, moveMs = 0, syncMs = 0;
    int near = 0, mid = 0, far = 0, hidden = 0, thinks = 0, paths = 0;
};

class NpcSim {
public:
    NpcSim(const CityNav& nav, uint32_t seed, NpcWorld world = {});

    /** Spawns `count` townsfolk with a role mix, homes, workplaces and shifts, placed where their
     * schedule puts them at `hour` (inside, at their post, or somewhere in the streets). */
    void populate(int count, float hour, NpcRoleMix mix = {});
    /** One NPC of a given role at a position (tests, scripted scenes). Returns its id. */
    int spawn(NpcRole role, mm::Vec2 at, float hour);

    /** Advances everything by dt (seconds) at the game clock `hour`; `world` supplies players, hostiles,
     * combat noise and the combat sim for guards (may be null). `jobs` parallelises think/move. */
    void update(float dt, float hour, WorldSim* world, mm::JobSystem* jobs = nullptr);
    void setMovingObstacles(const std::vector<mm::Collider>& obstacles) { movingObstacles_ = obstacles; }

    struct TownMood {
        mm::Vec2 centre;
        float alarm = 0;
        float gathering = 0;
        float gatherRadius = 24;
        mm::Vec2 front;
        int soldiers = 0;
        float residents = 1;
        std::vector<mm::Vec2> feasts;   // where people gather after an event went well
        std::vector<mm::Vec2> hazards;  // fire, steam and the like: people run from them
        std::vector<mm::Vec2> troubled;  // `residents` counts around these places only; none = everywhere
    };
    void setMood(const TownMood& mood) { mood_ = mood; }
    /** Share of the townsfolk who dare to go out at a place. */
    float residentsAt(mm::Vec2 at) const;
    void closeBuildings(std::vector<int> buildings);
    static constexpr float REPAIR_SECONDS = 9.0f;
    /** What waits for repair; handy townsfolk nearby take one site each, scold and hammer until it stands again. */
    void setRepairs(const std::vector<RepairSite>& sites);
    static constexpr int TOILERS_PER_POST = 3;
    void setLabour(const std::vector<LabourPost>& posts);
    int toilersAtWork() const;
    float repairShare(int site) const;
    /** Sites finished during the last update. */
    const std::vector<int>& repaired() const { return repaired_; }
    void witnessSmash(mm::Vec2 at, float radius, float hour);
    int casualties() const { return casualties_; }
    int soldiersFighting() const;

    const std::vector<Npc>& npcs() const { return npcs_; }
    std::vector<Npc>& npcs() { return npcs_; }
    Npc* find(int id);
    /** Lines spoken during the last update. */
    const std::vector<NpcBark>& barks() const { return barks_; }
    /** The player talks to an NPC: it turns, answers (via the mind) and may change its intent. */
    bool talk(int npcId, int playerActorId);
    void setMind(NpcMind* mind) { mind_ = mind ? mind : &rules_; }
    /** Gas lamps (CityNav::pois indices of LampPost) are lit by the lamplighters at dusk. */
    bool lampLit(int poi) const { return poi >= 0 && size_t(poi) < lampLit_.size() && lampLit_[size_t(poi)]; }
    NavGraph& nav() { return nav_; }
    const NavGraph& nav() const { return nav_; }
    const NpcProfile& profile() const { return profile_; }
    /** Order-sensitive hash of every NPC's state (determinism tests, desync checks). */
    uint64_t stateHash() const;

    /** Utility AI of the daily schedule (no perception): the activity a role chooses at `hour`. */
    static NpcActivity scheduleActivity(NpcRole role, float shift, float hour, const NpcNeeds& needs, NpcActivity current, uint32_t noise);

    // tuning (AI LOD by distance to the nearest player)
    float nearRadius = 40, midRadius = 100;
    int maxPathsPerTick = 24;
    /** Player bubble: keeps `bubbleTarget` outdoor NPCs within `bubbleRadius` of every player by relocating
     * far-away NPCs to nav nodes just outside the near tier (0 = off). */
    int bubbleTarget = 0;
    int bubbleNearTarget = 0;  // inner ring (NPC_BUBBLE_NEAR_RING) share of the target; 0 = none
    float bubbleRadius = NPC_BUBBLE_RADIUS;

private:
    struct Observer {
        int id;
        mm::Vec2 pos, vel;
        float yaw;
        bool alive;
        float girth = 0;
    };
    struct Noise {
        mm::Vec2 pos;   // where the trouble is
        float age;
        mm::Vec2 from;  // where the sound comes from (combat: the same; a cry for help: the fleeing civilian)
    };
    struct Repair {
        RepairSite site;
        int worker = 0, gaveUp = 0, scolds = 0;
        float worked = 0, waits = 0;
    };
    struct Labour {
        LabourPost post;
        std::array<int, TOILERS_PER_POST> toilers{};
        float waits = 0;
    };
    const Labour* labourOf(const Npc& n) const;
    mm::Vec2 toilStand(const Npc& n) const;
    void releaseToilers(const Labour& labour);
    void assignToilers(float dt, float hour);
    void tendToilers(float dt);
    Repair* repairOf(const Npc& n);
    bool canRepair(const Npc& n) const;
    Npc* fetchRepairer(mm::Vec2 site);
    void assignRepairs(float dt, float hour);
    void tendRepairs(float dt);
    mm::Vec2 repairStand(const Npc& n, const RepairSite& site) const;
    void perceive(Npc& n);
    void think(Npc& n, float hour);
    void decide(Npc& n, float hour);
    void setActivity(Npc& n, NpcActivity a, float hour);
    void chooseDestination(Npc& n, float hour);
    void arrive(Npc& n, float hour);
    void move(size_t i, float dt);
    void emitBark(Npc& n, NpcTrigger t, int other, float hour);
    void syncGuard(Npc& n, WorldSim& world, float dt);
    void fall(Npc& n, WorldSim& world);
    void strikeDown(WorldSim& world);
    void tendFallen(Npc& n, float dt);
    void muster(float dt);
    bool draft(Npc& n);
    bool marchToFront(Npc& n, float hour);
    float nearestPlayer(mm::Vec2 at) const;
    int randomPoi(const Npc& n, CityNav::PoiKind kind, uint32_t salt, float maxDist = 1e9f) const;
    mm::Vec2 standPoint(const Npc& n, int poi, float& yaw) const;
    uint32_t roll(const Npc& n, uint32_t salt) const;
    bool inside(NpcActivity a, NpcRole r) const;
    mm::Vec2 plazaPoint(uint32_t h) const;  // a free point on the market square
    /** `goal` if an NPC can stand there, else the first free point on the way to `anchor` (a nav node). */
    mm::Vec2 clearGoal(mm::Vec2 goal, mm::Vec2 anchor) const;
    /** No building or wall within the walking margin on the first `maxLen` metres from a towards b. */
    bool clearLine(mm::Vec2 a, mm::Vec2 b, float maxLen) const;
    void recycleAroundPlayers(float dt, float hour);
    bool recyclable(const Npc& n) const;
    bool movedOut(const Npc& n) const;
    void emptyStreets();
    void tendUnattendedLamps(float hour);
    void goIndoorsUnseen(Npc& n);
    void freeTrapped();
    bool unseen(mm::Vec2 at) const;
    int nodeAround(const Npc& n, mm::Vec2 centre, float nearest, float farthest, uint32_t salt);
    bool bubbleSpot(const Npc& n, const Observer& p, bool preferInner, mm::Vec2& out) const;
    void releaseSeat(Npc& n);
    void releaseIndoorSpot(Npc& n);
    bool closed(int building) const;
    int claimIndoorSpot(int building, int npcId, uint32_t h, int preferFloor = -1);
    void enterBuilding(Npc& n, int building, int spotIdx, bool teleport);
    void leaveBuilding(Npc& n);
    void buildIndoorPath(Npc& n, int spotIdx);

    NavGraph nav_;
    uint32_t seed_;
    NpcWorld world_;
    std::vector<Npc> npcs_;
    std::vector<NpcBark> barks_;
    std::vector<Observer> players_, hostiles_, overseers_;
    std::vector<Noise> noise_;
    std::vector<uint8_t> lampLit_;
    std::vector<std::array<int, 2>> seats_;
    std::vector<std::vector<int>> indoorOccupants_;
    std::vector<int> lampTour_;              // LampPost POIs in walking order
    std::vector<int> plazaNodes_;
    mm::Vec2 plazaLo_{1e9f, 1e9f}, plazaHi_{-1e9f, -1e9f};
    std::vector<mm::Vec2> positions_;        // snapshot for the spatial hash
    std::vector<mm::Vec2> velocities_;
    std::vector<int> scratchDue_, scratchNodes_, scratchGoals_;
    SpatialHash hash_;
    std::vector<mm::Collider> movingObstacles_;
    TownMood mood_;
    std::vector<Repair> repairs_;
    std::vector<int> repaired_;
    float repairClock_ = 0;
    std::vector<Labour> labour_;
    float labourClock_ = 0;
    std::vector<int> closed_;
    void pushOutOfMovingObstacles(Npc& n) const;
    std::vector<std::vector<mm::Collider>> statics_;  // per NPC, near tier only (refreshed serially)
    std::vector<mm::Vec2> staticsAt_;
    RuleMind rules_;
    NpcMind* mind_ = &rules_;
    NpcProfile profile_;
    uint64_t tick_ = 0;
    float bubbleClock_ = 0, musterClock_ = 0;
    int casualties_ = 0;
    size_t bubbleInner_ = 0;  // nodes of scratchNodes_ within the inner ring plus its spawn slack
    float hour_ = 12;
    int nextId_ = 1;
};

}  // namespace game
