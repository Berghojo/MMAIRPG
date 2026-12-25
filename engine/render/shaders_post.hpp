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
vec3 fogInscatter(vec3 dir) {
  if (u_authoredSky > 0.0) {
    vec3 horizon = skyRadiance(normalize(vec3(dir.x, 0.04, dir.z)), 3.5) * u_authoredSky;
    float mu = dot(dir, u_sunDir.xyz);
    float g = 0.7;
    float hg = (1.0 - g * g) / (4.0 * PI * pow(1.0 + g * g - 2.0 * g * mu, 1.5));
    return (horizon + u_sunColor.rgb * hg * u_fog.z) * u_fogTint.rgb;
  }
  vec3 sky = skyRadiance(normalize(vec3(dir.x, max(dir.y, 0.03), dir.z)), 2.5) * u_misc.x;
  float mu = dot(dir, u_sunDir.xyz);
  float g = 0.7;
  float hg = (1.0 - g * g) / (4.0 * PI * pow(1.0 + g * g - 2.0 * g * mu, 1.5));
  return styleSky((sky + u_sunColor.rgb * hg * u_fog.z) * u_fogTint.rgb, dir);  // GASLIGHT: soot tint
}
float fogAmount(vec3 cam, vec3 dir, float dist) {
  float d0 = u_fog.x, k = u_fog.y;
  float dy = dir.y * k;
  float base = d0 * exp(-k * max(cam.y, 0.0));
  float integral = abs(dy) > 1e-4 ? base * (1.0 - exp(-dy * dist)) / dy : base * dist;
  return 1.0 - exp(-max(integral, 0.0));
}
vec3 applyFog(vec3 color, vec3 wp) {
  vec3 d = wp - u_camPos.xyz;
  float dist = length(d);
  vec3 dir = d / max(dist, 1e-3);
  float f = fogAmount(u_camPos.xyz, dir, dist);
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
uniform vec4 u_studio;
in vec2 v_uv;
out vec4 o_color;

float hash3(vec3 p) { return fract(sin(dot(p, vec3(12.9898, 78.233, 37.719))) * 43758.5453); }

vec4 clouds(vec3 dir) {
  if (dir.y < 0.01) return vec4(0.0);
  float t = (2600.0 - u_camPos.y) / dir.y;
  vec2 p = (u_camPos.xz + dir.xz * t) * 0.00022 + u_wind.xy * u_time * 0.004;
  float n = 0.0, a = 0.5;
  vec2 q = p;
  for (int i = 0; i < 5; i++) { n += a * th_noised(q).x; q = q * 2.03 + 7.1; a *= 0.5; }
  float cov = u_seed.w;
  float dens = smoothstep(0.35 - cov, 0.85 - cov, n * 0.5 + 0.5);
  if (style.paintedSky > 0.5) {
    float cover = smoothstep(0.62 - cov, 0.70 - cov, n * 0.5 + 0.5);
    float crown = smoothstep(0.74 - cov, 0.80 - cov, n * 0.5 + 0.5);
    vec3 lit = skyRadiance(vec3(1.0, 0.0, 0.0), 0.0) * 0.5 + u_sunColor.rgb * 0.11;
    return vec4(mix(lit * 0.80, lit * 1.20, crown), cover * 0.85 * smoothstep(0.04, 0.2, dir.y));
  }
  // light: density sampled a bit towards the sun
  vec2 ps = p + u_sunDir.xz * 0.06;
  float n2 = 0.0; a = 0.5; q = ps;
  for (int i = 0; i < 3; i++) { n2 += a * th_noised(q).x; q = q * 2.03 + 7.1; a *= 0.5; }
  float shade = exp(-max(n2 * 0.5 + 0.5 - (0.35 - cov), 0.0) * 3.0);
  vec3 sky = skyRadiance(vec3(0.0, 1.0, 0.0), 3.0) * u_misc.x;
  float sunForward = pow(max(dot(dir, u_sunDir.xyz), 0.0), 4.0);
  vec3 cloudShadow = sky * mix(vec3(0.9), vec3(0.66, 0.72, 0.94), step(0.5, float(style.tonemapper)));
  vec3 cloudSun = u_sunColor.rgb * (0.08 + 0.30 * shade + sunForward * (0.45 + 1.15 * shade)) * max(u_sunDir.y + 0.20, 0.0);
  vec3 col = cloudShadow + cloudSun;
  float horizon = smoothstep(0.01, 0.15, dir.y);
  return vec4(col, dens * horizon);
}

float contactShadow(vec3 world, float depth) {
  if (u_sunDir.w < 0.5) return 1.0;
  float viewZ = u_misc.w / depth;
  if (viewZ > 85.0) return 1.0;
  float jitter = hash3(vec3(gl_FragCoord.xy, u_misc.z));
  float stepLen = 0.032 + viewZ * 0.0014;
  vec3 p = world + u_sunDir.xyz * stepLen * jitter;
  float occ = 0.0;
  for (int i = 0; i < 16; i++) {
    p += u_sunDir.xyz * stepLen;
    vec4 clip = u_viewProj * vec4(p, 1.0);
    if (clip.w <= 0.0) break;
    vec2 uv = clip.xy / clip.w * 0.5 + 0.5;
    if (any(lessThan(uv, vec2(0.0))) || any(greaterThan(uv, vec2(1.0)))) break;
    float d = textureLod(u_depth, uv, 0.0).r;
    if (d <= 0.0) continue;
    float sceneZ = u_misc.w / d;
    float diff = clip.w - sceneZ;
    if (diff > 0.018 && diff < 0.32 + stepLen * 2.4) {
      occ = 1.0 - float(i) / 16.0;
      break;
    }
  }
  float fade = 1.0 - smoothstep(50.0, 85.0, viewZ);
  return 1.0 - occ * 0.72 * fade;
}

void main() {
  ivec2 px = ivec2(gl_FragCoord.xy);
  float depth = texelFetch(u_depth, px, 0).r;
  vec2 ndc = v_uv * 2.0 - 1.0;
  vec4 nearP = u_invViewProj * vec4(ndc, 1.0, 1.0);
  vec3 dir = normalize(nearP.xyz / nearP.w - u_camPos.xyz);
  bool studio = u_studio.w > 0.5;
  if (studio && depth <= 0.0) {
    o_color = vec4(u_studio.rgb, 1.0);
    return;
  }
  if (depth <= 0.0 && u_authoredSky > 0.0) {
    vec3 col = skyRadiance(dir, 0.0) * u_authoredSky;
    float lum = dot(col, vec3(0.2126, 0.7152, 0.0722));
    if (lum > 0.12 && dir.y > -0.02) {
      float mu = dot(dir, u_sunDir.xyz);
      if (u_sunDir.w > 0.5) col += u_sunColor.rgb * (smoothstep(0.9997, 0.99998, mu) * 14.0 + pow(max(mu, 0.0), 14.0) * 0.35);
      vec4 c = clouds(dir);
      col = styleSky(mix(col, c.rgb, c.a * 0.85), dir);
    }
    o_color = vec4(col + gaslightHaze(v_uv, 1e30), 1.0);  // GASLIGHT
    return;
  }
  if (depth <= 0.0) {
    // sky
    vec3 col = skyRadiance(dir, 0.0) * u_misc.x;
    float mu = dot(dir, u_sunDir.xyz);
    if (u_sunDir.w > 0.5) col += u_sunColor.rgb * smoothstep(0.99992, 0.99999, mu) * 18.0;
    else col += vec3(0.9, 0.95, 1.0) * smoothstep(0.99985, 0.99992, mu) * 0.6;
    if (dir.y > 0.0) {
      vec3 g = floor(dir * 300.0);
      float star = step(0.9985, hash3(g)) * (0.4 + 0.6 * hash3(g + 3.1));
      col += vec3(star) * u_misc.y * smoothstep(0.0, 0.25, dir.y) * 0.25;
    }
    vec4 c = clouds(dir);
    col = styleSky(mix(col, c.rgb, c.a), dir);
    o_color = vec4(col + gaslightHaze(v_uv, 1e30), 1.0);  // GASLIGHT
    return;
  }
  vec4 wp = u_invViewProj * vec4(ndc, depth, 1.0);
  vec3 world = wp.xyz / wp.w;
  float ao = texture(u_ao, v_uv).r;
  vec3 direct = texelFetch(u_direct, px, 0).rgb;
  if (studio) {
    o_color = vec4(direct + texelFetch(u_ambient, px, 0).rgb * ao, 1.0);
    return;
  }
  vec3 color = playtestLighting() ? direct + texelFetch(u_ambient, px, 0).rgb : direct * contactShadow(world, depth) + texelFetch(u_ambient, px, 0).rgb * ao;
  o_color = vec4(applyFog(color, world) + gaslightHaze(v_uv, u_misc.w / depth), 1.0);  // GASLIGHT
}
)";

