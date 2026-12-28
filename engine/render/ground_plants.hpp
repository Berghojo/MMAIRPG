#pragma once
#include <functional>

#include "engine/core/vecmath.hpp"

namespace mm {

/** Ground height and kind of plant (index into the looks, 0 = bare) at one point. */
struct PlantSpot {
    float height = 0.0f, plant = 0.0f;
};
using PlantSampler = std::function<PlantSpot(float x, float z)>;

/** One kind of ground plant as the grass shaders read it. */
struct PlantLook {
    float density = 0.0f, height = 0.0f, width = 1.0f, patchiness = 0.0f;
    Vec3 root;
    float glow = 0.0f;
    Vec3 tip;
    float rowDistance = 0.0f;
    Vec3 dry;
    float dryShare = 0.0f;
    Vec3 bloom;
    float bloomShare = 0.0f;
};
inline constexpr int PLANT_LOOK_ROWS = 5;
static_assert(sizeof(PlantLook) == PLANT_LOOK_ROWS * sizeof(Vec4));
inline constexpr int MOST_PLANT_LOOKS = 8;

}  // namespace mm
