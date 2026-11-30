#pragma once
// MINIMAP: round brass-rimmed map in the top-right HUD corner. The static layers (open world: hillshade +
// city; Undercity: rooms and corridors) are baked once at load (game/content/minimap_map.*) into two
// textures; per frame one masked quad samples the active one with the view rotation in its fragment
// shader, and the markers (player arrow, party, hostiles, vendors, lift, boss hall) go through the HUD's
// SpriteBatch from a small icon atlas. No per-frame heap allocation.
#include <memory>

#include "engine/gfx/gl.hpp"
#include "engine/gfx/shader.hpp"
#include "engine/gfx/sprite_batch.hpp"
#include "engine/gfx/texture.hpp"
#include "game/content/minimap_map.hpp"

namespace mm {
class JobSystem;
struct Heightfield;
class MeshCollisionBvh;
}

namespace game {

namespace hud {
struct Kit;
}
struct CityPlan;
class WorldSim;
class NpcSim;

class Minimap {
public:
    /** Bakes both layers and uploads them (`quad` = the renderer's unit quad buffer). */
    Minimap(mm::JobSystem& jobs, const mm::Heightfield& hf, const CityPlan& city, const DungeonLayout& dungeon, mm::gl::GLuint quad,
            const mm::MeshCollisionBvh* authoredCol = nullptr, mm::Vec2 authoredCentre = {});
    ~Minimap();
    Minimap(const Minimap&) = delete;
    Minimap& operator=(const Minimap&) = delete;

    /** M: north-up instead of turning with the camera. */
    void toggleNorthUp() { northUp_ = !northUp_; }
    bool northUp() const { return northUp_; }

    /** Draws inside an open SpriteBatch (begin() called, HUD camera = screen pixels). Flushes the batch once
     *  for its own quad, then queues the markers on it. `npcs` may be null. */
    void draw(const hud::Kit& K, int w, int h, float cameraYaw, const WorldSim& sim, const NpcSim* npcs);

    /** Boss arena of the current encounter as a panel (x, y, w, h in device px): floor pieces (announced and
     *  fallen ones marked), live sites, boss and party. Inside an open SpriteBatch; no-op outside a raid. */
    void drawArena(const hud::Kit& K, const WorldSim& sim, float x, float y, float w, float h);

private:
    struct Layer {
        std::unique_ptr<mm::Texture> tex;
        float x0 = 0, z0 = 0, extentX = 1, extentZ = 1;
    };
    static Layer upload(MapImage& img, mm::TexFilter filter);

    const DungeonLayout& dungeon_;
    mm::Shader shader_;
    Layer world_, works_;
    std::unique_ptr<mm::Texture> icons_;
    mm::gl::GLuint vao_ = 0;
    RoomsSeen seen_{};
    int bossRoom_ = -1;
    bool wasInside_ = false;
    bool northUp_ = false;
    MapMarkers markers_;
};

}  // namespace game