inline const std::string SSAO_FS = glsl::HEADER + R"(
layout(binding = 1) uniform sampler2D u_gbuf;
layout(binding = 3) uniform sampler2D u_depth;
in vec2 v_uv;
out float o_ao;
vec3 worldAt(vec2 uv) {
  float d = textureLod(u_depth, uv, 0.0).r;
  vec4 p = u_invViewProj * vec4(uv * 2.0 - 1.0, d, 1.0);
  return p.xyz / p.w;
}
float hash(vec2 p) { return fract(52.9829189 * fract(dot(p, vec2(0.06711056, 0.00583715)))); }
void main() {
  float d = textureLod(u_depth, v_uv, 0.0).r;
  if (d <= 0.0) { o_ao = 1.0; return; }
  vec3 p = worldAt(v_uv);
  vec3 gn = textureLod(u_gbuf, v_uv, 0.0).xyz;
  vec3 n;
  if (dot(gn, gn) > 0.01) {
    n = normalize(gn);
  } else {
    vec2 texel = u_viewport.zw * 2.0;
    vec3 px = worldAt(v_uv + vec2(texel.x, 0.0)) - p, py = worldAt(v_uv + vec2(0.0, texel.y)) - p;
    n = normalize(cross(py, px));
  }
  if (dot(n, u_camPos.xyz - p) < 0.0) n = -n;
  float viewZ = u_misc.w / d;
  float rnd = hash(gl_FragCoord.xy) * 6.2831853;
  vec3 t = normalize(abs(n.y) < 0.9 ? cross(n, vec3(0.0, 1.0, 0.0)) : cross(n, vec3(1.0, 0.0, 0.0)));
  vec3 b = cross(n, t);
  const int N = 20;
  float occNear = 0.0;
  float occFar = 0.0;
  for (int i = 0; i < N; i++) {
    bool wide = i >= 10;
    float fi = float(wide ? i - 10 : i) + 0.5;
    float a = float(i) * 2.39996323 + rnd;
    float r = sqrt(fi / 10.0);
    float h = 1.0 - r * r;
    vec3 dir = t * cos(a) * r + b * sin(a) * r + n * sqrt(max(h, 0.0));
    float radius = wide ? 2.6 : 0.72;
    float scale = mix(0.18, 1.0, fi / 10.0);
    vec3 s = p + dir * (radius * scale);
    vec4 c = u_viewProj * vec4(s, 1.0);
    if (c.w <= 0.0) continue;
    vec2 suv = c.xy / c.w * 0.5 + 0.5;
    if (any(lessThan(suv, vec2(0.0))) || any(greaterThan(suv, vec2(1.0)))) continue;
    float sd = textureLod(u_depth, suv, 0.0).r;
    if (sd <= 0.0) continue;
    float sceneZ = u_misc.w / sd;
    float diff = c.w - sceneZ;
    float bias = 0.025 + viewZ * 0.0005;
    if (diff > bias) {
      float fall = smoothstep(radius * 2.8, 0.0, diff - bias);
      if (wide) occFar += fall;
      else occNear += fall;
    }
  }
  float aoNear = 1.0 - occNear * (1.45 / 10.0);
  float aoFar = 1.0 - occFar * (0.95 / 10.0);
  o_ao = clamp(aoNear * mix(1.0, aoFar, 0.65), 0.12, 1.0);
}
)";

