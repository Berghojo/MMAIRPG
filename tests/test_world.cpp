#include <map>

#include "engine/world/fov.hpp"
#include "engine/world/world.hpp"
#include "game/content/art.hpp"
#include "game/content/tiles.hpp"
#include "game/content/worldgen.hpp"
#include "tests/test.hpp"

using namespace mm;

namespace {
struct TestWorld {
    TileRegistry reg;
    game::TileIds T;
    std::unique_ptr<World> world;
    explicit TestWorld(uint32_t seed) {
        T = game::registerTiles(reg);
        world = std::make_unique<World>(reg, std::make_unique<game::OverworldGenerator>(seed, T));
    }
};
}  // namespace

TEST("Weltgenerierung: gleicher Seed -> identische Chunks (Server/Client)") {
    TestWorld a(99), b(99);
    for (auto [cx, cy] : {std::pair{0, 0}, {-3, 7}, {12, -5}, {-40, -40}}) {
        CHECK(a.world->getChunk(cx, cy).tiles == b.world->getChunk(cx, cy).tiles);
        CHECK(a.world->getChunk(cx, cy).roof == b.world->getChunk(cx, cy).roof);
    }
    TestWorld c(1), d(2);
    CHECK(c.world->getChunk(0, 0).tiles != d.world->getChunk(0, 0).tiles);
}

TEST("Weltgenerierung: alle wichtigen Biome in der Naehe") {
    TestWorld w(1337);
    std::map<uint8_t, int> counts;
    for (int cy = -8; cy < 8; ++cy)
        for (int cx = -8; cx < 8; ++cx)
            for (uint8_t t : w.world->getChunk(cx, cy).tiles) counts[t]++;
    for (uint8_t t : {w.T.GRASS, w.T.WATER, w.T.SAND, w.T.ROCK_WALL, w.T.ROCK_FLOOR, w.T.TREE, w.T.STONE_WALL}) CHECK(counts[t] > 0);
}

TEST("Seed + Diffs: Aenderungen ueberleben Entladen/Neuladen") {
    TestWorld w(5);
    w.world->setTile(10, 10, w.T.TORCH);
    w.world->setTile(-33, 70, w.T.STONE_WALL);
    w.world->markExplored(10, 10);
    CHECK(w.world->unloadFar(1000, 1000, 1) > 0);
    CHECK_EQ(w.world->loadedChunks(), size_t(0));
    CHECK_EQ(int(w.world->getTile(10, 10)), int(w.T.TORCH));
    CHECK_EQ(int(w.world->getTile(-33, 70)), int(w.T.STONE_WALL));
    CHECK(w.world->isExplored(10, 10));
    CHECK_EQ(w.world->allChanges().size(), size_t(2));
}

TEST("Negative Koordinaten ueber Chunkgrenzen") {
    TestWorld w(5);
    w.world->setTile(-1, -1, w.T.LAVA);
    CHECK_EQ(int(w.world->getChunk(-1, -1).get(CHUNK_SIZE - 1, CHUNK_SIZE - 1)), int(w.T.LAVA));
    CHECK_EQ(int(w.world->getTile(-1, -1)), int(w.T.LAVA));
}

TEST("Randaenderung erhoeht Version des Nachbarchunks; Neugenerierung -> neue uid") {
    TestWorld w(5);
    const uint32_t v = w.world->getChunk(0, -1).version;
    const uint64_t uid = w.world->getChunk(0, -1).uid;
    w.world->setTile(4, 0, w.world->getTile(4, 0) == w.T.STONE_WALL ? w.T.GRASS : w.T.STONE_WALL);
    CHECK_EQ(w.world->getChunk(0, -1).version, v + 1);
    w.world->unloadFar(100, 100, 0);
    CHECK(w.world->getChunk(0, -1).uid != uid);
}

TEST("Spawn ist begehbar und unter freiem Himmel") {
    TestWorld w(1337);
    const auto s = game::findSpawn(*w.world);
    CHECK(!w.world->isSolid(s.x, s.y));
    CHECK_EQ(int(w.world->roofAt(s.x, s.y)), 0);
}

TEST("FOV: offener Raum sichtbar, hinter Wand nicht") {
    const std::vector<std::string> map = {
        "###########", "#.........#", "#.........#", "#....@....#", "#.........#", "#####.#####", "#.........#", "###########",
    };
    auto opaque = [&](int x, int y) {
        if (y < 0 || y >= int(map.size()) || x < 0 || x >= int(map[size_t(y)].size())) return true;
        return map[size_t(y)][size_t(x)] == '#';
    };
    FieldOfView fov(10);
    fov.compute(5, 3, opaque);
    for (int y = 1; y <= 4; ++y)
        for (int x = 1; x <= 9; ++x) CHECK(fov.isVisible(x, y));
    CHECK(fov.isVisible(0, 0));
    CHECK(fov.isVisible(5, 6));
    CHECK(!fov.isVisible(1, 6));
    CHECK(!fov.isVisible(9, 6));

    FieldOfView small(3);
    small.compute(0, 0, [](int, int) { return false; });
    CHECK(small.isVisible(3, 0));
    CHECK(!small.isVisible(4, 0));
    CHECK(!small.isVisible(3, 3));
}

TEST("Prozeduraler Atlas enthaelt jedes referenzierte Sprite") {
    const SpriteAtlas atlas = game::buildAtlas(1);
    TileRegistry reg;
    game::registerTiles(reg);
    for (const TileDef& d : reg.defs()) {
        CHECK(atlas.has(d.sprite));
        if (!d.face.empty()) CHECK(atlas.has(d.face));
    }
    CHECK(atlas.used() < atlas.capacity());
}

TEST("Atlas: Frames liegen in aufeinanderfolgenden Zellen") {
    SpriteAtlas a(64, 16);
    a.add("one", 1, [](Painter& p, int, Rng&) { p.fill(0xff0000); });
    const int i = a.add("anim", 3, [](Painter& p, int f, Rng&) { p.set(f, 0, 0x00ff00); });
    CHECK_EQ(i, 1);
    CHECK_EQ(a.count("anim"), 3);
    const UvRect uv = a.uvOf("anim", 2);
    CHECK(uv[0] == 0.75f && uv[1] == 0 && uv[2] == 1 && uv[3] == 0.25f);
    CHECK_EQ(int(a.pixels()[size_t(3 * 16 + 2) * 4 + 1]), 255);
}
