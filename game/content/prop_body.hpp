#pragma once
#include <optional>
#include <string>

#include "engine/world/authored_scene.hpp"

namespace game {

/** What stops a hero at a prop that the map lists as mere decoration: the whole piece, or only the poles or the trunk it stands on. */
struct PropBody {
    enum class Shape : uint8_t { Whole, Pole };
    Shape shape = Shape::Whole;
    float radius = 0, height = 0;
    float aside = 0;  // two poles this far left and right of the middle
    bool trunk = false;

    int poles() const { return shape == Shape::Whole ? 0 : aside > 0 ? 2 : 1; }
};

/** Nothing for whatever may be walked through: undergrowth, litter, cloth overhead, signs and furniture. */
std::optional<PropBody> bodyOfDecoration(const mm::AuthoredProp& prop);

}
