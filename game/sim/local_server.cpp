#include "game/sim/local_server.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>

#include "engine/core/math.hpp"
#include "engine/gfx/color.hpp"
#include "game/content/art.hpp"
#include "game/content/names.hpp"

namespace game {
using namespace mm;

namespace {
constexpr double SNAPSHOT_INTERVAL = 0.1;  // 10 Hz
constexpr int AOI = 48;                    // interest-management radius (tiles)
constexpr int DIRS[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
int sign(int v) { return (v > 0) - (v < 0); }
}  // namespace

// ------------------------------------------------------------------ LocalClient

void LocalClient::send(ClientMessage m) {
    lastOut_ = std::max(lastOut_, server_.time() + server_.latency());
    toServer_.push_back({lastOut_, std::move(m)});
}

void LocalClient::deliver(ServerMessage m) {
    lastIn_ = std::max(lastIn_, server_.time() + server_.latency());
    toClient_.push_back({lastIn_, std::move(m)});
}

std::vector<ServerMessage> LocalClient::poll() {
    std::vector<ServerMessage> out;
    while (!toClient_.empty() && toClient_.front().at <= server_.time()) {
        out.push_back(std::move(toClient_.front().msg));
        toClient_.pop_front();
    }
    return out;
}

int LocalClient::pingMs() const { return int(std::lround(server_.baseLatency * 2000)); }

// ------------------------------------------------------------------ LocalServer

LocalServer::LocalServer(uint32_t seed, ServerOptions opts) : seed_(seed), rng_(seed ^ 0x5e4e4u) {
    T = registerTiles(registry_);
    world_ = std::make_unique<World>(registry_, std::make_unique<OverworldGenerator>(seed, T));
    world_->trackExploration = false;
    spawn_ = findSpawn(*world_, 0, 0);

    for (int i = 0; i < opts.bots; ++i) {
        const TilePos p = randomFloor(spawn_.x, spawn_.y, 14, false);
        const int v = rng_.intRange(0, ADVENTURER_VARIANTS - 1);
        Entity& e = addEntity(EntityKind::Player, "adventurer" + std::to_string(v), randomName(rng_), p.x, p.y, 20, 0xffffffffu);
        e.chatIn = rng_.range(5, 40);
    }
    for (int i = 0; i < opts.monsters; ++i) spawnMonster();
}

double LocalServer::latency() { return baseLatency + rng_.next() * 0.03; }

LocalClient& LocalServer::connect() {
    clients_.push_back(std::make_unique<LocalClient>(*this));
    return *clients_.back();
}

LocalServer::Entity& LocalServer::addEntity(EntityKind kind, std::string sprite, std::string name, int x, int y, int hp, uint32_t tint) {
    const int id = nextId_++;
    Entity e{id, kind, std::move(sprite), std::move(name), x, y, x, y};
    e.hp = e.maxHp = hp;
    e.tint = tint;
    e.homeX = x;
    e.homeY = y;
    return entities_.emplace(id, std::move(e)).first->second;
}

TilePos LocalServer::randomFloor(int cx, int cy, int r, bool allowCave) {
    for (int i = 0; i < 200; ++i) {
        const int x = cx + rng_.intRange(-r, r), y = cy + rng_.intRange(-r, r);
        if (world_->isSolid(x, y)) continue;
        if (world_->roofAt(x, y) > 0 && !allowCave) continue;
        return {x, y};
    }
    return spawn_;
}

void LocalServer::spawnMonster() {
    std::vector<const Entity*> anchors;
    for (const auto& [id, e] : entities_)
        if (e.kind == EntityKind::Player) anchors.push_back(&e);
    const Entity* a = anchors.empty() ? nullptr : anchors[size_t(rng_.next() * double(anchors.size()))];
    const TilePos p = randomFloor(a ? a->tx : spawn_.x, a ? a->ty : spawn_.y, 40, true);
    if (world_->roofAt(p.x, p.y) > 0) {
        if (rng_.chance(0.5)) addEntity(EntityKind::Monster, "bat", "Höhlenfledermaus", p.x, p.y, 6, 0xffffffffu).stepTime = 0.2;
        else addEntity(EntityKind::Monster, "skeleton", "Skelett", p.x, p.y, 16, 0xffffffffu).stepTime = 0.45;
    } else {
        static const double hues[] = {0.33, 0.36, 0.55, 0.0, 0.8};
        addEntity(EntityKind::Monster, "slime", "Schleim", p.x, p.y, 10, hexToPacked(hsl(rng_.pick(hues), 0.65, 0.55))).stepTime = 0.5;
    }
}

void LocalServer::broadcast(const ServerMessage& m) {
    for (auto& c : clients_) c->deliver(m);
}

void LocalServer::posOf(const Entity& e, double& x, double& y) const {
    const double k = std::min(1.0, e.t / e.dur);
    x = e.fromX + (e.tx - e.fromX) * k;
    y = e.fromY + (e.ty - e.fromY) * k;
}

void LocalServer::handle(LocalClient& client, const ClientMessage& m) {
    auto meIt = entities_.find(client.playerId);
    Entity* me = meIt == entities_.end() ? nullptr : &meIt->second;
    std::visit(overloaded{
                   [&](const msg::Hello& h) {
                       Entity& e = addEntity(EntityKind::Player, "hero", h.name.empty() ? "Held" : h.name.substr(0, 16), spawn_.x,
                                             spawn_.y, 30, 0xffffffffu);
                       e.client = &client;
                       client.playerId = e.id;
                       client.deliver(msg::Welcome{e.id, seed_, spawn_.x, spawn_.y, time_, {}});
                       std::vector<TileDiff> diffs;
                       for (const TileChange& c : world_->allChanges()) diffs.push_back({c.x, c.y, c.tile});
                       if (!diffs.empty()) client.deliver(msg::Tiles{std::move(diffs)});
                   },
                   [&](const msg::Move& mv) {
                       // a real server also validates speed here
                       if (!me || std::abs(mv.x - me->tx) + std::abs(mv.y - me->ty) > 2 || world_->isSolid(mv.x, mv.y)) return;
                       me->fromX = me->tx;
                       me->fromY = me->ty;
                       me->tx = mv.x;
                       me->ty = mv.y;
                       me->t = 0;
                       me->dur = 0.13;
                       me->facing = mv.facing;
                   },
                   [&](const msg::SetTile& st) {
                       if (!me || std::abs(st.x - me->tx) > 2 || std::abs(st.y - me->ty) > 2) return;
                       if (st.tile >= registry_.size()) return;
                       if (world_->setTile(st.x, st.y, st.tile)) broadcast(msg::Tiles{{TileDiff{st.x, st.y, st.tile}}});
                   },
                   [&](const msg::Attack& at) {
                       auto it = entities_.find(at.targetId);
                       if (!me || it == entities_.end() || it->second.kind != EntityKind::Monster) return;
                       double px, py;
                       posOf(it->second, px, py);
                       if (std::max(std::abs(px - me->tx), std::abs(py - me->ty)) > 1.6) return;
                       damage(it->second, *me, rng_.intRange(3, 7));
                   },
                   [&](const msg::Say& s) {
                       if (me) broadcast(msg::Chat{me->id, me->name, s.text.substr(0, 120)});
                   },
               },
               m);
}

void LocalServer::damage(Entity& target, Entity& source, int amount) {
    target.hp -= amount;
    const bool killed = target.hp <= 0;
    broadcast(msg::Hit{target.id, source.id, amount, killed});
    if (!killed) return;
    if (target.kind == EntityKind::Monster) {
        respawns_.push_back(time_ + rng_.range(6, 14));
        entities_.erase(target.id);  // `target` is dangling after this line
    } else {
        target.hp = target.maxHp;
        if (target.client) {
            target.fromX = target.tx = spawn_.x;
            target.fromY = target.ty = spawn_.y;
            target.client->deliver(msg::Respawn{spawn_.x, spawn_.y});
        }
    }
}

bool LocalServer::tryStep(Entity& e, int dx, int dy) {
    const int nx = e.tx + dx, ny = e.ty + dy;
    if (world_->isSolid(nx, ny)) return false;
    e.fromX = e.tx;
    e.fromY = e.ty;
    e.tx = nx;
    e.ty = ny;
    e.t = 0;
    e.dur = e.stepTime;
    if (dx != 0) e.facing = dx;
    return true;
}

void LocalServer::think(Entity& e, double dt) {
    e.t += dt;
    e.cooldown -= dt;
    if (e.client) {
        if (e.hp < e.maxHp && tick_ % 60 == 0) e.hp++;
        return;
    }
    if (e.kind == EntityKind::Player) {
        e.chatIn -= dt;
        if (e.chatIn <= 0) {
            e.chatIn = rng_.range(20, 60);
            broadcast(msg::Chat{e.id, e.name, rng_.pick(chatLines())});
        }
    }
    if (e.t < e.dur) return;
    if (e.wait > 0) {
        e.wait -= dt;
        return;
    }

    if (e.kind == EntityKind::Monster) {  // chase the nearest real player within 7 tiles
        Entity* best = nullptr;
        int bestD = 7;
        for (auto& [id, o] : entities_) {
            if (!o.client) continue;
            const int d = std::max(std::abs(o.tx - e.tx), std::abs(o.ty - e.ty));
            if (d < bestD) {
                bestD = d;
                best = &o;
            }
        }
        if (best) {
            const int dx = best->tx - e.tx, dy = best->ty - e.ty;
            if (std::abs(dx) + std::abs(dy) <= 1) {
                if (e.cooldown <= 0) {
                    e.cooldown = 1.3;
                    if (dx != 0) e.facing = sign(dx);
                    damage(*best, e, rng_.intRange(1, e.sprite == "skeleton" ? 4 : 2));
                }
                return;
            }
            const bool horiz = std::abs(dx) > std::abs(dy);
            if (horiz ? tryStep(e, sign(dx), 0) || (dy && tryStep(e, 0, sign(dy)))
                      : tryStep(e, 0, sign(dy)) || (dx && tryStep(e, sign(dx), 0)))
                return;
        }
    }

    // wander with direction persistence, pulled back towards home
    const int homeD = std::abs(e.tx - e.homeX) + std::abs(e.ty - e.homeY);
    if (homeD > 26 && rng_.chance(0.5)) {
        e.dirX = sign(e.homeX - e.tx);
        e.dirY = e.dirX == 0 ? sign(e.homeY - e.ty) : 0;
    } else if (rng_.chance(e.sprite == "bat" ? 0.5 : 0.22)) {
        const auto& d = DIRS[rng_.intRange(0, 3)];
        e.dirX = d[0];
        e.dirY = d[1];
    }
    if (!tryStep(e, e.dirX, e.dirY)) {
        const auto& d = DIRS[rng_.intRange(0, 3)];
        e.dirX = d[0];
        e.dirY = d[1];
        e.wait = rng_.range(0.1, 0.4);
    } else if (rng_.chance(e.kind == EntityKind::Player ? 0.08 : 0.15)) {
        e.wait = rng_.range(0.5, 2.5);
    }
}

EntityState LocalServer::state(const Entity& e) const {
    EntityState s;
    s.id = e.id;
    s.kind = e.kind;
    s.sprite = e.sprite;
    s.name = e.name;
    posOf(e, s.x, s.y);
    s.hp = std::max(0, e.hp);
    s.maxHp = e.maxHp;
    s.tint = e.tint;
    s.facing = e.facing;
    return s;
}

void LocalServer::update(double dt) {
    time_ += dt;
    ++tick_;
    for (auto& c : clients_)
        while (!c->toServer_.empty() && c->toServer_.front().at <= time_) {
            const ClientMessage m = std::move(c->toServer_.front().msg);
            c->toServer_.pop_front();
            handle(*c, m);
        }
    // think() may delete entities (killed monsters) -> iterate over a copy of the ids
    std::vector<int> ids;
    ids.reserve(entities_.size());
    for (const auto& [id, e] : entities_) ids.push_back(id);
    for (int id : ids)
        if (auto it = entities_.find(id); it != entities_.end()) think(it->second, dt);

    for (size_t i = respawns_.size(); i-- > 0;)
        if (respawns_[i] <= time_) {
            respawns_.erase(respawns_.begin() + ptrdiff_t(i));
            spawnMonster();
        }

    snapAcc_ += dt;
    if (snapAcc_ >= SNAPSHOT_INTERVAL) {
        snapAcc_ -= SNAPSHOT_INTERVAL;
        for (auto& c : clients_) {
            auto me = entities_.find(c->playerId);
            if (me == entities_.end()) continue;
            Snapshot snap{tick_, time_, {}};
            for (const auto& [id, e] : entities_)
                if (std::abs(e.tx - me->second.tx) <= AOI && std::abs(e.ty - me->second.ty) <= AOI) snap.entities.push_back(state(e));
            c->deliver(msg::SnapshotMsg{std::move(snap)});
        }
    }
}

}  // namespace game
