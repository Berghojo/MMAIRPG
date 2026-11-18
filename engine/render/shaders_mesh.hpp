#pragma once
// Shaders for instanced vegetation (GPU-culled) and dynamic meshes (characters, props).
#include <string>

#include "engine/render/glsl.hpp"
#include "engine/render/glsl_material.hpp"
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
    s.translucency = (v_flags & 2) != 0 ? 0.75 : 0.0;
  }
  // canopy occlusion (same term as the forest floor): crowns inside a forest see little open sky
  s.ao *= mix(1.0, 0.55, forestDensity(v_world.xz));
  s.N = N;
  vec3 direct, ambient;
  shade(s, v_world, direct, ambient);
  direct += pointLights(v_world, s.N, normalize(u_camPos.xyz - v_world), s.albedo, s.rough, s.metal);  // GASLIGHT
  o_direct = vec4(direct, 1.0);
  o_ambient = vec4(ambient, 1.0);
}
)";

/** Dynamic meshes: per-instance model matrix + material, procedural micro-detail per material type. */
inline std::string dynamicVS(bool shadow) {
    return glsl::HEADER + MESH_INPUTS + R"(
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
layout(location = 15) in vec4 i_surface;    // relief layer (< 0: none), tiles per metre | per UV unit, strength, body relief map (< 0: piece colours)
layout(std430, binding = 4) readonly buffer Bones { mat4 u_bones[]; };
uniform mat4 u_lightViewProj;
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
out float v_beard;  // beard density on skin (vertex byte r, game::beardShadow)
out vec3 v_tri;    // bind-space position in metres (triplanar relief sticks to the animated surface)
out vec3 v_triN;   // bind-space normal (unnormalised)
out vec3 v_axisX;  // world directions of the bind-space x and y axes
out vec3 v_axisY;
flat out vec4 v_surface;
void main() {
  uint brow = uint(i_skin.w);
  vec3 browCol = vec3(brow & 255u, (brow >> 8) & 255u, (brow >> 16) & 255u) / 255.0;
  v_detail = vec4(i_skin.y, i_skin.z, 0.0, 0.0);
  v_browCol = browCol * browCol;
  v_lips = i_lips;
  mat4 m = mat4(i_m0, i_m1, i_m2, i_m3);
  if (i_skin.x >= 0.0) {   // linear blend skinning
    int b = int(i_skin.x + 0.5);
    m = u_bones[b + int(a_bones.x)] * a_weights.x + u_bones[b + int(a_bones.y)] * a_weights.y +
        u_bones[b + int(a_bones.z)] * a_weights.z + u_bones[b + int(a_bones.w)] * a_weights.w;
  }
  vec4 p = m * vec4(a_pos, 1.0);
  v_world = p.xyz;
  v_normal = normalize(mat3(m) * a_normal.xyz);
  v_local = a_pos;
  // rigid parts may be scaled unit meshes (boxes, cylinders): measure their bind space in metres
  vec3 axisLen = max(vec3(length(m[0].xyz), length(m[1].xyz), length(m[2].xyz)), vec3(1e-6));
  bool rigid = i_skin.x < 0.0;
  v_tri = rigid ? a_pos * axisLen : a_pos;
  v_triN = rigid ? a_normal.xyz / axisLen : a_normal.xyz;
  v_axisX = m[0].xyz / axisLen.x;
  v_axisY = m[1].xyz / axisLen.y;
  v_surface = i_surface;
  v_uv = a_uv;
  v_albedoRough = i_albedoRough;
  // piece colour (DynamicInstance::pieceColours): vertex byte g = piece, colour packed as 3x8 bit sqrt(linear) + 1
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
  v_beard = a_color.z;
)" + (shadow ? "  gl_Position = u_lightViewProj * p;\n}\n" : "  gl_Position = u_viewProj * p;\n}\n");
}

