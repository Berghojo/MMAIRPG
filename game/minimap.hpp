#pragma once
// MINIMAP: round brass-rimmed map in the top-right HUD corner. The static layers (open world: hillshade +
// city; Undercity: rooms and corridors) are baked once at load (game/content/minimap_map.*) into two
// textures; per frame one masked quad samples the active one with the view rotation in its fragment
// shader, and the markers (player arrow, party, hostiles, vendors, lift, boss hall) go through the HUD's
// SpriteBatch from a small icon atlas. No per-frame heap allocation.
#include <memory>

#include "engine/gfx/font.hpp"
#include "engine/gfx/gl.hpp"
#include "engine/gfx/shader.hpp"
#include "engine/gfx/sprite_batch.hpp"
#include "engine/gfx/texture.hpp"
#include "game/content/minimap_map.hpp"

namespace mm {
class JobSystem;
struct Heightfield;
}  // namespace mm

namespace game {

struct CityPlan;
class WorldSim;
class NpcSim;

class Minimap {
public:
    /** Bakes both layers and uploads them (`quad` = the renderer's unit quad buffer). */
    Minimap(mm::JobSystem& jobs, const mm::Heightfield& hf, const CityPlan& city, const DungeonLayout& dungeon, mm::gl::GLuint quad);
    ~Minimap();
    Minimap(const Minimap&) = delete;
    Minimap& operator=(const Minimap&) = delete;

    /** M: north-up instead of turning with the camera. */
    void toggleNorthUp() { northUp_ = !northUp_; }
    bool northUp() const { return northUp_; }

    /** Draws inside an open SpriteBatch (begin() called, HUD camera = screen pixels). Flushes the batch once
     *  for its own quad, then queues the markers on it. `npcs` may be null. */
    void draw(mm::SpriteBatch& batch, const mm::PixelFont& font, float s, int w, int h, float cameraYaw, const WorldSim& sim,
              const NpcSim* npcs);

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
