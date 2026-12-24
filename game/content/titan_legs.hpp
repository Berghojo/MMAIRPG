#pragma once
#include "engine/core/vecmath.hpp"

namespace game {

struct TitanLeg {
    mm::Vec3 hip, knee, ankle;
    mm::Mat4 thigh, shin, foot;
};

struct TitanLegStance {
    mm::Vec3 hip, ground;
    float yaw = 0;
    float thigh = 20, shin = 20, ankle = 5;
    mm::Vec3 kneeTowards{0, 0, 1};
    float toeDrop = 0;
};

TitanLeg bendTitanLeg(const TitanLegStance& stance);

}
