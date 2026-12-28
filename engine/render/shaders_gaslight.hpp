#pragma once
// GASLIGHT: compute passes (light culling, cluster lists, lamp haze, steam simulation) and the steam
// billboards. Index math mirrors engine/render/gaslight_math.hpp; bindings: SSBO 6 static lights,
// 7 cluster lists, 8 visible lights, 9 steam particles, texture unit 15 haze volume. Compute-only
// scratch: SSBO 0 dynamic lights, image unit 0 haze volume.
#include <string>

#include "engine/render/glsl.hpp"
#include "engine/render/shaders_post.hpp"

namespace mm::shaders {

/** Integer hash + steam spawn, the GLSL twins of gasHash() / steamSpawn(). */
inline const std::string GAS_STEAM_COMMON = R"(
uint gasHash(uint x) {
  uint s = x * 747796405u + 2891336453u;
  uint w = ((s >> ((s >> 28u) + 4u)) ^ s) * 277803737u;
  return (w >> 22u) ^ w;
}
struct SteamParticle {
  vec4 posAge;    // xyz, age (s; < 0 not yet born)
  vec4 velLife;   // xyz, lifetime
  vec4 origin;    // emitter position, emitter size
  vec4 dirCycle;  // emitter direction, life cycle (respawn count)
  vec4 shape;     // start size, rotation seed, alpha, current size
  vec4 litSun;    // shadowed sun radiance (rgb), forward-scatter phase
  vec4 litAmb;    // sky ambient + gaslight (rgb), unused
};
)";

/**
 * Light culling in two passes so the result never depends on thread timing (lights would pop when a
 * cap is hit). gasCullCs, one thread per light: frustum + distance culling, appends a sort key
 * (distance quantised to 16 bits << 16 | source index) - order-free. gasSortCs, one work group:
 * bitonic sort of the keys, then writes the nearest MAX_VISIBLE lights (with flicker) in that order,
 * so caps drop the farthest lights. Header of binding 8: x lights written, y lights that passed the
 * cull, z clusters whose list overflowed (debug stats).
 */
