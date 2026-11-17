#pragma once
// Headless stuck diagnostic (no GPU, deterministic): runs the steam city's townsfolk and the hostiles of
// the open world and the Undercity for a few simulated minutes and reports every actor that wants to move
// but has stayed within a metre of one spot for longer than a threshold, with its position and a reason.
// Used by the regression test (tests/test_npc.cpp) and the mm_stuckprobe tool.
#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "engine/core/vecmath.hpp"

namespace mm {
class JobSystem;
}

namespace game {

enum class StuckReason : uint8_t {
    GoalBlocked,  // the destination lies in a building, the wall or a sealed yard
    NoPath,       // no route over the walkable network
    Oscillating,  // walks back and forth without getting anywhere
    Building,     // pressed against a building or the city wall
    Prop,         // pressed against a round obstacle (lamp, stall, bench, column)
    Crowd,        // other people in the way
    Slope,        // terrain too steep or water ahead (hostiles)
    Unknown,
    Count
};
const char* stuckReasonName(StuckReason r);

enum class StuckScenario : uint8_t {
    TownDay,       // 260 townsfolk at 9:30, the player tours the district
    TownDusk,      // the same at dusk: lamplighters, people going home
    TownFight,     // a hostile on the market square: fleeing crowds, guards engaging
    WallChase,     // open-world hostiles chase the player who stands behind the city wall
    DungeonLeash,  // an Undercity pack is pulled and the player runs back to the entrance
    Count
};
const char* stuckScenarioName(StuckScenario s);

struct StuckCase {
    bool npc = true;         // townsfolk (else a hostile in WorldSim)
    int id = 0;              // Npc::id or Actor::id
    std::string what;        // role / activity or enemy name / AI state
    mm::Vec2 pos, goal;      // where it is stuck, where it wants to go
    float seconds = 0;       // how long it stayed stuck (episode length)
    StuckReason reason = StuckReason::Unknown;
    int lod = 0;             // NPC AI LOD tier when it got stuck
};

struct StuckReport {
    int watched = 0;                         // actors observed (NPCs + hostiles)
    int npcEpisodes = 0, hostileEpisodes = 0;  // stuck episodes (an actor can have several)
    int npcActors = 0, hostileActors = 0;      // distinct actors that got stuck at least once
    float npcSeconds = 0, hostileSeconds = 0;  // total time spent stuck
    std::array<int, size_t(StuckReason::Count)> byReason{};
    std::vector<StuckCase> cases;            // one per episode
    std::array<int, 6> unstickStages{};      // NPC unstick escalations by stage (Npc::unstick 1..5)
    int ticks = 0;
    double msPerTick = 0;                    // NPC update cost (informational only, never feeds the sim)
};

struct StuckProbeConfig {
    StuckScenario scenario = StuckScenario::TownDay;
    uint32_t seed = 1337;   // world seed (as --seed)
    int npcs = 260;         // as the client's default
    float seconds = 180;    // simulated time
    float dt = 1.0f / 30;   // tick
    float threshold = 8;    // seconds without leaving a 1 m circle while wanting to move
    int trace = 0;          // > 0: print this NPC's state once a second (stdout)
};

StuckReport runStuckProbe(const StuckProbeConfig& cfg, mm::JobSystem* jobs = nullptr);

}  // namespace game
