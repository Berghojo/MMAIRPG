#pragma once
#include <array>
#include <cstdint>
#include <memory>

namespace mm {

constexpr int TILE_SIZE = 16;  // world pixels per tile
constexpr int CHUNK_SHIFT = 5;
constexpr int CHUNK_SIZE = 1 << CHUNK_SHIFT;  // 32x32 tiles
constexpr int CHUNK_MASK = CHUNK_SIZE - 1;
constexpr int CHUNK_AREA = CHUNK_SIZE * CHUNK_SIZE;

using ChunkKey = int64_t;
constexpr ChunkKey chunkKey(int cx, int cy) { return (int64_t(cx) << 32) | int64_t(uint32_t(cy)); }
constexpr int chunkOf(int tile) { return tile >> CHUNK_SHIFT; }  // arithmetic shift = floor division
constexpr int localIndex(int x, int y) { return ((y & CHUNK_MASK) << CHUNK_SHIFT) | (x & CHUNK_MASK); }

using ExploredMask = std::array<uint8_t, CHUNK_AREA>;

struct Chunk {
    Chunk(int cx_, int cy_, uint64_t uid_) : cx(cx_), cy(cy_), uid(uid_) {}

    const int cx, cy;
    /** Unique per chunk *instance*: a re-generated chunk gets a new uid (render caches compare it). */
    const uint64_t uid;
    std::array<uint8_t, CHUNK_AREA> tiles{};
    /** 0..255 "indoor-ness" (cave roof); blocks sky light in the renderer. */
    std::array<uint8_t, CHUNK_AREA> roof{};
    /** Ground level in blocks (3D terrain); walls rise from here. */
    std::array<uint8_t, CHUNK_AREA> height{};
    /** Client-side fog-of-war memory, shared with the world's store so it survives unloading. */
    std::shared_ptr<ExploredMask> explored = std::make_shared<ExploredMask>();
    /** Bumped on every change; renderers rebuild cached meshes when it differs. */
    uint32_t version = 0;

    ChunkKey key() const { return chunkKey(cx, cy); }
    int tileX() const { return cx << CHUNK_SHIFT; }
    int tileY() const { return cy << CHUNK_SHIFT; }
    static int index(int lx, int ly) { return (ly << CHUNK_SHIFT) | lx; }
    uint8_t get(int lx, int ly) const { return tiles[index(lx, ly)]; }
    void set(int lx, int ly, uint8_t t) { tiles[index(lx, ly)] = t; }
};

}  // namespace mm
