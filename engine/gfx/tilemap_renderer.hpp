#pragma once
#include <cstdint>
#include <unordered_map>
#include <vector>

#include "engine/gfx/atlas.hpp"
#include "engine/gfx/camera.hpp"
#include "engine/gfx/gl.hpp"
#include "engine/gfx/shader.hpp"
#include "engine/gfx/texture.hpp"
#include "engine/world/tiles.hpp"
#include "engine/world/world.hpp"

namespace mm {

struct PlacedLight : TileLight {
    double x = 0, y = 0;  // world px (centre)
    bool shadows = true;
};

/**
 * Renders the tile world. Each chunk is one static instance buffer (= one draw call),
 * rebuilt only when the chunk's version or identity changes. Animation runs in the shader.
 */
class TilemapRenderer {
public:
    TilemapRenderer(gl::GLuint quad, World& world, const SpriteAtlas& atlas, const Texture& atlasTexture);
    ~TilemapRenderer();

    void render(const Camera2D& camera, float time);
    /** Lights emitted by tiles near the view (from cached meshes). */
    void collectLights(const Camera2D& camera, std::vector<PlacedLight>& out);
    size_t meshCount() const { return meshes_.size(); }
    int rebuilds() const { return rebuilds_; }

private:
    struct SpriteInfo {
        int base = 0, count = 1;
        bool animated = false;
    };
    struct ChunkMesh {
        gl::GLuint vao = 0, buffer = 0;
        int count = 0;
        uint32_t version = 0;
        uint64_t chunkUid = 0;
        uint64_t lastUsed = 0;
        std::vector<PlacedLight> lights;
    };

    ChunkMesh& ensure(int cx, int cy);
    void build(const Chunk& chunk, ChunkMesh& mesh);
    uint8_t autoGround(int wx, int wy);
    void visibleChunks(const Camera2D& camera, double marginTiles, int& x0, int& y0, int& x1, int& y1) const;
    void evict();

    gl::GLuint quad_;
    World& world_;
    const SpriteAtlas& atlas_;
    const Texture& atlasTexture_;
    Shader shader_;
    std::unordered_map<ChunkKey, ChunkMesh> meshes_;
    std::vector<uint8_t> scratch_;
    std::vector<SpriteInfo> sprite_, face_;
    std::vector<int> under_;  // -1 none, -2 auto, else tile id
    std::vector<bool> hasFace_;
    uint64_t frame_ = 0;
    int rebuilds_ = 0;
};

}  // namespace mm