inline std::string gasLightsBlock(int maxVisible, int sortCap) {
  return "struct GasLight { vec4 posRadius; vec4 colourFlicker; };\n"
         "layout(std430, binding = 6) readonly buffer StaticLights { GasLight s_lights[]; };\n"
         "layout(std430, binding = 0) readonly buffer DynamicLights { GasLight d_lights[]; };\n"
         "layout(std430, binding = 8) buffer GasLights { uvec4 g_lightCount; vec4 g_lights[" + std::to_string(maxVisible * 2) +
         "]; uint g_keys[]; };\n#define SORT_CAP " + std::to_string(sortCap) + "u\n";
}
inline std::string gasCullCs(int maxVisible, int sortCap) {
  return glsl::HEADER + "layout(local_size_x = 64) in;\n" + gasLightsBlock(maxVisible, sortCap) + R"(
uniform int u_static;
uniform int u_dynamic;
uniform float u_lampLevel;
uniform vec4 u_planes[6];
uniform int u_planeCount;
void main() {
  int i = int(gl_GlobalInvocationID.x);
  if (i >= u_static + u_dynamic) return;
  GasLight l = i < u_static ? s_lights[i] : d_lights[i - u_static];
  float level = i < u_static ? u_lampLevel : 1.0;
  vec3 p = l.posRadius.xyz;
  float r = l.posRadius.w;
  if (level <= 0.0 || r <= 0.0) return;
  for (int k = 0; k < u_planeCount; k++)
    if (dot(u_planes[k].xyz, p) + u_planes[k].w < -r) return;
  vec3 fwd = -vec3(u_view[0][2], u_view[1][2], u_view[2][2]);
  if (dot(p - u_camPos.xyz, fwd) - r > u_lightDepth.y) return;
  float dist = max(length(p - u_camPos.xyz) - r, 0.0);
  uint q = uint(clamp(dist / u_lightDepth.y, 0.0, 1.0) * 65535.0);
  uint slot = atomicAdd(g_lightCount.y, 1u);
  if (slot < SORT_CAP) g_keys[slot] = (q << 16) | uint(i);
}
)";
}
inline std::string gasSortCs(int maxVisible, int sortCap) {
  return glsl::HEADER + "layout(local_size_x = 1024) in;\n" + gasLightsBlock(maxVisible, sortCap) + R"(
uniform int u_static;
uniform int u_capacity;
uniform float u_lampLevel;
uniform vec4 u_shadowLamps[4];
const float SAME_LAMP = 0.01;
shared uint s_key[SORT_CAP];
float noise1(float x) {
  float i = floor(x), f = fract(x);
  f = f * f * (3.0 - 2.0 * f);
  return mix(fract(sin(i * 127.1) * 43758.5453), fract(sin((i + 1.0) * 127.1) * 43758.5453), f);
}
void main() {
  uint t = gl_LocalInvocationID.x;
  uint n = min(g_lightCount.y, SORT_CAP);
  uint N = 1u;
  while (N < n) N <<= 1u;
  for (uint i = t; i < N; i += 1024u) s_key[i] = i < n ? g_keys[i] : 0xFFFFFFFFu;
  barrier();
  for (uint k = 2u; k <= N; k <<= 1u) {
    for (uint j = k >> 1u; j > 0u; j >>= 1u) {
      for (uint i = t; i < N; i += 1024u) {
        uint o = i ^ j;
        if (o > i) {
          uint a = s_key[i], b = s_key[o];
          if ((a > b) == ((i & k) == 0u)) { s_key[i] = b; s_key[o] = a; }
        }
      }
      barrier();
    }
  }
  uint m = min(n, uint(u_capacity));
  for (uint i = t; i < m; i += 1024u) {
    int src = int(s_key[i] & 0xFFFFu);
    GasLight l = src < u_static ? s_lights[src] : d_lights[src - u_static];
    float level = src < u_static ? u_lampLevel : 1.0;
    vec3 p = l.posRadius.xyz;
    // gas flame: slow breathing, quick guttering and rare deep dips; phase from the position (order-free)
    float seed = fract(sin(dot(p, vec3(12.9898, 78.233, 37.719))) * 43758.5453) * 97.0;
    float tm = u_time;
    float nz = noise1(tm * 1.7 + seed) * 0.5 + noise1(tm * 6.1 + seed * 1.3) * 0.32 + noise1(tm * 15.0 + seed * 2.1) * 0.18;
    float dip = smoothstep(0.78, 0.95, noise1(tm * 0.6 + seed * 3.7));
    float flick = 1.0 - l.colourFlicker.w * (0.42 * nz + 0.35 * dip);
    g_lights[i * 2u] = l.posRadius;
    float shadowMark = 0.0;
    for (int k = 0; k < 4; k++) {
      vec3 apart = u_shadowLamps[k].xyz - p;
      if (u_shadowLamps[k].w > 0.0 && dot(apart, apart) < SAME_LAMP) shadowMark = float(k + 1) + 0.9 * u_shadowLamps[k].w;
    }
    g_lights[i * 2u + 1u] = vec4(l.colourFlicker.rgb * (level * flick), shadowMark);
  }
  if (t == 0u) g_lightCount.x = m;
}
)";
}