inline const std::string SSR_FS = glsl::HEADER + R"(
layout(binding = 0) uniform sampler2D u_scene;
layout(binding = 1) uniform sampler2D u_gbuf;
layout(binding = 3) uniform sampler2D u_depth;
in vec2 v_uv;
out vec4 o_color;

float ssrHash(vec2 p) { return fract(52.9829189 * fract(dot(p, vec2(0.06711056, 0.00583715)))); }

void main() {
  ivec2 px = ivec2(gl_FragCoord.xy);
  vec3 base = texelFetch(u_scene, px, 0).rgb;
  float depth = texelFetch(u_depth, px, 0).r;
  if (depth <= 0.0) { o_color = vec4(base, 1.0); return; }
  vec4 gb = texelFetch(u_gbuf, px, 0);
  if (dot(gb.xyz, gb.xyz) < 0.01) { o_color = vec4(base, 1.0); return; }
  float rough = abs(gb.w);
  bool metallic = gb.w < 0.0;
  if (rough > 0.52) { o_color = vec4(base, 1.0); return; }

  vec3 N = normalize(gb.xyz);
  vec2 ndc = v_uv * 2.0 - 1.0;
  vec4 wp = u_invViewProj * vec4(ndc, depth, 1.0);
  vec3 world = wp.xyz / wp.w;
  vec3 V = normalize(u_camPos.xyz - world);
  vec3 R = reflect(-V, N);
  if (dot(R, N) <= 0.0) { o_color = vec4(base, 1.0); return; }

  float viewZ = u_misc.w / depth;
  float distFade = 1.0 - smoothstep(85.0, 150.0, viewZ);
  if (distFade <= 0.001) { o_color = vec4(base, 1.0); return; }

  float jitter = ssrHash(gl_FragCoord.xy);
  float t = 0.25 + jitter * 0.25;
  float stepSz = 0.35 + viewZ * 0.012;
  vec2 hitUv = vec2(-1.0);
  float prevT = 0.0;
  bool hit = false;

  for (int i = 0; i < 28; i++) {
    vec3 p = world + R * t;
    vec4 c = u_viewProj * vec4(p, 1.0);
    if (c.w <= 0.0) break;
    vec2 uv = c.xy / c.w * 0.5 + 0.5;
    if (any(lessThan(uv, vec2(0.0))) || any(greaterThan(uv, vec2(1.0)))) break;
    float sd = textureLod(u_depth, uv, 0.0).r;
    if (sd > 0.0) {
      float sceneZ = u_misc.w / sd;
      float diff = c.w - sceneZ;
      float thick = 0.45 + stepSz * 1.6;
      if (diff > 0.02 && diff < thick) {
        float lo = prevT, hi = t;
        for (int b = 0; b < 5; b++) {
          float mid = 0.5 * (lo + hi);
          vec4 mc = u_viewProj * vec4(world + R * mid, 1.0);
          vec2 muv = mc.xy / mc.w * 0.5 + 0.5;
          float md = textureLod(u_depth, muv, 0.0).r;
          float mdiff = mc.w - (md > 0.0 ? u_misc.w / md : 1e5);
          if (mdiff > 0.02) { hi = mid; uv = muv; } else { lo = mid; }
        }
        hitUv = uv;
        hit = true;
        break;
      }
    }
    prevT = t;
    t += stepSz;
    stepSz *= 1.13;
  }

  if (!hit) { o_color = vec4(base, 1.0); return; }

  vec2 edge = smoothstep(vec2(0.0), vec2(0.10), hitUv) * smoothstep(vec2(1.0), vec2(0.90), hitUv);
  float edgeFade = edge.x * edge.y;
  float roughFade = 1.0 - smoothstep(0.08, 0.52, rough);
  float NoV = clamp(dot(N, V), 0.0, 1.0);
  float f0 = metallic ? 0.52 : 0.04;
  float fres = f0 + (1.0 - f0) * pow(1.0 - NoV, 4.2);
  float weight = clamp(fres * roughFade * edgeFade * distFade * (metallic ? 0.85 : 0.95), 0.0, 0.88);

  vec2 ts = u_viewport.zw * (1.0 + rough * 12.0);
  vec3 refl = textureLod(u_scene, hitUv, 0.0).rgb * 0.44;
  refl += (textureLod(u_scene, hitUv + vec2(ts.x, 0.0), 0.0).rgb +
           textureLod(u_scene, hitUv - vec2(ts.x, 0.0), 0.0).rgb +
           textureLod(u_scene, hitUv + vec2(0.0, ts.y), 0.0).rgb +
           textureLod(u_scene, hitUv - vec2(0.0, ts.y), 0.0).rgb) * 0.14;
  refl = min(refl, vec3(18.0));

  o_color = vec4(mix(base, base * (1.0 - weight * 0.55) + refl * weight, 1.0), 1.0);
}
)";

