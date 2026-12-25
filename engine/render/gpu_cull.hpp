#pragma once
// Shared plumbing of the GPU-driven instance culling (vegetation, city props): the camera plus the shadow
// cascades as up to MAX views, each a frustum (<= 6 planes) and a distance cap, uploaded as uniforms.
#include "engine/core/vecmath.hpp"
#include "engine/gfx/shader.hpp"

namespace mm {

struct CullViews {
    static constexpr int MAX = 5;
    Frustum frustum[MAX];
    float maxDist[MAX] = {};
    int count = 0;
    uint32_t activeMask = (1u << MAX) - 1u;
};

namespace glsl {
inline constexpr const char* CULL_VIEWS = R"(
uniform vec4 u_planes[30];
uniform int u_planeCount[5];
uniform float u_viewMax[5];
uniform int u_viewCount;
uniform int u_viewMask;
uniform vec3 u_cam;
bool viewActive(int v) { return ((u_viewMask >> v) & 1) != 0; }
bool cullSphere(int v, vec3 c, float r) {
  for (int p = 0; p < u_planeCount[v]; p++) {
    vec4 pl = u_planes[v * 6 + p];
    if (dot(pl.xyz, c) + pl.w < -r) return false;
  }
  return true;
}
)";
}  // namespace glsl

inline void setCullViews(Shader& s, const CullViews& v, Vec3 cam) {
    float planes[CullViews::MAX * 6 * 4] = {};
    int counts[CullViews::MAX] = {};
    for (int i = 0; i < v.count; ++i) {
        counts[i] = v.frustum[i].count;
        for (int p = 0; p < counts[i]; ++p) {
            const Vec4& pl = v.frustum[i].planes[size_t(p)];
            float* d = &planes[(i * 6 + p) * 4];
            d[0] = pl.x, d[1] = pl.y, d[2] = pl.z, d[3] = pl.w;
        }
    }
    s.use()
        .setVec4Array("u_planes", planes, CullViews::MAX * 6)
        .setIntArray("u_planeCount", counts, CullViews::MAX)
        .setFloatArray("u_viewMax", v.maxDist, CullViews::MAX)
        .setInt("u_viewCount", v.count)
        .setInt("u_viewMask", int(v.activeMask))
        .setVec3("u_cam", cam.x, cam.y, cam.z);
}

}  // namespace mm
