#pragma once
#include <array>
#include <functional>
#include <memory>
#include <vector>

#include "engine/gfx/light_renderer.hpp"
#include "engine/gfx/sprite_batch.hpp"
#include "engine/gfx/tilemap_renderer.hpp"
#include "engine/world/fov.hpp"

namespace mm {

struct RenderSettings {
    bool lighting = true;
    bool fog = true;
    std::array<float, 3> ambientSky{1, 1, 1};
    std::array<float, 3> ambientCave{0.05f, 0.05f, 0.08f};
};

struct RenderHooks {
    /** World-space content affected by light and fog (entities, particles). */
    std::function<void(SpriteBatch&)> drawScene;
    /** World-space overlay drawn after composition (cursor, health bars). */
    std::function<void(SpriteBatch&)> drawOverlay;
};

/**
 * Frame orchestration:
 *   1. scene     tiles + sprites            -> offscreen target (full res)
 *   2. lights    additive, raymarched shadow -> offscreen target (half res)
 *   3. composite scene * (ambient + light), fog of war, vignette, dither -> screen
 *   4. overlay   world-space UI on top
 */
class WorldRenderer {
public:
    WorldRenderer(World& world, const SpriteAtlas& atlas);
    ~WorldRenderer();

    void render(Camera2D& camera, int width, int height, float time, const std::vector<PlacedLight>& extraLights,
                const RenderHooks& hooks);
    void invalidateTileInfo() { infoDirty_ = true; }

    RenderSettings settings;
    /** Field of view for fog of war (optional). */
    const FieldOfView* fov = nullptr;

    SpriteBatch& batch() { return *batch_; }
    TilemapRenderer& tilemap() { return *tilemap_; }
    const Texture& atlasTexture() const { return *atlasTexture_; }
    const SpriteAtlas& atlas() const { return atlas_; }
    gl::GLuint quad() const { return quad_; }
    size_t lightCount() const { return lightList_.size(); }

    static constexpr int INFO_SIZE = 192;  // tiles per side of the occlusion/visibility window

private:
    void updateTileInfo(const Camera2D& camera);

    World& world_;
    const SpriteAtlas& atlas_;
    gl::GLuint quad_ = 0, emptyVao_ = 0;
    std::unique_ptr<Texture> atlasTexture_;
    std::unique_ptr<SpriteBatch> batch_;
    std::unique_ptr<TilemapRenderer> tilemap_;
    std::unique_ptr<LightRenderer> lights_;
    std::unique_ptr<Shader> composite_;
    std::unique_ptr<RenderTarget> scene_, lightTarget_;
    std::unique_ptr<Texture> info_;
    std::vector<uint8_t> infoData_;
    bool hasInfoOrigin_ = false;
    int infoOriginX_ = 0, infoOriginY_ = 0;
    bool infoDirty_ = true;
    uint32_t lastFovVersion_ = ~0u;
    std::vector<PlacedLight> lightList_;
};

}  // namespace mm
