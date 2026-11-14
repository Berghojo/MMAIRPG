#include "game/content/worldgen.hpp"

#include <algorithm>
#include <cstdlib>

#include "engine/core/math.hpp"
#include "engine/core/rng.hpp"

namespace game {
using namespace mm;

namespace {
constexpr double DEEP = -0.34, SHALLOW = -0.2, BEACH = -0.14, MOUNTAIN = 0.36;
}

OverworldGenerator::OverworldGenerator(uint32_t seed, TileIds tiles)
    : seed_(seed), T(tiles), elevation_(seed), moisture_(seed ^ 0x5bd1e995u), caves_(seed ^ 0x27d4eb2fu),
      caverns_(seed ^ 0x165667b1u), detail_(seed ^ 0x9e3779b9u) {}

double OverworldGenerator::elevationAt(int x, int y) const {
    return elevation_.fbm(x / 230.0, y / 230.0, 5) * 1.1 + detail_.noise2(x / 21.0, y / 21.0) * 0.07;
}

namespace {
/** Terraced ground level: 0 at the shore, up to 4 on hills, 5..10 on mountain plateaus. */
uint8_t terrainHeight(double e) {
    if (e < BEACH) return 0;
    if (e <= MOUNTAIN) return uint8_t(std::clamp(int((e - BEACH) / 0.1), 0, 4));
    return uint8_t(5 + std::min(5, int((e - MOUNTAIN) / 0.05)));
}
}  // namespace

OverworldGenerator::Cell OverworldGenerator::baseTile(int x, int y) const {
    Cell c = baseTileNoHeight(x, y);
    c.height = terrainHeight(elevationAt(x, y));
    return c;
}

OverworldGenerator::Cell OverworldGenerator::baseTileNoHeight(int x, int y) const {
    const double e = elevationAt(x, y);
    const double h = hashToFloat(hash2(seed_, x, y));
    if (e < DEEP) return {T.DEEP_WATER, 0};
    if (e < SHALLOW) return {T.WATER, 0};
    if (e < BEACH) return {T.SAND, 0};

    if (e > MOUNTAIN) {
        const auto roof = uint8_t(std::lround(smoothstep(MOUNTAIN + 0.01, MOUNTAIN + 0.07, e) * 255));
        const double tunnel = caves_.ridged(x / 52.0, y / 52.0, 3);
        const double cavern = caverns_.fbm(x / 34.0, y / 34.0, 3);
        const bool open = tunnel > 0.83 || cavern > 0.42 - (e - MOUNTAIN) * 0.15;
        if (!open) return {T.ROCK_WALL, roof};
        if (e > 0.52 && detail_.fbm(x / 14.0, y / 14.0, 2) > 0.38) return {T.LAVA, roof};
        if (h < 0.012) return {T.CRYSTAL, roof};
        if (h < 0.022) return {T.BONES, roof};
        return {T.ROCK_FLOOR, roof};
    }

    const double m = moisture_.fbm(x / 170.0, y / 170.0, 4);
    if (m > 0.18) {  // forest, denser with moisture; pines on the hills
        const double density = smoothstep(0.18, 0.55, m) * 0.55 + 0.05;
        if (h < density) return {e > 0.2 ? T.PINE : T.TREE, 0};
        return {h < density + 0.12 ? T.TALL_GRASS : T.GRASS, 0};
    }
    if (m < -0.32) return {h < 0.04 ? T.GRASS : T.DIRT, 0};
    if (h < 0.09) return {T.TALL_GRASS, 0};
    if (h < 0.115) return {T.FLOWERS, 0};
    if (h < 0.125) return {T.TREE, 0};
    return {T.GRASS, 0};
}

void OverworldGenerator::generate(Chunk& chunk) const {
    for (int ly = 0; ly < CHUNK_SIZE; ++ly)
        for (int lx = 0; lx < CHUNK_SIZE; ++lx) {
            const Cell c = baseTile(chunk.tileX() + lx, chunk.tileY() + ly);
            chunk.tiles[Chunk::index(lx, ly)] = c.tile;
            chunk.roof[Chunk::index(lx, ly)] = c.roof;
            chunk.height[Chunk::index(lx, ly)] = c.height;
        }
    Rng rng(hash2(seed_ ^ 0xbeefu, chunk.cx, chunk.cy));
    if (rng.chance(0.16)) placeRuin(chunk, rng);
}

void OverworldGenerator::placeRuin(Chunk& chunk, Rng& rng) const {
    const int w = rng.intRange(7, 14), h = rng.intRange(6, 11);
    const int x0 = rng.intRange(1, CHUNK_SIZE - w - 1), y0 = rng.intRange(1, CHUNK_SIZE - h - 1);
    auto isLand = [&](uint8_t t) {
        return t == T.GRASS || t == T.TALL_GRASS || t == T.FLOWERS || t == T.DIRT || t == T.TREE || t == T.PINE || t == T.SAND;
    };
    for (int y = y0 - 1; y <= y0 + h; ++y)
        for (int x = x0 - 1; x <= x0 + w; ++x)
            if (!isLand(chunk.get(x, y))) return;

    // ruins stand on a flattened plot
    uint8_t level = 255;
    for (int y = y0; y < y0 + h; ++y)
        for (int x = x0; x < x0 + w; ++x) level = std::min(level, chunk.height[size_t(Chunk::index(x, y))]);
    for (int y = y0 - 1; y <= y0 + h; ++y)
        for (int x = x0 - 1; x <= x0 + w; ++x) chunk.height[size_t(Chunk::index(x, y))] = level;

    const int doorX = x0 + rng.intRange(2, w - 3);
    for (int y = y0; y < y0 + h; ++y)
        for (int x = x0; x < x0 + w; ++x) {
            const bool edge = x == x0 || y == y0 || x == x0 + w - 1 || y == y0 + h - 1;
            if (edge) {
                const bool door = y == y0 + h - 1 && (x == doorX || x == doorX + 1);
                const bool decayed = rng.chance(0.13) && x != x0 && x != x0 + w - 1;
                chunk.set(x, y, door || decayed ? T.STONE_FLOOR : T.STONE_WALL);
            } else {
                chunk.set(x, y, rng.chance(0.12) ? T.TALL_GRASS : rng.chance(0.03) ? T.BONES : T.STONE_FLOOR);
            }
        }
    for (int tx : {x0 + 2, x0 + w - 3})  // torches on the north wall face inwards
        if (chunk.get(tx, y0) == T.STONE_WALL) chunk.set(tx, y0, T.WALL_TORCH);
    if (w >= 10 && h >= 8) {
        chunk.set(x0 + 3, y0 + 3, T.STONE_WALL);
        chunk.set(x0 + w - 4, y0 + 3, T.STONE_WALL);
    }
}

TilePos findSpawn(World& world, int x, int y) {
    auto ok = [&](int px, int py) {
        for (int dy = -1; dy <= 1; ++dy)
            for (int dx = -1; dx <= 1; ++dx)
                if (world.isSolid(px + dx, py + dy)) return false;
        return world.roofAt(px, py) == 0;
    };
    for (int r = 0; r < 400; ++r)
        for (int dy = -r; dy <= r; ++dy)
            for (int dx = -r; dx <= r; ++dx) {
                if (std::max(std::abs(dx), std::abs(dy)) != r) continue;
                if (ok(x + dx, y + dy)) return {x + dx, y + dy};
            }
    return {x, y};
}

}  // namespace game
