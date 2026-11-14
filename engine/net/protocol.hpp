#pragma once
#include <cstdint>
#include <string>
#include <variant>
#include <vector>

namespace mm {

/**
 * Wire protocol between client and authoritative server. The world itself is never sent:
 * both sides generate it from the seed; only tile diffs and entity states travel.
 */
enum class EntityKind : uint8_t { Player, Monster };

struct EntityState {
    int id = 0;
    EntityKind kind = EntityKind::Player;
    std::string sprite;  // atlas sprite name
    double x = 0, y = 0; // tiles (fractional while moving)
    std::string name;
    int hp = 0, maxHp = 0;
    uint32_t tint = 0xffffffff;  // packed RGBA
    int facing = 1;              // -1 left, 1 right
};

struct Snapshot {
    uint32_t tick = 0;
    double time = 0;  // server seconds
    std::vector<EntityState> entities;
};

struct TileDiff {
    int x, y;
    uint8_t tile;
};

namespace msg {
// server -> client
struct Welcome { int playerId; uint32_t seed; int spawnX, spawnY; double time; std::vector<TileDiff> tiles; };
struct SnapshotMsg { Snapshot snapshot; };
struct Tiles { std::vector<TileDiff> tiles; };
struct Hit { int targetId, sourceId, amount; bool killed; };
struct Chat { int fromId; std::string name, text; };
struct Respawn { int x, y; };
// client -> server
struct Hello { std::string name; };
struct Move { int x, y, facing; };
struct SetTile { int x, y; uint8_t tile; };
struct Attack { int targetId; };
struct Say { std::string text; };
}  // namespace msg

using ServerMessage = std::variant<msg::Welcome, msg::SnapshotMsg, msg::Tiles, msg::Hit, msg::Chat, msg::Respawn>;
using ClientMessage = std::variant<msg::Hello, msg::Move, msg::SetTile, msg::Attack, msg::Say>;

/** Transport abstraction: a socket implementation can replace the in-process one. */
class Connection {
public:
    virtual ~Connection() = default;
    virtual void send(ClientMessage m) = 0;
    /** Returns and clears all messages received so far. */
    virtual std::vector<ServerMessage> poll() = 0;
};

template <class... Ts>
struct overloaded : Ts... {
    using Ts::operator()...;
};
template <class... Ts>
overloaded(Ts...) -> overloaded<Ts...>;

}  // namespace mm
