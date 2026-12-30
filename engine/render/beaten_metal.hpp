#pragma once
#include <string>

namespace mm {

constexpr int HEAD_BONE = 4, LEFT_HAND_BONE = 8, RIGHT_HAND_BONE = 15;

/** Gear bent by a few millimetres so that no plate is a perfect dome. Depends on the place alone, so seams stay closed; what the hands hold and the head wears (goggles with flat lenses) stays straight. */
inline const std::string BENT_GEAR_GLSL = "const uvec3 STRAIGHT_BONES = uvec3(" + std::to_string(HEAD_BONE) + "u, " + std::to_string(LEFT_HAND_BONE) + "u, " + std::to_string(RIGHT_HAND_BONE) + "u);" + R"(
const int LAST_GEAR_MATERIAL = 3;
const float GEAR_BEND = 0.0032;
vec3 bentGear(vec3 at, int material, uvec4 bones, vec4 weights) {
  if (material > LAST_GEAR_MATERIAL) return at;
  float straight = 0.0;
  for (int k = 0; k < 4; k++) straight += any(equal(uvec3(bones[k]), STRAIGHT_BONES)) ? weights[k] : 0.0;
  vec3 q = at * vec3(47.0, 39.0, 43.0);
  vec3 bend = vec3(sin(q.y + 1.7 * sin(0.6 * q.z)), sin(q.z + 1.3 * sin(0.7 * q.x)), sin(q.x + 1.9 * sin(0.5 * q.y)));
  return at + bend * (GEAR_BEND * (1.0 - clamp(straight, 0.0, 1.0)));
}
)";

