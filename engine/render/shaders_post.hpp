#pragma once
// Full-screen and post-processing shaders of the main renderer.
#include <string>

#include "engine/render/glsl.hpp"
#include "engine/render/shaders_pbr.hpp"
#include "engine/terrain/heightfield.hpp"

namespace mm::shaders {

inline const std::string FULLSCREEN_VS = R"(#version 450 core
out vec2 v_uv;
void main() {
  vec2 p = vec2(float((gl_VertexID << 1) & 2), float(gl_VertexID & 2));
  v_uv = p;
  gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0);
})";

/** Aerial perspective: analytic exponential height fog lit by the sky and the sun (Mie lobe). */
inline const std::string ATMOS = R"(
uniform float u_authoredSky;
vec3 styleSky(vec3 radiance, vec3 dir) {
  if (u_authoredSky > 0.0) return radiance;
  if (style.skySaturation == 1.0 && style.skyHorizonGlow <= 0.0) return radiance;
  float luminance = dot(radiance, vec3(0.2126, 0.7152, 0.0722));
  vec3 graded = max(mix(vec3(luminance), radiance, style.skySaturation), 0.0);
  if (style.skyHorizonGlow > 0.0) {
    float y = clamp(dir.y, 0.0, 1.0);
    vec3 zenithCol = mix(graded, vec3(0.14, 0.19, 0.38) * max(luminance * 1.15, 0.12), 0.58);
    vec3 midCol = vec3(0.46, 0.30, 0.44) * max(luminance * 1.05, 0.14);
    vec3 horCol = style.skyHorizon * max(luminance * 1.10, 0.18);
    float midBand = smoothstep(0.04, 0.18, y) * (1.0 - smoothstep(0.18, 0.42, y));
    float horBand = pow(1.0 - y, 4.2);
    graded = mix(graded, zenithCol, smoothstep(0.22, 0.55, y));
    graded = mix(graded, midCol, midBand * 0.65);
    graded += horCol * (style.skyHorizonGlow * horBand * 0.75);
    return graded;
  }
  return graded;
}
const float PAINTED_SUN_GLOW = 0.55;
const float PAINTED_DUSK_FOG = 0.68;
const float CLEAR_SKY_FOG = 0.0046;
float dualMie(float mu) {
  float g1 = 0.50, g2 = 0.86;
  float hg1 = (1.0 - g1 * g1) / (4.0 * PI * pow(max(1.0 + g1 * g1 - 2.0 * g1 * mu, 1e-4), 1.5));
  float hg2 = (1.0 - g2 * g2) / (4.0 * PI * pow(max(1.0 + g2 * g2 - 2.0 * g2 * mu, 1e-4), 1.5));
  return hg1 * 0.65 + hg2 * 0.35;
}
vec3 fogInscatter(vec3 dir) {
  float mu = dot(dir, u_sunDir.xyz);
  float mie = dualMie(mu);
  if (style.paintedSky > 0.5) mie = min(mie, PAINTED_SUN_GLOW);
  vec3 sunScatter = u_sunColor.rgb * (mie * u_fog.z);
  if (u_authoredSky > 0.0) {
    vec3 horizon = skyRadiance(normalize(vec3(dir.x, 0.04, dir.z)), 3.5) * u_authoredSky;
    if (style.paintedSky > 0.5) horizon *= mix(PAINTED_DUSK_FOG, 1.0, smoothstep(0.05, 0.42, u_sunDir.y));
    return (horizon + sunScatter) * u_fogTint.rgb;
  }
  vec3 sky = skyRadiance(normalize(vec3(dir.x, max(dir.y, 0.03), dir.z)), 2.5) * u_misc.x;
  if (style.paintedSky > 0.5) sky *= mix(PAINTED_DUSK_FOG, 1.0, smoothstep(0.05, 0.42, u_sunDir.y));
  return styleSky((sky + sunScatter) * u_fogTint.rgb, dir);  // GASLIGHT: soot tint
}
const float MIST_DENSITY = 0.0042, MIST_FALLOFF = 0.060, MIST_BEGINS = 70.0;
/** Street mist: lies low over the town, thickest while the sun is low, so that towers and domes rise out of it. */
float mistDepth(vec3 cam, vec3 dir, float dist) {
  if (u_weather.w > 0.5 || dist <= MIST_BEGINS) return 0.0;
  float rise = dir.y * MIST_FALLOFF;
  float start = cam.y + dir.y * MIST_BEGINS - u_focus.y;
  float reach = dist - MIST_BEGINS;
  float base = MIST_DENSITY * mix(1.0, 0.35, smoothstep(0.10, 0.55, u_sunDir.w * u_sunDir.y)) * exp(-MIST_FALLOFF * clamp(start, 0.0, 400.0));
  return min(max(abs(rise) > 1e-4 ? base * (1.0 - exp(clamp(-rise * reach, -8.0, 8.0))) / rise : base * reach, 0.0), 1.6);
}
float fogAmount(vec3 cam, vec3 dir, float dist) {
  float d0 = u_fog.x, k = u_fog.y;
  float dy = dir.y * k;
  float base = d0 * exp(-k * max(cam.y, 0.0));
  float integral = abs(dy) > 1e-4 ? base * (1.0 - exp(-dy * dist)) / dy : base * dist;
  return 1.0 - exp(-max(integral, 0.0) - mistDepth(cam, dir, dist));
}
vec3 veilSky(vec3 color, vec3 dir) {
  if (style.paintedSky < 0.5) return color;
  float veil = 1.0 - exp(-max(u_fog.x - CLEAR_SKY_FOG, 0.0) / (u_fog.y * max(dir.y, 0.04)) * 2.2);
  return mix(color, fogInscatter(normalize(vec3(dir.x, 0.12, dir.z))), veil);
}
vec3 applyFog(vec3 color, vec3 wp) {
  vec3 d = wp - u_camPos.xyz;
  float dist = length(d);
  vec3 dir = d / max(dist, 1e-3);
  float f = fogAmount(u_camPos.xyz, dir, dist);
  float aerial = smoothstep(35.0, 260.0, dist) * (1.0 - u_misc.y * 0.35);
  float lum = dot(color, vec3(0.2126, 0.7152, 0.0722));
  vec3 coolWash = vec3(lum) * mix(vec3(0.86, 0.92, 1.08), vec3(0.76, 0.84, 1.06), smoothstep(0.32, 0.02, u_sunDir.y));
  color = mix(color, coolWash, aerial * 0.26);
  return mix(color, fogInscatter(dir), f);
}
)";

inline const std::string SKIN_SCATTER_FS = glsl::HEADER + glsl::SKIN_MARK + R"(
layout(binding = 0) uniform sampler2D u_direct;
layout(binding = 3) uniform sampler2D u_depth;
uniform float u_pixelsPerMetreAtOne;
out vec4 o_color;

const int SCATTER_TAPS = 24;
const float SCATTER_REACH = 0.0050;
const float LEAST_SCATTER_PIXELS = 1.0;
const float MOST_SCATTER_PIXELS = 48.0;
const float SAME_SURFACE_DEPTH = 0.012;
const float GOLDEN_ANGLE = 2.3999632;
const vec3 SCATTER_SPREAD = vec3(0.0021, 0.0011, 0.0007);

void main() {
  ivec2 px = ivec2(gl_FragCoord.xy);
  vec4 centre = texelFetch(u_direct, px, 0);
  o_color = centre;
  float depth = texelFetch(u_depth, px, 0).r;
  if (centre.a < SKIN_MARK_THRESHOLD || depth <= 0.0) return;
  float viewZ = u_misc.w / depth;
  float reach = min(SCATTER_REACH * u_pixelsPerMetreAtOne / viewZ, MOST_SCATTER_PIXELS);
  if (reach < LEAST_SCATTER_PIXELS) return;
  float metresPerPixel = viewZ / u_pixelsPerMetreAtOne;
  ivec2 last = textureSize(u_direct, 0) - 1;
  float innermost = reach / float(SCATTER_TAPS);
  vec3 weights = vec3(innermost);
  float centreBrightness = skinBrightness(centre.a);
  vec3 sum = centre.rgb / centreBrightness * weights;
  for (int i = 0; i < SCATTER_TAPS; i++) {
    float r = reach * (float(i) + 0.5) / float(SCATTER_TAPS);
    float turn = float(i) * GOLDEN_ANGLE;
    ivec2 at = clamp(px + ivec2(round(vec2(cos(turn), sin(turn)) * r)), ivec2(0), last);
    vec4 tap = texelFetch(u_direct, at, 0);
    float tapZ = u_misc.w / max(texelFetch(u_depth, at, 0).r, 1e-6);
    float same = step(SKIN_MARK_THRESHOLD, tap.a) * exp(-abs(tapZ - viewZ) / SAME_SURFACE_DEPTH);
    vec3 travelled = vec3(r * metresPerPixel) / SCATTER_SPREAD;
    vec3 w = exp(-0.5 * travelled * travelled) * (r * same);
    sum += tap.rgb / max(skinBrightness(tap.a), 1e-4) * w;
    weights += w;
  }
  o_color.rgb = sum / weights * centreBrightness;
}
)";

inline const std::string RESOLVE_FS = glsl::HEADER + Heightfield::glsl() + glsl::LIGHTING + ATMOS + R"(
layout(binding = 0) uniform sampler2D u_direct;
layout(binding = 1) uniform sampler2D u_ambient;
layout(binding = 2) uniform sampler2D u_ao;
layout(binding = 3) uniform sampler2D u_depth;
layout(binding = 4) uniform sampler2D u_gbuf;
uniform vec4 u_studio;
in vec2 v_uv;
out vec4 o_color;

float hash3(vec3 p) { return fract(sin(dot(p, vec3(12.9898, 78.233, 37.719))) * 43758.5453); }

float cloudFbm(vec2 p) {
  float n = 0.0, a = 0.5;
  for (int i = 0; i < 4; i++) {
    n += a * th_noised(p).x;
    p = p * 2.03 + vec2(7.1, 4.3);
    a *= 0.5;
  }
  return n * 0.5 + 0.5;
}

vec4 clouds(vec3 dir) {
  if (dir.y < 0.01) return vec4(0.0);
  float cov = u_seed.w;
  if (style.paintedSky > 0.5) {
    float tp = (2600.0 - u_camPos.y) / dir.y;
    vec2 pp = (u_camPos.xz + dir.xz * tp) * 0.00022 + u_wind.xy * u_time * 0.004;
    float np = cloudFbm(pp);
    float cover = smoothstep(0.62 - cov, 0.70 - cov, np);
    float crown = smoothstep(0.74 - cov, 0.80 - cov, np);
    vec3 lit = skyRadiance(vec3(1.0, 0.0, 0.0), 0.0) * 0.5 + u_sunColor.rgb * 0.11;
    return vec4(mix(lit * 0.80, lit * 1.20, crown), cover * 0.85 * smoothstep(0.04, 0.2, dir.y));
  }
  const float R_EARTH = 6360000.0;
  const float H_BOT = 2100.0;
  const float H_TOP = 3200.0;
  float r0 = R_EARTH + max(u_camPos.y, 0.0);
  float b = r0 * dir.y;
  float tBot = -b + sqrt(max(b * b + (R_EARTH + H_BOT) * (R_EARTH + H_BOT) - r0 * r0, 0.0));
  float tTop = -b + sqrt(max(b * b + (R_EARTH + H_TOP) * (R_EARTH + H_TOP) - r0 * r0, 0.0));
  const int STEPS = 6;
  float dt = (tTop - tBot) / float(STEPS);
  float j = ign(gl_FragCoord.xy);
  vec2 drift = u_wind.xy * u_time * 0.0045;
  vec3 skyTop = skyRadiance(vec3(0.0, 1.0, 0.0), 3.0) * u_misc.x;
  vec3 skyHor = skyRadiance(normalize(vec3(dir.x, 0.06, dir.z)), 3.0) * u_misc.x;
  float mu = max(dot(dir, u_sunDir.xyz), 0.0);
  float sunForward = pow(mu, 4.0) * 0.55 + pow(mu, 18.0) * 1.40;
  float lowSun = smoothstep(0.36, -0.05, u_sunDir.y) * u_sunDir.w;
  vec3 shadowBase = mix(skyHor * 0.75, skyTop * 0.92, 0.5) * mix(vec3(0.90), vec3(0.64, 0.68, 0.94), step(0.5, float(style.tonemapper)));
  vec3 warmBellyCol = style.skyHorizon * (lowSun * 0.26) * dot(u_sunColor.rgb, LUMINANCE);
  vec3 sunLit = u_sunColor.rgb * max(u_sunDir.y + 0.18, 0.0);
  vec3 accum = vec3(0.0);
  float trans = 1.0;
  for (int i = 0; i < STEPS; i++) {
    float frac = (float(i) + 0.2 + 0.6 * j) / float(STEPS);
    float t = mix(tBot, tTop, frac);
    vec2 p = (u_camPos.xz + dir.xz * t) * 0.00021 + drift;
    float baseN = cloudFbm(p);
    float profile = smoothstep(0.0, 0.22, frac) * smoothstep(1.0, 0.32, frac);
    float d = smoothstep(0.37 - cov, 0.86 - cov, baseN) * profile;
    if (d > 0.002) {
      float detail = th_noised(p * 4.2 + vec2(frac * 2.1, -frac * 1.7)).x * 0.5 + 0.5;
      d = max(d - detail * 0.18 * (1.0 - profile), 0.0);
      float nSun = cloudFbm(p + u_sunDir.xz * (0.045 + 0.03 * (1.0 - frac)));
      float opt = max(nSun - (0.36 - cov), 0.0) * 3.4 * (1.15 - 0.5 * frac);
      float beer = exp(-opt);
      float powder = 1.0 - exp(-d * 3.2);
      float shade = mix(beer, beer * (0.45 + 1.25 * powder), 0.65);
      vec3 amb = mix(shadowBase * 0.75 + warmBellyCol, shadowBase * 1.15, frac);
      vec3 directCol = sunLit * (0.07 + 0.38 * shade + sunForward * (0.35 + 1.15 * shade));
      float stepAlpha = 1.0 - exp(-d * dt * 0.0024);
      accum += trans * stepAlpha * (amb + directCol);
      trans *= 1.0 - stepAlpha;
      if (trans < 0.02) break;
    }
  }
  float horizon = smoothstep(0.01, 0.16, dir.y);
  float alpha = (1.0 - trans) * horizon;
  vec3 col = alpha > 1e-4 ? accum / max(1.0 - trans, 1e-4) : vec3(0.0);
  return vec4(col, alpha);
}

