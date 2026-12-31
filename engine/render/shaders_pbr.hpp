#pragma once
#include <string>

#include "engine/render/beaten_metal.hpp"
#include "engine/render/glsl.hpp"
#include "engine/render/surface_frame.hpp"

namespace mm::shaders {

inline const std::string HANGING_CLOTH = R"(
const float LONGEST_HANG = 64.0, LIVELIEST_WIND = 1.5;
const int LOOMING_BODY = 2, DRIFTS = 32, DRIFT_ROW = 7;
float freeLength(float hang, vec3 modelRow) { return hang * hang * LONGEST_HANG * length(modelRow); }
vec3 clothSway(vec3 at, float free, float ripple, vec3 drift) {
  if (free <= 0.0) return vec3(0.0);
  vec3 ahead = vec3(u_wind.x, 0.0, u_wind.y), aside = vec3(-u_wind.y, 0.0, u_wind.x);
  float strength = 0.45 + 0.55 * min(u_wind.z, LIVELIEST_WIND);
  float gust = 0.65 + 0.35 * sin(u_time * 0.55 + dot(at.xz, vec2(0.050, 0.041)));
  float down = 5.0 * sqrt(free + 0.05);
  float broad = sin(down + dot(at, aside) * ripple - u_time * 1.9);
  float quick = sin(down * 1.9 + dot(at, ahead + aside * 0.6) * ripple * 1.7 - u_time * 3.3);
  float slow = sin(u_time * 0.83 + dot(at, aside) * ripple * 0.3);
  vec3 bent = (ahead * (0.026 + 0.030 * broad + 0.010 * quick) + aside * (0.022 * quick + 0.018 * slow)) * strength * gust + drift;
  vec3 moved = bent * (free * (ripple > 1.0 ? 1.8 : 1.0));
  moved.y += 0.5 * dot(moved.xz, moved.xz) / free;
  return moved;
}
)";

inline std::string pbrVS(bool shadow) {
    if (shadow) {
        return glsl::HEADER + R"(
layout(location = 0) in vec3 a_pos;
layout(location = 3) in vec2 a_uv;
layout(location = 4) in vec4 a_color;
layout(location = 6) in uvec4 a_bones;
layout(location = 7) in vec4 a_weights;

struct PbrInstance {
  vec4 row0;
  vec4 row1;
  vec4 row2;
  ivec4 meta;
};
layout(std430, binding = 4) readonly buffer Bones { mat4 u_bones[]; };
layout(std430, binding = 12) readonly buffer PbrInstances { PbrInstance u_pbrInst[]; };
layout(location = 8) in uint a_instance;
vec4 placed(vec4 row0, vec4 row1, vec4 row2, vec3 p) {
  vec4 at = vec4(p, 1.0);
  return vec4(dot(row0, at), dot(row1, at), dot(row2, at), 1.0);
}
)" + HANGING_CLOTH + R"(
layout(std430, binding = 11) readonly buffer PbrExtras { vec4 u_pbrExtra[]; };
uniform mat4 u_lightViewProj;

out vec3 v_world;
out vec2 v_uv;
out vec4 v_color;
flat out int v_inst;

void main() {
  int idx = int(a_instance);
  PbrInstance inst = u_pbrInst[idx];
  vec4 wp = placed(inst.row0, inst.row1, inst.row2, a_pos);
  if (inst.meta.x >= 0) {
    int b = inst.meta.x;
    wp = (u_bones[b + int(a_bones.x)] * a_weights.x +
          u_bones[b + int(a_bones.y)] * a_weights.y +
          u_bones[b + int(a_bones.z)] * a_weights.z +
          u_bones[b + int(a_bones.w)] * a_weights.w) * vec4(a_pos, 1.0);
  }
  if (a_color.x > 0.0) {
    vec3 upright = inst.meta.x >= 0 ? u_bones[inst.meta.x + int(a_bones.x)][1].xyz : inst.row1.xyz;
    vec3 drift = (inst.meta.w & DRIFTS) != 0 ? u_pbrExtra[(inst.meta.w >> 8) + DRIFT_ROW].xyz : vec3(0.0);
    wp.xyz += clothSway(wp.xyz, freeLength(a_color.x, upright), (inst.meta.z & LOOMING_BODY) != 0 ? 0.35 : 3.0, drift);
  }
  v_world = wp.xyz;
  v_uv = a_uv;
  v_color = a_color;
  v_inst = idx;
  gl_Position = u_lightViewProj * wp;
}
)";
    }
    return glsl::HEADER + R"(
layout(location = 0) in vec3 a_pos;
layout(location = 1) in vec4 a_normal;
layout(location = 2) in vec4 a_tangent;
layout(location = 3) in vec2 a_uv;
layout(location = 4) in vec4 a_color;
layout(location = 5) in vec4 a_misc;
layout(location = 6) in uvec4 a_bones;
layout(location = 7) in vec4 a_weights;

struct PbrInstance {
  vec4 row0;
  vec4 row1;
  vec4 row2;
  ivec4 meta;
};
layout(std430, binding = 4) readonly buffer Bones { mat4 u_bones[]; };
layout(std430, binding = 5) readonly buffer PrevBones { mat4 u_prevBones[]; };
layout(std430, binding = 12) readonly buffer PbrInstances { PbrInstance u_pbrInst[]; };
layout(std430, binding = 11) readonly buffer PbrExtras { vec4 u_pbrExtra[]; };
layout(location = 8) in uint a_instance;
vec4 placed(vec4 row0, vec4 row1, vec4 row2, vec3 p) {
  vec4 at = vec4(p, 1.0);
  return vec4(dot(row0, at), dot(row1, at), dot(row2, at), 1.0);
}
mat3 normalTurn(PbrInstance i) {
  vec3 x = cross(i.row1.xyz, i.row2.xyz), y = cross(i.row2.xyz, i.row0.xyz), z = cross(i.row0.xyz, i.row1.xyz);
  return transpose(mat3(x, y, z)) * (dot(i.row0.xyz, x) < 0.0 ? -1.0 : 1.0);
}
const int MOVED = 16, DYE_COLOURS = 4;
uniform mat4 u_currUnjitVP;
uniform mat4 u_prevUnjitVP;
uniform int u_hasPrevBones;
struct PbrMaterial {
  vec4 baseColor;
  vec4 params;
  vec4 emissiveCutoff;
  uint alphaMode;
  uint doubleSided;
  uint shadingModel;
  uint flags;
};
layout(std430, binding = 13) readonly buffer PbrMaterials { PbrMaterial u_pbrMat[]; };
)" + HANGING_CLOTH + R"(
const uint CLOTH = 4u;
vec3 flutter(vec3 at, vec3 normal) {
  float along = dot(at, vec3(1.9, 0.7, 1.6));
  float gust = 0.55 + 0.45 * sin(u_time * 0.7 + dot(at.xz, vec2(0.05, 0.04)));
  return normal * ((sin(along - u_time * 3.4) * 0.6 + sin(along * 1.7 - u_time * 5.1) * 0.4) * 0.085 * gust * u_wind.z);
}

out vec3 v_world;
out vec3 v_normal;
out vec3 v_tangent;
out float v_bitangentSign;
out vec2 v_uv;
out vec4 v_color;
out vec3 v_masks;
out vec3 v_bindAt;
out vec3 v_bindNormal;
out vec3 v_axisX;
out vec3 v_axisY;
flat out int v_inst;
out vec4 v_currClip;
out vec4 v_prevClip;
flat out float v_hasVel;

void main() {
  int idx = int(a_instance);
  PbrInstance inst = u_pbrInst[idx];
  mat3 nm = normalTurn(inst);
  vec4 wp = placed(inst.row0, inst.row1, inst.row2, a_pos);
  vec4 prevWp = wp;
  v_hasVel = 0.0;
  if ((inst.meta.w & MOVED) != 0) {
    int at = (inst.meta.w >> 8) + DYE_COLOURS;
    prevWp = placed(u_pbrExtra[at], u_pbrExtra[at + 1], u_pbrExtra[at + 2], a_pos);
    v_hasVel = 1.0;
  }
  if (inst.meta.x >= 0) {
    int b = inst.meta.x;
    mat4 m = u_bones[b + int(a_bones.x)] * a_weights.x +
             u_bones[b + int(a_bones.y)] * a_weights.y +
             u_bones[b + int(a_bones.z)] * a_weights.z +
             u_bones[b + int(a_bones.w)] * a_weights.w;
    nm = mat3(m);
    wp = m * vec4(a_pos, 1.0);
    if (u_hasPrevBones != 0) {
      mat4 pm = u_prevBones[b + int(a_bones.x)] * a_weights.x +
                u_prevBones[b + int(a_bones.y)] * a_weights.y +
                u_prevBones[b + int(a_bones.z)] * a_weights.z +
                u_prevBones[b + int(a_bones.w)] * a_weights.w;
      prevWp = pm * vec4(a_pos, 1.0);
      v_hasVel = 1.0;
    }
  }
  if ((u_pbrMat[inst.meta.y].flags & CLOTH) != 0u) wp.xyz += flutter(wp.xyz, normalize(nm * a_normal.xyz));
  vec3 facing = normalize(nm * a_normal.xyz);
  if (a_color.x > 0.0) {
    vec3 upright = inst.meta.x >= 0 ? u_bones[inst.meta.x + int(a_bones.x)][1].xyz : inst.row1.xyz;
    vec3 drift = (inst.meta.w & DRIFTS) != 0 ? u_pbrExtra[(inst.meta.w >> 8) + DRIFT_ROW].xyz : vec3(0.0);
    bool giant = (inst.meta.z & LOOMING_BODY) != 0;
    float free = freeLength(a_color.x, upright), ripple = giant ? 0.35 : 3.0, step = giant ? 0.5 : 0.04;
    vec3 moved = clothSway(wp.xyz, free, ripple, drift);
    vec3 alongX = clothSway(wp.xyz + vec3(step, 0.0, 0.0), free, ripple, drift) - moved;
    vec3 alongY = clothSway(wp.xyz - vec3(0.0, step, 0.0), free + step, ripple, drift) - moved;
    vec3 alongZ = clothSway(wp.xyz + vec3(0.0, 0.0, step), free, ripple, drift) - moved;
    facing = normalize(facing - vec3(dot(alongX, facing), -dot(alongY, facing), dot(alongZ, facing)) / step);
    wp.xyz += moved;
    prevWp.xyz += moved;
  }
  v_world = wp.xyz;
  v_normal = facing;
  vec3 tanDir = a_tangent.xyz;
  if (dot(tanDir, tanDir) < 1e-4) {
    vec3 up = abs(a_normal.y) < 0.95 ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0);
    tanDir = normalize(cross(up, a_normal.xyz));
  }
  v_tangent = normalize(nm * tanDir);
  v_bitangentSign = a_tangent.w < 0.0 ? -1.0 : 1.0;
  v_uv = a_uv;
  v_color = a_color;
  v_masks = vec3(a_color.zw, a_misc.z / 255.0);
  v_bindAt = a_pos;
  v_bindNormal = a_normal.xyz;
  v_axisX = normalize(nm[0]);
  v_axisY = normalize(nm[1]);
  v_inst = idx;
  v_currClip = u_currUnjitVP * wp;
  v_prevClip = u_prevUnjitVP * prevWp;
  gl_Position = u_viewProj * wp;
}
)";
}

