#pragma once
#include <optional>
#include <string>
#include <vector>

#include "engine/render/effect_shape.hpp"
#include "engine/render/screen_drama.hpp"
#include "game/content/ability_effects.hpp"
#include "game/sim/world_sim.hpp"

namespace game {

/** The element that flows through a hero right now, from a running ability or a buff that lasts. */
struct ElementSurge {
    mm::Element element = mm::Element::Storm;
    float share = 0;  // 0..1
};
std::optional<ElementSurge> surgeOf(const Actor& hero);
std::optional<mm::Element> elementNamed(const std::string& name);

/** Lets the element creep over the camera glass and off again; another element waits until the old one has gone. Picture only. */
class ElementalLens {
public:
    void advance(float dt, const std::optional<ElementSurge>& surge);
    const mm::ElementalGlass& glass() const { return glass_; }

private:
    mm::ElementalGlass glass_;
    float surges_ = 0;
};

/** The element on the body itself: arcs that leap over it, flames, cold mist, water. Stays below the face. */
void appendElementalAura(const mm::ElementalGlass& surge, float time, const EffectAnchor& anchor, std::vector<mm::EffectShape>& out);

}  // namespace game
