#pragma once
#include <string>

#include "engine/render/glsl.hpp"
#include "engine/render/shaders_effects.hpp"

namespace mm::shaders {

/** What very bright spots do inside a real lens: a long streak, mirrored ghosts, a faint halo and lit specks on the glass. */
inline const std::string LENS_FLARE_FS = R"(#version 450 core
layout(binding = 0) uniform sampler2D u_fine;
layout(binding = 1) uniform sampler2D u_soft;
layout(binding = 2) uniform sampler2D u_broad;
uniform float u_aspect;
in vec2 v_uv;
out vec4 o_color;
float hash(vec2 p) { return fract(sin(dot(p, vec2(12.9898, 78.233))) * 43758.5453); }
vec3 glaring(sampler2D from, vec2 uv, float least) {
  vec2 inside = step(vec2(0.0), uv) * step(uv, vec2(1.0));
  vec3 c = textureLod(from, uv, 0.0).rgb;
  float peak = max(c.r, max(c.g, c.b));
  return c * smoothstep(least, least * 3.0, peak) * inside.x * inside.y;
}
vec3 streak() {
  vec3 sum = vec3(0.0);
  float weight = 0.0;
  for (int k = -14; k <= 14; k++) {
    float away = float(k) / 14.0, share = exp(-abs(away) * 3.6);
    sum += glaring(u_fine, v_uv + vec2(sign(away) * pow(abs(away), 1.6) * 0.30, 0.0), 1.3) * share;
    weight += share;
  }
  return sum / weight * vec3(0.55, 0.78, 1.25);
}
vec3 ghosts() {
  vec2 across = vec2(0.5) - v_uv;
  vec3 sum = vec3(0.0);
  for (int k = 0; k < 5; k++) {
    float reach = k == 0 ? 0.45 : k == 1 ? 0.9 : k == 2 ? 1.35 : k == 3 ? 1.75 : 2.3;
    vec2 at = v_uv + across * reach;
    float central = pow(max(1.0 - length(at - 0.5) * 1.7, 0.0), 2.0);
    vec2 split = across * 0.022 * float(k + 1);
    vec3 seen = vec3(glaring(u_soft, at - split, 1.0).r, glaring(u_soft, at, 1.0).g, glaring(u_soft, at + split, 1.0).b);
    vec3 coat = k % 3 == 0 ? vec3(0.65, 0.85, 1.2) : k % 3 == 1 ? vec3(1.15, 0.8, 0.55) : vec3(0.7, 1.1, 0.85);
    sum += seen * coat * central;
  }
  return sum;
}
vec3 halo() {
  vec2 across = (vec2(0.5) - v_uv) * vec2(u_aspect, 1.0);
  float far = length(across);
  vec2 way = across / max(far, 1e-4) / vec2(u_aspect, 1.0) * 0.46;
  float ring = smoothstep(0.30, 0.46, far) * smoothstep(0.66, 0.50, far);
  return vec3(glaring(u_soft, v_uv + way * 0.97, 1.0).r, glaring(u_soft, v_uv + way, 1.0).g, glaring(u_soft, v_uv + way * 1.03, 1.0).b) * ring;
}
float specks() {
  float lit = 0.0;
  for (int layer = 0; layer < 2; layer++) {
    float cells = layer == 0 ? 9.0 : 21.0;
    vec2 p = v_uv * vec2(u_aspect, 1.0) * cells, id = floor(p), f = fract(p) - 0.5;
    float pick = hash(id + float(layer) * 17.0), radius = 0.10 + 0.22 * hash(id + 5.0);
    vec2 off = (vec2(hash(id + 1.7), hash(id + 9.1)) - 0.5) * 0.4;
    float d = length(f - off);
    lit += step(0.62, pick) * (smoothstep(radius, radius * 0.75, d) * 0.5 + smoothstep(0.05, 0.0, abs(d - radius * 0.9)) * 0.5) * (layer == 0 ? 0.6 : 0.4);
  }
  return lit;
}
void main() {
  vec3 broad = glaring(u_broad, v_uv, 0.35);
  o_color = vec4(streak() * 0.38 + ghosts() * 0.045 + halo() * 0.05 + broad * specks() * 0.35, 1.0);
}
)";