inline const std::string AO_BLUR_FS = R"(#version 450 core
layout(binding = 0) uniform sampler2D u_ao;
layout(binding = 3) uniform sampler2D u_depth;
uniform float u_near;
in vec2 v_uv;
out float o_ao;
void main() {
  vec2 ts = 1.0 / vec2(textureSize(u_ao, 0));
  float zc = u_near / max(textureLod(u_depth, v_uv, 0.0).r, 1e-7);
  float sum = 0.0, wsum = 0.0;
  for (int y = -2; y <= 1; y++)
    for (int x = -2; x <= 1; x++) {
      vec2 uv = v_uv + (vec2(x, y) + 0.5) * ts;
      float z = u_near / max(textureLod(u_depth, uv, 0.0).r, 1e-7);
      float w = 1.0 / (1e-3 + abs(z - zc) / zc * 40.0);
      sum += textureLod(u_ao, uv, 0.0).r * w;
      wsum += w;
    }
  o_ao = sum / wsum;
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

/** One thread: adapts the exposure towards the scene average (no CPU read-back). */
inline const std::string EXPOSURE_CS = R"(#version 450 core
layout(local_size_x = 1) in;
layout(binding = 0) uniform sampler2D u_logLum;
layout(r32f, binding = 0) uniform image2D u_exposure;
uniform float u_dt;
uniform float u_lod;
uniform float u_bias;
uniform float u_key;  // middle grey (lower at night)
uniform float u_fixed;
void main() {
  if (u_fixed > 0.0) {
    imageStore(u_exposure, ivec2(0), vec4(u_fixed));
    return;
  }
  float avgLog = textureLod(u_logLum, vec2(0.5), u_lod).r;
  float target = u_key / exp2(avgLog) * u_bias;
  target = clamp(target, 0.03, 80.0);
  float cur = imageLoad(u_exposure, ivec2(0)).r;
  if (!(cur > 0.0) || cur > 1e6) cur = target;
  float rate = target > cur ? 3.0 : 1.2;   // eyes adapt faster to brightness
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
  vec3 c = texture(u_src, v_uv).rgb * 0.5;
  c += (texture(u_src, v_uv + ts * vec2(-1, -1)).rgb + texture(u_src, v_uv + ts * vec2(1, -1)).rgb +
        texture(u_src, v_uv + ts * vec2(-1, 1)).rgb + texture(u_src, v_uv + ts * vec2(1, 1)).rgb) * 0.125;
  o_color = vec4(c, 1.0);
}
)";