/** One thread per cluster: view-space AABB (ClusterGrid::aabb) vs every visible light sphere. */
inline const std::string GAS_CLUSTER_CS = glsl::HEADER + R"(
layout(local_size_x = 64) in;
layout(std430, binding = 8) buffer GasLights { uvec4 g_lightCount; vec4 g_lights[]; };
layout(std430, binding = 7) writeonly buffer GasClusters { uint g_clusters[]; };
uniform int u_capacity;
shared vec4 s_light[64];
float sliceStart(int k) { return k <= 0 ? 0.0 : u_lightDepth.x * exp2(float(k) / u_lightDepth.z); }
void main() {
  ivec3 n = ivec3(u_lightGrid.xyz);
  int c = int(gl_GlobalInvocationID.x);
  bool valid = c < n.x * n.y * n.z;
  int x = c % n.x, y = (c / n.x) % n.y, z = c / (n.x * n.y);
  float d0 = sliceStart(z), d1 = sliceStart(z + 1);
  vec2 ndc0 = vec2(x, y) / vec2(n.xy) * 2.0 - 1.0, ndc1 = vec2(x + 1, y + 1) / vec2(n.xy) * 2.0 - 1.0;
  vec2 ps = vec2(u_proj[0][0], u_proj[1][1]);
  vec2 a0 = ndc0 * d0 / ps, a1 = ndc1 * d0 / ps, b0 = ndc0 * d1 / ps, b1 = ndc1 * d1 / ps;
  vec3 lo = vec3(min(min(a0, a1), min(b0, b1)), -d1);
  vec3 hi = vec3(max(max(a0, a1), max(b0, b1)), -d0);
  uint stride = uint(u_lightGrid.w);
  uint maxLights = (stride - 1u) * 2u;
  uint base = uint(c) * stride;
  uint count = min(g_lightCount.x, uint(u_capacity));
  uint found = 0u, pending = 0u;
  bool overflow = false;
  for (uint start = 0u; start < count; start += 64u) {
    uint li = start + gl_LocalInvocationID.x;
    if (li < count) {
      vec4 pr = g_lights[li * 2u];
      s_light[gl_LocalInvocationID.x] = vec4((u_view * vec4(pr.xyz, 1.0)).xyz, pr.w);
    }
    barrier();
    uint m = min(64u, count - start);
    if (valid)
      for (uint j = 0u; j < m && !overflow; j++) {  // lights arrive nearest first: a full list drops the farthest
        vec4 s = s_light[j];
        vec3 d = max(max(lo - s.xyz, s.xyz - hi), vec3(0.0));
        if (dot(d, d) > s.w * s.w) continue;
        if (found == maxLights) { overflow = true; continue; }
        uint idx = start + j;
        if ((found & 1u) == 0u) pending = idx;
        else g_clusters[base + 1u + (found >> 1)] = pending | (idx << 16);
        found++;
      }
    barrier();
  }
  if (!valid) return;
  if ((found & 1u) != 0u) g_clusters[base + 1u + (found >> 1)] = pending;
  if (overflow) atomicAdd(g_lightCount.z, 1u);
  g_clusters[base] = found;
}
)";

/**
 * Lamp haze: one thread per froxel column marches the slices front to back. Each slice segment of the
 * view ray integrates every light of its cluster analytically (inverse square along a line = atan),
 * so the halo has no depth banding; the volume stores the cumulative in-scattering per slice end.
 */
