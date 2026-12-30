#pragma once
// Shared GLSL building blocks. Every shader starts with HEADER (version + frame uniform block).
#include <string>

namespace mm::glsl {

/** Per-frame data shared by all programs via one std140 uniform buffer (binding 0). */
inline const std::string HEADER = R"(#version 450 core
layout(std140, binding = 0) uniform Frame {
  mat4 u_view;
  mat4 u_proj;
  mat4 u_viewProj;
  mat4 u_invViewProj;
  vec4 u_camPos;        // xyz, time
  vec4 u_sunDir;        // xyz towards the light, w = 1 sun / 0 moon
  vec4 u_sunColor;      // rgb radiance at the ground
  vec4 u_fog;           // density, height falloff, mie strength, ambient intensity
  vec4 u_viewport;      // w, h, 1/w, 1/h
  vec4 u_wind;          // dir.xy, strength, screen noise shift (0 without TAA)
  vec4 u_seed;          // terrain seed offset xy, sea level, cloud coverage
  mat4 u_shadowMat[4];
  vec4 u_cascadeSplits; // view-depth end of each cascade
  vec4 u_cascadeTexel;  // world size of a shadow texel per cascade
  vec4 u_misc;          // sky scale, night factor, frame index, zNear
  vec4 u_focus;         // player position (xyz) for occluder fading, w = playtest lighting (flat ambient, no sun or lamps)
  // GASLIGHT: clustered point lights, haze, weather (Renderer::FrameUbo)
  vec4 u_lightGrid;     // clusters x, y, z, uints per cluster list (0 = no point lights this frame)
  vec4 u_lightDepth;    // cluster near, far, slices / log2(far / near), haze sub-slices per cluster (0 = no haze)
  vec4 u_weather;       // wetness 0..1, haze scattering per metre, haze froxels per cluster tile edge, studio (1: grey sky light)
  vec4 u_fogTint;       // rgb fog inscatter tint, w = playtest ambient level
  vec4 u_wallTint;      // rgb palette of the district's walls, w = falling rain 0..1
};
layout(binding = 27) uniform sampler2D u_eyeExposure;
/** Light on ice that looks the same whatever the eye has adapted to, dimmer at night. */
float iceLight() {
  float adapted = texelFetch(u_eyeExposure, ivec2(0), 0).r;
  return mix(0.46, 0.26, u_misc.y) / (adapted > 0.0 ? adapted : 1.0);
}
layout(std140, binding = 4) uniform Style {
  vec3 rimColour; float rimPower;
  vec3 glowColour; float silhouetteGlow;
  vec3 skyHorizon; float skySaturation;
  vec3 shadowTint; float saturation;
  vec3 highlightTint; float grain;
  vec3 lift; float contrast;
  vec3 gamma; float vignette;
  vec3 gain; float vignetteInner;
  vec3 vignetteColour; float umberPull;
  float albedoDetail, normalStrength, roughnessBias, simplifyBias;
  float edgeWear, edgeCurvatureStart, edgeCurvatureFull, rimFloor;
  float painterly, outline, shafts, rim;
  float bloomStrength, bloomThreshold, bloomKnee, skyHorizonGlow;
  float splitLow, splitHigh;
  int tonemapper, toneCurve;
  float facet, flatPaint, lightSteps, paintedSky;
} style;
#define u_seedOffset (u_seed.xy)
#define u_time (u_camPos.w)
const float PI = 3.14159265359;
float ign(vec2 p) { return fract(52.9829189 * fract(dot(p + u_wind.w, vec2(0.06711056, 0.00583715)))); }
)";

/**
 * GASLIGHT: read side of the clustered point lights (any stage, also compute). Binding 7 holds one list
 * per cluster (count + 16-bit light indices, u_lightGrid.w uints each), binding 8 the lights that
 * survived this frame's culling (header + pos/radius, flickered colour). Mirrors gaslight_math.hpp.
 */
inline const std::string CLUSTERS = R"(
layout(std430, binding = 7) readonly buffer GasClusters { uint g_clusters[]; };
layout(std430, binding = 8) readonly buffer GasLights { uvec4 g_lightCount; vec4 g_lights[]; };
// continuous cluster-slice coordinate of a view depth (ClusterGrid::sliceCoord)
float gasSliceCoord(float z) {
  float first = u_lightDepth.x * exp2(1.0 / u_lightDepth.z);
  if (z < first) return max(z, 0.0) / first;
  return log2(z / u_lightDepth.x) * u_lightDepth.z;
}
// start of the light list of the cluster containing wp, or -1; `fade` hides the end of the grid
int gasClusterBase(vec3 wp, out float fade) {
  fade = 0.0;
  if (u_lightGrid.w < 0.5) return -1;
  vec4 c = u_viewProj * vec4(wp, 1.0);
  if (c.w <= 0.0 || c.w >= u_lightDepth.y) return -1;
  fade = smoothstep(u_lightDepth.y, u_lightDepth.y * 0.8, c.w);
  vec2 uv = c.xy / c.w * 0.5 + 0.5;
  ivec3 n = ivec3(u_lightGrid.xyz);
  ivec2 t = clamp(ivec2(floor(uv * vec2(n.xy))), ivec2(0), n.xy - 1);
  int k = clamp(int(gasSliceCoord(c.w)), 0, n.z - 1);
  return ((k * n.y + t.y) * n.x + t.x) * int(u_lightGrid.w);
}
uint gasLightIndex(int base, uint i) { return (g_clusters[base + 1 + int(i >> 1)] >> ((i & 1u) * 16u)) & 0xffffu; }
// windowed inverse square (lightAttenuation): exactly 0 at the radius
float gasAtten(float d2, float r2) {
  float x = d2 / r2;
  float w = max(1.0 - x * x, 0.0);
  return w * w / (d2 + 0.1);
}
// light scattered at a point inside a medium (steam, haze), isotropic, with a softer core
vec3 pointLightsVolume(vec3 wp) {
  float fade;
  int base = gasClusterBase(wp, fade);
  if (base < 0) return vec3(0.0);
  uint n = g_clusters[base];
  vec3 sum = vec3(0.0);
  for (uint i = 0u; i < n; i++) {
    uint li = gasLightIndex(base, i);
    vec4 pr = g_lights[li * 2u];
    vec3 L = pr.xyz - wp;
    float d2 = dot(L, L), r2 = pr.w * pr.w;
    if (d2 >= r2) continue;
    float x = d2 / r2;
    float w = max(1.0 - x * x, 0.0);
    sum += g_lights[li * 2u + 1u].rgb * (w * w / (d2 + 0.6));
  }
  return sum * fade * (1.0 / (4.0 * PI));
}
)";