inline const std::string BLOOM_UP_FS = R"(#version 450 core
layout(binding = 0) uniform sampler2D u_src;
in vec2 v_uv;
out vec4 o_color;
void main() {
  vec2 ts = 1.0 / vec2(textureSize(u_src, 0));
  vec3 c = texture(u_src, v_uv).rgb * 4.0;
  c += (texture(u_src, v_uv + ts * vec2(-1, 0)).rgb + texture(u_src, v_uv + ts * vec2(1, 0)).rgb +
        texture(u_src, v_uv + ts * vec2(0, -1)).rgb + texture(u_src, v_uv + ts * vec2(0, 1)).rgb) * 2.0;
  c += texture(u_src, v_uv + ts * vec2(-1, -1)).rgb + texture(u_src, v_uv + ts * vec2(1, -1)).rgb +
       texture(u_src, v_uv + ts * vec2(-1, 1)).rgb + texture(u_src, v_uv + ts * vec2(1, 1)).rgb;
  o_color = vec4(c / 16.0, 1.0);
}
)";

inline const std::string TONEMAP_FS = glsl::HEADER + R"(
layout(binding = 0) uniform sampler2D u_hdr;
layout(binding = 1) uniform sampler2D u_bloom;
layout(binding = 2) uniform sampler2D u_exposure;
layout(binding = 3) uniform sampler2D u_depth;
uniform vec3 u_mood;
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
  vec3 mapped = c * (dot(acesFitted(vec3(luminance)), LUMA) / luminance);
  float peak = max(mapped.r, max(mapped.g, mapped.b));
  if (peak <= 1.0) return mapped;
  return mix(mapped / peak, vec3(1.0), 1.0 - 1.0 / peak);
}
vec3 tonemap(vec3 c) {
  if (style.tonemapper == TONEMAP_FILMIC) return hableFilmic(c);
  if (style.tonemapper == TONEMAP_PAINTED) return acesOnLuminance(c);
  return acesFitted(c);
}
vec3 toSrgb(vec3 c) { return mix(c * 12.92, 1.055 * pow(c, vec3(1.0 / 2.4)) - 0.055, step(0.0031308, c)); }
float hash(vec2 p) { return fract(sin(dot(p, vec2(12.9898, 78.233))) * 43758.5453); }
float luma(vec3 c) { return dot(c, LUMA); }