inline const std::string GAS_HAZE_CS = glsl::HEADER + glsl::CLUSTERS + R"(
layout(local_size_x = 8, local_size_y = 8) in;
layout(r11f_g11f_b10f, binding = 0) writeonly uniform image3D u_out;
layout(binding = 6) uniform sampler2DArrayShadow u_shadowMap;
float boundary(float u) {
  float sub = u_lightDepth.w;
  float first = u_lightDepth.x * exp2(1.0 / u_lightDepth.z);
  return u <= sub ? u / sub * first : u_lightDepth.x * exp2(u / sub / u_lightDepth.z);
}
float froxelIgn(vec2 p) { return fract(52.9829189 * fract(dot(p, vec2(0.06711056, 0.00583715)))); }
float mistHash3(vec3 p) { return fract(sin(dot(p, vec3(127.1, 311.7, 74.7))) * 43758.5453); }
float mistNoise3(vec3 p) {
  vec3 i = floor(p), f = fract(p);
  f = f * f * (3.0 - 2.0 * f);
  float n000 = mistHash3(i), n100 = mistHash3(i + vec3(1.0, 0.0, 0.0));
  float n010 = mistHash3(i + vec3(0.0, 1.0, 0.0)), n110 = mistHash3(i + vec3(1.0, 1.0, 0.0));
  float n001 = mistHash3(i + vec3(0.0, 0.0, 1.0)), n101 = mistHash3(i + vec3(1.0, 0.0, 1.0));
  float n011 = mistHash3(i + vec3(0.0, 1.0, 1.0)), n111 = mistHash3(i + vec3(1.0, 1.0, 1.0));
  float nx00 = mix(n000, n100, f.x), nx10 = mix(n010, n110, f.x);
  float nx01 = mix(n001, n101, f.x), nx11 = mix(n011, n111, f.x);
  return mix(mix(nx00, nx10, f.y), mix(nx01, nx11, f.y), f.z);
}
float sampleVolShadow(vec3 wp, float viewZ) {
  if (viewZ > u_cascadeSplits.w || u_cascadeSplits.w < 0.0) return 1.0;
  int c = viewZ < u_cascadeSplits.x ? 0 : viewZ < u_cascadeSplits.y ? 1 : viewZ < u_cascadeSplits.z ? 2 : 3;
  vec4 sp = u_shadowMat[c] * vec4(wp, 1.0);
  vec2 suv = sp.xy * 0.5 + 0.5;
  if (any(lessThan(suv, vec2(0.0))) || any(greaterThan(suv, vec2(1.0)))) return 1.0;
  return texture(u_shadowMap, vec4(suv, float(c), sp.z - 0.0005));
}
void main() {
  ivec3 u_size = imageSize(u_out);
  ivec2 id = ivec2(gl_GlobalInvocationID.xy);
  if (any(greaterThanEqual(id, u_size.xy))) return;
  vec2 uv = (vec2(id) + 0.5) / vec2(u_size.xy);
  vec4 f = u_invViewProj * vec4(uv * 2.0 - 1.0, 1.0, 1.0);
  vec3 cam = u_camPos.xyz;
  vec3 dir = normalize(f.xyz / f.w - cam);
  vec3 fwd = -vec3(u_view[0][2], u_view[1][2], u_view[2][2]);
  float cosView = max(dot(dir, fwd), 0.05);
  float invCos = 1.0 / cosView;
  float sigma = max(u_weather.y, 0.0018);
  int sub = int(u_lightDepth.w);
  ivec3 n = ivec3(u_lightGrid.xyz);
  ivec2 tile = min(id / int(u_weather.z), n.xy - 1);
  uint stride = uint(u_lightGrid.w);
  bool hasPointLights = u_lightGrid.w > 0.5;
  const float gLamp = 0.28;
  float muSun = dot(dir, u_sunDir.xyz);
  float g1 = 0.55, g2 = 0.86;
  float hg1 = (1.0 - g1 * g1) / (4.0 * PI * pow(max(1.0 + g1 * g1 - 2.0 * g1 * muSun, 1e-4), 1.5));
  float hg2 = (1.0 - g2 * g2) / (4.0 * PI * pow(max(1.0 + g2 * g2 - 2.0 * g2 * muSun, 1e-4), 1.5));
  float sunPhase = hg1 * 0.55 + hg2 * 0.45;
  float sunShaftGain = (u_sunDir.w > 0.5 ? (0.28 + 0.55 * smoothstep(0.45, 0.02, u_sunDir.y)) : 0.09) * max(style.shafts, 0.22);
  bool doSunVol = u_cascadeSplits.w > 0.0 && u_sunColor.w >= 7.0;
  float jitter = froxelIgn(vec2(id) + fract(u_misc.z * 0.6180339) * 31.0);
  vec3 windOff = vec3(u_wind.x * u_time * 0.32, -u_time * 0.06, u_wind.y * u_time * 0.32);
  vec3 acc = vec3(0.0);
  float ta = 0.0;
  for (int j = 0; j < u_size.z; j++) {
    float tb = boundary(float(j + 1)) * invCos;
    float dt = max(tb - ta, 0.0);
    vec3 seg = vec3(0.0);
    if (hasPointLights) {
      uint base = uint(((j / sub) * n.y + tile.y) * n.x + tile.x) * stride;
      uint cnt = g_clusters[base];
      for (uint i = 0u; i < cnt; i++) {
        uint li = gasLightIndex(int(base), i);
        vec4 pr = g_lights[li * 2u];
        vec3 pc = pr.xyz - cam;
        float t0 = dot(pc, dir);
        vec3 q = pc - dir * clamp(t0, ta, tb);
        float dq = dot(q, q), r2 = pr.w * pr.w;
        if (dq >= r2) continue;
        float x = dq / r2;
        float win = (1.0 - x * x) * (1.0 - x * x);
        float s = sqrt(max(dot(pc, pc) - t0 * t0, 0.0) + 0.45);
        float integral = (atan((tb - t0) / s) - atan((ta - t0) / s)) / s;
        float mu = dot(dir, normalize(pc - dir * (0.5 * (ta + tb))));
        float phase = (1.0 - gLamp * gLamp) / (4.0 * PI * pow(max(1.0 + gLamp * gLamp - 2.0 * gLamp * mu, 1e-4), 1.5));
        seg += g_lights[li * 2u + 1u].rgb * (win * integral * (phase * 0.52 + 0.042));
      }
    }
    float tMid = mix(ta, tb, 0.25 + 0.5 * fract(jitter + float(j) * 0.381966));
    vec3 wp = cam + dir * tMid;
    float mist = mistNoise3(wp * 0.075 + windOff) * 0.65 + mistNoise3(wp * 0.19 - windOff * 1.4) * 0.35;
    float lowBelt = exp(-max(wp.y - 1.2, 0.0) * 0.085);
    float mistMod = mix(0.72, 1.38, mist) * (1.0 + 0.42 * lowBelt * smoothstep(0.35, 0.85, mist));
    if (doSunVol && tMid < 135.0) {
      float viewZ = tMid * cosView;
      float sh = sampleVolShadow(wp, viewZ);
      float heightDens = exp(-max(wp.y - 2.0, 0.0) * 0.022);
      float distFade = 1.0 - smoothstep(85.0, 135.0, tMid);
      seg += u_sunColor.rgb * (sh * sunPhase * sunShaftGain * heightDens * distFade * dt * 0.14);
    }
    float localSigma = sigma * mistMod;
    acc += seg * localSigma * exp(-sigma * 0.5 * (ta + tb));
    imageStore(u_out, ivec3(id, j), vec4(acc, 1.0));
    ta = tb;
  }
}
)";

