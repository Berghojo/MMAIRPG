#pragma once
#include "engine/core/noise.hpp"
#include "engine/core/rng.hpp"
#include "engine/world/world.hpp"
#include "game/content/tiles.hpp"

namespace game {

/**
 * Deterministic overworld: oceans, beaches, meadows, forests and mountains riddled with
 * caves (ridged-noise tunnels + caverns), lava and crystals, plus ruins placed per chunk.
 * Pure function of (seed, chunk coords) - identical on server and all clients.
 */
class OverworldGenerator : public mm::ChunkGenerator {
public:
    OverworldGenerator(uint32_t seed, TileIds tiles);
    void generate(mm::Chunk& chunk) const override;
    double elevationAt(int x, int y) const;

private:
    struct Cell {
        uint8_t tile, roof, height = 0;
    };
    Cell baseTile(int x, int y) const;
    Cell baseTileNoHeight(int x, int y) const;
    void placeRuin(mm::Chunk& chunk, mm::Rng& rng) const;

    uint32_t seed_;
    TileIds T;
    mm::SimplexNoise elevation_, moisture_, caves_, caverns_, detail_;
};

struct TilePos {
    int x, y;
};

/** Walkable open-air spawn point near (x, y). */
TilePos findSpawn(mm::World& world, int x = 0, int y = 0);

}  // namespace game