float rawDepth(ivec2 p, ivec2 hi) { return texelFetch(u_depth, clamp(p, ivec2(0), hi), 0).r; }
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

vec3 sunShafts(ivec2 hi) {
  const int STEPS = 40;
  const float DECAY = 0.955, STRENGTH = 0.065;
  if (u_sunDir.w < 0.5) return vec3(0.0);
  vec4 sunClip = u_viewProj * vec4(u_sunDir.xyz, 0.0);
  if (sunClip.w <= 0.0) return vec3(0.0);
  vec2 towardsSun = sunClip.xy / sunClip.w * 0.5 + 0.5 - v_uv;
  float aspect = u_viewport.x * u_viewport.w;
  float reach = 1.0 - smoothstep(0.12, 0.95, length(towardsSun * vec2(aspect, 1.0)));
  if (reach <= 0.0) return vec3(0.0);
  vec2 stepUv = towardsSun / float(STEPS);
  vec2 uv = v_uv + stepUv * hash(gl_FragCoord.xy);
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
  if (style.grain > 0.0) c *= 1.0 + (hash(vec2(px)) - 0.5) * style.grain;
  return c;
}

void main() {
  float exposure = texelFetch(u_exposure, ivec2(0), 0).r;
  vec3 bloom = texture(u_bloom, v_uv).rgb;
  vec3 anamorphic = (texture(u_bloom, v_uv + vec2(0.014, 0.0)).rgb + texture(u_bloom, v_uv - vec2(0.014, 0.0)).rgb +
                     texture(u_bloom, v_uv + vec2(0.032, 0.0)).rgb * 0.5 + texture(u_bloom, v_uv - vec2(0.032, 0.0)).rgb * 0.5) * 0.14;
  bloom = (bloom + anamorphic * vec3(0.85, 0.94, 1.15)) * style.bloomStrength;
  ivec2 px = ivec2(gl_FragCoord.xy);
  ivec2 hi = textureSize(u_hdr, 0) - 1;
  vec2 rad = v_uv - 0.5;
  float ca = dot(rad, rad) * 0.0022;
  vec3 hdr;
  if (ca > 0.00015) {
    hdr.r = texture(u_hdr, v_uv + rad * ca).r * exposure;
    hdr.g = texture(u_hdr, v_uv).g * exposure;
    hdr.b = texture(u_hdr, v_uv - rad * ca).b * exposure;
  } else {
    hdr = texture(u_hdr, v_uv).rgb * exposure;
  }
  float ink = 0.0;
  if (style.painterly > 0.0 || style.outline > 0.0 || style.silhouetteGlow > 0.0) hdr = stylise(hdr, px, hi, exposure, ink);
  if (style.shafts > 0.0) hdr += sunShafts(hi) * exposure;
  hdr = (hdr + bloom) * u_mood;
  if (ink > 0.0) hdr *= 1.0 - ink;
  vec3 c = toSrgb(clamp(grade(tonemap(hdr), px), 0.0, 1.0));
  o_color = vec4(c, dot(c, vec3(0.299, 0.587, 0.114)));
}
)";