/** Physically based shading (GGX / Smith / Schlick) + sky image based lighting + cascaded shadows. */
inline const std::string LIGHTING = CLUSTERS + R"(
layout(binding = 6) uniform sampler2DArrayShadow u_shadowMap;
layout(binding = 7) uniform sampler2D u_skyLut;   // equirect sky radiance with mips

vec2 dirToEquirect(vec3 d) {
  return vec2(atan(d.z, d.x) / (2.0 * PI) + 0.5, asin(clamp(d.y, -1.0, 1.0)) / PI + 0.5);
}
const vec3 LUMINANCE = vec3(0.2126, 0.7152, 0.0722);
const float PAINTED_SKY_LEVEL = 0.16;
const vec3 PAINTED_NIGHT_ZENITH = vec3(0.012, 0.020, 0.060);
const vec3 PAINTED_NIGHT_HORIZON = vec3(0.045, 0.070, 0.150);
bool handPainted() { return style.flatPaint > 0.0; }
vec3 paintedSky(vec3 d) {
  float height = clamp(d.y, 0.0, 1.0);
  float low = u_sunDir.w > 0.5 ? 1.0 - smoothstep(0.05, 0.42, u_sunDir.y) : 0.0;
  vec3 zenith = mix(vec3(0.07, 0.25, 0.80), vec3(0.20, 0.20, 0.46), low);
  vec3 horizon = mix(vec3(0.36, 0.64, 1.00), vec3(1.05, 0.62, 0.42), low);
  vec3 day = mix(horizon, zenith, 1.0 - pow(1.0 - height, 2.6)) * dot(u_sunColor.rgb, LUMINANCE) * PAINTED_SKY_LEVEL * (1.0 + low);
  vec3 night = mix(PAINTED_NIGHT_HORIZON, PAINTED_NIGHT_ZENITH, sqrt(height));
  return u_sunDir.w > 0.5 ? day + night : night;
}
vec3 skyRadiance(vec3 d, float lod) {
  if (style.paintedSky > 0.5) {
    vec3 painted = paintedSky(d);
    return u_weather.w > 0.5 ? vec3(dot(painted, LUMINANCE)) : painted;
  }
  vec3 sky = textureLod(u_skyLut, dirToEquirect(d), lod).rgb;
  return u_weather.w > 0.5 ? vec3(dot(sky, vec3(0.2126, 0.7152, 0.0722))) : sky;
}

float D_GGX(float NoH, float a) {
  float a2 = a * a;
  float d = NoH * NoH * (a2 - 1.0) + 1.0;
  return a2 / (PI * d * d);
}
float V_SmithGGX(float NoV, float NoL, float a) {
  float a2 = a * a;
  float gv = NoL * sqrt(NoV * NoV * (1.0 - a2) + a2);
  float gl = NoV * sqrt(NoL * NoL * (1.0 - a2) + a2);
  return 0.5 / (gv + gl + 1e-5);
}
vec3 F_Schlick(vec3 f0, float VoH) { return f0 + (1.0 - f0) * pow(1.0 - VoH, 5.0); }
// Karis' analytic approximation of the split-sum environment BRDF
vec2 envBRDF(float NoV, float rough) {
  const vec4 c0 = vec4(-1.0, -0.0275, -0.572, 0.022);
  const vec4 c1 = vec4(1.0, 0.0425, 1.04, -0.04);
  vec4 r = rough * c0 + c1;
  float a004 = min(r.x * r.x, exp2(-9.28 * NoV)) * r.x + r.y;
  return vec2(-1.04, 1.04) * a004 + r.zw;
}

float cloudShadowNoise(vec2 p) {
  vec2 i = floor(p), f = fract(p);
  f = f * f * (3.0 - 2.0 * f);
  float a = fract(sin(dot(i, vec2(127.1, 311.7))) * 43758.5453);
  float b = fract(sin(dot(i + vec2(1.0, 0.0), vec2(127.1, 311.7))) * 43758.5453);
  float c = fract(sin(dot(i + vec2(0.0, 1.0), vec2(127.1, 311.7))) * 43758.5453);
  float d = fract(sin(dot(i + vec2(1.0, 1.0), vec2(127.1, 311.7))) * 43758.5453);
  return mix(mix(a, b, f.x), mix(c, d, f.x), f.y);
}

