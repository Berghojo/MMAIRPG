#pragma once
#include <memory>
#include <unordered_map>
#include <vector>

#include "engine/gfx/shader.hpp"
#include "engine/gfx/texture.hpp"
#include "engine/gfx3d/camera3d.hpp"
#include "engine/gfx3d/chunk_mesher.hpp"
#include "engine/gfx3d/gpu_resources.hpp"
#include "engine/world/fov.hpp"

namespace mm {

/** A coloured box (entity body part). `local` is applied before the world translation. */
struct BoxInstance {
    Mat4 local;
    double x = 0, y = 0, z = 0;
    uint32_t color = 0xffffff;  // 0xRRGGBB
    float emissive = 0;
};

struct ParticleInstance {
    double x = 0, y = 0, z = 0;
    float size = 0.1f;
    uint32_t color = 0xffffffffu;  // packed RGBA
    bool additive = false;
};

/** Sky, sun and atmosphere for the current time of day. */
struct Environment {
    Vec3 sunDir{0.3f, 0.8f, 0.4f};  // towards the sun (or moon at night)
    Vec3 sunColor{2.6f, 2.45f, 2.2f};
    bool isMoon = false;
    Vec3 ambientSky{0.45f, 0.55f, 0.75f};
    Vec3 ambientGround{0.25f, 0.22f, 0.18f};
    Vec3 zenith{0.25f, 0.45f, 0.85f};
    Vec3 horizon{0.7f, 0.8f, 0.95f};
    float fogDensity = 0.012f;
    float stars = 0;
    float exposure = 1.0f;
};

struct Render3DSettings {
    bool shadows = true;
    bool bloom = true;
    bool fogOfWar = true;
    int shadowMapSize = 2048;
    float shadowRadius = 30;  // tiles around the focus covered by the shadow map
    int viewChunks = 3;       // chunk radius around the focus
    int buildBudget = 4;      // chunk meshes (re)built per frame
};

struct Render3DStats {
    int chunksDrawn = 0, chunksBuilt = 0, lights = 0;
    size_t triangles = 0, meshes = 0;
};

/**
 * Frame orchestration:
 *   1. shadow   sun/moon depth map (orthographic, texel-snapped, 3x3 PCF)
 *   2. scene    sky, voxel terrain, entity boxes, water, particles -> HDR target
 *   3. bloom    threshold + down/up-sample chain
 *   4. present  bloom + ACES tone mapping + vignette + dither -> screen
 */
class Renderer3D {
public:
    Renderer3D(World& world, const SpriteAtlas& atlas, ChunkMesher& mesher);
    ~Renderer3D();

    void render(Camera3D& camera, int width, int height, float time, const Environment& env, const std::vector<Light3D>& extraLights,
                const std::vector<BoxInstance>& boxes, const std::vector<ParticleInstance>& particles, double focusX, double focusY,
                double focusZ);
    /** Tile lights (torches, lava, crystals) of the cached meshes near a point. */
    void collectTileLights(double x, double z, double radius, std::vector<Light3D>& out) const;
    void invalidateTileInfo() { infoDirty_ = true; }

    Render3DSettings settings;
    const FieldOfView* fov = nullptr;
    const Render3DStats& stats() const { return stats_; }
    gl::GLuint quad() const { return quad_; }

    static constexpr int INFO_SIZE = 192;

private:
    struct ChunkMesh {
        std::unique_ptr<GpuMesh> opaque, water;
        std::vector<Light3D> lights;
        uint32_t version = 0;
        uint64_t uid = 0;
        float minY = 0, maxY = 0;
        uint64_t lastUsed = 0;
    };

    ChunkMesh* ensure(int cx, int cz, bool allowBuild);
    void updateTileInfo(int fx, int fz);
    void setLighting(Shader& s, const Camera3D& cam, const Environment& env);
    void drawBoxes(size_t count);
    void evict();

    World& world_;
    const SpriteAtlas& atlas_;
    ChunkMesher& mesher_;
    std::unique_ptr<TextureArray> textures_;
    std::unique_ptr<Shader> terrain_, water_, box_, shadowTerrain_, shadowBox_, particle_, sky_, prefilter_, down_, up_, composite_;
    std::unique_ptr<Framebuffer> shadowMap_, hdr_;
    std::vector<std::unique_ptr<Framebuffer>> bloom_;
    std::unique_ptr<Texture> info_;
    std::vector<uint8_t> infoData_;
    gl::GLuint quad_ = 0, emptyVao_ = 0, cubeVao_ = 0, cubeVbo_ = 0, cubeIbo_ = 0, boxInstances_ = 0, particleVao_ = 0, particleVbo_ = 0;
    std::unordered_map<ChunkKey, ChunkMesh> meshes_;
    ChunkMeshData scratch_;
    std::vector<float> boxData_, particleData_;
    std::vector<float> lightPos_, lightColor_;
    Mat4 lightViewProj_;
    int infoOriginX_ = 0, infoOriginZ_ = 0;
    bool hasInfo_ = false, infoDirty_ = true;
    uint32_t lastFovVersion_ = ~0u;
    uint64_t frame_ = 0;
    Render3DStats stats_;
};

}  // namespace mm