/** FXAA (after Lottes 3.11, quality preset ~12) + Contrast Adaptive Sharpening (CAS). */
inline const std::string FXAA_FS = R"(#version 450 core
layout(binding = 0) uniform sampler2D u_ldr;
uniform int u_enabled;
uniform int u_sharpen;
in vec2 v_uv;
out vec4 o_color;
vec4 fxaa();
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
// GASLIGHT: dither at output resolution (an upscaled internal-resolution dither blurs away -> banding in haze)
void main() {
  o_color = fxaa();
  if (u_sharpen != 0) o_color.rgb = cas(o_color.rgb, 1.0 / vec2(textureSize(u_ldr, 0)));
  o_color.rgb += (fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715)))) - 0.5) / 255.0;
}
vec4 fxaa() {
  vec4 o_color;
  vec2 rcp = 1.0 / vec2(textureSize(u_ldr, 0));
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

inline const std::string PBR_GLASS_FS = glsl::HEADER + glsl::LIGHTING + ATMOS + RUINS + R"(
layout(binding = 0) uniform sampler2D u_pbrBaseColor;
layout(binding = 2) uniform sampler2D u_pbrOrm;
layout(binding = 5) uniform samplerCube u_iblIrradiance;
layout(binding = 8) uniform samplerCube u_iblPrefilter;

struct PbrInstance {
  mat4 model;
  mat4 normalMat;
  vec4 dye0;
  vec4 dye1;
  vec4 dye2;
  vec4 dye3;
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
  vec3 albedo = vec3(0.34, 0.28, 0.22);
  if (th == t.z) albedo = vec3(0.42, 0.34, 0.26);
  else if (th == t.y) albedo = d.y < 0.0 ? vec3(0.20, 0.13, 0.08) : vec3(0.52, 0.46, 0.38);
  float seed = glassHash(cellId + vec3(floor(dot(wp, N) * 0.5), 0.0, N.x * 7.0 + N.z * 13.0));
  float depthShade = 1.0 - 0.62 * clamp(hit.z / CELL.z, 0.0, 1.0);
  vec3 ambient = playtestLighting() ? vec3(0.36, 0.40, 0.46) : irradiance * 0.22;
  vec3 light = ambient * depthShade;
  if (seed < 0.62) {
    vec3 lamp = vec3(CELL.x * 0.5, CELL.y - 0.55, CELL.z * 0.52);
    float fall = 1.0 / (1.0 + 0.16 * dot(hit - lamp, hit - lamp));
    float lampGain = playtestLighting() ? 1.55 : mix(0.45, 1.35, u_misc.y) * 2.8;
    float mood = fract(seed * 31.7);
    vec3 lampCol = mood < 0.58 ? vec3(1.0, 0.64, 0.30) : mood < 0.80 ? vec3(0.32, 0.88, 1.0) : vec3(1.0, 0.42, 0.62);
    light += lampCol * (lampGain * (0.75 + 0.65 * fract(seed * 17.0))) * fall;
  }
  return albedo * light;
}

void main() {
  PbrInstance inst = u_pbrInst[v_inst];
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
vec2 waveGrad(vec2 p, float t) {
  vec2 g = vec2(0.0);
  const vec3 W[4] = vec3[](vec3(0.8, 0.6, 0.35), vec3(-0.5, 0.86, 0.6), vec3(0.2, -0.98, 1.1), vec3(-0.9, -0.3, 1.9));
  for (int i = 0; i < 4; i++) {
    vec2 d = W[i].xy;
    float k = W[i].z;
    float amp = 0.06 / k;
    g += d * k * amp * cos(dot(d, p) * k + t * sqrt(9.81 * k));
  }
  vec3 n1 = th_noised(p * 1.7 + vec2(t * 0.35, t * 0.2));
  vec3 n2 = th_noised(p * 3.9 - vec2(t * 0.25, -t * 0.4));
  return g + n1.yz * 0.035 + n2.yz * 0.02;
}
void main() {
  vec3 wp = v_world;
  vec2 g = waveGrad(wp.xz, u_time);
  vec3 N = normalize(vec3(-g.x, 1.0, -g.y));
  vec3 V = normalize(u_camPos.xyz - wp);
  float NoV = max(dot(N, V), 1e-3);
  vec2 suv = gl_FragCoord.xy * u_viewport.zw;
  float waterZ = u_misc.w / gl_FragCoord.z;
  float sceneZ = u_misc.w / max(texelFetch(u_depth, ivec2(gl_FragCoord.xy), 0).r, 1e-7);
  float thick = max(sceneZ - waterZ, 0.0);
  vec2 refrUv = suv + N.xz * 0.03 * clamp(thick, 0.0, 1.0);
  vec3 refr = texture(u_scene, refrUv).rgb;
  vec3 absorb = exp(-thick * vec3(0.42, 0.11, 0.07));
  vec3 deep = vec3(0.004, 0.02, 0.025) * (skyRadiance(vec3(0.0, 1.0, 0.0), 4.0).rgb * u_misc.x + u_sunColor.rgb * 0.02);
  vec3 under = refr * absorb + deep * (1.0 - absorb);
  float sh = shadowFactor(wp, vec3(0.0, 1.0, 0.0), dot(wp - u_camPos.xyz, -vec3(u_view[0][2], u_view[1][2], u_view[2][2])));
  vec3 R = reflect(-V, N);
  R.y = abs(R.y);
  vec3 refl = skyRadiance(R, 0.5) * u_misc.x;
  float ssrT = 0.6;
  float ssrStep = 0.7;
  for (int i = 0; i < 20; i++) {
    vec3 rp = wp + R * ssrT;
    vec4 rc = u_viewProj * vec4(rp, 1.0);
    if (rc.w <= 0.0) break;
    vec2 ruv = rc.xy / rc.w * 0.5 + 0.5;
    if (any(lessThan(ruv, vec2(0.0))) || any(greaterThan(ruv, vec2(1.0)))) break;
    float rd = textureLod(u_depth, ruv, 0.0).r;
    if (rd > 0.0) {
      float rz = u_misc.w / rd;
      float diff = rc.w - rz;
      if (diff > 0.05 && diff < 1.2 + ssrStep * 1.8) {
        vec2 ef = smoothstep(vec2(0.0), vec2(0.08), ruv) * smoothstep(vec2(1.0), vec2(0.92), ruv);
        refl = mix(refl, min(textureLod(u_scene, ruv, 0.0).rgb, vec3(16.0)), ef.x * ef.y * 0.92);
        break;
      }
    }
    ssrT += ssrStep;
    ssrStep *= 1.18;
  }
  vec3 H = normalize(V + u_sunDir.xyz);
  float spec = D_GGX(max(dot(N, H), 0.0), 0.07) * 0.25;
  float fres = 0.02 + 0.98 * pow(1.0 - NoV, 5.0);
  vec3 col = mix(under, refl, fres) + u_sunColor.rgb * spec * sh * max(u_sunDir.y, 0.0);
  col += pointLights(wp, N, V, vec3(0.0), 0.08, 0.0);  // GASLIGHT
  float foam = smoothstep(0.6, 0.0, thick) * smoothstep(0.2, 0.7, th_noised(wp.xz * 2.2 + u_time * 0.3).x * 0.5 + 0.5);
  col = mix(col, (skyRadiance(vec3(0.0, 1.0, 0.0), 4.0) * u_misc.x + u_sunColor.rgb * 0.25) * 0.8, foam * 0.7);
  float edge = smoothstep(0.0, 0.15, thick);   // soft shoreline
  // GASLIGHT: the refraction (u_scene) already holds the resolve-pass haze; only the reflected share lacks it
  col = applyFog(col, wp) + gaslightHaze(suv, waterZ) * fres;
  o_color = vec4(col, edge);
}
)";

inline const std::string PARTICLE_VS = glsl::HEADER + R"(
layout(location = 0) in vec2 a_corner;
layout(location = 5) in vec4 i_posSize;
layout(location = 6) in vec4 i_color;
out vec2 v_uv;
out vec4 v_color;
out float v_z;
void main() {
  vec3 right = vec3(u_view[0][0], u_view[1][0], u_view[2][0]);
  vec3 up = vec3(u_view[0][1], u_view[1][1], u_view[2][1]);
  vec3 p = i_posSize.xyz + (right * (a_corner.x - 0.5) + up * (a_corner.y - 0.5)) * i_posSize.w;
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
out vec4 o_color;
void main() {
  bool additive = v_color.a < 0.0;
  float r = length(v_uv - 0.5) * 2.0;
  float a = smoothstep(1.0, 0.2, r) * abs(v_color.a);
  float sceneZ = u_misc.w / max(texelFetch(u_depth, ivec2(gl_FragCoord.xy), 0).r, 1e-7);
  a *= clamp((sceneZ - v_z) * 2.0, 0.0, 1.0);   // soft particles
  if (a < 0.003) discard;
  o_color = vec4(v_color.rgb * a, additive ? 0.0 : a);   // premultiplied; alpha 0 = additive
}
)";

}  // namespace mm::shaders
