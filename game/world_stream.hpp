#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

#include "engine/core/vecmath.hpp"
#include "engine/render/camera.hpp"
#include "engine/render/mesh.hpp"
#include "engine/render/renderer.hpp"
#include "engine/world/authored_scene.hpp"
#include "engine/world/terrain_grid.hpp"
#include "game/pbr_assets.hpp"

namespace game {

/** How far each draw tier of an authored map reaches (metres from the camera to a prop's anchor). */
struct WorldStreamRanges {
    float exterior = 240.0f;
    float deco = 170.0f;
    float interior = 80.0f;
    float shadow = 150.0f;
    float offscreenShadow = 70.0f;
    float terrainDetail = 320.0f;
};

/**
 * Streams an authored map into the renderer: loads the map's own glbs and terrain tiles into the mesh pool (dropping the
 * previous map's), and every frame picks the props and tiles that are in view and in reach of their tier, so far buildings
 * are drawn as merged shells and interiors only near the player.
 */
class WorldStream {
public:
    void load(const mm::AuthoredScene& scene, const mm::TerrainGrid* terrain, mm::MeshPool& pool, PbrAssetBank& bank, mm::Renderer& renderer);
    void clear();
    void update(const mm::Camera& cam, std::vector<mm::PbrDrawItem>& out) const;

    WorldStreamRanges ranges;
    size_t propItems() const { return propItems_; }
    size_t terrainItems() const { return terrainItems_; }
    size_t buckets() const { return buckets_.size(); }

private:
    struct Item {
        mm::PbrDrawItem draw;
        mm::Vec3 center;
        float radius = 0.0f;
        mm::Vec3 anchor;
    };
    struct Bucket {
        mm::Vec3 bmin, bmax;
        std::vector<Item> tiers[5];
    };
    struct Tile {
        mm::Vec3 bmin, bmax;
        std::vector<Item> lod[2];
    };
    struct PendingTerrain {
        mm::MeshHandle mesh;
        uint8_t material = 0;
        size_t tile = 0;
        int lod = 0;
    };

    void buildTerrain(const mm::TerrainGrid& grid, const mm::AuthoredTerrain& desc, const UploadedGlb* palette, mm::MeshPool& pool,
                      std::vector<PendingTerrain>& pending);

    bool marked_ = false;
    mm::MeshPool::Mark poolMark_;
    size_t bankMark_ = 0;
    std::vector<Bucket> buckets_;
    std::vector<Tile> tiles_;
    size_t propItems_ = 0, terrainItems_ = 0;
};

}  // namespace game
