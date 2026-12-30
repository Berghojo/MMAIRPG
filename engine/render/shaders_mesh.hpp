#pragma once
// Shaders for instanced vegetation (GPU-culled) and dynamic meshes (characters, props).
#include <string>

#include "engine/render/glsl.hpp"
#include "engine/render/glsl_material.hpp"
#include "engine/render/beaten_metal.hpp"
#include "engine/render/living_detail.hpp"
#include "engine/render/surface_frame.hpp"
#include "engine/terrain/heightfield.hpp"

namespace mm::shaders {

inline const std::string MESH_INPUTS = R"(
layout(location = 0) in vec3 a_pos;
layout(location = 1) in vec4 a_normal;
layout(location = 2) in vec2 a_uv;
layout(location = 3) in vec4 a_color;   // wind, ao, r, g (characters: beard density, piece tag)
layout(location = 4) in vec4 a_misc;    // layer, flags, -, -
)";

inline const std::string COTANGENT = R"(
vec3 perturb(vec3 N, vec3 p, vec2 uv, vec3 tn) {
  vec3 dp1 = dFdx(p), dp2 = dFdy(p);
  vec2 duv1 = dFdx(uv), duv2 = dFdy(uv);
  vec3 dp2perp = cross(dp2, N), dp1perp = cross(N, dp1);
  vec3 T = dp2perp * duv1.x + dp1perp * duv2.x;
  vec3 B = dp2perp * duv1.y + dp1perp * duv2.y;
  float invmax = inversesqrt(max(max(dot(T, T), dot(B, B)), 1e-12));
  return normalize(mat3(T * invmax, B * invmax, N) * tn);
}
)";

/** Vegetation vertex shader body; SHADOW variant writes light-space positions only. */
inline std::string vegetationVS(bool shadow) {
    return glsl::HEADER + MESH_INPUTS + R"(
layout(location = 5) in vec4 i_posScale;
layout(location = 6) in vec4 i_rotTypeSeed;
uniform mat4 u_lightViewProj;
out vec3 v_world;
out vec3 v_normal;
out vec2 v_uv;
flat out float v_layer;
flat out int v_flags;
out float v_ao;
flat out float v_seed;
void main() {
  float c = cos(i_rotTypeSeed.x), s = sin(i_rotTypeSeed.x);
  vec3 lp = a_pos * i_posScale.w;
  vec3 p = vec3(c * lp.x + s * lp.z, lp.y, -s * lp.x + c * lp.z) + i_posScale.xyz;
  vec3 n = normalize(a_normal.xyz);
  n = vec3(c * n.x + s * n.z, n.y, -s * n.x + c * n.z);
  int flags = int(a_misc.y + 0.5);
  float w = a_color.x;
  float phase = u_time * 0.9 + i_rotTypeSeed.z * 31.0 + i_posScale.x * 0.02;
  float sway = (sin(phase) * 0.6 + sin(phase * 2.31 + 1.3) * 0.25 + 0.5) * u_wind.z * w;
  p.xz += u_wind.xy * sway * 0.35;
  if ((flags & 2) != 0) p += n * sin(u_time * 7.0 + dot(p, vec3(3.1, 1.7, 2.3))) * 0.025 * w * u_wind.z;
  v_world = p;
  v_normal = n;
  v_uv = a_uv;
  v_layer = a_misc.x;
  v_flags = flags;
  v_ao = a_color.y;
  v_seed = i_rotTypeSeed.z;
)" + (shadow ? "  gl_Position = u_lightViewProj * vec4(p, 1.0);\n}\n" : "  gl_Position = u_viewProj * vec4(p, 1.0);\n}\n");
}

inline const std::string VEGETATION_SHADOW_FS = R"(#version 450 core
layout(binding = 3) uniform sampler2DArray u_vAlbedo;
in vec2 v_uv;
flat in float v_layer;
flat in int v_flags;
void main() {
  if ((v_flags & 1) != 0 && texture(u_vAlbedo, vec3(v_uv, v_layer)).a < 0.5) discard;
}
)";

inline const std::string VEGETATION_FS = glsl::HEADER + Heightfield::glsl() + glsl::LIGHTING + COTANGENT + R"(
layout(binding = 1) uniform sampler2DArray u_tAlbedo;
layout(binding = 2) uniform sampler2DArray u_tNormal;
layout(binding = 3) uniform sampler2DArray u_vAlbedo;
layout(binding = 4) uniform sampler2DArray u_vNormal;
layout(binding = 8) uniform sampler2DArray u_tAux;  // ambient occlusion, height
layout(binding = 9) uniform sampler2DArray u_vAux;
in vec3 v_world;
in vec3 v_normal;
in vec2 v_uv;
flat in float v_layer;
flat in int v_flags;
in float v_ao;
flat in float v_seed;
layout(location = 0) out vec4 o_direct;
layout(location = 1) out vec4 o_ambient;
layout(location = 2) out vec4 o_gbuf;
layout(location = 3) out vec2 o_vel;
float bayer4(vec2 p) {
  ivec2 q = ivec2(p) & 3;
  const float m[16] = float[](0.0, 8.0, 2.0, 10.0, 12.0, 4.0, 14.0, 6.0, 3.0, 11.0, 1.0, 9.0, 15.0, 7.0, 13.0, 5.0);
  return (m[q.y * 4 + q.x] + 0.5) / 16.0;
}
void main() {
  // fade foliage that is very close to the camera or hides the player (dithered, no sorting needed)
  vec3 toF = u_focus.xyz + vec3(0.0, 1.0, 0.0) - u_camPos.xyz;
  float lenF = length(toF);
  vec3 dirF = toF / max(lenF, 1e-3);
  float along = dot(v_world - u_camPos.xyz, dirF);
  float off = length(v_world - u_camPos.xyz - dirF * along);
  float fade = smoothstep(0.6, 2.2, distance(v_world, u_camPos.xyz));
  if (along > 0.0 && along < lenF - 0.6) fade = min(fade, smoothstep(0.7, 1.6, off));
  if (fade < bayer4(gl_FragCoord.xy)) discard;

  vec3 N = normalize(v_normal);
  if (!gl_FrontFacing) N = -N;
  Surface s;
  s.metal = 0.0;
  s.emissive = vec3(0.0);
  s.translucency = 0.0;
  if ((v_flags & 4) != 0) {
    // rocks: world-space triplanar with the terrain rock layer -> they match the cliffs
    vec3 bw = pow(abs(N), vec3(4.0));
    bw /= (bw.x + bw.y + bw.z);
    vec3 p = v_world / 3.0;
    vec4 ax = texture(u_tAlbedo, vec3(p.zy, 2.0)), ay = texture(u_tAlbedo, vec3(p.xz, 2.0)), az = texture(u_tAlbedo, vec3(p.xy, 2.0));
    vec4 nx = texture(u_tNormal, vec3(p.zy, 2.0)), ny = texture(u_tNormal, vec3(p.xz, 2.0)), nz = texture(u_tNormal, vec3(p.xy, 2.0));
    vec4 a = ax * bw.x + ay * bw.y + az * bw.z;
    vec3 tx = vec3(nx.xy * 2.0 - 1.0, 1.0), ty = vec3(ny.xy * 2.0 - 1.0, 1.0), tz = vec3(nz.xy * 2.0 - 1.0, 1.0);
    N = normalize(vec3(0.0, tx.y, tx.x) * bw.x + vec3(ty.x, 0.0, ty.y) * bw.y + vec3(tz.x, tz.y, 0.0) * bw.z + N);
    // moss on top
    float moss = smoothstep(0.55, 0.85, N.y) * smoothstep(-0.2, 0.4, th_noised(v_world.xz * 0.9).x);
    s.albedo = mix(a.rgb, vec3(0.05, 0.075, 0.02), moss * 0.8) * (0.85 + 0.3 * v_seed);
    s.rough = mix(a.a, 0.9, moss);
    s.ao = (texture(u_tAux, vec3(p.zy, 2.0)).x * bw.x + texture(u_tAux, vec3(p.xz, 2.0)).x * bw.y + texture(u_tAux, vec3(p.xy, 2.0)).x * bw.z) * v_ao;
  } else {
    vec4 a = texture(u_vAlbedo, vec3(v_uv, v_layer));
    if ((v_flags & 1) != 0) {
      // sharpen the alpha edge so mip-mapped foliage keeps its coverage at a distance
      float alpha = (a.a - 0.5) / max(fwidth(a.a), 1e-4) + 0.5;
      if (alpha < 0.5) discard;
    }
    vec4 nm = texture(u_vNormal, vec3(v_uv, v_layer));
    vec2 t = nm.xy * 2.0 - 1.0;
    N = perturb(N, v_world, v_uv, vec3(t, sqrt(max(1.0 - dot(t, t), 0.0))));
    s.albedo = a.rgb * (0.8 + 0.4 * v_seed);
    s.rough = (v_flags & 2) != 0 ? 0.78 : 0.85;  // foliage is matte; a glossy card reflects blue sky
    s.ao = texture(u_vAux, vec3(v_uv, v_layer)).x * v_ao;
    s.translucency = (v_flags & 2) != 0 ? 0.82 : 0.0;
  }
  // canopy occlusion (same term as the forest floor): crowns inside a forest see little open sky
  s.ao *= mix(1.0, 0.55, forestDensity(v_world.xz));
  s.N = N;
  vec3 direct, ambient;
  shade(s, v_world, direct, ambient);
  vec3 V = normalize(u_camPos.xyz - v_world);
  if ((v_flags & 2) != 0 && !playtestLighting() && u_sunDir.w > 0.5) {
    float backL = pow(clamp(dot(V, -u_sunDir.xyz), 0.0, 1.0), 3.0) * (0.35 + 0.65 * s.ao);
    direct += s.albedo * vec3(1.18, 1.38, 0.42) * u_sunColor.rgb * (backL * 0.24);
  }
  direct += pointLights(v_world, s.N, V, s.albedo, s.rough, s.metal);  // GASLIGHT
  o_direct = vec4(direct, 1.0);
  o_ambient = vec4(ambient, 1.0);
  o_gbuf = vec4(s.N, max(s.rough, 0.02));
  o_vel = vec2(0.0);
}
)";

/** Dynamic meshes: per-instance model matrix + material, procedural micro-detail per material type. */
inline std::string dynamicVS(bool shadow) {
    return glsl::HEADER + MESH_INPUTS + BENT_GEAR_GLSL + R"(
layout(location = 5) in vec4 i_m0;
layout(location = 6) in vec4 i_m1;
layout(location = 7) in vec4 i_m2;
layout(location = 8) in vec4 i_m3;
layout(location = 9) in vec4 i_albedoRough;
layout(location = 10) in vec4 i_material;   // metal, emissive, type, seed
layout(location = 11) in vec4 i_skin;       // first bone (< 0: rigid), skin detail layer (< 0: none), brow opacity, brow rgb (packed) | pieces 5, 6
layout(location = 12) in uvec4 a_bones;
layout(location = 13) in vec4 a_weights;
layout(location = 14) in vec4 i_lips;       // lipstick rgb (linear), opacity | without a detail layer: piece colours 1-4
layout(location = 15) in vec4 i_surface;
layout(std430, binding = 4) readonly buffer Bones { mat4 u_bones[]; };
layout(std430, binding = 5) readonly buffer PrevBones { mat4 u_prevBones[]; };
uniform mat4 u_lightViewProj;
uniform mat4 u_currUnjitVP;
uniform mat4 u_prevUnjitVP;
uniform int u_hasPrevBones;
out vec3 v_world;
out vec3 v_normal;
out vec3 v_local;
out vec2 v_uv;
flat out vec4 v_albedoRough;
flat out vec4 v_material;
flat out vec4 v_detail;   // layer, brow opacity
flat out vec3 v_browCol;  // linear
flat out vec4 v_lips;
out float v_ao;
out float v_curv;
out float v_beard;
out vec2 v_faceBlend;
out vec3 v_tri;
out vec3 v_triN;
out vec3 v_axisX;
out vec3 v_axisY;
flat out vec4 v_surface;
out vec4 v_currClip;
out vec4 v_prevClip;
flat out float v_hasVel;
const uint PELVIS_BONE = 0u;
const float PELVIS_LEVEL = 0.98, HEM_BELOW = 0.42, FLOWING_LEAST = 0.1;
float hangsFree(vec3 rest) {
  float held = 0.0;
  for (int k = 0; k < 4; k++) held += a_bones[k] == PELVIS_BONE ? a_weights[k] : 0.0;
  float below = clamp((PELVIS_LEVEL - rest.y) / HEM_BELOW, 0.0, 1.0);
  return smoothstep(0.10, 0.45, held) * below * below;
}
vec3 clothDrift(vec3 drift, vec3 at, float time) {
  float wave = sin(dot(at, vec3(5.0, -4.0, 4.3)) - time * 5.2);
  return drift + (length(drift) * 0.22 + 0.006 * u_wind.z) * wave * vec3(u_wind.x, 0.0, u_wind.y);
}
void main() {
  uint brow = uint(i_skin.w);
  vec3 browCol = vec3(brow & 255u, (brow >> 8) & 255u, (brow >> 16) & 255u) / 255.0;
  v_detail = vec4(i_skin.y, i_skin.z, 0.0, 0.0);
  v_browCol = browCol * browCol;
  v_lips = i_lips;
  mat4 m = mat4(i_m0, i_m1, i_m2, i_m3);
  vec3 rest = i_skin.x >= 0.0 ? bentGear(a_pos, int(i_material.z + 0.5) & 63, a_bones, a_weights) : a_pos;
  vec4 prevP = m * vec4(rest, 1.0);
  v_hasVel = 0.0;
  if (i_skin.x >= 0.0) {
    int b = int(i_skin.x + 0.5);
    m = u_bones[b + int(a_bones.x)] * a_weights.x + u_bones[b + int(a_bones.y)] * a_weights.y +
        u_bones[b + int(a_bones.z)] * a_weights.z + u_bones[b + int(a_bones.w)] * a_weights.w;
    if (u_hasPrevBones != 0) {
      mat4 pm = u_prevBones[b + int(a_bones.x)] * a_weights.x + u_prevBones[b + int(a_bones.y)] * a_weights.y +
                u_prevBones[b + int(a_bones.z)] * a_weights.z + u_prevBones[b + int(a_bones.w)] * a_weights.w;
      prevP = pm * vec4(rest, 1.0);
      v_hasVel = 1.0;
    }
  }
  vec4 p = m * vec4(rest, 1.0);
  if (i_skin.x >= 0.0 && fract(i_skin.x) > FLOWING_LEAST) {
    int hem = int(i_skin.x) - 1;
    float free = hangsFree(a_pos);
    p.xyz += clothDrift(u_bones[hem][3].xyz, p.xyz, u_time) * free;
    if (u_hasPrevBones != 0) prevP.xyz += clothDrift(u_prevBones[hem][3].xyz, prevP.xyz, u_time) * free;
  }
  v_world = p.xyz;
  v_normal = normalize(mat3(m) * a_normal.xyz);
  v_local = a_pos;
)" + (shadow ? R"(
  const float HAIR_STRIP_SHADOW_INSET = 0.007;
  if ((int(i_material.z + 0.5) & 63) == 9 && a_color.z > 0.5) p.xyz -= v_normal * HAIR_STRIP_SHADOW_INSET;
)" : "") + R"(
  vec3 axisLen = max(vec3(length(m[0].xyz), length(m[1].xyz), length(m[2].xyz)), vec3(1e-6));
  bool rigid = i_skin.x < 0.0;
  v_tri = rigid ? a_pos * axisLen : a_pos;
  v_triN = rigid ? a_normal.xyz / axisLen : a_normal.xyz;
  v_axisX = m[0].xyz / axisLen.x;
  v_axisY = m[1].xyz / axisLen.y;
  v_surface = i_surface;
  v_uv = a_uv;
  v_albedoRough = i_albedoRough;
  int piece = int(a_color.w * 255.0 + 0.5);
  if (i_surface.w < 0.0 && piece > 0 && piece <= 6) {
    float pc = piece <= 4 ? i_lips[min(piece - 1, 3)] : (piece == 5 ? i_skin.z : i_skin.w);
    if (pc > 0.0) {
      uint c = uint(pc + 0.5) - 1u;
      vec3 col = vec3(c & 255u, (c >> 8) & 255u, (c >> 16) & 255u) / 255.0;
      v_albedoRough.rgb = col * col;
    }
  }
  v_material = i_material;
  v_ao = a_color.y;
  v_curv = a_color.x;
  v_beard = a_color.z;
  v_faceBlend = a_misc.zw / 255.0;
  v_currClip = u_currUnjitVP * p;
  v_prevClip = u_prevUnjitVP * prevP;
)" + (shadow ? "  gl_Position = u_lightViewProj * p;\n}\n" : "  gl_Position = u_viewProj * p;\n}\n");
}