float cloudShadowFactor(vec3 wp) {
  if (u_sunDir.w < 0.5 || u_weather.w > 0.5 || u_seed.w < 0.06 || u_sunDir.y < 0.02) return 1.0;
  float t = (2600.0 - wp.y) / max(u_sunDir.y, 0.16);
  vec2 cp = (wp.xz + u_sunDir.xz * t) * 0.00022 + u_wind.xy * (u_time * 0.004);
  float n = cloudShadowNoise(cp) * 0.65 + cloudShadowNoise(cp * 2.07 + vec2(7.1, 4.3)) * 0.35;
  float cov = smoothstep(0.66 - u_seed.w * 0.85, 0.82 - u_seed.w * 0.55, n);
  return mix(1.0, 0.56, cov * smoothstep(0.02, 0.24, u_sunDir.y));
}

float shadowSampleCascade(vec3 wp, vec3 n, int c, float ang, vec2 invSize) {
  float texel = u_cascadeTexel[c];
  float NoL = clamp(dot(n, u_sunDir.xyz), 0.0, 1.0);
  float slope = sqrt(max(1.0 - NoL * NoL, 0.0));
  vec3 p = wp + n * (texel * (0.9 + 1.6 * slope));
  vec4 sp = u_shadowMat[c] * vec4(p, 1.0);
  vec2 uv = sp.xy * 0.5 + 0.5;
  if (any(lessThan(uv, vec2(0.0))) || any(greaterThan(uv, vec2(1.0)))) return 1.0;
  float ref = sp.z - (0.0002 + 0.0006 * slope);
  int baseTaps = clamp(int(u_sunColor.w + 0.5), 4, 16);
  int taps = c >= 2 ? max(baseTaps >> 1, 4) : baseTaps;
  float radTexels = 1.65 + 0.22 * float(c);
  float s = 0.0;
  int startTap = 0;
  if (c <= 1 && baseTaps >= 12) {
    float innerSum = 0.0, outerSum = 0.0;
    for (int k = 0; k < 4; k++) {
      float th = float(k) * 1.5707963 + ang;
      vec2 dir = vec2(cos(th), sin(th));
      innerSum += texture(u_shadowMap, vec4(uv + dir * (0.82 * invSize), float(c), ref));
      outerSum += texture(u_shadowMap, vec4(uv + dir * (2.95 * invSize), float(c), ref));
    }
    float innerAvg = innerSum * 0.25;
    float outerAvg = outerSum * 0.25;
    if (innerAvg <= 0.001 && outerAvg <= 0.001) return 0.0;
    if (innerAvg >= 0.999 && outerAvg >= 0.999) return 1.0;
    float coreEdge = 4.0 * innerAvg * (1.0 - innerAvg);
    float outerEdge = 4.0 * outerAvg * (1.0 - outerAvg);
    float softness = clamp(outerEdge * (1.0 - 0.65 * coreEdge) + (abs(outerAvg - innerAvg) > 0.15 ? 0.55 : 0.0), 0.0, 1.0);
    radTexels = mix(1.22, 3.05, softness);
    s = innerSum + outerSum * softness;
    startTap = int(4.0 + 4.0 * softness);
  }
  vec2 radius = vec2(radTexels) * invSize;
  int rem = max(taps - startTap, 4);
  float invRem = 1.0 / float(rem);
  for (int i = 0; i < rem; i++) {
    float r = sqrt((float(i) + 0.5) * invRem);
    float theta = float(i) * 2.39996323 + ang + 0.41;
    vec2 off = vec2(cos(theta), sin(theta)) * (r * radius);
    s += texture(u_shadowMap, vec4(uv + off, float(c), ref));
  }
  return s / float(rem + startTap);
}