inline const std::string DYNAMIC_FS = glsl::HEADER + Heightfield::glsl() + glsl::LIGHTING + glsl::MATERIAL + COTANGENT + R"(
layout(binding = 1) uniform sampler2DArray u_tAlbedo;  // terrain layers (rock = 2) for stone props
layout(binding = 8) uniform sampler2DArray u_tAux;
layout(binding = 5) uniform sampler2DArray u_skinDetail;  // rgb: albedo x0.5, a: eyebrows
layout(binding = 11) uniform sampler2DArray u_skinNormal; // body relief per skin detail layer: tangent xy
layout(binding = 12) uniform sampler2DArray u_cAlbedo;    // character relief (game::CharacterLayer): albedo multiplier x0.5, roughness offset + 0.5
layout(binding = 13) uniform sampler2DArray u_cNormal;    // tangent xy
layout(binding = 14) uniform sampler2DArray u_cAux;       // ao, height
layout(binding = 10) uniform sampler2DArray u_hair;  // hair cards: r strand luminance (mean 0.5), gb root->tip in uv, a coverage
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
in float v_beard;
in vec3 v_tri;
in vec3 v_triN;
in vec3 v_axisX;
in vec3 v_axisY;
flat in vec4 v_surface;
layout(location = 0) out vec4 o_direct;
layout(location = 1) out vec4 o_ambient;