/** The spirit armour (`SPIRIT_MATERIAL`): a body of light, bright along its outline, with energy streaming up through it. */
inline const std::string SPIRIT_FS = glsl::HEADER + Heightfield::glsl() + R"(
in vec3 v_world;
in vec3 v_normal;
in vec3 v_tri;
flat in vec4 v_albedoRough;
flat in vec4 v_material;
layout(binding = 2) uniform sampler2D u_exposure;
layout(location = 0) out vec4 o_color;
void main() {
  vec3 eyeWay = u_camPos.xyz - v_world;
  float outline = 1.0 - clamp(abs(dot(normalize(v_normal), normalize(eyeWay))), 0.0, 1.0);
  float rim = outline * outline * outline;
  vec2 stream = vec2((v_tri.x + v_tri.z) * 4.5, v_tri.y * 3.0 - u_time * 1.2);
  vec2 bend = th_noised(stream * 0.6).xy;
  float current = abs(th_noised(stream + bend * 1.2).x);
  float vein = exp(-current * current * 90.0);
  float cloud = 0.5 + 0.5 * th_noised(stream * 0.45 + 7.0).x;
  float presence = v_material.y * smoothstep(0.8, 3.0, length(eyeWay));
  vec3 tone = v_albedoRough.rgb;
  vec3 deep = tone * tone * tone;
  const float SPIRIT_LIGHT = 1.35;
  float eyeAdapted = texelFetch(u_exposure, ivec2(0), 0).r;
  float steady = SPIRIT_LIGHT / (eyeAdapted > 0.0 ? eyeAdapted : 1.0);
  vec3 light = deep * (0.05 + 0.14 * cloud) + tone * tone * rim * 1.2 + mix(tone, vec3(1.0), 0.25) * (rim * rim * 0.8 + vein * (0.1 + 0.5 * outline));
  float cover = 0.1 + 0.45 * rim;
  o_color = vec4(light * steady * presence, cover * presence);
}
)";

inline const std::string VEILED_FS = glsl::HEADER + R"(
in vec3 v_world;
in vec3 v_normal;
in vec3 v_tri;
flat in vec4 v_albedoRough;
flat in vec4 v_material;
layout(binding = 2) uniform sampler2D u_exposure;
layout(binding = 3) uniform sampler2D u_depth;
layout(location = 0) out vec4 o_color;
void main() {
  const float OWN_BODY = 0.75, FULLY_HIDDEN = 1.1, LIGHT = 0.9;
  const vec3 TONE = vec3(1.0, 0.9, 0.66);
  float inFront = u_misc.w / max(texelFetch(u_depth, ivec2(gl_FragCoord.xy), 0).r, 1e-7);
  float hidden = smoothstep(OWN_BODY, FULLY_HIDDEN, u_misc.w / gl_FragCoord.z - inFront);
  if (hidden <= 0.0) discard;
  vec4 before = u_invViewProj * vec4(gl_FragCoord.xy / vec2(textureSize(u_depth, 0)) * 2.0 - 1.0, texelFetch(u_depth, ivec2(gl_FragCoord.xy), 0).r, 1.0);
  vec3 fromOwnBody = before.xyz / before.w - u_focus.xyz;
  const float OWN_REACH = 1.05, OWN_HEIGHT = 2.3;
  if (length(fromOwnBody.xz) < OWN_REACH && abs(fromOwnBody.y) < OWN_HEIGHT) discard;
  float edge = 1.0 - clamp(abs(dot(normalize(v_normal), normalize(u_camPos.xyz - v_world))), 0.0, 1.0);
  float eyeAdapted = texelFetch(u_exposure, ivec2(0), 0).r;
  float cover = hidden * (0.08 + 0.6 * smoothstep(0.45, 0.9, edge));
  o_color = vec4(TONE * (LIGHT / (eyeAdapted > 0.0 ? eyeAdapted : 1.0)) * cover, cover);
}
)";

inline const std::string DYNAMIC_FS = glsl::HEADER + glsl::SKIN_MARK + Heightfield::glsl() + glsl::LIGHTING + glsl::BOUNCE + glsl::MATERIAL + COTANGENT + SURFACE_FRAME_GLSL + BEATEN_METAL_GLSL + LIVING_DETAIL_GLSL + R"(
uniform float u_figureFill;
const vec3 FIGURE_FILL = vec3(0.50, 0.43, 0.38);
const float SKIN_FILL = 0.35, MOST_FIGURE_BOUNCE = 0.8;
layout(binding = 1) uniform sampler2DArray u_tAlbedo;
layout(binding = 8) uniform sampler2DArray u_tAux;
layout(binding = 5) uniform sampler2DArray u_skinDetail;
layout(binding = 10) uniform sampler2DArray u_skinMuscle;
layout(binding = 11) uniform sampler2DArray u_skinNormal;
layout(binding = 12) uniform sampler2DArray u_cAlbedo;
layout(binding = 13) uniform sampler2DArray u_cNormal;
layout(binding = 14) uniform sampler2DArray u_cAux;
layout(binding = 19) uniform sampler2DArray u_skinUnderwear;
layout(binding = 20) uniform sampler2DArray u_skinUnderwearNormal;
uniform int u_underwearLayers;
layout(binding = 24) uniform sampler2DArray u_facePaint;
layout(binding = 25) uniform sampler2DArray u_faceRelief;
uniform int u_faceReliefLayers;
layout(binding = 26) uniform sampler2DArray u_headPaint;
uniform int u_headPaintLayers;
uniform int u_facePaintLayers;
layout(binding = 21) uniform sampler2DArray u_uAlbedo;
layout(binding = 22) uniform sampler2DArray u_uNormal;
layout(binding = 23) uniform sampler2DArray u_uAux;
uniform int u_uLayers;
uniform float u_uTile[8];
uniform int u_cScanMask;
in vec3 v_world;
in vec3 v_normal;
in vec3 v_local;
in vec2 v_uv;
flat in vec4 v_albedoRough;
flat in vec4 v_material;
flat in vec4 v_detail;
flat in vec3 v_browCol;
flat in vec4 v_lips;
in float v_ao;
in float v_curv;
in float v_beard;
in vec2 v_faceBlend;
in vec3 v_tri;
in vec3 v_triN;
in vec3 v_axisX;
in vec3 v_axisY;
flat in vec4 v_surface;
layout(location = 0) out vec4 o_direct;
layout(location = 1) out vec4 o_ambient;
layout(location = 2) out vec4 o_gbuf;
layout(location = 3) out vec2 o_vel;
in vec4 v_currClip;
in vec4 v_prevClip;
flat in float v_hasVel;

vec3 unpackTangent(vec2 t, float strength) {
  t = (t * 2.0 - 1.0) * strength;
  return vec3(t, sqrt(max(1.0 - dot(t, t), 0.0)));
}

bool isPhotoScan(float characterLayer) { return ((u_cScanMask >> int(characterLayer)) & 1) != 0; }

/**
 * Character relief, triplanar in bind space (the pattern sticks to the animated surface): albedo
 * multiplier, roughness offset, ao and the perturbed world normal. Normals use whiteout blending per
 * projection (mirrored on the negative sides so the relief is never inverted), weights ~ |n|^4.
 */
void surfaceRelief(inout Surface s, inout vec3 N, vec3 nL, float strength) {
  float layer = v_surface.x;
  vec3 p = v_tri * v_surface.y;
  vec3 w = pow(abs(nL), vec3(4.0));
  w /= w.x + w.y + w.z;
  vec3 sg = vec3(nL.x < 0.0 ? -1.0 : 1.0, nL.y < 0.0 ? -1.0 : 1.0, nL.z < 0.0 ? -1.0 : 1.0);
  vec2 uvX = vec2(p.z * sg.x, p.y), uvY = vec2(p.x * sg.y, p.z), uvZ = vec2(-p.x * sg.z, p.y);
  vec4 a = texture(u_cAlbedo, vec3(uvX, layer)) * w.x + texture(u_cAlbedo, vec3(uvY, layer)) * w.y + texture(u_cAlbedo, vec3(uvZ, layer)) * w.z;
  float ao = texture(u_cAux, vec3(uvX, layer)).x * w.x + texture(u_cAux, vec3(uvY, layer)).x * w.y + texture(u_cAux, vec3(uvZ, layer)).x * w.z;
  // Woven cloth (CM_CANVAS = 1, CM_TWILL = 2): once a thread covers only a few px the weave reads as stipple,
  // not texture, so relief and thread colour fade to a soft residue. LOD is measured at the 1024 px bake the thread sizes refer to.
  if ((layer == 1.0 || layer == 2.0) && !isPhotoScan(layer)) {
    vec2 uvMain = w.x > w.y ? (w.x > w.z ? uvX : uvZ) : (w.y > w.z ? uvY : uvZ);
    float lod = textureQueryLod(u_cNormal, uvMain).y + log2(1024.0 / float(textureSize(u_cNormal, 0).x));
    float thread = layer == 1.0 ? 5.0 : 4.4;  // log2 of texels per thread: 1024/32, 1024/48
    float keep = mix(1.0, 0.35, smoothstep(thread - 2.3, thread - 1.0, lod));  // 5 px .. 2 px per thread
    strength *= keep;
    a.rgb = mix(textureLod(u_cAlbedo, vec3(uvMain, layer), 16.0).rgb, a.rgb, keep);  // towards the cloth's mean colour
  }
  vec3 tX = unpackTangent(texture(u_cNormal, vec3(uvX, layer)).xy, strength);
  vec3 tY = unpackTangent(texture(u_cNormal, vec3(uvY, layer)).xy, strength);
  vec3 tZ = unpackTangent(texture(u_cNormal, vec3(uvZ, layer)).xy, strength);
  float microLayer = layer == 10.0 ? 2.0 : layer == 11.0 ? 3.0 : (layer == 5.0 || layer == 6.0) ? 4.0 : -1.0;
  if (microLayer >= 0.0 && isPhotoScan(microLayer)) {
    float ms = layer == 10.0 ? 2.2 : layer == 11.0 ? 1.8 : 2.1;
    float md = layer == 10.0 ? 0.55 : layer == 11.0 ? 0.65 : 0.42;
    vec4 ma = texture(u_cAlbedo, vec3(uvX * ms, microLayer)) * w.x + texture(u_cAlbedo, vec3(uvY * ms, microLayer)) * w.y + texture(u_cAlbedo, vec3(uvZ * ms, microLayer)) * w.z;
    vec3 mX = unpackTangent(texture(u_cNormal, vec3(uvX * ms, microLayer)).xy, md);
    vec3 mY = unpackTangent(texture(u_cNormal, vec3(uvY * ms, microLayer)).xy, md);
    vec3 mZ = unpackTangent(texture(u_cNormal, vec3(uvZ * ms, microLayer)).xy, md);
    tX = normalize(vec3(tX.xy + mX.xy, tX.z));
    tY = normalize(vec3(tY.xy + mY.xy, tY.z));
    tZ = normalize(vec3(tZ.xy + mZ.xy, tZ.z));
    a.rgb *= mix(vec3(1.0), ma.rgb * 2.0, 0.55);
    a.a = clamp(a.a + (ma.a - 0.5) * 0.55, 0.0, 1.0);
  }
  tX.x *= sg.x;
  tY.x *= sg.y;
  tZ.x *= -sg.z;
  tX = vec3(tX.xy + nL.zy, abs(tX.z) * nL.x);
  tY = vec3(tY.xy + nL.xz, abs(tY.z) * nL.y);
  tZ = vec3(tZ.xy + nL.xy, abs(tZ.z) * nL.z);
  vec3 nP = normalize(tX.zyx * w.x + tY.xzy * w.y + tZ.xyz * w.z);
  N = normalize(N + rotationFromAxes(v_axisX, v_axisY) * (nP - nL));
  s.albedo *= a.rgb * 2.0;
  vec3 dNx = dFdx(N), dNy = dFdy(N);
  float r = clamp(s.rough + (a.a - 0.5), 0.05, 1.0);
  float a2 = r * r * r * r + min(0.5 * (dot(dNx, dNx) + dot(dNy, dNy)), 0.18);
  s.rough = sqrt(sqrt(min(a2, 1.0)));
  s.ao *= mix(1.0, ao, 0.8);
}