inline const std::string FADE = R"(
const int FADING = 8;
bool fadedAway(int flags) {
  if ((flags & FADING) == 0) return false;
  bool covered = ign(gl_FragCoord.xy) < float((flags >> 16) & 127) / 127.0;
  return covered == (((flags >> 23) & 1) != 0);
}
)";

inline const std::string RUINS = R"(
const int MAX_RUINS = 160;
uniform int u_ruinCount;
uniform vec4 u_ruinArea[MAX_RUINS];
uniform vec4 u_ruinCut[MAX_RUINS];
uniform vec4 u_ruinTurn[MAX_RUINS];

float ruinHash(vec3 cell) {
  cell = fract(cell * vec3(0.1031, 0.1030, 0.0973));
  cell += dot(cell, cell.yzx + 33.33);
  return fract((cell.x + cell.y) * cell.z);
}

float ruinTop(int slot, vec3 p, out bool inside) {
  vec4 area = u_ruinArea[slot], cut = u_ruinCut[slot], turn = u_ruinTurn[slot];
  vec2 off = p.xz - area.xy;
  vec2 local = vec2(off.x * turn.y - off.y * turn.x, off.x * turn.x + off.y * turn.y);
  inside = all(lessThan(abs(local), area.zw + 1.4));
  vec2 share = local / area.zw;
  float corner = smoothstep(0.55, 0.92, min(abs(share.x), abs(share.y)));
  vec3 stone = floor(vec3(local.x / 0.8, p.y / 0.42, local.y / 0.8));
  float bite = ruinHash(vec3(floor(local / 3.4), 7.0)) * 2.4 + ruinHash(vec3(floor(local / 1.5), 3.0)) * 1.1 + ruinHash(stone) * 0.5;
  float top = cut.x + cut.y * bite + cut.z * corner * corner * (2.5 + 3.5 * ruinHash(vec3(sign(share), 5.0))) + dot(share, turn.zw);
  return max(top, cut.w + 0.3);
}

float ruinEdge(int slot, vec3 p) {
  if (slot == 0 || u_ruinCount == 0) return 1e3;
  bool inside;
  if (slot != 255) return ruinTop(slot - 1, p, inside) - p.y;
  float edge = 1e3;
  for (int i = 0; i < u_ruinCount; ++i) {
    float top = ruinTop(i, p, inside);
    if (inside) edge = min(edge, top - p.y);
  }
  return edge;
}
)";

inline const std::string PBR_SHADOW_FS = "#version 450 core\n" + RUINS + R"(
layout(binding = 0) uniform sampler2D u_pbrBaseColor;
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
in vec3 v_world;
in vec2 v_uv;
in vec4 v_color;
flat in int v_inst;
void main() {
  PbrInstance inst = u_pbrInst[v_inst];
  if (ruinEdge((inst.meta.z >> 8) & 255, v_world) < 0.0) discard;
  PbrMaterial mat = u_pbrMat[inst.meta.y];
  if (mat.alphaMode == 1u) {
    float a = texture(u_pbrBaseColor, v_uv).a * mat.baseColor.a * v_color.a;
    if (a < mat.emissiveCutoff.w) discard;
  }
}
)";

inline const std::string PBR_FS = glsl::HEADER + glsl::LIGHTING + glsl::BOUNCE + SURFACE_FRAME_GLSL + BEATEN_METAL_GLSL + FADE + RUINS + R"(
layout(binding = 0) uniform sampler2D u_pbrBaseColor;
layout(binding = 1) uniform sampler2D u_pbrNormal;
layout(binding = 2) uniform sampler2D u_pbrOrm;
layout(binding = 3) uniform sampler2D u_pbrEmissive;
layout(binding = 4) uniform sampler2D u_pbrDyeMask;
layout(binding = 5) uniform samplerCube u_iblIrradiance;
layout(binding = 8) uniform samplerCube u_iblPrefilter;
layout(binding = 9) uniform sampler2D u_brdfLut;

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
struct ReflProbe {
  vec4 centerRad;
  vec4 boxMin;
  vec4 boxMax;
  vec4 tintIntensity;
};
layout(std430, binding = 12) readonly buffer PbrInstances { PbrInstance u_pbrInst[]; };
layout(std430, binding = 13) readonly buffer PbrMaterials { PbrMaterial u_pbrMat[]; };
layout(std430, binding = 14) readonly buffer ReflProbes { uvec4 u_probeCount; ReflProbe u_probes[]; };

layout(std430, binding = 11) readonly buffer PbrExtras { vec4 u_pbrExtra[]; };
uniform int u_isCharacterPass;
uniform float u_mipBias;
uniform vec4 u_cameraCutaway;

in vec3 v_world;
in vec3 v_normal;
in vec3 v_tangent;
in float v_bitangentSign;
in vec2 v_uv;
in vec4 v_color;
in vec3 v_masks;
in vec3 v_bindAt;
in vec3 v_bindNormal;
in vec3 v_axisX;
in vec3 v_axisY;
flat in int v_inst;
in vec4 v_currClip;
in vec4 v_prevClip;
flat in float v_hasVel;

layout(location = 0) out vec4 o_direct;
layout(location = 1) out vec4 o_ambient;
layout(location = 2) out vec4 o_gbuf;
layout(location = 3) out vec2 o_vel;

float bayer4x4(ivec2 p) {
  const float m[16] = float[16](
    0.0 / 16.0, 8.0 / 16.0, 2.0 / 16.0, 10.0 / 16.0,
    12.0 / 16.0, 4.0 / 16.0, 14.0 / 16.0, 6.0 / 16.0,
    3.0 / 16.0, 11.0 / 16.0, 1.0 / 16.0, 9.0 / 16.0,
    15.0 / 16.0, 7.0 / 16.0, 13.0 / 16.0, 5.0 / 16.0
  );
  return m[(p.y & 3) * 4 + (p.x & 3)];
}