vec3 unpackTangent(vec2 t, float strength) {
  t = (t * 2.0 - 1.0) * strength;
  return vec3(t, sqrt(max(1.0 - dot(t, t), 0.0)));
}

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
  if (layer == 1.0 || layer == 2.0) {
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
  tX.x *= sg.x;
  tY.x *= sg.y;
  tZ.x *= -sg.z;
  tX = vec3(tX.xy + nL.zy, abs(tX.z) * nL.x);
  tY = vec3(tY.xy + nL.xz, abs(tY.z) * nL.y);
  tZ = vec3(tZ.xy + nL.xy, abs(tZ.z) * nL.z);
  vec3 nP = normalize(tX.zyx * w.x + tY.xzy * w.y + tZ.xyz * w.z);
  // bind space -> world: rotate the perturbation (nP - nL) with the instance's axes
  vec3 ax = normalize(v_axisX), ay = normalize(v_axisY - ax * dot(ax, v_axisY));
  mat3 R = mat3(ax, ay, cross(ax, ay));
  N = normalize(N + R * (nP - nL));
  s.albedo *= a.rgb * 2.0;
  // The bake leaves roughness offsets without Toksvig (the base roughness is only known here): widen the
  // lobe by the normal variance across the pixel footprint instead (Kaplanyan-style specular AA).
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
// Worn edges and grimy cavities as in the concept art: metal rubbed bright on convex edges, oxidised and black in
// the recesses; leather and cloth scuffed lighter on edges, dirt in the folds. Wear is broken up by noise.
void conceptWear(inout Surface s, int type, float curv) {
  float n = 0.5 + 0.5 * th_noised(v_tri.xy * 9.0 + v_tri.z * 7.0 + abs(v_material.w) * 3.1).x;
  float edge = smoothstep(5.0, 25.0, curv) * smoothstep(0.25, 0.65, n);
  float cavity = clamp(smoothstep(-4.0, -20.0, curv) + (1.0 - v_ao) * 1.5, 0.0, 1.0);
  if (type == 2) {
    // blackened iron is not black to a mirror: an oxide film keeps f0 at ~0.1 (brownish), so dark armour catches
    // highlights; luminance floor only, brass and copper keep their hue
    const vec3 LW = vec3(0.2126, 0.7152, 0.0722);
    float lm = dot(s.albedo, LW);
    if (s.metal > 0.5 && lm < 0.1) s.albedo = mix(vec3(0.11, 0.095, 0.08), s.albedo * (0.1 / max(lm, 1e-3)), lm / 0.1);
    lm = max(dot(s.albedo, LW), 1e-3);
    s.albedo = mix(s.albedo, min(s.albedo * max(1.7, 0.45 / lm), vec3(1.0)), edge);  // rubbed bright, same hue
    s.rough = mix(s.rough, max(s.rough * 0.45, 0.1), edge);
    s.albedo *= mix(1.0, 0.4, cavity);
    s.rough = mix(s.rough, 0.85, cavity * 0.6);
  } else {
    s.albedo = mix(s.albedo, s.albedo * 1.4 + 0.015, edge * 0.7);
    s.rough = min(s.rough + 0.1 * edge, 1.0);
    s.albedo *= mix(1.0, 0.6, cavity);
  }
}
// Light from the hazy air around a figure (the concept art's warm rim and golden metal): a Fresnel rim from the
// haze, tinted by the albedo on metal, and warm instead of blue sky reflections on metal. Added to direct (no SSAO).
vec3 conceptLight(Surface s, vec3 wp) {
  vec3 V = normalize(u_camPos.xyz - wp);
  float nv = clamp(dot(s.N, V), 0.0, 1.0);
  float env = dot(skyRadiance(vec3(0.0, 1.0, 0.0), 3.0), vec3(0.2126, 0.7152, 0.0722)) * u_misc.x * u_fog.w;
  if (v_material.w < 0.0) env *= 0.35;  // buried works: only furnace glow and lamps
  vec3 warm = vec3(1.0, 0.7, 0.42) * env;
  float rim = pow(1.0 - nv, 3.0) * (0.6 + 0.4 * s.ao);
  vec3 tint = mix(vec3(0.5), s.albedo * max(1.6, 0.5 / max(dot(s.albedo, vec3(0.2126, 0.7152, 0.0722)), 1e-3)), s.metal);
  vec3 metalFill = s.albedo * s.metal * (0.25 + 0.25 * clamp(s.N.y, 0.0, 1.0)) * (1.0 - s.rough * 0.5);
  return warm * (tint * rim + metalFill) * s.ao;
}

// hair card coverage cut: lower on distant mips so thinning strands keep the volume (same in the shadow pass)
float hairCut(vec2 uv) { return mix(0.5, 0.28, clamp(textureQueryLod(u_hair, uv).x * 0.25, 0.0, 1.0)); }
// Kajiya-Kay strand highlight around tangent T (peak 1)
float strandSpec(vec3 T, vec3 H, float e) {
  float th = dot(T, H);
  return smoothstep(-1.0, 0.0, th) * pow(max(1.0 - th * th, 0.0), 0.5 * e);
}
// Beard cards (game/content/humanbeard, u = 16 + 2 * card seed + across, v root 0 .. tip 1): procedural strands.
// Returns hair-texture channels: r strand luminance (mean ~0.5), gb root->tip direction in uv (+v), a coverage.
// Two staggered layers of 9 strands cover ~2/3 of a card: the stubble shows through, no solid shards.
// CPU twin: beardStrands() in tools/charview/main.cpp (keep both in sync).
vec4 beardStrands(vec2 uv) {
  float cardSeed = floor((uv.x - 16.0) * 0.5);
  vec2 cu = vec2(uv.x - 16.0 - cardSeed * 2.0, uv.y);
  // strands near the card's sides end early and thin out, so a card has no straight outline
  float side = smoothstep(0.0, 0.45, 1.0 - abs(cu.x * 2.0 - 1.0));
  float cover = 0.0, tone = 0.5;
  for (int layer = 0; layer < 2; ++layer) {
    float x = cu.x * 9.0 + float(layer) * 0.37;
    float id = floor(x) + cardSeed * 11.0 + float(layer) * 31.0;
    float h = fract(sin(id * 12.9898) * 43758.5453), h2 = fract(h * 91.7);
    float c = fract(x) - 0.5 - (h - 0.5) * 0.5 - cu.y * cu.y * (h2 - 0.5) * 1.1;  // strands wander and curl
    float w = 0.2 * (1.0 - 0.7 * cu.y);                                            // tapering to the tip
    float len = (0.4 + 0.6 * fract(h * 7.31)) * (0.45 + 0.55 * side);              // uneven ends
    float on = step(abs(c), w) * step(cu.y, len) * step(h2, 0.35 + 0.65 * side);
    if (on > cover) tone = h;
    cover = max(cover, on);
  }
  return vec4(0.3 + 0.4 * tone, 0.5, 1.0, cover);
}
void main() {
  vec3 N = normalize(v_normal);
  if (!gl_FrontFacing) N = -N;
  Surface s;
  s.albedo = v_albedoRough.rgb;
  s.rough = v_albedoRough.a;
  s.metal = v_material.x;
  s.ao = v_ao;
  s.N = N;
  s.translucency = 0.0;
  s.emissive = v_albedoRough.rgb * v_material.y;
  int type = int(v_material.z + 0.5);
  bool concept = u_fogTint.w > 0.5;  // CONCEPT
  float curv = concept ? surfaceCurvature(N) : 0.0;
  // |seed|: a negative seed only marks the buried interior (undercity), it must not shift the pattern
  vec3 q = v_local * 40.0 + abs(v_material.w) * 13.0;
  // character relief (bindings 12-14); skin with body UVs tiles it in the UVs instead (type 4 below)
  bool uvRelief = type == 4 && v_detail.x >= 0.0;
  vec3 skinNb = N;  // HIRES: skin scatter normal (geometry + a little macro relief, no pores)
  if (v_surface.x >= 0.0 && !uvRelief) {
    vec3 nL = normalize(v_triN) * (gl_FrontFacing ? 1.0 : -1.0);
    surfaceRelief(s, N, nL, v_surface.z);
  }
  // large-scale variation on top (wear, dye, oil): centimetres to decimetres, never finer than a pixel
  vec3 wq = v_tri * 6.0 + abs(v_material.w) * 13.0;
  if (type == 9 && v_uv.x >= 12.0) {  // beard cards on a sculpted-hair slot: procedural strands, plain shading
#ifdef HAIR_FRINGE
    discard;
#endif
    vec4 bs = beardStrands(v_uv);
    if (bs.a < 0.5) discard;
    s.albedo *= 0.5 + bs.r;
    s.ao *= mix(0.6, 1.0, v_uv.y - floor(v_uv.y));
    s.rough = clamp(s.rough + 0.1 * bs.r, 0.35, 0.9);
    s.translucency = 0.15;
  } else if (type == 1) {          // woven cloth: uneven dye and wear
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
  } else if (type == 4) {   // skin: soft wrap lighting
    s.translucency = 0.25;
    if (v_beard > 0.004) {  // stubble under a beard (game::beardShadow), in the brow colour: gaps read as hair
      float st = clamp(v_beard * 1.3, 0.0, 1.0) * (0.75 + 0.2 * (0.5 + 0.5 * th_noised(v_tri.xy * 260.0 + v_tri.z * 190.0).x));
      s.albedo = mix(s.albedo, v_browCol * 0.6 + 0.003, st);
      s.rough = mix(s.rough, 0.75, st);
      s.translucency *= 1.0 - 0.8 * st;
    }
    if (v_detail.x >= 0.0) {  // photo-sourced detail in the body's UVs, tinted by the skin tone; eyebrows on top
      vec4 d = texture(u_skinDetail, vec3(v_uv, v_detail.x));
      s.albedo *= d.rgb * 2.0;
      // relief: creases and wrinkles from the photo (binding 11) + tiled pores (binding 13), in the UVs' tangent frame
      vec3 tn = vec3(0.0, 0.0, 1.0);
      if (v_surface.w > 0.0) {
        // fade the macro relief once a texel is far below a pixel: it is folded into the shading normal anyway
        float lod = textureQueryLod(u_skinNormal, v_uv).x;
        tn = unpackTangent(texture(u_skinNormal, vec3(v_uv, v_detail.x)).xy, 1.0 - 0.5 * smoothstep(3.0, 7.0, lod));
      }
      if (v_surface.x >= 0.0) {
        vec3 pq = vec3(v_uv * v_surface.y, v_surface.x);
        vec3 tp = unpackTangent(texture(u_cNormal, pq).xy, v_surface.z);
        vec4 pa = texture(u_cAlbedo, pq);
        tn = vec3(tn.xy + tp.xy, tn.z);  // UDN blend
        s.albedo *= mix(vec3(1.0), pa.rgb * 2.0, 0.6);
        s.rough = clamp(s.rough + (pa.a - 0.5) * 0.6, 0.2, 1.0);
      }
      vec3 Nmacro = perturb(N, v_world, v_uv, normalize(vec3(tn.xy * 0.35, tn.z)));  // HIRES
      N = perturb(N, v_world, v_uv, normalize(tn));
      skinNb = Nmacro;
      float brow = smoothstep(0.02, 0.4, d.a) * v_detail.y;  // strokes are 3-5 texels wide: filtering thins them
      s.albedo = mix(s.albedo, v_browCol, clamp(brow, 0.0, 1.0));
      s.rough = mix(s.rough, 0.7, brow);
      if (v_lips.a > 0.0) {   // lipstick on the lip mask of the shared layer
        float lip = texture(u_skinDetail, vec3(v_uv, float(textureSize(u_skinDetail, 0).z - 1))).r * v_lips.a;
        s.albedo = mix(s.albedo, v_lips.rgb * (0.6 + 0.8 * d.rgb), lip);
        s.rough = mix(s.rough, 0.3, lip);
      }
    } else {
      s.albedo *= 0.95 + 0.05 * th_noised(q.xy * 2.0).x;
    }
  } else if (type == 9 && v_detail.x >= 0.0) {  // eyelash cards: strands cut out of the detail layer
    if (texture(u_skinDetail, vec3(v_uv, v_detail.x)).a < 0.35) discard;
    s.translucency = 0.15;
  } else if (type == 9) {   // hair: fine streaks along the strands, clumps, a little sheen
    float streak = th_noised(vec2((v_local.x + v_local.z) * 260.0, v_local.y * 12.0)).x;
    float clump = th_noised(vec2((v_local.x - v_local.z) * 55.0, v_local.y * 4.0)).x;
    s.albedo *= 0.72 + 0.28 * streak + 0.18 * clump;
    s.rough = clamp(s.rough + 0.12 * streak, 0.25, 0.9);
    s.translucency = 0.15;
  } else if (type == 11) {  // short fur: strands combed downwards, dark roots between tufts, soft sheen at grazing angles
    float strand = th_noised(vec2((v_local.x + v_local.z) * 420.0, v_local.y * 30.0)).x;
    float tuft = th_noised(vec2((v_local.x - v_local.z) * 90.0, v_local.y * 22.0)).x;
    float fine = 1.0 - smoothstep(0.3, 0.8, length(fwidth(v_local.xy * 420.0)));  // fade before it aliases
    s.albedo *= mix(1.0, 0.7 + 0.3 * strand, fine) * (0.82 + 0.25 * tuft);
    float rim = 1.0 - abs(dot(N, normalize(u_camPos.xyz - v_world)));
    s.albedo += v_albedoRough.rgb * 0.35 * rim * rim;
    s.rough = clamp(s.rough + 0.1 * strand, 0.6, 1.0);
    s.translucency = 0.2;
  } else if (type == 12 && v_uv.x < 4.0) {  // sculpted facial hair next to hair cards: streaks as type 9
#ifdef HAIR_FRINGE
    discard;
#endif
    float streak = th_noised(vec2((v_local.x + v_local.z) * 260.0, v_local.y * 12.0)).x;
    s.albedo *= 0.72 + 0.28 * streak;
    s.rough = clamp(s.rough + 0.12 * streak, 0.25, 0.9);
    s.translucency = 0.15;
  } else if (type == 12) {  // hair cards (MakeHuman proxies, uv shifted by 8): strand texture, two shifted lobes + transmission
    // screen derivatives before any discard: they are undefined once neighbouring fragments are gone
    vec3 dp1 = dFdx(v_world), dp2 = dFdy(v_world);
    vec2 du1 = dFdx(v_uv), du2 = dFdy(v_uv);
    bool beard = v_uv.x >= 12.0;  // procedural beard cards (opaque cut only, no fringe pass)
    float cut = beard ? 0.5 : hairCut(v_uv);
#ifdef HAIR_FRINGE
    if (beard) discard;
#endif
    if (v_detail.x < 0.0 && !beard) discard;  // no hair texture: better no hair than opaque cards
    vec4 h = beard ? beardStrands(v_uv) : texture(u_hair, vec3(v_uv, v_detail.x));
#ifdef HAIR_FRINGE
    // second, blended pass: the thin strand ends below the opaque cut, so the hairline fades out
    if (h.a >= cut || h.a < 0.08) discard;
    float cover = smoothstep(0.08, cut, h.a);
#else
    if (h.a < cut) discard;
    float cover = 1.0;
#endif
    // strand tangent: the texture's uv direction mapped to world space through the screen derivatives
    float det = du1.x * du2.y - du1.y * du2.x;
    det = det < 0.0 ? min(det, -1e-14) : max(det, 1e-14);
    vec2 f = h.gb * 2.0 - 1.0;
    vec3 T = ((dp1 * du2.y - dp2 * du1.y) * f.x + (dp2 * du1.x - dp1 * du2.x) * f.y) / det;
    T = dot(T, T) > 1e-20 ? normalize(T) : vec3(0.0, -1.0, 0.0);
    vec3 Nv = N;                         // volume normal (outwards from the head), shared by both card sides
    // the comb direction: down along the volume (smooth, gives the ring highlight), bent by the strands; on the
    // crown, where it vanishes, the strand direction takes over
    vec3 comb = vec3(0.0, -1.0, 0.0) - Nv * -Nv.y;
    float cl = length(comb);
    T = normalize(comb + T * (dot(T, comb) < 0.0 ? -1.0 : 1.0) * mix(0.6, 0.12, cl));
    vec3 V = normalize(u_camPos.xyz - v_world), L = u_sunDir.xyz, H = normalize(L + V);
    vec3 col = v_albedoRough.rgb * h.r * 2.0;   // strand luminance around the hair colour
    float ao = v_ao;
    // lobes: R (white, shifted towards the tip) and TRT (hair colour, shifted towards the root, broader, sparkling)
    float jitter = (h.r - 0.5) * 0.25;
    float rough = v_albedoRough.a;
    float a = max(rough * rough, 0.02);
    float e1 = 2.0 / (a * a) - 2.0, e2 = e1 * 0.2;
    float r1 = strandSpec(normalize(T + Nv * (0.1 + jitter)), H, e1);
    float r2 = strandSpec(normalize(T - Nv * (0.15 - jitter)), H, e2);
    float sparkle = 0.6 + 0.8 * h.r;
    float NoL = dot(Nv, L);
    float viewDepth = dot(v_world - u_camPos.xyz, -vec3(u_view[0][2], u_view[1][2], u_view[2][2]));
    float sh = shadowFactor(v_world, Nv, viewDepth);
    float wrap = clamp((NoL + 0.4) / 1.4, 0.0, 1.0);
    float lit = clamp(NoL * 2.0 + 0.6, 0.0, 1.0);  // highlights fade on the dark side of the head
    // weights stay low: the comb aligns the lobes over large areas, and strong lobes read as grey plastic
    vec3 spec = (vec3(0.02) * r1 * (0.4 + h.r) + col * 0.3 * r2 * sparkle) * lit;
    // TT: light through the hair towards the eye when it is backlit (soft, partly past the self-shadow)
    float back = pow(clamp(dot(-L, V), 0.0, 1.0), 6.0);
    vec3 tt = col * back * 1.2 * (0.35 + 0.65 * sh) * clamp(1.0 - abs(dot(T, L)), 0.0, 1.0);
    vec3 direct = ((col / 3.14159265 * wrap + spec) * sh + tt) * u_sunColor.rgb * mix(1.0, ao, 0.6);
    direct += v_albedoRough.rgb * v_material.y;  // hit flash
    // ambient: hair colour from the sky plus the uncoloured surface reflection (Fresnel, like shade())
    vec3 irradiance = skyRadiance(Nv, 5.0) * u_fog.w;
    vec3 R = reflect(-V, Nv);
    // (blurred and halved: the fibres scatter it, and the smooth volume normal would mirror the sky like a shell)
    float envRough = max(rough, 0.55);
    vec3 pre = skyRadiance(R, envRough * 6.0) * u_fog.w * clamp(1.0 + dot(R, vec3(0.0, 1.0, 0.0)), 0.0, 1.0);
    vec2 brdf = envBRDF(max(dot(Nv, V), 1e-4), envRough);
    vec3 ambient = (col * irradiance + pre * (0.04 * brdf.x + brdf.y) * 0.5) * ao;
    if (v_material.w < 0.0) {  // undercity interior, as at the common output below (this branch returns early)
      direct = v_albedoRough.rgb * v_material.y;
      ambient *= vec3(0.5, 0.4, 0.3);
    }
    // GASLIGHT: lamps on the hair (volume normal, broad lobe), after the interior treatment as at the common output
    direct += pointLights(v_world, Nv, V, col, max(rough, 0.45), 0.0) * mix(1.0, ao, 0.6);
    o_direct = vec4(direct, cover);
    o_ambient = vec4(ambient, cover);
    return;
  } else if (type == 10) {  // eye: sclera, iris (albedo), pupil, wet cornea
    float r = length(v_uv);
    float iris = smoothstep(0.52, 0.45, r), pupil = smoothstep(0.21, 0.17, r);
    vec3 irisCol = v_albedoRough.rgb * (0.55 + 0.6 * smoothstep(0.12, 0.48, r));
    s.albedo = mix(vec3(0.42, 0.39, 0.36), irisCol, iris) * (1.0 - 0.95 * pupil);
    s.rough = 0.06;
  } else if (type >= 5 && type <= 8) {  // ---- undercity (types 5-8): pump works below the steam city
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
    if (type == 5) {        // brick walls and vaults, stone flags on the floor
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
  if (concept && type >= 1 && type <= 3) conceptWear(s, type, curv);  // CONCEPT
  s.N = N;
  vec3 direct, ambient;
  // GASLIGHT: weather wetness; the buried works (negative seed) stay dry of rain, they have their own seepage
  if (v_material.w >= 0.0) applyWetness(s, v_world, type == 2 ? 0.15 : type == 4 ? 0.3 : type == 10 ? 0.0 : 0.8, false);
  if (type == 4) shadeSkin(s, skinNb, v_world, direct, ambient);  // HIRES: dual-lobe skin, scatter on skinNb
  else shade(s, v_world, direct, ambient);
  // ---- undercity: anything in the buried works (negative seed: walls always, every instance during a run).
  // No sun or moon reaches it (even with shadows off or beyond the cascades); the sky light is only what
  // seeps down the shafts, warmed by soot and haze; gas and furnace light come from emissives / lights.
  if (v_material.w < 0.0) {
    direct = s.emissive;
    ambient *= vec3(0.5, 0.4, 0.3);
  }
  // ---- end undercity
  // GASLIGHT: lamps after the interior treatment, so gas and furnace lights reach characters underground
  direct += pointLights(v_world, s.N, normalize(u_camPos.xyz - v_world), s.albedo, s.rough, s.metal);  // GASLIGHT
  if (concept && type != 7 && type != 10) direct += conceptLight(s, v_world);  // CONCEPT (not glow props, eyes)
  o_direct = vec4(direct, 1.0);
  o_ambient = vec4(ambient, 1.0);
}
)";

inline const std::string EMPTY_FS = "#version 450 core\nvoid main() {}\n";

/** Hair (material 12) as shadow caster: the cards (uv shifted by 8) cut out their strands, beard cards (u >= 12)
 * cast none; other dynamic meshes use EMPTY_FS (depth only). */
inline const std::string DYNAMIC_SHADOW_FS = R"(#version 450 core
layout(binding = 10) uniform sampler2DArray u_hair;
in vec2 v_uv;
flat in vec4 v_material;
flat in vec4 v_detail;
// hair card coverage cut: lower on distant mips so thinning strands keep the volume (same in the shadow pass)
float hairCut(vec2 uv) { return mix(0.5, 0.28, clamp(textureQueryLod(u_hair, uv).x * 0.25, 0.0, 1.0)); }
void main() {
  if (v_uv.x >= 12.0) discard;  // procedural beard cards: too fine to matter in the shadow map
  if (v_uv.x >= 4.0 && (v_detail.x < 0.0 || texture(u_hair, vec3(v_uv, v_detail.x)).a < hairCut(v_uv))) discard;
}
)";

}  // namespace mm::shaders