float shadowFactor(vec3 wp, vec3 n, float viewDepth) {
  float cloud = cloudShadowFactor(wp);
  if (viewDepth > u_cascadeSplits.w) return cloud;
  int c = viewDepth < u_cascadeSplits.x ? 0 : viewDepth < u_cascadeSplits.y ? 1 : viewDepth < u_cascadeSplits.z ? 2 : 3;
  float ang = ign(gl_FragCoord.xy) * 6.2831853;
  vec2 invSize = 1.0 / vec2(textureSize(u_shadowMap, 0).xy);
  float s = shadowSampleCascade(wp, n, c, ang, invSize);
  if (c < 3) {
    float splitEnd = u_cascadeSplits[c];
    float splitPrev = c == 0 ? 0.0 : u_cascadeSplits[c - 1];
    float blendStart = mix(splitPrev, splitEnd, 0.86);
    if (viewDepth > blendStart) {
      float t = smoothstep(blendStart, splitEnd, viewDepth);
      float sNext = shadowSampleCascade(wp, n, c + 1, ang + 0.7854, invSize);
      s = mix(s, sNext, t);
    }
  }
  return mix(s, 1.0, smoothstep(u_cascadeSplits.w * 0.86, u_cascadeSplits.w, viewDepth)) * cloud;
}
)" + R"(
struct Surface {
  vec3 albedo;   // linear
  float rough;
  float metal;
  float ao;      // material occlusion
  vec3 N;
  vec3 emissive;
  float translucency;
};

vec3 g_styleGeometryNormal = vec3(0.0);
float g_styleCurvature = 0.0;
float g_styleEdgeMask = 0.0;
float g_styleRimMask = 0.0;
vec3 facetNormal(vec3 smoothNormal, vec3 wp, float share) {
  if (share <= 0.0) return smoothNormal;
  vec3 face = cross(dFdx(wp), dFdy(wp));
  float size = length(face);
  if (size < 1e-12) return smoothNormal;
  face *= (dot(face, smoothNormal) < 0.0 ? -1.0 : 1.0) / size;
  return normalize(mix(smoothNormal, face, share));
}
void styleBegin(vec3 geometryNormal, vec3 wp) {
  g_styleGeometryNormal = geometryNormal;
  g_styleCurvature = length(fwidth(geometryNormal)) / max(length(fwidth(wp)), 1e-5);
}
vec3 styleNormal(vec3 N) {
  if (style.normalStrength == 1.0 || dot(g_styleGeometryNormal, g_styleGeometryNormal) < 0.5) return N;
  return normalize(mix(g_styleGeometryNormal, N, style.normalStrength));
}
vec4 styleTex(sampler2DArray t, vec3 uvw) {
  vec4 detailed = texture(t, uvw);
  if (style.albedoDetail >= 1.0) return detailed;
  return mix(texture(t, uvw, style.simplifyBias), detailed, style.albedoDetail);
}
void styleSurface(inout Surface s) {
  if (style.roughnessBias != 0.0) s.rough = clamp(s.rough + style.roughnessBias, 0.04, 1.0);
  float edge = smoothstep(style.edgeCurvatureStart, style.edgeCurvatureFull, g_styleCurvature);
  float wear = min(style.edgeWear * g_styleEdgeMask * edge, 1.0);
  if (wear <= 0.0) return;
  s.albedo = mix(s.albedo, min(s.albedo * 2.4 + vec3(0.05, 0.04, 0.02), vec3(0.95)), wear);
  s.rough = mix(s.rough, s.rough * 0.55, wear);
}
const vec2 PLAYTEST_SIDE_DIR = vec2(0.6, 0.8);
const float PLAYTEST_GROUND_SHARE = 0.58;
const float PLAYTEST_SIDE_CONTRAST = 0.10;
bool playtestLighting() { return u_focus.w > 0.5; }
vec3 playtestAmbient(vec3 albedo, vec3 N) {
  float sky = mix(PLAYTEST_GROUND_SHARE, 1.0, N.y * 0.5 + 0.5);
  float side = dot(N.xz, PLAYTEST_SIDE_DIR) * PLAYTEST_SIDE_CONTRAST;
  return albedo * max(sky + side, 0.2) * u_fogTint.w;
}
vec3 styleRim(vec3 N, vec3 wp) {
  if (playtestLighting()) return vec3(0.0);
  if (style.rim <= 0.0 || g_styleRimMask <= 0.0) return vec3(0.0);
  vec3 V = normalize(u_camPos.xyz - wp);
  float fresnel = pow(1.0 - clamp(dot(N, V), 0.0, 1.0), style.rimPower);
  vec3 surroundingLight = skyRadiance(N, 5.0) * u_fog.w + u_sunColor.rgb * 0.06;
  float light = dot(surroundingLight, vec3(0.2126, 0.7152, 0.0722)) + style.rimFloor;
  return style.rimColour * (style.rim * fresnel * g_styleRimMask * light);
}

const int STANDING_CALM = 1, STANDING_HERO = 2, STANDING_FOE = 3, STANDING_OWN = 4;
const vec3 OWN_RIM = vec3(1.9, 1.72, 1.3), HERO_RIM = vec3(1.05, 1.02, 0.96), FOE_RIM = vec3(1.0, 0.36, 0.20);
const float DUSK_RIM = 0.16, NIGHT_RIM_NEAR = 0.95;
const float CALM_GREY_SHARE = 0.30, CALM_LEVEL = 0.86;
vec3 figureRim(int standing, vec3 N, vec3 wp) {
  if (standing < STANDING_HERO || playtestLighting() || u_weather.w > 0.5) return vec3(0.0);
  vec3 toCamera = u_camPos.xyz - wp;
  float distance = length(toCamera);
  float grazing = 1.0 - clamp(dot(N, toCamera / distance), 0.0, 1.0);
  float band = smoothstep(standing == STANDING_OWN ? 0.48 : 0.52, standing == STANDING_OWN ? 0.84 : 0.90, grazing) * (0.45 + 0.55 * smoothstep(-0.4, 0.6, N.y));
  float level = 0.10 + DUSK_RIM * u_misc.y + dot(skyRadiance(vec3(0.0, 1.0, 0.0), 5.0), vec3(0.2126, 0.7152, 0.0722)) * u_fog.w * 0.55 + dot(u_sunColor.rgb, vec3(0.2126, 0.7152, 0.0722)) * 0.05;
  return (standing == STANDING_OWN ? OWN_RIM : standing == STANDING_HERO ? HERO_RIM : FOE_RIM) * (band * level * mix(mix(0.55, NIGHT_RIM_NEAR, u_misc.y), 1.0, smoothstep(5.0, 22.0, distance)));
}
vec3 calmed(int standing, vec3 albedo) {
  if (standing != STANDING_CALM) return albedo;
  return mix(albedo, vec3(dot(albedo, vec3(0.2126, 0.7152, 0.0722))), CALM_GREY_SHARE) * CALM_LEVEL;
}

// Writes direct (sun) and ambient (sky IBL) light separately: screen-space AO is applied to
// the ambient part later in the resolve pass.
const float PAINT_STEPS = 3.0;
const float PAINT_WRAP = 0.12;
const float PAINT_SKY_TINT = 0.40;
const float DETAILED_FILL_SHARE = 0.80;
const float FACET_TONE = 0.07;
const vec3 PAINT_BOUNCE = vec3(0.62, 0.50, 0.42);
const vec3 PAINT_MOONLIGHT = vec3(0.22, 0.28, 0.43);
const vec3 PAINT_TERMINATOR = vec3(0.30, 0.07, 0.03);
float paintedStep(float light) {
  float scaled = light * PAINT_STEPS;
  float stepped = (floor(scaled) + smoothstep(0.30, 0.70, fract(scaled))) / PAINT_STEPS;
  return mix(light, stepped, style.lightSteps);
}
const float BRUSH_TONE = 0.05;
float brushTone(vec3 p) {
  float strokes = sin(p.y * 9.0 + 0.8 * sin(p.x * 5.0 + p.z * 4.0)) * sin(p.x * 6.0 - p.z * 5.0 + 0.6);
  return 1.0 + BRUSH_TONE * strokes;
}
float facetTone(vec3 N) {
  vec3 cell = floor(N * 9.0 + 0.5);
  return 1.0 + FACET_TONE * (2.0 * fract(sin(dot(cell, vec3(12.9898, 78.233, 37.719))) * 43758.5453) - 1.0);
}
/** Painted metal: a dark lower band, a bright upper band and a sharp streak instead of a mirrored surrounding. */
vec3 paintedMetal(Surface s, vec3 V, float level) {
  vec3 R = reflect(-V, s.N);
  float upper = smoothstep(-0.45, 0.35, R.y);
  float streak = smoothstep(0.40, 0.62, R.y) * (1.0 - smoothstep(0.70, 0.92, R.y));
  float gloss = 1.0 - smoothstep(0.25, 0.75, s.rough);
  vec3 dark = s.albedo * vec3(0.34, 0.29, 0.27), bright = s.albedo * 0.86;
  float paleness = clamp(dot(s.albedo, vec3(0.2126, 0.7152, 0.0722)) * 4.0, 0.25, 1.0);
  vec3 hot = min(s.albedo * 1.5 + vec3(0.09, 0.075, 0.055) * paleness, vec3(1.0));
  return mix(mix(dark, bright, upper), hot, streak * mix(0.20, 0.85, gloss)) * level;
}
const vec3 LIGHT_THROUGH_SKIN = vec3(0.74, 0.58, 0.50);
void shadePainted(Surface s, vec3 wp, float softness, out vec3 direct, out vec3 ambient) {
  if (playtestLighting()) {
    direct = s.emissive;
    ambient = playtestAmbient(s.albedo, s.N);
    return;
  }
  vec3 V = normalize(u_camPos.xyz - wp);
  float viewDepth = dot(wp - u_camPos.xyz, -vec3(u_view[0][2], u_view[1][2], u_view[2][2]));
  float NoL = dot(s.N, u_sunDir.xyz);
  float wrap = PAINT_WRAP + softness;
  float lit = clamp((NoL + wrap) / (1.0 + wrap), 0.0, 1.0);
  float shadow = lit > 0.0 ? smoothstep(softness > 0.0 ? 0.0 : 0.25, softness > 0.0 ? 1.0 : 0.75, shadowFactor(wp, s.N, viewDepth)) : 0.0;
  vec3 albedo = s.albedo * (style.facet > 0.0 ? facetTone(s.N) : 1.0);
  vec3 sun = u_sunColor.rgb / PI;
  direct = albedo * (1.0 - 0.75 * s.metal) * sun * paintedStep(lit) * (softness > 0.0 ? mix(LIGHT_THROUGH_SKIN, vec3(1.0), shadow) : vec3(shadow));
  direct += albedo * PAINT_TERMINATOR * softness * sun * exp(-NoL * NoL * 14.0) * shadow;
  float glint = smoothstep(0.93, 0.95, dot(s.N, normalize(V + u_sunDir.xyz))) * (1.0 - smoothstep(0.35, 0.60, s.rough));
  direct += sun * glint * s.albedo * s.metal * shadow * step(0.0, NoL);
  vec3 sky = mix(skyRadiance(vec3(0.0, 1.0, 0.0), 5.0), skyRadiance(vec3(1.0, 0.1, 0.0), 5.0), 0.55) * u_fog.w;
  sky += PAINT_MOONLIGHT * u_misc.y;
  float skyLevel = dot(sky, LUMINANCE);
  vec3 bounce = PAINT_BOUNCE * skyLevel;
  vec3 fill = mix(bounce, mix(vec3(skyLevel), sky, PAINT_SKY_TINT), s.N.y * 0.5 + 0.5);
  ambient = albedo * (1.0 - s.metal) * fill * s.ao;
  float level = dot(fill, LUMINANCE) * 1.3 + dot(sun, LUMINANCE) * 0.30 * shadow;
  if (s.metal > 0.0) ambient += paintedMetal(s, V, level) * s.metal * s.ao;
  direct += s.emissive;
}
void shadeDetailed(Surface s, vec3 wp, out vec3 direct, out vec3 ambient) {
  styleSurface(s);
  if (playtestLighting()) {
    direct = s.emissive;
    ambient = playtestAmbient(s.albedo, s.N);
    return;
  }
  vec3 V = normalize(u_camPos.xyz - wp);
  vec3 L = u_sunDir.xyz;
  vec3 N = s.N;
  float a = max(s.rough * s.rough, 0.002);
  float NoV = max(dot(N, V), 1e-4);
  vec3 f0 = mix(vec3(0.04), s.albedo, s.metal);
  vec3 diffColor = s.albedo * (1.0 - s.metal);

  float NoL = dot(N, L);
  direct = vec3(0.0);
  float viewDepth = dot(wp - u_camPos.xyz, -vec3(u_view[0][2], u_view[1][2], u_view[2][2]));
  float sh = (NoL > 0.0 || s.translucency > 0.0) ? shadowFactor(wp, N, viewDepth) : 0.0;
  if (NoL > 0.0) {
    vec3 H = normalize(V + L);
    float NoH = max(dot(N, H), 0.0), VoH = max(dot(V, H), 0.0);
    vec3 F = F_Schlick(f0, VoH);
    vec3 spec = D_GGX(NoH, a) * V_SmithGGX(NoV, NoL, a) * F;
    direct = (diffColor * (1.0 - F) / PI + spec) * u_sunColor.rgb * NoL * sh;
  }
  if (s.translucency > 0.0) {
    float back = pow(clamp(dot(V, -L), 0.0, 1.0), 4.0) * 0.6 + 0.25 * clamp(-NoL, 0.0, 1.0);
    direct += diffColor * u_sunColor.rgb * back * s.translucency * sh / PI;
  }
  direct += s.emissive;

  vec3 irradiance = skyRadiance(N, 5.0) * u_fog.w;
  vec3 R = reflect(-V, N);
  vec3 prefiltered = skyRadiance(R, s.rough * 6.0) * u_fog.w;
  if (handPainted()) prefiltered = mix(vec3(dot(prefiltered, LUMINANCE)), prefiltered, PAINT_SKY_TINT);
  prefiltered *= clamp(1.0 + dot(R, vec3(0.0, 1.0, 0.0)), 0.0, 1.0);  // ground occludes low reflections
  vec2 brdf = envBRDF(NoV, s.rough);
  float sAO = clamp(pow(NoV + s.ao, exp2(-16.0 * s.rough - 1.0)) - 1.0 + s.ao, 0.0, 1.0);
  ambient = diffColor * irradiance * s.ao + prefiltered * (f0 * brdf.x + brdf.y) * sAO;
  if (handPainted()) ambient *= DETAILED_FILL_SHARE;
}
void shade(Surface s, vec3 wp, out vec3 direct, out vec3 ambient) {
  if (!handPainted()) {
    shadeDetailed(s, wp, direct, ambient);
    return;
  }
  s.N = facetNormal(s.N, wp, style.facet);
  shadePainted(s, wp, 0.0, direct, ambient);
}

// ---- GASLIGHT: clustered point lights (GGX, windowed inverse square, flicker baked in by the cull pass)
layout(binding = 32) uniform sampler2DArrayShadow u_lampShadows;
const float LAMP_SHADOW_NEAR = 0.6, LAMP_SHADOW_FAR = 30.0, LAMP_SHADOW_SPREAD = 3.2;
const float LAMP_SHADOW_OFFSET = 0.05, LAMP_SHADOW_BIAS = 0.04, LAMP_SHADOW_TEXEL = 1.0 / 1024.0;
float lampShadow(float mark, vec3 fromLamp, vec3 N) {
  vec3 at = fromLamp + N * LAMP_SHADOW_OFFSET;
  float down = -at.y - LAMP_SHADOW_BIAS;
  if (down < LAMP_SHADOW_NEAR) return 1.0;
  vec2 uv = at.xz / (-at.y * LAMP_SHADOW_SPREAD);
  float rim = max(abs(uv.x), abs(uv.y));
  if (rim > 0.98) return 1.0;
  uv = uv * 0.5 + 0.5;
  float depth = LAMP_SHADOW_FAR / (LAMP_SHADOW_FAR - LAMP_SHADOW_NEAR) * (1.0 - LAMP_SHADOW_NEAR / down);
  float slot = floor(mark) - 1.0, softness = LAMP_SHADOW_TEXEL * 1.4, lit = 0.0;
  for (int k = 0; k < 4; k++) lit += texture(u_lampShadows, vec4(uv + softness * vec2((k & 1) * 2 - 1, (k >> 1) * 2 - 1), slot, depth));
  return mix(1.0, lit * 0.25, fract(mark) * (1.0 / 0.9) * smoothstep(0.98, 0.75, rim));
}
vec3 pointLights(vec3 wp, vec3 N, vec3 V, vec3 albedo, float rough, float metallic) {
  if (playtestLighting()) return vec3(0.0);
  float fade;
  int base = gasClusterBase(wp, fade);
  if (base < 0) return vec3(0.0);
  uint n = g_clusters[base];
  float a = max(rough * rough, 0.002);
  float NoV = max(dot(N, V), 1e-4);
  vec3 f0 = mix(vec3(0.04), albedo, metallic);
  vec3 diff = albedo * (1.0 - metallic) / PI;
  vec3 sum = vec3(0.0);
  for (uint i = 0u; i < n; i++) {
    uint li = gasLightIndex(base, i);
    vec4 pr = g_lights[li * 2u];
    vec3 L = pr.xyz - wp;
    float d2 = dot(L, L), r2 = pr.w * pr.w;
    if (d2 >= r2) continue;
    L *= inversesqrt(max(d2, 1e-8));
    float NoL = dot(N, L);
    if (NoL <= 0.0) continue;
    vec3 H = normalize(V + L);
    vec3 F = F_Schlick(f0, max(dot(V, H), 0.0));
    vec3 spec = D_GGX(max(dot(N, H), 0.0), a) * V_SmithGGX(NoV, NoL, a) * F;
    vec3 fromL = -L;
    float azim = atan(fromL.z, fromL.x);
    float rib = abs(sin(azim * 2.0));
    float cage = mix(0.78, 1.0, smoothstep(0.06, 0.24, rib));
    float hood = smoothstep(0.72, 0.26, fromL.y);
    float post = smoothstep(-0.996, -0.88, fromL.y);
    float cookie = mix(1.0, cage * hood * post, smoothstep(0.2, 1.6, sqrt(d2)) * 0.75);
    vec4 glow = g_lights[li * 2u + 1u];
    if (glow.w > 0.5) cookie *= lampShadow(glow.w, wp - pr.xyz, N);
    sum += (diff * (1.0 - F) + spec) * glow.rgb * (gasAtten(d2, r2) * NoL * cookie);
  }
  return sum * fade;
}

float specOcclusion(float NoV, float ao, float rough) {
  return clamp(pow(NoV + ao, exp2(-16.0 * rough - 1.0)) - 1.0 + ao, 0.0, 1.0);
}

float gasNoise(vec2 p) {
  vec2 i = floor(p), f = fract(p);
  f = f * f * (3.0 - 2.0 * f);
  float a = fract(sin(dot(i, vec2(127.1, 311.7))) * 43758.5453), b = fract(sin(dot(i + vec2(1, 0), vec2(127.1, 311.7))) * 43758.5453);
  float c = fract(sin(dot(i + vec2(0, 1), vec2(127.1, 311.7))) * 43758.5453), d = fract(sin(dot(i + vec2(1, 1), vec2(127.1, 311.7))) * 43758.5453);
  return mix(mix(a, b, f.x), mix(c, d, f.x), f.y);
}
void applyWetness(inout Surface s, vec3 wp, float porosity, bool puddles) {
  float w = u_weather.x;
  if (w <= 0.0) return;
  float up = clamp(s.N.y, 0.0, 1.0);
  float wet = w * mix(0.55, 1.0, up);
  bool softSheen = handPainted();
  s.albedo *= mix(1.0, softSheen ? 0.62 : 0.44, wet * porosity);
  s.rough = mix(s.rough, min(s.rough, softSheen ? 0.42 : 0.16), wet * 0.90);
  if (puddles) {
    float p = gasNoise(wp.xz * 0.21) * 0.62 + gasNoise(wp.xz * 0.85 + 3.7) * 0.38;
    float edgeLo = 0.64 - 0.26 * w;
    float edgeHi = 0.71 - 0.26 * w;
    float flatMask = smoothstep(0.86, 0.97, up) * w;
    float dampRim = smoothstep(edgeLo - 0.09, edgeLo + 0.02, p) * flatMask;
    float puddle = smoothstep(edgeLo, edgeHi, p) * flatMask;
    s.albedo *= 1.0 - 0.18 * dampRim * (1.0 - puddle);
    s.albedo *= 1.0 - 0.36 * puddle;
    s.rough = mix(s.rough, min(s.rough, softSheen ? 0.26 : 0.09), dampRim * 0.65);
    s.rough = mix(s.rough, 0.022, puddle);
    vec3 flatN = vec3(0.0, 1.0, 0.0);
    if (puddle > 0.05) {
      float camDist = length(u_camPos.xyz - wp);
      float rippleFade = (1.0 - smoothstep(14.0, 46.0, camDist)) * smoothstep(0.05, 0.45, u_wallTint.w);
      if (rippleFade > 0.01) {
        vec2 rGrad = vec2(0.0);
        for (int rl = 0; rl < 2; rl++) {
          float sc = rl == 0 ? 1.45 : 2.35;
          vec2 pGrid = wp.xz * sc + (rl == 0 ? vec2(0.0) : vec2(13.7, 29.1));
          vec2 cell = floor(pGrid);
          vec2 frac = fract(pGrid) - 0.5;
          float seed = fract(sin(dot(cell, vec2(127.1, 311.7))) * 43758.5453);
          float t = fract(u_time * (rl == 0 ? 0.72 : 0.96) + seed);
          vec2 dropOff = vec2(fract(seed * 19.3) - 0.5, fract(seed * 47.7) - 0.5) * 0.42;
          vec2 dVec = frac - dropOff;
          float dist = length(dVec);
          float ring = sin((dist - t * 0.48) * 38.0) * exp(-dist * 7.5) * (1.0 - t) * smoothstep(0.0, 0.10, t);
          vec2 dir = dist > 1e-4 ? dVec / dist : vec2(0.0);
          rGrad += dir * (ring * (rl == 0 ? 0.105 : 0.075));
        }
        flatN = normalize(vec3(rGrad.x * rippleFade, 1.0, rGrad.y * rippleFade));
      }
    }
    s.N = normalize(mix(s.N, flatN, puddle));
  }
}

// ---- GASLIGHT: lamp haze in front of a pixel (froxel volume at unit 15, cumulative per slice)
layout(binding = 15) uniform sampler3D u_gasHaze;
vec3 gaslightHaze(vec2 uv, float viewDepth) {
  if (u_lightDepth.w < 0.5) return vec3(0.0);
  float vz = u_lightGrid.z * u_lightDepth.w;
  float u = viewDepth >= u_lightDepth.y ? vz : gasSliceCoord(viewDepth) * u_lightDepth.w;
  // Per-pixel jitter (one slice in depth, half a froxel across) hides the slice contours of the coarse volume.
  float j = ign(gl_FragCoord.xy), k = ign(gl_FragCoord.yx + 17.0);
  vec3 sz = vec3(textureSize(u_gasHaze, 0));
  u = max(u + (j - 0.5), 0.0);
  uv += (vec2(j, k) - 0.5) / sz.xy;
  vec3 h = textureLod(u_gasHaze, vec3(uv, (u - 0.5) / vz), 0.0).rgb;
  return h * min(u, 1.0);
}
)";

