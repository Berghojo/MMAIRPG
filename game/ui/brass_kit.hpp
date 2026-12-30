#pragma once
#include <string>

#include "engine/core/vecmath.hpp"
#include "game/ui/hero_menu.hpp"
#include "game/ui/hud_kit.hpp"

/** Brass and glass: what the large windows (workshop, legendary equipment) are built from. */
namespace game::hud::brass {

constexpr uint32_t BRASS = mm::packColor(150, 112, 58), BRASS_LIGHT = mm::packColor(222, 184, 112), BRASS_DARK = mm::packColor(62, 44, 24);
constexpr uint32_t WINDOW = mm::packColor(17, 15, 15, 244), WELL = mm::packColor(8, 8, 10, 235);

uint32_t packed(const mm::Vec3& colour, float level = 1);
void drawDisc(const Kit& K, float x, float y, float size, uint32_t fill, uint32_t border = 0, float width = 0, float gradient = 1);
void drawGlow(const Kit& K, float x, float y, float size, uint32_t colour, float softness);
void drawGear(const Kit& K, float x, float y, float size, int teeth, float turn, uint32_t colour);
void drawRivet(const Kit& K, float x, float y);
void drawEngravedFrame(const Kit& K, const HeroBox& box);
void drawWindow(const Kit& K, const HeroBox& box);

/** Text that flows down a column and stops at its bottom. */
struct TextColumn {
    const Kit& K;
    float x, y, w, bottom;
    bool measuring = false;

    void heading(const std::string& text, uint32_t colour = GOLD_DEEP);
    void line(const std::string& text, uint32_t colour, float size = 15);
    void bullet(const std::string& text, uint32_t colour, uint32_t mark);
    void gap(float px) { y += px * K.u; }
};

}  // namespace game::hud::brass
