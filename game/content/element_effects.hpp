#pragma once
#include <vector>

#include "engine/render/effect_shape.hpp"
#include "game/sim/classes.hpp"

namespace game {

using mm::Element;

/** The element a class fights with. */
Element elementOf(ClassId cls);
/** The element of one of the paths behind the first three. */
Element elementalPath(ClassId cls, int direction);
struct ElementColours {
    mm::Vec3 tone, light;
};
ElementColours elementColours(Element element);

/** Whom the circles of an ability wrap around. */
struct CircledBody {
    mm::Vec3 feet;
    float scale = 1;
};

/** Turns every flat circle from `first` on into ribbons of the element streaming around the body (or the device) it belongs to; slashes take the element's colours. */
void embodyCircles(std::vector<mm::EffectShape>& shapes, size_t first, Element element, const CircledBody& body, float seconds);
constexpr int MOST_EMBODIED_CIRCLES = 6;

/** Two ribbons winding around a body while its ability runs; `strength` 0..1. */
void appendElementAura(std::vector<mm::EffectShape>& shapes, Element element, const CircledBody& body, float seconds, float strength);

constexpr float ELEMENT_BURST_SECONDS = 0.42f;
/** The element bursting out of a struck body, `age` in seconds. */
void appendElementBurst(std::vector<mm::EffectShape>& shapes, Element element, mm::Vec3 at, float strength, float seed, float age);

}  // namespace game