float contactShadow(vec3 world, float viewZ) {
  if (u_sunDir.w < 0.5 || u_cascadeSplits.w < 0.0 || u_sunColor.w < 9.0 || viewZ > 85.0) return 1.0;
  float jitter = ign(gl_FragCoord.xy);
  float stepLen = 0.030 + viewZ * 0.0013;
  vec4 c0 = u_viewProj * vec4(world, 1.0);
  vec4 cDir = u_viewProj * vec4(u_sunDir.xyz, 0.0);
  float t = stepLen * jitter;
  float occ = 0.0;
  for (int i = 0; i < 16; i++) {
    t += stepLen;
    vec4 clip = c0 + cDir * t;
    if (clip.w <= 0.0) break;
    vec2 uv = clip.xy / clip.w * 0.5 + 0.5;
    if (any(lessThan(uv, vec2(0.0))) || any(greaterThan(uv, vec2(1.0)))) break;
    float d = textureLod(u_depth, uv, 0.0).r;
    if (d <= 0.0) continue;
    float sceneZ = u_misc.w / d;
    float diff = clip.w - sceneZ;
    float maxThick = 0.30 + stepLen * 2.4;
    if (diff > 0.016 && diff < maxThick) {
      float thickFade = smoothstep(0.016, 0.05, diff) * (1.0 - smoothstep(maxThick * 0.55, maxThick, diff));
      float stepFade = 1.0 - float(i) / 16.0;
      occ = max(occ, thickFade * stepFade);
      if (occ > 0.85) break;
    }
  }
  float fade = 1.0 - smoothstep(50.0, 85.0, viewZ);
  return 1.0 - occ * 0.76 * fade;
}

const float EDGE_LIGHT = 0.42;
float paintedEdge(ivec2 px, float viewZ) {
  if (!handPainted() || viewZ > 70.0) return 0.0;
  ivec2 last = textureSize(u_depth, 0) - 1;
  const ivec2 SIDES[4] = ivec2[4](ivec2(-1, 0), ivec2(1, 0), ivec2(0, -1), ivec2(0, 1));
  vec3 n[4];
  for (int i = 0; i < 4; i++) {
    ivec2 at = clamp(px + SIDES[i], ivec2(0), last);
    float z = u_misc.w / max(texelFetch(u_depth, at, 0).r, 1e-6);
    if (abs(z - viewZ) > 0.03 * viewZ + 0.02) return 0.0;
    n[i] = texelFetch(u_gbuf, at, 0).xyz;
  }
  vec3 camRight = vec3(u_view[0][0], u_view[1][0], u_view[2][0]);
  vec3 camUp = vec3(u_view[0][1], u_view[1][1], u_view[2][1]);
  float convex = dot(n[1] - n[0], camRight) + dot(n[3] - n[2], camUp);
  return smoothstep(0.45, 1.1, convex) * (1.0 - smoothstep(35.0, 70.0, viewZ));
}

const float QUAD_DEPTH_TOLERANCE = 0.02;
float quadAverage(float value, bvec2 sameSurface) {
  vec2 side = vec2(ivec2(gl_FragCoord.xy) & 1) * 2.0 - 1.0;
  float acrossX = 0.5 * side.x * dFdxFine(value);
  float rowAverage = sameSurface.x ? value - acrossX : value;
  float acrossY = 0.5 * side.y * dFdyFine(rowAverage);
  return sameSurface.y ? rowAverage - acrossY : rowAverage;
}

float gaslightContactShadow(vec3 world, float viewZ) {
  if (u_lightGrid.w < 0.5 || u_sunColor.w < 9.0 || viewZ > 55.0) return 1.0;
  float fade;
  int base = gasClusterBase(world, fade);
  if (base < 0) return 1.0;
  uint n = min(g_clusters[base], 12u);
  if (n == 0u) return 1.0;
  vec3 bestDir = vec3(0.0);
  float bestScore = 0.0;
  float bestDist = 0.0;
  for (uint i = 0u; i < n; i++) {
    uint li = gasLightIndex(base, i);
    vec4 pr = g_lights[li * 2u];
    vec3 L = pr.xyz - world;
    float d2 = dot(L, L), r2 = pr.w * pr.w;
    if (d2 >= r2 || d2 < 0.04) continue;
    float score = dot(g_lights[li * 2u + 1u].rgb, LUMINANCE) * gasAtten(d2, r2);
    if (score > bestScore) {
      bestScore = score;
      bestDist = sqrt(d2);
      bestDir = L / bestDist;
    }
  }
  if (bestScore < 0.06) return 1.0;
  float jitter = ign(gl_FragCoord.xy + vec2(11.0, 23.0));
  float maxRay = min(0.55 + viewZ * 0.012, bestDist - 0.15);
  if (maxRay <= 0.05) return 1.0;
  float stepLen = maxRay / 8.0;
  vec4 c0 = u_viewProj * vec4(world, 1.0);
  vec4 cDir = u_viewProj * vec4(bestDir, 0.0);
  float t = stepLen * jitter;
  float occ = 0.0;
  for (int i = 0; i < 8; i++) {
    t += stepLen;
    vec4 clip = c0 + cDir * t;
    if (clip.w <= 0.0) break;
    vec2 uv = clip.xy / clip.w * 0.5 + 0.5;
    if (any(lessThan(uv, vec2(0.0))) || any(greaterThan(uv, vec2(1.0)))) break;
    float d = textureLod(u_depth, uv, 0.0).r;
    if (d <= 0.0) continue;
    float sceneZ = u_misc.w / d;
    float diff = clip.w - sceneZ;
    float maxThick = 0.26 + stepLen * 2.0;
    if (diff > 0.02 && diff < maxThick) {
      float thickFade = smoothstep(0.02, 0.06, diff) * (1.0 - smoothstep(maxThick * 0.5, maxThick, diff));
      occ = max(occ, thickFade * (1.0 - float(i) / 8.0));
      if (occ > 0.8) break;
    }
  }
  float distFade = (1.0 - smoothstep(32.0, 55.0, viewZ)) * fade;
  float strength = mix(0.28, 0.52, u_misc.y);
  return 1.0 - occ * strength * distFade;
}

vec4 sampleAoBilateral(vec2 uv, float viewZ) {
  vec2 aoSize = vec2(textureSize(u_ao, 0));
  vec2 invAo = 1.0 / aoSize;
  vec2 f = uv * aoSize - 0.5;
  vec2 base = floor(f);
  vec2 frac = f - base;
  vec4 sum = vec4(0.0);
  float wsum = 0.0;
  for (int dy = 0; dy <= 1; dy++) {
    for (int dx = 0; dx <= 1; dx++) {
      vec2 suv = clamp((base + vec2(float(dx), float(dy)) + 0.5) * invAo, invAo * 0.5, 1.0 - invAo * 0.5);
      float sd = textureLod(u_depth, suv, 0.0).r;
      float sz = sd > 0.0 ? u_misc.w / sd : 1e5;
      float bil = (dx == 0 ? 1.0 - frac.x : frac.x) * (dy == 0 ? 1.0 - frac.y : frac.y);
      float dz = abs(sz - viewZ) / max(viewZ, 0.1);
      float w = bil / (1e-3 + dz * 25.0);
      vec4 tap = textureLod(u_ao, suv, 0.0);
      sum += vec4(tap.rgb * 2.0 - 1.0, tap.a) * w;
      wsum += w;
    }
  }
  if (wsum > 1e-5) {
    vec4 res = sum / wsum;
    float bnLen = length(res.xyz);
    return vec4(bnLen > 0.01 ? res.xyz / bnLen : vec3(0.0, 1.0, 0.0), res.a);
  }
  vec4 fallback = textureLod(u_ao, uv, 0.0);
  vec3 bn = fallback.rgb * 2.0 - 1.0;
  return vec4(dot(bn, bn) > 0.01 ? normalize(bn) : vec3(0.0, 1.0, 0.0), fallback.a);
}

vec3 rainStreaks(vec3 cam, vec3 dir, float viewZ) {
  float rain = u_wallTint.w;
  if (rain <= 0.005 || u_weather.w > 0.5 || playtestLighting()) return vec3(0.0);
  float horiz = max(length(dir.xz), 0.12);
  float yaw = atan(dir.x, dir.z);
  float pitch = dir.y / horiz;
  vec3 acc = vec3(0.0);
  for (int layer = 0; layer < 2; layer++) {
    float dist = layer == 0 ? 5.5 : 13.5;
    if (viewZ < dist + 0.4) continue;
    float cols = layer == 0 ? 92.0 : 156.0;
    float fall = u_time * (layer == 0 ? 11.5 : 8.5);
    float windTilt = (u_wind.x * cos(yaw) - u_wind.y * sin(yaw)) * u_wind.z * 0.14 + 0.055;
    vec2 p = vec2((yaw + pitch * windTilt) * cols + float(layer) * 37.3, (cam.y + pitch * dist) * (layer == 0 ? 1.45 : 1.05) + fall);
    vec2 cell = floor(p);
    vec2 f = fract(p);
    float h = fract(sin(dot(cell, vec2(127.1, 311.7))) * 43758.5453);
    if (h > (layer == 0 ? 0.26 : 0.34) * rain) continue;
    float xOff = 0.2 + 0.6 * fract(h * 19.7);
    float dx = abs(f.x - xOff);
    float streak = smoothstep(0.055, 0.0, dx) * smoothstep(0.0, 0.28, f.y) * smoothstep(1.0, 0.52, f.y);
    if (streak <= 0.001) continue;
    vec3 samplePos = cam + dir * dist;
    vec3 lampLight = vec3(0.0);
    float fade;
    int base = gasClusterBase(samplePos, fade);
    if (base >= 0) {
      uint cnt = min(g_clusters[base], 4u);
      for (uint i = 0u; i < cnt; i++) {
        uint li = gasLightIndex(base, i);
        vec4 pr = g_lights[li * 2u];
        vec3 toL = pr.xyz - samplePos;
        float d2 = dot(toL, toL), r2 = pr.w * pr.w;
        if (d2 < r2) lampLight += g_lights[li * 2u + 1u].rgb * gasAtten(d2, r2);
      }
      lampLight *= fade;
    }
    vec3 skyTint = mix(vec3(0.18, 0.24, 0.34), vec3(0.45, 0.50, 0.58), 1.0 - u_misc.y) * u_fog.w;
    vec3 dropCol = skyTint * 0.30 + u_sunColor.rgb * (0.04 * u_sunDir.w) + lampLight * 0.48;
    acc += dropCol * (streak * (layer == 0 ? 1.5 : 1.0) * rain);
  }
  return acc;
}

void main() {
  ivec2 px = ivec2(gl_FragCoord.xy);
  float depth = texelFetch(u_depth, px, 0).r;
  vec2 depthStep = vec2(abs(dFdxFine(depth)), abs(dFdyFine(depth)));
  vec2 ndc = v_uv * 2.0 - 1.0;
  vec4 nearP = u_invViewProj * vec4(ndc, 1.0, 1.0);
  vec3 dir = normalize(nearP.xyz / nearP.w - u_camPos.xyz);
  bool studio = u_studio.w > 0.5;
  if (studio && depth <= 0.0) {
    vec2 bgUv = v_uv - vec2(0.5, 0.54);
    float rad = length(bgUv * vec2(1.15, 1.0));
    float vig = smoothstep(0.05, 0.92, rad);
    vec3 bg = u_studio.rgb * mix(1.32, 0.62, vig) * mix(0.88, 1.08, smoothstep(0.0, 0.85, v_uv.y));
    if (dir.y < -0.002) {
      float tFloor = (u_focus.y - u_camPos.y) / dir.y / u_studio.w;
      if (tFloor > 0.1 && tFloor < 45.0) {
        vec3 fp = u_camPos.xyz + dir * tFloor * u_studio.w;
        vec2 off = (fp.xz - u_focus.xz) / u_studio.w;
        float distF = length(off);
        float floorMask = smoothstep(26.0, 2.0, distF) * smoothstep(-0.002, -0.06, dir.y);
        vec3 floorCol = u_studio.rgb * mix(1.20, 0.72, smoothstep(0.4, 6.5, distF));
        vec3 camRight = vec3(u_view[0][0], u_view[1][0], u_view[2][0]);
        vec2 toFoc = u_focus.xz - u_camPos.xz;
        vec2 camFwd = length(toFoc) > 1e-4 ? normalize(toFoc) : vec2(0.0, -1.0);
        vec2 shOff = off + (camRight.xz * 0.10 - camFwd * 0.08);
        float tight = exp(-dot(off, off) / 0.11);
        float soft = exp(-dot(shOff, shOff) / 0.52);
        float sh = 1.0 - clamp(tight * 0.52 + soft * 0.28, 0.0, 0.72);
        bg = mix(bg, floorCol * sh, floorMask * 0.88);
      }
    }
    o_color = vec4(bg, 1.0);
    return;
  }
  if (depth <= 0.0 && u_authoredSky > 0.0) {
    vec3 col = skyRadiance(dir, 0.0) * u_authoredSky;
    float lum = dot(col, vec3(0.2126, 0.7152, 0.0722));
    if (lum > 0.06 && dir.y > -0.02) {
      float mu = dot(dir, u_sunDir.xyz);
      if (u_sunDir.w > 0.5) col += u_sunColor.rgb * (smoothstep(0.9997, 0.99998, mu) * 14.0 + pow(max(mu, 0.0), 14.0) * 0.35);
      vec4 c = clouds(dir);
      col = styleSky(mix(col, c.rgb, c.a * 0.85), dir);
    }
    col = veilSky(col, dir);
    if (u_misc.y > 0.1 && dir.y > 0.0) {
      vec3 g = floor(dir * 300.0);
      float s0 = hash3(g);
      float star = step(0.9986, s0) * (0.35 + 0.65 * hash3(g + 3.1));
      vec3 starTint = mix(vec3(0.76, 0.86, 1.0), vec3(1.0, 0.88, 0.72), hash3(g + 9.7));
      col += starTint * (star * u_misc.y * smoothstep(0.0, 0.25, dir.y) * 0.26);
    }
    o_color = vec4(col + gaslightHaze(v_uv, 1e30) + rainStreaks(u_camPos.xyz, dir, 1e5), 1.0);  // GASLIGHT
    return;
  }
  if (depth <= 0.0) {
    vec3 col = skyRadiance(dir, 0.0) * u_misc.x;
    float mu = dot(dir, u_sunDir.xyz);
    if (u_sunDir.w > 0.5) col += u_sunColor.rgb * smoothstep(0.99992, 0.99999, mu) * 18.0;
    else col += vec3(0.85, 0.92, 1.0) * (smoothstep(0.99985, 0.99992, mu) * 0.65 + pow(max(mu, 0.0), 28.0) * 0.045);
    if (dir.y > 0.0) {
      vec3 g = floor(dir * 300.0);
      float s0 = hash3(g);
      float star = step(0.9984, s0) * (0.35 + 0.65 * hash3(g + 3.1));
      vec3 starTint = mix(vec3(0.76, 0.86, 1.0), vec3(1.0, 0.88, 0.72), hash3(g + 9.7));
      col += starTint * (star * u_misc.y * smoothstep(0.0, 0.25, dir.y) * 0.30);
    }
    vec4 c = clouds(dir);
    col = veilSky(styleSky(mix(col, c.rgb, c.a), dir), dir);
    o_color = vec4(col + gaslightHaze(v_uv, 1e30) + rainStreaks(u_camPos.xyz, dir, 1e5), 1.0);  // GASLIGHT
    return;
  }
  vec4 wp = u_invViewProj * vec4(ndc, depth, 1.0);
  vec3 world = wp.xyz / wp.w;
  float viewZ = u_misc.w / depth;
  bvec2 sameSurface = lessThan(depthStep, vec2(QUAD_DEPTH_TOLERANCE * depth));
  vec4 aoBn = sampleAoBilateral(v_uv, viewZ);
  float ao = aoBn.a;
  vec3 bentN = aoBn.xyz;
  vec3 direct = texelFetch(u_direct, px, 0).rgb;
  vec3 ambient = texelFetch(u_ambient, px, 0).rgb;
  vec3 ambTint = ambient / max(max(ambient.r, max(ambient.g, ambient.b)), 1e-4);
  vec3 aoRgb = mix(vec3(ao), ao / max(1.0 - (1.0 - ao) * ambTint * 0.45, vec3(0.25)), 0.65);
  if (!studio && ao < 0.98) {
    vec3 skyBent = skyRadiance(bentN, 5.0);
    float bentLum = max(dot(skyBent, LUMINANCE), 1e-4);
    vec3 bentTint = clamp(skyBent / bentLum, vec3(0.65), vec3(1.35));
    ambient *= mix(vec3(1.0), bentTint, (1.0 - ao) * 0.28);
  }
  if (studio) {
    o_color = vec4(direct + ambient * aoRgb, 1.0);
    return;
  }
  if (playtestLighting()) {
    o_color = vec4(applyFog(direct + ambient, world) + gaslightHaze(v_uv, viewZ), 1.0);  // GASLIGHT
    return;
  }
  float hasDirect = max(direct.r, max(direct.g, direct.b));
  float cs = hasDirect > 1e-4 ? contactShadow(world, viewZ) : 1.0;
  float gcs = hasDirect > 1e-4 ? gaslightContactShadow(world, viewZ) : 1.0;
  cs = quadAverage(cs, sameSurface);
  vec3 color = direct * (cs * gcs) + ambient * aoRgb;
  color *= 1.0 + EDGE_LIGHT * paintedEdge(px, viewZ);
  o_color = vec4(applyFog(color, world) + gaslightHaze(v_uv, viewZ) + rainStreaks(u_camPos.xyz, dir, viewZ), 1.0);  // GASLIGHT
}
)";