/** Steam pool: one thread per particle; respawn, rise, curl drift with the wind, grow, fade, light. */
inline const std::string STEAM_SIM_CS = glsl::HEADER + glsl::CLUSTERS + GAS_STEAM_COMMON + R"(
layout(local_size_x = 64) in;
layout(std430, binding = 9) buffer Steam { SteamParticle g_steam[]; };
layout(binding = 6) uniform sampler2DArrayShadow u_shadowMap;
layout(binding = 7) uniform sampler2D u_skyLut;
uniform int u_count;
uniform float u_dt;
vec2 dirToEquirect(vec3 d) { return vec2(atan(d.z, d.x) / (2.0 * PI) + 0.5, asin(clamp(d.y, -1.0, 1.0)) / PI + 0.5); }
vec3 sky(vec3 d) { return textureLod(u_skyLut, dirToEquirect(d), 5.0).rgb * u_fog.w; }
// divergence-free drift: curl of a sum of sine potentials
vec3 curl(vec3 p) {
  vec3 c = vec3(0.0);
  float a = 1.0;
  for (int o = 0; o < 2; o++) {
    float ax = p.y * 1.3 + p.z * 0.7, ay = p.z * 1.1 + p.x * 0.9, az = p.x * 1.2 + p.y * 0.8;
    float cx = cos(ax + 1.7), cy = cos(ay + 4.1), cz = cos(az + 2.3);
    c += a * vec3(0.8 * cz - 1.1 * cy, 0.7 * cx - 1.2 * cz, 0.9 * cy - 1.3 * cx);
    p = p * 2.1 + 5.3;
    a *= 0.45;
  }
  return c;
}
// Analytic plume around this particle's emitter: a cone along the emitter direction, bent downwind
// (rises ~2 m/s while drifting), thinning as it spreads. Used for self-shadowing and sky occlusion.
float plumeDensity(vec3 p, vec3 o, vec3 d, float r0, vec3 windH) {
  vec3 rel = p - o;
  float h = max(dot(rel, d), 0.0);
  float R = r0 * 0.5 + 0.3 * h + 0.15;
  vec3 off = rel - d * h - windH * (h * 0.5);
  return exp(-1.5 * dot(off, off) / (R * R)) * (0.45 / R) * smoothstep(9.0, 3.0, h);
}
float shadowAt(vec3 wp) {
  vec3 fwd = -vec3(u_view[0][2], u_view[1][2], u_view[2][2]);
  float vd = dot(wp - u_camPos.xyz, fwd);
  if (vd > u_cascadeSplits.w) return 1.0;
  int c = vd < u_cascadeSplits.x ? 0 : vd < u_cascadeSplits.y ? 1 : vd < u_cascadeSplits.z ? 2 : 3;
  vec4 sp = u_shadowMat[c] * vec4(wp, 1.0);
  return texture(u_shadowMap, vec4(sp.xy * 0.5 + 0.5, float(c), sp.z - 0.002));
}
void main() {
  int i = int(gl_GlobalInvocationID.x);
  if (i >= u_count) return;
  SteamParticle q = g_steam[i];
  float dt = u_dt;
  float age = q.posAge.w + dt;
  if (age >= q.velLife.w) {   // respawn: steamSpawn(emitter, slot, cycle)
    uint cycle = uint(q.dirCycle.w) + 1u;
    uint h0 = gasHash(uint(i) * 0x9E3779B9u ^ gasHash(cycle + 0x68bc21ebu));
    float r[7];
    for (uint k = 0u; k < 7u; k++) r[k] = float(gasHash(h0 + k) >> 8) * (1.0 / 16777216.0);
    vec3 d = normalize(q.dirCycle.xyz);
    vec3 t = normalize(cross(d, abs(d.y) < 0.95 ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0)));
    vec3 b = cross(d, t);
    float a = r[0] * 6.2831853, rad = sqrt(r[1]) * q.origin.w * 0.5;
    q.posAge.xyz = q.origin.xyz + (t * cos(a) + b * sin(a)) * rad;
    q.velLife.xyz = d * (1.6 + 1.2 * r[2]) + t * (0.5 * (r[3] - 0.5)) + b * (0.5 * (r[4] - 0.5));
    age = min(age - q.velLife.w, dt);
    q.velLife.w = 3.2 * (0.7 + 0.6 * r[5]);
    q.shape.x = q.origin.w * (0.8 + 0.4 * r[6]);
    q.shape.y = r[3];
    q.dirCycle.w = float(cycle);
  }
  q.posAge.w = age;
  if (age < 0.0) {
    q.shape.z = 0.0;
    g_steam[i] = q;
    return;
  }
  float k = age / q.velLife.w;
  vec3 v = q.velLife.xyz;
  v.y += 1.4 * exp(-age * 1.2) * dt;                                   // buoyancy of hot vapour
  vec3 wind = vec3(u_wind.x, 0.25, u_wind.y) * (u_wind.z * 1.3);
  v += (wind - v) * (1.0 - exp(-dt * (0.5 + 0.9 * k)));                // drag towards the wind
  v += curl(q.posAge.xyz * 0.55 + vec3(0.0, -u_time * 0.35, u_time * 0.1)) * (0.9 + 1.2 * k) * dt;
  q.posAge.xyz += v * dt;
  q.velLife.xyz = v;
  float size = q.shape.x * (1.0 + 2.6 * sqrt(age));
  q.shape.w = size;
  q.shape.z = smoothstep(0.0, 0.3, age) * (1.0 - smoothstep(0.35, 1.0, k)) * mix(0.75, 0.3, k);
  // lighting once per particle (not per pixel): sun with one shadow tap, sky, gas lamps
  vec3 wp = q.posAge.xyz;
  vec3 view = normalize(wp - u_camPos.xyz);
  float mu = dot(view, u_sunDir.xyz);
  float g = 0.75;
  float hg = (1.0 - g * g) / pow(1.0 + g * g - 2.0 * g * mu, 1.5);   // x 4 pi: 1 = isotropic
  float phase = min(mix(1.0, hg, 0.5), 12.0);                          // water droplets: strong forward lobe
  // self-shadow: 3 taps of the plume density towards the sun
  vec3 windH = vec3(u_wind.x, 0.0, u_wind.y) * (u_wind.z * 1.3);
  vec3 dir = normalize(q.dirCycle.xyz);
  float tau = 0.0;
  for (int s = 0; s < 3; s++) {
    float t = 0.25 + 0.6 * float(s * s + s);                           // 0.25, 1.45, 3.85 m
    tau += plumeDensity(wp + u_sunDir.xyz * t, q.origin.xyz, dir, q.origin.w, windH) * (0.6 + 1.2 * float(s));
  }
  float selfT = exp(-1.6 * tau);
  float core = plumeDensity(wp, q.origin.xyz, dir, q.origin.w, windH);
  q.litSun = vec4(u_sunColor.rgb * (shadowAt(wp) * selfT), phase);
  // sky from above and from behind the particle (forward-scattered sky keeps backlit steam bright),
  // occluded inside the plume core
  vec3 skyAmb = sky(vec3(0.0, 1.0, 0.0)) * 0.5 + sky(normalize(vec3(view.x, max(view.y, 0.05), view.z))) * 0.5;
  q.litAmb = vec4(skyAmb * mix(0.55, 1.0, exp(-1.2 * core)) + pointLightsVolume(wp) * (4.0 * PI / PI) * 0.8, 0.0);
  g_steam[i] = q;
}
)";