// ---- CONCEPT: mean curvature of the geometric surface in 1/m from screen derivatives (> 0 convex, < 0 concave).
// Called in uniform control flow (top level of main), the result is used per material type below.
float surfaceCurvature(vec3 Ng) {
  vec3 dpx = dFdx(v_world), dpy = dFdy(v_world);
  vec3 dnx = dFdx(Ng), dny = dFdy(Ng);
  return 0.5 * (dot(dnx, dpx) / max(dot(dpx, dpx), 1e-12) + dot(dny, dpy) / max(dot(dpy, dpy), 1e-12));
}

struct UndercityScan {
  vec4 albedoRough;
  vec3 normal;
  float ao;
  vec3 detail;
  float roughOffset;
};

UndercityScan undercityScan(float layer, vec3 wp, vec3 nW) {
  float tile = u_uTile[int(layer)] > 0.0 ? u_uTile[int(layer)] : 2.0;
  vec3 p = wp / tile;
  vec3 w = pow(abs(nW), vec3(4.0));
  w /= w.x + w.y + w.z;
  vec3 sg = vec3(nW.x < 0.0 ? -1.0 : 1.0, nW.y < 0.0 ? -1.0 : 1.0, nW.z < 0.0 ? -1.0 : 1.0);
  vec3 cX = vec3(p.z * sg.x, p.y, layer), cY = vec3(p.x * sg.y, p.z, layer), cZ = vec3(-p.x * sg.z, p.y, layer);
  UndercityScan u;
  u.albedoRough = texture(u_uAlbedo, cX) * w.x + texture(u_uAlbedo, cY) * w.y + texture(u_uAlbedo, cZ) * w.z;
  u.ao = texture(u_uAux, cX).x * w.x + texture(u_uAux, cY).x * w.y + texture(u_uAux, cZ).x * w.z;
  vec3 tX = unpackTangent(texture(u_uNormal, cX).xy, 1.0);
  vec3 tY = unpackTangent(texture(u_uNormal, cY).xy, 1.0);
  vec3 tZ = unpackTangent(texture(u_uNormal, cZ).xy, 1.0);
  tX.x *= sg.x;
  tY.x *= sg.y;
  tZ.x *= -sg.z;
  tX = vec3(tX.xy + nW.zy, abs(tX.z) * nW.x);
  tY = vec3(tY.xy + nW.xz, abs(tY.z) * nW.y);
  tZ = vec3(tZ.xy + nW.xy, abs(tZ.z) * nW.z);
  u.normal = normalize(tX.zyx * w.x + tY.xzy * w.y + tZ.xyz * w.z);
  vec4 layerMean = textureLod(u_uAlbedo, vec3(0.5, 0.5, layer), 16.0);
  u.detail = u.albedoRough.rgb / max(layerMean.rgb, vec3(0.01));
  u.roughOffset = u.albedoRough.a - layerMean.a;
  return u;
}

vec3 paletteWithScanDetail(vec3 palette, UndercityScan u, float scanHueShare) {
  float brightness = dot(u.detail, vec3(0.2126, 0.7152, 0.0722));
  return palette * clamp(mix(vec3(brightness), u.detail, scanHueShare), 0.0, 2.5);
}

const float SCAN_BRICK = 0.0, SCAN_FLOOR = 1.0, SCAN_IRON = 2.0, SCAN_RUST = 3.0, SCAN_BRASS = 4.0, SCAN_GRATE = 5.0, SCAN_CONCRETE = 6.0;

float masonryScanLayer(vec3 N) { return N.y > 0.7 ? SCAN_FLOOR : N.y < -0.6 ? SCAN_CONCRETE : SCAN_BRICK; }

void shadeScannedMasonry(inout Surface s, inout vec3 N, vec3 wp, float grime) {
  float layer = masonryScanLayer(N);
  UndercityScan u = undercityScan(layer, wp, N);
  s.ao *= u.ao;
  if (layer == SCAN_FLOOR) {
    float puddle = smoothstep(0.55, 0.75, 0.5 + 0.5 * th_noised(wp.xz * 0.21).x);
    s.albedo = u.albedoRough.rgb * vec3(0.62, 0.6, 0.56) * (0.7 + 0.3 * grime) * mix(1.0, 0.55, puddle);
    s.rough = mix(u.albedoRough.a, 0.12, puddle);
    N = normalize(mix(u.normal, N, puddle));
  } else if (layer == SCAN_CONCRETE) {
    s.albedo = u.albedoRough.rgb * 0.6;
    s.rough = u.albedoRough.a;
    N = u.normal;
  } else {
    s.albedo = paletteWithScanDetail(v_albedoRough.rgb, u, 0.35);
    s.rough = clamp(0.88 + u.roughOffset, 0.3, 1.0);
    N = u.normal;
  }
}

float metalScanLayer(float batchSeed) {
  if (batchSeed > 199.0) return SCAN_GRATE;
  if (batchSeed < 2.5) return SCAN_IRON;
  if (batchSeed > 3.5 && batchSeed < 5.5) return SCAN_BRASS;
  return SCAN_RUST;
}

void shadeScannedMetal(inout Surface s, inout vec3 N, vec3 wp, float batchSeed) {
  float layer = metalScanLayer(batchSeed);
  UndercityScan u = undercityScan(layer, wp, N);
  float scanHueShare = layer == SCAN_RUST ? 0.6 : layer == SCAN_BRASS ? 0.5 : 0.3;
  s.albedo = paletteWithScanDetail(v_albedoRough.rgb, u, scanHueShare);
  s.rough = clamp(v_albedoRough.a + u.roughOffset, 0.05, 1.0);
  bool corrodes = layer == SCAN_IRON || layer == SCAN_RUST;
  float corrosion = corrodes ? smoothstep(0.55, 0.85, u.albedoRough.a) : 0.0;
  s.metal = mix(v_material.x, 0.1, corrosion);
  s.ao *= u.ao;
  N = u.normal;
}
)" + R"(
void conceptWear(inout Surface s, int type, float curv, vec3 N) {
  float n = 0.5 + 0.5 * th_noised(v_tri.xy * 9.0 + v_tri.z * 7.0 + abs(v_material.w) * 3.1).x;
  float fine = 0.5 + 0.5 * th_noised(v_tri.xy * 34.0 + v_tri.z * 29.0).x;
  float geomEdge = smoothstep(0.34, 0.80, v_curv);
  float screenEdge = smoothstep(3.2, 16.0, curv);
  float edge = clamp(max(screenEdge, geomEdge * 0.90), 0.0, 1.0) * smoothstep(0.16, 0.56, n * 0.65 + fine * 0.35);
  float cavity = clamp(smoothstep(-2.4, -14.0, curv) + (1.0 - v_ao) * 1.65, 0.0, 1.0);
  if (type == 2) {
    const vec3 LW = vec3(0.2126, 0.7152, 0.0722);
    float lm = dot(s.albedo, LW);
    if (s.metal > 0.5 && lm < 0.085) s.albedo = mix(vec3(0.085, 0.075, 0.062), s.albedo * (0.085 / max(lm, 1e-3)), lm / 0.085);
    vec3 burnished = min(s.albedo * 2.15 + vec3(0.14, 0.105, 0.052), vec3(0.76));
    s.albedo = mix(s.albedo, burnished, edge);
    s.rough = mix(s.rough, max(s.rough * 0.36, 0.12), edge);
    s.metal = mix(s.metal, 1.0, edge * 0.65);
    s.albedo *= mix(vec3(1.0), vec3(0.20, 0.17, 0.14), cavity);
    s.rough = mix(s.rough, 0.90, cavity * 0.80);
    s.metal = mix(s.metal, 0.18, cavity * 0.82);
  } else {
    vec3 edgeTint = type == 3 ? (s.albedo * vec3(1.54, 1.32, 1.12) + vec3(0.026, 0.015, 0.008)) : (s.albedo * 1.38 + vec3(0.024, 0.019, 0.014));
    s.albedo = mix(s.albedo, edgeTint, edge * 0.76);
    s.rough = type == 3 ? clamp(s.rough - 0.08 * edge + 0.18 * cavity, 0.24, 0.94) : min(s.rough + 0.08 * edge, 1.0);
    s.albedo *= mix(1.0, 0.42, cavity);
    vec3 viewDir = normalize(u_camPos.xyz - v_world);
    float sheen = pow(1.0 - clamp(dot(N, viewDir), 0.0, 1.0), type == 3 ? 3.0 : 2.5) * (1.0 - s.metal);
    vec3 sheenCol = type == 3 ? vec3(0.078, 0.055, 0.038) : s.albedo * 0.28 + vec3(0.024, 0.020, 0.016);
    s.albedo += sheenCol * sheen * s.ao;
  }
}
vec3 conceptLight(Surface s, vec3 wp) {
  if (playtestLighting()) return vec3(0.0);
  vec3 V = normalize(u_camPos.xyz - wp);
  float nv = clamp(dot(s.N, V), 0.0, 1.0);
  float env = dot(skyRadiance(vec3(0.0, 1.0, 0.0), 3.0), vec3(0.2126, 0.7152, 0.0722)) * u_misc.x * u_fog.w;
  if (v_material.w < 0.0) env *= 0.42;
  vec3 warm = vec3(1.16, 0.84, 0.50) * env;
  float rim = pow(1.0 - nv, 2.4) * (0.58 + 0.42 * s.ao);
  vec3 tint = mix(vec3(0.66), s.albedo * max(1.95, 0.68 / max(dot(s.albedo, vec3(0.2126, 0.7152, 0.0722)), 1e-3)), s.metal);
  vec3 metalFill = s.albedo * s.metal * (0.42 + 0.38 * clamp(s.N.y, 0.0, 1.0)) * (1.0 - s.rough * 0.45);
  return warm * (tint * rim + metalFill) * s.ao;
}

vec3 studioFillLight(Surface s, vec3 wp, int type) {
  bool isSkin = (type == 4);
  bool isHair = (type == 9);
  vec3 V = normalize(u_camPos.xyz - wp);
  vec3 camRight = vec3(u_view[0][0], u_view[1][0], u_view[2][0]);
  vec3 camUp = vec3(u_view[0][1], u_view[1][1], u_view[2][1]);
  vec3 keyDir = normalize(V * 0.48 + camUp * 0.58 + camRight * 0.66);
  vec3 fillDir = normalize(V * 0.60 + camUp * 0.24 - camRight * 0.76);
  vec3 rimDir = normalize(-V * 0.38 + camUp * 0.60 - camRight * 0.70);
  float NoV = max(dot(s.N, V), 1e-4);
  vec3 f0 = mix(vec3(0.04), s.albedo, s.metal);
  vec3 diffColor = s.albedo * (1.0 - s.metal);
  float a = max(s.rough * s.rough, isHair ? 0.22 : 0.04);
  float wrapK = clamp((dot(s.N, keyDir) + (isSkin ? 0.36 : 0.34)) / (isSkin ? 1.36 : 1.34), 0.0, 1.0);
  vec3 keyTint = isSkin ? vec3(1.26, 1.12, 1.01) : isHair ? vec3(1.14, 1.04, 0.94) : vec3(1.48, 1.26, 0.98);
  vec3 keyDiff = diffColor * keyTint * (wrapK * (isSkin ? 0.58 : isHair ? 0.52 : 0.50));
  vec3 Hk = normalize(V + keyDir);
  float NoLk = max(dot(s.N, keyDir), 0.0);
  float keySpecScale = isSkin ? 0.14 : isHair ? 0.05 : mix(0.32, 1.35, s.metal);
  vec3 keySpecCol = isHair ? (s.albedo * 2.4 + vec3(0.06, 0.045, 0.035)) : keyTint;
  vec3 keySpec = min(D_GGX(max(dot(s.N, Hk), 0.0), a) * V_SmithGGX(NoV, NoLk, a) * F_Schlick(f0, max(dot(V, Hk), 0.0)) * NoLk * keySpecCol * keySpecScale, vec3(1.35));
  if (isHair) {
    vec3 hairT = normalize(cross(s.N, abs(s.N.y) < 0.95 ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0)));
    hairT = normalize(cross(hairT, s.N));
    vec3 t1 = normalize(hairT + s.N * 0.08);
    vec3 t2 = normalize(hairT - s.N * 0.14);
    float sin1 = sqrt(max(1.0 - dot(t1, Hk) * dot(t1, Hk), 0.0));
    float sin2 = sqrt(max(1.0 - dot(t2, Hk) * dot(t2, Hk), 0.0));
    float k1 = pow(sin1, 96.0);
    float k2 = pow(sin2, 28.0);
    keySpec += (vec3(0.95, 0.90, 0.84) * (k1 * 0.22) + (s.albedo * 1.9 + vec3(0.06, 0.04, 0.03)) * (k2 * 0.28)) * wrapK;
  }
  float wrapF = clamp((dot(s.N, fillDir) + 0.54) / 1.54, 0.0, 1.0);
  vec3 fillTint = isSkin ? vec3(0.74, 0.76, 0.84) : isHair ? vec3(0.68, 0.70, 0.78) : vec3(0.56, 0.68, 0.86);
  vec3 fillDiff = diffColor * fillTint * (wrapF * (isSkin ? 0.21 : 0.24));
  vec3 Hf = normalize(V + fillDir);
  float NoLf = max(dot(s.N, fillDir), 0.0);
  float af = max(a, isHair ? 0.28 : 0.08);
  float fillSpecScale = isSkin ? 0.06 : isHair ? 0.025 : mix(0.14, 0.72, s.metal);
  vec3 fillSpecCol = isHair ? (s.albedo * 2.0 + vec3(0.05, 0.04, 0.035)) : vec3(0.64, 0.76, 0.94);
  vec3 fillSpec = min(D_GGX(max(dot(s.N, Hf), 0.0), af) * V_SmithGGX(NoV, NoLf, af) * F_Schlick(f0, max(dot(V, Hf), 0.0)) * NoLf * fillSpecCol * fillSpecScale, vec3(0.75));
  vec3 R = reflect(-V, s.N);
  float strip = smoothstep(0.12, 0.64, R.y) + 0.72 * smoothstep(0.54, 0.92, dot(R, normalize(keyDir + camUp * 0.38)));
  float counterStrip = 0.42 * smoothstep(0.42, 0.88, dot(R, normalize(fillDir + camUp * 0.25)));
  vec3 warmBand = mix(vec3(0.10, 0.10, 0.12), vec3(1.06, 0.92, 0.72), clamp(strip * 0.68 + clamp(R.y * 0.5 + 0.5, 0.0, 1.0) * 0.32, 0.0, 1.0));
  vec3 studioEnv = warmBand + vec3(0.44, 0.56, 0.72) * counterStrip;
  vec3 metalEnv = studioEnv * f0 * s.metal * (1.0 - s.rough * 0.44) * 1.24;
  float fres = pow(1.0 - clamp(dot(s.N, V), 0.0, 1.0), isHair ? 3.2 : 2.3);
  float rimMask = clamp(dot(s.N, rimDir) * 0.55 + 0.54, 0.0, 1.0);
  vec3 rimTint = isSkin ? vec3(1.12, 0.94, 0.80) : isHair ? (s.albedo * 2.8 + vec3(0.10, 0.075, 0.06)) : mix(vec3(1.24, 0.96, 0.62), max(s.albedo, vec3(0.28, 0.22, 0.15)) * 1.98, s.metal);
  float rimAmt = isSkin ? 0.24 : isHair ? 0.16 : mix(0.44, 0.92, s.metal);
  vec3 rimLight = rimTint * (fres * rimMask * rimAmt);
  vec3 skinSss = vec3(0.0);
  if (isSkin) {
    float ndlK = dot(s.N, keyDir);
    float band = exp(-ndlK * ndlK * 4.2) * smoothstep(-0.54, 0.34, ndlK);
    skinSss = s.albedo * vec3(0.98, 0.54, 0.34) * (band * 0.14 * (1.0 - s.metal));
  }
  return (keyDiff + keySpec + fillDiff + fillSpec + metalEnv + rimLight + skinSss) * (0.48 + 0.52 * s.ao);
}

