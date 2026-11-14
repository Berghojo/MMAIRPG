#pragma once
#include <functional>
#include <memory>
#include <unordered_map>
#include <vector>

#include "engine/world/chunk.hpp"
#include "engine/world/tiles.hpp"

namespace mm {

class ChunkGenerator {
public:
    virtual ~ChunkGenerator() = default;
    /** Must be deterministic: same seed + coordinates => same tiles. */
    virtual void generate(Chunk& chunk) const = 0;
};

struct TileChange {
    int x, y;
    uint8_t tile;
};

/**
 * Endless chunked tile world.
 *
 * Chunks are generated on demand from the seed; player modifications are kept as sparse
 * diffs and re-applied after (re)generation. Chunks can therefore be unloaded at any time -
 * the same "seed + deltas" model an MMO server uses to keep clients in sync cheaply.
 */
class World {
public:
    World(const TileRegistry& registry, std::unique_ptr<ChunkGenerator> generator);

    const TileRegistry& registry() const { return registry_; }

    Chunk& getChunk(int cx, int cy);
    Chunk* peekChunk(int cx, int cy);
    size_t loadedChunks() const { return chunks_.size(); }

    uint8_t getTile(int x, int y);
    /** Returns true if the tile actually changed. */
    bool setTile(int x, int y, uint8_t tile);
    bool isSolid(int x, int y) { return registry_.solid[getTile(x, y)] != 0; }
    bool isOpaque(int x, int y) { return registry_.opaque[getTile(x, y)] != 0; }
    uint8_t roofAt(int x, int y) { return getChunk(chunkOf(x), chunkOf(y)).roof[localIndex(x, y)]; }
    uint8_t heightAt(int x, int y) { return getChunk(chunkOf(x), chunkOf(y)).height[localIndex(x, y)]; }

    void markExplored(int x, int y) { (*getChunk(chunkOf(x), chunkOf(y)).explored)[localIndex(x, y)] = 1; }
    bool isExplored(int x, int y) { return (*getChunk(chunkOf(x), chunkOf(y)).explored)[localIndex(x, y)] != 0; }

    void onTileChanged(std::function<void(const TileChange&)> fn) { listeners_.push_back(std::move(fn)); }

    /** All recorded modifications (what a server persists / sends to joining clients). */
    std::vector<TileChange> allChanges() const;
    /** Drops chunks further than `radius` chunks (Chebyshev) from the centre. */
    size_t unloadFar(int centerCx, int centerCy, int radius);

    /** Remember explored tiles across unloads (clients only). */
    bool trackExploration = true;

private:
    void bump(int cx, int cy);

    const TileRegistry& registry_;
    std::unique_ptr<ChunkGenerator> generator_;
    std::unordered_map<ChunkKey, std::unique_ptr<Chunk>> chunks_;
    std::unordered_map<ChunkKey, std::unordered_map<uint16_t, uint8_t>> diffs_;
    std::unordered_map<ChunkKey, std::shared_ptr<ExploredMask>> explored_;
    std::vector<std::function<void(const TileChange&)>> listeners_;
    uint64_t nextUid_ = 1;
};

}  // namespace mm