/** Vertex helper: view depth for cascade selection etc. */
/** Alpha of the direct light target on bare skin: a mark plus the skin's brightness, so that SKIN_SCATTER_FS softens the
 * light on the skin while brows, pores and stubble stay sharp. */
inline const std::string BOUNCE = R"(
layout(binding = 28) uniform sampler2D u_bounceGround;
layout(binding = 29) uniform sampler3D u_bounceSky;
layout(binding = 30) uniform sampler3D u_bounceSuns;
layout(binding = 31) uniform sampler3D u_bounceLampField;
uniform vec4 u_bounceCentre;
uniform float u_bounceLamps;
const float BOUNCE_EXTENT = 256.0, BOUNCE_HEIGHT = 40.0, BOUNCE_LAYERS = 6.0, BOUNCE_SUNS = 10.0;
const float BOUNCE_OFFSET = 1.2, UNKNOWN_HEIGHT = 1000.0;
const vec4 UNTRACED_SKY = vec4(0.0, 0.18, 0.0, 0.72);
const vec3 MASONRY_TINT = vec3(1.10, 0.98, 0.84);
struct Bounce {
  vec4 sky;
  vec3 light;
  float height;
};
float skyShare(vec4 field, vec3 n) { return clamp(field.w + dot(field.xyz, n), 0.0, 1.1); }
Bounce bounceAt(vec3 wp, vec3 n) {
  Bounce b = Bounce(vec4(0.0, 0.0, 0.0, 1.0), vec3(0.0), UNKNOWN_HEIGHT);
  if (u_bounceCentre.w < 0.5) return b;
  b.sky = UNTRACED_SKY;
  vec3 at = wp + n * BOUNCE_OFFSET;
  vec2 far = abs(at.xz - u_bounceCentre.xy);
  float inside = 1.0 - smoothstep(0.38, 0.46, max(far.x, far.y) / BOUNCE_EXTENT);
  if (inside <= 0.0) return b;
  vec2 uv = at.xz / BOUNCE_EXTENT;
  vec2 ground = texture(u_bounceGround, uv).rg;
  if (ground.g < 0.02) return b;
  b.height = mix(UNKNOWN_HEIGHT, max(wp.y - ground.r / ground.g, 0.0), step(0.9, ground.g));
  float layer = clamp(sqrt(clamp((at.y - ground.r / ground.g) / BOUNCE_HEIGHT, 0.0, 1.0)) * BOUNCE_LAYERS, 0.5, BOUNCE_LAYERS - 0.5);
  float traced = inside * ground.g * ground.g;
  vec3 coord = vec3(uv, layer / BOUNCE_LAYERS);
  b.sky = mix(b.sky, texture(u_bounceSky, coord), traced);
  float first = floor(u_bounceCentre.z);
  float stack = BOUNCE_LAYERS * BOUNCE_SUNS;
  vec4 sun = mix(texture(u_bounceSuns, vec3(uv, (first * BOUNCE_LAYERS + layer) / stack)),
                 texture(u_bounceSuns, vec3(uv, (min(first + 1.0, BOUNCE_SUNS - 1.0) * BOUNCE_LAYERS + layer) / stack)), u_bounceCentre.z - first);
  b.light = u_sunColor.rgb * MASONRY_TINT * (max(sun.w + dot(sun.xyz, n), 0.0) * PI * u_sunDir.w * traced);
  b.light += texture(u_bounceLampField, coord).rgb * (PI * u_bounceLamps * traced);
  return b;
}
)";

inline const std::string SKIN_MARK = R"(
const float SKIN_MARK = 2.0;
const float SKIN_MARK_THRESHOLD = 1.5;
const float DARKEST_MARKED_SKIN = 0.01;
float skinMark(vec3 albedo) { return SKIN_MARK + sqrt(clamp(dot(albedo, vec3(0.2126, 0.7152, 0.0722)), DARKEST_MARKED_SKIN, 1.0)); }
float skinBrightness(float mark) { return (mark - SKIN_MARK) * (mark - SKIN_MARK); }
)";

inline const std::string NORMAL_PACK = R"(
vec3 unpackNormal(vec4 n) { return normalize(n.xyz); }
)";

}  // namespace mm::glsl