inline const std::string SSAO_FS = glsl::HEADER + R"(
layout(binding = 1) uniform sampler2D u_gbuf;
layout(binding = 3) uniform sampler2D u_depth;
in vec2 v_uv;
out vec4 o_ao;
vec3 worldAt(vec2 uv) {
  float d = textureLod(u_depth, uv, 0.0).r;
  vec4 p = u_invViewProj * vec4(uv * 2.0 - 1.0, d, 1.0);
  return p.xyz / p.w;
}
float integrateArc(float h1, float h2, float n) {
  float sinN = sin(n);
  float cosN = cos(n);
  return 0.25 * (-cos(2.0 * h1 - n) + cosN + 2.0 * h1 * sinN) + 0.25 * (-cos(2.0 * h2 - n) + cosN + 2.0 * h2 * sinN);
}
void main() {
  float d = textureLod(u_depth, v_uv, 0.0).r;
  if (d <= 0.0) { o_ao = vec4(0.5, 1.0, 0.5, 1.0); return; }
  float viewZ = u_misc.w / d;
  vec3 gn = textureLod(u_gbuf, v_uv, 0.0).xyz;
  vec3 p = worldAt(v_uv);
  vec3 n;
  if (dot(gn, gn) > 0.01) {
    n = normalize(gn);
  } else {
    vec2 texel = u_viewport.zw * 2.0;
    vec3 px = worldAt(v_uv + vec2(texel.x, 0.0)) - p, py = worldAt(v_uv + vec2(0.0, texel.y)) - p;
    n = normalize(cross(py, px));
  }
  vec3 V = normalize(u_camPos.xyz - p);
  if (dot(n, V) < 0.0) n = -n;
  if (viewZ > 150.0) { o_ao = vec4(n * 0.5 + 0.5, 1.0); return; }

  float rot = ign(gl_FragCoord.xy) * 3.14159265;
  float jitter = ign(gl_FragCoord.xy + vec2(17.0, 31.0));
  vec3 camRight = vec3(u_view[0][0], u_view[1][0], u_view[2][0]);
  vec3 camUp = vec3(u_view[0][1], u_view[1][1], u_view[2][1]);
  float worldRadius = mix(0.65, 2.2, smoothstep(4.0, 45.0, viewZ));
  float projScale = u_proj[1][1] * 0.5;
  float screenRad = clamp(worldRadius * projScale / max(viewZ, 0.25), 0.008, 0.11);
  float aspect = u_viewport.y * u_viewport.z;

  const int SLICES = 3;
  const int STEPS = 4;
  float visSum = 0.0;
  vec3 bentSum = vec3(0.0);
  for (int s = 0; s < SLICES; s++) {
    float phi = rot + float(s) * (3.14159265 / float(SLICES));
    vec2 dir2 = vec2(cos(phi) * aspect, sin(phi));
    vec3 sliceDir = normalize(camRight * cos(phi) + camUp * sin(phi));
    vec3 orthoDir = sliceDir - V * dot(sliceDir, V);
    vec3 axis = normalize(cross(orthoDir, V));
    vec3 projN = n - axis * dot(n, axis);
    float projLen = max(length(projN), 1e-4);
    float cosGamma = clamp(dot(projN, V) / projLen, -1.0, 1.0);
    float signN = dot(projN, orthoDir) < 0.0 ? -1.0 : 1.0;
    float gamma = signN * acos(cosGamma);
    float c1 = -1.0, c2 = -1.0;

    for (int side = 0; side < 2; side++) {
      float sgn = side == 0 ? 1.0 : -1.0;
      float maxCos = -1.0;
      for (int st = 0; st < STEPS; st++) {
        float frac = (float(st) + 0.25 + 0.7 * jitter) / float(STEPS);
        float t = frac * frac;
        vec2 suv = v_uv + dir2 * (sgn * screenRad * t);
        if (any(lessThan(suv, vec2(0.001))) || any(greaterThan(suv, vec2(0.999)))) break;
        float sd = textureLod(u_depth, suv, 0.0).r;
        if (sd <= 0.0) continue;
        vec3 sp = worldAt(suv);
        vec3 delta = sp - p;
        float dist2 = dot(delta, delta);
        if (dist2 < 1e-5) continue;
        float invDist = inversesqrt(dist2);
        float hCos = dot(delta * invDist, V);
        float fall = clamp((worldRadius * 2.2 - sqrt(dist2)) / (worldRadius * 1.4), 0.0, 1.0);
        maxCos = max(maxCos, mix(-1.0, hCos, fall));
      }
      if (side == 0) c1 = maxCos;
      else c2 = maxCos;
    }

    float h1 = gamma + max(-acos(clamp(c2, -1.0, 1.0)) - gamma, -1.5707963);
    float h2 = gamma + min(acos(clamp(c1, -1.0, 1.0)) - gamma, 1.5707963);
    visSum += projLen * integrateArc(h1, h2, gamma);
    float bentAng = 0.5 * (h1 + h2);
    vec3 bentSlice = normalize(V * cos(bentAng) + normalize(orthoDir) * sin(bentAng));
    bentSum += bentSlice * projLen;
  }

  float rawAo = clamp(pow(visSum / float(SLICES), 1.25), 0.10, 1.0);
  float distFade = 1.0 - smoothstep(100.0, 150.0, viewZ);
  float ao = mix(1.0, rawAo, distFade);
  vec3 bn = dot(bentSum, bentSum) > 1e-4 ? normalize(mix(n, normalize(bentSum), 0.65 * distFade)) : n;
  o_ao = vec4(bn * 0.5 + 0.5, ao);
}
)";

inline const std::string HIZ_COPY_CS = R"(#version 450 core
layout(local_size_x = 8, local_size_y = 8) in;
layout(binding = 0) uniform sampler2D u_depth;
layout(r32f, binding = 0) writeonly uniform image2D u_out;
void main() {
  ivec2 sz = imageSize(u_out);
  ivec2 p = ivec2(gl_GlobalInvocationID.xy);
  if (any(greaterThanEqual(p, sz))) return;
  float d = texelFetch(u_depth, p, 0).r;
  imageStore(u_out, p, vec4(d, 0.0, 0.0, 0.0));
}
)";

inline const std::string HIZ_DOWN_CS = R"(#version 450 core
layout(local_size_x = 8, local_size_y = 8) in;
layout(binding = 0) uniform sampler2D u_src;
layout(r32f, binding = 0) writeonly uniform image2D u_out;
uniform int u_srcMip;
void main() {
  ivec2 dstSz = imageSize(u_out);
  ivec2 p = ivec2(gl_GlobalInvocationID.xy);
  if (any(greaterThanEqual(p, dstSz))) return;
  ivec2 srcSz = textureSize(u_src, u_srcMip);
  ivec2 base = p * 2;
  ivec2 hi = srcSz - 1;
  float d0 = texelFetch(u_src, min(base, hi), u_srcMip).r;
  float d1 = texelFetch(u_src, min(base + ivec2(1, 0), hi), u_srcMip).r;
  float d2 = texelFetch(u_src, min(base + ivec2(0, 1), hi), u_srcMip).r;
  float d3 = texelFetch(u_src, min(base + ivec2(1, 1), hi), u_srcMip).r;
  float m = max(max(d0, d1), max(d2, d3));
  if ((srcSz.x & 1) != 0 && p.x == dstSz.x - 1) {
    m = max(m, texelFetch(u_src, min(base + ivec2(2, 0), hi), u_srcMip).r);
    m = max(m, texelFetch(u_src, min(base + ivec2(2, 1), hi), u_srcMip).r);
  }
  if ((srcSz.y & 1) != 0 && p.y == dstSz.y - 1) {
    m = max(m, texelFetch(u_src, min(base + ivec2(0, 2), hi), u_srcMip).r);
    m = max(m, texelFetch(u_src, min(base + ivec2(1, 2), hi), u_srcMip).r);
  }
  imageStore(u_out, p, vec4(m, 0.0, 0.0, 0.0));
}
)";

inline const std::string SSGI_FS = glsl::HEADER + R"(
layout(binding = 0) uniform sampler2D u_scene;
layout(binding = 1) uniform sampler2D u_gbuf;
layout(binding = 2) uniform sampler2D u_hiz;
layout(binding = 3) uniform sampler2D u_depth;
uniform int u_hizMaxMip;
in vec2 v_uv;
out vec4 o_gi;

void main() {
  float depth = textureLod(u_depth, v_uv, 0.0).r;
  if (depth <= 0.0) { o_gi = vec4(0.0); return; }
  vec4 gb = textureLod(u_gbuf, v_uv, 0.0);
  if (dot(gb.xyz, gb.xyz) < 0.01) { o_gi = vec4(0.0); return; }
  float viewZ = u_misc.w / depth;
  float distFade = 1.0 - smoothstep(65.0, 125.0, viewZ);
  if (distFade <= 0.005) { o_gi = vec4(0.0); return; }

  vec3 N = normalize(gb.xyz);
  vec4 wp = u_invViewProj * vec4(v_uv * 2.0 - 1.0, depth, 1.0);
  vec3 world = wp.xyz / wp.w;
  vec3 up = abs(N.y) < 0.99 ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0);
  vec3 T = normalize(cross(up, N));
  vec3 B = cross(N, T);

  float framePhase = fract(u_misc.z * 0.6180339);
  float jitter = ign(gl_FragCoord.xy + framePhase * 37.0);
  float ang0 = (jitter + framePhase) * 6.2831853;
  vec3 bounceSum = vec3(0.0);
  float wSum = 0.0;
  vec4 c0 = u_viewProj * vec4(world + N * 0.08, 1.0);

  for (int r = 0; r < 2; r++) {
    float phi = ang0 + float(r) * 3.14159265 + 0.45 * fract(jitter * 7.3 + float(r) * 0.41);
    float cosTh = mix(0.28, 0.88, fract(jitter * 3.7 + float(r) * 0.5 + framePhase * 0.381966));
    float sinTh = sqrt(max(1.0 - cosTh * cosTh, 0.0));
    vec3 rayDir = normalize(T * (cos(phi) * sinTh) + B * (sin(phi) * sinTh) + N * cosTh);
    vec4 cDir = u_viewProj * vec4(rayDir, 0.0);

    float stepLen = 0.48 + viewZ * 0.015;
    float t = stepLen * (0.45 + 0.75 * fract(jitter * 5.1 + float(r) * 0.37));
    int mip = 1;
    for (int s = 0; s < 11; s++) {
      vec4 c = c0 + cDir * t;
      if (c.w <= 0.0) break;
      vec2 suv = c.xy / c.w * 0.5 + 0.5;
      if (any(lessThan(suv, vec2(0.0))) || any(greaterThan(suv, vec2(1.0)))) break;
      float rayD = u_misc.w / c.w;
      float hz = textureLod(u_hiz, suv, float(min(mip, u_hizMaxMip))).r;
      if (hz > 0.0 && rayD <= hz) {
        float sceneZ = u_misc.w / hz;
        float diff = c.w - sceneZ;
        if (diff > 0.06 && diff < 1.8 + stepLen * 2.5) {
          vec3 rad = min(textureLod(u_scene, suv, 0.0).rgb, vec3(3.2));
          vec2 ef = smoothstep(vec2(0.0), vec2(0.08), suv) * smoothstep(vec2(1.0), vec2(0.92), suv);
          float atten = 1.0 / (1.0 + 0.08 * t * t);
          bounceSum += rad * (cosTh * atten * ef.x * ef.y);
          break;
        }
      }
      t += stepLen;
      stepLen *= 1.24;
      if (s == 3 || s == 6) mip = min(mip + 1, u_hizMaxMip);
    }
    wSum += 1.0;
  }
  o_gi = vec4(bounceSum / max(wSum, 1.0) * distFade, 1.0);
}
)";

inline const std::string SSGI_BLUR_FS = R"(#version 450 core
layout(binding = 0) uniform sampler2D u_gi;
layout(binding = 1) uniform sampler2D u_gbuf;
layout(binding = 3) uniform sampler2D u_depth;
uniform float u_near;
in vec2 v_uv;
out vec4 o_gi;
void main() {
  vec2 ts = 1.0 / vec2(textureSize(u_gi, 0));
  float zc = u_near / max(textureLod(u_depth, v_uv, 0.0).r, 1e-7);
  vec3 nc = textureLod(u_gbuf, v_uv, 0.0).xyz;
  bool hasNc = dot(nc, nc) > 0.01;
  if (hasNc) nc = normalize(nc);
  vec3 sum = vec3(0.0);
  float wsum = 0.0;
  for (int y = -2; y <= 1; y++) {
    for (int x = -2; x <= 1; x++) {
      vec2 off = vec2(x, y) + 0.5;
      vec2 uv = v_uv + off * ts;
      float z = u_near / max(textureLod(u_depth, uv, 0.0).r, 1e-7);
      float spatial = exp(-dot(off, off) * 0.28);
      float depthW = 1.0 / (1e-3 + abs(z - zc) / max(zc, 0.1) * 32.0);
      float normW = 1.0;
      if (hasNc) {
        vec3 ns = textureLod(u_gbuf, uv, 0.0).xyz;
        if (dot(ns, ns) > 0.01) normW = max(pow(max(dot(nc, normalize(ns)), 0.0), 5.0), 0.02);
      }
      float w = spatial * depthW * normW;
      sum += textureLod(u_gi, uv, 0.0).rgb * w;
      wsum += w;
    }
  }
  o_gi = vec4(sum / max(wsum, 1e-5), 1.0);
}
)";

