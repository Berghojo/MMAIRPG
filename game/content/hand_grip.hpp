#pragma once
#include <array>

#include "engine/core/math.hpp"
#include "game/content/appearance.hpp"

namespace game {

/** Where a held grip lies in the hand's frame, away from the grip axis the weapons are modelled around: in the closed fingers in front of the palm. */
constexpr mm::Vec3 gripInPalm(int side) { return {side == 0 ? -0.029f : 0.029f, -0.029f, 0.0f}; }

/** How far the fingers of the left and right hand are closed, 0 = open. */
inline std::array<float, 2> gripOf(const Appearance& look) {
    constexpr float FULL = 1.0f, CRADLING = 0.55f, READY = 0.35f, RELAXED = 0.18f;
    const Weapon weapon = look.weapon();
    const Offhand offhand = look.offhand();
    if (weapon == Weapon::None && offhand == Offhand::None) return {RELAXED, RELAXED};
    const float right = weapon == Weapon::None ? READY : FULL;
    if (offhand != Offhand::None || weapon == Weapon::GreatKatana) return {FULL, right};
    return {weapon == Weapon::Rifle ? CRADLING : READY, right};
}

}  // namespace game