vec3 probeEnvironmentTint(vec3 wp, vec3 R, out float localBoost) {
  localBoost = 1.0;
  uint n = min(u_probeCount.x, 16u);
  if (n == 0u) return vec3(1.0);
  vec3 tint = vec3(1.0);
  float totalW = 0.0;
  vec3 accum = vec3(0.0);
  float boostAccum = 0.0;
  for (uint i = 0u; i < n; ++i) {
    vec3 bmin = u_probes[i].boxMin.xyz;
    vec3 bmax = u_probes[i].boxMax.xyz;
    vec3 d = max(max(bmin - wp, wp - bmax), vec3(0.0));
    float dist = length(d);
    float fade = 1.0 - smoothstep(0.0, max(u_probes[i].centerRad.w, 1.0), dist);
    if (fade > 0.001) {
      accum += u_probes[i].tintIntensity.rgb * fade;
      boostAccum += u_probes[i].tintIntensity.w * fade;
      totalW += fade;
    }
  }
  if (totalW > 0.001) {
    tint = mix(vec3(1.0), accum / totalW, clamp(totalW, 0.0, 1.0));
    localBoost = mix(1.0, boostAccum / totalW, clamp(totalW, 0.0, 1.0));
  }
  return tint;
}

const float FOE_DENTS = 0.30;
const vec3 FOE_GRIME = vec3(0.58, 0.50, 0.44);
/** Enemy gear has seen fights: beaten, tarnished metal, and grime on everything else that does not glow. */
void wearFigure(inout Surface s) {
  float crease = clamp((1.0 - s.ao) * 1.5, 0.0, 1.0), metal = smoothstep(0.30, 0.60, s.metal);
  vec3 cloth = s.albedo;
  Surface worn = s;
  wearMetal(worn, v_bindAt, v_bindNormal, 0.0, crease);
  float dull = 1.0 - smoothstep(0.02, 0.20, dot(s.emissive, LUMINANCE));
  float blotch = wearNoise(v_bindAt.xy * 7.0 + v_bindAt.z * 6.0).x + 0.40 * wearNoise(v_bindAt.zy * 31.0 + v_bindAt.x * 17.0).x;
  cloth *= mix(vec3(1.0), FOE_GRIME, dull * 0.75 * smoothstep(-0.25, 0.75, blotch + 0.8 * crease));
  s.albedo = mix(cloth, worn.albedo, metal);
  s.rough = mix(s.rough, worn.rough, metal);
  s.N = dentedNormal(s.N, v_bindAt, v_bindNormal, v_axisX, v_axisY, mix(FOE_DENTS, mix(STEEL_IS_SMOOTHER, 1.0, isBrass(s.albedo)), metal));
}
const float COLOSSUS_GRAIN = 0.055;
const vec3 HOLLOW_DIRT = vec3(0.20, 0.155, 0.125), RUBBED_WARM = vec3(1.95, 1.72, 1.42), RUBBED_COLD = vec3(1.75, 1.70, 1.62);
/** Paints a titan from the masks baked into its model (worn_masks.py): x = unrubbed, y = open to the sky, z = clean. */
void wearColossus(inout Surface s, vec3 masks) {
  vec3 at = v_bindAt * COLOSSUS_GRAIN;
  vec2 p = flattenedPlace(at, v_bindNormal);
  float broad = wearNoise(p * 5.0 + at.yz * 3.0).x, fine = wearNoise(p * 31.0 + 5.0).x, chips = wearNoise(p * 90.0 + 11.0).x;
  float metal = smoothstep(0.15, 0.32, s.metal), dull = 1.0 - smoothstep(0.02, 0.20, dot(s.emissive, LUMINANCE));
  float warm = isBrass(s.albedo);
  float rubbed = metal * smoothstep(0.30, 0.95, (1.0 - masks.x) + 0.30 * fine + 0.22 * chips) * smoothstep(0.10, 0.55, masks.z);
  float dirt = dull * smoothstep(0.18, 0.80, 1.0 - masks.z + 0.14 * broad + 0.10 * fine);
  s.albedo *= 1.0 + metal * (0.16 * broad + 0.08 * fine);
  s.albedo = mix(s.albedo, s.albedo * mix(RUBBED_COLD, RUBBED_WARM, warm) + 0.012, rubbed);
  s.albedo *= mix(vec3(1.0), HOLLOW_DIRT, 0.85 * dirt);
  s.albedo *= mix(1.0, mix(0.55, 1.08, smoothstep(0.15, 0.85, masks.y)), dull);
  s.rough = clamp(mix(s.rough, mix(0.72, 0.46, rubbed), metal) + 0.12 * dirt, 0.35, 0.95);
}
const float PAINT_MIP_BIAS = 4.0;
const int LOOMING = 2, FOE = 4;
const uint CLOTH = 4u, LAMP = 8u, EARTH = 16u, WORN = 32u;
const float TOWN_NORMAL_SHARE = 0.75;
const float TOWN_ROUGHNESS_FLOOR = 0.62;