inline const std::string BEATEN_METAL_GLSL = R"(
const vec3 TARNISH_WARM = vec3(0.34, 0.30, 0.22), TARNISH_COLD = vec3(0.42, 0.38, 0.36), VERDIGRIS = vec3(0.10, 0.19, 0.15);
const vec3 AGED_BRASS = vec3(0.68, 0.63, 0.62), AGED_STEEL = vec3(0.86, 0.86, 0.88);
const float SCRATCH_LIGHT = 0.50, SCRATCH_PATCHES = 15.0, DENT_DEPTH = 0.12;
const float WORN_METAL_ROUGH = 0.58, TARNISHED_ROUGH = 0.88, RUBBED_ROUGH = 0.42;
const float HAMMER_MARK = 0.026, HAMMER_FLATTENS = 0.36, STEEL_IS_SMOOTHER = 0.40, LEATHER_DENTS = 0.60;
vec3 patchHash(vec3 p) {
  p = fract(p * vec3(0.1031, 0.1030, 0.0973));
  p += dot(p, p.yxz + 33.33);
  return fract((p.xxy + p.yxx) * p.zyx);
}
float cornerOf(vec2 cell) { return 2.0 * patchHash(vec3(cell, 3.0)).x - 1.0; }
/** Smooth noise: x = value from -1 to 1, yz = its slope. */
vec3 wearNoise(vec2 p) {
  vec2 cell = floor(p), f = p - cell, w = f * f * (3.0 - 2.0 * f), slope = 6.0 * f * (1.0 - f);
  float a = cornerOf(cell), b = cornerOf(cell + vec2(1.0, 0.0)), c = cornerOf(cell + vec2(0.0, 1.0)), d = cornerOf(cell + 1.0);
  float twist = a - b - c + d;
  return vec3(a + (b - a) * w.x + (c - a) * w.y + twist * w.x * w.y, slope * vec2(b - a + twist * w.y, c - a + twist * w.x));
}
/** The hammer mark this point lies in: xyz = way from its middle in mark sizes, w = distance to the seam with the next mark. */
vec4 hammerMark(vec3 p) {
  vec3 q = p / HAMMER_MARK, base = floor(q - 0.5);
  float nearest = 9.0, second = 9.0;
  vec3 way = vec3(0.0);
  for (int k = 0; k < 8; ++k) {
    vec3 cell = base + vec3(k & 1, (k >> 1) & 1, k >> 2);
    vec3 d = q - cell - 0.5 - 0.62 * (patchHash(cell + 71.0) - 0.5);
    float off = dot(d, d);
    if (off < nearest) second = nearest, nearest = off, way = d;
    else second = min(second, off);
  }
  return vec4(way, sqrt(second) - sqrt(nearest));
}
float isBrass(vec3 albedo) { return smoothstep(1.4, 2.2, albedo.r / max(albedo.b, 0.02)); }
/** Few short nicks: every small patch has its own direction and most patches have none. */
float scratches(vec2 p, float pixel) {
  vec3 chance = patchHash(vec3(floor(p * SCRATCH_PATCHES), 7.0));
  if (chance.x > 0.34) return 0.0;
  float turn = 6.2831853 * chance.y, c = cos(turn), sn = sin(turn);
  vec2 inside = fract(p * SCRATCH_PATCHES) - 0.5, q = vec2(c * inside.x - sn * inside.y, sn * inside.x + c * inside.y);
  float bent = q.x + 0.10 * q.y * q.y + 0.12 * (chance.z - 0.5);
  float width = 0.022 * (1.0 - smoothstep(0.10, 0.36 * (0.5 + chance.z), abs(q.y)));
  return (1.0 - smoothstep(0.35 * width, width + 1e-4, abs(bent))) * step(0.002, width) * (1.0 - smoothstep(0.0010, 0.0035, pixel));
}
vec2 flattenedPlace(vec3 at, vec3 bindNormal) {
  vec3 side = abs(bindNormal);
  return side.x > max(side.y, side.z) ? at.zy : side.y > side.z ? at.xz : at.xy;
}
/** Metal that has been to war: tarnish in the hollows, rubbed edges and a few nicks. at and bindNormal belong to the resting body. */
void wearMetal(inout Surface s, vec3 at, vec3 bindNormal, float edge, float crease) {
  vec2 p = flattenedPlace(at, bindNormal);
  float warm = isBrass(s.albedo);
  float broad = wearNoise(p * 9.0 + at.yz * 3.0).x, fine = wearNoise(p * 41.0 + 5.0).x;
  float tarnish = clamp(smoothstep(-0.55, 0.50, broad + 0.45 * fine + 0.7 * crease) - 0.6 * edge, 0.0, 1.0);
  s.albedo *= mix(AGED_STEEL, AGED_BRASS, warm);
  s.albedo *= mix(vec3(1.0), mix(TARNISH_COLD, TARNISH_WARM, warm), mix(0.30, 0.55, warm) * tarnish);
  s.albedo = mix(s.albedo, VERDIGRIS, warm * 0.55 * smoothstep(0.35, 0.85, crease + 0.35 * fine));
  s.albedo = mix(s.albedo, s.albedo * 2.1 + 0.030, scratches(p, length(fwidth(at))) * SCRATCH_LIGHT);
  s.rough = clamp(mix(mix(WORN_METAL_ROUGH, TARNISHED_ROUGH, tarnish), RUBBED_ROUGH, clamp(edge, 0.0, 1.0)) + 0.10 * fine, 0.35, 0.95);
}
/** Beaten plate instead of a perfect curve: every hammer mark flattens its own patch, broad dents bend several of them. */
vec3 dentedNormal(vec3 N, vec3 at, vec3 bindNormal, vec3 axisX, vec3 axisY, float marks) {
  float visible = 1.0 - smoothstep(0.25, 0.7, length(fwidth(at)) / HAMMER_MARK);
  vec2 broad = wearNoise(at.xy * 17.0 + at.z * 13.0).yz, fine = wearNoise(at.zy * 47.0 + at.x * 29.0).yz;
  vec3 dents = DENT_DEPTH * (vec3(broad, broad.x - broad.y) + 0.35 * visible * vec3(fine.y, fine.x, -fine.x));
  vec4 mark = hammerMark(at);
  vec3 n = normalize(bindNormal), way = mark.xyz * smoothstep(0.0, 0.40, mark.w);
  way -= n * dot(way, n);
  float beaten = HAMMER_FLATTENS * visible * smoothstep(-0.6, 0.1, wearNoise(at.xz * 8.0 + at.y * 6.0).x);
  return normalize(N + marks * (dents - rotationFromAxes(axisX, axisY) * way * beaten));
}
)";

}