inline const std::string SSR_FS = glsl::HEADER + R"(
layout(binding = 0) uniform sampler2D u_scene;
layout(binding = 1) uniform sampler2D u_gbuf;
layout(binding = 2) uniform sampler2D u_hiz;
layout(binding = 3) uniform sampler2D u_depth;
layout(binding = 4) uniform sampler2D u_ssgi;
uniform int u_hizMaxMip;
uniform float u_ssgiGain;
in vec2 v_uv;
out vec4 o_color;

void main() {
  ivec2 px = ivec2(gl_FragCoord.xy);
  vec3 base = texelFetch(u_scene, px, 0).rgb;
  float depth = texelFetch(u_depth, px, 0).r;
  if (depth <= 0.0) { o_color = vec4(base, 1.0); return; }
  vec4 gb = texelFetch(u_gbuf, px, 0);
  if (dot(gb.xyz, gb.xyz) < 0.01) { o_color = vec4(base, 1.0); return; }
  float rough = abs(gb.w);
  bool metallic = gb.w < 0.0;
  if (u_ssgiGain > 0.0 && !metallic) {
    vec3 gi = textureLod(u_ssgi, v_uv, 0.0).rgb;
    float baseLum = dot(base, vec3(0.2126, 0.7152, 0.0722));
    float shadowBoost = mix(1.0, 0.45, smoothstep(0.15, 1.5, baseLum));
    base += gi * (u_ssgiGain * shadowBoost * mix(0.65, 1.0, rough));
  }
  if (rough > 0.54) { o_color = vec4(base, 1.0); return; }

  float viewZ = u_misc.w / depth;
  float distFade = 1.0 - smoothstep(105.0, 185.0, viewZ);
  if (distFade <= 0.001) { o_color = vec4(base, 1.0); return; }

  vec3 N = normalize(gb.xyz);
  vec2 ndc = v_uv * 2.0 - 1.0;
  vec4 wp = u_invViewProj * vec4(ndc, depth, 1.0);
  vec3 world = wp.xyz / wp.w;
  vec3 V = normalize(u_camPos.xyz - world);
  vec3 R = reflect(-V, N);
  if (dot(R, N) <= 0.0) { o_color = vec4(base, 1.0); return; }
  float facingFade = smoothstep(-0.25, 0.25, -dot(R, V));
  if (facingFade <= 0.001) { o_color = vec4(base, 1.0); return; }

  vec4 c0 = u_viewProj * vec4(world, 1.0);
  vec4 cDir = u_viewProj * vec4(R, 0.0);
  float jitter = ign(gl_FragCoord.xy);
  float baseStep = 0.22 + viewZ * 0.008;
  float t = baseStep * (0.6 + 0.8 * jitter);
  float prevT = 0.0;
  int mip = 0;
  int stayMip = 0;
  vec2 hitUv = vec2(-1.0);
  float hitT = 0.0;
  bool hit = false;

  for (int i = 0; i < 44; i++) {
    vec4 c = c0 + cDir * t;
    if (c.w <= 0.0) break;
    vec2 uv = c.xy / c.w * 0.5 + 0.5;
    if (any(lessThan(uv, vec2(0.0))) || any(greaterThan(uv, vec2(1.0)))) break;
    float rayDepth = u_misc.w / c.w;
    float hizDepth = textureLod(u_hiz, uv, float(mip)).r;
    if (hizDepth > 0.0 && rayDepth <= hizDepth) {
      if (mip > 0) {
        mip--;
        stayMip = 3;
        t = prevT + baseStep * exp2(float(mip) * 0.75);
        continue;
      }
      float sceneZ = u_misc.w / hizDepth;
      float diff = c.w - sceneZ;
      float stepNow = max(t - prevT, baseStep);
      float thick = 0.65 + stepNow * 2.2;
      if (diff > 0.02 && diff < thick) {
        float lo = prevT, hi = t;
        for (int b = 0; b < 5; b++) {
          float mid = 0.5 * (lo + hi);
          vec4 mc = c0 + cDir * mid;
          vec2 muv = mc.xy / mc.w * 0.5 + 0.5;
          float md = textureLod(u_depth, muv, 0.0).r;
          float mdiff = mc.w - (md > 0.0 ? u_misc.w / md : 1e5);
          if (mdiff > 0.02) { hi = mid; uv = muv; } else { lo = mid; }
        }
        hitUv = uv;
        hitT = 0.5 * (lo + hi);
        hit = true;
        break;
      }
    } else if (stayMip > 0) {
      stayMip--;
    } else if (mip < u_hizMaxMip && i > 2) {
      mip++;
    }
    prevT = t;
    t += baseStep * exp2(float(mip) * 0.75);
    baseStep *= 1.045;
  }

  if (!hit) { o_color = vec4(base, 1.0); return; }

  vec2 edge = smoothstep(vec2(0.0), vec2(0.10), hitUv) * smoothstep(vec2(1.0), vec2(0.90), hitUv);
  float edgeFade = edge.x * edge.y;
  float roughFade = 1.0 - smoothstep(0.08, 0.54, rough);
  float NoV = clamp(dot(N, V), 0.0, 1.0);
  float f0 = metallic ? 0.52 : 0.04;
  float fres = f0 + (1.0 - f0) * pow(1.0 - NoV, 4.2);
  float weight = clamp(fres * roughFade * edgeFade * distFade * facingFade * (metallic ? 0.88 : 0.96), 0.0, 0.90);

  float cone = clamp((rough * 1.15 + 0.015) * (0.45 + hitT * 0.24), 0.0, 0.42);
  vec2 blurRad = u_viewport.zw * (1.0 + cone * 28.0);
  float ang0 = jitter * 6.2831853;
  vec3 reflSum = vec3(0.0);
  float wSum = 0.0;
  for (int k = 0; k < 9; k++) {
    float r = k == 0 ? 0.0 : sqrt(float(k) / 8.0);
    float ang = float(k) * 2.39996323 + ang0;
    vec2 suv = clamp(hitUv + vec2(cos(ang), sin(ang)) * (r * blurRad), vec2(0.001), vec2(0.999));
    vec3 tap = min(textureLod(u_scene, suv, 0.0).rgb, vec3(18.0));
    float kw = 1.0 / (1.0 + 0.12 * dot(tap, vec3(0.2126, 0.7152, 0.0722)));
    float rw = (k == 0 ? 1.4 : 1.0) * kw;
    reflSum += tap * rw;
    wSum += rw;
  }
  vec3 refl = reflSum / max(wSum, 1e-4);

  o_color = vec4(base * (1.0 - weight * 0.68) + refl * weight, 1.0);
}
)";

inline const std::string AO_BLUR_FS = R"(#version 450 core
layout(binding = 0) uniform sampler2D u_ao;
layout(binding = 1) uniform sampler2D u_gbuf;
layout(binding = 3) uniform sampler2D u_depth;
uniform float u_near;
in vec2 v_uv;
out vec4 o_ao;
void main() {
  vec2 ts = 1.0 / vec2(textureSize(u_ao, 0));
  float zc = u_near / max(textureLod(u_depth, v_uv, 0.0).r, 1e-7);
  vec3 nc = textureLod(u_gbuf, v_uv, 0.0).xyz;
  bool hasNc = dot(nc, nc) > 0.01;
  if (hasNc) nc = normalize(nc);
  vec4 sum = vec4(0.0);
  float wsum = 0.0;
  for (int y = -2; y <= 1; y++)
    for (int x = -2; x <= 1; x++) {
      vec2 off = vec2(x, y) + 0.5;
      vec2 uv = v_uv + off * ts;
      float z = u_near / max(textureLod(u_depth, uv, 0.0).r, 1e-7);
      float spatial = exp(-dot(off, off) * 0.32);
      float depthW = 1.0 / (1e-3 + abs(z - zc) / zc * 40.0);
      float normW = 1.0;
      if (hasNc) {
        vec3 ns = textureLod(u_gbuf, uv, 0.0).xyz;
        if (dot(ns, ns) > 0.01) normW = max(pow(max(dot(nc, normalize(ns)), 0.0), 6.0), 0.02);
      }
      float w = spatial * depthW * normW;
      vec4 tap = textureLod(u_ao, uv, 0.0);
      sum += vec4(tap.rgb * 2.0 - 1.0, tap.a) * w;
      wsum += w;
    }
  vec4 avg = sum / max(wsum, 1e-5);
  float bnLen = length(avg.xyz);
  vec3 bn = bnLen > 0.01 ? avg.xyz / bnLen : (hasNc ? nc : vec3(0.0, 1.0, 0.0));
  o_ao = vec4(bn * 0.5 + 0.5, clamp(avg.a, 0.0, 1.0));
}
)";

inline const std::string LUMINANCE_FS = R"(#version 450 core
layout(binding = 0) uniform sampler2D u_hdr;
in vec2 v_uv;
out float o_lum;
void main() {
  vec3 c = textureLod(u_hdr, v_uv, 0.0).rgb;
  o_lum = log2(max(dot(c, vec3(0.2126, 0.7152, 0.0722)), 1e-4));
}
)";

inline const std::string EXPOSURE_CS = R"(#version 450 core
layout(local_size_x = 1) in;
layout(binding = 0) uniform sampler2D u_logLum;
layout(r32f, binding = 0) uniform image2D u_exposure;
uniform float u_dt;
uniform float u_lod;
uniform float u_bias;
uniform float u_key;
uniform float u_fixed;
void main() {
  if (u_fixed > 0.0) {
    imageStore(u_exposure, ivec2(0), vec4(u_fixed));
    return;
  }
  float avgLog = textureLod(u_logLum, vec2(0.5), u_lod).r;
  float target = u_key / exp2(avgLog) * u_bias;
  target = clamp(target, 0.05, 16.0);
  float cur = imageLoad(u_exposure, ivec2(0)).r;
  if (!(cur > 0.0) || cur > 1e6) cur = target;
  float rate = target > cur ? 3.0 : 1.2;
  float e = cur + (target - cur) * (1.0 - exp(-u_dt * rate));
  imageStore(u_exposure, ivec2(0), vec4(e));
}
)";

inline const std::string BLOOM_PREFILTER_FS = glsl::HEADER + R"(
layout(binding = 0) uniform sampler2D u_src;
layout(binding = 1) uniform sampler2D u_exposure;
in vec2 v_uv;
out vec4 o_color;
vec3 saneBloomTap(vec3 x) {
  bvec3 bad = bvec3(isnan(x.r) || isinf(x.r), isnan(x.g) || isinf(x.g), isnan(x.b) || isinf(x.b));
  return mix(clamp(x, vec3(0.0), vec3(64.0)), vec3(0.0), bad);
}
float karisWeight(vec3 c) { return 1.0 / (1.0 + dot(c, vec3(0.2126, 0.7152, 0.0722))); }
void main() {
  vec2 ts = 1.0 / vec2(textureSize(u_src, 0));
  float expv = texelFetch(u_exposure, ivec2(0), 0).r;
  vec3 c0 = saneBloomTap(texture(u_src, v_uv).rgb) * expv;
  vec3 c1 = saneBloomTap(texture(u_src, v_uv + ts * vec2(-1, -1)).rgb) * expv;
  vec3 c2 = saneBloomTap(texture(u_src, v_uv + ts * vec2(1, -1)).rgb) * expv;
  vec3 c3 = saneBloomTap(texture(u_src, v_uv + ts * vec2(-1, 1)).rgb) * expv;
  vec3 c4 = saneBloomTap(texture(u_src, v_uv + ts * vec2(1, 1)).rgb) * expv;
  float w0 = karisWeight(c0) * 0.5, w1 = karisWeight(c1) * 0.125, w2 = karisWeight(c2) * 0.125, w3 = karisWeight(c3) * 0.125, w4 = karisWeight(c4) * 0.125;
  vec3 c = (c0 * w0 + c1 * w1 + c2 * w2 + c3 * w3 + c4 * w4) / max(w0 + w1 + w2 + w3 + w4, 1e-4);
  float br = max(c.r, max(c.g, c.b));
  float soft = clamp(br - style.bloomKnee, 0.0, 1.0);
  soft = soft * soft * 0.5;
  float w = max(soft, br - style.bloomThreshold) / max(br, 1e-4);
  o_color = vec4(min(max(c * w, vec3(0.0)), vec3(16.0)), 1.0);
}
)";

inline const std::string BLOOM_DOWN_FS = R"(#version 450 core
layout(binding = 0) uniform sampler2D u_src;
in vec2 v_uv;
out vec4 o_color;
void main() {
  vec2 ts = 1.0 / vec2(textureSize(u_src, 0));
  vec3 a = texture(u_src, v_uv + ts * vec2(-2.0,  2.0)).rgb;
  vec3 b = texture(u_src, v_uv + ts * vec2( 0.0,  2.0)).rgb;
  vec3 c = texture(u_src, v_uv + ts * vec2( 2.0,  2.0)).rgb;
  vec3 d = texture(u_src, v_uv + ts * vec2(-2.0,  0.0)).rgb;
  vec3 e = texture(u_src, v_uv).rgb;
  vec3 f = texture(u_src, v_uv + ts * vec2( 2.0,  0.0)).rgb;
  vec3 g = texture(u_src, v_uv + ts * vec2(-2.0, -2.0)).rgb;
  vec3 h = texture(u_src, v_uv + ts * vec2( 0.0, -2.0)).rgb;
  vec3 i = texture(u_src, v_uv + ts * vec2( 2.0, -2.0)).rgb;
  vec3 j = texture(u_src, v_uv + ts * vec2(-1.0,  1.0)).rgb;
  vec3 k = texture(u_src, v_uv + ts * vec2( 1.0,  1.0)).rgb;
  vec3 l = texture(u_src, v_uv + ts * vec2(-1.0, -1.0)).rgb;
  vec3 m = texture(u_src, v_uv + ts * vec2( 1.0, -1.0)).rgb;
  vec3 outCol = e * 0.125;
  outCol += (a + c + g + i) * 0.03125;
  outCol += (b + d + f + h) * 0.0625;
  outCol += (j + k + l + m) * 0.125;
  o_color = vec4(outCol, 1.0);
}
)";