vec3 clothRipple(vec3 N, vec3 T) {
  float along = dot(v_world, vec3(1.9, 0.7, 1.6)) * 1.8;
  float slope = cos(along - u_time * 3.4) * 0.6 + cos(along * 1.7 - u_time * 5.1) * 0.4;
  return normalize(N + T * (slope * 0.30 * u_wind.z));
}
vec3 paintedWall(vec3 albedo, vec3 N, float metal) {
  float wall = (1.0 - smoothstep(0.55, 0.85, abs(N.y))) * (1.0 - 0.7 * metal);
  float height = v_world.y - u_focus.y;
  float wash = gasNoise(vec2(v_world.x + v_world.z, v_world.y * 0.6) * 0.16);
  vec3 graded = mix(vec3(0.86, 0.90, 1.02), vec3(1.05, 1.02, 0.97), smoothstep(-1.0, 14.0, height));
  return albedo * mix(vec3(1.0), u_wallTint.rgb * graded * (0.90 + 0.20 * wash), wall);
}
const float STONE_KNEE = 0.16, STONE_SHOULDER = 0.40, STONE_CAVITY = 1.8, STONE_COLOUR = 1.12;
uniform float u_stoneCalm;
const float LAMP_KNEE = 0.9, POOL_KNEE = 2.6, POOL_GAIN = 9.0;
vec3 calmedStone(vec3 albedo, vec3 N, float metal) {
  float level = dot(albedo, LUMINANCE);
  float calm = STONE_KNEE + (level - STONE_KNEE) * STONE_SHOULDER;
  if (level <= STONE_KNEE) return albedo;
  vec3 richer = max(mix(vec3(level), albedo, STONE_COLOUR), vec3(0.0));
  float wall = 1.0 - smoothstep(0.80, 0.95, N.y);
  return mix(albedo, richer * (calm / level), u_stoneCalm * wall * (1.0 - metal));
}
vec3 calmedLamps(vec3 light, float floorShare) {
  vec3 pool = light * mix(1.0, POOL_GAIN, floorShare);
  return pool / (1.0 + mix(LAMP_KNEE, POOL_KNEE, floorShare) * dot(pool, LUMINANCE));
}
const vec3 SOOT = vec3(0.42, 0.39, 0.38), DAMP = vec3(0.50, 0.50, 0.46), MOSS = vec3(0.34, 0.42, 0.20), RUNOFF = vec3(0.56, 0.52, 0.47);
const vec3 HOUSE_TONES[6] = vec3[6](vec3(1.00, 0.99, 0.97), vec3(1.05, 0.95, 0.83), vec3(0.88, 0.92, 0.98), vec3(1.04, 0.90, 0.82), vec3(0.93, 0.95, 0.87), vec3(0.86, 0.84, 0.83));
const float WEAR_REACH = 160.0;
vec3 houseTone(int building) {
  if (building < 0) return vec3(1.0);
  return HOUSE_TONES[int(fract(sin(float(building) * 12.9898) * 43758.5453) * 6.0) % 6];
}
const vec3 ROOF_TONES[5] = vec3[5](vec3(1.00, 1.00, 1.00), vec3(1.16, 0.98, 0.86), vec3(0.82, 0.90, 1.02), vec3(0.94, 1.05, 0.92), vec3(0.80, 0.78, 0.80));
const float LOWEST_ROOF = 5.0;
vec3 roofTone(int building) {
  if (building < 0) return vec3(1.0);
  return ROOF_TONES[int(fract(sin(float(building) * 78.233) * 24634.6345) * 5.0) % 5];
}
/** Years of weather on masonry: damp and moss at the foot, runoff below ledges, soot where the air stands still. */
void weatherTown(inout vec3 albedo, inout float rough, vec3 N, float metal, float openSky, float height, int building) {
  float wall = (1.0 - smoothstep(0.55, 0.85, abs(N.y))) * (1.0 - metal);
  float street = smoothstep(0.80, 0.95, N.y) * (1.0 - metal);
  albedo *= mix(vec3(1.0), houseTone(building), wall);
  if (height > LOWEST_ROOF) albedo *= mix(vec3(1.0), roofTone(building), (1.0 - wall) * (1.0 - metal) * step(0.2, N.y));
  float near = 1.0 - smoothstep(WEAR_REACH * 0.6, WEAR_REACH, length(u_camPos.xyz - v_world));
  if (near <= 0.0) return;
  float shade = 1.0 - smoothstep(0.35, 0.80, openSky);
  if (wall > 0.0) {
    float along = dot(v_world.xz, normalize(vec2(-N.z, N.x) + 1e-5));
    float broad = gasNoise(vec2(along * 0.13, v_world.y * 0.10));
    float drip = gasNoise(vec2(along * 2.1, v_world.y * 0.11)) * 0.6 + gasNoise(vec2(along * 5.3, v_world.y * 0.23 + 9.1)) * 0.4;
    float foot = 1.0 - smoothstep(0.2, 1.1 + 1.6 * broad, height);
    float runoff = smoothstep(0.54, 0.80, drip) * smoothstep(0.30, 0.65, broad);
    float soot = smoothstep(0.42, 0.85, gasNoise(vec2(along * 0.31 + 5.0, v_world.y * 0.27)) * 0.7 + shade * 0.45);
    float moss = foot * shade * smoothstep(0.45, 0.75, gasNoise(vec2(along * 1.7, v_world.y * 1.9)));
    albedo *= mix(vec3(1.0), RUNOFF, runoff * 0.75 * wall * near);
    albedo *= mix(vec3(1.0), SOOT, soot * 0.55 * wall * near);
    albedo *= mix(vec3(1.0), DAMP, foot * 0.80 * wall * near);
    albedo = mix(albedo, MOSS * (0.35 + dot(albedo, LUMINANCE)), moss * 0.55 * wall * near);
  }
  if (street > 0.0) {
    float patches = gasNoise(v_world.xz * 0.27 + 3.1) * 0.65 + gasNoise(v_world.xz * 1.1) * 0.35;
    float mud = smoothstep(0.44, 0.70, patches + shade * 0.12);
    float polished = smoothstep(0.55, 0.80, gasNoise(v_world.xz * 0.11 + 21.0));
    albedo *= mix(vec3(1.0), vec3(0.58, 0.52, 0.46), mud * 0.85 * street * near);
    rough = mix(rough, rough * 0.72, polished * (1.0 - mud) * street * near);
  }
}
const int MAX_HELD = 8;
uniform int u_heldCount;
uniform vec4 u_heldArea[MAX_HELD];
uniform vec4 u_heldTone[MAX_HELD];
const float PAINTED_UP_TO = 6.4, BAND_FROM = 2.9, BAND_TO = 4.1;
/** How far a house has been taken over by an enemy faction; their paint spreads outwards with a torn edge. */
float heldBy(vec3 p, out int slot) {
  slot = -1;
  float most = 0.0;
  for (int i = 0; i < u_heldCount; ++i) {
    float reach = u_heldArea[i].z * u_heldArea[i].w, away = length(p.xz - u_heldArea[i].xy);
    if (away > reach + 1.0) continue;
    float share = 1.0 - smoothstep(reach - 7.0, reach, away + 5.0 * gasNoise(p.xz * 0.31 + p.y * 0.23));
    if (share > most) most = share, slot = i;
  }
  return most;
}
float bandMotif(int motif, float along, float up) {
  along *= 0.55;
  if (motif == 0) return step(0.5, fract(along * 1.1 + up * 1.2));
  if (motif == 1) return smoothstep(0.35, 0.10, abs(up - 0.5 - 0.32 * sin(along * 5.0)));
  if (motif == 2) { vec2 eye = vec2(fract(along * 0.7) - 0.5, up - 0.5); return step(abs(eye.y), 0.36 - 1.7 * eye.x * eye.x) * (1.0 - step(length(eye * vec2(1.4, 1.0)), 0.16)); }
  if (motif == 3) return step(fract(along * 2.4), mix(0.16, 0.34, step(3.5, mod(floor(along * 2.4), 4.0)))) * step(up, 0.86);
  if (motif == 4) { float lean = abs(fract(along * 1.3) - 0.5); return step(abs(up - 0.45 - lean), 0.13); }
  return step(0.30, abs(up - 0.5));
}
void takenOver(inout vec3 albedo, inout float rough, inout vec3 glow, vec3 N, float metal, float height, float share, vec4 tone) {
  float wall = (1.0 - smoothstep(0.55, 0.85, abs(N.y))) * (1.0 - 0.75 * metal) * share;
  int motif = int(tone.w + 0.5);
  if (wall <= 0.0) return;
  float along = dot(v_world.xz, normalize(vec2(-N.z, N.x) + 1e-5)), level = dot(albedo, LUMINANCE);
  float brushed = gasNoise(vec2(along * 1.9, v_world.y * 0.35)), blotch = gasNoise(vec2(along * 0.45, v_world.y * 0.5) + 7.0);
  float painted = 1.0 - smoothstep(-0.25, 0.25, height - PAINTED_UP_TO - 1.8 * brushed + 1.2);
  float covering = mix(0.55, 0.92 - 0.30 * smoothstep(0.58, 0.80, blotch), painted);
  vec3 paint = tone.rgb * (0.22 + 1.15 * level);
  if (motif == 4) paint = mix(paint, vec3(0.10, 0.17, 0.06) * (0.6 + 1.6 * brushed), smoothstep(0.40, 0.65, blotch));
  albedo = mix(albedo, paint, covering * wall);
  float up = (height - BAND_FROM) / (BAND_TO - BAND_FROM);
  if (up > 0.0 && up < 1.0) {
    float worn = smoothstep(0.80, 0.60, brushed);
    vec3 mark = motif == 1 ? vec3(0.95, 0.38, 0.08) : motif == 2 ? vec3(0.40, 0.85, 0.95) : vec3(0.82, 0.77, 0.64);
    albedo = mix(albedo, mark * (0.35 + level), bandMotif(motif, along, up) * worn * 0.85 * wall);
  }
  if (motif == 1) {
    float vein = abs(gasNoise(vec2(along * 1.3, v_world.y * 1.1)) - gasNoise(vec2(along * 2.6 + 4.0, v_world.y * 2.3)) * 0.4 - 0.32);
    float crack = (1.0 - smoothstep(0.004, 0.028, vein)) * smoothstep(5.5, 1.0, height);
    glow += vec3(1.0, 0.30, 0.05) * (crack * wall * (0.55 + 0.25 * sin(u_time * 1.7 + along)));
  }
  rough = mix(rough, 0.86, 0.5 * wall);
}
const vec3 LUSH = vec3(0.70, 0.86, 0.68), PARCHED = vec3(1.24, 1.10, 0.82);
const float BUMP_REACH = 110.0, BUMP_STEP = 0.18;
float clodHeight(vec2 at) { return gasNoise(at * 0.75) * 0.60 + gasNoise(at * 2.3 + 5.1) * 0.27 + gasNoise(at * 6.1 + 2.7) * 0.13; }
/** Soil and turf seen from above: broad lush and parched patches, clods that catch the light and hollows that lie in shade. */
void openGround(inout vec3 albedo, inout vec3 N, inout float ao) {
  float level = smoothstep(0.70, 0.88, N.y);
  if (level <= 0.0) return;
  float broad = gasNoise(v_world.xz * 0.028 + 11.0) * 0.55 + gasNoise(v_world.xz * 0.13) * 0.45;
  albedo *= mix(vec3(1.0), mix(LUSH, PARCHED, smoothstep(0.28, 0.72, broad)), level);
  float near = 1.0 - smoothstep(BUMP_REACH * 0.4, BUMP_REACH, length(u_camPos.xyz - v_world));
  if (near <= 0.0) return;
  float here = clodHeight(v_world.xz);
  vec2 slope = vec2(clodHeight(v_world.xz + vec2(BUMP_STEP, 0.0)), clodHeight(v_world.xz + vec2(0.0, BUMP_STEP))) - here;
  N = normalize(N - vec3(slope.x, 0.0, slope.y) * (1.5 * near * level));
  float hollow = 1.0 - smoothstep(0.30, 0.55, here);
  albedo *= 1.0 - 0.30 * hollow * near * level;
  ao *= 1.0 - 0.30 * hollow * near * level;
}
vec3 paintedStreet(vec3 albedo, vec3 N) {
  float street = smoothstep(0.80, 0.95, N.y);
  float worn = gasNoise(v_world.xz * 0.09) * 0.6 + gasNoise(v_world.xz * 0.31 + 7.7) * 0.4;
  return albedo * mix(vec3(1.0), mix(vec3(0.78, 0.80, 0.88), vec3(1.10, 1.05, 0.96), smoothstep(0.25, 0.75, worn)), street);
}

