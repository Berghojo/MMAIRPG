#pragma once
#include <algorithm>
#include <string>

#include "engine/core/vecmath.hpp"

namespace mm {

inline constexpr float SURFACE_FRAME_POLE_GUARD = 1e-4f;

struct SurfaceFrame {
    Vec3 tangent, bitangent;
};

inline SurfaceFrame surfaceFrameFromNormal(Vec3 n) {
    const float a = 1.0f / std::max(1.0f - n.y, SURFACE_FRAME_POLE_GUARD);
    const float b = -n.x * n.z * a;
    return {{b, n.z, 1.0f - n.z * n.z * a}, {1.0f - n.x * n.x * a, n.x, b}};
}

inline Vec3 rotateByAxes(Vec3 axisX, Vec3 axisY, Vec3 v) {
    const Vec3 ax = normalize(axisX);
    const Vec3 ay = normalize(axisY - ax * dot(ax, axisY));
    return ax * v.x + ay * v.y + cross(ax, ay) * v.z;
}

inline Vec3 muscledNormal(Vec3 worldNormal, Vec3 axisX, Vec3 axisY, Vec3 bindNormal, Vec3 relief) {
    const SurfaceFrame frame = surfaceFrameFromNormal(bindNormal);
    const Vec3 bindOffset = frame.tangent * relief.x + frame.bitangent * relief.y;
    return normalize(worldNormal * relief.z + rotateByAxes(axisX, axisY, bindOffset));
}

inline const std::string SURFACE_FRAME_GLSL = R"(
vec3 offsetInSurfaceFrame(vec3 n, vec2 slope) {
  float a = 1.0 / max(1.0 - n.y, 1e-4);
  float b = -n.x * n.z * a;
  vec3 tangent = vec3(b, n.z, 1.0 - n.z * n.z * a);
  vec3 bitangent = vec3(1.0 - n.x * n.x * a, n.x, b);
  return tangent * slope.x + bitangent * slope.y;
}

mat3 rotationFromAxes(vec3 axisX, vec3 axisY) {
  vec3 ax = normalize(axisX);
  vec3 ay = normalize(axisY - ax * dot(ax, axisY));
  return mat3(ax, ay, cross(ax, ay));
}

vec3 muscledNormal(vec3 worldNormal, vec3 axisX, vec3 axisY, vec3 bindNormal, vec3 relief) {
  return normalize(worldNormal * relief.z + rotationFromAxes(axisX, axisY) * offsetInSurfaceFrame(bindNormal, relief.xy));
}
)";

}
