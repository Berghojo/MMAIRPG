#pragma once
#include <string>

namespace mm {

/** Close-up life of painted figures: single hair strands with their sheen, pores, uneven skin, creased lips and brows of single hairs. */
inline const std::string LIVING_DETAIL_GLSL = R"(
const vec3 STRAND_WIDTHS = vec3(0.0065, 0.0021, 0.0008), STRAND_WEIGHTS = vec3(0.42, 0.36, 0.22);
const float STRAND_LENGTH = 26.0, STRAND_TILT = 0.55, STRAND_DARK = 0.34, STRAND_LIGHT = 1.90;
const vec3 HAIR_NEVER_BLACK = vec3(0.0300, 0.0245, 0.0235);
const float HAIR_SHEEN = 0.26, HAIR_SKY_SHEEN = 0.55;
const float PORE = 0.0009, SKIN_GRAIN = 0.0021, PORE_DEPTH = 0.13, GRAIN_DEPTH = 0.045;
const float SKIN_GLOSS = 0.050, LIP_GLOSS = 0.028, SKIN_EDGE_GLOSS = 0.10;

float stillSeen(float size, float pixel) { return 1.0 - smoothstep(0.35, 0.85, pixel / size); }

/** x = tone of the strand from 0 (gap) to 1 (crest), y = how it leans across. at = place across and along the strands in metres. */
vec2 combedStrands(vec2 at) {
  float pixel = length(fwidth(at));
  float sway = 0.0016 * sin(at.y * 41.0 + 23.0 * at.x);
  vec2 strand = vec2(0.5, 0.0);
  for (int k = 0; k < 3; k++) {
    float seen = stillSeen(STRAND_WIDTHS[k], pixel);
    if (seen <= 0.0) continue;
    vec2 cell = vec2(at.x + sway, at.y / STRAND_LENGTH) / STRAND_WIDTHS[k];
    vec3 lock = wearNoise(cell + float(k) * 17.0);
    strand += STRAND_WEIGHTS[k] * seen * vec2(0.5 * lock.x, lock.y);
  }
  return vec2(clamp(strand.x, 0.0, 1.0), strand.y);
}
void combHair(inout Surface s, inout vec3 N, vec3 along, vec2 strand) {
  s.albedo = max(s.albedo, HAIR_NEVER_BLACK) * mix(STRAND_DARK, STRAND_LIGHT, strand.x);
  N = normalize(N - cross(along, N) * (strand.y * STRAND_TILT));
}
/** Two shifted bands of light across the strands, from the sun and from the sky above. */
void hairSheen(Surface s, vec3 along, vec2 strand, vec3 wp, inout vec3 direct, inout vec3 ambient) {
  vec3 V = normalize(u_camPos.xyz - wp);
  float depth = dot(wp - u_camPos.xyz, -vec3(u_view[0][2], u_view[1][2], u_view[2][2]));
  vec3 hue = s.albedo / max(max(s.albedo.r, max(s.albedo.g, s.albedo.b)), 1e-3);
  vec3 tint = mix(vec3(1.0), hue, 0.62) * (0.03 + 0.97 * sqrt(max(s.albedo.r, max(s.albedo.g, s.albedo.b))));
  vec3 leaning = normalize(along + s.N * (0.16 * (strand.x - 0.5) - 0.06));
  float crest = 0.30 + 1.40 * strand.x * strand.x;
  float sun = softStrandHighlight(leaning, s.N, normalize(V + u_sunDir.xyz), 46.0) * smoothstep(-0.1, 0.35, dot(s.N, u_sunDir.xyz));
  float sky = softStrandHighlight(leaning, s.N, normalize(V + vec3(0.0, 1.0, 0.0)), 24.0);
  direct += tint * u_sunColor.rgb * (HAIR_SHEEN * crest * sun * shadowFactor(wp, s.N, depth));
  ambient += tint * skyRadiance(vec3(0.0, 1.0, 0.0), 4.0) * (u_fog.w * HAIR_SKY_SHEEN * crest * sky * s.ao);
}

vec3 onBindPlane(vec2 slope, vec3 bindNormal) {
  vec3 side = abs(bindNormal);
  return side.x > max(side.y, side.z) ? vec3(0.0, slope.y, slope.x) : side.y > side.z ? vec3(slope.x, 0.0, slope.y) : vec3(slope, 0.0);
}
/** Pores and fine grain as a lean of the normal; the skin between them is unevenly warm. */
vec3 poredSkin(inout Surface s, vec3 at, vec3 bindNormal, vec3 axisX, vec3 axisY) {
  vec2 p = flattenedPlace(at, bindNormal);
  float pixel = length(fwidth(at));
  float poresSeen = stillSeen(PORE, pixel), grainSeen = stillSeen(SKIN_GRAIN, pixel);
  vec3 pore = poresSeen > 0.0 ? wearNoise(p / PORE) : vec3(0.0), grain = grainSeen > 0.0 ? wearNoise(p / SKIN_GRAIN + 9.0) : vec3(0.0);
  float broad = wearNoise(p * 38.0 + at.yz * 7.0).x, patchy = wearNoise(p * 110.0 + 3.0).x;
  s.albedo *= 1.0 + vec3(0.030, -0.018, -0.026) * broad + vec3(0.012, -0.010, -0.010) * patchy;
  s.albedo *= 1.0 - 0.10 * poresSeen * smoothstep(0.15, 0.85, -pore.x) + 0.05 * grainSeen * grain.x;
  return rotationFromAxes(axisX, axisY) * onBindPlane(PORE_DEPTH * poresSeen * pore.yz + GRAIN_DEPTH * grainSeen * grain.yz, bindNormal);
}
/** Coverage of a painted brow broken up into single hairs that fan outwards. */
float browHairs(float painted, vec3 at) {
  float seen = stillSeen(0.0011, length(fwidth(at)));
  float outwards = abs(at.x);
  vec2 cell = vec2((at.y - outwards * 0.55) / 0.00075, outwards / 0.0100);
  float hair = 0.5 + 0.5 * wearNoise(cell).x;
  float body = smoothstep(0.18, 0.80, painted);
  return body * mix(0.72, clamp(0.25 + 1.35 * smoothstep(0.62 - 0.55 * body, 0.95 - 0.55 * body, hair), 0.0, 0.94), seen);
}
/** Fibres of an iris: x = light and dark threads, y = darker flecks. ring = 0 at the pupil, 1 at the rim. */
vec2 irisThreads(float angle, float ring, float seed) {
  float turns = angle / 6.2831853 + 0.5;
  float seam = smoothstep(0.0, 0.04, turns) * smoothstep(1.0, 0.96, turns);
  float fine = wearNoise(vec2(turns * 92.0, ring * 2.6 + seed)).x, broad = wearNoise(vec2(turns * 31.0 + 7.0, ring * 1.7 + seed)).x;
  float flecks = smoothstep(0.35, 0.80, wearNoise(vec2(turns * 17.0, ring * 4.0 + seed + 5.0)).x);
  return vec2(0.5 + seam * (0.30 * fine + 0.24 * broad), seam * flecks);
}
/** Tendons and collarbones stay soft: drawn at full strength they look like scars at the throat. */
float softThroat(vec3 at) { return 1.0 - 0.65 * smoothstep(1.37, 1.42, at.y) * smoothstep(1.56, 1.50, at.y) * smoothstep(0.15, 0.09, abs(at.x)); }
float lipShare(vec3 paint) { return smoothstep(1.16, 1.42, paint.r / max(paint.g, 1e-3)); }
void creaseLips(inout Surface s, float lips, vec3 at) {
  float seen = stillSeen(0.0014, length(fwidth(at)));
  float crease = wearNoise(vec2(at.x / 0.0012, at.y / 0.011)).x;
  s.albedo *= 1.0 - lips * seen * 0.16 * smoothstep(-0.1, 0.8, crease);
}
/** Oily light on skin, stronger on moist lips and towards the outline. */
void skinGloss(Surface s, float lips, vec3 wp, inout vec3 direct, inout vec3 ambient) {
  vec3 V = normalize(u_camPos.xyz - wp);
  float depth = dot(wp - u_camPos.xyz, -vec3(u_view[0][2], u_view[1][2], u_view[2][2]));
  float towards = max(dot(s.N, normalize(V + u_sunDir.xyz)), 0.0);
  float shine = SKIN_GLOSS * pow(towards, 18.0) + (0.5 * SKIN_GLOSS + LIP_GLOSS * lips) * pow(towards, 90.0);
  float facing = dot(s.N, V);
  float edge = pow(1.0 - max(facing, 0.0), 4.0) * smoothstep(-0.20, 0.05, facing) * smoothstep(0.02, 0.14, dot(s.albedo, LUMINANCE));
  direct += u_sunColor.rgb * (shine * smoothstep(0.0, 0.3, dot(s.N, u_sunDir.xyz)) * shadowFactor(wp, s.N, depth));
  ambient += skyRadiance(reflect(-V, s.N), 4.0) * (u_fog.w * s.ao * (SKIN_EDGE_GLOSS * edge + 0.012));
}
)";

}  // namespace mm