float loomingCover() {
  vec3 toFocus = u_focus.xyz + vec3(0.0, 1.0, 0.0) - u_camPos.xyz;
  float far = length(toFocus);
  vec3 dir = toFocus / max(far, 1e-3);
  vec3 off = v_world - u_camPos.xyz;
  float along = dot(off, dir);
  float cover = smoothstep(3.0, 9.0, length(off));
  if (along > 0.0 && along < far) cover = min(cover, smoothstep(1.6, 4.0, length(off - dir * along)));
  return cover;
}

const float HERO_MIDDLE = 1.15, FLOOR_MARGIN = 0.15;
const float WALL_AT_THE_HERO = 0.3, OPENING_ON_SCREEN = 0.3, OPENING_EDGE = 0.9;

bool cutAway() {
  if (u_cameraCutaway.w <= 0.0) return false;
  float floorLevel = u_cameraCutaway.y - HERO_MIDDLE + FLOOR_MARGIN;
  if (v_world.y < floorLevel && u_camPos.y > floorLevel) return false;
  vec3 toHero = u_cameraCutaway.xyz - u_camPos.xyz;
  float far = length(toHero);
  vec3 dir = toHero / max(far, 1e-3);
  float along = dot(v_world - u_camPos.xyz, dir);
  if (along <= 0.0 || along > far - WALL_AT_THE_HERO) return false;
  float opening = max(u_cameraCutaway.w / far, OPENING_ON_SCREEN) * along;
  float aside = length(v_world - u_camPos.xyz - dir * along);
  return 1.0 - smoothstep(opening * OPENING_EDGE, opening, aside) > bayer4x4(ivec2(gl_FragCoord.xy));
}
)" + R"(
void main() {
  if (u_isCharacterPass == 0 && cutAway()) discard;

  PbrInstance inst = u_pbrInst[v_inst];
  if (fadedAway(inst.meta.z)) discard;
  if ((inst.meta.z & LOOMING) != 0 && loomingCover() < bayer4x4(ivec2(gl_FragCoord.xy))) discard;
  PbrMaterial mat = u_pbrMat[inst.meta.y];
  int ruinSlot = (inst.meta.z >> 8) & 255;
  float brokenEdge = ruinEdge(ruinSlot, v_world);
  if (brokenEdge < 0.0) discard;

  vec4 bc = texture(u_pbrBaseColor, v_uv, u_mipBias);
  bool painted = handPainted() && u_isCharacterPass != 0;
  bool paintedTown = handPainted() && u_isCharacterPass == 0 && mat.shadingModel < 3u;
  if (painted && mat.alphaMode != 1u) bc.rgb = mix(bc.rgb, texture(u_pbrBaseColor, v_uv, PAINT_MIP_BIAS + u_mipBias).rgb, style.flatPaint);
  float alpha = bc.a * mat.baseColor.a * v_color.a;
  if (mat.alphaMode == 1u) {
    float sharpened = (alpha - mat.emissiveCutoff.w) / max(fwidth(alpha), 1e-4) + mat.emissiveCutoff.w;
    if (sharpened < mat.emissiveCutoff.w) discard;
  }

  vec3 N = normalize(v_normal);
  if (mat.doubleSided != 0u && !gl_FrontFacing) N = -N;
  vec3 T = normalize(v_tangent - N * dot(N, v_tangent));
  vec3 B = cross(N, T) * v_bitangentSign;
  vec3 nmSample = texture(u_pbrNormal, v_uv, u_mipBias).xyz * 2.0 - 1.0;
  nmSample.xy *= mat.params.z * (paintedTown ? TOWN_NORMAL_SHARE : 1.0);
  nmSample.z = sqrt(max(1.0 - dot(nmSample.xy, nmSample.xy), 0.0));
  vec3 Nw = normalize(T * nmSample.x + B * nmSample.y + N * nmSample.z);

  vec3 albedo = bc.rgb * mat.baseColor.rgb;
  if ((mat.flags & 1u) != 0u && (inst.meta.w & 15) != 0) {
    vec4 mask = texture(u_pbrDyeMask, v_uv);
    float lum = clamp(dot(albedo, vec3(0.299, 0.587, 0.114)) * 1.45, 0.25, 1.25);
    vec3 dyed = albedo;
    int dye = inst.meta.w >> 8;
    if ((inst.meta.w & 1) != 0) dyed = mix(dyed, u_pbrExtra[dye].rgb * lum, mask.r);
    if ((inst.meta.w & 2) != 0) dyed = mix(dyed, u_pbrExtra[dye + 1].rgb * lum, mask.g);
    if ((inst.meta.w & 4) != 0) dyed = mix(dyed, u_pbrExtra[dye + 2].rgb * lum, mask.b);
    if ((inst.meta.w & 8) != 0) dyed = mix(dyed, u_pbrExtra[dye + 3].rgb * lum, mask.a);
    albedo = dyed;
  }

  if (paintedTown) {
    albedo = calmedStone(paintedStreet(paintedWall(albedo, N, mat.params.x), N), N, mat.params.x);
    if ((mat.flags & CLOTH) != 0u) Nw = clothRipple(Nw, T);
  }

  vec3 orm = texture(u_pbrOrm, v_uv, u_mipBias).rgb;
  float ao = mix(1.0, orm.r, mat.params.w) * v_color.y;
  float rough = clamp(orm.g * mat.params.y, 0.04, 1.0);
  float metal = clamp(orm.b * mat.params.x, 0.0, 1.0);
  if (paintedTown) ao = pow(ao, mix(1.0, STONE_CAVITY, u_stoneCalm));
  Bounce bounce = bounceAt(v_world, N);
  if (paintedTown && mat.alphaMode != 2u && mat.shadingModel == 0u) weatherTown(albedo, rough, N, metal, bounce.sky.w, bounce.height, -2 - inst.meta.x);
  if (paintedTown && (mat.flags & EARTH) != 0u) openGround(albedo, Nw, ao);
  if (paintedTown && mat.alphaMode != 2u) rough = max(rough, mix(TOWN_ROUGHNESS_FLOOR, 0.34, metal));

  vec3 emissive = mat.emissiveCutoff.rgb;
  if ((mat.flags & 2u) != 0u) emissive *= texture(u_pbrEmissive, v_uv).rgb;
  int heldSlot = -1;
  float heldShare = u_heldCount > 0 && paintedTown && inst.meta.x <= -2 && mat.alphaMode != 2u && mat.shadingModel == 0u ? heldBy(v_world, heldSlot) : 0.0;
  if (heldShare > 0.0) takenOver(albedo, rough, emissive, N, metal, bounce.height, heldShare, u_heldTone[heldSlot]);

  if (mat.shadingModel == 3u) {
    vec2 wp = v_world.xz;
    float p1 = dot(wp, vec2(0.37, 0.21)) + u_time * 1.15;
    float p2 = dot(wp, vec2(-0.29, 0.44)) - u_time * 0.95;
    float p3 = dot(wp, vec2(0.81, -0.53)) + u_time * 1.85;
    float p4 = dot(wp, vec2(-1.35, -0.97)) - u_time * 2.40;
    vec2 grad = vec2(0.37, 0.21) * cos(p1) * 0.042
              + vec2(-0.29, 0.44) * cos(p2) * 0.038
              + vec2(0.81, -0.53) * cos(p3) * 0.020
              + vec2(-1.35, -0.97) * cos(p4) * 0.011;
    vec2 fOff = v_uv - vec2(0.5);
    float fR = length(fOff);
    vec2 fDir = fR > 1e-4 ? fOff / fR : vec2(0.0);
    float ring1 = cos(fR * 34.0 - u_time * 5.2) * exp(-fR * 2.4);
    float ring2 = cos(fR * 62.0 - u_time * 7.8) * exp(-fR * 3.8) * 0.5;
    grad += fDir * ((ring1 + ring2) * 0.055);
    vec2 micro = vec2(sin(wp.x * 9.3 + u_time * 2.7) * cos(wp.y * 8.7 - u_time * 2.1),
                      cos(wp.x * 8.1 - u_time * 2.4) * sin(wp.y * 9.7 + u_time * 2.9));
    grad += micro * 0.016;
    vec3 wN = normalize(vec3(-grad.x, 1.0, -grad.y));
    Nw = normalize(mix(Nw, wN, 0.90));
    albedo = mix(albedo * 0.52, vec3(0.025, 0.10, 0.15), 0.68);
    rough = 0.042;
    metal = 0.02;
    ao = 1.0;
  } else if (mat.shadingModel == 4u) {
    float horiz = v_world.x * 0.55 + v_world.z * 0.55;
    float fall = v_world.y * 0.42 + u_time * 3.8;
    float f1 = sin(horiz * 3.6 + sin(fall * 1.4)) * 0.5 + 0.5;
    float f2 = sin(horiz * 7.2 - fall * 2.3) * 0.5 + 0.5;
    float streak = smoothstep(0.22, 0.88, f1 * 0.62 + f2 * 0.48);
    albedo = mix(vec3(0.06, 0.36, 0.42), vec3(0.56, 0.94, 0.96), streak);
    emissive = mix(vec3(0.05, 0.32, 0.38), vec3(0.38, 0.88, 0.86), streak) * 0.72;
    rough = 0.18;
    metal = 0.0;
    ao = 1.0;
  } else if (mat.shadingModel == 5u) {
    float vFlow = v_uv.y * 5.0 - u_time * 1.1;
    float n1 = sin(v_uv.x * 11.0 + sin(vFlow * 1.7)) * cos(vFlow * 2.3 + sin(v_uv.x * 7.0));
    float n2 = sin(v_uv.x * 23.0 - vFlow * 3.8) * 0.5;
    float heat = clamp(0.55 + 0.42 * n1 + 0.25 * n2, 0.0, 1.0);
    float pulse = 0.88 + 0.12 * sin(u_time * 2.4 + v_world.y * 0.35);
    vec3 crust = vec3(0.16, 0.05, 0.02);
    vec3 hotCol = mix(vec3(1.0, 0.26, 0.02), vec3(1.0, 0.82, 0.24), smoothstep(0.45, 0.95, heat));
    albedo = mix(crust, hotCol, smoothstep(0.2, 0.8, heat));
    emissive = hotCol * (0.45 + 2.45 * pow(heat, 1.8)) * pulse;
    rough = mix(0.75, 0.18, heat);
    metal = 0.0;
    ao = 1.0;
  }

  if (brokenEdge < 1e2) {
    albedo = mix(vec3(0.17, 0.105, 0.075), albedo, smoothstep(0.12, 0.5, brokenEdge) * 0.82 + 0.0);
    emissive = vec3(0.0);
    rough = max(rough, 0.8);
  }

  Surface s;
  s.albedo = albedo;
  s.rough = rough;
  s.metal = metal;
  s.ao = ao;
  s.N = Nw;
  s.emissive = emissive;
  s.translucency = 0.0;

  if (painted && mat.shadingModel != 3u) {
    s.N = facetNormal(N, v_world, style.facet);
    if ((inst.meta.z & LOOMING) != 0 && (mat.flags & WORN) != 0u) wearColossus(s, v_masks);
    else wearFigure(s);
    vec3 paintedLight, paintedFill;
    shadePainted(s, v_world, 0.0, paintedLight, paintedFill);
    float struck = float((inst.meta.z >> 16) & 255) / 255.0;
    paintedLight += vec3(1.0, 0.86, 0.66) * (struck * (0.35 + dot(paintedFill, LUMINANCE) * 2.0));
    float overheated = float((inst.meta.z >> 24) & 127) / 127.0;
    bool frozen = ((inst.meta.z >> 31) & 1) != 0;
    if (frozen && overheated > 0.0) {
      vec3 view = normalize(u_camPos.xyz - v_world);
      float rimmed = pow(1.0 - clamp(dot(s.N, view), 0.0, 1.0), 2.0), light = 0.55 + 0.45 * dot(s.N, normalize(u_sunDir.xyz));
      float facets = fract(sin(dot(floor(v_world * 7.0 + s.N * 1.5), vec3(12.9898, 78.233, 37.719))) * 43758.5453);
      vec3 ice = mix(vec3(0.16, 0.42, 0.66), vec3(0.62, 0.88, 1.02), clamp(rimmed + 0.3 * facets + 0.25 * max(s.N.y, 0.0), 0.0, 1.0)) * light * iceLight();
      paintedLight = mix(paintedLight, ice, overheated * 0.86);
      paintedFill *= 1.0 - 0.5 * overheated;
    } else if (overheated > 0.0) {
      float facing = clamp(dot(s.N, normalize(u_camPos.xyz - v_world)), 0.0, 1.0);
      vec3 ember = mix(vec3(0.95, 0.03, 0.012), vec3(2.3, 0.16, 0.03), smoothstep(0.75, 1.0, overheated) * facing);
      float throb = 0.82 + 0.18 * sin(u_time * mix(7.0, 26.0, overheated));
      paintedLight = mix(paintedLight, ember * (0.35 + 0.65 * facing), overheated * 0.8 * throb);
    }
    paintedLight += figureRim((inst.meta.z & FOE) != 0 ? STANDING_FOE : 0, s.N, v_world);
    paintedLight += pointLights(v_world, s.N, normalize(u_camPos.xyz - v_world), s.albedo, max(s.rough, 0.6), 0.0);
    o_direct = vec4(paintedLight, 1.0);
    o_ambient = vec4(paintedFill, 1.0);
    o_gbuf = vec4(s.N, max(s.rough, 0.6));
    o_vel = (v_hasVel > 0.5 && v_currClip.w > 1e-4 && v_prevClip.w > 1e-4) ? (v_currClip.xy / v_currClip.w - v_prevClip.xy / v_prevClip.w) * 0.5 : vec2(0.0);
    return;
  }

  if (u_isCharacterPass == 0 && mat.shadingModel < 3u) {
    float cavity = clamp(dot(s.N, N), 0.0, 1.0);
    s.ao *= mix(0.76, 1.0, cavity * cavity);
    if (dot(s.emissive, s.emissive) > 0.04 && abs(N.y) < 0.65 && (mat.flags & LAMP) == 0u) {
      vec3 wT = normalize(cross(vec3(0.0, 1.0, 0.0), N));
      float wx = dot(v_world, wT);
      float wy = v_world.y;
      vec2 cell = floor(vec2(wx / 2.6, wy / 3.2));
      vec2 fCell = fract(vec2(wx / 2.6, wy / 3.2));
      float wallPlane = floor(dot(v_world, N) * 0.35);
      float h1 = fract(sin(dot(vec3(cell, wallPlane), vec3(127.1, 311.7, 74.7))) * 43758.5453);
      float h2 = fract(h1 * 37.31);
      float h3 = fract(h1 * 91.17);
      float vGrad = mix(0.62, 1.18, smoothstep(0.05, 0.85, fCell.y));
      float band = mix(0.84, 1.0, smoothstep(0.12, 0.28, fCell.y));
      float side = min(fCell.x, 1.0 - fCell.x);
      float drape = 1.0 - smoothstep(0.06, 0.17 + 0.08 * fCell.y, side);
      float curtain = 1.0 - drape * 0.46 * step(0.50, h3);
      vec3 winTint = vec3(1.06, 0.94, 0.74);
      float winGain = 0.42 + 0.76 * h2;
      if (wy > 4.2 && h1 < 0.28) {
        winTint = vec3(0.32, 0.44, 0.68);
        winGain = 0.07 + 0.06 * h2;
        s.rough = min(s.rough, 0.14);
      } else if (h1 > 0.90) {
        winTint = vec3(0.76, 0.96, 1.04);
        winGain *= 0.86;
      } else if (h1 > 0.72) {
        float flk = 0.94 + 0.06 * sin(u_time * (4.0 + 3.0 * h2) + h1 * 30.0);
        winTint = vec3(1.24, 0.72, 0.42) * flk;
        winGain *= 1.08;
      }
      s.emissive *= winTint * (winGain * vGrad * band * curtain);
      if (heldShare > 0.0) s.emissive = mix(s.emissive, u_heldTone[heldSlot].rgb * (1.5 * dot(s.emissive, LUMINANCE)), heldShare * 0.85);
    }
    if (u_sunColor.w >= 6.0 && !paintedTown) {
      float camD = length(u_camPos.xyz - v_world);
      float microFade = 1.0 - smoothstep(14.0, 42.0, camD);
      if (microFade > 0.005) {
        vec3 mp = v_world * 3.7;
        float m1 = gasNoise(mp.xz + mp.y * 0.71);
        float m2 = gasNoise(mp.xy * 2.1 + mp.z * 1.37 + 5.3);
        float m3 = gasNoise(mp.yz * 2.1 + mp.x * 1.13 + 11.7);
        vec3 microN = vec3(m2 - 0.5, (m1 - 0.5) * 0.45, m3 - 0.5) * (0.14 * microFade * (1.0 - 0.5 * s.metal));
        s.N = normalize(s.N + microN);
        s.rough = clamp(s.rough + (m1 - 0.5) * 0.09 * microFade, 0.04, 1.0);
        s.albedo *= 1.0 + (m1 - 0.5) * 0.07 * microFade;
      }
      float edgeFade = 1.0 - smoothstep(22.0, 70.0, camD);
      if (edgeFade > 0.005) {
        float curv = length(fwidth(N)) / max(length(fwidth(v_world)), 1e-4);
        float edgeBevel = smoothstep(2.4, 12.0, curv) * edgeFade;
        s.albedo = mix(s.albedo, min(s.albedo * 1.24 + vec3(0.015), vec3(0.96)), edgeBevel * 0.35);
        s.rough = clamp(s.rough - edgeBevel * 0.08, 0.04, 1.0);
      }
      if (abs(N.y) < 0.52) {
        float streak = gasNoise(vec2(v_world.x * 0.55 + v_world.z * 0.55, v_world.y * 0.14));
        float grime = smoothstep(0.35, 0.85, streak) * (1.0 - smoothstep(0.0, 6.5, max(v_world.y, 0.0)));
        float soot = smoothstep(0.52, 0.92, gasNoise(v_world.xz * 0.18 + vec2(v_world.y * 0.09, 3.1)));
        float weatherAmt = clamp(grime * 0.24 + soot * 0.10, 0.0, 0.30);
        s.albedo *= 1.0 - weatherAmt * (1.0 - 0.5 * s.metal);
        s.rough = clamp(s.rough + weatherAmt * 0.14, 0.04, 1.0);
      }
    }
    if ((inst.meta.z & 1) == 0) {
      if (mat.shadingModel == 0u && s.metal < 0.25 && N.y > 0.65 && dot(s.emissive, s.emissive) < 0.01 && v_world.y > -0.3 && v_world.y < 2.6) {
        float grain = gasNoise(v_world.xz * 7.5) * 0.6 + gasNoise(v_world.xz * 19.3 + vec2(4.7, 9.1)) * 0.4;
        float rimCurv = clamp(length(fwidth(N)) / max(length(fwidth(v_world)), 1e-4), 0.0, 20.0);
        float rimWear = smoothstep(0.5, 6.0, rimCurv) * smoothstep(2.4, 0.2, abs(v_world.y - 0.8));
        float splash = smoothstep(0.32, 0.85, grain) * smoothstep(2.2, 0.15, abs(v_world.y - 0.65)) * u_weather.x * 0.8;
        s.albedo *= (0.94 + 0.12 * grain) * (1.0 - 0.22 * splash) * (1.0 + 0.08 * rimWear);
        s.rough = clamp(mix(s.rough, 0.14, splash * 0.72) - 0.06 * rimWear, 0.04, 1.0);
      }
      applyWetness(s, v_world, 0.85 * (1.0 - s.metal), s.N.y > 0.88);  // GASLIGHT
    }
    vec3 dNdx = dFdx(s.N);
    vec3 dNdy = dFdy(s.N);
    float variance = clamp(max(dot(dNdx, dNdx), dot(dNdy, dNdy)), 0.0, 0.18);
    s.rough = clamp(sqrt(s.rough * s.rough + variance * 0.35), 0.03, 1.0);
  }
)" + R"(
  vec3 V = normalize(u_camPos.xyz - v_world);
  vec3 L = u_sunDir.xyz;
  float NoV = max(dot(s.N, V), 1e-4);
  float NoL = dot(s.N, L);
  float a = max(s.rough * s.rough, 0.002);
  vec3 f0 = mix(vec3(0.04), s.albedo, s.metal);
  vec3 diffColor = s.albedo * (1.0 - s.metal);
  vec2 brdf = texture(u_brdfLut, vec2(NoV, s.rough)).rg;
  vec3 multiScatter = 1.0 + f0 * (1.0 / max(brdf.x + brdf.y, 0.05) - 1.0);
  float clothMask = (mat.shadingModel == 0u) ? (1.0 - smoothstep(0.05, 0.25, s.metal)) * smoothstep(0.50, 0.78, s.rough) : 0.0;
  float rainCoat = ((inst.meta.z & 1) == 0 && mat.shadingModel < 3u && !paintedTown) ? u_weather.x * smoothstep(0.10, 0.85, s.N.y) * (1.0 - 0.5 * s.metal) : 0.0;

  float viewDepth = dot(v_world - u_camPos.xyz, -vec3(u_view[0][2], u_view[1][2], u_view[2][2]));
  float sh = (NoL > 0.0 || mat.shadingModel == 1u || mat.shadingModel == 2u) ? shadowFactor(v_world, s.N, viewDepth) : 0.0;

  vec3 direct = vec3(0.0);
  if (NoL > 0.0) {
    vec3 H = normalize(V + L);
    float NoH = max(dot(s.N, H), 0.0);
    float VoH = max(dot(V, H), 0.0);
    vec3 F = F_Schlick(f0, VoH);
    vec3 spec = D_GGX(NoH, a) * V_SmithGGX(NoV, NoL, a) * F * multiScatter;
    if (mat.shadingModel == 1u) {
      float aOil = max(a * 0.22, 0.015);
      spec += D_GGX(NoH, aOil) * V_SmithGGX(NoV, NoL, aOil) * F_Schlick(vec3(0.028), VoH) * 0.26;
    } else if (s.metal > 0.55) {
      float ToH = dot(T, H);
      float brushed = pow(max(sqrt(max(1.0 - ToH * ToH, 0.0)), 0.0), mix(18.0, 64.0, 1.0 - s.rough));
      spec += f0 * (brushed * 0.22 * s.metal);
    }
    if (clothMask > 0.01) {
      float sin2H = max(1.0 - NoH * NoH, 1e-4);
      float sheenD = (2.0 + 1.0 / max(s.rough, 0.25)) * pow(sin2H, 0.5 / max(s.rough, 0.25)) / (2.0 * PI);
      vec3 sheenCol = mix(s.albedo, vec3(0.95, 0.90, 0.84), 0.45);
      spec += sheenCol * (sheenD * 0.09 * clothMask);
    }
    if (rainCoat > 0.01) {
      float aCoat = 0.004;
      float Fc = 0.04 + 0.96 * pow(1.0 - VoH, 5.0);
      spec += vec3(D_GGX(NoH, aCoat) * V_SmithGGX(NoV, NoL, aCoat) * Fc * rainCoat * 0.65);
    }
    direct = (diffColor * (1.0 - F) / PI + spec) * u_sunColor.rgb * NoL * sh;
  }

  if (mat.shadingModel == 1u) {
    float wrap = clamp((NoL + 0.48) / 1.48, 0.0, 1.0);
    float scatter = pow(1.0 - clamp(abs(NoL), 0.0, 1.0), 1.85) * wrap;
    direct += diffColor * vec3(0.95, 0.26, 0.13) * (scatter * 0.34) * u_sunColor.rgb * mix(0.32, 1.0, sh);
  } else if (mat.shadingModel == 2u) {
    vec3 H = normalize(V + L);
    vec3 Bshift = normalize(B + s.N * 0.15);
    float BtH = dot(Bshift, H);
    float aniso = pow(max(sqrt(max(1.0 - BtH * BtH, 0.0)), 0.0), 42.0);
    direct += mix(s.albedo * 1.45, vec3(0.62, 0.44, 0.28), 0.35) * (aniso * 0.16 * max(NoL + 0.25, 0.0)) * u_sunColor.rgb * sh;
  } else if (mat.shadingModel == 3u && NoL > 0.0) {
    vec3 H = normalize(V + L);
    float sparkle = pow(max(dot(s.N, H), 0.0), 220.0);
    direct += u_sunColor.rgb * sparkle * (1.6 * sh);
  }

  vec3 lamps = pointLights(v_world, s.N, V, s.albedo, s.rough, s.metal);  // GASLIGHT
  direct += paintedTown ? mix(lamps, calmedLamps(lamps, smoothstep(0.75, 0.95, N.y)), u_stoneCalm) : lamps;
  direct += s.emissive;

  vec3 R = reflect(-V, s.N);
  float localBoost = 1.0;
  vec3 probeTint = probeEnvironmentTint(v_world, R, localBoost);
  vec3 irradiance = texture(u_iblIrradiance, s.N).rgb * u_fog.w * probeTint * localBoost;
  irradiance *= skyShare(bounce.sky, s.N);
  if (u_weather.w > 0.5) irradiance = vec3(dot(irradiance, vec3(0.2126, 0.7152, 0.0722)));
  float maxMip = 5.0;
  vec3 prefiltered = textureLod(u_iblPrefilter, R, s.rough * maxMip).rgb * u_fog.w * probeTint * localBoost * skyShare(bounce.sky, R);
  if (u_weather.w > 0.5) prefiltered = vec3(dot(prefiltered, vec3(0.2126, 0.7152, 0.0722)));
  vec3 F_env = f0 + (max(vec3(1.0 - s.rough), f0) - f0) * pow(1.0 - NoV, 5.0);
  vec3 kD_env = (1.0 - F_env) * (1.0 - s.metal);
  float horizOcc = clamp(1.0 + dot(R, N), 0.0, 1.0);
  horizOcc *= horizOcc;
  float sAO = specOcclusion(NoV, s.ao, s.rough);
  vec3 specEnv = prefiltered * (F_env * brdf.x + brdf.y) * multiScatter * horizOcc;
  if (rainCoat > 0.01) {
    vec3 coatEnv = textureLod(u_iblPrefilter, R, 0.35).rgb * u_fog.w * probeTint * localBoost;
    if (u_weather.w > 0.5) coatEnv = vec3(dot(coatEnv, vec3(0.2126, 0.7152, 0.0722)));
    float coatF = 0.04 + 0.96 * pow(1.0 - NoV, 5.0);
    specEnv += coatEnv * (coatF * rainCoat * 0.55 * horizOcc);
  }
  if (mat.shadingModel == 3u) {
    float fresW = mix(0.08, 0.96, pow(1.0 - NoV, 4.0));
    specEnv = prefiltered * (fresW * 1.45);
  }
  vec3 clothAmbient = clothMask > 0.01 ? mix(s.albedo, vec3(0.95, 0.90, 0.84), 0.45) * irradiance * (pow(1.0 - NoV, 3.6) * 0.28 * clothMask * s.ao) : vec3(0.0);
  vec3 ambient = kD_env * s.albedo * irradiance * s.ao + specEnv * sAO + clothAmbient;
  if (handPainted() && mat.shadingModel != 3u) ambient = ambient * DETAILED_FILL_SHARE + s.albedo * PAINT_MOONLIGHT * (u_misc.y * s.ao * (1.0 - s.metal));
  ambient += diffColor * bounce.light * (s.ao / PI);
  if (u_isCharacterPass == 0 && s.metal > 0.55) {
    ambient += s.albedo * max(irradiance, vec3(0.06, 0.045, 0.032)) * (0.20 * s.metal * sAO);
  }

  if (u_isCharacterPass != 0) {
    vec3 camRight = vec3(u_view[0][0], u_view[1][0], u_view[2][0]);
    vec3 camUp = vec3(u_view[0][1], u_view[1][1], u_view[2][1]);
    vec3 keyDir = normalize(V * 0.48 + camUp * 0.58 + camRight * 0.66);
    vec3 fillDir = normalize(V * 0.60 + camUp * 0.24 - camRight * 0.76);
    vec3 rimDir = normalize(-V * 0.38 + camUp * 0.60 - camRight * 0.70);
    float wrapK = clamp((dot(s.N, keyDir) + (mat.shadingModel == 1u ? 0.42 : 0.34)) / (mat.shadingModel == 1u ? 1.42 : 1.34), 0.0, 1.0);
    float wrapF = clamp((dot(s.N, fillDir) + 0.56) / 1.56, 0.0, 1.0);
    vec3 keyCol = u_weather.w > 0.5 ? vec3(1.56, 1.34, 1.04) : vec3(1.28, 1.06, 0.82);
    vec3 fillCol = u_weather.w > 0.5 ? vec3(0.64, 0.74, 0.90) : vec3(0.56, 0.70, 0.88);
    float charGain = u_weather.w > 0.5 ? 1.0 : clamp(dot(irradiance, vec3(0.2126, 0.7152, 0.0722)) * 0.72 + 0.36, 0.40, 1.05);
    float sunLum = dot(u_sunColor.rgb, vec3(0.2126, 0.7152, 0.0722));
    if (u_weather.w < 0.5) charGain += clamp(sunLum * 0.16, 0.0, 1.6);
    float sunHit = (u_weather.w < 0.5 && u_sunDir.w > 0.5) ? max(dot(s.N, u_sunDir.xyz), 0.0) : 0.0;
    float sunAtten = mix(1.0, 0.45, smoothstep(0.05, 0.65, sunHit));
    vec3 cDiff = diffColor * (keyCol * (wrapK * 0.56) + fillCol * (wrapF * 0.22)) * sunAtten;
    if (mat.shadingModel == 1u) {
      float term = pow(1.0 - clamp(abs(dot(s.N, keyDir)), 0.0, 1.0), 1.8) * wrapK;
      cDiff += diffColor * vec3(0.96, 0.40, 0.24) * (term * 0.34);
      float peach = pow(1.0 - NoV, 3.0) * (0.35 + 0.65 * wrapK);
      cDiff += (s.albedo * 0.45 + vec3(0.18, 0.12, 0.09)) * (peach * 0.22);
    } else if (mat.shadingModel == 0u && s.metal < 0.25) {
      float clothSheen = pow(1.0 - NoV, 3.2) * (1.0 - s.metal) * (0.35 + 0.65 * s.rough) * (0.4 + 0.6 * wrapK);
      cDiff += (s.albedo * 0.42 + vec3(0.08, 0.07, 0.06)) * (clothSheen * 0.32);
    }
    vec3 Hk = normalize(V + keyDir);
    float NoLk = max(dot(s.N, keyDir), 0.0);
    float NoHk = max(dot(s.N, Hk), 0.0);
    float VoHk = max(dot(V, Hk), 0.0);
    float ak = max(a, 0.032);
    vec3 cSpec = min(D_GGX(NoHk, ak) * V_SmithGGX(NoV, NoLk, ak) * F_Schlick(f0, VoHk) * NoLk * keyCol * mix(0.14, 1.62, s.metal), vec3(1.85));
    if (mat.shadingModel == 1u) {
      float aFine = max(a * 0.28, 0.018);
      cSpec += min(D_GGX(NoHk, aFine) * V_SmithGGX(NoV, NoLk, aFine) * F_Schlick(vec3(0.028), VoHk) * NoLk * keyCol * 0.22, vec3(0.35));
    }
    if (mat.shadingModel == 2u) {
      vec3 Bshift = normalize(B + s.N * 0.18);
      float BtHk = dot(Bshift, Hk);
      float anisoK = pow(max(sqrt(max(1.0 - BtHk * BtHk, 0.0)), 0.0), 38.0);
      cSpec += mix(s.albedo * 1.45, vec3(0.62, 0.44, 0.28), 0.35) * (anisoK * 0.20 * wrapK);
    }
    float strip = smoothstep(0.06, 0.62, R.y) + 0.84 * smoothstep(0.46, 0.90, dot(R, normalize(keyDir + camUp * 0.38)));
    float counterStrip = 0.56 * smoothstep(0.38, 0.86, dot(R, normalize(fillDir + camUp * 0.25)));
    vec3 warmBand = mix(vec3(0.18, 0.15, 0.14), vec3(1.36, 1.10, 0.80), clamp(strip * 0.66 + clamp(R.y * 0.5 + 0.5, 0.0, 1.0) * 0.34, 0.0, 1.0));
    vec3 mEnv = (warmBand + vec3(0.54, 0.66, 0.82) * counterStrip) * f0 * s.metal * (1.0 - s.rough * 0.38) * 1.72;
    float rim = pow(1.0 - NoV, 2.3) * clamp(dot(s.N, rimDir) * 0.55 + 0.56, 0.0, 1.0);
    vec3 rimCol = mix(s.albedo * 1.18 + vec3(0.14, 0.11, 0.09), max(s.albedo, vec3(0.38, 0.29, 0.18)) * 2.20, s.metal);
    vec3 cRim = rimCol * (rim * mix(0.20, 0.98, s.metal));
    direct += (cDiff + cSpec + mEnv + cRim) * charGain * (0.50 + 0.50 * s.ao);
  }

  if (playtestLighting()) {
    direct = s.emissive;
    ambient = playtestAmbient(s.albedo, s.N);
  }
  o_direct = vec4(direct, 1.0);
  o_ambient = vec4(ambient, 1.0);
  o_gbuf = vec4(s.N, s.metal > 0.45 ? -max(s.rough, 0.02) : max(s.rough, 0.02));
  o_vel = (v_hasVel > 0.5 && v_currClip.w > 1e-4 && v_prevClip.w > 1e-4) ? (v_currClip.xy / v_currClip.w - v_prevClip.xy / v_prevClip.w) * 0.5 : vec2(0.0);
}
)";

}  // namespace mm::shaders
