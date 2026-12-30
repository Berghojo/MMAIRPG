#pragma once
#include "engine/core/vecmath.hpp"
#include "engine/render/effect_shape.hpp"

namespace mm {

/** What the player's own blows and rushes do to the whole picture (`TONEMAP_FS`). */
struct ScreenDrama {
    float blur = 0;        // 0..1 smear towards the focus
    Vec3 focus;            // world point the smear runs to
    float stillness = 0;   // 0..1 the colours freeze, only ice keeps its own
    bool any() const { return blur > 0.01f; }
};

/** The glass in front of the camera answers to the element the hero uses: frost, arcs, drops, soot (`ELEMENTAL_GLASS`). */
struct ElementalGlass {
    Element element = Element::Storm;
    float share = 0;  // 0..1 how far it has crept in from the edge
    float seed = 0;   // 0..1 drawn anew each time: where the edge is touched
};

}  // namespace mm
