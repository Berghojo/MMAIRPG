#pragma once
#include <array>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#include "engine/gfx/font.hpp"
#include "engine/gfx/sprite_batch.hpp"
#include "engine/gfx3d/camera3d.hpp"
#include "engine/gfx3d/chunk_mesher.hpp"
#include "engine/gfx3d/particles3d.hpp"
#include "engine/gfx3d/renderer3d.hpp"
#include "engine/net/interpolation.hpp"
#include "engine/platform/window.hpp"
#include "engine/world/fov.hpp"
#include "game/content/art.hpp"
#include "game/content/tiles.hpp"
#include "game/sim/local_server.hpp"
#include "game/ui/hud.hpp"

namespace game {

struct GameOptions {
    uint32_t seed = 1337;
    std::string name = "Held";
};

/** 3D client: prediction for the own player, interpolation for everyone else, rendering. */
class Game {
public:
    Game(mm::Window& window, GameOptions opts);

    void update(double dt);
    void render(double frameDt);

    // debug / screenshot helpers
    void teleport(int x, int z);
    /** 0 = midnight, 0.25 = sunrise, 0.5 = noon, 0.75 = sunset. */
    void setTimeOfDay(double t);
    void setCamera(float yawDegrees, float distance);
    Hud& hud() { return hud_; }

private:
    struct Player {
        std::string name;
        int x = 0, z = 0, fromX = 0, fromZ = 0;
        double t = 1;
        int dx = 0, dz = 1;  // facing tile direction
        float facing = 0, walkPhase = 0, move = 0;
        int hp = 30, maxHp = 30;
        double attackCd = 0, lunge = 0;
    };
    struct RemoteView {  // client-side presentation state per remote entity
        double y = 0, lastX = 0, lastZ = 0;
        float facing = 0, walkPhase = 0, move = 0;
        bool init = false;
    };
    struct FloatingText {
        double x, y, z;
        std::string text;
        uint32_t color;
        double age = 0;
    };
    struct Bubble {
        std::string text;
        double age = 0;
    };

    void processMessages();
    void onMessage(mm::ServerMessage& m);
    void recomputeFov();
    void updatePlayer(double dt);
    void updateChat();
    void updateRemoteViews(double dt);
    const mm::InterpolatedEntity* monsterAt(int x, int z) const;
    bool cameraOccluded(float pitch);
    void dig();
    void placeTorch();
    void changeTile(int x, int z, uint8_t tile);
    void burst(double x, double y, double z, uint8_t r, uint8_t g, uint8_t b, int n);
    bool visibleEntity(const mm::InterpolatedEntity& e) const;
    double timeOfDay() const;
    mm::Environment environment(double& daylight) const;
    void playerPos(double& x, double& y, double& z) const;
    void drawScreenUi(mm::SpriteBatch& batch, double px, double py, double pz);
    int uiScale() const;

    mm::Window& window_;
    GameOptions opts_;
    mm::TileRegistry registry_;
    TileIds T;
    std::unique_ptr<mm::World> world_;
    mm::SpriteAtlas atlas_;
    std::unique_ptr<mm::ChunkMesher> mesher_;
    std::unique_ptr<mm::Renderer3D> renderer_;
    std::unique_ptr<mm::Texture> uiAtlas_;
    std::unique_ptr<mm::SpriteBatch> batch_;
    mm::PixelFont font_;
    mm::ParticleSystem3D particles_;
    mm::FieldOfView fov_{24};
    mm::SnapshotInterpolator interp_{0.12};
    std::unordered_map<int, mm::InterpolatedEntity> remote_;
    std::unordered_map<int, RemoteView> views_;
    Hud hud_;
    LocalServer server_;
    LocalClient& conn_;
    std::array<uint32_t, 256> mapColors_{};
    mm::Camera3D camera_;
    mm::Camera2D uiCamera_;
    mm::Rng fx_{12345};
    std::array<Palette, ADVENTURER_VARIANTS> adventurers_{};

    int playerId_ = -1;
    Player player_;
    std::unordered_map<int, double> flash_;
    std::unordered_map<int, Bubble> bubbles_;
    std::vector<FloatingText> texts_;
    double clock_ = 0, dayOffset_ = 0, timeScale_ = 1, mapTimer_ = 0, unloadTimer_ = 0;
    float yawTarget_ = 0, distanceTarget_ = 15;
    std::vector<mm::Light3D> lights_, tileLights_;
    std::vector<mm::BoxInstance> boxes_;
    std::vector<mm::ParticleInstance> particleInstances_;
};

}  // namespace game