inline const std::string STEAM_VS = glsl::HEADER + GAS_STEAM_COMMON + R"(
layout(std430, binding = 9) readonly buffer Steam { SteamParticle g_steam[]; };
out vec2 v_quad;     // -1..1 sphere coordinates
out vec2 v_noise;    // rotated, animated noise coordinates
out vec3 v_world;
out float v_z;
flat out vec4 v_sun;
flat out vec3 v_amb;
flat out float v_alpha;
flat out float v_size;
flat out vec2 v_rot;
void main() {
  SteamParticle q = g_steam[gl_InstanceID];
  vec2 c = vec2[](vec2(-1.0, -1.0), vec2(1.0, -1.0), vec2(-1.0, 1.0), vec2(1.0, 1.0))[gl_VertexID];
  if (q.shape.z <= 0.002) { gl_Position = vec4(0.0, 0.0, -2.0, 1.0); return; }
  vec3 right = vec3(u_view[0][0], u_view[1][0], u_view[2][0]);
  vec3 up = vec3(u_view[0][1], u_view[1][1], u_view[2][1]);
  float rot = q.shape.y * 6.2831853 + q.posAge.w * (q.shape.y - 0.5) * 0.6;
  float cs = cos(rot), sn = sin(rot);
  vec3 p = q.posAge.xyz + (right * c.x + up * c.y) * (q.shape.w * 0.5);
  v_quad = c;
  v_noise = mat2(cs, sn, -sn, cs) * c * 0.9 + vec2(q.shape.y * 31.0, q.dirCycle.w * 7.3) + vec2(0.0, -q.posAge.w * 0.25);
  v_world = p;
  v_sun = q.litSun;
  v_amb = q.litAmb.rgb;
  v_alpha = q.shape.z;
  v_size = q.shape.w;
  v_rot = vec2(cs, sn);
  vec4 cp = u_viewProj * vec4(p, 1.0);
  v_z = cp.w;
  gl_Position = cp;
}
)";

