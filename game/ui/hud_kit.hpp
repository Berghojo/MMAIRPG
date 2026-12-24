#pragma once
// HUD look: palette, text roles and the drawing primitives every screen uses (panels, bars with a damage trail,
// keycaps, icons, ornaments). Client only (SpriteBatch + Font); sizes are given in 1080p pixels and scaled by
// `u`, so the HUD keeps its proportions from 720p to 4K. Everything goes through one SpriteBatch: text, panels
// and icons batch into a handful of draw calls.
#include <string_view>

#include "engine/core/math.hpp"
#include "engine/gfx/font.hpp"
#include "engine/gfx/sprite_batch.hpp"
#include "game/ui/hud_icons.hpp"

namespace game::hud {

// ---- palette (packed RGBA): warm brass and ivory on smoked glass
constexpr uint32_t TEXT = mm::packColor(238, 232, 218);
constexpr uint32_t DIM = mm::packColor(166, 160, 148);
constexpr uint32_t FAINT = mm::packColor(120, 116, 108);
constexpr uint32_t GOLD = mm::packColor(236, 194, 112);
constexpr uint32_t GOLD_DEEP = mm::packColor(176, 128, 62);
constexpr uint32_t HOSTILE = mm::packColor(232, 84, 62);
constexpr uint32_t GOOD = mm::packColor(120, 222, 130);
constexpr uint32_t HP = mm::packColor(206, 52, 42);
constexpr uint32_t HP_FRIEND = mm::packColor(92, 196, 92);
constexpr uint32_t BOSS = mm::packColor(196, 46, 56);
constexpr uint32_t CHIP = mm::packColor(255, 226, 168, 230);
constexpr uint32_t SHIELD = mm::packColor(214, 232, 255, 235);
constexpr uint32_t ENERGY = mm::packColor(236, 186, 72);
constexpr uint32_t AETHER = mm::packColor(86, 176, 255);
constexpr uint32_t STEAM = mm::packColor(148, 214, 232);
constexpr uint32_t PANEL = mm::packColor(14, 16, 21, 214);
constexpr uint32_t PANEL_EDGE = mm::packColor(214, 178, 116, 70);
constexpr uint32_t SHADOW = mm::packColor(0, 0, 0, 150);
constexpr uint32_t INK = mm::packColor(4, 4, 6, 230);  // text outlines

uint32_t withAlpha(uint32_t c, float a);  // replaces the alpha channel (a in 0..1, multiplied with the existing one)
uint32_t mix(uint32_t a, uint32_t b, float t);
uint32_t roleColor(int role);  // PartyRole: Tank blue, Healer green, Damage amber
HudIcon roleIcon(int role);

struct BarStyle {
    uint32_t fill = HP;
    uint32_t back = mm::packColor(18, 10, 10, 210);
    float radius = 3;          // 1080p px
    float gradient = 0.62f;    // bottom darkening of the fill
    int segments = 0;          // > 1: notches that split the bar (energy pips, boss phases)
    bool frame = true;         // dark rim + soft shadow
};

/** Smoothed "damage trail" of a bar: the chip that lags behind the health after a hit. */
struct Trail {
    int id = 0;
    float shown = 1, hold = 0;
    int frame = 0;  // last HUD frame it was updated in
    /** Moves toward `k`: rises at once (heals), falls after a short hold; returns the chip's fraction. */
    float update(float k, float dt);
};

struct Kit {
    mm::SpriteBatch& b;
    const mm::Font& font;
    const mm::Texture& icons;      // HUD glyphs (game/ui/hud_icons.*)
    const HudIconAtlas& iconInfo;
    float u = 1;  // device px per 1080p px

    float px(float v) const { return v * u; }

    // ---- text roles (size in 1080p px)
    mm::TextStyle title(float size, uint32_t c = GOLD) const;    // Display: names, titles, banners
    mm::TextStyle label(float size, uint32_t c = TEXT) const;    // Bold capitals with tracking
    mm::TextStyle body(float size, uint32_t c = TEXT) const;     // Body text
    mm::TextStyle number(float size, uint32_t c = TEXT) const;   // Bold, outlined (on bars and slots)
    float text(std::string_view s, float x, float y, const mm::TextStyle& st) const { return font.draw(b, s, x, y, st); }
    float measure(std::string_view s, const mm::TextStyle& st) const { return font.measure(s, st); }

    // ---- primitives (x, y, w, h in device px)
    /** Smoked-glass panel: soft drop shadow, vertical gradient, thin brass edge; `accent` != 0 draws a top line. */
    void panel(float x, float y, float w, float h, uint32_t accent = 0, float alpha = 1) const;
    /** Health-style bar; `chip` >= 0 draws the lagging damage trail, `shield` an absorb overlay on top. */
    void bar(float x, float y, float w, float h, float k, const BarStyle& st, float chip = -1, float shield = 0) const;
    /** A key cap ("E", "LMB"), top-left at (x, y), `h` tall; returns its width. */
    float keycap(std::string_view key, float x, float y, float h, uint32_t textColor = TEXT) const;
    float keycapWidth(std::string_view key, float h) const;
    void icon(HudIcon i, float cx, float cy, float size, uint32_t color) const;
    /** Soft glow around a box (selection, ready flash). */
    void glow(float x, float y, float w, float h, uint32_t color, float spread, float radius = 6) const;
    void diamond(float cx, float cy, float size, uint32_t color, uint32_t border = 0) const;
    /** Line that fades out at both ends, with a small diamond in the middle (titles, banners). */
    void ornament(float cx, float y, float w, uint32_t color) const;
    /** Horizontal band across the screen behind banners. */
    void band(float y, float h, float screenW, float alpha) const;
    /** Dark rounded pill behind floating labels. */
    void pill(float x, float y, float w, float h, float alpha = 1) const;
    void steamTachometer(float cx, float cy, float radius, float fraction, float minFraction, bool boosting,
                         bool replenishing = false) const;
};

}  // namespace game::hud
