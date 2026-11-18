#pragma once
// Procedural HUD icons: one emblem per SkillEffect plus dodge and basic attack, built from 2D signed distance
// primitives into a one-row RGBA atlas (white with a top-lit gradient, alpha = coverage). The client tints them
// per class / role. GPU-free and deterministic so it can be tested.
#include <cstdint>
#include <vector>

#include "game/sim/classes.hpp"

namespace game {

enum class HudIcon : uint8_t {
    // SkillEffect order first (iconFor relies on it)
    Taunt, Guard, Charge, Vent, Heal, HealArea, Shot, Leap, Spin, Bleed, Empower, Grenade, BackJump,
    Pull, Stun, Intercept, Regen, Revive, Consume, Execute, Barrage, ThreatDrop,
    Dodge, Attack, Skull, Count
};
inline constexpr int HUD_ICONS = int(HudIcon::Count);

HudIcon iconFor(SkillEffect e);

struct IconAtlas {
    int cell = 0;  // px per icon (square), icons side by side in one row
    int width = 0, height = 0;
    std::vector<uint8_t> rgba;
    /** Texture coordinates of an icon: u0 v0 u1 v1. */
    void uv(HudIcon i, float out[4]) const {
        out[0] = float(int(i) * cell) / float(width), out[1] = 0;
        out[2] = float(int(i) * cell + cell) / float(width), out[3] = 1;
    }
};

IconAtlas bakeHudIcons(int cell = 96);

}  // namespace game
