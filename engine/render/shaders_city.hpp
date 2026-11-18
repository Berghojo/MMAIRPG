#pragma once
// Shaders for the steam city's instanced static props (engine/render/static_props).
// Bindings: SSBO 10 = instances (3 affine rows + params), texture units 16/17/18 = city albedo+rough /
// normal / AO+height arrays (layers: game::CityLayer). Vertex flags: game::CityFlags (buildings.hpp).
#include <string>

#include "engine/render/glsl.hpp"
#include "engine/render/shaders_mesh.hpp"
#include "engine/terrain/heightfield.hpp"

namespace mm::shaders {

inline std::string cityVS(bool shadow) {
    return glsl::HEADER + MESH_INPUTS + R"(
layout(location = 5) in uint i_index;
struct CityInst { vec4 r0; vec4 r1; vec4 r2; vec4 params; };
layout(std430, binding = 10) readonly buffer CityInstances { CityInst cityInst[]; };
uniform mat4 u_lightViewProj;
out vec3 v_world;
out vec3 v_normal;
out vec2 v_uv;
out vec4 v_extra;   // tint rgb (or the window rect of CF_PROCWIN quads)
out float v_ao;
flat out int v_flags;
flat out float v_layer;
flat out vec4 v_params;
void main() {
  CityInst it = cityInst[i_index];
  vec4 p = vec4(a_pos, 1.0);
  vec3 wp = vec3(dot(it.r0, p), dot(it.r1, p), dot(it.r2, p));
  mat3 M = mat3(it.r0.x, it.r1.x, it.r2.x, it.r0.y, it.r1.y, it.r2.y, it.r0.z, it.r1.z, it.r2.z);
  mat3 cof = mat3(cross(M[1], M[2]), cross(M[2], M[0]), cross(M[0], M[1]));  // normal matrix up to scale
  v_world = wp;
  v_normal = normalize(cof * a_normal.xyz);
  int flags = int(a_misc.y + 0.5);
  v_uv = (flags & 8) != 0 ? a_uv * length(M[0]) : a_uv;
  v_extra = vec4(a_color.zw, a_misc.zw / 255.0);
  v_ao = a_color.y;
  v_flags = flags;
  v_layer = it.params.w >= 0.0 ? it.params.w : a_misc.x;
  v_params = it.params;
)" + (shadow ? "  gl_Position = u_lightViewProj * vec4(wp, 1.0);\n}\n" : "  gl_Position = u_viewProj * vec4(wp, 1.0);\n}\n");
}

inline const std::string CITY_FS = glsl::HEADER + Heightfield::glsl() + glsl::LIGHTING + COTANGENT + R"(
layout(binding = 16) uniform sampler2DArray u_cAlbedo;
layout(binding = 17) uniform sampler2DArray u_cNormal;
layout(binding = 18) uniform sampler2DArray u_cAux;  // ambient occlusion, height
in vec3 v_world;
in vec3 v_normal;
in vec2 v_uv;
in vec4 v_extra;
in float v_ao;
flat in int v_flags;
flat in float v_layer;
flat in vec4 v_params;
layout(location = 0) out vec4 o_direct;
layout(location = 1) out vec4 o_ambient;

// world metres per texture tile: brick, cobble, iron, brass, slate, glass, planks, stone
const float CITY_TILE_METRES[8] = float[](2.0, 1.5, 2.0, 1.0, 2.0, 1.0, 2.0, 2.0);
uniform float u_cityTile[8];  // HIRES scans: real tile size per layer (scan_city_tiles.txt), 0 = the default above
const vec3 GAS = vec3(4.0, 2.6, 1.15);      // gas mantle through soot glass
const vec3 INTERIOR = vec3(0.75, 0.42, 0.16);  // lamp-lit room behind a window

float h11(float n) { return fract(sin(n * 91.345 + 7.13) * 43758.5453); }
vec3 paint(float seed) {
  int k = int(h11(seed * 17.0) * 7.0);
  if (k == 0) return vec3(0.32, 0.06, 0.05);   // oxblood
  if (k == 1) return vec3(0.07, 0.17, 0.11);   // bottle green
  if (k == 2) return vec3(0.07, 0.09, 0.16);   // navy
  if (k == 3) return vec3(0.42, 0.3, 0.09);    // ochre
  if (k == 4) return vec3(0.05, 0.05, 0.05);   // black lacquer
  if (k == 5) return vec3(0.5, 0.45, 0.36);    // cream
  return vec3(0.22, 0.12, 0.07);               // varnished wood
}
vec3 brickTone(float seed) {
  int k = int(h11(seed * 31.0) * 5.0);
  if (k == 0) return vec3(1.0);
  if (k == 1) return vec3(0.78, 0.7, 0.72);    // brown-purple
  if (k == 2) return vec3(1.15, 1.0, 0.85);    // warm orange
  if (k == 3) return vec3(0.62, 0.6, 0.62);    // smoke-blackened
  return vec3(1.3, 1.25, 1.1);                 // yellow stock brick
}