inline const std::string BLOOM_UP_FS = R"(#version 450 core
layout(binding = 0) uniform sampler2D u_src;
in vec2 v_uv;
out vec4 o_color;
void main() {
  vec2 ts = 1.35 / vec2(textureSize(u_src, 0));
  vec3 c = texture(u_src, v_uv).rgb * 4.0;
  c += (texture(u_src, v_uv + ts * vec2(-1, 0)).rgb + texture(u_src, v_uv + ts * vec2(1, 0)).rgb +
        texture(u_src, v_uv + ts * vec2(0, -1)).rgb + texture(u_src, v_uv + ts * vec2(0, 1)).rgb) * 2.0;
  c += texture(u_src, v_uv + ts * vec2(-1, -1)).rgb + texture(u_src, v_uv + ts * vec2(1, -1)).rgb +
       texture(u_src, v_uv + ts * vec2(-1, 1)).rgb + texture(u_src, v_uv + ts * vec2(1, 1)).rgb;
  o_color = vec4(c / 16.0, 1.0);
}
)";

inline const std::string TAA_FS = R"(#version 450 core
layout(binding = 0) uniform sampler2D u_curr;
layout(binding = 1) uniform sampler2D u_hist;
layout(binding = 2) uniform sampler2D u_vel;
layout(binding = 3) uniform sampler2D u_depth;
uniform mat4 u_currInvViewProj;
uniform mat4 u_currUnjitVP;
uniform mat4 u_prevUnjitVP;
uniform int u_valid;
uniform int u_upscale;
uniform vec2 u_jitterPixels;
in vec2 v_uv;
out vec4 o_color;

vec3 rgbToYCoCg(vec3 c) {
  return vec3(0.25 * c.r + 0.5 * c.g + 0.25 * c.b, 0.5 * c.r - 0.5 * c.b, -0.25 * c.r + 0.5 * c.g - 0.25 * c.b);
}
vec3 yCoCgToRgb(vec3 c) {
  float t = c.x - c.z;
  return max(vec3(t + c.y, c.x + c.z, t - c.y), vec3(0.0));
}
vec3 toneWeight(vec3 c) {
  float l = dot(max(c, vec3(0.0)), vec3(0.2126, 0.7152, 0.0722));
  return max(c, vec3(0.0)) / (1.0 + l);
}
vec3 toneUnweight(vec3 c) {
  float l = dot(c, vec3(0.2126, 0.7152, 0.0722));
  return c / max(1.0 - l, 1e-4);
}
vec3 sampleCatmullRom(sampler2D tex, vec2 uv, vec2 texSize) {
  vec2 pos = uv * texSize;
  vec2 center = floor(pos - 0.5) + 0.5;
  vec2 f = pos - center;
  vec2 f2 = f * f;
  vec2 f3 = f2 * f;
  vec2 w0 = f2 - 0.5 * (f3 + f);
  vec2 w1 = 1.5 * f3 - 2.5 * f2 + 1.0;
  vec2 w3 = 0.5 * (f3 - f2);
  vec2 w2 = 1.0 - w0 - w1 - w3;
  vec2 w12 = w1 + w2;
  vec2 tc0 = (center - 1.0) / texSize;
  vec2 tc12 = (center + w2 / max(w12, vec2(1e-5))) / texSize;
  vec2 tc3 = (center + 2.0) / texSize;
  vec2 invMax = 1.0 - 0.5 / texSize;
  vec2 invMin = 0.5 / texSize;
  tc0 = clamp(tc0, invMin, invMax);
  tc12 = clamp(tc12, invMin, invMax);
  tc3 = clamp(tc3, invMin, invMax);
  vec3 res = textureLod(tex, vec2(tc12.x, tc0.y), 0.0).rgb * (w12.x * w0.y)
           + textureLod(tex, vec2(tc0.x, tc12.y), 0.0).rgb * (w0.x * w12.y)
           + textureLod(tex, vec2(tc12.x, tc12.y), 0.0).rgb * (w12.x * w12.y)
           + textureLod(tex, vec2(tc3.x, tc12.y), 0.0).rgb * (w3.x * w12.y)
           + textureLod(tex, vec2(tc12.x, tc3.y), 0.0).rgb * (w12.x * w3.y);
  float wSum = w12.x * w0.y + w0.x * w12.y + w12.x * w12.y + w3.x * w12.y + w12.x * w3.y;
  return max(res / max(wSum, 1e-4), vec3(0.0));
}
const float RECONSTRUCTION_SHARPNESS = 2.2, SAMPLE_FALLOFF = 1.2, LEAST_TRUST = 0.12;
vec3 clipAabb(vec3 aabbMin, vec3 aabbMax, vec3 p) {
  vec3 center = 0.5 * (aabbMax + aabbMin);
  vec3 ext = max(0.5 * (aabbMax - aabbMin), vec3(1e-5));
  vec3 v = p - center;
  vec3 units = abs(v / ext);
  float maxU = max(units.x, max(units.y, units.z));
  return maxU > 1.0 ? center + v / maxU : p;
}

void main() {
  ivec2 sz = textureSize(u_curr, 0);
  ivec2 hi = sz - 1;
  vec2 outputSize = vec2(textureSize(u_hist, 0));
  bool upscale = u_upscale != 0;
  vec2 samplePoint = v_uv * vec2(sz) + u_jitterPixels;
  ivec2 px = clamp(upscale ? ivec2(floor(samplePoint)) : ivec2(gl_FragCoord.xy), ivec2(0), hi);
  vec3 curr = max(texelFetch(u_curr, px, 0).rgb, vec3(0.0));
  if (u_valid == 0 && !upscale) {
    o_color = vec4(curr, 1.0);
    return;
  }

  float bestD = 0.0;
  ivec2 bestPx = px;
  vec3 m1 = vec3(0.0);
  vec3 m2 = vec3(0.0);
  vec4 rebuilt = vec4(0.0);
  for (int y = -1; y <= 1; y++) {
    for (int x = -1; x <= 1; x++) {
      ivec2 sp = clamp(px + ivec2(x, y), ivec2(0), hi);
      float d = texelFetch(u_depth, sp, 0).r;
      if (d > bestD) { bestD = d; bestPx = sp; }
      vec3 weighted = toneWeight(texelFetch(u_curr, sp, 0).rgb);
      vec2 away = vec2(sp) + 0.5 - samplePoint;
      rebuilt += vec4(weighted, 1.0) * exp(-RECONSTRUCTION_SHARPNESS * dot(away, away));
      vec3 sc = rgbToYCoCg(weighted);
      m1 += sc;
      m2 += sc * sc;
    }
  }
  m1 /= 9.0;
  vec3 sigma = sqrt(max(m2 / 9.0 - m1 * m1, vec3(0.0)));
  float trust = 1.0;
  if (upscale) {
    curr = toneUnweight(rebuilt.rgb / max(rebuilt.a, 1e-4));
    vec2 outputPixelsAway = (vec2(px) + 0.5 - samplePoint) * outputSize / vec2(sz);
    trust = max(exp(-SAMPLE_FALLOFF * dot(outputPixelsAway, outputPixelsAway)), LEAST_TRUST);
    if (u_valid == 0) {
      o_color = vec4(curr, 1.0);
      return;
    }
  }

  vec2 objVel = texelFetch(u_vel, bestPx, 0).rg;
  vec2 vel;
  if (dot(objVel, objVel) > 1e-10) {
    vel = objVel;
  } else {
    vec2 dUv = (vec2(bestPx) + 0.5) / vec2(sz);
    float reprojD = bestD > 0.0 ? bestD : 1e-4;
    vec4 wp = u_currInvViewProj * vec4(dUv * 2.0 - 1.0, reprojD, 1.0);
    wp.xyz /= max(abs(wp.w), 1e-6) * sign(wp.w >= 0.0 ? 1.0 : -1.0);
    vec4 cCurr = u_currUnjitVP * vec4(wp.xyz, 1.0);
    vec4 cPrev = u_prevUnjitVP * vec4(wp.xyz, 1.0);
    if (cPrev.w <= 1e-4 || cCurr.w <= 1e-4) {
      o_color = vec4(curr, 1.0);
      return;
    }
    vel = (cCurr.xy / cCurr.w - cPrev.xy / cPrev.w) * 0.5;
  }
  vec2 prevUv = v_uv - vel;
  if (any(lessThan(prevUv, vec2(0.0))) || any(greaterThan(prevUv, vec2(1.0)))) {
    o_color = vec4(curr, 1.0);
    return;
  }

  float speed = length(vel * outputSize);
  float gamma = mix(1.18, 0.90, clamp(speed * 0.25, 0.0, 1.0));
  vec3 aabbMin = m1 - gamma * sigma;
  vec3 aabbMax = m1 + gamma * sigma;

  vec3 histRgb = sampleCatmullRom(u_hist, prevUv, outputSize);
  vec3 histY = rgbToYCoCg(toneWeight(histRgb));
  vec3 clippedY = clipAabb(aabbMin, aabbMax, histY);
  float clipDist = length(histY - clippedY);
  vec3 currY = rgbToYCoCg(toneWeight(curr));

  float alpha = mix(0.07, 0.24, clamp(speed * 0.15, 0.0, 1.0));
  alpha = clamp(alpha + clamp(clipDist * 1.4, 0.0, 0.22), 0.07, 0.45);
  alpha *= mix(trust, 1.0, 0.5 * clamp(speed * 0.15, 0.0, 1.0));
  vec3 blended = toneUnweight(yCoCgToRgb(mix(clippedY, currY, alpha)));
  bvec3 bad = bvec3(isnan(blended.r) || isinf(blended.r), isnan(blended.g) || isinf(blended.g), isnan(blended.b) || isinf(blended.b));
  blended = mix(max(blended, vec3(0.0)), curr, bad);
  o_color = vec4(blended, 1.0);
}
)";

inline const std::string DOF_FS = R"(#version 450 core
layout(binding = 0) uniform sampler2D u_hdr;
layout(binding = 2) uniform sampler2D u_vel;
layout(binding = 3) uniform sampler2D u_depth;
uniform float u_near;
uniform vec4 u_dofParams;
in vec2 v_uv;
out vec4 o_color;

float dofIgn(vec2 p) { return fract(52.9829189 * fract(dot(p, vec2(0.06711056, 0.00583715)))); }

float circleOfConfusion(float z) {
  if (u_dofParams.z <= 0.0) return 0.0;
  return smoothstep(u_dofParams.x, u_dofParams.x + u_dofParams.y, z) * u_dofParams.z;
}

void main() {
  vec2 texSize = vec2(textureSize(u_hdr, 0));
  vec2 invSize = 1.0 / texSize;
  vec3 center = textureLod(u_hdr, v_uv, 0.0).rgb;
  float d0 = textureLod(u_depth, v_uv, 0.0).r;
  float z0 = d0 > 0.0 ? u_near / d0 : 1e5;

  vec3 res = center;
  if (u_dofParams.w > 0.0) {
    vec2 vel = textureLod(u_vel, v_uv, 0.0).rg;
    float pxSpeed = length(vel * texSize);
    if (pxSpeed > 2.8) {
      vec2 stepUv = vel * (min(pxSpeed, 6.0) / max(pxSpeed, 1e-4)) * (0.20 * u_dofParams.w);
      vec3 mbSum = center;
      float mbW = 1.0;
      for (int k = -2; k <= 2; k++) {
        if (k == 0) continue;
        vec2 suv = clamp(v_uv + stepUv * float(k), vec2(0.001), vec2(0.999));
        float sd = textureLod(u_depth, suv, 0.0).r;
        float sz = sd > 0.0 ? u_near / sd : 1e5;
        float depthOk = smoothstep(-0.35, 0.15, z0 - sz + 0.25);
        mbSum += textureLod(u_hdr, suv, 0.0).rgb * depthOk;
        mbW += depthOk;
      }
      res = mbSum / max(mbW, 1.0);
    }
  }

  float coc = circleOfConfusion(z0);
  if (coc > 0.25) {
    int taps = coc < 2.0 ? 8 : 12;
    float invTaps = 1.0 / float(taps);
    float ang0 = dofIgn(gl_FragCoord.xy) * 6.2831853;
    vec3 acc = res;
    float wSum = 1.0;
    for (int i = 0; i < taps; i++) {
      float r = sqrt((float(i) + 0.5) * invTaps) * coc;
      float ang = float(i) * 2.39996323 + ang0;
      vec2 suv = clamp(v_uv + vec2(cos(ang), sin(ang)) * (r * invSize), vec2(0.001), vec2(0.999));
      float sd = textureLod(u_depth, suv, 0.0).r;
      float sz = sd > 0.0 ? u_near / sd : 1e5;
      float scoc = circleOfConfusion(sz);
      float w = (sz >= z0 - 0.5 ? 1.0 : smoothstep(0.15, 0.65, scoc / max(coc, 1e-3)));
      vec3 tap = textureLod(u_hdr, suv, 0.0).rgb;
      float bokehBoost = 1.0 + 0.35 * smoothstep(1.2, 4.0, dot(tap, vec3(0.2126, 0.7152, 0.0722)));
      acc += tap * (w * bokehBoost);
      wSum += w * bokehBoost;
    }
    res = acc / max(wSum, 1e-4);
  }
  o_color = vec4(res, 1.0);
}
)";

inline const std::string TONEMAP_FS = glsl::HEADER + R"(
layout(binding = 0) uniform sampler2D u_hdr;
layout(binding = 1) uniform sampler2D u_bloom;
layout(binding = 2) uniform sampler2D u_exposure;
layout(binding = 3) uniform sampler2D u_depth;
uniform vec3 u_mood;
uniform float u_blowDarkness;
uniform vec3 u_blowAt;
layout(binding = 4) uniform sampler2D u_normals;
uniform vec4 u_drama;
uniform vec4 u_dramaFocus;
uniform vec3 u_dramaAccent;
uniform float u_stillness;
in vec2 v_uv;
out vec4 o_color;
const vec3 LUMA = vec3(0.2126, 0.7152, 0.0722);
const int TONEMAP_FILMIC = 1;
const int TONEMAP_PAINTED = 2;

