#include "engine/net/interpolation.hpp"
#include "game/sim/local_server.hpp"
#include "tests/test.hpp"

using namespace mm;

namespace {
EntityState ent(int id, double x, double y) {
    EntityState e;
    e.id = id;
    e.x = x;
    e.y = y;
    e.name = "a";
    e.hp = e.maxHp = 10;
    return e;
}
Snapshot snap(double t, std::vector<EntityState> es) { return {uint32_t(t * 10), t, std::move(es)}; }
}  // namespace

TEST("Interpolation zwischen den umgebenden Snapshots") {
    SnapshotInterpolator it(0.1);
    it.push(snap(1.0, {ent(1, 0, 0)}), 1.0);
    it.push(snap(1.1, {ent(1, 10, 0)}), 1.1);
    std::unordered_map<int, InterpolatedEntity> out;
    it.sample(1.15, out);  // render time 1.05 = halfway
    CHECK_NEAR(out.at(1).x, 5, 1e-6);
    CHECK(out.at(1).moving);
}

TEST("Interpolation haelt neuesten Zustand und ignoriert veraltete Pakete") {
    SnapshotInterpolator it(0.1);
    it.push(snap(1.0, {ent(1, 0, 0)}), 1.0);
    it.push(snap(1.1, {ent(1, 4, 0)}), 1.1);
    it.push(snap(1.05, {ent(1, 99, 0)}), 1.12);
    std::unordered_map<int, InterpolatedEntity> out;
    it.sample(5, out);
    CHECK_EQ(out.at(1).x, 4.0);
}

TEST("Interpolation: neue Entities erscheinen, verschwundene entfallen") {
    SnapshotInterpolator it(0);
    it.push(snap(1, {ent(1, 0, 0), ent(2, 0, 0)}), 1);
    it.push(snap(2, {ent(1, 1, 0), ent(3, 5, 5)}), 1);
    std::unordered_map<int, InterpolatedEntity> out;
    it.sample(1.5, out);
    CHECK_EQ(out.size(), size_t(2));
    CHECK(out.count(1) && out.count(3));
}

TEST("Server: Welcome, Snapshots und Tile-Sync zwischen zwei Clients") {
    game::LocalServer server(1337, {3, 4});
    auto& a = server.connect();
    auto& b = server.connect();
    a.send(msg::Hello{"Alice"});
    b.send(msg::Hello{"Bob"});
    bool welcomeFirst = false, first = true;
    int snapshots = 0;
    for (int i = 0; i < 60; ++i) {
        server.update(1.0 / 60);
        for (auto& m : a.poll()) {
            if (first) welcomeFirst = std::holds_alternative<msg::Welcome>(m);
            first = false;
            if (auto* s = std::get_if<msg::SnapshotMsg>(&m)) {
                ++snapshots;
                bool seesBob = false;
                for (auto& e : s->snapshot.entities) seesBob |= e.name == "Bob";
                CHECK(seesBob);
            }
        }
        b.poll();
    }
    CHECK(welcomeFirst);
    CHECK(snapshots >= 8);

    const auto sp = server.spawn();
    a.send(msg::SetTile{sp.x + 1, sp.y, server.tiles().TORCH});
    bool synced = false;
    for (int i = 0; i < 30; ++i) {
        server.update(1.0 / 60);
        for (auto& m : b.poll())
            if (auto* t = std::get_if<msg::Tiles>(&m)) synced |= t->tiles[0].tile == server.tiles().TORCH;
    }
    CHECK(synced);
    CHECK_EQ(int(server.world().getTile(sp.x + 1, sp.y)), int(server.tiles().TORCH));
}

TEST("Server lehnt unplausible Bewegungen ab") {
    game::LocalServer server(1337, {0, 0});
    auto& a = server.connect();
    a.send(msg::Hello{"Eve"});
    for (int i = 0; i < 10; ++i) server.update(0.05);
    a.send(msg::Move{server.spawn().x + 50, server.spawn().y, 1});
    double x = -1;
    for (int i = 0; i < 10; ++i) {
        server.update(0.05);
        for (auto& m : a.poll())
            if (auto* s = std::get_if<msg::SnapshotMsg>(&m))
                for (auto& e : s->snapshot.entities)
                    if (e.name == "Eve") x = e.x;
    }
    CHECK_EQ(x, double(server.spawn().x));
}

TEST("Server lehnt Angriffe auf entfernte Monster ab") {
    game::LocalServer server(1337, {0, 1});
    auto& a = server.connect();
    a.send(msg::Hello{"Kim"});
    for (int i = 0; i < 10; ++i) server.update(0.05);
    const auto sp = server.spawn();
    int monsterId = -1;
    double dist = 0;
    for (auto& m : a.poll())
        if (auto* s = std::get_if<msg::SnapshotMsg>(&m))
            for (auto& e : s->snapshot.entities)
                if (e.kind == EntityKind::Monster) {
                    monsterId = e.id;
                    dist = std::max(std::abs(e.x - sp.x), std::abs(e.y - sp.y));
                }
    if (monsterId < 0 || dist < 3) return;  // monster outside the AOI or too close for this check
    a.send(msg::Attack{monsterId});
    bool hit = false;
    for (int i = 0; i < 10; ++i) {
        server.update(0.05);
        for (auto& m : a.poll())
            if (auto* h = std::get_if<msg::Hit>(&m)) hit |= h->targetId == monsterId;
    }
    CHECK(!hit);
}