/** Weighted blended OIT (McGuire/Bavoil): accum rgb + revealage alpha, weight sum in a second target. */
inline const std::string STEAM_FS = glsl::HEADER + glsl::LIGHTING + ATMOS + R"(
layout(binding = 3) uniform sampler2D u_depth;
uniform float u_depthScale;   // full-res depth texels per steam-target pixel
in vec2 v_quad;
in vec2 v_noise;
in vec3 v_world;
in float v_z;
flat in vec4 v_sun;
flat in vec3 v_amb;
flat in float v_alpha;
flat in float v_size;
flat in vec2 v_rot;
layout(location = 0) out vec4 o_accum;
layout(location = 1) out float o_weight;
void main() {
  float r2 = dot(v_quad, v_quad);
  if (r2 >= 1.0) discard;
  float n = gasNoise(v_noise * 1.7) * 0.6 + gasNoise(v_noise * 4.1 + 11.0) * 0.4;
  float dens = pow(1.0 - r2, 1.2) * smoothstep(0.2, 0.8, n * 0.85 + (1.0 - r2) * 0.35);
  float sceneZ = u_misc.w / max(texelFetch(u_depth, ivec2(gl_FragCoord.xy * u_depthScale), 0).r, 1e-7);
  float soft = clamp((sceneZ - v_z) / max(v_size * 0.35, 0.05), 0.0, 1.0);
  float a = clamp(v_alpha * dens * soft * smoothstep(0.3, 1.6, v_z), 0.0, 0.95);
  if (a < 0.003) discard;
  // sphere-ish normal of the puff: lit side vs shaded side, forward scattering towards the sun
  vec3 right = vec3(u_view[0][0], u_view[1][0], u_view[2][0]);
  vec3 up = vec3(u_view[0][1], u_view[1][1], u_view[2][1]);
  vec3 back = normalize(u_camPos.xyz - v_world);
  vec3 N = normalize(right * v_quad.x + up * v_quad.y + back * sqrt(1.0 - r2));
  float wrap = clamp(dot(N, u_sunDir.xyz) * 0.5 + 0.5, 0.0, 1.0);
  // in-sprite self-shadow: density one step towards the sun (sun projected into the sprite plane,
  // into the rotated noise space) -> the puffs get a lit and a shaded side
  vec2 ls = vec2(dot(u_sunDir.xyz, right), dot(u_sunDir.xyz, up));
  vec2 lq = v_quad + ls * 0.4;
  vec2 lnz = v_noise + mat2(v_rot.x, v_rot.y, -v_rot.y, v_rot.x) * ls * 0.36;
  float dl = max(1.0 - dot(lq, lq), 0.0) * smoothstep(0.2, 0.8, gasNoise(lnz * 1.7) * 0.85 + max(1.0 - dot(lq, lq), 0.0) * 0.35);
  float lit = exp(-2.2 * dl);
  float thin = 1.0 - dens;
  vec3 albedo = vec3(0.72, 0.71, 0.69);
  vec3 col = albedo * (v_amb * (0.72 + 0.28 * N.y) * mix(0.8, 1.0, thin) +
                       v_sun.rgb * (0.5 * wrap * mix(0.3, 1.0, lit) + 0.4 * v_sun.w * mix(0.45, 1.0, thin)) / PI);
  col = applyFog(col, v_world);
  // lamp haze between the camera and the puff (the scene behind already holds its full haze; without
  // this, steam in front of lit haze reads as a dark soot plume)
  col += gaslightHaze(gl_FragCoord.xy * u_depthScale / vec2(textureSize(u_depth, 0)), v_z);
  float w = a * clamp(3.0 / (0.1 + v_z * 0.08), 0.05, 30.0);
  o_accum = vec4(col * a * w, a);
  o_weight = a * w;
}
)";

inline const std::string STEAM_COMPOSITE_FS = R"(#version 450 core
layout(binding = 0) uniform sampler2D u_accum;
layout(binding = 1) uniform sampler2D u_weight;
in vec2 v_uv;
out vec4 o_color;
void main() {
  vec4 acc = texture(u_accum, v_uv);
  float reveal = acc.a;
  if (reveal > 0.998) discard;
  o_color = vec4(acc.rgb / max(texture(u_weight, v_uv).r, 1e-5), 1.0 - reveal);
}
)";

}  // namespace mm::shaders
