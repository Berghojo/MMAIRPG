#pragma once
#include "engine/core/vecmath.hpp"
#include "game/content/element_effects.hpp"

namespace game {

struct TrailLook {
    mm::Vec3 colour;
    bool glows;
    float size, seconds, gravity;
};

/** The element a hero moves with: that of the path whose form they wear, steam without a path. */
Element movementElement(ClassId cls, int form);
/** What a dodging or flying hero leaves behind in the air. */
TrailLook trailLook(Element element);
/** The coloured haze between the sparks of a glowing trail. */
TrailLook trailHaze(Element element);

}  // namespace game
