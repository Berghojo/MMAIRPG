#pragma once
#include <deque>
#include <map>
#include <memory>
#include <vector>

#include "engine/core/rng.hpp"
#include "engine/net/protocol.hpp"
#include "engine/world/world.hpp"
#include "game/content/tiles.hpp"
#include "game/content/worldgen.hpp"

namespace game {

class LocalServer;

/** In-process stand-in for a socket connection, with simulated latency and in-order delivery. */
class LocalClient : public mm::Connection {
public:
    explicit LocalClient(LocalServer& server) : server_(server) {}
    void send(mm::ClientMessage m) override;
    std::vector<mm::ServerMessage> poll() override;
    void deliver(mm::ServerMessage m);
    int pingMs() const;

    int playerId = -1;

private:
    friend class LocalServer;
    template <typename T>
    struct Queued {
        double at;
        T msg;
    };
    LocalServer& server_;
    std::deque<Queued<mm::ServerMessage>> toClient_;
    std::deque<Queued<mm::ClientMessage>> toServer_;
    double lastIn_ = 0, lastOut_ = 0;
};

struct ServerOptions {
    int bots = 14;
    int monsters = 30;
};

/**
 * Authoritative game server simulation (runs in-process for the demo). It owns its own
 * World generated from the same seed - only diffs and entity states are sent to clients.
 */
class LocalServer {
public:
    explicit LocalServer(uint32_t seed, ServerOptions opts = {});

    LocalClient& connect();
    void update(double dt);

    double latency();
    double time() const { return time_; }
    double baseLatency = 0.045;
    mm::World& world() { return *world_; }
    const TileIds& tiles() const { return T; }
    TilePos spawn() const { return spawn_; }
    uint32_t seed() const { return seed_; }

private:
    struct Entity {
        int id;
        mm::EntityKind kind;
        std::string sprite, name;
        int fromX, fromY, tx, ty;
        double t = 1, dur = 1;
        int hp, maxHp;
        uint32_t tint;
        int facing = 1;
        int homeX, homeY;
        int dirX = 1, dirY = 0;
        double wait = 0, cooldown = 0, chatIn = 1e9, stepTime = 0.3;
        LocalClient* client = nullptr;
    };

    Entity& addEntity(mm::EntityKind kind, std::string sprite, std::string name, int x, int y, int hp, uint32_t tint);
    TilePos randomFloor(int cx, int cy, int r, bool allowCave);
    void spawnMonster();
    void broadcast(const mm::ServerMessage& m);
    void handle(LocalClient& client, const mm::ClientMessage& m);
    void damage(Entity& target, Entity& source, int amount);
    void think(Entity& e, double dt);
    bool tryStep(Entity& e, int dx, int dy);
    mm::EntityState state(const Entity& e) const;
    void posOf(const Entity& e, double& x, double& y) const;

    uint32_t seed_;
    mm::TileRegistry registry_;
    TileIds T;
    std::unique_ptr<mm::World> world_;
    mm::Rng rng_;
    TilePos spawn_{};
    double time_ = 0, snapAcc_ = 0;
    uint32_t tick_ = 0;
    int nextId_ = 1;
    std::map<int, Entity> entities_;  // ordered -> deterministic simulation
    std::vector<std::unique_ptr<LocalClient>> clients_;
    std::vector<double> respawns_;
};

}  // namespace game