vec3 acesFitted(vec3 c) {
  const mat3 inM = mat3(0.59719, 0.07600, 0.02840, 0.35458, 0.90834, 0.13383, 0.04823, 0.01566, 0.83777);
  const mat3 outM = mat3(1.60475, -0.10208, -0.00327, -0.53108, 1.10813, -0.07276, -0.07367, -0.00605, 1.07602);
  c = inM * c;
  vec3 a = c * (c + 0.0245786) - 0.000090537;
  vec3 b = c * (0.983729 * c + 0.4329510) + 0.238081;
  return clamp(outM * (a / b), 0.0, 1.0);
}
vec3 agxTonemap(vec3 c) {
  const mat3 agxIn = mat3(
    0.84247906, 0.04232824, 0.04237565,
    0.07843360, 0.87846864, 0.07843360,
    0.07922375, 0.07916613, 0.87914297);
  const mat3 agxOut = mat3(
    1.19687901, -0.05289685, -0.05297164,
    -0.09802088, 1.15190313, -0.09804345,
    -0.09902974, -0.09896118, 1.15107367);
  const float minEv = -12.47393;
  const float maxEv = 4.026069;
  c = agxIn * max(c, vec3(0.0));
  c = clamp(log2(max(c, vec3(1e-10))), minEv, maxEv);
  c = (c - minEv) / (maxEv - minEv);
  vec3 x2 = c * c;
  vec3 x4 = x2 * x2;
  c = 15.5 * x4 * x2 - 40.14 * x4 * c + 31.96 * x4 - 6.868 * x2 * c + 0.4298 * x2 + 0.1191 * c - 0.00232;
  c = clamp(agxOut * c, 0.0, 1.0);
  float l = dot(c, LUMA);
  c = pow(max(c, vec3(0.0)), vec3(1.14));
  c = max(mix(vec3(l), c, 1.12), vec3(0.0));
  return pow(clamp(c, 0.0, 1.0), vec3(2.2));
}
vec3 hableCurve(vec3 x) {
  const float A = 0.15, B = 0.50, C = 0.10, D = 0.20, E = 0.02, F = 0.30;
  return (x * (A * x + C * B) + D * E) / (x * (A * x + B) + D * F) - E / F;
}
vec3 hableFilmic(vec3 c) {
  const float WHITE_POINT = 11.2, EXPOSURE_BIAS = 2.0;
  return clamp(hableCurve(c * EXPOSURE_BIAS) / hableCurve(vec3(WHITE_POINT)), 0.0, 1.0);
}
vec3 acesOnLuminance(vec3 c) {
  float luminance = dot(c, LUMA);
  if (luminance <= 1e-6) return vec3(0.0);
  float mappedLum = dot(acesFitted(vec3(luminance)), LUMA);
  vec3 mapped = c * (mappedLum / luminance);
  float peak = max(mapped.r, max(mapped.g, mapped.b));
  float softDesat = smoothstep(0.72, 1.45, peak) * 0.55;
  vec3 warmWhite = vec3(1.0, 0.97, 0.92);
  mapped = mix(mapped, warmWhite * mappedLum, softDesat);
  peak = max(mapped.r, max(mapped.g, mapped.b));
  if (peak <= 1.0) return mapped;
  return mix(mapped / peak, warmWhite, 1.0 - 1.0 / peak);
}
vec3 tonemap(vec3 c) {
  if (style.tonemapper == TONEMAP_FILMIC) return hableFilmic(c);
  if (style.tonemapper == TONEMAP_PAINTED) return acesOnLuminance(c);
  return agxTonemap(c);
}
vec3 toSrgb(vec3 c) { return mix(c * 12.92, 1.055 * pow(c, vec3(1.0 / 2.4)) - 0.055, step(0.0031308, c)); }
float hash(vec2 p) { return fract(sin(dot(p, vec2(12.9898, 78.233))) * 43758.5453); }
float luma(vec3 c) { return dot(c, LUMA); }

ivec2 scenePixel(ivec2 p, ivec2 hi) { return ivec2((vec2(clamp(p, ivec2(0), hi)) + 0.5) * vec2(textureSize(u_depth, 0)) / vec2(hi + 1)); }
float rawDepth(ivec2 p, ivec2 hi) { return texelFetch(u_depth, scenePixel(p, hi), 0).r; }
float viewDepth(float raw) { return raw > 0.0 ? u_misc.w / raw : 1e5; }

vec3 kuwahara(ivec2 px, ivec2 hi, float exposure) {
  vec3 acc = vec3(0.0);
  float wsum = 0.0;
  for (int q = 0; q < 4; q++) {
    ivec2 dir = ivec2((q & 1) == 0 ? -1 : 1, (q & 2) == 0 ? -1 : 1);
    vec3 m = vec3(0.0), m2 = vec3(0.0);
    for (int j = 0; j < 3; j++)
      for (int i = 0; i < 3; i++) {
        vec3 c = texelFetch(u_hdr, clamp(px + ivec2(i, j) * dir, ivec2(0), hi), 0).rgb * exposure;
        c = c / (1.0 + c);
        m += c;
        m2 += c * c;
      }
    m /= 9.0;
    vec3 v = max(m2 / 9.0 - m * m, 0.0);
    float w = 1.0 / (1e-5 + 64.0 * pow(v.r + v.g + v.b, 2.0));
    acc += m * w;
    wsum += w;
  }
  vec3 c = min(acc / wsum, vec3(0.995));
  return c / (1.0 - c);
}

struct Silhouette {
  float ink;
  float glow;
  float distance;
};
Silhouette silhouette(ivec2 px, ivec2 hi) {
  float dc = rawDepth(px, hi);
  float dl = rawDepth(px + ivec2(-1, 0), hi), dr = rawDepth(px + ivec2(1, 0), hi);
  float dd = rawDepth(px + ivec2(0, -1), hi), du = rawDepth(px + ivec2(0, 1), hi);
  float d1 = rawDepth(px + ivec2(-1, -1), hi), d2 = rawDepth(px + ivec2(1, 1), hi);
  float d3 = rawDepth(px + ivec2(-1, 1), hi), d4 = rawDepth(px + ivec2(1, -1), hi);
  float laplacian = (dl + dr - 2.0 * dc) + (dd + du - 2.0 * dc) + 0.5 * ((d1 + d2 - 2.0 * dc) + (d3 + d4 - 2.0 * dc));
  float nearerNeighbour = laplacian / max(dc, 1e-7);
  float front = u_misc.w / max(max(max(dl, dr), max(dd, du)), max(max(d1, d2), max(d3, d4)));
  Silhouette s;
  s.distance = viewDepth(dc);
  s.ink = smoothstep(0.3, 1.0, nearerNeighbour) * (1.0 - smoothstep(20.0, 120.0, front));
  s.glow = smoothstep(0.04, 0.25, -nearerNeighbour) * (1.0 - smoothstep(15.0, 45.0, s.distance));
  return s;
}
float brightestAround(ivec2 px, ivec2 hi, float exposure) {
  float brightest = 0.0;
  for (int k = 0; k < 4; k++) {
    ivec2 o = k == 0 ? ivec2(-2, 0) : k == 1 ? ivec2(2, 0) : k == 2 ? ivec2(0, -2) : ivec2(0, 2);
    brightest = max(brightest, luma(texelFetch(u_hdr, clamp(px + o, ivec2(0), hi), 0).rgb * exposure));
  }
  return brightest;
}
vec3 stylise(vec3 hdr, ivec2 px, ivec2 hi, float exposure, out float ink) {
  Silhouette s = silhouette(px, hi);
  ink = s.ink * style.outline;
  float paint = style.painterly * smoothstep(10.0, 60.0, s.distance);
  if (paint > 0.01) hdr = mix(hdr, kuwahara(px, hi, exposure), paint);
  float glow = s.glow * style.silhouetteGlow;
  if (glow > 0.01) hdr += style.glowColour * glow * min(brightestAround(px, hi, exposure), 1.5);
  return hdr;
}

float ignTone(vec2 p) { return fract(52.9829189 * fract(dot(p, vec2(0.06711056, 0.00583715)))); }

vec3 sunShafts(ivec2 hi) {
  const int STEPS = 24;
  const float DECAY = 0.93, STRENGTH = 0.065;
  if (u_sunDir.w < 0.5) return vec3(0.0);
  vec4 sunClip = u_viewProj * vec4(u_sunDir.xyz, 0.0);
  if (sunClip.w <= 0.0) return vec3(0.0);
  vec2 towardsSun = sunClip.xy / sunClip.w * 0.5 + 0.5 - v_uv;
  float aspect = u_viewport.x * u_viewport.w;
  float reach = 1.0 - smoothstep(0.12, 0.95, length(towardsSun * vec2(aspect, 1.0)));
  if (reach <= 0.0) return vec3(0.0);
  vec2 stepUv = towardsSun / float(STEPS);
  vec2 uv = v_uv + stepUv * ignTone(gl_FragCoord.xy);
  float open = 0.0, weight = 1.0, total = 0.0;
  for (int i = 0; i < STEPS; i++) {
    if (any(lessThan(uv, vec2(0.0))) || any(greaterThan(uv, vec2(1.0)))) break;
    open += (rawDepth(ivec2(uv * vec2(hi + 1)), hi) <= 0.0 ? 1.0 : 0.0) * weight;
    total += weight;
    weight *= DECAY;
    uv += stepUv;
  }
  return u_sunColor.rgb * (open / max(total, 1e-4)) * reach * reach * style.shafts * STRENGTH;
}

vec2 fromFocus() { return (v_uv - u_dramaFocus.xy) * vec2(u_viewport.x * u_viewport.w, 1.0); }

vec3 rushBlur(vec3 hdr, float exposure) {
  const int TAPS = 12;
  const float REACH = 0.11;
  float share = u_drama.z * smoothstep(0.38, 0.95, length(fromFocus()));
  if (share < 0.01) return hdr;
  vec2 stepUv = (u_dramaFocus.xy - v_uv) * REACH * share / float(TAPS);
  vec2 uv = v_uv + stepUv * ignTone(gl_FragCoord.xy);
  vec3 sum = vec3(0.0);
  for (int i = 0; i < TAPS; i++, uv += stepUv) sum += texture(u_hdr, uv).rgb;
  return mix(hdr, sum * exposure / float(TAPS), min(share * 2.0, 1.0));
}
float speedLines(float cells, float closest, float share, float drawing) {
  vec2 q = fromFocus();
  float r = length(q), turn = (atan(q.y, q.x) / 6.2831853 + 0.5) * cells;
  uint line = uint(floor(turn)) * 1597334677u ^ (uint(drawing) + 1u) * 3812015801u;
  line = (line ^ (line >> 15)) * 2246822519u;
  line ^= line >> 13;
  float pick = float(line & 0xffffu) / 65535.0, start = mix(closest, closest + 0.45, float(line >> 16) / 65535.0);
  float halfWidth = 0.42 * smoothstep(start, start + 0.7, r);
  float pixel = cells * u_viewport.w / (6.2831853 * max(r, 0.05));
  return step(1.0 - share, pick) * (1.0 - smoothstep(halfWidth - pixel, halfWidth + pixel, abs(fract(turn) - 0.5))) * step(start, r);
}
float paperTone(vec3 hdr) { float l = luma(hdr); return sqrt(l / (1.0 + l)); }
float softTone(ivec2 px, ivec2 hi, float exposure) {
  float sum = 0.0;
  for (int j = -1; j <= 1; j++)
    for (int i = -1; i <= 1; i++) sum += paperTone(texelFetch(u_hdr, clamp(px + ivec2(i, j) * 2, ivec2(0), hi), 0).rgb * exposure);
  return sum / 9.0;
}
vec3 impactDrawing(ivec2 px, ivec2 hi, float exposure) {
  const vec3 PAPER = vec3(0.97, 0.955, 0.91), INK = vec3(0.02, 0.014, 0.03);
  const float WIDE = 0.055, NEUTRAL = 0.43;
  float around = 0.0;
  for (int i = 0; i < 12; i++) {
    float a = float(i) * 2.399963, d = WIDE * sqrt((float(i) + 0.5) / 12.0);
    around += paperTone(texture(u_hdr, v_uv + d * vec2(cos(a) / (u_viewport.x * u_viewport.w), sin(a))).rgb * exposure);
  }
  around /= 12.0;
  float light = smoothstep(-0.018, 0.018, softTone(px, hi, exposure) - mix(around, NEUTRAL, 0.6));
  float ground = smoothstep(0.86, 0.95, texelFetch(u_normals, scenePixel(px, hi), 0).y);
  float figure = (1.0 - ground) * step(viewDepth(rawDepth(px, hi)), u_dramaFocus.w + 3.0);
  light = mix(light, smoothstep(-0.02, 0.02, softTone(px, hi, exposure) - 0.52), figure);
  light = max(light, ground);
  light *= 1.0 - silhouette(px, hi).ink;
  light = min(light, 1.0 - speedLines(72.0, 0.36, 0.75, u_dramaFocus.z));
  if (u_drama.x > 1.5) light = 1.0 - light;
  vec2 q = fromFocus();
  vec2 cut = vec2(cos(u_drama.w), sin(u_drama.w));
  float along = dot(q, cut), off = abs(dot(q, vec2(-cut.y, cut.x)));
  float blade = 0.02 * max(1.0 - abs(along) / 0.95, 0.0);
  vec3 drawn = mix(INK, PAPER, light);
  float behind = step(0.0005, blade) * (1.0 - figure);
  drawn = mix(drawn, INK, (1.0 - smoothstep(blade * 2.1, blade * 2.1 + 0.004, off)) * behind);
  drawn = mix(drawn, u_dramaAccent, (1.0 - smoothstep(blade * 1.5, blade * 1.5 + 0.004, off)) * behind);
  return mix(drawn, vec3(1.0), (1.0 - smoothstep(blade, blade + 0.003, off)) * behind);
}

vec3 pullTowardsUmber(vec3 c) {
  float l = luma(c);
  vec3 sepia = vec3(dot(c, vec3(0.393, 0.769, 0.189)), dot(c, vec3(0.349, 0.686, 0.168)), dot(c, vec3(0.272, 0.534, 0.131)));
  sepia *= l / max(luma(sepia), 1e-4);
  float cool = smoothstep(-0.02, 0.12, max(c.g, c.b) - c.r);
  return mix(c, sepia, (0.15 + 0.45 * cool) * style.umberPull);
}
vec3 toneCurve(vec3 c) {
  vec3 g = pow(clamp(c, 0.0, 1.0), vec3(0.5) / style.gamma);
  g = mix(g, g * g * (3.0 - 2.0 * g), style.contrast - 1.0);
  return g * g * style.gain + style.lift;
}
vec3 grade(vec3 c, ivec2 px) {
  if (style.umberPull > 0.0) c = pullTowardsUmber(c);
  float l = luma(c);
  c = max(mix(vec3(l), c, style.saturation), 0.0);
  c *= mix(style.shadowTint, style.highlightTint, smoothstep(style.splitLow, style.splitHigh, l));
  if (style.toneCurve != 0) c = toneCurve(c);
  vec2 q = v_uv - 0.5;
  float d = dot(q, q);
  float edge = style.vignetteInner > 0.0 ? smoothstep(style.vignetteInner, 0.5, d) : d;
  c *= mix(vec3(1.0), style.vignetteColour, style.vignette * edge);
  if (style.grain > 0.0) c *= 1.0 + (hash(vec2(px) + fract(u_misc.z * 0.6180339) * 137.0) - 0.5) * style.grain;
  return c;
}

