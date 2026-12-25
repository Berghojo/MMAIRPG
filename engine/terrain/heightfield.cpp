#include "engine/terrain/heightfield.hpp"

#include <algorithm>
#include <cmath>

#include "engine/core/rng.hpp"

namespace mm {
namespace {

// NOTE: keep in sync with the GLSL version below (same operations, same order).
inline uint32_t hash2u(int32_t x, int32_t y) {
    uint32_t h = (uint32_t(x) * 1597334677u) ^ (uint32_t(y) * 3812015801u);
    h ^= h >> 16;
    h *= 0x7feb352du;
    h ^= h >> 15;
    h *= 0x846ca68bu;
    h ^= h >> 16;
    return h;
}

inline float hash01(int32_t x, int32_t y) { return float(hash2u(x, y) >> 8) * (1.0f / 16777216.0f); }

struct N3 {
    float v, dx, dy;
};

/** Value noise in [-1,1] with analytic derivatives (quintic interpolation). */
inline N3 noised(float px, float py) {
    const float fx0 = std::floor(px), fy0 = std::floor(py);
    const int32_t ix = int32_t(fx0), iy = int32_t(fy0);
    const float fx = px - fx0, fy = py - fy0;
    const float ux = fx * fx * fx * (fx * (fx * 6.0f - 15.0f) + 10.0f);
    const float uy = fy * fy * fy * (fy * (fy * 6.0f - 15.0f) + 10.0f);
    const float dux = 30.0f * fx * fx * (fx * (fx - 2.0f) + 1.0f);
    const float duy = 30.0f * fy * fy * (fy * (fy - 2.0f) + 1.0f);
    const float a = hash01(ix, iy), b = hash01(ix + 1, iy), c = hash01(ix, iy + 1), d = hash01(ix + 1, iy + 1);
    const float k0 = a, k1 = b - a, k2 = c - a, k4 = a - b - c + d;
    return {-1.0f + 2.0f * (k0 + k1 * ux + k2 * uy + k4 * ux * uy), 2.0f * dux * (k1 + k4 * uy), 2.0f * duy * (k2 + k4 * ux)};
}

inline float smooth01(float e0, float e1, float x) {
    float t = (x - e0) / (e1 - e0);
    t = t < 0 ? 0 : (t > 1 ? 1 : t);
    return t * t * (3.0f - 2.0f * t);
}

inline float plateauTerrace(float u) {
    return std::floor(u) + smooth01(0.32f, 0.68f, u - std::floor(u));
}

}

Vec2 Heightfield::seedOffset() const {
    return {float(hash2u(int32_t(seed), 17) % 20000u) - 10000.0f, float(hash2u(int32_t(seed), 91) % 20000u) - 10000.0f};
}

float Heightfield::evalPlateau(const Plateau& pl, float x, float z) {
    if (pl.tierStep == 0.0f && pl.crossAmp == 0.0f) return pl.height;
    const float span = std::max(pl.tierSpan, 10.0f);
    const float dx = x - pl.focusX, dz = z - pl.focusZ;
    const float cross = std::clamp(plateauTerrace((dx * (-pl.dirZ) + dz * pl.dirX) / (span * 1.35f)), -1.0f, 1.0f) * pl.crossAmp;
    if (pl.mode > 1.5f) return pl.height + std::clamp(plateauTerrace(std::sqrt(dx * dx + dz * dz) / span), 0.0f, 2.5f) * pl.tierStep + cross;
    if (pl.mode > 0.5f) return pl.height + (2.0f - std::clamp(plateauTerrace(std::sqrt(dx * dx + dz * dz) / span), 0.0f, 2.0f)) * pl.tierStep + cross;
    const float u = (dx * pl.dirX + dz * pl.dirZ) / span;
    return pl.height + std::clamp(plateauTerrace(u), -0.5f, 3.0f) * pl.tierStep + cross;
}

float Heightfield::plateauElevation(float x, float z) const {
    return evalPlateau(plateau, x, z);
}

float Heightfield::plateauMask(float x, float z) const {
    if (plateau.blend <= 0.0f) return 0.0f;
    const float dx = std::max(std::max(plateau.x0 - x, x - plateau.x1), 0.0f);
    const float dz = std::max(std::max(plateau.z0 - z, z - plateau.z1), 0.0f);
    return 1.0f - smooth01(0.0f, plateau.blend, std::sqrt(dx * dx + dz * dz));
}

float Heightfield::basinMask(float x, float z) const {
    if (basin.blend <= 0.0f) return 0.0f;
    const float dx = std::max(std::max(basin.x0 - x, x - basin.x1), 0.0f);
    const float dz = std::max(std::max(basin.z0 - z, z - basin.z1), 0.0f);
    return 1.0f - smooth01(0.0f, basin.blend, std::sqrt(dx * dx + dz * dz));
}

float Heightfield::height(float x, float z, int octaves) const {
    const float b = basinMask(x, z);
    if (b >= 1.0f) return basin.depth;
    const float m = plateauMask(x, z);
    const float h = m >= 1.0f ? plateauElevation(x, z) : naturalHeight(x, z, octaves) * (1.0f - m) + plateauElevation(x, z) * m;
    return h * (1.0f - b) + basin.depth * b;
}

float Heightfield::naturalHeight(float x, float z, int octaves) const {
    const Vec2 so = seedOffset();
    x += so.x;
    z += so.y;
    float px = x * 0.0019f, py = z * 0.0019f;
    float a = 0.0f, b = 1.0f, dx = 0.0f, dy = 0.0f;
    for (int i = 0; i < octaves; ++i) {
        const N3 n = noised(px, py);
        dx += n.dx;
        dy += n.dy;
        a += b * n.v / (1.0f + dx * dx + dy * dy);
        b *= 0.5f;
        const float qx = 0.8f * px + 0.6f * py, qy = -0.6f * px + 0.8f * py;
        px = qx * 2.0f;
        py = qy * 2.0f;
    }
    const float cont = noised(x * 0.00031f + 13.7f, z * 0.00031f - 4.1f).v;
    const float mountain = smooth01(-0.1f, 0.55f, cont);
    return 6.0f + cont * 38.0f + a * (18.0f + mountain * 190.0f);
}

float Heightfield::forest(float x, float z) const {
    const float m = plateauMask(x, z);  // no forest on the city ground or its fringe
    const float keep = 1.0f - m * m * (3.0f - 2.0f * m);
    const Vec2 so = seedOffset();
    x += so.x;
    z += so.y;
    const float a = noised(x * 0.0042f + 71.3f, z * 0.0042f - 12.9f).v;
    const float b = noised(x * 0.017f - 5.1f, z * 0.017f + 33.7f).v;
    return smooth01(0.0f, 0.38f, a + b * 0.25f) * keep;
}

Vec3 Heightfield::normal(float x, float z, float eps, int octaves) const {
    const float hx = height(x + eps, z, octaves) - height(x - eps, z, octaves);
    const float hz = height(x, z + eps, octaves) - height(x, z - eps, octaves);
    return normalize(Vec3{-hx, 2.0f * eps, -hz});
}

const std::string& Heightfield::glsl() {
    static const std::string src = R"(
// ---- terrain height function (mirrors engine/terrain/heightfield.cpp) ----
layout(std140, binding = 5) uniform Plateau {
  vec4 u_plateauRect;
  vec4 u_plateauParam;
  vec4 u_basinRect;
  vec4 u_basinParam;
  vec4 u_plateauAxis;
};
float plateauTerrace(float u) {
  float f = fract(u);
  return floor(u) + smoothstep(0.32, 0.68, f);
}
float plateauElevation(vec2 xz) {
  float stepH = u_plateauParam.z;
  float crossAmp = u_basinParam.z;
  if (stepH == 0.0 && crossAmp == 0.0) return u_plateauParam.x;
  float span = max(u_plateauParam.w, 10.0);
  vec2 d = xz - u_plateauAxis.zw;
  float cross = clamp(plateauTerrace((d.x * (-u_plateauAxis.y) + d.y * u_plateauAxis.x) / (span * 1.35)), -1.0, 1.0) * crossAmp;
  float mode = u_basinParam.w;
  if (mode > 1.5) return u_plateauParam.x + clamp(plateauTerrace(length(d) / span), 0.0, 2.5) * stepH + cross;
  if (mode > 0.5) return u_plateauParam.x + (2.0 - clamp(plateauTerrace(length(d) / span), 0.0, 2.0)) * stepH + cross;
  float u = dot(d, u_plateauAxis.xy) / span;
  return u_plateauParam.x + clamp(plateauTerrace(u), -0.5, 3.0) * stepH + cross;
}
float plateauMask(vec2 xz) {
  if (u_plateauParam.y <= 0.0) return 0.0;
  float dx = max(max(u_plateauRect.x - xz.x, xz.x - u_plateauRect.z), 0.0);
  float dz = max(max(u_plateauRect.y - xz.y, xz.y - u_plateauRect.w), 0.0);
  return 1.0 - smoothstep(0.0, u_plateauParam.y, sqrt(dx * dx + dz * dz));
}
float basinMask(vec2 xz) {
  if (u_basinParam.y <= 0.0) return 0.0;
  float dx = max(max(u_basinRect.x - xz.x, xz.x - u_basinRect.z), 0.0);
  float dz = max(max(u_basinRect.y - xz.y, xz.y - u_basinRect.w), 0.0);
  return 1.0 - smoothstep(0.0, u_basinParam.y, sqrt(dx * dx + dz * dz));
}
uint th_hash2u(int x, int y) {
  uint h = (uint(x) * 1597334677u) ^ (uint(y) * 3812015801u);
  h ^= h >> 16u; h *= 0x7feb352du; h ^= h >> 15u; h *= 0x846ca68bu; h ^= h >> 16u;
  return h;
}
float th_hash01(int x, int y) { return float(th_hash2u(x, y) >> 8u) * (1.0 / 16777216.0); }
vec3 th_noised(vec2 p) {
  vec2 f0 = floor(p);
  ivec2 i = ivec2(f0);
  vec2 f = p - f0;
  vec2 u = f * f * f * (f * (f * 6.0 - 15.0) + 10.0);
  vec2 du = 30.0 * f * f * (f * (f - 2.0) + 1.0);
  float a = th_hash01(i.x, i.y), b = th_hash01(i.x + 1, i.y), c = th_hash01(i.x, i.y + 1), d = th_hash01(i.x + 1, i.y + 1);
  float k0 = a, k1 = b - a, k2 = c - a, k4 = a - b - c + d;
  return vec3(-1.0 + 2.0 * (k0 + k1 * u.x + k2 * u.y + k4 * u.x * u.y), 2.0 * du * vec2(k1 + k4 * u.y, k2 + k4 * u.x));
}
float naturalHeight(vec2 xz, int octaves) {
  xz += u_seedOffset;
  vec2 p = xz * 0.0019;
  float a = 0.0, b = 1.0;
  vec2 d = vec2(0.0);
  for (int i = 0; i < octaves; i++) {
    vec3 n = th_noised(p);
    d += n.yz;
    a += b * n.x / (1.0 + dot(d, d));
    b *= 0.5;
    p = vec2(0.8 * p.x + 0.6 * p.y, -0.6 * p.x + 0.8 * p.y) * 2.0;
  }
  float cont = th_noised(xz * 0.00031 + vec2(13.7, -4.1)).x;
  float mountain = smoothstep(-0.1, 0.55, cont);
  return 6.0 + cont * 38.0 + a * (18.0 + mountain * 190.0);
}
float terrainHeight(vec2 xz, int octaves) {
  float h = naturalHeight(xz, octaves);
  float m = plateauMask(xz);
  h = h * (1.0 - m) + plateauElevation(xz) * m;
  float b = basinMask(xz);
  return h * (1.0 - b) + u_basinParam.x * b;
}
float terrainHeight(vec2 xz) { return terrainHeight(xz, 9); }
float forestDensity(vec2 xz) {
  float m = plateauMask(xz);
  float keep = 1.0 - m * m * (3.0 - 2.0 * m);
  xz += u_seedOffset;
  float a = th_noised(xz * 0.0042 + vec2(71.3, -12.9)).x;
  float b = th_noised(xz * 0.017 + vec2(-5.1, 33.7)).x;
  return smoothstep(0.0, 0.38, a + b * 0.25) * keep;
}
vec3 terrainNormal(vec2 xz, float eps, int octaves) {
  float hx = terrainHeight(xz + vec2(eps, 0.0), octaves) - terrainHeight(xz - vec2(eps, 0.0), octaves);
  float hz = terrainHeight(xz + vec2(0.0, eps), octaves) - terrainHeight(xz - vec2(0.0, eps), octaves);
  return normalize(vec3(-hx, 2.0 * eps, -hz));
}
)";
    return src;
}

}  // namespace mm
