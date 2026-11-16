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
  v_uv = a_uv;
  v_albedoRough = i_albedoRough;
  v_material = i_material;
  v_ao = a_color.y;
)" + (shadow ? "  gl_Position = u_lightViewProj * p;\n}\n" : "  gl_Position = u_viewProj * p;\n}\n");
}

inline const std::string DYNAMIC_FS = glsl::HEADER + Heightfield::glsl() + glsl::LIGHTING + R"(
layout(binding = 1) uniform sampler2DArray u_tAlbedo;  // terrain layers (rock = 2) for stone props
layout(binding = 8) uniform sampler2DArray u_tAux;
layout(binding = 5) uniform sampler2DArray u_skinDetail;  // rgb: albedo x0.5, a: eyebrows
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
layout(location = 0) out vec4 o_direct;
layout(location = 1) out vec4 o_ambient;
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
  if (type == 1) {          // woven cloth
    float weave = sin(q.x * 3.0) * sin(q.y * 3.0) * 0.5 + 0.5;
    float fuzz = th_noised(q.xz * 0.7 + q.y).x;
    s.albedo *= 0.82 + 0.18 * weave + 0.1 * fuzz;
    s.rough = clamp(s.rough + 0.1 * fuzz, 0.6, 1.0);
  } else if (type == 2) {   // brushed, scratched metal
    // the brushing fades out before it aliases into bands (it is finer than a pixel beyond ~1 m)
    vec2 bq = vec2(q.x * 0.3, q.y * 4.0);
    float fine = 1.0 - smoothstep(0.3, 0.8, length(fwidth(bq)));
    float brushed = th_noised(bq).x * fine;
    float scratches = smoothstep(0.75, 0.95, th_noised(q.xz * 0.5 + q.y * 2.0).x);
    s.rough = clamp(s.rough + brushed * 0.06 + scratches * 0.2, 0.08, 1.0);
    s.albedo *= 0.94 + 0.06 * brushed - scratches * 0.12;
  } else if (type == 3) {   // leather
    float grain = th_noised(q.xy * 1.3 + q.z).x;
    s.albedo *= 0.85 + 0.15 * grain;
    s.rough = clamp(s.rough + grain * 0.1, 0.35, 0.9);
  } else if (type == 4) {   // skin: soft wrap lighting
    s.translucency = 0.25;
    if (v_detail.x >= 0.0) {  // photo-sourced detail in the body's UVs, tinted by the skin tone; eyebrows on top
      vec4 d = texture(u_skinDetail, vec3(v_uv, v_detail.x));
      s.albedo *= d.rgb * 2.0;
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
  } else if (type == 10) {  // eye: sclera, iris (albedo), pupil, wet cornea
    float r = length(v_uv);
    float iris = smoothstep(0.52, 0.45, r), pupil = smoothstep(0.21, 0.17, r);
    vec3 irisCol = v_albedoRough.rgb * (0.55 + 0.6 * smoothstep(0.12, 0.48, r));
    s.albedo = mix(vec3(0.42, 0.39, 0.36), irisCol, iris) * (1.0 - 0.95 * pupil);
    s.rough = 0.06;
  } else if (type >= 5 && type <= 8) {  // ---- undercity (types 5-8): pump works below the steam city
    // seed: |w| = variant / sub-mode, w < 0 = buried interior. Merged static meshes carry the height
    // above the floor in v_uv.x (soot rises, wet streaks run down).
    bool interior = v_material.w < 0.0;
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
    vec3 direct, ambient;
    shade(s, v_world, direct, ambient);
    if (interior) {
      // buried: no sun or moon reaches the works (even with shadows off or beyond the cascades), and
      // the sky light is only what seeps down the shafts; gas and furnace light comes from the lights
      direct = s.emissive;
      ambient *= vec3(0.5, 0.4, 0.3);  // seeped sky, warmed by soot and gaslight haze
    }
    o_direct = vec4(direct, 1.0);
    o_ambient = vec4(ambient, 1.0);
    return;
  }
  vec3 direct, ambient;
  shade(s, v_world, direct, ambient);
  o_direct = vec4(direct, 1.0);
  o_ambient = vec4(ambient, 1.0);
}
)";

inline const std::string EMPTY_FS = "#version 450 core\nvoid main() {}\n";

}  // namespace mm::shaders