vec3 characterFillLight(Surface s, vec3 wp, int type) {
  if (playtestLighting()) return vec3(0.0);
  if (u_weather.w >= 0.5) return studioFillLight(s, wp, type);
  bool isSkin = (type == 4);
  bool isHair = (type == 9);
  vec3 V = normalize(u_camPos.xyz - wp);
  vec3 camRight = vec3(u_view[0][0], u_view[1][0], u_view[2][0]);
  vec3 camUp = vec3(u_view[0][1], u_view[1][1], u_view[2][1]);
  vec3 fillDir = normalize(V * 0.70 + camUp * 0.52 - camRight * 0.48);
  vec3 coolDir = normalize(V * 0.45 + camUp * 0.24 + camRight * 0.86);
  vec3 rimDir = normalize(-V * 0.35 + camUp * 0.65 + camRight * 0.67);
  float skyLum = dot(skyRadiance(vec3(0.0, 1.0, 0.0), 4.0), vec3(0.2126, 0.7152, 0.0722)) * u_fog.w;
  float sunLum = dot(u_sunColor.rgb, vec3(0.2126, 0.7152, 0.0722)) * 0.14;
  float strength = v_material.w < 0.0 ? 0.42 : clamp(skyLum * 0.48 + sunLum * 0.65, 0.38, 0.96);
  float wrapNdl = clamp((dot(s.N, fillDir) + 0.44) / 1.44, 0.0, 1.0);
  float wrapCool = clamp((dot(s.N, coolDir) + 0.48) / 1.48, 0.0, 1.0);
  float sunHit = u_sunDir.w > 0.5 ? max(dot(s.N, u_sunDir.xyz), 0.0) : 0.0;
  float sunAtten = mix(1.0, 0.42, smoothstep(0.05, 0.65, sunHit));
  vec3 diffColor = s.albedo * (1.0 - s.metal);
  vec3 warmFill = isSkin ? vec3(1.10, 1.00, 0.94) : isHair ? vec3(1.06, 0.98, 0.90) : vec3(1.22, 1.02, 0.82);
  vec3 fillDiff = diffColor * (warmFill * (wrapNdl * (isSkin ? 0.36 : 0.40)) + vec3(0.58, 0.70, 0.88) * (wrapCool * 0.18)) * sunAtten;
  vec3 H = normalize(V + fillDir);
  float NoV = max(dot(s.N, V), 1e-4);
  float NoL = max(dot(s.N, fillDir), 0.0);
  float NoH = max(dot(s.N, H), 0.0);
  float VoH = max(dot(V, H), 0.0);
  float a = max(s.rough * s.rough, isHair ? 0.22 : 0.05);
  vec3 f0 = mix(vec3(0.04), s.albedo, s.metal);
  vec3 F = F_Schlick(f0, VoH);
  float metalBoost = isSkin ? 0.10 : isHair ? 0.04 : mix(0.28, 0.96, s.metal);
  vec3 specTint = isSkin ? vec3(1.0, 0.97, 0.94) : isHair ? (s.albedo * 2.2 + vec3(0.05, 0.04, 0.03)) : vec3(1.28, 1.02, 0.70);
  vec3 fillSpec = min(D_GGX(NoH, a) * V_SmithGGX(NoV, NoL, a) * F * NoL * specTint * metalBoost, vec3(1.05));
  if (isHair) {
    vec3 hairT = normalize(cross(s.N, abs(s.N.y) < 0.95 ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0)));
    hairT = normalize(cross(hairT, s.N));
    vec3 t1 = normalize(hairT + s.N * 0.08);
    vec3 t2 = normalize(hairT - s.N * 0.14);
    float sin1 = sqrt(max(1.0 - dot(t1, H) * dot(t1, H), 0.0));
    float sin2 = sqrt(max(1.0 - dot(t2, H) * dot(t2, H), 0.0));
    fillSpec += (vec3(0.95, 0.90, 0.84) * (pow(sin1, 84.0) * 0.18) + (s.albedo * 1.8 + vec3(0.05, 0.035, 0.025)) * (pow(sin2, 26.0) * 0.24)) * wrapNdl;
  }
  vec3 R = reflect(-V, s.N);
  float envBand = clamp(R.y * 0.5 + 0.5, 0.0, 1.0);
  vec3 warmEnv = mix(vec3(0.14, 0.12, 0.10), vec3(0.86, 0.68, 0.46), envBand * envBand * 0.6 + envBand * 0.4);
  vec3 metalEnv = warmEnv * f0 * s.metal * (1.0 - s.rough * 0.42) * 0.78;
  float fres = pow(1.0 - clamp(dot(s.N, V), 0.0, 1.0), isHair ? 3.2 : 2.3);
  float rimSide = clamp(dot(s.N, rimDir) * 0.58 + 0.48, 0.0, 1.0);
  vec3 rimTint = isSkin ? vec3(1.0, 0.92, 0.84) : isHair ? (s.albedo * 2.6 + vec3(0.09, 0.07, 0.05)) : mix(vec3(1.18, 0.92, 0.58), max(s.albedo, vec3(0.28, 0.22, 0.15)) * 1.85, s.metal);
  float rimAmt = isSkin ? 0.16 : isHair ? 0.12 : mix(0.28, 0.62, s.metal);
  vec3 rimLight = rimTint * (fres * rimSide * rimAmt);
  vec3 skinSss = vec3(0.0);
  if (isSkin) {
    float ndlS = dot(s.N, fillDir);
    float band = exp(-ndlS * ndlS * 4.5) * smoothstep(-0.50, 0.30, ndlS);
    skinSss = s.albedo * vec3(0.96, 0.52, 0.32) * (band * 0.11 * (1.0 - s.metal));
  }
  float hemiLift = 0.84 + 0.20 * clamp(s.N.y * 0.5 + 0.5, 0.0, 1.0);
  return (fillDiff + fillSpec + metalEnv + rimLight + skinSss) * strength * hemiLift * (0.46 + 0.54 * s.ao);
}
)" + R"(
const vec2 FACE_PAINT_ORIGIN = vec2(0.72, 0.343);
const float FACE_PAINT_SPAN = 0.28;

const float FACE_RELIEF_STRENGTH = 1.7;
const float FACE_RELIEF_BORDER = 0.06;
const float PHOTO_RELIEF_ON_FACE = 0.30;

vec2 pointOnFace() { return ((v_uv - FACE_PAINT_ORIGIN) / FACE_PAINT_SPAN).yx; }

bool insideFace(vec2 onFace) { return all(greaterThanEqual(onFace, vec2(0.0))) && all(lessThanEqual(onFace, vec2(1.0))); }

/** The hand-laid pores and lines replace most of the photographed relief, fading out at the edge of the face canvas. */
vec3 faceRelief(vec3 photoRelief) {
  vec2 onFace = pointOnFace();
  vec2 relief = texture(u_faceRelief, vec3(onFace, v_detail.x)).xy;
  if (int(v_detail.x) >= u_faceReliefLayers || !insideFace(onFace)) return photoRelief;
  vec2 toBorder = min(onFace, 1.0 - onFace) / FACE_RELIEF_BORDER;
  float share = clamp(min(toBorder.x, toBorder.y), 0.0, 1.0);
  vec3 laid = unpackTangent(relief, FACE_RELIEF_STRENGTH);
  return vec3(mix(photoRelief.xy, photoRelief.xy * PHOTO_RELIEF_ON_FACE + laid.xy, share), photoRelief.z);
}

const float PAINTED_BROW_MIP = 4.2;
const vec2 PAINTED_BROW_END = vec2(0.176, 0.190);
float paintedBrow(vec2 onFace) {
  float solid = smoothstep(0.12, 0.26, textureLod(u_facePaint, vec3(onFace, v_detail.x), PAINTED_BROW_MIP).a);
  return solid * (1.0 - smoothstep(PAINTED_BROW_END.x, PAINTED_BROW_END.y, abs(onFace.x - 0.5)));
}
void paintFace(inout vec3 albedo, inout float browCoverage, bool painted) {
  vec2 onFace = pointOnFace();
  vec4 paint = texture(u_facePaint, vec3(onFace, v_detail.x));
  if (int(v_detail.x) >= u_facePaintLayers || !insideFace(onFace)) return;
  albedo *= paint.rgb * 2.0;
  browCoverage = painted ? paintedBrow(onFace) : paint.a;
}

const float CARVED_HEAD_UV = 1.5;
const float PAINTED_FIGURE_DEPTH = 0.66;
const float PAINTED_GEAR_DEPTH = 0.80;
const float PAINTED_GEAR_RIM = 0.25;
const float CARVED_MOUTH_AO = 0.1;
const vec3 CARVED_STUBBLE = vec3(0.56, 0.52, 0.54);
const vec3 MOUTH_DARK = vec3(0.045, 0.012, 0.012);
const float BROW_COLOUR_SHARE = 1.9;
const float FAIR_BROW_DARKENING = 5.0;
bool carvedHead(int type) { return (type == 4 || type == 11) && v_uv.x > CARVED_HEAD_UV; }
/** A carved head brings its own painting: v_uv.x = 2 + 2 * layer + 0..1 across the front view. */
const float MIDDLE_OF_FACE = 0.004;
const float NOSE_ON_CANVAS = 0.61, LIPS_ON_CANVAS = 0.65;
void paintCarvedHead(inout Surface s, int type, inout float lips) {
  float layer = floor((v_uv.x - 2.0) * 0.5 + 0.001);
  if (int(layer) >= u_headPaintLayers) return;
  vec4 paint = texture(u_headPaint, vec3(max(v_uv.x - 2.0 - 2.0 * layer, MIDDLE_OF_FACE), v_uv.y, layer));
  s.albedo *= paint.rgb * 2.0;
  if (type != 4) return;
  lips = lipShare(paint.rgb) * smoothstep(NOSE_ON_CANVAS, LIPS_ON_CANVAS, v_uv.y);
  creaseLips(s, lips, v_tri);
  s.albedo = mix(s.albedo, v_browCol * BROW_COLOUR_SHARE / (1.0 + FAIR_BROW_DARKENING * v_browCol.g), browHairs(paint.a, v_tri));
}
const float CARVED_EDGE_LIGHT = 0.34;
const float CARVED_CREASE = 0.60;
const float CARVED_SKIN_EDGE_LIGHT = 0.0;
const vec3 CARVED_UNDERSIDE = vec3(0.72, 0.59, 0.54);
vec3 carvedPlanes(vec3 normal) { return mix(CARVED_UNDERSIDE, vec3(1.0), smoothstep(-0.95, -0.35, normal.y)); }
void shadeCarving(inout Surface s, float edgeLight) {
  float edge = smoothstep(0.10, 0.80, v_curv);
  float crease = clamp((1.0 - v_ao) * 1.5, 0.0, 1.0);
  s.albedo = mix(s.albedo, min(s.albedo * 1.7 + vec3(0.012, 0.010, 0.008), vec3(0.92)), edge * edgeLight);
  s.albedo *= mix(vec3(1.0), vec3(0.46, 0.36, 0.36), crease * CARVED_CREASE);
}

const float IRIS_SATURATION = 1.0;
const float IRIS_BRIGHTNESS = 0.58, IRIS_EDGE = 0.555;
const float STUBBLE_CELLS_PER_UV = 2300.0;
const float MOUTH_INTERIOR_SHADE = 0.05;
const float MOUTH_INTERIOR_OCCLUSION = 0.17;
const float STUBBLE_COVERAGE = 0.6;
const float GROWN_BEARD_COVERAGE = 0.92;
const float UNDERWEAR_EDGE_RANGE = 0.012;
const float UNDERWEAR_PIPING_WIDTH = 0.0016;
const float UNDERWEAR_PIPING_ALBEDO = 0.13;
const float UNDERWEAR_PIPING_ROUGHNESS = 0.48;
const float UNDERWEAR_CONTACT_SHADOW = 0.35;
const float UNDERWEAR_CONTACT_REACH = 0.14;
const float UNDERWEAR_SHEEN = 0.04;
const float UNDERWEAR_FABRIC_SHADE_SCALE = 4.0;
const float UNDERWEAR_METAL_SHADE = 0.6;
const float UNDERWEAR_METAL_ROUGHNESS = 0.3;
const float UNDERWEAR_FALLBACK_SHADE = 0.248;
const vec3 UNDERWEAR_FABRIC_TINT = vec3(1.0, 0.95, 0.9);
const vec3 UNDERWEAR_METAL_TINT = vec3(0.95, 0.72, 0.42);

vec2 underwearMasks(bool baked) {
  if (baked) return texture(u_skinUnderwear, vec3(v_uv, v_detail.x)).rg;
  vec2 mask = texture(u_skinDetail, vec3(v_uv, float(textureSize(u_skinDetail, 0).z - 1))).gb;
  float edge = v_detail.x < 0.5 ? max(smoothstep(0.7, 0.9, mask.x), smoothstep(0.4, 0.6, mask.y)) : smoothstep(0.2, 0.4, mask.x);
  return vec2(edge, UNDERWEAR_FALLBACK_SHADE);
}

float underwearPiping(float edgeField, float metal) {
  float inset = (edgeField - 0.5) * 2.0 * UNDERWEAR_EDGE_RANGE;
  float footprint = max(fwidth(inset), 1e-5);
  float resolved = 1.0 - smoothstep(0.6, 1.4, footprint / UNDERWEAR_PIPING_WIDTH);
  return (1.0 - smoothstep(UNDERWEAR_PIPING_WIDTH - footprint, UNDERWEAR_PIPING_WIDTH + footprint, inset)) * resolved * (1.0 - metal);
}

const float UNDERWEAR_TOP_FROM = 1.08;

bool underwearHidden() {
  bool top = mod(floor(v_surface.w / 512.0), 2.0) >= 0.5, shorts = v_surface.w >= 1024.0;
  return v_tri.y > UNDERWEAR_TOP_FROM ? top : shorts;
}

float paintUnderwear(inout Surface s, inout vec3 N, inout vec3 skinNormal) {
  bool baked = float(u_underwearLayers) > v_detail.x;
  vec2 masks = underwearMasks(baked);
  float edgeWidth = max(fwidth(masks.x), 0.002);
  float cover = smoothstep(0.5 - edgeWidth, 0.5 + edgeWidth, masks.x);
  s.ao *= 1.0 - UNDERWEAR_CONTACT_SHADOW * (1.0 - cover) * smoothstep(0.5 - UNDERWEAR_CONTACT_REACH, 0.5, masks.x);
  if (cover <= 0.0) return 0.0;
  float metal = smoothstep(UNDERWEAR_METAL_SHADE - 0.08, UNDERWEAR_METAL_SHADE, masks.y);
  float fabricAlbedo = masks.y / UNDERWEAR_FABRIC_SHADE_SCALE;
  float metalAlbedo = clamp((masks.y - UNDERWEAR_METAL_SHADE) / (1.0 - UNDERWEAR_METAL_SHADE), 0.0, 1.0);
  float albedo = mix(fabricAlbedo, metalAlbedo, metal);
  float rough = mix(mix(0.72, 0.58, smoothstep(0.03, 0.1, fabricAlbedo)), UNDERWEAR_METAL_ROUGHNESS, metal);
  vec3 fabricNormal = skinNormal;
  if (baked) {
    float piping = underwearPiping(masks.x, metal);
    albedo = mix(albedo, UNDERWEAR_PIPING_ALBEDO, piping);
    rough = mix(rough, UNDERWEAR_PIPING_ROUGHNESS, piping);
    vec3 smoothNormal = normalize(mix(normalize(v_normal) * (gl_FrontFacing ? 1.0 : -1.0), skinNormal, 0.5));
    fabricNormal = perturb(smoothNormal, v_world, v_uv, unpackTangent(texture(u_skinUnderwearNormal, vec3(v_uv, v_detail.x)).xy, 1.0));
  }
  float grazing = 1.0 - clamp(dot(fabricNormal, normalize(u_camPos.xyz - v_world)), 0.0, 1.0);
  vec3 fabric = albedo * mix(UNDERWEAR_FABRIC_TINT, UNDERWEAR_METAL_TINT, metal) + UNDERWEAR_SHEEN * (1.0 - metal) * grazing * grazing * grazing;
  s.albedo = mix(s.albedo, fabric, cover);
  s.rough = mix(s.rough, rough, cover);
  s.metal = mix(s.metal, metal, cover);
  s.translucency *= 1.0 - cover;
  N = normalize(mix(N, fabricNormal, cover));
  skinNormal = normalize(mix(skinNormal, fabricNormal, cover));
  return cover;
}

void shadeBody(Surface s, vec3 skinNormal, float underwear, vec3 wp, out vec3 direct, out vec3 ambient) {
  if (playtestLighting()) {
    direct = s.emissive;
    ambient = playtestAmbient(s.albedo, s.N);
    return;
  }
  if (underwear >= 1.0) {
    shade(s, wp, direct, ambient);
    return;
  }
  shadeSkin(s, skinNormal, wp, direct, ambient);
  if (underwear <= 0.0) return;
  vec3 garmentDirect, garmentAmbient;
  shade(s, wp, garmentDirect, garmentAmbient);
  direct = mix(direct, garmentDirect, underwear);
  ambient = mix(ambient, garmentAmbient, underwear);
}

const float STRANDS_PER_STRIP = 16.0;
const float FEWEST_STRANDS = 2.0;
const float PIXELS_PER_STRAND = 1.7;
const float STRAND_ROUNDNESS = 0.50;
const float STRAND_ROOT_OCCLUSION = 0.80;

struct HairStrand {
  bool covered;
  float across;
  float tone;
};

vec2 strandHash(float strip, float strand) {
  return fract(sin(vec2(dot(vec2(strip, strand), vec2(127.1, 311.7)), dot(vec2(strip, strand), vec2(269.5, 183.3)))) * 43758.5453);
}

float strandsResolvedAt(float pixel) {
  float halvings = max(ceil(log2(STRANDS_PER_STRIP * PIXELS_PER_STRAND * pixel)), 0.0);
  return max(STRANDS_PER_STRIP * exp2(-halvings), FEWEST_STRANDS);
}

const float LOCK_TAPER_START = 0.45;
HairStrand chunkyLock(vec2 uv) {
  float t = clamp(uv.y, 0.0, 1.0);
  float across = 2.0 * fract(uv.x) - 1.0;
  float halfWidth = 1.0 - 0.9 * pow(smoothstep(LOCK_TAPER_START, 1.0, t), 1.5);
  vec2 h = strandHash(floor(uv.x), 3.0);
  return HairStrand(abs(across) <= halfWidth, 0.0, 0.82 + 0.36 * h.x);
}

/** One hair strip: v_uv.x = strip number + 0..1 across, v_uv.y = 0 root .. 1 tip. Single strands with their own root and
 * length, drawn together towards the tip; farther away fewer and broader ones, so a strand always spans some pixels. */
HairStrand strandAt(vec2 uv, float pixel) {
  float strip = floor(uv.x), t = clamp(uv.y, 0.0, 1.0);
  float gather = 1.0 - 0.36 * t * t;
  float x = (fract(uv.x) - 0.5) / gather + 0.5;
  float count = strandsResolvedAt(pixel);
  HairStrand nearest = HairStrand(false, 0.0, 1.0);
  float best = 0.0;
  float cell = floor(x * count);
  for (int k = -1; k <= 1; ++k) {
    float strand = cell + float(k);
    if (strand < 0.0 || strand >= count) continue;
    vec2 h = strandHash(strip, strand + count);
    vec2 g = strandHash(strand + 17.0, strip);
    float middle = 1.0 - abs(2.0 * (strand + 0.5) / count - 1.0);
    float root = 0.035 * h.x;
    float tip = 0.58 + 0.20 * sqrt(middle) + 0.22 * h.y;
    float sway = 0.35 * sin(t * (3.0 + 2.5 * g.x) + 6.2831853 * g.y) * t;
    float centre = (strand + 0.5 + 0.4 * (g.x - 0.5) + sway) / count;
    float halfWidth = 0.80 / count * (1.0 - smoothstep(0.45, 1.0, t / tip) * 0.72);
    float inside = t > tip || t < root ? 0.0 : halfWidth - abs(x - centre);
    if (inside <= best) continue;
    best = inside;
    nearest = HairStrand(true, clamp((x - centre) / halfWidth, -1.0, 1.0), 0.74 + 0.52 * g.y);
  }
  return nearest;
}

const float PAINTED_SKIN_MIP_BIAS = 0.6;
const float PHOTO_SKIN_RELIEF = 0.45;
const vec3 SKIN_IN_SHADE = vec3(1.24, 0.98, 0.86);
const float PAINTED_SKIN_SOFTNESS = 0.22;
const float PAINTED_MUSCLE = 1.6, PAINTED_FEMININE_MUSCLE = 2.0;
const float PAINTED_TRAINED_MUSCLE = 2.0, TRAINED_FROM = 0.92;
float paintedMuscle(float muscle, bool feminine) {
  return muscle * (feminine ? PAINTED_FEMININE_MUSCLE : mix(PAINTED_MUSCLE, PAINTED_TRAINED_MUSCLE, smoothstep(TRAINED_FROM, 1.0, muscle)));
}
const float PAINTED_GROOVE_POWER = 2.6;
const vec3 PAINTED_GROOVE = vec3(0.72, 0.57, 0.52);
const float SKIN_FACET_SHARE = 0.30;
const float HAIR_FACET_SHARE = 0.80;
const float PAINTED_EDGE_LIGHT = 0.70;
const float PAINTED_CREASE = 0.85;
const float PAINTED_TOOLING = 0.85, WOVEN_RELIEF = 0.55, TOOLED_RELIEF = 0.75;
const float FINE_PIXEL = 0.008, COARSE_PIXEL = 0.022;
const float PAINTED_SMALL_FORM = 1.6;
const vec3 PAINTED_GRIME = vec3(0.50, 0.40, 0.36);
const vec3 PAINTED_CLOTH_GRIME = vec3(0.86, 0.81, 0.77);
const vec3 PAINTED_LEG_SHADE = vec3(0.84, 0.80, 0.80);
const float PAINTED_HAIR_RIM = 0.15;
/** Tooled leather and engraved metal: the material's relief drawn as painted light and dark lines. */
vec3 paintTooling(inout Surface s, bool woven) {
  float seen = 1.0 - smoothstep(FINE_PIXEL, COARSE_PIXEL, length(fwidth(v_tri)));
  if (seen <= 0.0) return vec3(0.0);
  vec3 flatNormal = normalize(v_triN) * (gl_FrontFacing ? 1.0 : -1.0);
  Surface tooled = s;
  vec3 relief = normalize(v_normal);
  vec3 smoothNormal = relief;
  surfaceRelief(tooled, relief, flatNormal, v_surface.z * PAINTED_SMALL_FORM);
  float groove = pow(clamp(dot(relief, smoothNormal), 0.0, 1.0), 3.0);
  float lit = clamp(relief.y - smoothNormal.y, -0.5, 0.5);
  s.albedo = mix(s.albedo, tooled.albedo * mix(0.45, 1.0, groove) * (1.0 + 0.9 * lit), PAINTED_TOOLING * seen);
  s.rough = mix(s.rough, tooled.rough, seen);
  return (relief - smoothNormal) * (seen * (woven ? WOVEN_RELIEF : TOOLED_RELIEF));
}
const float DARKEST_GEAR = 0.034, DARK_GEAR_FADES = 0.050;
/** Black gear keeps enough tone to show its own folds and edges. */
vec3 readableDark(vec3 albedo) {
  float level = dot(albedo, LUMINANCE);
  return albedo * (1.0 + DARKEST_GEAR * exp(-level / DARK_GEAR_FADES) / max(level, 0.006));
}
const float LACQUER_IS_SMOOTH = 0.35;
const vec3 LACQUER_SKY = vec3(0.72, 0.86, 1.08), LEATHER_SHEEN = vec3(1.0, 0.84, 0.66);
const float LACQUER_BAND = 0.17, LACQUER_EDGE = 0.34, LEATHER_SHINE = 0.13, CLOTH_FUZZ = 0.30;
/** What tells lacquer, leather and cloth apart in any light: a crisp cool band, a broad warm shine, a soft glow of the own dye. */
void tellMaterialsApart(Surface s, int type, vec3 wp, inout vec3 ambient) {
  vec3 V = normalize(u_camPos.xyz - wp), R = reflect(-V, s.N);
  float sky = dot(skyRadiance(vec3(0.0, 1.0, 0.0), 5.0), LUMINANCE) * u_fog.w + 0.4 * dot(PAINT_MOONLIGHT, LUMINANCE) * u_misc.y;
  float level = dot(s.albedo, LUMINANCE), turned = 1.0 - clamp(dot(s.N, V), 0.0, 1.0);
  if (type == 2) {
    float dark = 1.0 - smoothstep(0.06, 0.32, level);
    float band = smoothstep(-0.05, 0.40, R.y) * (1.0 - smoothstep(0.45, 0.95, R.y));
    ambient += LACQUER_SKY * (sky * s.ao * dark * (LACQUER_BAND * band + LACQUER_EDGE * pow(turned, 3.5)));
  } else if (type == 3) {
    float shine = pow(max(dot(s.N, normalize(V + vec3(0.0, 1.1, 0.0))), 0.0), 9.0);
    ambient += LEATHER_SHEEN * (sky * s.ao * LEATHER_SHINE * shine * (0.35 + 0.65 * smoothstep(0.02, 0.20, level)));
  } else if (type == 1) {
    vec3 dye = s.albedo / max(level, 0.02);
    ambient += min(dye, vec3(3.0)) * (sky * s.ao * CLOTH_FUZZ * min(level + 0.03, 0.16) * turned * turned);
  }
}
/** Blood under painted skin: a warm edge where light turns to shade and a soft bloom towards the outline. */
void livingSkin(Surface s, vec3 wp, inout vec3 direct, inout vec3 ambient) {
  float towards = dot(s.N, u_sunDir.xyz);
  float turning = exp(-pow((towards - 0.08) / 0.24, 2.0));
  float rim = pow(1.0 - clamp(dot(s.N, normalize(u_camPos.xyz - wp)), 0.0, 1.0), 3.0);
  direct += s.albedo * vec3(0.95, 0.30, 0.16) * u_sunColor.rgb * (turning * 0.045);
  ambient += s.albedo * vec3(1.0, 0.62, 0.50) * skyRadiance(s.N, 4.0) * (u_fog.w * rim * 0.30 * s.ao);
}
)" + R"(
/** Large soft blotches, dirt that gathers towards creases, and edges worn unevenly down to a lighter tone. */
vec3 paintMaterial(inout Surface s, int type) {
  vec3 relief = v_surface.x >= 0.0 ? paintTooling(s, type < 2) : vec3(0.0);
  float blotch = th_noised(v_tri.xy * 11.0 + v_tri.z * 9.0).x;
  float worn = 0.5 + 0.5 * th_noised(v_tri.zy * 34.0 + v_tri.x * 27.0).x;
  float edge = smoothstep(0.30, 0.75, v_curv) * mix(0.45, 1.25, worn);
  float crease = clamp((1.0 - v_ao) * 1.5, 0.0, 1.0);
  s.albedo = readableDark(s.albedo);
  if (type == 2) wearMetal(s, v_tri, v_triN, edge, crease);
  if (type == 3) s.rough = max(s.rough, mix(0.62, 0.85, worn));
  s.albedo *= brushTone(v_tri) * mix(type < 2 ? PAINTED_CLOTH_GRIME : PAINTED_GRIME, vec3(1.0), smoothstep(-0.75, 0.25, blotch - 0.35 * crease));
  s.albedo *= mix(PAINTED_LEG_SHADE, vec3(1.0), smoothstep(0.15, 1.25, v_tri.y));
  s.albedo = mix(s.albedo, min(s.albedo * 1.9 + vec3(0.030, 0.022, 0.014), vec3(0.92)), edge * PAINTED_EDGE_LIGHT);
  s.albedo *= mix(vec3(1.0), vec3(0.30, 0.22, 0.24), crease * PAINTED_CREASE);
  return relief;
}
vec3 paintedNormal(int type) {
  vec3 smoothNormal = normalize(v_normal) * (gl_FrontFacing || type == 9 ? 1.0 : -1.0);
  if (type == 9 && dot(smoothNormal, u_camPos.xyz - v_world) < 0.0) smoothNormal = -smoothNormal;
  float share = type == 10 ? 0.0 : type == 4 ? SKIN_FACET_SHARE : type == 9 ? HAIR_FACET_SHARE : 1.0;
  return facetNormal(smoothNormal, v_world, style.facet * share);
}
)" + R"(

const vec3 BARE_PAW = vec3(0.50, 0.235, 0.205);
const vec3 FUR_TINT = vec3(0.72, 0.74, 0.80);
const float FUR_MUSCLE = 0.8;
const float FUR_FEMININE_MUSCLE = 1.7, FABRIC_OVER_FUR = 0.42;
/** Short fur over the muscles: strokes along the limbs, a paler chest and belly, bare hands and feet. */
void paintFur(inout Surface s, inout vec3 N, inout vec3 paintedForm) {
  float muscle = mod(floor(v_surface.w * 0.5), 256.0) / 255.0;
  vec3 smoothNormal = N;
  paintedForm = N;
  if (muscle > 0.0) {
    float strength = muscle * (v_detail.x < 0.5 ? FUR_FEMININE_MUSCLE : FUR_MUSCLE);
    vec2 relief = texture(u_skinMuscle, vec3(v_uv, v_detail.x)).xy;
    paintedForm = muscledNormal(smoothNormal, v_axisX, v_axisY, normalize(v_triN), unpackTangent(relief, strength));
    N = paintedForm;
  }
  float groove = pow(clamp(dot(normalize(paintedForm), smoothNormal), 0.0, 1.0), PAINTED_GROOVE_POWER);
  vec3 bindNormal = normalize(v_triN);
  float onTrunk = 1.0 - smoothstep(0.10, 0.17, abs(v_tri.x));
  float pale = smoothstep(0.25, 0.85, bindNormal.z) * onTrunk * smoothstep(0.82, 0.95, v_tri.y);
  float around = abs(bindNormal.z) > 0.6 ? v_tri.x : v_tri.z;
  float stroke = th_noised(vec2(around * 170.0 + v_tri.y * 14.0, v_tri.y * 34.0)).x;
  float tuft = th_noised(vec2(around * 30.0 - v_tri.y * 6.0, v_tri.y * 16.0)).x;
  vec3 fur = s.albedo * FUR_TINT * (1.0 + 0.07 * smoothstep(0.1, 0.5, stroke) - 0.08 * smoothstep(0.1, 0.5, -stroke) + 0.05 * tuft);
  fur = mix(fur, fur * 1.45 + vec3(0.030, 0.022, 0.016), pale);
  float bare = smoothstep(0.35, 0.75, v_beard + 0.12 * stroke);
  s.albedo = mix(fur, BARE_PAW * brushTone(v_tri), bare) * mix(PAINTED_GROOVE, vec3(1.0), groove);
  s.rough = mix(0.9, 0.55, bare);
}

const int AFTERIMAGE = 12;
void paintAfterimage(vec3 N) {
  vec3 toEye = normalize(u_camPos.xyz - v_world);
  float outline = pow(1.0 - clamp(abs(dot(N, toEye)), 0.0, 1.0), 1.5);
  float edge = smoothstep(0.35, 0.8, outline), dark = 1.0 - smoothstep(0.25, 0.5, max(v_albedoRough.r, max(v_albedoRough.g, v_albedoRough.b)));
  float drift = 0.5 + 0.5 * th_noised(vec2(v_world.y * 2.2 - u_time * 1.3, (v_world.x + v_world.z) * 5.0)).x;
  float cover = v_material.y * mix(mix(0.05, 0.62, dark), mix(0.6, 0.95, dark), edge) * mix(1.0, 0.35 + drift, 0.7 * (1.0 - edge));
  const float TOO_THIN = 0.14;
  if (ign(gl_FragCoord.xy) > (cover - TOO_THIN) / (1.0 - TOO_THIN)) discard;
  vec3 ink = v_albedoRough.rgb * v_albedoRough.rgb;
  o_direct = vec4(mix(ink * 0.7, v_albedoRough.rgb * 1.7, edge), 1.0);
  o_ambient = vec4(0.0, 0.0, 0.0, 1.0);
  o_gbuf = vec4(N, 1.0);
  o_vel = vec2(0.0);
}
/** Aether behind glass: a deep coloured body with slow bright wisps, darker towards the rim, instead of an evenly lit tube. */
vec3 aetherInGlass(vec3 N) {
  vec3 colour = v_albedoRough.rgb;
  float facing = clamp(dot(N, normalize(u_camPos.xyz - v_world)), 0.0, 1.0);
  float drift = u_time * 0.35;
  float cloud = th_noised(vec2(v_tri.z * 16.0 - drift, (v_tri.x + v_tri.y) * 22.0 + v_tri.z * 5.0)).x;
  float wisp = 1.0 - abs(th_noised(vec2(v_tri.z * 27.0 - 2.2 * drift, (v_tri.y - v_tri.x) * 40.0 + 1.6 * cloud)).x);
  float bright = pow(clamp(wisp, 0.0, 1.0), 5.0) * (0.55 + 0.45 * cloud) * facing;
  float brightest = max(colour.r, max(colour.g, colour.b));
  vec3 deep = colour * colour / max(brightest, 0.05);
  vec3 hot = mix(colour, vec3(1.0), 0.45 * smoothstep(0.65, 0.9, brightest));
  return v_material.y * mix(deep * (0.07 + 0.20 * facing + 0.09 * cloud), hot, 0.60 * bright);
}
const int ICE_BODY = 14;
void paintIceBody(vec3 N) {
  vec3 toEye = normalize(u_camPos.xyz - v_world), sun = normalize(u_sunDir.xyz);
  float day = iceLight();
  vec3 cell = floor(v_world * 9.0 + N * 1.2);
  float facet = fract(sin(dot(cell, vec3(12.9898, 78.233, 37.719))) * 43758.5453);
  vec3 bent = normalize(N + (facet - 0.5) * vec3(0.5, 0.3, -0.5));
  float outline = pow(1.0 - clamp(dot(N, toEye), 0.0, 1.0), 2.2), lit = 0.6 + 0.4 * dot(bent, sun), rime = smoothstep(0.45, 0.95, N.y + 0.3 * facet);
  float glint = pow(max(dot(reflect(-sun, bent), toEye), 0.0), 60.0);
  vec3 ice = mix(vec3(0.06, 0.27, 0.48), vec3(0.3, 0.68, 0.92), clamp(lit * 0.75 + 0.35 * facet, 0.0, 1.0));
  ice = mix(ice, vec3(0.88, 0.97, 1.06), clamp(rime * 0.65 + outline, 0.0, 1.0)) * v_ao;
  o_direct = vec4(ice * day + vec3(1.0) * (glint * 0.7 * day + v_material.y), 1.0);
  o_ambient = vec4(0.0, 0.0, 0.0, 1.0);
  o_gbuf = vec4(N, 0.3);
  o_vel = vec2(0.0);
}
void main() {
  vec3 N = normalize(v_normal);
  vec3 paintedForm = vec3(0.0);
  bool painted = handPainted();
  int standing = int(v_material.z + 0.5) >> 6;
  bool stripHair = (int(v_material.z + 0.5) & 63) == 9 && v_detail.x < 0.0 && v_beard > 0.5;
  float stripPixel = length(vec2(dFdx(v_uv.x), dFdy(v_uv.x)));
  if (!gl_FrontFacing && !stripHair) N = -N;
  styleBegin(N, v_world);
  Surface s;
  s.albedo = v_albedoRough.rgb;
  s.rough = v_albedoRough.a;
  s.metal = v_material.x;
  s.ao = v_ao;
  s.N = N;
  s.translucency = 0.0;
  int type = int(v_material.z + 0.5) & 63;
  if (type == AFTERIMAGE) {
    paintAfterimage(N);
    return;
  }
  if (type == ICE_BODY) {
    paintIceBody(N);
    return;
  }
  s.emissive = v_albedoRough.rgb * v_material.y;
  if (type == 0 && v_material.y > 0.5) s.emissive = aetherInGlass(N);
  float curv = surfaceCurvature(N);
  g_styleEdgeMask = type == 2 || type == 3 || type == 6 ? 1.0 : type == 1 ? 0.3 : type == 0 ? 0.5 : 0.0;
  g_styleRimMask = type == 5 || type == 7 ? 0.0 : 1.0;
  // |seed|: a negative seed only marks the buried interior (undercity), it must not shift the pattern
  vec3 q = v_local * 40.0 + abs(v_material.w) * 13.0;
  // character relief (bindings 12-14); skin with body UVs tiles it in the UVs instead (type 4 below)
  bool flowHair = type == 9 && v_detail.x < 0.0;
  bool uvRelief = (type == 4 && v_detail.x >= 0.0) || flowHair || carvedHead(type);
  vec3 skinNb = N;  // skin scatter normal (geometry + a little macro relief, no pores)
  float underwear = 0.0, lips = 0.0;
  vec3 hairTangent = vec3(0.0), skinRelief = vec3(0.0);
  vec2 strand = vec2(0.5, 0.0);
  float hairShiftJitter = 0.0;
  if (v_surface.x >= 0.0 && !uvRelief && !painted) {
    vec3 nL = normalize(v_triN) * (gl_FrontFacing ? 1.0 : -1.0);
    surfaceRelief(s, N, nL, v_surface.z);
  }
  // large-scale variation on top (wear, dye, oil): centimetres to decimetres, never finer than a pixel
  vec3 wq = v_tri * 6.0 + abs(v_material.w) * 13.0;
  if (type == 1) {
    float mottle = th_noised(wq.xz * 0.7 + wq.y).x;
    s.albedo *= 0.94 + 0.08 * mottle;
    s.rough = clamp(s.rough + 0.05 * mottle, 0.55, 1.0);
  } else if (type == 2) {   // metal: oxidation and handling smudges
    float smudge = smoothstep(0.2, 0.9, th_noised(wq.xz * 0.6 + wq.y * 1.3).x);
    s.rough = clamp(s.rough + 0.08 * smudge, 0.06, 1.0);
    s.albedo *= 1.0 - 0.06 * smudge;
  } else if (type == 3) {   // leather: oil darkening and worn, lighter patches
    float wear = th_noised(wq.xy * 0.8 + wq.z).x;
    s.albedo *= 0.9 + 0.12 * wear;
    s.rough = clamp(s.rough + 0.06 * wear, 0.3, 0.95);
  } else if (carvedHead(type)) {
    s.translucency = type == 4 ? 0.20 : 0.05;
    s.albedo *= brushTone(v_tri);
    paintCarvedHead(s, type, lips);
    if (type == 4 && painted) skinRelief = poredSkin(s, v_tri, v_triN, v_axisX, v_axisY);
    shadeCarving(s, type == 4 ? CARVED_SKIN_EDGE_LIGHT : CARVED_EDGE_LIGHT);
    if (type == 4) s.albedo *= carvedPlanes(normalize(v_normal));
    if (type == 4) s.albedo = mix(s.albedo, s.albedo * CARVED_STUBBLE, v_beard);
    if (v_ao < CARVED_MOUTH_AO) s.albedo = MOUTH_DARK;
  } else if (type == 4) {
    s.translucency = 0.25;
    s.albedo *= mix(MOUTH_INTERIOR_SHADE, 1.0, smoothstep(0.0, MOUTH_INTERIOR_OCCLUSION, v_ao));
    if (v_beard > 0.004) {
      vec2 stubbleCell = v_detail.x >= 0.0 ? v_uv * STUBBLE_CELLS_PER_UV : v_tri.xy * 900.0 + v_tri.z * 700.0;
      float grain = 0.5 + 0.5 * th_noised(stubbleCell).x;
      float resolved = 1.0 - smoothstep(0.5, 1.2, length(fwidth(stubbleCell)));
      float grown = smoothstep(0.55, 0.90, v_beard);
      float coverage = mix(STUBBLE_COVERAGE, GROWN_BEARD_COVERAGE, grown);
      float st = clamp(v_beard, 0.0, 1.0) * coverage * mix(1.0, 0.35 + 1.1 * grain, resolved * (1.0 - 0.75 * grown));
      s.albedo = mix(s.albedo, v_browCol * 0.85 + 0.003, clamp(st, 0.0, 1.0));
      s.rough = mix(s.rough, 0.75, st);
      s.translucency *= 1.0 - 0.8 * st;
    }
    if (v_detail.x >= 0.0) {
      vec4 d = texture(u_skinDetail, vec3(v_uv, v_detail.x), painted ? PAINTED_SKIN_MIP_BIAS : 0.0);
      s.albedo *= d.rgb * 2.0;
      paintFace(s.albedo, d.a, painted);
      s.albedo = mix(s.albedo, dot(s.albedo, vec3(0.2126, 0.7152, 0.0722)) * vec3(0.36, 0.24, 0.20), v_faceBlend.y * 0.72);
      vec3 tn = vec3(0.0, 0.0, 1.0);
      if (mod(v_surface.w, 2.0) >= 0.5) {
        float lod = textureQueryLod(u_skinNormal, v_uv).x;
        tn = unpackTangent(texture(u_skinNormal, vec3(v_uv, v_detail.x)).xy, 1.12 * (1.0 - 0.5 * smoothstep(3.0, 7.0, lod)));
      }
      tn = faceRelief(tn);
      float muscle = mod(floor(v_surface.w * 0.5), 256.0) / 255.0;
      if (muscle > 0.0) {
        vec3 muscleRelief = unpackTangent(texture(u_skinMuscle, vec3(v_uv, v_detail.x)).xy, muscle * 0.80);
        vec3 smoothNormal = N;
        N = muscledNormal(N, v_axisX, v_axisY, normalize(v_triN), muscleRelief);
        s.albedo *= skinReliefShade(N, smoothNormal);
        paintedForm = muscledNormal(smoothNormal, v_axisX, v_axisY, normalize(v_triN), unpackTangent(texture(u_skinMuscle, vec3(v_uv, v_detail.x)).xy, paintedMuscle(muscle, v_detail.x < 0.5) * softThroat(v_tri)));
        if (painted) s.albedo *= mix(PAINTED_GROOVE, vec3(1.0), pow(clamp(dot(normalize(paintedForm), smoothNormal), 0.0, 1.0), PAINTED_GROOVE_POWER));
      }
      if (v_surface.x >= 0.0) {
        vec3 pq = vec3(v_uv * v_surface.y, v_surface.x);
        vec3 tp = unpackTangent(texture(u_cNormal, pq).xy, v_surface.z);
        vec4 pa = texture(u_cAlbedo, pq);
        tn = vec3(tn.xy + tp.xy, tn.z);
        s.albedo *= mix(vec3(1.0), pa.rgb * 2.0, 0.6);
        s.rough = clamp(s.rough + (pa.a - 0.5) * 0.6, 0.25, 1.0);
      }
      skinNb = perturb(N, v_world, v_uv, normalize(vec3(tn.xy * 0.35, tn.z)));
      vec3 bareForm = N;
      N = perturb(N, v_world, v_uv, normalize(tn));
      if (painted) skinRelief = (N - bareForm) * PHOTO_SKIN_RELIEF + poredSkin(s, v_tri, v_triN, v_axisX, v_axisY);
      float browInnerFade = 1.0 - 0.34 * smoothstep(0.65, 1.0, v_faceBlend.x);
      float brow = smoothstep(mix(0.06, 0.22, v_faceBlend.x), mix(0.36, 0.70, v_faceBlend.x), d.a) * clamp(v_detail.y * 1.18, 0.0, 1.0) * browInnerFade;
      s.albedo = mix(s.albedo, v_browCol * 0.72, clamp(brow, 0.0, 1.0));
      s.rough = mix(s.rough, 0.72, brow);
      if (v_lips.a > 0.0) {
        float lip = texture(u_skinDetail, vec3(v_uv, float(textureSize(u_skinDetail, 0).z - 1))).r * v_lips.a;
        s.albedo = mix(s.albedo, v_lips.rgb * (0.76 + 0.52 * d.rgb), lip);
        s.rough = mix(s.rough, 0.22, lip);
      }
      float derm = th_noised(v_tri.xy * 18.0 + v_tri.z * 14.0).x;
      float flush = clamp(smoothstep(2.0, 14.0, curv) * 0.5 + 0.5 * (0.5 + 0.5 * derm), 0.0, 1.0);
      s.albedo *= mix(vec3(0.992, 0.996, 1.002), vec3(1.016, 0.992, 0.986), flush);
      s.translucency = clamp(0.18 + 0.12 * smoothstep(2.5, 16.0, curv), 0.14, 0.34);
      if (!underwearHidden()) underwear = paintUnderwear(s, N, skinNb);
    } else {
      s.albedo *= 0.95 + 0.05 * th_noised(q.xy * 2.0).x;
    }
  } else if (type == 9 && v_detail.x >= 0.0) {
    if (texture(u_skinDetail, vec3(v_uv, v_detail.x)).a < 0.35) discard;
    s.translucency = 0.15;
  } else if (stripHair) {
    hairTangent = strandTangent(N, v_world, v_uv);
    HairStrand hair = painted ? chunkyLock(v_uv) : strandAt(v_uv, stripPixel);
    if (!hair.covered) discard;
    N = normalize(N + cross(hairTangent, N) * (hair.across * STRAND_ROUNDNESS));
    s.albedo *= hair.tone;
    s.ao *= mix(STRAND_ROOT_OCCLUSION, 1.0, smoothstep(0.0, 0.40, v_uv.y));
    s.rough = clamp(s.rough + 0.10 * (hair.tone - 1.0), 0.28, 0.88);
    hairShiftJitter = (hair.tone - 1.0) * 0.35;
    s.translucency = 0.18;
  } else if (flowHair) {
    hairTangent = strandTangent(N, v_world, v_uv);
    if (v_surface.x >= 0.0) {
      vec3 hq = vec3(v_uv * v_surface.y, v_surface.x);
      vec4 strands = texture(u_cAlbedo, hq);
      vec2 aux = texture(u_cAux, hq).xy;
      N = perturb(N, v_world, v_uv, unpackTangent(texture(u_cNormal, hq).xy, v_surface.z));
      s.albedo *= strands.rgb * 2.0;
      s.rough = clamp(s.rough + (strands.a - 0.5) * 0.6, 0.28, 0.88);
      s.ao *= aux.x;
      hairShiftJitter = (aux.y - 0.5) * 0.25;
    }
    s.translucency = 0.18;
    if (painted) {
      shadeCarving(s, CARVED_EDGE_LIGHT);
      strand = combedStrands(v_uv);
    }
  } else if (type == 11 && v_detail.x >= 0.0) {
    paintFur(s, N, paintedForm);
    s.translucency = 0.1;
    if (!underwearHidden()) underwear = paintUnderwear(s, N, skinNb);
    s.albedo *= mix(1.0, FABRIC_OVER_FUR, underwear);
  } else if (type == 11) {
    if (painted) {
      s.albedo *= brushTone(v_tri);
      s.rough = 0.9;
    } else {
      float strand = th_noised(vec2((v_local.x + v_local.z) * 420.0, v_local.y * 30.0)).x;
      float tuft = th_noised(vec2((v_local.x - v_local.z) * 90.0, v_local.y * 22.0)).x;
      float fine = 1.0 - smoothstep(0.3, 0.8, length(fwidth(v_local.xy * 420.0)));
      s.albedo *= mix(1.0, 0.7 + 0.3 * strand, fine) * (0.82 + 0.25 * tuft);
      float rim = 1.0 - abs(dot(N, normalize(u_camPos.xyz - v_world)));
      s.albedo += v_albedoRough.rgb * 0.35 * rim * rim;
      s.rough = clamp(s.rough + 0.1 * strand, 0.6, 1.0);
    }
    s.translucency = 0.2;
  } else if (type == 10) {
    float r = length(v_uv);
    float ang = atan(v_uv.y, v_uv.x);
    float iris = smoothstep(IRIS_EDGE + 0.05, IRIS_EDGE - 0.05, r);
    float pupil = smoothstep(0.180, 0.140, r);
    float limbal = smoothstep(IRIS_EDGE - 0.19, IRIS_EDGE, r) * iris;
    vec2 threads = irisThreads(ang, (r - 0.17) / (IRIS_EDGE - 0.17), abs(v_material.w));
    float fibers = threads.x;
    float collarette = exp(-pow((r - 0.27) / 0.06, 2.0));
    float caustic = smoothstep(0.18, -0.34, v_uv.y) * smoothstep(0.16, 0.44, r) * (1.0 - limbal * 0.68);
    vec3 irisColour = max(mix(vec3(dot(v_albedoRough.rgb, vec3(0.2126, 0.7152, 0.0722))), v_albedoRough.rgb, IRIS_SATURATION), vec3(0.0)) * IRIS_BRIGHTNESS;
    vec3 irisBase = irisColour * (0.22 + 0.80 * fibers) * (1.0 - 0.90 * limbal) * (1.0 - 0.45 * threads.y);
    vec3 irisCol = mix(irisBase, irisBase * 1.45 + vec3(0.04), collarette * 0.48);
    irisCol *= 1.0 + 0.50 * caustic;
    float lidShadow = mix(0.16, 1.0, smoothstep(0.52, -0.06, v_uv.y));
    vec3 sclera = mix(vec3(0.62, 0.58, 0.55), vec3(0.38, 0.30, 0.28), smoothstep(0.52, 0.90, r));
    s.albedo = mix(sclera, irisCol, iris) * (1.0 - 0.96 * pupil) * lidShadow;
    float glint1 = smoothstep(0.085, 0.024, length(v_uv - vec2(-0.15, 0.16)));
    float glint2 = smoothstep(0.044, 0.012, length(v_uv - vec2(0.17, -0.14)));
    vec3 eyeV = normalize(u_camPos.xyz - v_world);
    float eyeLight = mix(1.35, 0.45, u_misc.y);
    vec3 eyeR = reflect(-eyeV, N);
    float corneaFres = pow(1.0 - clamp(dot(N, eyeV), 0.0, 1.0), 4.0);
    vec3 corneaEnv = u_weather.w > 0.5 ? mix(vec3(0.22, 0.25, 0.30), vec3(0.92, 0.88, 0.80), smoothstep(0.0, 0.7, eyeR.y))
                                       : skyRadiance(eyeR, 0.5) * u_fog.w;
    float sunCatch = u_sunDir.w > 0.5 ? pow(max(dot(eyeR, u_sunDir.xyz), 0.0), 180.0) : 0.0;
    s.emissive += (vec3(0.72, 0.70, 0.66) * glint1 + vec3(0.28, 0.30, 0.32) * glint2) * eyeLight
                + corneaEnv * (corneaFres * 0.42 * lidShadow) + u_sunColor.rgb * (sunCatch * 0.45 * lidShadow);
    s.rough = 0.025;
)" + R"(
  } else if (type >= 5 && type <= 8) {
    // seed: |w| = variant / sub-mode, w < 0 = buried interior. Merged static meshes carry the height
    // above the floor in v_uv.x (soot rises, wet streaks run down).
    float sv = abs(v_material.w);
    float hgt = v_uv.x;
    vec3 bw = pow(abs(N), vec3(4.0));
    bw /= (bw.x + bw.y + bw.z);
    vec3 wp = v_world;
    float grime = 0.5 + 0.5 * th_noised(wp.xz * 0.45 + wp.y * 0.3).x;
    float streak = smoothstep(0.35, 0.9, 0.5 + 0.5 * th_noised(vec2((abs(N.x) > abs(N.z) ? wp.z : wp.x) * 2.3, wp.y * 0.12)).x);
    float soot = smoothstep(2.0, 9.0, hgt) * (0.55 + 0.45 * grime);
    float wet = streak * (1.0 - smoothstep(0.5, 4.5, hgt)) * step(abs(N.y), 0.7);
    s.emissive = vec3(0.0);
    if (u_uLayers > 0 && type == 5) {
      shadeScannedMasonry(s, N, wp, grime);
    } else if (u_uLayers > 0 && type == 6) {
      shadeScannedMetal(s, N, wp, sv);
    } else if (type == 5) {
      if (N.y > 0.7) {
        vec3 p = wp / 2.6;
        vec4 rock = texture(u_tAlbedo, vec3(p.xz, 2.0));
        vec2 g = wp.xz / vec2(1.2, 0.8);
        g.x += floor(g.y) * 0.5;
        vec2 f = fract(g), cell = floor(g);
        float joint = smoothstep(0.01, 0.04, min(min(f.x, 1.0 - f.x) * 1.2, min(f.y, 1.0 - f.y) * 0.8));
        float tint = fract(sin(dot(cell, vec2(12.9898, 78.233))) * 43758.5453);
        float puddle = smoothstep(0.55, 0.75, 0.5 + 0.5 * th_noised(wp.xz * 0.21).x);
        s.albedo = rock.rgb * vec3(0.62, 0.6, 0.56) * (0.75 + 0.35 * tint) * mix(0.4, 1.0, joint) * (0.7 + 0.3 * grime);
        s.rough = mix(0.92, 0.12, puddle);
        s.albedo *= mix(1.0, 0.55, puddle);
        s.ao *= mix(0.55, 1.0, joint);
      } else {
        // world-space bricks on the dominant face plane; the pattern fades before it aliases
        vec2 b = abs(N.y) > 0.6 ? wp.xz : vec2(abs(N.x) > abs(N.z) ? wp.z : wp.x, wp.y);
        vec2 g = b / vec2(0.3, 0.1);
        g.x += floor(g.y) * 0.5;
        vec2 f = fract(g), cell = floor(g);
        float fine = 1.0 - smoothstep(0.25, 0.6, length(fwidth(g)));
        float mortar = mix(1.0, smoothstep(0.03, 0.09, min(min(f.x, 1.0 - f.x) * 0.33, min(f.y, 1.0 - f.y))), fine);
        float tint = fract(sin(dot(cell, vec2(12.9898, 78.233))) * 43758.5453);
        vec3 brick = v_albedoRough.rgb * mix(0.65, 1.3, tint * fine + 0.5 * (1.0 - fine));
        brick = mix(brick, vec3(0.07, 0.065, 0.06), 0.25 * step(0.86, tint) * fine);  // overfired, glazed headers
        s.albedo = mix(vec3(0.16, 0.15, 0.14), brick, mortar);
        s.rough = 0.88;
        s.ao *= mix(0.6, 1.0, mortar);
      }
    } else if (type == 6) { // riveted iron, brass and copper: plates, rivet rows, rust, grime
      vec2 b = abs(N.y) > 0.7 ? wp.xz : vec2(abs(N.x) > abs(N.z) ? wp.z : wp.x, wp.y);
      if (sv > 199.0) {     // floor grating: slots over a dark drain
        vec2 f = fract(b * vec2(6.0, 1.6));
        float bar = step(0.3, f.x) * step(0.08, f.y);
        s.albedo = mix(v_albedoRough.rgb, vec3(0.008), bar);
        s.ao *= mix(1.0, 0.15, bar);
      } else {
        vec2 g = b / vec2(1.2, 0.8);
        g.x += floor(g.y) * 0.5;
        vec2 f = fract(g);
        float fine = 1.0 - smoothstep(0.2, 0.5, length(fwidth(g * 10.0)));
        float seam = min(min(f.x, 1.0 - f.x) * 1.2, min(f.y, 1.0 - f.y) * 0.8);
        vec2 rq = fract(b / 0.09) - 0.5;
        float rivet = smoothstep(0.3, 0.15, length(rq)) * smoothstep(0.08, 0.03, seam) * fine;
        float plate = smoothstep(0.004, 0.012, seam);
        float rust = smoothstep(0.1, 0.7, 0.5 + 0.5 * th_noised(wp.xz * 0.9 + wp.y * 1.3).x + 0.35 * wet - 0.2) * (sv > 3.5 ? 0.35 : 1.0);
        s.albedo = v_albedoRough.rgb * (0.85 + 0.15 * grime) * mix(0.5, 1.0, plate) * (1.0 + 0.35 * rivet);
        s.albedo = mix(s.albedo, vec3(0.2, 0.08, 0.03), rust * 0.75);
        s.metal = mix(v_material.x, 0.1, rust);
        s.rough = mix(v_albedoRough.a, 0.9, rust);
        s.N = normalize(N + (vec3(rq.x, rq.y, 0.0) * rivet * 0.6));
        N = s.N;
      }
    } else if (type == 7) { // glow: 0 steam curtain, 1 phosphor gauge dial, 2 furnace, 3 gas flame, 4 lamp
      int sub = int(sv);
      vec3 glow = v_albedoRough.rgb * v_material.y;
      s.albedo = vec3(0.02);
      s.metal = 0.0;
      s.rough = 0.4;
      if (sub == 0) {
        // dense scalding steam rolling upward: dithered coverage, no sorting
        vec2 e = vec2(v_local.x + v_local.z, v_local.y) * vec2(4.0, 2.5);
        float n = 0.5 + 0.5 * th_noised(e + vec2(0.0, -u_time * 1.3)).x;
        n = n * 0.65 + 0.35 * (0.5 + 0.5 * th_noised(e * 2.7 + vec2(u_time * 0.4, -u_time * 2.1)).x);
        float density = clamp(n * 1.25 - 0.1 + 0.25 * (1.0 - v_local.y), 0.0, 1.0);
        ivec2 q = ivec2(gl_FragCoord.xy) & 3;
        const float m[16] = float[](0.0, 8.0, 2.0, 10.0, 12.0, 4.0, 14.0, 6.0, 3.0, 11.0, 1.0, 9.0, 15.0, 7.0, 13.0, 5.0);
        if (density < (m[q.y * 4 + q.x] + 0.5) / 16.0) discard;
        s.albedo = vec3(0.75, 0.75, 0.73);
        s.rough = 1.0;
        s.translucency = 0.6;
        s.emissive = glow * (0.3 + 0.7 * n);
      } else if (sub == 1) {
        vec2 d = v_local.xz * 2.0;  // dial disc, radius 1
        float r = length(d), ang = atan(d.x, d.y);
        float ticks = step(0.78, r) * step(r, 0.9) * smoothstep(0.25, 0.1, abs(fract(ang / 6.2831853 * 24.0) - 0.5) * 2.0 - 0.5);
        float needleAng = -2.2 + 2.6 * (0.55 + 0.25 * sin(u_time * 0.7 + v_world.x * 3.0) + 0.06 * sin(u_time * 9.0 + v_world.z));
        vec2 nd = vec2(sin(needleAng), cos(needleAng));
        float along = dot(d, nd), off = abs(d.x * nd.y - d.y * nd.x);
        float needle = step(-0.1, along) * step(along, 0.75) * smoothstep(0.05, 0.02, off);
        float face = smoothstep(1.0, 0.92, r);
        s.albedo = vec3(0.05, 0.06, 0.04) * face;
        s.emissive = glow * face * (0.35 + 0.25 * smoothstep(0.9, 0.2, r)) * (1.0 - 0.85 * (ticks + needle));
        s.rough = 0.15;  // glass
      } else if (sub == 2) {
        // furnace door: glowing coals behind a grate
        vec2 g = v_local.xy;
        float bars = step(0.25, fract(g.x * 7.0));
        float coal = 0.5 + 0.5 * th_noised(v_world.xz * 6.0 + v_world.y * 4.0 + vec2(u_time * 0.3, 0.0)).x;
        float flicker = 0.8 + 0.2 * sin(u_time * 11.0 + v_world.x) * sin(u_time * 7.3);
        s.emissive = glow * bars * (0.25 + coal * coal * 1.4) * flicker * smoothstep(0.0, 0.5, g.y + 0.2);
      } else if (sub == 3) {
        // gas flame: hot core, flickering tongues
        float y = v_local.y;
        float tongue = 0.5 + 0.5 * th_noised(vec2((v_local.x + v_local.z) * 6.0, y * 3.0 - u_time * 4.0)).x;
        s.emissive = glow * mix(vec3(1.3, 1.1, 0.8), vec3(1.0, 0.55, 0.25), y) * (1.0 - y * 0.6) * (0.6 + 0.6 * tongue);
        s.albedo = vec3(0.0);
      } else {
        s.emissive = glow * (0.9 + 0.1 * sin(u_time * 2.0 + v_world.x));
      }
    } else {                // brass turbine grate: blades, rings, rivets; slots glow hot while it spins
      vec2 d = v_local.xz * 2.0;
      float r = length(d), ang = atan(d.y, d.x);
      float spin = ang + u_time * 0.25 * v_material.y;
      float blade = fract(spin / 6.2831853 * 18.0 + r * 1.5);
      float slot = step(0.18, r) * step(r, 0.82) * smoothstep(0.05, 0.015, abs(blade - 0.5) - 0.12);
      float rings = smoothstep(0.015, 0.0, abs(r - 0.96)) + smoothstep(0.015, 0.0, abs(r - 0.85)) + smoothstep(0.012, 0.0, abs(r - 0.18));
      vec2 rq = vec2(fract(ang / 6.2831853 * 72.0) - 0.5, (r - 0.905) * 20.0);
      float rivet = smoothstep(0.3, 0.15, length(rq));
      float hub = smoothstep(0.17, 0.15, r);
      s.albedo = v_albedoRough.rgb * (0.7 + 0.3 * grime) * (1.0 - 0.6 * rings) * (1.0 + 0.4 * rivet);
      s.albedo = mix(s.albedo, vec3(0.012), slot);
      s.albedo = mix(s.albedo, v_albedoRough.rgb * 0.5, hub);
      s.rough = mix(0.35, 0.75, slot + 0.3 * grime);
      vec3 hot = vec3(1.0, 0.36, 0.08) * v_material.y;
      s.emissive = hot * slot * smoothstep(0.85, 0.3, r) * (0.5 + 0.5 * (0.5 + 0.5 * th_noised(d * 6.0 + u_time * 0.8).x));
      s.ao *= mix(1.0, 0.3, slot);
    }
    if (type != 7 || int(sv) != 0) {
      s.albedo *= mix(1.0, 0.3, soot);                  // soot rising from the furnaces
      s.albedo *= mix(1.0, 0.55, wet);                  // seepage darkens and polishes
      s.rough = mix(s.rough, 0.15, wet);
    }
    s.N = N;
  }
  if (type >= 1 && type <= 3 && !painted) conceptWear(s, type, curv, N);
  vec3 gearRelief = type <= 3 && painted ? paintMaterial(s, type) : vec3(0.0);
  s.N = !painted ? styleNormal(N) : (type == 4 || type == 11) && dot(paintedForm, paintedForm) > 0.0 ? normalize(paintedForm) : paintedNormal(type);
  if (painted && type == 2) s.N = dentedNormal(s.N, v_tri, v_triN, v_axisX, v_axisY, mix(STEEL_IS_SMOOTHER, 1.0, isBrass(v_albedoRough.rgb)) * mix(LACQUER_IS_SMOOTH, 1.0, smoothstep(0.03, 0.20, dot(s.albedo, LUMINANCE))));
  if (painted && type == 3) s.N = dentedNormal(s.N, v_tri, v_triN, v_axisX, v_axisY, LEATHER_DENTS);
  if (painted && flowHair && !stripHair) combHair(s, s.N, hairTangent, strand);
  if (type == 4) s.N = normalize(s.N + skinRelief * (1.0 - underwear));
  s.N = normalize(s.N + gearRelief);
  if (painted && type == 9) g_styleRimMask = PAINTED_HAIR_RIM;
  if (painted && (type == 4 || type == 10 || type == 11)) g_styleRimMask = 0.0;
  s.albedo = calmed(standing, s.albedo);
  vec3 direct, ambient;
  // GASLIGHT: weather wetness; the buried works (negative seed) stay dry of rain, they have their own seepage
  if (painted && (type == 4 || type == 9)) s.albedo *= PAINTED_FIGURE_DEPTH;
  if (painted && type <= 3) s.albedo *= PAINTED_GEAR_DEPTH, g_styleRimMask = PAINTED_GEAR_RIM;
  if (v_material.w >= 0.0 && !painted) applyWetness(s, v_world, type == 2 ? 0.15 : type == 4 ? 0.3 : type == 10 ? 0.0 : 0.8, false);
  if (painted) {
    s.rough = max(s.rough, type == 4 ? 0.8 : 0.0);
    shadePainted(s, v_world, type == 4 ? PAINTED_SKIN_SOFTNESS : 0.0, direct, ambient);
    if (type >= 1 && type <= 3) tellMaterialsApart(s, type, v_world, ambient);
    if (type == 4 && underwear < 0.5) ambient *= SKIN_IN_SHADE;
    if (type == 4) livingSkin(s, v_world, direct, ambient);
    if (type == 4 && underwear < 0.5) skinGloss(s, lips, v_world, direct, ambient);
    if (flowHair && !stripHair) hairSheen(s, hairTangent, strand, v_world, direct, ambient);
  } else if (type == 4) shadeBody(s, skinNb, underwear, v_world, direct, ambient);
  else if (flowHair) shadeHair(s, hairTangent, hairShiftJitter, v_world, direct, ambient);
  else shadeDetailed(s, v_world, direct, ambient);
  // ---- undercity: anything in the buried works (negative seed: walls always, every instance during a run).
  // No sun or moon reaches it (even with shadows off or beyond the cascades); the sky light is only what
  // seeps down the shafts, warmed by soot and haze; gas and furnace light come from emissives / lights.
  if (v_material.w < 0.0) {
    direct = s.emissive;
    ambient *= vec3(0.5, 0.4, 0.3);
  }
  // ---- end undercity
  if (v_material.w >= 0.0 && !playtestLighting()) {
    Bounce bounce = bounceAt(v_world, s.N);
    ambient += s.albedo * min(bounce.light, vec3(MOST_FIGURE_BOUNCE)) * (s.ao / PI);
    vec3 toEye = normalize(u_camPos.xyz - v_world);
    float lit = (standing >= STANDING_HERO ? 1.0 : 0.6) * (type == 4 ? SKIN_FILL : 1.0);
    lit *= 1.0 - smoothstep(0.15, 0.60, dot(ambient + direct, LUMINANCE) / max(dot(s.albedo, LUMINANCE), 0.04));
    ambient += s.albedo * FIGURE_FILL * (u_figureFill * lit * s.ao * (0.35 + 0.65 * max(dot(s.N, normalize(toEye + vec3(0.0, 0.6, 0.0))), 0.0)));
  }
  direct += styleRim(s.N, v_world) * s.ao;
  direct += figureRim(standing, s.N, v_world);
  // GASLIGHT: lamps after the interior treatment, so gas and furnace lights reach characters underground
  direct += pointLights(v_world, s.N, normalize(u_camPos.xyz - v_world), s.albedo, s.rough, s.metal);  // GASLIGHT
  if (type != 4 && type != 7 && type != 9 && type != 10 && !painted) direct += conceptLight(s, v_world);
  if ((type <= 4 || type == 9 || type == 11) && v_material.y <= 0.01 && !painted) direct += characterFillLight(s, v_world, type);
  if ((type <= 4 || type == 9 || type == 11) && !painted) {
    vec3 nonEmissive = max(direct - s.emissive, vec3(0.0));
    float peak = max(nonEmissive.r, max(nonEmissive.g, nonEmissive.b));
    if (peak > 0.95) {
      float knee = 0.95 + 0.55 * (1.0 - exp(-(peak - 0.95) / 0.55));
      nonEmissive *= knee / peak;
    }
    if (type == 4 && u_weather.w < 0.5 && !playtestLighting()) {
      float shoulder = skinShoulderScale(nonEmissive + ambient);
      nonEmissive *= shoulder;
      ambient *= shoulder;
    }
    direct = nonEmissive + s.emissive;
  }
  if (any(isnan(direct)) || any(isinf(direct))) direct = vec3(0.0);
  if (any(isnan(ambient)) || any(isinf(ambient))) ambient = vec3(0.0);
  o_direct = vec4(clamp(direct, vec3(0.0), vec3(64.0)), type == 4 && underwear < 0.5 ? skinMark(s.albedo) : 1.0);
  o_ambient = vec4(clamp(ambient, vec3(0.0), vec3(16.0)), 1.0);
  o_gbuf = vec4(s.N, s.metal > 0.45 ? -max(s.rough, 0.02) : max(s.rough, 0.02));
  o_vel = (v_hasVel > 0.5 && v_currClip.w > 1e-4 && v_prevClip.w > 1e-4) ? (v_currClip.xy / v_currClip.w - v_prevClip.xy / v_prevClip.w) * 0.5 : vec2(0.0);
}
)";

inline const std::string EMPTY_FS = "#version 450 core\nvoid main() {}\n";

}  // namespace mm::shaders
