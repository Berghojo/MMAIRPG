#include "engine/world/world.hpp"

#include <cstdlib>

namespace mm {

World::World(const TileRegistry& registry, std::unique_ptr<ChunkGenerator> generator)
    : registry_(registry), generator_(std::move(generator)) {}

Chunk* World::peekChunk(int cx, int cy) {
    auto it = chunks_.find(chunkKey(cx, cy));
    return it == chunks_.end() ? nullptr : it->second.get();
}

Chunk& World::getChunk(int cx, int cy) {
    const ChunkKey key = chunkKey(cx, cy);
    auto it = chunks_.find(key);
    if (it != chunks_.end()) return *it->second;

    auto chunk = std::make_unique<Chunk>(cx, cy, nextUid_++);
    generator_->generate(*chunk);
    if (auto d = diffs_.find(key); d != diffs_.end())
        for (auto [i, t] : d->second) chunk->tiles[i] = t;
    if (trackExploration) {
        auto& ex = explored_[key];
        if (!ex) ex = chunk->explored;
        chunk->explored = ex;
    }
    Chunk& ref = *chunk;
    chunks_.emplace(key, std::move(chunk));
    return ref;
}

uint8_t World::getTile(int x, int y) { return getChunk(chunkOf(x), chunkOf(y)).tiles[localIndex(x, y)]; }

bool World::setTile(int x, int y, uint8_t tile) {
    const int cx = chunkOf(x), cy = chunkOf(y);
    Chunk& c = getChunk(cx, cy);
    const int lx = x & CHUNK_MASK, ly = y & CHUNK_MASK;
    const int i = Chunk::index(lx, ly);
    if (c.tiles[i] == tile) return false;
    c.tiles[i] = tile;
    c.version++;
    diffs_[c.key()][uint16_t(i)] = tile;
    // Neighbouring meshes depend on border tiles (wall faces, auto-ground).
    if (lx == 0) bump(cx - 1, cy);
    if (lx == CHUNK_MASK) bump(cx + 1, cy);
    if (ly == 0) bump(cx, cy - 1);
    if (ly == CHUNK_MASK) bump(cx, cy + 1);
    const TileChange change{x, y, tile};
    for (auto& l : listeners_) l(change);
    return true;
}

void World::bump(int cx, int cy) {
    if (Chunk* c = peekChunk(cx, cy)) c->version++;
}

std::vector<TileChange> World::allChanges() const {
    std::vector<TileChange> out;
    for (const auto& [key, diff] : diffs_) {
        const int cx = int(key >> 32), cy = int(int32_t(uint32_t(key)));
        for (auto [i, t] : diff) out.push_back({(cx << CHUNK_SHIFT) + (i & CHUNK_MASK), (cy << CHUNK_SHIFT) + (i >> CHUNK_SHIFT), t});
    }
    return out;
}

size_t World::unloadFar(int centerCx, int centerCy, int radius) {
    size_t n = 0;
    for (auto it = chunks_.begin(); it != chunks_.end();) {
        const Chunk& c = *it->second;
        if (std::abs(c.cx - centerCx) > radius || std::abs(c.cy - centerCy) > radius) {
            it = chunks_.erase(it);
            ++n;
        } else {
            ++it;
        }
    }
    return n;
}

}  // namespace mm
