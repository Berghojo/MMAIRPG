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

struct WorldStreamRanges {
    float exterior = 260.0f;
    float deco = 180.0f;
    float interior = 75.0f;
    float shadow = 180.0f;
    float offscreenShadow = 80.0f;
    float terrainDetail = 440.0f;
    float smallestPixels = 0.0f;

    /** The ranges at full detail, drawn in or pushed out for a quality preset. */
    static WorldStreamRanges scaled(float detail, float smallestPixels);
};

class WorldStream {
public:
    void load(const mm::AuthoredScene& scene, const mm::TerrainGrid* terrain, mm::MeshPool& pool, PbrAssetBank& bank, mm::Renderer& renderer);
    void clear();
    void update(const mm::Camera& cam, std::vector<mm::PbrSceneRef>& out, int focusBuilding = -1, int focusStorey = -1,
                float maxShadowDist = 1e9f) const;

    /** Props not drawn from here, by index in the scene, sorted. */
    void setHidden(std::vector<int> props) { hidden_ = std::move(props); }
    /** `gone` are ruins too far away to be cut: they are not drawn at all (sorted). */
    void setRuins(std::vector<int> buildings, std::vector<int> gone) { ruins_ = std::move(buildings), gone_ = std::move(gone); }

    WorldStreamRanges ranges;
    size_t propItems() const { return propItems_; }
    size_t terrainItems() const { return terrainItems_; }
    size_t buckets() const { return buckets_.size(); }

private:
    struct Item {
        uint32_t draw = 0;
        bool castsShadow = true;
        mm::Vec3 center;
        float radius = 0.0f;
        mm::Vec3 anchor;
        int16_t building = -1;
        int8_t storey = -1;
        int prop = -1;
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

    uint8_t ruinOf(int building, size_t tier) const;

    std::vector<int> ruins_, gone_, hidden_;
    bool marked_ = false;
    mm::MeshPool::Mark poolMark_;
    size_t bankMark_ = 0;
    uint32_t addDraw(const mm::PbrDrawItem& draw);

    std::vector<mm::PbrDrawItem> draws_;
    std::vector<Bucket> buckets_;
    std::vector<Tile> tiles_;
    size_t propItems_ = 0, terrainItems_ = 0;
};

}  // namespace game
