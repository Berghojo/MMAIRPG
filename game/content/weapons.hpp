#pragma once
// Hand-modelled weapons and shields (hard-surface kit, engine/render/hardsurface.hpp).
//
// Each model is one closed mesh per material slot, in the frame it is held in:
//   weapons: the hand frame, grip along +Z through (0, -0.06, z), blade / head towards +Z, edge towards -Y;
//   shields: the left forearm frame, board facing +X (side sx = +1; -1 mirrors).
// Pure functions (no GPU), so tests can check them and the sculptor only attaches the result.
#include <array>

#include "engine/render/hardsurface.hpp"
#include "game/content/appearance.hpp"

namespace game {

struct ModelParts {
    std::array<mm::hs::Soup, SLOT_COUNT> slot;
    mm::hs::Soup& operator[](int s) { return slot[size_t(s)]; }
    const mm::hs::Soup& operator[](int s) const { return slot[size_t(s)]; }
    size_t triangles() const;
};

ModelParts modelWeapon(Weapon w);
ModelParts modelOffhand(Offhand o, float sx = 1.0f);

}  // namespace game
