#pragma once
// Shaders for instanced vegetation (GPU-culled) and dynamic meshes (characters, props).
#include <string>

#include "engine/render/glsl.hpp"
#include "engine/terrain/heightfield.hpp"

namespace mm::shaders {

inline const std::string MESH_INPUTS = R"(
layout(location = 0) in vec3 a_pos;
layout(location = 1) in vec4 a_normal;
layout(location = 2) in vec2 a_uv;
layout(location = 3) in vec4 a_color;   // wind, ao, -, -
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
layout(location = 11) in vec4 i_skin;       // first bone (< 0: rigid), skin detail layer (< 0: none), brow opacity, brow rgb (packed)
layout(location = 12) in uvec4 a_bones;
layout(location = 13) in vec4 a_weights;
layout(location = 14) in vec4 i_lips;       // lipstick rgb (linear), opacity
layout(location = 15) in vec4 i_surface;    // relief layer (< 0: none), tiles per metre | per UV unit, strength, body relief map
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
  v_material = i_material;
  v_ao = a_color.y;
)" + (shadow ? "  gl_Position = u_lightViewProj * p;\n}\n" : "  gl_Position = u_viewProj * p;\n}\n");
}

inline const std::string DYNAMIC_FS = glsl::HEADER + Heightfield::glsl() + glsl::LIGHTING + COTANGENT + R"(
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