vec2 fromBlow() {
  vec4 clip = u_viewProj * vec4(u_blowAt, 1.0);
  vec2 centre = clip.w > 0.0 ? clip.xy / clip.w * 0.5 + 0.5 : vec2(0.5);
  return (v_uv - centre) * vec2(u_viewport.x * u_viewport.w, 1.0);
}
vec3 gatherDarkness(vec3 c) {
  float away = smoothstep(0.12, 0.75, length(fromBlow()));
  float grey = dot(c, vec3(0.299, 0.587, 0.114));
  c = mix(c, vec3(grey), 0.6 * u_blowDarkness * away);
  return c * (1.0 - u_blowDarkness * mix(0.25, 1.0, away));
}
vec3 stoodStill(vec3 c) {
  float ice = smoothstep(0.04, 0.3, c.b - c.r);
  vec3 pale = dot(c, vec3(0.299, 0.587, 0.114)) * vec3(0.84, 0.96, 1.08);
  return mix(c, pale, u_stillness * (0.88 - 0.6 * ice));
}
void main() {
  float exposure = texelFetch(u_exposure, ivec2(0), 0).r;
  vec3 bloom = vec3(0.0);
  if (style.bloomStrength > 0.0) {
    vec3 b0 = texture(u_bloom, v_uv).rgb;
    vec3 anamorphic = (texture(u_bloom, v_uv + vec2(0.014, 0.0)).rgb + texture(u_bloom, v_uv - vec2(0.014, 0.0)).rgb +
                       texture(u_bloom, v_uv + vec2(0.032, 0.0)).rgb * 0.5 + texture(u_bloom, v_uv - vec2(0.032, 0.0)).rgb * 0.5) * 0.14;
    bloom = (b0 + anamorphic * vec3(0.85, 0.94, 1.15)) * style.bloomStrength;
  }
  ivec2 px = ivec2(gl_FragCoord.xy);
  ivec2 hi = textureSize(u_hdr, 0) - 1;
  vec2 rad = v_uv - 0.5;
  float ca = u_weather.w > 0.5 ? 0.0 : dot(rad, rad) * 0.0022;
  vec3 hdr;
  if (ca > 0.00015) {
    hdr.r = texture(u_hdr, v_uv + rad * ca).r * exposure;
    hdr.g = texture(u_hdr, v_uv).g * exposure;
    hdr.b = texture(u_hdr, v_uv - rad * ca).b * exposure;
  } else {
    hdr = texture(u_hdr, v_uv).rgb * exposure;
  }
  if (u_drama.z > 0.01) hdr = rushBlur(hdr, exposure);
  float ink = 0.0;
  if (style.painterly > 0.0 || style.outline > 0.0 || style.silhouetteGlow > 0.0) hdr = stylise(hdr, px, hi, exposure, ink);
  if (style.shafts > 0.0) hdr += sunShafts(hi) * exposure;
  hdr = (hdr + bloom) * u_mood;
  if (ink > 0.0) hdr *= 1.0 - ink;
  vec3 c = toSrgb(clamp(grade(tonemap(hdr), px), 0.0, 1.0));
  if (u_stillness > 0.0) c = stoodStill(c);
  if (u_blowDarkness > 0.0) c = gatherDarkness(c);
  if (u_drama.y > 0.01) c = mix(c, vec3(1.0), 0.62 * u_drama.y * speedLines(110.0, 0.5, 0.42 * u_drama.y, u_dramaFocus.z));
  if (u_drama.x > 0.5) c = impactDrawing(px, hi, exposure);
  o_color = vec4(c, dot(c, vec3(0.299, 0.587, 0.114)));
}
)";

inline const std::string FXAA_FS = R"(#version 450 core
layout(binding = 0) uniform sampler2D u_ldr;
uniform int u_enabled;
uniform int u_sharpen;
in vec2 v_uv;
out vec4 o_color;
vec4 fxaa(vec2 rcp);
vec3 cas(vec3 center, vec2 rcp) {
  vec3 n = textureLod(u_ldr, v_uv + vec2(0.0, rcp.y), 0.0).rgb;
  vec3 s = textureLod(u_ldr, v_uv - vec2(0.0, rcp.y), 0.0).rgb;
  vec3 e = textureLod(u_ldr, v_uv + vec2(rcp.x, 0.0), 0.0).rgb;
  vec3 w = textureLod(u_ldr, v_uv - vec2(rcp.x, 0.0), 0.0).rgb;
  vec3 mn = min(center, min(min(n, s), min(e, w)));
  vec3 mx = max(center, max(max(n, s), max(e, w)));
  vec3 amp = clamp(min(mn, 1.0 - mx) / max(mx, vec3(1e-4)), 0.0, 1.0);
  amp = sqrt(amp);
  vec3 wt = amp * (-0.14);
  return clamp((center + (n + s + e + w) * wt) / (1.0 + 4.0 * wt), 0.0, 1.0);
}
float ignFxaa(vec2 p) { return fract(52.9829189 * fract(dot(p, vec2(0.06711056, 0.00583715)))); }
// GASLIGHT: dither at output resolution (an upscaled internal-resolution dither blurs away -> banding in haze)
void main() {
  vec2 rcp = 1.0 / vec2(textureSize(u_ldr, 0));
  o_color = fxaa(rcp);
  if (u_sharpen != 0) o_color.rgb = cas(o_color.rgb, rcp);
  float t = ignFxaa(gl_FragCoord.xy) + ignFxaa(gl_FragCoord.xy + vec2(37.0, 17.0)) - 1.0;
  o_color.rgb += t / 255.0;
}
vec4 fxaa(vec2 rcp) {
  vec4 rgbM = textureLod(u_ldr, v_uv, 0.0);
  if (u_enabled == 0) return vec4(rgbM.rgb, 1.0);
  float lM = rgbM.a;
  float lN = textureLodOffset(u_ldr, v_uv, 0.0, ivec2(0, 1)).a;
  float lS = textureLodOffset(u_ldr, v_uv, 0.0, ivec2(0, -1)).a;
  float lE = textureLodOffset(u_ldr, v_uv, 0.0, ivec2(1, 0)).a;
  float lW = textureLodOffset(u_ldr, v_uv, 0.0, ivec2(-1, 0)).a;
  float maxL = max(max(lN, lS), max(max(lE, lW), lM));
  float minL = min(min(lN, lS), min(min(lE, lW), lM));
  float range = maxL - minL;
  if (range < max(0.0312, maxL * 0.125)) return vec4(rgbM.rgb, 1.0);
  float lNW = textureLodOffset(u_ldr, v_uv, 0.0, ivec2(-1, 1)).a;
  float lNE = textureLodOffset(u_ldr, v_uv, 0.0, ivec2(1, 1)).a;
  float lSW = textureLodOffset(u_ldr, v_uv, 0.0, ivec2(-1, -1)).a;
  float lSE = textureLodOffset(u_ldr, v_uv, 0.0, ivec2(1, -1)).a;
  float edgeH = abs(lNW + lNE - 2.0 * lN) + 2.0 * abs(lW + lE - 2.0 * lM) + abs(lSW + lSE - 2.0 * lS);
  float edgeV = abs(lNW + lSW - 2.0 * lW) + 2.0 * abs(lN + lS - 2.0 * lM) + abs(lNE + lSE - 2.0 * lE);
  bool horz = edgeH >= edgeV;
  float l1 = horz ? lS : lW, l2 = horz ? lN : lE;
  float g1 = abs(l1 - lM), g2 = abs(l2 - lM);
  float step = horz ? rcp.y : rcp.x;
  float lLocal;
  if (g1 >= g2) { step = -step; lLocal = (l1 + lM) * 0.5; } else { lLocal = (l2 + lM) * 0.5; }
  float gScaled = max(g1, g2) * 0.25;
  vec2 uv = v_uv;
  if (horz) uv.y += step * 0.5; else uv.x += step * 0.5;
  vec2 off = horz ? vec2(rcp.x, 0.0) : vec2(0.0, rcp.y);
  vec2 uv1 = uv - off, uv2 = uv + off;
  float e1 = textureLod(u_ldr, uv1, 0.0).a - lLocal, e2 = textureLod(u_ldr, uv2, 0.0).a - lLocal;
  bool r1 = abs(e1) >= gScaled, r2 = abs(e2) >= gScaled;
  const float Q[8] = float[](1.0, 1.5, 2.0, 2.0, 2.0, 2.0, 4.0, 8.0);
  for (int i = 0; i < 8 && !(r1 && r2); i++) {
    if (!r1) { uv1 -= off * Q[i]; e1 = textureLod(u_ldr, uv1, 0.0).a - lLocal; r1 = abs(e1) >= gScaled; }
    if (!r2) { uv2 += off * Q[i]; e2 = textureLod(u_ldr, uv2, 0.0).a - lLocal; r2 = abs(e2) >= gScaled; }
  }
  float d1 = horz ? v_uv.x - uv1.x : v_uv.y - uv1.y;
  float d2 = horz ? uv2.x - v_uv.x : uv2.y - v_uv.y;
  bool closer1 = d1 < d2;
  float dmin = min(d1, d2);
  float edgeLen = d1 + d2;
  float pixelOff = -dmin / edgeLen + 0.5;
  bool smaller = lM < lLocal;
  bool correct = ((closer1 ? e1 : e2) < 0.0) != smaller;
  float finalOff = correct ? pixelOff : 0.0;
  float lAvg = (2.0 * (lN + lS + lE + lW) + lNW + lNE + lSW + lSE) / 12.0;
  float sub = clamp(abs(lAvg - lM) / range, 0.0, 1.0);
  sub = (-2.0 * sub + 3.0) * sub * sub;
  finalOff = max(finalOff, sub * sub * 0.75);
  vec2 fuv = v_uv;
  if (horz) fuv.y += finalOff * step; else fuv.x += finalOff * step;
  return vec4(textureLod(u_ldr, fuv, 0.0).rgb, 1.0);
}
)";

inline const std::string WATER_VS = glsl::HEADER + R"(
layout(location = 0) in vec2 a_grid;   // -1..1
uniform float u_extent;
out vec3 v_world;
void main() {
  // denser near the camera: square the radial coordinate
  vec2 g = a_grid * abs(a_grid);
  vec2 xz = floor(u_camPos.xz / 8.0) * 8.0 + g * u_extent;
  vec3 p = vec3(xz.x, u_seed.z, xz.y);
  v_world = p;
  gl_Position = u_viewProj * vec4(p, 1.0);
}
)";

inline const std::string PBR_GLASS_FS = glsl::HEADER + glsl::LIGHTING + ATMOS + FADE + RUINS + R"(
layout(binding = 0) uniform sampler2D u_pbrBaseColor;
layout(binding = 2) uniform sampler2D u_pbrOrm;
layout(binding = 5) uniform samplerCube u_iblIrradiance;
layout(binding = 8) uniform samplerCube u_iblPrefilter;

struct PbrInstance {
  vec4 row0;
  vec4 row1;
  vec4 row2;
  ivec4 meta;
};
struct PbrMaterial {
  vec4 baseColor;
  vec4 params;
  vec4 emissiveCutoff;
  uint alphaMode;
  uint doubleSided;
  uint shadingModel;
  uint flags;
};
layout(std430, binding = 12) readonly buffer PbrInstances { PbrInstance u_pbrInst[]; };
layout(std430, binding = 13) readonly buffer PbrMaterials { PbrMaterial u_pbrMat[]; };

uniform float u_glassInterior;
const uint LAMP = 8u;
const float LAMP_GLASS_GLOW = 1.8;

in vec3 v_world;
in vec3 v_normal;
in vec3 v_tangent;
in float v_bitangentSign;
in vec2 v_uv;
in vec4 v_color;
flat in int v_inst;

layout(location = 0, index = 0) out vec4 o_color;
layout(location = 0, index = 1) out vec4 o_transmit;

float glassHash(vec3 p) { return fract(sin(dot(p, vec3(12.9898, 78.233, 37.719))) * 43758.5453); }

vec3 interiorRoom(vec3 wp, vec3 N, vec3 dir, vec3 irradiance) {
  const vec3 CELL = vec3(3.0, 3.4, 5.0);
  vec3 up = abs(N.y) < 0.99 ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0);
  vec3 T = normalize(cross(up, N));
  vec3 p = vec3(dot(wp, T), wp.y, 0.0);
  vec3 d = vec3(dot(dir, T), dir.y, max(dot(dir, -N), 0.05));
  vec3 cellId = floor(p / CELL);
  vec3 f = p - cellId * CELL;
  vec3 t = vec3(d.x > 0.0 ? (CELL.x - f.x) / max(d.x, 1e-4) : f.x / max(-d.x, 1e-4),
                d.y > 0.0 ? (CELL.y - f.y) / max(d.y, 1e-4) : f.y / max(-d.y, 1e-4), CELL.z / d.z);
  float th = min(t.x, min(t.y, t.z));
  vec3 hit = f + d * th;
  float seed = glassHash(cellId + vec3(floor(dot(wp, N) * 0.5), 0.0, N.x * 7.0 + N.z * 13.0));
  float s2 = fract(seed * 31.73);
  float s3 = fract(seed * 73.19);
  vec3 wallCol = mix(vec3(0.32, 0.27, 0.21), vec3(0.24, 0.25, 0.22), s3);
  vec3 wainscot = vec3(0.16, 0.11, 0.07);
  vec3 albedo = hit.y < 1.05 ? wainscot : wallCol;
  if (th == t.z) {
    albedo = hit.y < 1.05 ? wainscot * 1.15 : wallCol * 1.12;
    float shelf = smoothstep(0.03, 0.0, abs(fract(hit.y * 2.2) - 0.5) - 0.04) * step(1.1, hit.y) * step(hit.y, 2.5);
    albedo *= 1.0 - 0.35 * shelf * step(0.45, s2);
  } else if (th == t.y) {
    albedo = d.y < 0.0 ? vec3(0.18, 0.12, 0.07) : vec3(0.48, 0.44, 0.38);
  }
  float depthShade = 1.0 - 0.64 * clamp(hit.z / CELL.z, 0.0, 1.0);
  vec3 ambient = playtestLighting() ? vec3(0.36, 0.40, 0.46) : irradiance * 0.16;
  vec3 light = ambient * depthShade;
  if (seed >= 0.32) {
    float lampGain = playtestLighting() ? 1.55 : mix(0.35, 1.45, u_misc.y) * 2.6;
    float bright = 0.65 + 0.70 * fract(seed * 17.3);
    vec3 lampPos = vec3(CELL.x * (0.35 + 0.30 * s2), CELL.y - 0.55, CELL.z * (0.38 + 0.28 * s3));
    vec3 lampCol = vec3(1.0, 0.62, 0.26);
    if (seed > 0.90) {
      lampCol = vec3(0.42, 0.80, 0.78);
      bright *= 0.85;
    } else if (seed > 0.74) {
      lampPos = vec3(CELL.x * (0.28 + 0.44 * s3), 0.55, CELL.z * 0.78);
      float flicker = 0.88 + 0.12 * sin(u_time * (5.5 + 3.0 * s2) + seed * 40.0);
      lampCol = vec3(1.0, 0.36, 0.10) * flicker;
      bright *= 1.25;
    }
    float fall = 1.0 / (0.65 + 0.20 * dot(hit - lampPos, hit - lampPos));
    light += lampCol * (lampGain * bright * fall);
  }
  vec3 room = albedo * light;
  vec2 wUv = f.xy / CELL.xy;
  if (s2 > 0.35) {
    float side = min(wUv.x, 1.0 - wUv.x);
    float drapeEdge = 0.12 + 0.18 * smoothstep(0.15, 0.95, wUv.y) + 0.025 * sin(wUv.y * 18.0 + seed * 10.0);
    float curtain = 1.0 - smoothstep(drapeEdge - 0.03, drapeEdge + 0.02, side);
    float fold = 0.78 + 0.22 * sin(wUv.x * 55.0 + seed * 12.0);
    vec3 clothCol = mix(vec3(0.28, 0.14, 0.10), vec3(0.38, 0.34, 0.26), s3) * fold;
    vec3 clothLit = clothCol * (ambient + light * 0.35);
    room = mix(room, clothLit, curtain * 0.88);
  }
  float mullionX = 1.0 - smoothstep(0.015, 0.03, abs(fract(wUv.x * 2.0 + 0.5) - 0.5));
  float mullionY = 1.0 - smoothstep(0.015, 0.03, abs(fract(wUv.y * 2.0 + 0.5) - 0.5));
  float mullion = max(mullionX, mullionY);
  room = mix(room, vec3(0.04, 0.035, 0.03) + ambient * 0.18, mullion * 0.85);
  return room;
}

