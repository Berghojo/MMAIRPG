#pragma once
#include <cstdint>
#include <deque>
#include <optional>
#include <vector>

#include "engine/core/rng.hpp"
#include "game/sim/district_world.hpp"
#include "game/sim/world_sim.hpp"

namespace game {

constexpr float NET_TICK = 1.0f / 60.0f;
constexpr float RELEVANT_METRES = 140.0f;

/** One tick of the local player's intent. It carries buttons and directions only: where an ability leads, whom it hits
 *  and whether it is allowed is decided on the server. */
struct CommandPacket {
    uint32_t seq = 0;
    PlayerInput input;
    std::vector<EvolutionRequest> evolution;  // wishes to invest or reset; the server checks points, order and price
    std::vector<EquipmentRequest> equipment;  // wishes about legendary gear; the server checks owner, class, level and price
};

/** What a client learns about another body. */
struct RemoteBody {
    int id = 0;
    CharacterState anim;
    float hp = 0, maxHp = 1;
};

struct DistrictBrief {
    MapId map = MapId::Innenstadt;
    DistrictPhase phase = DistrictPhase::Normal;
    float progress = 0, duration = 1;
    int cycle = 1;
    EncounterOutcome outcome = EncounterOutcome::None;
};

struct DistrictNews {
    MapId map = MapId::Innenstadt;
    DistrictStatus here;
    std::vector<DistrictBrief> others;
    ColossalFight fight;
};

struct CombatSnapshot {
    uint32_t tick = 0;
    uint32_t ack = 0;  // last command of the receiving player that is part of this state
    Actor self;
    std::vector<RemoteBody> others;
    std::vector<AbilityZone> zones;
    std::vector<CombatEvent> events;  // since the previous snapshot
    EvolutionProgress evolution;
    int level = 1, coins = 0;
    std::vector<EvolutionAnswer> answers;  // to the evolution requests since the previous snapshot
    uint64_t abilityFingerprint = 0;       // the server's ability library
    EquipmentState equipment;
    std::vector<EquipmentAnswer> equipmentAnswers;
    uint64_t legendaryFingerprint = 0;
    std::vector<Telegraph> telegraphs;
    std::vector<WorldEvent> worldEvents;
    std::optional<DistrictNews> district;
};

/** Repairs what a client may not send: impossible lengths, broken numbers, unknown slots. */
PlayerInput sanitizedInput(const PlayerInput& input);

/** Authoritative side: consumes one command per tick for the player in seat 0 and owns every outcome. */
class CombatServer {
public:
    explicit CombatServer(WorldSim& sim) : sim_(sim) {}
    void receive(const std::vector<CommandPacket>& commands);
    void tick();
    CombatSnapshot snapshot();
    uint32_t ack() const { return ack_; }
    int refused() const { return refused_; }

private:
    static constexpr size_t LONGEST_QUEUE = 6;
    static constexpr uint32_t DISTRICT_TICKS = 12, BRIEF_TICKS = 60;
    std::optional<DistrictNews> districtNews();
    WorldSim& sim_;
    std::deque<CommandPacket> queue_;
    std::vector<CombatEvent> events_;
    std::vector<EvolutionAnswer> answers_;
    std::vector<EquipmentAnswer> equipmentAnswers_;
    PlayerInput held_;
    uint32_t ack_ = 0, tick_ = 0;
    std::optional<uint32_t> newsAt_, briefAt_;
    int refused_ = 0;
};

/** Client side: moves the own figure at once, takes the server's word when it arrives and hides the difference. */
class CombatClient {
public:
    explicit CombatClient(WorldSim& sim, DistrictWorld* world = nullptr) : sim_(sim), world_(world) {}
    /** Predicts one tick and returns the commands to send (the unacknowledged tail, so that a lost packet does no harm). */
    std::vector<CommandPacket> step(const PlayerInput& input);
    /** Goes out with the next command. Nothing changes here until the server's snapshot says so. */
    void request(const EvolutionRequest& wish) { wishes_.push_back(wish); }
    void request(const EquipmentRequest& wish) { gearWishes_.push_back(wish); }
    /** False once a server with other ability files answered: its composed abilities would differ from ours. */
    bool sameAbilities() const { return sameAbilities_; }
    const std::vector<EvolutionAnswer>& answers() const { return answers_; }
    const std::vector<EquipmentAnswer>& equipmentAnswers() const { return equipmentAnswers_; }
    void receive(const CombatSnapshot& snapshot);
    /** Where the own figure is drawn: the prediction plus a correction that fades out. */
    mm::Vec3 shownPosition();
    /** Other bodies, INTERPOLATION_TICKS behind the newest snapshot. */
    std::vector<RemoteBody> shownBodies() const;
    /** Events of the newest predicted tick (own swing, markers): replayed ticks never repeat them. */
    const std::vector<CombatEvent>& predictedEvents() const { return predicted_; }
    size_t pending() const { return pending_.size(); }
    float lastCorrection() const { return lastCorrection_; }

    static constexpr float INTERPOLATION_TICKS = 6.0f;

private:
    static constexpr size_t RESENT_COMMANDS = 12;
    static constexpr size_t KEPT_SNAPSHOTS = 32;
    static constexpr float TELEPORT_DISTANCE = 8.0f;
    void followDistricts(const DistrictNews& news);
    WorldSim& sim_;
    DistrictWorld* world_ = nullptr;
    std::deque<CommandPacket> pending_;
    std::deque<CombatSnapshot> history_;
    std::vector<CombatEvent> predicted_;
    std::vector<EvolutionRequest> wishes_;
    std::vector<EvolutionAnswer> answers_;
    std::vector<EquipmentRequest> gearWishes_;
    std::vector<EquipmentAnswer> equipmentAnswers_;
    bool sameAbilities_ = true;
    mm::Vec3 offset_;
    float clock_ = 0;
    uint32_t seq_ = 0, newest_ = 0;
    float lastCorrection_ = 0;
};

struct LinkQuality {
    float latency = 0.05f, jitter = 0, loss = 0;  // seconds one way, seconds, share of packets
};

/** Deterministic stand-in for a network connection. */
template <class Packet>
class SimulatedLink {
public:
    SimulatedLink(LinkQuality quality, uint32_t seed) : quality_(quality), rng_(seed) {}
    void send(float now, Packet packet) {
        const bool lost = rng_.chance(quality_.loss);
        const float delay = quality_.latency + quality_.jitter * float(rng_.next());
        if (!lost) inFlight_.push_back({now + delay, std::move(packet)});
    }
    std::vector<Packet> receive(float now) {
        std::vector<Packet> arrived;
        for (size_t i = 0; i < inFlight_.size();) {
            if (inFlight_[i].at > now) {
                ++i;
                continue;
            }
            arrived.push_back(std::move(inFlight_[i].packet));
            inFlight_.erase(inFlight_.begin() + std::ptrdiff_t(i));
        }
        return arrived;
    }

private:
    struct Flight {
        float at;
        Packet packet;
    };
    LinkQuality quality_;
    mm::Rng rng_;
    std::vector<Flight> inFlight_;
};

}  // namespace game
