#pragma once
#include "engine/core/vecmath.hpp"

namespace mm {

/** An impact frame shows the scene as a drawing: light paper first, then the same drawing in reverse. */
enum class ImpactFrame { None, Paper, Ink };

/** What the player's own blows and rushes do to the whole picture (`TONEMAP_FS`). */
struct ScreenDrama {
    ImpactFrame impact = ImpactFrame::None;
    float slashAngle = 0;  // of the cut across an impact frame, radians
    float streaks = 0;     // 0..1 speed lines at the edge
    float blur = 0;        // 0..1 smear towards the focus
    Vec3 focus;            // world point the lines run to
    Vec3 accent{1, 1, 1};
    float stillness = 0;   // 0..1 the colours freeze, only ice keeps its own
    float drawing = 0;     // changes whenever the lines are drawn anew
    bool any() const { return impact != ImpactFrame::None || streaks > 0.01f || blur > 0.01f; }
};

}  // namespace mm