void main() {
  PbrInstance inst = u_pbrInst[v_inst];
  if (fadedAway(inst.meta.z)) discard;
  if (ruinEdge((inst.meta.z >> 8) & 255, v_world) < 0.0) discard;
  PbrMaterial mat = u_pbrMat[inst.meta.y];
  vec4 bc = texture(u_pbrBaseColor, v_uv) * mat.baseColor;
  float a = clamp(bc.a * v_color.a, 0.0, 1.0);
  vec3 toCam = u_camPos.xyz - v_world;
  float dist = length(toCam);
  vec3 V = toCam / max(dist, 1e-3);
  vec3 N = normalize(v_normal);
  if (dot(N, V) < 0.0) N = -N;
  float rough = clamp(texture(u_pbrOrm, v_uv).g * mat.params.y, 0.04, 1.0);
  if (u_weather.x > 0.02 && abs(N.y) < 0.85) {
    vec2 ruv = vec2(dot(v_world, normalize(cross(vec3(0.0, 1.0, 0.0), N))) * 3.5, v_world.y * 0.85 + u_time * 0.35);
    float streak = smoothstep(0.62, 0.92, sin(ruv.x * 9.0 + sin(ruv.y * 2.3)) * 0.5 + 0.5) * u_weather.x;
    rough = mix(rough, 0.035, streak * 0.7);
  }
  float NoV = max(dot(N, V), 1e-4);
  float F = (0.04 + 0.96 * pow(1.0 - NoV, 5.0)) * (1.0 - a);
  vec3 irradiance = texture(u_iblIrradiance, N).rgb * u_fog.w;
  vec3 color;
  if (playtestLighting()) {
    color = playtestAmbient(bc.rgb, N) * a + vec3(0.54, 0.68, 0.82) * (0.45 * F);
  } else {
    vec3 L = u_sunDir.xyz;
    float NoL = dot(N, L);
    float viewDepth = dot(v_world - u_camPos.xyz, -vec3(u_view[0][2], u_view[1][2], u_view[2][2]));
    float sh = NoL > 0.0 ? shadowFactor(v_world, N, viewDepth) : 0.0;
    vec3 R = reflect(-V, N);
    vec3 reflection = textureLod(u_iblPrefilter, R, rough * 5.0).rgb * u_fog.w;
    vec3 sunSpec = vec3(0.0);
    if (NoL > 0.0) {
      vec3 H = normalize(V + L);
      float ar = max(rough * rough, 0.002);
      sunSpec = D_GGX(max(dot(N, H), 0.0), ar) * V_SmithGGX(NoV, NoL, ar) * u_sunColor.rgb * NoL * sh;
    }
    vec3 diffuse = bc.rgb * (irradiance + u_sunColor.rgb * max(NoL, 0.0) * sh / PI);
    diffuse += pointLights(v_world, N, V, bc.rgb, max(rough, 0.45), 0.0);  // GASLIGHT
    color = diffuse * a + (reflection + sunSpec) * F;
  }
  vec3 transmit = bc.rgb * (1.0 - a) * (1.0 - F);
  if (playtestLighting()) transmit *= mix(vec3(1.0), vec3(0.68, 0.72, 0.78), 1.0 - a);
  float far = smoothstep(u_glassInterior * 0.8, u_glassInterior, dist);
  if (far > 0.0) {
    color += transmit * far * interiorRoom(v_world, N, -V, irradiance);
    transmit *= 1.0 - far;
  }
  if ((mat.flags & LAMP) != 0u) {
    color = mat.emissiveCutoff.rgb * (LAMP_GLASS_GLOW * mix(0.55, 1.0, NoV));
    transmit = vec3(0.0);
  }
  float fog = fogAmount(u_camPos.xyz, -V, dist);
  float passed = dot(transmit, vec3(1.0 / 3.0));
  color = color * (1.0 - fog) + fogInscatter(-V) * fog * (1.0 - passed);
  o_color = vec4(color, 1.0);
  o_transmit = vec4(transmit, 1.0);
}
)";

inline const std::string WATER_FS = glsl::HEADER + Heightfield::glsl() + glsl::LIGHTING + ATMOS + R"(
layout(binding = 3) uniform sampler2D u_depth;
layout(binding = 4) uniform sampler2D u_scene;
in vec3 v_world;
out vec4 o_color;
vec2 waveGrad(vec2 p, float t, float detailFade) {
  vec2 g = vec2(0.0);
  const vec3 W[4] = vec3[](vec3(0.8, 0.6, 0.35), vec3(-0.5, 0.86, 0.6), vec3(0.2, -0.98, 1.1), vec3(-0.9, -0.3, 1.9));
  for (int i = 0; i < 4; i++) {
    vec2 d = W[i].xy;
    float k = W[i].z;
    float amp = 0.06 / k;
    g += d * k * amp * cos(dot(d, p) * k + t * sqrt(9.81 * k));
  }
  if (detailFade > 0.01) {
    vec3 n1 = th_noised(p * 1.7 + vec2(t * 0.35, t * 0.2));
    vec3 n2 = th_noised(p * 3.9 - vec2(t * 0.25, -t * 0.4));
    g += (n1.yz * 0.035 + n2.yz * 0.02) * detailFade;
  }
  return g;
}
void main() {
  vec3 wp = v_world;
  vec2 suv = gl_FragCoord.xy * u_viewport.zw;
  float waterZ = u_misc.w / gl_FragCoord.z;
  float detailFade = 1.0 - smoothstep(35.0, 160.0, waterZ);
  vec2 g = waveGrad(wp.xz, u_time, detailFade);
  vec3 N = normalize(vec3(-g.x, 1.0, -g.y));
  vec3 V = normalize(u_camPos.xyz - wp);
  float NoV = max(dot(N, V), 1e-3);
  float sceneZ = u_misc.w / max(texelFetch(u_depth, ivec2(gl_FragCoord.xy), 0).r, 1e-7);
  float thick = max(sceneZ - waterZ, 0.0);
  vec2 refrUv = clamp(suv + N.xz * 0.03 * clamp(thick, 0.0, 1.0), vec2(0.001), vec2(0.999));
  float refrDepth = textureLod(u_depth, refrUv, 0.0).r;
  float refrZ = refrDepth > 0.0 ? u_misc.w / refrDepth : 1e5;
  if (refrZ < waterZ) {
    refrUv = suv;
  } else {
    thick = max(refrZ - waterZ, 0.0);
  }
  vec3 refr = texture(u_scene, refrUv).rgb;
  float sh = shadowFactor(wp, vec3(0.0, 1.0, 0.0), dot(wp - u_camPos.xyz, -vec3(u_view[0][2], u_view[1][2], u_view[2][2])));
  if (detailFade > 0.02 && thick > 0.04 && thick < 8.0 && u_sunDir.w > 0.5) {
    vec2 cp = wp.xz * 1.15 - u_sunDir.xz * (thick * 0.45);
    float c1 = th_noised(cp + vec2(u_time * 0.42, -u_time * 0.31)).x;
    float c2 = th_noised(cp * 1.65 - vec2(u_time * 0.36, u_time * 0.48)).x;
    float caust = pow(clamp(1.0 - abs(c1 + c2), 0.0, 1.0), 5.0);
    float caustFade = smoothstep(0.04, 0.35, thick) * exp(-thick * 0.38) * detailFade * sh * max(u_sunDir.y, 0.0);
    refr += u_sunColor.rgb * (caust * caustFade * 0.22);
  }
  vec3 absorb = exp(-thick * vec3(0.42, 0.11, 0.07));
  vec3 deep = vec3(0.004, 0.02, 0.025) * (skyRadiance(vec3(0.0, 1.0, 0.0), 4.0).rgb * u_misc.x + u_sunColor.rgb * 0.02);
  vec3 under = refr * absorb + deep * (1.0 - absorb);
  float sss = pow(clamp(dot(V, -u_sunDir.xyz), 0.0, 1.0), 3.0) * (1.0 - NoV) * clamp(length(g) * 6.0, 0.15, 1.0);
  under += vec3(0.03, 0.24, 0.22) * u_sunColor.rgb * (sss * sh * max(u_sunDir.y + 0.1, 0.0) * 0.45);
  vec3 R = reflect(-V, N);
  R.y = abs(R.y);
  vec3 refl = skyRadiance(R, 0.5) * u_misc.x;
  if (u_sunColor.w >= 6.0 && waterZ < 220.0) {
    vec4 rc0 = u_viewProj * vec4(wp, 1.0);
    vec4 rcDir = u_viewProj * vec4(R, 0.0);
    float ssrStep = 0.7;
    float ssrT = 0.4 + ign(gl_FragCoord.xy) * ssrStep;
    for (int i = 0; i < 20; i++) {
      vec4 rc = rc0 + rcDir * ssrT;
      if (rc.w <= 0.0) break;
      vec2 ruv = rc.xy / rc.w * 0.5 + 0.5;
      if (any(lessThan(ruv, vec2(0.0))) || any(greaterThan(ruv, vec2(1.0)))) break;
      float rd = textureLod(u_depth, ruv, 0.0).r;
      if (rd > 0.0) {
        float rz = u_misc.w / rd;
        float diff = rc.w - rz;
        if (diff > 0.05 && diff < 1.2 + ssrStep * 1.8) {
          vec2 ef = smoothstep(vec2(0.0), vec2(0.08), ruv) * smoothstep(vec2(1.0), vec2(0.92), ruv);
          float distW = 1.0 - smoothstep(140.0, 220.0, waterZ);
          refl = mix(refl, min(textureLod(u_scene, ruv, 0.0).rgb, vec3(16.0)), ef.x * ef.y * 0.92 * distW);
          break;
        }
      }
      ssrT += ssrStep;
      ssrStep *= 1.18;
    }
  }
  vec3 H = normalize(V + u_sunDir.xyz);
  float spec = D_GGX(max(dot(N, H), 0.0), 0.07) * 0.25;
  vec3 g1 = th_noised(wp.xz * 7.5 + vec2(u_time * 1.15, -u_time * 0.85));
  vec3 g2 = th_noised(wp.xz * 14.3 - vec2(u_time * 0.92, u_time * 1.38));
  vec3 microN = normalize(vec3(-(g.x + (g1.y + g2.y) * 0.085), 1.0, -(g.y + (g1.z + g2.z) * 0.085)));
  float glitter = pow(max(dot(microN, H), 0.0), 320.0) * 1.85 * (1.0 - smoothstep(45.0, 260.0, waterZ));
  float fres = 0.02 + 0.98 * pow(1.0 - NoV, 5.0);
  vec3 col = mix(under, refl, fres) + u_sunColor.rgb * ((spec + glitter) * sh * max(u_sunDir.y + 0.08, 0.0));
  col += pointLights(wp, N, V, vec3(0.0), 0.08, 0.0);  // GASLIGHT
  float lap = sin(thick * 9.5 - u_time * 2.8 + th_noised(wp.xz * 0.6).x * 3.0) * 0.5 + 0.5;
  float shoreWet = smoothstep(0.75, 0.05, thick);
  col *= 1.0 - 0.16 * shoreWet * (1.0 - lap * 0.5);
  float foamNoise = th_noised(wp.xz * 2.2 + u_time * 0.3).x * 0.5 + 0.5;
  float foam = smoothstep(0.62, 0.0, thick) * smoothstep(0.18, 0.68, foamNoise + lap * 0.22);
  col = mix(col, (skyRadiance(vec3(0.0, 1.0, 0.0), 4.0) * u_misc.x + u_sunColor.rgb * 0.25) * 0.82, foam * 0.75);
  float edge = smoothstep(0.0, 0.15, thick);
  // GASLIGHT: the refraction (u_scene) already holds the resolve-pass haze; only the reflected share lacks it
  col = applyFog(col, wp) + gaslightHaze(suv, waterZ) * fres;
  o_color = vec4(col, edge);
}
)";

inline const std::string PARTICLE_VS = glsl::HEADER + R"(
layout(location = 0) in vec2 a_corner;
layout(location = 5) in vec4 i_posSize;
layout(location = 6) in vec4 i_color;
layout(location = 7) in vec4 i_stretch;
out vec2 v_uv;
out vec4 v_color;
out float v_z;
flat out float v_glint;
void main() {
  vec3 right = vec3(u_view[0][0], u_view[1][0], u_view[2][0]);
  vec3 up = vec3(u_view[0][1], u_view[1][1], u_view[2][1]);
  vec3 p = i_posSize.xyz + (right * (a_corner.x - 0.5) + up * (a_corner.y - 0.5)) * i_posSize.w;
  float drawnOut = length(i_stretch.xyz);
  if (drawnOut > 1e-3) {
    vec3 along = i_stretch.xyz / drawnOut;
    vec3 across = cross(along, normalize(cross(right, up)));
    across = length(across) > 0.05 ? normalize(across) : right;
    p = i_posSize.xyz + across * (a_corner.x - 0.5) * i_posSize.w + along * (a_corner.y - 0.5) * (i_posSize.w + drawnOut);
  }
  v_glint = i_stretch.w;
  v_uv = a_corner;
  v_color = i_color;
  vec4 c = u_viewProj * vec4(p, 1.0);
  v_z = c.w;
  gl_Position = c;
}
)";

inline const std::string PARTICLE_FS = glsl::HEADER + R"(
layout(binding = 3) uniform sampler2D u_depth;
in vec2 v_uv;
in vec4 v_color;
in float v_z;
flat in float v_glint;
out vec4 o_color;
void main() {
  bool additive = v_color.a < 0.0;
  float r = length(v_uv - 0.5) * 2.0;
  float a = smoothstep(1.0, 0.2, r);
  if (v_glint > 0.5) {
    vec2 q = abs(v_uv - 0.5) * 2.0;
    float rays = clamp(0.035 / (q.x * q.y * 6.0 + 0.03) - 0.12, 0.0, 1.0);
    a = max(rays * (1.0 - r), smoothstep(0.3, 0.0, r)) * step(r, 1.0);
  }
  a *= abs(v_color.a);
  float sceneZ = u_misc.w / max(texelFetch(u_depth, ivec2(gl_FragCoord.xy), 0).r, 1e-7);
  a *= clamp((sceneZ - v_z) * 2.0, 0.0, 1.0);   // soft particles
  if (a < 0.003) discard;
  o_color = vec4(v_color.rgb * a, additive ? 0.0 : a);   // premultiplied; alpha 0 = additive
}
)";

}  // namespace mm::shaders
