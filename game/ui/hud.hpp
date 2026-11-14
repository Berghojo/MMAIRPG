#pragma once
#include <array>
#include <memory>
#include <string>
#include <vector>

#include "engine/gfx/font.hpp"
#include "engine/gfx/sprite_batch.hpp"
#include "engine/gfx/texture.hpp"
#include "engine/world/fov.hpp"
#include "engine/world/world.hpp"

namespace game {

struct MapDot {
    int x, y;
    uint32_t color;  // packed RGBA
};

/** In-engine HUD: debug stats, chat log + input line, minimap, controls. Screen-space. */
class Hud {
public:
    Hud();

    void addLog(std::string text, uint32_t color = 0xffd8e4e8u);
    void setStats(std::vector<std::string> lines) { stats_ = std::move(lines); }
    void updateMinimap(mm::World& world, const mm::FieldOfView& fov, int cx, int cy, const std::array<uint32_t, 256>& colors,
                       const std::vector<MapDot>& dots);
    /** Draws in screen pixels; `white` is a UV rect of a white texel area in `tex`. */
    void draw(mm::SpriteBatch& batch, const mm::PixelFont& font, const mm::Texture& tex, const mm::UvRect& white, int w, int h,
              int scale);

    bool showStats = true;
    bool visible = true;
    bool chatActive = false;
    std::string chatInput;

private:
    struct LogLine {
        std::string text;
        uint32_t color;
    };
    static constexpr int MAP = 160;
    std::vector<std::string> stats_;
    std::vector<LogLine> log_;
    std::vector<uint32_t> mapPixels_;
    std::unique_ptr<mm::Texture> map_;
};

}  // namespace game
