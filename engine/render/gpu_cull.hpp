#pragma once
// Shared plumbing of the GPU-driven instance culling (vegetation, city props): the camera plus the shadow
// cascades as up to MAX views, each a frustum (<= 6 planes) and a distance cap, uploaded as uniforms.
#include "engine/core/vecmath.hpp"
#include "engine/gfx/shader.hpp"

namespace mm {

struct CullViews {
    static constexpr int MAX = 5;  // camera + 4 shadow cascades
    Frustum frustum[MAX];
    float maxDist[MAX] = {};
    int count = 0;
};

namespace glsl {
/** Uniforms + `cullSphere(view, centre, radius)` for a culling compute shader (after #version). */
inline constexpr const char* CULL_VIEWS = R"(
uniform vec4 u_planes[30];
uniform int u_planeCount[5];
uniform float u_viewMax[5];
uniform int u_viewCount;
uniform vec3 u_cam;
bool cullSphere(int v, vec3 c, float r) {  // true = visible in view v (ignores the distance cap)
  for (int p = 0; p < u_planeCount[v]; p++) {
    vec4 pl = u_planes[v * 6 + p];
    if (dot(pl.xyz, c) + pl.w < -r) return false;
  }
  return true;
}
)";
}  // namespace glsl

/** Binds `s` and sets the CULL_VIEWS uniforms. */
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
        .setVec3("u_cam", cam.x, cam.y, cam.z);
}

}  // namespace mm
