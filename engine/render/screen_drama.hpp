#pragma once
#include "engine/core/vecmath.hpp"

namespace mm {

/** What the player's own blows and rushes do to the whole picture (`TONEMAP_FS`). */
struct ScreenDrama {
    float streaks = 0;     // 0..1 speed lines at the edge
    float blur = 0;        // 0..1 smear towards the focus
    Vec3 focus;            // world point the lines run to
    float stillness = 0;   // 0..1 the colours freeze, only ice keeps its own
    float drawing = 0;     // changes whenever the lines are drawn anew
    bool any() const { return streaks > 0.01f || blur > 0.01f; }
};

}  // namespace mm