/** What the element in use does to the glass in front of the camera (`ElementalLens`). Only the edge of the picture is touched. */
inline const std::string ELEMENTAL_GLASS = EFFECT_KINDS + EFFECT_TAKES + R"(
layout(binding = 5) uniform sampler2D u_flare;
layout(binding = 33) uniform sampler2DArray u_takes;
layout(binding = 34) uniform sampler2DArray u_frost;
uniform float u_flareShare;
uniform float u_glassShare;
uniform int u_glassElement;
uniform float u_glassSeed;
struct Glass { vec2 bend; vec3 light; vec3 veilTone; float veil; };
float glassHash(vec2 p) { return fract(sin(dot(p, vec2(12.9898, 78.233))) * 43758.5453); }
vec4 glassFrame(int take, vec2 uv, float frame) { return textureLod(u_takes, vec3(uv, float(take) * TAKE_FRAMES + frame), 0.0); }
vec4 glassLoop(int take, vec2 uv, float turns) {
  float at = fract(turns) * TAKE_FRAMES, first = floor(at);
  return mix(glassFrame(take, uv, first), glassFrame(take, uv, mod(first + 1.0, TAKE_FRAMES)), at - first);
}
/** Which stretches of the edge are touched this time: a few soft patches, never the whole frame. */
float patches(vec2 uv) {
  float lit = 0.0;
  for (int k = 0; k < 5; k++) {
    float around = (float(k) + glassHash(vec2(u_glassSeed, float(k)))) / 5.0 * PI2;
    vec2 at = 0.5 + vec2(cos(around), sin(around)) * 0.62;
    lit += (0.45 + 0.55 * glassHash(vec2(float(k), u_glassSeed + 2.0))) * exp(-dot((uv - at) * 3.4, (uv - at) * 3.4));
  }
  return clamp(lit, 0.0, 1.0);
}
float glassNoise(vec2 p) {
  vec2 i = floor(p), f = fract(p);
  f = f * f * (3.0 - 2.0 * f);
  return mix(mix(glassHash(i), glassHash(i + vec2(1.0, 0.0)), f.x), mix(glassHash(i + vec2(0.0, 1.0)), glassHash(i + vec2(1.0)), f.x), f.y);
}
/** The edge singes: brown, then black, with a thin line of ember eating inwards and sparks along it. */
Glass singed(vec2 uv, float aspect, float away, float share) {
  vec2 p = uv * vec2(aspect, 1.0) + u_glassSeed;
  float grain = glassNoise(p * 7.0) * 0.5 + glassNoise(p * 17.0) * 0.3 + glassNoise(p * 41.0) * 0.2;
  float burnt = away - 1.32 + 0.14 * share + (grain - 0.5) * 0.22 + (patches(uv) - 0.35) * 0.13 * share;
  float brown = smoothstep(-0.10, 0.0, burnt), black = smoothstep(-0.005, 0.03, burnt);
  float flicker = 0.55 + 0.45 * glassNoise(vec2(u_time * 3.0, p.x * 5.0 + p.y * 7.0));
  float ember = exp(-pow(burnt / 0.0065, 2.0)) * flicker * smoothstep(0.45, 0.7, glassNoise(p * 9.0 + u_time * 0.35));
  Glass g;
  g.bend = (vec2(glassNoise(p * 5.0 + vec2(0.0, -u_time * 1.4)), glassNoise(p * 5.0 + vec2(7.0, -u_time * 1.4))) - 0.5) * 0.004 * brown * share;
  g.light = vec3(1.1, 0.27, 0.035) * ember * share;
  g.veilTone = mix(vec3(0.045, 0.018, 0.006), vec3(0.004, 0.003, 0.003), black);
  g.veil = (brown * 0.22 + black * 0.30) * share;
  return g;
}
vec4 driftingThreads(vec2 uv, float speed) {
  return glassLoop(TAKE_WISPS, vec2(uv.x * 0.7 + u_time * speed, uv.y), u_time * 0.12) * 0.7 + glassLoop(TAKE_WISPS, vec2(uv.x * 1.1 + u_time * speed * 1.6 + 0.4, 1.0 - uv.y), u_time * 0.1 + 0.5) * 0.5;
}
float arcsAlongEdge(vec2 uv, float share) {
  float lit = 0.0;
  for (int side = 0; side < 4; side++) {
    float tick = floor(u_time * 9.0 + float(side) * 0.37), pick = glassHash(vec2(tick, float(side)));
    if (pick > 0.05 + 0.13 * share) continue;
    float deep = side == 0 ? uv.x : side == 1 ? 1.0 - uv.x : side == 2 ? uv.y : 1.0 - uv.y, along = side < 2 ? uv.y : uv.x;
    float frame = floor(glassHash(vec2(tick, float(side) + 4.0)) * TAKE_FRAMES), start = glassHash(vec2(tick, float(side) + 8.0)) * 0.6;
    float ends = smoothstep(start, start + 0.12, along) * (1.0 - smoothstep(start + 0.3, start + 0.42, along));
    float across = deep / 0.13;
    if (across < 1.0) lit += glassFrame(TAKE_BOLT, vec2(across, along * 2.0), frame).b * ends * (1.0 - fract(u_time * 9.0 + float(side) * 0.37));
  }
  return lit;
}
Glass drops(vec2 uv, float aspect, float edge, float share) {
  Glass g = Glass(vec2(0.0), vec3(0.0), vec3(0.0), 0.0);
  for (int layer = 0; layer < 2; layer++) {
    float cells = layer == 0 ? 11.0 : 24.0;
    vec2 p = uv * vec2(aspect, 1.0) * cells;
    float slide = u_time * 0.22 * glassHash(vec2(floor(p.x), 3.0));
    p.y += slide + 0.25 * sin(slide * 5.0 + floor(p.x));
    vec2 id = floor(p) + floor(u_glassSeed * 50.0), f = fract(p) - 0.5 - (vec2(glassHash(id + 1.3), glassHash(id + 7.9)) - 0.5) * 0.45;
    float radius = (0.10 + 0.17 * glassHash(id + 2.2)) * smoothstep(0.0, 0.35, share * (0.05 + 0.5 * edge) - glassHash(id));
    if (radius < 0.01) continue;
    vec2 n = f * vec2(1.0, 0.8) / radius;
    float d2 = dot(n, n);
    if (d2 > 1.0) continue;
    float body = smoothstep(1.0, 0.7, d2);
    g.bend -= n * 0.035 * body;
    g.light += vec3(0.8, 0.95, 1.05) * (smoothstep(0.35, 0.0, length(n - vec2(-0.35, 0.45))) * 0.8 + pow(d2, 3.0) * 0.10 * body);
  }
  return g;
}
Glass glassOf(int element, float share, float aspect) {
  vec2 q = abs(v_uv * 2.0 - 1.0);
  float away = pow(q.x * q.x * q.x + q.y * q.y * q.y, 1.0 / 3.0), touched = patches(v_uv);
  float edge = smoothstep(0.80, 1.12, away) * touched * share;
  Glass g = Glass(vec2(0.0), vec3(0.0), vec3(0.0), 0.0);
  if (element == FIRE) return singed(v_uv, aspect, away, share);
  if (element == FROST) {
    vec2 flip = vec2(glassHash(vec2(u_glassSeed, 1.0)) > 0.5 ? -1.0 : 1.0, glassHash(vec2(u_glassSeed, 2.0)) > 0.5 ? -1.0 : 1.0);
    vec4 ice = texture(u_frost, vec3((vec2(v_uv.x, 1.0 - v_uv.y) - 0.5) * flip + 0.5, 0.0));
    float grown = smoothstep(0.0, 0.06, share * (0.05 + 0.44 * touched) - ice.r) * step(ice.r, 0.97) * smoothstep(0.05, 0.15, ice.b);
    vec2 slope = (ice.ba * 2.0 - 1.0) * flip * vec2(1.0, -1.0);
    float glint = pow(max(sin(u_time * 1.3 + ice.r * 40.0 + v_uv.x * 9.0), 0.0), 12.0);
    g.bend = slope * 0.03 * grown;
    g.light = vec3(0.50, 0.74, 0.95) * (ice.g * 0.14 + max(dot(slope, vec2(-0.6, 0.8)), 0.0) * (0.45 + 1.4 * glint)) * grown;
    g.veilTone = vec3(0.42, 0.60, 0.78), g.veil = grown * 0.10 + edge * 0.10;
    return g;
  }
  if (element == STORM || element == TECH) {
    float arcs = arcsAlongEdge(v_uv, share) * share;
    g.light = (element == TECH ? vec3(0.15, 1.25, 1.55) : vec3(0.35, 0.95, 2.3)) * arcs * 0.8 + vec3(0.03, 0.07, 0.16) * edge * 0.4;
    g.bend = vec2(arcs * 0.004);
    return g;
  }
  if (element == WATER) return drops(v_uv, aspect, smoothstep(0.55, 1.05, away) * (0.4 + touched), share);
  vec4 threads = driftingThreads(v_uv + vec2(u_glassSeed, 0.0), element == WIND ? 0.45 : 0.10);
  if (element == SHADOW) return Glass(vec2(0.0), vec3(0.30, 0.05, 0.75) * threads.b * edge * 0.3, vec3(0.012, 0.004, 0.028), edge * (0.40 + 0.35 * threads.a));
  if (element == BLOOD) return Glass(vec2(0.0), vec3(0.65, 0.02, 0.03) * threads.b * edge * 0.25, vec3(0.10, 0.0, 0.004), edge * (0.20 + 0.30 * threads.a));
  vec3 tone = element == WIND ? vec3(0.65, 0.95, 0.92) : element == NATURE ? vec3(0.25, 1.05, 0.35) : element == QUAKE ? vec3(0.75, 0.48, 0.24) : element == STEAM ? vec3(0.8, 0.85, 0.9) : vec3(1.25, 0.98, 0.48);
  return Glass(vec2(0.0), tone * (threads.b * 0.26 + 0.02) * edge, tone * 0.5, element == STEAM || element == QUAKE ? edge * 0.22 : 0.0);
}
)";

}  // namespace mm::shaders
