#pragma once
#include <array>
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

#include "engine/gfx/atlas.hpp"
#include "engine/gfx3d/mesh_builder.hpp"
#include "engine/world/world.hpp"

namespace mm {

/** Point light in world space (tile units; y up). */
struct Light3D {
    double x = 0, y = 0, z = 0;
    uint32_t color = 0xffffff;  // 0xRRGGBB
    float radius = 6;           // tiles
    float intensity = 1;
    float flicker = 0;
    bool shadows = true;        // occluded by walls (2D raymarch in the shader)
};

struct ChunkMeshData {
    MeshBuilder opaque;  // terrain, walls, foliage (alpha-tested), emissive
    MeshBuilder water;   // transparent liquid surfaces
    std::vector<Light3D> lights;
    float minY = 0, maxY = 0;
};

/** Context handed to model callbacks (trees, torches, ...). Coordinates are chunk-local. */
struct ModelContext {
    int wx, wz;           // world tile
    float lx, lz;         // chunk-local tile origin
    float ground;         // top of the ground under the model
    float top;            // top of this tile's column (walls: wall top)
    uint32_t hash;        // stable per-tile random value
    std::array<bool, 4> exposed;  // +X, -X, +Z, -Z neighbour column is lower
    const SpriteAtlas& atlas;
    std::vector<Light3D>& lights;
    double originX, originZ;      // chunk origin (world) for placing lights
};

/**
 * Turns a chunk of tiles into voxel geometry: terraced ground columns with per-vertex
 * ambient occlusion, raised walls, liquids, plants and custom models. CPU only.
 */
class ChunkMesher {
public:
    using ModelFn = std::function<void(MeshBuilder&, const ModelContext&)>;

    ChunkMesher(World& world, const SpriteAtlas& atlas);
    void registerModel(const std::string& name, ModelFn fn) { models_[name] = std::move(fn); }
    void build(const Chunk& chunk, ChunkMeshData& out);

    /** Height of the solid column at a world tile (what neighbours occlude against). */
    float columnTop(int x, int z);
    /** Height a character stands on at a world tile. */
    float standHeight(int x, int z);

private:
    struct TileStyle {
        int top = 0, topCount = 1;
        int side = 0, sideCount = 1;
        int lower = 0, lowerCount = 1;
        int surface = 0, surfaceCount = 1;  // the tile's own sprite (liquid surfaces)
        bool animated = false;
        int under = -1;  // -1 none, -2 auto, else tile id
    };
    float groundTopOf(uint8_t tile, int x, int z, uint8_t g) const;
    uint8_t autoGround(int x, int z);
    float layerFor(int base, int count, bool animated, uint32_t hash) const {
        return float(animated ? base : base + int(hash % uint32_t(count)));
    }

    World& world_;
    const SpriteAtlas& atlas_;
    std::vector<TileStyle> styles_;
    std::unordered_map<std::string, ModelFn> models_;
};

}  // namespace mm
