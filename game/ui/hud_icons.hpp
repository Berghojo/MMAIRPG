#pragma once
#include "game/sim/stat_boost.hpp"
// HUD glyphs (role emblems, basic attack, dodge, death) built from 2D signed distance primitives into a one-row
// RGBA atlas: white with a top-lit gradient, alpha = coverage, tinted per use. The skills themselves have bespoke
// painted icons (game/content/skill_icons.*). GPU-free and deterministic so it can be tested.
#include <cstdint>
#include <vector>

namespace game {

enum class HudIcon : uint8_t { Guard, Heal, Attack, Dodge, Skull, Radiation, Clock, Crosshair, Burst, Heart, Count };
inline constexpr int HUD_ICONS = int(HudIcon::Count);

struct HudIconAtlas {
    int cell = 0;  // px per icon (square), icons side by side in one row
    int width = 0, height = 0;
    std::vector<uint8_t> rgba;
    /** Texture coordinates of an icon: u0 v0 u1 v1. */
    void uv(HudIcon i, float out[4]) const {
        out[0] = float(int(i) * cell) / float(width), out[1] = 0;
        out[2] = float(int(i) * cell + cell) / float(width), out[3] = 1;
    }
};

HudIconAtlas bakeHudIcons(int cell = 96);
HudIcon statIcon(HeroStat stat);

}  // namespace game
