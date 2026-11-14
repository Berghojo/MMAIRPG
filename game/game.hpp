#pragma once
#include <array>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#include "engine/gfx/font.hpp"
#include "engine/gfx/particles.hpp"
#include "engine/gfx/world_renderer.hpp"
#include "engine/net/interpolation.hpp"
#include "engine/platform/window.hpp"
#include "engine/world/fov.hpp"
#include "game/content/tiles.hpp"
#include "game/sim/local_server.hpp"
#include "game/ui/hud.hpp"

namespace game {

struct GameOptions {
    uint32_t seed = 1337;
    std::string name = "Held";
    int cssZoom = 3;
};

/** Client: prediction for the own player, interpolation for everyone else, rendering. */
class Game {
public:
    Game(mm::Window& window, GameOptions opts);

    void update(double dt);
    void render(double frameDt);

    // debug / screenshot helpers
    void teleport(int x, int y);
    /** 0 = midnight, 0.25 = sunrise, 0.5 = noon, 0.75 = sunset. */
    void setTimeOfDay(double t);
    void setZoom(int cssZoom);
    Hud& hud() { return hud_; }

private:
    struct Player {
        std::string name;
        int x = 0, y = 0, fromX = 0, fromY = 0;
        double t = 1;
        int facing = 1, fx = 0, fy = 1;
        int hp = 30, maxHp = 30;
        double attackCd = 0, lunge = 0, anim = 0;
    };
    struct FloatingText {
        double x, y;
        std::string text;
        uint32_t color;
        double age = 0;
    };
    struct Bubble {
        std::string text;
        double age = 0;
    };
    struct Sky {
        double daylight;
        std::array<float, 3> ambient;
        double hours;
    };

    void processMessages();
    void onMessage(mm::ServerMessage& m);
    void recomputeFov();
    void updatePlayer(double dt);
    void updateChat();
    const mm::InterpolatedEntity* monsterAt(int x, int y) const;
    void dig();
    void placeTorch();
    void changeTile(int x, int y, uint8_t tile);
    void burst(double x, double y, uint8_t r, uint8_t g, uint8_t b, int n);
    void dust(double x, double y);
    bool visibleEntity(const mm::InterpolatedEntity& e) const;
    Sky sky() const;
    void playerPixel(double& px, double& py) const;
    void drawEntities(mm::SpriteBatch& batch, double px, double py);
    void drawWorldOverlay(mm::SpriteBatch& batch, double px, double py);
    void drawScreenUi(mm::SpriteBatch& batch, double px, double py);
    int uiScale() const;

    mm::Window& window_;
    GameOptions opts_;
    mm::TileRegistry registry_;
    TileIds T;
    std::unique_ptr<mm::World> world_;
    mm::SpriteAtlas atlas_;
    std::unique_ptr<mm::WorldRenderer> renderer_;
    mm::PixelFont font_;
    mm::ParticleSystem particles_;
    mm::FieldOfView fov_{24};
    mm::SnapshotInterpolator interp_{0.12};
    std::unordered_map<int, mm::InterpolatedEntity> remote_;
    Hud hud_;
    LocalServer server_;
    LocalClient& conn_;
    std::array<uint32_t, 256> mapColors_{};
    mm::Camera2D camera_, uiCamera_;
    mm::Rng fx_{12345};

    int playerId_ = -1;
    Player player_;
    std::unordered_map<int, double> flash_;
    std::unordered_map<int, Bubble> bubbles_;
    std::vector<FloatingText> texts_;
    double clock_ = 0, dayOffset_ = 0, timeScale_ = 1, mapTimer_ = 0, unloadTimer_ = 0;
    std::vector<mm::PlacedLight> lights_, tileLights_;
};

}  // namespace game
