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
    return glsl::HEADER + Heightfield::glsl() + MESH_INPUTS + R"(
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
  mat3 cof = mat3(cross(M[1], M[2]), cross(M[2], M[0]), cross(M[0], M[1]));
  v_normal = normalize(cof * a_normal.xyz);
  int flags = int(a_misc.y + 0.5);
  if ((flags & 1) != 0) {
    float localY = wp.y - it.r1.w;
    wp.y = terrainHeight(wp.xz) + localY;
    if (a_normal.y > 0.5) v_normal = terrainNormal(wp.xz, 0.6, 9);
  }
  v_world = wp;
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
layout(location = 2) out vec4 o_gbuf;
layout(location = 3) out vec2 o_vel;

// world metres per texture tile: brick, cobble, iron, brass, slate, glass, planks, stone
const float CITY_TILE_METRES[8] = float[](2.0, 1.5, 2.0, 1.0, 2.0, 1.0, 2.0, 2.0);
uniform float u_cityTile[8];
uniform int u_districtTheme;
const vec3 GAS = vec3(4.0, 2.6, 1.15);
const vec3 INTERIOR = vec3(1.05, 0.56, 0.20);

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
  styleBegin(N, v_world);
  int layer = clamp(int(v_layer + 0.5), 0, 7);
  float tile = u_cityTile[layer] > 0.0 ? u_cityTile[layer] : CITY_TILE_METRES[layer];
  vec3 an = abs(N);
  vec2 uv;
  if ((v_flags & 8) != 0) uv = v_uv / tile;
  else if (an.y > max(an.x, an.z)) uv = v_world.xz / tile;
  else if (an.x > an.z) uv = vec2(v_world.z * sign(N.x), v_world.y) / tile;
  else uv = vec2(-v_world.x * sign(N.z), v_world.y) / tile;
  uv += vec2(h11(v_params.y) * 0.37, 0.0) * float(layer == 0);  // buildings do not share brick seams

  // buildings keep their full material detail in the hand-painted style
  vec4 a = handPainted() ? texture(u_cAlbedo, vec3(uv, layer)) : styleTex(u_cAlbedo, vec3(uv, layer));
  g_styleEdgeMask = layer == 3 ? 1.0 : layer == 2 ? 0.8 : 0.25;
  g_styleRimMask = (layer == 2 || layer == 3 || layer == 7) ? 0.85 : 0.35;
  vec4 nm = texture(u_cNormal, vec3(uv, layer));
  vec4 aux = texture(u_cAux, vec3(uv, layer));
  vec2 t = nm.xy * 2.0 - 1.0;
  vec3 Np = perturb(N, v_world, uv, vec3(t, sqrt(max(1.0 - dot(t, t), 0.0))));

  Surface s;
  s.albedo = a.rgb;
  s.rough = a.a;
  s.metal = 0.0;
  s.ao = aux.x * v_ao;
  s.ao = pow(clamp(s.ao, 0.0, 1.0), 1.22);
  s.translucency = 0.0;
  s.emissive = vec3(0.0);
  bool procwin = (v_flags & 64) != 0;
  if (!procwin) s.albedo *= v_extra.rgb;
  if ((v_flags & 128) != 0) s.albedo *= paint(v_params.y) * 2.2;
  if (layer == 0) s.albedo *= brickTone(v_params.y);
  // macro variation breaks up the texture tiling (cobbled squares, long walls)
  float macro = th_noised(v_world.xz * 0.045 + vec2(v_world.y * 0.03, 0.0)).x;
  s.albedo *= 0.88 + 0.22 * macro;
  if (u_districtTheme == 0) {
    if (layer == 0) s.albedo = mix(s.albedo, vec3(0.76, 0.68, 0.54), 0.42);
    if (layer == 7) s.albedo *= vec3(1.10, 1.05, 0.96);
    if (layer == 3) s.albedo *= vec3(1.28, 1.12, 0.78);
  } else if (u_districtTheme == 1) {
    if (layer == 0) s.albedo *= vec3(0.76, 0.62, 0.56);
    if (layer == 2) s.albedo *= vec3(0.84, 0.82, 0.80);
  } else if (u_districtTheme == 2) {
    if (layer == 0) s.albedo *= vec3(0.86, 0.88, 0.90);
    if (layer == 6) s.albedo = mix(s.albedo, vec3(0.32, 0.31, 0.29), 0.25);
  } else if (u_districtTheme == 3) {
    s.albedo *= vec3(0.62, 0.64, 0.70);
    if (an.y < 0.7) s.rough = max(0.28, s.rough - 0.14);
  } else if (u_districtTheme == 4) {
    if (layer == 0) s.albedo = mix(s.albedo, vec3(0.84, 0.86, 0.90), 0.68);
    if (layer == 7) s.albedo = mix(s.albedo, vec3(0.90, 0.91, 0.94), 0.52);
    if (layer == 3) s.albedo *= vec3(1.26, 1.14, 0.84);
  } else if (u_districtTheme == 5) {
    if (layer == 0) s.albedo = mix(s.albedo, vec3(0.76, 0.68, 0.54), 0.45);
  }
  if (layer == 3) {
    float l = dot(s.albedo, vec3(0.3, 0.59, 0.11));
    s.albedo = mix(vec3(l), s.albedo, 0.72) * 0.96;
    float patina = smoothstep(0.22, 0.72, th_noised(v_world.xz * 1.3 + vec2(v_world.y * 0.8, 0.0)).x);
    float patMix = u_districtTheme == 2 ? 0.25 : (u_districtTheme == 0 || u_districtTheme == 4 ? 0.08 : 0.18);
    s.albedo = mix(s.albedo, vec3(0.14, 0.24, 0.19), patina * patMix);
    s.rough = mix(s.rough, 0.68, patina * 0.55);
    float grime = smoothstep(-0.2, 0.65, th_noised(v_world.xz * 0.5 + vec2(0.0, v_world.y * 0.35)).x);
    float grMul = (u_districtTheme == 0 || u_districtTheme == 4) ? 0.10 : 0.26;
    s.albedo *= 1.0 - grMul * grime;
    s.rough = mix(s.rough, 0.56, grime * 0.3);
    s.metal = 1.0 - smoothstep(0.45, 0.72, s.rough);
  }
  if (layer == 2) s.metal = 0.6 * (1.0 - smoothstep(0.6, 0.85, s.rough));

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
      vec2 wp01 = (q - r.xy) / max(r.zw - r.xy, vec2(1e-3));
      float mullion = 1.0 - step(0.055, abs(wp01.x - 0.5)) * step(0.06, abs(wp01.y - 0.62));
      frame = max(frame, mullion);
      s.albedo = mix(vec3(0.03, 0.035, 0.035), vec3(0.04, 0.035, 0.03), frame);
      s.rough = mix(0.15, 0.8, frame);
      s.ao = 1.0;
      Np = N;
      glass = frame < 0.5;
    }
  }
  vec3 themeInterior = vec3(2.10, 1.10, 0.38);
  vec3 themeGas = GAS * 0.72;
  if (u_districtTheme == 1) {
    themeInterior = vec3(2.45, 0.88, 0.22);
    themeGas = vec3(3.2, 1.38, 0.42);
  } else if (u_districtTheme == 3) {
    themeInterior = vec3(1.85, 0.76, 0.24);
    themeGas = vec3(2.4, 1.02, 0.34);
  } else if (u_districtTheme == 4) {
    themeInterior = vec3(0.42, 1.35, 2.38);
    themeGas = vec3(0.75, 1.90, 3.10);
  }
  if (glass) {
    s.metal = 0.0;
    Np = normalize(mix(N, Np, 0.3));
    if (lit) {
      float var = 0.55 + 0.45 * h11(v_params.y * 7.0 + floor(v_world.y / 3.5));
      float glow = max(dusk, u_districtTheme == 4 ? 0.82 : 0.68);
      float paneGrad = 0.62 + 0.58 * (1.0 - fract(v_world.y / 3.5));
      s.emissive += themeInterior * var * glow * paneGrad * (0.76 + 0.24 * aux.x);
    }
  }
  if ((v_flags & 32) != 0) {
    float flick = 0.9 + 0.1 * sin(u_time * 11.0 + v_params.y * 60.0) * sin(u_time * 4.3 + v_params.y * 13.0);
    s.emissive += themeGas * flick * (0.55 + 0.45 * dusk) * 1.35;
    s.albedo = u_districtTheme == 4 ? vec3(0.28, 0.54, 0.82) : vec3(0.5, 0.42, 0.3);
  }

  if (layer == 0 || layer == 7) {
    float streak = th_noised(vec2((v_world.x + v_world.z) * 0.9, v_world.y * 0.06)).x;
    float soot = smoothstep(-0.3, 0.5, streak) * (0.45 + 0.35 * smoothstep(4.0, 20.0, v_world.y - ground));
    float baseSoot = layer == 7 ? 0.24 : 0.36;
    if (u_districtTheme == 0 || u_districtTheme == 5) baseSoot *= 0.35;
    else if (u_districtTheme == 4) baseSoot *= 0.20;
    else if (u_districtTheme == 1 || u_districtTheme == 3) baseSoot *= 1.30;
    s.albedo *= 1.0 - baseSoot * soot * float(an.y < 0.7);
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
    vec3 pudN = N;
    if (pud > 0.05 && u_weather.x > 0.15) {
      float rFade = (1.0 - smoothstep(14.0, 44.0, length(u_camPos.xyz - v_world))) * smoothstep(0.15, 0.55, u_weather.x);
      if (rFade > 0.01) {
        vec2 rg = vec2(0.0);
        for (int rl = 0; rl < 2; rl++) {
          float sc = rl == 0 ? 1.45 : 2.35;
          vec2 pg = v_world.xz * sc + (rl == 0 ? vec2(0.0) : vec2(13.7, 29.1));
          vec2 cell = floor(pg), fr = fract(pg) - 0.5;
          float sd = fract(sin(dot(cell, vec2(127.1, 311.7))) * 43758.5453);
          float tt = fract(u_time * (rl == 0 ? 0.72 : 0.96) + sd);
          vec2 dv = fr - vec2(fract(sd * 19.3) - 0.5, fract(sd * 47.7) - 0.5) * 0.42;
          float rd = length(dv);
          float ring = sin((rd - tt * 0.48) * 38.0) * exp(-rd * 7.5) * (1.0 - tt) * smoothstep(0.0, 0.10, tt);
          vec2 rdir = rd > 1e-4 ? dv / rd : vec2(0.0);
          rg += rdir * (ring * (rl == 0 ? 0.105 : 0.075));
        }
        pudN = normalize(vec3(rg.x * rFade, 1.0, rg.y * rFade));
      }
    }
    Np = normalize(mix(Np, pudN, pud));
  }
  float wall = 1.0 - max(Np.y, 0.0);
  if (!playtestLighting()) s.emissive += s.albedo * u_sunColor.rgb * max(u_sunDir.y, 0.0) * u_sunDir.w * 0.055 * wall * s.ao;
  s.N = handPainted() ? Np : styleNormal(Np);
  vec3 direct, ambient;
  shadeDetailed(s, v_world, direct, ambient);
  direct += pointLights(v_world, s.N, normalize(u_camPos.xyz - v_world), s.albedo, s.rough, s.metal) * 1.45;
  direct += styleRim(s.N, v_world) * s.ao * 0.45;
  if (style.tonemapper > 0) ambient *= vec3(0.84, 0.90, 1.08);
  if (any(isnan(direct)) || any(isinf(direct))) direct = vec3(0.0);
  if (any(isnan(ambient)) || any(isinf(ambient))) ambient = vec3(0.0);
  o_direct = vec4(clamp(direct, vec3(0.0), vec3(64.0)), 1.0);
  o_ambient = vec4(clamp(ambient, vec3(0.0), vec3(16.0)), 1.0);
  o_gbuf = vec4(s.N, s.metal > 0.45 ? -max(s.rough, 0.02) : max(s.rough, 0.02));
  o_vel = vec2(0.0);
}
)";

}  // namespace mm::shaders
