#include "engine/core/vecmath.hpp"
#include "engine/gfx3d/chunk_mesher.hpp"
#include "game/content/art.hpp"
#include "game/content/models.hpp"
#include "game/content/tiles.hpp"
#include "game/content/worldgen.hpp"
#include "tests/test.hpp"

using namespace mm;

namespace {
/** Flat grass at height 2 with a single stone wall at (5,5). */
struct FlatGen : ChunkGenerator {
    game::TileIds T;
    explicit FlatGen(game::TileIds t) : T(t) {}
    void generate(Chunk& c) const override {
        c.tiles.fill(T.GRASS);
        c.height.fill(2);
        if (c.cx == 0 && c.cy == 0) c.set(5, 5, T.STONE_WALL);
    }
};

int facesWithNormal(const MeshBuilder& mb, int nx, int ny, int nz) {
    int n = 0;
    for (size_t i = 0; i < mb.vertices.size(); i += 4) {
        const Vertex3D& v = mb.vertices[i];
        if ((v.nx > 0) - (v.nx < 0) == nx && (v.ny > 0) - (v.ny < 0) == ny && (v.nz > 0) - (v.nz < 0) == nz) ++n;
    }
    return n;
}
}  // namespace

TEST("Mat4: lookAt + perspective projizieren das Ziel in die Bildmitte") {
    const Mat4 view = Mat4::lookAt({0, 10, 10}, {0, 0, 0}, {0, 1, 0});
    const Mat4 proj = Mat4::perspective(0.8f, 16.f / 9, 0.1f, 100);
    const Vec4 c = (proj * view) * Vec4{0, 0, 0, 1};
    CHECK_NEAR(c.x / c.w, 0, 1e-5);
    CHECK_NEAR(c.y / c.w, 0, 1e-5);
    CHECK(c.z / c.w > -1 && c.z / c.w < 1);
    const Vec4 above = (proj * view) * Vec4{0, 1, 0, 1};
    CHECK(above.y / above.w > 0);  // higher in the world -> higher on screen
    const Mat4 m = Mat4::translate({1, 2, 3}) * Mat4::scale({2, 2, 2});
    const Vec3 p = m.transformPoint({1, 1, 1});
    CHECK(p.x == 3 && p.y == 4 && p.z == 5);
}

TEST("Frustum verwirft Boxen hinter der Kamera") {
    const Mat4 vp = Mat4::perspective(0.8f, 1, 0.1f, 100) * Mat4::lookAt({0, 0, 0}, {0, 0, -1}, {0, 1, 0});
    const Frustum f = Frustum::fromMatrix(vp);
    CHECK(f.aabbVisible({-1, -1, -11}, {1, 1, -9}));
    CHECK(!f.aabbVisible({-1, -1, 9}, {1, 1, 11}));
    CHECK(!f.aabbVisible({500, -1, -11}, {502, 1, -9}));
}

TEST("Mesher: flacher Boden ohne Seitenflaechen, Wand mit vier Seiten") {
    TileRegistry reg;
    const auto T = game::registerTiles(reg);
    World world(reg, std::make_unique<FlatGen>(T));
    const SpriteAtlas atlas = game::buildAtlas(1);
    ChunkMesher mesher(world, atlas);
    game::registerWorldModels(mesher);
    ChunkMeshData out;
    mesher.build(world.getChunk(0, 0), out);
    // 1024 top faces, wall: 2 blocks high -> 4 sides x 2 quads
    CHECK_EQ(facesWithNormal(out.opaque, 0, 1, 0), CHUNK_AREA);
    CHECK_EQ(facesWithNormal(out.opaque, 1, 0, 0), 2);
    CHECK_EQ(facesWithNormal(out.opaque, -1, 0, 0), 2);
    CHECK_EQ(facesWithNormal(out.opaque, 0, 0, 1), 2);
    CHECK_EQ(facesWithNormal(out.opaque, 0, 0, -1), 2);
    CHECK(out.water.empty());
    CHECK_EQ(out.opaque.indices.size(), out.opaque.vertices.size() / 4 * 6);
    CHECK_EQ(mesher.columnTop(5, 5), 4.f);
    CHECK_EQ(mesher.standHeight(6, 5), 2.f);

    // ambient occlusion darkens the ground corners touching the wall
    float minAo = 1;
    for (const Vertex3D& v : out.opaque.vertices)
        if (v.ny > 0 && v.py == 2.f) minAo = std::min(minAo, v.ao / 255.f);
    CHECK(minAo < 0.8f);
}

TEST("Mesher: echte Welt erzeugt Wasser, Lichter und gueltige Indizes") {
    TileRegistry reg;
    const auto T = game::registerTiles(reg);
    World world(reg, std::make_unique<game::OverworldGenerator>(1337, T));
    const SpriteAtlas atlas = game::buildAtlas(1337);
    ChunkMesher mesher(world, atlas);
    game::registerWorldModels(mesher);
    bool water = false, lights = false;
    for (int cy = -3; cy <= 3; ++cy)
        for (int cx = -3; cx <= 3; ++cx) {
            ChunkMeshData out;
            mesher.build(world.getChunk(cx, cy), out);
            water |= !out.water.empty();
            lights |= !out.lights.empty();
            for (uint32_t i : out.opaque.indices) CHECK(i < out.opaque.vertices.size());
            for (const Vertex3D& v : out.opaque.vertices) CHECK(v.layer >= 0 && v.layer < float(atlas.used()));
        }
    CHECK(water);
    CHECK(lights);
}