void main() {
  vec3 N = normalize(v_normal);
  if (!gl_FrontFacing) N = -N;
  styleBegin(N, v_world);  // ART DIRECTION
  int layer = clamp(int(v_layer + 0.5), 0, 7);
  float tile = u_cityTile[layer] > 0.0 ? u_cityTile[layer] : CITY_TILE_METRES[layer];
  vec3 an = abs(N);
  vec2 uv;
  if ((v_flags & 8) != 0) uv = v_uv / tile;
  else if (an.y > max(an.x, an.z)) uv = v_world.xz / tile;
  else if (an.x > an.z) uv = vec2(v_world.z * sign(N.x), v_world.y) / tile;
  else uv = vec2(-v_world.x * sign(N.z), v_world.y) / tile;
  uv += vec2(h11(v_params.y) * 0.37, 0.0) * float(layer == 0);  // buildings do not share brick seams

  vec4 a = styleTex(u_cAlbedo, vec3(uv, layer));  // ART DIRECTION: albedo detail
  g_styleEdgeMask = layer == 3 ? 1.0 : layer == 2 ? 0.8 : 0.25;  // brass, iron, the rest
  vec4 nm = texture(u_cNormal, vec3(uv, layer));
  vec4 aux = texture(u_cAux, vec3(uv, layer));
  vec2 t = nm.xy * 2.0 - 1.0;
  vec3 Np = perturb(N, v_world, uv, vec3(t, sqrt(max(1.0 - dot(t, t), 0.0))));

  Surface s;
  s.albedo = a.rgb;
  s.rough = a.a;
  s.metal = 0.0;
  s.ao = aux.x * v_ao;
  s.translucency = 0.0;
  s.emissive = vec3(0.0);
  bool procwin = (v_flags & 64) != 0;
  if (!procwin) s.albedo *= v_extra.rgb;
  if ((v_flags & 128) != 0) s.albedo *= paint(v_params.y) * 2.2;
  if (layer == 0) s.albedo *= brickTone(v_params.y);
  // macro variation breaks up the texture tiling (cobbled squares, long walls)
  float macro = th_noised(v_world.xz * 0.045 + vec2(v_world.y * 0.03, 0.0)).x;
  s.albedo *= 0.88 + 0.22 * macro;
  if (layer == 3) {  // brass: tarnished and less saturated, verdigris blooms and soot (decades of coal smoke)
    float l = dot(s.albedo, vec3(0.3, 0.59, 0.11));
    s.albedo = mix(vec3(l), s.albedo, 0.4) * 0.8;
    float patina = smoothstep(0.15, 0.65, th_noised(v_world.xz * 1.3 + vec2(v_world.y * 0.8, 0.0)).x);
    s.albedo = mix(s.albedo, vec3(0.13, 0.21, 0.17), patina * 0.5);
    s.rough = mix(s.rough, 0.75, patina * 0.7);
    float grime = smoothstep(-0.3, 0.6, th_noised(v_world.xz * 0.5 + vec2(0.0, v_world.y * 0.35)).x);
    s.albedo *= 1.0 - 0.45 * grime;
    s.rough = mix(s.rough, 0.65, grime * 0.4);
    s.metal = 1.0 - smoothstep(0.4, 0.6, s.rough);  // bare brass vs verdigris and grime
  }
  if (layer == 2) s.metal = 0.6 * (1.0 - smoothstep(0.6, 0.85, s.rough)); // iron vs rust

  float ground = u_plateauParam.x;
  float dusk = smoothstep(0.05, 0.5, u_misc.y);
  bool lit = mod(floor(v_params.z + 0.5), 2.0) > 0.5;
  bool glass = (v_flags & 16) != 0;

  // distant facades: the window is drawn from the rect in the vertex data
  if (procwin) {
    vec2 q = v_uv;
    vec4 r = v_extra;
    float inX = step(r.x, q.x) * step(q.x, r.z), inY = step(r.y, q.y) * step(q.y, r.w);
    if (inX * inY > 0.5) {
      vec2 w = fwidth(q) * 1.5;
      float frame = 1.0 - (smoothstep(0.0, w.x + 0.02, q.x - r.x) * smoothstep(0.0, w.x + 0.02, r.z - q.x) *
                           smoothstep(0.0, w.y + 0.015, q.y - r.y) * smoothstep(0.0, w.y + 0.015, r.w - q.y));
      s.albedo = mix(vec3(0.03, 0.035, 0.035), vec3(0.04, 0.035, 0.03), frame);
      s.rough = mix(0.15, 0.8, frame);
      s.ao = 1.0;
      Np = N;
      glass = frame < 0.5;
    }
  }
  if (glass) {
    s.metal = 0.0;
    Np = normalize(mix(N, Np, 0.3));
    if (lit) {
      // a warm room behind the pane, varying per window, from dusk on
      float var = 0.55 + 0.45 * h11(v_params.y * 7.0 + floor(v_world.y / 3.5));
      s.emissive += INTERIOR * var * dusk * (0.75 + 0.25 * aux.x);
    }
  }
  if ((v_flags & 32) != 0) {
    float flick = 0.9 + 0.1 * sin(u_time * 11.0 + v_params.y * 60.0) * sin(u_time * 4.3 + v_params.y * 13.0);
    s.emissive += GAS * flick * (0.08 + 0.92 * dusk);
    s.albedo = vec3(0.5, 0.42, 0.3);
  }

  // soot: vertical streaks on masonry, heavier high up and under ledges; rising damp near the ground
  if (layer == 0 || layer == 7) {
    float streak = th_noised(vec2((v_world.x + v_world.z) * 0.9, v_world.y * 0.06)).x;
    float soot = smoothstep(-0.3, 0.5, streak) * (0.45 + 0.35 * smoothstep(4.0, 20.0, v_world.y - ground));
    s.albedo *= 1.0 - 0.4 * soot * float(an.y < 0.7);
    float damp = (1.0 - smoothstep(0.0, 0.9, v_world.y - ground)) * float(an.y < 0.7);
    s.albedo *= 1.0 - 0.3 * damp;
    s.rough = mix(s.rough, 0.45, damp * 0.5);
  }
  // wet streets: dark sheen on cobbles and flags, puddles in the hollows
  if ((layer == 1 || layer == 7) && N.y > 0.9 && v_world.y < ground + 0.3) {
    // puddles only in the low spots (broad noise as the settled ground), few and a few metres across
    float low = th_noised(v_world.xz * 0.035 + vec2(17.0, 3.0)).x;
    float shape = th_noised(v_world.xz * 0.32).x * 0.75 + th_noised(v_world.xz * 1.1).x * 0.25;
    float pud = smoothstep(0.5, 0.56, low * 0.55 + shape * 0.45);
    float hollow = 1.0 - aux.y;
    float wet = max(0.25, pud);
    s.albedo *= mix(1.0, 0.8, wet);
    s.rough = mix(s.rough, 0.25, wet * 0.8);
    s.rough = mix(s.rough, 0.04, pud * smoothstep(0.3, 0.6, hollow + pud * 0.5));
    // inside a puddle the water covers the stones: one smooth, dark mirror instead of shiny joints
    s.albedo = mix(s.albedo, vec3(dot(s.albedo, vec3(0.333)) * 0.7), pud * 0.8);
    s.ao = mix(s.ao, 1.0, pud);
    s.rough = mix(s.rough, 0.03, pud);
    Np = normalize(mix(Np, N, pud));
  }
  // light bounced off the sunlit street: shaded facades in narrow streets are not black
  float wall = 1.0 - max(Np.y, 0.0);
  s.emissive += s.albedo * u_sunColor.rgb * max(u_sunDir.y, 0.0) * u_sunDir.w * 0.035 * wall * s.ao;
  s.N = styleNormal(Np);  // ART DIRECTION: normal strength
  vec3 direct, ambient;
  shade(s, v_world, direct, ambient);
  // GASLIGHT: point lights
  o_direct = vec4(direct, 1.0);
  o_ambient = vec4(ambient, 1.0);
}
)";

}  // namespace mm::shaders
