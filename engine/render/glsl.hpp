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
  vec4 u_wind;          // dir.xy, strength, gust phase
  vec4 u_seed;          // terrain seed offset xy, sea level, cloud coverage
  mat4 u_shadowMat[4];
  vec4 u_cascadeSplits; // view-depth end of each cascade
  vec4 u_cascadeTexel;  // world size of a shadow texel per cascade
  vec4 u_misc;          // sky scale, night factor, frame index, zNear
  vec4 u_focus;         // player position (xyz) for occluder fading, w unused
};
#define u_seedOffset (u_seed.xy)
#define u_time (u_camPos.w)
const float PI = 3.14159265359;
)";

/** Physically based shading (GGX / Smith / Schlick) + sky image based lighting + cascaded shadows. */
inline const std::string LIGHTING = R"(
layout(binding = 6) uniform sampler2DArrayShadow u_shadowMap;
layout(binding = 7) uniform sampler2D u_skyLut;   // equirect sky radiance with mips

vec2 dirToEquirect(vec3 d) {
  return vec2(atan(d.z, d.x) / (2.0 * PI) + 0.5, asin(clamp(d.y, -1.0, 1.0)) / PI + 0.5);
}
vec3 skyRadiance(vec3 d, float lod) { return textureLod(u_skyLut, dirToEquirect(d), lod).rgb; }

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

float ign(vec2 p) { return fract(52.9829189 * fract(dot(p, vec2(0.06711056, 0.00583715)))); }

float shadowFactor(vec3 wp, vec3 n, float viewDepth) {
  if (viewDepth > u_cascadeSplits.w) return 1.0;
  int c = viewDepth < u_cascadeSplits.x ? 0 : viewDepth < u_cascadeSplits.y ? 1 : viewDepth < u_cascadeSplits.z ? 2 : 3;
  float texel = u_cascadeTexel[c];
  vec3 p = wp + n * texel * 1.6;               // normal offset bias
  vec4 sp = u_shadowMat[c] * vec4(p, 1.0);
  vec2 uv = sp.xy * 0.5 + 0.5;
  float ref = sp.z - 0.0004;
  const vec2 taps[8] = vec2[](vec2(-0.613, 0.617), vec2(0.170, -0.040), vec2(-0.299, -0.792), vec2(0.645, 0.493),
                              vec2(-0.651, -0.118), vec2(0.421, -0.611), vec2(-0.033, 0.982), vec2(0.887, -0.162));
  float ang = ign(gl_FragCoord.xy) * 6.2831853;
  mat2 rot = mat2(cos(ang), sin(ang), -sin(ang), cos(ang));
  vec2 radius = vec2(1.5) / vec2(textureSize(u_shadowMap, 0).xy);
  float s = 0.0;
  for (int i = 0; i < 8; i++) s += texture(u_shadowMap, vec4(uv + rot * taps[i] * radius, float(c), ref));
  s /= 8.0;
  // fade out at the end of the last cascade
  return mix(s, 1.0, smoothstep(u_cascadeSplits.w * 0.85, u_cascadeSplits.w, viewDepth));
}

struct Surface {
  vec3 albedo;   // linear
  float rough;
  float metal;
  float ao;      // material occlusion
  vec3 N;
  vec3 emissive;
  float translucency;
};

// Writes direct (sun) and ambient (sky IBL) light separately: screen-space AO is applied to
// the ambient part later in the resolve pass.
void shade(Surface s, vec3 wp, out vec3 direct, out vec3 ambient) {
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
  prefiltered *= clamp(1.0 + dot(R, vec3(0.0, 1.0, 0.0)), 0.0, 1.0);  // ground occludes low reflections
  vec2 brdf = envBRDF(NoV, s.rough);
  ambient = (diffColor * irradiance + prefiltered * (f0 * brdf.x + brdf.y)) * s.ao;
}
)";

/** Vertex helper: view depth for cascade selection etc. */
inline const std::string NORMAL_PACK = R"(
vec3 unpackNormal(vec4 n) { return normalize(n.xyz); }
)";

}  // namespace mm::glsl