// hair card coverage cut: lower on distant mips so thinning strands keep the volume (same in the shadow pass)
float hairCut(vec2 uv) { return mix(0.5, 0.28, clamp(textureQueryLod(u_hair, uv).x * 0.25, 0.0, 1.0)); }
// Kajiya-Kay strand highlight around tangent T (peak 1)
float strandSpec(vec3 T, vec3 H, float e) {
  float th = dot(T, H);
  return smoothstep(-1.0, 0.0, th) * pow(max(1.0 - th * th, 0.0), 0.5 * e);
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
  vec3 q = v_local * 40.0 + v_material.w * 13.0;
  // character relief (bindings 12-14); skin with body UVs tiles it in the UVs instead (type 4 below)
  bool uvRelief = type == 4 && v_detail.x >= 0.0;
  if (v_surface.x >= 0.0 && !uvRelief) {
    vec3 nL = normalize(v_triN) * (gl_FrontFacing ? 1.0 : -1.0);
    surfaceRelief(s, N, nL, v_surface.z);
  }
  // large-scale variation on top (wear, dye, oil): centimetres to decimetres, never finer than a pixel
  vec3 wq = v_tri * 6.0 + v_material.w * 13.0;
  if (type == 1) {          // woven cloth: uneven dye and wear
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
      N = perturb(N, v_world, v_uv, normalize(tn));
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
    float cut = hairCut(v_uv);
    if (v_detail.x < 0.0) discard;  // no hair texture: better no hair than opaque cards
    vec4 h = texture(u_hair, vec3(v_uv, v_detail.x));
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
    o_direct = vec4(direct, cover);
    o_ambient = vec4(ambient, cover);
    return;
  } else if (type == 10) {  // eye: sclera, iris (albedo), pupil, wet cornea
    float r = length(v_uv);
    float iris = smoothstep(0.52, 0.45, r), pupil = smoothstep(0.21, 0.17, r);
    vec3 irisCol = v_albedoRough.rgb * (0.55 + 0.6 * smoothstep(0.12, 0.48, r));
    s.albedo = mix(vec3(0.42, 0.39, 0.36), irisCol, iris) * (1.0 - 0.95 * pupil);
    s.rough = 0.06;
  } else if (type >= 5) {   // ruin stone: baked rock layer, world-space triplanar, cut into blocks
    vec3 bw = pow(abs(N), vec3(4.0));
    bw /= (bw.x + bw.y + bw.z);
    vec3 p = v_world / 2.6;
    vec4 rock = texture(u_tAlbedo, vec3(p.zy, 2.0)) * bw.x + texture(u_tAlbedo, vec3(p.xz, 2.0)) * bw.y + texture(u_tAlbedo, vec3(p.xy, 2.0)) * bw.z;
    float rockAo = texture(u_tAux, vec3(p.zy, 2.0)).x * bw.x + texture(u_tAux, vec3(p.xz, 2.0)).x * bw.y + texture(u_tAux, vec3(p.xy, 2.0)).x * bw.z;
    // paving on top faces, staggered block courses on the sides
    vec2 g = N.y > 0.7 ? v_world.xz / vec2(1.3, 0.9) : vec2((abs(N.x) > abs(N.z) ? v_world.z : v_world.x) / 1.1, v_world.y / 0.55);
    g.x += floor(g.y) * 0.5;
    vec2 f = fract(g), cell = floor(g);
    float joint = smoothstep(0.015, 0.05, min(min(f.x, 1.0 - f.x) * 1.2, min(f.y, 1.0 - f.y) * 0.7));
    float tint = fract(sin(dot(cell, vec2(12.9898, 78.233))) * 43758.5453);
    s.albedo = rock.rgb * v_albedoRough.rgb * 2.0 * (0.82 + 0.3 * tint) * mix(0.35, 1.0, joint);
    s.rough = mix(0.95, rock.a, joint);
    s.ao *= rockAo * mix(0.45, 1.0, joint);
    float moss = smoothstep(0.55, 0.9, N.y) * smoothstep(0.15, 0.55, th_noised(v_world.xz * 0.35).x) * (type == 5 ? 1.0 : 0.0);
    s.albedo = mix(s.albedo, vec3(0.045, 0.065, 0.02), moss * 0.85);
    s.emissive = vec3(0.0);
    float pulse = 0.75 + 0.25 * sin(u_time * 1.7 + v_world.y * 0.6 + v_material.w);
    vec3 glow = v_albedoRough.rgb * v_material.y;
    if (type == 6) {        // rune stone: glyph strokes on every face
      vec2 r = vec2(v_local.x + v_local.z, v_local.y) * vec2(5.0, 7.0);
      vec2 rc = floor(r), rf = fract(r) - 0.5;
      float h = fract(sin(dot(rc, vec2(127.1, 311.7))) * 43758.5453);
      float stroke = h < 0.33 ? abs(rf.x) : h < 0.66 ? abs(rf.x - rf.y * 0.8) : abs(rf.y);
      float glyph = smoothstep(0.08, 0.02, stroke) * step(0.25, h) * step(abs(v_local.x + v_local.z) + 0.05, 0.9);
      s.albedo = rock.rgb * 0.35;
      s.emissive = glow * glyph * pulse;
    } else if (type == 7) { // energy veil (portal, seal)
      vec2 e = v_local.xy * vec2(3.0, 2.0);
      float flow = 0.5 + 0.5 * th_noised(e + vec2(0.0, -u_time * 0.8)).x;
      flow *= 0.6 + 0.4 * th_noised(e * 2.3 + vec2(u_time * 0.5, 0.0)).x;
      s.albedo = vec3(0.02);
      s.rough = 0.2;
      s.emissive = glow * (0.35 + 1.2 * flow * flow) * pulse;
    } else if (type == 8) { // floor rune circle: rings and glyphs around the boss dais
      s.albedo = rock.rgb * (0.82 + 0.3 * tint) * mix(0.35, 1.0, joint);  // plain paving; only the glyphs glow
      float rr = length(v_local.xz) * 2.0;  // 0 centre .. 1 rim
      float a = atan(v_local.z, v_local.x);
      float rings = smoothstep(0.012, 0.0, abs(rr - 0.96)) + smoothstep(0.012, 0.0, abs(rr - 0.84)) + smoothstep(0.01, 0.0, abs(rr - 0.35));
      float seg = fract(a / 6.2831853 * 24.0);
      float glyphs = step(0.86, rr) * step(rr, 0.94) * smoothstep(0.12, 0.04, abs(seg - 0.5) * (0.6 + 0.8 * fract(floor(a * 3.8) * 0.37)));
      s.emissive = glow * (rings + glyphs) * pulse;
    }
  }
  s.N = N;
  vec3 direct, ambient;
  shade(s, v_world, direct, ambient);
  o_direct = vec4(direct, 1.0);
  o_ambient = vec4(ambient, 1.0);
}
)";

inline const std::string EMPTY_FS = "#version 450 core\nvoid main() {}\n";

/** Hair (material 12) as shadow caster: the cards (uv shifted by 8) cut out their strands; other dynamic meshes
 * use EMPTY_FS (depth only). */
inline const std::string DYNAMIC_SHADOW_FS = R"(#version 450 core
layout(binding = 10) uniform sampler2DArray u_hair;
in vec2 v_uv;
flat in vec4 v_material;
flat in vec4 v_detail;
// hair card coverage cut: lower on distant mips so thinning strands keep the volume (same in the shadow pass)
float hairCut(vec2 uv) { return mix(0.5, 0.28, clamp(textureQueryLod(u_hair, uv).x * 0.25, 0.0, 1.0)); }
void main() {
  if (v_uv.x >= 4.0 && (v_detail.x < 0.0 || texture(u_hair, vec3(v_uv, v_detail.x)).a < hairCut(v_uv))) discard;
}
)";

}  // namespace mm::shaders
